#ifndef WORKER_H
#define WORKER_H

#include <QHash>
#include <QObject>
#include <QRandomGenerator>
#include <QSqlDatabase>
#include <QString>
#include <QTimer>
#include <QVector>

#include "models.h"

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

private slots:
    void onTick();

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
    struct OverrideState {
        QString type;
        qint64 expireMs = 0;
    };

    void loadConfig();
    void loadActiveAlarms();
    double loadLastEnergy(int deviceId) const;
    QString key(int deviceId, int ruleId) const;
    double metricValue(const Reading &r, const RuleState &rule) const;
    bool evalCondition(double value, const RuleState &rule) const;
    QString metricUnit(const QString &metric) const;
    QString ruleMessage(const RuleState &rule, const DeviceState &dev, const Reading &r) const;

    QSqlDatabase m_db;
    QTimer *m_timer = nullptr;
    QHash<int, DeviceState> m_devices;
    QVector<RuleState> m_rules;
    QHash<int, OverrideState> m_overrides;
    QHash<QString, int> m_active;
    QHash<QString, qint64> m_overSince;
    QRandomGenerator m_rng;
    bool m_running = false;
    qint64 m_lastTickMs = 0;
};

#endif // WORKER_H
