#ifndef MODELS_H
#define MODELS_H

#include <QMetaType>
#include <QString>

struct UserInfo {
    int id = 0;
    QString username;
    QString fullName;
    QString role;      // admin / manager / student
    int roomId = 0;    // 学生账号绑定的房间，管理员/宿管为 0
    bool isValid() const { return id > 0; }
};

struct BuildingInfo {
    int id = 0;
    QString name;
};

struct RoomInfo {
    int id = 0;
    int buildingId = 0;
    QString buildingName;
    int floor = 0;
    QString roomNo;
    int status = 1;    // 1 启用, 0 停用
    QString displayName() const { return buildingName + QStringLiteral(" ") + roomNo; }
};

struct DeviceInfo {
    int id = 0;
    int roomId = 0;
    QString deviceNo;
    QString type;
    double ratedPower = 0;
    bool enabled = true;
    int buildingId = 0;
    QString buildingName;
    int floor = 0;
    QString roomNo;
    QString displayRoom() const { return buildingName + QStringLiteral(" ") + roomNo; }
    QString displayName() const { return displayRoom() + QStringLiteral(" / ") + deviceNo; }
};

struct Reading {
    int deviceId = 0;
    qint64 tsMs = 0;
    double voltage = 0;
    double current = 0;
    double power = 0;
    double energy = 0;
    double temperature = 0;
    bool smoke = false;
    bool leakage = false;
    QString quality;
};

struct AlarmEvent {
    int id = 0;
    int deviceId = 0;
    int ruleId = 0;
    QString deviceNo;
    QString roomName;
    QString ruleName;
    QString level;
    QString message;
    double value = 0;
    qint64 tsMs = 0;
    QString status;
};

Q_DECLARE_METATYPE(Reading)
Q_DECLARE_METATYPE(AlarmEvent)

#endif // MODELS_H
