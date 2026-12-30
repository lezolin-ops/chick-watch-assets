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
        "desc": "实时播放：时钟区减淡细雨丝 + 真机 weather_art 蘑菇与水洼 + 伞沿周期滴水 + 水洼双涟漪 + 伞下避雨小鸡。真机联网后由 Open-Meteo 实况天气自动驱动（PU-116）。",
    },
    {
        "id": "sa_after", "name": "雨后水洼踩水", "tag": "16:10 · 雨后 + 水花波纹",
        "minute": 970, "weather": "after", "autoTime": False, "splash": True, "clip": "flutter",
        "desc": "实时播放：雨后晴空水洼 + 扑翅踩水扩散波纹与 6 粒飞溅水珠（复刻 chick_sky.h splashing 逻辑）；真机真实降雨停歇后自动保留 35 分钟踩水窗口。",
    },
    {
        "id": "sa_fireflies", "name": "月夜微光萤火虫", "tag": "21:00 月夜草地 / 23:30 鸡舍",
        "minute": 1260, "weather": "clear", "autoTime": False, "splash": False, "clip": "profile_rest",
        "desc": "实时播放：暗度 ≥110 无雨时边缘常驻 5 只三层光晕呼吸缓漂萤火虫；拖动时间过 23:00 可切夜间鸡舍版。",
    },
]

# 3. 互动 — 手势反馈 + 实时演播室微游戏 + 互动拟声（引用基础段，零数据冗余）
INTERACTIONS = [
    {"id": "int_coop_feed", "kind": "minigame", "studio": "feed",      "name": "实时演播 · 日间鸡舍食盆喂食", "trigger": "点食盆 3 次填满 · 空盆自立去草地", "clip": "peck",     "bg": "src_coop_day_clock", "desc": "点击画面中黄色食盆每次加 1/3（掉粮粒子 + 粮面升高，3 次满盆）；满盆管 3 顿；点击「模拟饿了」可测试有粮干饭、空盆张望后走出右侧平滑过渡到草地自主刨地觅食。源码：chick_feed.h。"},
    {"id": "mg_butterfly",  "kind": "minigame", "studio": "butterfly", "name": "实时演播 · 白天抓蝴蝶",       "trigger": "甜区单击扑击 · 5 连击撒花",        "clip": "flutter",  "bg": "src_meadow_v2",      "desc": "1:1 复刻 chick_catch.h：蝴蝶在头顶安全带(y∈[216,294])做 8 字盘旋；在甜区点击画面触发 14% 微蹲蓄力 + 前扑位移，命中爆散粒子并点亮 5 格星点连击条；扑空惊逃 + 原地张望(look)。已接入 PU-117 扑击/连击/庆祝拟声。"},
    {"id": "mg_firefly",    "kind": "minigame", "studio": "firefly",   "name": "实时演播 · 夜间拍萤火虫",     "trigger": "暗度 ≥140 自动切换 · 跳高≤12px",   "clip": "proud",    "bg": "src_coop_night",     "desc": "1:1 复刻 chick_catch.h 夜间模式：带呼吸光晕与 2 点尾迹的萤火虫；夜间限制跳高 ≤12px 且命中反应切为得意(proud)，配合模拟时钟可直验顶部时钟零遮挡。真机 23:00–07:00 自动静音。"},
    {"id": "int_sfx_board", "kind": "sfx",      "studio": "sfx_board", "name": "互动拟声试听台（11 类）",     "trigger": "chick_sfx.c 纯 C 合成 · 0B 素材增量", "clip": "idle_life", "bg": "src_meadow_v2",   "desc": "直接由真机同源 firmware/main/chick_vec/chick_sfx.c 实时合成（22050 Hz 16-bit PCM）；仅用户主动互动发声，自主活动/天气静音，23:00–07:00 自动静音，ES8311 静默 1.5s 自动休眠。"},
    {"id": "int_tap_day",   "kind": "gesture",  "sfx": "chirp",        "name": "轻点小鸡（白天）",   "trigger": "短按角色区 · 优先级 3", "clip": "happy",    "bg": "src_meadow_v2",  "desc": "白天随机轮播开心/得意/害羞（防连续 3 次重复）；重复轻点以 1.15x 加速完成，伴随「唧/唧唧」或催促高音拟声。"},
    {"id": "int_tap_night", "kind": "gesture",  "sfx": "chirp",        "name": "轻点小鸡（夜间）",   "trigger": "短按角色区 · 优先级 3", "clip": "proud",    "bg": "src_coop_night", "desc": "夜间禁用高跳，改为得意/害羞反应，避免撞到顶部时钟并保持安静氛围（23:00–07:00 自动静音）。"},
    {"id": "int_shy",       "kind": "gesture",  "sfx": "chirp",        "name": "互动 · 害羞反馈",    "trigger": "随机情绪反馈 · 优先级 3", "clip": "shy",    "bg": "src_meadow_v2",  "desc": "柔和害羞表情与轻晃反应。"},
    {"id": "int_angry",     "kind": "gesture",  "sfx": "angry",        "name": "四连点生气",         "trigger": "连续点击 4 次 · 优先级 4", "clip": "angry", "bg": "src_meadow_v2",  "desc": "高频戳击触发炸毛生气与急促三连哼唧声，优先级高于普通轻点，不可被普通行走打断。"},
    {"id": "int_soothe",    "kind": "gesture",  "sfx": "soothe",       "name": "长按安抚",           "trigger": "长按角色区 · 优先级 5", "clip": "sit_down", "bg": "src_meadow_v2", "desc": "最高优先级手势，长按使小鸡安静坐下陪伴，伴随温柔安抚咕噜声。"},
    {"id": "int_call",      "kind": "gesture",  "sfx": "call",         "name": "轻点空地召唤",       "trigger": "点击 y≥285 草地 · 优先级 2", "clip": "walk_right", "bg": "src_meadow_v2", "desc": "小鸡应答一声短促「唧！」后按远近透视（近 100% / 远 60%）走向触点。"},
    {"id": "int_wake",      "kind": "gesture",  "sfx": "surprise",     "name": "打断打盹 / 夜间惊醒", "trigger": "睡眠或打盹时点击",     "clip": "surprise", "bg": "src_coop_night", "desc": "触发惊醒动作与上扬惊醒颤音，夜间惊醒后保留 2.5s 缓冲，无后续互动则自动回窝。"},
    {"id": "int_sad",       "kind": "gesture",  "name": "委屈难过情绪",       "trigger": "低精力/扩展负面反馈",  "clip": "sad",      "bg": "src_meadow_v2",  "desc": "低落情绪表达素材，待接入低电量/久未互动触发。"},
]

# 3. 互动拟声清单（与 chick_sfx.h 枚举 1:1 对应，导出时直接编译 chick_sfx.c 合成）
SFX_ITEMS = [
    {"key": "chirp",           "enum": "CHICK_SFX_CHIRP",           "param": 0, "seed": 101, "name": "轻点应答 · 唧唧",       "trigger": "单点小鸡",             "note": "65% 欢快双声「唧-唧」、35% 单声，每次带轻微音高/时长变奏"},
    {"key": "chirp_hurry",     "enum": "CHICK_SFX_CHIRP_HURRY",     "param": 0, "seed": 202, "name": "连点催促 · 脆唧",       "trigger": "反应中再次轻点",       "note": "短促偏高音调，配合 1.15x 加速完成当前情绪"},
    {"key": "soothe",          "enum": "CHICK_SFX_SOOTHE",          "param": 0, "seed": 303, "name": "长按安抚 · 暖咕噜",     "trigger": "长按角色区",           "note": "低频温暖颤音咕噜声，匹配安静坐下陪伴"},
    {"key": "angry",           "enum": "CHICK_SFX_ANGRY",           "param": 0, "seed": 404, "name": "四连点生气 · 三连哼唧", "trigger": "连续戳击 4 次",        "note": "急促炸毛三连哼唧，表达不满"},
    {"key": "call",            "enum": "CHICK_SFX_CALL",            "param": 0, "seed": 505, "name": "空地召唤 · 雀跃应答",   "trigger": "点击草地 / 双击召唤",  "note": "清脆短促应答声，随后小鸡跑向触点"},
    {"key": "surprise",        "enum": "CHICK_SFX_SURPRISE",        "param": 0, "seed": 606, "name": "打盹惊醒 · 上扬颤音",   "trigger": "打断打盹或睡眠",       "note": "快速上扬小惊呼，匹配惊醒动作"},
    {"key": "pounce",          "enum": "CHICK_SFX_POUNCE",          "param": 0, "seed": 707, "name": "微游戏 · 扑翅呼风",     "trigger": "抓蝴蝶/萤火虫起跳",    "note": "轻盈气声扑翅音效，随起跳动作同步触发"},
    {"key": "catch_hit_1",     "enum": "CHICK_SFX_CATCH_HIT",       "param": 1, "seed": 801, "name": "命中 1 连击 · 叮唧",    "trigger": "抓蝴蝶/萤火虫 1 连击", "note": "清脆钟铃 + 小鸡欢呼，音高随连击递增"},
    {"key": "catch_hit_2",     "enum": "CHICK_SFX_CATCH_HIT",       "param": 2, "seed": 802, "name": "命中 2 连击 · 升调",    "trigger": "抓蝴蝶/萤火虫 2 连击", "note": "连击递增音高（2/5）"},
    {"key": "catch_hit_3",     "enum": "CHICK_SFX_CATCH_HIT",       "param": 3, "seed": 803, "name": "命中 3 连击 · 升调",    "trigger": "抓蝴蝶/萤火虫 3 连击", "note": "连击递增音高（3/5）"},
    {"key": "catch_hit_4",     "enum": "CHICK_SFX_CATCH_HIT",       "param": 4, "seed": 804, "name": "命中 4 连击 · 冲刺",    "trigger": "抓蝴蝶/萤火虫 4 连击", "note": "连击递增音高（4/5），再中即满星"},
    {"key": "catch_miss",      "enum": "CHICK_SFX_CATCH_MISS",      "param": 0, "seed": 909, "name": "扑空 · 好奇下落音",     "trigger": "微游戏扑空",           "note": "温和向下滑音，匹配歪头张望(look)"},
    {"key": "catch_celebrate", "enum": "CHICK_SFX_CATCH_CELEBRATE", "param": 5, "seed": 955, "name": "5 连击满星 · 撒花庆祝", "trigger": "微游戏 5 连击满星",    "note": "明亮三音节小号角 + 双声欢呼"},
    {"key": "test_tone",       "enum": "CHICK_SFX_TEST_TONE",       "param": 0, "seed": 999, "name": "设置试音 · 标准双唧",   "trigger": "设置页「试听音效」",   "note": "确定性友好双声试听音，用于音量滑块松手验证"},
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
    {"id": "src_meadow_v2",     "name": "晨光草地原画 v2（夏）",     "group": "scene", "alpha": False, "path": "assets/backgrounds/source/morning_meadow_home_source_v2.png",    "note": "白天草地主页定稿原画（夏季默认，真机 y=446）"},
    {"id": "src_spring_sakura", "name": "四季 · 春季樱花草地",       "group": "scene", "alpha": False, "path": "assets/runtime/backgrounds/bg_spring_sakura_home_410x502.png",   "note": "春季 410×502 时钟安全构图（已打包 bg_spring_sakura.bin，待接入运行时）"},
    {"id": "src_autumn_maple",  "name": "四季 · 秋季枫叶草地",       "group": "scene", "alpha": False, "path": "assets/runtime/backgrounds/bg_autumn_maple_home_410x502.png",    "note": "秋季 410×502 时钟安全构图（已打包 bg_autumn_maple.bin，待接入运行时）"},
    {"id": "src_winter_snow",   "name": "四季 · 冬季雪景草地",       "group": "scene", "alpha": False, "path": "assets/runtime/backgrounds/bg_winter_snow_home_410x502.png",     "note": "冬季 410×502 时钟安全构图（已打包 bg_winter_snow.bin，待接入运行时）"},
    {"id": "src_seasons_sheet", "name": "四季草地总览对照表",        "group": "scene", "alpha": False, "isSheet": True, "path": "assets/backgrounds/previews/seasons_preview_contact_sheet.png", "note": "春 / 夏 / 秋 / 冬四景并排构图与时钟区可读性对照"},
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
    # v1.3 换装概念效果图（PU-125）
    {"id": "wd_outfits_4sets",  "name": "换装概念 · 4 套日常上身对比", "group": "char", "alpha": False, "isSheet": True, "path": "docs/design/wardrobe/wardrobe_outfits_4sets.jpg", "note": "v1.3 换装概念稿：夏日田园 / 樱花甜心 / 酷盖探险 / 冬日暖绒（调色板换毛色 + 头颈锚点挂件）"},
    {"id": "wd_ui_mockup",      "name": "换装概念 · 手表端极简衣橱 UI", "group": "char", "alpha": False, "isSheet": True, "path": "docs/design/wardrobe/wardrobe_ui_mockup.jpg",    "note": "v1.3 410×502 圆角安全区极简衣橱界面：顶部点数、实时预览、毛色/头饰/颈饰单层切换"},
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
            max_dim = "1100" if s.get("isSheet") else ("760" if s["group"] == "char" else "520")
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
                "isSheet": bool(s.get("isSheet", False)),
                "path": s["path"],
                "note": s["note"],
                "origSize": f"{w}×{h}",
                "src": f"data:{mime};base64,{base64.b64encode(dst.read_bytes()).decode('ascii')}",
            })
    return out


def pcm16_to_wav(pcm_bytes: bytes, sample_rate: int = 22050) -> bytes:
    data_sz = len(pcm_bytes)
    hdr = struct.pack(
        "<4sI4s4sIHHIIHH4sI",
        b"RIFF", 36 + data_sz, b"WAVE",
        b"fmt ", 16, 1, 1, sample_rate, sample_rate * 2, 2, 16,
        b"data", data_sz,
    )
    return hdr + pcm_bytes


def load_sfx_catalog() -> list:
    """Compile and run chick_sfx.c directly (single source of truth) to render WAV previews."""
    sfx_c = ROOT / "firmware/main/chick_vec/chick_sfx.c"
    if not sfx_c.exists():
        return []
    driver_lines = [
        '#include "chick_sfx.h"',
        "#include <stdio.h>",
        "#include <stdint.h>",
        "int main(int argc, char **argv) {",
        "    if (argc < 2) return 2;",
        "    static int16_t buf[22050 * 3];",
        "    chick_sfx_synth_t syn;",
        "    char path[512];",
    ]
    for it in SFX_ITEMS:
        driver_lines += [
            f'    chick_sfx_start(&syn, {it["enum"]}, {it["param"]}, {it["seed"]}u);',
            "    { size_t n = chick_sfx_render(&syn, buf, sizeof(buf)/sizeof(buf[0]), 85);",
            f'      snprintf(path, sizeof(path), "%s/{it["key"]}.pcm", argv[1]);',
            '      FILE *fp = fopen(path, "wb"); if (!fp) return 3;',
            "      fwrite(buf, sizeof(int16_t), n, fp); fclose(fp); }",
        ]
    driver_lines.append("    return 0;\n}")
    out = []
    try:
        with tempfile.TemporaryDirectory() as tmp:
            tmp_dir = Path(tmp)
            drv = tmp_dir / "render_sfx.c"
            exe = tmp_dir / "render_sfx"
            drv.write_text("\n".join(driver_lines), encoding="utf-8")
            subprocess.run(
                ["clang", "-O2", f"-I{sfx_c.parent}", str(drv), str(sfx_c), "-lm", "-o", str(exe)],
                check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
            )
            subprocess.run([str(exe), str(tmp_dir)], check=True)
            for it in SFX_ITEMS:
                pcm = (tmp_dir / f"{it['key']}.pcm").read_bytes()
                dur_ms = round(len(pcm) / 2 * 1000.0 / 22050.0)
                wav = pcm16_to_wav(pcm, 22050)
                out.append({
                    "key": it["key"],
                    "enum": it["enum"],
                    "name": it["name"],
                    "trigger": it["trigger"],
                    "note": it["note"],
                    "durationMs": dur_ms,
                    "src": "data:audio/wav;base64," + base64.b64encode(wav).decode("ascii"),
                })
    except Exception as e:
        print(f"WARN: skipped chick_sfx.c audio export: {e}")
        return []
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


def compute_wardrobe_anchors(pack_bytes: bytes) -> dict:
    """Offline optical-mocap extractor on CHIK v3 front-facing clips (0..7).
    Tracks left/right dark eyes + orange beak per frame to yield exact
    [eye_cx, eye_cy, head_rot_deg, head_sx, beak_cx, beak_cy] with 3-tap smoothing."""
    import math
    clip_names = ["idle_life", "happy", "angry", "sleep", "shy", "sad", "surprise", "proud"]

    def delta_rle(blob, dst):
        i = 0; pos = 0; n = len(blob)
        while i < n:
            ctrl = blob[i]; i += 1
            if ctrl < 0x7f:
                pos += ctrl + 1
            elif ctrl == 0x7f:
                sl = blob[i] | (blob[i + 1] << 8); i += 2; pos += sl
            elif ctrl < 0xc0:
                rl = (ctrl & 0x3f) + 2; v = blob[i]; i += 1
                dst[pos:pos + rl] = bytes([v]) * rl; pos += rl
            else:
                ll = (ctrl & 0x3f) + 1
                dst[pos:pos + ll] = blob[i:i + ll]; i += ll; pos += ll

    anchors = {}
    for cid, name in enumerate(clip_names):
        meta = struct.unpack_from("<HHHHHHHHHHHHIIII", pack_bytes, 24 + cid * 40)
        _, _, _, _, cx, cy, cw, ch, fcnt, _, pcnt, _, poff, foff, _, _ = meta
        pal = []
        for i in range(pcnt):
            rgb565, a = struct.unpack_from("<HB", pack_bytes, poff + i * 3)
            r = ((rgb565 >> 11) & 31) * 255 // 31
            g = ((rgb565 >> 5) & 63) * 255 // 63
            b = (rgb565 & 31) * 255 // 31
            pal.append((r, g, b, a))
        is_eye = [a > 180 and r < 55 and g < 45 and b < 45 for (r, g, b, a) in pal]
        is_beak = [a > 180 and r > 215 and 85 < g < 168 and b < 62 for (r, g, b, a) in pal]
        is_body = [a > 128 for (r, g, b, a) in pal]

        idx = bytearray(cw * ch)
        raw_frames = []
        last_good = [123.5, 136.0, 0.0, 1.0, 123.5, 144.5]
        for f in range(fcnt):
            doff, dsize, _, fflags = struct.unpack_from("<IIHH", pack_bytes, foff + f * 12)
            sl = pack_bytes[doff:doff + dsize]
            rle = zlib.decompress(sl, -15) if (fflags & 2) else sl
            delta_rle(rle, idx)

            bx_s = by_s = b_c = body_x_s = body_c = 0
            top_y = 279
            eye_pts = []
            for y in range(ch):
                sy = cy + y
                row = y * cw
                for x in range(cw):
                    pi = idx[row + x]
                    if not pi:
                        continue
                    sx = cx + x
                    if is_body[pi]:
                        if sy < top_y:
                            top_y = sy
                        if sy < 225:
                            body_x_s += sx; body_c += 1
                    if is_beak[pi] and sy < 200:
                        bx_s += sx; by_s += sy; b_c += 1
                    if is_eye[pi] and sy < 205:
                        eye_pts.append((sx, sy))
            bcx = body_x_s / body_c if body_c else last_good[4]
            bx = bx_s / b_c if b_c >= 10 else bcx
            by = by_s / b_c if b_c >= 10 else (top_y + 80.5)
            l_pts = [(x, y) for (x, y) in eye_pts if x < bx - 6 and abs(y - by) < 35]
            r_pts = [(x, y) for (x, y) in eye_pts if x > bx + 6 and abs(y - by) < 35]
            if len(l_pts) >= 12 and len(r_pts) >= 12:
                lx = sum(x for x, _ in l_pts) / len(l_pts)
                ly = sum(y for _, y in l_pts) / len(l_pts)
                rx = sum(x for x, _ in r_pts) / len(r_pts)
                ry = sum(y for _, y in r_pts) / len(r_pts)
                ex = (lx + rx) * 0.5
                ey = (ly + ry) * 0.5
                rot = max(-18.0, min(18.0, math.degrees(math.atan2(ry - ly, rx - lx))))
                sx_s = max(0.92, min(1.08, math.hypot(rx - lx, ry - ly) / 58.6))
                cur = [ex, ey, rot, sx_s, bx, by]
                last_good = cur
            else:
                cur = [bx, by - 8.5, last_good[2], last_good[3], bx, by]
            raw_frames.append(cur)

        # Gentle 3-tap circular smoothing on rot & sx to remove 1px quantization jitter
        smooth = []
        n = len(raw_frames)
        for i in range(n):
            p = raw_frames[(i - 1) % n]
            c = raw_frames[i]
            nx = raw_frames[(i + 1) % n]
            rot_s = 0.2 * p[2] + 0.6 * c[2] + 0.2 * nx[2]
            sx_s = 0.2 * p[3] + 0.6 * c[3] + 0.2 * nx[3]
            smooth.append([round(c[0], 1), round(c[1], 1), round(rot_s, 2), round(sx_s, 3), round(c[4], 1), round(c[5], 1)])
        anchors[name] = smooth

    # Side-facing clips (walk_right=8, peck_right=11) + mirrored aliases (walk_left, peck_left):
    # Track single dark eye (ex, ey) and right-side beak tip (bx, by) for real head pitch!
    ref_pitch = None
    for cid, name, mirror_name in [(8, "walk_right", "walk_left"), (11, "peck_right", "peck_left")]:
        meta = struct.unpack_from("<HHHHHHHHHHHHIIII", pack_bytes, 24 + cid * 40)
        _, _, _, _, cx, cy, cw, ch, fcnt, _, pcnt, _, poff, foff, _, _ = meta
        pal = []
        for i in range(pcnt):
            rgb565, a = struct.unpack_from("<HB", pack_bytes, poff + i * 3)
            r = ((rgb565 >> 11) & 31) * 255 // 31
            g = ((rgb565 >> 5) & 63) * 255 // 63
            b = (rgb565 & 31) * 255 // 31
            pal.append((r, g, b, a))
        is_eye = [a > 180 and r < 55 and g < 45 and b < 45 for (r, g, b, a) in pal]
        is_beak = [a > 180 and r > 215 and 85 < g < 168 and b < 62 for (r, g, b, a) in pal]

        idx = bytearray(cw * ch)
        raw_s = []
        last_s = [173.0, 136.5, 0.0, 1.0, 190.5, 145.5]
        for f in range(fcnt):
            doff, dsize, _, fflags = struct.unpack_from("<IIHH", pack_bytes, foff + f * 12)
            sl = pack_bytes[doff:doff + dsize]
            rle = zlib.decompress(sl, -15) if (fflags & 2) else sl
            delta_rle(rle, idx)
            ex_s = ey_s = ec = 0
            beak_pts = []
            for y in range(ch):
                sy = cy + y
                if sy > 238:
                    continue
                row = y * cw
                for x in range(cw):
                    pi = idx[row + x]
                    if not pi:
                        continue
                    sx = cx + x
                    if is_eye[pi]:
                        ex_s += sx; ey_s += sy; ec += 1
                    elif is_beak[pi]:
                        beak_pts.append((sx, sy))
            if ec >= 15:
                ex = ex_s / ec; ey = ey_s / ec
                near_b = [(x, y) for (x, y) in beak_pts if x > ex + 4 and abs(x - ex) < 36 and abs(y - ey) < 36]
                if len(near_b) >= 12:
                    bx = sum(x for x, _ in near_b) / len(near_b)
                    by = sum(y for _, y in near_b) / len(near_b)
                    ang = math.degrees(math.atan2(by - ey, bx - ex))
                    if ref_pitch is None:
                        ref_pitch = ang
                    pitch = max(-25.0, min(55.0, ang - ref_pitch))
                else:
                    bx = ex + 17.5; by = ey + 9.0; pitch = last_s[2]
                cur = [ex, ey, pitch, 1.0, bx, by]
                last_s = cur
            else:
                cur = list(last_s)
            raw_s.append(cur)
        smooth_r = []
        smooth_l = []
        n = len(raw_s)
        for i in range(n):
            p = raw_s[(i - 1) % n]; c = raw_s[i]; nx = raw_s[(i + 1) % n]
            rot_s = 0.2 * p[2] + 0.6 * c[2] + 0.2 * nx[2]
            smooth_r.append([round(c[0], 1), round(c[1], 1), round(rot_s, 2), 1.0, round(c[4], 1), round(c[5], 1)])
            smooth_l.append([round(248.0 - c[0], 1), round(c[1], 1), round(-rot_s, 2), 1.0, round(248.0 - c[4], 1), round(c[5], 1)])
        anchors[name] = smooth_r
        anchors[mirror_name] = smooth_l
    return anchors


def load_wardrobe_side_sprites() -> dict:
    d = ROOT / "docs" / "design" / "wardrobe" / "wear_side"
    out = {}
    if not d.exists():
        return out
    for p in sorted(d.glob("*.png")):
        out[p.stem] = "data:image/png;base64," + base64.b64encode(p.read_bytes()).decode("ascii")
    return out


def compute_fg_wings(pack_bytes: bytes) -> dict:
    """Extract per-frame foreground raised-wing occlusion ellipse [cx, cy, rx, ry, ang_deg]
    for clips where a wing passes in front of the chest (currently `shy`, clip 4).
    Allows neckwear (bandana/collar/scarf) to tuck cleanly BEHIND the raised wing
    while preserving any real-time fur recolor with 0 extra texture memory."""
    import math

    def delta_rle(blob, dst):
        i = 0; pos = 0; n = len(blob)
        while i < n:
            ctrl = blob[i]; i += 1
            if ctrl < 0x7f:
                pos += ctrl + 1
            elif ctrl == 0x7f:
                sl = blob[i] | (blob[i + 1] << 8); i += 2; pos += sl
            elif ctrl < 0xc0:
                rl = (ctrl & 0x3f) + 2; v = blob[i]; i += 1
                dst[pos:pos + rl] = bytes([v]) * rl; pos += rl
            else:
                ll = (ctrl & 0x3f) + 1
                dst[pos:pos + ll] = blob[i:i + ll]; i += ll; pos += ll

    out = {}
    meta = struct.unpack_from("<HHHHHHHHHHHHIIII", pack_bytes, 24 + 4 * 40)
    _, _, _, _, cx, cy, cw, ch, fcnt, _, pcnt, _, poff, foff, _, _ = meta
    pal = []
    for i in range(pcnt):
        rgb565, a = struct.unpack_from("<HB", pack_bytes, poff + i * 3)
        pal.append((((rgb565 >> 11) & 31) * 255 // 31, ((rgb565 >> 5) & 63) * 255 // 63, (rgb565 & 31) * 255 // 31, a))
    is_crease = [a > 180 and r >= 220 and g <= 198 and b <= 62 for (r, g, b, a) in pal]

    idx = bytearray(cw * ch)
    frames = []
    for f in range(fcnt):
        doff, dsize, _, fflags = struct.unpack_from("<IIHH", pack_bytes, foff + f * 12)
        sl = pack_bytes[doff:doff + dsize]
        rle = zlib.decompress(sl, -15) if (fflags & 2) else sl
        delta_rle(rle, idx)
        pts = []
        for y in range(ch):
            sy = cy + y
            if not (155 <= sy <= 212):
                continue
            row = y * cw
            for x in range(cw):
                sx = cx + x
                if not (45 <= sx <= 102):
                    continue
                if is_crease[idx[row + x]]:
                    pts.append((sx, sy))
        if len(pts) > 30:
            xs = [p[0] for p in pts]; ys = [p[1] for p in pts]
            if max(xs) > 72 and (max(xs) - min(xs)) > 24:
                mx = (min(xs) + max(xs)) * 0.5
                my = (min(ys) + max(ys)) * 0.5
                cxx = sum((x - mx) ** 2 for x in xs) / len(xs)
                cyy = sum((y - my) ** 2 for y in ys) / len(ys)
                cxy = sum((x - mx) * (y - my) for x, y in pts) / len(pts)
                ang = 0.5 * math.atan2(2 * cxy, cxx - cyy)
                ca, sa = math.cos(ang), math.sin(ang)
                us = [(x - mx) * ca + (y - my) * sa for x, y in pts]
                vs = [-(x - mx) * sa + (y - my) * ca for x, y in pts]
                rx = (max(us) - min(us)) * 0.5 + 1.2
                ry = (max(vs) - min(vs)) * 0.5 + 1.2
                frames.append([round(mx, 1), round(my, 1), round(rx, 1), round(ry, 1), round(math.degrees(ang), 1)])
                continue
        frames.append(None)
    out["shy"] = frames
    return out


def load_wardrobe_sprites() -> dict:
    # Separate display icons (sprites/) from 1:1 fitted worn overlays (wear/);
    # the live dressing stage prefers wear/ whenever available.
    out = {}
    for sub in ("sprites", "wear"):
        d = ROOT / "docs" / "design" / "wardrobe" / sub
        if not d.exists():
            continue
        for p in sorted(d.glob("*.png")):
            out[p.stem] = "data:image/png;base64," + base64.b64encode(p.read_bytes()).decode("ascii")
    return out


def build_html(pack_bytes: bytes, ab_data: dict, assets: list, skills: list, weather_art: dict, health: dict, sfx_list: list, wardrobe_sprites: dict, wardrobe_side_sprites: dict, wardrobe_anchors: dict, wardrobe_fg_wings: dict, updated_at: str) -> str:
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

  /* SFX Audition Panel */
  .sfx-grid {{ width:100%; display:grid; grid-template-columns:repeat(auto-fill, minmax(260px, 1fr)); gap:10px; }}
  .sfx-card {{ background:#fffdf8; border:1px solid #e5d8c2; border-radius:14px; padding:12px 14px; display:flex; flex-direction:column; gap:6px; box-shadow:0 4px 12px rgba(80,55,30,0.04); transition:border-color 0.15s; }}
  .sfx-card.playing {{ border-color:#ff992e; background:#fff7ea; }}
  .sfx-head {{ display:flex; justify-content:space-between; align-items:center; gap:8px; }}
  .sfx-name {{ font-size:13.5px; font-weight:700; }}
  .sfx-dur {{ font-size:11px; color:#8c7358; font-family:ui-monospace, Menlo, monospace; }}
  .sfx-trig {{ font-size:11.5px; color:#b45309; font-weight:600; }}
  .sfx-note {{ font-size:12px; color:#6b5239; line-height:1.45; flex:1; }}
  /* Wardrobe Studio Panel (5. 换装·联动) */
  .wd-wrap {{ width:100%; display:flex; gap:18px; align-items:flex-start; flex-wrap:wrap; }}
  .wd-stage {{ flex:0 0 auto; display:flex; flex-direction:column; align-items:center; gap:10px; }}
  .wd-ctrl {{ flex:1; min-width:300px; display:flex; flex-direction:column; gap:12px; }}
  .wd-box {{ background:#fffdf8; border:1px solid #e5d8c2; border-radius:14px; padding:12px 14px; box-shadow:0 4px 12px rgba(80,55,30,0.04); }}
  .wd-box h3 {{ font-size:12.5px; color:#8c7358; margin:0 0 8px; display:flex; justify-content:space-between; align-items:center; }}
  .wd-presets {{ display:grid; grid-template-columns:repeat(auto-fill, minmax(136px, 1fr)); gap:7px; }}
  .wd-pbtn {{ padding:8px 9px; border-radius:10px; border:1px solid #e2d5be; background:#fffaf0; color:#3d2e1e; cursor:pointer; text-align:left; transition:all 0.12s; }}
  .wd-pbtn:hover {{ background:#fff2dc; border-color:#f0b26e; }}
  .wd-pbtn.active {{ background:#ff992e; color:#fff; border-color:#ea721b; }}
  .wd-pbtn .pt {{ font-size:12.5px; font-weight:700; display:block; }}
  .wd-pbtn .ps {{ font-size:10.5px; opacity:0.82; display:block; margin-top:2px; }}
  .wd-chips {{ display:flex; flex-wrap:wrap; gap:6px; }}
  .wd-chip {{ padding:5px 10px; border-radius:999px; border:1px solid #dfd0b8; background:#fff; color:#4b3927; font-size:12px; cursor:pointer; }}
  .wd-chip:hover {{ background:#fff5e6; }}
  .wd-chip.active {{ background:#ff992e; color:#fff; border-color:#ea721b; font-weight:600; }}
  .wd-meta {{ font-size:12px; color:#6b5239; line-height:1.55; }}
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
      <button class="mtab" data-mode="wardrobe" style="grid-column:1 / -1">5. 换装·联动（v1.3 试衣间）</button>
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
        <button class="tbtn" id="btnPlaySfx" style="display:none">🔊 试听拟声</button>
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
        <select class="tbtn" id="skySeason" title="选择草地季节">
          <option value="meadow">夏 · 晨光草地</option>
          <option value="spring">春 · 樱花草地</option>
          <option value="autumn">秋 · 枫叶草地</option>
          <option value="winter">冬 · 雪景草地</option>
        </select>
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
        <button class="tbtn active" id="btnIntSfx">🔊 互动音效</button>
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

  <!-- SFX Audition Panel (3. 互动 -> 互动拟声试听台) -->
  <div class="panel" id="sfxPanel" style="display:none">
    <div class="top-bar">
      <div>
        <h2>互动拟声试听台（11 类 · 纯 C 合成）</h2>
        <div class="sub">直出 firmware/main/chick_vec/chick_sfx.c（22050 Hz 16-bit PCM）· 真机 ES8311 静默 1.5s 自动休眠</div>
      </div>
    </div>
    <div class="summary" style="display:block; margin-top:0; margin-bottom:12px;">
      <strong>静音与触发红线（PU-117）</strong>：仅用户主动互动发声；自主散步、啄米、日常活动与天气一律静音；夜间鸡舍时段（23:00–07:00）自动静音防打扰；设置页「音效」支持开关与 10%–100% 音量调节（默认 60%）。
    </div>
    <div class="sfx-grid" id="sfxGrid"></div>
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

  <!-- Wardrobe & Collab Studio Panel (5. 换装·联动) -->
  <div class="panel" id="wardrobePanel" style="display:none">
    <div class="top-bar">
      <div>
        <h2>小鸡换装试衣间 · 实时预览（v1.3 概念）</h2>
        <div class="sub">直连 CHIK v3 真机动画 + 128 色调色板实时换毛色 + 头颈锚点挂件（板载 32MB Flash 分区 + OTA 扩展）</div>
      </div>
      <div class="toggles">
        <button class="tbtn active" id="btnWdMask">111px 圆角遮罩</button>
        <button class="tbtn active" id="btnWdClock">显示时钟/点数</button>
        <select class="tbtn" id="wdClipSelect" title="预览动作">
          <option value="idle_life">动作：正面待机</option>
          <option value="happy">动作：开心跳跃</option>
          <option value="shy">动作：害羞歪头</option>
          <option value="proud">动作：得意撒花</option>
          <option value="angry">动作：生气抖动</option>
          <option value="sad">动作：难过低头</option>
          <option value="surprise">动作：吃惊拉长</option>
          <option value="sleep">动作：打盹点头</option>
          <option value="walk_right">动作：向右散步（侧身）</option>
          <option value="walk_left">动作：向左散步（镜像）</option>
          <option value="peck_right">动作：向右啄地（侧身）</option>
        </select>
        <select class="tbtn" id="wdDepthSelect" title="草地景深透视">
          <option value="near">景深：近景 1.00×</option>
          <option value="mid">景深：中景 0.82×</option>
          <option value="far">景深：远景 0.65×</option>
          <option value="auto">景深：远近漫步演示</option>
        </select>
        <select class="tbtn" id="wdBgSelect" title="预览背景">
          <option value="meadow">背景：夏·晨光草地</option>
          <option value="spring">背景：春·樱花草地</option>
          <option value="autumn">背景：秋·枫叶草地</option>
          <option value="winter">背景：冬·雪景草地</option>
          <option value="coop_day">背景：日间鸡舍</option>
        </select>
      </div>
    </div>
    <div class="wd-wrap">
      <div class="wd-stage">
        <canvas id="cvWardrobe" width="410" height="502" style="width:328px;height:402px;border-radius:16px;box-shadow:0 12px 30px rgba(60,40,20,0.16);background:#1b2232;"></canvas>
        <div class="phase-tag" id="wdTag">点击右侧套装或自由混搭毛色、头饰与颈饰</div>
      </div>
      <div class="wd-ctrl">
        <div class="wd-box">
          <h3><span>日常精品套装（4 套）</span><span>满意度点数解锁</span></h3>
          <div class="wd-presets" id="wdDailyPresets"></div>
        </div>
        <div class="wd-box">
          <h3><span>热门动画 / 游戏联动原型（4 套）</span><span>OTA 主题包格式</span></h3>
          <div class="wd-presets" id="wdCollabPresets"></div>
        </div>
        <div class="wd-box">
          <h3><span>自由混搭 · 毛色调色板（0 KB 帧增量）</span><span id="wdFurName">原色鹅黄</span></h3>
          <div class="wd-chips" id="wdFurChips"></div>
        </div>
        <div class="wd-box">
          <h3><span>自由混搭 · 头饰挂件（head_anchor）</span><span id="wdHatName">无</span></h3>
          <div class="wd-chips" id="wdHatChips"></div>
        </div>
        <div class="wd-box">
          <h3><span>自由混搭 · 颈饰挂件（neck_anchor）</span><span id="wdNeckName">无</span></h3>
          <div class="wd-chips" id="wdNeckChips"></div>
        </div>
        <div class="wd-box wd-meta" id="wdCostMeta"></div>
      </div>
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
const SFX_LIST     = {json.dumps(sfx_list, ensure_ascii=False)};
const PACK_B64     = "{pack_b64}";

const CLIP_MAP = Object.fromEntries(CLIPS.map(c => [c.id, c]));
const SFX_MAP  = Object.fromEntries(SFX_LIST.map(s => [s.key, s]));
let sfxAudio = null;
function playSfx(key, cardEl) {{
  const item = SFX_MAP[key];
  if (!item) return;
  try {{
    if (sfxAudio) {{ sfxAudio.pause(); sfxAudio.currentTime = 0; }}
    sfxAudio = new Audio(item.src);
    sfxAudio.volume = 0.85;
    if (cardEl) {{
      document.querySelectorAll(".sfx-card.playing").forEach(el => el.classList.remove("playing"));
      cardEl.classList.add("playing");
      sfxAudio.onended = () => cardEl.classList.remove("playing");
    }}
    sfxAudio.play().catch(() => {{}});
  }} catch (e) {{}}
}}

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
  ...ASSETS.filter(s => s.group === "scene" && !s.isSheet).map(s => ({{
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
const sfxPanel = document.getElementById("sfxPanel");
const docPanel = document.getElementById("docPanel");
const wardrobePanel = document.getElementById("wardrobePanel");
const btnPlaySfx = document.getElementById("btnPlaySfx");
let curClipSfx = null;
btnPlaySfx.onclick = () => {{ if (curClipSfx) playSfx(curClipSfx); }};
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
  [playerPanel, designPanel, skyPanel, interactPanel, sfxPanel, docPanel, wardrobePanel].forEach(p => p.style.display = p === panel ? "flex" : "none");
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
  curClipSfx = (entry._sfx && SFX_MAP[entry._sfx]) ? entry._sfx : null;
  btnPlaySfx.style.display = curClipSfx ? "inline-block" : "none";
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
  curClipSfx = null; btnPlaySfx.style.display = "none";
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
  const isScene = a.group === "scene" && !a.isSheet;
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

function openSfxBoard(it) {{
  showOnly(sfxPanel);
  activeId = it.id;
  const grid = document.getElementById("sfxGrid");
  if (!grid.children.length) {{
    SFX_LIST.forEach(s => {{
      const card = document.createElement("div");
      card.className = "sfx-card";
      card.innerHTML = `<div class="sfx-head"><span class="sfx-name">${{s.name}}</span><span class="sfx-dur">${{s.durationMs}} ms</span></div>` +
        `<div class="sfx-trig">触发：${{s.trigger}}</div>` +
        `<div class="sfx-note">${{s.note}}</div>` +
        `<div><button class="ctrl" style="width:100%">🔊 试听（${{s.key}}）</button></div>`;
      card.querySelector("button").onclick = () => playSfx(s.key, card);
      grid.appendChild(card);
    }});
  }}
  renderList();
}}

function renderFilters() {{
  const map = {{
    design:   [["all","全部"], ["char","角色设定"], ["scene","场景原画"], ["prop","道具/图层"]],
    anim:     [["all","全部"], ["ab","有 A/B 对照"], ["auto_base","基础动作"], ["auto_trans","衔接件"], ["story","情节组合"], ["scene_anim","场景天气"]],
    interact: [["all","全部"], ["gesture","手势反馈"], ["minigame","互动微游戏"], ["sfx","互动拟声"]],
    skills:   [],
    wardrobe: [],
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
      const pill = it.studio === "sfx_board" ? `${{SFX_LIST.length}} 音效` : (it.studio ? "可玩演播" : (it.kind === "minigame" ? "微游戏" : (it.sfx ? "手势·有声" : "手势")));
      const cls = it.studio ? "ab" : (it.kind === "minigame" ? "mg" : "fr");
      addRow(it.id, it.name, it.trigger, pill, cls, () => {{
        if (it.studio === "sfx_board") openSfxBoard(it);
        else if (it.studio) openInteractStudio(it);
        else openSingleClip({{ ...c, _itemId: it.id, _title: it.name, _sub: it.trigger, _sfx: it.sfx }}, it.desc, it.bg);
      }});
    }});
  }} else if (mode === "skills") {{
    SKILL_DOCS.forEach(d => addRow(d.id, d.name, d.badge, "真源同步", "ab",
      () => openDoc(d.name, "构建时自动同步自本地 Skill 磁盘文件（零双写漂移）", d.sourcePath, d.html, d.id)));
  }} else if (mode === "wardrobe") {{
    addRow("wd_studio", "实时换装试衣间（8 套 + 自由混搭）", "CHIK v3 真机动画 + 调色板 + 锚点挂件", "可交互", "ab", () => openWardrobeStudio());
    const a4 = ASSETS.find(a => a.id === "wd_outfits_4sets");
    if (a4) addRow("wd_art_4sets", "高清概念图 · 4 套日常换装上身对比", "夏日田园 / 樱花甜心 / 酷盖探险 / 冬日暖绒", "概念图", "sc", () => {{ activeId = "wd_art_4sets"; openDesignAsset(a4); renderList(); }}, a4.src);
    const aui = ASSETS.find(a => a.id === "wd_ui_mockup");
    if (aui) addRow("wd_art_ui", "高清概念图 · 手表端极简衣橱 UI", "410×502 圆角安全区 · 点数/分类/实时预览", "UI 稿", "sc", () => {{ activeId = "wd_art_ui"; openDesignAsset(aui); renderList(); }}, aui.src);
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
  }} else if (m === "wardrobe") {{
    openWardrobeStudio();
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
  active: false, minute: 420, weather: "clear", season: "meadow", autoTime: false, splash: false,
  cloud: 0, shower: 0, wet: 0, phase: 0, showClock: true, mask: true, showChick: true,
  clipId: "idle_life", chickFrame: 0, lastPhaseTs: 0, lastChickTs: 0
}};
const skyImgs = {{}};
function loadSkyImg(key, src) {{
  if (!src) return;
  const im = new Image(); im.src = src; skyImgs[key] = im;
}}
loadSkyImg("meadow", (ASSETS.find(a => a.id === "src_meadow_v2") || {{}}).src);
loadSkyImg("spring", (ASSETS.find(a => a.id === "src_spring_sakura") || {{}}).src);
loadSkyImg("autumn", (ASSETS.find(a => a.id === "src_autumn_maple") || {{}}).src);
loadSkyImg("winter", (ASSETS.find(a => a.id === "src_winter_snow") || {{}}).src);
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
  const bg = night ? skyImgs.coop : (skyImgs[s.season] || skyImgs.meadow);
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
document.getElementById("skySeason").onchange = e => {{ skyState.season = e.target.value; drawSkyFrame(); }};
document.getElementById("btnSkyClock").onclick = e => {{ skyState.showClock = !skyState.showClock; e.target.classList.toggle("active", skyState.showClock); }};
document.getElementById("btnSkyMask").onclick = e => {{
  skyState.mask = !skyState.mask; e.target.classList.toggle("active", skyState.mask);
  document.getElementById("skyFrame").classList.toggle("watch-mask", skyState.mask);
}};
document.getElementById("btnSkyChick").onclick = e => {{ skyState.showChick = !skyState.showChick; e.target.classList.toggle("active", skyState.showChick); }};

// --- Live 410x502 Interactive Studios (Day Coop Feed + Catch Butterfly/Firefly) ---
const cvInt = document.getElementById("cvInteract"), ctxInt = cvInt.getContext("2d");
const intState = {{
  studio: null, showClock: true, mask: true, showGuide: true, sfxOn: true,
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
    if (intState.sfxOn) playSfx("call");
    feedSpawnGrains();
    if (fd.hungry && (fd.phase === "idle" || fd.phase === "check_empty")) {{
      fd.phase = "walk_bowl"; fd.clip = "walk_right"; fd.frame = 0; fd.phaseMs = 0;
    }} else if (fd.phase === "idle") {{
      fd.phase = "happy"; fd.clip = "happy"; fd.frame = 0; fd.phaseMs = 0;
    }}
  }} else if (fd.phase === "idle") {{
    if (intState.sfxOn) playSfx("chirp");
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
  if (intState.sfxOn) playSfx("pounce");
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
        if (intState.sfxOn) playSfx("chirp");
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
          if (intState.sfxOn) playSfx(celeb ? "catch_celebrate" : ("catch_hit_" + g.combo));
          catchBurst(g, g.bugX, g.bugY, celeb);
          g.phase = celeb ? "celebrate" : "hit";
          g.clip = g.firefly ? "proud" : "happy";
          g.frame = 0; g.phaseMs = 0;
        }} else {{
          g.misses++;
          if (intState.sfxOn) playSfx("catch_miss");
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
document.getElementById("btnIntSfx").onclick = e => {{ intState.sfxOn = !intState.sfxOn; e.target.classList.toggle("active", intState.sfxOn); }};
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
  if (wardrobePanel.style.display !== "none") {{
    if (ts - wdState.lastTs >= 42) {{
      wdState.lastTs = ts;
      wdState.frame++;
    }}
    drawWardrobeFrame(ts);
  }}
  requestAnimationFrame(loop);
}}

// --- Wardrobe & Collab Live Studio (5. 换装·联动) ---
const cvWd = document.getElementById("cvWardrobe"), ctxWd = cvWd.getContext("2d");
const WD_SPRITE_DATA = {json.dumps(wardrobe_sprites, ensure_ascii=False)};
const WD_SIDE_SPRITE_DATA = {json.dumps(wardrobe_side_sprites, ensure_ascii=False)};
const WD_ANCHORS = {json.dumps(wardrobe_anchors, separators=(",", ":"))};
const WD_FG_WINGS = {json.dumps(wardrobe_fg_wings, separators=(",", ":"))};
const WD_SPRITE_IMGS = {{}};
const WD_SIDE_SPRITE_IMGS = {{}};
Object.entries(WD_SPRITE_DATA).forEach(([k, src]) => {{
  const im = new Image(); im.src = src; WD_SPRITE_IMGS[k] = im;
}});
Object.entries(WD_SIDE_SPRITE_DATA).forEach(([k, src]) => {{
  const im = new Image(); im.src = src; WD_SIDE_SPRITE_IMGS[k] = im;
}});
const WD_SIDE_ANCHORS = {{
  straw:       {{ slot: "head", dx: -47.5, dy: -41.5, rotMul: 1.00, lag: 0.7, sdy: 2.0, sa: 0.14 }},
  bow_clip:    {{ slot: "head", dx: -44.5, dy: -39.5, rotMul: 1.00, lag: 0.5, sdy: 2.0, sa: 0.12 }},
  sunglasses:  {{ slot: "head", dx: -17.5, dy: -17.5, rotMul: 1.00, lag: 0.0, sdy: 2.0, sa: 0.14 }},
  beanie:      {{ slot: "head", dx: -46.0, dy: -57.0, rotMul: 1.00, lag: 0.6, sdy: 2.0, sa: 0.14 }},
  mint_bow:    {{ slot: "neck", dx: -14.0, dy:  46.0, rotMul: 0.45, lag: 0.2, sdy: 2.0, sa: 0.12 }},
  pink_collar: {{ slot: "neck", dx: -64.0, dy:  35.5, rotMul: 0.45, lag: 0.2, sdy: 2.0, sa: 0.12 }},
  red_bandana: {{ slot: "neck", dx: -63.0, dy:  23.5, rotMul: 0.45, lag: 0.2, sdy: 2.0, sa: 0.14 }},
  plaid_scarf: {{ slot: "neck", dx: -63.5, dy:  37.0, rotMul: 0.45, lag: 0.2, sdy: 2.0, sa: 0.14 }},
}};
// Offsets are strictly relative to optical-mocap landmarks:
// slot "head" -> relative to eye-pair center (ex, ey) + headRot (+ subtle spring lag for hats)
// slot "neck" -> relative to beak center (bx, by) + headRot * 0.40
const WD_SPRITE_ANCHORS = {{
  straw:       {{ slot: "head", dx: 4.0, dy: -39.5, sx: 1.00, sy: 1.00, rotMul: 1.00, lag: 1.0, sdy: 2.5, sa: 0.16 }},
  bow_clip:    {{ slot: "head", dx: 33, dy: -44, sx: 1.00, sy: 1.00, rotMul: 1.00, lag: 0.6, sdy: 2.5, sa: 0.15 }},
  sunglasses:  {{ slot: "head", dx: 0,  dy: -2,  sx: 1.00, sy: 1.00, rotMul: 1.00, lag: 0.0, sdy: 2.5, sa: 0.18 }},
  beanie:      {{ slot: "head", dx: 0.5, dy: -64.5, sx: 1.00, sy: 1.00, rotMul: 1.00, lag: 0.7, sdy: 2.5, sa: 0.16 }},
  mint_bow:    {{ slot: "neck", dx: 0,  dy: 24,   sx: 0.96, sy: 0.96, rotMul: 0.40, lag: 0.2, sdy: 2.5, sa: 0.16 }},
  pink_collar: {{ slot: "neck", dx: 0,  dy: 31.0, sx: 1.00, sy: 1.00, rotMul: 0.35, lag: 0.2, sdy: 2.5, sa: 0.14 }},
  red_bandana: {{ slot: "neck", dx: 0,  dy: 41.5, sx: 1.00, sy: 1.00, rotMul: 0.35, lag: 0.2, sdy: 2.0, sa: 0.14 }},
  plaid_scarf: {{ slot: "neck", dx: 0.5, dy: 44.0, sx: 1.00, sy: 1.00, rotMul: 0.35, lag: 0.3, sdy: 2.5, sa: 0.16 }},
}};
const WD_FURS = [
  {{ id: "yellow",  name: "原色鹅黄", pts: 0,   map: null }},
  {{ id: "sakura",  name: "樱花粉",   pts: 80,  map: [255, 198, 214], shade: [228, 152, 174] }},
  {{ id: "cream",   name: "奶白棉花", pts: 100, map: [253, 248, 236], shade: [222, 206, 184] }},
  {{ id: "lemon",   name: "闪电柠檬", pts: 120, map: [255, 238, 76],  shade: [228, 194, 34]  }},
  {{ id: "matcha",  name: "抹茶青团", pts: 120, map: [194, 236, 168], shade: [148, 196, 124] }},
  {{ id: "vanilla", name: "奶油香草", pts: 90,  map: [255, 242, 196], shade: [226, 200, 146] }},
];
const WD_HATS = [
  {{ id: "none",       name: "无",         pts: 0,   kb: 0 }},
  {{ id: "straw",      name: "田园草帽",   pts: 100, kb: 3 }},
  {{ id: "bow_clip",   name: "白蝴蝶结",   pts: 90,  kb: 2 }},
  {{ id: "sunglasses", name: "酷盖墨镜",   pts: 150, kb: 2 }},
  {{ id: "beanie",     name: "冬日针织帽", pts: 120, kb: 3 }},
  {{ id: "pirate_hat", name: "航海草帽",   pts: 180, kb: 3 }},
  {{ id: "bolt_ears",  name: "闪电尖耳套", pts: 220, kb: 3 }},
  {{ id: "hero_cap",   name: "勇者红帽",   pts: 200, kb: 3 }},
  {{ id: "wizard_hat", name: "星空巫师帽", pts: 240, kb: 4 }},
];
const WD_NECKS = [
  {{ id: "none",        name: "无",         pts: 0,   kb: 0 }},
  {{ id: "mint_bow",    name: "浅绿领结",   pts: 60,  kb: 2 }},
  {{ id: "pink_collar", name: "粉花边领",   pts: 80,  kb: 2 }},
  {{ id: "red_bandana", name: "红探险巾",   pts: 90,  kb: 2 }},
  {{ id: "plaid_scarf", name: "红格围巾",   pts: 120, kb: 3 }},
  {{ id: "red_cape",    name: "航海红披风", pts: 180, kb: 3 }},
  {{ id: "bolt_bow",    name: "闪电领结",   pts: 150, kb: 2 }},
  {{ id: "blue_kerch",  name: "勇者蓝领巾", pts: 160, kb: 2 }},
  {{ id: "acad_scarf",  name: "学院条纹巾", pts: 180, kb: 3 }},
];
const WD_DAILY_PRESETS = [
  {{ id: "summer", name: "夏日田园", sub: "草帽 + 浅绿领结",      fur: "yellow", hat: "straw",      neck: "mint_bow",    bg: "meadow" }},
  {{ id: "sakura", name: "樱花甜心", sub: "樱花粉 + 发夹 + 花边", fur: "sakura", hat: "bow_clip",   neck: "pink_collar", bg: "spring" }},
  {{ id: "cool",   name: "酷盖探险", sub: "奶白 + 墨镜 + 红领巾", fur: "cream",  hat: "sunglasses", neck: "red_bandana", bg: "meadow" }},
  {{ id: "winter", name: "冬日暖绒", sub: "针织帽 + 红格围巾",    fur: "yellow", hat: "beanie",     neck: "plaid_scarf", bg: "winter" }},
];
const WD_COLLAB_PRESETS = [
  {{ id: "voyage", name: "航海冒险", sub: "红带草帽 + 红短披风",  fur: "yellow",  hat: "pirate_hat", neck: "red_cape",   bg: "meadow" }},
  {{ id: "bolt",   name: "闪电萌宠", sub: "柠檬黄 + 尖耳 + 闪电", fur: "lemon",   hat: "bolt_ears",  neck: "bolt_bow",   bg: "meadow" }},
  {{ id: "hero",   name: "像素勇者", sub: "星徽红帽 + 宝蓝领巾",  fur: "yellow",  hat: "hero_cap",   neck: "blue_kerch", bg: "meadow" }},
  {{ id: "magic",  name: "魔法学院", sub: "星空巫师帽 + 条纹巾",  fur: "vanilla", hat: "wizard_hat", neck: "acad_scarf", bg: "autumn" }},
];
const wdState = {{
  preset: "summer", fur: "yellow", hat: "straw", neck: "mint_bow",
  bg: "meadow", clipId: "idle_life", depth: "near", mask: true, showClock: true, frame: 0, lastTs: 0,
  lagY: 0, lagRot: 0, prevEy: 136.0, prevRot: 0,
}};
const wdRecolorCanvas = document.createElement("canvas");
wdRecolorCanvas.width = 248; wdRecolorCanvas.height = 279;
const wdRecolorCtx = wdRecolorCanvas.getContext("2d", {{ willReadFrequently: true }});
// Padded chick-local compositor (320x340, chick placed at PAD_X=36, PAD_Y=40)
// so wide/tall hats never clip during happy jumps or head tilts, AND the entire
// dressed chick scales as one locked unit under meadow depth perspective!
const WD_PAD_X = 36, WD_PAD_Y = 40, WD_COMP_W = 320, WD_COMP_H = 340;
const wdCompCanvas = document.createElement("canvas");
wdCompCanvas.width = WD_COMP_W; wdCompCanvas.height = WD_COMP_H;
const wdCompCtx = wdCompCanvas.getContext("2d");
const wdShadCanvas = document.createElement("canvas");
wdShadCanvas.width = WD_COMP_W; wdShadCanvas.height = WD_COMP_H;
const wdShadCtx = wdShadCanvas.getContext("2d");

function getFrameAnchor(clipId, fIdx) {{
  const arr = WD_ANCHORS[clipId];
  if (!arr || !arr.length) return [123.5, 136.0, 0, 1.0, 123.5, 144.5];
  return arr[fIdx % arr.length];
}}

function recolorChickBitmap(srcCanvas, furObj) {{
  if (!furObj || !furObj.map) return srcCanvas;
  wdRecolorCtx.clearRect(0, 0, 248, 279);
  wdRecolorCtx.drawImage(srcCanvas, 0, 0);
  const img = wdRecolorCtx.getImageData(0, 0, 248, 279);
  const d = img.data;
  const [tr, tg, tb] = furObj.map;
  const [sr, sg, sb] = furObj.shade || [tr * 0.86, tg * 0.82, tb * 0.82];
  for (let i = 0; i < d.length; i += 4) {{
    const a = d[i+3];
    if (a < 8) continue;
    const r = d[i], g = d[i+1], b = d[i+2];
    const mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    const mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    const diff = mx - mn;
    const sat = mx > 1 ? diff / mx : 0;
    let h = 0;
    if (diff > 0.5) {{
      if (mx === r) h = 60 * (((g - b) / diff + 6) % 6);
      else if (mx === g) h = 60 * ((b - r) / diff + 2);
      else h = 60 * ((r - g) / diff + 4);
    }}
    let hw = 0;
    if (h >= 34 && h <= 68) {{
      const wLo = Math.min(1, Math.max(0, (h - 34) / 9));
      const wHi = Math.min(1, Math.max(0, (68 - h) / 8));
      hw = wLo * wHi;
    }}
    const vw = Math.min(1, Math.max(0, (mx - 110) / 50));
    const sw = Math.min(1, Math.max(0, (sat - 0.20) / 0.22));
    const w = hw * vw * sw;
    if (w > 0.001) {{
      const lum = (0.299 * r + 0.587 * g + 0.114 * b) / 212;
      const shade = Math.max(0, Math.min(1, (lum - 0.72) / 0.30));
      const gain = Math.min(1.08, lum / 0.96);
      const nr = (sr * (1 - shade) + tr * shade) * gain;
      const ng = (sg * (1 - shade) + tg * shade) * gain;
      const nb = (sb * (1 - shade) + tb * shade) * gain;
      d[i]   = Math.min(255, Math.round(r * (1 - w) + nr * w));
      d[i+1] = Math.min(255, Math.round(g * (1 - w) + ng * w));
      d[i+2] = Math.min(255, Math.round(b * (1 - w) + nb * w));
    }}
  }}
  wdRecolorCtx.putImageData(img, 0, 0);
  return wdRecolorCanvas;
}}

function drawWdSpriteOnChick(id, anc, lagY, lagRot, sideMode) {{
  const isSide = sideMode !== 0;
  const im = isSide ? WD_SIDE_SPRITE_IMGS[id] : WD_SPRITE_IMGS[id];
  const meta = isSide ? WD_SIDE_ANCHORS[id] : WD_SPRITE_ANCHORS[id];
  if (!im || !im.complete || !im.naturalWidth || !meta) return false;
  const [ex, ey, rotDeg, sx, bx, by] = anc;
  const ax = (meta.slot === "head" ? ex : bx) + WD_PAD_X;
  const ay = (meta.slot === "head" ? ey : by) + WD_PAD_Y;
  const rad = (rotDeg * Math.PI / 180) * meta.rotMul + lagRot * meta.lag;
  const ly = lagY * meta.lag;
  const scX = (meta.sx || 1.0) * sx * (sideMode < 0 ? -1 : 1);
  const scY = (meta.sy || 1.0) * sx;
  const iw = im.naturalWidth, ih = im.naturalHeight;

  // Warm contact shadow clipped strictly to chick silhouette (source-atop)
  if (meta.sa > 0) {{
    wdShadCtx.clearRect(0, 0, WD_COMP_W, WD_COMP_H);
    wdShadCtx.save();
    wdShadCtx.globalCompositeOperation = "source-over";
    wdShadCtx.translate(ax, ay + ly + meta.sdy);
    wdShadCtx.rotate(rad);
    wdShadCtx.scale(scX, scY);
    wdShadCtx.drawImage(im, meta.dx - iw / 2, meta.dy - ih / 2);
    wdShadCtx.restore();
    wdShadCtx.save();
    wdShadCtx.globalCompositeOperation = "source-in";
    wdShadCtx.fillStyle = "rgba(125, 72, 48, 1)";
    wdShadCtx.fillRect(0, 0, WD_COMP_W, WD_COMP_H);
    wdShadCtx.restore();

    wdCompCtx.save();
    wdCompCtx.globalCompositeOperation = "source-atop";
    wdCompCtx.globalAlpha = meta.sa;
    wdCompCtx.drawImage(wdShadCanvas, 0, 0);
    wdCompCtx.restore();
  }}

  wdCompCtx.save();
  wdCompCtx.globalCompositeOperation = "source-over";
  wdCompCtx.translate(ax, ay + ly);
  wdCompCtx.rotate(rad);
  wdCompCtx.scale(scX, scY);
  wdCompCtx.drawImage(im, meta.dx - iw / 2, meta.dy - ih / 2);
  wdCompCtx.restore();
  return true;
}}

// Layer 3 (Route 1 foreground wing occlusion): re-composite the raised wing from
// the already-recolored chick frame OVER neckwear so shy/wave animations never clip!
function restoreFgWingOverNeck(chickBmp, clipId, fIdx) {{
  const arr = WD_FG_WINGS[clipId];
  if (!arr || !arr.length) return;
  const w = arr[fIdx % arr.length];
  if (!w) return;
  const [wx, wy, rx, ry, angDeg] = w;
  wdShadCtx.clearRect(0, 0, WD_COMP_W, WD_COMP_H);
  wdShadCtx.save();
  wdShadCtx.globalCompositeOperation = "source-over";
  wdShadCtx.drawImage(chickBmp, WD_PAD_X, WD_PAD_Y);
  wdShadCtx.globalCompositeOperation = "destination-in";
  wdShadCtx.translate(wx + WD_PAD_X, wy + WD_PAD_Y);
  wdShadCtx.rotate(angDeg * Math.PI / 180);
  wdShadCtx.scale(rx, ry);
  const g = wdShadCtx.createRadialGradient(0, 0, 0.90, 0, 0, 1.04);
  g.addColorStop(0, "rgba(0,0,0,1)");
  g.addColorStop(1, "rgba(0,0,0,0)");
  wdShadCtx.fillStyle = g;
  wdShadCtx.beginPath();
  wdShadCtx.arc(0, 0, 1.06, 0, Math.PI * 2);
  wdShadCtx.fill();
  wdShadCtx.restore();

  wdCompCtx.save();
  wdCompCtx.globalCompositeOperation = "source-over";
  wdCompCtx.drawImage(wdShadCanvas, 0, 0);
  wdCompCtx.restore();
}}

function drawWdNeck(ctx, id, cx, cy, bob) {{
  ctx.save();
  ctx.translate(cx, cy + bob);
  if (id === "mint_bow") {{
    ctx.fillStyle = "#5ed2a8"; ctx.strokeStyle = "#2b8a6b"; ctx.lineWidth = 2;
    ctx.beginPath(); ctx.moveTo(0, 0); ctx.lineTo(-22, -11); ctx.lineTo(-20, 11); ctx.closePath(); ctx.fill(); ctx.stroke();
    ctx.beginPath(); ctx.moveTo(0, 0); ctx.lineTo(22, -11); ctx.lineTo(20, 11); ctx.closePath(); ctx.fill(); ctx.stroke();
    ctx.fillStyle = "#8bf0ca"; ctx.beginPath(); ctx.arc(0, 0, 6.5, 0, Math.PI * 2); ctx.fill(); ctx.stroke();
  }} else if (id === "pink_collar") {{
    ctx.fillStyle = "#fff5f8"; ctx.strokeStyle = "#f29ab4"; ctx.lineWidth = 2.2;
    ctx.beginPath();
    ctx.moveTo(-42, -10);
    ctx.quadraticCurveTo(-24, 16, 0, 12);
    ctx.quadraticCurveTo(24, 16, 42, -10);
    ctx.quadraticCurveTo(18, 2, 0, 0);
    ctx.quadraticCurveTo(-18, 2, -42, -10);
    ctx.closePath(); ctx.fill(); ctx.stroke();
    ctx.fillStyle = "#ff85aa"; ctx.beginPath(); ctx.arc(0, 6, 4.5, 0, Math.PI * 2); ctx.fill();
  }} else if (id === "red_bandana" || id === "blue_kerch") {{
    const isBlue = id === "blue_kerch";
    ctx.fillStyle = isBlue ? "#2d6cdf" : "#e64a45";
    ctx.strokeStyle = isBlue ? "#1b4494" : "#9c2824"; ctx.lineWidth = 2.2;
    ctx.beginPath();
    ctx.moveTo(-40, -10); ctx.quadraticCurveTo(0, 4, 40, -10);
    ctx.lineTo(0, 26); ctx.closePath(); ctx.fill(); ctx.stroke();
    if (isBlue) {{
      ctx.fillStyle = "#ffd54f"; ctx.strokeStyle = "#b88200"; ctx.lineWidth = 1.6;
      ctx.beginPath(); ctx.arc(0, 4, 6, 0, Math.PI * 2); ctx.fill(); ctx.stroke();
    }} else {{
      ctx.fillStyle = "#ff8a80"; ctx.beginPath(); ctx.arc(0, 2, 4.5, 0, Math.PI * 2); ctx.fill();
    }}
  }} else if (id === "plaid_scarf" || id === "acad_scarf") {{
    const isAcad = id === "acad_scarf";
    ctx.fillStyle = isAcad ? "#8e1b2d" : "#d93b3b";
    ctx.strokeStyle = isAcad ? "#570d18" : "#8c1d1d"; ctx.lineWidth = 2.2;
    ctx.beginPath(); ctx.roundRect(-48, -10, 96, 22, 10); ctx.fill(); ctx.stroke();
    // Hanging tail
    ctx.beginPath(); ctx.roundRect(14, 6, 22, 34, 6); ctx.fill(); ctx.stroke();
    // Stripes
    ctx.fillStyle = isAcad ? "#f6c945" : "#ffd166";
    ctx.fillRect(-30, -8, 8, 18); ctx.fillRect(2, -8, 8, 18); ctx.fillRect(16, 18, 18, 6); ctx.fillRect(16, 29, 18, 5);
  }} else if (id === "red_cape") {{
    ctx.fillStyle = "#dc3535"; ctx.strokeStyle = "#8a1919"; ctx.lineWidth = 2.2;
    ctx.beginPath();
    ctx.moveTo(-46, -8); ctx.quadraticCurveTo(-68, 22, -52, 42);
    ctx.quadraticCurveTo(-22, 26, -34, 4); ctx.closePath(); ctx.fill(); ctx.stroke();
    ctx.beginPath();
    ctx.moveTo(46, -8); ctx.quadraticCurveTo(68, 22, 52, 42);
    ctx.quadraticCurveTo(22, 26, 34, 4); ctx.closePath(); ctx.fill(); ctx.stroke();
    ctx.beginPath(); ctx.roundRect(-44, -10, 88, 16, 8); ctx.fill(); ctx.stroke();
    ctx.fillStyle = "#ffd54f"; ctx.beginPath(); ctx.arc(0, -2, 6, 0, Math.PI * 2); ctx.fill();
  }} else if (id === "bolt_bow") {{
    ctx.fillStyle = "#ffe033"; ctx.strokeStyle = "#b87400"; ctx.lineWidth = 2;
    ctx.beginPath();
    ctx.moveTo(-4, -12); ctx.lineTo(10, -12); ctx.lineTo(2, -1); ctx.lineTo(12, -1);
    ctx.lineTo(-6, 18); ctx.lineTo(-1, 3); ctx.lineTo(-11, 3); ctx.closePath();
    ctx.fill(); ctx.stroke();
  }}
  ctx.restore();
}}

function drawWdHat(ctx, id, cx, cy, bob) {{
  ctx.save();
  ctx.translate(cx, cy + bob);
  if (id === "straw" || id === "pirate_hat") {{
    const isPirate = id === "pirate_hat";
    const brimW = isPirate ? 78 : 66;
    ctx.rotate(isPirate ? -0.05 : -0.08);
    // Brim
    ctx.fillStyle = isPirate ? "#f7cb52" : "#f2c97d";
    ctx.strokeStyle = "#a8732a"; ctx.lineWidth = 2.4;
    ctx.beginPath(); ctx.ellipse(0, 6, brimW, 18, 0, 0, Math.PI * 2); ctx.fill(); ctx.stroke();
    // Crown
    ctx.beginPath(); ctx.ellipse(0, -10, 42, 26, 0, Math.PI, 0); ctx.closePath(); ctx.fill(); ctx.stroke();
    // Red ribbon
    ctx.fillStyle = isPirate ? "#e03131" : "#e85d56";
    ctx.fillRect(-41, -12, 82, 11);
    if (!isPirate) {{
      ctx.beginPath(); ctx.moveTo(32, -6); ctx.lineTo(48, -14); ctx.lineTo(46, 2); ctx.closePath(); ctx.fill();
    }}
  }} else if (id === "bow_clip") {{
    ctx.translate(30, 4); ctx.rotate(0.28);
    ctx.fillStyle = "#fff9fb"; ctx.strokeStyle = "#e892ae"; ctx.lineWidth = 2.2;
    ctx.beginPath(); ctx.ellipse(-15, 0, 15, 10, -0.2, 0, Math.PI * 2); ctx.fill(); ctx.stroke();
    ctx.beginPath(); ctx.ellipse(15, 0, 15, 10, 0.2, 0, Math.PI * 2); ctx.fill(); ctx.stroke();
    ctx.fillStyle = "#ffacc7"; ctx.beginPath(); ctx.arc(0, 0, 6.5, 0, Math.PI * 2); ctx.fill(); ctx.stroke();
  }} else if (id === "sunglasses") {{
    ctx.translate(0, 48);
    ctx.strokeStyle = "#2b2b33"; ctx.lineWidth = 3.5;
    ctx.beginPath(); ctx.moveTo(-46, -2); ctx.lineTo(46, -2); ctx.stroke();
    [-25, 25].forEach(ox => {{
      ctx.fillStyle = "#262833"; ctx.strokeStyle = "#16171f"; ctx.lineWidth = 3;
      ctx.beginPath(); ctx.arc(ox, 0, 19, 0, Math.PI * 2); ctx.fill(); ctx.stroke();
      ctx.strokeStyle = "rgba(255,255,255,0.45)"; ctx.lineWidth = 2.5;
      ctx.beginPath(); ctx.arc(ox - 5, -5, 7, Math.PI * 1.05, Math.PI * 1.45); ctx.stroke();
    }});
  }} else if (id === "beanie") {{
    // Pom-pom
    ctx.fillStyle = "#fff8ee"; ctx.strokeStyle = "#d9c2a6"; ctx.lineWidth = 2;
    ctx.beginPath(); ctx.arc(0, -44, 13, 0, Math.PI * 2); ctx.fill(); ctx.stroke();
    // Knit dome
    ctx.fillStyle = "#d94343"; ctx.strokeStyle = "#8a1e1e"; ctx.lineWidth = 2.4;
    ctx.beginPath(); ctx.ellipse(0, 2, 48, 40, 0, Math.PI, 0); ctx.closePath(); ctx.fill(); ctx.stroke();
    // Nordic white band
    ctx.fillStyle = "#fff5e6"; ctx.fillRect(-45, -16, 90, 9);
    // Cuff
    ctx.fillStyle = "#c93434"; ctx.beginPath(); ctx.roundRect(-52, -4, 104, 17, 8); ctx.fill(); ctx.stroke();
  }} else if (id === "bolt_ears") {{
    // Left & right pointed black-tipped ears
    [[-34, -0.42], [34, 0.42]].forEach(([ex, rot]) => {{
      ctx.save(); ctx.translate(ex, 0); ctx.rotate(rot);
      ctx.fillStyle = "#ffe838"; ctx.strokeStyle = "#b87a00"; ctx.lineWidth = 2.2;
      ctx.beginPath(); ctx.ellipse(0, -34, 13, 40, 0, 0, Math.PI * 2); ctx.fill(); ctx.stroke();
      ctx.save(); ctx.beginPath(); ctx.ellipse(0, -34, 12.5, 39, 0, 0, Math.PI * 2); ctx.clip();
      ctx.fillStyle = "#2b2520"; ctx.fillRect(-16, -78, 32, 24);
      ctx.restore();
      ctx.restore();
    }});
    // Extra rosy round cheeks for lightning vibe
    ctx.fillStyle = "rgba(255, 72, 72, 0.72)";
    ctx.beginPath(); ctx.arc(-43, 66, 11, 0, Math.PI * 2); ctx.fill();
    ctx.beginPath(); ctx.arc(43, 66, 11, 0, Math.PI * 2); ctx.fill();
  }} else if (id === "hero_cap") {{
    ctx.fillStyle = "#e03131"; ctx.strokeStyle = "#8c1717"; ctx.lineWidth = 2.4;
    ctx.beginPath(); ctx.ellipse(0, 4, 48, 34, 0, Math.PI, 0); ctx.closePath(); ctx.fill(); ctx.stroke();
    // Visor
    ctx.fillStyle = "#c92a2a";
    ctx.beginPath(); ctx.ellipse(8, 6, 52, 12, 0.04, 0, Math.PI); ctx.closePath(); ctx.fill(); ctx.stroke();
    // White badge + golden star
    ctx.fillStyle = "#fff"; ctx.beginPath(); ctx.arc(0, -12, 13, 0, Math.PI * 2); ctx.fill();
    ctx.fillStyle = "#ffb703"; ctx.font = "bold 16px sans-serif"; ctx.textAlign = "center"; ctx.fillText("★", 0, -6);
  }} else if (id === "wizard_hat") {{
    ctx.rotate(-0.08);
    // Wide brim
    ctx.fillStyle = "#243463"; ctx.strokeStyle = "#131c38"; ctx.lineWidth = 2.4;
    ctx.beginPath(); ctx.ellipse(0, 8, 72, 16, 0, 0, Math.PI * 2); ctx.fill(); ctx.stroke();
    // Tall pointed cone
    ctx.beginPath();
    ctx.moveTo(-40, 4); ctx.quadraticCurveTo(-10, -56, 16, -76);
    ctx.quadraticCurveTo(22, -34, 40, 4); ctx.closePath(); ctx.fill(); ctx.stroke();
    // Gold band & stars
    ctx.fillStyle = "#f6c945"; ctx.fillRect(-38, -5, 76, 8);
    ctx.font = "13px sans-serif"; ctx.fillText("✦", -12, -26); ctx.fillText("★", 8, -44);
  }}
  ctx.restore();
}}

function drawWardrobeFrame(ts) {{
  ctxWd.clearRect(0, 0, 410, 502);
  ctxWd.save();
  if (wdState.mask) {{
    ctxWd.beginPath(); ctxWd.roundRect(0, 0, 410, 502, 111); ctxWd.clip();
  }}
  const bgImg = skyImgs[wdState.bg] || skyImgs.meadow;
  if (bgImg && bgImg.complete) ctxWd.drawImage(bgImg, 0, 0, 410, 502);
  else {{ ctxWd.fillStyle = "#7cc6f5"; ctxWd.fillRect(0, 0, 410, 502); }}

  // Subtle top vignette for crisp clock legibility
  const topGrad = ctxWd.createLinearGradient(0, 0, 0, 195);
  topGrad.addColorStop(0, "rgba(22, 42, 74, 0.28)");
  topGrad.addColorStop(1, "rgba(22, 42, 74, 0)");
  ctxWd.fillStyle = topGrad; ctxWd.fillRect(0, 0, 410, 195);

  // Decode & render live CHIK v3 chick in local space (optical-mocap anchors + damped follow-through),
  // then blit the unified dressed chick with exact meadow depth-perspective scaling!
  const entry = CLIP_MAP[wdState.clipId] || CLIP_MAP["idle_life"];
  const dec = decodeClip(entry);
  const fIdx = wdState.frame % dec.bitmaps.length;
  const srcBmp = dec.bitmaps[fIdx];
  const anc = getFrameAnchor(wdState.clipId, fIdx);
  const curEy = anc[1], curRot = anc[2] * Math.PI / 180;
  // Subtle damped follow-through lag (capped so hats never detach from the head)
  const velY = Math.max(-8, Math.min(8, curEy - wdState.prevEy));
  const velR = Math.max(-0.08, Math.min(0.08, curRot - wdState.prevRot));
  wdState.lagY   = wdState.lagY   * 0.55 - velY * 0.35;
  wdState.lagRot = wdState.lagRot * 0.55 - velR * 0.35;
  wdState.prevEy = curEy; wdState.prevRot = curRot;

  const furObj = WD_FURS.find(f => f.id === wdState.fur) || WD_FURS[0];
  const bmp = recolorChickBitmap(srcBmp, furObj);

  wdCompCtx.clearRect(0, 0, WD_COMP_W, WD_COMP_H);
  wdCompCtx.globalCompositeOperation = "source-over";
  wdCompCtx.drawImage(bmp, WD_PAD_X, WD_PAD_Y);

  const sideMode = (wdState.clipId === "walk_right" || wdState.clipId === "peck_right") ? 1
                 : (wdState.clipId === "walk_left"  || wdState.clipId === "peck_left")  ? -1 : 0;
  let neckFallback = false, hatFallback = false;
  if (wdState.neck !== "none") {{
    neckFallback = !drawWdSpriteOnChick(wdState.neck, anc, wdState.lagY, wdState.lagRot, sideMode);
    if (!neckFallback) restoreFgWingOverNeck(bmp, wdState.clipId, fIdx);
  }}
  if (wdState.hat !== "none")  hatFallback  = !drawWdSpriteOnChick(wdState.hat, anc, wdState.lagY, wdState.lagRot, sideMode);

  // Depth-perspective mapping matching chick_scene.c (ground_y <-> scale)
  let depthScale = 1.0, groundY = wdState.bg === "coop_day" ? 430 : 446, cx = 205;
  if (wdState.bg !== "coop_day") {{
    if (wdState.depth === "mid")       {{ depthScale = 0.82; groundY = 392; }}
    else if (wdState.depth === "far")  {{ depthScale = 0.65; groundY = 342; }}
    else if (wdState.depth === "auto") {{
      const t = 0.5 - 0.5 * Math.cos(ts * 0.0009);
      depthScale = 1.00 - t * 0.35;
      groundY = Math.round(446 - t * 104);
      cx = Math.round(205 + Math.sin(ts * 0.0009) * 34);
    }}
  }}
  // Ground foot pivot in local compositor is (WD_PAD_X + 124, WD_PAD_Y + 255)
  const footX = WD_PAD_X + 124, footY = WD_PAD_Y + 255;
  ctxWd.save();
  ctxWd.translate(cx, groundY);
  ctxWd.scale(depthScale, depthScale);
  ctxWd.drawImage(wdCompCanvas, -footX, -footY);
  // Procedural fallback only for collab preview items without PNG sprites yet
  const headDy = curEy - 136.0;
  if (neckFallback) drawWdNeck(ctxWd, wdState.neck, 0, -72, headDy);
  if (hatFallback)  drawWdHat(ctxWd, wdState.hat, 0, -178, headDy);
  ctxWd.restore();

  // Simulated watch clock + satisfaction points pill
  if (wdState.showClock) {{
    ctxWd.save();
    ctxWd.fillStyle = "rgba(255,255,255,0.95)";
    ctxWd.shadowColor = "rgba(10,18,38,0.32)"; ctxWd.shadowBlur = 8;
    ctxWd.textAlign = "center";
    ctxWd.font = "700 64px -apple-system, BlinkMacSystemFont, sans-serif";
    ctxWd.fillText("09:30", 205, 126);
    ctxWd.font = "600 17px -apple-system, BlinkMacSystemFont, sans-serif";
    ctxWd.fillStyle = "rgba(255,255,255,0.90)";
    ctxWd.fillText("12月27日 周日  ·  8240 步", 205, 158);
    // Points pill at safe top-center
    ctxWd.shadowBlur = 0;
    ctxWd.fillStyle = "rgba(255, 243, 212, 0.92)";
    ctxWd.beginPath(); ctxWd.roundRect(156, 36, 98, 28, 14); ctxWd.fill();
    ctxWd.fillStyle = "#b45309";
    ctxWd.font = "700 15px -apple-system, BlinkMacSystemFont, sans-serif";
    ctxWd.fillText("★ 260 点", 205, 55);
    ctxWd.restore();
  }}
  ctxWd.restore();
}}

function syncWardrobeUI() {{
  const furObj  = WD_FURS.find(x => x.id === wdState.fur)  || WD_FURS[0];
  const hatObj  = WD_HATS.find(x => x.id === wdState.hat)  || WD_HATS[0];
  const neckObj = WD_NECKS.find(x => x.id === wdState.neck) || WD_NECKS[0];
  document.getElementById("wdFurName").textContent  = `${{furObj.name}} (${{furObj.pts ? "★" + furObj.pts : "默认"}})`;
  document.getElementById("wdHatName").textContent  = `${{hatObj.name}} (${{hatObj.pts ? "★" + hatObj.pts : "免费"}})`;
  document.getElementById("wdNeckName").textContent = `${{neckObj.name}} (${{neckObj.pts ? "★" + neckObj.pts : "免费"}})`;
  const totalPts = furObj.pts + hatObj.pts + neckObj.pts;
  const totalKb  = hatObj.kb + neckObj.kb;
  document.getElementById("wdCostMeta").innerHTML =
    `<strong>当前搭配架构账单</strong>：调色板换毛色 <code>0 KB</code> + 头饰挂件 <code>${{hatObj.kb}} KB</code> + 颈饰挂件 <code>${{neckObj.kb}} KB</code> = <strong>约 ${{totalKb}} KB Flash</strong>（板载 32MB Flash 独立数据分区 + OTA 下发，零 TF 卡依赖）· 参考解锁点数 <strong>★ ${{totalPts}}</strong>。`;
  document.getElementById("wdTag").textContent = `当前穿戴：${{furObj.name}} / ${{hatObj.name}} / ${{neckObj.name}}`;
  document.querySelectorAll("#wdDailyPresets .wd-pbtn, #wdCollabPresets .wd-pbtn").forEach(b => b.classList.toggle("active", b.dataset.id === wdState.preset));
  document.querySelectorAll("#wdFurChips .wd-chip").forEach(b => b.classList.toggle("active", b.dataset.id === wdState.fur));
  document.querySelectorAll("#wdHatChips .wd-chip").forEach(b => b.classList.toggle("active", b.dataset.id === wdState.hat));
  document.querySelectorAll("#wdNeckChips .wd-chip").forEach(b => b.classList.toggle("active", b.dataset.id === wdState.neck));
  document.getElementById("wdBgSelect").value = wdState.bg;
  document.getElementById("wdClipSelect").value = wdState.clipId;
}}

let wdInited = false;
function initWardrobeControls() {{
  if (wdInited) return;
  wdInited = true;
  const renderPresetList = (elId, list) => {{
    const el = document.getElementById(elId);
    list.forEach(p => {{
      const b = document.createElement("button");
      b.className = "wd-pbtn"; b.dataset.id = p.id;
      b.innerHTML = `<span class="pt">${{p.name}}</span><span class="ps">${{p.sub}}</span>`;
      b.onclick = () => {{
        wdState.preset = p.id; wdState.fur = p.fur; wdState.hat = p.hat; wdState.neck = p.neck; wdState.bg = p.bg;
        syncWardrobeUI();
      }};
      el.appendChild(b);
    }});
  }};
  renderPresetList("wdDailyPresets", WD_DAILY_PRESETS);
  renderPresetList("wdCollabPresets", WD_COLLAB_PRESETS);

  const renderChips = (elId, list, key) => {{
    const el = document.getElementById(elId);
    list.forEach(it => {{
      const b = document.createElement("button");
      b.className = "wd-chip"; b.dataset.id = it.id; b.textContent = it.name;
      b.onclick = () => {{ wdState.preset = ""; wdState[key] = it.id; syncWardrobeUI(); }};
      el.appendChild(b);
    }});
  }};
  renderChips("wdFurChips", WD_FURS, "fur");
  renderChips("wdHatChips", WD_HATS, "hat");
  renderChips("wdNeckChips", WD_NECKS, "neck");

  document.getElementById("btnWdMask").onclick = e => {{ wdState.mask = !wdState.mask; e.target.classList.toggle("active", wdState.mask); }};
  document.getElementById("btnWdClock").onclick = e => {{ wdState.showClock = !wdState.showClock; e.target.classList.toggle("active", wdState.showClock); }};
  document.getElementById("wdBgSelect").onchange = e => {{ wdState.bg = e.target.value; }};
  document.getElementById("wdClipSelect").onchange = e => {{ wdState.clipId = e.target.value; wdState.frame = 0; wdState.lagY = 0; wdState.lagRot = 0; }};
  document.getElementById("wdDepthSelect").onchange = e => {{ wdState.depth = e.target.value; }};
}}

function openWardrobeStudio() {{
  activeId = "wd_studio";
  initWardrobeControls();
  showOnly(wardrobePanel);
  syncWardrobeUI();
  renderList();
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
    sfx_list = load_sfx_catalog()
    wardrobe_sprites = load_wardrobe_sprites()
    wardrobe_side_sprites = load_wardrobe_side_sprites()
    wardrobe_anchors = compute_wardrobe_anchors(pack_bytes)
    wardrobe_fg_wings = compute_fg_wings(pack_bytes)
    bj = timezone(timedelta(hours=8))
    updated_at = datetime.now(bj).strftime("%Y-%m-%d %H:%M")
    html = build_html(pack_bytes, ab_data, assets, skills, weather_art, health, sfx_list, wardrobe_sprites, wardrobe_side_sprites, wardrobe_anchors, wardrobe_fg_wings, updated_at)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(html, encoding="utf-8")
    print(f"Exported Animation Handbook ({updated_at}): {len(assets)} assets, {len(CLIPS)} clips ({len(ab_data)} pending A/B), "
          f"{len(STORIES)} stories, {len(SCENE_ANIMS)} live weather scenes, {len(sfx_list)} SFX -> {args.out} ({len(html)//1024} KB)")


if __name__ == "__main__":
    main()
