// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics_mcp/server.hpp"

#include "freelectronics/coordinator.hpp"
#include "freelectronics/digital_engine.hpp"
#include "freelectronics/mixed_coordinator.hpp"
#include "freelectronics/netlist.hpp"
#include "freelectronics/spice_engine.hpp"
#include "freelectronics_mcp/catalog.hpp"

#ifdef FREELECTRONICS_HAVE_SIMAVR
    #include "freelectronics_mcu/simavr_mcu.hpp"
#endif

#include <algorithm>
#include <cmath>
#include <format>
#include <map>
#include <memory>
#include <numeric>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace freelectronics::mcp {
namespace {

Json text_content(const std::string& text, bool is_error = false) {
    Json result = {{"content", Json::array({{{"type", "text"}, {"text", text}}})}};
    if (is_error) {
        result["isError"] = true;
    }
    return result;
}

Json tool_result(const Json& value) {
    return text_content(value.dump(2));
}

Json tool_error(const std::string& message) {
    return text_content(message, true);
}

Json rpc_error(const Json& id, int code, const std::string& message) {
    return {{"jsonrpc", "2.0"}, {"id", id},
            {"error", {{"code", code}, {"message", message}}}};
}

std::string require_string(const Json& args, const char* key) {
    if (!args.is_object() || !args.contains(key) || !args.at(key).is_string() ||
        args.at(key).get<std::string>().empty()) {
        throw std::invalid_argument(std::string("falta el argumento string '") + key + "'");
    }
    return args.at(key).get<std::string>();
}

double optional_number(const Json& args, const char* key, double fallback) {
    if (args.is_object() && args.contains(key) && args.at(key).is_number()) {
        return args.at(key).get<double>();
    }
    return fallback;
}

bool optional_bool(const Json& args, const char* key, bool fallback) {
    if (args.is_object() && args.contains(key) && args.at(key).is_boolean()) {
        return args.at(key).get<bool>();
    }
    return fallback;
}

std::vector<PinRef> parse_pins(const Json& args) {
    std::vector<PinRef> pins;
    if (!args.contains("pins") || !args.at("pins").is_array()) {
        throw std::invalid_argument("'pins' debe ser un array de strings 'COMP.PIN'");
    }
    for (const auto& item : args.at("pins")) {
        if (!item.is_string()) {
            throw std::invalid_argument("cada pin debe ser un string 'COMP.PIN'");
        }
        const auto pin = PinRef::parse(item.get<std::string>());
        if (!pin) {
            throw std::invalid_argument("pin inválido: '" + item.get<std::string>() + "'");
        }
        pins.push_back(*pin);
    }
    return pins;
}

bool looks_like_current(const std::string& name) {
    return name.find("#branch") != std::string::npos ||
           name.rfind("i(", 0) == 0 ||
           name.find("[i]") != std::string::npos;
}

void erase_pin_from_all_nets(Circuit& circuit, const PinRef& pin) {
    for (auto& net : circuit.nets) {
        net.pins.erase(std::remove(net.pins.begin(), net.pins.end(), pin), net.pins.end());
    }
}

void drop_empty_nets(Circuit& circuit) {
    circuit.nets.erase(
        std::remove_if(circuit.nets.begin(), circuit.nets.end(),
                       [](const Net& net) { return net.pins.empty(); }),
        circuit.nets.end());
}

Json tools_schema() {
    return Json::array({
        {{"name", "project_load_or_create"},
         {"description", "Carga o inicializa un archivo .circuit.json en memoria."},
         {"inputSchema", {{"type", "object"},
                          {"properties", {
                              {"path", {{"type", "string"}, {"description", "Ruta al .circuit.json"}}},
                              {"create_if_missing", {{"type", "boolean"}, {"default", true}}},
                          }},
                          {"required", Json::array({"path"})}}}},

        {{"name", "component_upsert"},
         {"description", "Crea o actualiza un componente validando contra el catálogo. Si ui se omite, asigna coordenadas libres."},
         {"inputSchema", {{"type", "object"},
                          {"properties", {
                              {"id", {{"type", "string"}}},
                              {"type", {{"type", "string"}}},
                              {"params", {{"type", "object"}}},
                              {"ui", {{"type", "object"}}},
                          }},
                          {"required", Json::array({"id", "type"})}}}},

        {{"name", "net_connect"},
         {"description", "Asocia una lista de pines ('COMP.PIN') a una red eléctrica."},
         {"inputSchema", {{"type", "object"},
                          {"properties", {
                              {"net_name", {{"type", "string"}}},
                              {"pins", {{"type", "array"}, {"items", {{"type", "string"}}}}},
                          }},
                          {"required", Json::array({"net_name", "pins"})}}}},

        {{"name", "net_disconnect"},
         {"description", "Desconecta pines de sus redes sin eliminar los componentes."},
         {"inputSchema", {{"type", "object"},
                          {"properties", {
                              {"pins", {{"type", "array"}, {"items", {{"type", "string"}}}}},
                          }},
                          {"required", Json::array({"pins"})}}}},

        {{"name", "mcu_flash"},
         {"description", "Registra un firmware .hex/.elf en el microcontrolador indicado."},
         {"inputSchema", {{"type", "object"},
                          {"properties", {
                              {"component_id", {{"type", "string"}}},
                              {"firmware_path", {{"type", "string"}}},
                          }},
                          {"required", Json::array({"component_id", "firmware_path"})}}}},

        {{"name", "sim_run"},
         {"description", "Ejecuta la co-simulación mixta por el tiempo solicitado."},
         {"inputSchema", {{"type", "object"},
                          {"properties", {
                              {"duration_ms", {{"type", "number"}, {"default", 10.0}}},
                              {"stop_on_breakpoint", {{"type", "boolean"}, {"default", false}}},
                          }},
                          {"required", Json::array()}}}},

        {{"name", "probe_read"},
         {"description", "Métricas y muestras de un nodo o pin (min_v, max_v, avg_v, frequency_hz, duty_cycle, logic_state)."},
         {"inputSchema", {{"type", "object"},
                          {"properties", {
                              {"target", {{"type", "string"}}},
                              {"window_ms", {{"type", "number"}, {"default", 0.0}}},
                          }},
                          {"required", Json::array({"target"})}}}},
    });
}

Json resources_schema() {
    return Json::array({
        {{"uri", "freelectronics://circuit/state"},
         {"name", "Estado del circuito"},
         {"description", "Circuito actual enriquecido con estados eléctricos en vivo."},
         {"mimeType", "application/json"}},
        {{"uri", "freelectronics://catalog/components"},
         {"name", "Catálogo de componentes"},
         {"description", "Esquema de componentes soportados, pines y parámetros válidos."},
         {"mimeType", "application/json"}},
    });
}

}  // namespace

Server::Server() = default;

Json Server::handle(const Json& request) {
    try {
        if (!request.is_object() || !request.contains("jsonrpc") ||
            request.at("jsonrpc") != "2.0" || !request.contains("method") ||
            !request.at("method").is_string()) {
            return rpc_error(request.contains("id") ? request.at("id") : Json(nullptr),
                             -32600, "petición JSON-RPC 2.0 inválida");
        }

        const std::string method = request.at("method").get<std::string>();
        const bool notification = !request.contains("id");
        const Json id = notification ? Json(nullptr) : request.at("id");
        const Json params = request.value("params", Json::object());

        if (method == "notifications/initialized") {
            return Json(nullptr);
        }
        if (method == "ping") {
            return notification ? Json(nullptr) : Json::object();
        }
        if (method == "initialize") {
            return {{"jsonrpc", "2.0"}, {"id", id},
                    {"result", {
                        {"protocolVersion", protocol_version},
                        {"capabilities", {{"tools", {{"listChanged", false}}},
                                          {"resources", {{"subscribe", false}, {"listChanged", false}}}}},
                        {"serverInfo", {{"name", "freelectronics-mcp"}, {"version", "0.1.0"}}},
                    }}};
        }
        if (method == "tools/list") {
            return {{"jsonrpc", "2.0"}, {"id", id}, {"result", {{"tools", tools_schema()}}}};
        }
        if (method == "resources/list") {
            return {{"jsonrpc", "2.0"}, {"id", id}, {"result", {{"resources", resources_schema()}}}};
        }
        if (method == "prompts/list") {
            return {{"jsonrpc", "2.0"}, {"id", id}, {"result", {{"prompts", Json::array()}}}};
        }
        if (method == "tools/call") {
            const std::string name = require_string(params, "name");
            const Json arguments = params.value("arguments", Json::object());
            Json response = call_tool(name, arguments);
            if (notification) {
                return Json(nullptr);
            }
            return {{"jsonrpc", "2.0"}, {"id", id}, {"result", std::move(response)}};
        }
        if (method == "resources/read") {
            const std::string uri = require_string(params, "uri");
            Json response = read_resource(uri);
            if (notification) {
                return Json(nullptr);
            }
            return {{"jsonrpc", "2.0"}, {"id", id}, {"result", std::move(response)}};
        }

        return rpc_error(id, -32601, "método no encontrado: '" + method + "'");
    } catch (const std::exception& e) {
        const Json id = request.is_object() && request.contains("id") ? request.at("id") : Json(nullptr);
        return rpc_error(id, -32602, e.what());
    }
}

Json Server::call_tool(const std::string& name, const Json& args) {
    if (name == "project_load_or_create") {
        return tool_project_load_or_create(args);
    }
    if (name == "component_upsert") {
        return tool_component_upsert(args);
    }
    if (name == "net_connect") {
        return tool_net_connect(args);
    }
    if (name == "net_disconnect") {
        return tool_net_disconnect(args);
    }
    if (name == "mcu_flash") {
        return tool_mcu_flash(args);
    }
    if (name == "sim_run") {
        return tool_sim_run(args);
    }
    if (name == "probe_read") {
        return tool_probe_read(args);
    }
    return tool_error("tool desconocida: '" + name + "'");
}

Json Server::tool_project_load_or_create(const Json& args) {
    const std::filesystem::path path(require_string(args, "path"));
    const bool create = optional_bool(args, "create_if_missing", true);
    bool created = false;

    if (std::filesystem::exists(path)) {
        try {
            session_.circuit = Circuit::load(path);
        } catch (const std::exception& e) {
            return tool_error(std::string("no se pudo cargar el circuito: ") + e.what());
        }
    } else if (create) {
        Circuit circuit;
        circuit.name = path.stem().string();
        if (path.has_parent_path()) {
            std::filesystem::create_directories(path.parent_path());
        }
        try {
            circuit.save(path);
        } catch (const std::exception& e) {
            return tool_error(std::string("no se pudo crear el circuito: ") + e.what());
        }
        session_.circuit = std::move(circuit);
        created = true;
    } else {
        return tool_error("el archivo no existe y create_if_missing es false: " + path.string());
    }

    const auto errors = session_.circuit.validate();
    if (!errors.empty()) {
        return tool_error("circuito inválido: " + errors.front());
    }
    session_.project_path = path;
    session_.has_project = true;
    session_.flashed_firmware.clear();
    session_.reset_simulation();

    return tool_result({{"path", path.string()},
                        {"created", created},
                        {"name", session_.circuit.name},
                        {"components", session_.circuit.components.size()},
                        {"nets", session_.circuit.nets.size()}});
}

Json Server::tool_component_upsert(const Json& args) {
    const std::string id = require_string(args, "id");
    const std::string type = require_string(args, "type");
    Json params = args.value("params", Json::object());
    if (!params.is_object()) {
        return tool_error("'params' debe ser un object");
    }

    for (const auto& error : validate_params(type, params)) {
        return tool_error(error);
    }

    bool created = false;
    Component* component = nullptr;
    for (auto& existing : session_.circuit.components) {
        if (existing.id == id) {
            component = &existing;
            break;
        }
    }
    if (component == nullptr) {
        session_.circuit.components.push_back(Component{});
        component = &session_.circuit.components.back();
        component->id = id;
        const std::size_t index = session_.circuit.components.size() - 1;
        component->ui = Component::Ui{100 + static_cast<int>(index % 4) * 200,
                                      100 + static_cast<int>(index / 4) * 160, 0};
        created = true;
    }

    component->type = type;
    component->params = std::move(params);
    if (args.contains("ui")) {
        if (!args.at("ui").is_object()) {
            return tool_error("'ui' debe ser un object");
        }
        const Json& ui = args.at("ui");
        Component::Ui current = component->ui.value_or(Component::Ui{});
        current.x = ui.value("x", current.x);
        current.y = ui.value("y", current.y);
        current.rotation = ui.value("rotation", current.rotation);
        component->ui = current;
    }

    session_.has_project = true;
    if (session_.project_path.empty()) {
        session_.project_path = "circuit.circuit.json";
    }
    session_.reset_simulation();

    return tool_result({{"id", id}, {"type", type}, {"created", created},
                        {"x", component->ui->x}, {"y", component->ui->y}});
}

Json Server::tool_net_connect(const Json& args) {
    const std::string net_name = require_string(args, "net_name");
    std::vector<PinRef> pins;
    try {
        pins = parse_pins(args);
    } catch (const std::exception& e) {
        return tool_error(e.what());
    }

    for (const auto& pin : pins) {
        if (session_.circuit.find_component(pin.component) == nullptr) {
            return tool_error("componente inexistente: '" + pin.component + "'");
        }
    }

    for (const auto& pin : pins) {
        erase_pin_from_all_nets(session_.circuit, pin);
    }
    drop_empty_nets(session_.circuit);

    Net* target = nullptr;
    for (auto& net : session_.circuit.nets) {
        if (net.name == net_name) {
            target = &net;
            break;
        }
    }
    if (target == nullptr) {
        session_.circuit.nets.push_back(Net{net_name, {}});
        target = &session_.circuit.nets.back();
    }
    for (const auto& pin : pins) {
        if (std::find(target->pins.begin(), target->pins.end(), pin) == target->pins.end()) {
            target->pins.push_back(pin);
        }
    }

    session_.reset_simulation();
    return tool_result({{"net", net_name}, {"pins", pins.size()},
                        {"total_nets", session_.circuit.nets.size()}});
}

Json Server::tool_net_disconnect(const Json& args) {
    std::vector<PinRef> pins;
    try {
        pins = parse_pins(args);
    } catch (const std::exception& e) {
        return tool_error(e.what());
    }

    std::size_t removed = 0;
    for (const auto& pin : pins) {
        for (auto& net : session_.circuit.nets) {
            const auto before = net.pins.size();
            net.pins.erase(std::remove(net.pins.begin(), net.pins.end(), pin), net.pins.end());
            removed += before - net.pins.size();
        }
    }
    drop_empty_nets(session_.circuit);
    session_.reset_simulation();

    return tool_result({{"removed", removed},
                        {"remaining_nets", session_.circuit.nets.size()},
                        {"components", session_.circuit.components.size()}});
}

Json Server::tool_mcu_flash(const Json& args) {
    const std::string id = require_string(args, "component_id");
    const std::filesystem::path firmware(require_string(args, "firmware_path"));

    const Component* component = session_.circuit.find_component(id);
    if (component == nullptr) {
        return tool_error("componente inexistente: '" + id + "'");
    }
    if (component->type.rfind("mcu.", 0) != 0) {
        return tool_error("el componente '" + id + "' no es un microcontrolador");
    }
    if (!std::filesystem::exists(firmware)) {
        return tool_error("firmware no encontrado: " + firmware.string());
    }

    session_.flashed_firmware[id] = firmware;
    return tool_result({{"component_id", id},
                        {"firmware_path", firmware.string()},
                        {"note", "Firmware registrado. La emulación MCU se activará en Sprint 3."}});
}

Json Server::tool_sim_run(const Json& args) {
    if (!session_.has_project) {
        return tool_error("no hay ningún proyecto cargado");
    }
    const double duration_ms = optional_number(args, "duration_ms", 10.0);
    if (duration_ms <= 0.0) {
        return tool_error("duration_ms debe ser positivo");
    }
    const double step_s = session_.circuit.sim_settings.step_us * 1e-6;

    for (const auto& error : session_.circuit.validate()) {
        return tool_error("circuito inválido: " + error);
    }

    // Redes puramente digitales (74XX/CMOS): se evalúan con el motor lógico
    // y se exponen como vectores v(red) para que probe_read funcione igual.
    bool has_logic = false;
    for (const auto& component : session_.circuit.components) {
        if (is_logic_gate(component.type)) {
            has_logic = true;
            break;
        }
    }
    if (has_logic) {
        const MixedSignalCoordinator coordinator(session_.circuit);
        const auto co_result = coordinator.run(duration_ms * 1e-3, 1e-9, step_s);
        if (!co_result.ok) {
            return tool_error("simulación lógica fallida: " + co_result.error);
        }
        session_.last_result = co_result.spice;
        session_.has_result = true;
        Json summary = Json::object();
        summary["simulated_time_s"] = co_result.spice.final_time_s;
        summary["samples"] = co_result.spice.time().size();
        summary["digital_events"] = co_result.digital.event_count;
        summary["logic_nodes"] = co_result.digital.waveforms.size();
        summary["warnings"] = Json::array();
        summary["breakpoint_hit"] = false;
        return tool_result(summary);
    }

    const auto netlist = generate_netlist(session_.circuit);
    for (const auto& error : netlist.errors) {
        return tool_error("netlist inválida: " + error);
    }

    std::string error;
    std::size_t mcu_transitions = 0;

#ifdef FREELECTRONICS_HAVE_SIMAVR
    std::vector<const Component*> mcu_components;
    for (const auto& component : session_.circuit.components) {
        if (component.type.rfind("mcu.", 0) == 0) {
            mcu_components.push_back(&component);
        }
    }
    if (!mcu_components.empty()) {
        Coordinator coordinator(session_.circuit);
        for (const auto* component : mcu_components) {
            auto firmware = session_.flashed_firmware.find(component->id);
            std::filesystem::path path = firmware != session_.flashed_firmware.end()
                ? firmware->second
                : std::filesystem::path(component->params.value("firmware_path", std::string{}));
            if (path.empty()) {
                return tool_error("el MCU '" + component->id + "' no tiene firmware; usa mcu_flash");
            }
            auto mcu = std::make_shared<mcu::SimAvrMcu>(component->type.substr(4));
            const double clock = component->params.value("clock_hz", 16000000.0);
            if (!mcu->load_firmware(path, clock, &error)) {
                return tool_error("no se pudo cargar el firmware en '" + component->id + "': " + error);
            }

            McuBinding binding;
            binding.component_id = component->id;
            binding.mcu = std::move(mcu);
            // Todo pin del MCU conectado a una red se modela como salida digital
            // (el firmware decide su dirección real mediante DDRx en tiempo de ejecución).
            for (const auto& net : session_.circuit.nets) {
                for (const auto& ref : net.pins) {
                    if (ref.component == component->id && ref.pin.size() == 3 &&
                        ref.pin[0] == 'P' && ref.pin[1] >= 'A' && ref.pin[1] <= 'F' &&
                        ref.pin[2] >= '0' && ref.pin[2] <= '7') {
                        binding.output_nets[ref.pin] = net.name;
                    }
                }
            }
            coordinator.add_mcu(std::move(binding));
        }

        const auto co_result = coordinator.run(duration_ms * 1e-3, step_s);
        if (!co_result.ok) {
            session_.reset_simulation();
            return tool_error("co-simulación fallida: " + co_result.error);
        }
        session_.last_result = co_result.spice;
        mcu_transitions = co_result.transitions.size();
    } else
#endif
    {
        SpiceEngine engine;
        if (!engine.run(netlist.deck, duration_ms * 1e-3, step_s, &session_.last_result, &error)) {
            session_.reset_simulation();
            return tool_error("simulación fallida: " + error);
        }
    }
    session_.has_result = true;

    Json warnings = Json::array();
    for (const auto& component : session_.circuit.components) {
        if (component.type == "resistor") {
            const double ohms = component.params.value("ohms", 1e9);
            if (ohms > 0.0 && ohms <= 1e-3) {
                warnings.push_back("posible cortocircuito: '" + component.id + "' tiene " +
                                   std::format("{:g}", ohms) + " ohmios");
            }
        }
    }
    for (const auto& [name, samples] : session_.last_result.vectors) {
        if (!looks_like_current(name)) {
            continue;
        }
        double peak = 0.0;
        for (double value : samples) {
            peak = std::max(peak, std::abs(value));
        }
        if (peak > 0.1) {
            warnings.push_back("sobrecorriente en '" + name + "': " +
                               std::format("{:.4g}", peak) + " A");
        }
    }

    return tool_result({{"simulated_time_s", session_.last_result.final_time_s},
                        {"samples", session_.last_result.time().size()},
                        {"step_s", step_s},
                        {"mcu_transitions", mcu_transitions},
                        {"warnings", warnings},
                        {"breakpoint_hit", false}});
}

Json Server::tool_probe_read(const Json& args) const {
    const std::string target = require_string(args, "target");
    if (!session_.has_result) {
        return tool_error("no hay resultados de simulación; ejecuta sim_run primero");
    }
    const double window_ms = optional_number(args, "window_ms", 0.0);
    if (window_ms < 0.0) {
        return tool_error("window_ms no puede ser negativo");
    }

    std::string node;
    if (const auto pin = PinRef::parse(target)) {
        if (const auto net = session_.circuit.net_of_pin(*pin)) {
            node = node_name(net->name);
        }
    } else if (session_.circuit.find_net(target) != nullptr) {
        node = node_name(target);
    }
    if (node.empty()) {
        return tool_error("objetivo no encontrado: '" + target + "'");
    }
    if (node == "0") {
        return tool_error("el nodo es masa (0 V constante)");
    }

    std::string vector_name = "v(" + node + ")";
    const auto* values = session_.last_result.vector(vector_name);
    if (values == nullptr) {
        vector_name = node;
        values = session_.last_result.vector(vector_name);
    }
    if (values == nullptr || values->empty()) {
        return tool_error("sin muestras para '" + target + "'");
    }
    const auto time = session_.last_result.time();

    std::size_t begin = 0;
    if (window_ms > 0.0 && time.size() >= 2) {
        const double dt = std::max((time.back() - time.front()) /
                                       static_cast<double>(time.size() - 1), 1e-15);
        const auto count = static_cast<std::size_t>(std::ceil(window_ms * 1e-3 / dt));
        if (count < values->size()) {
            begin = values->size() - count;
        }
    }

    const std::size_t n = values->size() - begin;
    double min_v = (*values)[begin];
    double max_v = min_v;
    double sum = 0.0;
    std::size_t above = 0;
    for (std::size_t i = begin; i < values->size(); ++i) {
        const double value = (*values)[i];
        min_v = std::min(min_v, value);
        max_v = std::max(max_v, value);
        sum += value;
    }
    const double average = sum / static_cast<double>(n);
    const double mid = (min_v + max_v) / 2.0;
    if (std::abs(max_v - min_v) < 1e-12) {
        above = mid >= 0.0 ? n : 0;  // señal constante: todo alto o todo bajo
    } else {
        for (std::size_t i = begin; i < values->size(); ++i) {
            if ((*values)[i] > mid) {
                ++above;
            }
        }
    }

    double frequency = 0.0;
    if (std::abs(max_v - min_v) >= 1e-12 && n >= 2) {
        std::vector<double> rising_times;
        for (std::size_t i = begin + 1; i < values->size(); ++i) {
            if ((*values)[i - 1] <= mid && (*values)[i] > mid) {
                rising_times.push_back(time[i]);
            }
        }
        if (rising_times.size() >= 2) {
            const double period = (rising_times.back() - rising_times.front()) /
                                  static_cast<double>(rising_times.size() - 1);
            frequency = period > 0.0 ? 1.0 / period : 0.0;
        } else {
            const double span = time[begin + n - 1] - time[begin];
            frequency = span > 0.0 ? static_cast<double>(rising_times.size()) / span : 0.0;
        }
    }
    const double last = values->back();
    const std::string logic_state = last >= 3.0 ? "HIGH" : (last <= 1.5 ? "LOW" : "UNDEFINED");

    Json samples = Json::array();
    constexpr std::size_t max_samples = 1000;
    const std::size_t stride = std::max<std::size_t>(1, n / max_samples);
    for (std::size_t i = begin; i < values->size(); i += stride) {
        samples.push_back(Json::array({time[i], (*values)[i]}));
    }
    if (samples.empty() || samples.back()[0] != time.back()) {
        samples.push_back(Json::array({time.back(), values->back()}));
    }

    return tool_result({{"target", target},
                        {"node", node},
                        {"vector", vector_name},
                        {"min_v", min_v},
                        {"max_v", max_v},
                        {"avg_v", average},
                        {"frequency_hz", frequency},
                        {"duty_cycle", static_cast<double>(above) / static_cast<double>(n)},
                        {"logic_state", logic_state},
                        {"sample_count", n},
                        {"samples", samples}});
}

Json Server::read_resource(const std::string& uri) const {
    if (uri == "freelectronics://circuit/state") {
        return circuit_state_resource();
    }
    if (uri == "freelectronics://catalog/components") {
        return catalog_resource();
    }
    throw std::invalid_argument("resource desconocida: '" + uri + "'");
}

Json Server::circuit_state_resource() const {
    Json state = session_.circuit.to_json();
    Json live = {{"has_project", session_.has_project},
                 {"last_simulated_time_s", session_.has_result ? session_.last_result.final_time_s : 0.0},
                 {"node_voltages", Json::object()},
                 {"component_states", Json::object()}};

    if (session_.has_result) {
        for (const auto& net : session_.circuit.nets) {
            const std::string node = node_name(net.name);
            if (node == "0") {
                live["node_voltages"][net.name] = 0.0;
                continue;
            }
            const auto pin_value = session_.last_result.vector("v(" + node + ")");
            const auto raw_value = pin_value != nullptr ? pin_value
                                                        : session_.last_result.vector(node);
            if (raw_value != nullptr && !raw_value->empty()) {
                live["node_voltages"][net.name] = raw_value->back();
            }
        }
        for (const auto& component : session_.circuit.components) {
            if (component.type != "led" && component.type != "diode") {
                continue;
            }
            const auto anode = PinRef{component.id, "anode"};
            const auto cathode = PinRef{component.id, "cathode"};
            const auto net_anode = session_.circuit.net_of_pin(anode);
            const auto net_cathode = session_.circuit.net_of_pin(cathode);
            double v_anode = 0.0;
            double v_cathode = 0.0;
            if (net_anode && live["node_voltages"].contains(net_anode->name)) {
                v_anode = live["node_voltages"][net_anode->name].get<double>();
            }
            if (net_cathode && live["node_voltages"].contains(net_cathode->name)) {
                v_cathode = live["node_voltages"][net_cathode->name].get<double>();
            }
            const double vf = component.params.value("vf", 1.8);
            live["component_states"][component.id] = {{"on", (v_anode - v_cathode) > vf * 0.5},
                                                      {"v_anode", v_anode},
                                                      {"v_cathode", v_cathode}};
        }
    }

    if (!session_.flashed_firmware.empty()) {
        Json firmware = Json::object();
        for (const auto& [id, path] : session_.flashed_firmware) {
            firmware[id] = path.string();
        }
        live["firmware"] = std::move(firmware);
    }
    state["live_state"] = std::move(live);

    return {{"contents", Json::array({{{"uri", "freelectronics://circuit/state"},
                                       {"mimeType", "application/json"},
                                       {"text", state.dump(2)}}})}};
}

Json Server::catalog_resource() const {
    std::string error;
    const Json catalog = load_catalog(&error);
    if (!error.empty()) {
        throw std::runtime_error(error);
    }
    return {{"contents", Json::array({{{"uri", "freelectronics://catalog/components"},
                                       {"mimeType", "application/json"},
                                       {"text", catalog.dump(2)}}})}};
}

}  // namespace freelectronics::mcp
