#include "devicesimulator.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QSaveFile>
#include <QStringList>
#include <QtMath>

namespace {
const char *kProtocol = "smartdorm-v1";
const int kMaxMessageBytes = 1024 * 1024;
}

DeviceSimulator::DeviceSimulator(quint16 port, QObject *parent)
    : QObject(parent)
    , m_port(port)
    , m_rng(QRandomGenerator::securelySeeded())
{
    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, &DeviceSimulator::onTick);
    connect(&m_server, &QTcpServer::newConnection, this, &DeviceSimulator::onNewConnection);
}

DeviceSimulator::~DeviceSimulator()
{
    saveState();
    for (QTcpSocket *socket : m_clients.keys()) {
        socket->disconnectFromHost();
    }
}

bool DeviceSimulator::start()
{
    loadConfig();
    loadState();

    if (!m_server.listen(QHostAddress::LocalHost, m_port)) {
        qCritical().noquote() << QStringLiteral("[SIM] Cannot listen on 127.0.0.1:%1: %2")
                                     .arg(m_port)
                                     .arg(m_server.errorString());
        return false;
    }
    m_timer.start();
    m_lastTickMs = QDateTime::currentMSecsSinceEpoch();
    qInfo().noquote() << QStringLiteral("[SIM] Listening on 127.0.0.1:%1, devices=%2")
                             .arg(m_port)
                             .arg(m_devices.size());
    return true;
}

void DeviceSimulator::loadConfig()
{
    QFile file(QStringLiteral(":/devices.json"));
    if (!file.open(QIODevice::ReadOnly)) {
        qCritical() << "[SIM] cannot open embedded devices.json";
        return;
    }
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        qCritical() << "[SIM] devices.json parse error:" << error.errorString();
        return;
    }
    const QJsonArray list = doc.object().value(QStringLiteral("devices")).toArray();
    m_devices.clear();
    m_index.clear();
    int idx = 0;
    for (const QJsonValue &value : list) {
        const QJsonObject obj = value.toObject();
        Device d;
        d.id = obj.value(QStringLiteral("device_id")).toString();
        d.building = obj.value(QStringLiteral("building")).toString();
        d.floor = obj.value(QStringLiteral("floor")).toInt();
        d.room = obj.value(QStringLiteral("room")).toString();
        d.ratedPowerW = obj.value(QStringLiteral("rated_power_w")).toDouble(1000.0);
        d.baseLoadW = 120.0 + (idx * 37 % 240);
        m_index.insert(d.id, m_devices.size());
        m_devices.append(d);
        ++idx;
    }
    qInfo().noquote() << QStringLiteral("[SIM] Loaded %1 virtual devices from configuration.").arg(m_devices.size());
}

QString DeviceSimulator::statePath() const
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/simulator_state.json");
}

void DeviceSimulator::loadState()
{
    QFile file(statePath());
    if (!file.open(QIODevice::ReadOnly))
        return;
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return;
    const QJsonObject energies = doc.object().value(QStringLiteral("energy")).toObject();
    for (const QString &id : energies.keys()) {
        const auto it = m_index.constFind(id);
        if (it != m_index.constEnd())
            m_devices[it.value()].energyKwh = energies.value(id).toDouble(0.0);
    }
    qInfo().noquote() << QStringLiteral("[SIM] Restored cumulative energy from %1").arg(statePath());
}

void DeviceSimulator::saveState() const
{
    QJsonObject energies;
    for (const Device &d : m_devices)
        energies.insert(d.id, d.energyKwh);
    QJsonObject root;
    root.insert(QStringLiteral("gateway_id"), QStringLiteral("dorm-gateway-01"));
    root.insert(QStringLiteral("saved_at"), QDateTime::currentDateTime().toString(Qt::ISODate));
    root.insert(QStringLiteral("energy"), energies);
    QSaveFile file(statePath());
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.commit();
}

QByteArray DeviceSimulator::jsonLine(const QJsonObject &obj) const
{
    return QJsonDocument(obj).toJson(QJsonDocument::Compact) + '\n';
}

void DeviceSimulator::sendToSocket(QTcpSocket *socket, const QJsonObject &obj)
{
    if (!socket || socket->state() != QAbstractSocket::ConnectedState)
        return;
    socket->write(jsonLine(obj));
}

void DeviceSimulator::sendToAll(const QJsonObject &obj)
{
    const QByteArray line = jsonLine(obj);
    for (QTcpSocket *socket : m_clients.keys()) {
        if (socket->state() == QAbstractSocket::ConnectedState)
            socket->write(line);
    }
}

void DeviceSimulator::onNewConnection()
{
    while (m_server.hasPendingConnections()) {
        QTcpSocket *socket = m_server.nextPendingConnection();
        m_clients.insert(socket, true);
        m_buffers.insert(socket, QByteArray());
        connect(socket, &QTcpSocket::readyRead, this, &DeviceSimulator::onReadyRead);
        connect(socket, &QTcpSocket::disconnected, this, &DeviceSimulator::onDisconnected);
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        QJsonObject payload;
        payload.insert(QStringLiteral("gateway_id"), QStringLiteral("dorm-gateway-01"));
        payload.insert(QStringLiteral("protocol"), QString::fromLatin1(kProtocol));
        payload.insert(QStringLiteral("devices"), m_devices.size());
        payload.insert(QStringLiteral("heartbeat_interval_ms"), 5000);
        payload.insert(QStringLiteral("telemetry_interval_ms"), 1000);
        QJsonObject hello;
        hello.insert(QStringLiteral("protocol"), QString::fromLatin1(kProtocol));
        hello.insert(QStringLiteral("msg_type"), QStringLiteral("hello"));
        hello.insert(QStringLiteral("device_id"), QStringLiteral("gateway"));
        hello.insert(QStringLiteral("seq"), ++m_gatewaySeq);
        hello.insert(QStringLiteral("timestamp"), static_cast<double>(now));
        hello.insert(QStringLiteral("payload"), payload);
        sendToSocket(socket, hello);
        qInfo().noquote() << QStringLiteral("[SIM] Client connected: %1:%2, hello sent.")
                                 .arg(socket->peerAddress().toString())
                                 .arg(socket->peerPort());
    }
}

void DeviceSimulator::onReadyRead()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket || !m_buffers.contains(socket))
        return;
    m_buffers[socket].append(socket->readAll());
    if (m_buffers[socket].size() > kMaxMessageBytes) {
        qWarning() << "[SIM] message buffer overflow from client, clearing";
        m_buffers[socket].clear();
        return;
    }
    QByteArray &buffer = m_buffers[socket];
    while (true) {
        const int pos = buffer.indexOf('\n');
        if (pos < 0)
            break;
        const QByteArray line = buffer.left(pos).trimmed();
        buffer.remove(0, pos + 1);
        if (!line.isEmpty())
            handleLine(socket, line);
    }
}

void DeviceSimulator::onDisconnected()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket)
        return;
    m_buffers.remove(socket);
    m_clients.remove(socket);
    socket->deleteLater();
    qInfo().noquote() << QStringLiteral("[SIM] Client disconnected. Remaining clients: %1").arg(m_clients.size());
    if (m_clients.isEmpty()) {
        m_streaming = false;
        qInfo() << "[SIM] No clients left; streaming stopped.";
    }
    saveState();
}

void DeviceSimulator::handleLine(QTcpSocket *socket, const QByteArray &line)
{
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(line, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        qWarning().noquote() << QStringLiteral("[SIM] invalid JSON from client: %1").arg(error.errorString());
        return;
    }
    const QJsonObject obj = doc.object();
    const QString protocol = obj.value(QStringLiteral("protocol")).toString();
    const QString msgType = obj.value(QStringLiteral("msg_type")).toString();
    if (protocol != QString::fromLatin1(kProtocol)) {
        qWarning().noquote() << QStringLiteral("[SIM] unsupported protocol: %1").arg(protocol);
        return;
    }
    if (msgType == QLatin1String("command"))
        handleCommand(socket, obj);
    else
        qWarning().noquote() << QStringLiteral("[SIM] unexpected msg_type from client: %1").arg(msgType);
}

bool DeviceSimulator::isKnownAnomaly(const QString &type) const
{
    static const QStringList types = {
        QStringLiteral("overvoltage"), QStringLiteral("undervoltage"), QStringLiteral("overcurrent"),
        QStringLiteral("overpower"), QStringLiteral("overtemperature"), QStringLiteral("smoke"),
        QStringLiteral("leakage"), QStringLiteral("offline")
    };
    return types.contains(type);
}

void DeviceSimulator::sendAck(QTcpSocket *socket, const QString &deviceId, int seq, const QString &command,
                              bool ok, const QString &error, const QJsonObject &extra)
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QJsonObject payload;
    payload.insert(QStringLiteral("command"), command);
    payload.insert(QStringLiteral("status"), ok ? QStringLiteral("ok") : QStringLiteral("error"));
    if (!error.isEmpty())
        payload.insert(QStringLiteral("error"), error);
    for (auto it = extra.constBegin(); it != extra.constEnd(); ++it)
        payload.insert(it.key(), it.value());
    QJsonObject ack;
    ack.insert(QStringLiteral("protocol"), QString::fromLatin1(kProtocol));
    ack.insert(QStringLiteral("msg_type"), QStringLiteral("ack"));
    ack.insert(QStringLiteral("device_id"), deviceId.isEmpty() ? QStringLiteral("gateway") : deviceId);
    ack.insert(QStringLiteral("seq"), seq);
    ack.insert(QStringLiteral("timestamp"), static_cast<double>(now));
    ack.insert(QStringLiteral("payload"), payload);
    sendToSocket(socket, ack);
    qInfo().noquote() << QStringLiteral("[SIM] ACK seq=%1 command=%2 status=%3")
                             .arg(seq).arg(command, ok ? QStringLiteral("ok") : QStringLiteral("error"));
}

void DeviceSimulator::handleCommand(QTcpSocket *socket, const QJsonObject &obj)
{
    const int seq = obj.value(QStringLiteral("seq")).toInt();
    const QString deviceId = obj.value(QStringLiteral("device_id")).toString();
    const QJsonObject payload = obj.value(QStringLiteral("payload")).toObject();
    const QString command = payload.value(QStringLiteral("command")).toString();
    const QJsonObject params = payload.value(QStringLiteral("params")).toObject();

    if (command == QLatin1String("start_stream")) {
        m_streaming = true;
        m_lastTickMs = QDateTime::currentMSecsSinceEpoch();
        m_lastHeartbeatMs = 0;
        qInfo().noquote() << QStringLiteral("[SIM] Command start_stream accepted. Streaming to %1 client(s).").arg(m_clients.size());
        QJsonObject extra;
        extra.insert(QStringLiteral("streaming"), true);
        extra.insert(QStringLiteral("interval_ms"), params.value(QStringLiteral("interval_ms")).toInt(1000));
        sendAck(socket, deviceId, seq, command, true, QString(), extra);
        return;
    }
    if (command == QLatin1String("stop_stream")) {
        m_streaming = false;
        qInfo().noquote() << QStringLiteral("[SIM] Command stop_stream accepted.");
        QJsonObject extra;
        extra.insert(QStringLiteral("streaming"), false);
        sendAck(socket, deviceId, seq, command, true, QString(), extra);
        saveState();
        return;
    }
    if (command == QLatin1String("set_anomaly")) {
        const auto it = m_index.constFind(deviceId);
        if (it == m_index.constEnd()) {
            sendAck(socket, deviceId, seq, command, false, QStringLiteral("device_not_found"));
            return;
        }
        const QString type = params.value(QStringLiteral("type")).toString();
        if (!isKnownAnomaly(type)) {
            sendAck(socket, deviceId, seq, command, false, QStringLiteral("unknown_anomaly"));
            return;
        }
        const int seconds = qBound(1, params.value(QStringLiteral("seconds")).toInt(10), 120);
        Device &d = m_devices[it.value()];
        d.anomaly = type;
        d.anomalyUntilMs = QDateTime::currentMSecsSinceEpoch() + qint64(seconds) * 1000;
        qInfo().noquote() << QStringLiteral("[SIM] Command set_anomaly device=%1 type=%2 seconds=%3").arg(deviceId, type).arg(seconds);
        QJsonObject extra;
        extra.insert(QStringLiteral("device_id"), deviceId);
        extra.insert(QStringLiteral("anomaly"), type);
        extra.insert(QStringLiteral("seconds"), seconds);
        sendAck(socket, deviceId, seq, command, true, QString(), extra);
        return;
    }
    if (command == QLatin1String("clear_anomaly")) {
        const auto it = m_index.constFind(deviceId);
        if (it == m_index.constEnd()) {
            sendAck(socket, deviceId, seq, command, false, QStringLiteral("device_not_found"));
            return;
        }
        Device &d = m_devices[it.value()];
        d.anomaly.clear();
        d.anomalyUntilMs = 0;
        qInfo().noquote() << QStringLiteral("[SIM] Command clear_anomaly device=%1").arg(deviceId);
        QJsonObject extra;
        extra.insert(QStringLiteral("device_id"), deviceId);
        sendAck(socket, deviceId, seq, command, true, QString(), extra);
        return;
    }
    if (command == QLatin1String("get_status")) {
        QJsonObject extra;
        extra.insert(QStringLiteral("streaming"), m_streaming);
        extra.insert(QStringLiteral("online_devices"), onlineDeviceCount());
        extra.insert(QStringLiteral("total_devices"), m_devices.size());
        extra.insert(QStringLiteral("clients"), m_clients.size());
        sendAck(socket, deviceId, seq, command, true, QString(), extra);
        return;
    }
    sendAck(socket, deviceId, seq, command, false, QStringLiteral("unknown_command"));
}

int DeviceSimulator::onlineDeviceCount() const
{
    int count = 0;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (const Device &d : m_devices) {
        if (d.anomaly != QLatin1String("offline") || d.anomalyUntilMs <= now)
            ++count;
    }
    return count;
}

QJsonObject DeviceSimulator::buildTelemetry(int index, qint64 now, double dt)
{
    Device &d = m_devices[index];
    if (!d.anomaly.isEmpty() && d.anomalyUntilMs > 0 && now >= d.anomalyUntilMs) {
        d.anomaly.clear();
        d.anomalyUntilMs = 0;
    }

    double voltage = 220.0 + (m_rng.generateDouble() * 4.0 - 2.0);
    double power = d.baseLoadW + (m_rng.generateDouble() * 40.0 - 20.0);
    double temperature = 27.0 + m_rng.generateDouble() * 5.0;
    bool smoke = false;
    bool leakage = false;

    if (d.anomaly == QLatin1String("overvoltage")) {
        voltage = 260.0 + m_rng.generateDouble() * 3.0;
    } else if (d.anomaly == QLatin1String("undervoltage")) {
        voltage = 178.0 + m_rng.generateDouble() * 2.0;
    } else if (d.anomaly == QLatin1String("overcurrent")) {
        voltage = 220.0;
        power = voltage * (17.0 + m_rng.generateDouble());
    } else if (d.anomaly == QLatin1String("overpower")) {
        voltage = 220.0;
        power = 3200.0 + m_rng.generateDouble() * 200.0;
    } else if (d.anomaly == QLatin1String("overtemperature")) {
        temperature = 68.0 + m_rng.generateDouble() * 4.0;
    } else if (d.anomaly == QLatin1String("smoke")) {
        smoke = true;
    } else if (d.anomaly == QLatin1String("leakage")) {
        leakage = true;
    }

    const double current = power / voltage;
    d.energyKwh += (power / 1000.0) * (dt / 3600.0);

    QJsonObject payload;
    payload.insert(QStringLiteral("voltage"), voltage);
    payload.insert(QStringLiteral("current"), current);
    payload.insert(QStringLiteral("power"), power);
    payload.insert(QStringLiteral("energy"), d.energyKwh);
    payload.insert(QStringLiteral("temperature"), temperature);
    payload.insert(QStringLiteral("smoke"), smoke);
    payload.insert(QStringLiteral("leakage"), leakage);
    payload.insert(QStringLiteral("online"), true);
    payload.insert(QStringLiteral("anomaly"), d.anomaly);

    QJsonObject msg;
    msg.insert(QStringLiteral("protocol"), QString::fromLatin1(kProtocol));
    msg.insert(QStringLiteral("msg_type"), QStringLiteral("telemetry"));
    msg.insert(QStringLiteral("device_id"), d.id);
    msg.insert(QStringLiteral("seq"), ++d.seq);
    msg.insert(QStringLiteral("timestamp"), static_cast<double>(now));
    msg.insert(QStringLiteral("payload"), payload);
    return msg;
}

void DeviceSimulator::onTick()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    double dt = 1.0;
    if (m_lastTickMs > 0)
        dt = qBound(0.2, (now - m_lastTickMs) / 1000.0, 5.0);
    m_lastTickMs = now;
    ++m_tickCount;

    if (m_streaming) {
        for (int i = 0; i < m_devices.size(); ++i) {
            const Device &d = m_devices.at(i);
            if (d.anomaly == QLatin1String("offline") && d.anomalyUntilMs > now)
                continue;
            if (!d.anomaly.isEmpty() && d.anomalyUntilMs > 0 && now >= d.anomalyUntilMs) {
                m_devices[i].anomaly.clear();
                m_devices[i].anomalyUntilMs = 0;
            }
            const QJsonObject telemetry = buildTelemetry(i, now, dt);
            sendToAll(telemetry);
        }

        if (m_lastHeartbeatMs == 0 || now - m_lastHeartbeatMs >= 5000) {
            m_lastHeartbeatMs = now;
            QJsonObject payload;
            payload.insert(QStringLiteral("streaming"), true);
            payload.insert(QStringLiteral("online_devices"), onlineDeviceCount());
            payload.insert(QStringLiteral("total_devices"), m_devices.size());
            payload.insert(QStringLiteral("clients"), m_clients.size());
            QJsonObject heartbeat;
            heartbeat.insert(QStringLiteral("protocol"), QString::fromLatin1(kProtocol));
            heartbeat.insert(QStringLiteral("msg_type"), QStringLiteral("heartbeat"));
            heartbeat.insert(QStringLiteral("device_id"), QStringLiteral("gateway"));
            heartbeat.insert(QStringLiteral("seq"), ++m_gatewaySeq);
            heartbeat.insert(QStringLiteral("timestamp"), static_cast<double>(now));
            heartbeat.insert(QStringLiteral("payload"), payload);
            sendToAll(heartbeat);
            qInfo().noquote() << QStringLiteral("[SIM] heartbeat: streaming=%1 online=%2 clients=%3")
                                     .arg(m_streaming).arg(onlineDeviceCount()).arg(m_clients.size());
        }
    }

    if (m_tickCount % 10 == 0)
        saveState();
}
