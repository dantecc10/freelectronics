// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronic_gui/circuit_scene.hpp"

#include "freelectronic/netlist.hpp"

#include <QBrush>
#include <QFont>
#include <QGraphicsEllipseItem>
#include <QGraphicsLineItem>
#include <QGraphicsRectItem>
#include <QGraphicsTextItem>
#include <QPen>

#include <algorithm>

namespace freelectronic::gui {
namespace {

constexpr double kBoxWidth = 140.0;
constexpr double kBoxHeight = 70.0;
constexpr qreal kPinRadius = 5.0;

QColor color_for_voltage(double voltage) {
    if (voltage >= 3.0) {
        return QColor(220, 60, 60);
    }
    if (voltage <= 0.5) {
        return QColor(70, 70, 80);
    }
    return QColor(235, 175, 60);
}

}  // namespace

CircuitScene::CircuitScene(QObject* parent) : QGraphicsScene(parent) {}

void CircuitScene::set_circuit(const Circuit& circuit) {
    clear();
    net_visuals_.clear();
    led_visuals_.clear();
    value_labels_.clear();
    circuit_ = circuit;

    std::map<std::string, std::map<std::string, QPointF>> anchors;

    for (const auto& component : circuit.components) {
        const double x = component.ui ? component.ui->x : 100;
        const double y = component.ui ? component.ui->y : 100;

        auto* box = new QGraphicsRectItem(x, y, kBoxWidth, kBoxHeight);
        box->setPen(QPen(QColor(40, 50, 60), 2));
        box->setBrush(QBrush(QColor(245, 248, 252)));
        addItem(box);

        auto* title = new QGraphicsTextItem(QString::fromStdString(component.id + "  " + component.type));
        title->setPos(x + 8, y + 4);
        title->setFont(QFont("monospace", 9, QFont::Bold));
        addItem(title);

        auto* value = new QGraphicsTextItem;
        value->setPos(x + 8, y + 22);
        value->setFont(QFont("monospace", 8));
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

        // Anclas de pines: se distribuyen por los lados izquierdo/derecho del bloque.
        auto& component_anchors = anchors[component.id];
        const int total = component.type.rfind("mcu.", 0) == 0 ? 10 : 2;
        for (int i = 0; i < total; ++i) {
            const double px = (i % 2 == 0) ? x : x + kBoxWidth;
            const double py = y + 18.0 + (i / 2) * 12.0;
            component_anchors[std::to_string(i + 1)] = QPointF(px, py);
        }
        for (const auto& [key, anchor] : component_anchors) {
            auto* pin = new QGraphicsEllipseItem(anchor.x() - kPinRadius, anchor.y() - kPinRadius,
                                                 2 * kPinRadius, 2 * kPinRadius);
            pin->setPen(QPen(QColor(30, 40, 50)));
            pin->setBrush(QBrush(QColor(180, 200, 220)));
            addItem(pin);
        }

        if (component.type == "led") {
            auto* led = new QGraphicsEllipseItem(x + kBoxWidth - 26, y + kBoxHeight - 26, 18, 18);
            led->setPen(QPen(QColor(20, 20, 20)));
            led->setBrush(QBrush(QColor(110, 110, 110)));
            addItem(led);
            led_visuals_[component.id] = led;
        }
    }

    for (const auto& net : circuit.nets) {
        NetVisual visual;
        for (std::size_t i = 1; i < net.pins.size(); ++i) {
            const auto& from = PinRef::parse(net.pins[i - 1].str());
            const auto& to = PinRef::parse(net.pins[i].str());
            if (!from || !to) {
                continue;
            }
            auto from_it = anchors.find(from->component);
            auto to_it = anchors.find(to->component);
            if (from_it == anchors.end() || to_it == anchors.end()) {
                continue;
            }
            // Los pines con nombre se mapean a anclas ordinales en orden de red.
            const auto pick = [&](const std::map<std::string, QPointF>& map,
                                  const PinRef& ref) -> QPointF {
                if (map.contains(ref.pin)) {
                    return map.at(ref.pin);
                }
                auto it = map.begin();
                std::advance(it, std::distance(map.begin(), map.lower_bound(ref.pin)));
                return it == map.end() ? QPointF(0, 0) : it->second;
            };
            const QPointF a = pick(from_it->second, *from);
            const QPointF b = pick(to_it->second, *to);
            auto* line = new QGraphicsLineItem(a.x(), a.y(), b.x(), b.y());
            line->setPen(QPen(QColor(70, 70, 80), 3));
            addItem(line);
            visual.lines.push_back(line);
        }
        net_visuals_[net.name] = std::move(visual);
    }

    QRectF bounds = itemsBoundingRect();
    bounds.adjust(-40, -40, 40, 40);
    setSceneRect(bounds);
}

void CircuitScene::clear_results() {
    for (const auto& [name, visual] : net_visuals_) {
        (void)name;
        for (auto* line : visual.lines) {
            line->setPen(QPen(QColor(70, 70, 80), 3));
        }
    }
    for (auto& [id, led] : led_visuals_) {
        (void)id;
        led->setBrush(QBrush(QColor(110, 110, 110)));
    }
    for (auto& [id, label] : value_labels_) {
        (void)id;
        label->setDefaultTextColor(QColor(0, 0, 0));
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
            line->setPen(QPen(color, 4));
        }
        auto label_it = value_labels_.find(net.pins.front().component);
        if (label_it != value_labels_.end()) {
            label_it->second->setPlainText(label_it->second->toPlainText() +
                                           QString("  %1=%2V").arg(QString::fromStdString(net.name))
                                               .arg(samples->back(), 0, 'f', 2));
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
            line->setPen(QPen(color, 4));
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
                ? QBrush(QColor(255, 70, 70)) : QBrush(QColor(110, 110, 110)));
        }
    }
}

}  // namespace freelectronic::gui
