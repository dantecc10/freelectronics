// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include <QGraphicsView>

namespace freelectronics::gui {

/// Vista esquemática con zoom anclado al cursor y pan (botón medio / Space).
class SchematicView : public QGraphicsView {
    Q_OBJECT

public:
    explicit SchematicView(QWidget* parent = nullptr);

    void zoom_fit();
    void zoom_reset();

protected:
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;

private:
    void set_panning(bool enabled);

    bool space_held_ = false;
    bool panning_ = false;
    QPoint last_pan_pos_;
    QGraphicsView::DragMode saved_drag_mode_ = RubberBandDrag;
};

}  // namespace freelectronics::gui
