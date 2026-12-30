# 小鸡手表 · 交接单（2026-12-27）

## 当前最新进度（PU-124）
- **版本基线**：v1.2.0 候选版（透明向量小鸡主线），**已刷入真机并通过 13/13 冷启动 HIL 全绿（含低功耗 IMU 抬腕亮屏、17 场景视觉回归补齐、旧精灵退役与 `chick_scene.c` 轻拆）**，最新记录见 [PRODUCT_UPDATES.md](PRODUCT_UPDATES.md)（PU-097 ～ PU-124）与 [firmware/CHICK_VEC.md](firmware/CHICK_VEC.md)。
- **已完成（macOS 模拟器 + 统一 5 阶段全量主机回归全绿）**：
  1. **向量小鸡与动画审美升级（PU-097 ～ PU-113）**：0.69x 透明向量角色、草地纵深透视散步、主动觅食、按时段自主活动、昼夜光影与雨天避雨/踩水、抓蝴蝶/拍萤火虫微游戏、45° 双眼头与全量 9 段侧身动作迪士尼手感升级（`CHIK v3` 包 `3,352,422 B`），以及离线交互式「动画手册」（`docs/anim_catalog.html`）。
  2. **三场景食盆纯 C 核心与红队排雷（PU-114）**：落地 `chick_feed.h`（点食盆 3 次加满、满盆管 3 顿、空盆自立去草地觅食），修复夜间扑萤火虫、滑屏误触、`uint32_t` 回绕等 6 项核心 Bug；生成日间鸡舍及春夏秋冬底图（尚未接入 `chick_scene.c` 运行时）。
  3. **自动化视觉回归与 HIL 门禁（PU-115 → PU-119 合流）**：13 场景无头 LVGL 视觉回归（含 111px/103px 圆角安全区与对比度检测，黄金基线 `max_mae=0.0000`）、`hil_check.py` 7 项硬件在环自检，以及统一门禁入口 `sh firmware/tests/run_all.sh`。
  4. **真实天气 Open-Meteo（PU-116）**：实况与 3 日预报、20 预设城市 + 拼音搜索、设置页「天气」、草地晴/云/雨/雨后水洼联动（`firmware/WEATHER.md`）。
  5. **板载音频互动拟声（PU-117）**：纯 C 零堆分配程序化 11 类小鸡拟声（`chick_sfx.c`）、TX-only ES8311 + 功放 GPIO46 1.5s 自动休眠驱动（`watch_audio.c`）、设置页「音效」、夜间自动静音及 SDL2 模拟器发声。
  6. **黑屏深度轻睡眠（PU-118）**：电池态黑屏停掉 100ms PWR / 50ms BOOT 轮询改 GPIO 中断唤醒、计步动静自适应 80ms↔1000ms、黑屏 `WIFI_PS_MAX_MODEM`、`tick_cb` 1s→30s，静止唤醒由 ~43.5 次/秒压至 ~1.1 次/秒（`WATCH_OPT_DEEP_IDLE` 可控）。
  7. **渲染深度局部脏区、包体瘦身与真机刷写通过（PU-119 ～ PU-121）**：`chick_sky.h` / `chick_catch_view.h` / `chick_player.c` / `watch_home_clock.c` 全面消除全屏重绘并加裁剪剔除；`pack_resources.py --vec-only` 仅打包 7 张草地分层图（511,945 B，省 2MB+ Flash）；真机首启修复 `chick_pack.c` 11KB `tinfl` 栈溢出、`watch_audio.c` 音频栈溢出、`watch_weather.c` 12KB TLS 栈及内部 SRAM 告急。
  8. **日间鸡舍喂食、四季自动背景与步数/NVS 持久化（PU-123）**：4 张 `CBG1` 背景（合计 265 KiB，复用单块 411KB PSRAM 缓冲、0 额外内存）+ `chick_store.h`（NVS 存档 + 每 1,000 步奖励 +1 碗粮）+ `chick_feed_view.h`（局部脏区粮堆与掉粮粒子）全部接入 `chick_scene.c`，真机 6.01 MiB（39.9% 分区余量）、内部 SRAM 40 KB（最低 36 KB）、13/13 HIL 全绿。

## 验证状态与未完成边界
- **已验证**：主机全量回归全绿（17 场景视觉回归 `max_mae=0.0000`）+ 真机 ESP-IDF 5.4.2 压缩编译、仅应用刷写哈希校验与 13/13 USB HIL 冷启动门禁全绿（日志 `firmware/backup/v1.2.0_vec_pu124_final_20261227.log`，镜像 `firmware/backup/pet_watch_app_v1.2.0_20261227_vec-pu124.bin`，SHA256 `9543a2d0...`）。
- **待处理 / 尚未完成**：
  1. **真机人工功能与电池功耗验收**：冬雪背景与日间鸡舍喂食观感/交互、触摸与抓蝴蝶手感、ES8311 扬声器听感、Wi-Fi 真实 Open-Meteo 天气联网、以及拔掉 USB 后电池态深度轻睡眠物理唤醒与等时电流 A/B 实测。
  2. **待开发可选项**：IMU 抬腕亮屏 & 轻摇互动；32MB 双 OTA 分区与空中升级；设置页可选开关（息屏停 Wi-Fi / 亮屏超时）。

## 踩坑速查
- 重打包 `render_peck.c` / `pack_resources.py` / 视觉回归脚本务必使用 `/usr/bin/python3`（本机默认 PATH 的 Python 3.14 会静默退出）。
- 一键全量回归命令：`sh firmware/tests/run_all.sh`。
- 历史早期记录（10-14 前）见 [docs/DEVELOPMENT_HANDOFF.md](docs/DEVELOPMENT_HANDOFF.md)。

## 下一步建议
1. **真机实测收口**：拔掉 USB 完成 12–24 小时电池功耗与人工上手验收（日间鸡舍、冬雪时钟可读性、抓蝴蝶、拟声、Open-Meteo 天气）。
2. **补齐体验拼图**：将日间鸡舍与非夏季背景纳入 `visual_regression`，并复用现有 QMI8658 计步链路实现低功耗 IMU 抬腕亮屏。
