# AI 工具使用记录

项目：智慧宿舍用电监测与安全提醒系统（Qt 6 课程设计，题库第 8 题）

本记录只概述 AI 参与的需求讨论、代码修改和文档整理，不粘贴完整对话。AI 输出均通过本地编译、运行界面、SQLite 数据和通信日志进行核验；未验证的功能不作为已完成内容。

## 1. AI 工具使用情况

| AI 工具名称 | 版本/平台 | 使用环节与用途 | 审查/验证方式 |
| --- | --- | --- | --- |
| DeepSeek（DeepSeek Harness 编码助手，模型 deepseek-flash） | 2026 年 12 月，接入 Windows 本机工作区 | 需求拆解、Qt Widgets 界面与数据库代码、报警规则、学生端、独立模拟器与 TCP/JSON 通信、CSV 导出、Model/View 表格、测试脚本和文档初稿 | 本地 Qt 6.11.2 MinGW 编译；实际登录/点击/注入异常；查询 SQLite 核对；查看 communication.log 与模拟器 ACK；编译失败和测试失败后继续修正 |

其他工具：Qt Creator 6.11.2 / qmake / MinGW 13.1、SQLite、Git、Windows UI Automation。没有使用 ChatGPT、Copilot、Cursor 等其他代码生成工具。

说明：项目的大部分代码和文档初稿由 AI 助手在本人的题目要求与多轮修改要求下生成或修改。本人提出功能边界和修改方向，并通过实际运行结果验收；提交前本人还应逐项阅读、运行和能解释关键代码与问题定位过程。

## 2. 关键 Prompt / 任务记录（至少 3 条）

| 序号 | Prompt 或任务描述（概述） | AI 输出摘要 | 修改、验证与理解 |
| --- | --- | --- | --- |
| 1 | “用 Qt 6、C++17、Qt Widgets、Qt Charts、SQLite 实现智慧宿舍用电监测与安全提醒系统 P0，包含管理员、宿管角色，模拟 30 台设备，8 条报警规则、总览、实时监测、房间/设备/规则管理、报警中心、历史查询、操作日志。” | 生成单工程 smartdorm.pro、Database、SimulatorWorker、MainWindow、Dialogs、models 等；实现 1 秒采样、8 条规则和 SQLite 建表。 | 本地编译并运行；发现并修复警报筛选中文比较、旧库迁移、历史查询时间范围等问题；核对 Reading/Alarm 记录与界面显示一致。 |
| 2 | “继续增加学生端：只看到本宿舍数据，能用电查询、模拟缴费/预存、查看自己的报警并主动上报警情；管理员可确认，学生上报不能自动恢复。” | 组织 User.room_id、Payment 表、Alarm.source 字段，学生页面、缴费计算、主动上报 SQL 和旧库自动迁移。 | 用 student1/student2 登录验证房间隔离；模拟缴费 1 元后核对 Payment、已缴/待缴/预存；学生上报后 admin 在报警中心确认，来源显示“学生上报”。 |
| 3 | “老师题库第 8 题要求 Qt Network、Model/View、报警、趋势、确认和数据导出；请补独立模拟器与可验证通信，补 CSV 导出和主要表格 Model/View，通信链路要支持心跳、命令下发和 ACK。” | 新增 simulator/device_simulator.pro 和独立设备模拟器；把 SimulatorWorker 改为 QThread 中 QTcpSocket 客户端，新增 NDJSON 解析、命令/ACK 超时、设备 lastSeen 离线判断、通信日志；补导出和 SimpleTableModel。 | 先启动 device_simulator.exe，再启动主程序并调用 start_stream；在 communication.log 与界面看到命令、ACK；注入过功率/烟雾/离线触发并恢复；确认 CSV 可打开且 1000 条数据完整。 |
| 4 | “分析老师任务书、报告模板、评分标准和提交要求，按第 8 题说明现有项目还差什么，并按模板生成报告初稿。” | 提取任务书与模板要求，列出通信链路、数据导出、Model/View、Git 记录、AI 记录、Gantt、Release、视频等差距；协助整理报告结构和文字。 | 不只凭 AI 概述下结论，实际打开老师 zip 中题库、任务书、模板和评分标准逐条比对；报告中的测试数据只使用实际运行结果。 |
| 5 | “整理 README、通信协议说明和录制操作流程，说明先启动模拟器再启动 Qt 程序的步骤。” | 更新 README 和 docs/通信协议.md，提供消息字段、命令、ACK、错误处理和测试步骤。 | 按文档实际执行模拟器与主程序两个进程的连接、命令、ACK 测试，核对端口 45454 与实际代码一致。 |

## 3. AI 生成代码审查与问题分析

### 问题 1：QLatin1String 比较中文报警状态导致报警中心列表为空

- 涉及文件/函数：`mainwindow.cpp` 中报警状态筛选、等级颜色判断（`refreshAlarms()` 及相关比较）。
- 现象：测试时数据库已有 Alarm 记录，但报警中心某些筛选条件下为空。
- 定位：比较 `QComboBox` 的文本时使用了 `QLatin1String("全部")` 等中文常量，`QLatin1String` 按 Latin-1 处理不会得到正确的中文字符串。改为 `QStringLiteral`/`QString` 后，SQL 参数和状态比较正常。
- 验证：重新运行，8 条规则、报警中心不同状态筛选均有正确记录；SQLite 查询记录数一致。
- 后续注意：中文字符串比较统一使用 `QStringLiteral`，不要对含中文的常量使用 `QLatin1String`。

### 问题 2：旧数据库缺少学生端字段和表

- 涉及文件/函数：`database.cpp` 的初始化/迁移逻辑。
- 现象：新版本程序在 P0 旧库上启动时，`User.room_id`、`Alarm.source`、`Payment` 不存在，学生登录/来源显示失败。
- 办法：启动时先 `CREATE TABLE IF NOT EXISTS`；用 `PRAGMA table_info` 检查列是否存在，再执行 `ALTER TABLE ... ADD COLUMN`；创建 Payment 表并索引；只补充缺失的 student 种子账号，不清空旧表。
- 验证：用旧库副本启动，检查原有 Reading（10620 条）和账号仍在，新增列和 Payment 可用，student1/student2 能登录并绑定正确宿舍。

### 问题 3：历史查询默认时间范围停在页面创建时刻

- 涉及文件/函数：`mainwindow.cpp` 的 `switchPage`、`onHistoryQuery`、`onStudentUsageQuery`。
- 现象：程序运行几分钟后进入历史查询仍显示 0 条；原因是默认结束时间在窗口创建时固定，落后于后续新生成的读数。
- 修复：进入历史查询/学生用电查询页时，把默认范围重置为“当前时间前 1 小时到当前时间”，再执行查询。测试后显示最近 1000 条且随实时数据更新。
- 这是“不只看代码、用运行数据复现后修复”的典型问题。

### 问题 4：模拟器从进程内发生器改为 TCP 网关后的 ACK 日志编译错误

- 涉及文件/函数：`worker.cpp` 的 `handleAck()` 新代码。
- 现象：编译报 `QStringLiteral` 不能接收动态拼接的 `QString`，位置是 ACK 日志的 `ok ? QString() : QStringLiteral(" (" + errorText + ")")`。
- 定位：`QStringLiteral` 只能接受编译期字面量，不能对动态字符串做拼接。
- 修复：先构造 `const QString errorSuffix = ok ? QString() : QStringLiteral(" (") + errorText + QStringLiteral(")");`，再用 `arg()` 填充日志格式。
- 验证：重新 `mingw32-make` 通过；实际收到 `ack` 后 UI 与 communication.log 均显示正确 status/error。
- 认识：AI 生成的代码也必须经过编译器和运行测试，宏/字符串类型等细节不能只靠阅读确认。

## 4. 本人对关键代码的理解（答辩自查用）

以新版 `worker.cpp` 的 `handleTelemetry()` / `processReadingAlarms()` 为例：

- **输入**：`SimulatorWorker::onReadyRead()` 按换行拆分 TCP 字节流；`handleLine()` 用 `QJsonDocument` 解析 JSON；`telemetry` 的 `device_id` 通过 `m_deviceNoToId` 映射到数据库设备 id，`payload` 的电压、电流、功率、电量、温度、烟雾、漏电字段构成一条 `Reading`。
- **状态更新**：`DeviceState.lastSeenMs` 更新为接收时刻；`online` 从 false 变 true 时发出 `deviceOnlineChanged(id,true)`；能量取 payload 的累计值。设备超过 15 秒没有遥测会在 `onTick()` 被标为离线并触发离线规则。
- **事务与报警**：`handleTelemetry()` 在 `m_db.transaction()` 中插入 Reading，并调用 `processReadingAlarms()` 按规则计算 `metricValue()`/`evalCondition()`；同一设备+规则唯一 key 同时用于 `m_overSince`（条件开始时刻）和 `m_active`（当前报警 id）。满足 `durationSec` 才插入 Alarm；条件消失把活动报警置为“已恢复”，已关闭不覆盖；提交后再 emit queued 信号。
- **边界**：未知设备、字段缺失、非法 JSON 不更新数据库；离线异常时模拟器停止该设备遥测，由 `lastSeen` 超时触发；学生上报的 `rule_id=NULL`、`source='学生上报'`，不进入 `m_active`，不会被自动恢复。
- **AI 修改后我应能解释**：为什么报警判定放在工作线程、为什么每条遥测需要单独事务、为什么 ACK 要按 seq 匹配、为什么断线后要把设备标记离线、为什么会话退出登录不停止模拟器。

## 5. 提交前本人复核清单

- [ ] 能不看稿解释 `SimulatorWorker::handleTelemetry`、`onTick` 和告警状态流转。
- [ ] 能说明 `QTcpServer`/`QTcpSocket`、NDJSON 分帧、seq/ACK 超时和设备 offline 异常。
- [ ] 能解释 `SimpleTableModel` 的 `rowCount/columnCount/data/headerData` 以及 `QTableView::setModel`。
- [ ] 能解释 CSV 导出为什么使用 UTF-8 BOM、为什么限制 1000 条。
- [ ] 能独立完成教师可能要求的小修改：增加一个 telemetry 字段、调整一个报警阈值、增加一个命令或错误处理。
- [ ] 如实补全本记录中本人实际完成的复核与修改，避免把 AI 生成过程误写为本人独立完成。
