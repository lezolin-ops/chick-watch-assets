# 真实天气（Open-Meteo）实现说明

2026-12-27（Asia/Shanghai）。兑现 [PRODUCT_UPDATES.md](../PRODUCT_UPDATES.md) 中的 **PU-096** 决策（记录于 **PU-116**）。

## 1. 模块划分（单一真源）

| 文件 | 职责 | 依赖 |
|---|---|---|
| `firmware/main/watch_weather_core.h/.c` | 零堆分配严格 JSON 解析器（Forecast + Geocoding）、20 个中国精选预设城市、WMO 中文天气文案与天空映射、URL 百分比编码、单调时钟刷新/退避/过期/雨后水洼策略 | 纯 C 标准库，零 ESP-IDF/LVGL 依赖 |
| `firmware/main/watch_weather.h/.c` | 后台 FreeRTOS worker、HTTPS+TLS 证书包请求（15s 超时、16 KiB 响应上限）、`WATCH_POWER_NETWORK` 电源租约、NVS 城市持久化（`pet_weather/city_v1`）、线程安全快照与 `chick_scene` 联动接口 | ESP-IDF (`esp_http_client`、`esp_crt_bundle`、`nvs`) |
| `firmware/main/watch_settings.c` | 设置首页「天气」入口、天气页（实况 + 3 日预报 + 状态/错误提示 + 手动刷新）、切换城市页（20 预设城市 + 保存失败提示）、搜索城市页（复用安全区 QWERTY 键盘调用 Geocoding API） | LVGL 9.6 |
| `firmware/main/chick_vec/chick_scene.c` | 真机 `scene_minute()` 优先读取 `watch_weather_scene_sky()` 驱动草地晴/多云/避雨/雨后踩水；无数据或超过 3 小时过期时平滑回退本地 `chick_forecast()` | `watch_weather.h` |

## 2. 针对前期静态审计缺陷的修复（对比 `docs/research/weather-station-assessment.md`）

1. **禁止缺字段静默归零**：`watch_weather_parse_forecast()` 要求 `current` 中 `temperature_2m`、`relative_humidity_2m`、`weather_code`、`is_day`、`time` 全部存在且类型与物理范围合法（温度 `-90..70℃`、湿度 `0..100%`、WMO `0..99`、ISO 时间有效），`daily` 四数组等长且 `min <= max`；缺失或 `null` 直接拒绝。
2. **原子提交与失败保旧**：先解析到栈上临时结构，全部校验通过后才替换缓存；网络/解析失败时保留旧缓存并更新状态为 `WATCH_WEATHER_FAILED`，界面明确显示「更新失败，显示旧数据」或「已过期」。
3. **精简载荷**：仅请求 `current=temperature_2m,relative_humidity_2m,weather_code,is_day` 与 3 天 `daily=weather_code,temperature_2m_max,temperature_2m_min`（实测响应体约 650 B），不拉取无用的 7 天/24 小时数据。
4. **手表功耗友好策略**：
   - 使用单调时钟（`esp_timer_get_time()`）计时，不受 SNTP 校时跳变影响。
   - 正常自动刷新周期 **30 分钟**，数据超过 **3 小时** 标记为 `stale`（已过期）。
   - 失败退避为 `120s → 300s → 900s → 1800s`，不持续高频重试；Wi-Fi 关闭或断网时不推进退避、不擅自开启 Wi-Fi。
   - 监听 `watch_clock.c` 的 `apply_blank_timers()` 息屏状态：**黑屏期间禁止后台自动刷新**；仅在亮屏联网或手动点击刷新/切换城市时发起请求。
   - 每次 HTTPS 请求前后严格通过 `watch_power_client_acquire/release("weather", WATCH_POWER_NETWORK)` 保护，成功/错误/超时/超长响应全部释放。
5. **免 IP 定位偏差 + 无缺字**：内置 20 个中国常用城市（中文名与坐标已全量编入 `watch_font_24.c` 子集），同时支持通过既有 QWERTY 键盘搜索任意城市拼音/英文（`language=en` 由 Montserrat 24 完整渲染，无豆腐块）。

## 3. 与小鸡草地场景的联动

- WMO `0/1` → `SKY_CLEAR`；`2/3/45/48` → `SKY_CLOUD`；降水/雪/雷暴（`51–67, 71–77, 80–86, 95–99`）→ `SKY_RAIN`（小鸡跑去蘑菇下蹲着看雨）。
- 真实降雨转晴/多云后，保留 **35 分钟** `SKY_AFTER` 雨后水洼窗口，让小鸡自动去水洼扑翅踩水。
- 离线、未更新或数据超过 3 小时过期时，`watch_weather_scene_sky()` 返回 `false`，场景无感回退本地 `chick_forecast()`，同时天气页如实展示「未更新 / 已过期 / Wi-Fi 已关闭」。

## 4. 验证记录与未完成边界

- **已通过主机验证**：
  - `sh firmware/tests/weather/run.sh`（ASan + UBSan + `-Wall -Wextra -Werror`）：覆盖实测 Open-Meteo 响应、11 类缺字段/空值/越界/截断/尾随垃圾用例与原子保旧、Geocoding 解析、URL 编码、WMO 映射与退避/过期/雨后水洼策略。
  - `sh firmware/tests/settings_ui/run.sh`：覆盖设置首页 5 项、天气实况/过期失败/离线/超长城市名、预设城市与 NVS 保存失败、搜索键盘与结果及多级返回，全部通过 111px+8px 圆角安全区断言并目视核验 7 张圆角渲染图。
  - `test_host.c`（全量 41 项）、`sh firmware/tests/steps/run.sh`、`chick_scene.c` 严格 `-Werror` 语法编译全部通过。
  - 本机实测 Open-Meteo Forecast 与 Geocoding HTTPS 接口连通并确认返回结构。
- **待真机验证**：尚未在 ESP-IDF 5.4.2 环境完成真机固件编译、压缩体积/分区余量核对、真机 TLS 内存峰值、Wi-Fi 实网刷新与等时功耗对比。
