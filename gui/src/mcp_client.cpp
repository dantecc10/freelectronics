// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics_gui/mcp_client.hpp"

#include <QByteArray>
#include <QProcess>

#include <string>

namespace freelectronics::gui {

McpClient::McpClient(QObject* parent)
    : QObject(parent), process_(std::make_unique<QProcess>(this)) {}

McpClient::~McpClient() {
    stop();
}

bool McpClient::start(const QString& program) {
    if (is_running()) {
        return true;
    }
    process_->start(program, QStringList{});
    if (!process_->waitForStarted(5000)) {
        process_->kill();
        return false;
    }
    next_id_ = 1;
    QString error;
    const Json response = request("initialize", Json::object(), &error);
    return response.contains("result") && error.isEmpty();
}

void McpClient::stop() {
    if (process_->state() != QProcess::NotRunning) {
        process_->terminate();
        process_->waitForFinished(2000);
        if (process_->state() != QProcess::NotRunning) {
            process_->kill();
            process_->waitForFinished(1000);
        }
    }
}

bool McpClient::is_running() const {
    return process_->state() == QProcess::Running;
}

Json McpClient::request(const QString& method, Json params, QString* error) {
    if (!is_running()) {
        if (error != nullptr) {
            *error = QStringLiteral("El servidor MCP no está conectado");
        }
        return Json::object();
    }

    const int id = next_id_++;
    const Json message = {
        {"jsonrpc", "2.0"},
        {"id", id},
        {"method", method.toStdString()},
        {"params", std::move(params)},
    };
    process_->write(QByteArray::fromStdString(message.dump() + "\n"));
    if (!process_->waitForBytesWritten(5000)) {
        if (error != nullptr) {
            *error = QStringLiteral("No se pudo enviar la petición al servidor MCP");
        }
        return Json::object();
    }

    QByteArray buffer;
    while (true) {
        if (!process_->waitForReadyRead(10000)) {
            if (error != nullptr) {
                *error = QStringLiteral("Timeout esperando la respuesta MCP");
            }
            return Json::object();
        }
        buffer.append(process_->readAll());
        const int newline = buffer.indexOf('\n');
        if (newline < 0) {
            continue;
        }
        const QByteArray line = buffer.left(newline);
        buffer.remove(0, newline + 1);
        try {
            const Json response = Json::parse(line.constData(), line.constData() + line.size());
            if (response.contains("id") && response.at("id").is_number_integer() &&
                response.at("id").get<int>() == id) {
                if (response.contains("error") && error != nullptr) {
                    *error = QString::fromStdString(
                        response.at("error").value("message", std::string("error MCP")));
                }
                return response;
            }
        } catch (const Json::exception&) {
            continue;  // ruido en stdout: se ignora
        }
    }
}

Json McpClient::call_tool(const QString& name, Json arguments, QString* error) {
    const Json response = request("tools/call",
                                  {{"name", name.toStdString()},
                                   {"arguments", std::move(arguments)}}, error);
    if (!response.contains("result") || !response.at("result").contains("content")) {
        return Json::object();
    }
    const auto& content = response.at("result").at("content");
    if (content.empty() || !content.at(0).contains("text")) {
        return Json::object();
    }
    const std::string text = content.at(0).at("text").get<std::string>();
    try {
        return Json::parse(text);
    } catch (const Json::exception&) {
        return Json({{"message", text}});
    }
}

Json McpClient::read_resource(const QString& uri, QString* error) {
    const Json response = request("resources/read", {{"uri", uri.toStdString()}}, error);
    if (!response.contains("result") || !response.at("result").contains("contents")) {
        return Json::object();
    }
    const auto& contents = response.at("result").at("contents");
    if (contents.empty() || !contents.at(0).contains("text")) {
        return Json::object();
    }
    return Json::parse(contents.at(0).at("text").get<std::string>());
}

}  // namespace freelectronics::gui
