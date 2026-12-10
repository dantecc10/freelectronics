// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics_gui/breadboard_scene.hpp"

#include "freelectronics/netlist.hpp"

#include <QBrush>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QGraphicsEllipseItem>
#include <QGraphicsLineItem>
#include <QGraphicsPixmapItem>
#include <QGraphicsRectItem>
#include <QGraphicsTextItem>
#include <QPen>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <map>
#include <vector>

namespace freelectronics::gui {
namespace {

const QColor kPower(214, 40, 40);
const QColor kGnd(43, 95, 217);

QColor color_for_voltage(double voltage) {
    if (voltage >= 3.0) {
        return QColor(220, 50, 50);
    }
    if (voltage <= 0.5) {
        return QColor(70, 80, 100);
    }
    return QColor(230, 170, 40);
}

QColor color_for_net(const std::string& name) {
    static const std::map<std::string, QColor> kNamed{
        {"+5V", kPower}, {"VCC", kPower}, {"GND", kGnd}, {"0", kGnd},
    };
    if (const auto it = kNamed.find(name); it != kNamed.end()) {
        return it->second;
    }
    unsigned h = 2166136261u;
    for (unsigned char c : name) {
        h ^= c;
        h *= 16777619u;
    }
    return QColor::fromHsv(static_cast<int>(h % 320), 175, 205);
}

struct PackageKind {
    const char* type_prefix;
    const char* part;
    const char* asset;
    int gates_per_chip;
    bool unary;
};

const PackageKind kLogicKinds[] = {
    {"logic.not", "74LS04", "74LS04.svg", 6, true},
    {"logic.and", "74LS08", "74LS08.svg", 4, false},
    {"logic.nand", "74LS00", "74LS08.svg", 4, false},
    {"logic.or", "74LS32", "74LS32.svg", 4, false},
    {"logic.nor", "74LS02", "74LS32.svg", 4, false},
    {"logic.xor", "74LS86", "74LS86.svg", 4, false},
};

struct GatePins {
    int a = 0;
    int b = 0;
    int y = 0;
};

GatePins gate_pins_unary(int gate) {
    static const GatePins kPins[] = {
        {1, 0, 2}, {3, 0, 4}, {5, 0, 6}, {9, 0, 8}, {11, 0, 10}, {13, 0, 12},
    };
    return kPins[std::clamp(gate, 0, 5)];
}

GatePins gate_pins_binary(int gate) {
    static const GatePins kPins[] = {
        {1, 2, 3}, {4, 5, 6}, {9, 10, 8}, {12, 13, 11},
    };
    return kPins[std::clamp(gate, 0, 3)];
}

}  // namespace

BreadboardScene::BreadboardScene(QObject* parent) : QGraphicsScene(parent) {
    setBackgroundBrush(QBrush(QColor(220, 226, 234)));
    if (const char* env = std::getenv("FREELECTRONICS_BREADBOARD_PATH")) {
        asset_dir_ = QString::fromUtf8(env);
    }
#ifdef FREELECTRONICS_BREADBOARD_PATH
    if (asset_dir_.isEmpty()) {
        asset_dir_ = QStringLiteral(FREELECTRONICS_BREADBOARD_PATH);
    }
#endif
    if (asset_dir_.isEmpty()) {
        asset_dir_ = QStringLiteral("library/breadboard");
    }
    board2_x_ = board_x_ + kCols * kPitch + 70;
}

void BreadboardScene::set_asset_dir(const QString& path) {
    asset_dir_ = path;
    pixmap_cache_.clear();
}

void BreadboardScene::collect_wired_components() {
    wired_.clear();
    for (const auto& net : circuit_.nets) {
        if (net.pins.size() < 2) {
            continue;  // red sin conexión real entre dos pines
        }
        for (const auto& pin : net.pins) {
            wired_.insert(pin.component);
        }
    }
}

bool BreadboardScene::is_wired(const std::string& component_id) const {
    return wired_.count(component_id) != 0;
}

qreal BreadboardScene::col_x(qreal board_x, int col) const {
    return board_x + (col - 1) * kPitch + kPitch / 2.0;
}

qreal BreadboardScene::row_y(bool upper, int index) const {
    const qreal top[] = {70, 90, 110, 130, 150};
    const qreal bot[] = {210, 230, 250, 270, 290};
    index = std::clamp(index, 0, 4);
    return board_y_ + (upper ? top[index] : bot[index]);
}

BreadboardScene::Hole BreadboardScene::dip_pin_hole(qreal board_x, int start_col, int pin) const {
    Hole h;
    if (pin >= 1 && pin <= 7) {
        h.x = col_x(board_x, start_col + (pin - 1));
        h.y = row_y(false, 0);
    } else {
        const int idx = 14 - pin;
        h.x = col_x(board_x, start_col + idx);
        h.y = row_y(true, 4);
    }
    return h;
}

QPixmap BreadboardScene::load_asset(const QString& name, QSize target) {
    const QString key = name + QStringLiteral("@") + QString::number(target.width()) + "x" +
                        QString::number(target.height());
    if (const auto it = pixmap_cache_.find(key); it != pixmap_cache_.end()) {
        return it->second;
    }
    QPixmap pix;
    const QString path = QDir(asset_dir_).filePath(name);
    if (QFileInfo::exists(path)) {
        QPixmap raw(path);
        if (!raw.isNull()) {
            // Render a 2× y reducir: más nítido en pantallas HiDPI.
            const QSize hi(target.width() * 2, target.height() * 2);
            pix = raw.scaled(hi, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                      .scaled(target, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        }
    }
    pixmap_cache_[key] = pix;
    return pix;
}

void BreadboardScene::draw_label_pill(qreal cx, qreal cy, const QString& text, const QColor& fg,
                                      const QColor& bg) {
    auto* probe = new QGraphicsTextItem(text);
    probe->setFont(QFont(QStringLiteral("DejaVu Sans"), 8, QFont::Bold));
    const qreal tw = probe->boundingRect().width() + 10;
    const qreal th = probe->boundingRect().height() + 2;
    delete probe;

    auto* pill = new QGraphicsRectItem(cx - tw / 2, cy - th / 2, tw, th);
    pill->setPen(QPen(bg.darker(115), 0.8));
    pill->setBrush(QBrush(bg));
    pill->setZValue(5);
    addItem(pill);

    auto* item = new QGraphicsTextItem(text);
    item->setFont(QFont(QStringLiteral("DejaVu Sans"), 8, QFont::Bold));
    item->setDefaultTextColor(fg);
    item->setPos(cx - item->boundingRect().width() / 2.0, cy - item->boundingRect().height() / 2.0);
    item->setZValue(6);
    addItem(item);
}

void BreadboardScene::draw_shadow(qreal x, qreal y, qreal w, qreal h) {
    auto* shadow = new QGraphicsRectItem(x + 2.5, y + 3.5, w, h);
    shadow->setPen(Qt::NoPen);
    shadow->setBrush(QColor(15, 23, 42, 45));
    shadow->setZValue(1);
    addItem(shadow);
}

void BreadboardScene::draw_board(qreal x0, qreal y0, int cols, const QString& title) {
    const qreal width = cols * kPitch;
    draw_shadow(x0, y0, width, kBoardH);
    auto* body = new QGraphicsRectItem(x0, y0, width, kBoardH);
    body->setPen(QPen(QColor(148, 163, 184), 2.0));
    body->setBrush(QBrush(QColor(248, 250, 252)));
    body->setZValue(0);
    addItem(body);

    const qreal rail_top = y0 + 28;
    const qreal rail_bot = y0 + 312;
    auto* power = new QGraphicsLineItem(x0 + 12, rail_top, x0 + width - 12, rail_top);
    power->setPen(QPen(kPower, 5.0, Qt::SolidLine, Qt::RoundCap));
    power->setZValue(0.5);
    addItem(power);
    auto* gnd = new QGraphicsLineItem(x0 + 12, rail_bot, x0 + width - 12, rail_bot);
    gnd->setPen(QPen(kGnd, 5.0, Qt::SolidLine, Qt::RoundCap));
    gnd->setZValue(0.5);
    addItem(gnd);

    for (int c = 1; c <= cols; ++c) {
        const qreal x = col_x(x0, c);
        auto* strip_t = new QGraphicsLineItem(x, y0 + 70, x, y0 + 150);
        strip_t->setPen(QPen(QColor(226, 232, 240), 3.2));
        strip_t->setZValue(0.2);
        addItem(strip_t);
        auto* strip_b = new QGraphicsLineItem(x, y0 + 210, x, y0 + 290);
        strip_b->setPen(QPen(QColor(226, 232, 240), 3.2));
        strip_b->setZValue(0.2);
        addItem(strip_b);
        for (int i = 0; i < 5; ++i) {
            for (bool upper : {true, false}) {
                const qreal yy = y0 + (upper ? (70 + i * 20) : (210 + i * 20));
                auto* hole = new QGraphicsEllipseItem(x - 2.8, yy - 2.8, 5.6, 5.6);
                hole->setPen(QPen(QColor(148, 163, 184), 0.5));
                hole->setBrush(QBrush(QColor(203, 213, 225)));
                hole->setZValue(0.3);
                addItem(hole);
            }
        }
        if (c == 1 || c % 5 == 0) {
            auto* num = new QGraphicsTextItem(QString::number(c));
            num->setFont(QFont(QStringLiteral("DejaVu Sans"), 7));
            num->setDefaultTextColor(QColor(100, 116, 139));
            num->setPos(x - 5, y0 + 318);
            num->setZValue(0.4);
            addItem(num);
        }
    }

    auto* channel = new QGraphicsRectItem(x0 + 6, y0 + 168, width - 12, 24);
    channel->setPen(QPen(QColor(203, 213, 225), 0.8));
    channel->setBrush(QBrush(QColor(241, 245, 249)));
    channel->setZValue(0.25);
    addItem(channel);

    draw_label_pill(x0 + 70, y0 - 16, title, QColor(15, 23, 42), QColor(255, 255, 255));
    draw_label_pill(x0 + 28, rail_top - 14, QStringLiteral("+5V"), kPower, QColor(254, 226, 226));
    draw_label_pill(x0 + 28, rail_bot + 16, QStringLiteral("GND"), kGnd, QColor(219, 234, 254));
}

void BreadboardScene::map_pin(const std::string& component, const std::string& pin, Hole hole) {
    pin_holes_[component + "." + pin] = hole;
}

void BreadboardScene::refresh_scene_rect() {
    QRectF bounds = itemsBoundingRect();
    bounds.adjust(-40, -40, 40, 40);
    setSceneRect(bounds);
}

void BreadboardScene::set_circuit(const Circuit& circuit) {
    clear();
    pin_holes_.clear();
    net_visuals_.clear();
    led_glow_.clear();
    pixmap_cache_.clear();
    circuit_ = circuit;
    collect_wired_components();

    const int wired_logic = static_cast<int>(std::count_if(
        circuit_.components.begin(), circuit_.components.end(), [&](const Component& c) {
            return c.type.starts_with("logic.") && is_wired(c.id);
        }));
    dual_board_ = wired_logic > 12 || wired_.size() > 28;

    draw_board(board_x_, board_y_, kCols, QStringLiteral("Protoboard 1"));
    if (dual_board_) {
        draw_board(board2_x_, board_y_, kCols, QStringLiteral("Protoboard 2"));
        auto* bridge_p = new QGraphicsLineItem(board_x_ + kCols * kPitch, board_y_ + 28, board2_x_,
                                               board_y_ + 28);
        bridge_p->setPen(QPen(kPower, 4.5, Qt::SolidLine, Qt::RoundCap));
        bridge_p->setZValue(3);
        addItem(bridge_p);
        auto* bridge_g = new QGraphicsLineItem(board_x_ + kCols * kPitch, board_y_ + 312, board2_x_,
                                               board_y_ + 312);
        bridge_g->setPen(QPen(kGnd, 4.5, Qt::SolidLine, Qt::RoundCap));
        bridge_g->setZValue(3);
        addItem(bridge_g);
    }

    pack_and_place();
    draw_jumpers();

    auto* attr = new QGraphicsTextItem(
        QStringLiteral("Fritzing CC BY-SA 3.0 · solo componentes con al menos una red conectada · "
                       "library/breadboard/ATTRIBUTION.md"));
    attr->setFont(QFont(QStringLiteral("DejaVu Sans"), 8));
    attr->setDefaultTextColor(QColor(100, 116, 139));
    attr->setPos(board_x_, board_y_ + kBoardH + 56);
    addItem(attr);

    refresh_scene_rect();
}

void BreadboardScene::place_power_supply() {
    if (wired_.empty()) {
        return;
    }
    QPixmap pix = load_asset(QStringLiteral("fuente.svg"), QSize(96, 180));
    const qreal x = 22;
    const qreal y = board_y_ + 55;
    if (!pix.isNull()) {
        draw_shadow(x, y, pix.width(), pix.height());
        auto* item = new QGraphicsPixmapItem(pix);
        item->setPos(x, y);
        item->setTransformationMode(Qt::SmoothTransformation);
        item->setZValue(3);
        addItem(item);
    }
    draw_label_pill(x + 48, y - 12, QStringLiteral("FUENTE 5 V"), QColor(15, 23, 42),
                    QColor(255, 255, 255));

    auto add = [&](qreal x1, qreal y1, qreal x2, qreal y2, const QColor& c) {
        auto* under = new QGraphicsLineItem(x1, y1, x2, y2);
        under->setPen(QPen(c.darker(140), 4.2, Qt::SolidLine, Qt::RoundCap));
        under->setZValue(1.8);
        addItem(under);
        auto* line = new QGraphicsLineItem(x1, y1, x2, y2);
        line->setPen(QPen(c, 2.8, Qt::SolidLine, Qt::RoundCap));
        line->setZValue(2);
        addItem(line);
    };
    add(x + 78, y + 140, board_x_ - 10, y + 140, kPower);
    add(board_x_ - 10, y + 140, board_x_ - 10, board_y_ + 28, kPower);
    add(board_x_ - 10, board_y_ + 28, board_x_ + 14, board_y_ + 28, kPower);
    add(x + 48, y + 165, board_x_ - 22, y + 165, kGnd);
    add(board_x_ - 22, y + 165, board_x_ - 22, board_y_ + 312, kGnd);
    add(board_x_ - 22, board_y_ + 312, board_x_ + 14, board_y_ + 312, kGnd);
}

void BreadboardScene::place_dip_inputs() {
    std::vector<const Component*> sources;
    for (const auto& c : circuit_.components) {
        if ((c.type == "dc_source" || c.type == "voltage_source") && is_wired(c.id)) {
            sources.push_back(&c);
        }
    }
    if (sources.empty()) {
        return;
    }

    const int start = 3;
    const qreal bx = board_x_;
    const int n = std::min(static_cast<int>(sources.size()), 4);
    const qreal x0 = col_x(bx, start) - 10;
    const qreal w = n * kPitch + 8;
    const qreal y = board_y_ + 132;
    const qreal h = 76;
    draw_shadow(x0, y, w, h);
    auto* body = new QGraphicsRectItem(x0, y, w, h);
    body->setPen(QPen(QColor(15, 18, 22), 1.4));
    body->setBrush(QBrush(QColor(30, 41, 59)));
    body->setZValue(3);
    addItem(body);
    draw_label_pill(x0 + w / 2, y + 12, QStringLiteral("DIP SW"), QColor(248, 250, 252),
                    QColor(51, 65, 85));

    for (int i = 0; i < n; ++i) {
        const auto& src = *sources[i];
        const qreal px = col_x(bx, start + i);
        auto* slot = new QGraphicsRectItem(px - 7, y + 28, 14, 28);
        slot->setPen(QPen(QColor(148, 163, 184)));
        slot->setBrush(QBrush(QColor(226, 232, 240)));
        slot->setZValue(4);
        addItem(slot);
        const bool on = src.params.value("voltage", 0.0) >= 2.5;
        auto* knob = new QGraphicsRectItem(px - 5.5, y + (on ? 30 : 44), 11, 10);
        knob->setPen(Qt::NoPen);
        knob->setBrush(QBrush(on ? QColor(34, 197, 94) : QColor(71, 85, 105)));
        knob->setZValue(5);
        addItem(knob);
        draw_label_pill(px, y - 10, QString::fromStdString(src.id), QColor(22, 101, 52),
                        QColor(220, 252, 231));

        Hole top{px, row_y(true, 4)};
        Hole bot{px, row_y(false, 0)};
        map_pin(src.id, "pos", top);
        map_pin(src.id, "neg", bot);

        auto* to_vcc = new QGraphicsLineItem(px, top.y, px, board_y_ + 28);
        to_vcc->setPen(QPen(kPower, 2.0, Qt::SolidLine, Qt::RoundCap));
        to_vcc->setZValue(2);
        addItem(to_vcc);
        auto* to_gnd = new QGraphicsLineItem(px, bot.y, px, board_y_ + 312);
        to_gnd->setPen(QPen(kGnd, 1.6, Qt::SolidLine, Qt::RoundCap));
        to_gnd->setZValue(2);
        addItem(to_gnd);
    }
}

void BreadboardScene::place_logic_packages() {
    struct Bucket {
        const PackageKind* kind = nullptr;
        std::vector<std::string> gate_ids;
    };
    std::map<std::string, Bucket> buckets;
    for (const auto& kind : kLogicKinds) {
        buckets[kind.type_prefix].kind = &kind;
    }
    for (const auto& c : circuit_.components) {
        if (!c.type.starts_with("logic.") || !is_wired(c.id)) {
            continue;
        }
        auto it = buckets.find(c.type);
        if (it == buckets.end()) {
            continue;
        }
        it->second.gate_ids.push_back(c.id);
    }

    int col = 10;
    int board = 0;
    int package_index = 1;
    auto board_x_of = [&](int b) { return b == 0 ? board_x_ : board2_x_; };

    for (auto& [type, bucket] : buckets) {
        (void)type;
        if (bucket.gate_ids.empty() || bucket.kind == nullptr) {
            continue;
        }
        const PackageKind& kind = *bucket.kind;
        for (size_t offset = 0; offset < bucket.gate_ids.size();
             offset += static_cast<size_t>(kind.gates_per_chip)) {
            if (col + 8 > kCols - 2) {
                col = 3;
                if (dual_board_) {
                    board = 1;
                }
            }
            const qreal bx = board_x_of(board);
            const int start_col = col;
            const qreal img_x = col_x(bx, start_col) - kPitch / 2.0 + 3;
            const qreal img_w = 7 * kPitch - 6;
            const qreal img_y = row_y(true, 4) - 4;
            const qreal img_h = 68;

            draw_shadow(img_x, img_y, img_w, img_h);
            QPixmap pix = load_asset(QString::fromUtf8(kind.asset),
                                     QSize(static_cast<int>(img_w), static_cast<int>(img_h)));
            if (!pix.isNull()) {
                auto* item = new QGraphicsPixmapItem(pix);
                item->setPos(img_x, img_y);
                item->setTransformationMode(Qt::SmoothTransformation);
                item->setZValue(3);
                addItem(item);
            } else {
                auto* body = new QGraphicsRectItem(img_x, img_y, img_w, img_h);
                body->setPen(QPen(Qt::black, 1.2));
                body->setBrush(QColor(30, 41, 59));
                body->setZValue(3);
                addItem(body);
            }

            draw_label_pill(img_x + img_w / 2, board_y_ + 48,
                            QStringLiteral("U%1 · %2")
                                .arg(package_index)
                                .arg(QString::fromUtf8(kind.part)),
                            QColor(15, 23, 42), QColor(255, 255, 255));

            const Hole vcc = dip_pin_hole(bx, start_col, 14);
            const Hole gnd = dip_pin_hole(bx, start_col, 7);
            auto* vcc_wire = new QGraphicsLineItem(vcc.x, vcc.y, vcc.x, board_y_ + 28);
            vcc_wire->setPen(QPen(kPower, 2.0, Qt::SolidLine, Qt::RoundCap));
            vcc_wire->setZValue(2);
            addItem(vcc_wire);
            auto* gnd_wire = new QGraphicsLineItem(gnd.x, gnd.y, gnd.x, board_y_ + 312);
            gnd_wire->setPen(QPen(kGnd, 2.0, Qt::SolidLine, Qt::RoundCap));
            gnd_wire->setZValue(2);
            addItem(gnd_wire);

            const qreal cap_x = col_x(bx, start_col + 7);
            QPixmap cap = load_asset(QStringLiteral("capacitor.svg"), QSize(16, 26));
            if (!cap.isNull()) {
                auto* citem = new QGraphicsPixmapItem(cap);
                citem->setPos(cap_x - 8, board_y_ + 167);
                citem->setZValue(3);
                addItem(citem);
            }

            const size_t end =
                std::min(offset + static_cast<size_t>(kind.gates_per_chip), bucket.gate_ids.size());
            for (size_t gi = offset; gi < end; ++gi) {
                const int local = static_cast<int>(gi - offset);
                const auto& gid = bucket.gate_ids[gi];
                const GatePins gp = kind.unary ? gate_pins_unary(local) : gate_pins_binary(local);
                map_pin(gid, "a", dip_pin_hole(bx, start_col, gp.a));
                if (!kind.unary) {
                    map_pin(gid, "b", dip_pin_hole(bx, start_col, gp.b));
                }
                map_pin(gid, "y", dip_pin_hole(bx, start_col, gp.y));
            }

            col += 10;
            ++package_index;
        }
    }
}

void BreadboardScene::place_display() {
    std::vector<const Component*> leds;
    for (const auto& c : circuit_.components) {
        if (c.type == "led" && is_wired(c.id)) {
            leds.push_back(&c);
        }
    }
    if (leds.empty()) {
        return;
    }

    const qreal bx = dual_board_ ? board2_x_ : board_x_;
    const int start = dual_board_ ? 8 : 40;
    const qreal mid = col_x(bx, start + 2);
    const qreal img_w = 52;
    const qreal img_h = 72;
    const qreal img_x = mid - img_w / 2;
    const qreal img_y = row_y(true, 4) - 5;
    draw_shadow(img_x, img_y, img_w, img_h);
    QPixmap pix = load_asset(QStringLiteral("display_7seg.svg"),
                             QSize(static_cast<int>(img_w), static_cast<int>(img_h)));
    if (!pix.isNull()) {
        auto* item = new QGraphicsPixmapItem(pix);
        item->setPos(img_x, img_y);
        item->setTransformationMode(Qt::SmoothTransformation);
        item->setZValue(3);
        addItem(item);
    }
    draw_label_pill(mid, board_y_ + 48, QStringLiteral("DISPLAY 7-SEG"), QColor(15, 23, 42),
                    QColor(255, 255, 255));

    const char* seg_order_top[] = {"g", "f", nullptr, "a", "b"};
    const char* seg_order_bot[] = {"e", "d", nullptr, "c", nullptr};
    auto find_led = [&](char seg) -> const Component* {
        for (const auto* led : leds) {
            if (!led->id.empty()) {
                const char last =
                    static_cast<char>(std::tolower(static_cast<unsigned char>(led->id.back())));
                if (last == seg) {
                    return led;
                }
            }
        }
        return nullptr;
    };

    for (int i = 0; i < 5; ++i) {
        const qreal px = col_x(bx, start + i);
        if (seg_order_top[i] != nullptr) {
            if (const auto* led = find_led(seg_order_top[i][0])) {
                map_pin(led->id, "anode", Hole{px, row_y(true, 4)});
                map_pin(led->id, "cathode", Hole{px, board_y_ + 312});
                auto* glow = new QGraphicsEllipseItem(px - 5, img_y + 10, 10, 10);
                glow->setPen(Qt::NoPen);
                glow->setBrush(QColor(148, 163, 184, 140));
                glow->setZValue(4);
                addItem(glow);
                led_glow_[led->id] = glow;
            }
        }
        if (seg_order_bot[i] != nullptr) {
            if (const auto* led = find_led(seg_order_bot[i][0])) {
                map_pin(led->id, "anode", Hole{px, row_y(false, 0)});
                map_pin(led->id, "cathode", Hole{px, board_y_ + 312});
                if (led_glow_.count(led->id) == 0) {
                    auto* glow = new QGraphicsEllipseItem(px - 5, img_y + img_h - 18, 10, 10);
                    glow->setPen(Qt::NoPen);
                    glow->setBrush(QColor(148, 163, 184, 140));
                    glow->setZValue(4);
                    addItem(glow);
                    led_glow_[led->id] = glow;
                }
            }
        }
    }
}

void BreadboardScene::place_resistors() {
    std::vector<const Component*> resistors;
    for (const auto& c : circuit_.components) {
        if (c.type == "resistor" && is_wired(c.id)) {
            resistors.push_back(&c);
        }
    }

    const qreal bx = dual_board_ ? board2_x_ : board_x_;
    int col = dual_board_ ? 22 : 4;
    // Colocar sobre la franja superior de la protoboard (más realista).
    for (const auto* r : resistors) {
        if (col > kCols - 3) {
            col = dual_board_ ? 22 : 4;
        }
        const qreal x = col_x(bx, col);
        const qreal y = row_y(true, 1);
        QPixmap pix = load_asset(QStringLiteral("resistor.svg"), QSize(40, 14));
        if (!pix.isNull()) {
            auto* item = new QGraphicsPixmapItem(pix);
            item->setPos(x - 20, y - 7);
            item->setTransformationMode(Qt::SmoothTransformation);
            item->setZValue(3);
            addItem(item);
        }
        QString value;
        if (r->params.contains("ohms")) {
            const double ohms = r->params.at("ohms").get<double>();
            value = ohms >= 1000 ? QString::number(ohms / 1000.0, 'g', 3) + QStringLiteral("k")
                                 : QString::number(ohms, 'g', 3);
        }
        draw_label_pill(x, y - 16,
                        QString::fromStdString(r->id) +
                            (value.isEmpty() ? QString() : QStringLiteral(" ") + value),
                        QColor(51, 65, 85), QColor(255, 255, 255));
        map_pin(r->id, "1", Hole{x - 22, y});
        map_pin(r->id, "2", Hole{x + 22, y});
        col += 3;
    }

    for (const auto& c : circuit_.components) {
        if (c.type != "capacitor" || !is_wired(c.id)) {
            continue;
        }
        if (col > kCols - 2) {
            col = dual_board_ ? 22 : 4;
        }
        const qreal x = col_x(bx, col);
        const qreal y = row_y(false, 2);
        QPixmap cap = load_asset(QStringLiteral("capacitor.svg"), QSize(14, 22));
        if (!cap.isNull()) {
            auto* item = new QGraphicsPixmapItem(cap);
            item->setPos(x - 7, y - 11);
            item->setZValue(3);
            addItem(item);
        }
        map_pin(c.id, "1", Hole{x, y - 16});
        map_pin(c.id, "2", Hole{x, y + 16});
        draw_label_pill(x, y - 26, QString::fromStdString(c.id), QColor(51, 65, 85),
                        QColor(255, 255, 255));
        col += 2;
    }
}

void BreadboardScene::pack_and_place() {
    place_power_supply();
    place_dip_inputs();
    place_logic_packages();
    place_display();
    place_resistors();

    for (const auto& c : circuit_.components) {
        if (c.type == "ground" && is_wired(c.id)) {
            map_pin(c.id, "node", Hole{col_x(board_x_, 2), board_y_ + 312});
        }
    }
}

void BreadboardScene::add_wire_seg(NetVisual& visual, qreal x1, qreal y1, qreal x2, qreal y2,
                                   const QColor& color, qreal width) {
    if (qAbs(x1 - x2) < 0.5 && qAbs(y1 - y2) < 0.5) {
        return;
    }
    auto* under = new QGraphicsLineItem(x1, y1, x2, y2);
    under->setPen(QPen(color.darker(145), width + 1.6, Qt::SolidLine, Qt::RoundCap));
    under->setZValue(2.0);
    addItem(under);
    auto* line = new QGraphicsLineItem(x1, y1, x2, y2);
    line->setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap));
    line->setZValue(2.1);
    addItem(line);
    visual.lines.push_back(line);
}

void BreadboardScene::draw_jumpers() {
    net_visuals_.clear();

    int lane = 0;
    for (const auto& net : circuit_.nets) {
        if (net.pins.size() < 2) {
            continue;
        }
        std::vector<Hole> holes;
        for (const auto& pin : net.pins) {
            const auto key = pin.component + "." + pin.pin;
            if (pin_holes_.count(key) != 0) {
                holes.push_back(pin_holes_[key]);
            }
        }
        {
            std::vector<Hole> dedup;
            for (const auto& h : holes) {
                bool dup = false;
                for (const auto& o : dedup) {
                    if (h.near(o)) {
                        dup = true;
                        break;
                    }
                }
                if (!dup) {
                    dedup.push_back(h);
                }
            }
            holes.swap(dedup);
        }
        if (holes.size() < 2) {
            continue;
        }

        const QColor color = color_for_net(net.name);
        NetVisual visual;

        // Misma columna: continuidad de tira (sin bus externo).
        bool same_col = true;
        for (size_t i = 1; i < holes.size(); ++i) {
            if (qAbs(holes[i].x - holes[0].x) > 4.0) {
                same_col = false;
                break;
            }
        }
        if (same_col) {
            qreal min_y = holes.front().y;
            qreal max_y = min_y;
            for (const auto& h : holes) {
                min_y = std::min(min_y, h.y);
                max_y = std::max(max_y, h.y);
            }
            add_wire_seg(visual, holes.front().x, min_y, holes.front().x, max_y, color, 2.4);
        } else {
            // Cadena por X (menos cruce que estrella) + bus lateral.
            std::sort(holes.begin(), holes.end());
            const qreal trunk = (lane % 2 == 0) ? (board_y_ - 10.0 - (lane % 7) * 6.5)
                                               : (board_y_ + kBoardH + 14.0 + (lane % 7) * 6.5);
            add_wire_seg(visual, holes.front().x, trunk, holes.back().x, trunk, color, 2.5);
            for (const auto& h : holes) {
                add_wire_seg(visual, h.x, h.y, h.x, trunk, color, 2.1);
            }
            ++lane;
        }

        for (const auto& h : holes) {
            auto* tip = new QGraphicsEllipseItem(h.x - 2.8, h.y - 2.8, 5.6, 5.6);
            tip->setPen(QPen(color.darker(155), 0.7));
            tip->setBrush(color);
            tip->setZValue(5);
            addItem(tip);
        }
        net_visuals_[net.name] = std::move(visual);
    }
}

void BreadboardScene::clear_results() {
    for (auto& [name, visual] : net_visuals_) {
        const QColor color = color_for_net(name);
        for (auto* line : visual.lines) {
            line->setPen(QPen(color, line->pen().widthF(), Qt::SolidLine, Qt::RoundCap));
        }
    }
    for (auto& [id, led] : led_glow_) {
        (void)id;
        led->setBrush(QColor(148, 163, 184, 140));
    }
}

void BreadboardScene::apply_simulation(const SimulationResult& result, const Circuit& circuit) {
    clear_results();
    for (const auto& net : circuit.nets) {
        const std::string node = node_name(net.name);
        const auto* samples = result.vector("v(" + node + ")");
        if (samples == nullptr || samples->empty()) {
            continue;
        }
        const QColor color = color_for_voltage(samples->back());
        auto it = net_visuals_.find(net.name);
        if (it == net_visuals_.end()) {
            continue;
        }
        for (auto* line : it->second.lines) {
            line->setPen(QPen(color, 3.0, Qt::SolidLine, Qt::RoundCap));
        }
    }
}

void BreadboardScene::apply_live_state(const Json& state) {
    clear_results();
    if (!state.contains("live_state") || !state.at("live_state").contains("node_voltages")) {
        return;
    }
    const auto& voltages = state.at("live_state").at("node_voltages");
    for (auto it = voltages.begin(); it != voltages.end(); ++it) {
        auto visual = net_visuals_.find(it.key());
        if (visual == net_visuals_.end() || !it.value().is_number()) {
            continue;
        }
        const QColor color = color_for_voltage(it.value().get<double>());
        for (auto* line : visual->second.lines) {
            line->setPen(QPen(color, 3.0, Qt::SolidLine, Qt::RoundCap));
        }
    }
    if (state.at("live_state").contains("component_states")) {
        const auto& components = state.at("live_state").at("component_states");
        for (auto it = components.begin(); it != components.end(); ++it) {
            auto led = led_glow_.find(it.key());
            if (led == led_glow_.end() || !it.value().contains("on")) {
                continue;
            }
            led->second->setBrush(it.value().at("on").get<bool>() ? QColor(255, 56, 56, 230)
                                                                  : QColor(148, 163, 184, 140));
        }
    }
}

}  // namespace freelectronics::gui
