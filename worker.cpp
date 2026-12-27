#include "worker.h"
#include "database.h"

#include <QDateTime>
#include <QDebug>
#include <QPair>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <QtMath>

SimulatorWorker::SimulatorWorker(QObject *parent)
    : QObject(parent)
    , m_rng(QRandomGenerator::securelySeeded())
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

    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, &SimulatorWorker::onTick);
}

void SimulatorWorker::shutdown()
{
    if (m_timer)
        m_timer->stop();
    m_running = false;
    if (m_db.isOpen())
        m_db.close();
    m_db = QSqlDatabase();
    QSqlDatabase::removeDatabase(QStringLiteral("acq"));
}

void SimulatorWorker::startSimulation()
{
    if (m_running)
        return;
    m_running = true;
    m_lastTickMs = QDateTime::currentMSecsSinceEpoch();
    if (m_timer)
        m_timer->start(1000);
    emit simulatorStateChanged(true);
}

void SimulatorWorker::stopSimulation()
{
    if (!m_running)
        return;
    m_running = false;
    if (m_timer)
        m_timer->stop();
    m_overrides.clear();

    QVector<int> offline;
    for (auto it = m_devices.begin(); it != m_devices.end(); ++it) {
        if (it.value().online) {
            it.value().online = false;
            offline.append(it.key());
        }
    }
    emit simulatorStateChanged(false);
    for (int id : offline)
        emit deviceOnlineChanged(id, false);
}

void SimulatorWorker::reloadConfig()
{
    loadConfig();
}

void SimulatorWorker::injectAnomaly(int deviceId, const QString &type, int seconds)
{
    if (!m_devices.contains(deviceId))
        return;
    if (type.isEmpty() || type == QStringLiteral("恢复")) {
        m_overrides.remove(deviceId);
        return;
    }
    OverrideState ov;
    ov.type = type;
    ov.expireMs = QDateTime::currentMSecsSinceEpoch() + qMax(1, seconds) * 1000LL;
    m_overrides.insert(deviceId, ov);
}

void SimulatorWorker::clearAnomaly(int deviceId)
{
    m_overrides.remove(deviceId);
}

void SimulatorWorker::loadConfig()
{
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "SELECT d.id,d.room_id,d.device_no,d.type,d.rated_power,d.enabled,"
        "d.room_id,r.floor,r.room_no,b.id,b.name "
        "FROM Device d LEFT JOIN Room r ON r.id=d.room_id "
        "LEFT JOIN Building b ON b.id=r.building_id "
        "ORDER BY b.id,r.floor,r.room_no,d.id"));
    if (!q.exec())
        qWarning() << "load devices failed:" << q.lastError().text();

    QHash<int, DeviceState> newDevices;
    QVector<int> becameOffline;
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
        if (m_devices.contains(deviceId))
            state = m_devices.value(deviceId);
        else
            state.energy = loadLastEnergy(deviceId);
        state.info = info;
        if (state.online && !info.enabled) {
            state.online = false;
            becameOffline.append(deviceId);
        }
        newDevices.insert(deviceId, state);
    }
    m_devices = newDevices;
    for (int id : becameOffline)
        emit deviceOnlineChanged(id, false);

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
    while (q.next()) {
        m_active.insert(key(q.value(1).toInt(), q.value(2).toInt()), q.value(0).toInt());
    }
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

QString SimulatorWorker::metricUnit(const QString &metric) const
{
    if (metric == QLatin1String("voltage"))
        return QStringLiteral("V");
    if (metric == QLatin1String("current"))
        return QStringLiteral("A");
    if (metric == QLatin1String("power"))
        return QStringLiteral("W");
    if (metric == QLatin1String("temperature"))
        return QStringLiteral("℃");
    if (metric == QLatin1String("offline"))
        return QStringLiteral("秒");
    return QString();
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
    const QString unit = metricUnit(rule.metric);
    const QString cur = QString::number(value, 'f', 1);
    const QString thr = QString::number(rule.threshold, 'f', 1);
    return prefix + QStringLiteral("当前 ") + cur + QLatin1Char(' ') + unit
         + QStringLiteral("，阈值 ") + thr + QLatin1Char(' ') + unit;
}

void SimulatorWorker::onTick()
{
    if (!m_running)
        return;

    const qint64 now = QDateTime::currentMSecsSinceEpoch();

    // 清理过期的异常覆盖
    for (auto it = m_overrides.begin(); it != m_overrides.end();) {
        if (it->expireMs <= now)
            it = m_overrides.erase(it);
        else
            ++it;
    }

    QVector<Reading> readings;
    QVector<QPair<int, bool>> onlineChanges;
    QVector<AlarmEvent> raised;

    struct Recovered {
        int id;
        int deviceId;
        int ruleId;
    };
    QVector<Recovered> recovered;

    m_db.transaction();

    QSqlQuery readQuery(m_db);
    readQuery.prepare(QStringLiteral(
        "INSERT INTO Reading(device_id,ts,voltage,current,power,energy,temperature,smoke,leakage,quality) "
        "VALUES(?,?,?,?,?,?,?,?,?,?)"));
    QSqlQuery alarmQuery(m_db);
    alarmQuery.prepare(QStringLiteral(
        "INSERT INTO Alarm(device_id,room_id,rule_id,level,message,value,start_ts,status) "
        "VALUES(?,?,?,?,?,?,?,?)"));

    for (auto it = m_devices.begin(); it != m_devices.end(); ++it) {
        DeviceState &st = it.value();
        if (!st.info.enabled)
            continue;

        const QString overrideType = m_overrides.contains(st.info.id) ? m_overrides.value(st.info.id).type : QString();
        if (overrideType == QLatin1String("offline"))
            continue;   // 模拟离线：不产生数据，也不更新 lastSeen

        double voltage = 220.0 + (m_rng.generateDouble() * 4.0 - 2.0);
        double power = 120.0 + m_rng.generateDouble() * 200.0 + (st.info.id % 7) * 10.0;
        double temperature = 27.0 + m_rng.generateDouble() * 5.0;
        double current = power / voltage;
        bool smoke = false;
        bool leakage = false;

        if (overrideType == QLatin1String("overvoltage")) {
            voltage = 260.0 + m_rng.generateDouble() * 3.0;
            power = 600.0 + m_rng.generateDouble() * 100.0;
            current = power / voltage;
        } else if (overrideType == QLatin1String("undervoltage")) {
            voltage = 178.0 + m_rng.generateDouble() * 2.0;
            power = 500.0 + m_rng.generateDouble() * 80.0;
            current = power / voltage;
        } else if (overrideType == QLatin1String("overcurrent")) {
            voltage = 220.0;
            current = 17.0 + m_rng.generateDouble() * 1.0;
            power = voltage * current;
        } else if (overrideType == QLatin1String("overpower")) {
            voltage = 220.0;
            power = 3200.0 + m_rng.generateDouble() * 200.0;
            current = power / voltage;
        } else if (overrideType == QLatin1String("overtemperature")) {
            temperature = 68.0 + m_rng.generateDouble() * 4.0;
            power = 600.0;
            current = power / voltage;
        } else if (overrideType == QLatin1String("smoke")) {
            smoke = true;
            temperature = 38.0;
        } else if (overrideType == QLatin1String("leakage")) {
            leakage = true;
        }

        double dt = 1.0;
        if (m_lastTickMs > 0)
            dt = qBound(0.2, (now - m_lastTickMs) / 1000.0, 5.0);
        st.energy += (power / 1000.0) * (dt / 3600.0);
        st.lastSeenMs = now;
        if (!st.online) {
            st.online = true;
            onlineChanges.append(qMakePair(st.info.id, true));
        }

        Reading rd;
        rd.deviceId = st.info.id;
        rd.tsMs = now;
        rd.voltage = voltage;
        rd.current = current;
        rd.power = power;
        rd.energy = st.energy;
        rd.temperature = temperature;
        rd.smoke = smoke;
        rd.leakage = leakage;
        rd.quality = QStringLiteral("OK");
        readings.append(rd);

        readQuery.bindValue(0, rd.deviceId);
        readQuery.bindValue(1, rd.tsMs);
        readQuery.bindValue(2, rd.voltage);
        readQuery.bindValue(3, rd.current);
        readQuery.bindValue(4, rd.power);
        readQuery.bindValue(5, rd.energy);
        readQuery.bindValue(6, rd.temperature);
        readQuery.bindValue(7, rd.smoke ? 1 : 0);
        readQuery.bindValue(8, rd.leakage ? 1 : 0);
        readQuery.bindValue(9, rd.quality);
        if (!readQuery.exec())
            qWarning() << "insert reading failed:" << readQuery.lastError().text();

        // 逐条规则判断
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
                        QString msg = ruleMessage(rule, st, rd);
                        if (rule.metric == QLatin1String("smoke") || rule.metric == QLatin1String("leakage"))
                            msg = st.info.displayRoom() + QLatin1Char(' ') + st.info.deviceNo
                                + QLatin1Char(' ') + rule.name + QStringLiteral("：")
                                + (rule.metric == QLatin1String("smoke") ? QStringLiteral("检测到烟雾")
                                                                       : QStringLiteral("检测到漏电"));
                        alarmQuery.bindValue(0, st.info.id);
                        alarmQuery.bindValue(1, st.info.roomId);
                        alarmQuery.bindValue(2, rule.id);
                        alarmQuery.bindValue(3, rule.level);
                        alarmQuery.bindValue(4, msg);
                        alarmQuery.bindValue(5, value);
                        alarmQuery.bindValue(6, now);
                        alarmQuery.bindValue(7, QStringLiteral("未确认"));
                        if (alarmQuery.exec()) {
                            const int alarmId = alarmQuery.lastInsertId().toInt();
                            m_active.insert(k, alarmId);
                            AlarmEvent ev;
                            ev.id = alarmId;
                            ev.deviceId = st.info.id;
                            ev.ruleId = rule.id;
                            ev.deviceNo = st.info.deviceNo;
                            ev.roomName = st.info.displayRoom();
                            ev.ruleName = rule.name;
                            ev.level = rule.level;
                            ev.message = msg;
                            ev.value = value;
                            ev.tsMs = now;
                            ev.status = QStringLiteral("未确认");
                            raised.append(ev);
                        } else {
                            qWarning() << "insert alarm failed:" << alarmQuery.lastError().text();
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

    // 离线判断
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
            onlineChanges.append(qMakePair(st.info.id, false));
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
                    alarmQuery.bindValue(0, st.info.id);
                    alarmQuery.bindValue(1, st.info.roomId);
                    alarmQuery.bindValue(2, rule->id);
                    alarmQuery.bindValue(3, rule->level);
                    alarmQuery.bindValue(4, msg);
                    alarmQuery.bindValue(5, elapsed);
                    alarmQuery.bindValue(6, now);
                    alarmQuery.bindValue(7, QStringLiteral("未确认"));
                    if (alarmQuery.exec()) {
                        const int alarmId = alarmQuery.lastInsertId().toInt();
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
                        raised.append(ev);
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
                    recovered.append(Recovered{alarmId, st.info.id, rule->id});
                }
            }
        }
    }

    m_lastTickMs = now;
    if (!m_db.commit())
        qWarning() << "commit failed:" << m_db.lastError().text();

    for (const Reading &r : readings)
        emit readingReady(r);
    for (const QPair<int, bool> &ch : onlineChanges)
        emit deviceOnlineChanged(ch.first, ch.second);
    for (const AlarmEvent &a : raised)
        emit alarmRaised(a);
    for (const Recovered &r : recovered)
        emit alarmRecovered(r.id, r.deviceId, r.ruleId);
}
