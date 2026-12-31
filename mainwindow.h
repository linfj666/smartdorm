#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QMainWindow>
#include <QPair>
#include <QSet>
#include <QString>
#include <QVector>

#include "models.h"

class QCheckBox;
class QComboBox;
class QDateTimeEdit;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTableWidget;
class QTableView;
class QThread;
class QTimer;
class QTreeWidget;
class QWidget;

class QChart;
class QChartView;
class QDateTimeAxis;
class QLineSeries;
class QValueAxis;

class SimulatorWorker;
class SimpleTableModel;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    enum PageIndex {
        PageDashboard = 0,
        PageRealtime,
        PageRooms,
        PageDevices,
        PageRules,
        PageAlarms,
        PageHistory,
        PageSimulator,
        PageSettings,
        PageEvents,
        PageStudentHome,
        PageStudentUsage,
        PageStudentPayment,
        PageStudentAlarms
    };

private slots:
    void onLoginClicked();
    void onLogoutClicked();
    void onNavChanged(int row);
    void onSimulatorToggle();
    void onSimulatorStateChanged(bool running);
    void onReadingReady(const Reading &reading);
    void onAlarmRaised(const AlarmEvent &alarm);
    void onAlarmRecovered(int alarmId, int deviceId, int ruleId);
    void onDeviceOnlineChanged(int deviceId, bool online);
    void onUiTick();

    void onTreeSelectionChanged();
    void onChartMetricChanged();

    void onRoomAdd();
    void onRoomEdit();
    void onRoomDelete();

    void onDeviceAdd();
    void onDeviceEdit();
    void onDeviceDelete();

    void onSaveRules();

    void onAlarmFilterChanged();
    void onAlarmSelectionChanged();
    void onAlarmAck();
    void onAlarmClose();

    void onHistoryQuery();
    void onHistoryExport();
    void onSimClear();
    void onSoundToggled(bool on);
    void onStudentUsageQuery();
    void onStudentPay();
    void onStudentAlarmFilterChanged();
    void onStudentReport();

private:
    QWidget *createLoginPage();
    QWidget *createMainShell();
    QWidget *createDashboardPage();
    QWidget *createRealtimePage();
    QWidget *createRoomPage();
    QWidget *createDevicePage();
    QWidget *createRulePage();
    QWidget *createAlarmPage();
    QWidget *createHistoryPage();
    QWidget *createSimulatorPage();
    QWidget *createSettingsPage();
    QWidget *createEventPage();
    QWidget *createStudentHomePage();
    QWidget *createStudentUsagePage();
    QWidget *createStudentPaymentPage();
    QWidget *createStudentAlarmsPage();
    QWidget *createCard(const QString &title, QLabel *&valueLabel, const QString &valueText);

    void buildNavForRole();
    void switchPage(int index);
    void loadStaticData();
    void rebuildRoomTree();
    void rebuildRoomCombos();
    void rebuildDeviceCombos();
    void rebuildLiveTable();
    void updateLiveTable();
    void refreshRoomsTable();
    void refreshDevicesTable();
    void refreshRulesTable();
    void refreshAlarms();
    void refreshDashboard();
    void refreshEvents();
    void refreshStudentHome();
    void refreshStudentPayment();
    void refreshStudentAlarms();
    void refreshDevicesLastSeen();
    void updateChart();
    void updateSimulatorDeviceCombo();
    void updateTopUserLabel();
    void setSimRunningUi(bool running);
    void injectSimAnomaly(const QString &type, int seconds);
    void showToast(const QString &text);
    void applyGlobalStyle();
    QString roomName(int roomId) const;
    int deviceRoomId(int deviceId) const;
    double roomLatestEnergyTotal(int roomId) const;
    double roomEnergyBetween(int roomId, qint64 beginMs, qint64 endMs) const;
    double roomPaidTotal(int roomId) const;

    QStackedWidget *m_root = nullptr;
    QWidget *m_loginPage = nullptr;
    QWidget *m_shell = nullptr;

    QLineEdit *m_loginUser = nullptr;
    QLineEdit *m_loginPwd = nullptr;
    QLabel *m_loginMsg = nullptr;

    QListWidget *m_nav = nullptr;
    QStackedWidget *m_pages = nullptr;
    QLabel *m_pageTitle = nullptr;
    QLabel *m_userLabel = nullptr;
    QPushButton *m_btnSimToggle = nullptr;
    QPushButton *m_btnLogout = nullptr;
    QLabel *m_alarmBanner = nullptr;
    QTimer *m_bannerTimer = nullptr;

    QLabel *m_cardPower = nullptr;
    QLabel *m_cardEnergy = nullptr;
    QLabel *m_cardOnline = nullptr;
    QLabel *m_cardAlarm = nullptr;
    QTableWidget *m_recentAlarmTable = nullptr;

    QTreeWidget *m_roomTree = nullptr;
    QTableWidget *m_liveTable = nullptr;
    QChartView *m_chartView = nullptr;
    QChart *m_chart = nullptr;
    QLineSeries *m_chartSeries = nullptr;
    QDateTimeAxis *m_axisX = nullptr;
    QValueAxis *m_axisY = nullptr;
    QComboBox *m_chartMetric = nullptr;
    QVector<int> m_scopeDevices;
    QHash<int, int> m_liveRowByDevice;
    QList<QPair<qint64, double>> m_chartPoints;

    QTableWidget *m_roomTable = nullptr;
    QTableWidget *m_deviceTable = nullptr;
    QTableWidget *m_ruleTable = nullptr;

    QComboBox *m_alarmStatusFilter = nullptr;
    QTableView *m_alarmTable = nullptr;
    SimpleTableModel *m_alarmModel = nullptr;
    QPushButton *m_btnAck = nullptr;
    QPushButton *m_btnClose = nullptr;
    QHash<int, QString> m_alarmStatus;

    QComboBox *m_historyRoom = nullptr;
    QDateTimeEdit *m_historyStart = nullptr;
    QDateTimeEdit *m_historyEnd = nullptr;
    QTableView *m_historyTable = nullptr;
    SimpleTableModel *m_historyModel = nullptr;
    QLabel *m_historyCount = nullptr;

    QPushButton *m_simTogglePage = nullptr;
    QLabel *m_simStateLabel = nullptr;
    QComboBox *m_simDevice = nullptr;
    QLabel *m_simActionLabel = nullptr;
    QPlainTextEdit *m_commLog = nullptr;

    QCheckBox *m_soundCheck = nullptr;
    QLabel *m_settingsUser = nullptr;
    QSpinBox *m_refreshSpin = nullptr;
    QTableWidget *m_eventTable = nullptr;

    // 学生端
    QLabel *m_stuHomeTitle = nullptr;
    QLabel *m_stuCardPower = nullptr;
    QLabel *m_stuCardEnergy = nullptr;
    QLabel *m_stuCardTemp = nullptr;
    QLabel *m_stuCardOnline = nullptr;
    QLabel *m_stuCardDue = nullptr;
    QTableWidget *m_stuHomeDeviceTable = nullptr;
    QTableWidget *m_stuHomeAlarmTable = nullptr;

    QLabel *m_stuUsageRoom = nullptr;
    QDateTimeEdit *m_stuUsageStart = nullptr;
    QDateTimeEdit *m_stuUsageEnd = nullptr;
    QLabel *m_stuUsageSummary = nullptr;
    QTableView *m_stuUsageTable = nullptr;
    SimpleTableModel *m_stuUsageModel = nullptr;

    QLabel *m_stuPayRoom = nullptr;
    QLabel *m_stuPayUsage = nullptr;
    QLabel *m_stuPayPrice = nullptr;
    QLabel *m_stuPayPayable = nullptr;
    QLabel *m_stuPayPaid = nullptr;
    QLabel *m_stuPayDue = nullptr;
    QLabel *m_stuPayCredit = nullptr;
    QDoubleSpinBox *m_stuPayAmount = nullptr;
    QPushButton *m_stuPayButton = nullptr;
    QTableWidget *m_stuPayTable = nullptr;

    QComboBox *m_stuAlarmFilter = nullptr;
    QTableWidget *m_stuAlarmTable = nullptr;

    QHash<int, Reading> m_latest;
    QHash<int, bool> m_online;
    QVector<BuildingInfo> m_buildings;
    QVector<RoomInfo> m_rooms;
    QVector<DeviceInfo> m_devices;

    UserInfo m_user;
    bool m_loggedIn = false;
    bool m_simRunning = false;
    bool m_soundOn = true;

    SimulatorWorker *m_worker = nullptr;
    QThread *m_workerThread = nullptr;
    QTimer *m_uiTimer = nullptr;
};

#endif // MAINWINDOW_H
