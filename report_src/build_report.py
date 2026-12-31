# -*- coding: utf-8 -*-
"""Build the teacher-template course-design report (2026 autumn Qt)."""
from __future__ import annotations

import json
import subprocess
import sys
from pathlib import Path

from docx import Document
from docx.enum.section import WD_SECTION
from docx.enum.table import WD_ALIGN_VERTICAL, WD_TABLE_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Pt, RGBColor

PROJECT = Path(__file__).resolve().parents[1]
REPORT = PROJECT / "report"
ASSETS = REPORT / "assets"
WORK = Path(__file__).resolve().parent / "_build"
WORK.mkdir(parents=True, exist_ok=True)
REPORT_NAME = "2024414300110-林福佳-智慧宿舍用电监测与安全提醒系统-课程设计报告"
TITLE = "智慧宿舍用电监测与安全提醒系统"
STUDENT = "林福佳"
STUDENT_ID = "2024414300110"
CLASS_NAME = "24软卓一班"
TEACHER = "刘文果"
DATE_TEXT = "2026 年 12 月 31 日"

TEAL = "0F766E"
DARK = "0F172A"
SLATE = "475569"
PALE = "F1F5F9"

TOC_ENTRIES = [
    "一、设计任务说明",
    "1.1 项目背景、目标与选题说明",
    "1.2 核心功能与需求分析",
    "1.3 硬件条件、数据来源与开发环境",
    "1.4 开发计划",
    "二、系统架构设计",
    "2.1 系统总体架构与数据流",
    "2.2 模块划分与职责",
    "2.3 数据模型与持久化设计",
    "2.4 设备通信与消息协议设计",
    "2.5 多线程与异步任务设计",
    "2.6 摄像头/多媒体功能设计",
    "2.7 Qt界面设计与Model/View组织（重点）",
    "三、系统实现与测试",
    "3.1 系统界面与核心功能实现",
    "3.2 功能测试与异常测试",
    "3.3 设备接入或模拟运行验证",
    "3.4 Git版本管理记录",
    "四、AI Coding工具使用记录",
    "4.1 AI工具使用情况",
    "4.2 关键Prompt与使用过程记录",
    "4.3 AI生成代码审查与问题分析",
    "4.4 本人对关键代码的理解",
    "五、课程设计总结",
    "参考资料",
    "附录A 运行说明与演示账号",
    "附录B 提交材料与证据路径",
]
built_toc = []


def git_count():
    try:
        out = subprocess.check_output(["git", "-C", str(PROJECT), "rev-list", "--count", "HEAD"], text=True)
        return out.strip()
    except Exception:
        return "—"


def set_run_font(run, ascii_font="宋体", east="宋体", size=9.5, bold=False, color=None, italic=False):
    run.font.name = ascii_font
    rpr = run._element.get_or_add_rPr()
    rfonts = rpr.rFonts
    if rfonts is None:
        rfonts = OxmlElement("w:rFonts")
        rpr.append(rfonts)
    rfonts.set(qn("w:ascii"), ascii_font)
    rfonts.set(qn("w:hAnsi"), ascii_font)
    rfonts.set(qn("w:eastAsia"), east)
    run.font.size = Pt(size)
    run.bold = bold
    run.italic = italic
    if color:
        run.font.color.rgb = RGBColor.from_string(color)


def set_style_font(style, ascii_font="宋体", east="宋体", size=9.5, bold=False, color=None):
    style.font.name = ascii_font
    rpr = style.element.get_or_add_rPr()
    rfonts = rpr.rFonts
    if rfonts is None:
        rfonts = OxmlElement("w:rFonts")
        rpr.append(rfonts)
    rfonts.set(qn("w:ascii"), ascii_font)
    rfonts.set(qn("w:hAnsi"), ascii_font)
    rfonts.set(qn("w:eastAsia"), east)
    style.font.size = Pt(size)
    style.font.bold = bold
    if color:
        style.font.color.rgb = RGBColor.from_string(color)


def shade_cell(cell, color):
    tcpr = cell._tc.get_or_add_tcPr()
    shd = tcpr.find(qn("w:shd"))
    if shd is None:
        shd = OxmlElement("w:shd")
        tcpr.append(shd)
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:fill"), color)


def cell_margins(cell, top=55, bottom=55, start=85, end=85):
    tcpr = cell._tc.get_or_add_tcPr()
    mar = tcpr.first_child_found_in("w:tcMar")
    if mar is None:
        mar = OxmlElement("w:tcMar")
        tcpr.append(mar)
    for tag, val in (("top", top), ("start", start), ("bottom", bottom), ("end", end)):
        n = mar.find(qn(f"w:{tag}"))
        if n is None:
            n = OxmlElement(f"w:{tag}")
            mar.append(n)
        n.set(qn("w:w"), str(val))
        n.set(qn("w:type"), "dxa")


def table_borders(table, color="CBD5E1", size="4"):
    tblpr = table._tbl.tblPr
    borders = tblpr.first_child_found_in("w:tblBorders")
    if borders is None:
        borders = OxmlElement("w:tblBorders")
        tblpr.append(borders)
    for edge in ("top", "left", "bottom", "right", "insideH", "insideV"):
        el = borders.find(qn(f"w:{edge}"))
        if el is None:
            el = OxmlElement(f"w:{edge}")
            borders.append(el)
        el.set(qn("w:val"), "single")
        el.set(qn("w:sz"), size)
        el.set(qn("w:space"), "0")
        el.set(qn("w:color"), color)


def para_bottom_border(p, color="CBD5E1", sz="4"):
    ppr = p._p.get_or_add_pPr()
    pbdr = OxmlElement("w:pBdr")
    b = OxmlElement("w:bottom")
    b.set(qn("w:val"), "single")
    b.set(qn("w:sz"), sz)
    b.set(qn("w:space"), "3")
    b.set(qn("w:color"), color)
    pbdr.append(b)
    ppr.append(pbdr)


def add_field(p, instr):
    r = p.add_run()
    f1 = OxmlElement("w:fldChar")
    f1.set(qn("w:fldCharType"), "begin")
    it = OxmlElement("w:instrText")
    it.set(qn("xml:space"), "preserve")
    it.text = f" {instr} "
    f2 = OxmlElement("w:fldChar")
    f2.set(qn("w:fldCharType"), "separate")
    t = OxmlElement("w:t")
    t.text = "1"
    f3 = OxmlElement("w:fldChar")
    f3.set(qn("w:fldCharType"), "end")
    for x in (f1, it, f2, t, f3):
        r._r.append(x)
    return r


def set_start_page(section, value=1):
    sect = section._sectPr
    pg = sect.find(qn("w:pgNumType"))
    if pg is None:
        pg = OxmlElement("w:pgNumType")
        sect.append(pg)
    pg.set(qn("w:start"), str(value))


def p(doc, text, indent=True, size=9.6, bold=False, color=DARK, before=0, after=3,
      line=1.18, alignment=WD_ALIGN_PARAGRAPH.JUSTIFY):
    x = doc.add_paragraph()
    x.alignment = alignment
    x.paragraph_format.space_before = Pt(before)
    x.paragraph_format.space_after = Pt(after)
    x.paragraph_format.line_spacing = line
    if indent:
        x.paragraph_format.first_line_indent = Pt(size * 2)
    r = x.add_run(text)
    set_run_font(r, "Times New Roman", "宋体", size, bold, color)
    return x


def bullet(doc, text, size=9.4):
    x = doc.add_paragraph()
    x.paragraph_format.left_indent = Cm(0.55)
    x.paragraph_format.first_line_indent = Cm(-0.28)
    x.paragraph_format.space_after = Pt(1.5)
    x.paragraph_format.line_spacing = 1.15
    x.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY
    r = x.add_run("• " + text)
    set_run_font(r, "Times New Roman", "宋体", size, False, DARK)
    return x


def h1(doc, title, first=False, page_break=True):
    built_toc.append(title)
    if not first and page_break:
        doc.add_page_break()
    x = doc.add_paragraph(style="Heading 1")
    x.add_run(title)
    return x


def h2(doc, title):
    built_toc.append(title)
    x = doc.add_paragraph(style="Heading 2")
    x.add_run(title)
    return x


def h3(doc, title):
    x = doc.add_paragraph(style="Heading 3")
    x.add_run(title)
    return x


def table_caption(doc, text):
    x = doc.add_paragraph()
    x.alignment = WD_ALIGN_PARAGRAPH.CENTER
    x.paragraph_format.space_before = Pt(4)
    x.paragraph_format.space_after = Pt(2)
    x.paragraph_format.keep_with_next = True
    r = x.add_run(text)
    set_run_font(r, "微软雅黑", "微软雅黑", 8.6, True, SLATE)


def add_table(doc, headers, rows, widths, font_size=8.4, bold_first=False, aligns=None):
    t = doc.add_table(rows=1, cols=len(headers))
    t.alignment = WD_TABLE_ALIGNMENT.CENTER
    t.autofit = False
    t.allow_autofit = False
    table_borders(t)
    hdr = t.rows[0]
    trpr = hdr._tr.get_or_add_trPr()
    th = OxmlElement("w:tblHeader")
    th.set(qn("w:val"), "true")
    trpr.append(th)
    for i, text in enumerate(headers):
        c = hdr.cells[i]
        c.width = Cm(widths[i])
        shade_cell(c, TEAL)
        cell_margins(c)
        c.vertical_alignment = WD_ALIGN_VERTICAL.CENTER
        pp = c.paragraphs[0]
        pp.alignment = WD_ALIGN_PARAGRAPH.CENTER
        pp.paragraph_format.space_after = Pt(0)
        r = pp.add_run(str(text))
        set_run_font(r, "微软雅黑", "微软雅黑", font_size, True, "FFFFFF")
    for ridx, row in enumerate(rows):
        tr = t.add_row()
        tp = tr._tr.get_or_add_trPr()
        cs = OxmlElement("w:cantSplit")
        cs.set(qn("w:val"), "true")
        tp.append(cs)
        for i, val in enumerate(row):
            c = tr.cells[i]
            c.width = Cm(widths[i])
            cell_margins(c)
            c.vertical_alignment = WD_ALIGN_VERTICAL.CENTER
            if ridx % 2 == 1:
                shade_cell(c, "F8FAFC")
            pp = c.paragraphs[0]
            pp.paragraph_format.space_before = Pt(0)
            pp.paragraph_format.space_after = Pt(0)
            pp.paragraph_format.line_spacing = 1.05
            if aligns and i < len(aligns):
                pp.alignment = {"left": WD_ALIGN_PARAGRAPH.LEFT, "center": WD_ALIGN_PARAGRAPH.CENTER,
                                "right": WD_ALIGN_PARAGRAPH.RIGHT}.get(aligns[i], WD_ALIGN_PARAGRAPH.LEFT)
            else:
                pp.alignment = WD_ALIGN_PARAGRAPH.LEFT
            r = pp.add_run(str(val))
            set_run_font(r, "Times New Roman", "宋体", font_size,
                         bool(bold_first and i == 0), DARK)
    return t


def add_figure(doc, filename, caption, width_cm=15.2):
    x = doc.add_paragraph()
    x.alignment = WD_ALIGN_PARAGRAPH.CENTER
    x.paragraph_format.space_before = Pt(3)
    x.paragraph_format.space_after = Pt(1.5)
    x.paragraph_format.keep_with_next = True
    r = x.add_run()
    r.add_picture(str(ASSETS / filename), width=Cm(width_cm))
    cap = doc.add_paragraph()
    cap.alignment = WD_ALIGN_PARAGRAPH.CENTER
    cap.paragraph_format.space_before = Pt(0)
    cap.paragraph_format.space_after = Pt(5)
    rr = cap.add_run(caption)
    set_run_font(rr, "宋体", "宋体", 8.4, False, SLATE)


def add_code(doc, caption, lines, size=7.2):
    if caption:
        c = doc.add_paragraph()
        c.paragraph_format.space_before = Pt(3)
        c.paragraph_format.space_after = Pt(1.5)
        c.paragraph_format.keep_with_next = True
        r = c.add_run(caption)
        set_run_font(r, "微软雅黑", "微软雅黑", 7.8, True, SLATE)
    t = doc.add_table(rows=1, cols=1)
    t.alignment = WD_TABLE_ALIGNMENT.CENTER
    t.autofit = False
    table_borders(t, "D8DEE6", "3")
    cell = t.cell(0, 0)
    cell.width = Cm(17.0)
    shade_cell(cell, "F8FAFC")
    cell_margins(cell, 55, 55, 95, 95)
    pp = cell.paragraphs[0]
    pp.paragraph_format.space_before = Pt(0)
    pp.paragraph_format.space_after = Pt(0)
    pp.paragraph_format.line_spacing = 1.0
    for idx, line in enumerate(lines):
        if idx:
            pp.add_run().add_break()
        r = pp.add_run(line)
        set_run_font(r, "Consolas", "宋体", size, False, "1E293B")
    sp = doc.add_paragraph()
    sp.paragraph_format.space_before = Pt(0)
    sp.paragraph_format.space_after = Pt(1)
    sp.paragraph_format.line_spacing = 1.0
    return t


def add_toc_entry(doc, title, page):
    level = 1 if not title[:1].isdigit() and not title.startswith("参考") and not title.startswith("附录") else 2
    if title in ("参考资料", "附录A 运行说明与演示账号", "附录B 提交材料与证据路径"):
        level = 1
    x = doc.add_paragraph()
    x.paragraph_format.left_indent = Cm(0 if level == 1 else 0.75)
    x.paragraph_format.space_before = Pt(2.3 if level == 1 else 0)
    x.paragraph_format.space_after = Pt(0)
    x.paragraph_format.line_spacing = 1.05
    x.paragraph_format.tab_stops.add_tab_stop(Cm(16.9), alignment=2, leader=1)
    r = x.add_run(title)
    set_run_font(r, "微软雅黑" if level == 1 else "宋体", "微软雅黑" if level == 1 else "宋体",
                 8.9 if level == 1 else 8.3, level == 1, DARK if level == 1 else SLATE)
    r = x.add_run("\t" + str(page))
    set_run_font(r, "Times New Roman", "Times New Roman", 8.5, level == 1, SLATE)


def build(pages=None):
    pages = pages or {}
    doc = Document()
    normal = doc.styles["Normal"]
    set_style_font(normal, "Times New Roman", "宋体", 9.6, False, DARK)
    normal.paragraph_format.line_spacing = 1.18
    normal.paragraph_format.space_after = Pt(3)
    for name, size, color, before, after in [
        ("Heading 1", 15.0, "0F172A", 8, 8),
        ("Heading 2", 11.2, "115E59", 7, 3),
        ("Heading 3", 10.2, "334155", 5, 2),
    ]:
        hs = doc.styles[name]
        set_style_font(hs, "微软雅黑", "微软雅黑", size, True, color)
        hs.paragraph_format.keep_with_next = True
        hs.paragraph_format.space_before = Pt(before)
        hs.paragraph_format.space_after = Pt(after)

    sec = doc.sections[0]
    sec.page_width = Cm(21.0)
    sec.page_height = Cm(29.7)
    sec.top_margin = Cm(2.0)
    sec.bottom_margin = Cm(1.6)
    sec.left_margin = Cm(2.0)
    sec.right_margin = Cm(1.8)
    sec.header_distance = Cm(0.9)
    sec.footer_distance = Cm(0.9)

    # -------------------- cover --------------------
    for _ in range(2):
        doc.add_paragraph()
    for text, size, bold, color in [
        ("东莞理工学院", 23, True, DARK),
        ("计算机科学与技术学院", 16, False, SLATE),
    ]:
        x = doc.add_paragraph()
        x.alignment = WD_ALIGN_PARAGRAPH.CENTER
        x.paragraph_format.space_after = Pt(3)
        r = x.add_run(text)
        set_run_font(r, "微软雅黑", "微软雅黑", size, bold, color)
    x = doc.add_paragraph()
    x.alignment = WD_ALIGN_PARAGRAPH.CENTER
    x.paragraph_format.space_before = Pt(8)
    x.paragraph_format.space_after = Pt(2)
    r = x.add_run("2026 秋季学期")
    set_run_font(r, "微软雅黑", "微软雅黑", 14, False, SLATE)
    x = doc.add_paragraph()
    x.alignment = WD_ALIGN_PARAGRAPH.CENTER
    x.paragraph_format.space_before = Pt(24)
    x.paragraph_format.space_after = Pt(30)
    r = x.add_run("《Qt应用程序开发》课程设计报告")
    set_run_font(r, "微软雅黑", "微软雅黑", 26, True, TEAL)
    x = doc.add_paragraph()
    x.alignment = WD_ALIGN_PARAGRAPH.CENTER
    x.paragraph_format.space_after = Pt(20)
    r = x.add_run(TITLE)
    set_run_font(r, "微软雅黑", "微软雅黑", 22, True, DARK)

    info = [
        ("项目名称", TITLE),
        ("选题方向", "智能家居与环境物联网（题库第 8 题）"),
        ("专业班级", CLASS_NAME),
        ("学    号", STUDENT_ID),
        ("姓    名", STUDENT),
        ("指导教师", TEACHER),
        ("硬件与数据条件", "软件模拟：独立设备模拟器 + TCP/JSON，模拟 30 台虚拟电表；无真实硬件"),
        ("完成日期", "2026-12-31"),
    ]
    t = doc.add_table(rows=0, cols=2)
    t.alignment = WD_TABLE_ALIGNMENT.CENTER
    t.autofit = False
    table_borders(t, "D3DCE4", "4")
    for i, (k, v) in enumerate(info):
        row = t.add_row()
        row.cells[0].width = Cm(4.0)
        row.cells[1].width = Cm(12.4)
        for j, val in enumerate((k, v)):
            c = row.cells[j]
            cell_margins(c, 75, 75, 120, 120)
            if j == 0:
                shade_cell(c, "E8F3F1")
            pp = c.paragraphs[0]
            pp.paragraph_format.space_after = Pt(0)
            pp.paragraph_format.line_spacing = 1.05
            pp.alignment = WD_ALIGN_PARAGRAPH.CENTER if j == 0 else WD_ALIGN_PARAGRAPH.LEFT
            r = pp.add_run(val)
            set_run_font(r, "Microsoft YaHei" if j == 0 else "宋体", "微软雅黑" if j == 0 else "宋体",
                         10.0, j == 0, DARK)
    for _ in range(3):
        doc.add_paragraph()
    x = doc.add_paragraph()
    x.alignment = WD_ALIGN_PARAGRAPH.CENTER
    r = x.add_run("项目仓库：https://github.com/linfj666/smartdorm")
    set_run_font(r, "宋体", "宋体", 9, False, SLATE)
    x = doc.add_paragraph()
    x.alignment = WD_ALIGN_PARAGRAPH.CENTER
    x.paragraph_format.space_before = Pt(15)
    r = x.add_run(DATE_TEXT)
    set_run_font(r, "宋体", "宋体", 12, False, DARK)

    # -------------------- body section --------------------
    body = doc.add_section(WD_SECTION.NEW_PAGE)
    body.page_width = Cm(21.0)
    body.page_height = Cm(29.7)
    body.top_margin = Cm(1.95)
    body.bottom_margin = Cm(1.6)
    body.left_margin = Cm(2.0)
    body.right_margin = Cm(1.8)
    body.header_distance = Cm(0.85)
    body.footer_distance = Cm(0.85)
    set_start_page(body, 1)
    body.header.is_linked_to_previous = False
    hp = body.header.paragraphs[0]
    hp.alignment = WD_ALIGN_PARAGRAPH.RIGHT
    hp.paragraph_format.space_after = Pt(0)
    r = hp.add_run("东莞理工学院 · Qt应用程序开发课程设计报告")
    set_run_font(r, "宋体", "宋体", 7.8, False, "94A3B8")
    para_bottom_border(hp, "CBD5E1", "3")
    body.footer.is_linked_to_previous = False
    fp = body.footer.paragraphs[0]
    fp.alignment = WD_ALIGN_PARAGRAPH.CENTER
    fp.paragraph_format.space_before = Pt(0)
    r = fp.add_run("第 ")
    set_run_font(r, "宋体", "宋体", 8.0, False, SLATE)
    add_field(fp, "PAGE")
    r = fp.add_run(" 页")
    set_run_font(r, "宋体", "宋体", 8.0, False, SLATE)

    # -------------------- contents --------------------
    x = doc.add_paragraph()
    x.alignment = WD_ALIGN_PARAGRAPH.CENTER
    x.paragraph_format.space_before = Pt(4)
    x.paragraph_format.space_after = Pt(9)
    r = x.add_run("目  录")
    set_run_font(r, "微软雅黑", "微软雅黑", 17, True, DARK)
    for title in TOC_ENTRIES:
        add_toc_entry(doc, title, pages.get(title, "00"))

    # -------------------- 1 --------------------
    h1(doc, "一、设计任务说明", first=False)
    h2(doc, "1.1 项目背景、目标与选题说明")
    p(doc, "本课程设计选题来自老师提供的《Qt应用程序开发》课程设计题库第 8 题——"
           "“智慧宿舍用电监测与安全提醒系统”。应用场景是高校宿舍用电安全管理：管理员和宿管需要及时掌握各宿舍的用电参数、"
           "设备在线状态与异常事件；学生需要查看本宿舍的用电信息并反馈安全隐患。目标是在不接真实电表的情况下，"
           "用独立设备模拟器提供 30 台虚拟电表数据，在 Qt 桌面端完成可验证的设备接入、状态同步、阈值告警、异常事件确认、"
           "历史查询和数据导出；学生端增加了本宿舍查询、模拟缴费与学生主动上报。")
    p(doc, "功能边界：不接真实电表、ESP32、串口或摄像头；缴费为带明确提示的模拟支付；"
           "未实现房间排行、分时统计、真实支付渠道、远程断电、短信/微信推送和用户管理界面。"
           "其中房间排行、分时统计属于题库所列拓展，未列为本次必做。")
    h2(doc, "1.2 核心功能与需求分析")
    table_caption(doc, "表 1-1 核心功能需求与实现情况")
    add_table(doc, ["需求", "输入 / 处理", "输出与实现"], [
        ["设备接入与在线状态", "独立模拟器每 1 s 发送 30 台设备遥测，5 s 发送网关心跳；Qt 端解析 NDJSON 并更新 lastSeen", "在线 30/30、设备在线表、最后的遥测状态；设备离线超时报警"],
        ["用电监测与趋势", "Reading 中的电压、电流、功率、电量、温度、烟雾、漏电", "总览 4 卡片；实时表 + Qt Charts 功率/电流/温度曲线；历史查询"],
        ["阈值告警与自动恢复", "8 条规则按指标、比较符、阈值、持续秒数判断；条件过滤瞬时尖峰；deviceId+ruleId 去重", "Alarm 记录；主窗口红色横幅/提示音；条件消失后“已恢复”"],
        ["异常事件确认", "管理员/宿管在报警中心选择记录并确认或关闭", "更新 status、ack_user、ack_ts，写入 EventLog；已关闭不再被自动打开"],
        ["历史查询与导出", "按房间、开始/结束时间查询最近读数", "QTableView + SimpleTableModel 显示最多 1000 条；导出带 UTF-8 BOM 的 CSV"],
        ["管理与设置", "管理员维护房间、设备、规则；查看操作日志；设置刷新频率/提示音", "SQLite CRUD、QSettings、EventLog 最多显示 300 条"],
        ["学生端", "以 User.room_id 过滤本宿舍数据；模拟缴费/预存；主动上报警情", "我的宿舍、用电查询、电费缴纳、我的报警；source=学生上报，仅人工处置"],
    ], [3.2, 7.4, 6.2], 8.1, True, ["left", "left", "left"])
    p(doc, "必做范围对照：展示用电参数和设备在线状态、阈值告警、用电趋势、异常事件确认和数据导出均已实现。"
           "题库所列拓展中的“异常用电规则”已体现为 8 条可配置全局规则；“房间排行、分时统计”未做。", size=9.2)
    h2(doc, "1.3 硬件条件、数据来源与开发环境")
    table_caption(doc, "表 1-2 开发与运行环境")
    add_table(doc, ["项目", "配置 / 说明"], [
        ["硬件 / 设备", "无真实硬件；软件模拟 30 台虚拟智能电表"],
        ["数据来源", "独立 device_simulator.exe：simulator/devices.json + QRandomGenerator；1 s 遥测、5 s 网关心跳；异常覆盖与命令应答"],
        ["Qt 版本与编译器", "Qt 6.11.2 MinGW 64-bit；MinGW 13.1；qmake"],
        ["C++ 标准与系统", "C++17；Windows 11 Home China 64-bit"],
        ["第三方库 / 工具", "无额外第三方运行时库；Qt SQLite (QSQLITE)、Qt Charts、Qt Network；Git、windeployqt"],
    ], [3.7, 13.0], 8.5, True, ["left", "left"])
    p(doc, "模拟器是独立进程，使用 QTcpServer 在 127.0.0.1:45454 接收命令并发送 NDJSON；"
           "主程序在 QThread 中用 QTcpSocket 接收。项目没有摄像头或图像识别，因此 2.6 节为“不适用”。", size=9.2)
    h2(doc, "1.4 开发计划")
    add_figure(doc, "gantt.png", "图 1-1 开发计划甘特图（2026 秋季，按实际交付调整）", 16.8)
    p(doc, "计划与实际偏差：初版核心功能在 12-27 完成并提交（bed2c3e）。12-31 收到老师题库、任务书、"
           "评分标准和报告模板后，发现初版只有同进程模拟器、没有可验证的 TCP 通信、CSV 导出和 Model/View，"
           "因此追加补强：独立模拟器、TCP/JSON、心跳/命令/ACK、CSV 导出、三个主要表格改为 QTableView + "
           "SimpleTableModel，并重写文档。补强较原计划晚约 2 天。Git 方面如实记录：初版为一次大提交，"
           "补强阶段按真实改动分次提交，报告定稿前仓库共有 " + git_count() + " 次真实提交，仍低于建议的 15–20 次，"
           "没有伪造提交历史。", size=9.2)

    # -------------------- 2 --------------------
    h1(doc, "二、系统架构设计")
    h2(doc, "2.1 系统总体架构与数据流")
    p(doc, "系统由两个进程构成：独立设备模拟器进程和 Qt 桌面端。模拟器进程加载 30 台虚拟电表，"
           "用 QTimer 生成遥测并通过 QTcpServer 监听 127.0.0.1:45454；主程序的 SimulatorWorker 在 QThread 中"
           "用 QTcpSocket 连接，按换行分帧解析 JSON，更新设备 lastSeen 与在线状态，按 8 条规则判断报警，"
           "写入 SQLite；主线程 MainWindow 只负责界面和用户交互。模拟器、工作线程、数据库和主线程的关系如图 2-1。")
    add_figure(doc, "architecture_v2.png", "图 2-1 系统总体架构与数据流（独立模拟器 + TCP/JSON + SQLite WAL）", 16.8)
    p(doc, "数据流：模拟器 → TCP → handleTelemetry/心跳 → Reading/状态/alarm 判断 → SQLite acq 连接 → "
           "queued signals → 主线程刷新。控制流：界面“启动/停止/异常注入/恢复正常” → queued slot 进入工作线程 → "
           "QTcpSocket 发送 command → 模拟器执行并回 ack（回显 seq）→ 工作线程更新运行状态/记录日志。"
           "主线程的 QSqlDatabase main 连接负责登录、查询、确认/关闭、缴费、学生上报等读写。")
    h2(doc, "2.2 模块划分与职责")
    table_caption(doc, "表 2-1 模块划分与职责")
    add_table(doc, ["模块", "主要职责", "输入 / 输出", "关键类 / 函数 / 技术"], [
        ["设备模拟器", "30 台虚拟电表，正常波动与异常覆盖，心跳，命令响应", "devices.json → telemetry/heartbeat；command → ack/state", "DeviceSimulator、QTcpServer、QTimer、QRandomGenerator"],
        ["网关客户端", "连接、NDJSON 分帧、字段校验、超时、通信日志", "TCP 字节流 → 状态/Reading/ACK 处理", "SimulatorWorker、QTcpSocket、onReadyRead、handleTelemetry"],
        ["报警规则引擎", "8 条规则、持续秒数、活动报警去重、自动恢复、离线判断", "Reading → AlarmEvent / 状态更新", "processReadingAlarms、m_overSince、m_active、onTick"],
        ["数据访问层", "建表、种子、登录校验、旧库迁移、事件日志、WAL 连接", "SQL ↔ 模型数据", "Database、openConnection(main/acq)、QSQLITE、PRAGMA"],
        ["主窗口与页面", "登录、角色导航、图表/表格、报警处置、学生端与管理页面", "界面事件 ↔ SQL/工作线程", "MainWindow、QStackedWidget、QChartView、QTableView、SimpleTableModel"],
        ["学生服务", "按 room_id 过滤、电费计算、模拟缴费/预存、学生上报", "房间/缴费输入 → Payment/Alarm", "roomLatestEnergyTotal、onStudentPay、onStudentReport、Alarm.source"],
    ], [2.4, 5.2, 4.8, 4.5], 8.0, True, ["left", "left", "left", "left"])
    h2(doc, "2.3 数据模型与持久化设计")
    table_caption(doc, "表 2-2 主要数据表与关键字段")
    add_table(doc, ["数据表", "关键字段", "含义与用途"], [
        ["Building", "id、name", "楼栋"],
        ["Room", "id、building_id、floor、room_no、status", "宿舍房间与启用状态"],
        ["User", "id、username、password_hash、salt、full_name、role、enabled、room_id", "角色与登录；学生绑定 room_id；密码为盐 + SHA-256"],
        ["Device", "id、room_id、device_no、type、rated_power、enabled", "电表设备，device_no 与模拟器 device_id 对应"],
        ["Reading", "id、device_id、ts、voltage、current、power、energy、temperature、smoke、leakage、quality", "时间序列读数；quality='NET' 表示来自网络遥测"],
        ["AlarmRule", "id、name、metric、comparator、threshold、duration_sec、level、enabled", "8 条全局报警规则"],
        ["Alarm", "id、device_id、room_id、rule_id、level、message、value、start_ts、end_ts、status、ack_user、ack_ts、source", "报警及确认/关闭记录；source 区分系统报警与学生上报"],
        ["Payment", "id、user_id、room_id、amount、method、ts、note", "学生模拟缴费/预存"],
        ["EventLog", "id、username、action、detail、ts", "登录、维护、报警处置、缴费、上报等操作日志"],
    ], [2.0, 8.3, 6.4], 8.0, True, ["left", "left", "left"])
    p(doc, "数据库为 SQLite WAL 模式。主线程使用 main 连接，工作线程使用 acq 连接；每条遥测的 Reading 与相关 "
           "Alarm 插入/更新在同一事务中提交；Reading 在 (device_id, ts) 上有索引，Alarm 在 (status, start_ts) 与 "
           "(device_id, rule_id, status) 上有索引。旧 P0 库启动时通过 PRAGMA table_info 检查并补充 User.room_id、Alarm.source "
           "和 Payment 表，同时补充 student1/student2 账号，不清空原有数据。", size=9.2)
    h2(doc, "2.4 设备通信与消息协议设计")
    p(doc, "传输方式：TCP，地址 127.0.0.1:45454，UTF-8 编码，NDJSON（每个 JSON 对象一行，以 \\n 分隔）。"
           "公共字段为 protocol（smartdorm-v1）、msg_type、device_id、seq、timestamp（Unix 毫秒）和 payload。"
           "每条命令由主程序分配 seq，模拟器的 ack 原样回显 seq；主程序维护待应答表，5 s 未收到匹配 ACK 时记录超时。"
           "消息类型与关键字段如表 2-3。", size=9.3)
    table_caption(doc, "表 2-3 设备模拟器通信消息")
    add_table(doc, ["方向", "msg_type", "关键字段 / 示例值", "作用与异常处理"], [
        ["模拟器 → Qt", "hello", "device_id=gateway；payload.gateway_id、devices=30、heartbeat_interval_ms=5000", "连接后第一条消息，用于确认设备数量与协议版本"],
        ["模拟器 → Qt", "telemetry", "device_id=D1-101、seq、timestamp；payload: voltage/current/power/energy/temperature/smoke/leakage", "每 1000 ms/设备；Qt 校验必填字段，未知设备/缺字段记日志并丢弃"],
        ["模拟器 → Qt", "heartbeat", "device_id=gateway；payload: streaming、online_devices、total_devices、clients", "每 5000 ms；在线设备由 Qt 的 lastSeen 超时判断"],
        ["Qt → 模拟器", "command", "device_id、seq、payload.command、payload.params", "start_stream/stop_stream/set_anomaly/clear_anomaly/get_status；device_not_found/unknown_command 返回 error ack"],
        ["模拟器 → Qt", "ack", "device_id、seq、payload.command、status=ok/error、error、anomaly/seconds/streaming 等", "对应 command；start/stop 的 ACK 决定运行状态；5 s 超时记录超时日志"],
    ], [2.3, 1.8, 7.5, 5.1], 7.9, False, ["center", "center", "left", "left"])
    p(doc, "典型报文（实际运行日志中的 set_anomaly 命令与 ACK，下划线/缩进仅为排版）：", size=9.0)
    add_code(doc, None, [
        'TX {"device_id":"D1-101","msg_type":"command","payload":{"command":"set_anomaly",',
        '    "params":{"seconds":10,"type":"overpower"}},"protocol":"smartdorm-v1","seq":3,',
        '    "timestamp":1798732423099}',
        'RX {"device_id":"D1-101","msg_type":"ack","payload":{"anomaly":"overpower",',
        '    "command":"set_anomaly","device_id":"D1-101","seconds":10,"status":"ok"},',
        '    "protocol":"smartdorm-v1","seq":3,"timestamp":1798732423100}',
    ], 7.0)
    p(doc, "其中 TX 为 Qt 端发出、RX 为模拟器应答。遥测 payload 字段依次映射为 Reading 的 voltage、current、power、"
           "energy、temperature、smoke、leakage；整条原始报文同时记录在主程序同目录的 communication.log。", size=9.0)
    h2(doc, "2.5 多线程与异步任务设计")
    table_caption(doc, "表 2-4 线程与异步任务")
    add_table(doc, ["线程 / 任务", "执行内容", "启动 / 停止", "与 UI 或其他模块的通信"], [
        ["主线程（QApplication）", "Widgets 登录与页面、QChartView/QTableView 刷新、SQL 查询与处置", "程序启动/退出；QApplication 事件循环", "queued signal/slot；QMetaObject::invokeMethod 向 worker 发命令"],
        ["工作线程（QThread，SimulatorWorker）", "QTcpSocket 接收/解析 NDJSON、lastSeen/在线、规则引擎、SQLite acq 事务、命令超时", "workerThread.start()；程序退出时 BlockingQueuedConnection shutdown()", "readingReady、alarmRaised、alarmRecovered、deviceOnlineChanged、simulatorStateChanged、communicationLine"],
        ["独立模拟器进程主线程", "QTcpServer 接受连接、QTimer 生成遥测/心跳、命令处理与 ACK", "单独运行 device_simulator.exe；退出进程即停止", "TCP；主程序 QTcpSocket 发 command，模拟器回 ack/telemetry/heartbeat"],
    ], [2.9, 5.4, 4.1, 4.3], 8.0, True, ["left", "left", "left", "left"])
    p(doc, "耗时或可能阻塞的数据库写入、网络解析均在工作线程；主线程只更新界面。报警判定在工作线程完成，"
           "避免 UI 卡顿。命令/连接超时为 5 s；异常使用 queued signal 送达主线程。", size=9.0)
    h2(doc, "2.6 摄像头/多媒体功能设计")
    p(doc, "不适用。本项目未使用摄像头、视频源、图像识别或其他多媒体功能，因此不设置相关输入和处理流程。", indent=True, size=9.4)
    h2(doc, "2.7 Qt界面设计与Model/View组织（重点）")
    p(doc, "界面采用左侧角色导航 + 右侧页面栈的统一布局，主窗口用 QStackedWidget 管理页面，QHBoxLayout/QVBoxLayout/"
           "QGridLayout/表单布局组织控件；状态使用卡片、颜色标签、提示条和红色报警横幅反馈。页面按信息层次分为登录/导航、"
           "总览、实时监测、管理维护、报警中心、历史查询、模拟器和学生端。", size=9.3)
    table_caption(doc, "表 2-5 主要界面组织")
    add_table(doc, ["页面 / 区域", "信息与交互", "Qt 技术 / 数据来源"], [
        ["登录与导航", "角色账号提示、登录失败提示；按 admin/manager/student 生成菜单", "QLineEdit、QPushButton、QListWidget、QStackedWidget；User.role"],
        ["总览", "当前总功率、今日用电、在线设备、未确认报警 4 卡片 + 最近报警", "QLabel 卡片、QTimer 刷新、Reading/Alarm 查询"],
        ["实时监测", "左侧宿舍结构树；右侧 30 台设备实时表；下方功率/电流/温度曲线", "QTreeWidget、QTableWidget、QChartView、QChart、m_latest/m_online"],
        ["管理维护", "房间/设备/规则的增删改，删除前校验设备绑定，规则保存后 reloadConfig", "QTableWidget、QDialog、QMessageBox、Database CRUD、EventLog"],
        ["报警中心", "状态筛选；选中行后确认/关闭；显示来源、等级、确认人", "QTableView + SimpleTableModel；selectionModel；Alarm 更新"],
        ["历史查询 / 学生端", "时间范围/房间过滤；导出按钮；学生我的宿舍、用电查询、缴费与上报", "QTableView + SimpleTableModel、QDateTimeEdit、QFileDialog、room_id 过滤"],
    ], [2.8, 7.5, 6.4], 8.0, True, ["left", "left", "left"])
    p(doc, "Model/View 组织：项目新增 tablemodel.h/.cpp 中的 SimpleTableModel，继承 QAbstractTableModel 并实现 "
           "rowCount、columnCount、data、headerData 和 setRows；数据与视图分离。历史查询、学生用电查询、"
           "报警中心三处使用 QTableView + SimpleTableModel，通过 selectionModel 获取选中行，再以 ID 回到数据库执行确认/关闭。"
           "其余可编辑表格（如规则阈值、持续秒数）保留 QTableWidget，因为需要在单元格控件中直接编辑；"
           "只读核心数据优先使用 Model/View。", size=9.2)
    add_figure(doc, "shot_realtime.png", "图 2-2 实时监测：30 台设备实时表与 Qt Charts 趋势曲线", 15.0)

    # -------------------- 3 --------------------
    h1(doc, "三、系统实现与测试")
    h2(doc, "3.1 系统界面与核心功能实现")
    p(doc, "下面三张截图覆盖报警确认、历史导出和学生端三个关键流程；通信链路证据见 3.3。"
           "截图来自 2026-12-31 Release 可执行程序的真实运行界面。", size=9.2)
    add_figure(doc, "shot_alarm_confirmed.png", "图 3-1 报警中心：烟雾报警经管理员确认；顶部红色横幅、状态“已确认”和确认人 admin", 15.0)
    p(doc, "图 3-1 中，模拟器对 D1-101 注入烟雾后，Qt 端收到 telemetry 并按规则生成“紧急/系统报警”记录；"
           "报警横幅由主线程显示。选中该行后点击“确认报警”，状态由未确认变为已确认，ack_user 记录 admin；"
           "同一行显示在 QTableView/SimpleTableModel 中。", size=9.0)
    add_figure(doc, "shot_history.png", "图 3-2 历史查询：QTableView + SimpleTableModel 显示最近 1000 条，“导出 CSV”按钮可用", 15.0)
    p(doc, "图 3-2 中，历史查询按时间范围取最近 1000 条并按时间倒序显示；使用 QTableView 与 SimpleTableModel，"
           "表头、行选择和对齐由模型/视图处理。点击“导出 CSV”把当前条件的 1000 条数据写成 UTF-8 BOM 文件"
           "（实测 1001 行 = 表头 + 1000 条数据，76,093 字节）。", size=9.0)
    add_figure(doc, "shot_student_home.png", "图 3-3 学生端“我的宿舍”：student1 只看到 1号楼 101；实时功率、温度、在线设备和最近报警", 15.0)
    p(doc, "学生端使用同一桌面程序中的 student 角色页面。图 3-3 中 student1 绑定 1号楼 101，只能看到本宿舍的 1 台设备、"
           "本房间报警和待缴电费；管理员退出登录后 TCP 数据流仍继续，说明会话退出不等于后台停止。"
           "学生还可以在“电费缴纳”中输入金额完成模拟支付/预存，在“我的报警”上报警情；"
           "学生上报写入 source='学生上报'、rule_id=NULL，仅由管理员/宿管人工处理。", size=9.0)
    p(doc, "其他实现细节：缴费按累计 energy × 0.60 元/kWh 计算，待缴 = max(0, 应缴 − 已缴)，多缴为预存；"
           "管理员在模拟器页可以看到 TX/RX 通信日志，并观察模拟器对异常命令的 ACK；所有关键操作写入 EventLog。", size=9.1)
    h2(doc, "3.2 功能测试与异常测试")
    p(doc, "测试环境：Windows 11、Qt 6.11.2 MinGW 64-bit、Release 与调试构建。方法：实际启动独立模拟器和主程序，"
           "通过界面操作，同时查询 smartdorm.db 并核对 communication.log。至少覆盖正常流程、报警、网络异常与非法消息。", size=9.2)
    table_caption(doc, "表 3-1 功能测试与异常测试记录")
    add_table(doc, ["编号", "测试条件 / 输入", "操作与预期", "实际结果与证据", "结论"], [
        ["T01", "独立模拟器已启动；admin 登录", "点击启动模拟；期望 TCP 连接、start_stream/ACK、30 台设备上报", "日志有 TX start_stream、RX ack status=ok、telemetry；约 5 s 后 Reading 120 条；在线 30/30", "通过"],
        ["T02", "D1-101 注入过功率 10 s", "等持续 5 s；期望产生系统报警并在异常结束后自动恢复", "Alarm id=1：严重/系统报警/已恢复，消息“当前 3270.7 W，阈值 3000.0 W”；set_anomaly ACK status=ok", "通过"],
        ["T03", "D1-101 注入烟雾；管理员确认", "短暂等待后进入报警中心，选中记录并确认", "Alarm 记录 未确认→已确认，ack_user=admin；界面 图 3-1 可见状态与确认人", "通过"],
        ["T04", "D1-101 设备离线 20 s", "等待超过 15 s 后查询，再等异常到期", "约 16 s 产生 id=4 设备离线报警（警告/未确认/系统报警）；约 7 s 后已恢复", "通过"],
        ["T05", "向模拟器发送未知命令、未知设备、非法 JSON", "期望错误 ACK 且接收端继续工作", "seq777：unknown_command error；seq778：device_not_found error；非法 JSON 后仍可收到 get_status ok", "通过"],
        ["T06", "模拟器运行中；停止/启动；再强制结束模拟器并重启", "停止期间 Reading 不增加；启动恢复；断线可重新手动启动", "停止前 7230→停止后仍 7230→启动后 7290；断线日志有 TCP 连接错误与“连接断开”；重新启动后读数恢复", "通过"],
        ["T07", "管理员历史查询并导出 CSV", "查询最近 1000 条并点击导出", "QTableView 显示 1000 条；CSV 76,093 字节、1001 行、UTF-8 BOM；首行为字段名", "通过"],
        ["T08", "student1 登录，打开用电查询", "期望只显示本房间且 QTableView 正常", "摘要显示用电 0.018 kWh、折合 ¥0.01、已显示 281 条；设备列仅 D1-101；房间为 1号楼 101", "通过"],
        ["T09", "Release 部署目录，不加入 Qt PATH 启动", "期望主程序与模拟器都可以启动并可接收数据", "Release smartdorm.exe 登录窗口正常；Release device_simulator.exe 监听 45454；启动后 Reading 210 条，quality=NET", "通过"],
    ], [0.95, 2.6, 4.1, 7.8, 1.0], 7.5, True, ["center", "left", "left", "left", "center"])
    p(doc, "完整测试记录（含更多异常和边界）见 docs/测试记录.md，协议自动检查脚本为 tests/sim_protocol_test.py。", size=8.8)
    h2(doc, "3.3 设备接入或模拟运行验证")
    p(doc, "启动顺序很重要：先运行 simulator 构建的 device_simulator.exe（控制台显示 Listening on 127.0.0.1:45454, devices=30），"
           "再启动主程序并点击“启动模拟”。图 3-4 是主程序模拟器页的通信日志：底部可见 TX set_anomaly（seq=3，overpower，10 秒）"
           "及紧随其后的 RX ack（相同 seq、status=ok、anomaly=overpower、seconds=10）和 SYS ACK 汇总；"
           "日志中还有 start_stream、心跳、遥测样例。", size=9.2)
    add_figure(doc, "shot_simulator.png", "图 3-4 模拟器页通信日志：TX 命令、RX ACK 与遥测报文（Release 实际运行）", 15.0)
    p(doc, "可复现的通信验证：模拟器 start 后，主程序利用 QTcpSocket 连接 127.0.0.1:45454；日志同时写入程序目录 "
           "communication.log。上面的命令/ACK 原文来自该日志（2026-12-31 23:53:43，seq=3）。模拟器还实现了 "
           "start_stream、stop_stream、clear_anomaly、get_status；异常类型支持 overvoltage、undervoltage、overcurrent、"
           "overpower、overtemperature、smoke、leakage、offline。收到非法命令/设备时返回 error ack。", size=9.0)
    h2(doc, "3.4 Git版本管理记录")
    p(doc, "仓库为 https://github.com/linfj666/smartdorm，使用 main 分支。Git 过程真实记录如下：初版为 1 次较大的根提交；"
           "12-31 补强阶段按独立模拟器、Model/View、网络接入、文档、测试、构建脚本等实际改动分次提交。"
           "截至本报告正文定稿前，仓库共有 " + git_count() + " 次真实提交。需要说明：建议的有效提交数为 15–20 次，"
           "本次起步阶段合并成一次提交、后期补强时提交数量仍不足，属于 Git 过程管理的不足；没有伪造或重写历史。", size=9.1)
    table_caption(doc, "表 3-2 关键 Git 提交（真实记录摘录）")
    add_table(doc, ["提交", "内容"], [
        ["bed2c3e", "初版：智慧宿舍用电监测与安全提醒系统（P0 + 学生端，一次大提交）"],
        ["7021d58", "新增独立 device_simulator：TCP/JSON、30 台虚拟设备、命令与 ACK"],
        ["1f80a74", "新增 SimpleTableModel，启用 Qt Network 模块"],
        ["4085558", "网络接入/NDJSON 解析/通信日志、CSV 导出、主要表格 Model/View"],
        ["b302c9b", "通信协议、README、AI 使用记录、开发计划、视频录制流程"],
        ["d4e7670 / 2da7c6d", "通信日志左对齐修复；测试记录"],
        ["0c369cb / 3e49636", "可复现协议测试脚本；Release 构建部署脚本"],
    ], [3.0, 13.7], 8.1, True, ["left", "left"])
    p(doc, "复现命令：git log --oneline；构建与部署：powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build_release.ps1 -Clean。", size=8.8)

    # -------------------- 4 --------------------
    h1(doc, "四、AI Coding工具使用记录", page_break=False)
    h2(doc, "4.1 AI工具使用情况")
    table_caption(doc, "表 4-1 AI 工具使用情况")
    add_table(doc, ["AI 工具", "版本 / 平台", "使用环节与用途", "审查 / 验证方式"], [
        ["DeepSeek 编码助手（deepseek-flash）", "DeepSeek Harness，2026 年 12 月，Windows 本机工作区", "需求拆解、Qt 界面与数据库代码、报警规则、学生端、独立模拟器与 TCP/JSON 通信、CSV/Model/View、测试脚本和文档初稿", "Qt 6.11.2 MinGW 本地编译；实际登录/点击/注入；查询 SQLite；核对 communication.log 和 ACK；编译和测试失败后继续修正"],
    ], [2.6, 4.0, 6.4, 3.7], 7.9, True, ["left", "left", "left", "left"])
    p(doc, "没有使用 ChatGPT、Copilot、Cursor 等其他代码生成工具。项目的大部分代码和文档初稿由 AI 助手在本人需求下生成/修改；"
           "本人提出功能边界和修改方向，AI 输出均通过本地编译和实际运行验证。提交前本人仍需逐项阅读并能够解释关键代码与问题定位。", size=8.9)
    h2(doc, "4.2 关键Prompt与使用过程记录")
    table_caption(doc, "表 4-2 关键 Prompt / 任务记录（概述）")
    add_table(doc, ["序号", "Prompt / 任务描述（概述）", "AI 输出摘要", "本人修改、验证与理解"], [
        ["1", "用 Qt 6 / C++17 / Qt Widgets / Qt Charts / SQLite 实现智慧宿舍用电监测与安全提醒系统 P0，含管理员、宿管、30 台模拟设备、8 条规则和报警中心", "生成单工程、模型、Database、SimulatorWorker、MainWindow 等；实现 1 s 采样、8 条规则和主要页面", "本地编译运行；发现并修复中文筛选、旧库迁移、历史时间范围等问题；核对 Reading/Alarm 与界面一致"],
        ["2", "增加学生端：本宿舍查询、模拟缴费/预存、我的报警和学生主动上报警情；管理员可确认，学生上报不能自动恢复", "增加 User.room_id、Payment、Alarm.source、学生页面与 SQL；旧库自动迁移", "student1/student2 登录验证房间隔离；缴费 1 元核对 Payment/待缴/预存；学生上报后管理员确认"],
        ["3", "对照老师题库第 8 题、任务书、评分标准：补独立模拟器与可验证通信、CSV 导出、Model/View、通信日志", "新增 simulator/ 独立工程；worker 改为 QThread 中 QTcpSocket 客户端/NDJSON 解析/超时/ACK；增加 SimpleTableModel 与导出", "先启动模拟器再启动主程序；核对命令/ACK；注入过功率/烟雾/离线并恢复；CSV 1001 行；QTableView 显示 1000 条"],
        ["4", "分析任务书/报告模板/评分标准，按第 8 题说明差距并重写报告", "提取要求，列出通信/导出/Model/View/Git/AI 记录/Gantt/Release/视频差距；整理报告结构与文字", "实际打开老师 zip 核对，不以 AI 概述代替；测试数据只用实际运行结果"],
        ["5", "整理 README、通信协议和录制操作流程", "更新文档，说明先启动模拟器、端口、消息、命令、ACK、异常处理与录制脚本", "按文档实际运行两个进程并验证端口/命令/ACK；录制视频需本人后续完成"],
    ], [0.7, 4.4, 5.4, 6.2], 7.5, True, ["center", "left", "left", "left"])
    h2(doc, "4.3 AI生成代码审查与问题分析")
    p(doc, "问题 1（已复查）：报警中心筛选中文状态时列表为空。涉及 mainwindow.cpp 的 refreshAlarms 及等级比较。"
           "定位：代码用 QLatin1String(\"全部\") 等中文常量与 QComboBox 文本/QString 比较，QLatin1String 按 Latin-1 处理，"
           "中文字节不正确；改为 QStringLiteral/QString 后筛选和 SQL 参数正常。验证：重新运行，报警中心各状态筛选、"
           "数据库 Alarm 记录数一致。", indent=True, size=8.9, after=2)
    p(doc, "问题 2（已复查）：历史查询/学生用电查询默认范围停在页面创建时刻，运行几分钟后查不到新数据。"
           "涉及 mainwindow.cpp 的 switchPage、onHistoryQuery、onStudentUsageQuery。修复：进入历史查询/学生用电查询页时，"
           "将默认范围重置为“当前时间前 1 小时到当前时间”，再执行查询。验证：复测显示最近 1000 条，随实时数据更新。", indent=True, size=8.9, after=2)
    p(doc, "问题 3（已复查）：网络重构时 handleAck 的 ACK 日志把动态拼接 QString 传入 QStringLiteral，编译报错。"
           "QStringLiteral 只接受编译期字面量；先构造 errorSuffix，再用 QString::arg 填日志格式，重新 make 通过，"
           "随后实际收到 ack 并正确输出 status/error。认识：AI 生成代码也必须经过编译器和运行验证。", indent=True, size=8.9, after=3)
    h2(doc, "4.4 本人对关键代码的理解")
    p(doc, "以 worker.cpp 的 handleTelemetry() 与 processReadingAlarms() 为例：QTcpSocket 的 readyRead 数据按换行分帧，"
           "handleLine 用 QJsonDocument 解析；telemetry 的 device_id 通过 m_deviceNoToId 映射到数据库设备 id，payload 生成一条 Reading。"
           "处理时更新 lastSeen（离线判断依据），online 从 false 变 true 发出 deviceOnlineChanged；随后在 m_db.transaction() 中插入 Reading，"
           "并按 8 条规则计算 metricValue()/evalCondition()。", size=9.0)
    p(doc, "规则引擎用 key(deviceId, ruleId) 同时维护 m_overSince（条件开始时刻）和 m_active（当前报警 id）："
           "条件持续满 durationSec 才 INSERT Alarm；条件消失且有活动报警时把状态改为“已恢复”，且不覆盖“已关闭”；"
           "同一 key 不重复产生活动报警。未知设备、字段缺失、非法 JSON 不写库；学生上报 rule_id=NULL、source='学生上报'，"
           "不进入 m_active，不会被自动恢复。命令由主程序分配 seq，ACK 按 seq 匹配，5 秒无应答记超时。"
           "这些边界是答辩时需要能够解释的关键。", size=9.0)

    # -------------------- 5 --------------------
    h1(doc, "五、课程设计总结", page_break=False)
    p(doc, "本项目完成了从独立模拟器到 Qt 接收、解析、状态同步、规则判断、SQLite 存储、界面展示和人工处置的完整链路："
           "30 台虚拟电表每 1 秒上报遥测，支持心跳、命令/ACK、异常注入和离线检测；系统覆盖管理员、宿管、学生三类角色，"
           "实现总览、实时曲线、房间/设备/规则维护、报警确认/恢复、历史查询和 CSV 导出；学生端还实现本宿舍查询、模拟缴费/预存、"
           "我的报警和学生主动上报。相比初版，这一次增加了真正的 TCP/JSON 通信、可验证的设备模拟器、通信日志和 Model/View 表格，"
           "更贴近课程设计任务书的物联网通信与 Qt 界面设计主线。", size=9.0)
    p(doc, "主要技术难点：一是把同进程模拟器改为独立进程并定义可验证的 NDJSON 协议，处理命令 seq/ACK 超时、工具超时和断线；"
           "二是让遥测解析、规则引擎和 SQLite 写入都在工作线程，通过 queued signal 与主线程通信；三是在不破坏旧 P0 数据的情况下完成字段/表迁移；"
           "四是用 Model/View 替换主要只读表格。AI 辅助显著提高了编码效率，问题分析也说明 AI 输出必须逐项编译、运行、核对数据；"
           "本人在提交前仍需进一步熟悉关键函数并完成现场小修改演练。", size=9.0)
    p(doc, "不足与后续：当前无真实电表/ESP32；模拟器设备清单来自 devices.json 固定 30 台；断线后需要手动点击重新连接；"
           "未实现房间排行、分时统计、真实支付、远程断电和消息推送；Git 提交次数偏少。后续可接入真实硬件或网络网关、"
           "服务端多用户、动态设备注册、自动重连、报表/排行/分时统计，并完善自动化和性能测试。", size=9.0)

    # -------------------- references --------------------
    h1(doc, "参考资料")
    refs = [
        "Qt Company. Qt 6 Documentation: Qt Widgets, Signals & Slots, QThread, Qt SQL, Qt Charts, Qt Network[EB/OL]. https://doc.qt.io/qt-6/",
        "SQLite. Write-Ahead Logging[EB/OL]. https://www.sqlite.org/wal.html",
        "SQLite. Appropriate Uses For SQLite[EB/OL]. https://www.sqlite.org/whentouse.html",
        "OWASP. Password Storage Cheat Sheet[EB/OL]. https://cheatsheetseries.owasp.org/cheatsheets/Password_Storage_Cheat_Sheet.html",
        "本项目源代码仓库[EB/OL]. https://github.com/linfj666/smartdorm",
    ]
    for i, ref in enumerate(refs, 1):
        x = doc.add_paragraph()
        x.paragraph_format.left_indent = Cm(0.65)
        x.paragraph_format.first_line_indent = Cm(-0.65)
        x.paragraph_format.space_after = Pt(3)
        x.paragraph_format.line_spacing = 1.15
        r = x.add_run(f"[{i}] {ref}")
        set_run_font(r, "宋体", "宋体", 9.0, False, DARK)

    # -------------------- appendix A --------------------
    h1(doc, "附录A 运行说明与演示账号")
    p(doc, "运行顺序：① 先启动独立模拟器（Qt Creator 打开 simulator/device_simulator.pro 构建运行，或 build_simulator_release 下的 "
           "device_simulator.exe）；② 再启动主程序 smartdorm.pro；③ admin 登录后点击右上角“▶ 启动模拟”。"
           "模拟器控制台应显示 Listening on 127.0.0.1:45454, devices=30。主程序退出只断开 TCP，模拟器进程仍需手动关闭。"
           "一键 Release 构建见 README 和 scripts/build_release.ps1。", size=9.0)
    table_caption(doc, "表 A-1 演示账号")
    add_table(doc, ["角色", "账号 / 密码", "说明"], [
        ["管理员", "admin / 123456", "全部页面：房间、设备、规则、模拟器、报警中心、历史查询、操作日志等"],
        ["宿管", "manager / 123456", "总览、实时监测、报警中心、历史查询、设置"],
        ["学生", "student1 / 123456", "张同学，绑定 1号楼 101"],
        ["学生", "student2 / 123456", "李同学，绑定 1号楼 102（验证房间隔离）"],
    ], [1.7, 3.3, 11.4], 8.7, True, ["center", "left", "left"])
    p(doc, "源码与文档位置：README.md；docs/通信协议.md；docs/测试记录.md；docs/AI使用记录.md；docs/开发计划.md；"
           "docs/开发计划甘特图.xlsx；docs/视频录制操作流程.md。Release 部署目录：dist/SmartDorm_Release。", size=8.8)

    # -------------------- appendix B --------------------
    h1(doc, "附录B 提交材料与证据路径")
    add_table(doc, ["材料", "路径 / 说明"], [
        ["课程设计报告", "report/ 下的 DOCX 与 PDF（本文件；按老师模板重写）"],
        ["源代码工程", "smartdorm.pro、mainwindow.h/.cpp、worker.h/.cpp、database.h/.cpp、tablemodel.h/.cpp、simulator/、tests/、scripts/"],
        ["可执行程序与依赖", "dist/SmartDorm_Release/：smartdorm.exe、device_simulator.exe、Qt 运行库、platforms/qwindows.dll、sqldrivers/qsqlite.dll"],
        ["通信协议与运行日志", "docs/通信协议.md；通信原始日志 communication.log（主程序运行目录）；模拟器累计电量 simulator_state.json"],
        ["测试与 AI 记录", "docs/测试记录.md；docs/AI使用记录.md；tests/sim_protocol_test.py"],
        ["开发计划", "docs/开发计划.md；docs/开发计划甘特图.xlsx；图 1-1"],
        ["视频", "按 docs/视频录制操作流程.md 自行录制 3–5 分钟 MP4（不包含在仓库内）"],
        ["Git", "https://github.com/linfj666/smartdorm；提交历史为真实记录，详见 3.4"],
    ], [3.8, 12.9], 8.0, True, ["left", "left"])
    p(doc, "声明：本报告的截图、测试数据和通信报文均来自本人项目在 2026-12-31 的实际运行；"
           "截图中姓名均为演示账号姓名。AI 参与情况已在第四章如实说明。", size=8.8)

    out = WORK / "teacher_report_draft.docx" if not pages else REPORT / (REPORT_NAME + ".docx")
    doc.core_properties.title = TITLE + " 课程设计报告"
    doc.core_properties.author = STUDENT
    doc.core_properties.subject = "Qt 应用程序开发课程设计"
    doc.save(str(out))
    WORK.joinpath("teacher_toc_headings.json").write_text(json.dumps(TOC_ENTRIES, ensure_ascii=False, indent=2), encoding="utf-8")
    return out


if __name__ == "__main__":
    pages_path = Path(sys.argv[1]) if len(sys.argv) > 1 else None
    pages = None
    if pages_path and pages_path.exists():
        pages = json.loads(pages_path.read_text(encoding="utf-8"))
    out = build(pages)
    if built_toc != TOC_ENTRIES:
        print("TOC MISMATCH")
        print("missing", [x for x in TOC_ENTRIES if x not in built_toc])
        print("extra", [x for x in built_toc if x not in TOC_ENTRIES])
    else:
        print("TOC matched", len(built_toc))
    print("saved", out, "git_count", git_count())
