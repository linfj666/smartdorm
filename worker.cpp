#include "worker.h"
#include "database.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSqlError>
#include <QSqlQuery>
#include <QTcpSocket>
#include <QVariant>
#include <QtMath>

namespace {
const int kGatewayPort = 45454;
const int kCommandTimeoutMs = 5000;
const int kMaxMessageBytes = 1024 * 1024;
}

SimulatorWorker::SimulatorWorker(QObject *parent)
    : QObject(parent)
{
}

SimulatorWorker::~SimulatorWorker()
{
}

void SimulatorWorker::initialize()
{
    m_db = Database::instance().openConnection(QStringLiteral("acq"));
    if (!m_db.isOpen())
        qWarning() << "acq database is not open";

    loadConfig();
    loadActiveAlarms();

    const QString logPath = QCoreApplication::applicationDirPath() + QStringLiteral("/communication.log");
    QFileInfo fi(logPath);
    if (fi.exists() && fi.size() > 2 * 1024 * 1024)
        QFile::remove(logPath);
    m_commFile.setFileName(logPath);
    if (m_commFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        m_commFile.write((QStringLiteral("==== smartdorm gateway session ") +
                          QDateTime::currentDateTime().toString(Qt::ISODateWithMs) + QStringLiteral(" ====\n")).toUtf8());
        m_commFile.flush();
    } else {
        qWarning() << "cannot open communication log:" << logPath;
    }

    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, &SimulatorWorker::onTick);
    m_timer->start();

    m_socket = new QTcpSocket(this);
    connect(m_socket, &QTcpSocket::connected, this, &SimulatorWorker::onConnected);
    connect(m_socket, &QTcpSocket::disconnected, this, &SimulatorWorker::onDisconnected);
    connect(m_socket, &QTcpSocket::errorOccurred, this, &SimulatorWorker::onSocketError);
    connect(m_socket, &QTcpSocket::readyRead, this, &SimulatorWorker::onReadyRead);

    logSystem(QStringLiteral("网关客户端已就绪。请先运行 device_simulator.exe，再点击“启动模拟”。"));
}

void SimulatorWorker::shutdown()
{
    m_shuttingDown = true;
    if (m_timer)
        m_timer->stop();
    if (m_socket) {
        m_socket->abort();
        m_socket = nullptr;
    }
    m_pending.clear();
    if (m_commFile.isOpen())
        m_commFile.close();
    if (m_db.isOpen())
        m_db.close();
    m_db = QSqlDatabase();
    QSqlDatabase::removeDatabase(QStringLiteral("acq"));
}

void SimulatorWorker::startSimulation()
{
    if (!m_socket)
        return;
    if (m_running)
        return;

    const auto state = m_socket->state();
    if (state == QAbstractSocket::ConnectedState) {
        sendCommand(QStringLiteral("gateway"), QStringLiteral("start_stream"),
                    QJsonObject{{QStringLiteral("interval_ms"), 1000}});
    } else if (state == QAbstractSocket::UnconnectedState) {
        m_connectRequested = true;
        m_connectStartMs = QDateTime::currentMSecsSinceEpoch();
        logSystem(QStringLiteral("正在连接模拟器网关 %1:%2 ...").arg(m_host).arg(m_port));
        m_socket->connectToHost(m_host, m_port);
    }
}

void SimulatorWorker::stopSimulation()
{
    if (!m_running) {
        emit simulatorStateChanged(false);
        return;
    }
    if (m_socket && m_socket->state() == QAbstractSocket::ConnectedState) {
        sendCommand(QStringLiteral("gateway"), QStringLiteral("stop_stream"), QJsonObject());
    } else {
        m_running = false;
        markAllOffline();
        m_overSince.clear();
        emit simulatorStateChanged(false);
    }
}

void SimulatorWorker::failRunning(const QString &reason)
{
    logSystem(reason, true);
    const bool wasRunning = m_running;
    m_running = false;
    m_connectRequested = false;
    m_pending.clear();
    if (wasRunning) {
        markAllOffline();
        m_overSince.clear();
    }
    emit simulatorStateChanged(false);
}

void SimulatorWorker::onConnected()
{
    m_connectRequested = false;
    logSystem(QStringLiteral("已连接模拟器网关 %1:%2").arg(m_host).arg(m_port));
    sendCommand(QStringLiteral("gateway"), QStringLiteral("start_stream"),
                QJsonObject{{QStringLiteral("interval_ms"), 1000}});
}

void SimulatorWorker::onDisconnected()
{
    if (m_shuttingDown)
        return;
    logSystem(QStringLiteral("模拟器网关连接断开。"));
    m_connectRequested = false;
    if (m_running)
        m_running = false;
    m_pending.clear();
    m_readBuffer.clear();
    markAllOffline();
    m_overSince.clear();
    emit simulatorStateChanged(false);
}

void SimulatorWorker::onSocketError(QAbstractSocket::SocketError error)
{
    Q_UNUSED(error)
    if (m_shuttingDown)
        return;
    const QString reason = m_socket ? m_socket->errorString() : QStringLiteral("unknown socket error");
    logSystem(QStringLiteral("TCP 连接错误：") + reason);
    m_connectRequested = false;
    if (m_running) {
        m_running = false;
        markAllOffline();
    }
    m_pending.clear();
    m_overSince.clear();
    emit simulatorStateChanged(false);
}

void SimulatorWorker::onReadyRead()
{
    if (!m_socket)
        return;
    m_readBuffer.append(m_socket->readAll());
    if (m_readBuffer.size() > kMaxMessageBytes) {
        logSystem(QStringLiteral("接收缓冲区超过 1MB，丢弃旧数据"));
        m_readBuffer.clear();
        return;
    }
    while (true) {
        const int pos = m_readBuffer.indexOf('\n');
        if (pos < 0)
            break;
        const QByteArray line = m_readBuffer.left(pos).trimmed();
        m_readBuffer.remove(0, pos + 1);
        if (!line.isEmpty())
            handleLine(line);
    }
}

void SimulatorWorker::handleLine(const QByteArray &line)
{
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(line, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        logComm(QStringLiteral("RX"), QStringLiteral("invalid JSON: ") + error.errorString(), true);
        return;
    }
    const QJsonObject obj = doc.object();
    const QString msgType = obj.value(QStringLiteral("msg_type")).toString();
    bool showInUi = true;
    if (msgType == QLatin1String("telemetry")) {
        showInUi = (m_telemetryUiCounter % 150 == 0);
        ++m_telemetryUiCounter;
    }
    logComm(QStringLiteral("RX"), QString::fromUtf8(line), showInUi);

    if (msgType == QLatin1String("telemetry"))
        handleTelemetry(obj);
    else if (msgType == QLatin1String("heartbeat"))
        handleHeartbeat(obj);
    else if (msgType == QLatin1String("ack"))
        handleAck(obj);
    else if (msgType == QLatin1String("hello")) {
        // hello 消息已在 RX 日志中输出，无需额外处理
    } else {
        logSystem(QStringLiteral("忽略未知消息类型：") + msgType);
    }
}

void SimulatorWorker::handleHeartbeat(const QJsonObject &obj)
{
    const QJsonObject payload = obj.value(QStringLiteral("payload")).toObject();
    // 心跳消息本身已经写入 RX 日志；这里不再重复输出 UI 行。
    Q_UNUSED(payload)
}

void SimulatorWorker::handleAck(const QJsonObject &obj)
{
    const int seq = obj.value(QStringLiteral("seq")).toInt();
    const QJsonObject payload = obj.value(QStringLiteral("payload")).toObject();
    const QString payloadCommand = payload.value(QStringLiteral("command")).toString();
    const QString status = payload.value(QStringLiteral("status")).toString();
    const bool ok = (status == QLatin1String("ok"));
    const QString errorText = payload.value(QStringLiteral("error")).toString();

    QString command = payloadCommand;
    PendingCommand pending;
    bool found = false;
    auto it = m_pending.find(seq);
    if (it != m_pending.end()) {
        pending = it.value();
        m_pending.erase(it);
        found = true;
        if (command.isEmpty())
            command = pending.command;
    }

    const QString errorSuffix = ok ? QString()
                                   : QStringLiteral(" (") + errorText + QStringLiteral(")");
    logSystem(QStringLiteral("ACK seq=%1 command=%2 status=%3%4")
                  .arg(seq).arg(command, ok ? QStringLiteral("ok") : QStringLiteral("error"), errorSuffix),
              true);

    if (command == QLatin1String("start_stream")) {
        if (ok) {
            m_running = true;
            resetDevicesForStart(QDateTime::currentMSecsSinceEpoch());
            emit simulatorStateChanged(true);
            logSystem(QStringLiteral("模拟器数据流已启动，开始接收结构化遥测消息。"));
        } else {
            failRunning(QStringLiteral("启动数据流失败：") + errorText);
        }
    } else if (command == QLatin1String("stop_stream")) {
        if (ok) {
            m_running = false;
            m_overSince.clear();
            markAllOffline();
            emit simulatorStateChanged(false);
            logSystem(QStringLiteral("模拟器数据流已停止。"));
        } else {
            logSystem(QStringLiteral("停止数据流失败：") + errorText);
            emit simulatorStateChanged(m_running);
        }
    } else if (!ok) {
        logSystem(QStringLiteral("命令 %1 被模拟器拒绝：%2").arg(command, errorText));
    }
    Q_UNUSED(found)
    Q_UNUSED(pending)
}

void SimulatorWorker::resetDevicesForStart(qint64 now)
{
    for (auto it = m_devices.begin(); it != m_devices.end(); ++it) {
        DeviceState &st = it.value();
        if (st.online) {
            st.online = false;
            emit deviceOnlineChanged(st.info.id, false);
        }
        st.lastSeenMs = now;
    }
    m_overSince.clear();
}

void SimulatorWorker::markAllOffline()
{
    for (auto it = m_devices.begin(); it != m_devices.end(); ++it) {
        DeviceState &st = it.value();
        if (st.online) {
            st.online = false;
            emit deviceOnlineChanged(st.info.id, false);
        }
    }
}

void SimulatorWorker::loadConfig()
{
    QHash<int, DeviceState> oldDevices = m_devices;
    m_devices.clear();
    m_deviceNoToId.clear();

    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "SELECT d.id,d.room_id,d.device_no,d.type,d.rated_power,d.enabled,"
        "d.room_id,r.floor,r.room_no,b.id,b.name "
        "FROM Device d LEFT JOIN Room r ON r.id=d.room_id "
        "LEFT JOIN Building b ON b.id=r.building_id "
        "ORDER BY b.id,r.floor,r.room_no,d.id"));
    if (!q.exec())
        qWarning() << "load devices failed:" << q.lastError().text();

    while (q.next()) {
        const int deviceId = q.value(0).toInt();
        DeviceInfo info;
        info.id = deviceId;
        info.roomId = q.value(1).toInt();
        info.deviceNo = q.value(2).toString();
        info.type = q.value(3).toString();
        info.ratedPower = q.value(4).toDouble();
        info.enabled = q.value(5).toInt() != 0;
        info.floor = q.value(7).toInt();
        info.roomNo = q.value(8).toString();
        info.buildingId = q.value(9).toInt();
        info.buildingName = q.value(10).toString();

        DeviceState state;
        if (oldDevices.contains(deviceId))
            state = oldDevices.value(deviceId);
        else
            state.energy = loadLastEnergy(deviceId);
        state.info = info;
        if (state.online && !info.enabled) {
            state.online = false;
            emit deviceOnlineChanged(deviceId, false);
        }
        m_devices.insert(deviceId, state);
        m_deviceNoToId.insert(info.deviceNo, deviceId);
    }

    m_rules.clear();
    QSqlQuery rq(m_db);
    if (!rq.exec(QStringLiteral(
            "SELECT id,name,metric,comparator,threshold,duration_sec,level,enabled "
            "FROM AlarmRule ORDER BY id"))) {
        qWarning() << "load rules failed:" << rq.lastError().text();
    }
    while (rq.next()) {
        RuleState rule;
        rule.id = rq.value(0).toInt();
        rule.name = rq.value(1).toString();
        rule.metric = rq.value(2).toString();
        rule.comparator = rq.value(3).toString();
        rule.threshold = rq.value(4).toDouble();
        rule.durationSec = rq.value(5).toInt();
        rule.level = rq.value(6).toString();
        rule.enabled = rq.value(7).toInt() != 0;
        m_rules.append(rule);
    }
}

void SimulatorWorker::loadActiveAlarms()
{
    m_active.clear();
    QSqlQuery q(m_db);
    if (!q.exec(QStringLiteral(
            "SELECT id,device_id,rule_id FROM Alarm WHERE status IN ('未确认','已确认')"))) {
        qWarning() << "load active alarms failed:" << q.lastError().text();
        return;
    }
    while (q.next())
        m_active.insert(key(q.value(1).toInt(), q.value(2).toInt()), q.value(0).toInt());
}

double SimulatorWorker::loadLastEnergy(int deviceId) const
{
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT COALESCE(MAX(energy),0) FROM Reading WHERE device_id=?"));
    q.addBindValue(deviceId);
    if (q.exec() && q.next())
        return q.value(0).toDouble();
    return 0;
}

void SimulatorWorker::reloadConfig()
{
    loadConfig();
    logSystem(QStringLiteral("设备与报警规则配置已重新加载。"), true);
}

QString SimulatorWorker::key(int deviceId, int ruleId) const
{
    return QString::number(deviceId) + QLatin1Char('|') + QString::number(ruleId);
}

double SimulatorWorker::metricValue(const Reading &r, const RuleState &rule) const
{
    if (rule.metric == QLatin1String("voltage"))
        return r.voltage;
    if (rule.metric == QLatin1String("current"))
        return r.current;
    if (rule.metric == QLatin1String("power"))
        return r.power;
    if (rule.metric == QLatin1String("temperature"))
        return r.temperature;
    if (rule.metric == QLatin1String("smoke"))
        return r.smoke ? 1.0 : 0.0;
    if (rule.metric == QLatin1String("leakage"))
        return r.leakage ? 1.0 : 0.0;
    return 0;
}

bool SimulatorWorker::evalCondition(double value, const RuleState &rule) const
{
    if (rule.comparator == QLatin1String(">"))
        return value > rule.threshold;
    if (rule.comparator == QLatin1String("<"))
        return value < rule.threshold;
    if (rule.comparator == QLatin1String(">="))
        return value >= rule.threshold;
    if (rule.comparator == QLatin1String("<="))
        return value <= rule.threshold;
    if (rule.comparator == QLatin1String("=="))
        return qAbs(value - rule.threshold) < 1e-6;
    return false;
}

QString SimulatorWorker::ruleMessage(const RuleState &rule, const DeviceState &dev, const Reading &r) const
{
    const QString prefix = dev.info.displayRoom() + QLatin1Char(' ') + dev.info.deviceNo
                         + QLatin1Char(' ') + rule.name + QStringLiteral("：");
    if (rule.metric == QLatin1String("smoke"))
        return prefix + QStringLiteral("检测到烟雾");
    if (rule.metric == QLatin1String("leakage"))
        return prefix + QStringLiteral("检测到漏电");
    const double value = metricValue(r, rule);
    const QString unit = rule.metric == QLatin1String("voltage") ? QStringLiteral("V")
                       : rule.metric == QLatin1String("current") ? QStringLiteral("A")
                       : rule.metric == QLatin1String("power") ? QStringLiteral("W")
                       : rule.metric == QLatin1String("temperature") ? QStringLiteral("℃")
                       : QString();
    return prefix + QStringLiteral("当前 ") + QString::number(value, 'f', 1) + QLatin1Char(' ') + unit
         + QStringLiteral("，阈值 ") + QString::number(rule.threshold, 'f', 1) + QLatin1Char(' ') + unit;
}

int SimulatorWorker::insertAlarm(const RuleState &rule, const DeviceState &dev, double value,
                                 const QString &message, qint64 now, const QString &source)
{
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "INSERT INTO Alarm(device_id,room_id,rule_id,level,message,value,start_ts,status,source) "
        "VALUES(?,?,?,?,?,?,?,?,?)"));
    q.addBindValue(dev.info.id);
    q.addBindValue(dev.info.roomId);
    q.addBindValue(rule.id);
    q.addBindValue(rule.level);
    q.addBindValue(message);
    q.addBindValue(value);
    q.addBindValue(now);
    q.addBindValue(QStringLiteral("未确认"));
    q.addBindValue(source);
    if (!q.exec()) {
        qWarning() << "insert alarm failed:" << q.lastError().text();
        return 0;
    }
    return q.lastInsertId().toInt();
}

void SimulatorWorker::processReadingAlarms(const Reading &rd, DeviceState &st, qint64 now,
                                           QVector<AlarmEvent> &raised, QVector<Recovered> &recovered)
{
    for (const RuleState &rule : m_rules) {
        if (rule.metric == QLatin1String("offline"))
            continue;

        const double value = metricValue(rd, rule);
        const bool cond = rule.enabled && evalCondition(value, rule);
        const QString k = key(st.info.id, rule.id);

        if (cond) {
            if (!m_overSince.contains(k))
                m_overSince.insert(k, now);
            if (now - m_overSince.value(k) >= qint64(rule.durationSec) * 1000LL) {
                if (!m_active.contains(k)) {
                    const QString message = ruleMessage(rule, st, rd);
                    const int alarmId = insertAlarm(rule, st, value, message, now, QStringLiteral("系统报警"));
                    if (alarmId > 0) {
                        m_active.insert(k, alarmId);
                        AlarmEvent ev;
                        ev.id = alarmId;
                        ev.deviceId = st.info.id;
                        ev.ruleId = rule.id;
                        ev.deviceNo = st.info.deviceNo;
                        ev.roomName = st.info.displayRoom();
                        ev.ruleName = rule.name;
                        ev.level = rule.level;
                        ev.message = message;
                        ev.value = value;
                        ev.tsMs = now;
                        ev.status = QStringLiteral("未确认");
                        raised.append(ev);
                    }
                }
            }
        } else {
            m_overSince.remove(k);
            if (m_active.contains(k)) {
                const int alarmId = m_active.take(k);
                QSqlQuery upd(m_db);
                upd.prepare(QStringLiteral(
                    "UPDATE Alarm SET end_ts=?, status='已恢复' WHERE id=? AND status<>'已关闭'"));
                upd.addBindValue(now);
                upd.addBindValue(alarmId);
                upd.exec();
                recovered.append(Recovered{alarmId, st.info.id, rule.id});
            }
        }
    }
}

void SimulatorWorker::handleTelemetry(const QJsonObject &obj)
{
    const QString deviceNo = obj.value(QStringLiteral("device_id")).toString();
    const auto idIt = m_deviceNoToId.constFind(deviceNo);
    if (idIt == m_deviceNoToId.constEnd()) {
        logSystem(QStringLiteral("收到未知设备遥测：") + deviceNo);
        return;
    }
    const QJsonObject payload = obj.value(QStringLiteral("payload")).toObject();
    if (!payload.contains(QStringLiteral("voltage")) || !payload.contains(QStringLiteral("current"))
            || !payload.contains(QStringLiteral("power")) || !payload.contains(QStringLiteral("energy"))
            || !payload.contains(QStringLiteral("temperature"))) {
        logSystem(QStringLiteral("遥测字段缺失：") + deviceNo);
        return;
    }
    if (!m_running)
        return;

    const int deviceId = idIt.value();
    DeviceState &st = m_devices[deviceId];
    const qint64 now = QDateTime::currentMSecsSinceEpoch();

    Reading rd;
    rd.deviceId = deviceId;
    rd.tsMs = now;
    rd.voltage = payload.value(QStringLiteral("voltage")).toDouble();
    rd.current = payload.value(QStringLiteral("current")).toDouble();
    rd.power = payload.value(QStringLiteral("power")).toDouble();
    rd.energy = payload.value(QStringLiteral("energy")).toDouble();
    rd.temperature = payload.value(QStringLiteral("temperature")).toDouble();
    rd.smoke = payload.value(QStringLiteral("smoke")).toBool();
    rd.leakage = payload.value(QStringLiteral("leakage")).toBool();
    rd.quality = QStringLiteral("NET");

    const bool becameOnline = !st.online;
    st.energy = rd.energy;
    st.lastSeenMs = now;
    if (becameOnline)
        st.online = true;

    QVector<AlarmEvent> raised;
    QVector<Recovered> recovered;
    QVector<QPair<int, bool>> onlineChanges;
    if (becameOnline)
        onlineChanges.append(qMakePair(deviceId, true));

    m_db.transaction();
    QSqlQuery ins(m_db);
    ins.prepare(QStringLiteral(
        "INSERT INTO Reading(device_id,ts,voltage,current,power,energy,temperature,smoke,leakage,quality) "
        "VALUES(?,?,?,?,?,?,?,?,?,?)"));
    ins.addBindValue(rd.deviceId);
    ins.addBindValue(rd.tsMs);
    ins.addBindValue(rd.voltage);
    ins.addBindValue(rd.current);
    ins.addBindValue(rd.power);
    ins.addBindValue(rd.energy);
    ins.addBindValue(rd.temperature);
    ins.addBindValue(rd.smoke ? 1 : 0);
    ins.addBindValue(rd.leakage ? 1 : 0);
    ins.addBindValue(rd.quality);
    const bool readOk = ins.exec();
    if (!readOk)
        qWarning() << "insert reading failed:" << ins.lastError().text();

    if (readOk)
        processReadingAlarms(rd, st, now, raised, recovered);

    if (!m_db.commit())
        qWarning() << "commit telemetry failed:" << m_db.lastError().text();

    for (const QPair<int, bool> &ch : onlineChanges)
        emit deviceOnlineChanged(ch.first, ch.second);
    if (readOk)
        emit readingReady(rd);
    for (const AlarmEvent &a : raised)
        emit alarmRaised(a);
    for (const Recovered &r : recovered)
        emit alarmRecovered(r.id, r.deviceId, r.ruleId);
}

void SimulatorWorker::onTick()
{
    if (!m_socket)
        return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();

    // 连接超时
    if (m_connectRequested && m_socket->state() == QAbstractSocket::ConnectingState
            && now - m_connectStartMs > 5000) {
        m_socket->abort();
        m_connectRequested = false;
        failRunning(QStringLiteral("连接模拟器网关超时（127.0.0.1:45454）。"));
        return;
    }

    // 命令应答超时
    for (auto it = m_pending.begin(); it != m_pending.end();) {
        if (now - it.value().sentAtMs > kCommandTimeoutMs) {
            const int seq = it.key();
            const PendingCommand pending = it.value();
            it = m_pending.erase(it);
            logSystem(QStringLiteral("命令应答超时：seq=%1 command=%2").arg(seq).arg(pending.command));
            if (pending.command == QLatin1String("start_stream")
                    || pending.command == QLatin1String("stop_stream")) {
                failRunning(QStringLiteral("模拟器命令无应答，已重置连接状态。"));
                return;
            }
        } else {
            ++it;
        }
    }

    if (!m_running)
        return;

    // 离线与心跳超时由 Qt 端根据 lastSeen 判断；device_simulator 在离线异常期间
    // 会停止该设备的所有遥测发送，因此 lastSeen 超时会触发离线报警。
    QVector<const RuleState *> offlineRules;
    for (const RuleState &rule : m_rules) {
        if (rule.metric == QLatin1String("offline"))
            offlineRules.append(&rule);
    }
    qint64 defaultOfflineMs = 15000;
    for (const RuleState *rule : offlineRules) {
        if (rule->enabled) {
            defaultOfflineMs = qint64(rule->threshold * 1000);
            break;
        }
    }

    for (auto it = m_devices.begin(); it != m_devices.end(); ++it) {
        DeviceState &st = it.value();
        if (!st.info.enabled)
            continue;

        if (st.lastSeenMs > 0 && now - st.lastSeenMs > defaultOfflineMs && st.online) {
            st.online = false;
            emit deviceOnlineChanged(st.info.id, false);
        }

        for (const RuleState *rule : offlineRules) {
            const bool cond = rule->enabled && st.lastSeenMs > 0
                    && (now - st.lastSeenMs > qint64(rule->threshold * 1000));
            const QString k = key(st.info.id, rule->id);
            if (cond) {
                if (!m_overSince.contains(k))
                    m_overSince.insert(k, now);
                if (now - m_overSince.value(k) >= qint64(rule->durationSec) * 1000LL
                        && !m_active.contains(k)) {
                    const double elapsed = (now - st.lastSeenMs) / 1000.0;
                    const QString msg = st.info.displayRoom() + QLatin1Char(' ') + st.info.deviceNo
                                      + QStringLiteral(" 设备离线：超过 ")
                                      + QString::number(rule->threshold, 'f', 0)
                                      + QStringLiteral(" 秒无数据");
                    const int alarmId = insertAlarm(*rule, st, elapsed, msg, now, QStringLiteral("系统报警"));
                    if (alarmId > 0) {
                        m_active.insert(k, alarmId);
                        AlarmEvent ev;
                        ev.id = alarmId;
                        ev.deviceId = st.info.id;
                        ev.ruleId = rule->id;
                        ev.deviceNo = st.info.deviceNo;
                        ev.roomName = st.info.displayRoom();
                        ev.ruleName = rule->name;
                        ev.level = rule->level;
                        ev.message = msg;
                        ev.value = elapsed;
                        ev.tsMs = now;
                        ev.status = QStringLiteral("未确认");
                        emit alarmRaised(ev);
                    }
                }
            } else {
                m_overSince.remove(k);
                if (m_active.contains(k)) {
                    const int alarmId = m_active.take(k);
                    QSqlQuery upd(m_db);
                    upd.prepare(QStringLiteral(
                        "UPDATE Alarm SET end_ts=?, status='已恢复' WHERE id=? AND status<>'已关闭'"));
                    upd.addBindValue(now);
                    upd.addBindValue(alarmId);
                    upd.exec();
                    emit alarmRecovered(alarmId, st.info.id, rule->id);
                }
            }
        }
    }
}

void SimulatorWorker::sendCommand(const QString &deviceNo, const QString &command,
                                  const QJsonObject &params, int deviceId)
{
    if (!m_socket || m_socket->state() != QAbstractSocket::ConnectedState) {
        logSystem(QStringLiteral("无法发送命令：网关未连接。"));
        return;
    }
    const int seq = m_nextSeq++;
    PendingCommand pending;
    pending.command = command;
    pending.deviceNo = deviceNo;
    pending.sentAtMs = QDateTime::currentMSecsSinceEpoch();
    pending.deviceId = deviceId;
    m_pending.insert(seq, pending);

    QJsonObject payload;
    payload.insert(QStringLiteral("command"), command);
    payload.insert(QStringLiteral("params"), params);
    QJsonObject obj;
    obj.insert(QStringLiteral("protocol"), QStringLiteral("smartdorm-v1"));
    obj.insert(QStringLiteral("msg_type"), QStringLiteral("command"));
    obj.insert(QStringLiteral("device_id"), deviceNo);
    obj.insert(QStringLiteral("seq"), seq);
    obj.insert(QStringLiteral("timestamp"), static_cast<double>(pending.sentAtMs));
    obj.insert(QStringLiteral("payload"), payload);
    sendJson(obj, true);
}

void SimulatorWorker::injectAnomaly(int deviceId, const QString &type, int seconds)
{
    if (!m_running || !m_socket || m_socket->state() != QAbstractSocket::ConnectedState) {
        logSystem(QStringLiteral("无法注入异常：模拟器未连接或数据流未启动。"));
        return;
    }
    const auto it = m_devices.constFind(deviceId);
    if (it == m_devices.constEnd()) {
        logSystem(QStringLiteral("无法注入异常：设备不存在。"));
        return;
    }
    const QString deviceNo = it.value().info.deviceNo;
    QJsonObject params;
    params.insert(QStringLiteral("type"), type);
    params.insert(QStringLiteral("seconds"), qMax(1, seconds));
    sendCommand(deviceNo, QStringLiteral("set_anomaly"), params, deviceId);
}

void SimulatorWorker::clearAnomaly(int deviceId)
{
    if (!m_running || !m_socket || m_socket->state() != QAbstractSocket::ConnectedState) {
        logSystem(QStringLiteral("无法恢复正常：模拟器未连接或数据流未启动。"));
        return;
    }
    const auto it = m_devices.constFind(deviceId);
    if (it == m_devices.constEnd())
        return;
    sendCommand(it.value().info.deviceNo, QStringLiteral("clear_anomaly"), QJsonObject(), deviceId);
}

void SimulatorWorker::sendJson(const QJsonObject &obj, bool showInUi)
{
    if (!m_socket || m_socket->state() != QAbstractSocket::ConnectedState)
        return;
    const QByteArray line = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    m_socket->write(line + '\n');
    logComm(QStringLiteral("TX"), QString::fromUtf8(line), showInUi);
}

void SimulatorWorker::logComm(const QString &direction, const QString &text, bool showInUi)
{
    const QDateTime now = QDateTime::currentDateTime();
    if (m_commFile.isOpen()) {
        const QString fileLine = now.toString(Qt::ISODateWithMs) + QLatin1Char(' ')
                               + direction + QLatin1Char(' ') + text + QLatin1Char('\n');
        m_commFile.write(fileLine.toUtf8());
        m_commFile.flush();
    }
    if (showInUi) {
        QString uiText = text;
        if (uiText.size() > 700)
            uiText = uiText.left(700) + QStringLiteral("...");
        const QString line = QStringLiteral("[%1] %2 %3")
                                 .arg(now.toString(QStringLiteral("HH:mm:ss")), direction, uiText);
        emit communicationLine(line);
    }
}

void SimulatorWorker::logSystem(const QString &text, bool showInUi)
{
    logComm(QStringLiteral("SYS"), text, showInUi);
}
