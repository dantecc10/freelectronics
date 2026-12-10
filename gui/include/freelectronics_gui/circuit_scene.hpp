// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include "freelectronics/circuit.hpp"
#include "freelectronics/spice_engine.hpp"

#include <QGraphicsScene>

#include <map>
#include <string>
#include <vector>

class QGraphicsLineItem;
class QGraphicsEllipseItem;
class QGraphicsTextItem;

namespace freelectronics::gui {

/// Lienzo QGraphicsScene que renderiza el grafo y colorea redes con resultados en vivo.
class CircuitScene : public QGraphicsScene {
    Q_OBJECT

public:
    explicit CircuitScene(QObject* parent = nullptr);

    void set_circuit(const Circuit& circuit);
    void clear_results();
    void apply_simulation(const SimulationResult& result, const Circuit& circuit);
    void apply_live_state(const Json& state);

private:
    struct PinAnchor {
        QPointF position;
    };
    struct NetVisual {
        std::vector<QGraphicsLineItem*> lines;
    };

    std::map<std::string, NetVisual> net_visuals_;
    std::map<std::string, QGraphicsEllipseItem*> led_visuals_;
    std::map<std::string, QGraphicsTextItem*> value_labels_;
    Circuit circuit_;
};

}  // namespace freelectronics::gui
