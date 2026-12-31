#ifndef WORKER_H
#define WORKER_H

#include <QAbstractSocket>
#include <QByteArray>
#include <QFile>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QSqlDatabase>
#include <QString>
#include <QTimer>
#include <QVector>

#include "models.h"

class QTcpSocket;

/**
 * 模拟器网关客户端 + 报警规则引擎。
 *
 * 模拟器是独立的 device_simulator 进程，通过 TCP（127.0.0.1:45454）
 * 发送以换行分隔的 JSON 遥测/心跳消息；本类在 QThread 中接收、解析、
 * 更新设备状态、执行报警规则并写入 SQLite。UI 通过命令消息控制设备
 * 模拟器（start_stream / stop_stream / set_anomaly / clear_anomaly）。
 */
class SimulatorWorker : public QObject
{
    Q_OBJECT
public:
    explicit SimulatorWorker(QObject *parent = nullptr);
    ~SimulatorWorker() override;

public slots:
    void initialize();
    void shutdown();
    void startSimulation();
    void stopSimulation();
    void reloadConfig();
    void injectAnomaly(int deviceId, const QString &type, int seconds);
    void clearAnomaly(int deviceId);

signals:
    void readingReady(const Reading &reading);
    void alarmRaised(const AlarmEvent &alarm);
    void alarmRecovered(int alarmId, int deviceId, int ruleId);
    void simulatorStateChanged(bool running);
    void deviceOnlineChanged(int deviceId, bool online);
    void communicationLine(const QString &line);

private slots:
    void onTick();
    void onConnected();
    void onDisconnected();
    void onSocketError(QAbstractSocket::SocketError error);
    void onReadyRead();

private:
    struct DeviceState {
        DeviceInfo info;
        double energy = 0;
        qint64 lastSeenMs = 0;
        bool online = false;
    };
    struct RuleState {
        int id = 0;
        QString name;
        QString metric;
        QString comparator;
        double threshold = 0;
        int durationSec = 0;
        QString level;
        bool enabled = true;
    };
    struct PendingCommand {
        QString command;
        QString deviceNo;
        qint64 sentAtMs = 0;
        int deviceId = 0;
    };
    struct Recovered {
        int id;
        int deviceId;
        int ruleId;
    };

    void loadConfig();
    void loadActiveAlarms();
    double loadLastEnergy(int deviceId) const;
    QString key(int deviceId, int ruleId) const;
    double metricValue(const Reading &r, const RuleState &rule) const;
    bool evalCondition(double value, const RuleState &rule) const;
    QString ruleMessage(const RuleState &rule, const DeviceState &dev, const Reading &r) const;
    int insertAlarm(const RuleState &rule, const DeviceState &dev, double value,
                    const QString &message, qint64 now, const QString &source);
    void handleLine(const QByteArray &line);
    void handleTelemetry(const QJsonObject &obj);
    void handleHeartbeat(const QJsonObject &obj);
    void handleAck(const QJsonObject &obj);
    void processReadingAlarms(const Reading &rd, DeviceState &st, qint64 now,
                              QVector<AlarmEvent> &raised, QVector<Recovered> &recovered);
    void sendCommand(const QString &deviceNo, const QString &command,
                     const QJsonObject &params, int deviceId = 0);
    void sendJson(const QJsonObject &obj, bool showInUi = true);
    void logComm(const QString &direction, const QString &text, bool showInUi = true);
    void logSystem(const QString &text, bool showInUi = true);
    void markAllOffline();
    void resetDevicesForStart(qint64 now);
    void failRunning(const QString &reason);

    QSqlDatabase m_db;
    QTimer *m_timer = nullptr;
    QTcpSocket *m_socket = nullptr;
    QFile m_commFile;
    QByteArray m_readBuffer;

    QHash<int, DeviceState> m_devices;
    QHash<QString, int> m_deviceNoToId;
    QVector<RuleState> m_rules;
    QHash<QString, int> m_active;
    QHash<QString, qint64> m_overSince;
    QHash<int, PendingCommand> m_pending;
    int m_nextSeq = 1;
    int m_telemetryUiCounter = 0;

    bool m_running = false;
    bool m_connectRequested = false;
    bool m_shuttingDown = false;
    qint64 m_connectStartMs = 0;
    QString m_host = QStringLiteral("127.0.0.1");
    quint16 m_port = 45454;
};

#endif // WORKER_H
