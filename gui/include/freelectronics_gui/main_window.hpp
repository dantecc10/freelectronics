// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include "freelectronics/circuit.hpp"
#include "freelectronics_gui/breadboard_scene.hpp"
#include "freelectronics_gui/circuit_scene.hpp"
#include "freelectronics_gui/mcp_client.hpp"
#include "freelectronics_gui/schematic_view.hpp"

#include <QMainWindow>

#include <memory>

class QPlainTextEdit;
class QLabel;
class QListWidget;
class QLineEdit;
class QUndoStack;
class QKeyEvent;

namespace freelectronics::gui {

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

    bool open_circuit_file(const QString& path);

    /// Usado por el stack de undo para restaurar un snapshot.
    void apply_circuit_snapshot(const Circuit& circuit);

protected:
    void keyPressEvent(QKeyEvent* event) override;

private slots:
    void open_circuit();
    void save_circuit();
    void save_circuit_as();
    void run_local();
    void connect_mcp();
    void run_via_mcp();
    void about();
    void zoom_fit();
    void zoom_reset();
    void show_schematic_view();
    void show_breadboard_view();
    void organize_schematic();
    void delete_selection();
    void add_from_palette();
    void on_circuit_modified();
    void on_selection_changed(const QString& component_id);
    void apply_inspector();

private:
    void log(const QString& message);
    void load_catalog();
    void populate_palette();
    void push_undo_snapshot(const Circuit& before, const QString& text);
    void update_window_title();
    bool write_circuit(const QString& path);
    void sync_circuit_from_schematic();
    void refresh_active_view();

    enum class CanvasView { Schematic, Breadboard };

    std::unique_ptr<Circuit> circuit_;
    CircuitScene* scene_ = nullptr;
    BreadboardScene* breadboard_scene_ = nullptr;
    SchematicView* view_ = nullptr;
    CanvasView canvas_view_ = CanvasView::Schematic;
    QPlainTextEdit* log_ = nullptr;
    QLabel* status_ = nullptr;
    QListWidget* palette_ = nullptr;
    QLineEdit* inspector_id_ = nullptr;
    QLineEdit* inspector_type_ = nullptr;
    QPlainTextEdit* inspector_params_ = nullptr;
    QUndoStack* undo_stack_ = nullptr;
    Json catalog_;
    QString current_path_;
    bool dirty_ = false;
    bool suppress_modified_ = false;
    McpClient mcp_;
};

}  // namespace freelectronics::gui
