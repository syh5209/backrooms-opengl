# -*- coding: utf-8 -*-
"""Build the Chinese project report DOCX for the Backrooms assignment."""
import os
from docx import Document
from docx.shared import Pt, Cm, RGBColor
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_LINE_SPACING
from docx.enum.table import WD_TABLE_ALIGNMENT
from docx.enum.section import WD_SECTION
from docx.oxml.ns import qn
from docx.oxml import OxmlElement

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHOTS = os.path.join(ROOT, "screenshots")
OUT = os.path.join(ROOT, "docs", "项目说明_低恐后室.docx")

BODY_FONT = "宋体"
HEAD_FONT = "黑体"
LATIN_FONT = "Times New Roman"


def set_run_font(run, name=BODY_FONT, size=10.5, bold=None, color=None):
    run.font.name = LATIN_FONT
    run.font.size = Pt(size)
    if bold is not None:
        run.bold = bold
    r = run._element
    rPr = r.get_or_add_rPr()
    rFonts = rPr.find(qn("w:rFonts"))
    if rFonts is None:
        rFonts = OxmlElement("w:rFonts")
        rPr.append(rFonts)
    rFonts.set(qn("w:eastAsia"), name)
    rFonts.set(qn("w:ascii"), LATIN_FONT)
    rFonts.set(qn("w:hAnsi"), LATIN_FONT)
    if color:
        run.font.color.rgb = RGBColor(*color)


def style_paragraph(p, size=10.5, first_indent=True, space_before=0, space_after=0,
                    line=1.5, align=WD_ALIGN_PARAGRAPH.JUSTIFY):
    pf = p.paragraph_format
    pf.line_spacing = line
    pf.space_before = Pt(space_before)
    pf.space_after = Pt(space_after)
    pf.alignment = align
    if first_indent:
        pf.first_line_indent = Pt(size * 2)


def body(doc, text, size=10.5, indent=True):
    p = doc.add_paragraph()
    style_paragraph(p, size=size, first_indent=indent)
    for i, chunk in enumerate(text.split("**")):
        r = p.add_run(chunk)
        set_run_font(r, BODY_FONT, size, bold=(i % 2 == 1))
    return p


def bullet(doc, text):
    p = doc.add_paragraph(style="List Bullet")
    style_paragraph(p, first_indent=False, align=WD_ALIGN_PARAGRAPH.LEFT)
    r = p.add_run(text)
    set_run_font(r, BODY_FONT, 10.5)
    return p


def heading(doc, text, level=1):
    p = doc.add_paragraph()
    pf = p.paragraph_format
    pf.space_before = Pt(12 if level == 1 else 8)
    pf.space_after = Pt(6 if level == 1 else 4)
    pf.line_spacing = 1.3
    pf.keep_with_next = True
    r = p.add_run(text)
    set_run_font(r, HEAD_FONT, 16 if level == 1 else 12.5, bold=True)
    # outline level so Word's navigation pane works
    pPr = p._p.get_or_add_pPr()
    outline = OxmlElement("w:outlineLvl")
    outline.set(qn("w:val"), str(level - 1))
    pPr.append(outline)
    return p


def caption(doc, text):
    p = doc.add_paragraph()
    p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(2)
    p.paragraph_format.space_after = Pt(10)
    r = p.add_run(text)
    set_run_font(r, BODY_FONT, 9, color=(0x55, 0x55, 0x55))


def figure(doc, filename, width=15.4, cap=None):
    path = os.path.join(SHOTS, filename)
    p = doc.add_paragraph()
    p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(6)
    p.paragraph_format.space_after = Pt(2)
    p.paragraph_format.keep_with_next = True
    p.add_run().add_picture(path, width=Cm(width))
    if cap:
        caption(doc, cap)


def shade(cell, hexcolor):
    tcPr = cell._tc.get_or_add_tcPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), hexcolor)
    tcPr.append(shd)


def cell_text(cell, text, bold=False, size=9.5, align=WD_ALIGN_PARAGRAPH.LEFT):
    cell.text = ""
    p = cell.paragraphs[0]
    p.paragraph_format.alignment = align
    p.paragraph_format.space_before = Pt(1)
    p.paragraph_format.space_after = Pt(1)
    p.paragraph_format.line_spacing = 1.15
    r = p.add_run(text)
    set_run_font(r, BODY_FONT, size, bold=bold)


def table(doc, headers, rows, widths=None):
    t = doc.add_table(rows=1, cols=len(headers))
    t.style = "Table Grid"
    t.alignment = WD_TABLE_ALIGNMENT.CENTER
    t.autofit = False
    for i, h in enumerate(headers):
        c = t.rows[0].cells[i]
        cell_text(c, h, bold=True, size=9.5, align=WD_ALIGN_PARAGRAPH.CENTER)
        shade(c, "E8E2D2")
        if widths:
            c.width = Cm(widths[i])
    for row in rows:
        cells = t.add_row().cells
        for i, txt in enumerate(row):
            cell_text(cells[i], txt, size=9)
            if widths:
                cells[i].width = Cm(widths[i])
    # repeat header row
    trPr = t.rows[0]._tr.get_or_add_trPr()
    tblHeader = OxmlElement("w:tblHeader")
    tblHeader.set(qn("w:val"), "true")
    trPr.append(tblHeader)
    doc.add_paragraph().paragraph_format.space_after = Pt(2)
    return t


def page_number_footer(section):
    footer = section.footer
    p = footer.paragraphs[0]
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    r = p.add_run("第 ")
    set_run_font(r, BODY_FONT, 9)
    fld = OxmlElement("w:fldSimple")
    fld.set(qn("w:instr"), "PAGE")
    run = OxmlElement("w:r")
    t = OxmlElement("w:t")
    t.text = "1"
    run.append(t)
    fld.append(run)
    p._p.append(fld)
    r2 = p.add_run(" 页")
    set_run_font(r2, BODY_FONT, 9)


def build():
    doc = Document()

    # Page setup: A4, 2.5 cm margins.
    sec = doc.sections[0]
    sec.page_width = Cm(21.0)
    sec.page_height = Cm(29.7)
    sec.left_margin = Cm(2.6)
    sec.right_margin = Cm(2.6)
    sec.top_margin = Cm(2.5)
    sec.bottom_margin = Cm(2.3)

    normal = doc.styles["Normal"]
    normal.font.name = LATIN_FONT
    normal.font.size = Pt(10.5)
    normal.element.rPr.rFonts.set(qn("w:eastAsia"), BODY_FONT)

    # Header
    hp = sec.header.paragraphs[0]
    hp.alignment = WD_ALIGN_PARAGRAPH.CENTER
    hr = hp.add_run("计算机图形图像处理 · 上机作业")
    set_run_font(hr, BODY_FONT, 9, color=(0x66, 0x66, 0x66))
    page_number_footer(sec)

    # ---------------- Cover ----------------
    for _ in range(3):
        doc.add_paragraph()
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    r = p.add_run("程序化低恐后室")
    set_run_font(r, HEAD_FONT, 30, bold=True)

    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(6)
    r = p.add_run("——基于 C++ 与 OpenGL 3.3 的第一人称场景设计与实现")
    set_run_font(r, HEAD_FONT, 14)

    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(90)
    r = p.add_run("《计算机图形图像处理》上机实践报告")
    set_run_font(r, BODY_FONT, 13)

    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(40)
    lines = [
        ("姓    名", "孙玉浩"),
        ("学    号", "2024003351"),
        ("课    程", "计算机图形图像处理"),
        ("完成日期", "2026 年 11 月"),
    ]
    for k, v in lines:
        rr = p.add_run(f"{k}：{v}\n")
        set_run_font(rr, BODY_FONT, 12)
    p.paragraph_format.line_spacing = 2.0

    doc.add_page_break()

    # ---------------- 1 ----------------
    heading(doc, "1  项目概述")
    heading(doc, "1.1  作业目标", 2)
    body(doc, "本次上机要求在完全不使用游戏引擎、渲染框架、外部模型与贴图的前提下，"
              "用 C++ 调用 OpenGL 从零构建一个第一人称的低恐“后室”（Backrooms）场景。"
              "场景需要随机生成、连通可走、包含上下坡与多条走廊分支，并具备雾、"
              "至少两个带距离衰减的光源、碰撞、FPS 与坐标显示以及右上角小地图。"
              "在此基础上，还要通过灯光、材质与空间设计营造“低恐”氛围，"
              "并撰写项目说明文档、配不少于 6 张场景截图。")
    body(doc, "本项目将上述要求拆成三层：**程序化场景生成**、**实时渲染与光照**、"
              "**交互与界面**。三层之间通过 Scene 数据结构解耦，场景只负责几何、"
              "高度场、灯位与碰撞数据，渲染层与交互层各自消费这些数据。")

    heading(doc, "1.2  成品概览", 2)
    body(doc, "最终程序是一个可直接运行的 Windows 桌面应用：启动后随机生成一张"
              "21×21 单元、单元边长 4 m 的后室地图，玩家以第一人称在其中行走，"
              "可以看见条纹墙纸、潮湿地毯、矿棉板吊顶、闪烁的荧光灯、红色出口牌，"
              "以及远处偶尔出现的观察者剪影。窗口标题实时显示 FPS 与相机坐标，"
              "右上角小地图给出俯视的墙体、灯位与朝向。")
    figure(doc, "01_start_corridor.png", cap="图 1-1  程序运行时的起始走廊（固定种子 20261130）")

    # ---------------- 2 ----------------
    heading(doc, "2  开发环境与运行方式")
    heading(doc, "2.1  开发环境", 2)
    table(doc,
          ["项目", "配置"],
          [["操作系统", "Windows 11 x64"],
           ["编译器", "MSVC 19.5x（Visual Studio 2022/2026，x64）"],
           ["图形接口", "OpenGL 3.3 Core Profile"],
           ["窗口 / 输入", "GLFW 3.4（Win64 预编译库）"],
           ["函数加载", "GLAD（gl 3.3 core，离线生成）"],
           ["数学库", "GLM 1.0.1（header-only）"],
           ["测试显卡", "Intel Arc Pro Graphics（集显亦可 60 FPS 垂直同步）"]],
          widths=[5.0, 10.4])
    body(doc, "选择 OpenGL 3.3 Core 而不是新版接口，是为了在保证功能完整的同时获得最好的"
              "驱动兼容性；Core Profile 也强制使用 VAO、VBO 与可编程管线，符合课程对"
              "“现代 OpenGL”的要求。GLFW 只负责窗口、输入和上下文创建，不参与渲染。")

    heading(doc, "2.2  构建与运行", 2)
    body(doc, "在仓库根目录执行 build.bat，脚本通过 vswhere 定位 Visual Studio，"
              "调用 vcvars64.bat 初始化编译环境，再用 cl.exe 编译三个翻译单元并链接 "
              "glfw3.lib、opengl32.lib 等系统库，产物为 build/backrooms.exe。"
              "由于着色器是运行时从磁盘读取的，程序必须在仓库根目录启动（run.bat 已处理"
              "工作目录）；若从 build/ 直接启动，Shader 类会尝试 ../shaders/ 作为回退路径。")
    body(doc, "确定性截图命令为 build\\backrooms.exe --capture --shots screenshots，"
              "使用固定种子 20261130 渲染 7 个预设机位，以 2×2 超采样输出 1280×720 PNG。"
              "文档中的全部场景图均由该命令生成，可完全复现。")

    heading(doc, "2.3  操作方式", 2)
    table(doc,
          ["输入", "功能"],
          [["W / A / S / D", "前后左右移动（相对相机朝向）"],
           ["鼠标", "转动视角，俯仰角限制在 ±83°"],
           ["Shift", "加速移动（2.5 m/s → 4.6 m/s）"],
           ["Esc", "释放或重新捕获鼠标"],
           ["F12", "保存当前画面到 screenshots/manual_*.png"],
           ["窗口标题", "显示 FPS 与相机坐标，每 0.25 s 刷新"]],
          widths=[5.0, 10.4])

    # ---------------- 3 ----------------
    heading(doc, "3  总体设计")
    heading(doc, "3.1  模块划分", 2)
    body(doc, "程序刻意保持少量文件与清晰的职责边界，便于逐项对照上机约束：")
    table(doc,
          ["文件", "职责", "关键内容"],
          [["src/Scene.h/.cpp", "场景数据与生成", "迷宫、墙掩码、坡道高度场、灯光、网格、碰撞"],
           ["src/main.cpp", "应用层", "窗口、主循环、输入、FBO 截图、小地图绘制"],
           ["src/Shader.h", "着色器封装", "从磁盘读取 .vert/.frag、编译、链接、uniform 设置"],
           ["src/Camera.h", "第一人称相机", "yaw/pitch、视图矩阵、投影矩阵"],
           ["src/PngWriter.h", "图像输出", "无第三方依赖的 PNG 编码（stored deflate）"],
           ["shaders/scene.*", "场景渲染", "程序化材质、点光源、雾、色调映射"],
           ["shaders/figure.*", "观察者剪影", "面向相机的 billboard 与形状 alpha"],
           ["shaders/minimap.*", "小地图", "世界坐标到 NDC 的正交映射"]],
          widths=[4.2, 4.6, 6.6])

    heading(doc, "3.2  帧循环", 2)
    body(doc, "每一帧的顺序为：计算 dt → 处理 Esc/截图输入 → 由 yaw 求前向与右向 → "
              "按 WASD 合成移动向量 → 位置积分 → 圆形碰撞求解 → 用高度场贴合地面 → "
              "上传灯光参数 → 绘制场景网格 → 绘制观察者 billboard → 绘制小地图 → "
              "交换缓冲并轮询事件。FPS 与坐标每 0.25 s 汇总一次写入窗口标题，"
              "避免每帧修改标题造成不必要的系统调用。")

    # ---------------- 4 ----------------
    heading(doc, "4  场景程序化生成")
    heading(doc, "4.1  随机迷宫", 2)
    body(doc, "地图被划分为 21×21 个正方形单元，单元边长 4 m，墙位于单元边界。"
              "每个单元用 4 个 bit 记录北、东、南、西四面墙，初始全为 1。"
              "生成时使用迭代版“递归回溯”算法：从随机单元出发，每次随机选择一个未访问"
              "邻居，打通两者之间的墙并压栈；无路可走时回溯。该算法保证所有单元连通、"
              "不存在不可达区域，并且天然产生大量转角与分支。")
    body(doc, "随后做两件事弱化“完美迷宫”的死板感：其一，以 11% 的概率随机拆除内部墙，"
              "形成环路，让玩家可以绕回原处；其二，随机挖出 3 个 2×2 的小房间，"
              "制造偶尔开阔的空间节奏。固定种子下的统计为：**284 个走廊单元、"
              "118 个分支点、39 个死胡同**，远超“不少于 6 条走廊、至少 1 个分支”的要求。")

    heading(doc, "4.2  坡道与连续高度场", 2)
    body(doc, "坡道没有采用“单独建一段斜坡模型”的做法，而是把整个场景的地面高度定义成"
              "一个连续函数 heightAt(x, z)：在若干条笔直的死胡同走廊内叠加一个线性高度项，"
              "从路口（t=0）到尽头（t=1）抬升 1.15 m 或下降 0.85 m。")
    body(doc, "之所以选择死胡同，是因为走廊三面封闭，高度场在可行走区域内不会出现"
              "“相邻单元高度突变”的接缝；坡道起点高度为 0，与主平面自然衔接。"
              "地板、天花板、墙脚、相机视点与碰撞全部调用同一个 heightAt，"
              "因此不会出现人悬空、穿地或墙脚漏缝。")

    heading(doc, "4.3  网格构建", 2)
    body(doc, "每个可行走单元生成一个地板四边形和一个天花板四边形；每条墙生成一个"
              "竖直四边形，底边取两端高度减 0.18 m（略微埋入地面，遮住接缝），"
              "顶边取两端高度加层高 2.9 m。所有面片写入同一条交错顶点缓冲"
              "（position / normal / uv / material），整张地图只需一次 glDrawArrays。"
              "墙面的 UV 沿墙长展开、V 取世界高度，保证条纹墙纸在任意长度的墙上"
              "比例一致；地板与天花板直接用世界 x/z 作为 UV。")

    heading(doc, "4.4  碰撞与贴地", 2)
    body(doc, "所有墙面同时以二维线段的形式登记到 walls 数组。玩家被视为半径 0.34 m 的圆，"
              "每次移动后做 3 次迭代：对每条线段求最近点，若距离小于半径，就沿"
              "“玩家−最近点”方向推出重叠量。多次迭代可以处理墙角同时接触两面墙的情况。"
              "最后将位置钳制在地图边界内，确保任何极端输入都不会掉出场景。"
              "相机高度不做重力模拟，而是直接取 heightAt + 1.62 m，并叠加一个与速度"
              "相关的微小正弦起伏，模拟步行时的头部晃动。")

    # ---------------- 5 ----------------
    heading(doc, "5  渲染与光照")
    heading(doc, "5.1  着色器组织", 2)
    body(doc, "项目包含三对独立的顶点/片元着色器文件：scene（场景）、figure（观察者）、"
              "minimap（小地图）。Shader 类在运行时用 ifstream 读取文件内容，"
              "再调用 glShaderSource / glCompileShader / glLinkProgram。"
              "整个 C++ 源码中没有任何 GLSL 字符串常量，完全满足“禁止把 GLSL 以"
              "字符串常量内联在 .cpp 中”的硬性约束。")

    heading(doc, "5.2  程序化材质", 2)
    body(doc, "场景中没有任何图片文件，墙纸、地毯、吊顶、灯罩都由片元着色器按世界坐标"
              "实时计算。核心工具是整数哈希、二维 value noise 与 5 阶 fbm：")
    bullet(doc, "墙纸：以 3.4 条/米的正弦条纹为底，叠加周期性格子花纹、fbm 污渍、"
                "沿墙面向下流淌的水痕、底部 0.12 m 的深色踢脚线，以及高频纸纹。")
    bullet(doc, "地毯：1.2 m 的方块拼花，每块用哈希给出略微不同的磨损色；"
                "两层高频噪声模拟短纤维；低频 fbm 形成湿斑与旧污。")
    bullet(doc, "吊顶：0.6 m 矿棉板网格，格线压暗，板面用哈希做色差，"
                "再用阈值噪声打针孔，fbm 生成水渍。")
    bullet(doc, "荧光灯：自发光材质，中心亮、边缘略暗，亮度带 6% 的缓慢正弦抖动；"
                "出口牌为红色自发光，中间加一条浅色横条，使其在远处仍可辨认。")

    heading(doc, "5.3  光照模型", 2)
    body(doc, "场景最多支持 16 个点光源。每盏荧光灯上传位置、颜色、强度与半径，"
              "片元着色器逐灯累加：")
    body(doc, "    att = 1 / (1 + 0.28·d + 0.09·d²)，并在半径边缘用 smoothstep 平滑收尾；"
              "    L = albedo · lightColor · intensity · att · max(N·L, 0.10)。", indent=False)
    body(doc, "环境项按法线方向混合冷色天光与暖色地面反弹，避免背光面纯黑。"
              "灯位与灯罩网格来自同一份 lights 数据，因此“看到的灯”和“发光的灯”严格对应，"
              "满足“至少 2 个来源明确的点光源”的要求。")
    body(doc, "灯光强度不是常量，而是以两个不同频率的正弦相乘做 ±8% 的缓慢起伏。"
              "这种抖动幅度很小、频率很低，只制造“老旧灯管”的不稳定感，"
              "不会形成突然的全屏强闪。")

    heading(doc, "5.4  雾、色调映射与暗角", 2)
    body(doc, "雾采用指数平方模型 fog = 1 − exp(−(d·ρ)^1.55)，ρ = 0.052。"
              "与线性雾相比，指数雾在近处几乎不干扰材质细节，在远处迅速吞没走廊，"
              "很适合表现“看不到尽头”的后室空间。")
    body(doc, "颜色先乘 1.32 曝光，再走 Reinhard 曲线 c/(c+0.85)，最后做 sRGB gamma。"
              "这样高光不会直接截断成死白，暗部也能保留层次。屏幕四角再乘一个"
              "基于 gl_FragCoord 的暗角系数，并叠加极轻的动画颗粒，增强“旧录像”的质感。")

    heading(doc, "5.5  小地图", 2)
    body(doc, "小地图是一个正交覆盖层：把世界坐标 (0..84) 线性映射到屏幕右上角的"
              "230×230 像素方块。静态几何（背景、边框、墙线、灯点、出口点）在初始化时"
              "一次性写入 VBO；玩家三角形每帧更新。绘制时关闭深度测试、开启 alpha 混合，"
              "因此小地图始终浮在场景之上，不参与三维光照。")

    # ---------------- 6 ----------------
    heading(doc, "6  低恐氛围设计")
    body(doc, "“低恐”不是靠突然出现的怪物或惊吓音效，而是靠空间、光线与不确定感"
              "持续施加心理压力。下面逐项说明设计意图。")

    heading(doc, "6.1  暖黄与冷绿交替的荧光灯", 2)
    body(doc, "**设计意图：** 后室的经典意象是“本应明亮的公共空间却没有人”。"
              "如果所有灯都是同一种暖白色，画面会显得温馨；如果全是冷白，又会像医院。"
              "因此每三盏灯中有一盏偏冷绿（0.86, 0.94, 0.80），其余偏暖黄"
              "（1.00, 0.93, 0.76），让相邻区域出现轻微的色温冲突。"
              "人眼会把这种不一致解读为“这里的照明系统不太正常”，但又不至于阴森。")

    heading(doc, "6.2  看得见却走不到头的雾", 2)
    body(doc, "**设计意图：** 雾的密度经过刻意调校：5 m 内几乎透明，10 m 左右开始明显"
              "发灰，20 m 后走廊完全没入土黄色。玩家永远只能看到“下一段”，"
              "无法通过一眼观察建立完整心理地图。这种“信息不完整”比黑暗更令人不安，"
              "因为它保留了“前面好像有东西”的想象空间。")

    heading(doc, "6.3  远处的观察者", 2)
    body(doc, "**设计意图：** 在离玩家最远的死胡同里放置一个 2 m 高的黑色人形剪影，"
              "由 billboard 四边形和片元着色器中的形状函数生成。它在 6 m 内完全淡出，"
              "在 6–12 m 逐渐显现，超过 40 m 再淡出。玩家第一次看到它时通常只是一个"
              "模糊的暗色轮廓；一旦靠近，它就“消失”了。这里没有追逐、没有音效、"
              "没有血腥，只制造“被注视”的错觉，属于低恐而非强恐。")

    heading(doc, "6.4  红色 EXIT 牌", 2)
    body(doc, "**设计意图：** 在随机选出的最远死胡同墙上放一块红色自发光出口牌。"
              "红色在土黄与灰绿的主色调中非常突兀，会第一时间吸引注意；"
              "但它挂在死胡同里，走到跟前才发现“出口并不通向任何地方”。"
              "它既是视觉焦点，也是对“希望”的一次小小误导。")

    heading(doc, "6.5  随机布局与无法记忆的空间", 2)
    body(doc, "**设计意图：** 每次启动都重新生成迷宫，玩家无法靠记忆背板，"
              "只能依赖小地图和墙面的细微差别导航。环路让“原路返回”也不一定可靠，"
              "进一步削弱方向感。随机性同时保证了可重复游玩的观察价值——"
              "每次进入的后室都不一样。")

    heading(doc, "6.6  潮湿、褪色与使用痕迹", 2)
    body(doc, "**设计意图：** 墙纸的污渍、地毯的湿斑、吊顶的水渍都来自低频 fbm，"
              "而不是均匀噪声。均匀噪声看起来像电视雪花，低频斑块才像“长期渗水”。"
              "踢脚线压暗、墙脚泛绿、灯罩边缘发灰，这些细节共同暗示空间已被废弃很久，"
              "但又不至于破败到像废墟——它仍然“在使用中”，只是使用者不见了。")

    # ---------------- 7 ----------------
    heading(doc, "7  场景截图")
    body(doc, "以下 7 张截图均由 --capture 模式在固定种子 20261130 下生成，"
              "覆盖起始走廊、荧光灯、坡道、分支、出口、观察者与雾中远灯等不同区域和光照条件。")

    figure(doc, "02_lamp_corridor.png", cap="图 7-1  荧光灯走廊：暖白灯罩与冷绿墙面反光形成色温冲突")
    figure(doc, "03_ramp.png", cap="图 7-2  坡道：地面、天花板与墙脚共享同一高度场，坡面连续无接缝")
    figure(doc, "04_junction.png", cap="图 7-3  分支口：多个方向可选，环路让回头路不再可靠")
    figure(doc, "05_exit_deadend.png", cap="图 7-4  死胡同里的红色 EXIT 牌：视觉焦点，也是误导")
    figure(doc, "06_watcher.png", cap="图 7-5  远处的观察者剪影：靠近到 6 m 内会完全淡出")
    figure(doc, "07_dark_fog.png", cap="图 7-6  雾中的远处灯光：指数雾与距离衰减一起吞没走廊尽头")

    # ---------------- 8 ----------------
    heading(doc, "8  约束对照")
    table(doc,
          ["上机要求", "实现方式", "对应位置"],
          [["C++ + OpenGL，禁用引擎/渲染框架/模型库", "纯 C++17 + OpenGL 3.3 Core + GLFW/GLAD/GLM", "build.bat、src/"],
           ["着色器为独立 .vert/.frag，运行时读盘", "Shader::load 用 ifstream 读取并编译", "src/Shader.h"],
           ["禁止 GLSL 字符串内联", "源码中无任何 GLSL 字符串常量", "src/ 全目录"],
           ["几何全部代码生成，禁止外部资源", "地板/墙/顶/灯/牌均为运行时顶点数据", "Scene::buildMesh"],
           ["墙纸/地毯/吊顶/灯斑算法生成", "fbm、周期函数、哈希、网格", "shaders/scene.frag"],
           ["随机布局、上下坡、平地、≥6 走廊、多转角、≥1 分支", "DFS 迷宫 + 环路 + 小房间 + 2 段坡道；实测 284 走廊 / 118 分支 / 39 死胡同", "Scene::generate"],
           ["连通、可走、不掉地/穿顶/进入几何体", "连续高度场 + 圆-线段碰撞 + 边界钳制", "heightAt、resolveCollision"],
           ["第一人称 WASD", "yaw/pitch 相机 + WASD 输入", "main.cpp"],
           ["碰撞或边界约束", "半径 0.34 m 的圆与墙线段迭代推出", "Scene::resolveCollision"],
           ["雾", "指数平方雾，ρ=0.052", "scene.frag"],
           ["≥2 个来源明确的点/面光源，距离衰减", "13 盏荧光灯点光源，位置与灯罩一致", "Scene::lights"],
           ["显示 FPS 与坐标，周期刷新", "窗口标题每 0.25 s 更新", "main.cpp"],
           ["右上角俯视小地图", "正交覆盖层，含墙/灯/出口/玩家", "drawMinimap"],
           ["禁止强闪、血腥、肢体、强恐", "灯光仅 ±8% 缓慢抖动；无血腥；观察者仅为剪影", "scene.frag、figure.frag"],
           ["低恐元素", "观察者、EXIT 牌、雾、随机迷宫、冷绿灯光", "全项目"],
           ["文档 + ≥6 张截图 + 设计意图", "本文档 + 7 张截图 + 逐项意图说明", "docs/、screenshots/"]],
          widths=[5.4, 6.2, 4.0])

    # ---------------- 9 ----------------
    heading(doc, "9  遇到的问题与解决")
    heading(doc, "9.1  坡道与墙脚的接缝", 2)
    body(doc, "最初把坡道做成独立的倾斜地板，结果与相邻平面之间出现一条黑缝，"
              "墙脚也跟着悬空。改为全场景共享 heightAt 后，墙脚、地板、天花板与相机"
              "使用同一高度，接缝自然消失；墙脚再向下延伸 0.18 m 作为保险。")
    heading(doc, "9.2  相机穿墙", 2)
    body(doc, "只做单次“推出”时，玩家在墙角同时接触两面墙会被反复弹入另一面墙。"
              "改为 3 次迭代后，两个约束会逐步收敛；同时把移动步长限制在 0.05 s 内，"
              "避免低帧率时一步跨过整面墙。")
    heading(doc, "9.3  近处灯光过曝", 2)
    body(doc, "早期使用 1/(1+0.1d+0.03d²) 的衰减，十几盏灯叠加后近处墙面直接变成纯白。"
              "把衰减改为 1/(1+0.28d+0.09d²)、强度降到 2.6–3.8，并加入 Reinhard 色调映射，"
              "高光才恢复层次。")
    heading(doc, "9.4  没有美术资源时的材质", 2)
    body(doc, "不能使用贴图，就必须让程序化噪声“像”真实材质。最终采用“低频斑块 + "
              "高频纹理 + 几何规律”三层叠加：低频 fbm 负责污渍与水痕，高频噪声负责"
              "纸纹与纤维，条纹/网格负责墙纸与吊顶的结构感。三层缺一不可。")

    # ---------------- 10 ----------------
    heading(doc, "10  总结与可扩展方向")
    body(doc, "本项目在零外部美术资源的条件下，完成了从随机布局、连续高度场、"
              "程序化材质、点光源光照到第一人称交互与小地图的完整闭环。"
              "所有硬性约束都能在代码中逐条对应，场景截图可由固定种子复现。"
              "更重要的是，它验证了一个思路：低恐氛围并不依赖高精度模型或 jump scare，"
              "而是依赖空间的不确定性、光线的失衡和材质的衰败感。")
    body(doc, "后续可以从三个方向扩展：其一，加入基于屏幕空间的阴影或简单的"
              "光线步进遮挡，让灯光不再穿墙；其二，把观察者升级为有限状态机，"
              "在玩家视线边缘移动；其三，引入程序化音频（灯管嗡鸣、脚步混响），"
              "在完全不使用外部音频文件的前提下进一步增强沉浸感。")

    doc.save(OUT)
    print("saved", OUT)


if __name__ == "__main__":
    build()