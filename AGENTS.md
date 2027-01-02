# 项目协作规则

## 新会话快速接手与向量主线入口

- **接续顺序**：新会话先读 [HANDOFF.md](HANDOFF.md) 与 [PRODUCT_UPDATES.md](PRODUCT_UPDATES.md) 顶部最新条目，再按需查阅 [firmware/CHICK_VEC.md](firmware/CHICK_VEC.md)。
- **当前主线（v1.2.0 候选版，已真机 13/13 HIL 通过）**：核心运行时在 `firmware/main/chick_vec/`（`chick_scene.c`、`chick_fsm.c/.h`、`chick_touch.c/.h`、`chick_sky.h`、`chick_weather.h`、`chick_catch.h/.view`、`chick_feed.h/.view`、`chick_store.h`、`chick_sfx.c/.h`），素材包在 `firmware/assets_vec/`，macOS 模拟器直接编译同一份固件代码。
- **常用本地验证命令**：
  - 一键全量 5 阶段回归（提交前唯一门禁）：`sh firmware/tests/run_all.sh`（覆盖 ASan/UBSan 核心 44 项、7 个子系统、13 场景视觉回归、HIL 单测与资源/设备审计）
  - 编译并启动模拟器：`sh lvgl-simulator/tools/run_status_preview.sh`（快捷键：`F` 日间鸡舍、`H` 饿了、`G` 四季、`B` 抓蝴蝶/萤火虫、`N` 昼夜、`T` 时段、`W` 天气、`P` 啄地、`1`–`5` 日常动作、`M`/`[`/`]`/`S` 音效、`D` 自动演示）
- **环境与合流踩坑**：
  - 运行 `pack_peck.py` / `pack_backgrounds.py` / `hil_check.py` / 视觉回归脚本必须显式使用 `/usr/bin/python3`（本机默认 PATH 的 Python 3.14 会静默退出）。
  - 在 `chick_scene.c` 中新增外部子系统调用（如音频/天气/存储）时，必须同步在 `firmware/tests/visual_regression/capture.c` 补齐无头空桩，避免 `run_all.sh` 链接断裂。

## 官方硬件资料与诊断入口

- 开始硬件驱动、电源管理或真机故障诊断前阅读 `docs/reference/waveshare-2.06-guide.md`，再核对对应官方来源、当前组件版本及项目补丁。
- 区分官方说明、工作区实现、开发提议与真机证据；未审阅的芯片手册/原理图、官方参考续航及未验证唤醒路线不得描述为已核验能力。
- 新增后台任务、网络、音频、传感器或动画前阅读 `firmware/POWER_MANAGEMENT.md`；通过统一电源需求接口保护实际工作，在完成/失败/取消路径释放，避免隐藏页面持续刷新或长期持锁。功耗回归使用等时对比；默认保留Wi-Fi，不擅自改成黑屏强制断网。

## ESP32-S3 栈与内部 SRAM 防炸红线

- **禁止调用 ROM `tinfl_decompress_mem_to_mem()`**：该函数会在调用栈上分配 ~11 KB `tinfl_decompressor`，必爆 `main_task`（3.5 KB）与 LVGL 任务栈；必须复用 PSRAM BSS 单例（`EXT_RAM_BSS_ATTR tinfl_decompressor`）直接调用 `tinfl_decompress()`。
- **严禁在 FreeRTOS 任务栈上放大型局部缓冲/结构体**：超过几百字节的 PCM 缓冲、状态快照（如 `watch_wifi_status_t` ~1.7 KB）或解码缓冲一律放 `EXT_RAM_BSS_ATTR` 或 `heap_caps_malloc(..., MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)`，禁止裸 `malloc` 挤占内部 DRAM。
- **严控新增 FreeRTOS 任务与内部 SRAM 水位**：优先复用现有 LVGL 定时器或 `watch_steps` 工作线程；不直接写 NVS/Flash 的 TLS/联网任务（如 `watch_weather`）可将大栈（≥12 KB）通过 `xTaskCreateWithCaps(..., MALLOC_CAP_SPIRAM)` 放进 PSRAM。多张 410×502 `CBG1` 背景必须共用单块 411 KB PSRAM 缓冲按需解压。
- **`sdkconfig.defaults` 内存基线**：保持 `CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=1024`、`CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC=y`、`CONFIG_MBEDTLS_DYNAMIC_BUFFER=y`、`CONFIG_ESP_WIFI_STATIC_RX_BUFFER_NUM=6`，并关闭未使用的 `CONFIG_LV_USE_DEMO_*`。真机刷写后 `HIL_PROBE` 须满足内部 SRAM 空闲 ≥30 KB、最低水位 ≥20 KB、空闲电源锁全为 0。

## 界面设计统一规范

- 开始新增或修改界面前阅读 `docs/design/watch-ui-ux-guidelines.md`，作为UI、UE、文案、键盘、按键导航、亮度息屏和验收的统一入口。
- 区分必须项、建议项、参考值与当前实现；用户最新明确指令优先。不得把未实测圆角、未来OTA流程或设计建议描述为已验收能力。
- 每次改变已确认的界面规则时同步更新规范、相关页面文档及产品记录；检查正常、等待、失败、长文字、圆角和实体按键状态。

## 动画制作与验收

- 新做或修改角色动作、战斗招式、特效、演出前，阅读 `docs/design/animation-production-standard.md`，先填动作简报，再按其步骤制作。
- 提交前运行 `sh firmware/tests/anim_gate/run.sh`（可加 `--only 招式名`）。本次新做或改过的动画必须全部通过，再按标准第 5 节人工看片；未碰过的旧招式不得新增问题。
- 不得为通过检查而放宽阈值；自动检查通过只能写“已实现（待验收）”。

## 对战玩法与平衡

- 新增或修改 Boss、招式、勋章、必杀技、数值、难度、奖励前，阅读 `.agents/skills/battle-game-design/SKILL.md`，先写玩法简报再动手。
- 没有试玩或模拟数据时，不得声称“已平衡”或“好玩”已验收。

## 圆角屏幕界面安全区

- 硬件为ESP32-S3-Touch-AMOLED-2.06方形手表套件，410×502圆角矩形屏幕，不是圆屏；矩形像素坐标不代表四角全部可见。
- 所有新界面遵守统一圆角安全区，返回按钮、文字、键盘、底部按钮的完整可见区域与可点击区域均须位于安全区内。不得仅检查中心点或使用小额统一边距。
- 官方04_Immersive_block Demo使用33.09×41.51mm、9.2mm圆角模型，按其较小像素密度换算半径约111px。这是官方示例模型，不是已实测面板半径；当前以该模型加8px内缩余量进行布局与预览检查，后续依据真机校准。
- 界面验证必须包含圆角遮罩、四角与触摸目标边界检查；键盘弹出与底部按钮同样适用。发布前以真机检查最终完整性，不能把方形截图无裁切当作圆角屏验收通过。
- 詳细依据见 `firmware/DISPLAY_SAFE_AREA.md`。

## 固件发布标准流程

- 后续正式真机固件默认启用无损素材压缩（`PET_PACK_RESOURCES=ON`、`PET_USE_PACKED_ASSETS=1`）；原始素材构建仅用于明确的对照调试，不作为默认交付。
- 烧录前核对实际构建的压缩开关、资源清单、固件大小与分区余量；不能仅因默认开关为ON就声称产物已压缩。烧录传输压缩不能替代固件内素材压缩。
- 完成编译与适合本次变更的交互/布局检查，核对所需板级补丁。先确认设备端口和硬件容量，再保护当前可恢复版本；已有匹配当前设备的备份可复用，首次或无匹配备份时先备份，避免每次无必要地重复全量读取。
- 默认只刷应用；修改启动程序或分区时才刷对应内容，并先检查存档与配置迁移风险。使用压缩传输并确认写入哈希校验通过。
- 烧录后检查启动日志，确认显示、内存和本次相关驱动初始化正常、无panic/反复重启。编译和烧录通过不等同于功能验收通过。
- 启动异常时继续修复并重新核验；无法及时恢复时使用备份恢复稳定版本。设备断开或需要物理操作时明确说明当前状态与待完成步骤。
- 最后更新 `PRODUCT_UPDATES.md` 和对应技术说明，分别记录构建、烧录、启动检查和人工功能验收状态。详细流程见 `firmware/RELEASE_WORKFLOW.md`。

## 自动维护产品更新说明

- 开始工作时阅读根目录 `PRODUCT_UPDATES.md`，了解已有功能和产品决策。
- 每次新增功能、改变用户可见行为，或确认产品决策后，在结束本次任务前自动更新 `PRODUCT_UPDATES.md`，无需用户再次提醒。
- 记录日期（Asia/Shanghai）、类型、具体变化、原因或依据、状态和相关文件。功能记录说明用户能做什么；决策记录说明选择及其理由，未知理由写“未记录”，不得编造。
- 区分“已实现（待验收）”“已验收”“设计稿（未实现）”“已确认（待实现）”“提议（待确认）”。未实现的设计不能写成已上线，编译通过不能写成真机验收通过。
- 同一任务中的关联变化合并为一条；新条目放在历史记录顶部，用递增且唯一的编号。每个独立新增功能和产品决策均须覆盖。
- 历史记录保留。后续改变决策时新增条目并注明替代哪个编号，不静默覆盖旧决策；验收状态可原位更新并注明核验日期与证据。
- 普通重构、工具配置、纯技术修复无需逐条记入；影响用户行为、体验或产品约束时必须记录。技术细节继续维护对应技术文档，在产品记录中链接即可。
- 结束任务前核对本次功能与决策均有记录。无法核验的情况明确写入状态或说明。

此规则适用于读取本项目 `AGENTS.md` 的开发助手；人工或其他不读取该文件的工具所做的修改需另行补录。
