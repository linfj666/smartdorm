#ifndef DIALOGS_H
#define DIALOGS_H

#include <QDialog>
#include <QVector>
#include "models.h"

class QComboBox;
class QLineEdit;
class QSpinBox;
class QDoubleSpinBox;
class QCheckBox;

class RoomDialog : public QDialog
{
public:
    RoomDialog(QWidget *parent, const QVector<BuildingInfo> &buildings, const RoomInfo *existing = nullptr);
    int buildingId() const;
    int floor() const;
    QString roomNo() const;
    int status() const;

    void accept() override;

private:
    QComboBox *m_building = nullptr;
    QSpinBox *m_floor = nullptr;
    QLineEdit *m_roomNo = nullptr;
    QComboBox *m_status = nullptr;
};

class DeviceDialog : public QDialog
{
public:
    DeviceDialog(QWidget *parent, const QVector<RoomInfo> &rooms, const DeviceInfo *existing = nullptr);
    int roomId() const;
    QString deviceNo() const;
    QString deviceType() const;
    double ratedPower() const;
    bool enabled() const;

    void accept() override;

private:
    QComboBox *m_room = nullptr;
    QLineEdit *m_deviceNo = nullptr;
    QLineEdit *m_type = nullptr;
    QDoubleSpinBox *m_ratedPower = nullptr;
    QCheckBox *m_enabled = nullptr;
};

#endif // DIALOGS_H
