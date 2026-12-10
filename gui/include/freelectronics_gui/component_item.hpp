// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include "freelectronics/circuit.hpp"

#include <QGraphicsObject>

#include <map>
#include <string>
#include <vector>

namespace freelectronics::gui {

enum class SymbolKind {
    Box,
    Resistor,
    Capacitor,
    Led,
    DcSource,
    LogicGate,
    Mcu,
    Ground,
};

SymbolKind symbol_kind_for_type(std::string_view type);

/// Item arrastrable ligado a un componente del Circuit.
class ComponentItem : public QGraphicsObject {
    Q_OBJECT

public:
    ComponentItem(Component component,
                  std::vector<std::string> pin_names,
                  QGraphicsItem* parent = nullptr);

    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

    const Component& component() const { return component_; }
    const std::string& component_id() const { return component_.id; }

    void set_component(const Component& component);
    void set_param_summary(const QString& summary);
    void set_led_on(bool on);

    /// Ancla de pin en coordenadas de escena.
    QPointF pin_scene_pos(const std::string& pin_name) const;

    /// Anclas locales (antes de rotation/transform).
    QPointF pin_local_pos(const std::string& pin_name) const;

    std::vector<std::string> pin_names() const { return pin_names_; }

    Component::Ui ui_from_pos() const;

signals:
    void moved(const QString& component_id);
    void rotate_requested(const QString& component_id);

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;

private:
    void rebuild_pin_layout();
    void draw_symbol(QPainter* painter) const;

    Component component_;
    std::vector<std::string> pin_names_;
    std::map<std::string, QPointF> pin_locals_;
    SymbolKind kind_ = SymbolKind::Box;
    QString summary_;
    bool led_on_ = false;
    qreal width_ = 120;
    qreal height_ = 72;
};

}  // namespace freelectronics::gui
