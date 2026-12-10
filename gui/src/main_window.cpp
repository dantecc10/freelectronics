// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics_gui/main_window.hpp"

#include "freelectronics/netlist.hpp"
#include "freelectronics/spice_engine.hpp"

#include <QAction>
#include <QDockWidget>
#include <QFileDialog>
#include <QGraphicsView>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QStatusBar>
#include <QToolBar>
#include <QVBoxLayout>

#include <format>

namespace freelectronics::gui {

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("freelectronics"));
    resize(1100, 720);

    scene_ = new CircuitScene(this);
    view_ = new QGraphicsView(scene_, this);
    view_->setRenderHint(QPainter::Antialiasing);
    view_->setDragMode(QGraphicsView::RubberBandDrag);
    setCentralWidget(view_);

    auto* dock = new QDockWidget(QStringLiteral("Registro"), this);
    log_ = new QPlainTextEdit(dock);
    log_->setReadOnly(true);
    log_->setMaximumBlockCount(500);
    dock->setWidget(log_);
    addDockWidget(Qt::BottomDockWidgetArea, dock);

    status_ = new QLabel(QStringLiteral("Sin circuito"), this);
    statusBar()->addWidget(status_);

    auto* file_menu = menuBar()->addMenu(QStringLiteral("&Archivo"));
    auto* open_action = file_menu->addAction(QStringLiteral("&Abrir circuito..."));
    connect(open_action, &QAction::triggered, this, &MainWindow::open_circuit);
    auto* save_action = file_menu->addAction(QStringLiteral("&Guardar circuito como..."));
    connect(save_action, &QAction::triggered, this, &MainWindow::save_circuit);
    file_menu->addSeparator();
    file_menu->addAction(QStringLiteral("&Salir"), this, &QWidget::close);

    auto* sim_menu = menuBar()->addMenu(QStringLiteral("&Simulación"));
    auto* run_action = sim_menu->addAction(QStringLiteral("&Ejecutar (local)"));
    connect(run_action, &QAction::triggered, this, &MainWindow::run_local);
    auto* connect_action = sim_menu->addAction(QStringLiteral("&Conectar MCP..."));
    connect(connect_action, &QAction::triggered, this, &MainWindow::connect_mcp);
    auto* run_mcp_action = sim_menu->addAction(QStringLiteral("Ejecutar vía &MCP"));
    connect(run_mcp_action, &QAction::triggered, this, &MainWindow::run_via_mcp);

    auto* help_menu = menuBar()->addMenu(QStringLiteral("&Ayuda"));
    auto* about_action = help_menu->addAction(QStringLiteral("&Acerca de freelectronics"));
    connect(about_action, &QAction::triggered, this, &MainWindow::about);

    auto* toolbar = addToolBar(QStringLiteral("Principal"));
    toolbar->addAction(open_action);
    toolbar->addAction(save_action);
    toolbar->addSeparator();
    toolbar->addAction(run_action);
    toolbar->addAction(run_mcp_action);

    log(QStringLiteral("freelectronics listo. Abrir un .circuit.json para comenzar."));
}

void MainWindow::log(const QString& message) {
    log_->appendPlainText(message);
}

Circuit MainWindow::current_circuit() const {
    if (circuit_ != nullptr) {
        return *circuit_;
    }
    return Circuit{};
}

void MainWindow::open_circuit() {
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Abrir circuito"), QString(),
        QStringLiteral("Circuitos (*.circuit.json *.json);;Todos (*)"));
    if (path.isEmpty()) {
        return;
    }
    open_circuit_file(path);
}

bool MainWindow::open_circuit_file(const QString& path) {
    try {
        circuit_ = std::make_unique<Circuit>(Circuit::load(path.toStdString()));
        scene_->set_circuit(*circuit_);
        view_->fitInView(scene_->sceneRect(), Qt::KeepAspectRatio);
        status_->setText(path);
        log(QStringLiteral("Cargado: %1 (%2 componentes, %3 redes)")
                .arg(path)
                .arg(circuit_->components.size())
                .arg(circuit_->nets.size()));
        if (mcp_.is_running()) {
            QString error;
            mcp_.call_tool("project_load_or_create",
                           {{"path", path.toStdString()}, {"create_if_missing", false}}, &error);
            log(error.isEmpty() ? QStringLiteral("Circuito sincronizado con MCP")
                                : QStringLiteral("MCP: ") + error);
        }
        return true;
    } catch (const std::exception& e) {
        QMessageBox::warning(this, QStringLiteral("Error"), QString::fromStdString(e.what()));
        return false;
    }
}

void MainWindow::save_circuit() {
    if (circuit_ == nullptr) {
        QMessageBox::information(this, QStringLiteral("Aviso"),
                                 QStringLiteral("No hay ningún circuito cargado"));
        return;
    }
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Guardar circuito"), QStringLiteral("circuit.circuit.json"),
        QStringLiteral("Circuitos (*.circuit.json *.json)"));
    if (path.isEmpty()) {
        return;
    }
    try {
        circuit_->save(path.toStdString());
        log(QStringLiteral("Guardado: ") + path);
    } catch (const std::exception& e) {
        QMessageBox::warning(this, QStringLiteral("Error"), QString::fromStdString(e.what()));
    }
}

void MainWindow::run_local() {
    if (circuit_ == nullptr) {
        QMessageBox::information(this, QStringLiteral("Aviso"),
                                 QStringLiteral("Carga un circuito antes de simular"));
        return;
    }
    const auto errors = circuit_->validate();
    if (!errors.empty()) {
        QMessageBox::warning(this, QStringLiteral("Circuito inválido"),
                             QString::fromStdString(errors.front()));
        return;
    }
    const auto netlist = generate_netlist(*circuit_);
    if (!netlist.ok()) {
        QMessageBox::warning(this, QStringLiteral("Netlist inválida"),
                             QString::fromStdString(netlist.errors.front()));
        return;
    }

    SpiceEngine engine;
    SimulationResult result;
    std::string error;
    const double step = circuit_->sim_settings.step_us * 1e-6;
    if (!engine.run(netlist.deck, 0.01, step, &result, &error)) {
        QMessageBox::warning(this, QStringLiteral("Simulación fallida"),
                             QString::fromStdString(error));
        return;
    }
    scene_->apply_simulation(result, *circuit_);
    log(QString::fromStdString(std::format("Simulación local: {} muestras, t={:.6g}s",
                                           result.time().size(), result.final_time_s)));
}

void MainWindow::connect_mcp() {
    if (mcp_.is_running()) {
        mcp_.stop();
        log(QStringLiteral("Servidor MCP desconectado"));
        return;
    }
    const QString program = QFileDialog::getOpenFileName(
        this, QStringLiteral("Ruta a freelectronics-mcp"), QString(),
        QStringLiteral("Ejecutables (*);;Todos (*)"));
    if (program.isEmpty()) {
        return;
    }
    if (!mcp_.start(program)) {
        QMessageBox::warning(this, QStringLiteral("Error"),
                             QStringLiteral("No se pudo iniciar el servidor MCP"));
        return;
    }
    log(QStringLiteral("Conectado a freelectronics-mcp"));
}

void MainWindow::run_via_mcp() {
    if (!mcp_.is_running()) {
        QMessageBox::information(this, QStringLiteral("Aviso"),
                                 QStringLiteral("Conecta primero al servidor MCP"));
        return;
    }
    QString error;
    const auto summary = mcp_.call_tool("sim_run", {{"duration_ms", 10.0}}, &error);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Error MCP"), error);
        return;
    }
    const auto state = mcp_.read_resource("freelectronics://circuit/state", &error);
    if (!error.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Error MCP"), error);
        return;
    }
    scene_->apply_live_state(state);
    if (summary.contains("samples")) {
        log(QStringLiteral("Simulación MCP: %1 muestras").arg(summary.at("samples").get<unsigned>()));
    }
}

void MainWindow::about() {
    QMessageBox::about(this, QStringLiteral("Acerca de freelectronics"),
        QStringLiteral("freelectronics 0.1.0\n\n"
                       "Suite libre de simulación electrónica mixta (SPICE + MCU)\n"
                       "con servidor MCP integrado.\n\n"
                       "Licencia GPL-3.0-or-later\n"
                       "Copyright (C) 2026 Dante Castelán Carpinteyro"));
}

}  // namespace freelectronics::gui
