#include "dialogs.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

RoomDialog::RoomDialog(QWidget *parent, const QVector<BuildingInfo> &buildings, const RoomInfo *existing)
    : QDialog(parent)
{
    setWindowTitle(existing ? QStringLiteral("修改房间") : QStringLiteral("添加房间"));
    setMinimumWidth(380);

    auto *layout = new QVBoxLayout(this);
    auto *form = new QFormLayout;

    m_building = new QComboBox(this);
    for (const BuildingInfo &b : buildings)
        m_building->addItem(b.name, b.id);
    m_floor = new QSpinBox(this);
    m_floor->setRange(1, 99);
    m_floor->setValue(1);
    m_roomNo = new QLineEdit(this);
    m_roomNo->setPlaceholderText(QStringLiteral("例如 101"));
    m_status = new QComboBox(this);
    m_status->addItem(QStringLiteral("启用"), 1);
    m_status->addItem(QStringLiteral("停用"), 0);

    form->addRow(QStringLiteral("楼栋："), m_building);
    form->addRow(QStringLiteral("楼层："), m_floor);
    form->addRow(QStringLiteral("房间号："), m_roomNo);
    form->addRow(QStringLiteral("状态："), m_status);
    layout->addLayout(form);

    if (existing) {
        const int idx = m_building->findData(existing->buildingId);
        if (idx >= 0)
            m_building->setCurrentIndex(idx);
        m_floor->setValue(existing->floor);
        m_roomNo->setText(existing->roomNo);
        m_status->setCurrentIndex(m_status->findData(existing->status));
    }

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    if (auto *ok = buttons->button(QDialogButtonBox::Ok))
        ok->setText(QStringLiteral("确定"));
    if (auto *cancel = buttons->button(QDialogButtonBox::Cancel))
        cancel->setText(QStringLiteral("取消"));
    connect(buttons, &QDialogButtonBox::accepted, this, &RoomDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

int RoomDialog::buildingId() const
{
    return m_building->currentData().toInt();
}

int RoomDialog::floor() const
{
    return m_floor->value();
}

QString RoomDialog::roomNo() const
{
    return m_roomNo->text().trimmed();
}

int RoomDialog::status() const
{
    return m_status->currentData().toInt();
}

void RoomDialog::accept()
{
    if (buildingId() <= 0) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请选择楼栋"));
        return;
    }
    if (roomNo().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("房间号不能为空"));
        return;
    }
    QDialog::accept();
}

DeviceDialog::DeviceDialog(QWidget *parent, const QVector<RoomInfo> &rooms, const DeviceInfo *existing)
    : QDialog(parent)
{
    setWindowTitle(existing ? QStringLiteral("修改设备") : QStringLiteral("添加设备"));
    setMinimumWidth(400);

    auto *layout = new QVBoxLayout(this);
    auto *form = new QFormLayout;

    m_room = new QComboBox(this);
    for (const RoomInfo &r : rooms)
        m_room->addItem(r.displayName(), r.id);
    m_deviceNo = new QLineEdit(this);
    m_deviceNo->setPlaceholderText(QStringLiteral("例如 D1-101"));
    m_type = new QLineEdit(this);
    m_type->setText(QStringLiteral("智能电表"));
    m_ratedPower = new QDoubleSpinBox(this);
    m_ratedPower->setRange(1, 100000);
    m_ratedPower->setDecimals(1);
    m_ratedPower->setSuffix(QStringLiteral(" W"));
    m_ratedPower->setValue(1200);
    m_enabled = new QCheckBox(QStringLiteral("启用该设备"), this);
    m_enabled->setChecked(true);

    form->addRow(QStringLiteral("所属房间："), m_room);
    form->addRow(QStringLiteral("设备编号："), m_deviceNo);
    form->addRow(QStringLiteral("设备类型："), m_type);
    form->addRow(QStringLiteral("额定功率："), m_ratedPower);
    form->addRow(QString(), m_enabled);
    layout->addLayout(form);

    if (existing) {
        const int idx = m_room->findData(existing->roomId);
        if (idx >= 0)
            m_room->setCurrentIndex(idx);
        m_deviceNo->setText(existing->deviceNo);
        m_type->setText(existing->type);
        m_ratedPower->setValue(existing->ratedPower);
        m_enabled->setChecked(existing->enabled);
    }

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    if (auto *ok = buttons->button(QDialogButtonBox::Ok))
        ok->setText(QStringLiteral("确定"));
    if (auto *cancel = buttons->button(QDialogButtonBox::Cancel))
        cancel->setText(QStringLiteral("取消"));
    connect(buttons, &QDialogButtonBox::accepted, this, &DeviceDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

int DeviceDialog::roomId() const
{
    return m_room->currentData().toInt();
}

QString DeviceDialog::deviceNo() const
{
    return m_deviceNo->text().trimmed();
}

QString DeviceDialog::deviceType() const
{
    return m_type->text().trimmed();
}

double DeviceDialog::ratedPower() const
{
    return m_ratedPower->value();
}

bool DeviceDialog::enabled() const
{
    return m_enabled->isChecked();
}

void DeviceDialog::accept()
{
    if (roomId() <= 0) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请选择所属房间"));
        return;
    }
    if (deviceNo().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("设备编号不能为空"));
        return;
    }
    QDialog::accept();
}
