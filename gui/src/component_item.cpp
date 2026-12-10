// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics_gui/component_item.hpp"

#include "freelectronics/auto_layout.hpp"

#include <QGraphicsSceneMouseEvent>
#include <QPainter>
#include <QStyle>
#include <QStyleOptionGraphicsItem>

#include <cmath>

namespace freelectronics::gui {
namespace {

constexpr qreal kPinRadius = 4.0;

}  // namespace

SymbolKind symbol_kind_for_type(std::string_view type) {
    if (type == "resistor") {
        return SymbolKind::Resistor;
    }
    if (type == "capacitor" || type == "inductor") {
        return SymbolKind::Capacitor;
    }
    if (type == "led" || type == "diode") {
        return SymbolKind::Led;
    }
    if (type == "dc_source" || type == "voltage_source" || type == "pulse_source" ||
        type == "sin_source") {
        return SymbolKind::DcSource;
    }
    if (type == "ground") {
        return SymbolKind::Ground;
    }
    if (type.starts_with("logic.")) {
        return SymbolKind::LogicGate;
    }
    if (type.starts_with("mcu.")) {
        return SymbolKind::Mcu;
    }
    return SymbolKind::Box;
}

ComponentItem::ComponentItem(Component component,
                             std::vector<std::string> pin_names,
                             QGraphicsItem* parent)
    : QGraphicsObject(parent),
      component_(std::move(component)),
      pin_names_(std::move(pin_names)),
      kind_(symbol_kind_for_type(component_.type)) {
    setFlag(ItemIsMovable, true);
    setFlag(ItemIsSelectable, true);
    setFlag(ItemSendsGeometryChanges, true);
    setAcceptHoverEvents(true);
    rebuild_pin_layout();

    const int x = component_.ui ? component_.ui->x : 100;
    const int y = component_.ui ? component_.ui->y : 100;
    const int rotation = component_.ui ? component_.ui->rotation : 0;
    setPos(x, y);
    setRotation(rotation);
}

QRectF ComponentItem::boundingRect() const {
    return QRectF(-6, -6, width_ + 12, height_ + 12);
}

void ComponentItem::rebuild_pin_layout() {
    pin_locals_.clear();
    if (kind_ == SymbolKind::Mcu) {
        width_ = 150;
        height_ = std::max(72.0, 28.0 + static_cast<double>(pin_names_.size()) * 10.0);
    } else if (kind_ == SymbolKind::LogicGate) {
        width_ = 100;
        height_ = 64;
    } else if (kind_ == SymbolKind::Ground) {
        width_ = 48;
        height_ = 48;
    } else {
        width_ = 110;
        height_ = 64;
    }

    int left = 0;
    int right = 0;
    for (const auto& pin : pin_names_) {
        const bool out = is_output_pin(component_.type, pin);
        const qreal px = out ? width_ : 0.0;
        const qreal base = 28.0;
        const qreal py = base + (out ? right++ : left++) * 12.0;
        pin_locals_[pin] = QPointF(px, py);
        if (!out) {
            height_ = std::max(height_, py + 16.0);
        } else {
            height_ = std::max(height_, py + 16.0);
        }
    }
}

void ComponentItem::set_component(const Component& component) {
    component_ = component;
    kind_ = symbol_kind_for_type(component_.type);
    rebuild_pin_layout();
    prepareGeometryChange();
    update();
}

void ComponentItem::set_param_summary(const QString& summary) {
    summary_ = summary;
    update();
}

void ComponentItem::set_led_on(bool on) {
    led_on_ = on;
    update();
}

QPointF ComponentItem::pin_local_pos(const std::string& pin_name) const {
    const auto it = pin_locals_.find(pin_name);
    if (it == pin_locals_.end()) {
        return QPointF(width_ / 2.0, height_ / 2.0);
    }
    return it->second;
}

QPointF ComponentItem::pin_scene_pos(const std::string& pin_name) const {
    return mapToScene(pin_local_pos(pin_name));
}

Component::Ui ComponentItem::ui_from_pos() const {
    Component::Ui ui;
    ui.x = static_cast<int>(std::lround(pos().x()));
    ui.y = static_cast<int>(std::lround(pos().y()));
    int rot = static_cast<int>(std::lround(rotation())) % 360;
    if (rot < 0) {
        rot += 360;
    }
    // Cuantiza a 0/90/180/270.
    ui.rotation = ((rot + 45) / 90) * 90 % 360;
    return ui;
}

QVariant ComponentItem::itemChange(GraphicsItemChange change, const QVariant& value) {
    return QGraphicsObject::itemChange(change, value);
}

void ComponentItem::mouseReleaseEvent(QGraphicsSceneMouseEvent* event) {
    QGraphicsObject::mouseReleaseEvent(event);
    if (event->button() == Qt::LeftButton) {
        emit moved(QString::fromStdString(component_.id));
    }
}

void ComponentItem::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) {
    emit rotate_requested(QString::fromStdString(component_.id));
    QGraphicsObject::mouseDoubleClickEvent(event);
}

void ComponentItem::draw_symbol(QPainter* painter) const {
    const QColor stroke(40, 50, 65);
    const QColor fill(255, 255, 255);
    painter->setPen(QPen(stroke, 1.6));
    painter->setBrush(QBrush(fill));

    switch (kind_) {
    case SymbolKind::Resistor: {
        painter->drawRect(QRectF(18, 22, 74, 22));
        painter->drawLine(QPointF(0, 33), QPointF(18, 33));
        painter->drawLine(QPointF(92, 33), QPointF(width_, 33));
        break;
    }
    case SymbolKind::Capacitor: {
        painter->drawLine(QPointF(0, 32), QPointF(48, 32));
        painter->drawLine(QPointF(48, 18), QPointF(48, 46));
        painter->drawLine(QPointF(56, 18), QPointF(56, 46));
        painter->drawLine(QPointF(56, 32), QPointF(width_, 32));
        break;
    }
    case SymbolKind::Led: {
        QPolygonF tri;
        tri << QPointF(30, 18) << QPointF(30, 48) << QPointF(58, 33);
        painter->setBrush(led_on_ ? QColor(255, 80, 80) : QColor(200, 200, 200));
        painter->drawPolygon(tri);
        painter->setBrush(fill);
        painter->drawLine(QPointF(58, 18), QPointF(58, 48));
        painter->drawLine(QPointF(0, 33), QPointF(30, 33));
        painter->drawLine(QPointF(58, 33), QPointF(width_, 33));
        break;
    }
    case SymbolKind::DcSource: {
        painter->drawEllipse(QRectF(28, 12, 54, 44));
        painter->drawText(QRectF(28, 12, 54, 44), Qt::AlignCenter, QStringLiteral("+"));
        painter->drawLine(QPointF(0, 34), QPointF(28, 34));
        painter->drawLine(QPointF(82, 34), QPointF(width_, 34));
        break;
    }
    case SymbolKind::Ground: {
        painter->drawLine(QPointF(24, 8), QPointF(24, 22));
        painter->drawLine(QPointF(10, 22), QPointF(38, 22));
        painter->drawLine(QPointF(14, 28), QPointF(34, 28));
        painter->drawLine(QPointF(18, 34), QPointF(30, 34));
        break;
    }
    case SymbolKind::LogicGate: {
        painter->drawRoundedRect(QRectF(12, 10, width_ - 24, height_ - 20), 8, 8);
        QString label = QString::fromStdString(component_.type);
        label.remove(QStringLiteral("logic."));
        painter->drawText(QRectF(12, 10, width_ - 24, height_ - 20), Qt::AlignCenter,
                          label.toUpper());
        break;
    }
    case SymbolKind::Mcu:
    case SymbolKind::Box:
    default:
        painter->drawRoundedRect(QRectF(0, 0, width_, height_), 6, 6);
        break;
    }
}

void ComponentItem::paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
                          QWidget* widget) {
    (void)widget;
    painter->setRenderHint(QPainter::Antialiasing, true);
    draw_symbol(painter);

    painter->setPen(QColor(25, 35, 50));
    QFont title_font(QStringLiteral("DejaVu Sans Mono"), 8, QFont::Bold);
    painter->setFont(title_font);
    painter->drawText(QRectF(8, 2, width_ - 16, 16), Qt::AlignLeft | Qt::AlignVCenter,
                      QString::fromStdString(component_.id));

    if (!summary_.isEmpty()) {
        QFont body(QStringLiteral("DejaVu Sans Mono"), 7);
        painter->setFont(body);
        painter->setPen(QColor(90, 100, 115));
        painter->drawText(QRectF(8, height_ - 18, width_ - 16, 14),
                          Qt::AlignLeft | Qt::AlignVCenter, summary_);
    }

    for (const auto& [name, pos] : pin_locals_) {
        const bool out = is_output_pin(component_.type, name);
        painter->setPen(QPen(QColor(40, 50, 65)));
        painter->setBrush(out ? QColor(235, 150, 90) : QColor(130, 165, 200));
        painter->drawEllipse(pos, kPinRadius, kPinRadius);
        QFont pin_font(QStringLiteral("DejaVu Sans Mono"), 6);
        painter->setFont(pin_font);
        painter->setPen(QColor(60, 70, 85));
        const QRectF label_rect = out ? QRectF(pos.x() - 42, pos.y() - 7, 36, 14)
                                      : QRectF(pos.x() + 6, pos.y() - 7, 36, 14);
        painter->drawText(label_rect, out ? Qt::AlignRight : Qt::AlignLeft,
                          QString::fromStdString(name));
    }

    if (option->state & QStyle::State_Selected) {
        painter->setPen(QPen(QColor(37, 99, 235), 1.8, Qt::DashLine));
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(boundingRect().adjusted(2, 2, -2, -2));
    }
}

}  // namespace freelectronics::gui
