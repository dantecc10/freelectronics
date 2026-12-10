// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Dante Castelán Carpinteyro

#include "freelectronics_gui/main_window.hpp"

#include <QApplication>
#include <QString>

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("freelectronics"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));
    app.setOrganizationName(QStringLiteral("freelectronics"));

    freelectronics::gui::MainWindow window;
    if (argc > 1) {
        window.open_circuit_file(QString::fromLocal8Bit(argv[1]));
    }
    window.show();
    return app.exec();
}
