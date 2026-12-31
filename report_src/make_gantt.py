import datetime as dt
import os
from pathlib import Path

from openpyxl import Workbook
from openpyxl.styles import Alignment, Border, Font, PatternFill, Side
from openpyxl.utils import get_column_letter
from PIL import Image, ImageDraw, ImageFont

PROJECT = Path(__file__).resolve().parents[1]
OUT_DIR = PROJECT / "docs"
ASSETS = PROJECT / "report" / "assets"
OUT_DIR.mkdir(exist_ok=True)
ASSETS.mkdir(parents=True, exist_ok=True)

TASKS = [
    ("需求与方案", "1.1", "基础需求、角色与功能边界", dt.date(2026, 12, 19), dt.date(2026, 12, 20), "已完成", "需求清单 / 权限表"),
    ("需求与方案", "1.2", "系统架构、数据模型与线程方案", dt.date(2026, 12, 20), dt.date(2026, 12, 21), "已完成", "架构图 / 数据库设计"),
    ("界面与核心", "2.1", "Qt 界面、登录与三角色导航", dt.date(2026, 12, 21), dt.date(2026, 12, 24), "已完成", "主界面 / 页面导航"),
    ("界面与核心", "2.2", "模拟数据、报警规则、历史、学生端", dt.date(2026, 12, 22), dt.date(2026, 12, 26), "已完成", "P0 + 学生端功能"),
    ("初版测试", "3.1", "初版功能/旧库迁移测试与 Git 初版提交", dt.date(2026, 12, 26), dt.date(2026, 12, 27), "已完成", "commit bed2c3e"),
    ("题目核对", "4.1", "核对老师题库、任务书、评分标准与模板", dt.date(2026, 12, 31), dt.date(2026, 12, 31), "已完成", "差距清单与补强方案"),
    ("通信补强", "4.2", "独立模拟器 + TCP/JSON + ACK/心跳", dt.date(2026, 12, 31), dt.date(2026, 12, 31), "已完成", "simulator/ 与协议文档"),
    ("通信补强", "4.3", "CSV 导出 + 主要表格 Model/View", dt.date(2026, 12, 31), dt.date(2026, 12, 31), "已完成", "SimpleTableModel / CSV"),
    ("测试验证", "4.4", "通信、异常与原有功能回归测试", dt.date(2026, 12, 31), dt.date(2026, 12, 31), "已完成", "测试记录 / 截图"),
    ("交付材料", "4.5", "Release 构建部署、README、AI 记录、报告", dt.date(2026, 12, 31), dt.date(2026, 12, 31), "已完成", "可执行包 / 报告"),
    ("交付材料", "4.6", "3–5 分钟演示视频与提交包", dt.date(2026, 12, 31), dt.date(2026, 12, 31), "待完成", "MP4 / ZIP（视频需本人录制）"),
]
DAYS = [dt.date(2026, 12, 19) + dt.timedelta(days=i) for i in range(13)]

TEAL = "0F766E"
DARK = "0F172A"
SLATE = "475569"
LIGHT = "F1F5F9"
STATUS_FILL = {
    "已完成": "0F766E",
    "进行中": "D97706",
    "待完成": "94A3B8",
}
STATUS_FONT = {
    "已完成": "0F766E",
    "进行中": "B45309",
    "待完成": "64748B",
}

wb = Workbook()
ws = wb.active
ws.title = "开发计划"
ws.sheet_view.showGridLines = False
last_col = 9 + len(DAYS)  # I is 9, timeline begins J
ws.merge_cells(start_row=1, start_column=1, end_row=1, end_column=last_col)
ws["A1"] = "智慧宿舍用电监测与安全提醒系统 — 开发计划甘特图（2026 秋季）"
ws["A1"].font = Font(name="Microsoft YaHei", size=20, bold=True, color="FFFFFF")
ws["A1"].fill = PatternFill("solid", fgColor=DARK)
ws["A1"].alignment = Alignment(horizontal="left", vertical="center")
ws.row_dimensions[1].height = 40

ws.merge_cells(start_row=2, start_column=1, end_row=2, end_column=last_col)
ws["A2"] = ("课程设计题库第 8 题｜林福佳 2024414300110｜24软卓一班｜"
            "原计划 12-27 完成初版；12-31 对照老师材料追加通信/导出/Model-View 补强，实际较原计划多约 2 天。")
ws["A2"].font = Font(name="Microsoft YaHei", size=10, color="475569")
ws["A2"].fill = PatternFill("solid", fgColor="E8F3F1")
ws["A2"].alignment = Alignment(horizontal="left", vertical="center", wrap_text=True)
ws.row_dimensions[2].height = 34

headers = ["阶段", "编号", "任务", "开始日期", "结束日期", "工作日", "负责人", "状态", "阶段成果"]
for c, h in enumerate(headers, 1):
    cell = ws.cell(row=3, column=c, value=h)
    cell.font = Font(name="Microsoft YaHei", size=10, bold=True, color="FFFFFF")
    cell.fill = PatternFill("solid", fgColor=TEAL)
    cell.alignment = Alignment(horizontal="center", vertical="center", wrap_text=True)
    cell.border = Border(bottom=Side(style="thin", color="FFFFFF"))
ws.row_dimensions[3].height = 30

for j, day in enumerate(DAYS):
    cell = ws.cell(row=3, column=10 + j, value=day.strftime("%m-%d"))
    cell.font = Font(name="Microsoft YaHei", size=9, bold=True, color="FFFFFF")
    cell.fill = PatternFill("solid", fgColor=TEAL)
    cell.alignment = Alignment(horizontal="center", vertical="center")
    ws.column_dimensions[get_column_letter(10 + j)].width = 7.5

thin_gray = Side(style="thin", color="CBD5E1")
for i, task in enumerate(TASKS):
    r = 4 + i
    phase, no, name, start, end, status, output = task
    vals = [phase, no, name, start, end, (end - start).days + 1, "林福佳", status, output]
    for c, v in enumerate(vals, 1):
        cell = ws.cell(row=r, column=c, value=v)
        cell.font = Font(name="Microsoft YaHei", size=9.5, color=DARK,
                         bold=(c == 8 and status == "已完成"))
        cell.alignment = Alignment(horizontal="left" if c in (3, 9) else "center",
                                   vertical="center", wrap_text=True)
        cell.fill = PatternFill("solid", fgColor="F8FAFC" if i % 2 == 0 else "FFFFFF")
        if c in (4, 5):
            cell.number_format = "yyyy-mm-dd"
        if c == 8:
            cell.font = Font(name="Microsoft YaHei", size=9.5, bold=True,
                             color=STATUS_FONT.get(status, DARK))
        cell.border = Border(bottom=thin_gray)
    ws.row_dimensions[r].height = 30
    for j, day in enumerate(DAYS):
        cell = ws.cell(row=r, column=10 + j)
        cell.border = Border(left=Side(style="thin", color="EEF2F7"), right=Side(style="thin", color="EEF2F7"))
        if start <= day <= end:
            cell.fill = PatternFill("solid", fgColor=STATUS_FILL[status])
        else:
            cell.fill = PatternFill("solid", fgColor="FFFFFF")

widths = {"A": 13, "B": 8, "C": 38, "D": 12, "E": 12, "F": 9, "G": 10, "H": 10, "I": 26}
for col, width in widths.items():
    ws.column_dimensions[col].width = width
ws.freeze_panes = "D4"
ws.auto_filter.ref = f"A3:I{3 + len(TASKS)}"

note_row = 4 + len(TASKS) + 1
ws.merge_cells(start_row=note_row, start_column=1, end_row=note_row, end_column=last_col)
ws.cell(row=note_row, column=1, value=(
    "说明：计划为提交前根据实际交付调整后的视图；初版功能于 12-27 完成并提交。12-31 才收到老师材料并发现差距，"
    "因此将原定的报告整理时间用于补充独立模拟器、TCP/JSON 通信、CSV 导出与 Model/View。"
    "Git 提交记录按实际开发补记，不构造虚假历史。"))
ws.cell(row=note_row, column=1).font = Font(name="Microsoft YaHei", size=9, color="64748B")
ws.cell(row=note_row, column=1).alignment = Alignment(wrap_text=True, vertical="center")
ws.row_dimensions[note_row].height = 42
ws.page_setup.orientation = "landscape"
ws.page_setup.fitToWidth = 1
ws.sheet_properties.pageSetUpPr.fitToPage = True
wb.save(OUT_DIR / "开发计划甘特图.xlsx")

# ------------------ PNG version for the report ------------------
W, H = 2400, 930
img = Image.new("RGB", (W, H), "white")
draw = ImageDraw.Draw(img)
FONT = r"C:\Windows\Fonts\msyh.ttc"
FONT_B = r"C:\Windows\Fonts\msyhbd.ttc"
if not os.path.exists(FONT_B):
    FONT_B = FONT


def f(size, bold=False):
    return ImageFont.truetype(FONT_B if bold else FONT, size)


M = 55
draw.rectangle([M, 40, W - M, 100], fill="#0F172A")
draw.text((M + 24, 52), "智慧宿舍用电监测与安全提醒系统 — 开发计划甘特图（2026 秋季）", font=f(27, True), fill="white")
draw.text((M, 112), "题库第8题｜林福佳 2024414300110｜原计划 12-27 初版；12-31 核对老师材料后追加通信/导出/Model-View 补强。", font=f(17), fill="#475569")

# table geometry
x0 = M
y0 = 155
row_h = 53
head_h = 42
col_x = [x0, x0 + 126, x0 + 225, x0 + 640, x0 + 779, x0 + 906,
         x0 + 976, x0 + 1084, x0 + 1196, x0 + 1436, W - M]
timeline_start = col_x[9]
day_w = (W - M - timeline_start) / len(DAYS)
# header
headers2 = ["阶段", "编号", "任务", "开始日期", "结束日期", "工作日", "负责人", "状态", "阶段成果"]
draw.rectangle([x0, y0, W - M, y0 + head_h], fill="#0F766E")
for i, h in enumerate(headers2):
    draw.text((col_x[i] + 10, y0 + 9), h, font=f(15, True), fill="white")
for j, day in enumerate(DAYS):
    cxx = timeline_start + j * day_w
    draw.text((cxx + day_w / 2, y0 + 11), day.strftime("%m-%d"), font=f(12, True), fill="white", anchor="mm")
# rows
for i, task in enumerate(TASKS):
    phase, no, name, start, end, status, output = task
    y = y0 + head_h + i * row_h
    bg = "#F8FAFC" if i % 2 == 0 else "#FFFFFF"
    draw.rectangle([x0, y, W - M, y + row_h], fill=bg)
    draw.line([x0, y + row_h, W - M, y + row_h], fill="#E2E8F0", width=1)
    for ci, val in enumerate([phase, no, name, start.strftime("%m-%d"), end.strftime("%m-%d"),
                              str((end - start).days + 1), "林福佳", status, output]):
        draw.text((col_x[ci] + 10, y + 15), val, font=f(15, True if ci == 7 else False),
                  fill="#" + STATUS_FONT.get(status, "0F172A") if ci == 7 else "#0F172A")
    for j, day in enumerate(DAYS):
        cxx = timeline_start + j * day_w
        draw.line([cxx, y, cxx, y + row_h], fill="#EEF2F7", width=1)
        if start <= day <= end:
            draw.rectangle([cxx + 3, y + 14, cxx + day_w - 3, y + row_h - 14],
                           fill="#" + STATUS_FILL[status])
# vertical separators
for xx in col_x[1:9]:
    draw.line([xx, y0, xx, y0 + head_h + len(TASKS) * row_h], fill="#E2E8F0", width=1)
# legend
ly = y0 + head_h + len(TASKS) * row_h + 25
for k, (lab, color) in enumerate([("已完成", "#0F766E"), ("进行中", "#D97706"), ("待完成", "#94A3B8")]):
    lx = M + k * 130
    draw.rounded_rectangle([lx, ly + 4, lx + 38, ly + 24], radius=4, fill=color)
    draw.text((lx + 48, ly), lab, font=f(15), fill="#475569")
draw.text((M, ly + 42), "说明：12-31 核对老师任务书与题库后发现通信链路、CSV 导出、Model/View 等差距，申请追加补强；Git 记录按真实改动分次提交。", font=f(14), fill="#64748B")
img.save(ASSETS / "gantt.png")
print("saved", OUT_DIR / "开发计划甘特图.xlsx", ASSETS / "gantt.png")
