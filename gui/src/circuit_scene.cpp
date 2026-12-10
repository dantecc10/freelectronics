// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics_gui/circuit_scene.hpp"

#include "freelectronics/auto_layout.hpp"
#include "freelectronics/netlist.hpp"

#include <QBrush>
#include <QGraphicsLineItem>
#include <QGraphicsSceneMouseEvent>
#include <QPen>

#include <algorithm>
#include <cmath>
#include <set>

namespace freelectronics::gui {
namespace {

const QColor kIdleWire(60, 70, 85);
const QColor kIdleHigh(190, 45, 45);
const QColor kIdleLow(75, 85, 100);
const QColor kIdleMid(225, 165, 45);

QColor color_for_voltage(double voltage) {
    if (voltage >= 3.0) {
        return kIdleHigh;
    }
    if (voltage <= 0.5) {
        return kIdleLow;
    }
    return kIdleMid;
}

}  // namespace

CircuitScene::CircuitScene(QObject* parent) : QGraphicsScene(parent) {
    setBackgroundBrush(QBrush(QColor(246, 248, 252)));
}

void CircuitScene::set_catalog(const Json& catalog) {
    catalog_ = catalog;
}

std::vector<std::string> CircuitScene::pins_for_type(const std::string& type) const {
    std::vector<std::string> pins;
    if (!catalog_.contains("components") || !catalog_.at("components").contains(type)) {
        return pins;
    }
    const auto& entry = catalog_.at("components").at(type);
    if (!entry.contains("pins") || !entry.at("pins").is_array()) {
        return pins;
    }
    for (const auto& pin : entry.at("pins")) {
        if (pin.is_string()) {
            pins.push_back(pin.get<std::string>());
        }
    }
    return pins;
}

QString CircuitScene::param_summary(const Component& component) const {
    std::string summary;
    for (auto it = component.params.begin(); it != component.params.end(); ++it) {
        if (!summary.empty()) {
            summary += " ";
        }
        summary += it.key() + "=" +
                   (it.value().is_string() ? it.value().get<std::string>() : it.value().dump());
    }
    return QString::fromStdString(summary);
}

Component* CircuitScene::mutable_component(const std::string& id) {
    for (auto& component : circuit_.components) {
        if (component.id == id) {
            return &component;
        }
    }
    return nullptr;
}

ComponentItem* CircuitScene::item_for(const std::string& id) const {
    const auto it = items_.find(id);
    return it == items_.end() ? nullptr : it->second;
}

void CircuitScene::refresh_scene_rect() {
    QRectF bounds = itemsBoundingRect();
    bounds.adjust(-40, -40, 40, 40);
    setSceneRect(bounds);
}

void CircuitScene::set_circuit(const Circuit& circuit) {
    clear();
    items_.clear();
    net_visuals_.clear();
    circuit_ = circuit;

    std::map<std::string, std::set<std::string>> used_pins;
    for (const auto& net : circuit_.nets) {
        for (const auto& pin : net.pins) {
            used_pins[pin.component].insert(pin.pin);
        }
    }

    for (const auto& component : circuit_.components) {
        auto pins = pins_for_type(component.type);
        if (pins.empty()) {
            for (const auto& pin : used_pins[component.id]) {
                pins.push_back(pin);
            }
        }
        auto* item = new ComponentItem(component, pins);
        item->set_param_summary(param_summary(component));
        addItem(item);
        items_[component.id] = item;
        connect(item, &ComponentItem::moved, this, &CircuitScene::on_component_moved);
        connect(item, &ComponentItem::rotate_requested, this, &CircuitScene::on_rotate_requested);
    }

    rebuild_wires();
    refresh_scene_rect();
}

void CircuitScene::sync_ui_from_items() {
    for (auto& [id, item] : items_) {
        if (auto* component = mutable_component(id)) {
            component->ui = item->ui_from_pos();
        }
    }
}

void CircuitScene::rebuild_wires() {
    for (auto& [name, visual] : net_visuals_) {
        (void)name;
        for (auto* line : visual.lines) {
            removeItem(line);
            delete line;
        }
    }
    net_visuals_.clear();

    for (std::size_t net_index = 0; net_index < circuit_.nets.size(); ++net_index) {
        const auto& net = circuit_.nets[net_index];
        NetVisual visual;
        std::vector<QPointF> points;
        for (const auto& pin : net.pins) {
            auto* item = item_for(pin.component);
            if (item == nullptr) {
                continue;
            }
            points.push_back(item->pin_scene_pos(pin.pin));
        }
        if (points.size() < 2) {
            net_visuals_[net.name] = std::move(visual);
            continue;
        }

        double min_x = points.front().x();
        double max_x = min_x;
        double min_y = points.front().y();
        for (const auto& point : points) {
            min_x = std::min(min_x, point.x());
            max_x = std::max(max_x, point.x());
            min_y = std::min(min_y, point.y());
        }
        const double trunk_y = min_y - 14.0 - static_cast<double>(net_index % 5) * 5.0;

        auto add_line = [&](double x1, double y1, double x2, double y2) {
            auto* line = new QGraphicsLineItem(x1, y1, x2, y2);
            line->setPen(QPen(kIdleWire, 1.6));
            line->setZValue(-1);
            line->setFlag(QGraphicsItem::ItemIsSelectable, false);
            addItem(line);
            visual.lines.push_back(line);
        };
        add_line(min_x - 8, trunk_y, max_x + 8, trunk_y);
        for (const auto& point : points) {
            add_line(point.x(), point.y(), point.x(), trunk_y);
        }
        net_visuals_[net.name] = std::move(visual);
    }
    refresh_scene_rect();
}

void CircuitScene::on_component_moved(const QString& component_id) {
    if (auto* component = mutable_component(component_id.toStdString())) {
        if (auto* item = item_for(component_id.toStdString())) {
            component->ui = item->ui_from_pos();
        }
    }
    rebuild_wires();
    emit circuit_modified();
}

void CircuitScene::on_rotate_requested(const QString& component_id) {
    rotate_component(component_id.toStdString());
}

void CircuitScene::rotate_component(const std::string& id) {
    auto* item = item_for(id);
    auto* component = mutable_component(id);
    if (item == nullptr || component == nullptr) {
        return;
    }
    const int next = (item->ui_from_pos().rotation + 90) % 360;
    item->setRotation(next);
    component->ui = item->ui_from_pos();
    rebuild_wires();
    emit circuit_modified();
}

bool CircuitScene::delete_selected_components() {
    std::vector<std::string> to_remove;
    for (auto* graphics : selectedItems()) {
        if (auto* item = qgraphicsitem_cast<ComponentItem*>(graphics)) {
            to_remove.push_back(item->component_id());
        }
    }
    if (to_remove.empty()) {
        return false;
    }

    for (const auto& id : to_remove) {
        if (auto* item = item_for(id)) {
            removeItem(item);
            delete item;
            items_.erase(id);
        }
        circuit_.components.erase(
            std::remove_if(circuit_.components.begin(), circuit_.components.end(),
                           [&](const Component& c) { return c.id == id; }),
            circuit_.components.end());
        for (auto& net : circuit_.nets) {
            net.pins.erase(std::remove_if(net.pins.begin(), net.pins.end(),
                                          [&](const PinRef& p) { return p.component == id; }),
                           net.pins.end());
        }
        circuit_.nets.erase(std::remove_if(circuit_.nets.begin(), circuit_.nets.end(),
                                           [](const Net& n) { return n.pins.empty(); }),
                            circuit_.nets.end());
    }
    rebuild_wires();
    emit circuit_modified();
    emit selection_component_changed(QString());
    return true;
}

std::string CircuitScene::add_component(const std::string& type, QPointF scene_pos) {
    std::string base = type;
    std::replace(base.begin(), base.end(), '.', '_');
    std::string id = base + "_1";
    int n = 1;
    while (circuit_.find_component(id) != nullptr) {
        ++n;
        id = base + "_" + std::to_string(n);
    }

    Component component;
    component.id = id;
    component.type = type;
    component.params = Json::object();
    if (catalog_.contains("components") && catalog_.at("components").contains(type)) {
        const auto& entry = catalog_.at("components").at(type);
        if (entry.contains("params") && entry.at("params").is_object()) {
            for (auto it = entry.at("params").begin(); it != entry.at("params").end(); ++it) {
                if (it.value().contains("default")) {
                    component.params[it.key()] = it.value().at("default");
                }
            }
        }
    }
    component.ui = Component::Ui{
        static_cast<int>(std::lround(scene_pos.x())),
        static_cast<int>(std::lround(scene_pos.y())),
        0,
    };
    circuit_.components.push_back(component);

    auto* item = new ComponentItem(component, pins_for_type(type));
    item->set_param_summary(param_summary(component));
    addItem(item);
    items_[id] = item;
    connect(item, &ComponentItem::moved, this, &CircuitScene::on_component_moved);
    connect(item, &ComponentItem::rotate_requested, this, &CircuitScene::on_rotate_requested);
    rebuild_wires();
    emit circuit_modified();
    return id;
}

void CircuitScene::mousePressEvent(QGraphicsSceneMouseEvent* event) {
    QGraphicsScene::mousePressEvent(event);
    QString selected_id;
    for (auto* graphics : selectedItems()) {
        if (auto* item = qgraphicsitem_cast<ComponentItem*>(graphics)) {
            selected_id = QString::fromStdString(item->component_id());
            break;
        }
    }
    emit selection_component_changed(selected_id);
}

void CircuitScene::clear_results() {
    for (const auto& [name, visual] : net_visuals_) {
        (void)name;
        for (auto* line : visual.lines) {
            line->setPen(QPen(kIdleWire, 1.6));
        }
    }
    for (auto& [id, item] : items_) {
        (void)id;
        item->set_led_on(false);
    }
}

void CircuitScene::apply_simulation(const SimulationResult& result, const Circuit& circuit) {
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
            line->setPen(QPen(color, 2.4));
        }
    }
}

void CircuitScene::apply_live_state(const Json& state) {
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
            line->setPen(QPen(color, 2.4));
        }
    }
    if (state.at("live_state").contains("component_states")) {
        const auto& components = state.at("live_state").at("component_states");
        for (auto it = components.begin(); it != components.end(); ++it) {
            auto* item = item_for(it.key());
            if (item == nullptr || !it.value().contains("on")) {
                continue;
            }
            item->set_led_on(it.value().at("on").get<bool>());
        }
    }
}

}  // namespace freelectronics::gui
