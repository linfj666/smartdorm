# 智慧宿舍用电监测与安全提醒系统

Qt 6 / C++17 / Qt Widgets 桌面端课程设计项目。系统用独立设备模拟器产生 30 台宿舍智能电表的实时数据，通过 **TCP + JSON** 发送给 Qt 桌面端；Qt 端接收、解析、更新设备状态并执行报警规则，数据保存到 SQLite。

项目对应 2026 秋季《Qt应用程序开发》课程设计题库第 8 题“智慧宿舍用电监测与安全提醒系统”，在管理员/宿管功能基础上增加了学生角色。

配套文档：

- [TCP/JSON 通信协议](docs/通信协议.md)
- [视频录制操作流程](docs/视频录制操作流程.md)
- [AI 工具使用记录](docs/AI使用记录.md)
- [开发计划与进度](docs/开发计划.md)
- [测试记录](docs/测试记录.md)
- [提交材料清单](docs/提交材料清单.md)
- [答辩自查与现场小修改提示](docs/答辩自查.md)
- [课程设计报告 DOCX](report/2024414300110-林福佳-智慧宿舍用电监测与安全提醒系统-课程设计报告.docx)
- [课程设计报告 PDF](report/2024414300110-林福佳-智慧宿舍用电监测与安全提醒系统-课程设计报告.pdf)

## 运行环境

- Windows 11 64-bit
- Qt 6.11.2 MinGW 64-bit（已验证；Qt Creator 同套件）
- Qt 模块：Widgets、Sql、Charts、Network、Core、Gui
- 编译器：MinGW 13.1（Qt 自带）
- 数据库：SQLite（Qt 自带 `qsqlite`，WAL 模式）
- 不使用 Qt SerialPort，不需要真实电表或 ESP32

## 运行步骤（重要：先启动模拟器）

模拟器是独立进程，主程序不会自动启动它。

### Qt Creator

1. 用 Qt Creator 打开 `simulator/device_simulator.pro`，选择 `Desktop Qt 6.11.2 MinGW 64-bit`，构建并运行；保持模拟器窗口运行。
2. 用 Qt Creator 打开根目录 `smartdorm.pro`，选择同一套件，构建并运行主程序。
3. 主程序登录 `admin / 123456`，点击右上角“▶ 启动模拟”。

### 命令行

```powershell
$env:Path = 'D:\soft\Qt\6.11.2\mingw_64\bin;D:\soft\Qt\Tools\mingw1310_64\bin;' + $env:Path
cd D:\大学课程\大三上\Qt\smartdorm

# 独立模拟器
mkdir build_simulator -ErrorAction SilentlyContinue
cd build_simulator
qmake ..\simulator\device_simulator.pro CONFIG+=release
mingw32-make -j8
.\release\device_simulator.exe
# ↑ 保持这个进程运行；新开一个终端运行主程序

# 主程序（在另一个终端）
cd D:\大学课程\大三上\Qt\smartdorm
mkdir build_release -ErrorAction SilentlyContinue
cd build_release
qmake ..\smartdorm.pro CONFIG+=release
mingw32-make -j8
.\release\smartdorm.exe
```

模拟器默认监听 `127.0.0.1:45454`，打印连接、`start_stream`/`stop_stream`、异常注入命令和 ACK 的日志。主程序退出只断开 TCP 连接，模拟器进程仍需手动关闭。

### 一键 Release 构建与部署

关闭正在运行的 `smartdorm.exe` 和 `device_simulator.exe` 后，在项目根目录执行：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build_release.ps1 -Clean
```

脚本使用 `qmake` + `mingw32-make` 构建两个 Release 程序，复制 `README.md` 和 `docs/`，再调用 `windeployqt` 收集 Qt 运行依赖，输出目录为 `dist\SmartDorm_Release\`。如果 Qt 不在默认路径，可传 `-QtRoot`、`-MingwBin` 参数。

首次运行主程序会在可执行文件同目录创建 `smartdorm.db`，自动生成：

- 3 栋楼、每栋 2 层 × 5 间房，共 30 间房；
- 每间房 1 台智能电表，共 30 台，设备编号为 `D1-101` … `D3-205`；
- 8 条全局报警规则；
- 4 个演示账号。

`simulator/devices.json` 中的 30 个虚拟设备编号与初始数据库一致；模拟器不直接访问数据库。模拟器在同目录 `simulator_state.json` 中保存累计电量，重启后继续累计；Qt 端完整原始报文记录在同目录 `communication.log`。

## 演示账号

| 账号 | 密码 | 角色 | 可见页面 |
| --- | --- | --- | --- |
| `admin` | `123456` | 管理员 | 总览、实时监测、房间管理、设备管理、报警规则、报警中心、历史查询、模拟器、设置、操作日志 |
| `manager` | `123456` | 宿管 | 总览、实时监测、报警中心、历史查询、设置 |
| `student1` | `123456` | 学生（张同学，1号楼 101） | 我的宿舍、用电查询、电费缴纳、我的报警、设置 |
| `student2` | `123456` | 学生（李同学，1号楼 102） | 我的宿舍、用电查询、电费缴纳、我的报警、设置 |

密码以随机盐 + SHA-256 保存，不存明文。

## 核心功能

### 1. 设备模拟器与 TCP/JSON 通信

- `device_simulator.exe` 是独立 Qt Core/Network 进程，内置 30 个虚拟电表，默认每 1000 ms 对每台设备发送一条 `telemetry`，每 5000 ms 发送一条网关 `heartbeat`。
- 主程序 `SimulatorWorker` 运行在 `QThread` 中，通过 `QTcpSocket` 连接 `127.0.0.1:45454`，按换行分隔逐条解析 JSON。
- 点击“▶ 启动模拟”后发送 `start_stream` 命令；模拟器回 `ack` 后才开始接收数据。点击“■ 停止模拟”发送 `stop_stream`。
- 模拟器页的异常按钮通过 `set_anomaly` / `clear_anomaly` 命令影响指定设备；模拟器返回带相同 `seq` 的 ACK，界面在通信日志中显示 `TX` / `RX`。
- 模拟器页下方通信日志显示命令、ACK、心跳和遥测样例；完整报文追加到 `communication.log`。
- 支持过压、欠压、过流、过功率、超温、烟雾、漏电、离线 8 种异常覆盖；异常持续 10 秒，离线持续 20 秒（“恢复正常”可提前清除）。
- 离线异常期间模拟器不发送该设备遥测；Qt 端 `lastSeen` 超过规则阈值（默认 15 秒）产生“设备离线”报警，数据恢复后自动恢复。
- 主程序处理非法 JSON、未知设备、字段缺失、未知命令错误 ACK、命令应答超时、连接失败/断开；命令和连接超时均为 5 秒。断线后不自动重连，用户可再次点击“启动模拟”。
- 协议细节、消息样例和字段含义见 [docs/通信协议.md](docs/通信协议.md)。

### 2. 登录、角色与导航

- 管理员、宿管、学生三类角色，菜单按角色生成，`QStackedWidget` 管理页面。
- 学生账号绑定 `User.room_id`，只能看到本房间数据和报警；不能进入管理、模拟器或操作日志页。
- 登录、退出、房间/设备维护、规则修改、模拟器启停、异常注入、报警确认/关闭、缴费、学生上报等写入 `EventLog`。

### 3. 总览与实时监测

- 总览：当前总功率、今日用电量、在线设备数、未确认报警数、最近报警。
- 实时监测：左侧宿舍结构树（全部/楼栋/楼层/房间）、实时表格、Qt Charts 曲线；可切换功率/电流/温度，保留最近约 120 个采样点。
- 只统计在线设备的最新读数；界面刷新频率可在设置中改 1–5 秒。

### 4. 房间、设备与规则维护

- 房间可增删改；删除有设备的房间会被拒绝。
- 设备可增删改；设备显示在线/离线状态和最后在线时间。
- 8 条全局规则：过压 250 V/5 s、欠压 190 V/5 s、过流 16 A/3 s、过功率 3000 W/5 s、超温 60 ℃/3 s、烟雾=1、漏电=1、离线 15 s。
- 规则阈值、持续时间、启用状态可修改；“保存修改”后通知工作线程重新加载规则。

### 5. 报警中心与处理闭环

- 状态筛选：全部 / 未确认 / 已确认 / 已恢复 / 已关闭。
- 报警产生时主窗口顶部显示红色横幅并触发系统提示音；已确认/已恢复/已关闭状态按规则流转。
- 管理员和宿管可确认“未确认”报警，也可关闭未关闭报警；已关闭报警不会被自动恢复逻辑重新打开。
- 同一设备 + 同一规则只保留一个活动报警，报警去重；条件消失自动转为“已恢复”。
- 报警字段：ID、开始时间、房间、设备、报警内容、等级、来源、状态、确认人。

### 6. 历史查询与 CSV 导出

- 按房间、开始/结束时间查询最近最多 1000 条读数，按时间倒序显示。
- 列：时间、房间、设备、电压、电流、功率、电量、温度、烟雾、漏电。
- 点击“导出 CSV”将当前时间范围/房间条件下的最近最多 1000 条读数写入 UTF-8（带 BOM）CSV 文件；默认文件名 `smartdorm_history_yyyyMMdd_HHmmss.csv`。

### 7. 学生端

- **我的宿舍**：最近功率、今日用电、当前温度、在线设备、待缴电费五个卡片；本房间设备状态和最近报警。
- **用电查询**：按时间查询本房间历史读数，显示区间用电量和按 0.60 元/kWh 折算的电费。
- **电费缴纳**：累计用电 × 0.60 元/kWh 得到应缴电费；可输入 0.01–10000 元模拟缴费或预存，金额优先抵扣待缴电费，多余部分作为预存余额；写入 `Payment` 表和操作日志。仅为演示支付，不接入真实支付。
- **我的报警**：只显示本房间报警，支持状态筛选和来源显示；可主动上报警情（设备异常、线路/插座异常、冒烟/焦糊味、漏电/触电风险、其他安全隐患），写入 `Alarm`：`source='学生上报'`、`rule_id=NULL`、初始状态“未确认”，不参与自动恢复，只能人工确认/关闭。

### 8. Model/View 与数据持久化

- 历史查询、学生用电查询、报警中心三个主要数据表使用 `QTableView` + `SimpleTableModel`（`QAbstractTableModel` 子类），支持表头、只读数据、左对齐列和选择行；规则编辑等可编辑表仍使用 `QTableWidget`。
- SQLite 数据库 9 张表：`User`、`Building`、`Room`、`Device`、`Reading`、`AlarmRule`、`Alarm`、`Payment`、`EventLog`。
- 主线程连接名 `main`，工作线程连接名 `acq`，启用 WAL；每条遥测的读数和相关报警在同一事务提交。
- `alarm.source` 区分“系统报警”和“学生上报”；`User.room_id` 绑定学生宿舍；`Payment` 保存模拟缴费。
- 旧 P0 数据库启动时自动增加 `User.room_id`、`Alarm.source`、`Payment` 表，并补充学生账号，不清空既有读数/报警/日志。

## 架构与线程

```
 device_simulator.exe（独立进程）
   QRandomGenerator → 30 virtual devices
   QTcpServer :45454
        │ TX hello / telemetry / heartbeat / ACK      ▲ RX command
        ▼                                              │
 SimulatorWorker（QThread，QTcpSocket 客户端 + 报警规则引擎）
   NDJSON 解析 → 设备状态/lastSeen → 规则判断 → SQLite(acq, WAL)
        │ queued signals: readingReady / alarmRaised / alarmRecovered
        │                  simulatorStateChanged / deviceOnlineChanged / communicationLine
        ▼
 MainWindow（主线程，Widgets 页面、Qt Charts、SimpleTableModel + QTableView）
        │ 查询/确认/缴费/上报 → SQLite(main, WAL)
        ▼
   UI 刷新；命令通过 QTcpSocket 发给模拟器，等待 ACK
```

主要文件：

| 文件 | 说明 |
| --- | --- |
| `main.cpp` | 应用入口、数据库初始化、元类型注册 |
| `models.h` | 用户、楼栋、房间、设备、读数、报警事件结构 |
| `database.h/.cpp` | 建表、种子数据、登录校验、事件日志、旧库迁移 |
| `worker.h/.cpp` | TCP 网关客户端、NDJSON 解析、异常处理、报警规则引擎 |
| `mainwindow.h/.cpp` | 登录、主窗口、管理/宿管/学生页面、图表、CSV 导出 |
| `dialogs.h/.cpp` | 房间/设备编辑对话框 |
| `tablemodel.h/.cpp` | `SimpleTableModel` 只读表格模型 |
| `simulator/device_simulator.pro` | 独立模拟器工程 |
| `simulator/devicesimulator.h/.cpp` | 模拟器 TCP 服务、30 台虚拟设备、命令与 ACK |
| `simulator/devices.json` | 30 台虚拟设备的数据生成配置 |
| `docs/通信协议.md` | 消息格式、命令、异常处理与运行说明 |

## 本次未包含（后续工作）

- 真实电表/ESP32/传感器硬件接入；当前为软件模拟设备。
- 自动重连、重试退避和断点续传；当前需手动重新点击“启动模拟”。
- 日报/月报、楼栋排行、分时统计、按房间/时段设置不同规则。
- 按天聚合、历史保留策略、大量数据压测。
- 用户管理界面、密码修改/找回。
- 短信/微信/App 推送、远程断电、恶性负载识别、移动端/Web/云端。
- 真实在线支付/校园卡对接；当前学生缴费为模拟支付。
- 独立学生客户端；当前学生端是同一桌面程序内的“学生”角色。

## 说明

- 模拟器仅用于课程设计演示，监听本机回环地址，不面向公网，也不具备远程认证和加密。
- 完整日志和原始报文可能包含演示账号的设备数据；提交的演示数据均为本机模拟生成。
