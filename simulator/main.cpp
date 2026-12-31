#include "devicesimulator.h"

#include <QCoreApplication>
#include <QDebug>
#include <QString>
#include <QStringList>

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("SmartDorm Device Simulator"));
    app.setApplicationVersion(QStringLiteral("1.0"));

    quint16 port = 45454;
    const QStringList args = app.arguments();
    for (int i = 1; i < args.size(); ++i) {
        if (args.at(i) == QLatin1String("--help") || args.at(i) == QLatin1String("-h")) {
            qInfo().noquote() << "SmartDorm device simulator";
            qInfo().noquote() << "Usage: device_simulator.exe [--port 45454]";
            return 0;
        }
        if (args.at(i) == QLatin1String("--port") && i + 1 < args.size()) {
            bool ok = false;
            const uint value = args.at(i + 1).toUInt(&ok);
            if (ok && value > 0 && value < 65536) {
                port = static_cast<quint16>(value);
                ++i;
            }
        }
    }

    DeviceSimulator simulator(port);
    if (!simulator.start())
        return 1;

    qInfo().noquote() << QStringLiteral("[SIM] Click \"启动模拟\" in smartdorm to connect.");
    qInfo().noquote() << QStringLiteral("[SIM] Protocol: smartdorm-v1 / newline-delimited JSON over TCP.");

    QObject::connect(&app, &QCoreApplication::aboutToQuit, &simulator, &DeviceSimulator::saveState);
    return app.exec();
}
