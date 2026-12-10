// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics_gui/main_window.hpp"

#include "freelectronics/auto_layout.hpp"
#include "freelectronics/netlist.hpp"
#include "freelectronics/spice_engine.hpp"

#include <QAction>
#include <QDockWidget>
#include <QFileDialog>
#include <QFormLayout>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStatusBar>
#include <QToolBar>
#include <QUndoCommand>
#include <QUndoStack>
#include <QVBoxLayout>
#include <QWidget>

#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>

namespace freelectronics::gui {
namespace {

class CircuitSnapshotCommand : public QUndoCommand {
public:
    CircuitSnapshotCommand(MainWindow* window, Circuit before, Circuit after, const QString& text)
        : QUndoCommand(text),
          window_(window),
          before_(std::move(before)),
          after_(std::move(after)) {}

    void undo() override { window_->apply_circuit_snapshot(before_); }
    void redo() override { window_->apply_circuit_snapshot(after_); }

private:
    MainWindow* window_;
    Circuit before_;
    Circuit after_;
};

Json load_catalog_json() {
    std::vector<std::filesystem::path> candidates;
    if (const char* env = std::getenv("FREELECTRONICS_CATALOG_PATH")) {
        candidates.emplace_back(env);
    }
#ifdef FREELECTRONICS_CATALOG_PATH
    candidates.emplace_back(FREELECTRONICS_CATALOG_PATH);
#endif
    candidates.emplace_back("library/catalog.json");
    candidates.emplace_back("../library/catalog.json");
    candidates.emplace_back("/usr/share/freelectronics/catalog.json");
    for (const auto& path : candidates) {
        if (path.empty() || !std::filesystem::exists(path)) {
            continue;
        }
        std::ifstream input(path);
        if (!input) {
            continue;
        }
        try {
            Json catalog;
            input >> catalog;
            if (catalog.contains("components")) {
                return catalog;
            }
        } catch (const Json::exception&) {
            continue;
        }
    }
    return Json{{"components", Json::object()}};
}

}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("freelectronics"));
    resize(1280, 800);

    undo_stack_ = new QUndoStack(this);

    scene_ = new CircuitScene(this);
    breadboard_scene_ = new BreadboardScene(this);
    view_ = new SchematicView(this);
    view_->setScene(scene_);
    setCentralWidget(view_);

    load_catalog();
    scene_->set_catalog(catalog_);

    auto* log_dock = new QDockWidget(QStringLiteral("Registro"), this);
    log_ = new QPlainTextEdit(log_dock);
    log_->setReadOnly(true);
    log_->setMaximumBlockCount(500);
    log_dock->setWidget(log_);
    addDockWidget(Qt::BottomDockWidgetArea, log_dock);

    auto* palette_dock = new QDockWidget(QStringLiteral("Paleta"), this);
    auto* palette_host = new QWidget(palette_dock);
    auto* palette_layout = new QVBoxLayout(palette_host);
    palette_ = new QListWidget(palette_host);
    auto* add_button = new QPushButton(QStringLiteral("Añadir al lienzo"), palette_host);
    palette_layout->addWidget(palette_);
    palette_layout->addWidget(add_button);
    palette_dock->setWidget(palette_host);
    addDockWidget(Qt::LeftDockWidgetArea, palette_dock);
    populate_palette();
    connect(add_button, &QPushButton::clicked, this, &MainWindow::add_from_palette);
    connect(palette_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem*) {
        add_from_palette();
    });

    auto* inspector_dock = new QDockWidget(QStringLiteral("Inspector"), this);
    auto* inspector_host = new QWidget(inspector_dock);
    auto* form = new QFormLayout(inspector_host);
    inspector_id_ = new QLineEdit(inspector_host);
    inspector_id_->setReadOnly(true);
    inspector_type_ = new QLineEdit(inspector_host);
    inspector_type_->setReadOnly(true);
    inspector_params_ = new QPlainTextEdit(inspector_host);
    inspector_params_->setPlaceholderText(QStringLiteral("{ \"ohms\": 1000 }"));
    auto* apply_params = new QPushButton(QStringLiteral("Aplicar params"), inspector_host);
    form->addRow(QStringLiteral("id"), inspector_id_);
    form->addRow(QStringLiteral("type"), inspector_type_);
    form->addRow(QStringLiteral("params"), inspector_params_);
    form->addRow(apply_params);
    inspector_dock->setWidget(inspector_host);
    addDockWidget(Qt::RightDockWidgetArea, inspector_dock);
    connect(apply_params, &QPushButton::clicked, this, &MainWindow::apply_inspector);

    status_ = new QLabel(QStringLiteral("Sin circuito"), this);
    statusBar()->addWidget(status_);

    auto* file_menu = menuBar()->addMenu(QStringLiteral("&Archivo"));
    auto* open_action = file_menu->addAction(QStringLiteral("&Abrir circuito..."));
    open_action->setShortcut(QKeySequence::Open);
    connect(open_action, &QAction::triggered, this, &MainWindow::open_circuit);
    auto* save_action = file_menu->addAction(QStringLiteral("&Guardar"));
    save_action->setShortcut(QKeySequence::Save);
    connect(save_action, &QAction::triggered, this, &MainWindow::save_circuit);
    auto* save_as_action = file_menu->addAction(QStringLiteral("Guardar &como..."));
    connect(save_as_action, &QAction::triggered, this, &MainWindow::save_circuit_as);
    file_menu->addSeparator();
    file_menu->addAction(QStringLiteral("&Salir"), this, &QWidget::close);

    auto* edit_menu = menuBar()->addMenu(QStringLiteral("&Editar"));
    auto* undo_action = undo_stack_->createUndoAction(this, QStringLiteral("Deshacer"));
    undo_action->setShortcut(QKeySequence::Undo);
    auto* redo_action = undo_stack_->createRedoAction(this, QStringLiteral("Rehacer"));
    redo_action->setShortcut(QKeySequence::Redo);
    edit_menu->addAction(undo_action);
    edit_menu->addAction(redo_action);
    edit_menu->addSeparator();
    auto* delete_action = edit_menu->addAction(QStringLiteral("&Eliminar selección"));
    delete_action->setShortcut(QKeySequence::Delete);
    connect(delete_action, &QAction::triggered, this, &MainWindow::delete_selection);
    auto* organize_action = edit_menu->addAction(QStringLiteral("&Organizar esquemático"));
    connect(organize_action, &QAction::triggered, this, &MainWindow::organize_schematic);

    auto* view_menu = menuBar()->addMenu(QStringLiteral("&Vista"));
    auto* schematic_action = view_menu->addAction(QStringLiteral("&Esquemático"));
    schematic_action->setShortcut(QKeySequence(QStringLiteral("Ctrl+1")));
    connect(schematic_action, &QAction::triggered, this, &MainWindow::show_schematic_view);
    auto* breadboard_action = view_menu->addAction(QStringLiteral("&Protoboard"));
    breadboard_action->setShortcut(QKeySequence(QStringLiteral("Ctrl+2")));
    connect(breadboard_action, &QAction::triggered, this, &MainWindow::show_breadboard_view);
    view_menu->addSeparator();
    auto* fit_action = view_menu->addAction(QStringLiteral("A&justar a ventana"));
    connect(fit_action, &QAction::triggered, this, &MainWindow::zoom_fit);
    auto* reset_zoom = view_menu->addAction(QStringLiteral("Zoom &100%"));
    connect(reset_zoom, &QAction::triggered, this, &MainWindow::zoom_reset);

    auto* sim_menu = menuBar()->addMenu(QStringLiteral("&Simulación"));
    auto* run_action = sim_menu->addAction(QStringLiteral("&Ejecutar (local)"));
    connect(run_action, &QAction::triggered, this, &MainWindow::run_local);
    auto* connect_action = sim_menu->addAction(QStringLiteral("&Conectar MCP..."));
    connect(connect_action, &QAction::triggered, this, &MainWindow::connect_mcp);
    auto* run_mcp_action = sim_menu->addAction(QStringLiteral("Ejecutar vía &MCP"));
    connect(run_mcp_action, &QAction::triggered, this, &MainWindow::run_via_mcp);

    auto* help_menu = menuBar()->addMenu(QStringLiteral("&Ayuda"));
    connect(help_menu->addAction(QStringLiteral("&Acerca de freelectronics")), &QAction::triggered,
            this, &MainWindow::about);

    auto* toolbar = addToolBar(QStringLiteral("Principal"));
    toolbar->addAction(open_action);
    toolbar->addAction(save_action);
    toolbar->addSeparator();
    toolbar->addAction(undo_action);
    toolbar->addAction(redo_action);
    toolbar->addSeparator();
    toolbar->addAction(organize_action);
    toolbar->addAction(schematic_action);
    toolbar->addAction(breadboard_action);
    toolbar->addAction(fit_action);
    toolbar->addSeparator();
    toolbar->addAction(run_action);

    connect(scene_, &CircuitScene::circuit_modified, this, &MainWindow::on_circuit_modified);
    connect(scene_, &CircuitScene::selection_component_changed, this,
            &MainWindow::on_selection_changed);

    log(QStringLiteral("freelectronics listo. Abrir un .circuit.json para comenzar."));
    log(QStringLiteral("Navegación: rueda=zoom, medio/Space+arrastre=pan, doble clic=rotar."));
    log(QStringLiteral("Vistas: Ctrl+1 esquemático · Ctrl+2 protoboard (piezas Fritzing)."));
}

void MainWindow::load_catalog() {
    catalog_ = load_catalog_json();
}

void MainWindow::populate_palette() {
    palette_->clear();
    if (!catalog_.contains("components")) {
        return;
    }
    for (auto it = catalog_.at("components").begin(); it != catalog_.at("components").end(); ++it) {
        palette_->addItem(QString::fromStdString(it.key()));
    }
    palette_->sortItems();
}

void MainWindow::log(const QString& message) {
    log_->appendPlainText(message);
}

void MainWindow::update_window_title() {
    QString title = QStringLiteral("freelectronics");
    if (!current_path_.isEmpty()) {
        title += QStringLiteral(" — ") + current_path_;
    }
    if (dirty_) {
        title += QStringLiteral(" *");
    }
    setWindowTitle(title);
}

void MainWindow::sync_circuit_from_schematic() {
    if (circuit_ != nullptr) {
        *circuit_ = scene_->circuit();
    }
}

void MainWindow::refresh_active_view() {
    if (circuit_ == nullptr) {
        return;
    }
    if (canvas_view_ == CanvasView::Breadboard) {
        breadboard_scene_->set_circuit(*circuit_);
        view_->setScene(breadboard_scene_);
    } else {
        suppress_modified_ = true;
        scene_->set_circuit(*circuit_);
        suppress_modified_ = false;
        view_->setScene(scene_);
    }
    view_->zoom_fit();
}

void MainWindow::show_schematic_view() {
    if (canvas_view_ == CanvasView::Schematic) {
        return;
    }
    canvas_view_ = CanvasView::Schematic;
    refresh_active_view();
    status_->setText(status_->text().section(QStringLiteral(" · "), 0, 0) +
                     QStringLiteral(" · Esquemático"));
    log(QStringLiteral("Vista: esquemático"));
}

void MainWindow::show_breadboard_view() {
    sync_circuit_from_schematic();
    canvas_view_ = CanvasView::Breadboard;
    refresh_active_view();
    log(QStringLiteral("Vista: protoboard (gráfica)"));
}

void MainWindow::apply_circuit_snapshot(const Circuit& circuit) {
    suppress_modified_ = true;
    circuit_ = std::make_unique<Circuit>(circuit);
    scene_->set_circuit(*circuit_);
    if (canvas_view_ == CanvasView::Breadboard) {
        breadboard_scene_->set_circuit(*circuit_);
        view_->setScene(breadboard_scene_);
    }
    dirty_ = true;
    update_window_title();
    suppress_modified_ = false;
}

void MainWindow::push_undo_snapshot(const Circuit& before, const QString& text) {
    if (circuit_ == nullptr || suppress_modified_) {
        return;
    }
    undo_stack_->push(new CircuitSnapshotCommand(this, before, *circuit_, text));
}

void MainWindow::on_circuit_modified() {
    if (suppress_modified_ || circuit_ == nullptr) {
        return;
    }
    const Circuit before = *circuit_;
    *circuit_ = scene_->circuit();
    if (before.to_json() != circuit_->to_json()) {
        undo_stack_->push(new CircuitSnapshotCommand(this, before, *circuit_,
                                                     QStringLiteral("Editar esquemático")));
    }
    dirty_ = true;
    update_window_title();
}

void MainWindow::on_selection_changed(const QString& component_id) {
    inspector_id_->clear();
    inspector_type_->clear();
    inspector_params_->clear();
    if (circuit_ == nullptr || component_id.isEmpty()) {
        return;
    }
    const auto* component = circuit_->find_component(component_id.toStdString());
    if (component == nullptr) {
        return;
    }
    inspector_id_->setText(QString::fromStdString(component->id));
    inspector_type_->setText(QString::fromStdString(component->type));
    inspector_params_->setPlainText(QString::fromStdString(component->params.dump(2)));
}

void MainWindow::apply_inspector() {
    if (circuit_ == nullptr || inspector_id_->text().isEmpty()) {
        return;
    }
    try {
        const Json params = Json::parse(inspector_params_->toPlainText().toStdString());
        Circuit next = scene_->circuit();
        for (auto& component : next.components) {
            if (component.id == inspector_id_->text().toStdString()) {
                component.params = params;
                break;
            }
        }
        const Circuit before = *circuit_;
        suppress_modified_ = true;
        circuit_ = std::make_unique<Circuit>(next);
        scene_->set_circuit(*circuit_);
        suppress_modified_ = false;
        push_undo_snapshot(before, QStringLiteral("Editar parámetros"));
        dirty_ = true;
        update_window_title();
    } catch (const std::exception& e) {
        QMessageBox::warning(this, QStringLiteral("Params inválidos"),
                             QString::fromStdString(e.what()));
    }
}

void MainWindow::open_circuit() {
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Abrir circuito"), QString(),
        QStringLiteral("Circuitos (*.circuit.json *.json);;Todos (*)"));
    if (!path.isEmpty()) {
        open_circuit_file(path);
    }
}

bool MainWindow::open_circuit_file(const QString& path) {
    try {
        circuit_ = std::make_unique<Circuit>(Circuit::load(path.toStdString()));
        suppress_modified_ = true;
        scene_->set_circuit(*circuit_);
        breadboard_scene_->set_circuit(*circuit_);
        suppress_modified_ = false;
        refresh_active_view();
        current_path_ = path;
        dirty_ = false;
        undo_stack_->clear();
        update_window_title();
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

bool MainWindow::write_circuit(const QString& path) {
    if (circuit_ == nullptr) {
        return false;
    }
    *circuit_ = scene_->circuit();
    circuit_->save(path.toStdString());
    current_path_ = path;
    dirty_ = false;
    update_window_title();
    log(QStringLiteral("Guardado: ") + path);
    return true;
}

void MainWindow::save_circuit() {
    if (circuit_ == nullptr) {
        QMessageBox::information(this, QStringLiteral("Aviso"),
                                 QStringLiteral("No hay ningún circuito cargado"));
        return;
    }
    if (current_path_.isEmpty()) {
        save_circuit_as();
        return;
    }
    try {
        write_circuit(current_path_);
    } catch (const std::exception& e) {
        QMessageBox::warning(this, QStringLiteral("Error"), QString::fromStdString(e.what()));
    }
}

void MainWindow::save_circuit_as() {
    if (circuit_ == nullptr) {
        QMessageBox::information(this, QStringLiteral("Aviso"),
                                 QStringLiteral("No hay ningún circuito cargado"));
        return;
    }
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Guardar circuito"),
        current_path_.isEmpty() ? QStringLiteral("circuit.circuit.json") : current_path_,
        QStringLiteral("Circuitos (*.circuit.json *.json)"));
    if (path.isEmpty()) {
        return;
    }
    try {
        write_circuit(path);
    } catch (const std::exception& e) {
        QMessageBox::warning(this, QStringLiteral("Error"), QString::fromStdString(e.what()));
    }
}

void MainWindow::zoom_fit() {
    view_->zoom_fit();
}

void MainWindow::zoom_reset() {
    view_->zoom_reset();
}

void MainWindow::organize_schematic() {
    if (circuit_ == nullptr) {
        return;
    }
    sync_circuit_from_schematic();
    const Circuit before = *circuit_;
    Circuit next = before;
    apply_auto_layout(next);
    suppress_modified_ = true;
    circuit_ = std::make_unique<Circuit>(next);
    scene_->set_circuit(*circuit_);
    breadboard_scene_->set_circuit(*circuit_);
    suppress_modified_ = false;
    push_undo_snapshot(before, QStringLiteral("Organizar esquemático"));
    dirty_ = true;
    update_window_title();
    refresh_active_view();
    log(QStringLiteral("Esquemático reorganizado por profundidad de red."));
}

void MainWindow::delete_selection() {
    if (circuit_ == nullptr) {
        return;
    }
    scene_->delete_selected_components();
}

void MainWindow::add_from_palette() {
    if (circuit_ == nullptr) {
        suppress_modified_ = true;
        circuit_ = std::make_unique<Circuit>();
        scene_->set_circuit(*circuit_);
        suppress_modified_ = false;
    }
    const auto* item = palette_->currentItem();
    if (item == nullptr) {
        QMessageBox::information(this, QStringLiteral("Paleta"),
                                 QStringLiteral("Selecciona un tipo de componente"));
        return;
    }
    const QPointF center = view_->mapToScene(view_->viewport()->rect().center());
    scene_->add_component(item->text().toStdString(), center);
}

void MainWindow::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
        delete_selection();
        event->accept();
        return;
    }
    QMainWindow::keyPressEvent(event);
}

void MainWindow::run_local() {
    if (circuit_ == nullptr) {
        QMessageBox::information(this, QStringLiteral("Aviso"),
                                 QStringLiteral("Carga un circuito antes de simular"));
        return;
    }
    *circuit_ = scene_->circuit();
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
    breadboard_scene_->apply_simulation(result, *circuit_);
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
    breadboard_scene_->apply_live_state(state);
    if (summary.contains("samples")) {
        log(QStringLiteral("Simulación MCP: %1 muestras")
                .arg(summary.at("samples").get<unsigned>()));
    }
}

void MainWindow::about() {
    QMessageBox::about(
        this, QStringLiteral("Acerca de freelectronics"),
        QStringLiteral("freelectronics 0.1.0\n\n"
                       "Suite libre de simulación electrónica mixta (SPICE + MCU)\n"
                       "con servidor MCP e editor esquemático.\n\n"
                       "Licencia GPL-3.0-or-later\n"
                       "Copyright (C) 2026 Dante Castelán Carpinteyro\n\n"
                       "Piezas breadboard (prep.): CC BY-SA 3.0 Fritzing — ver "
                       "library/breadboard/ATTRIBUTION.md"));
}

}  // namespace freelectronics::gui
