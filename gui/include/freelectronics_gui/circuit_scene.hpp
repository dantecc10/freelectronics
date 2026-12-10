// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include "freelectronics/circuit.hpp"
#include "freelectronics/spice_engine.hpp"
#include "freelectronics_gui/component_item.hpp"

#include <QGraphicsScene>

#include <map>
#include <string>
#include <vector>

class QGraphicsLineItem;

namespace freelectronics::gui {

/// Lienzo esquemático: ComponentItems + cables ortogonales, edición ligada al Circuit.
class CircuitScene : public QGraphicsScene {
    Q_OBJECT

public:
    explicit CircuitScene(QObject* parent = nullptr);

    void set_catalog(const Json& catalog);
    void set_circuit(const Circuit& circuit);
    Circuit circuit() const { return circuit_; }

    void clear_results();
    void apply_simulation(const SimulationResult& result, const Circuit& circuit);
    void apply_live_state(const Json& state);

    void sync_ui_from_items();
    void rebuild_wires();
    bool delete_selected_components();
    void rotate_component(const std::string& id);
    ComponentItem* item_for(const std::string& id) const;

    /// Añade un componente en la posición de escena dada.
    std::string add_component(const std::string& type, QPointF scene_pos);

signals:
    void circuit_modified();
    void selection_component_changed(const QString& component_id);

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;

private slots:
    void on_component_moved(const QString& component_id);
    void on_rotate_requested(const QString& component_id);

private:
    struct NetVisual {
        std::vector<QGraphicsLineItem*> lines;
    };

    std::vector<std::string> pins_for_type(const std::string& type) const;
    QString param_summary(const Component& component) const;
    void refresh_scene_rect();
    Component* mutable_component(const std::string& id);

    Json catalog_;
    Circuit circuit_;
    std::map<std::string, ComponentItem*> items_;
    std::map<std::string, NetVisual> net_visuals_;
};

}  // namespace freelectronics::gui
