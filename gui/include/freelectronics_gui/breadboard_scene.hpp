// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include "freelectronics/circuit.hpp"
#include "freelectronics/spice_engine.hpp"

#include <QGraphicsScene>
#include <QPixmap>
#include <QPointF>
#include <QtGlobal>

#include <map>
#include <set>
#include <string>
#include <vector>

class QGraphicsLineItem;
class QGraphicsEllipseItem;

namespace freelectronics::gui {

/// Vista protoboard realista: empaqueta compuertas en DIP 74LS, piezas Fritzing y jumpers.
class BreadboardScene : public QGraphicsScene {
    Q_OBJECT

public:
    explicit BreadboardScene(QObject* parent = nullptr);

    void set_asset_dir(const QString& path);
    void set_circuit(const Circuit& circuit);

    void clear_results();
    void apply_simulation(const SimulationResult& result, const Circuit& circuit);
    void apply_live_state(const Json& state);

private:
    struct Hole {
        qreal x = 0;
        qreal y = 0;
        bool operator<(const Hole& o) const {
            if (x != o.x) {
                return x < o.x;
            }
            return y < o.y;
        }
        bool near(const Hole& o, qreal tol = 3.0) const {
            return qAbs(x - o.x) <= tol && qAbs(y - o.y) <= tol;
        }
    };

    struct NetVisual {
        std::vector<QGraphicsLineItem*> lines;
    };

    void collect_wired_components();
    bool is_wired(const std::string& component_id) const;

    void draw_board(qreal x0, qreal y0, int cols, const QString& title);
    void draw_shadow(qreal x, qreal y, qreal w, qreal h);
    void draw_label_pill(qreal cx, qreal cy, const QString& text, const QColor& fg,
                         const QColor& bg);
    QPixmap load_asset(const QString& name, QSize target);
    qreal col_x(qreal board_x, int col) const;
    qreal row_y(bool upper, int index) const;
    Hole dip_pin_hole(qreal board_x, int start_col, int pin) const;

    void pack_and_place();
    void place_logic_packages();
    void place_display();
    void place_resistors();
    void place_dip_inputs();
    void place_power_supply();
    void draw_jumpers();
    void map_pin(const std::string& component, const std::string& pin, Hole hole);
    void refresh_scene_rect();

    void add_wire_seg(NetVisual& visual, qreal x1, qreal y1, qreal x2, qreal y2, const QColor& color,
                      qreal width);

    static constexpr qreal kPitch = 22.0;
    static constexpr int kCols = 55;
    static constexpr qreal kBoardH = 340.0;

    QString asset_dir_;
    Circuit circuit_;
    std::set<std::string> wired_;
    qreal board_x_ = 160;
    qreal board_y_ = 100;
    qreal board2_x_ = 0;
    bool dual_board_ = false;

    std::map<std::string, Hole> pin_holes_;
    std::map<std::string, NetVisual> net_visuals_;
    std::map<std::string, QGraphicsEllipseItem*> led_glow_;
    std::map<QString, QPixmap> pixmap_cache_;
};

}  // namespace freelectronics::gui
