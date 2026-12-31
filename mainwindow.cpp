#include "mainwindow.h"
#include "database.h"
#include "dialogs.h"
#include "tablemodel.h"
#include "worker.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDate>
#include <QDateTime>
#include <QDateTimeEdit>
#include <QDebug>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFrame>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMap>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSqlError>
#include <QSqlQuery>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTableWidget>
#include <QTableView>
#include <QTextEdit>
#include <QTextStream>
#include <QThread>
#include <QTime>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QVariant>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QDateTimeAxis>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>

static const int kScopeType = Qt::UserRole;
static const int kScopeId = Qt::UserRole + 1;
static const int kScopeFloor = Qt::UserRole + 2;
static const double kElectricityPrice = 0.60;   // 演示电价：元/kWh

static double roundMoney(double value)
{
    return qRound64(value * 100.0) / 100.0;
}

static QString moneyText(double value)
{
    return QStringLiteral("¥") + QString::number(value, 'f', 2);
}

static QStringList pageNames()
{
    return {
        QStringLiteral("总览"),
        QStringLiteral("实时监测"),
        QStringLiteral("房间管理"),
        QStringLiteral("设备管理"),
        QStringLiteral("报警规则"),
        QStringLiteral("报警中心"),
        QStringLiteral("历史查询"),
        QStringLiteral("模拟器"),
        QStringLiteral("设置"),
        QStringLiteral("操作日志"),
        QStringLiteral("我的宿舍"),
        QStringLiteral("用电查询"),
        QStringLiteral("电费缴纳"),
        QStringLiteral("我的报警")
    };
}

static QString metricLabel(const QString &m)
{
    if (m == QLatin1String("voltage")) return QStringLiteral("电压");
    if (m == QLatin1String("current")) return QStringLiteral("电流");
    if (m == QLatin1String("power")) return QStringLiteral("功率");
    if (m == QLatin1String("temperature")) return QStringLiteral("温度");
    if (m == QLatin1String("smoke")) return QStringLiteral("烟雾");
    if (m == QLatin1String("leakage")) return QStringLiteral("漏电");
    if (m == QLatin1String("offline")) return QStringLiteral("设备离线");
    return m;
}

static QString comparatorLabel(const QString &c)
{
    if (c == QLatin1String(">")) return QStringLiteral(">");
    if (c == QLatin1String("<")) return QStringLiteral("<");
    if (c == QLatin1String(">=")) return QStringLiteral("≥");
    if (c == QLatin1String("<=")) return QStringLiteral("≤");
    if (c == QLatin1String("==")) return QStringLiteral("=");
    return c;
}

static QString formatTime(qint64 ms)
{
    if (ms <= 0)
        return QStringLiteral("—");
    return QDateTime::fromMSecsSinceEpoch(ms).toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
}

static QString csvField(const QString &value)
{
    QString v = value;
    if (v.contains(QLatin1Char(',')) || v.contains(QLatin1Char('"'))
            || v.contains(QLatin1Char('\n')) || v.contains(QLatin1Char('\r'))) {
        v.replace(QLatin1Char('"'), QStringLiteral("\"\""));
        return QLatin1Char('"') + v + QLatin1Char('"');
    }
    return v;
}

static QColor levelColor(const QString &level)
{
    if (level == QStringLiteral("紧急"))
        return QColor(QStringLiteral("#b91c1c"));
    if (level == QStringLiteral("严重"))
        return QColor(QStringLiteral("#dc2626"));
    if (level == QStringLiteral("警告"))
        return QColor(QStringLiteral("#d97706"));
    return QColor(QStringLiteral("#2563eb"));
}

static void setupTable(QTableWidget *t, const QStringList &headers, bool editable = false)
{
    t->setColumnCount(headers.size());
    t->setHorizontalHeaderLabels(headers);
    t->verticalHeader()->setVisible(false);
    t->setAlternatingRowColors(true);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setEditTriggers(editable ? (QAbstractItemView::DoubleClicked | QAbstractItemView::SelectedClicked
                                  | QAbstractItemView::EditKeyPressed)
                                : QAbstractItemView::NoEditTriggers);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    t->horizontalHeader()->setHighlightSections(false);
    t->verticalHeader()->setDefaultSectionSize(30);
    t->setShowGrid(false);
}

static QTableWidgetItem *cellItem(const QString &text, Qt::Alignment alignment = Qt::AlignCenter)
{
    auto *item = new QTableWidgetItem(text);
    item->setTextAlignment(Qt::AlignVCenter | alignment);
    return item;
}

static void setupTableView(QTableView *view)
{
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    view->setSelectionMode(QAbstractItemView::SingleSelection);
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->setAlternatingRowColors(true);
    view->setWordWrap(false);
    view->setShowGrid(false);
    view->verticalHeader()->setVisible(false);
    view->verticalHeader()->setDefaultSectionSize(30);
    view->horizontalHeader()->setHighlightSections(false);
    view->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("智慧宿舍用电监测与安全提醒系统"));
    resize(1420, 900);
    setMinimumSize(1200, 760);

    QSettings settings(QStringLiteral("SmartDorm"), QStringLiteral("SmartDorm"));
    m_soundOn = settings.value(QStringLiteral("soundOn"), true).toBool();

    applyGlobalStyle();

    m_root = new QStackedWidget(this);
    setCentralWidget(m_root);
    m_loginPage = createLoginPage();
    m_root->addWidget(m_loginPage);
    m_shell = createMainShell();
    m_root->addWidget(m_shell);
    m_root->setCurrentWidget(m_loginPage);

    m_workerThread = new QThread(this);
    m_worker = new SimulatorWorker();
    m_worker->moveToThread(m_workerThread);
    connect(m_workerThread, &QThread::started, m_worker, &SimulatorWorker::initialize);
    connect(m_worker, &SimulatorWorker::readingReady, this, &MainWindow::onReadingReady);
    connect(m_worker, &SimulatorWorker::alarmRaised, this, &MainWindow::onAlarmRaised);
    connect(m_worker, &SimulatorWorker::alarmRecovered, this, &MainWindow::onAlarmRecovered);
    connect(m_worker, &SimulatorWorker::simulatorStateChanged, this, &MainWindow::onSimulatorStateChanged);
    connect(m_worker, &SimulatorWorker::deviceOnlineChanged, this, &MainWindow::onDeviceOnlineChanged);
    connect(m_worker, &SimulatorWorker::communicationLine, this, [this](const QString &line) {
        if (m_commLog) {
            m_commLog->appendPlainText(line);
            m_commLog->horizontalScrollBar()->setValue(0);
            m_commLog->verticalScrollBar()->setValue(m_commLog->verticalScrollBar()->maximum());
        }
    });
    m_workerThread->start();

    m_uiTimer = new QTimer(this);
    m_uiTimer->setInterval(qBound(1, m_refreshSpin ? m_refreshSpin->value() : 1, 5) * 1000);
    connect(m_uiTimer, &QTimer::timeout, this, &MainWindow::onUiTick);
    m_uiTimer->start();

    setSimRunningUi(false);
    statusBar()->showMessage(QStringLiteral("请登录"));
}

MainWindow::~MainWindow()
{
    if (m_workerThread) {
        if (m_worker && m_workerThread->isRunning())
            QMetaObject::invokeMethod(m_worker, "shutdown", Qt::BlockingQueuedConnection);
        m_workerThread->quit();
        if (!m_workerThread->wait(3000))
            m_workerThread->terminate();
        delete m_worker;
        m_worker = nullptr;
    }
}

void MainWindow::applyGlobalStyle()
{
    qApp->setStyleSheet(QStringLiteral(R"(
        QWidget { font-family: "Microsoft YaHei"; font-size: 13px; color: #0f172a; }
        QMainWindow { background: #eef2f7; }
        QWidget#loginPage { background: qlineargradient(x1:0, y1:0, x2:1, y2:1,
                                                             stop:0 #134e4a, stop:0.45 #0f766e, stop:1 #0b1220); }
        QFrame#loginCard { background: #ffffff; border-radius: 14px; }
        QLabel#loginTitle { color: #0f172a; font-size: 26px; font-weight: 700; }
        QLabel#loginSubtitle { color: #475569; font-size: 14px; }
        QLabel#loginHint { color: #64748b; font-size: 12px; }
        QLabel#loginMsg { color: #dc2626; font-size: 12px; }
        QWidget#mainShell { background: #f1f5f9; }
        QFrame#sidebar { background: #0f172a; }
        QLabel#sidebarTitle { color: #ffffff; font-size: 18px; font-weight: 700; }
        QLabel#sidebarSub { color: #94a3b8; font-size: 11px; }
        QListWidget#nav { background: transparent; border: none; outline: 0; color: #cbd5e1; font-size: 14px; }
        QListWidget#nav::item { padding: 10px 14px; border-radius: 8px; margin: 3px 8px; }
        QListWidget#nav::item:hover { background: #1e293b; }
        QListWidget#nav::item:selected { background: #0f766e; color: #ffffff; }
        QFrame#topbar { background: #ffffff; border-bottom: 1px solid #e2e8f0; }
        QLabel#pageTitle { font-size: 20px; font-weight: 700; color: #0f172a; }
        QLabel#userLabel { color: #475569; font-size: 12px; }
        QLabel#alarmBanner { background: #fee2e2; color: #991b1b; border: 1px solid #fecaca;
                             border-radius: 6px; padding: 8px 14px; font-weight: 600; }
        QFrame#card { background: #ffffff; border: 1px solid #e2e8f0; border-radius: 12px; }
        QLabel#cardTitle { color: #64748b; font-size: 12px; }
        QLabel#cardValue { color: #0f172a; font-size: 24px; font-weight: 700; }
        QLabel#sectionHint { color: #64748b; font-size: 12px; }
        QPushButton { background: #2563eb; color: #ffffff; border: none; border-radius: 6px;
                      padding: 7px 14px; font-weight: 600; }
        QPushButton:hover { background: #1d4ed8; }
        QPushButton:disabled { background: #94a3b8; color: #e2e8f0; }
        QPushButton#simToggle { background: #0f766e; }
        QPushButton#simToggle:hover { background: #115e59; }
        QPushButton#logout { background: #ffffff; color: #334155; border: 1px solid #cbd5e1; }
        QPushButton#logout:hover { background: #f1f5f9; }
        QLineEdit, QComboBox, QDateTimeEdit, QSpinBox, QDoubleSpinBox {
            background: #ffffff; border: 1px solid #cbd5e1; border-radius: 6px;
            padding: 5px 8px; min-height: 22px;
        }
        QTableWidget, QTableView, QTreeWidget { background: #ffffff; border: 1px solid #e2e8f0; border-radius: 8px;
                                    alternate-background-color: #f8fafc;
                                    selection-background-color: #ccfbf1; selection-color: #0f172a; }
        QHeaderView::section { background: #f8fafc; border: none; border-bottom: 1px solid #e2e8f0;
                               padding: 6px 8px; font-weight: 600; color: #475569; }
        QCheckBox { spacing: 6px; }
        QStatusBar { background: #ffffff; color: #64748b; }
        QLabel#simState { color: #475569; }
        QLabel#simAction { color: #0f766e; }
    )"));
}

QWidget *MainWindow::createLoginPage()
{
    auto *page = new QWidget(this);
    page->setObjectName(QStringLiteral("loginPage"));

    auto *outer = new QVBoxLayout(page);
    outer->setContentsMargins(30, 30, 30, 30);

    auto *card = new QFrame(page);
    card->setObjectName(QStringLiteral("loginCard"));
    card->setFixedWidth(430);

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(38, 34, 38, 32);
    layout->setSpacing(10);

    auto *title = new QLabel(QStringLiteral("智慧宿舍用电监测"), card);
    title->setObjectName(QStringLiteral("loginTitle"));
    title->setAlignment(Qt::AlignCenter);
    auto *subtitle = new QLabel(QStringLiteral("与安全提醒系统"), card);
    subtitle->setObjectName(QStringLiteral("loginSubtitle"));
    subtitle->setAlignment(Qt::AlignCenter);

    auto *userLabel = new QLabel(QStringLiteral("用户名"), card);
    m_loginUser = new QLineEdit(card);
    m_loginUser->setPlaceholderText(QStringLiteral("请输入用户名"));
    m_loginUser->setText(QStringLiteral("admin"));
    auto *pwdLabel = new QLabel(QStringLiteral("密码"), card);
    m_loginPwd = new QLineEdit(card);
    m_loginPwd->setEchoMode(QLineEdit::Password);
    m_loginPwd->setPlaceholderText(QStringLiteral("请输入密码"));

    auto *btn = new QPushButton(QStringLiteral("登 录"), card);
    btn->setMinimumHeight(40);
    btn->setDefault(true);
    m_loginMsg = new QLabel(card);
    m_loginMsg->setObjectName(QStringLiteral("loginMsg"));
    m_loginMsg->setMinimumHeight(20);
    m_loginMsg->setAlignment(Qt::AlignCenter);

    auto *hint = new QLabel(QStringLiteral("演示账号：admin / 123456（管理员）\n"
                                           "manager / 123456（宿管）\n"
                                           "student1 / 123456（1号楼 101 学生）"), card);
    hint->setObjectName(QStringLiteral("loginHint"));
    hint->setAlignment(Qt::AlignCenter);

    layout->addWidget(title);
    layout->addWidget(subtitle);
    layout->addSpacing(16);
    layout->addWidget(userLabel);
    layout->addWidget(m_loginUser);
    layout->addWidget(pwdLabel);
    layout->addWidget(m_loginPwd);
    layout->addSpacing(6);
    layout->addWidget(btn);
    layout->addWidget(m_loginMsg);
    layout->addSpacing(6);
    layout->addWidget(hint);

    outer->addStretch(1);
    outer->addWidget(card, 0, Qt::AlignHCenter);
    outer->addStretch(2);

    connect(btn, &QPushButton::clicked, this, &MainWindow::onLoginClicked);
    connect(m_loginUser, &QLineEdit::returnPressed, this, &MainWindow::onLoginClicked);
    connect(m_loginPwd, &QLineEdit::returnPressed, this, &MainWindow::onLoginClicked);

    return page;
}

QWidget *MainWindow::createMainShell()
{
    auto *shell = new QWidget(this);
    shell->setObjectName(QStringLiteral("mainShell"));
    auto *rootLayout = new QHBoxLayout(shell);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    auto *sidebar = new QFrame(shell);
    sidebar->setObjectName(QStringLiteral("sidebar"));
    sidebar->setFixedWidth(220);
    auto *sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(8, 22, 8, 16);
    sideLayout->setSpacing(6);

    auto *brand = new QLabel(QStringLiteral("智慧宿舍"), sidebar);
    brand->setObjectName(QStringLiteral("sidebarTitle"));
    brand->setAlignment(Qt::AlignCenter);
    auto *brandSub = new QLabel(QStringLiteral("用电监测 · 安全提醒"), sidebar);
    brandSub->setObjectName(QStringLiteral("sidebarSub"));
    brandSub->setAlignment(Qt::AlignCenter);
    sideLayout->addWidget(brand);
    sideLayout->addWidget(brandSub);
    sideLayout->addSpacing(18);

    m_nav = new QListWidget(sidebar);
    m_nav->setObjectName(QStringLiteral("nav"));
    m_nav->setFrameShape(QFrame::NoFrame);
    m_nav->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_nav->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    connect(m_nav, &QListWidget::currentRowChanged, this, &MainWindow::onNavChanged);
    sideLayout->addWidget(m_nav, 1);

    auto *footer = new QLabel(QStringLiteral("Qt 6.11 · SQLite · TCP 网关"), sidebar);
    footer->setObjectName(QStringLiteral("sidebarSub"));
    footer->setAlignment(Qt::AlignCenter);
    sideLayout->addWidget(footer);
    rootLayout->addWidget(sidebar);

    auto *right = new QWidget(shell);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(0);

    auto *topbar = new QFrame(right);
    topbar->setObjectName(QStringLiteral("topbar"));
    auto *topLayout = new QHBoxLayout(topbar);
    topLayout->setContentsMargins(22, 12, 22, 12);
    topLayout->setSpacing(10);

    m_pageTitle = new QLabel(QStringLiteral("总览"), topbar);
    m_pageTitle->setObjectName(QStringLiteral("pageTitle"));
    topLayout->addWidget(m_pageTitle);
    topLayout->addStretch(1);

    m_btnSimToggle = new QPushButton(QStringLiteral("▶ 启动模拟"), topbar);
    m_btnSimToggle->setObjectName(QStringLiteral("simToggle"));
    connect(m_btnSimToggle, &QPushButton::clicked, this, &MainWindow::onSimulatorToggle);
    topLayout->addWidget(m_btnSimToggle);

    m_userLabel = new QLabel(topbar);
    m_userLabel->setObjectName(QStringLiteral("userLabel"));
    topLayout->addWidget(m_userLabel);

    m_btnLogout = new QPushButton(QStringLiteral("退出登录"), topbar);
    m_btnLogout->setObjectName(QStringLiteral("logout"));
    connect(m_btnLogout, &QPushButton::clicked, this, &MainWindow::onLogoutClicked);
    topLayout->addWidget(m_btnLogout);
    rightLayout->addWidget(topbar);

    m_alarmBanner = new QLabel(right);
    m_alarmBanner->setObjectName(QStringLiteral("alarmBanner"));
    m_alarmBanner->setWordWrap(true);
    m_alarmBanner->hide();
    rightLayout->addWidget(m_alarmBanner);

    m_pages = new QStackedWidget(right);
    m_pages->setObjectName(QStringLiteral("pages"));
    m_pages->addWidget(createDashboardPage());
    m_pages->addWidget(createRealtimePage());
    m_pages->addWidget(createRoomPage());
    m_pages->addWidget(createDevicePage());
    m_pages->addWidget(createRulePage());
    m_pages->addWidget(createAlarmPage());
    m_pages->addWidget(createHistoryPage());
    m_pages->addWidget(createSimulatorPage());
    m_pages->addWidget(createSettingsPage());
    m_pages->addWidget(createEventPage());
    m_pages->addWidget(createStudentHomePage());
    m_pages->addWidget(createStudentUsagePage());
    m_pages->addWidget(createStudentPaymentPage());
    m_pages->addWidget(createStudentAlarmsPage());
    rightLayout->addWidget(m_pages, 1);

    rootLayout->addWidget(right, 1);

    m_bannerTimer = new QTimer(this);
    m_bannerTimer->setSingleShot(true);
    connect(m_bannerTimer, &QTimer::timeout, this, [this] { m_alarmBanner->hide(); });

    return shell;
}

QWidget *MainWindow::createCard(const QString &title, QLabel *&valueLabel, const QString &valueText)
{
    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("card"));
    card->setMinimumHeight(104);
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(18, 14, 18, 14);
    layout->setSpacing(4);
    auto *titleLabel = new QLabel(title, card);
    titleLabel->setObjectName(QStringLiteral("cardTitle"));
    valueLabel = new QLabel(valueText, card);
    valueLabel->setObjectName(QStringLiteral("cardValue"));
    layout->addWidget(titleLabel);
    layout->addWidget(valueLabel);
    layout->addStretch(1);
    return card;
}

QWidget *MainWindow::createDashboardPage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(14);

    auto *hint = new QLabel(QStringLiteral("实时监测总览 · 数据每秒刷新 · 模拟器开关位于右上角"), page);
    hint->setObjectName(QStringLiteral("sectionHint"));
    layout->addWidget(hint);

    auto *cards = new QHBoxLayout;
    cards->setSpacing(14);
    cards->addWidget(createCard(QStringLiteral("当前总功率"), m_cardPower, QStringLiteral("0.0 W")));
    cards->addWidget(createCard(QStringLiteral("今日用电量"), m_cardEnergy, QStringLiteral("0.000 kWh")));
    cards->addWidget(createCard(QStringLiteral("在线设备"), m_cardOnline, QStringLiteral("0 / 0")));
    cards->addWidget(createCard(QStringLiteral("未确认报警"), m_cardAlarm, QStringLiteral("0")));
    layout->addLayout(cards);

    auto *recentLabel = new QLabel(QStringLiteral("最近报警"), page);
    recentLabel->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700; color: #0f172a;"));
    layout->addWidget(recentLabel);

    m_recentAlarmTable = new QTableWidget(page);
    setupTable(m_recentAlarmTable, {
        QStringLiteral("时间"), QStringLiteral("房间"), QStringLiteral("设备"),
        QStringLiteral("报警内容"), QStringLiteral("等级"), QStringLiteral("状态")
    });
    m_recentAlarmTable->setMinimumHeight(260);
    m_recentAlarmTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_recentAlarmTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    layout->addWidget(m_recentAlarmTable, 1);
    return page;
}

QWidget *MainWindow::createRealtimePage()
{
    auto *page = new QWidget(this);
    auto *layout = new QHBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(16);

    auto *left = new QVBoxLayout;
    auto *treeLabel = new QLabel(QStringLiteral("宿舍结构"), page);
    treeLabel->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700;"));
    left->addWidget(treeLabel);
    m_roomTree = new QTreeWidget(page);
    m_roomTree->setHeaderHidden(true);
    m_roomTree->setColumnCount(1);
    m_roomTree->setIndentation(15);
    m_roomTree->setMinimumWidth(245);
    m_roomTree->setMaximumWidth(300);
    left->addWidget(m_roomTree, 1);
    connect(m_roomTree, &QTreeWidget::itemSelectionChanged, this, &MainWindow::onTreeSelectionChanged);
    layout->addLayout(left);

    auto *right = new QVBoxLayout;
    right->setSpacing(12);

    m_liveTable = new QTableWidget(page);
    setupTable(m_liveTable, {
        QStringLiteral("设备编号"), QStringLiteral("房间"), QStringLiteral("电压(V)"),
        QStringLiteral("电流(A)"), QStringLiteral("功率(W)"), QStringLiteral("电量(kWh)"),
        QStringLiteral("温度(℃)"), QStringLiteral("烟雾"), QStringLiteral("漏电"), QStringLiteral("状态")
    });
    m_liveTable->setMinimumHeight(240);
    right->addWidget(m_liveTable);

    auto *chartBar = new QHBoxLayout;
    auto *chartLabel = new QLabel(QStringLiteral("实时曲线指标："), page);
    chartBar->addWidget(chartLabel);
    m_chartMetric = new QComboBox(page);
    m_chartMetric->addItem(QStringLiteral("功率 (W)"), 0);
    m_chartMetric->addItem(QStringLiteral("电流 (A)"), 1);
    m_chartMetric->addItem(QStringLiteral("温度 (℃)"), 2);
    chartBar->addWidget(m_chartMetric);
    chartBar->addStretch(1);
    auto *windowHint = new QLabel(QStringLiteral("曲线保留最近约 2 分钟采样点（1 秒/点）"), page);
    windowHint->setObjectName(QStringLiteral("sectionHint"));
    chartBar->addWidget(windowHint);
    connect(m_chartMetric, &QComboBox::currentIndexChanged,
            this, [this](int) { onChartMetricChanged(); });
    right->addLayout(chartBar);

    m_chart = new QChart();
    m_chart->legend()->hide();
    m_chart->setTitle(QStringLiteral("实时曲线 - 全部设备"));
    m_chartSeries = new QLineSeries();
    m_chart->addSeries(m_chartSeries);
    m_axisX = new QDateTimeAxis();
    m_axisX->setFormat(QStringLiteral("hh:mm:ss"));
    m_axisX->setTickCount(5);
    m_chart->addAxis(m_axisX, Qt::AlignBottom);
    m_chartSeries->attachAxis(m_axisX);
    m_axisY = new QValueAxis();
    m_axisY->setLabelFormat(QStringLiteral("%.1f"));
    m_axisY->setTitleText(QStringLiteral("功率 (W)"));
    m_chart->addAxis(m_axisY, Qt::AlignLeft);
    m_chartSeries->attachAxis(m_axisY);
    m_chartView = new QChartView(m_chart, page);
    m_chartView->setRenderHint(QPainter::Antialiasing);
    m_chartView->setMinimumHeight(260);
    right->addWidget(m_chartView, 1);

    layout->addLayout(right, 1);
    return page;
}

QWidget *MainWindow::createRoomPage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("宿舍房间管理"), page);
    title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700;"));
    header->addWidget(title);
    auto *hint = new QLabel(QStringLiteral("楼栋已预置；支持房间增删改查；删除前检查是否绑定设备"), page);
    hint->setObjectName(QStringLiteral("sectionHint"));
    header->addWidget(hint);
    header->addStretch(1);
    auto *add = new QPushButton(QStringLiteral("添加房间"), page);
    auto *edit = new QPushButton(QStringLiteral("修改"), page);
    auto *del = new QPushButton(QStringLiteral("删除"), page);
    auto *refresh = new QPushButton(QStringLiteral("刷新"), page);
    header->addWidget(add); header->addWidget(edit); header->addWidget(del); header->addWidget(refresh);
    layout->addLayout(header);

    m_roomTable = new QTableWidget(page);
    setupTable(m_roomTable, {
        QStringLiteral("ID"), QStringLiteral("楼栋"), QStringLiteral("楼层"),
        QStringLiteral("房间号"), QStringLiteral("状态")
    });
    layout->addWidget(m_roomTable, 1);

    connect(add, &QPushButton::clicked, this, &MainWindow::onRoomAdd);
    connect(edit, &QPushButton::clicked, this, &MainWindow::onRoomEdit);
    connect(del, &QPushButton::clicked, this, &MainWindow::onRoomDelete);
    connect(refresh, &QPushButton::clicked, this, [this] { refreshRoomsTable(); });
    return page;
}

QWidget *MainWindow::createDevicePage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("电表设备管理"), page);
    title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700;"));
    header->addWidget(title);
    auto *hint = new QLabel(QStringLiteral("设备绑定到房间，模拟器仅对启用设备生成数据"), page);
    hint->setObjectName(QStringLiteral("sectionHint"));
    header->addWidget(hint);
    header->addStretch(1);
    auto *add = new QPushButton(QStringLiteral("添加设备"), page);
    auto *edit = new QPushButton(QStringLiteral("修改"), page);
    auto *del = new QPushButton(QStringLiteral("删除"), page);
    auto *refresh = new QPushButton(QStringLiteral("刷新"), page);
    header->addWidget(add); header->addWidget(edit); header->addWidget(del); header->addWidget(refresh);
    layout->addLayout(header);

    m_deviceTable = new QTableWidget(page);
    setupTable(m_deviceTable, {
        QStringLiteral("ID"), QStringLiteral("设备编号"), QStringLiteral("所属房间"),
        QStringLiteral("设备类型"), QStringLiteral("额定功率(W)"), QStringLiteral("启用"),
        QStringLiteral("在线"), QStringLiteral("最后在线")
    });
    layout->addWidget(m_deviceTable, 1);

    connect(add, &QPushButton::clicked, this, &MainWindow::onDeviceAdd);    connect(edit, &QPushButton::clicked, this, &MainWindow::onDeviceEdit);
    connect(del, &QPushButton::clicked, this, &MainWindow::onDeviceDelete);
    connect(refresh, &QPushButton::clicked, this, [this] { refreshDevicesTable(); });
    return page;
}

QWidget *MainWindow::createRulePage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("安全报警规则"), page);
    title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700;"));
    header->addWidget(title);
    auto *hint = new QLabel(QStringLiteral("阈值单位：V / A / W / ℃；设备离线规则阈值为超时秒数；"
                                           "持续秒数用于过滤瞬时尖峰"), page);
    hint->setObjectName(QStringLiteral("sectionHint"));
    header->addWidget(hint);
    header->addStretch(1);
    auto *save = new QPushButton(QStringLiteral("保存修改"), page);
    header->addWidget(save);
    layout->addLayout(header);

    m_ruleTable = new QTableWidget(page);
    setupTable(m_ruleTable, {
        QStringLiteral("规则名称"), QStringLiteral("指标"), QStringLiteral("条件"),
        QStringLiteral("阈值"), QStringLiteral("持续(秒)"), QStringLiteral("等级"),
        QStringLiteral("启用")
    }, true);
    layout->addWidget(m_ruleTable, 1);
    connect(save, &QPushButton::clicked, this, &MainWindow::onSaveRules);
    return page;
}

QWidget *MainWindow::createAlarmPage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("报警中心"), page);
    title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700;"));
    header->addWidget(title);
    auto *statusLabel = new QLabel(QStringLiteral("状态："), page);
    header->addWidget(statusLabel);
    m_alarmStatusFilter = new QComboBox(page);
    m_alarmStatusFilter->addItems({
        QStringLiteral("全部"), QStringLiteral("未确认"), QStringLiteral("已确认"),
        QStringLiteral("已恢复"), QStringLiteral("已关闭")
    });
    header->addWidget(m_alarmStatusFilter);
    header->addStretch(1);
    m_btnAck = new QPushButton(QStringLiteral("确认报警"), page);
    m_btnClose = new QPushButton(QStringLiteral("关闭报警"), page);
    auto *refresh = new QPushButton(QStringLiteral("刷新"), page);
    m_btnAck->setEnabled(false);
    m_btnClose->setEnabled(false);
    header->addWidget(m_btnAck);
    header->addWidget(m_btnClose);
    header->addWidget(refresh);
    layout->addLayout(header);

    m_alarmModel = new SimpleTableModel(this);
    m_alarmTable = new QTableView(page);
    setupTableView(m_alarmTable);
    m_alarmTable->setModel(m_alarmModel);
    m_alarmModel->setRows({
        QStringLiteral("ID"), QStringLiteral("开始时间"), QStringLiteral("房间"),
        QStringLiteral("设备"), QStringLiteral("报警内容"), QStringLiteral("等级"),
        QStringLiteral("来源"), QStringLiteral("状态"), QStringLiteral("确认人")
    }, {}, 4);
    m_alarmTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_alarmTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    layout->addWidget(m_alarmTable, 1);

    connect(m_alarmStatusFilter, &QComboBox::currentIndexChanged,
            this, [this](int) { onAlarmFilterChanged(); });
    connect(m_alarmTable->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, &MainWindow::onAlarmSelectionChanged);
    connect(m_btnAck, &QPushButton::clicked, this, &MainWindow::onAlarmAck);
    connect(m_btnClose, &QPushButton::clicked, this, &MainWindow::onAlarmClose);
    connect(refresh, &QPushButton::clicked, this, [this] { refreshAlarms(); });
    return page;
}

QWidget *MainWindow::createHistoryPage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("历史数据查询"), page);
    title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700;"));
    header->addWidget(title);
    header->addWidget(new QLabel(QStringLiteral("房间："), page));
    m_historyRoom = new QComboBox(page);
    header->addWidget(m_historyRoom);
    header->addWidget(new QLabel(QStringLiteral("开始："), page));
    m_historyStart = new QDateTimeEdit(page);
    m_historyStart->setCalendarPopup(true);
    m_historyStart->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    m_historyStart->setDateTime(QDateTime::currentDateTime().addSecs(-3600));
    header->addWidget(m_historyStart);
    header->addWidget(new QLabel(QStringLiteral("结束："), page));
    m_historyEnd = new QDateTimeEdit(page);
    m_historyEnd->setCalendarPopup(true);
    m_historyEnd->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    m_historyEnd->setDateTime(QDateTime::currentDateTime());
    header->addWidget(m_historyEnd);
    auto *query = new QPushButton(QStringLiteral("查询"), page);
    header->addWidget(query);
    auto *exportBtn = new QPushButton(QStringLiteral("导出 CSV"), page);
    header->addWidget(exportBtn);
    header->addStretch(1);
    layout->addLayout(header);

    m_historyCount = new QLabel(QStringLiteral("请选择条件后查询"), page);
    m_historyCount->setObjectName(QStringLiteral("sectionHint"));
    layout->addWidget(m_historyCount);

    m_historyModel = new SimpleTableModel(this);
    m_historyTable = new QTableView(page);
    setupTableView(m_historyTable);
    m_historyTable->setModel(m_historyModel);
    m_historyModel->setRows({
        QStringLiteral("时间"), QStringLiteral("房间"), QStringLiteral("设备"),
        QStringLiteral("电压(V)"), QStringLiteral("电流(A)"), QStringLiteral("功率(W)"),
        QStringLiteral("电量(kWh)"), QStringLiteral("温度(℃)"), QStringLiteral("烟雾"),
        QStringLiteral("漏电")
    }, {});
    m_historyTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    for (int col = 3; col < 10; ++col)
        m_historyTable->horizontalHeader()->setSectionResizeMode(col, QHeaderView::Stretch);
    layout->addWidget(m_historyTable, 1);
    connect(query, &QPushButton::clicked, this, &MainWindow::onHistoryQuery);
    connect(exportBtn, &QPushButton::clicked, this, &MainWindow::onHistoryExport);
    return page;
}

QWidget *MainWindow::createSimulatorPage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    auto *title = new QLabel(QStringLiteral("模拟器与异常注入"), page);
    title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700;"));
    layout->addWidget(title);

    auto *desc = new QLabel(
        QStringLiteral("请先运行独立设备模拟器 device_simulator.exe（TCP 127.0.0.1:45454，JSON 消息）。"
                       "点击“启动模拟”后，本程序通过 QTcpSocket 连接网关并下发 start_stream 命令；"
                       "异常按钮通过命令消息触发，并显示模拟器的 ACK 应答。"), page);
    desc->setWordWrap(true);
    desc->setObjectName(QStringLiteral("sectionHint"));
    layout->addWidget(desc);

    auto *controlRow = new QHBoxLayout;
    m_simTogglePage = new QPushButton(QStringLiteral("▶ 启动模拟"), page);
    m_simTogglePage->setObjectName(QStringLiteral("simToggle"));
    connect(m_simTogglePage, &QPushButton::clicked, this, &MainWindow::onSimulatorToggle);
    controlRow->addWidget(m_simTogglePage);
    m_simStateLabel = new QLabel(QStringLiteral("模拟器未连接"), page);
    m_simStateLabel->setObjectName(QStringLiteral("simState"));
    controlRow->addWidget(m_simStateLabel);
    controlRow->addStretch(1);
    controlRow->addWidget(new QLabel(QStringLiteral("目标设备："), page));
    m_simDevice = new QComboBox(page);
    m_simDevice->setMinimumWidth(300);
    controlRow->addWidget(m_simDevice);
    layout->addLayout(controlRow);

    auto *gridBox = new QFrame(page);
    gridBox->setObjectName(QStringLiteral("card"));
    auto *gridLayout = new QGridLayout(gridBox);
    gridLayout->setContentsMargins(16, 14, 16, 14);
    gridLayout->setSpacing(10);
    auto *gridTitle = new QLabel(QStringLiteral("异常注入（需先启动模拟器）"), gridBox);
    gridTitle->setStyleSheet(QStringLiteral("font-weight: 700;"));
    gridLayout->addWidget(gridTitle, 0, 0, 1, 4);

    struct AnomalyButton { const char *text; const char *type; int seconds; };
    const AnomalyButton buttons[] = {
        {"过压（10 秒）", "overvoltage", 10},
        {"欠压（10 秒）", "undervoltage", 10},
        {"过流（10 秒）", "overcurrent", 10},
        {"过功率（10 秒）", "overpower", 10},
        {"超温（10 秒）", "overtemperature", 10},
        {"烟雾（10 秒）", "smoke", 10},
        {"漏电（10 秒）", "leakage", 10},
        {"设备离线（20 秒）", "offline", 20}
    };
    int row = 1;
    int col = 0;
    for (const AnomalyButton &b : buttons) {
        auto *btn = new QPushButton(QString::fromUtf8(b.text), gridBox);
        const QString type = QString::fromUtf8(b.type);
        const int seconds = b.seconds;
        connect(btn, &QPushButton::clicked, this,
                [this, type, seconds] { injectSimAnomaly(type, seconds); });
        gridLayout->addWidget(btn, row, col);
        if (++col == 4) {
            col = 0;
            ++row;
        }
    }
    auto *clearBtn = new QPushButton(QStringLiteral("恢复正常"), gridBox);
    connect(clearBtn, &QPushButton::clicked, this, &MainWindow::onSimClear);
    gridLayout->addWidget(clearBtn, row, col);
    layout->addWidget(gridBox);

    m_simActionLabel = new QLabel(QStringLiteral("尚未注入异常"), page);
    m_simActionLabel->setObjectName(QStringLiteral("simAction"));
    layout->addWidget(m_simActionLabel);

    auto *logTitle = new QLabel(QStringLiteral("通信日志（gateway ↔ smartdorm，最近 300 行；完整日志写入 communication.log）"), page);
    logTitle->setStyleSheet(QStringLiteral("font-size: 13px; font-weight: 700; color: #334155;"));
    layout->addWidget(logTitle);
    m_commLog = new QPlainTextEdit(page);
    m_commLog->setReadOnly(true);
    m_commLog->setMaximumBlockCount(300);
    m_commLog->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_commLog->setStyleSheet(QStringLiteral(
        "QPlainTextEdit { background: #0b1220; color: #dbeafe; border: 1px solid #334155; "
        "border-radius: 8px; padding: 8px; font-family: Consolas, \"Microsoft YaHei\"; font-size: 11px; }"));
    m_commLog->setMinimumHeight(150);
    layout->addWidget(m_commLog, 1);
    return page;
}

QWidget *MainWindow::createSettingsPage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("系统设置"), page);
    title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700;"));
    layout->addWidget(title);

    auto *card = new QFrame(page);
    card->setObjectName(QStringLiteral("card"));
    auto *form = new QGridLayout(card);
    form->setContentsMargins(20, 18, 20, 18);
    form->setHorizontalSpacing(16);
    form->setVerticalSpacing(12);

    m_settingsUser = new QLabel(card);
    form->addWidget(new QLabel(QStringLiteral("当前用户："), card), 0, 0);
    form->addWidget(m_settingsUser, 0, 1);

    m_soundCheck = new QCheckBox(QStringLiteral("报警时播放提示音"), card);
    m_soundCheck->setChecked(m_soundOn);
    connect(m_soundCheck, &QCheckBox::toggled, this, &MainWindow::onSoundToggled);
    form->addWidget(new QLabel(QStringLiteral("声音提醒："), card), 1, 0);
    form->addWidget(m_soundCheck, 1, 1);

    m_refreshSpin = new QSpinBox(card);
    m_refreshSpin->setRange(1, 5);
    m_refreshSpin->setSuffix(QStringLiteral(" 秒"));
    m_refreshSpin->setMaximumWidth(150);
    m_refreshSpin->setValue(qBound(1, QSettings(QStringLiteral("SmartDorm"), QStringLiteral("SmartDorm"))
                                       .value(QStringLiteral("refreshSec"), 1).toInt(), 5));
    connect(m_refreshSpin, &QSpinBox::valueChanged, this, [this](int value) {
        if (m_uiTimer)
            m_uiTimer->setInterval(value * 1000);
        QSettings settings(QStringLiteral("SmartDorm"), QStringLiteral("SmartDorm"));
        settings.setValue(QStringLiteral("refreshSec"), value);
    });
    form->addWidget(new QLabel(QStringLiteral("界面刷新频率："), card), 2, 0);
    form->addWidget(m_refreshSpin, 2, 1);

    auto *pathLabel = new QLabel(Database::instance().path(), card);
    pathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    pathLabel->setWordWrap(true);
    form->addWidget(new QLabel(QStringLiteral("数据库文件："), card), 3, 0);
    form->addWidget(pathLabel, 3, 1);

    auto *note = new QLabel(QStringLiteral("说明：模拟器开关位于主窗口右上角（管理员可见）；"
                                           "管理员维护宿舍、设备和报警规则，宿管负责查看并确认报警；"
                                           "学生仅能查看本房间的用电、缴费和报警信息。"), card);
    note->setWordWrap(true);
    note->setObjectName(QStringLiteral("sectionHint"));
    form->addWidget(note, 4, 0, 1, 2);
    form->setColumnStretch(1, 1);
    layout->addWidget(card);
    layout->addStretch(1);

    auto *version = new QLabel(QStringLiteral("智慧宿舍用电监测与安全提醒系统 · v1.0（P0）"), page);
    version->setObjectName(QStringLiteral("sectionHint"));
    layout->addWidget(version);
    return page;
}

QWidget *MainWindow::createEventPage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("系统操作日志"), page);
    title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700;"));
    header->addWidget(title);
    auto *hint = new QLabel(QStringLiteral("记录登录/退出、房间与设备维护、规则修改、报警确认/关闭等操作（最近 300 条）"), page);
    hint->setObjectName(QStringLiteral("sectionHint"));
    header->addWidget(hint);
    header->addStretch(1);
    auto *refresh = new QPushButton(QStringLiteral("刷新"), page);
    header->addWidget(refresh);
    layout->addLayout(header);

    m_eventTable = new QTableWidget(page);
    setupTable(m_eventTable, {
        QStringLiteral("时间"), QStringLiteral("用户"), QStringLiteral("操作"), QStringLiteral("详情")
    });
    m_eventTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_eventTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    layout->addWidget(m_eventTable, 1);

    connect(refresh, &QPushButton::clicked, this, [this] { refreshEvents(); });
    return page;
}

QWidget *MainWindow::createStudentHomePage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    m_stuHomeTitle = new QLabel(QStringLiteral("我的宿舍"), page);
    m_stuHomeTitle->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700;"));
    layout->addWidget(m_stuHomeTitle);

    auto *cards = new QHBoxLayout;
    cards->setSpacing(12);
    cards->addWidget(createCard(QStringLiteral("最近功率"), m_stuCardPower, QStringLiteral("0.0 W")));
    cards->addWidget(createCard(QStringLiteral("今日用电"), m_stuCardEnergy, QStringLiteral("0.000 kWh")));
    cards->addWidget(createCard(QStringLiteral("当前温度"), m_stuCardTemp, QStringLiteral("-- ℃")));
    cards->addWidget(createCard(QStringLiteral("在线设备"), m_stuCardOnline, QStringLiteral("0 / 0")));
    cards->addWidget(createCard(QStringLiteral("待缴电费"), m_stuCardDue, QStringLiteral("¥0.00")));
    layout->addLayout(cards);

    auto *deviceLabel = new QLabel(QStringLiteral("本房间设备"), page);
    deviceLabel->setStyleSheet(QStringLiteral("font-size: 14px; font-weight: 700;"));
    layout->addWidget(deviceLabel);

    m_stuHomeDeviceTable = new QTableWidget(page);
    setupTable(m_stuHomeDeviceTable, {
        QStringLiteral("设备编号"), QStringLiteral("电压(V)"), QStringLiteral("电流(A)"),
        QStringLiteral("功率(W)"), QStringLiteral("温度(℃)"), QStringLiteral("烟雾"),
        QStringLiteral("漏电"), QStringLiteral("状态")
    });
    m_stuHomeDeviceTable->setMinimumHeight(150);
    layout->addWidget(m_stuHomeDeviceTable);

    auto *alarmLabel = new QLabel(QStringLiteral("本房间最近报警"), page);
    alarmLabel->setStyleSheet(QStringLiteral("font-size: 14px; font-weight: 700;"));
    layout->addWidget(alarmLabel);

    m_stuHomeAlarmTable = new QTableWidget(page);
    setupTable(m_stuHomeAlarmTable, {
        QStringLiteral("时间"), QStringLiteral("设备"), QStringLiteral("报警内容"),
        QStringLiteral("等级"), QStringLiteral("状态")
    });
    m_stuHomeAlarmTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_stuHomeAlarmTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    layout->addWidget(m_stuHomeAlarmTable, 1);
    return page;
}

QWidget *MainWindow::createStudentUsagePage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("用电查询"), page);
    title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700;"));
    header->addWidget(title);
    m_stuUsageRoom = new QLabel(page);
    m_stuUsageRoom->setObjectName(QStringLiteral("sectionHint"));
    header->addWidget(m_stuUsageRoom);
    header->addStretch(1);
    layout->addLayout(header);

    auto *filters = new QHBoxLayout;
    filters->addWidget(new QLabel(QStringLiteral("开始："), page));
    m_stuUsageStart = new QDateTimeEdit(page);
    m_stuUsageStart->setCalendarPopup(true);
    m_stuUsageStart->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    m_stuUsageStart->setDateTime(QDateTime::currentDateTime().addSecs(-3600));
    filters->addWidget(m_stuUsageStart);
    filters->addWidget(new QLabel(QStringLiteral("结束："), page));
    m_stuUsageEnd = new QDateTimeEdit(page);
    m_stuUsageEnd->setCalendarPopup(true);
    m_stuUsageEnd->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    m_stuUsageEnd->setDateTime(QDateTime::currentDateTime());
    filters->addWidget(m_stuUsageEnd);
    auto *query = new QPushButton(QStringLiteral("查询"), page);
    connect(query, &QPushButton::clicked, this, &MainWindow::onStudentUsageQuery);
    filters->addWidget(query);
    filters->addStretch(1);
    layout->addLayout(filters);

    m_stuUsageSummary = new QLabel(QStringLiteral("请选择时间范围后查询本房间用电数据"), page);
    m_stuUsageSummary->setObjectName(QStringLiteral("sectionHint"));
    layout->addWidget(m_stuUsageSummary);

    m_stuUsageModel = new SimpleTableModel(this);
    m_stuUsageTable = new QTableView(page);
    setupTableView(m_stuUsageTable);
    m_stuUsageTable->setModel(m_stuUsageModel);
    m_stuUsageModel->setRows({
        QStringLiteral("时间"), QStringLiteral("设备"), QStringLiteral("电压(V)"),
        QStringLiteral("电流(A)"), QStringLiteral("功率(W)"), QStringLiteral("电量(kWh)"),
        QStringLiteral("温度(℃)"), QStringLiteral("烟雾"), QStringLiteral("漏电")
    }, {});
    m_stuUsageTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    for (int col = 3; col < 9; ++col)
        m_stuUsageTable->horizontalHeader()->setSectionResizeMode(col, QHeaderView::Stretch);
    layout->addWidget(m_stuUsageTable, 1);
    return page;
}

QWidget *MainWindow::createStudentPaymentPage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    auto *title = new QLabel(QStringLiteral("电费缴纳"), page);
    title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700;"));
    layout->addWidget(title);

    auto *hint = new QLabel(QStringLiteral("演示计费：累计用电 × 0.60 元/kWh；可缴纳待缴电费或预存电费，"
                                           "点击缴费为模拟支付，不会产生真实扣款。"), page);
    hint->setObjectName(QStringLiteral("sectionHint"));
    layout->addWidget(hint);

    auto *card = new QFrame(page);
    card->setObjectName(QStringLiteral("card"));
    auto *grid = new QGridLayout(card);
    grid->setContentsMargins(20, 16, 20, 16);
    grid->setHorizontalSpacing(16);
    grid->setVerticalSpacing(10);

    m_stuPayRoom = new QLabel(card);
    m_stuPayUsage = new QLabel(card);
    m_stuPayPrice = new QLabel(QStringLiteral("0.60 元/kWh（演示电价）"), card);
    m_stuPayPayable = new QLabel(card);
    m_stuPayPaid = new QLabel(card);
    m_stuPayDue = new QLabel(card);
    m_stuPayCredit = new QLabel(card);
    m_stuPayAmount = new QDoubleSpinBox(card);
    m_stuPayAmount->setRange(0.01, 10000.0);
    m_stuPayAmount->setDecimals(2);
    m_stuPayAmount->setSingleStep(1.0);
    m_stuPayAmount->setSuffix(QStringLiteral(" 元"));
    m_stuPayAmount->setValue(1.00);
    m_stuPayAmount->setMaximumWidth(180);
    m_stuPayDue->setStyleSheet(QStringLiteral("font-size: 22px; font-weight: 700; color: #dc2626;"));
    m_stuPayButton = new QPushButton(QStringLiteral("缴费 / 预存（模拟）"), card);
    connect(m_stuPayButton, &QPushButton::clicked, this, &MainWindow::onStudentPay);

    grid->addWidget(new QLabel(QStringLiteral("宿舍："), card), 0, 0);
    grid->addWidget(m_stuPayRoom, 0, 1);
    grid->addWidget(new QLabel(QStringLiteral("累计用电："), card), 1, 0);
    grid->addWidget(m_stuPayUsage, 1, 1);
    grid->addWidget(new QLabel(QStringLiteral("电价："), card), 2, 0);
    grid->addWidget(m_stuPayPrice, 2, 1);
    grid->addWidget(new QLabel(QStringLiteral("应缴电费："), card), 3, 0);
    grid->addWidget(m_stuPayPayable, 3, 1);
    grid->addWidget(new QLabel(QStringLiteral("已缴金额："), card), 4, 0);
    grid->addWidget(m_stuPayPaid, 4, 1);
    grid->addWidget(new QLabel(QStringLiteral("待缴电费："), card), 5, 0);
    grid->addWidget(m_stuPayDue, 5, 1);
    grid->addWidget(new QLabel(QStringLiteral("预存余额："), card), 6, 0);
    grid->addWidget(m_stuPayCredit, 6, 1);
    grid->addWidget(new QLabel(QStringLiteral("缴费金额："), card), 7, 0);
    grid->addWidget(m_stuPayAmount, 7, 1);
    grid->addWidget(m_stuPayButton, 8, 0, 1, 2, Qt::AlignLeft);
    grid->setColumnStretch(1, 1);
    layout->addWidget(card);

    auto *historyLabel = new QLabel(QStringLiteral("缴费记录"), page);
    historyLabel->setStyleSheet(QStringLiteral("font-size: 14px; font-weight: 700;"));
    layout->addWidget(historyLabel);

    m_stuPayTable = new QTableWidget(page);
    setupTable(m_stuPayTable, {
        QStringLiteral("缴费时间"), QStringLiteral("金额(元)"), QStringLiteral("方式"), QStringLiteral("备注")
    });
    m_stuPayTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_stuPayTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    layout->addWidget(m_stuPayTable, 1);
    return page;
}

QWidget *MainWindow::createStudentAlarmsPage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("我的报警"), page);
    title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700;"));
    header->addWidget(title);
    auto *hint = new QLabel(QStringLiteral("仅显示本房间的报警记录；管理员的确认/关闭操作会同步反映在这里。"), page);
    hint->setObjectName(QStringLiteral("sectionHint"));
    header->addWidget(hint);
    header->addStretch(1);
    header->addWidget(new QLabel(QStringLiteral("状态："), page));
    m_stuAlarmFilter = new QComboBox(page);
    m_stuAlarmFilter->addItems({
        QStringLiteral("全部"), QStringLiteral("未确认"), QStringLiteral("已确认"),
        QStringLiteral("已恢复"), QStringLiteral("已关闭")
    });
    header->addWidget(m_stuAlarmFilter);
    auto *report = new QPushButton(QStringLiteral("上报警情"), page);
    header->addWidget(report);
    auto *refresh = new QPushButton(QStringLiteral("刷新"), page);
    header->addWidget(refresh);
    layout->addLayout(header);

    m_stuAlarmTable = new QTableWidget(page);
    setupTable(m_stuAlarmTable, {
        QStringLiteral("ID"), QStringLiteral("开始时间"), QStringLiteral("设备"),
        QStringLiteral("报警内容"), QStringLiteral("等级"), QStringLiteral("来源"),
        QStringLiteral("状态"), QStringLiteral("确认人")
    });
    m_stuAlarmTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_stuAlarmTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    layout->addWidget(m_stuAlarmTable, 1);

    connect(m_stuAlarmFilter, &QComboBox::currentIndexChanged,
            this, [this](int) { onStudentAlarmFilterChanged(); });
    connect(report, &QPushButton::clicked, this, &MainWindow::onStudentReport);
    connect(refresh, &QPushButton::clicked, this, [this] { refreshStudentAlarms(); });
    return page;
}

void MainWindow::onLoginClicked()
{
    const QString username = m_loginUser->text().trimmed();
    const QString password = m_loginPwd->text();
    if (username.isEmpty() || password.isEmpty()) {
        m_loginMsg->setText(QStringLiteral("请输入用户名和密码"));
        return;
    }

    UserInfo user;
    if (!Database::instance().authenticate(username, password, user)) {
        m_loginMsg->setText(QStringLiteral("用户名或密码错误"));
        Database::instance().logEvent(username, QStringLiteral("登录失败"), QStringLiteral("用户名或密码错误"));
        return;
    }

    m_user = user;
    m_loggedIn = true;
    m_loginMsg->clear();
    m_loginPwd->clear();
    m_latest.clear();
    m_online.clear();
    m_chartPoints.clear();
    Database::instance().logEvent(m_user.username, QStringLiteral("登录成功"),
                                  QStringLiteral("角色：") + m_user.role);
    m_root->setCurrentWidget(m_shell);
    buildNavForRole();
    loadStaticData();
    updateTopUserLabel();
    setSimRunningUi(m_simRunning);
    if (m_stuUsageStart && m_stuUsageEnd) {
        const QDateTime now = QDateTime::currentDateTime();
        m_stuUsageEnd->setDateTime(now);
        m_stuUsageStart->setDateTime(now.addSecs(-3600));
    }
    const int startPage = (m_user.role == QLatin1String("student")) ? PageStudentHome : PageDashboard;
    switchPage(startPage);
    statusBar()->showMessage(QStringLiteral("登录成功：") + m_user.fullName, 3000);
}

void MainWindow::onLogoutClicked()
{
    if (!m_loggedIn)
        return;
    m_loggedIn = false;
    Database::instance().logEvent(m_user.username, QStringLiteral("退出登录"));
    m_user = UserInfo();
    m_loginPwd->clear();
    m_loginMsg->clear();
    m_latest.clear();
    m_online.clear();
    m_chartPoints.clear();
    m_root->setCurrentWidget(m_loginPage);
    m_loginUser->setFocus();
    statusBar()->showMessage(QStringLiteral("已退出登录"));
}

void MainWindow::onNavChanged(int row)
{
    if (row < 0)
        return;
    QListWidgetItem *item = m_nav->item(row);
    if (!item)
        return;
    switchPage(item->data(Qt::UserRole).toInt());
}

void MainWindow::buildNavForRole()
{
    m_nav->clear();
    QVector<int> pages;
    if (m_user.role == QLatin1String("admin")) {
        for (int i = PageDashboard; i <= PageEvents; ++i)
            pages.append(i);
    } else if (m_user.role == QLatin1String("manager")) {
        pages = {PageDashboard, PageRealtime, PageAlarms, PageHistory, PageSettings};
    } else if (m_user.role == QLatin1String("student")) {
        pages = {PageStudentHome, PageStudentUsage, PageStudentPayment, PageStudentAlarms, PageSettings};
    }

    const QStringList names = pageNames();
    for (int i : pages) {
        if (i < 0 || i >= names.size())
            continue;
        auto *item = new QListWidgetItem(names.at(i));
        item->setData(Qt::UserRole, i);
        m_nav->addItem(item);
    }
    if (m_nav->count() > 0)
        m_nav->setCurrentRow(0);
}

void MainWindow::switchPage(int index)
{
    if (!m_pages || index < 0 || index >= m_pages->count())
        return;
    const int old = m_pages->currentIndex();
    m_pages->setCurrentIndex(index);
    m_pageTitle->setText(pageNames().value(index));

    if (index == PageRealtime && old != index) {
        m_chartPoints.clear();
        onTreeSelectionChanged();
    } else if (index == PageRooms) {
        refreshRoomsTable();
    } else if (index == PageDevices) {
        refreshDevicesTable();
    } else if (index == PageRules) {
        refreshRulesTable();
    } else if (index == PageAlarms) {
        refreshAlarms();
    } else if (index == PageHistory) {
        const QDateTime now = QDateTime::currentDateTime();
        m_historyEnd->setDateTime(now);
        m_historyStart->setDateTime(now.addSecs(-3600));
    } else if (index == PageSimulator) {
        updateSimulatorDeviceCombo();
    } else if (index == PageSettings) {
        updateTopUserLabel();
    } else if (index == PageEvents) {
        refreshEvents();
    } else if (index == PageStudentHome) {
        refreshStudentHome();
    } else if (index == PageStudentUsage) {
        const QDateTime now = QDateTime::currentDateTime();
        m_stuUsageEnd->setDateTime(now);
        m_stuUsageStart->setDateTime(now.addSecs(-3600));
        onStudentUsageQuery();
    } else if (index == PageStudentPayment) {
        refreshStudentPayment();
    } else if (index == PageStudentAlarms) {
        refreshStudentAlarms();
    }
}

void MainWindow::updateTopUserLabel()
{
    if (!m_userLabel)
        return;
    if (!m_loggedIn) {
        m_userLabel->clear();
        if (m_settingsUser)
            m_settingsUser->clear();
        return;
    }
    QString role;
    if (m_user.role == QLatin1String("admin"))
        role = QStringLiteral("管理员");
    else if (m_user.role == QLatin1String("manager"))
        role = QStringLiteral("宿管");
    else
        role = QStringLiteral("学生");

    QString detail = role;
    if (m_user.role == QLatin1String("student")) {
        if (!m_user.fullName.isEmpty())
            detail = m_user.fullName + QStringLiteral("（学生");
        else
            detail = QStringLiteral("学生");
        const QString room = roomName(m_user.roomId);
        if (!room.isEmpty())
            detail += QStringLiteral(" · ") + room;
        detail += QStringLiteral("）");
    }

    QString text;
    if (m_user.role == QLatin1String("student"))
        text = QStringLiteral("当前用户：") + detail;
    else
        text = QStringLiteral("当前用户：") + m_user.fullName + QStringLiteral("（") + role + QStringLiteral("）");
    m_userLabel->setText(text);
    if (m_settingsUser) {
        if (m_user.role == QLatin1String("student"))
            m_settingsUser->setText(detail);
        else
            m_settingsUser->setText(m_user.fullName + QStringLiteral("（") + role + QStringLiteral("）"));
    }
    if (m_btnSimToggle)
        m_btnSimToggle->setVisible(m_user.role == QLatin1String("admin"));
}

void MainWindow::loadStaticData()
{
    m_buildings.clear();
    m_rooms.clear();
    m_devices.clear();

    QSqlDatabase db = Database::instance().mainDb();
    QSqlQuery q(db);

    if (q.exec(QStringLiteral("SELECT id,name FROM Building ORDER BY id"))) {
        while (q.next()) {
            BuildingInfo b;
            b.id = q.value(0).toInt();
            b.name = q.value(1).toString();
            m_buildings.append(b);
        }
    }

    if (q.exec(QStringLiteral(
            "SELECT r.id,r.building_id,b.name,r.floor,r.room_no,r.status "
            "FROM Room r JOIN Building b ON b.id=r.building_id "
            "ORDER BY b.id,r.floor,r.room_no"))) {
        while (q.next()) {
            RoomInfo r;
            r.id = q.value(0).toInt();
            r.buildingId = q.value(1).toInt();
            r.buildingName = q.value(2).toString();
            r.floor = q.value(3).toInt();
            r.roomNo = q.value(4).toString();
            r.status = q.value(5).toInt();
            m_rooms.append(r);
        }
    }

    if (q.exec(QStringLiteral(
            "SELECT d.id,d.room_id,d.device_no,d.type,d.rated_power,d.enabled,"
            "r.building_id,b.name,r.floor,r.room_no "
            "FROM Device d JOIN Room r ON r.id=d.room_id "
            "JOIN Building b ON b.id=r.building_id "
            "ORDER BY b.id,r.floor,r.room_no,d.id"))) {
        while (q.next()) {
            DeviceInfo d;
            d.id = q.value(0).toInt();
            d.roomId = q.value(1).toInt();
            d.deviceNo = q.value(2).toString();
            d.type = q.value(3).toString();
            d.ratedPower = q.value(4).toDouble();
            d.enabled = q.value(5).toInt() != 0;
            d.buildingId = q.value(6).toInt();
            d.buildingName = q.value(7).toString();
            d.floor = q.value(8).toInt();
            d.roomNo = q.value(9).toString();
            m_devices.append(d);
        }
    }

    QSet<int> validDeviceIds;
    for (const DeviceInfo &d : m_devices)
        validDeviceIds.insert(d.id);
    for (auto it = m_latest.begin(); it != m_latest.end();) {
        if (!validDeviceIds.contains(it.key()))
            it = m_latest.erase(it);
        else
            ++it;
    }
    for (auto it = m_online.begin(); it != m_online.end();) {
        if (!validDeviceIds.contains(it.key()))
            it = m_online.erase(it);
        else
            ++it;
    }

    // 登录或配置重载后，先把每台设备最后一条读数载入缓存，
    // 这样即使模拟器尚未启动，界面也能显示上次的用电数据。
    QSqlQuery latestQ(db);
    latestQ.prepare(QStringLiteral(
        "SELECT ts,voltage,current,power,energy,temperature,smoke,leakage,quality "
        "FROM Reading WHERE device_id=? ORDER BY ts DESC,id DESC LIMIT 1"));
    for (const DeviceInfo &d : m_devices) {
        latestQ.bindValue(0, d.id);
        if (latestQ.exec() && latestQ.next()) {
            Reading r;
            r.deviceId = d.id;
            r.tsMs = latestQ.value(0).toLongLong();
            r.voltage = latestQ.value(1).toDouble();
            r.current = latestQ.value(2).toDouble();
            r.power = latestQ.value(3).toDouble();
            r.energy = latestQ.value(4).toDouble();
            r.temperature = latestQ.value(5).toDouble();
            r.smoke = latestQ.value(6).toInt() != 0;
            r.leakage = latestQ.value(7).toInt() != 0;
            r.quality = latestQ.value(8).toString();
            m_latest.insert(d.id, r);
        }
    }

    rebuildRoomTree();
    rebuildRoomCombos();
    updateSimulatorDeviceCombo();
    refreshRoomsTable();
    refreshDevicesTable();
    refreshRulesTable();
    refreshAlarms();
    refreshDashboard();
}

void MainWindow::rebuildRoomTree()
{
    if (!m_roomTree)
        return;
    QSignalBlocker blocker(m_roomTree);
    m_roomTree->clear();

    auto *all = new QTreeWidgetItem(m_roomTree);
    all->setText(0, QStringLiteral("全部设备"));
    all->setData(0, kScopeType, QStringLiteral("all"));
    all->setData(0, kScopeId, 0);

    for (const BuildingInfo &b : m_buildings) {
        auto *buildingItem = new QTreeWidgetItem;
        buildingItem->setText(0, b.name);
        buildingItem->setData(0, kScopeType, QStringLiteral("building"));
        buildingItem->setData(0, kScopeId, b.id);

        QMap<int, QVector<RoomInfo>> floors;
        for (const RoomInfo &r : m_rooms) {
            if (r.buildingId == b.id)
                floors[r.floor].append(r);
        }
        for (auto it = floors.begin(); it != floors.end(); ++it) {
            auto *floorItem = new QTreeWidgetItem(buildingItem);
            floorItem->setText(0, QStringLiteral("%1层").arg(it.key()));
            floorItem->setData(0, kScopeType, QStringLiteral("floor"));
            floorItem->setData(0, kScopeId, b.id);
            floorItem->setData(0, kScopeFloor, it.key());
            for (const RoomInfo &r : it.value()) {
                auto *roomItem = new QTreeWidgetItem(floorItem);
                QString text = r.roomNo;
                if (r.status == 0)
                    text += QStringLiteral("（停用）");
                roomItem->setText(0, text);
                roomItem->setData(0, kScopeType, QStringLiteral("room"));
                roomItem->setData(0, kScopeId, r.id);
            }
        }
        m_roomTree->addTopLevelItem(buildingItem);
    }
    m_roomTree->expandToDepth(0);
    m_roomTree->setCurrentItem(all);
    m_roomTree->setCurrentItem(all);
    onTreeSelectionChanged();
}

void MainWindow::rebuildRoomCombos()
{
    if (!m_historyRoom)
        return;
    QSignalBlocker blocker(m_historyRoom);
    m_historyRoom->clear();
    m_historyRoom->addItem(QStringLiteral("全部房间"), 0);
    for (const RoomInfo &r : m_rooms)
        m_historyRoom->addItem(r.displayName(), r.id);
}

void MainWindow::rebuildDeviceCombos()
{
    updateSimulatorDeviceCombo();
}

void MainWindow::updateSimulatorDeviceCombo()
{
    if (!m_simDevice)
        return;
    QSignalBlocker blocker(m_simDevice);
    m_simDevice->clear();
    for (const DeviceInfo &d : m_devices) {
        if (d.enabled)
            m_simDevice->addItem(d.displayName(), d.id);
    }
}

void MainWindow::rebuildLiveTable()
{
    if (!m_liveTable)
        return;
    m_liveTable->clearContents();
    m_liveTable->setRowCount(m_scopeDevices.size());
    m_liveRowByDevice.clear();
    for (int row = 0; row < m_scopeDevices.size(); ++row) {
        const int deviceId = m_scopeDevices.at(row);
        m_liveRowByDevice.insert(deviceId, row);
        for (int col = 0; col < m_liveTable->columnCount(); ++col)
            m_liveTable->setItem(row, col, cellItem(QStringLiteral("--")));
    }
    updateLiveTable();
}

void MainWindow::updateLiveTable()
{
    if (!m_liveTable)
        return;
    for (int row = 0; row < m_liveTable->rowCount(); ++row) {
        int deviceId = -1;
        for (auto it = m_liveRowByDevice.constBegin(); it != m_liveRowByDevice.constEnd(); ++it) {
            if (it.value() == row) {
                deviceId = it.key();
                break;
            }
        }
        if (deviceId < 0)
            continue;
        const DeviceInfo *info = nullptr;
        for (const DeviceInfo &d : m_devices) {
            if (d.id == deviceId) {
                info = &d;
                break;
            }
        }
        if (!info)
            continue;

        auto readingIt = m_latest.constFind(deviceId);
        const bool has = (readingIt != m_latest.constEnd());
        const Reading r = has ? readingIt.value() : Reading();
        const bool online = m_online.value(deviceId, false);

        m_liveTable->item(row, 0)->setText(info->deviceNo);
        m_liveTable->item(row, 1)->setText(info->displayRoom());
        m_liveTable->item(row, 2)->setText(has ? QString::number(r.voltage, 'f', 1) : QStringLiteral("--"));
        m_liveTable->item(row, 3)->setText(has ? QString::number(r.current, 'f', 2) : QStringLiteral("--"));
        m_liveTable->item(row, 4)->setText(has ? QString::number(r.power, 'f', 1) : QStringLiteral("--"));
        m_liveTable->item(row, 5)->setText(has ? QString::number(r.energy, 'f', 3) : QStringLiteral("--"));
        m_liveTable->item(row, 6)->setText(has ? QString::number(r.temperature, 'f', 1) : QStringLiteral("--"));
        m_liveTable->item(row, 7)->setText(has ? (r.smoke ? QStringLiteral("是") : QStringLiteral("否")) : QStringLiteral("--"));
        m_liveTable->item(row, 8)->setText(has ? (r.leakage ? QStringLiteral("是") : QStringLiteral("否")) : QStringLiteral("--"));
        m_liveTable->item(row, 9)->setText(online ? QStringLiteral("在线") : QStringLiteral("离线"));

        const QColor smokeColor = (has && r.smoke) ? QColor(QStringLiteral("#dc2626")) : QColor(QStringLiteral("#0f172a"));
        const QColor leakColor = (has && r.leakage) ? QColor(QStringLiteral("#dc2626")) : QColor(QStringLiteral("#0f172a"));
        m_liveTable->item(row, 7)->setForeground(smokeColor);
        m_liveTable->item(row, 8)->setForeground(leakColor);
        m_liveTable->item(row, 9)->setForeground(online ? QColor(QStringLiteral("#15803d"))
                                                        : QColor(QStringLiteral("#dc2626")));
    }
}

void MainWindow::onTreeSelectionChanged()
{
    if (!m_roomTree)
        return;
    QTreeWidgetItem *item = m_roomTree->currentItem();
    m_scopeDevices.clear();
    if (item) {
        const QString type = item->data(0, kScopeType).toString();
        const int id = item->data(0, kScopeId).toInt();
        const int floor = item->data(0, kScopeFloor).toInt();
        for (const DeviceInfo &d : m_devices) {
            if (type == QLatin1String("all")
                    || (type == QLatin1String("building") && d.buildingId == id)
                    || (type == QLatin1String("floor") && d.buildingId == id && d.floor == floor)
                    || (type == QLatin1String("room") && d.roomId == id)) {
                m_scopeDevices.append(d.id);
            }
        }
    }
    m_chartPoints.clear();
    rebuildLiveTable();
    updateChart();
}

void MainWindow::onChartMetricChanged()
{
    m_chartPoints.clear();
    const int idx = m_chartMetric ? m_chartMetric->currentIndex() : 0;
    if (m_axisY) {
        if (idx == 0)
            m_axisY->setTitleText(QStringLiteral("功率 (W)"));
        else if (idx == 1)
            m_axisY->setTitleText(QStringLiteral("电流 (A)"));
        else
            m_axisY->setTitleText(QStringLiteral("温度 (℃)"));
    }
    updateChart();
}

void MainWindow::updateChart()
{
    if (!m_chart || !m_chartSeries || !m_axisX || !m_axisY)
        return;

    const int metricIndex = m_chartMetric ? m_chartMetric->currentIndex() : 0;
    double value = 0;
    bool any = false;
    for (int deviceId : m_scopeDevices) {
        if (!m_online.value(deviceId, false))
            continue;
        auto it = m_latest.constFind(deviceId);
        if (it == m_latest.constEnd())
            continue;
        any = true;
        if (metricIndex == 0)
            value += it->power;
        else if (metricIndex == 1)
            value += it->current;
        else
            value = qMax(value, it->temperature);
    }
    if (!any)
        value = 0;

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    m_chartPoints.append(qMakePair(now, value));
    while (m_chartPoints.size() > 120)
        m_chartPoints.removeFirst();

    m_chartSeries->clear();
    for (const auto &pt : m_chartPoints)
        m_chartSeries->append(double(pt.first), pt.second);

    const QString scopeName = m_roomTree && m_roomTree->currentItem()
        ? m_roomTree->currentItem()->text(0) : QStringLiteral("全部设备");
    m_chart->setTitle(QStringLiteral("实时曲线 - ") + scopeName);

    if (!m_chartPoints.isEmpty()) {
        const qint64 first = m_chartPoints.first().first;
        const qint64 last = m_chartPoints.last().first;
        m_axisX->setRange(QDateTime::fromMSecsSinceEpoch(first),
                          QDateTime::fromMSecsSinceEpoch(qMax(last, first + 1000)));
        double maxY = 0;
        for (const auto &pt : m_chartPoints)
            maxY = qMax(maxY, pt.second);
        if (maxY <= 0)
            maxY = 10;
        m_axisY->setRange(0, maxY * 1.2);
    } else {
        m_axisX->setRange(QDateTime::currentDateTime().addSecs(-60), QDateTime::currentDateTime());
        m_axisY->setRange(0, 10);
    }
}

void MainWindow::refreshRoomsTable()
{
    if (!m_roomTable)
        return;
    m_roomTable->clearContents();
    m_roomTable->setRowCount(m_rooms.size());
    for (int row = 0; row < m_rooms.size(); ++row) {
        const RoomInfo &r = m_rooms.at(row);
        auto *idItem = cellItem(QString::number(r.id));
        idItem->setData(Qt::UserRole, r.id);
        m_roomTable->setItem(row, 0, idItem);
        m_roomTable->setItem(row, 1, cellItem(r.buildingName));
        m_roomTable->setItem(row, 2, cellItem(QString::number(r.floor)));
        m_roomTable->setItem(row, 3, cellItem(r.roomNo));
        m_roomTable->setItem(row, 4, cellItem(r.status ? QStringLiteral("启用")
                                                        : QStringLiteral("停用")));
    }
}

void MainWindow::refreshDevicesTable()
{
    if (!m_deviceTable)
        return;
    m_deviceTable->clearContents();
    m_deviceTable->setRowCount(m_devices.size());
    for (int row = 0; row < m_devices.size(); ++row) {
        const DeviceInfo &d = m_devices.at(row);
        auto *idItem = cellItem(QString::number(d.id));
        idItem->setData(Qt::UserRole, d.id);
        m_deviceTable->setItem(row, 0, idItem);
        m_deviceTable->setItem(row, 1, cellItem(d.deviceNo));
        m_deviceTable->setItem(row, 2, cellItem(d.displayRoom()));
        m_deviceTable->setItem(row, 3, cellItem(d.type));
        m_deviceTable->setItem(row, 4, cellItem(QString::number(d.ratedPower, 'f', 1)));
        m_deviceTable->setItem(row, 5, cellItem(d.enabled ? QStringLiteral("是") : QStringLiteral("否")));
        m_deviceTable->setItem(row, 6, cellItem(QStringLiteral("离线")));
        m_deviceTable->setItem(row, 7, cellItem(QStringLiteral("—")));
    }
    refreshDevicesLastSeen();
}

void MainWindow::refreshDevicesLastSeen()
{
    if (!m_deviceTable)
        return;
    QSqlQuery q(Database::instance().mainDb());
    q.exec(QStringLiteral("SELECT device_id,MAX(ts) FROM Reading GROUP BY device_id"));
    QHash<int, qint64> lastSeen;
    while (q.next())
        lastSeen.insert(q.value(0).toInt(), q.value(1).toLongLong());
    for (int row = 0; row < m_deviceTable->rowCount(); ++row) {
        QTableWidgetItem *idItem = m_deviceTable->item(row, 0);
        if (!idItem)
            continue;
        const int id = idItem->data(Qt::UserRole).toInt();
        const bool online = m_online.value(id, false);
        m_deviceTable->item(row, 6)->setText(online ? QStringLiteral("在线") : QStringLiteral("离线"));
        m_deviceTable->item(row, 6)->setForeground(online ? QColor(QStringLiteral("#15803d"))
                                                          : QColor(QStringLiteral("#dc2626")));
        m_deviceTable->item(row, 7)->setText(formatTime(lastSeen.value(id, 0)));
    }
}

void MainWindow::refreshRulesTable()
{
    if (!m_ruleTable)
        return;
    m_ruleTable->clearContents();
    QSqlQuery q(Database::instance().mainDb());
    q.exec(QStringLiteral(
        "SELECT id,name,metric,comparator,threshold,duration_sec,level,enabled "
        "FROM AlarmRule ORDER BY id"));
    int row = 0;
    QVector<QStringList> rows;
    while (q.next()) {
        rows.append({
            q.value(0).toString(), q.value(1).toString(), q.value(2).toString(),
            q.value(3).toString(), q.value(4).toString(), q.value(5).toString(),
            q.value(6).toString(), q.value(7).toString()
        });
    }
    m_ruleTable->setRowCount(rows.size());
    for (const QStringList &r : rows) {
        const int id = r.at(0).toInt();
        const QString metric = r.at(2);
        auto *idItem = cellItem(r.at(1));
        idItem->setData(Qt::UserRole, id);
        idItem->setFlags(idItem->flags() & ~Qt::ItemIsEditable);
        m_ruleTable->setItem(row, 0, idItem);

        auto *metricItem = cellItem(metricLabel(metric));
        metricItem->setFlags(metricItem->flags() & ~Qt::ItemIsEditable);
        m_ruleTable->setItem(row, 1, metricItem);

        auto *cmpItem = cellItem(comparatorLabel(r.at(3)));
        cmpItem->setFlags(cmpItem->flags() & ~Qt::ItemIsEditable);
        m_ruleTable->setItem(row, 2, cmpItem);

        auto *thresholdItem = cellItem(r.at(4));
        thresholdItem->setFlags(thresholdItem->flags() | Qt::ItemIsEditable);
        m_ruleTable->setItem(row, 3, thresholdItem);

        auto *durationItem = cellItem(r.at(5));
        durationItem->setFlags(durationItem->flags() | Qt::ItemIsEditable);
        m_ruleTable->setItem(row, 4, durationItem);

        auto *levelItem = cellItem(r.at(6));
        levelItem->setFlags(levelItem->flags() & ~Qt::ItemIsEditable);
        levelItem->setForeground(levelColor(r.at(6)));
        m_ruleTable->setItem(row, 5, levelItem);

        auto *enabledItem = new QTableWidgetItem;
        enabledItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
        enabledItem->setCheckState(r.at(7).toInt() ? Qt::Checked : Qt::Unchecked);
        m_ruleTable->setItem(row, 6, enabledItem);
        ++row;
    }
}

void MainWindow::refreshAlarms()
{
    if (!m_alarmTable)
        return;
    QSqlDatabase db = Database::instance().mainDb();
    QSqlQuery q(db);
    const QString filter = m_alarmStatusFilter ? m_alarmStatusFilter->currentText() : QStringLiteral("全部");
    QString sql = QStringLiteral(
        "SELECT a.id,a.start_ts,b.name,r.room_no,d.device_no,a.message,a.level,a.source,a.status,a.ack_user "
        "FROM Alarm a LEFT JOIN Device d ON d.id=a.device_id "
        "LEFT JOIN Room r ON r.id=a.room_id LEFT JOIN Building b ON b.id=r.building_id ");
    if (filter != QStringLiteral("全部"))
        sql += QStringLiteral("WHERE a.status=? ");
    sql += QStringLiteral("ORDER BY a.id DESC LIMIT 300");
    q.prepare(sql);
    if (filter != QStringLiteral("全部"))
        q.addBindValue(filter);
    if (!q.exec()) {
        qWarning() << "refresh alarms failed:" << q.lastError().text();
        return;
    }

    struct Row { int id; QString time; QString room; QString device; QString message;
                 QString level; QString source; QString status; QString ack; };
    QVector<Row> rows;
    while (q.next()) {
        Row r;
        r.id = q.value(0).toInt();
        r.time = formatTime(q.value(1).toLongLong());
        const QString building = q.value(2).toString();
        const QString roomNo = q.value(3).toString();
        r.room = building.isEmpty() && roomNo.isEmpty() ? QStringLiteral("—")
                                                        : building + QLatin1Char(' ') + roomNo;
        r.device = q.value(4).toString();
        r.message = q.value(5).toString();
        r.level = q.value(6).toString();
        r.source = q.value(7).toString();
        r.status = q.value(8).toString();
        r.ack = q.value(9).toString();
        rows.append(r);
    }
    m_alarmStatus.clear();
    QVector<QStringList> displayRows;
    displayRows.reserve(rows.size());
    for (const Row &r : rows) {
        m_alarmStatus.insert(r.id, r.status);
        displayRows.append({QString::number(r.id), r.time, r.room, r.device, r.message,
                            r.level, r.source, r.status,
                            r.ack.isEmpty() ? QStringLiteral("—") : r.ack});
    }
    m_alarmModel->setRows({
        QStringLiteral("ID"), QStringLiteral("开始时间"), QStringLiteral("房间"),
        QStringLiteral("设备"), QStringLiteral("报警内容"), QStringLiteral("等级"),
        QStringLiteral("来源"), QStringLiteral("状态"), QStringLiteral("确认人")
    }, displayRows, 4);
    m_alarmTable->clearSelection();
    m_alarmTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_alarmTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    if (m_btnAck)
        m_btnAck->setEnabled(false);
    if (m_btnClose)
        m_btnClose->setEnabled(false);
}

void MainWindow::refreshDashboard()
{
    if (!m_loggedIn || !m_cardPower)
        return;
    QSqlDatabase db = Database::instance().mainDb();
    QSqlQuery q(db);

    double totalPower = 0;
    int onlineCount = 0;
    int enabledCount = 0;
    for (const DeviceInfo &d : m_devices) {
        if (!d.enabled)
            continue;
        ++enabledCount;
        if (m_online.value(d.id, false)) {
            ++onlineCount;
            auto it = m_latest.constFind(d.id);
            if (it != m_latest.constEnd())
                totalPower += it->power;
        }
    }

    const qint64 dayStart = QDateTime(QDate::currentDate(), QTime(0, 0)).toMSecsSinceEpoch();
    double todayEnergy = 0;
    QSqlQuery energyQuery(db);
    energyQuery.prepare(QStringLiteral(
        "SELECT COALESCE(SUM(mx - mn),0) FROM ("
        "SELECT device_id, MAX(energy) AS mx, MIN(energy) AS mn "
        "FROM Reading WHERE ts >= ? GROUP BY device_id)"));
    energyQuery.addBindValue(dayStart);
    if (energyQuery.exec() && energyQuery.next())
        todayEnergy = energyQuery.value(0).toDouble();

    int unacked = 0;
    QSqlQuery countQuery(db);
    if (countQuery.exec(QStringLiteral("SELECT COUNT(*) FROM Alarm WHERE status='未确认'"))
            && countQuery.next())
        unacked = countQuery.value(0).toInt();

    m_cardPower->setText(QString::number(totalPower, 'f', 1) + QStringLiteral(" W"));
    m_cardEnergy->setText(QString::number(todayEnergy, 'f', 3) + QStringLiteral(" kWh"));
    m_cardOnline->setText(QString::number(onlineCount) + QStringLiteral(" / ")
                          + QString::number(enabledCount));
    m_cardAlarm->setText(QString::number(unacked));
    m_cardAlarm->setStyleSheet(unacked > 0
        ? QStringLiteral("color: #dc2626; font-size: 24px; font-weight: 700;")
        : QStringLiteral("color: #0f172a; font-size: 24px; font-weight: 700;"));

    if (m_recentAlarmTable) {
        QSqlQuery recent(db);
        recent.exec(QStringLiteral(
            "SELECT a.start_ts,b.name,r.room_no,d.device_no,a.message,a.level,a.status "
            "FROM Alarm a LEFT JOIN Device d ON d.id=a.device_id "
            "LEFT JOIN Room r ON r.id=a.room_id LEFT JOIN Building b ON b.id=r.building_id "
            "ORDER BY a.id DESC LIMIT 8"));
        QVector<QStringList> rows;
        while (recent.next()) {
            QString room = recent.value(1).toString() + QLatin1Char(' ') + recent.value(2).toString();
            rows.append({
                formatTime(recent.value(0).toLongLong()),
                room.trimmed().isEmpty() ? QStringLiteral("—") : room,
                recent.value(3).toString(),
                recent.value(4).toString(),
                recent.value(5).toString(),
                recent.value(6).toString()
            });
        }
        m_recentAlarmTable->clearContents();
        m_recentAlarmTable->setRowCount(rows.size());
        for (int row = 0; row < rows.size(); ++row) {
            const QStringList &r = rows.at(row);
            for (int col = 0; col < r.size(); ++col) {
                auto *item = cellItem(r.at(col), col == 3 ? Qt::AlignLeft : Qt::AlignCenter);
                if (col == 3)
                    item->setToolTip(r.at(col));
                if (col == 4)
                    item->setForeground(levelColor(r.at(col)));
                m_recentAlarmTable->setItem(row, col, item);
            }
        }
    }
}

void MainWindow::refreshEvents()
{
    if (!m_eventTable)
        return;
    QSqlQuery q(Database::instance().mainDb());
    if (!q.exec(QStringLiteral(
            "SELECT ts,username,action,detail FROM EventLog ORDER BY id DESC LIMIT 300"))) {
        qWarning() << "refresh events failed:" << q.lastError().text();
        return;
    }
    struct Row { QString time, user, action, detail; };
    QVector<Row> rows;
    while (q.next()) {
        Row r;
        r.time = formatTime(q.value(0).toLongLong());
        r.user = q.value(1).toString();
        r.action = q.value(2).toString();
        r.detail = q.value(3).toString();
        rows.append(r);
    }
    m_eventTable->clearContents();
    m_eventTable->setRowCount(rows.size());
    for (int row = 0; row < rows.size(); ++row) {
        const Row &r = rows.at(row);
        m_eventTable->setItem(row, 0, cellItem(r.time));
        m_eventTable->setItem(row, 1, cellItem(r.user.isEmpty() ? QStringLiteral("—") : r.user));
        m_eventTable->setItem(row, 2, cellItem(r.action));
        auto *detailItem = cellItem(r.detail.isEmpty() ? QStringLiteral("—") : r.detail, Qt::AlignLeft);
        detailItem->setToolTip(r.detail);
        m_eventTable->setItem(row, 3, detailItem);
    }
}

QString MainWindow::roomName(int roomId) const
{
    for (const RoomInfo &r : m_rooms) {
        if (r.id == roomId)
            return r.displayName();
    }
    return QString();
}

int MainWindow::deviceRoomId(int deviceId) const
{
    for (const DeviceInfo &d : m_devices) {
        if (d.id == deviceId)
            return d.roomId;
    }
    return 0;
}

double MainWindow::roomLatestEnergyTotal(int roomId) const
{
    QSqlQuery q(Database::instance().mainDb());
    q.prepare(QStringLiteral(
        "SELECT COALESCE(SUM(e),0) FROM ("
        "SELECT (SELECT r.energy FROM Reading r WHERE r.device_id=d.id "
        "ORDER BY r.ts DESC,r.id DESC LIMIT 1) AS e "
        "FROM Device d WHERE d.room_id=?)"));
    q.addBindValue(roomId);
    if (q.exec() && q.next())
        return q.value(0).toDouble();
    return 0;
}

double MainWindow::roomEnergyBetween(int roomId, qint64 beginMs, qint64 endMs) const
{
    QSqlQuery q(Database::instance().mainDb());
    q.prepare(QStringLiteral(
        "SELECT COALESCE(SUM(e),0) FROM ("
        "SELECT MAX(r.energy)-MIN(r.energy) AS e "
        "FROM Reading r JOIN Device d ON d.id=r.device_id "
        "WHERE d.room_id=? AND r.ts>=? AND r.ts<=? GROUP BY r.device_id)"));
    q.addBindValue(roomId);
    q.addBindValue(beginMs);
    q.addBindValue(endMs);
    if (q.exec() && q.next())
        return q.value(0).toDouble();
    return 0;
}

double MainWindow::roomPaidTotal(int roomId) const
{
    QSqlQuery q(Database::instance().mainDb());
    q.prepare(QStringLiteral("SELECT COALESCE(SUM(amount),0) FROM Payment WHERE room_id=?"));
    q.addBindValue(roomId);
    if (q.exec() && q.next())
        return q.value(0).toDouble();
    return 0;
}

void MainWindow::refreshStudentHome()
{
    if (!m_stuHomeTitle)
        return;
    const int roomId = m_user.roomId;
    if (m_user.role != QLatin1String("student") || roomId <= 0) {
        m_stuHomeTitle->setText(QStringLiteral("我的宿舍 · 未绑定房间"));
        return;
    }

    m_stuHomeTitle->setText(QStringLiteral("我的宿舍 · ") + roomName(roomId)
                            + (m_user.fullName.isEmpty() ? QString() : QStringLiteral(" · ") + m_user.fullName));

    QVector<DeviceInfo> roomDevices;
    double power = 0;
    double maxTemp = 0;
    bool hasTemp = false;
    int online = 0;
    int enabled = 0;
    for (const DeviceInfo &d : m_devices) {
        if (d.roomId != roomId)
            continue;
        roomDevices.append(d);
        if (d.enabled)
            ++enabled;
        if (m_online.value(d.id, false))
            ++online;
        auto it = m_latest.constFind(d.id);
        if (it != m_latest.constEnd()) {
            power += it->power;
            if (!hasTemp || it->temperature > maxTemp) {
                maxTemp = it->temperature;
                hasTemp = true;
            }
        }
    }

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 dayStart = QDateTime(QDate::currentDate(), QTime(0, 0)).toMSecsSinceEpoch();
    const double todayEnergy = roomEnergyBetween(roomId, dayStart, now + 1000);
    const double payable = roundMoney(roomLatestEnergyTotal(roomId) * kElectricityPrice);
    const double paid = roundMoney(roomPaidTotal(roomId));
    const double due = qMax(0.0, roundMoney(payable - paid));

    m_stuCardPower->setText(QString::number(power, 'f', 1) + QStringLiteral(" W"));
    m_stuCardEnergy->setText(QString::number(todayEnergy, 'f', 3) + QStringLiteral(" kWh"));
    m_stuCardTemp->setText(hasTemp ? QString::number(maxTemp, 'f', 1) + QStringLiteral(" ℃")
                                   : QStringLiteral("-- ℃"));
    m_stuCardOnline->setText(QString::number(online) + QStringLiteral(" / ") + QString::number(enabled));
    m_stuCardDue->setText(moneyText(due));
    m_stuCardDue->setStyleSheet(due > 0.0
        ? QStringLiteral("color:#dc2626; font-size:24px; font-weight:700;")
        : QStringLiteral("color:#15803d; font-size:24px; font-weight:700;"));

    if (m_stuHomeDeviceTable) {
        m_stuHomeDeviceTable->clearContents();
        m_stuHomeDeviceTable->setRowCount(roomDevices.size());
        for (int row = 0; row < roomDevices.size(); ++row) {
            const DeviceInfo &d = roomDevices.at(row);
            const bool has = m_latest.contains(d.id);
            const Reading r = has ? m_latest.value(d.id) : Reading();
            const bool isOnline = m_online.value(d.id, false);
            m_stuHomeDeviceTable->setItem(row, 0, cellItem(d.deviceNo));
            m_stuHomeDeviceTable->setItem(row, 1, cellItem(has ? QString::number(r.voltage, 'f', 1) : QStringLiteral("--")));
            m_stuHomeDeviceTable->setItem(row, 2, cellItem(has ? QString::number(r.current, 'f', 2) : QStringLiteral("--")));
            m_stuHomeDeviceTable->setItem(row, 3, cellItem(has ? QString::number(r.power, 'f', 1) : QStringLiteral("--")));
            m_stuHomeDeviceTable->setItem(row, 4, cellItem(has ? QString::number(r.temperature, 'f', 1) : QStringLiteral("--")));
            auto *smokeItem = cellItem(has ? (r.smoke ? QStringLiteral("是") : QStringLiteral("否")) : QStringLiteral("--"));
            auto *leakItem = cellItem(has ? (r.leakage ? QStringLiteral("是") : QStringLiteral("否")) : QStringLiteral("--"));
            if (has && r.smoke)
                smokeItem->setForeground(QColor(QStringLiteral("#dc2626")));
            if (has && r.leakage)
                leakItem->setForeground(QColor(QStringLiteral("#dc2626")));
            m_stuHomeDeviceTable->setItem(row, 5, smokeItem);
            m_stuHomeDeviceTable->setItem(row, 6, leakItem);
            auto *statusItem = cellItem(isOnline ? QStringLiteral("在线") : QStringLiteral("离线"));
            statusItem->setForeground(isOnline ? QColor(QStringLiteral("#15803d"))
                                               : QColor(QStringLiteral("#dc2626")));
            m_stuHomeDeviceTable->setItem(row, 7, statusItem);
        }
    }

    if (m_stuHomeAlarmTable) {
        QSqlQuery q(Database::instance().mainDb());
        q.prepare(QStringLiteral(
            "SELECT a.start_ts,d.device_no,a.message,a.level,a.status "
            "FROM Alarm a LEFT JOIN Device d ON d.id=a.device_id "
            "WHERE a.room_id=? ORDER BY a.id DESC LIMIT 5"));
        q.addBindValue(roomId);
        QVector<QStringList> rows;
        if (q.exec()) {
            while (q.next()) {
                rows.append({
                    formatTime(q.value(0).toLongLong()),
                    q.value(1).toString(),
                    q.value(2).toString(),
                    q.value(3).toString(),
                    q.value(4).toString()
                });
            }
        }
        m_stuHomeAlarmTable->clearContents();
        m_stuHomeAlarmTable->setRowCount(rows.size());
        for (int row = 0; row < rows.size(); ++row) {
            const QStringList &values = rows.at(row);
            for (int col = 0; col < values.size(); ++col) {
                auto *item = cellItem(values.at(col), col == 2 ? Qt::AlignLeft : Qt::AlignCenter);
                if (col == 2)
                    item->setToolTip(values.at(col));
                if (col == 3)
                    item->setForeground(levelColor(values.at(col)));
                m_stuHomeAlarmTable->setItem(row, col, item);
            }
        }
    }
}

void MainWindow::refreshStudentPayment()
{
    if (!m_stuPayRoom)
        return;
    const int roomId = m_user.roomId;
    if (m_user.role != QLatin1String("student") || roomId <= 0) {
        m_stuPayRoom->setText(QStringLiteral("未绑定房间"));
        m_stuPayButton->setEnabled(false);
        if (m_stuPayCredit)
            m_stuPayCredit->clear();
        return;
    }

    const double totalEnergy = roomLatestEnergyTotal(roomId);
    const double payable = roundMoney(totalEnergy * kElectricityPrice);
    const double paid = roundMoney(roomPaidTotal(roomId));
    const double due = qMax(0.0, roundMoney(payable - paid));

    m_stuPayRoom->setText(roomName(roomId));
    m_stuPayUsage->setText(QString::number(totalEnergy, 'f', 3) + QStringLiteral(" kWh"));
    m_stuPayPayable->setText(moneyText(payable));
    m_stuPayPaid->setText(moneyText(paid));
    m_stuPayDue->setText(moneyText(due));
    m_stuPayDue->setStyleSheet(due > 0.0
        ? QStringLiteral("font-size: 22px; font-weight: 700; color: #dc2626;")
        : QStringLiteral("font-size: 22px; font-weight: 700; color: #15803d;"));
    if (m_stuPayCredit)
        m_stuPayCredit->setText(moneyText(qMax(0.0, roundMoney(paid - payable))));
    m_stuPayButton->setEnabled(true);
    m_stuPayButton->setText(QStringLiteral("缴费 / 预存（模拟）"));

    if (m_stuPayTable) {
        QSqlQuery q(Database::instance().mainDb());
        q.prepare(QStringLiteral(
            "SELECT ts,amount,method,note FROM Payment WHERE room_id=? ORDER BY ts DESC,id DESC LIMIT 100"));
        q.addBindValue(roomId);
        QVector<QStringList> rows;
        if (q.exec()) {
            while (q.next()) {
                rows.append({
                    formatTime(q.value(0).toLongLong()),
                    QString::number(q.value(1).toDouble(), 'f', 2),
                    q.value(2).toString(),
                    q.value(3).toString()
                });
            }
        }
        m_stuPayTable->clearContents();
        m_stuPayTable->setRowCount(rows.size());
        for (int row = 0; row < rows.size(); ++row) {
            const QStringList &values = rows.at(row);
            for (int col = 0; col < values.size(); ++col) {
                auto *item = cellItem(values.at(col), col == 3 ? Qt::AlignLeft : Qt::AlignCenter);
                if (col == 3)
                    item->setToolTip(values.at(col));
                m_stuPayTable->setItem(row, col, item);
            }
        }
    }
}

void MainWindow::refreshStudentAlarms()
{
    if (!m_stuAlarmTable)
        return;
    const int roomId = m_user.roomId;
    if (m_user.role != QLatin1String("student") || roomId <= 0 || !m_stuAlarmFilter) {
        m_stuAlarmTable->clearContents();
        m_stuAlarmTable->setRowCount(0);
        return;
    }

    const QString filter = m_stuAlarmFilter->currentText();
    QString sql = QStringLiteral(
        "SELECT a.id,a.start_ts,d.device_no,a.message,a.level,a.source,a.status,a.ack_user "
        "FROM Alarm a LEFT JOIN Device d ON d.id=a.device_id WHERE a.room_id=? ");
    if (filter != QStringLiteral("全部"))
        sql += QStringLiteral("AND a.status=? ");
    sql += QStringLiteral("ORDER BY a.id DESC LIMIT 300");
    QSqlQuery q(Database::instance().mainDb());
    q.prepare(sql);
    q.addBindValue(roomId);
    if (filter != QStringLiteral("全部"))
        q.addBindValue(filter);
    if (!q.exec()) {
        qWarning() << "refresh student alarms failed:" << q.lastError().text();
        return;
    }

    struct Row {
        int id;
        QString time, device, message, level, source, status, ack;
    };
    QVector<Row> rows;
    while (q.next()) {
        Row r;
        r.id = q.value(0).toInt();
        r.time = formatTime(q.value(1).toLongLong());
        r.device = q.value(2).toString();
        r.message = q.value(3).toString();
        r.level = q.value(4).toString();
        r.source = q.value(5).toString();
        r.status = q.value(6).toString();
        r.ack = q.value(7).toString();
        rows.append(r);
    }

    m_stuAlarmTable->clearContents();
    m_stuAlarmTable->setRowCount(rows.size());
    for (int row = 0; row < rows.size(); ++row) {
        const Row &r = rows.at(row);
        m_stuAlarmTable->setItem(row, 0, cellItem(QString::number(r.id)));
        m_stuAlarmTable->setItem(row, 1, cellItem(r.time));
        m_stuAlarmTable->setItem(row, 2, cellItem(r.device));
        auto *messageItem = cellItem(r.message, Qt::AlignLeft);
        messageItem->setToolTip(r.message);
        m_stuAlarmTable->setItem(row, 3, messageItem);
        auto *levelItem = cellItem(r.level);
        levelItem->setForeground(levelColor(r.level));
        m_stuAlarmTable->setItem(row, 4, levelItem);
        auto *sourceItem = cellItem(r.source);
        if (r.source == QStringLiteral("学生上报"))
            sourceItem->setForeground(QColor(QStringLiteral("#7c3aed")));
        m_stuAlarmTable->setItem(row, 5, sourceItem);
        m_stuAlarmTable->setItem(row, 6, cellItem(r.status));
        m_stuAlarmTable->setItem(row, 7, cellItem(r.ack.isEmpty() ? QStringLiteral("—") : r.ack));
    }
}

void MainWindow::onSimulatorToggle()
{
    if (!m_worker)
        return;
    Database::instance().logEvent(m_user.username,
        m_simRunning ? QStringLiteral("停止模拟器") : QStringLiteral("启动模拟器"));
    if (m_btnSimToggle)
        m_btnSimToggle->setEnabled(false);
    if (m_simTogglePage)
        m_simTogglePage->setEnabled(false);
    if (m_simRunning)
        QMetaObject::invokeMethod(m_worker, "stopSimulation", Qt::QueuedConnection);
    else
        QMetaObject::invokeMethod(m_worker, "startSimulation", Qt::QueuedConnection);
}

void MainWindow::onSimulatorStateChanged(bool running)
{
    m_simRunning = running;
    setSimRunningUi(running);
}

void MainWindow::setSimRunningUi(bool running)
{
    if (m_btnSimToggle) {
        m_btnSimToggle->setText(running ? QStringLiteral("■ 停止模拟") : QStringLiteral("▶ 启动模拟"));
        m_btnSimToggle->setEnabled(true);
    }
    if (m_simTogglePage) {
        m_simTogglePage->setText(running ? QStringLiteral("■ 停止模拟") : QStringLiteral("▶ 启动模拟"));
        m_simTogglePage->setEnabled(true);
    }
    if (m_simStateLabel)
        m_simStateLabel->setText(running ? QStringLiteral("运行中：已连接模拟器网关，正在接收遥测数据")
                                         : QStringLiteral("未运行（请先启动 device_simulator.exe，再点“启动模拟”）"));
}

void MainWindow::onReadingReady(const Reading &reading)
{
    m_latest.insert(reading.deviceId, reading);
    m_online.insert(reading.deviceId, true);
}

void MainWindow::onAlarmRaised(const AlarmEvent &alarm)
{
    if (!m_loggedIn)
        return;
    const bool student = (m_user.role == QLatin1String("student"));
    if (student && deviceRoomId(alarm.deviceId) != m_user.roomId)
        return;

    showToast(QStringLiteral("⚠ ") + alarm.message + QStringLiteral("（") + alarm.level + QStringLiteral("）"));
    if (m_soundOn)
        QApplication::beep();
    if (student) {
        if (m_pages && m_pages->currentIndex() == PageStudentHome)
            refreshStudentHome();
        else if (m_pages && m_pages->currentIndex() == PageStudentAlarms)
            refreshStudentAlarms();
    } else {
        if (m_pages && m_pages->currentIndex() == PageAlarms)
            refreshAlarms();
        refreshDashboard();
    }
}

void MainWindow::onAlarmRecovered(int alarmId, int deviceId, int ruleId)
{
    if (!m_loggedIn)
        return;
    Q_UNUSED(alarmId)
    Q_UNUSED(ruleId)
    const bool student = (m_user.role == QLatin1String("student"));
    if (student) {
        if (deviceRoomId(deviceId) != m_user.roomId)
            return;
        if (m_pages && m_pages->currentIndex() == PageStudentHome)
            refreshStudentHome();
        else if (m_pages && m_pages->currentIndex() == PageStudentAlarms)
            refreshStudentAlarms();
    } else {
        if (m_pages && m_pages->currentIndex() == PageAlarms)
            refreshAlarms();
        refreshDashboard();
    }
}

void MainWindow::onDeviceOnlineChanged(int deviceId, bool online)
{
    m_online.insert(deviceId, online);
}

void MainWindow::onUiTick()
{
    if (!m_loggedIn)
        return;
    if (m_user.role == QLatin1String("student")) {
        if (m_pages && m_pages->currentIndex() == PageStudentHome)
            refreshStudentHome();
        else if (m_pages && m_pages->currentIndex() == PageStudentPayment)
            refreshStudentPayment();
        return;
    }
    refreshDashboard();
    if (m_pages && m_pages->currentIndex() == PageRealtime) {
        updateLiveTable();
        updateChart();
    } else if (m_pages && m_pages->currentIndex() == PageDevices) {
        refreshDevicesLastSeen();
    }
}

void MainWindow::showToast(const QString &text)
{
    if (!m_alarmBanner)
        return;
    m_alarmBanner->setText(text);
    m_alarmBanner->show();
    if (m_bannerTimer)
        m_bannerTimer->start(6000);
}

void MainWindow::onRoomAdd()
{
    RoomDialog dlg(this, m_buildings);
    if (dlg.exec() != QDialog::Accepted)
        return;
    QSqlQuery q(Database::instance().mainDb());
    q.prepare(QStringLiteral("SELECT COUNT(*) FROM Room WHERE building_id=? AND room_no=?"));
    q.addBindValue(dlg.buildingId());
    q.addBindValue(dlg.roomNo());
    if (q.exec() && q.next() && q.value(0).toInt() > 0) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("该房间已存在"));
        return;
    }
    QSqlQuery ins(Database::instance().mainDb());
    ins.prepare(QStringLiteral("INSERT INTO Room(building_id,floor,room_no,status) VALUES(?,?,?,?)"));
    ins.addBindValue(dlg.buildingId());
    ins.addBindValue(dlg.floor());
    ins.addBindValue(dlg.roomNo());
    ins.addBindValue(dlg.status());
    if (!ins.exec()) {
        QMessageBox::warning(this, QStringLiteral("添加失败"), ins.lastError().text());
        return;
    }
    Database::instance().logEvent(m_user.username, QStringLiteral("添加房间"), dlg.roomNo());
    QMetaObject::invokeMethod(m_worker, "reloadConfig", Qt::QueuedConnection);
    loadStaticData();
}

void MainWindow::onRoomEdit()
{
    if (!m_roomTable)
        return;
    const int row = m_roomTable->currentRow();
    if (row < 0) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择要修改的房间"));
        return;
    }
    const int roomId = m_roomTable->item(row, 0)->data(Qt::UserRole).toInt();
    int index = -1;
    for (int i = 0; i < m_rooms.size(); ++i) {
        if (m_rooms.at(i).id == roomId) {
            index = i;
            break;
        }
    }
    if (index < 0)
        return;
    RoomInfo existing = m_rooms.at(index);
    RoomDialog dlg(this, m_buildings, &existing);
    if (dlg.exec() != QDialog::Accepted)
        return;
    QSqlQuery q(Database::instance().mainDb());
    q.prepare(QStringLiteral("UPDATE Room SET building_id=?,floor=?,room_no=?,status=? WHERE id=?"));
    q.addBindValue(dlg.buildingId());
    q.addBindValue(dlg.floor());
    q.addBindValue(dlg.roomNo());
    q.addBindValue(dlg.status());
    q.addBindValue(roomId);
    if (!q.exec()) {
        QMessageBox::warning(this, QStringLiteral("修改失败"), q.lastError().text());
        return;
    }
    Database::instance().logEvent(m_user.username, QStringLiteral("修改房间"), dlg.roomNo());
    QMetaObject::invokeMethod(m_worker, "reloadConfig", Qt::QueuedConnection);
    loadStaticData();
}

void MainWindow::onRoomDelete()
{
    if (!m_roomTable)
        return;
    const int row = m_roomTable->currentRow();
    if (row < 0) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择要删除的房间"));
        return;
    }
    const int roomId = m_roomTable->item(row, 0)->data(Qt::UserRole).toInt();
    QSqlQuery check(Database::instance().mainDb());
    check.prepare(QStringLiteral("SELECT COUNT(*) FROM Device WHERE room_id=?"));
    check.addBindValue(roomId);
    if (check.exec() && check.next() && check.value(0).toInt() > 0) {
        QMessageBox::warning(this, QStringLiteral("无法删除"), QStringLiteral("该房间仍绑定了设备，请先删除或迁移设备"));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("确认删除"), QStringLiteral("确定删除该房间吗？"))
            != QMessageBox::Yes)
        return;
    QSqlQuery q(Database::instance().mainDb());
    q.prepare(QStringLiteral("DELETE FROM Room WHERE id=?"));
    q.addBindValue(roomId);
    if (!q.exec()) {
        QMessageBox::warning(this, QStringLiteral("删除失败"), q.lastError().text());
        return;
    }
    Database::instance().logEvent(m_user.username, QStringLiteral("删除房间"), QString::number(roomId));
    QMetaObject::invokeMethod(m_worker, "reloadConfig", Qt::QueuedConnection);
    loadStaticData();
}

void MainWindow::onDeviceAdd()
{
    DeviceDialog dlg(this, m_rooms);
    if (dlg.exec() != QDialog::Accepted)
        return;
    QSqlQuery q(Database::instance().mainDb());
    q.prepare(QStringLiteral(
        "INSERT INTO Device(room_id,device_no,type,rated_power,enabled) VALUES(?,?,?,?,?)"));
    q.addBindValue(dlg.roomId());
    q.addBindValue(dlg.deviceNo());
    q.addBindValue(dlg.deviceType());
    q.addBindValue(dlg.ratedPower());
    q.addBindValue(dlg.enabled() ? 1 : 0);
    if (!q.exec()) {
        QMessageBox::warning(this, QStringLiteral("添加失败"), q.lastError().text());
        return;
    }
    Database::instance().logEvent(m_user.username, QStringLiteral("添加设备"), dlg.deviceNo());
    QMetaObject::invokeMethod(m_worker, "reloadConfig", Qt::QueuedConnection);
    loadStaticData();
}

void MainWindow::onDeviceEdit()
{
    if (!m_deviceTable)
        return;
    const int row = m_deviceTable->currentRow();
    if (row < 0) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择要修改的设备"));
        return;
    }
    const int deviceId = m_deviceTable->item(row, 0)->data(Qt::UserRole).toInt();
    int index = -1;
    for (int i = 0; i < m_devices.size(); ++i) {
        if (m_devices.at(i).id == deviceId) {
            index = i;
            break;
        }
    }
    if (index < 0)
        return;
    DeviceInfo existing = m_devices.at(index);
    DeviceDialog dlg(this, m_rooms, &existing);
    if (dlg.exec() != QDialog::Accepted)
        return;
    QSqlQuery q(Database::instance().mainDb());
    q.prepare(QStringLiteral(
        "UPDATE Device SET room_id=?,device_no=?,type=?,rated_power=?,enabled=? WHERE id=?"));
    q.addBindValue(dlg.roomId());
    q.addBindValue(dlg.deviceNo());
    q.addBindValue(dlg.deviceType());
    q.addBindValue(dlg.ratedPower());
    q.addBindValue(dlg.enabled() ? 1 : 0);
    q.addBindValue(deviceId);
    if (!q.exec()) {
        QMessageBox::warning(this, QStringLiteral("修改失败"), q.lastError().text());
        return;
    }
    Database::instance().logEvent(m_user.username, QStringLiteral("修改设备"), dlg.deviceNo());
    QMetaObject::invokeMethod(m_worker, "reloadConfig", Qt::QueuedConnection);
    loadStaticData();
}

void MainWindow::onDeviceDelete()
{
    if (!m_deviceTable)
        return;
    const int row = m_deviceTable->currentRow();
    if (row < 0) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选择要删除的设备"));
        return;
    }
    const int deviceId = m_deviceTable->item(row, 0)->data(Qt::UserRole).toInt();
    if (QMessageBox::question(this, QStringLiteral("确认删除"), QStringLiteral("确定删除该设备吗？"))
            != QMessageBox::Yes)
        return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QSqlQuery closeAlarms(Database::instance().mainDb());
    closeAlarms.prepare(QStringLiteral(
        "UPDATE Alarm SET status='已关闭',end_ts=COALESCE(end_ts,?) "
        "WHERE device_id=? AND status IN ('未确认','已确认')"));
    closeAlarms.addBindValue(now);
    closeAlarms.addBindValue(deviceId);
    closeAlarms.exec();

    QSqlQuery q(Database::instance().mainDb());
    q.prepare(QStringLiteral("DELETE FROM Device WHERE id=?"));
    q.addBindValue(deviceId);
    if (!q.exec()) {
        QMessageBox::warning(this, QStringLiteral("删除失败"), q.lastError().text());
        return;
    }
    Database::instance().logEvent(m_user.username, QStringLiteral("删除设备"), QString::number(deviceId));
    QMetaObject::invokeMethod(m_worker, "reloadConfig", Qt::QueuedConnection);
    loadStaticData();
}

void MainWindow::onSaveRules()
{
    if (!m_ruleTable)
        return;
    QSqlDatabase db = Database::instance().mainDb();
    if (!db.transaction()) {
        QMessageBox::warning(this, QStringLiteral("保存失败"), QStringLiteral("无法开启数据库事务"));
        return;
    }
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "UPDATE AlarmRule SET threshold=?,duration_sec=?,enabled=? WHERE id=?"));
    for (int row = 0; row < m_ruleTable->rowCount(); ++row) {
        const int id = m_ruleTable->item(row, 0)->data(Qt::UserRole).toInt();
        bool ok1 = false, ok2 = false;
        const double threshold = m_ruleTable->item(row, 3)->text().trimmed().toDouble(&ok1);
        const int duration = m_ruleTable->item(row, 4)->text().trimmed().toInt(&ok2);
        if (!ok1 || threshold < 0 || !ok2 || duration < 0) {
            db.rollback();
            QMessageBox::warning(this, QStringLiteral("保存失败"),
                                 QStringLiteral("第 %1 行的阈值或持续秒数格式不正确").arg(row + 1));
            return;
        }
        q.bindValue(0, threshold);
        q.bindValue(1, duration);
        q.bindValue(2, m_ruleTable->item(row, 6)->checkState() == Qt::Checked ? 1 : 0);
        q.bindValue(3, id);
        if (!q.exec()) {
            db.rollback();
            QMessageBox::warning(this, QStringLiteral("保存失败"), q.lastError().text());
            return;
        }
    }
    if (!db.commit()) {
        QMessageBox::warning(this, QStringLiteral("保存失败"), QStringLiteral("提交规则修改失败"));
        return;
    }
    Database::instance().logEvent(m_user.username, QStringLiteral("保存报警规则"));
    QMetaObject::invokeMethod(m_worker, "reloadConfig", Qt::QueuedConnection);
    refreshRulesTable();
    showToast(QStringLiteral("报警规则已保存，新的阈值会在下一次采样时生效"));
}

void MainWindow::onAlarmFilterChanged()
{
    refreshAlarms();
}

void MainWindow::onAlarmSelectionChanged()
{
    if (!m_alarmTable) {
        return;
    }
    const int row = m_alarmTable->currentIndex().row();
    if (row < 0) {
        if (m_btnAck) m_btnAck->setEnabled(false);
        if (m_btnClose) m_btnClose->setEnabled(false);
        return;
    }
    const int id = m_alarmModel->cellText(row, 0).toInt();
    const QString status = m_alarmStatus.value(id);
    if (m_btnAck) m_btnAck->setEnabled(status == QStringLiteral("未确认"));
    if (m_btnClose) m_btnClose->setEnabled(status != QStringLiteral("已关闭"));
}

void MainWindow::onAlarmAck()
{
    if (!m_alarmTable)
        return;
    const int row = m_alarmTable->currentIndex().row();
    if (row < 0)
        return;
    const int id = m_alarmModel->cellText(row, 0).toInt();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QSqlQuery q(Database::instance().mainDb());
    q.prepare(QStringLiteral(
        "UPDATE Alarm SET status='已确认',ack_user=?,ack_ts=? WHERE id=? AND status='未确认'"));
    q.addBindValue(m_user.username);
    q.addBindValue(now);
    q.addBindValue(id);
    if (!q.exec()) {
        QMessageBox::warning(this, QStringLiteral("确认失败"), q.lastError().text());
        return;
    }
    Database::instance().logEvent(m_user.username, QStringLiteral("确认报警"), QString::number(id));
    refreshAlarms();
    refreshDashboard();
    statusBar()->showMessage(QStringLiteral("已确认报警 #") + QString::number(id), 3000);
}

void MainWindow::onAlarmClose()
{
    if (!m_alarmTable)
        return;
    const int row = m_alarmTable->currentIndex().row();
    if (row < 0)
        return;
    const int id = m_alarmModel->cellText(row, 0).toInt();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QSqlQuery q(Database::instance().mainDb());
    q.prepare(QStringLiteral(
        "UPDATE Alarm SET status='已关闭',end_ts=COALESCE(end_ts,?),"
        "ack_user=COALESCE(ack_user,?),ack_ts=COALESCE(ack_ts,?) "
        "WHERE id=? AND status<>'已关闭'"));
    q.addBindValue(now);
    q.addBindValue(m_user.username);
    q.addBindValue(now);
    q.addBindValue(id);
    if (!q.exec()) {
        QMessageBox::warning(this, QStringLiteral("关闭失败"), q.lastError().text());
        return;
    }
    Database::instance().logEvent(m_user.username, QStringLiteral("关闭报警"), QString::number(id));
    refreshAlarms();
    refreshDashboard();
    statusBar()->showMessage(QStringLiteral("已关闭报警 #") + QString::number(id), 3000);
}

void MainWindow::onHistoryQuery()
{
    if (!m_historyTable)
        return;
    const qint64 begin = m_historyStart->dateTime().toMSecsSinceEpoch();
    const qint64 end = m_historyEnd->dateTime().toMSecsSinceEpoch();
    if (begin > end) {
        QMessageBox::warning(this, QStringLiteral("查询条件"), QStringLiteral("开始时间不能晚于结束时间"));
        return;
    }
    const int roomId = m_historyRoom ? m_historyRoom->currentData().toInt() : 0;

    QSqlDatabase db = Database::instance().mainDb();
    QSqlQuery q(db);
    QString sql = QStringLiteral(
        "SELECT rd.ts,b.name,r.room_no,d.device_no,rd.voltage,rd.current,rd.power,"
        "rd.energy,rd.temperature,rd.smoke,rd.leakage "
        "FROM Reading rd LEFT JOIN Device d ON d.id=rd.device_id "
        "LEFT JOIN Room r ON r.id=d.room_id LEFT JOIN Building b ON b.id=r.building_id "
        "WHERE rd.ts>=? AND rd.ts<=? ");
    if (roomId > 0)
        sql += QStringLiteral("AND d.room_id=? ");
    sql += QStringLiteral("ORDER BY rd.ts DESC LIMIT 1000");
    q.prepare(sql);
    q.addBindValue(begin);
    q.addBindValue(end);
    if (roomId > 0)
        q.addBindValue(roomId);
    if (!q.exec()) {
        QMessageBox::warning(this, QStringLiteral("查询失败"), q.lastError().text());
        return;
    }

    struct Row { QString time, room, device, voltage, current, power, energy, temp, smoke, leakage; };
    QVector<Row> rows;
    while (q.next()) {
        Row r;
        r.time = formatTime(q.value(0).toLongLong());
        r.room = (q.value(1).toString() + QLatin1Char(' ') + q.value(2).toString()).trimmed();
        r.device = q.value(3).toString();
        r.voltage = QString::number(q.value(4).toDouble(), 'f', 1);
        r.current = QString::number(q.value(5).toDouble(), 'f', 2);
        r.power = QString::number(q.value(6).toDouble(), 'f', 1);
        r.energy = QString::number(q.value(7).toDouble(), 'f', 3);
        r.temp = QString::number(q.value(8).toDouble(), 'f', 1);
        r.smoke = q.value(9).toInt() ? QStringLiteral("是") : QStringLiteral("否");
        r.leakage = q.value(10).toInt() ? QStringLiteral("是") : QStringLiteral("否");
        rows.append(r);
    }

    QVector<QStringList> displayRows;
    displayRows.reserve(rows.size());
    for (const Row &r : rows)
        displayRows.append({r.time, r.room, r.device, r.voltage, r.current,
                            r.power, r.energy, r.temp, r.smoke, r.leakage});
    m_historyModel->setRows({
        QStringLiteral("时间"), QStringLiteral("房间"), QStringLiteral("设备"),
        QStringLiteral("电压(V)"), QStringLiteral("电流(A)"), QStringLiteral("功率(W)"),
        QStringLiteral("电量(kWh)"), QStringLiteral("温度(℃)"), QStringLiteral("烟雾"),
        QStringLiteral("漏电")
    }, displayRows);
    m_historyCount->setText(QStringLiteral("已显示 %1 条（最多显示最近 1000 条）").arg(rows.size()));
}

void MainWindow::onHistoryExport()
{
    if (!m_historyTable)
        return;
    const qint64 begin = m_historyStart->dateTime().toMSecsSinceEpoch();
    const qint64 end = m_historyEnd->dateTime().toMSecsSinceEpoch();
    if (begin > end) {
        QMessageBox::warning(this, QStringLiteral("导出条件"), QStringLiteral("开始时间不能晚于结束时间"));
        return;
    }
    const int roomId = m_historyRoom ? m_historyRoom->currentData().toInt() : 0;

    QSqlQuery q(Database::instance().mainDb());
    QString sql = QStringLiteral(
        "SELECT rd.ts,b.name,r.room_no,d.device_no,rd.voltage,rd.current,rd.power,"
        "rd.energy,rd.temperature,rd.smoke,rd.leakage "
        "FROM Reading rd LEFT JOIN Device d ON d.id=rd.device_id "
        "LEFT JOIN Room r ON r.id=d.room_id LEFT JOIN Building b ON b.id=r.building_id "
        "WHERE rd.ts>=? AND rd.ts<=? ");
    if (roomId > 0)
        sql += QStringLiteral("AND d.room_id=? ");
    sql += QStringLiteral("ORDER BY rd.ts DESC LIMIT 1000");
    q.prepare(sql);
    q.addBindValue(begin);
    q.addBindValue(end);
    if (roomId > 0)
        q.addBindValue(roomId);
    if (!q.exec()) {
        QMessageBox::warning(this, QStringLiteral("导出失败"), q.lastError().text());
        return;
    }

    QStringList lines;
    lines << QStringLiteral("时间,房间,设备,电压(V),电流(A),功率(W),电量(kWh),温度(℃),烟雾,漏电");
    int count = 0;
    while (q.next()) {
        const QString time = formatTime(q.value(0).toLongLong());
        const QString room = (q.value(1).toString() + QStringLiteral(" ") + q.value(2).toString()).trimmed();
        const QStringList values = {
            time, room, q.value(3).toString(),
            QString::number(q.value(4).toDouble(), 'f', 1),
            QString::number(q.value(5).toDouble(), 'f', 2),
            QString::number(q.value(6).toDouble(), 'f', 1),
            QString::number(q.value(7).toDouble(), 'f', 3),
            QString::number(q.value(8).toDouble(), 'f', 1),
            q.value(9).toInt() ? QStringLiteral("是") : QStringLiteral("否"),
            q.value(10).toInt() ? QStringLiteral("是") : QStringLiteral("否")
        };
        QStringList escaped;
        for (const QString &v : values)
            escaped << csvField(v);
        lines << escaped.join(QLatin1Char(','));
        ++count;
    }

    const QString defaultName = QDir::homePath() + QStringLiteral("/smartdorm_history_")
            + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"))
            + QStringLiteral(".csv");
    QString fileName = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出历史读数为 CSV"), defaultName,
        QStringLiteral("CSV 文件 (*.csv);;所有文件 (*)"));
    if (fileName.isEmpty())
        return;
    if (!fileName.endsWith(QStringLiteral(".csv"), Qt::CaseInsensitive))
        fileName += QStringLiteral(".csv");

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, QStringLiteral("导出失败"),
                             QStringLiteral("无法写入文件：") + file.errorString());
        return;
    }
    QByteArray bytes("\xEF\xBB\xBF");
    bytes += (lines.join(QStringLiteral("\r\n")) + QStringLiteral("\r\n")).toUtf8();
    file.write(bytes);
    file.close();
    statusBar()->showMessage(QStringLiteral("已导出 %1 条读数：%2")
                                 .arg(count).arg(QFileInfo(fileName).fileName()), 6000);
}

void MainWindow::onStudentAlarmFilterChanged()
{
    refreshStudentAlarms();
}

void MainWindow::onStudentReport()
{
    if (m_user.role != QLatin1String("student") || m_user.roomId <= 0)
        return;

    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("上报警情"));
    dialog.setMinimumWidth(500);
    auto *layout = new QVBoxLayout(&dialog);
    auto *form = new QFormLayout;

    auto *category = new QComboBox(&dialog);
    category->addItems({
        QStringLiteral("设备异常"),
        QStringLiteral("线路/插座异常"),
        QStringLiteral("冒烟/焦糊味"),
        QStringLiteral("漏电/触电风险"),
        QStringLiteral("其他安全隐患")
    });
    auto *device = new QComboBox(&dialog);
    device->addItem(QStringLiteral("不指定设备"), 0);
    for (const DeviceInfo &d : m_devices) {
        if (d.roomId == m_user.roomId)
            device->addItem(d.displayName(), d.id);
    }
    auto *description = new QTextEdit(&dialog);
    description->setPlaceholderText(QStringLiteral("请描述发现的安全隐患，例如插座打火、电线发热、有焦糊味等。"));
    description->setMinimumHeight(110);

    form->addRow(QStringLiteral("报警类型："), category);
    form->addRow(QStringLiteral("涉及设备："), device);
    form->addRow(QStringLiteral("情况说明："), description);
    layout->addLayout(form);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    if (auto *ok = buttons->button(QDialogButtonBox::Ok))
        ok->setText(QStringLiteral("提交报警"));
    if (auto *cancel = buttons->button(QDialogButtonBox::Cancel))
        cancel->setText(QStringLiteral("取消"));
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (description->toPlainText().trimmed().isEmpty()) {
            QMessageBox::warning(&dialog, QStringLiteral("提示"), QStringLiteral("请填写情况说明。"));
            return;
        }
        dialog.accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);

    if (dialog.exec() != QDialog::Accepted)
        return;

    const QString type = category->currentText();
    const int deviceId = device->currentData().toInt();
    const QString detail = description->toPlainText().trimmed();
    QString level = QStringLiteral("警告");
    if (type == QStringLiteral("冒烟/焦糊味") || type == QStringLiteral("漏电/触电风险"))
        level = QStringLiteral("紧急");
    else if (type == QStringLiteral("线路/插座异常"))
        level = QStringLiteral("严重");

    const QString message = roomName(m_user.roomId) + QLatin1Char(' ') + m_user.fullName
                          + QStringLiteral(" 上报警情：") + type + QStringLiteral(" - ") + detail;
    QSqlQuery q(Database::instance().mainDb());
    q.prepare(QStringLiteral(
        "INSERT INTO Alarm(device_id,room_id,rule_id,level,message,start_ts,status,source) "
        "VALUES(?,?,NULL,?,?,?,?,?)"));
    q.addBindValue(deviceId > 0 ? QVariant(deviceId) : QVariant());
    q.addBindValue(m_user.roomId);
    q.addBindValue(level);
    q.addBindValue(message);
    q.addBindValue(QDateTime::currentMSecsSinceEpoch());
    q.addBindValue(QStringLiteral("未确认"));
    q.addBindValue(QStringLiteral("学生上报"));
    if (!q.exec()) {
        QMessageBox::warning(this, QStringLiteral("上报失败"), q.lastError().text());
        return;
    }

    Database::instance().logEvent(m_user.username, QStringLiteral("学生上报警情"),
                                  type + QStringLiteral(" / ") + detail);
    refreshStudentAlarms();
    refreshStudentHome();
    QMessageBox::information(this, QStringLiteral("上报成功"),
                             QStringLiteral("警情已提交，等待管理员/宿管确认。"));
}

void MainWindow::onStudentUsageQuery()
{
    if (!m_stuUsageTable || m_user.role != QLatin1String("student") || m_user.roomId <= 0) {
        if (m_stuUsageSummary)
            m_stuUsageSummary->setText(QStringLiteral("当前账号未绑定学生宿舍，无法查询"));
        return;
    }
    const qint64 begin = m_stuUsageStart->dateTime().toMSecsSinceEpoch();
    const qint64 end = m_stuUsageEnd->dateTime().toMSecsSinceEpoch();
    if (begin > end) {
        QMessageBox::warning(this, QStringLiteral("查询条件"), QStringLiteral("开始时间不能晚于结束时间"));
        return;
    }

    if (m_stuUsageRoom)
        m_stuUsageRoom->setText(QStringLiteral("房间：") + roomName(m_user.roomId));

    QSqlQuery q(Database::instance().mainDb());
    q.prepare(QStringLiteral(
        "SELECT rd.ts,d.device_no,rd.voltage,rd.current,rd.power,rd.energy,rd.temperature,"
        "rd.smoke,rd.leakage FROM Reading rd JOIN Device d ON d.id=rd.device_id "
        "WHERE d.room_id=? AND rd.ts>=? AND rd.ts<=? "
        "ORDER BY rd.ts DESC LIMIT 1000"));
    q.addBindValue(m_user.roomId);
    q.addBindValue(begin);
    q.addBindValue(end);
    if (!q.exec()) {
        QMessageBox::warning(this, QStringLiteral("查询失败"), q.lastError().text());
        return;
    }

    struct Row {
        QString time, device, voltage, current, power, energy, temp, smoke, leakage;
    };
    QVector<Row> rows;
    while (q.next()) {
        Row r;
        r.time = formatTime(q.value(0).toLongLong());
        r.device = q.value(1).toString();
        r.voltage = QString::number(q.value(2).toDouble(), 'f', 1);
        r.current = QString::number(q.value(3).toDouble(), 'f', 2);
        r.power = QString::number(q.value(4).toDouble(), 'f', 1);
        r.energy = QString::number(q.value(5).toDouble(), 'f', 3);
        r.temp = QString::number(q.value(6).toDouble(), 'f', 1);
        r.smoke = q.value(7).toInt() ? QStringLiteral("是") : QStringLiteral("否");
        r.leakage = q.value(8).toInt() ? QStringLiteral("是") : QStringLiteral("否");
        rows.append(r);
    }

    QVector<QStringList> displayRows;
    displayRows.reserve(rows.size());
    for (const Row &r : rows)
        displayRows.append({r.time, r.device, r.voltage, r.current, r.power,
                            r.energy, r.temp, r.smoke, r.leakage});
    m_stuUsageModel->setRows({
        QStringLiteral("时间"), QStringLiteral("设备"), QStringLiteral("电压(V)"),
        QStringLiteral("电流(A)"), QStringLiteral("功率(W)"), QStringLiteral("电量(kWh)"),
        QStringLiteral("温度(℃)"), QStringLiteral("烟雾"), QStringLiteral("漏电")
    }, displayRows);

    const double used = roomEnergyBetween(m_user.roomId, begin, end);
    const double fee = roundMoney(used * kElectricityPrice);
    m_stuUsageSummary->setText(
        QStringLiteral("查询区间用电：%1 kWh，折合电费 %2；已显示 %3 条（最多显示最近 1000 条）")
            .arg(QString::number(used, 'f', 3), moneyText(fee), QString::number(rows.size())));
}

void MainWindow::onStudentPay()
{
    if (m_user.role != QLatin1String("student") || m_user.roomId <= 0)
        return;
    if (!m_stuPayAmount)
        return;
    const int roomId = m_user.roomId;
    const double amount = roundMoney(m_stuPayAmount->value());
    if (amount < 0.01) {
        QMessageBox::warning(this, QStringLiteral("缴费提示"), QStringLiteral("缴费金额不能小于 0.01 元。"));
        return;
    }
    const double payable = roundMoney(roomLatestEnergyTotal(roomId) * kElectricityPrice);
    const double paid = roundMoney(roomPaidTotal(roomId));
    const double due = qMax(0.0, roundMoney(payable - paid));

    const QString question = QStringLiteral("本次模拟缴费金额：%1\n"
                                            "当前待缴电费：%2\n\n"
                                            "缴费金额将优先抵扣待缴电费，多余部分作为预存电费。\n"
                                            "本次为演示支付，不会产生真实扣款。")
                                 .arg(moneyText(amount), moneyText(due));
    if (QMessageBox::question(this, QStringLiteral("确认缴费"), question,
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;

    QSqlQuery q(Database::instance().mainDb());
    q.prepare(QStringLiteral(
        "INSERT INTO Payment(user_id,room_id,amount,method,ts,note) VALUES(?,?,?,?,?,?)"));
    q.addBindValue(m_user.id);
    q.addBindValue(roomId);
    q.addBindValue(amount);
    q.addBindValue(QStringLiteral("模拟支付"));
    q.addBindValue(QDateTime::currentMSecsSinceEpoch());
    q.addBindValue(QStringLiteral("学生端缴费 · ") + m_user.username);
    if (!q.exec()) {
        QMessageBox::warning(this, QStringLiteral("缴费失败"), q.lastError().text());
        return;
    }

    Database::instance().logEvent(m_user.username, QStringLiteral("学生缴费"),
                                  roomName(roomId) + QStringLiteral(" / ") + moneyText(amount));
    refreshStudentPayment();
    refreshStudentHome();
    QMessageBox::information(this, QStringLiteral("缴费成功"),
                             QStringLiteral("模拟缴费成功：%1").arg(moneyText(amount)));
}

void MainWindow::injectSimAnomaly(const QString &type, int seconds)
{
    if (!m_simRunning) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请先启动模拟器"));
        return;
    }
    if (!m_simDevice || m_simDevice->count() == 0) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("没有可用设备"));
        return;
    }
    const int deviceId = m_simDevice->currentData().toInt();
    const QString display = m_simDevice->currentText();
    QMetaObject::invokeMethod(m_worker, "injectAnomaly", Qt::QueuedConnection,
                              Q_ARG(int, deviceId), Q_ARG(QString, type), Q_ARG(int, seconds));
    if (m_simActionLabel)
        m_simActionLabel->setText(QStringLiteral("已对 %1 注入异常，持续约 %2 秒：%3")
                                  .arg(display).arg(seconds).arg(type));
}

void MainWindow::onSimClear()
{
    if (!m_simDevice || m_simDevice->count() == 0)
        return;
    const int deviceId = m_simDevice->currentData().toInt();
    const QString display = m_simDevice->currentText();
    QMetaObject::invokeMethod(m_worker, "clearAnomaly", Qt::QueuedConnection,
                              Q_ARG(int, deviceId));
    if (m_simActionLabel)
        m_simActionLabel->setText(QStringLiteral("已恢复正常：") + display);
}

void MainWindow::onSoundToggled(bool on)
{
    m_soundOn = on;
    QSettings settings(QStringLiteral("SmartDorm"), QStringLiteral("SmartDorm"));
    settings.setValue(QStringLiteral("soundOn"), on);
}
