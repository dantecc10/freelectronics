// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#pragma once

#include "freelectronics/circuit.hpp"

#include <QObject>
#include <QString>

#include <memory>

class QProcess;

namespace freelectronics::gui {

/// Cliente mínimo del servidor freelectronics-mcp sobre stdio (JSON-RPC 2.0).
class McpClient : public QObject {
    Q_OBJECT

public:
    explicit McpClient(QObject* parent = nullptr);
    ~McpClient() override;

    bool start(const QString& program);
    void stop();
    bool is_running() const;

    Json request(const QString& method, Json params = Json::object(), QString* error = nullptr);
    Json call_tool(const QString& name, Json arguments = Json::object(), QString* error = nullptr);
    Json read_resource(const QString& uri, QString* error = nullptr);

private:
    std::unique_ptr<QProcess> process_;
    int next_id_ = 1;
};

}  // namespace freelectronics::gui
