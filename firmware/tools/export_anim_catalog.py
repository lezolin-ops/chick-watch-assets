#!/usr/bin/env python3
"""Export the unified Chick Watch Visual & Motion Design Library into a single
offline interactive HTML:
  1. 设定图（角色各角度 / 场景原画 / 道具与透明图层）
  2. 动画·自发（基础与衔接件 + 情节串联播放 + 场景与天气动画）
  3. 互动（手势反馈 + 互动微游戏）
  4. 规范与技能（自动从磁盘同步 pet-watch-motion + disney-animation-rule-skill）

Usage:
  /usr/bin/python3 firmware/tools/export_anim_catalog.py [--ab-dir <frames_dir>]
"""
import argparse
import base64
from datetime import datetime, timezone, timedelta
import html as html_lib
import json
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[2]
PACK_PATH = ROOT / "firmware/assets_vec/chick_alpha_assets.bin"
OUT_HTML = ROOT / "docs/anim_catalog.html"
SKILLS_ROOT = Path.home() / ".gemini/config/skills"

# Single source of truth for all CHIK v3 clips/segments
CLIPS = [
    {"id": "idle_life",     "name": "待机呼吸",     "role": "auto_base", "clip": 0,  "seg": None, "tags": "日常 idle 呼吸 眨眼"},
    {"id": "walk_right",    "name": "行走（向右）", "role": "auto_base", "clip": 8,  "seg": None, "tags": "行走 walk 散步 透视"},
    {"id": "peck",          "name": "啄地觅食",     "role": "auto_base", "clip": 11, "seg": 0,    "tags": "侧身 peck 啄米 觅食"},
    {"id": "look",          "name": "张望看蝴蝶",   "role": "auto_base", "clip": 11, "seg": 1,    "tags": "侧身 look 45度 蝴蝶"},
    {"id": "scratch",       "name": "刨地",         "role": "auto_base", "clip": 11, "seg": 2,    "tags": "侧身 scratch 刨地"},
    {"id": "preen",         "name": "45°侧身梳羽",  "role": "auto_base", "clip": 11, "seg": 3,    "tags": "侧身 preen 45度 梳羽"},
    {"id": "doze",          "name": "打盹惊醒",     "role": "auto_base", "clip": 11, "seg": 4,    "tags": "侧身 doze 打盹 点头 惊醒"},
    {"id": "flutter",       "name": "扑翅",         "role": "auto_base", "clip": 11, "seg": 5,    "tags": "侧身 flutter 扑翅 抓蝴蝶 踩水"},
    {"id": "profile_rest",  "name": "45°侧身待机",  "role": "auto_base", "clip": 11, "seg": 7,    "tags": "侧身 rest 45度 待机"},
    {"id": "sleep",         "name": "睡眠呼吸",     "role": "auto_base", "clip": 3,  "seg": None, "tags": "夜间 sleep 睡觉"},
    # 衔接与过渡件
    {"id": "turn",          "name": "衔接 · 侧身转正", "role": "auto_trans", "clip": 11, "seg": 6,    "tags": "衔接 turn 转身"},
    {"id": "sit_down",      "name": "衔接 · 坐下",     "role": "auto_trans", "clip": 9,  "seg": 0,    "tags": "衔接 sit_sleep 夜间 坐下"},
    {"id": "sit_loop",      "name": "衔接 · 坐睡循环", "role": "auto_trans", "clip": 9,  "seg": 1,    "tags": "衔接 sit_sleep 夜间 循环"},
    {"id": "sit_up",        "name": "衔接 · 起身",     "role": "auto_trans", "clip": 9,  "seg": 2,    "tags": "衔接 sit_sleep 夜间 起身"},
    {"id": "shelter",       "name": "衔接 · 避雨蹲下", "role": "auto_trans", "clip": 11, "seg": 8,    "tags": "衔接 天气 shelter 蘑菇 避雨"},
    {"id": "shelter_blink", "name": "衔接 · 避雨眨眼", "role": "auto_trans", "clip": 11, "seg": 9,    "tags": "衔接 天气 shelter 眨眼"},
    # 互动反馈专用情绪
    {"id": "happy",         "name": "开心跳跃",     "role": "interact",  "clip": 1,  "seg": None, "tags": "互动 情绪 happy 点击 开心"},
    {"id": "proud",         "name": "得意",         "role": "interact",  "clip": 7,  "seg": None, "tags": "互动 情绪 proud 夜间 抓萤火虫"},
    {"id": "shy",           "name": "害羞",         "role": "interact",  "clip": 4,  "seg": None, "tags": "互动 情绪 shy 夜间"},
    {"id": "angry",         "name": "四连点生气",   "role": "interact",  "clip": 2,  "seg": None, "tags": "互动 情绪 angry 四连点 生气"},
    {"id": "surprise",      "name": "惊醒/惊讶",    "role": "interact",  "clip": 6,  "seg": None, "tags": "互动 情绪 surprise 打断 惊醒"},
    {"id": "sad",           "name": "委屈难过",     "role": "interact",  "clip": 5,  "seg": None, "tags": "互动 情绪 sad 难过"},
]

# 2. 动画·自发 — 情节组合（串联既有基础段，零数据冗余）
STORIES = [
    {
        "id": "story_forage", "name": "情节 · 白天主动觅食", "tag": "07:00–19:00 · 晴/多云",
        "steps": ["walk_right", "scratch", "peck", "profile_rest"],
        "bg": "src_meadow_v2",
        "desc": "散步接近 3 粒暖金谷子 → 刨地 → 两下啄食（触地弹起 0–2 粒细屑）→ 抬头 45° 侧身停顿。",
    },
    {
        "id": "story_leisure", "name": "情节 · 午后休闲与打盹", "tag": "11:00–14:00 · 白天",
        "steps": ["look", "preen", "doze", "flutter"],
        "bg": "src_meadow_v2",
        "desc": "45° 张望蝴蝶 → 闭笑眼侧身梳羽 → 犯困点头打盹后猛一激灵醒来 → 轻快扑翅收尾。",
    },
    {
        "id": "story_rain", "name": "情节 · 阵雨蘑菇避雨与踩水", "tag": "阵雨 → 雨后",
        "steps": ["walk_right", "shelter", "shelter_blink", "flutter"],
        "bg": "src_meadow_v2",
        "desc": "起雨跑向蘑菇下 → 蹲下避雨并间隔眨眼看水洼 → 雨后起身扑翅踩水溅起涟漪。",
    },
    {
        "id": "story_night", "name": "情节 · 夜间回窝安睡", "tag": "23:00–07:00 · 夜间",
        "steps": ["walk_right", "turn", "sit_down", "sit_loop", "sit_up"],
        "bg": "src_coop_night",
        "desc": "夜间走进草窝中心(x=245) → 转正 → 坐下 → 无缝睡眠循环 → 次日 07:00 舒展起身。",
    },
]

# 2. 动画·自发 — 场景与天气实时动画预设（1:1 复刻 chick_sky.h）
SCENE_ANIMS = [
    {
        "id": "sa_daynight", "name": "昼夜光影循环", "tag": "07:00 → 23:00 自动流逝",
        "minute": 420, "weather": "clear", "autoTime": True, "splash": False, "clip": "idle_life",
        "desc": "1:1 复刻 chick_sky.h：晨光 → 蓝天 → 晚霞 → 星空月夜 → 23:00 夜间鸡舍；顶部渐变暗角保护时钟对比度，前景白花自然入夜。",
    },
    {
        "id": "sa_rain", "name": "阵雨与蘑菇避雨", "tag": "15:00 · 阵雨 + 伞沿滴水 + 涟漪",
        "minute": 900, "weather": "rain", "autoTime": False, "splash": False, "clip": "shelter_blink",
        "desc": "实时播放：时钟区减淡细雨丝 + 真机 weather_art 蘑菇与水洼 + 伞沿周期滴水 + 水洼双涟漪 + 伞下避雨小鸡。",
    },
    {
        "id": "sa_after", "name": "雨后水洼踩水", "tag": "16:10 · 雨后 + 水花波纹",
        "minute": 970, "weather": "after", "autoTime": False, "splash": True, "clip": "flutter",
        "desc": "实时播放：雨后晴空水洼 + 扑翅踩水扩散波纹与 6 粒飞溅水珠（复刻 chick_sky.h splashing 逻辑）。",
    },
    {
        "id": "sa_fireflies", "name": "月夜微光萤火虫", "tag": "21:00 月夜草地 / 23:30 鸡舍",
        "minute": 1260, "weather": "clear", "autoTime": False, "splash": False, "clip": "profile_rest",
        "desc": "实时播放：暗度 ≥110 无雨时边缘常驻 5 只三层光晕呼吸缓漂萤火虫；拖动时间过 23:00 可切夜间鸡舍版。",
    },
]

# 3. 互动 — 手势反馈 + 实时演播室微游戏（引用基础段，零数据冗余）
INTERACTIONS = [
    {"id": "int_coop_feed", "kind": "minigame", "studio": "feed",      "name": "实时演播 · 日间鸡舍食盆喂食", "trigger": "点食盆 3 次填满 · 空盆自立去草地", "clip": "peck",     "bg": "src_coop_day_clock", "desc": "点击画面中黄色食盆每次加 1/3（掉粮粒子 + 粮面升高，3 次满盆）；满盆管 3 顿；点击「模拟饿了」可测试有粮干饭、空盆张望后走出右侧平滑过渡到草地自主刨地觅食。源码：chick_feed.h。"},
    {"id": "mg_butterfly",  "kind": "minigame", "studio": "butterfly", "name": "实时演播 · 白天抓蝴蝶",       "trigger": "甜区单击扑击 · 5 连击撒花",        "clip": "flutter",  "bg": "src_meadow_v2",      "desc": "1:1 复刻 chick_catch.h：蝴蝶在头顶安全带(y∈[216,294])做 8 字盘旋；在甜区点击画面触发 14% 微蹲蓄力 + 前扑位移，命中爆散粒子并点亮 5 格星点连击条；扑空惊逃 + 原地张望(look)。"},
    {"id": "mg_firefly",    "kind": "minigame", "studio": "firefly",   "name": "实时演播 · 夜间拍萤火虫",     "trigger": "暗度 ≥140 自动切换 · 跳高≤12px",   "clip": "proud",    "bg": "src_coop_night",     "desc": "1:1 复刻 chick_catch.h 夜间模式：带呼吸光晕与 2 点尾迹的萤火虫；夜间限制跳高 ≤12px 且命中反应切为得意(proud)，配合模拟时钟可直验顶部时钟零遮挡。"},
    {"id": "int_tap_day",   "kind": "gesture",  "name": "轻点小鸡（白天）",   "trigger": "短按角色区 · 优先级 3", "clip": "happy",    "bg": "src_meadow_v2",  "desc": "白天随机轮播开心/得意/害羞（防连续 3 次重复）；重复轻点以 1.15x 加速完成。"},
    {"id": "int_tap_night", "kind": "gesture",  "name": "轻点小鸡（夜间）",   "trigger": "短按角色区 · 优先级 3", "clip": "proud",    "bg": "src_coop_night", "desc": "夜间禁用高跳，改为得意/害羞反应，避免撞到顶部时钟并保持安静氛围。"},
    {"id": "int_shy",       "kind": "gesture",  "name": "互动 · 害羞反馈",    "trigger": "随机情绪反馈 · 优先级 3", "clip": "shy",    "bg": "src_meadow_v2",  "desc": "柔和害羞表情与轻晃反应。"},
    {"id": "int_angry",     "kind": "gesture",  "name": "四连点生气",         "trigger": "连续点击 4 次 · 优先级 4", "clip": "angry", "bg": "src_meadow_v2",  "desc": "高频戳击触发炸毛生气，优先级高于普通轻点，不可被普通行走打断。"},
    {"id": "int_soothe",    "kind": "gesture",  "name": "长按安抚",           "trigger": "长按角色区 · 优先级 5", "clip": "sit_down", "bg": "src_meadow_v2",  "desc": "最高优先级手势，长按使小鸡安静坐下陪伴。"},
    {"id": "int_call",      "kind": "gesture",  "name": "轻点空地召唤",       "trigger": "点击 y≥285 草地 · 优先级 2", "clip": "walk_right", "bg": "src_meadow_v2", "desc": "小鸡按远近透视（近 100% / 远 60%）走向触点并反馈。"},
    {"id": "int_wake",      "kind": "gesture",  "name": "打断打盹 / 夜间惊醒", "trigger": "睡眠或打盹时点击",     "clip": "surprise", "bg": "src_coop_night", "desc": "触发惊醒动作，夜间惊醒后保留 2.5s 缓冲，无后续互动则自动回窝。"},
    {"id": "int_sad",       "kind": "gesture",  "name": "委屈难过情绪",       "trigger": "低精力/扩展负面反馈",  "clip": "sad",      "bg": "src_meadow_v2",  "desc": "低落情绪表达素材，待接入低电量/久未互动触发。"},
]

# 1. 设定图（角色设定 / 场景原画 / 道具与图层）
DESIGN_ASSETS = [
    # 角色各角度与表情基准
    {"id": "chr_turnaround", "name": "小鸡多角度三视图",        "group": "char",  "alpha": False, "path": "assets/chick_character_design_pack/01_turnaround_sheet.png",                "note": "正面 / 侧面 / 背面比例与轮廓基准"},
    {"id": "chr_expr",       "name": "小鸡表情设定表",          "group": "char",  "alpha": False, "path": "assets/chick_character_design_pack/02_expression_sheet.png",                "note": "开心、得意、害羞、生气、委屈、惊醒等表情基准"},
    {"id": "chr_poses",      "name": "小鸡动作姿态参考表",      "group": "char",  "alpha": False, "path": "assets/chick_character_design_pack/03_action_pose_sheet.png",               "note": "核心动作剪影与姿态设定"},
    {"id": "chr_front",      "name": "小鸡正面标准主图（透明）", "group": "char",  "alpha": True,  "path": "assets/chick_character_design_pack/04_front_master_transparent.png",        "note": "正面标准配色、高光与描边参考"},
    {"id": "chr_parts",      "name": "小鸡部件拆解图（透明）",  "group": "char",  "alpha": True,  "path": "assets/chick_character_design_pack/05_component_breakdown_transparent.png", "note": "头、身、翅、喙、爪子部件结构拆解"},
    {"id": "chr_angles",     "name": "小鸡补充角度（透明）",    "group": "char",  "alpha": True,  "path": "assets/chick_character_design_pack/06_additional_angles_transparent.png",   "note": "45° 半侧等补充视角参考"},
    # 场景原画
    {"id": "src_meadow_v2",     "name": "晨光草地原画 v2",           "group": "scene", "alpha": False, "path": "assets/backgrounds/source/morning_meadow_home_source_v2.png",    "note": "白天草地主页定稿原画（真机 y=446）"},
    {"id": "src_coop_night",    "name": "夜间鸡舍原画 v1",           "group": "scene", "alpha": False, "path": "assets/backgrounds/source/coop_night_sleep_source_v1.png",       "note": "夜间回窝原画（真机 y=412, x=245）"},
    {"id": "src_coop_day_clock","name": "日间鸡舍（时钟安全构图）", "group": "scene", "alpha": False, "path": "assets/runtime/backgrounds/bg_coop_day_feed_clock_410x502.png", "note": "草窝下压 56px 留出顶部蓝天时钟区，用于食盆喂食场景"},
    {"id": "src_coop_day",      "name": "日间鸡舍喂食原画 v1",       "group": "scene", "alpha": False, "path": "assets/backgrounds/source/coop_day_feed_source_v1.png",          "note": "室内喂食原画设定"},
    {"id": "src_sunflower_v2",  "name": "向日葵花园原画 v2",         "group": "scene", "alpha": False, "path": "assets/backgrounds/source/sunflower_garden_home_source_v2.png",  "note": "扩展户外场景原画"},
    {"id": "src_meadow_v1",     "name": "晨光草地原画 v1（早期）",   "group": "scene", "alpha": False, "path": "assets/backgrounds/source/morning_meadow_source.png",            "note": "早期草地探索稿"},
    {"id": "src_sunflower_v1",  "name": "向日葵花园原画 v1（早期）", "group": "scene", "alpha": False, "path": "assets/backgrounds/source/sunflower_garden_source.png",          "note": "早期花园探索稿"},
    # 道具与透明图层
    {"id": "lay_base",          "name": "图层 · 草地基底",           "group": "prop",  "alpha": False, "path": "assets/backgrounds/layers/base_source.png",                      "note": "草地远景基底图层"},
    {"id": "lay_grass",         "name": "图层 · 前景草丛（透明）",   "group": "prop",  "alpha": True,  "path": "assets/backgrounds/layers/grass_source.png",                     "note": "前景遮挡草丛层（含透明通道）"},
    {"id": "lay_flowers",       "name": "图层 · 前景小白花（透明）", "group": "prop",  "alpha": True,  "path": "assets/backgrounds/layers/flowers_source.png",                   "note": "前景花朵层（含透明通道，入夜渐暗）"},
    {"id": "lay_clouds",        "name": "图层 · 云朵素材（透明）",   "group": "prop",  "alpha": True,  "path": "assets/backgrounds/clouds_v2/source.png",                        "note": "白天飘动云层素材（含透明通道）"},
]

AB_META = {
    "preen": {
        "summary": "P0 根治 45° 进出嘴巴跳变：统一 draw_34_face(0) 与 bill() 几何和描边（f=0→1 与 f=58→59 零跳变），并加轻柔梳羽微压与尾羽轻摆。",
        "phases": [[0,5,"起势 · 抬翅（嘴型零跳变）"], [5,15,"转入 45° 双眼头"], [15,47,"两次闭笑眼轻蹭羽缘"], [47,59,"回正收翅（嘴型零跳变）"], [59,65,"无缝归位"]],
    },
    "profile_rest": {
        "summary": "P0 去掉原版 round() 阶梯顿挫 + 统一 45° 连续嘴型 + 加入极柔和 ±1.5% 呼吸缩放，待机更丝滑有活气。",
        "phases": [[0,8,"柔顺转入 45°"], [8,31,"微呼吸 + 平滑微仰"], [31,39,"自然眨眼"], [39,68,"舒缓回落"], [68,76,"无缝回侧身"]],
    },
    "look": {
        "summary": "统一 45° 连续嘴型 + 抬头盯梢时身体微后仰、尾羽滞后跟随 + 蝴蝶经过视线中心微悬停 2 帧并同步眨眼。",
        "phases": [[0,8,"转入 45° 发现蝴蝶"], [8,18,"仰头微后仰盯梢"], [18,24,"蝴蝶视线中心微悬停 + 眨眼"], [24,39,"目送回正"]],
    },
    "scratch": {
        "summary": "告别原地机器划水：两次右脚刨地发力瞬间叠加身体微前压、轻压扁、平衡张翅与 2 帧延迟尾羽上翘。",
        "phases": [[0,5,"起势微倾"], [5,14,"刨地 #1 · 重心前压 + 张翅平衡"], [14,24,"刨地 #2 · 尾羽滞后上翘"], [24,30,"收脚归位"]],
    },
    "turn": {
        "summary": "统一 45° 连续嘴型 + 转身中段加入 4.5% 轻快微蹲（Passing Pose）与尾羽轻甩，告别纸片原地翻面。",
        "phases": [[0,2,"纯侧身起势"], [2,6,"中段微蹲 + 尾羽轻甩"], [6,9,"稳稳转正"]],
    },
    "shelter": {
        "summary": "避雨蹲下到位前加入毛茸茸的轻微压扁缓冲（Squash & Settle），首尾帧严格对齐。",
        "phases": [[0,2,"开始下蹲"], [2,7,"落位微压扁缓冲"], [7,9,"稳稳蹲好对齐 shelter_blink"]],
    },
}

# 4. 规范与技能（自动从磁盘读取真源，零手工双写）
SKILL_DOCS = [
    {"id": "sk_watch",   "name": "手表动画与互动手感规范", "badge": "pet-watch-motion",            "path": SKILLS_ROOT / "pet-watch-motion/SKILL.md"},
    {"id": "sk_disney",  "name": "程序化迪士尼动画工程规范", "badge": "disney-animation-rule-skill", "path": SKILLS_ROOT / "disney-animation-rule-skill/SKILL.md"},
    {"id": "sk_12p",     "name": "迪士尼 12 原则速查表",   "badge": "twelve-principles.md",        "path": SKILLS_ROOT / "disney-animation-rule-skill/references/twelve-principles.md"},
]


def md_to_html(md: str) -> str:
    # Strip YAML frontmatter
    md = re.sub(r"\A---\n[\s\S]*?\n---\n*", "", md)
    lines = md.splitlines()
    out, in_ul, in_tbl = [], False, False

    def inline(s: str) -> str:
        s = html_lib.escape(s)
        s = re.sub(r"`([^`]+)`", r"<code>\1</code>", s)
        s = re.sub(r"\*\*([^*]+)\*\*", r"<strong>\1</strong>", s)
        return s

    for line in lines:
        st = line.strip()
        if not st:
            if in_ul: out.append("</ul>"); in_ul = False
            if in_tbl: out.append("</tbody></table>"); in_tbl = False
            continue
        if st.startswith("|") and st.endswith("|"):
            cells = [c.strip() for c in st.strip("|").split("|")]
            if all(set(c) <= set("-: ") for c in cells):
                continue
            if not in_tbl:
                out.append("<table><thead><tr>" + "".join(f"<th>{inline(c)}</th>" for c in cells) + "</tr></thead><tbody>")
                in_tbl = True
            else:
                out.append("<tr>" + "".join(f"<td>{inline(c)}</td>" for c in cells) + "</tr>")
            continue
        if in_tbl:
            out.append("</tbody></table>"); in_tbl = False
        if st.startswith("# "):
            if in_ul: out.append("</ul>"); in_ul = False
            out.append(f"<h3>{inline(st[2:])}</h3>")
        elif st.startswith("## "):
            if in_ul: out.append("</ul>"); in_ul = False
            out.append(f"<h4>{inline(st[3:])}</h4>")
        elif st.startswith("### "):
            if in_ul: out.append("</ul>"); in_ul = False
            out.append(f"<h5>{inline(st[4:])}</h5>")
        elif st.startswith("- ") or re.match(r"^\d+\.\s", st):
            if not in_ul: out.append("<ul>"); in_ul = True
            txt = re.sub(r"^(-\s+|\d+\.\s+)", "", st)
            out.append(f"<li>{inline(txt)}</li>")
        else:
            if in_ul: out.append("</ul>"); in_ul = False
            out.append(f"<p>{inline(st)}</p>")
    if in_ul: out.append("</ul>")
    if in_tbl: out.append("</tbody></table>")
    return "\n".join(out)


def load_skills():
    docs = []
    for d in SKILL_DOCS:
        p = d["path"]
        if not p.exists():
            continue
        docs.append({
            "id": d["id"],
            "name": d["name"],
            "badge": d["badge"],
            "sourcePath": str(p),
            "html": md_to_html(p.read_text(encoding="utf-8")),
        })
    return docs


def load_ab_frames(ab_dir: Path, clips):
    ab_data = {}
    if not ab_dir or not ab_dir.exists():
        return ab_data
    for e in clips:
        cid = e["id"]
        files = sorted(ab_dir.glob(f"{cid}_opt_*.png"))
        if not files:
            continue
        meta = AB_META.get(cid, {"summary": "技能优化对照版本", "phases": []})
        ab_data[cid] = {
            "summary": meta["summary"],
            "phases": meta["phases"],
            "frames": [base64.b64encode(p.read_bytes()).decode("ascii") for p in files],
        }
    return ab_data


def load_design_assets():
    out = []
    with tempfile.TemporaryDirectory() as tmp:
        tmp_dir = Path(tmp)
        for s in DESIGN_ASSETS:
            p = ROOT / s["path"]
            if not p.exists():
                continue
            info = subprocess.check_output(["sips", "-g", "pixelWidth", "-g", "pixelHeight", str(p)], text=True)
            w = h = 0
            for line in info.splitlines():
                if "pixelWidth:" in line: w = int(line.split(":")[1].strip())
                elif "pixelHeight:" in line: h = int(line.split(":")[1].strip())
            max_dim = "760" if s["group"] == "char" else "520"
            if s["alpha"]:
                dst = tmp_dir / f"{s['id']}.png"
                subprocess.run(["sips", "-Z", max_dim, "-s", "format", "png", str(p), "--out", str(dst)],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)
                mime = "image/png"
            else:
                dst = tmp_dir / f"{s['id']}.jpg"
                subprocess.run(["sips", "-Z", max_dim, "-s", "format", "jpeg", "-s", "formatOptions", "84",
                                str(p), "--out", str(dst)],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)
                mime = "image/jpeg"
            out.append({
                "id": s["id"],
                "name": s["name"],
                "group": s["group"],
                "alpha": s["alpha"],
                "path": s["path"],
                "note": s["note"],
                "origSize": f"{w}×{h}",
                "src": f"data:{mime};base64,{base64.b64encode(dst.read_bytes()).decode('ascii')}",
            })
    return out


def rgba_to_png(w: int, h: int, rgba: bytes) -> bytes:
    def chunk(tag: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    raw = bytearray()
    stride = w * 4
    for y in range(h):
        raw.append(0)
        raw.extend(rgba[y * stride:(y + 1) * stride])
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(bytes(raw), 6)) + chunk(b"IEND", b"")


def load_weather_art():
    """Extract sky_stem, sky_cap, sky_pool (RGB565A8) directly from weather_art.inc."""
    inc = ROOT / "firmware/main/chick_vec/weather_art.inc"
    if not inc.exists():
        return {}
    text = inc.read_text(encoding="utf-8")
    out = {}
    for name in ("sky_stem", "sky_cap", "sky_pool"):
        m_arr = re.search(rf"static const uint8_t {name}_pixels\[\][^=]*=\{{([^}}]+)\}};", text)
        m_dsc = re.search(rf"static const lv_image_dsc_t {name}=\{{[^}}]*\.w=(\d+),\.h=(\d+)", text)
        if not (m_arr and m_dsc):
            continue
        w, h = int(m_dsc.group(1)), int(m_dsc.group(2))
        data = bytes(int(x) for x in re.findall(r"\d+", m_arr.group(1)))
        px = w * h
        rgba = bytearray(px * 4)
        for i in range(px):
            z = data[i * 2] | (data[i * 2 + 1] << 8)
            a = data[px * 2 + i]
            rgba[i * 4]     = ((z >> 11) & 31) * 255 // 31
            rgba[i * 4 + 1] = ((z >> 5) & 63) * 255 // 63
            rgba[i * 4 + 2] = (z & 31) * 255 // 31
            rgba[i * 4 + 3] = a
        png = rgba_to_png(w, h, bytes(rgba))
        out[name] = {"w": w, "h": h, "src": "data:image/png;base64," + base64.b64encode(png).decode("ascii")}
    return out


def compute_clip_health(pack_bytes: bytes, clips: list) -> dict:
    """Compute objective QA metrics directly from CHIK v3: seam diff, 4-edge margin, KB, maxPx."""
    magic, ver, count, *_ = struct.unpack_from("<4sHH4I", pack_bytes)
    assert magic == b"CHIK" and ver == 3
    parsed = []
    for i in range(count):
        o = 24 + i * 40
        (cid, flags, srcW, srcH, cropX, cropY, cropW, cropH,
         fCount, fMs, palCount, segCount, palOff, ftblOff, segOff, payloadBytes) = struct.unpack_from("<12H4I", pack_bytes, o)
        alpha = [pack_bytes[palOff + k * 3 + 2] for k in range(palCount)]
        segs = [struct.unpack_from("<HHB3x", pack_bytes, segOff + s * 8) for s in range(segCount)]
        frames = [struct.unpack_from("<IIHH", pack_bytes, ftblOff + f * 12) for f in range(fCount)]
        parsed.append({
            "cropX": cropX, "cropY": cropY, "cropW": cropW, "cropH": cropH,
            "fCount": fCount, "alpha": alpha, "segs": segs, "frames": frames,
        })

    def delta_rle(blob: bytes, dst: bytearray):
        i, pos, n = 0, 0, len(blob)
        while i < n:
            ctrl = blob[i]; i += 1
            if ctrl < 0x7f:
                pos += ctrl + 1
            elif ctrl == 0x7f:
                pos += blob[i] | (blob[i + 1] << 8); i += 2
            elif ctrl < 0xc0:
                rl = (ctrl & 0x3f) + 2
                v = blob[i]; i += 1
                dst[pos:pos + rl] = bytes([v]) * rl
                pos += rl
            else:
                ll = (ctrl & 0x3f) + 1
                dst[pos:pos + ll] = blob[i:i + ll]
                i += ll; pos += ll

    trans_ids = {"turn", "sit_down", "sit_up", "shelter"}
    out = {}
    for entry in clips:
        c = parsed[entry["clip"]]
        seg_start, seg_count = (c["segs"][entry["seg"]][0], c["segs"][entry["seg"]][1]) if entry["seg"] is not None else (0, c["fCount"])
        px = c["cropW"] * c["cropH"]
        idx = bytearray(px)
        f0 = seg_start
        while f0 > 0 and not (c["frames"][f0][3] & 1):
            f0 -= 1
        first_f = last_f = None
        min_l = min_r = min_t = min_b = 999
        total_bytes = 0
        alpha = c["alpha"]
        cw, ch = c["cropW"], c["cropH"]
        for f in range(f0, seg_start + seg_count):
            off, sz, raw_sz, fl = c["frames"][f]
            sl = pack_bytes[off:off + sz]
            rle = zlib.decompress(sl, -15) if (fl & 2) else sl
            delta_rle(rle, idx)
            if f >= seg_start:
                total_bytes += sz
                if f == seg_start:
                    first_f = bytes(idx)
                if f == seg_start + seg_count - 1:
                    last_f = bytes(idx)
                # Scan opaque bounds in canvas coords (248x279)
                for y in range(ch):
                    row_off = y * cw
                    for x in range(cw):
                        if alpha[idx[row_off + x]] > 16:
                            if x < min_l: min_l = x
                            if (cw - 1 - x) < min_r: min_r = cw - 1 - x
                            if y < min_t: min_t = y
                            if (ch - 1 - y) < min_b: min_b = ch - 1 - y
        # Add crop offsets to canvas edges for true clipping margin
        canvas_margin = min(
            min_l + c["cropX"],
            min_r + (248 - c["cropX"] - cw),
            min_t + c["cropY"],
            min_b + (279 - c["cropY"] - ch),
        ) if min_l < 999 else 0
        seam_diff = sum(1 for a, b in zip(first_f, last_f) if a != b) if (first_f and last_f) else 0
        out[entry["id"]] = {
            "kb": round(total_bytes / 1024.0, 1),
            "maxPx": px,
            "margin": int(canvas_margin),
            "seamDiff": int(seam_diff),
            "isTrans": entry["id"] in trans_ids,
        }
    return out


def build_html(pack_bytes: bytes, ab_data: dict, assets: list, skills: list, weather_art: dict, health: dict, updated_at: str) -> str:
    magic, ver, count, *_ = struct.unpack_from("<4sHH4I", pack_bytes)
    assert magic == b"CHIK" and ver == 3, f"Unsupported pack: {magic} v{ver}"
    pack_b64 = base64.b64encode(pack_bytes).decode("ascii")

    return f"""<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<title>小鸡手表 · 动画手册</title>
<style>
  * {{ box-sizing: border-box; }}
  body {{ margin:0; font-family:-apple-system, BlinkMacSystemFont, "PingFang SC", sans-serif; background:#f5f0e5; color:#382412; height:100vh; display:flex; overflow:hidden; }}
  aside {{ width:308px; background:#fffaf0; border-right:1px solid #e4d8c3; display:flex; flex-direction:column; flex-shrink:0; }}
  .side-head {{ padding:14px 14px 10px; border-bottom:1px solid #ede3d1; }}
  .side-head h1 {{ margin:0 0 3px; font-size:16px; }}
  .side-head .meta {{ font-size:11.5px; color:#866c50; }}
  .mode-tabs {{ display:grid; grid-template-columns:1fr 1fr; gap:6px; margin-top:10px; }}
  .mtab {{ border:1px solid #dccdb6; background:#fff; color:#6b5239; padding:6px 8px; border-radius:9px; cursor:pointer; font-size:12px; font-weight:700; text-align:center; }}
  .mtab.active {{ background:#ff992e; color:#fff; border-color:#ea721b; }}
  .search {{ width:100%; margin-top:8px; padding:7px 10px; border:1px solid #dccdb6; border-radius:8px; font-size:13px; background:#fff; outline:none; }}
  .search:focus {{ border-color:#f28f27; }}
  .filters {{ display:flex; gap:5px; margin-top:8px; flex-wrap:wrap; }}
  .fbtn {{ border:1px solid #e0d3bd; background:#fff; color:#6b5239; font-size:11.5px; padding:4px 8px; border-radius:999px; cursor:pointer; font-weight:600; }}
  .fbtn.active {{ background:#382412; color:#fff; border-color:#382412; }}
  .list {{ flex:1; overflow-y:auto; padding:8px; }}
  .item {{ padding:8px 10px; border-radius:10px; cursor:pointer; display:flex; justify-content:space-between; align-items:center; gap:8px; margin-bottom:4px; border:1px solid transparent; }}
  .item:hover {{ background:#f7efe0; }}
  .item.active {{ background:#fff2de; border-color:#f5ad56; }}
  .item-left {{ display:flex; align-items:center; gap:9px; min-width:0; flex:1; }}
  .item-left > div {{ min-width:0; overflow:hidden; }}
  .thumb {{ width:36px; height:42px; border-radius:6px; object-fit:cover; border:1px solid #e4d8c3; flex-shrink:0; background:#eee; }}
  .item-title {{ font-size:13px; font-weight:600; white-space:nowrap; overflow:hidden; text-overflow:ellipsis; }}
  .item-sub {{ font-size:11px; color:#8c7358; margin-top:2px; font-family:ui-monospace, Menlo, monospace; white-space:nowrap; overflow:hidden; text-overflow:ellipsis; }}
  .pill {{ font-size:10.5px; font-weight:700; padding:2px 6px; border-radius:999px; white-space:nowrap; flex-shrink:0; }}
  .pill.ab {{ background:#d5f2dc; color:#1d6a32; }}
  .pill.fr {{ background:#efe6d6; color:#775f46; }}
  .pill.sc {{ background:#e4eef8; color:#24527a; }}
  .pill.mg {{ background:#fce4ec; color:#ad1457; }}
  .pill.st {{ background:#fff0d4; color:#b45309; }}

  main {{ flex:1; display:flex; flex-direction:column; align-items:center; justify-content:flex-start; padding:20px 24px; overflow-y:auto; }}
  .panel {{ width:100%; max-width:880px; display:flex; flex-direction:column; align-items:center; }}
  .top-bar {{ width:100%; display:flex; justify-content:space-between; align-items:flex-end; margin-bottom:14px; gap:12px; flex-wrap:wrap; }}
  .top-bar h2 {{ margin:0; font-size:20px; }}
  .top-bar .sub {{ font-size:12.5px; color:#7c6348; margin-top:3px; }}
  .toggles {{ display:flex; gap:6px; flex-wrap:wrap; align-items:center; }}
  .tbtn {{ border:1px solid #d9cbb3; background:#fff; color:#4d351e; padding:5px 10px; border-radius:8px; cursor:pointer; font-size:12px; font-weight:600; }}
  .tbtn.active {{ background:#ff992e; color:#fff; border-color:#ea721b; }}
  select.tbtn {{ padding:5px 8px; outline:none; }}

  .stage {{ width:100%; display:grid; grid-template-columns:1fr; gap:16px; }}
  .stage.dual {{ grid-template-columns:1fr 1fr; }}
  .card {{ background:#fffdf8; border:1px solid #e5d8c2; border-radius:20px; padding:14px; display:flex; flex-direction:column; align-items:center; box-shadow:0 6px 20px rgba(80,55,30,0.05); }}
  .card.opt {{ background:#f3faf4; border-color:#b6deb9; }}
  .badge {{ font-size:12px; font-weight:700; padding:3px 10px; border-radius:999px; margin-bottom:10px; }}
  .badge.base {{ background:#efe6d6; color:#6c543c; }}
  .badge.opt {{ background:#d5f2dc; color:#1c6a32; }}

  .vp {{ position:relative; width:287px; height:351px; border-radius:28px; display:flex; align-items:center; justify-content:center; overflow:hidden; border:1px solid #dde4cf; background-size:100% 100%; background-position:center; }}
  .vp.bg-day {{ background:linear-gradient(#e6f3f8 0%, #eef6df 68%, #d7e7bf 100%); }}
  .vp.bg-night {{ background:linear-gradient(#1f273c 0%, #2d354f 70%, #23283b 100%); border-color:#3a4361; }}
  .vp.bg-white {{ background:#ffffff; border-color:#e5e5e5; }}
  .vp canvas {{ position:absolute; image-rendering:auto; }}
  .vp.zoom2 canvas {{ image-rendering:pixelated; }}
  .ground-line {{ position:absolute; left:16px; right:16px; height:1px; background:rgba(120,90,50,0.35); pointer-events:none; }}

  .info-bar {{ width:100%; margin-top:12px; background:#fffaf0; border:1px solid #e5d8c2; border-radius:12px; padding:10px 14px; font-size:12.5px; display:flex; justify-content:space-between; align-items:center; gap:12px; flex-wrap:wrap; }}
  .phase-tag {{ font-weight:700; color:#d96b14; }}
  .controls {{ width:100%; margin-top:10px; display:flex; align-items:center; gap:8px; flex-wrap:wrap; }}
  button.ctrl {{ border:1px solid #d9cbb3; background:#fff; color:#4b331d; padding:6px 11px; border-radius:8px; cursor:pointer; font-size:12.5px; font-weight:600; }}
  button.ctrl.active {{ background:#382412; color:#fff; border-color:#382412; }}
  input[type=range] {{ flex:1; min-width:160px; accent-color:#ff992e; }}
  .summary {{ width:100%; margin-top:10px; font-size:12.5px; color:#5a432c; line-height:1.6; background:#fff; border:1px solid #eadfcd; border-radius:10px; padding:11px 14px; display:none; }}
  .health-row {{ width:100%; margin-top:8px; display:flex; gap:6px; flex-wrap:wrap; align-items:center; }}
  .hpill {{ font-size:11.5px; font-weight:700; padding:3px 9px; border-radius:999px; border:1px solid transparent; }}
  .hpill.ok {{ background:#e4f7ea; color:#186330; border-color:#bde5ca; }}
  .hpill.warn {{ background:#fff3d6; color:#9a5b00; border-color:#f3d28b; }}
  .hpill.bad {{ background:#fde4e4; color:#a61b1b; border-color:#f5b8b8; }}
  .hpill.info {{ background:#f2ece2; color:#5c4732; border-color:#e0d4c0; }}
  .review-bar {{ width:100%; margin-top:10px; background:#fffdf8; border:1px solid #e5d8c2; border-radius:12px; padding:9px 12px; display:flex; gap:8px; align-items:center; flex-wrap:wrap; }}
  .rbtn {{ border:1px solid #d9cbb3; background:#fff; color:#4b331d; padding:5px 10px; border-radius:8px; cursor:pointer; font-size:12px; font-weight:700; }}
  .rbtn.pass.active {{ background:#1f7a3e; color:#fff; border-color:#1f7a3e; }}
  .rbtn.fix.active {{ background:#c9402e; color:#fff; border-color:#c9402e; }}
  .rnote {{ flex:1; min-width:160px; border:1px solid #dccdb6; border-radius:8px; padding:5px 9px; font-size:12.5px; background:#fff; outline:none; }}
  .rnote:focus {{ border-color:#f28f27; }}
  #cvInteract {{ cursor:pointer; }}

  /* Story chain strip */
  .chain {{ display:flex; gap:6px; flex-wrap:wrap; width:100%; margin-bottom:10px; }}
  .cstep {{ padding:4px 10px; border-radius:999px; font-size:12px; font-weight:600; background:#efe6d6; color:#6b5239; }}
  .cstep.active {{ background:#ff992e; color:#fff; }}

  /* Design Asset Panel */
  .scene-stage {{ width:100%; background:#fffdf8; border:1px solid #e5d8c2; border-radius:22px; padding:22px; display:flex; flex-direction:column; align-items:center; box-shadow:0 6px 20px rgba(80,55,30,0.05); }}
  .watch-frame {{ position:relative; display:inline-flex; align-items:center; justify-content:center; overflow:hidden; transition:border-radius 0.2s, box-shadow 0.2s; }}
  .watch-frame.checker {{ background:repeating-conic-gradient(#e7e3d8 0% 25%, #f9f7f2 0% 50%) 50% / 18px 18px; border:1px solid #ddd4c3; border-radius:12px; }}
  .watch-frame.watch-mask {{ width:328px; height:402px; border-radius:88px; box-shadow:0 0 0 8px #26221e, 0 14px 32px rgba(0,0,0,0.22); }}
  .watch-frame.watch-mask img {{ width:100%; height:100%; object-fit:cover; }}
  .watch-frame:not(.watch-mask) img {{ max-width:100%; max-height:480px; border-radius:12px; display:block; }}
  .safe-guide {{ position:absolute; inset:10px; border:1.5px dashed rgba(255,120,40,0.75); border-radius:80px; pointer-events:none; display:none; }}
  .watch-frame.watch-mask.show-safe .safe-guide {{ display:block; }}
  .scene-meta {{ width:100%; margin-top:14px; display:grid; grid-template-columns:repeat(auto-fit, minmax(180px, 1fr)); gap:10px; }}
  .meta-box {{ background:#fffaf0; border:1px solid #eadfcd; border-radius:10px; padding:9px 12px; font-size:12px; }}
  .meta-box .k {{ color:#8b7256; font-size:11px; margin-bottom:2px; }}
  .meta-box .v {{ font-weight:600; word-break:break-all; }}

  /* Spec & Skill Doc Panel */
  .doc-card {{ width:100%; background:#fffdf8; border:1px solid #e5d8c2; border-radius:18px; padding:22px 26px; line-height:1.68; font-size:13.5px; box-shadow:0 6px 20px rgba(80,55,30,0.04); }}
  .doc-card h3 {{ margin:0 0 10px; font-size:18px; border-bottom:1px solid #eee3d0; padding-bottom:8px; }}
  .doc-card h4 {{ margin:18px 0 8px; font-size:15px; color:#b45309; }}
  .doc-card h5 {{ margin:12px 0 6px; font-size:13.5px; }}
  .doc-card p {{ margin:6px 0; }}
  .doc-card ul {{ margin:6px 0 10px; padding-left:20px; }}
  .doc-card li {{ margin:4px 0; }}
  .doc-card code {{ background:#f4ece0; padding:1px 5px; border-radius:4px; font-size:12px; font-family:ui-monospace, Menlo, monospace; }}
  .doc-card table {{ width:100%; border-collapse:collapse; margin:10px 0 14px; font-size:12.5px; }}
  .doc-card th, .doc-card td {{ border:1px solid #e6dac5; padding:7px 9px; text-align:left; vertical-align:top; }}
  .doc-card th {{ background:#faf3e6; font-weight:700; }}
  .doc-src {{ font-size:11.5px; color:#8b7256; margin-bottom:10px; font-family:ui-monospace, Menlo, monospace; }}
</style>
</head>
<body>
<aside>
  <div class="side-head">
    <h1>小鸡手表 · 动画手册</h1>
    <div class="meta">更新：{updated_at}（北京时间）</div>
    <div class="mode-tabs">
      <button class="mtab" data-mode="design">1. 设定图</button>
      <button class="mtab active" data-mode="anim">2. 动画·自发</button>
      <button class="mtab" data-mode="interact">3. 互动</button>
      <button class="mtab" data-mode="skills">4. 规范技能</button>
    </div>
    <input class="search" id="search" placeholder="搜索设定、动作、情节或规则...">
    <div class="filters" id="filters"></div>
  </div>
  <div class="list" id="list"></div>
</aside>

<main>
  <!-- Player Panel (shared by 2.动画·自发 & 3.互动) -->
  <div class="panel" id="playerPanel">
    <div class="top-bar">
      <div>
        <h2 id="title">加载 CHIK v3 资源包...</h2>
        <div class="sub" id="subtitle"></div>
      </div>
      <div class="toggles">
        <button class="tbtn" id="btnMirror">镜像翻转</button>
        <button class="tbtn" id="btnZoom">2x 放大查边缘</button>
        <button class="tbtn active" id="btnGround">脚底线</button>
        <select class="tbtn" id="bgSelect" title="选择动画背景"></select>
      </div>
    </div>

    <div class="chain" id="chainBar" style="display:none"></div>

    <div class="stage" id="stage">
      <div class="card">
        <div class="badge base" id="badgeBase">现有（CHIK v3）</div>
        <div class="vp bg-day" id="vpBase"><div class="ground-line" id="glBase"></div><canvas id="cvBase" width="248" height="279"></canvas></div>
      </div>
      <div class="card opt" id="cardOpt" style="display:none">
        <div class="badge opt">改动后 · 待确认（{updated_at}）</div>
        <div class="vp bg-day" id="vpOpt"><div class="ground-line" id="glOpt"></div><canvas id="cvOpt" width="248" height="279"></canvas></div>
      </div>
    </div>

    <div class="info-bar">
      <span>帧：<strong id="frameInfo">0 / 0</strong></span>
      <span id="clipSpec">-</span>
      <span class="phase-tag" id="phaseTag"></span>
    </div>
    <div class="health-row" id="healthRow" style="display:none"></div>

    <div class="controls">
      <button class="ctrl" id="btnPlay">暂停</button>
      <button class="ctrl" id="btnPrev">← 上一帧</button>
      <button class="ctrl" id="btnNext">下一帧 →</button>
      <button class="ctrl active" data-speed="1">1x</button>
      <button class="ctrl" data-speed="0.5">0.5x</button>
      <button class="ctrl" data-speed="0.25">0.25x</button>
      <input type="range" id="scrubber" min="0" max="1" value="0">
    </div>
    <div class="review-bar" id="reviewBar" style="display:none">
      <button class="rbtn pass" id="btnRevPass">✓ 采纳</button>
      <button class="rbtn fix" id="btnRevFix">✗ 待改</button>
      <input class="rnote" id="revNote" placeholder="可选：记一句修改意见（自动保存在本机）...">
      <button class="rbtn" id="btnRevCopy">复制评审清单</button>
    </div>
    <div class="summary" id="summary"></div>
  </div>

  <!-- 1. Design Asset Viewer -->
  <div class="panel" id="designPanel" style="display:none">
    <div class="top-bar">
      <div>
        <h2 id="scTitle">设定图</h2>
        <div class="sub" id="scNote"></div>
      </div>
      <div class="toggles">
        <button class="tbtn active" id="btnWatchMask">手表圆角遮罩 (111px)</button>
        <button class="tbtn" id="btnSafeGuide">安全区虚线</button>
      </div>
    </div>
    <div class="scene-stage">
      <div class="watch-frame watch-mask" id="watchFrame">
        <img id="scImg" alt="asset">
        <div class="safe-guide"></div>
      </div>
      <div class="scene-meta">
        <div class="meta-box"><div class="k">分类</div><div class="v" id="scGroup">-</div></div>
        <div class="meta-box"><div class="k">原始分辨率</div><div class="v" id="scDim">-</div></div>
        <div class="meta-box"><div class="k">透明通道</div><div class="v" id="scAlpha">-</div></div>
        <div class="meta-box"><div class="k">项目路径</div><div class="v" id="scPath">-</div></div>
      </div>
    </div>
  </div>

  <!-- Live Weather & Day-Night Studio (2. 动画·自发 -> 场景天气) -->
  <div class="panel" id="skyPanel" style="display:none">
    <div class="top-bar">
      <div>
        <h2 id="skyTitle">场景与天气实时演播室</h2>
        <div class="sub" id="skySub">1:1 复刻 chick_sky.h · 410×502 实时渲染</div>
      </div>
      <div class="toggles">
        <button class="tbtn active" id="btnSkyClock">模拟表盘时钟</button>
        <button class="tbtn active" id="btnSkyMask">手表圆角</button>
        <button class="tbtn active" id="btnSkyChick">叠加小鸡</button>
      </div>
    </div>
    <div class="scene-stage">
      <div class="watch-frame watch-mask" id="skyFrame" style="width:328px;height:402px;">
        <canvas id="cvSky" width="410" height="502" style="width:328px;height:402px;display:block;"></canvas>
      </div>
      <div class="info-bar" style="margin-top:14px;">
        <span>时间：<strong id="skyTimeTxt">07:00</strong></span>
        <span id="skyLightTxt">warm=0 · dark=0</span>
        <span class="phase-tag" id="skyWeatherTxt">晴天</span>
      </div>
      <div class="controls">
        <button class="ctrl" id="btnSkyAuto">自动流逝</button>
        <button class="ctrl" data-w="clear">晴天</button>
        <button class="ctrl" data-w="cloud">多云</button>
        <button class="ctrl" data-w="rain">阵雨避雨</button>
        <button class="ctrl" data-w="after">雨后踩水</button>
        <input type="range" id="skyTimeRange" min="0" max="1439" value="420">
      </div>
      <div class="summary" id="skyDesc" style="display:block;"></div>
    </div>
  </div>

  <!-- Live Interactive Studio (3. 互动 -> 日间鸡舍食盆 / 抓蝴蝶 / 拍萤火虫) -->
  <div class="panel" id="interactPanel" style="display:none">
    <div class="top-bar">
      <div>
        <h2 id="intTitle">互动实时演播室</h2>
        <div class="sub" id="intSub">点击画面直接试玩 · 410×502 实屏比例</div>
      </div>
      <div class="toggles">
        <button class="tbtn active" id="btnIntClock">模拟表盘时钟</button>
        <button class="tbtn active" id="btnIntMask">手表圆角</button>
        <button class="tbtn active" id="btnIntGuide">交互热区提示</button>
      </div>
    </div>
    <div class="scene-stage">
      <div class="watch-frame watch-mask" id="intFrame" style="width:328px;height:402px;">
        <canvas id="cvInteract" width="410" height="502" style="width:328px;height:402px;display:block;"></canvas>
      </div>
      <div class="info-bar" style="margin-top:14px;">
        <span>状态：<strong id="intStatus">-</strong></span>
        <span id="intMetric">-</span>
        <span class="phase-tag" id="intHint">直接点击画面互动</span>
      </div>
      <div class="controls" id="intControls"></div>
      <div class="summary" id="intDesc" style="display:block;"></div>
    </div>
  </div>

  <!-- Info / Doc Panel (4.规范与技能) -->
  <div class="panel" id="docPanel" style="display:none">
    <div class="top-bar">
      <div>
        <h2 id="docTitle">规范与技能</h2>
        <div class="sub" id="docSub"></div>
      </div>
    </div>
    <div class="doc-card">
      <div class="doc-src" id="docSrc"></div>
      <div id="docBody"></div>
    </div>
  </div>
</main>

<script>
const CLIPS        = {json.dumps(CLIPS, ensure_ascii=False)};
const STORIES      = {json.dumps(STORIES, ensure_ascii=False)};
const SCENE_ANIMS  = {json.dumps(SCENE_ANIMS, ensure_ascii=False)};
const INTERACTIONS = {json.dumps(INTERACTIONS, ensure_ascii=False)};
const ASSETS       = {json.dumps(assets, ensure_ascii=False)};
const AB_DATA      = {json.dumps(ab_data, ensure_ascii=False)};
const SKILL_DOCS   = {json.dumps(skills, ensure_ascii=False)};
const WEATHER_ART  = {json.dumps(weather_art, ensure_ascii=False)};
const HEALTH       = {json.dumps(health, ensure_ascii=False)};
const PACK_B64     = "{pack_b64}";

const CLIP_MAP = Object.fromEntries(CLIPS.map(c => [c.id, c]));

// --- Pure Synchronous RFC 1951 Raw Deflate ---
const INF_LBASE = [3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258];
const INF_LEXT  = [0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0];
const INF_DBASE = [1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577];
const INF_DEXT  = [0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13];
const INF_CLORD = [16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15];

function buildHuff(lens, n) {{
  const cnt = new Int32Array(16), offs = new Int32Array(16);
  let maxL = 0;
  for (let i = 0; i < n; i++) {{ cnt[lens[i]]++; if (lens[i] > maxL) maxL = lens[i]; }}
  cnt[0] = 0;
  for (let i = 1; i < 16; i++) offs[i] = offs[i-1] + cnt[i-1];
  const sym = new Int32Array(n);
  for (let i = 0; i < n; i++) if (lens[i]) sym[offs[lens[i]]++] = i;
  return {{ cnt, sym, maxL }};
}}

function inflateRawSync(src, outLen) {{
  const out = new Uint8Array(outLen);
  let op = 0, sp = 0, bbuf = 0, bcnt = 0;
  const bits = n => {{
    while (bcnt < n) {{ bbuf |= src[sp++] << bcnt; bcnt += 8; }}
    const v = bbuf & ((1 << n) - 1);
    bbuf >>>= n; bcnt -= n;
    return v;
  }};
  const dec = h => {{
    let code = 0, first = 0, idx = 0;
    for (let l = 1; l <= h.maxL; l++) {{
      code |= bits(1);
      const c = h.cnt[l];
      if (code - c < first) return h.sym[idx + (code - first)];
      idx += c; first = (first + c) << 1; code <<= 1;
    }}
    throw new Error("Bad Huffman code");
  }};
  const fixLit = (() => {{
    const a = new Uint8Array(288);
    a.fill(8,0,144); a.fill(9,144,256); a.fill(7,256,280); a.fill(8,280,288);
    return buildHuff(a, 288);
  }})();
  const fixDist = (() => {{ const a = new Uint8Array(32); a.fill(5); return buildHuff(a, 32); }})();
  let bfinal = 0;
  while (!bfinal) {{
    bfinal = bits(1);
    const btype = bits(2);
    if (btype === 0) {{
      bbuf = 0; bcnt = 0;
      const len = src[sp] | (src[sp+1] << 8); sp += 4;
      out.set(src.subarray(sp, sp + len), op); op += len; sp += len;
    }} else {{
      let lH = fixLit, dH = fixDist;
      if (btype === 2) {{
        const hlit = bits(5) + 257, hdist = bits(5) + 1, hclen = bits(4) + 4;
        const cl = new Uint8Array(19);
        for (let i = 0; i < hclen; i++) cl[INF_CLORD[i]] = bits(3);
        const clH = buildHuff(cl, 19);
        const lens = new Uint8Array(hlit + hdist);
        for (let i = 0; i < hlit + hdist; ) {{
          const s = dec(clH);
          if (s < 16) lens[i++] = s;
          else if (s === 16) {{ let r = bits(2) + 3; const v = lens[i-1]; while (r--) lens[i++] = v; }}
          else if (s === 17) {{ let r = bits(3) + 3; while (r--) lens[i++] = 0; }}
          else {{ let r = bits(7) + 11; while (r--) lens[i++] = 0; }}
        }}
        lH = buildHuff(lens, hlit);
        dH = buildHuff(lens.subarray(hlit), hdist);
      }}
      for (;;) {{
        const s = dec(lH);
        if (s < 256) out[op++] = s;
        else if (s === 256) break;
        else {{
          const li = s - 257;
          const len = INF_LBASE[li] + (INF_LEXT[li] ? bits(INF_LEXT[li]) : 0);
          const di = dec(dH);
          const dist = INF_DBASE[di] + (INF_DEXT[di] ? bits(INF_DEXT[di]) : 0);
          for (let k = 0; k < len; k++) out[op] = out[op++ - dist];
        }}
      }}
    }}
  }}
  return out;
}}

// --- Pure JS CHIK v3 Decoder ---
let PACK = null;
function b64ToBytes(b64) {{
  const bin = atob(b64);
  const out = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i);
  return out;
}}
function deltaRleDecode(blob, dst, expectedPx) {{
  let i = 0, pos = 0;
  while (i < blob.length) {{
    const ctrl = blob[i++];
    if (ctrl < 0x7f) pos += ctrl + 1;
    else if (ctrl === 0x7f) {{ const sl = blob[i] | (blob[i+1] << 8); i += 2; pos += sl; }}
    else if (ctrl < 0xc0) {{ const rl = (ctrl & 0x3f) + 2; dst.fill(blob[i++], pos, pos + rl); pos += rl; }}
    else {{ const ll = (ctrl & 0x3f) + 1; dst.set(blob.subarray(i, i + ll), pos); i += ll; pos += ll; }}
  }}
  if (pos !== expectedPx) throw new Error("RLE mismatch " + pos + " vs " + expectedPx);
}}
function parsePack(buf) {{
  const dv = new DataView(buf.buffer, buf.byteOffset, buf.byteLength);
  const clipCount = dv.getUint16(6, true);
  const clips = [];
  for (let i = 0; i < clipCount; i++) {{
    const o = 24 + i * 40;
    const c = {{
      id: dv.getUint16(o, true), flags: dv.getUint16(o+2, true),
      srcW: dv.getUint16(o+4, true), srcH: dv.getUint16(o+6, true),
      cropX: dv.getUint16(o+8, true), cropY: dv.getUint16(o+10, true),
      cropW: dv.getUint16(o+12, true), cropH: dv.getUint16(o+14, true),
      frameCount: dv.getUint16(o+16, true), frameMs: dv.getUint16(o+18, true),
      palCount: dv.getUint16(o+20, true), segCount: dv.getUint16(o+22, true),
      palOff: dv.getUint32(o+24, true), ftblOff: dv.getUint32(o+28, true),
      segOff: dv.getUint32(o+32, true), payloadBytes: dv.getUint32(o+36, true),
    }};
    c.pal = new Uint8ClampedArray(256 * 4);
    for (let k = 0; k < c.palCount; k++) {{
      const p = c.palOff + k * 3, z = buf[p] | (buf[p+1] << 8);
      c.pal[k*4]   = Math.round(((z >> 11) & 31) * 255 / 31);
      c.pal[k*4+1] = Math.round(((z >> 5) & 63) * 255 / 63);
      c.pal[k*4+2] = Math.round((z & 31) * 255 / 31);
      c.pal[k*4+3] = buf[p+2];
    }}
    c.segs = [];
    for (let s = 0; s < c.segCount; s++) {{
      const so = c.segOff + s * 8;
      c.segs.push({{ start: dv.getUint16(so, true), count: dv.getUint16(so+2, true), loop: buf[so+4] !== 0 }});
    }}
    c.frames = [];
    for (let f = 0; f < c.frameCount; f++) {{
      const fo = c.ftblOff + f * 12;
      c.frames.push({{ off: dv.getUint32(fo, true), size: dv.getUint32(fo+4, true), rawSize: dv.getUint16(fo+8, true), flags: dv.getUint16(fo+10, true) }});
    }}
    clips.push(c);
  }}
  return {{ buf, clips }};
}}

const DECODED_CACHE = new Map();
function decodeClip(entry) {{
  if (DECODED_CACHE.has(entry.id)) return DECODED_CACHE.get(entry.id);
  const clip = PACK.clips[entry.clip];
  const seg = entry.seg !== null ? clip.segs[entry.seg] : {{ start: 0, count: clip.frameCount }};
  const px = clip.cropW * clip.cropH;
  const idx = new Uint8Array(px);
  let fStart = seg.start;
  while (fStart > 0 && !(clip.frames[fStart].flags & 1)) fStart--;
  const canvases = [];
  for (let f = fStart; f < seg.start + seg.count; f++) {{
    const fe = clip.frames[f];
    const slice = PACK.buf.subarray(fe.off, fe.off + fe.size);
    const rle = (fe.flags & 2) ? inflateRawSync(slice, fe.rawSize) : slice;
    deltaRleDecode(rle, idx, px);
    if (f >= seg.start) {{
      const fc = document.createElement("canvas");
      fc.width = 248; fc.height = 279;
      const fctx = fc.getContext("2d");
      const imgData = fctx.createImageData(clip.cropW, clip.cropH);
      const d = imgData.data, pal = clip.pal;
      for (let i = 0; i < px; i++) {{
        const k = idx[i] * 4;
        d[i*4] = pal[k]; d[i*4+1] = pal[k+1]; d[i*4+2] = pal[k+2]; d[i*4+3] = pal[k+3];
      }}
      fctx.putImageData(imgData, clip.cropX, clip.cropY);
      canvases.push(fc);
    }}
  }}
  const res = {{ bitmaps: canvases, frameMs: clip.frameMs || 33, crop: [clip.cropX, clip.cropY, clip.cropW, clip.cropH] }};
  DECODED_CACHE.set(entry.id, res);
  return res;
}}

const OPT_CACHE = new Map();
async function loadOptImages(id) {{
  if (!AB_DATA[id]) return null;
  if (OPT_CACHE.has(id)) return OPT_CACHE.get(id);
  const imgs = await Promise.all(AB_DATA[id].frames.map(b64 => new Promise(resolve => {{
    const im = new Image(); im.onload = () => resolve(im);
    im.src = "data:image/png;base64," + b64;
  }})));
  OPT_CACHE.set(id, imgs);
  return imgs;
}}

// --- UI State ---
let mode = "anim"; // design | anim | interact | skills
let curFilter = "all", activeId = null;
let curFrames = [], curOptImgs = null, curAbId = null, curFrameMs = 40, curStorySpans = null;
let frame = 0, playing = true, speed = 1, mirror = false, zoom2 = false, showGround = true, bgIdx = 0;
let watchMask = true, safeGuide = false, curAsset = null;

const GROUP_LABELS = {{ char: "角色设定", scene: "场景原画", prop: "道具/图层" }};
const BGS = [
  {{ id: "day",   cls: "bg-day",   label: "底色 · 柔和草地", img: null }},
  {{ id: "night", cls: "bg-night", label: "底色 · 夜间深蓝", img: null }},
  {{ id: "white", cls: "bg-white", label: "底色 · 纯白查边缘", img: null }},
  ...ASSETS.filter(s => s.group === "scene").map(s => ({{
    id: s.id, cls: "", label: "场景 · " + s.name.replace(/原画.*/, ""), img: s.src,
    groundY: s.id.includes("night") ? 412 : 446,
    petX: s.id.includes("night") ? 245 : 205,
  }})),
];
const bgSelect = document.getElementById("bgSelect");
BGS.forEach((b, idx) => {{
  const o = document.createElement("option"); o.value = String(idx); o.textContent = b.label;
  bgSelect.appendChild(o);
}});

const listEl = document.getElementById("list");
const filtersEl = document.getElementById("filters");
const playerPanel = document.getElementById("playerPanel");
const designPanel = document.getElementById("designPanel");
const skyPanel = document.getElementById("skyPanel");
const interactPanel = document.getElementById("interactPanel");
const docPanel = document.getElementById("docPanel");
const healthRow = document.getElementById("healthRow");
const reviewBar = document.getElementById("reviewBar");
const revNote = document.getElementById("revNote");
const btnRevPass = document.getElementById("btnRevPass");
const btnRevFix = document.getElementById("btnRevFix");
const btnRevCopy = document.getElementById("btnRevCopy");
const REV_KEY = "chick_watch_anim_reviews_v1";
let reviews = {{}};
try {{ reviews = JSON.parse(localStorage.getItem(REV_KEY) || "{{}}"); }} catch (e) {{ reviews = {{}}; }}
let curReviewId = null;

function saveReviews() {{
  try {{ localStorage.setItem(REV_KEY, JSON.stringify(reviews)); }} catch (e) {{}}
}}
function renderReviewBar(clipId) {{
  curReviewId = clipId;
  if (!clipId) {{ reviewBar.style.display = "none"; return; }}
  reviewBar.style.display = "flex";
  const r = reviews[clipId] || {{ status: "", note: "" }};
  btnRevPass.classList.toggle("active", r.status === "pass");
  btnRevFix.classList.toggle("active", r.status === "fix");
  revNote.value = r.note || "";
}}
function renderHealth(clipId) {{
  const h = HEALTH[clipId];
  if (!h) {{ healthRow.style.display = "none"; return; }}
  healthRow.style.display = "flex";
  const seamPill = h.isTrans
    ? `<span class="hpill info">衔接过渡段</span>`
    : (h.seamDiff === 0
      ? `<span class="hpill ok">✓ 首尾无缝 (0px)</span>`
      : `<span class="hpill warn">首尾差 ${{h.seamDiff}}px</span>`);
  const marginCls = h.margin >= 3 ? "ok" : (h.margin >= 1 ? "warn" : "bad");
  const marginTxt = h.margin >= 3 ? `✓ 四边留白 ${{h.margin}}px` : (h.margin >= 1 ? `留白偏紧 ${{h.margin}}px` : `✗ 贴边削边风险 (0px)`);
  const pxPct = Math.round(h.maxPx * 100 / 47432);
  healthRow.innerHTML = seamPill +
    `<span class="hpill ${{marginCls}}">${{marginTxt}}</span>` +
    `<span class="hpill info">包体 ${{h.kb}} KB</span>` +
    `<span class="hpill info">单帧像素 ${{h.maxPx}} (${{pxPct}}% 峰值)</span>`;
}}
btnRevPass.onclick = () => {{
  if (!curReviewId) return;
  const r = reviews[curReviewId] || {{ status: "", note: "" }};
  r.status = r.status === "pass" ? "" : "pass";
  reviews[curReviewId] = r; saveReviews(); renderReviewBar(curReviewId); renderList();
}};
btnRevFix.onclick = () => {{
  if (!curReviewId) return;
  const r = reviews[curReviewId] || {{ status: "", note: "" }};
  r.status = r.status === "fix" ? "" : "fix";
  reviews[curReviewId] = r; saveReviews(); renderReviewBar(curReviewId); renderList();
}};
revNote.oninput = () => {{
  if (!curReviewId) return;
  const r = reviews[curReviewId] || {{ status: "", note: "" }};
  r.note = revNote.value;
  reviews[curReviewId] = r; saveReviews();
}};
btnRevCopy.onclick = async () => {{
  const lines = [];
  CLIPS.forEach(c => {{
    const r = reviews[c.id];
    if (!r || (!r.status && !(r.note && r.note.trim()))) return;
    const tag = r.status === "pass" ? "[采纳]" : r.status === "fix" ? "[待改]" : "[备注]";
    lines.push(`- ${{tag}} ${{c.name}} (${{c.id}})${{r.note && r.note.trim() ? "：" + r.note.trim() : ""}}`);
  }});
  const text = lines.length ? ("动画手册评审意见：\\n" + lines.join("\\n")) : "暂无已勾选的评审项（请先点击「采纳」或「待改」）";
  try {{ await navigator.clipboard.writeText(text); }} catch (e) {{}}
  btnRevCopy.textContent = lines.length ? `已复制 (${{lines.length}} 条)` : "暂无勾选";
  setTimeout(() => btnRevCopy.textContent = "复制评审清单", 1600);
}};
const chainBar = document.getElementById("chainBar");
const stageEl = document.getElementById("stage");
const cardOpt = document.getElementById("cardOpt");
const cvBase = document.getElementById("cvBase"), ctxBase = cvBase.getContext("2d");
const cvOpt = document.getElementById("cvOpt"), ctxOpt = cvOpt.getContext("2d");
const vpBase = document.getElementById("vpBase"), vpOpt = document.getElementById("vpOpt");
const glBase = document.getElementById("glBase"), glOpt = document.getElementById("glOpt");
const scrubber = document.getElementById("scrubber");
const frameInfo = document.getElementById("frameInfo");
const clipSpec = document.getElementById("clipSpec");
const phaseTag = document.getElementById("phaseTag");
const summaryEl = document.getElementById("summary");

function showOnly(panel) {{
  [playerPanel, designPanel, skyPanel, interactPanel, docPanel].forEach(p => p.style.display = p === panel ? "flex" : "none");
}}

function setBgById(id) {{
  const idx = BGS.findIndex(b => b.id === id);
  if (idx >= 0) {{ bgIdx = idx; bgSelect.value = String(idx); updateViewportStyle(); }}
}}

function updateViewportStyle() {{
  const vpW = 287, vpH = 351, watchScale = vpW / 410;
  const bg = BGS[bgIdx] || BGS[0];
  let drawW, drawH, leftPx, topPx, groundFromTop;
  if (zoom2) {{
    const z = 1.55;
    drawW = 248 * z; drawH = 279 * z;
    leftPx = (vpW - drawW) / 2; topPx = (vpH - drawH) / 2;
    groundFromTop = topPx + 255 * z;
  }} else if (bg.img) {{
    drawW = 248 * watchScale; drawH = 279 * watchScale;
    const petX = (bg.petX || 205) * watchScale;
    groundFromTop = (bg.groundY || 446) * watchScale;
    leftPx = petX - drawW / 2; topPx = groundFromTop - 255 * watchScale;
  }} else {{
    drawW = 248; drawH = 279;
    leftPx = (vpW - drawW) / 2; topPx = (vpH - drawH) / 2;
    groundFromTop = topPx + 255;
  }}
  [cvBase, cvOpt].forEach(cv => {{
    cv.style.width = drawW.toFixed(1) + "px"; cv.style.height = drawH.toFixed(1) + "px";
    cv.style.left = leftPx.toFixed(1) + "px"; cv.style.top = topPx.toFixed(1) + "px";
  }});
  [vpBase, vpOpt].forEach(vp => {{
    vp.classList.toggle("zoom2", zoom2);
    vp.classList.remove("bg-day", "bg-night", "bg-white");
    if (bg.img) vp.style.background = `url("${{bg.img}}") center / 100% 100% no-repeat`;
    else {{ vp.style.background = ""; vp.classList.add(bg.cls); }}
  }});
  [glBase, glOpt].forEach(gl => {{
    gl.style.display = showGround ? "block" : "none";
    gl.style.top = groundFromTop.toFixed(1) + "px";
  }});
}}

function drawFrame() {{
  if (!curFrames.length) return;
  const n = curFrames.length;
  frame = ((frame % n) + n) % n;
  ctxBase.clearRect(0, 0, 248, 279);
  ctxBase.save();
  if (mirror) {{ ctxBase.translate(248, 0); ctxBase.scale(-1, 1); }}
  ctxBase.drawImage(curFrames[frame], 0, 0);
  ctxBase.restore();

  if (curOptImgs && curAbId) {{
    ctxOpt.clearRect(0, 0, 248, 279);
    ctxOpt.save();
    if (mirror) {{ ctxOpt.translate(248, 0); ctxOpt.scale(-1, 1); }}
    ctxOpt.drawImage(curOptImgs[frame % curOptImgs.length], 40, 56);
    ctxOpt.restore();
    let tag = "";
    for (const [s, e, label] of AB_DATA[curAbId].phases) {{ if (frame >= s && frame < e) {{ tag = label; break; }} }}
    phaseTag.textContent = tag;
  }} else if (curStorySpans) {{
    let activeStep = 0;
    curStorySpans.forEach((sp, i) => {{ if (frame >= sp.start && frame < sp.end) activeStep = i; }});
    [...chainBar.children].forEach((el, i) => el.classList.toggle("active", i === activeStep));
    phaseTag.textContent = "当前段：" + curStorySpans[activeStep].name;
  }} else {{
    phaseTag.textContent = "";
  }}
  frameInfo.textContent = frame + " / " + (n - 1);
  scrubber.max = n - 1;
  scrubber.value = frame;
}}

async function openSingleClip(entry, extraSummary, preferredBg) {{
  showOnly(playerPanel);
  activeId = entry._itemId || entry.id;
  frame = 0; curStorySpans = null; chainBar.style.display = "none";
  document.getElementById("title").textContent = (entry._title || entry.name) + " (" + entry.id + ")";
  renderList();
  try {{
    const dec = decodeClip(entry);
    curFrames = dec.bitmaps; curFrameMs = dec.frameMs;
    curAbId = AB_DATA[entry.id] ? entry.id : null;
    curOptImgs = curAbId ? await loadOptImages(entry.id) : null;
    const hasAb = !!curOptImgs;
    stageEl.classList.toggle("dual", hasAb);
    cardOpt.style.display = hasAb ? "flex" : "none";
    document.getElementById("badgeBase").textContent = hasAb ? "A · 现有 (CHIK v3)" : "现有 (CHIK v3)";
    const fps = Math.round(1000 / curFrameMs);
    document.getElementById("subtitle").textContent =
      (entry._sub ? entry._sub + " · " : "") + `clip #${{entry.clip}}${{entry.seg !== null ? " · seg " + entry.seg : ""}} · ${{curFrames.length}} 帧 · ${{fps}}fps`;
    clipSpec.textContent = `裁剪框: [${{dec.crop.join(", ")}}]`;
    renderHealth(entry.id);
    renderReviewBar(entry.id);
    const notes = [];
    if (extraSummary) notes.push(extraSummary);
    if (hasAb) notes.push("B 版优化要点：" + AB_DATA[entry.id].summary);
    summaryEl.style.display = notes.length ? "block" : "none";
    summaryEl.innerHTML = notes.join("<br>");
    if (preferredBg) setBgById(preferredBg);
    drawFrame();
  }} catch (err) {{
    document.getElementById("subtitle").textContent = "解码出错: " + err.message;
  }}
}}

function openStory(st) {{
  showOnly(playerPanel);
  activeId = st.id; frame = 0; curOptImgs = null; curAbId = null;
  stageEl.classList.remove("dual"); cardOpt.style.display = "none";
  document.getElementById("badgeBase").textContent = "情节串联预览 (CHIK v3)";
  document.getElementById("title").textContent = st.name;
  document.getElementById("subtitle").textContent = st.tag;
  const all = [], spans = [];
  chainBar.innerHTML = ""; chainBar.style.display = "flex";
  st.steps.forEach(cid => {{
    const c = CLIP_MAP[cid];
    const dec = decodeClip(c);
    spans.push({{ start: all.length, end: all.length + dec.bitmaps.length, name: c.name }});
    all.push(...dec.bitmaps);
    const pill = document.createElement("span");
    pill.className = "cstep"; pill.textContent = c.name + " (" + dec.bitmaps.length + "f)";
    chainBar.appendChild(pill);
  }});
  curFrames = all; curFrameMs = 40; curStorySpans = spans;
  clipSpec.textContent = `串联 ${{st.steps.length}} 段 · 共 ${{all.length}} 帧`;
  renderHealth(null);
  renderReviewBar(null);
  summaryEl.style.display = "block"; summaryEl.textContent = st.desc;
  setBgById(st.bg || "day");
  renderList();
  drawFrame();
}}

function openDesignAsset(a) {{
  showOnly(designPanel);
  activeId = a.id; curAsset = a;
  document.getElementById("scTitle").textContent = a.name;
  document.getElementById("scNote").textContent = a.note;
  document.getElementById("scImg").src = a.src;
  document.getElementById("scGroup").textContent = GROUP_LABELS[a.group] || a.group;
  document.getElementById("scDim").textContent = a.origSize;
  document.getElementById("scAlpha").textContent = a.alpha ? "是（透明素材）" : "否（不透明）";
  document.getElementById("scPath").textContent = a.path;
  const isScene = a.group === "scene";
  document.getElementById("btnWatchMask").style.display = isScene ? "inline-block" : "none";
  document.getElementById("btnSafeGuide").style.display = isScene ? "inline-block" : "none";
  const wf = document.getElementById("watchFrame");
  wf.classList.toggle("checker", a.alpha);
  wf.classList.toggle("watch-mask", isScene && watchMask);
  wf.classList.toggle("show-safe", isScene && safeGuide);
  renderList();
}}

function openDoc(title, sub, src, htmlBody, id) {{
  showOnly(docPanel);
  activeId = id;
  document.getElementById("docTitle").textContent = title;
  document.getElementById("docSub").textContent = sub;
  document.getElementById("docSrc").textContent = src;
  document.getElementById("docBody").innerHTML = htmlBody;
  renderList();
}}

function renderFilters() {{
  const map = {{
    design:   [["all","全部"], ["char","角色设定"], ["scene","场景原画"], ["prop","道具/图层"]],
    anim:     [["all","全部"], ["ab","有 A/B 对照"], ["auto_base","基础动作"], ["auto_trans","衔接件"], ["story","情节组合"], ["scene_anim","场景天气"]],
    interact: [["all","全部"], ["gesture","手势反馈"], ["minigame","互动微游戏"]],
    skills:   [],
  }};
  filtersEl.innerHTML = "";
  (map[mode] || []).forEach(([k, label]) => {{
    const b = document.createElement("button");
    b.className = "fbtn" + (curFilter === k ? " active" : "");
    b.textContent = label;
    b.onclick = () => {{ curFilter = k; renderFilters(); renderList(); }};
    filtersEl.appendChild(b);
  }});
}}

function renderList() {{
  const q = document.getElementById("search").value.trim().toLowerCase();
  listEl.innerHTML = "";
  const addRow = (id, title, sub, pillText, pillCls, onClick, thumbSrc) => {{
    if (q && !(title.toLowerCase().includes(q) || sub.toLowerCase().includes(q))) return;
    const div = document.createElement("div");
    div.className = "item" + (activeId === id ? " active" : "");
    const thumb = thumbSrc ? `<img class="thumb" src="${{thumbSrc}}" alt="">` : "";
    div.innerHTML = `<div class="item-left">${{thumb}}<div><div class="item-title">${{title}}</div><div class="item-sub">${{sub}}</div></div></div>` +
      `<span class="pill ${{pillCls}}">${{pillText}}</span>`;
    div.onclick = onClick;
    listEl.appendChild(div);
  }};

  if (mode === "design") {{
    ASSETS.forEach(a => {{
      if (curFilter !== "all" && a.group !== curFilter) return;
      addRow(a.id, a.name, a.origSize, GROUP_LABELS[a.group], "sc", () => openDesignAsset(a), a.src);
    }});
  }} else if (mode === "anim") {{
    CLIPS.filter(c => c.role === "auto_base" || c.role === "auto_trans").forEach(c => {{
      const hasAb = !!AB_DATA[c.id];
      if (curFilter === "ab" && !hasAb) return;
      if ((curFilter === "auto_base" || curFilter === "auto_trans") && c.role !== curFilter) return;
      if (curFilter === "story" || curFilter === "scene_anim") return;
      const clip = PACK.clips[c.clip];
      const n = c.seg !== null ? clip.segs[c.seg].count : clip.frameCount;
      addRow(c.id, c.name, c.id, hasAb ? `A/B · ${{n}}f` : `${{n}}f`, hasAb ? "ab" : "fr", () => openSingleClip(c));
    }});
    if (curFilter === "all" || curFilter === "story") {{
      STORIES.forEach(st => addRow(st.id, st.name, st.tag, `${{st.steps.length}}段串联`, "st", () => openStory(st)));
    }}
    if (curFilter === "all" || curFilter === "scene_anim") {{
      SCENE_ANIMS.forEach(sa => addRow(sa.id, sa.name, sa.tag, "实时演播", "ab", () => openSkyAnim(sa)));
    }}
  }} else if (mode === "interact") {{
    INTERACTIONS.forEach(it => {{
      if (curFilter !== "all" && it.kind !== curFilter) return;
      const c = CLIP_MAP[it.clip];
      const pill = it.studio ? "可玩演播" : (it.kind === "minigame" ? "微游戏" : "手势");
      const cls = it.studio ? "ab" : (it.kind === "minigame" ? "mg" : "fr");
      addRow(it.id, it.name, it.trigger, pill, cls, () => {{
        if (it.studio) openInteractStudio(it);
        else openSingleClip({{ ...c, _itemId: it.id, _title: it.name, _sub: it.trigger }}, it.desc, it.bg);
      }});
    }});
  }} else if (mode === "skills") {{
    SKILL_DOCS.forEach(d => addRow(d.id, d.name, d.badge, "真源同步", "ab",
      () => openDoc(d.name, "构建时自动同步自本地 Skill 磁盘文件（零双写漂移）", d.sourcePath, d.html, d.id)));
  }}
}}

function setMode(m) {{
  mode = m; curFilter = "all"; activeId = null;
  document.querySelectorAll(".mtab").forEach(b => b.classList.toggle("active", b.dataset.mode === m));
  renderFilters(); renderList();
  // Auto-select first item in the new mode
  if (m === "design" && ASSETS.length) openDesignAsset(ASSETS[0]);
  else if (m === "anim") openSingleClip(CLIP_MAP["preen"] || CLIPS[0]);
  else if (m === "interact" && INTERACTIONS.length) {{
    const it = INTERACTIONS[0];
    if (it.studio) openInteractStudio(it);
    else {{
      const c = CLIP_MAP[it.clip];
      openSingleClip({{ ...c, _itemId: it.id, _title: it.name, _sub: it.trigger }}, it.desc, it.bg);
    }}
  }} else if (m === "skills" && SKILL_DOCS.length) {{
    const d = SKILL_DOCS[0];
    openDoc(d.name, "构建时自动同步自本地 Skill 磁盘文件（零双写漂移）", d.sourcePath, d.html, d.id);
  }}
}}

// Events
document.querySelectorAll(".mtab").forEach(b => b.onclick = () => setMode(b.dataset.mode));
document.getElementById("search").oninput = renderList;
document.getElementById("btnPlay").onclick = e => {{ playing = !playing; e.target.textContent = playing ? "暂停" : "播放"; }};
document.getElementById("btnPrev").onclick = () => {{ playing = false; document.getElementById("btnPlay").textContent = "播放"; frame--; drawFrame(); }};
document.getElementById("btnNext").onclick = () => {{ playing = false; document.getElementById("btnPlay").textContent = "播放"; frame++; drawFrame(); }};
document.querySelectorAll("[data-speed]").forEach(b => {{
  b.onclick = () => {{
    speed = parseFloat(b.dataset.speed);
    document.querySelectorAll("[data-speed]").forEach(x => x.classList.toggle("active", x === b));
  }};
}});
scrubber.oninput = () => {{ playing = false; document.getElementById("btnPlay").textContent = "播放"; frame = parseInt(scrubber.value, 10); drawFrame(); }};
document.getElementById("btnMirror").onclick = e => {{ mirror = !mirror; e.target.classList.toggle("active", mirror); drawFrame(); }};
document.getElementById("btnZoom").onclick = e => {{ zoom2 = !zoom2; e.target.classList.toggle("active", zoom2); updateViewportStyle(); }};
document.getElementById("btnGround").onclick = e => {{ showGround = !showGround; e.target.classList.toggle("active", showGround); updateViewportStyle(); }};
bgSelect.onchange = e => {{ bgIdx = parseInt(e.target.value, 10) || 0; updateViewportStyle(); }};
document.getElementById("btnWatchMask").onclick = e => {{
  watchMask = !watchMask; e.target.classList.toggle("active", watchMask);
  if (curAsset) openDesignAsset(curAsset);
}};
document.getElementById("btnSafeGuide").onclick = e => {{
  safeGuide = !safeGuide; e.target.classList.toggle("active", safeGuide);
  if (curAsset) openDesignAsset(curAsset);
}};

// --- Live 410x502 Scene & Weather Studio (1:1 port of chick_sky.h + chick_weather.h) ---
const cvSky = document.getElementById("cvSky"), ctxSky = cvSky.getContext("2d");
const skyState = {{
  active: false, minute: 420, weather: "clear", autoTime: false, splash: false,
  cloud: 0, shower: 0, wet: 0, phase: 0, showClock: true, mask: true, showChick: true,
  clipId: "idle_life", chickFrame: 0, lastPhaseTs: 0, lastChickTs: 0
}};
const skyImgs = {{}};
function loadSkyImg(key, src) {{
  if (!src) return;
  const im = new Image(); im.src = src; skyImgs[key] = im;
}}
loadSkyImg("meadow", (ASSETS.find(a => a.id === "src_meadow_v2") || {{}}).src);
loadSkyImg("coop",   (ASSETS.find(a => a.id === "src_coop_night") || {{}}).src);
loadSkyImg("coop_day", (ASSETS.find(a => a.id === "src_coop_day_clock") || ASSETS.find(a => a.id === "src_coop_day") || {{}}).src);
Object.keys(WEATHER_ART).forEach(k => loadSkyImg(k, WEATHER_ART[k].src));

function skyRamp(m, a, b) {{ return m <= a ? 0 : m >= b ? 255 : Math.floor((m - a) * 255 / (b - a)); }}
function chickLight(m) {{
  const dawn = 255 - skyRamp(m, 420, 540);
  const dusk = skyRamp(m, 960, 1095) - skyRamp(m, 1095, 1200);
  return {{ warm: Math.floor(dawn * 2 / 3) + dusk, dark: skyRamp(m, 1080, 1215) }};
}}
function hexRgba(hex, opa) {{
  const r = (hex >> 16) & 255, g = (hex >> 8) & 255, b = hex & 255;
  return `rgba(${{r}},${{g}},${{b}},${{(Math.max(0, Math.min(255, opa)) / 255).toFixed(3)}})`;
}}
function skyWash(y, end, a, b, opa) {{
  if (opa <= 0) return;
  const g = ctxSky.createLinearGradient(0, y, 0, end);
  g.addColorStop(0, hexRgba(a, opa));
  g.addColorStop(1, hexRgba(b, (end === 501 || end === 220) ? opa : 0));
  ctxSky.fillStyle = g;
  ctxSky.fillRect(0, y, 410, end - y + 1);
}}
function skyWashFade(y, end, col, topOpa, botOpa) {{
  if (topOpa <= 0 && botOpa <= 0) return;
  const g = ctxSky.createLinearGradient(0, y, 0, end);
  g.addColorStop(0, hexRgba(col, topOpa));
  g.addColorStop(1, hexRgba(col, botOpa));
  ctxSky.fillStyle = g;
  ctxSky.fillRect(0, y, 410, end - y + 1);
}}
function skyCircle(cx, cy, r, col, opa) {{
  if (opa <= 0 || r <= 0) return;
  ctxSky.fillStyle = hexRgba(col, opa);
  ctxSky.beginPath(); ctxSky.arc(cx, cy, r, 0, Math.PI * 2); ctxSky.fill();
}}
function skyRing(cx, cy, rx, ry, col, opa) {{
  if (opa <= 0 || rx <= 1 || ry <= 1) return;
  ctxSky.strokeStyle = hexRgba(col, opa);
  ctxSky.lineWidth = 1;
  ctxSky.beginPath(); ctxSky.ellipse(cx, cy, rx, ry, 0, 0, Math.PI * 2); ctxSky.stroke();
}}
function skyFireflies(phase, strength, coop) {{
  if (strength <= 0) return;
  const pts = coop
    ? [[56,318],[86,432],[354,412],[46,248],[356,330]]
    : [[62,340],[112,268],[338,312],[306,426],[84,438]];
  const t = phase * 0.1;
  for (let i = 0; i < 5; i++) {{
    const spd = 0.55 + (i % 3) * 0.18;
    const ph = t * spd + i * 1.73;
    const glow = Math.sin(t * (0.95 + i * 0.21) + i * 2.1);
    if (glow <= 0.05) continue;
    const opa = glow * glow * strength;
    if (opa < 8) continue;
    const x = pts[i][0] + Math.sin(ph) * 14;
    const y = pts[i][1] + Math.cos(ph * 0.75 + 0.5) * 10;
    skyCircle(x, y, 5 + (i % 2), 0xaef562, opa * 42 / 255);
    skyCircle(x, y, 2.5, 0xdfff88, opa * 115 / 255);
    skyCircle(x, y, 1.2, 0xffffe8, opa * 210 / 255);
  }}
}}

function drawSkyFrame() {{
  const s = skyState;
  const night = s.minute < 420 || s.minute >= 1380;
  const light = chickLight(s.minute);
  const dark = light.dark, warm = light.warm;
  const targetCloud = s.weather === "rain" ? 235 : s.weather === "cloud" ? 141 : 0;
  const targetRain  = s.weather === "rain" ? 255 : 0;
  const targetWet   = s.weather === "after" ? 255 : s.weather === "rain" ? 143 : 0;
  const toward = (v, g) => v < g - 12 ? v + 12 : v > g + 12 ? v - 12 : g;
  s.cloud = toward(s.cloud, targetCloud);
  s.shower = toward(s.shower, targetRain);
  s.wet = toward(s.wet, targetWet);

  ctxSky.clearRect(0, 0, 410, 502);
  const bg = night ? skyImgs.coop : skyImgs.meadow;
  if (bg && bg.complete) ctxSky.drawImage(bg, 0, 0, 410, 502);

  if (!night) {{
    // Back sky layer (matching chick_sky.h)
    skyWash(0, 310, 0x134880, 0x92c9e4, 68);
    skyWash(0, 501, 0xfc8e4d, 0xffa845, warm / 3);
    skyWash(0, 220, 0x5a4a7c, 0xff9c58, warm * 4 / 5);
    skyWash(221, 302, 0xff9c58, 0xffca6e, warm * 4 / 5);
    skyWash(0, 501, 0x272452, 0x122340, dark * 3 / 4);
    skyWash(0, 310, 0x080d36, 0x4d468a, dark * 4 / 5);
    const clear = 255 - s.cloud;
    if (dark < 170) {{
      const edge = 49 - 16 * skyRamp(warm, 100, 175) / 255;
      const sx = s.minute < 720 ? edge : 410 - edge;
      const sy = 55 + warm * 160 / 255;
      const midday = s.minute < 720 ? 255 - skyRamp(s.minute, 640, 720) : skyRamp(s.minute, 720, 800);
      const glow = clear * (170 - dark) / 170 * midday / 255;
      const halo = warm > 90 ? 0xffb35c : 0xffed94;
      const mid  = warm > 90 ? 0xffcb6e : 0xffe598;
      const core = warm > 90 ? 0xffefb8 : 0xfff9ce;
      for (let r = 37; r >= 21; r -= 8) skyCircle(sx, sy, r, halo, glow / 8);
      skyCircle(sx, sy, 17, mid, glow);
      skyCircle(sx, sy, 14, core, glow);
    }}
    if (dark > 80) {{
      const a = (dark - 80) * clear / 175;
      for (let i = 0; i < 28; i++) {{
        const x = 21 + (i * 97) % 370, y = 18 + (i * i * 13 + i * 3) % 204;
        ctxSky.fillStyle = hexRgba(0xfffbdc, a * (i % 3 + 2) / 4);
        ctxSky.fillRect(x, y, 2, 2);
        if (i % 6 === 0) {{
          ctxSky.fillStyle = hexRgba(0xfffbdc, a / 2);
          ctxSky.fillRect(x - 2, y, 6, 1); ctxSky.fillRect(x, y - 2, 1, 6);
        }}
      }}
      skyCircle(335, 57, 19.5, 0xffefbb, a / 7);
      skyCircle(335, 57, 15.5, 0xfff5c8, a);
      skyCircle(329, 53, 3, 0xefd79c, a / 2);
      skyCircle(335, 63, 2, 0xefd79c, a / 2);
    }}
    skyWash(0, 501, 0x39516b, 0x688b9c, s.cloud / 2);
    skyWash(0, 310, 0x304964, 0x91a8bb, s.cloud / 2);
    skyWash(0, 501, 0x495e89, 0x417a86, s.shower / 3);
    if (s.wet > 0 && skyImgs.sky_pool && skyImgs.sky_pool.complete) {{
      ctxSky.save(); ctxSky.globalAlpha = s.wet / 255;
      ctxSky.drawImage(skyImgs.sky_pool, 66, 388);
      ctxSky.restore();
      if (s.shower > 30) {{
        for (let r = 0; r < 2; r++) {{
          const age = (s.phase + r * 9) % 18;
          skyRing(r === 0 ? 122 : 168, r === 0 ? 412 : 422, 4 + age * 2, 2 + age / 2, 0xdff6ff, (18 - age) * s.shower / 28);
        }}
      }}
    }}
    if (s.shower > 0) {{
      if (skyImgs.sky_stem && skyImgs.sky_stem.complete) {{
        ctxSky.save(); ctxSky.globalAlpha = s.shower / 255;
        ctxSky.drawImage(skyImgs.sky_stem, 244, 248);
        ctxSky.restore();
      }}
    }}
  }}

  // Optional live chick overlay in exact watch coordinates
  if (s.showChick) {{
    const cid = night ? "sit_loop" : (s.weather === "rain" ? "shelter_blink" : (s.splash ? "flutter" : s.clipId));
    const dec = decodeClip(CLIP_MAP[cid] || CLIP_MAP.idle_life);
    const bmp = dec.bitmaps[s.chickFrame % dec.bitmaps.length];
    const scale = (!night && s.weather === "rain") ? 0.60 : 1.0;
    const petX = night ? 245 : (s.weather === "rain" ? 269 : (s.splash ? 154 : 205));
    const groundY = night ? 412 : (s.weather === "rain" ? 400 : (s.splash ? 413 : 446));
    const dw = 248 * scale, dh = 279 * scale;
    ctxSky.drawImage(bmp, petX - dw / 2, groundY - 255 * scale, dw, dh);
  }}

  // Front veil layer (mushroom cap, rain, drip, vignette, fireflies, splash)
  if (night) {{
    skyWashFade(0, 210, 0x0c1128, 148, 0);
    skyFireflies(s.phase, 235, true);
  }} else {{
    if (s.shower > 0) {{
      for (let i = 0; i < 24; i++) {{
        const y = (i * 71 + s.phase * (13 + i % 9)) % 500;
        const x = (i * 137 + 500 - Math.floor(y / 4)) % 410;
        if (x > 208 && x < 402 && y > 248 && y < 406) continue;
        let opa = s.shower * (3 + i % 3) / 9;
        if (y < 206) opa /= 4;
        ctxSky.strokeStyle = hexRgba(0xe4f7ff, opa);
        ctxSky.lineWidth = 1;
        ctxSky.beginPath(); ctxSky.moveTo(x, y); ctxSky.lineTo(x - 3, y + 11 + i % 7); ctxSky.stroke();
      }}
      if (skyImgs.sky_cap && skyImgs.sky_cap.complete) {{
        ctxSky.save(); ctxSky.globalAlpha = s.shower / 255;
        ctxSky.drawImage(skyImgs.sky_cap, 204, 202);
        ctxSky.restore();
      }}
      const age = s.phase % 43;
      if (age < 13) {{
        const fall = age > 7 ? age - 7 : 0;
        const y = 260 + 6 * fall * fall, h = fall ? 7 : 2 + age / 2;
        ctxSky.fillStyle = hexRgba(0xb4e8f5, s.shower * 4 / 5);
        ctxSky.fillRect(212, y, 4, h);
        ctxSky.fillStyle = hexRgba(0xf4ffff, s.shower);
        ctxSky.fillRect(213, y, 2, 2);
      }}
    }}
    if (dark < 120) skyWashFade(0, 205, 0x163458, (120 - dark) * 34 / 120, 0);
    skyWash(0, 501, 0x4a3b5e, 0xff9842, warm / 7);
    skyWash(0, 501, 0x152048, 0x122246, dark * 2 / 5 + (s.cloud - s.shower * 235 / 255) / 7);
    if (dark > 20) skyWashFade(350, 501, 0x0f1a3a, 0, dark * 3 / 5);
    if (warm > 40) skyWashFade(370, 501, 0x4a3122, 0, warm / 5);
    if (dark >= 110 && s.shower < 40) skyFireflies(s.phase, Math.min(220, (dark - 110) * 220 / 145), false);
    if (s.splash) {{
      const rAge = s.phase % 12;
      skyRing(154, 415, 16 + rAge * 3, 4 + rAge, 0xebfdff, 210 - rAge * 16);
      for (let i = 0; i < 6; i++) {{
        const age = (s.phase + i * 3) % 10, sign = i % 2 ? 1 : -1;
        const x = 154 + sign * (16 + age * 3 + i * 2);
        const y = 412 - age * (10 - age) * (i % 3 + 1) / 3;
        ctxSky.fillStyle = hexRgba(0xe8fdff, 225 - age * 16);
        ctxSky.fillRect(x, y, 3, 4);
      }}
    }}
  }}

  // Simulated watch clock overlay to verify legibility
  if (s.showClock) {{
    const hh = String(Math.floor(s.minute / 60)).padStart(2, "0");
    const mm = String(s.minute % 60).padStart(2, "0");
    ctxSky.save();
    ctxSky.fillStyle = "rgba(255,255,255,0.94)";
    ctxSky.shadowColor = "rgba(10,18,38,0.35)"; ctxSky.shadowBlur = 8;
    ctxSky.textAlign = "center";
    ctxSky.font = "700 64px -apple-system, BlinkMacSystemFont, sans-serif";
    ctxSky.fillText(`${{hh}}:${{mm}}`, 205, 128);
    ctxSky.font = "600 18px -apple-system, BlinkMacSystemFont, sans-serif";
    ctxSky.fillStyle = "rgba(255,255,255,0.86)";
    ctxSky.fillText("12月27日 周日  ·  86%", 205, 162);
    ctxSky.restore();
  }}

  const hh = String(Math.floor(s.minute / 60)).padStart(2, "0");
  const mm = String(s.minute % 60).padStart(2, "0");
  document.getElementById("skyTimeTxt").textContent = `${{hh}}:${{mm}}${{night ? " (夜间鸡舍)" : ""}}`;
  document.getElementById("skyLightTxt").textContent = `warm=${{warm}} · dark=${{dark}} · cloud=${{s.cloud}} · rain=${{s.shower}}`;
  const wMap = {{ clear: "晴天", cloud: "多云", rain: "阵雨避雨", after: "雨后踩水" }};
  document.getElementById("skyWeatherTxt").textContent = wMap[s.weather] || s.weather;
  document.getElementById("skyTimeRange").value = String(Math.floor(s.minute));
}}

function openSkyAnim(sa) {{
  showOnly(skyPanel);
  activeId = sa.id;
  skyState.active = true;
  skyState.minute = sa.minute;
  skyState.weather = sa.weather;
  skyState.autoTime = sa.autoTime;
  skyState.splash = sa.splash;
  skyState.clipId = sa.clip;
  skyState.cloud = sa.weather === "rain" ? 235 : sa.weather === "cloud" ? 141 : 0;
  skyState.shower = sa.weather === "rain" ? 255 : 0;
  skyState.wet = sa.weather === "after" ? 255 : sa.weather === "rain" ? 143 : 0;
  document.getElementById("skyTitle").textContent = sa.name;
  document.getElementById("skySub").textContent = sa.tag + " · 1:1 复刻 chick_sky.h";
  document.getElementById("skyDesc").textContent = sa.desc;
  document.getElementById("btnSkyAuto").classList.toggle("active", skyState.autoTime);
  document.querySelectorAll("[data-w]").forEach(b => b.classList.toggle("active", b.dataset.w === skyState.weather));
  renderList();
  drawSkyFrame();
}}

document.getElementById("btnSkyAuto").onclick = e => {{
  skyState.autoTime = !skyState.autoTime; e.target.classList.toggle("active", skyState.autoTime);
}};
document.querySelectorAll("[data-w]").forEach(b => {{
  b.onclick = () => {{
    skyState.weather = b.dataset.w;
    skyState.splash = b.dataset.w === "after";
    document.querySelectorAll("[data-w]").forEach(x => x.classList.toggle("active", x === b));
  }};
}});
document.getElementById("skyTimeRange").oninput = e => {{
  skyState.autoTime = false; document.getElementById("btnSkyAuto").classList.remove("active");
  skyState.minute = parseInt(e.target.value, 10);
  drawSkyFrame();
}};
document.getElementById("btnSkyClock").onclick = e => {{ skyState.showClock = !skyState.showClock; e.target.classList.toggle("active", skyState.showClock); }};
document.getElementById("btnSkyMask").onclick = e => {{
  skyState.mask = !skyState.mask; e.target.classList.toggle("active", skyState.mask);
  document.getElementById("skyFrame").classList.toggle("watch-mask", skyState.mask);
}};
document.getElementById("btnSkyChick").onclick = e => {{ skyState.showChick = !skyState.showChick; e.target.classList.toggle("active", skyState.showChick); }};

// --- Live 410x502 Interactive Studios (Day Coop Feed + Catch Butterfly/Firefly) ---
const cvInt = document.getElementById("cvInteract"), ctxInt = cvInt.getContext("2d");
const intState = {{
  studio: null, showClock: true, mask: true, showGuide: true,
  feed: {{
    scene: "coop_day", phase: "idle", food: 0, hungry: false,
    petX: 165, petY: 418, clip: "idle_life", frame: 0, mirror: false,
    phaseMs: 0, veilOpa: 0, veilDir: 0, pendingScene: null,
    grains: [], meadowStep: 0
  }},
  catchG: {{
    firefly: false, phase: "flying", combo: 0, misses: 0,
    petX: 205, groundY: 446, clip: "idle_life", frame: 0, facingLeft: false,
    orbitCx: 205, orbitCy: 262, orbitRx: 92, orbitRy: 24, orbitT: -1.45,
    bugX: 118, bugY: 262, bugVx: 0, bugVy: 0, bugOpa: 255, wingPhase: 0,
    jumpY: 0, pounceDx: 0, willHit: false, inSweet: false,
    phaseMs: 0, badgeMs: 0, particles: []
  }},
  lastChickTs: 0
}};

function drawWatchClock(ctx, hhmm) {{
  if (!intState.showClock) return;
  ctx.save();
  ctx.fillStyle = "rgba(255,255,255,0.95)";
  ctx.shadowColor = "rgba(10,18,38,0.42)"; ctx.shadowBlur = 9;
  ctx.textAlign = "center";
  ctx.font = "700 64px -apple-system, BlinkMacSystemFont, sans-serif";
  ctx.fillText(hhmm, 205, 128);
  ctx.font = "600 18px -apple-system, BlinkMacSystemFont, sans-serif";
  ctx.fillStyle = "rgba(255,255,255,0.88)";
  ctx.fillText("12月27日 周日  ·  86%", 205, 162);
  ctx.restore();
}}

function feedSpawnGrains() {{
  const fd = intState.feed;
  for (let i = 0; i < 7; i++) {{
    const sp = (Math.random() - 0.5) * 44;
    fd.grains.push({{ x: 255 + sp, y: 205 - i * 7, vx: sp * 0.4, vy: 40 + Math.random() * 35, age: 0, life: 460 + i * 35 }});
  }}
}}

function feedTapBowl() {{
  const fd = intState.feed;
  if (fd.scene !== "coop_day" || fd.veilDir !== 0) return;
  if (fd.food < 3) {{
    fd.food++;
    feedSpawnGrains();
    if (fd.hungry && (fd.phase === "idle" || fd.phase === "check_empty")) {{
      fd.phase = "walk_bowl"; fd.clip = "walk_right"; fd.frame = 0; fd.phaseMs = 0;
    }} else if (fd.phase === "idle") {{
      fd.phase = "happy"; fd.clip = "happy"; fd.frame = 0; fd.phaseMs = 0;
    }}
  }} else if (fd.phase === "idle") {{
    if (fd.hungry) {{ fd.phase = "walk_bowl"; fd.clip = "walk_right"; fd.frame = 0; fd.phaseMs = 0; }}
    else {{ fd.phase = "happy"; fd.clip = "happy"; fd.frame = 0; fd.phaseMs = 0; }}
  }}
}}

function feedTriggerHungry() {{
  const fd = intState.feed;
  if (fd.scene !== "coop_day") return;
  fd.hungry = true;
  if (fd.phase === "idle") {{
    if (fd.food > 0) {{ fd.phase = "walk_bowl"; fd.clip = "walk_right"; fd.frame = 0; fd.phaseMs = 0; }}
    else {{ fd.phase = "check_empty"; fd.clip = "look"; fd.frame = 0; fd.phaseMs = 0; }}
  }}
}}

function feedBackToCoop() {{
  const fd = intState.feed;
  if (fd.scene === "coop_day") {{
    fd.phase = "idle"; fd.hungry = false; fd.petX = 165; fd.clip = "idle_life"; fd.frame = 0; fd.mirror = false;
    return;
  }}
  fd.pendingScene = "coop_day"; fd.veilDir = 1;
}}

function catchSetupBug(g) {{
  g.phase = "flying"; g.phaseMs = 0; g.bugOpa = 0; g.jumpY = 0; g.pounceDx = 0;
  g.orbitCx = g.petX; g.orbitCy = g.firefly ? 248 : 262;
  g.orbitRx = 86; g.orbitRy = 22;
  g.orbitT = Math.random() < 0.5 ? 1.45 : -1.45;
  g.clip = "idle_life"; g.frame = 0;
}}

function catchBurst(g, x, y, celebrate) {{
  const pal = g.firefly ? ["#fff49c","#c7ff7a","#9ef8d8","#ffe066","#e8ffb5"] : ["#ffe46b","#ff9ec4","#8ce8ff","#ffb35c","#c8f57a"];
  const n = celebrate ? 14 : 8;
  g.particles = [];
  for (let i = 0; i < n; i++) {{
    const a = (Math.PI * 2 * i) / n + (Math.random() - 0.5) * 0.25;
    const spd = (celebrate ? 78 : 56) + Math.random() * 44;
    g.particles.push({{
      x, y, vx: Math.cos(a) * spd, vy: Math.sin(a) * spd - (celebrate ? 46 : 28),
      col: pal[i % pal.length], age: 0, life: (celebrate ? 950 : 640) + Math.random() * 220, sz: celebrate ? 5 : 4
    }});
  }}
}}

function catchTap(x, y) {{
  const g = intState.catchG;
  if (y <= 190) return;
  if (g.phase !== "flying") return;
  g.willHit = g.inSweet;
  g.facingLeft = g.bugX < g.petX;
  g.phase = "pounce"; g.phaseMs = 0;
  g.clip = "flutter"; g.frame = 0;
}}

function openInteractStudio(it) {{
  showOnly(interactPanel);
  activeId = it.id;
  intState.studio = it.studio;
  document.getElementById("intTitle").textContent = it.name;
  document.getElementById("intSub").textContent = it.trigger;
  document.getElementById("intDesc").textContent = it.desc;
  const ctrl = document.getElementById("intControls");
  ctrl.innerHTML = "";
  if (it.studio === "feed") {{
    const fd = intState.feed;
    fd.scene = "coop_day"; fd.phase = "idle"; fd.food = 0; fd.hungry = false;
    fd.petX = 165; fd.petY = 418; fd.clip = "idle_life"; fd.frame = 0; fd.mirror = false;
    fd.veilOpa = 0; fd.veilDir = 0; fd.grains = [];
    const addBtn = (label, fn) => {{ const b = document.createElement("button"); b.className = "ctrl"; b.textContent = label; b.onclick = fn; ctrl.appendChild(b); }};
    addBtn("点食盆 +1/3 粮", feedTapBowl);
    addBtn("模拟饿了（有粮吃 / 空盆去草地）", feedTriggerHungry);
    addBtn("清空食盆", () => {{ fd.food = 0; }});
    addBtn("回日间鸡舍", feedBackToCoop);
  }} else {{
    const g = intState.catchG;
    g.firefly = it.studio === "firefly";
    g.petX = g.firefly ? 245 : 205;
    g.groundY = g.firefly ? 412 : 446;
    g.combo = 0; g.misses = 0; g.badgeMs = 0; g.particles = [];
    catchSetupBug(g);
    const addBtn = (label, fn) => {{ const b = document.createElement("button"); b.className = "ctrl"; b.textContent = label; b.onclick = fn; ctrl.appendChild(b); }};
    addBtn("在当前位置扑击", () => catchTap(205, 320));
    addBtn("重置连击", () => {{ g.combo = 0; g.misses = 0; catchSetupBug(g); }});
  }}
  renderList();
  drawInteractFrame(0);
}}

function drawInteractFrame(dtMs) {{
  const dt = dtMs * 0.001;
  ctxInt.clearRect(0, 0, 410, 502);

  if (intState.studio === "feed") {{
    const fd = intState.feed;
    if (fd.veilDir !== 0) {{
      fd.veilOpa += fd.veilDir * dtMs / 360;
      if (fd.veilOpa >= 1) {{
        fd.veilOpa = 1; fd.veilDir = -1;
        fd.scene = fd.pendingScene;
        if (fd.scene === "meadow") {{
          fd.petX = 285; fd.petY = 440; fd.phase = "meadow_scratch"; fd.clip = "scratch"; fd.frame = 0; fd.phaseMs = 0; fd.mirror = true;
        }} else {{
          fd.petX = 165; fd.petY = 418; fd.phase = "idle"; fd.clip = "idle_life"; fd.frame = 0; fd.phaseMs = 0; fd.mirror = false; fd.hungry = false;
        }}
      }} else if (fd.veilOpa <= 0) {{
        fd.veilOpa = 0; fd.veilDir = 0;
      }}
    }}

    fd.phaseMs += dtMs;
    if (fd.scene === "coop_day" && fd.veilDir === 0) {{
      if (fd.phase === "walk_bowl") {{
        const dx = 198 - fd.petX;
        fd.mirror = dx < 0;
        if (Math.abs(dx) <= 3) {{ fd.petX = 198; fd.mirror = false; fd.phase = "eating"; fd.clip = "peck"; fd.frame = 0; fd.phaseMs = 0; }}
        else fd.petX += Math.sign(dx) * 78 * dt;
      }} else if (fd.phase === "eating" && fd.phaseMs >= 1650) {{
        if (fd.food > 0) fd.food--;
        fd.hungry = false;
        fd.phase = "happy"; fd.clip = "happy"; fd.frame = 0; fd.phaseMs = 0;
      }} else if (fd.phase === "happy" && fd.phaseMs >= 1200) {{
        fd.phase = "idle"; fd.clip = "idle_life"; fd.frame = 0; fd.phaseMs = 0;
      }} else if (fd.phase === "check_empty" && fd.phaseMs >= 1350) {{
        fd.phase = "leave_meadow"; fd.clip = "walk_right"; fd.frame = 0; fd.phaseMs = 0; fd.mirror = false;
      }} else if (fd.phase === "leave_meadow") {{
        fd.petX += 92 * dt;
        if (fd.petX >= 365) {{ fd.pendingScene = "meadow"; fd.veilDir = 1; fd.phase = "idle"; }}
      }}
    }} else if (fd.scene === "meadow" && fd.veilDir === 0) {{
      if (fd.phase === "meadow_scratch" && fd.phaseMs >= 1300) {{
        fd.phase = "meadow_peck"; fd.clip = "peck"; fd.frame = 0; fd.phaseMs = 0;
      }} else if (fd.phase === "meadow_peck" && fd.phaseMs >= 1650) {{
        fd.hungry = false;
        fd.phase = "meadow_done"; fd.clip = "profile_rest"; fd.frame = 0; fd.phaseMs = 0;
      }}
    }}

    const bg = fd.scene === "coop_day" ? skyImgs.coop_day : skyImgs.meadow;
    if (bg && bg.complete) ctxInt.drawImage(bg, 0, 0, 410, 502);
    const vg = ctxInt.createLinearGradient(0, 0, 0, 195);
    vg.addColorStop(0, "rgba(18,54,96,0.34)"); vg.addColorStop(1, "rgba(18,54,96,0)");
    ctxInt.fillStyle = vg; ctxInt.fillRect(0, 0, 410, 195);

    if (fd.scene === "coop_day") {{
      if (fd.food > 0) {{
        const moundH = 6 + fd.food * 5;
        ctxInt.save();
        ctxInt.fillStyle = "#f2b82e";
        ctxInt.beginPath();
        ctxInt.ellipse(255, 251 - fd.food * 2, 26 + fd.food * 2, moundH, 0, Math.PI, 0, false);
        ctxInt.ellipse(255, 251 - fd.food * 2, 26 + fd.food * 2, 5, 0, 0, Math.PI, false);
        ctxInt.fill();
        ctxInt.fillStyle = "#ffe27a";
        for (let i = 0; i < fd.food * 5; i++) {{
          const gx = 234 + ((i * 19) % 42), gy = 247 - fd.food * 2 - (i % 4) * 2.5;
          ctxInt.beginPath(); ctxInt.ellipse(gx, gy, 3.2, 2.0, (i % 3) * 0.4, 0, Math.PI * 2); ctxInt.fill();
        }}
        ctxInt.restore();
      }}
      if (intState.showGuide) {{
        ctxInt.save();
        ctxInt.strokeStyle = "rgba(255,130,30,0.78)"; ctxInt.setLineDash([5, 4]); ctxInt.lineWidth = 1.5;
        ctxInt.beginPath(); ctxInt.arc(255, 256, 46, 0, Math.PI * 2); ctxInt.stroke();
        ctxInt.fillStyle = "rgba(255,250,240,0.88)";
        ctxInt.beginPath(); ctxInt.roundRect(205, 189, 100, 20, 10); ctxInt.fill();
        ctxInt.fillStyle = "#4b331d"; ctxInt.font = "700 12px -apple-system, sans-serif"; ctxInt.textAlign = "center";
        ctxInt.fillText(`点击加粮 (${{fd.food}}/3)`, 255, 203);
        ctxInt.restore();
      }}
    }} else {{
      ctxInt.fillStyle = "#f5bd38";
      [[232,438],[242,442],[226,444]].forEach(([gx, gy]) => {{
        ctxInt.beginPath(); ctxInt.ellipse(gx, gy, 3.5, 2.2, 0.3, 0, Math.PI * 2); ctxInt.fill();
      }});
    }}

    fd.grains = fd.grains.filter(gr => {{
      gr.age += dtMs;
      if (gr.age >= gr.life) return false;
      gr.vy += 280 * dt; gr.x += gr.vx * dt; gr.y = Math.min(252, gr.y + gr.vy * dt);
      ctxInt.fillStyle = "#ffda57";
      ctxInt.beginPath(); ctxInt.ellipse(gr.x, gr.y, 3.5, 2.2, 0.4, 0, Math.PI * 2); ctxInt.fill();
      return true;
    }});

    const dec = decodeClip(CLIP_MAP[fd.clip] || CLIP_MAP.idle_life);
    const bmp = dec.bitmaps[fd.frame % dec.bitmaps.length];
    const scale = fd.scene === "coop_day" ? 0.92 : 1.0;
    const dw = 248 * scale, dh = 279 * scale;
    ctxInt.save();
    ctxInt.translate(fd.petX, fd.petY - 255 * scale + dh / 2);
    if (fd.mirror) ctxInt.scale(-1, 1);
    ctxInt.drawImage(bmp, -dw / 2, -dh / 2, dw, dh);
    ctxInt.restore();

    if (fd.veilOpa > 0.01) {{
      const t = fd.veilOpa;
      ctxInt.fillStyle = `rgba(246, 244, 232, ${{(t * t * (3 - 2 * t)).toFixed(3)}})`;
      ctxInt.fillRect(0, 0, 410, 502);
    }}
    drawWatchClock(ctxInt, "12:05");

    const phMap = {{
      idle: "待机（等投喂）", walk_bowl: "跑向食盆干饭", eating: "正在啄食 (-1/3)",
      happy: "开心满足", check_empty: "空盆张望（没粮啦）", leave_meadow: "走出门口去草地找吃的...",
      meadow_scratch: "草地自主刨地", meadow_peck: "草地啄野谷子", meadow_done: "草地吃饱休息"
    }};
    document.getElementById("intStatus").textContent = (fd.scene === "coop_day" ? "日间鸡舍 · " : "晨光草地 · ") + (phMap[fd.phase] || fd.phase);
    document.getElementById("intMetric").textContent = `食盆粮量：${{fd.food}} / 3${{fd.hungry ? " · 饿了" : " · 不饿"}}`;
    document.getElementById("intHint").textContent = fd.scene === "coop_day" ? "直接点击黄色食盆加粮（3 次满）" : "点「回日间鸡舍」体验返回";
  }} else {{
    const g = intState.catchG;
    g.phaseMs += dtMs;
    g.wingPhase += dt * (g.firefly ? 5.2 : 14.0);
    if (g.badgeMs > 0) g.badgeMs = Math.max(0, g.badgeMs - dtMs);

    const targetY = Math.max(230, Math.min(284, g.groundY - 178));
    const rx = 88 - g.combo * 3, ry = 46 - g.combo * 1.5;

    if (g.phase === "flying") {{
      g.orbitT += dt * (g.firefly ? 1.15 : 1.45 + g.combo * 0.12);
      g.bugX = Math.max(76, Math.min(334, g.orbitCx + Math.sin(g.orbitT) * g.orbitRx));
      g.bugY = Math.max(216, Math.min(294, g.orbitCy + Math.sin(g.orbitT * 2) * g.orbitRy));
      g.bugOpa = Math.min(255, g.bugOpa + dtMs * 0.8);
      g.facingLeft = g.bugX < g.petX;
      const nx = (g.bugX - g.petX) / rx, ny = (g.bugY - targetY) / ry;
      g.inSweet = (nx * nx + ny * ny) <= 1.0;
    }} else if (g.phase === "pounce") {{
      const p = Math.min(1, g.phaseMs / 460);
      const maxJump = g.firefly ? 12 : 34;
      if (p < 0.14) {{
        const c = p / 0.14; g.jumpY = -6 * Math.sin(c * Math.PI); g.pounceDx = 0;
      }} else {{
        const a = (p - 0.14) / 0.86;
        g.jumpY = maxJump * Math.sin(a * Math.PI);
        g.pounceDx = (g.facingLeft ? -1 : 1) * 18 * Math.sin(a * Math.PI);
      }}
      if (g.phaseMs >= 460) {{
        g.jumpY = 0; g.pounceDx = 0;
        if (g.willHit) {{
          g.combo = Math.min(5, g.combo + 1);
          g.badgeMs = 2600;
          const celeb = g.combo >= 5;
          catchBurst(g, g.bugX, g.bugY, celeb);
          g.phase = celeb ? "celebrate" : "hit";
          g.clip = g.firefly ? "proud" : "happy";
          g.frame = 0; g.phaseMs = 0;
        }} else {{
          g.misses++;
          g.bugVx = (g.bugX < g.petX ? -1 : 1) * 140; g.bugVy = -110;
          g.phase = "miss"; g.clip = "look"; g.frame = 0; g.phaseMs = 0;
        }}
      }}
    }} else if (g.phase === "hit" && g.phaseMs >= 900) {{
      catchSetupBug(g);
    }} else if (g.phase === "celebrate" && g.phaseMs >= 1650) {{
      g.combo = 0; catchSetupBug(g);
    }} else if (g.phase === "miss") {{
      g.bugX += g.bugVx * dt; g.bugY += g.bugVy * dt; g.bugOpa = Math.max(0, g.bugOpa - dtMs * 0.5);
      if (g.phaseMs >= 820) catchSetupBug(g);
    }}

    const bg = g.firefly ? skyImgs.coop : skyImgs.meadow;
    if (bg && bg.complete) ctxInt.drawImage(bg, 0, 0, 410, 502);
    if (g.firefly) {{
      const vg = ctxInt.createLinearGradient(0, 0, 0, 200);
      vg.addColorStop(0, "rgba(12,17,40,0.55)"); vg.addColorStop(1, "rgba(12,17,40,0)");
      ctxInt.fillStyle = vg; ctxInt.fillRect(0, 0, 410, 200);
    }}

    if (intState.showGuide && g.phase === "flying") {{
      ctxInt.save();
      ctxInt.strokeStyle = g.inSweet ? "rgba(60,210,100,0.85)" : "rgba(255,255,255,0.45)";
      ctxInt.lineWidth = g.inSweet ? 2 : 1.2; ctxInt.setLineDash([5, 4]);
      ctxInt.beginPath(); ctxInt.ellipse(g.petX, targetY, rx, ry, 0, 0, Math.PI * 2); ctxInt.stroke();
      ctxInt.restore();
    }}

    const dec = decodeClip(CLIP_MAP[g.clip] || CLIP_MAP.idle_life);
    const bmp = dec.bitmaps[g.frame % dec.bitmaps.length];
    ctxInt.save();
    ctxInt.translate(g.petX + g.pounceDx, g.groundY - g.jumpY - 255 + 139.5);
    if (g.facingLeft) ctxInt.scale(-1, 1);
    ctxInt.drawImage(bmp, -124, -139.5, 248, 279);
    ctxInt.restore();

    if (g.phase === "flying" || g.phase === "pounce" || g.phase === "miss") {{
      ctxInt.save();
      ctxInt.globalAlpha = Math.max(0, Math.min(1, g.bugOpa / 255));
      if (g.firefly) {{
        const pulse = 0.75 + 0.25 * Math.sin(g.wingPhase);
        ctxInt.fillStyle = `rgba(180,245,100,${{(0.22 * pulse).toFixed(2)}})`;
        ctxInt.beginPath(); ctxInt.arc(g.bugX, g.bugY, 15, 0, Math.PI * 2); ctxInt.fill();
        ctxInt.fillStyle = "#e6ff8a";
        ctxInt.beginPath(); ctxInt.arc(g.bugX, g.bugY, 5.5, 0, Math.PI * 2); ctxInt.fill();
        ctxInt.fillStyle = "#ffffff";
        ctxInt.beginPath(); ctxInt.arc(g.bugX, g.bugY, 2.5, 0, Math.PI * 2); ctxInt.fill();
      }} else {{
        const flap = 0.35 + 0.65 * Math.abs(Math.sin(g.wingPhase));
        ctxInt.translate(g.bugX, g.bugY);
        ctxInt.fillStyle = "#ff9ec4";
        ctxInt.beginPath(); ctxInt.ellipse(-9 * flap, -3, 10 * flap, 7, -0.35, 0, Math.PI * 2); ctxInt.fill();
        ctxInt.beginPath(); ctxInt.ellipse(9 * flap, -3, 10 * flap, 7, 0.35, 0, Math.PI * 2); ctxInt.fill();
        ctxInt.fillStyle = "#ffe46b";
        ctxInt.beginPath(); ctxInt.ellipse(-6 * flap, 5, 6 * flap, 4.5, 0.3, 0, Math.PI * 2); ctxInt.fill();
        ctxInt.beginPath(); ctxInt.ellipse(6 * flap, 5, 6 * flap, 4.5, -0.3, 0, Math.PI * 2); ctxInt.fill();
        ctxInt.fillStyle = "#4b331d";
        ctxInt.fillRect(-1.5, -6, 3, 12);
      }}
      ctxInt.restore();
    }}

    g.particles = g.particles.filter(pt => {{
      pt.age += dtMs;
      if (pt.age >= pt.life) return false;
      pt.vy += 120 * dt; pt.x += pt.vx * dt; pt.y += pt.vy * dt;
      ctxInt.save();
      ctxInt.globalAlpha = 1 - pt.age / pt.life;
      ctxInt.fillStyle = pt.col;
      ctxInt.beginPath(); ctxInt.arc(pt.x, pt.y, pt.sz, 0, Math.PI * 2); ctxInt.fill();
      ctxInt.restore();
      return true;
    }});

    if (g.combo > 0 || g.badgeMs > 0) {{
      ctxInt.save();
      ctxInt.fillStyle = "rgba(30,24,18,0.48)";
      ctxInt.beginPath(); ctxInt.roundRect(140, 180, 130, 24, 12); ctxInt.fill();
      for (let i = 0; i < 5; i++) {{
        ctxInt.fillStyle = i < g.combo ? "#ffd94a" : "rgba(255,255,255,0.28)";
        ctxInt.beginPath(); ctxInt.arc(159 + i * 23, 192, 5.5, 0, Math.PI * 2); ctxInt.fill();
      }}
      ctxInt.restore();
    }}

    drawWatchClock(ctxInt, g.firefly ? "23:18" : "15:20");
    document.getElementById("intStatus").textContent = g.phase === "flying" ? (g.inSweet ? "✨ 进入甜区！快点扑击" : "盘旋中（等进绿圈）") : g.phase;
    document.getElementById("intMetric").textContent = `连击：${{g.combo}} / 5 · 扑空：${{g.misses}}${{g.firefly ? " · 夜间限跳 ≤12px" : ""}}`;
    document.getElementById("intHint").textContent = "在绿圈亮起时点击画面任意草地扑击";
  }}
}}

cvInt.onclick = e => {{
  const r = cvInt.getBoundingClientRect();
  const x = (e.clientX - r.left) * 410 / r.width;
  const y = (e.clientY - r.top) * 502 / r.height;
  if (intState.studio === "feed") {{
    const dx = x - 255, dy = y - 256;
    if (dx * dx + dy * dy <= 56 * 56) feedTapBowl();
  }} else {{
    catchTap(x, y);
  }}
}};
document.getElementById("btnIntClock").onclick = e => {{ intState.showClock = !intState.showClock; e.target.classList.toggle("active", intState.showClock); }};
document.getElementById("btnIntMask").onclick = e => {{
  intState.mask = !intState.mask; e.target.classList.toggle("active", intState.mask);
  document.getElementById("intFrame").classList.toggle("watch-mask", intState.mask);
}};
document.getElementById("btnIntGuide").onclick = e => {{ intState.showGuide = !intState.showGuide; e.target.classList.toggle("active", intState.showGuide); }};

let lastTs = 0, acc = 0;
function loop(ts) {{
  if (!lastTs) lastTs = ts;
  const dt = Math.min(100, ts - lastTs); lastTs = ts;
  if ((mode === "anim" || mode === "interact") && playerPanel.style.display !== "none" && playing && curFrames.length) {{
    const step = (curFrameMs || 40) / speed;
    acc += dt;
    while (acc >= step) {{ acc -= step; frame++; drawFrame(); }}
  }}
  if (skyPanel.style.display !== "none") {{
    if (ts - skyState.lastPhaseTs >= 100) {{
      skyState.lastPhaseTs = ts;
      skyState.phase++;
      if (skyState.autoTime) skyState.minute = (skyState.minute + 4) % 1440;
    }}
    if (ts - skyState.lastChickTs >= 40) {{
      skyState.lastChickTs = ts;
      skyState.chickFrame++;
      drawSkyFrame();
    }}
  }}
  if (interactPanel.style.display !== "none") {{
    if (ts - intState.lastChickTs >= 40) {{
      intState.lastChickTs = ts;
      intState.feed.frame++;
      intState.catchG.frame++;
    }}
    drawInteractFrame(dt);
  }}
  requestAnimationFrame(loop);
}}

// Boot
PACK = parsePack(b64ToBytes(PACK_B64));
updateViewportStyle();
setMode("anim");
requestAnimationFrame(loop);
</script>
</body>
</html>"""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--ab-dir", type=Path, default=None, help="Optional folder with <id>_opt_XX.png frames")
    ap.add_argument("--out", type=Path, default=OUT_HTML)
    args = ap.parse_args()

    pack_bytes = PACK_PATH.read_bytes()
    ab_data = load_ab_frames(args.ab_dir, CLIPS) if args.ab_dir else {}
    assets = load_design_assets()
    skills = load_skills()
    weather_art = load_weather_art()
    health = compute_clip_health(pack_bytes, CLIPS)
    bj = timezone(timedelta(hours=8))
    updated_at = datetime.now(bj).strftime("%Y-%m-%d %H:%M")
    html = build_html(pack_bytes, ab_data, assets, skills, weather_art, health, updated_at)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(html, encoding="utf-8")
    print(f"Exported Animation Handbook ({updated_at}): {len(assets)} assets, {len(CLIPS)} clips ({len(ab_data)} pending A/B), "
          f"{len(STORIES)} stories, {len(SCENE_ANIMS)} live weather scenes -> {args.out} ({len(html)//1024} KB)")


if __name__ == "__main__":
    main()
