// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include "freelectronics/circuit.hpp"
#include "freelectronics_gui/circuit_scene.hpp"
#include "freelectronics_gui/mcp_client.hpp"

#include <QMainWindow>

#include <memory>

class QGraphicsView;
class QPlainTextEdit;
class QLabel;

namespace freelectronics::gui {

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

    /// Abre un circuito al arrancar (útil para `freelectronics-gui archivo.circuit.json`).
    bool open_circuit_file(const QString& path);

private slots:
    void open_circuit();
    void save_circuit();
    void run_local();
    void connect_mcp();
    void run_via_mcp();
    void about();

private:
    void log(const QString& message);
    Circuit current_circuit() const;

    std::unique_ptr<Circuit> circuit_;
    CircuitScene* scene_ = nullptr;
    QGraphicsView* view_ = nullptr;
    QPlainTextEdit* log_ = nullptr;
    QLabel* status_ = nullptr;
    McpClient mcp_;
};

}  // namespace freelectronics::gui
