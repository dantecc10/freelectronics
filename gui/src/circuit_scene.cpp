// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics_gui/circuit_scene.hpp"

#include "freelectronics/netlist.hpp"

#include <QBrush>
#include <QColor>
#include <QFont>
#include <QGraphicsEllipseItem>
#include <QGraphicsLineItem>
#include <QGraphicsRectItem>
#include <QGraphicsTextItem>
#include <QPen>

#include <algorithm>
#include <map>
#include <set>

namespace freelectronics::gui {
namespace {

constexpr double kBoxWidth = 150.0;
constexpr double kBoxHeight = 76.0;
constexpr qreal kPinRadius = 4.5;
const QColor kIdleWire(60, 70, 85);
const QColor kIdleLow(75, 85, 100);
const QColor kIdleHigh(190, 45, 45);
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

bool is_right_pin(const std::string& pin) {
    return pin == "y" || pin == "pos" || pin == "2" || pin == "anode";
}

}  // namespace

CircuitScene::CircuitScene(QObject* parent) : QGraphicsScene(parent) {
    setBackgroundBrush(QBrush(QColor(250, 251, 253)));
}

void CircuitScene::set_circuit(const Circuit& circuit) {
    clear();
    net_visuals_.clear();
    led_visuals_.clear();
    value_labels_.clear();
    circuit_ = circuit;

    // Anclas reales: un punto por pin referenciado en alguna red.
    std::map<std::string, std::set<std::string>> used_pins;
    for (const auto& net : circuit.nets) {
        for (const auto& pin : net.pins) {
            used_pins[pin.component].insert(pin.pin);
        }
    }

    std::map<std::string, std::map<std::string, QPointF>> anchors;
    for (const auto& component : circuit.components) {
        const double x = component.ui ? component.ui->x : 100;
        const double y = component.ui ? component.ui->y : 100;

        auto* box = new QGraphicsRectItem(x, y, kBoxWidth, kBoxHeight);
        box->setPen(QPen(QColor(55, 65, 80), 1.5));
        box->setBrush(QBrush(QColor(255, 255, 255)));
        addItem(box);

        auto* title = new QGraphicsTextItem(
            QString::fromStdString(component.id + "  " + component.type));
        title->setPos(x + 7, y + 5);
        title->setFont(QFont("monospace", 9, QFont::Bold));
        title->setDefaultTextColor(QColor(25, 35, 50));
        addItem(title);

        auto* value = new QGraphicsTextItem;
        value->setPos(x + 7, y + 23);
        value->setFont(QFont("monospace", 7));
        value->setDefaultTextColor(QColor(90, 100, 115));
        std::string summary;
        for (auto it = component.params.begin(); it != component.params.end(); ++it) {
            if (!summary.empty()) {
                summary += " ";
            }
            summary += it.key() + "=" + (it.value().is_string()
                ? it.value().get<std::string>() : it.value().dump());
        }
        value->setPlainText(QString::fromStdString(summary));
        addItem(value);
        value_labels_[component.id] = value;

        int left_index = 0;
        int right_index = 0;
        for (const auto& pin_name : used_pins[component.id]) {
            const bool right = is_right_pin(pin_name);
            const double px = right ? x + kBoxWidth : x;
            const double py = y + 42 + (right ? right_index++ : left_index++) * 11.0;
            anchors[component.id][pin_name] = QPointF(px, py);

            auto* pin = new QGraphicsEllipseItem(px - kPinRadius, py - kPinRadius,
                                                 2 * kPinRadius, 2 * kPinRadius);
            pin->setPen(QPen(QColor(40, 50, 65)));
            pin->setBrush(QBrush(right ? QColor(235, 150, 90) : QColor(130, 165, 200)));
            addItem(pin);
        }

        if (component.type == "led") {
            auto* led = new QGraphicsEllipseItem(x + kBoxWidth - 26, y + kBoxHeight - 24, 18, 18);
            led->setPen(QPen(QColor(30, 30, 30)));
            led->setBrush(QBrush(QColor(120, 120, 120)));
            addItem(led);
            led_visuals_[component.id] = led;
        }
    }

    // Cableado ortogonal: un tronco horizontal por red y bajadas a cada pin.
    for (std::size_t net_index = 0; net_index < circuit.nets.size(); ++net_index) {
        const auto& net = circuit.nets[net_index];
        NetVisual visual;
        std::vector<QPointF> points;
        for (const auto& pin : net.pins) {
            auto component_it = anchors.find(pin.component);
            if (component_it == anchors.end()) {
                continue;
            }
            auto pin_it = component_it->second.find(pin.pin);
            if (pin_it != component_it->second.end()) {
                points.push_back(pin_it->second);
            }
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
        const double trunk_y = min_y - 14.0 - static_cast<double>(net_index % 4) * 5.0;

        auto add_line = [&](double x1, double y1, double x2, double y2) {
            auto* line = new QGraphicsLineItem(x1, y1, x2, y2);
            line->setPen(QPen(kIdleWire, 1.6));
            line->setZValue(-1);
            addItem(line);
            visual.lines.push_back(line);
        };
        add_line(min_x - 8, trunk_y, max_x + 8, trunk_y);
        for (const auto& point : points) {
            add_line(point.x(), point.y(), point.x(), trunk_y);
        }
        net_visuals_[net.name] = std::move(visual);
    }

    QRectF bounds = itemsBoundingRect();
    bounds.adjust(-30, -30, 30, 30);
    setSceneRect(bounds);
}

void CircuitScene::clear_results() {
    for (const auto& [name, visual] : net_visuals_) {
        (void)name;
        for (auto* line : visual.lines) {
            line->setPen(QPen(kIdleWire, 1.6));
        }
    }
    for (auto& [id, led] : led_visuals_) {
        (void)id;
        led->setBrush(QBrush(QColor(120, 120, 120)));
    }
    for (auto& [id, label] : value_labels_) {
        (void)id;
        label->setPlainText(label->toPlainText().section('\n', 0, 0));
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
            auto led = led_visuals_.find(it.key());
            if (led == led_visuals_.end() || !it.value().contains("on")) {
                continue;
            }
            led->second->setBrush(it.value().at("on").get<bool>()
                ? QBrush(QColor(255, 70, 70)) : QBrush(QColor(120, 120, 120)));
        }
    }
}

}  // namespace freelectronics::gui
