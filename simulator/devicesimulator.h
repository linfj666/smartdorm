#ifndef DEVICESIMULATOR_H
#define DEVICESIMULATOR_H

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>

class DeviceSimulator : public QObject
{
    Q_OBJECT
public:
    explicit DeviceSimulator(quint16 port, QObject *parent = nullptr);
    ~DeviceSimulator() override;

    bool start();
    quint16 port() const { return m_port; }

public slots:
    void saveState() const;

private slots:
    void onNewConnection();
    void onReadyRead();
    void onDisconnected();
    void onTick();

private:
    struct Device {
        QString id;
        QString building;
        QString room;
        int floor = 0;
        double ratedPowerW = 1000.0;
        double baseLoadW = 150.0;
        double energyKwh = 0.0;
        QString anomaly;
        qint64 anomalyUntilMs = 0;
        int seq = 0;
    };

    void loadConfig();
    void loadState();
    QByteArray jsonLine(const QJsonObject &obj) const;
    void sendToSocket(QTcpSocket *socket, const QJsonObject &obj);
    void sendToAll(const QJsonObject &obj);
    void handleLine(QTcpSocket *socket, const QByteArray &line);
    void handleCommand(QTcpSocket *socket, const QJsonObject &obj);
    void sendAck(QTcpSocket *socket, const QString &deviceId, int seq, const QString &command,
                 bool ok, const QString &error = QString(), const QJsonObject &extra = QJsonObject());
    QJsonObject buildTelemetry(int index, qint64 now, double dt);
    int onlineDeviceCount() const;
    QString statePath() const;
    bool isKnownAnomaly(const QString &type) const;

    quint16 m_port = 45454;
    QTcpServer m_server;
    QTimer m_timer;
    QList<Device> m_devices;
    QHash<QString, int> m_index;
    QHash<QTcpSocket *, QByteArray> m_buffers;
    QHash<QTcpSocket *, bool> m_clients;
    QRandomGenerator m_rng;
    bool m_streaming = false;
    qint64 m_lastTickMs = 0;
    qint64 m_lastHeartbeatMs = 0;
    int m_gatewaySeq = 0;
    int m_tickCount = 0;
};

#endif // DEVICESIMULATOR_H
