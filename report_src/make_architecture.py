# -*- coding: utf-8 -*-
from PIL import Image, ImageDraw, ImageFont
from pathlib import Path
import math

OUT = Path(__file__).resolve().parents[1] / "report" / "assets"
OUT.mkdir(parents=True, exist_ok=True)
FONT = r"C:\Windows\Fonts\msyh.ttc"
FONT_B = r"C:\Windows\Fonts\msyhbd.ttc"


def f(size, bold=False):
    return ImageFont.truetype(FONT_B if bold else FONT, size)


def rounded(d, box, fill, outline=None, radius=18, width=2):
    d.rounded_rectangle(box, radius=radius, fill=fill, outline=outline, width=width)


def text_left(d, xy, text, font, fill="#0f172a", spacing=7):
    d.multiline_text(xy, text, font=font, fill=fill, spacing=spacing)


def text_center(d, box, text, font, fill="#0f172a", spacing=6):
    x0, y0, x1, y1 = box
    bb = d.multiline_textbbox((0, 0), text, font=font, spacing=spacing, align="center")
    tw, th = bb[2] - bb[0], bb[3] - bb[1]
    d.multiline_text(((x0 + x1 - tw) / 2, (y0 + y1 - th) / 2), text, font=font, fill=fill,
                     spacing=spacing, align="center")


def arrow(d, p1, p2, fill="#0f766e", width=5, head=14):
    x1, y1 = p1
    x2, y2 = p2
    d.line((x1, y1, x2, y2), fill=fill, width=width)
    ang = math.atan2(y2 - y1, x2 - x1)
    for delta in (2.7, -2.7):
        d.line((x2, y2, x2 + head * math.cos(ang + delta), y2 + head * math.sin(ang + delta)),
               fill=fill, width=width)


W, H = 2200, 1530
im = Image.new("RGB", (W, H), "#f8fafc")
d = ImageDraw.Draw(im)
d.text((55, 26), "智慧宿舍用电监测与安全提醒系统 · 总体架构与数据流", font=f(34, True), fill="#0f172a")
d.text((57, 78), "独立模拟器进程 + Qt 工作线程（QTcpSocket / 规则引擎）+ SQLite WAL + 主线程界面", font=f(19), fill="#475569")

# ---- simulator process ----
rounded(d, (50, 122, W - 50, 360), "#ffffff", "#94a3b8", 22, 2)
rounded(d, (50, 122, W - 50, 176), "#0f766e", None, 22)
d.rectangle((50, 154, W - 50, 176), fill="#0f766e")
d.text((82, 134), "独立进程  ·  device_simulator.exe（Qt Core / Qt Network）", font=f(26, True), fill="white")
rounded(d, (80, 196, 570, 338), "#f0fdfa", "#5eead4", 14, 2)
d.text((102, 207), "devices.json  ·  数据配置", font=f(22, True), fill="#115e59")
text_left(d, (102, 245), "30 台虚拟电表 D1-101 … D3-205\n异常类型与持续时间\nQRandomGenerator 正常波动", f(18), "#334155", 5)

rounded(d, (610, 196, 1400, 338), "#f0fdfa", "#5eead4", 14, 2)
d.text((632, 207), "DeviceSimulator  ·  QTimer 1 s", font=f(22, True), fill="#115e59")
text_left(d, (632, 245), "正常功率 120–350 W；累计 energy\n异常覆盖（过压/过流/过功率/烟雾/离线等）\n心跳 5 s；到期自动恢复；状态保存 state.json", f(18), "#334155", 5)

rounded(d, (1440, 196, W - 80, 338), "#f0fdfa", "#5eead4", 14, 2)
d.text((1462, 207), "QTcpServer  ·  127.0.0.1:45454", font=f(22, True), fill="#115e59")
text_left(d, (1462, 245), "TCP + NDJSON（UTF-8，一行一个 JSON）\nRX：command；TX：hello / telemetry /\nheartbeat / ack（原样回显 seq）", f(18), "#334155", 5)

# ---- link between simulator and worker (vertical) ----
arrow(d, (720, 362), (720, 474), "#2563eb", 5, 15)
arrow(d, (990, 474), (990, 362), "#0f766e", 5, 15)
d.text((742, 373), "RX 遥测 / 心跳 / ACK", font=f(19, True), fill="#1d4ed8")
d.text((1008, 373), "TX 命令：start_stream / set_anomaly / clear_anomaly", font=f(19, True), fill="#0f766e")

# ---- Qt desktop ----
rounded(d, (50, 442, W - 50, 1088), "#ffffff", "#94a3b8", 22, 2)
rounded(d, (50, 442, W - 50, 496), "#1d4ed8", None, 22)
d.rectangle((50, 474, W - 50, 496), fill="#1d4ed8")
d.text((82, 453), "Qt 桌面端  ·  smartdorm.exe（单可执行程序）", font=f(26, True), fill="white")

# worker
rounded(d, (80, 520, 960, 1008), "#eff6ff", "#93c5fd", 16, 2)
d.text((102, 538), "SimulatorWorker  ·  QThread 工作线程", font=f(24, True), fill="#1e40af")
text_left(d, (102, 588),
          "QTcpSocket 客户端（连接网关，NDJSON 分帧）\n"
          "handleTelemetry：字段校验、lastSeen、设备在线状态\n"
          "processReadingAlarms：8 条规则、持续时间、去重\n"
          "onTick：离线判断、命令/连接超时（5 s）\n"
          "sendCommand：start/stop_stream、set_anomaly、clear_anomaly\n"
          "SQLite acq 连接：每条遥测一个事务\n"
          "→ queued signals：readingReady / alarmRaised /\n"
          "   alarmRecovered / deviceOnlineChanged / simulatorStateChanged /\n"
          "   communicationLine",
          f(19), "#334155", 8)

# mainwindow
rounded(d, (1130, 520, W - 80, 1008), "#f0f9ff", "#7dd3fc", 16, 2)
d.text((1152, 538), "MainWindow  ·  主线程（Qt Widgets）", font=f(24, True), fill="#075985")
text_left(d, (1152, 588),
          "登录与角色菜单：admin / manager / student\n"
          "页面：总览、实时监测、房间/设备/规则、报警中心、\n"
          "      历史查询、模拟器、设置、操作日志\n"
          "学生端：我的宿舍、用电查询、缴费、我的报警/上报\n"
          "Qt Charts：功率 / 电流 / 温度实时曲线（约 120 点）\n"
          "Model/View：QTableView + SimpleTableModel\n"
          "       历史查询、学生用电查询、报警中心\n"
          "命令下发：queued slot → simulatorStateChanged / 通信日志\n"
          "SQLite main 连接：查询、确认、缴费、上报、日志",
          f(19), "#334155", 8)
# horizontal arrows worker <-> main
arrow(d, (986, 650), (1110, 650), "#1d4ed8", 5, 14)
arrow(d, (1110, 820), (986, 820), "#0f766e", 5, 14)
d.text((984, 600), "signals", font=f(17, True), fill="#1d4ed8")
d.text((980, 850), "slots", font=f(17, True), fill="#0f766e")

# links to DB
arrow(d, (390, 1010), (390, 1128), "#334155", 5, 15)
arrow(d, (1700, 1010), (1700, 1128), "#334155", 5, 15)
d.text((410, 1038), "SQLite 写入（acq 连接，WAL 事务）", font=f(19, True), fill="#334155")
d.text((1720, 1038), "SQLite 查询 / 处置（main 连接）", font=f(19, True), fill="#334155")

# ---- database ----
rounded(d, (50, 1130, W - 50, H - 30), "#ffffff", "#94a3b8", 22, 2)
rounded(d, (50, 1130, W - 50, 1184), "#334155", None, 22)
d.rectangle((50, 1162, W - 50, 1184), fill="#334155")
d.text((82, 1142), "数据层  ·  SQLite WAL（smartdorm.db）· 9 张表  ·  读写连接分离  ·  旧库自动迁移", font=f(25, True), fill="white")
tables = [
    ("Building / Room", "楼栋、房间"), ("User", "角色、salt + SHA-256、room_id"),
    ("Device", "设备、device_no、enabled"), ("Reading", "ts、电压/电流/功率/能量、quality"),
    ("AlarmRule", "指标、比较器、阈值、持续秒"), ("Alarm", "level、status、source、ack_*"),
    ("Payment", "模拟缴费 / 预存、room_id"), ("EventLog", "登录、操作、报警处置、缴费"),
    ("WAL / 事务", "acq 写事务；main 读；旧库 ALTER 只增不删"),
]
for i, (name, desc) in enumerate(tables):
    row, col = divmod(i, 3)
    x = 82 + col * 690
    y = 1205 + row * 90
    rounded(d, (x, y, x + 660, y + 74), "#f1f5f9", "#cbd5e1", 12, 2)
    d.text((x + 16, y + 14), name, font=f(21, True), fill="#0f172a")
    d.text((x + 18, y + 43), desc, font=f(17), fill="#475569")

im.save(OUT / "architecture_v2.png", optimize=True)
print("saved", OUT / "architecture_v2.png")
