// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include "freelectronic/circuit.hpp"
#include "freelectronic_gui/circuit_scene.hpp"
#include "freelectronic_gui/mcp_client.hpp"

#include <QMainWindow>

#include <memory>

class QGraphicsView;
class QPlainTextEdit;
class QLabel;

namespace freelectronic::gui {

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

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

}  // namespace freelectronic::gui
