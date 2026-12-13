# -*- coding: utf-8 -*-
import os
import re
import shutil
import struct
import zipfile
from copy import deepcopy
from pathlib import Path
from xml.etree import ElementTree as ET


ROOT = Path(__file__).resolve().parents[1]
TEMPLATE = Path(r"C:\Users\Administrator\Desktop\新建文件夹 (2)\2026嵌入式大赛应用赛道作品报告模板(1).docx")
OUT = ROOT / "基于STM32U5的低功耗NFC健康手环_作品报告_初稿.docx"
ASSET_DIR = ROOT / "report_assets"
PICTURE_DIR = ASSET_DIR / "picture"
BODY_SIZE = 24  # 小四，12 pt
TABLE_SIZE = 22
CAPTION_SIZE = 20

NS_W = "http://schemas.openxmlformats.org/wordprocessingml/2006/main"
NS_R = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
NS_WP = "http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing"
NS_A = "http://schemas.openxmlformats.org/drawingml/2006/main"
NS_PIC = "http://schemas.openxmlformats.org/drawingml/2006/picture"
NS_REL = "http://schemas.openxmlformats.org/package/2006/relationships"
NS_CT = "http://schemas.openxmlformats.org/package/2006/content-types"

ET.register_namespace("w", NS_W)
ET.register_namespace("r", NS_R)
ET.register_namespace("wp", NS_WP)
ET.register_namespace("a", NS_A)
ET.register_namespace("pic", NS_PIC)


def qn(ns, tag):
    return f"{{{ns}}}{tag}"


def w(tag):
    return qn(NS_W, tag)


def attr(ns, tag):
    return qn(ns, tag)


def clean_text(text):
    text = re.sub(r"\s+", " ", text.strip())
    return text


def image_size(path):
    with open(path, "rb") as f:
        head = f.read(32)
        if path.suffix.lower() == ".svg":
            text = path.read_text(encoding="utf-8", errors="ignore")
            m = re.search(r'<svg[^>]*\bwidth="([0-9.]+)"[^>]*\bheight="([0-9.]+)"', text)
            if m:
                return int(float(m.group(1))), int(float(m.group(2)))
            m = re.search(r'<svg[^>]*\bviewBox="[^"]*\s+([0-9.]+)\s+([0-9.]+)"', text)
            if m:
                return int(float(m.group(1))), int(float(m.group(2)))
            return 1200, 700
        if head[:8] == b"\x89PNG\r\n\x1a\n":
            return struct.unpack(">II", head[16:24])
        if head[:2] == b"\xff\xd8":
            f.seek(2)
            while True:
                marker_start = f.read(1)
                if not marker_start:
                    break
                if marker_start != b"\xff":
                    continue
                marker = f.read(1)
                while marker == b"\xff":
                    marker = f.read(1)
                if marker in [b"\xc0", b"\xc1", b"\xc2", b"\xc3", b"\xc5", b"\xc6", b"\xc7", b"\xc9", b"\xca", b"\xcb", b"\xcd", b"\xce", b"\xcf"]:
                    length = struct.unpack(">H", f.read(2))[0]
                    data = f.read(length - 2)
                    h, w_ = struct.unpack(">HH", data[1:5])
                    return w_, h
                else:
                    length_data = f.read(2)
                    if len(length_data) != 2:
                        break
                    length = struct.unpack(">H", length_data)[0]
                    f.seek(length - 2, 1)
    return 1000, 700


def element(tag, text=None, **attrs):
    el = ET.Element(tag, attrs)
    if text is not None:
        el.text = text
    return el


def run(text, bold=False, size=BODY_SIZE, color=None, font="宋体"):
    r = element(w("r"))
    rp = ET.SubElement(r, w("rPr"))
    fonts = ET.SubElement(rp, w("rFonts"))
    fonts.set(w("ascii"), "Times New Roman")
    fonts.set(w("hAnsi"), "Times New Roman")
    fonts.set(w("eastAsia"), font)
    if bold:
        ET.SubElement(rp, w("b"))
        ET.SubElement(rp, w("bCs"))
    if color:
        ET.SubElement(rp, w("color")).set(w("val"), color)
    ET.SubElement(rp, w("sz")).set(w("val"), str(size))
    ET.SubElement(rp, w("szCs")).set(w("val"), str(size))
    t = ET.SubElement(r, w("t"))
    if text.startswith(" ") or text.endswith(" "):
        t.set(qn("http://www.w3.org/XML/1998/namespace", "space"), "preserve")
    t.text = text
    return r


def paragraph(text="", style=None, bold=False, size=BODY_SIZE, align=None, first_line=True, color=None):
    p = element(w("p"))
    pp = ET.SubElement(p, w("pPr"))
    if style:
        ET.SubElement(pp, w("pStyle")).set(w("val"), style)
    if align:
        ET.SubElement(pp, w("jc")).set(w("val"), align)
    if first_line and text and style not in ["Title", "Heading1", "Heading2", "Heading3"]:
        ind = ET.SubElement(pp, w("ind"))
        ind.set(w("firstLineChars"), "200")
        ind.set(w("firstLine"), "420")
    spacing = ET.SubElement(pp, w("spacing"))
    spacing.set(w("line"), "360")
    spacing.set(w("lineRule"), "auto")
    p.append(run(text, bold=bold, size=size, color=color))
    return p


def heading(text, level=1):
    size = {1: 32, 2: 28, 3: 24}.get(level, 22)
    p = paragraph(text, style=f"Heading{level}", bold=True, size=size, first_line=False)
    pp = p.find(w("pPr"))
    if level == 1:
        ET.SubElement(pp, w("keepNext"))
    return p


def page_break():
    p = element(w("p"))
    r = ET.SubElement(p, w("r"))
    ET.SubElement(r, w("br")).set(w("type"), "page")
    return p


def bullet(text):
    return paragraph("• " + text, first_line=False)


def table(rows, widths=None):
    tbl = element(w("tbl"))
    tbl_pr = ET.SubElement(tbl, w("tblPr"))
    borders = ET.SubElement(tbl_pr, w("tblBorders"))
    for b in ["top", "left", "bottom", "right", "insideH", "insideV"]:
        border = ET.SubElement(borders, w(b))
        border.set(w("val"), "single")
        border.set(w("sz"), "6")
        border.set(w("space"), "0")
        border.set(w("color"), "666666")
    ET.SubElement(tbl_pr, w("tblW")).set(w("type"), "pct")
    tbl_pr.find(w("tblW")).set(w("w"), "5000")
    for ri, row in enumerate(rows):
        tr = ET.SubElement(tbl, w("tr"))
        for ci, cell in enumerate(row):
            tc = ET.SubElement(tr, w("tc"))
            tcp = ET.SubElement(tc, w("tcPr"))
            if widths and ci < len(widths):
                ET.SubElement(tcp, w("tcW")).set(w("w"), str(widths[ci]))
                tcp.find(w("tcW")).set(w("type"), "dxa")
            shading = None
            if ri == 0:
                shading = ET.SubElement(tcp, w("shd"))
                shading.set(w("fill"), "D9EAF7")
            tc.append(paragraph(str(cell), bold=(ri == 0), first_line=False, size=TABLE_SIZE))
    return tbl


def image_paragraph(rel_id, name, width_px, height_px, max_width_emu=4300000):
    ratio = height_px / width_px if width_px else 0.7
    cx = max_width_emu
    cy = int(cx * ratio)
    p = element(w("p"))
    pp = ET.SubElement(p, w("pPr"))
    ET.SubElement(pp, w("jc")).set(w("val"), "center")
    r = ET.SubElement(p, w("r"))
    drawing = ET.SubElement(r, w("drawing"))
    inline = ET.SubElement(drawing, qn(NS_WP, "inline"))
    extent = ET.SubElement(inline, qn(NS_WP, "extent"))
    extent.set("cx", str(cx))
    extent.set("cy", str(cy))
    effect = ET.SubElement(inline, qn(NS_WP, "effectExtent"))
    for key in ["l", "t", "r", "b"]:
        effect.set(key, "0")
    doc_pr = ET.SubElement(inline, qn(NS_WP, "docPr"))
    doc_pr.set("id", re.sub(r"\D", "", rel_id) or "1")
    doc_pr.set("name", name)
    c_nv = ET.SubElement(inline, qn(NS_WP, "cNvGraphicFramePr"))
    ET.SubElement(c_nv, qn(NS_A, "graphicFrameLocks")).set("noChangeAspect", "1")
    graphic = ET.SubElement(inline, qn(NS_A, "graphic"))
    graphic_data = ET.SubElement(graphic, qn(NS_A, "graphicData"))
    graphic_data.set("uri", NS_PIC)
    pic = ET.SubElement(graphic_data, qn(NS_PIC, "pic"))
    nv_pic = ET.SubElement(pic, qn(NS_PIC, "nvPicPr"))
    c_nv_pr = ET.SubElement(nv_pic, qn(NS_PIC, "cNvPr"))
    c_nv_pr.set("id", "0")
    c_nv_pr.set("name", name)
    ET.SubElement(nv_pic, qn(NS_PIC, "cNvPicPr"))
    blip_fill = ET.SubElement(pic, qn(NS_PIC, "blipFill"))
    blip = ET.SubElement(blip_fill, qn(NS_A, "blip"))
    blip.set(qn(NS_R, "embed"), rel_id)
    stretch = ET.SubElement(blip_fill, qn(NS_A, "stretch"))
    ET.SubElement(stretch, qn(NS_A, "fillRect"))
    sp_pr = ET.SubElement(pic, qn(NS_PIC, "spPr"))
    xfrm = ET.SubElement(sp_pr, qn(NS_A, "xfrm"))
    off = ET.SubElement(xfrm, qn(NS_A, "off"))
    off.set("x", "0")
    off.set("y", "0")
    ext = ET.SubElement(xfrm, qn(NS_A, "ext"))
    ext.set("cx", str(cx))
    ext.set("cy", str(cy))
    prst = ET.SubElement(sp_pr, qn(NS_A, "prstGeom"))
    prst.set("prst", "rect")
    ET.SubElement(prst, qn(NS_A, "avLst"))
    return p


def figure_table(figs):
    tbl = element(w("tbl"))
    tbl_pr = ET.SubElement(tbl, w("tblPr"))
    ET.SubElement(tbl_pr, w("tblW")).set(w("type"), "pct")
    tbl_pr.find(w("tblW")).set(w("w"), "5000")
    tr = ET.SubElement(tbl, w("tr"))
    for info, caption in figs:
        tc = ET.SubElement(tr, w("tc"))
        tcp = ET.SubElement(tc, w("tcPr"))
        ET.SubElement(tcp, w("tcW")).set(w("w"), "4700")
        tcp.find(w("tcW")).set(w("type"), "dxa")
        tc.append(image_paragraph(info["rid"], info["name"], info["width"], info["height"], max_width_emu=2350000))
        tc.append(paragraph(caption, align="center", size=CAPTION_SIZE, first_line=False))
    return tbl


def rels_root_from_template(z):
    root = ET.fromstring(z.read("word/_rels/document.xml.rels"))
    existing = [int(r.get("Id")[3:]) for r in root if r.get("Id", "").startswith("rId") and r.get("Id")[3:].isdigit()]
    return root, (max(existing) if existing else 0)


def add_rel(rel_root, rid, target, rel_type):
    rel = ET.SubElement(rel_root, qn(NS_REL, "Relationship"))
    rel.set("Id", rid)
    rel.set("Type", rel_type)
    rel.set("Target", target)


def write_svg(path, width, height, body):
    path.parent.mkdir(parents=True, exist_ok=True)
    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 {width} {height}">
<defs>
  <style>
    .title{{font-family:"Microsoft YaHei",Arial,sans-serif;font-size:46px;font-weight:700;fill:#0b2e6b}}
    .h{{font-family:"Microsoft YaHei",Arial,sans-serif;font-size:36px;font-weight:700;fill:#15325f}}
    .t{{font-family:"Microsoft YaHei",Arial,sans-serif;font-size:26px;font-weight:400;fill:#16324f}}
    .s{{font-family:"Microsoft YaHei",Arial,sans-serif;font-size:26px;font-weight:400;fill:#456}}
    .box{{fill:#f8fbff;stroke:#1d65b7;stroke-width:2;rx:14;ry:14}}
    .core{{fill:#eaf5ff;stroke:#0b4ca3;stroke-width:3;rx:18;ry:18}}
    .green{{fill:#f4fff6;stroke:#238a3b;stroke-width:2;rx:14;ry:14}}
    .orange{{fill:#fff8ed;stroke:#c07100;stroke-width:2;rx:14;ry:14}}
    .purple{{fill:#fbf6ff;stroke:#7a3fb1;stroke-width:2;rx:14;ry:14}}
    .line{{stroke:#1d65b7;stroke-width:3;fill:none;marker-end:url(#arrow)}}
    .dash{{stroke:#1d65b7;stroke-width:2;fill:none;stroke-dasharray:7 5;marker-end:url(#arrow)}}
    .sig{{font-family:"Microsoft YaHei",Arial,sans-serif;font-size:24px;font-weight:700;fill:#0b4ca3}}
  </style>
  <marker id="arrow" markerWidth="10" markerHeight="8" refX="9" refY="4" orient="auto" markerUnits="strokeWidth">
    <path d="M0,0 L10,4 L0,8 z" fill="#1d65b7"/>
  </marker>
</defs>
{body}
</svg>'''
    path.write_text(svg, encoding="utf-8")


def box(x, y, w_, h, title, lines=(), cls="box"):
    txt = [f'<rect class="{cls}" x="{x}" y="{y}" width="{w_}" height="{h}"/>',
           f'<text class="h" x="{x + 20}" y="{y + 44}" font-family="Microsoft YaHei, Arial, sans-serif" font-size="36" font-weight="700" fill="#15325f">{title}</text>']
    yy = y + 78
    for line in lines:
        txt.append(f'<text class="t" x="{x + 20}" y="{yy}" font-family="Microsoft YaHei, Arial, sans-serif" font-size="26" fill="#16324f">{line}</text>')
        yy += 34
    return "\n".join(txt)


def flow_node(x, y, w_, h, title, desc="", cls="box"):
    lines = [f'<rect class="{cls}" x="{x}" y="{y}" width="{w_}" height="{h}"/>',
             f'<text class="h" x="{x + 20}" y="{y + 42}" font-family="Microsoft YaHei, Arial, sans-serif" font-size="36" font-weight="700" fill="#15325f">{title}</text>']
    if desc:
        parts = desc.split("|")
        yy = y + 76
        for part in parts:
            lines.append(f'<text class="s" x="{x + 20}" y="{yy}" font-family="Microsoft YaHei, Arial, sans-serif" font-size="26" fill="#456">{part}</text>')
            yy += 34
    return "\n".join(lines)


def arrow(x1, y1, x2, y2, label="", dashed=False):
    cls = "dash" if dashed else "line"
    midx = (x1 + x2) / 2
    midy = (y1 + y2) / 2 - 8
    text = f'<text class="sig" x="{midx}" y="{midy}" text-anchor="middle" font-family="Microsoft YaHei, Arial, sans-serif" font-size="24" font-weight="700" fill="#0b4ca3">{label}</text>' if label else ""
    return f'<path class="{cls}" d="M{x1},{y1} L{x2},{y2}"/>{text}'


def generate_report_svgs():
    ASSET_DIR.mkdir(parents=True, exist_ok=True)
    write_svg(
        ASSET_DIR / "application_scenarios.svg",
        1280,
        540,
        '''
<rect x="35" y="35" width="1210" height="470" rx="28" fill="#f7fbff" stroke="#cfe1f7" stroke-width="3"/>
<text x="430" y="88" font-family="Microsoft YaHei, Arial, sans-serif" font-size="44" font-weight="700" fill="#0b2e6b">典型应用场景</text>
<text x="375" y="128" font-family="Microsoft YaHei, Arial, sans-serif" font-size="23" fill="#45627d">低功耗健康记录 · NFC 近场档案 · 本地 SOS 提醒</text>

<rect x="75" y="170" width="260" height="260" rx="22" fill="#eef7ff" stroke="#2f7dd3" stroke-width="3"/>
<circle cx="155" cy="245" r="35" fill="#d9ebff" stroke="#2f7dd3" stroke-width="4"/>
<path d="M155 285 C118 300 105 335 105 382 L205 382 C205 335 192 300 155 285 Z" fill="#d9ebff" stroke="#2f7dd3" stroke-width="4"/>
<path d="M215 250 L255 250 L255 295 L275 295" fill="none" stroke="#12a884" stroke-width="8" stroke-linecap="round"/>
<circle cx="288" cy="295" r="16" fill="#12a884"/>
<text x="105" y="465" font-family="Microsoft YaHei, Arial, sans-serif" font-size="30" font-weight="700" fill="#15325f">老人看护</text>
<text x="94" y="402" font-family="Microsoft YaHei, Arial, sans-serif" font-size="23" fill="#496070">异常状态及时提醒</text>

<rect x="370" y="170" width="260" height="260" rx="22" fill="#f0fff8" stroke="#12a884" stroke-width="3"/>
<rect x="430" y="230" width="72" height="120" rx="18" fill="#ffffff" stroke="#12a884" stroke-width="5"/>
<circle cx="466" cy="331" r="8" fill="#12a884"/>
<rect x="530" y="230" width="56" height="84" rx="10" fill="#e4fff3" stroke="#12a884" stroke-width="5"/>
<path d="M512 252 C538 270 538 300 512 318" fill="none" stroke="#12a884" stroke-width="8" stroke-linecap="round"/>
<path d="M500 270 C513 282 513 294 500 306" fill="none" stroke="#12a884" stroke-width="6" stroke-linecap="round"/>
<text x="416" y="465" font-family="Microsoft YaHei, Arial, sans-serif" font-size="30" font-weight="700" fill="#15325f">NFC 档案</text>
<text x="404" y="402" font-family="Microsoft YaHei, Arial, sans-serif" font-size="23" fill="#496070">贴近即读，无需 App</text>

<rect x="665" y="170" width="260" height="260" rx="22" fill="#fffaf0" stroke="#e29a1d" stroke-width="3"/>
<rect x="720" y="225" width="150" height="130" rx="16" fill="#ffffff" stroke="#e29a1d" stroke-width="5"/>
<path d="M748 310 L770 285 L795 300 L825 265 L850 285" fill="none" stroke="#12a884" stroke-width="8" stroke-linecap="round" stroke-linejoin="round"/>
<path d="M738 260 L854 260 M738 285 L760 285 M825 285 L854 285" stroke="#e29a1d" stroke-width="5" stroke-linecap="round"/>
<text x="704" y="465" font-family="Microsoft YaHei, Arial, sans-serif" font-size="30" font-weight="700" fill="#15325f">社区健康记录</text>
<text x="697" y="402" font-family="Microsoft YaHei, Arial, sans-serif" font-size="23" fill="#496070">历史趋势与档案导出</text>

<rect x="960" y="170" width="260" height="260" rx="22" fill="#f6f1ff" stroke="#8c5bd6" stroke-width="3"/>
<circle cx="1040" cy="250" r="28" fill="#efe6ff" stroke="#8c5bd6" stroke-width="5"/>
<path d="M1040 282 L1025 335 M1040 282 L1060 335 M1032 300 L995 315 M1048 300 L1088 312" fill="none" stroke="#8c5bd6" stroke-width="8" stroke-linecap="round"/>
<path d="M1110 360 C1136 340 1142 308 1130 280 C1118 252 1135 235 1165 225" fill="none" stroke="#12a884" stroke-width="8" stroke-linecap="round"/>
<text x="1000" y="465" font-family="Microsoft YaHei, Arial, sans-serif" font-size="30" font-weight="700" fill="#15325f">户外运动</text>
<text x="985" y="402" font-family="Microsoft YaHei, Arial, sans-serif" font-size="23" fill="#496070">计步、心率与环境观察</text>
''',
    )
    write_svg(
        ASSET_DIR / "hardware_signal_diagram.svg",
        1280,
        840,
        f'''
<text class="title" x="640" y="62" text-anchor="middle" font-family="Microsoft YaHei, Arial, sans-serif" font-size="46" font-weight="700" fill="#0b2e6b">硬件模块信号连接图</text>
{box(445, 315, 390, 180, "STM32U5A5", ["主控 / STOP2"], "core")}
{box(55, 140, 315, 135, "LSM6DSO", ["运动 / 唤醒"])}
{box(910, 140, 320, 135, "MAX30105", ["PPG / 心率"])}
{box(55, 365, 315, 125, "DHT11", ["温湿度"])}
{box(900, 365, 330, 125, "GC9A01", ["圆屏显示"])}
{box(55, 615, 315, 125, "ST25DV64KC", ["NFC 档案"], "purple")}
{box(900, 615, 330, 125, "蜂鸣器/按键", ["SOS 交互"], "orange")}
{box(445, 95, 390, 135, "电源模块", ["锂电池 / 充电 / 升压"], "green")}
{arrow(330,200,470,355,"I2C1")}
{arrow(940,200,810,355,"I2C2")}
{arrow(330,417,470,395,"PA0 DATA")}
{arrow(930,417,810,395,"SPI1")}
{arrow(330,667,470,452,"NFC")}
{arrow(930,667,810,452,"PWM/KEY")}
{arrow(640,222,640,315,"5V/3.3V")}
''',
    )
    write_svg(
        ASSET_DIR / "software_architecture.svg",
        1280,
        720,
        f'''
<text class="title" x="355" y="56" font-family="Microsoft YaHei, Arial, sans-serif" font-size="46" font-weight="700" fill="#0b2e6b">软件总体结构与数据流</text>
{box(445, 70, 390, 130, "main()", ["主循环调度"], "core")}
{box(55, 250, 315, 135, "底层驱动", ["I2C / SPI / GPIO"])}
{box(445, 250, 390, 135, "HealthData", ["数据中心"], "green")}
{box(905, 250, 325, 135, "输出层", ["屏幕 / NFC / 网页"])}
{box(55, 500, 315, 125, "传感器", ["IMU / PPG / DHT"])}
{box(445, 500, 390, 125, "事件功耗", ["按键 / SOS / STOP2"], "orange")}
{box(905, 500, 325, 125, "手机端", ["NFC 浏览器"], "purple")}
{arrow(600,190,600,250,"写入/读取")}
{arrow(330,310,470,310,"采样值")}
{arrow(810,310,940,310,"显示/发布")}
{arrow(200,500,200,375,"I2C/SPI/GPIO")}
{arrow(640,500,640,375,"事件标志/状态")}
{arrow(1070,375,1070,500,"NFC URL", True)}
''',
    )
    write_svg(
        ASSET_DIR / "main_flow.svg",
        1100,
        760,
        f'''
<text class="title" x="355" y="58" font-family="Microsoft YaHei, Arial, sans-serif" font-size="46" font-weight="700" fill="#0b2e6b">主程序运行流程图</text>
{flow_node(370, 80, 360, 105, "初始化", "Clock / GPIO / I2C")}
{flow_node(370, 215, 360, 105, "外设自检", "IMU / PPG / NFC")}
{flow_node(370, 350, 360, 105, "主循环", "tick / 中断标志")}
{flow_node(45, 520, 300, 115, "采样", "IMU / PPG / DHT")}
{flow_node(400, 520, 300, 115, "数据更新", "HealthData", "green")}
{flow_node(755, 520, 300, 115, "输出", "屏幕 / NFC / 串口")}
{flow_node(400, 660, 300, 85, "低功耗", "SOS / STOP2", "orange")}
{arrow(550,185,550,215)}
{arrow(550,320,550,350)}
{arrow(430,455,195,520)}
{arrow(345,575,400,575)}
{arrow(700,575,755,575)}
{arrow(905,635,550,660)}
{arrow(400,700,195,635,"", True)}
{arrow(550,660,550,455)}
''',
    )
    write_svg(
        ASSET_DIR / "module_flows.svg",
        1280,
        800,
        f'''
<text class="title" x="385" y="58" font-family="Microsoft YaHei, Arial, sans-serif" font-size="46" font-weight="700" fill="#0b2e6b">关键软件模块流程</text>
<text class="h" x="60" y="115" font-family="Microsoft YaHei, Arial, sans-serif" font-size="36" font-weight="700" fill="#15325f">A. PPG</text>
{flow_node(45, 140, 350, 90, "Init", "配置 MAX30105")}
{flow_node(45, 265, 350, 90, "ReadSample", "读取 PPG")}
{flow_node(45, 390, 350, 105, "Process", "心率 / 可信度")}
{flow_node(45, 535, 350, 105, "SetPpg", "写入 HealthData")}
{arrow(220,230,220,265)}
{arrow(220,355,220,390)}
{arrow(220,495,220,535)}
<text class="h" x="485" y="115" font-family="Microsoft YaHei, Arial, sans-serif" font-size="36" font-weight="700" fill="#15325f">B. NFC</text>
{flow_node(465, 140, 350, 90, "Init", "探测标签")}
{flow_node(465, 265, 350, 105, "FormatUrl", "生成 URL")}
{flow_node(465, 410, 350, 105, "PublishUri", "写入 NDEF")}
{flow_node(465, 555, 350, 105, "手机读取", "打开网页")}
{arrow(640,230,640,265)}
{arrow(640,370,640,410)}
{arrow(640,515,640,555)}
<text class="h" x="910" y="115" font-family="Microsoft YaHei, Arial, sans-serif" font-size="36" font-weight="700" fill="#15325f">C. SOS/功耗</text>
{flow_node(885, 140, 350, 90, "Button", "长按检测")}
{flow_node(885, 265, 350, 90, "SOS Set", "屏幕 / 蜂鸣器")}
{flow_node(885, 390, 350, 105, "Power", "熄屏 / 外设")}
{flow_node(885, 535, 350, 105, "STOP2", "低功耗休眠")}
{arrow(1060,230,1060,265)}
{arrow(1060,355,1060,390)}
{arrow(1060,495,1060,535)}
''',
    )


def ensure_content_types(zout):
    ct_root = ET.fromstring(zout.read("[Content_Types].xml"))
    defaults = {(d.get("Extension") or "").lower() for d in ct_root.findall(qn(NS_CT, "Default"))}
    changed = False
    for ext, ctype in [("jpg", "image/jpeg"), ("jpeg", "image/jpeg"), ("png", "image/png"), ("svg", "image/svg+xml")]:
        if ext not in defaults:
            d = ET.SubElement(ct_root, qn(NS_CT, "Default"))
            d.set("Extension", ext)
            d.set("ContentType", ctype)
            changed = True
    if changed:
        return ET.tostring(ct_root, encoding="utf-8", xml_declaration=True)
    return None


def build_document(sect_pr, image_rel_map):
    doc = element(w("document"))
    body = ET.SubElement(doc, w("body"))

    def add(x):
        body.append(x)

    title = "基于 STM32U5 的低功耗 NFC 健康手环"
    add(paragraph("作品名称", align="center", bold=True, size=30, first_line=False))
    add(paragraph(title, align="center", bold=True, size=36, first_line=False, color="0B2E6B"))
    add(paragraph("2026 嵌入式大赛应用赛道作品报告（初稿）", align="center", size=24, first_line=False))
    add(paragraph("说明：本文不填写任何涉及学校名称和指导教师的信息；心率、血氧等数据用于作品功能验证和趋势展示，不作为医疗诊断依据。", align="center", size=20, first_line=False))
    add(page_break())

    add(heading("摘要", 1))
    add(paragraph("本作品设计并实现了一套面向老人看护和日常健康记录场景的低功耗健康手环原型系统。系统以 NUCLEO-U5A5ZJ-Q 开发板上的 STM32U5A5 为主控，结合 LSM6DSO 六轴惯性传感器、MAX30105 PPG 光学传感器、DHT11 温湿度传感器、ST25DV64KC NFC 动态标签、GC9A01 圆形彩屏和蜂鸣器模块，实现运动状态识别、计步、心率与演示级血氧显示、环境温湿度采集、SOS 求助提醒、NFC 无 App 健康档案读取和低功耗休眠唤醒等功能。"))
    add(paragraph("作品的设计重点不是简单堆叠传感器，而是把“本地可读、近场可查、异常可提醒、平时低功耗”几个需求放在同一条使用链路中。手环端通过 240×240 圆形彩屏提供中文菜单和 7 个功能页面，用户可用 USER 键完成单击选择、双击进入或返回、长按触发 SOS。手机端通过 NFC 读取动态 URL，无需安装专用 App，即可在浏览器中查看个人健康档案、传感器状态、历史记录、趋势图以及 FHIR JSON/CSV 导出内容。"))
    add(paragraph("在低功耗方面，系统在屏幕熄灭后关闭背光并使显示控制器进入 sleep，暂停 LVGL 刷新，关闭 MAX30105 光学采样，降低 LSM6DSO 采样频率并关闭陀螺仪，同时进入 STOP2 低功耗模式。实测屏幕亮起工作电流约 12.7 mA，屏幕熄灭后低功耗电流约 0.07 mA，NFC 读取距离约 2-4 cm。整体结果表明，该原型能够较好地展示 STM32U5 在可穿戴健康终端中的低功耗能力，也为老人看护、户外运动和社区健康档案读取提供了一个轻量化实现思路。"))
    add(page_break())

    add(heading("第一部分  作品概述", 1))
    add(heading("功能与特性", 2))
    add(paragraph("本作品是一套基于 STM32U5A5 的低功耗 NFC 健康手环原型。系统集成 LSM6DSO 运动传感器、MAX30105 PPG 传感器、DHT11 温湿度传感器、ST25DV64KC 动态 NFC 标签、GC9A01 圆形彩屏和蜂鸣器，实现计步、运动状态、心率与演示级血氧、环境温湿度、中文圆屏菜单、SOS 求助、NFC 健康档案读取和 STOP2 低功耗休眠。用户通过 USER 键完成页面选择、进入、返回和 SOS 触发；手机贴近 NFC 标签即可打开健康档案网页，无需安装专用 App。"))
    add_figure(add, image_rel_map, "hardware_annotated", "图 1  健康手环原型实物及主要模块标注")

    add(heading("应用领域", 2))
    add(paragraph("作品可用于老人居家看护、社区健康记录、户外跑步运动和低功耗可穿戴教学等场景。在老人看护中，佩戴者不需要主动操作手机，家属或护理人员只需将手机靠近手环 NFC 区域，即可查看心率、环境、运动、SOS 状态和历史记录，适合日常巡检与突发情况确认。在跑步和户外活动中，设备可本地记录步数、运动状态、心率趋势和环境温湿度，圆屏即时显示，运动结束后通过 NFC 快速打开网页档案。该方案无需专用 App，交互门槛低，适合原型演示、社区健康服务和可穿戴低功耗技术验证。"))
    add_figure_grid(add, image_rel_map, [
        ("application_scenarios", "图 2(a)  老人看护与 NFC 健康档案读取"),
        ("application_running", "图 2(b)  户外跑步与运动健康监测"),
    ])

    add(heading("主要技术特点", 2))
    add(bullet("多传感器融合：同时采集 IMU、PPG、温湿度、按键和电源状态，并统一封装为健康数据快照。"))
    add(bullet("动态 NFC 档案：通过 ST25DV64KC 将实时健康数据编码进 URL 参数，使手机浏览器可以直接展示设备状态。"))
    add(bullet("中文圆屏交互：GC9A01 圆形屏搭配 LVGL，实现中文菜单、状态卡片、趋势页和 SOS 页面。"))
    add(bullet("分级低功耗：屏幕、PPG、IMU、LVGL 刷新和 MCU STOP2 协同控制，减少待机电流。"))
    add(bullet("SOS 双端联动：手环本地声光提醒与 NFC 网页红色告警同步，增强老人看护场景中的可识别性。"))
    add(bullet("开放式网页记录：手机端页面使用浏览器本地存储保存历史记录，并支持 FHIR JSON 和 CSV 导出。"))

    add(heading("主要性能指标", 2))
    add(table([
        ["指标", "当前结果/参数", "说明"],
        ["主控平台", "STM32U5A5 / NUCLEO-U5A5ZJ-Q", "Arm Cortex-M33，最高 160 MHz，适合低功耗应用验证"],
        ["显示界面", "240×240 圆形彩屏", "LVGL 中文菜单，7 个功能页面"],
        ["屏幕亮起电流", "约 12.7 mA", "当前原型实测值"],
        ["屏幕熄灭电流", "约 0.07 mA", "STOP2 低功耗状态实测值"],
        ["低功耗降幅", "约 181 倍", "按 12.7/0.07 计算"],
        ["NFC 读取距离", "约 2-4 cm", "手机近场读取健康档案 URL"],
        ["SOS 触发", "USER 键长按 3 s", "屏幕锁定、蜂鸣器提示、网页同步"],
        ["网页记录", "最近 12 条趋势 + 历史表格", "支持 FHIR JSON/CSV 导出"],
    ], widths=[2500, 2600, 4200]))

    add(heading("主要创新点", 2))
    add(bullet("NFC 代替 App 入口：动态写入健康 URL，手机贴近即可读档案。"))
    add(bullet("低功耗闭环：熄屏同步关闭背光、LVGL、PPG 并进入 STOP2，实测约 0.07 mA。"))
    add(bullet("SOS 双端同步：长按 USER 后手环声屏告警，网页端同步红色求助状态。"))
    add(bullet("数据闭环：圆屏实时显示，网页保存历史，并支持 FHIR JSON/CSV 导出。"))

    add(heading("设计流程", 2))
    add(paragraph("设计流程分为需求分析、硬件选型、底层驱动、数据融合、界面设计、NFC 网页、低功耗优化和实物验证八个阶段。首先确定老人看护和低功耗健康记录需求，再选择 STM32U5A5 作为主控平台；随后完成 LSM6DSO、MAX30105、DHT11、ST25DV64KC、GC9A01 和蜂鸣器的硬件连接；软件上逐步完成 I2C、SPI、GPIO、RTC、TIM 等底层调试，再将传感器数据统一封装到健康数据结构中；最后完成 LVGL 中文 UI、NFC 健康档案页面、SOS 联动和 STOP2 低功耗测试。"))
    add(page_break())

    add(heading("第二部分  系统组成及功能说明", 1))
    add(heading("整体介绍", 2))
    add(paragraph("系统总体结构如图 3 所示，整机以 NUCLEO-U5A5ZJ-Q 开发板上的 STM32U5A5 为控制核心，围绕“低功耗采集、本地显示、NFC 近场读取和 SOS 求助”四条功能链路展开。运动、心率、温湿度和按键状态由传感器与交互模块采集后进入主控，主控再统一完成数据封装、状态判断、页面刷新、NFC 发布和低功耗切换。"))
    add(paragraph("硬件连接上，LSM6DSO 与 ST25DV64KC 共用 I2C1，MAX30105 使用 I2C2，GC9A01 圆形彩屏由 SPI1 与 GPIO 驱动，DHT11 使用 PA0 单总线采集，蜂鸣器由 PA3/TIM2 PWM 输出提示音。电源侧由 3.7 V 锂电池、TP4056 充电管理和 MT3608 升压模块组成，开发板板载 3.3 V 再为外设供电。手机端无需专用 App，通过 NFC 读取健康档案 URL 后在浏览器中展示实时状态、历史记录和 SOS 信息。"))
    add_figure(add, image_rel_map, "block_diagram", "图 3  STM32U5 健康手环系统框图")

    add(heading("硬件系统介绍", 2))
    add(heading("2.2.1 硬件整体介绍", 3))
    add(paragraph("硬件系统由主控单元、传感器单元、显示交互单元、NFC 通信单元、SOS 提示单元和电源管理单元组成。主控 STM32U5A5 属于 ST STM32U5 超低功耗系列，采用 Arm Cortex-M33 内核，适合在保持较强计算能力的同时进行低功耗控制。开发板 NUCLEO-U5A5ZJ-Q 提供 ST-LINK 调试、Arduino/扩展接口和较完整的外设引脚，便于原型阶段快速接线和验证。"))
    add(heading("2.2.2 机械设计介绍", 3))
    add(paragraph("当前作品为功能验证原型，采用洞洞板与杜邦线连接，圆形彩屏位于正面中央，DHT11、MAX30105、LSM6DSO、ST25DV64KC、蜂鸣器等模块分布在屏幕周边，便于现场展示和单独调试。锂电池、充电板和升压板外置连接，方便测量工作电流并观察不同供电状态。后续若进入产品化，可将主控、传感器和 NFC 天线整合至定制 PCB，并增加腕带外壳、贴肤窗口和防护结构。"))
    add_figure(add, image_rel_map, "hardware_signal", "图 4  本作品硬件模块信号连接图")
    add(heading("2.2.3 电路各模块介绍", 3))
    add(paragraph("由于当前作品处于原型验证阶段，尚未形成完整 SCH/PCB 文件，本节采用“系统信号连接图 + 关键输入输出表”的方式说明电路设计。图中将主控、电源、传感器、显示、NFC 和提示模块按实际接线关系展开，标出了 I2C、SPI、GPIO、EXTI 和 PWM 等关键线。后续若完成 PCB，可直接把本图替换为 SCH 原理图和 PCB 版图截图。"))
    add(paragraph("图 4 同时作为本节的电路模块设计图使用，重点说明原型阶段各模块之间的关键输入输出线。"))
    add(paragraph("主控与总线设计：STM32U5A5 负责传感器采集、状态判断、低功耗切换、显示刷新、NFC 写入和 SOS 控制。系统使用 I2C1 连接 LSM6DSO 与 ST25DV64KC，使用 I2C2 连接 MAX30105，使用 SPI1 驱动 GC9A01 圆屏；PA1 接 LSM6DSO INT1，PC2 接 MAX30105 中断，PA0 接 DHT11 数据线，PA3/TIM2 输出蜂鸣器 PWM。"))
    add(paragraph("电源设计：3.7 V 锂电池经 TP4056 完成单节锂电充电管理，MT3608 升压至 5 V 后给开发板供电，开发板板载 3.3 V 再供给传感器与逻辑接口。该设计方便原型阶段测量整机电流；实测亮屏约 12.7 mA，灭屏 STOP2 状态约 0.07 mA。"))
    add(paragraph("传感器与执行模块设计：LSM6DSO 输入为 I2C 配置和运动状态，输出为三轴加速度、三轴角速度和唤醒中断；MAX30105 输入为 LED 配置和采样控制，输出 red/ir/green PPG FIFO 数据和数据就绪中断；DHT11 输出温湿度数字帧；ST25DV64KC 输入为 MCU 写入的 NDEF URI，输出为手机 NFC 侧读取的健康档案链接；GC9A01 输入为 SPI 像素数据和控制线，输出为本地中文 UI；蜂鸣器输入为 TIM2 PWM，输出 SOS 提示音。"))
    add(table([
        ["模块", "接口/引脚", "主要用途", "参数说明"],
        ["STM32U5A5", "I2C/SPI/GPIO/RTC/TIM", "主控与低功耗调度", "Cortex-M33，最高 160 MHz，支持 STOP 低功耗模式"],
        ["LSM6DSO", "I2C1 + PA1 INT", "运动识别、计步、唤醒", "±2~±16 g，±125~±2000 dps"],
        ["MAX30105", "I2C2 + PC2 INT", "PPG 心率/血氧趋势", "红光/红外/绿光 LED，内置 FIFO"],
        ["DHT11", "PA0 单总线", "环境温湿度", "0~50 ℃，20~90%RH"],
        ["ST25DV64KC", "I2C1 + NFC 射频", "动态健康档案 URL", "64 Kbit，NFC Type 5 Tag"],
        ["GC9A01", "SPI1 + GPIO", "圆形中文 UI", "240×240 RGB 圆屏"],
        ["蜂鸣器", "PA3 / TIM2 PWM", "SOS 提示音", "PWM 控制，占空比可调"],
    ], widths=[1900, 2100, 2300, 3300]))

    add(heading("软件系统介绍", 2))
    add(heading("2.3.1 软件整体介绍", 3))
    add(paragraph("软件采用 STM32 HAL 裸机工程结构，核心逻辑集中在 main.c 和各应用模块中。工程中包含 health_data、dht11_app、gc9a01_display、lsm6dso_app、lvgl_port、max30105_app、nfc_health_app 等模块。主循环周期性处理传感器采样、页面刷新、NFC 发布、低功耗调度和按键事件；中断只设置事件标志，具体处理放在主循环中完成，降低中断内逻辑复杂度。"))
    add(paragraph("显示层基于 LVGL，使用自定义中文字体文件支持菜单和页面文字。网页端为静态 HTML 页面，解析 URL 参数后展示健康档案，使用浏览器 localStorage 保存历史记录，并支持 FHIR JSON/CSV 导出。"))
    add_figure(add, image_rel_map, "software_architecture", "图 5  软件总体结构与数据流")
    add_figure_grid(add, image_rel_map, [
        ("screen_menu", "图 6  圆屏中文功能菜单"),
        ("screen_home", "图 7  健康主页显示步数、心率和环境数据"),
    ])
    add(heading("2.3.2 软件各模块介绍", 3))
    add(paragraph("主流程由 main() 统一调度：初始化时完成系统时钟、GPIO、I2C、SPI、RTC、USART、LVGL 和传感器自检；运行时按 tick 周期采样 IMU、PPG 和 DHT11，消费按键/RTC/传感器中断标志，更新 HealthData_t，再根据页面状态刷新 LVGL、发布 NFC URL、打印串口摘要，并在屏幕空闲后进入低功耗状态。"))
    add_figure(add, image_rel_map, "main_flow", "图 8  主程序运行流程图")
    add(table([
        ["模块", "主要函数", "关键输入", "关键输出/作用"],
        ["健康数据", "HealthData_Init / Tick / SetMotion / SetPpg / SetHeartRate / SetEnvironment / FormatNfcUrl", "steps、motion、PPG、温湿度、sos、power", "HealthData_t 快照、串口摘要、NFC URL"],
        ["运动识别", "LSM6DSO_Init / SetActiveMode / SetScreenOffMode / ReadSample / EnableWakeupInterrupt", "I2C1、WHO_AM_I、加速度/陀螺仪寄存器", "ImuSample_t、运动状态、步数、唤醒中断"],
        ["PPG 心率", "MAX30105_Init / ReadSample / ProcessSample / SetPowerMode / EnableDataReadyInterrupt", "I2C2、red/ir/green FIFO、PC2 中断", "bpm、confidence、finger_present、SpO2 趋势"],
        ["温湿度", "DHT11_Init / Read / WaitWhile", "PA0 单总线时序", "temperature_c、humidity_percent"],
        ["NFC 档案", "NFC_Health_Init / PublishUri / WriteUserMemory", "HealthData_FormatNfcUrl 生成的 URI", "ST25DV64KC NDEF URI、手机网页入口"],
        ["圆屏 UI", "LVGL_PortInit / AppCreate / AppUpdate / AppMenuNext / AppMenuEnter / AppSetSosMode", "HealthData_t、按键事件、页面状态", "中文菜单、健康页、心率页、SOS 页等"],
        ["低功耗/SOS", "user_button_update / sos_mode_set / screen_power_update / low_power_enter_stop / buzzer_update", "USER 键、RTC、IMU/PPG 中断、空闲时间", "STOP2、屏幕开关、蜂鸣器提示、sos=1"],
    ], widths=[1500, 3300, 2400, 3000]))
    add(paragraph("健康数据模块是软件的中心层。HealthData_SetMotion() 写入步数和运动状态，HealthData_SetPpg() 保存 red/ir/green 与手指接触状态，HealthData_SetHeartRate() 保存心率和可信度，HealthData_SetEnvironment() 保存 DHT11 温湿度，HealthData_SetSosMode() 记录求助状态；HealthData_FormatNfcUrl() 最终把这些字段编码为手机端可解析的 URL 参数。"))
    add(paragraph("PPG 模块先由 MAX30105_ReadSample() 读取原始红光、红外和绿光数据，再由 MAX30105_ProcessSample() 做手指接触判断、AC/DC 分量估计、峰值检测、RR 间隔修正和可信度计算。NFC 模块先调用 HealthData_FormatNfcUrl() 生成 URI，再通过 NFC_Health_PublishUri() 写入 ST25DV64KC 用户存储区。SOS 与低功耗模块由 USER 键、屏幕空闲和 RTC/IMU 唤醒共同驱动，核心函数包括 user_button_update()、sos_mode_set()、screen_power_update() 和 low_power_enter_stop()。"))
    add_figure(add, image_rel_map, "module_flows", "图 9  PPG、NFC、SOS 与低功耗关键函数流程")
    add_figure_grid(add, image_rel_map, [
        ("screen_hr", "图 10  心率与 SpO2 趋势显示页面"),
        ("screen_nfc", "图 11  NFC 读取提示页面"),
    ])
    add_figure_grid(add, image_rel_map, [
        ("screen_motion", "图 12  运动与计步页面"),
        ("screen_stopwatch", "图 13  秒表计时页面"),
    ])
    add_figure_grid(add, image_rel_map, [
        ("screen_pay", "图 14  支付二维码页面"),
        ("screen_selftest", "图 15  系统自检页面"),
    ])
    add(page_break())

    add(heading("第三部分  完成情况及性能测试", 1))
    add(heading("整体性能", 2))
    add(paragraph("目前作品已完成从硬件采集到屏幕显示、NFC 网页读取和低功耗休眠的闭环验证。实物照片显示各传感器、显示屏、NFC 标签、蜂鸣器和电源模块均已接入；圆屏照片显示功能菜单、健康主页、心率、运动、环境、NFC、秒表、支付二维码和自检页面可以正常显示；手机端截图显示 NFC 网页可展示健康档案、历史记录、趋势图、标准化档案导出和 SOS 求助页面。"))
    add(table([
        ["项目", "完成情况", "验证方式"],
        ["硬件连接", "已完成", "实物原型和系统框图"],
        ["圆屏 UI", "已完成", "7 个功能页面 + SOS + 自检"],
        ["运动/计步", "已完成基础功能", "LSM6DSO 数据与页面显示"],
        ["心率/血氧趋势", "已完成演示功能", "MAX30105 页面与网页数据"],
        ["温湿度", "已完成", "DHT11 屏幕与网页读数"],
        ["NFC 档案", "已完成", "手机 2-4 cm 近场读取"],
        ["SOS 联动", "已完成", "手环锁定页 + 蜂鸣器 + 网页红色告警"],
        ["低功耗", "已完成测试", "亮屏 12.7 mA，灭屏 0.07 mA"],
    ], widths=[2300, 2800, 4300]))

    add(heading("工程成果", 2))
    add(heading("3.2.1 机械成果", 3))
    add(paragraph("机械成果以功能验证原型为主，采用洞洞板承载显示屏、传感器和 NFC 模块，布局能够清楚展示各功能单元。虽然还未进入外壳和腕带设计阶段，但当前结构便于讲解模块连接、测量电流和替换传感器，适合竞赛演示和实验调试。"))
    add(heading("3.2.2 电路成果", 3))
    add(paragraph("电路成果包括主控、传感器、NFC、显示、蜂鸣器和电源模块的完整接线。I2C1 承载 LSM6DSO 和 ST25DV64KC，I2C2 承载 MAX30105，SPI1 承载 GC9A01。PA1、PC2 和 USER 键作为中断输入，PA3/TIM2 输出 PWM 驱动蜂鸣器。实测 NFC 读取距离 2-4 cm，满足近场读取场景。"))
    add(heading("3.2.3 软件成果", 3))
    add(paragraph("软件成果包括 STM32 固件、LVGL 中文圆屏 UI、NFC 动态写入逻辑和手机网页端。固件可完成传感器采集、状态判断、页面导航、低功耗切换和 SOS 事件处理；网页端可展示个人档案、指标卡片、趋势图、历史表格，并支持 FHIR JSON 和 CSV 导出。"))
    add_figure(add, image_rel_map, "web_desktop", "图 16  电脑端健康档案网页效果")
    add_figure_grid(add, image_rel_map, [
        ("web_health", "图 17  手机端健康档案首页"),
        ("web_device", "图 18  用户与设备状态"),
    ])
    add_figure_grid(add, image_rel_map, [
        ("web_metrics", "图 19  手机端指标卡片"),
        ("web_trend", "图 20  多次测量趋势"),
    ])
    add_figure(add, image_rel_map, "web_history", "图 21  历史记录与标准化导出")

    add(heading("测试成果", 2))
    add(paragraph("测试主要围绕显示、NFC、SOS、低功耗和传感器链路展开。屏幕亮起时，系统保持传感器采集、LVGL 刷新和 NFC 更新，实测工作电流约 12.7 mA；屏幕熄灭进入低功耗状态后，关闭背光和高功耗采样，实测电流约 0.07 mA，低功耗效果明显。"))
    add(paragraph("NFC 测试中，手机贴近 ST25DV64KC 模块约 2-4 cm 可稳定读取健康档案链接。网页会保存每次读取记录，并在历史区显示心率、SOS 状态和可信度等字段。SOS 测试中，长按 USER 键后手环进入 EMERGENCY/SOS 页面，蜂鸣器提示，手机端重新读取 NFC 后显示红色 SOS 求助面板。"))
    add(table([
        ["测试项", "测试结果", "评价"],
        ["亮屏电流", "12.7 mA", "满足原型演示，显示和传感器同时工作"],
        ["灭屏低功耗电流", "0.07 mA", "进入 STOP2 后功耗显著下降"],
        ["NFC 读取距离", "2-4 cm", "符合手机近场读取习惯"],
        ["USER 键交互", "单击/双击/长按均可识别", "满足菜单与 SOS 操作"],
        ["网页历史记录", "可保存多次 NFC 读取", "便于趋势观察"],
        ["系统自检", "IMU/PPG/NFC/DHT/DISPLAY/BUZZER 显示 OK", "便于现场演示前确认状态"],
    ], widths=[2600, 2600, 4200]))
    add_figure_grid(add, image_rel_map, [
        ("screen_sos", "图 22  手环端 SOS 求助锁定页面"),
        ("web_sos", "图 23  手机端 SOS 求助页面"),
    ])
    add(page_break())

    add(heading("第四部分  总结", 1))
    add(heading("可扩展之处", 2))
    add(paragraph("后续可扩展方向主要包括四点：第一，设计专用 PCB 和外壳，将原型从洞洞板连接升级为可佩戴结构；第二，引入更稳定的 PPG 算法和佩戴检测结构，提高心率和血氧测量稳定性；第三，增加 BLE、LoRa 或 Wi-Fi 网关，使 NFC 近场读取之外也能支持远程看护；第四，对网页端加入联系人、定位、紧急电话和数据加密机制，使老人看护场景更完整。"))
    add(heading("心得体会", 2))
    add(paragraph("本作品是从 STM32Cube 的基础工程逐步扩展出来的，最开始只是验证 GPIO、I2C 和 SPI 是否能正常工作，后面才把传感器、圆屏、NFC、蜂鸣器和网页端串成完整闭环。实际制作中最花时间的不是单个模块点亮，而是多模块同时运行后的冲突处理。例如 MAX30105 和 ST25DV64KC 都可能使用 0x57 地址，最后把 MAX30105 放到 I2C2，LSM6DSO 和 NFC 放到 I2C1，才避免了总线地址和时序调试互相干扰。DHT11 的单总线时序、GC9A01 的 SPI 刷新超时、PPG 采样时手指接触不稳，也都需要逐项排查。"))
    add(paragraph("界面制作也比预想复杂。240×240 圆形屏可用区域有限，早期中文菜单经常出现文字太小、图标遮挡和页面边缘被圆形边框裁掉的问题。后面把页面固定为健康主页、心率、运动、环境、NFC、秒表、支付等几类，并重新生成中文字体子集，才让菜单和状态页比较稳定。USER 键的单击、双击、长按也反复调整过，尤其是 SOS 页面，最后选择长按进入、再长按退出的方式，避免误触。"))
    add(paragraph("低功耗调试让我认识到，不能只让 MCU 进 STOP2 就认为整机省电。第一次测电流时，背光、MAX30105 LED、LVGL 刷新和部分 GPIO 状态仍在耗电；后来逐步关闭 GC9A01 背光并进入 sleep、停止 PPG 采样、降低 LSM6DSO 功耗、关闭陀螺仪、暂停界面刷新，屏幕熄灭电流才降到约 0.07 mA。这个过程比较像真实产品调试：每减少一点电流，都要回头确认唤醒、显示恢复和 NFC 链接是否仍然正常。"))
    add(paragraph("NFC 网页端的收获是，它不适合传大量数据，但很适合做“靠近读取一次档案”的入口。固件端需要把心率、步数、温湿度、SOS 状态等字段压进 URL，网页端再解析参数、保存 localStorage 历史、绘制趋势并导出 FHIR JSON/CSV。当前原型仍然是洞洞板和杜邦线连接，结构不够紧凑，但已经把健康数据采集、低功耗、屏幕交互、SOS 和手机网页展示完整跑通，后续如果做 PCB 和腕带外壳，实用性会明显提高。"))

    add(heading("第五部分  参考文献", 1))
    refs = [
        "STMicroelectronics. STM32U5A5 系列微控制器产品资料与数据手册. https://www.st.com/en/microcontrollers-microprocessors/stm32u5a5zj.html",
        "STMicroelectronics. NUCLEO-U5A5ZJ-Q 开发板产品资料与用户手册. https://www.st.com/en/evaluation-tools/nucleo-u5a5zj-q.html",
        "STMicroelectronics. LSM6DSO iNEMO inertial module datasheet. https://www.st.com/en/mems-and-sensors/lsm6dso.html",
        "Analog Devices / Maxim Integrated. MAX30105 High-Sensitivity Optical Sensor datasheet. https://www.analog.com/media/en/technical-documentation/data-sheets/max30105.pdf",
        "STMicroelectronics. ST25DV64KC Dynamic NFC/RFID tag IC datasheet. https://www.st.com/en/nfc/st25dv64kc.html",
        "Waveshare. 1.28inch LCD Module / GC9A01 round display module documentation. https://www.waveshare.com/wiki/1.28inch_LCD_Module",
        "DHT11 Temperature and Humidity Sensor datasheet. https://components101.com/sites/default/files/component_datasheet/DHT11-Temperature-Sensor.pdf",
        "TP4056 1A Standalone Linear Li-ion Battery Charger datasheet.",
        "AeroSemi / module vendors. MT3608 High Efficiency Step-up Converter datasheet. https://www.olimex.com/Products/Breadboarding/BB-PWR-3608/resources/MT3608.pdf",
        "LVGL Project. LVGL Embedded Graphics Library documentation. https://docs.lvgl.io/",
        "STMicroelectronics. STM32CubeU5 HAL/LL drivers and low-power application notes. https://www.st.com/en/embedded-software/stm32cubeu5.html",
        "NFC Forum. Type 5 Tag and NDEF URI Record related specifications. https://nfc-forum.org/build/specifications/",
    ]
    for i, ref in enumerate(refs, 1):
        add(paragraph(f"[{i}] {ref}", first_line=False))

    if sect_pr is not None:
        body.append(deepcopy(sect_pr))
    return ET.tostring(doc, encoding="utf-8", xml_declaration=True)


def add_figure(add, image_rel_map, key, caption):
    info = image_rel_map.get(key)
    if not info:
        return
    add(image_paragraph(info["rid"], info["name"], info["width"], info["height"], max_width_emu=info.get("max_width", 4300000)))
    add(paragraph(caption, align="center", size=CAPTION_SIZE, first_line=False))


def add_figure_grid(add, image_rel_map, items):
    figs = []
    for key, caption in items:
        info = image_rel_map.get(key)
        if info:
            figs.append((info, caption))
    if figs:
        add(figure_table(figs))


def main():
    generate_report_svgs()
    figures = {
        "application_scenarios": PICTURE_DIR / "application_scenario_photo.png",
        "application_running": PICTURE_DIR / "application_running_photo.png",
        "hardware_signal": ASSET_DIR / "hardware_signal_diagram.svg",
        "software_architecture": ASSET_DIR / "software_architecture.svg",
        "main_flow": ASSET_DIR / "main_flow.svg",
        "module_flows": ASSET_DIR / "module_flows.svg",
        "hardware_annotated": PICTURE_DIR / "hardware_annotated.png",
        "block_diagram": PICTURE_DIR / "system_block_diagram.png",
        "web_desktop": PICTURE_DIR / "9778ac79e56badf789b6ee5c79cfb3f9.png",
        "screen_menu": PICTURE_DIR / "510b19247d50378d7117635cd56193a3.jpg",
        "screen_home": PICTURE_DIR / "735682d585a392de03877f378c1500ca.jpg",
        "screen_hr": PICTURE_DIR / "c8257af887663ba5b4604823b72e84cd.jpg",
        "screen_motion": PICTURE_DIR / "3e0068b076fbc08b081d6ba0d4023d69.jpg",
        "screen_nfc": PICTURE_DIR / "86b8abcf33152dcd92e4c7617e46c470.jpg",
        "screen_stopwatch": PICTURE_DIR / "a37558fd521e1966043b912c1fee4632.jpg",
        "screen_pay": PICTURE_DIR / "dd6605be391881f7bea6a5c80774d490.jpg",
        "screen_selftest": PICTURE_DIR / "e3b18d58eae042e2d10586b4f973e9a4.jpg",
        "screen_sos": PICTURE_DIR / "e0bf788243e9cae9228f3675074a2087.jpg",
        "web_health": PICTURE_DIR / "126a1b1a80d7e3d4a1b6464e5ae20f1f.jpg",
        "web_device": PICTURE_DIR / "1a145d0d63604f37a1cd10d30bd75f4f.jpg",
        "web_metrics": PICTURE_DIR / "e875eb18bbe8680694a6bc37a79a68ca.jpg",
        "web_trend": PICTURE_DIR / "34770e0c01c67fd53bc485c40437944f.jpg",
        "web_history": PICTURE_DIR / "9cd2644d225a8a85db8881341e15cd71.jpg",
        "web_sos": PICTURE_DIR / "37cfe619aa92562d6171bbcf5de3c46b.jpg",
    }

    temp = OUT.with_suffix(".tmp.docx")
    if temp.exists():
        temp.unlink()
    shutil.copy2(TEMPLATE, temp)

    with zipfile.ZipFile(TEMPLATE, "r") as zin:
        doc_root = ET.fromstring(zin.read("word/document.xml"))
        body = doc_root.find(w("body"))
        sect_pr = body.find(w("sectPr")) if body is not None else None
        rel_root, max_rid = rels_root_from_template(zin)

    image_rel_map = {}
    media_files = {}
    max_widths = {
        "application_scenarios": 5000000,
        "application_running": 5000000,
        "hardware_annotated": 4700000,
        "block_diagram": 5000000,
        "web_desktop": 4700000,
        "hardware_signal": 5000000,
        "software_architecture": 5000000,
        "main_flow": 4700000,
        "module_flows": 5000000,
        "screen_menu": 2600000,
        "screen_home": 2450000,
        "screen_hr": 2450000,
        "screen_motion": 2450000,
        "screen_nfc": 2450000,
        "screen_stopwatch": 2450000,
        "screen_pay": 2450000,
        "screen_selftest": 2450000,
        "screen_sos": 2450000,
        "web_health": 2300000,
        "web_device": 2300000,
        "web_metrics": 2300000,
        "web_trend": 2300000,
        "web_history": 2300000,
        "web_sos": 2300000,
    }
    next_image_index = 100
    for key, src in figures.items():
        if not src.exists():
            continue
        ext = src.suffix.lower()
        if ext == ".jpeg":
            ext = ".jpg"
        target_name = f"image_report_{next_image_index}{ext}"
        next_image_index += 1
        max_rid += 1
        rid = f"rId{max_rid}"
        width, height = image_size(src)
        image_rel_map[key] = {"rid": rid, "name": target_name, "width": width, "height": height, "max_width": max_widths.get(key, 4300000)}
        media_files[target_name] = src
        add_rel(rel_root, rid, f"media/{target_name}", "http://schemas.openxmlformats.org/officeDocument/2006/relationships/image")

    document_xml = build_document(sect_pr, image_rel_map)
    rels_xml = ET.tostring(rel_root, encoding="utf-8", xml_declaration=True)

    updated = OUT.with_suffix(".new.docx")
    if updated.exists():
        updated.unlink()

    with zipfile.ZipFile(temp, "r") as zin, zipfile.ZipFile(updated, "w", zipfile.ZIP_DEFLATED) as zout:
        for item in zin.infolist():
            data = zin.read(item.filename)
            if item.filename == "word/document.xml":
                data = document_xml
            elif item.filename == "word/_rels/document.xml.rels":
                data = rels_xml
            elif item.filename == "[Content_Types].xml":
                # Written after potential update below.
                continue
            zout.writestr(item, data)
        # Re-read and update content types from the original temp archive.
        with zipfile.ZipFile(temp, "r") as ztemp:
            ct_root = ET.fromstring(ztemp.read("[Content_Types].xml"))
        defaults = {(d.get("Extension") or "").lower() for d in ct_root.findall(qn(NS_CT, "Default"))}
        for ext, ctype in [("jpg", "image/jpeg"), ("jpeg", "image/jpeg"), ("png", "image/png"), ("svg", "image/svg+xml")]:
            if ext not in defaults:
                d = ET.SubElement(ct_root, qn(NS_CT, "Default"))
                d.set("Extension", ext)
                d.set("ContentType", ctype)
        zout.writestr("[Content_Types].xml", ET.tostring(ct_root, encoding="utf-8", xml_declaration=True))
        for name, src in media_files.items():
            zout.write(src, f"word/media/{name}")

    if OUT.exists():
        OUT.unlink()
    updated.rename(OUT)
    temp.unlink(missing_ok=True)
    print(str(OUT))


if __name__ == "__main__":
    main()
