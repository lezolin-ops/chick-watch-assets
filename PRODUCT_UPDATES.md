# 产品更新说明与决策记录

独立记录电子宠物手表的新增功能、用户可见变化和产品决策。后续由开发助手依据 [AGENTS.md](AGENTS.md) 在每次任务结束前自动维护。

日期使用北京时间。下方历史基线于 2026-10-11 根据现有文档补录，日期为补录日期，原始实施日期未逐项核实；文档记载的实现情况不等同于本次真机验收。新记录从 PU-007 起递增，并放在最上方。

## 更新记录


### PU-137 · 2027-01-02 · 功能与产品决策 · 3 阶「青岚战鹰」全套三层美术归档、对战原型接入与四维属性体系定型（分支 `feat/stage3-idle-test` / PR #10）

- **用户可见变化与三层美术归档**：
  - **3 阶「青岚战鹰」全套动作与专属特效**：完成 `stage3_idle_8f`（纯睁眼增强呼吸）、`stage3_blink_2f`（独立 3–5 秒随机眨眼）、`stage3_attack_6f`、`stage3_guard_4f`、`stage3_ultimate_6f`（「青岚裂空斩」腾空大展翼→落地）及 `stage3_vfx_gale_slash_4f`（青金风刃破晓光弧斩击）的 `1024×1024` 去底 RGBA 母版、`2×` 高清序列帧与 `1×` 手表真机序列条三层归档，并生成全部 5 组 `2×` 纯黑底网格检查图与动态预览 GIF；自动化硬门禁 `audit_stage3_hawk_2x.py` 全量 0 错误通过（`foot_y=303`、`white_halo=0`、`holes=0`、`nz_trans=0`）。
  - **2 阶 → 3 阶二次觉醒与 3 阶压制手感（`docs/battle_prototype.canvas.tsx`）**：2 阶满能量且精准弹反 ≥2 次升级底部按钮为「觉醒 / Awaken」，释放青岚震退波进 3 阶；3 阶必杀 QTE 窗口收紧至 `1.5s`，精准弹反附带自动「青岚二连追斩」与 `1.5×` 削架势，能量自然耗尽退回 2 阶保留 `1.5` 格余能，侧栏新增 `3阶` 直达开关并补齐双语文案。
  - **招式「同核升格」与 3 阶专属「青岚龙卷风」必杀**：清理全部“雷”相关描述，三枚技能勋章与三个必杀技按形态自动升级名称与视觉演出（核心机制不变）；3 阶装配 ②「疾风翅闪」升格为 **「青岚龙卷风 / Azure Cyclone」**（程序化青金旋转龙卷风 + 飞羽气流特效），①/③ 同步升格为「破晓天降斩 / 裂空羽盾阵」。
  - **四维属性体系、勋章加成、红血燃魂与表盘内交互优化**：
    - 确立 `HP / 攻击 / 防御 / 敏捷` **4 维单一真源（`FORM_STATS`）**，1/2/3 阶进化按比例抬升 HP 上限并补回差值（`80 → 95 → 115`），**精准判定窗口全形态恒定不变**；
    - 敏捷派生 **暴击率（`×1.50` 伤）**、**破防连击攻速与连段**及**非危招灵巧闪避（MISS，封顶 25%、红危招不触发）**；
    - 技能勋章附带轻度四维加成（重头槌 `攻+3`、二连啄 `HP+10/防+3`、利爪连挠 `敏+4`），必杀技保持纯战局特效；
    - 新增 **`HP ≤ 30%`「破晓燃魂」**（精准回能 `+0.5`、暴击 `+15%`，配心跳红光暗角与赤金燃魂气焰）；
    - 新增**点击左下角小鸡头像弹出表盘内四维属性浮卡**，并统一打磨交锋缩圈（Perfect 珍珠白闪 + 点按涟漪/划动拖尾）、必杀 QTE 聚焦层级、破防点按环与 `↓ +HP` 轻提示。
- **产品决策与依据**：用户拍板确认：① **核心元素总框架与十二生肖考据蓝图**：确立「物理 + 风 / 光 / 岩 / 木 / 毒 / 炎 / 水 / 雷」体系，元素用于定调视觉风格、招式特征与 Boss 四维画像（不做复杂克制表）；十二生肖主属性严格对齐**传统十二地支五行**、副属性对齐**典故与生物天性**，「光（破晓）」由主角酉鸡独占，主角 4 阶演进固定为「1 阶敏捷物理 → 2 阶风 → 3 阶风 + 光 → 4 阶风 + 破晓圣光完全体」；② **四维属性重点框架**：明确 `HP / ATK / DEF / AGI` 单一职责边界、精准弹反窗口全形态恒定、红危招不触发随机 MISS、四维来源分层及 Boss「2 强 1 弱」预算制；③ **三层招式总纲**：普攻定基础手感、勋章定日常流派（带轻四维）、必杀定战局翻盘（不改四维），统一走「横向 3 流派 × 纵向同核升格」，上述完整体系已写入 `docs/design/battle/BATTLE_WORLDVIEW_FRAMEWORK.md` 第 6~7 节；④ 3 阶采用“站地待机 + 必杀腾空”，把常驻悬停留给 4 阶。
- **状态**：**已实现（待验收）**。全部 5 组 3 阶美术素材已完成盲验确认；离线 Canvas 原型在本地试玩服务（`http://127.0.0.1:4173/`）完成渲染与头像浮卡浏览器实测（0 控制台报错），尚未合入 `main`、未接入真机固件。
- **相关文件**：`docs/battle_prototype.canvas.tsx`、`docs/design/battle/BATTLE_WORLDVIEW_FRAMEWORK.md`、`docs/battle_canvas_assets/stage3_*`、`docs/design/battle/assets_archive/{raw_masters,hd_2x_master}/`、`docs/design/battle/stage3_preview/`、`docs/design/battle/STAGE3_ART_HANDOFF.md`。

### PU-136 · 2027-01-02 · 工程收口 · 合并 PR #2/#3/#4 并入库三层战斗素材归档

- **具体变化**：
  - 将仍未合入 `main` 的 PR #3（衣橱清理贴片、`base_45/`、`HANDOFF_WEAR_45.md`、`clean_wardrobe_sprites.py`）、PR #2（帧剖析开关、按需 CBG PSRAM、低活动降频、BSP 2.0.0 补丁）和 PR #4（抓蝴蝶/拍萤火虫预判顶点、方向、金蝶/蜜蜂、假动作、顿帧与音效）收口到同一条 `main` 基线。
  - `chick_scene.c` 与 `firmware/CHICK_VEC.md` 同时保留 PR #2 的性能/降频/按需背景改动，以及 PR #4 的抓虫街机手感改动。
  - 完整三层战斗美术归档入库 `docs/design/battle/assets_archive/`：`raw_masters/` 为原始抠图母版（含 `originals/`），`hd_2x_master/` 为 2× HD 母版，`hd_2x_master/watch_1x/` 为 1× 手表序列帧。既有 `docs/battle_canvas_assets/` 与 `docs/battle_prototype.canvas.tsx` 未改动。
  - `PRODUCT_UPDATES.md` 保留 `main` 与三个分支的全部既有条目。PR #2/#3/#4 当初各自记为 PU-128，合流后原文仍保留，编号未改写。
- **原因或依据**：用户要求收尾合流，把剩余非草稿 PR 与完整三层战斗素材一次带入 `main`。
- **状态**：**已实现（待验收）**。2027-01-02 在 Linux 主机跑通 `sh firmware/tests/run_all.sh`：核心 ASan/UBSan 全绿、性能单测与 BSP 补丁全绿、7 个子系统全绿、视觉回归 `15 PASS, 2 WARN, 0 FAIL`（16/17 的 WARN 与同一 Linux 环境下的 `main` 一致）、HIL 单测 7/7；本环境无 ESP-IDF 构建产物、无 USB 手表，固件编译与真机 HIL 为 SKIP。未刷真机。
- **相关文件**：`docs/design/battle/assets_archive/`、`docs/design/wardrobe/`、`firmware/main/chick_vec/`、`firmware/CHICK_VEC.md`、`PRODUCT_UPDATES.md`。

### PU-135 · 2027-01-02 · 功能 · 同步手表对战 Canvas 原型（2 阶进化、三向必杀 QTE 与对角 HUD）

- **用户可见变化**（`docs/battle_prototype.canvas.tsx`，既有 `docs/battle_prototype.html` 保持不动）：
  - 入库 2027-01-02 已核验的 Canvas 对战原型（修订标记 `organic-evolve-aura-vfx`），并附上 1 阶/2 阶小鸡与岩石甲虫的 640px HD 序列帧、森林背景及 2 阶回退精灵表（`docs/battle_canvas_assets/`）。
  - 第 1 关岩石甲虫改为 3 段连招（突进 → 低角上挑击飞 → 落地跃砸）和红色不可挡冲撞 `beetle_fissure`。
  - 战斗规则：加权 Boss AI（招牌开场、同一招最多连出 2 次）、2 阶手动必杀、破防 2.2 秒内可连点追击或下滑调息回血 `+16 HP`、三枚技能勋章（`重头槌` / `二连啄` / `利爪连挠`）。
  - 必杀改为 1.8 秒内完成随机三向指令；进化释放青金震退波并进入 2 阶，能量耗尽或必杀收尾后回到 1 阶。
  - 界面改为对角 HUD、`中文 / EN` 切换（写入 `localStorage`）、开场说明收进 `?` 帮助，进化光效改为羽化光晕与螺旋光带。
- **原因或依据**：Joe 要求把已试玩确认的最新对战原型同步进仓库，便于后续对照手感与移植。
- **状态**：**已实现（待验收）**。本次只同步 Canvas 原型与素材，未改固件、未刷真机；手表上手感仍待实测。
- **相关文件**：`docs/battle_prototype.canvas.tsx`、`docs/battle_canvas_assets/`、`docs/battle_prototype.html`。

### PU-134 · 2027-01-01 · 决策 · 统一对战玩法、耐玩与平衡标准

- **决策**：改 Boss、招式、装配、数值或奖励前先写玩法简报；新 Boss 必须带来新的判断；不靠加血提高难度；重玩依次靠打得更好、换种打法、内容变化和新 Boss。
- **原因或依据**：用户希望更快、更稳定地产出好玩、耐玩的高质量游戏，并选择先做玩法与平衡 skill，暂不写自动对战模拟。
- **状态**：**已实现（待验收）**。胜率目标是初始值，未经试玩或模拟校准；本次未修改游戏玩法和数值。
- **相关文件**：`.agents/skills/battle-game-design/SKILL.md`、`AGENTS.md`。

### PU-133 · 2027-01-01 · 决策 · 统一动画制作步骤与验收标准

- **决策**：角色动作、战斗招式、特效和演出统一按“简报 → 关键姿势 → 节奏 → 次级动作 → 特效/声音/震动 → 接入 → 验收”制作；验收依次为自动检查、人工看片、真机。
- **新增能力**：`sh firmware/tests/anim_gate/run.sh` 逐帧检查 22 段固件动作和三关 Boss 的全部招式，并生成可慢放、逐帧查看的报告。
- **规则修正**：循环动作不再要求首尾帧逐像素一致，改为衔接处的变化不大于段内最大相邻帧变化。
- **原因或依据**：用户要求固定动画制作方法和验收准则，保证每次稳定、高质量产出。阈值取自现有素材和画面实测，尚未经真机校准。
- **状态**：**已实现（待验收）**。首次运行：固件动作 22/22 通过；战斗 37 项中 6 项通过、31 项未通过，主要是 Boss 收招瞬移、待机脚底漂移、文字重叠和越界。本次只建立标准，未修改游戏画面；未做真机验收。
- **相关文件**：`docs/design/animation-production-standard.md`、`firmware/tests/anim_gate/`、`firmware/tests/run_all.sh`、`AGENTS.md`、`.agents/skills/pet-watch-motion/SKILL.md`。

### PU-132 · 2027-01-01 · 功能 · 对战原型接入螳螂/小鸟正式精灵与净化视觉

- **用户可见变化**：
  - 第 2、3 关 Boss 改为正式 4 姿势透明精灵 `battle_mantis_sheet.png`、`battle_bird_sheet.png`，右上角头像固定用第 0 帧。
  - 蓄力和红色「危」时，Boss 眼睛会出现琥珀微光；击败后散出金色净化光屑。
  - 风刃、羽箭和滚石改为柔和手绘光效；第 3 关夜景去掉月亮圆盘。
  - 世界观与 4 阶战斗进化定稿图收入 `docs/design/battle/`。日常表盘仍是原版萌鸡，本次只更新对战原型画面。
- **原因或依据**：Joe 要求把定稿 Boss 美术、进化概念图、世界观文档和最新可玩原型视觉同步进 PR #5。
- **状态**：**已实现（待验收）**。本地无头浏览器确认三张 Boss 精灵 `naturalWidth = 640`，页面无控制台错误；未做真机验收。
- **相关文件**：`docs/battle_prototype.html`、`docs/battle_mantis_sheet.png`、`docs/battle_bird_sheet.png`、`docs/design/battle/BATTLE_WORLDVIEW_FRAMEWORK.md`、`docs/design/battle/chick_battle_evolution_4stages_final_v4.png`。

### PU-131 · 2027-01-01 · 功能 · 对战原型三关 Boss 第一阶段即使用招牌技能

- **用户可见变化**（`docs/battle_prototype.html`）：
  - 三关开场第一招都是招牌技能，不再只是平砍。红色「危」从第一阶段就会轮换，半血后出现更勤。
  - 岩石甲虫：`缩壳滚石突进`，滚石带尘土和运动环，精准弹反会把石头弹回；危招为 `地裂冲撞`，地面出现裂痕。
  - 青刃螳螂：`翠绿风刃波`（蓄力约 380ms，飞行约 460ms），精准反弹造成 16 伤害并破防，提示 `反弹!`；另有 `残影瞬步双连斩`（快斩约 350ms + 慢斩约 620ms）。
  - 俯冲小鸟：`高空三连羽箭`（悬停约 105px，节奏约 360ms / 520ms），第三箭精准会反弹回去；另有 `旋风变速俯冲`（快约 340ms / 假动作约 640ms）。
- **原因或依据**：Joe 试玩后反馈新 Boss 看起来都是平砍，且危招锁在半血之后。
- **状态**：**已实现（待验收）**。本地 Playwright 已核对三关开场招牌技、反弹提示和零控制台错误；未做真机验收。
- **相关文件**：`docs/battle_prototype.html`。

### PU-130 · 2027-01-01 · 功能 · 对战原型第二、三关换成青刃螳螂与俯冲小鸟

- **用户可见变化**（`docs/battle_prototype.html`）：
  - 第 2 关改为 `青刃螳螂`（300 HP / 3 架势）：双镰会抬起、后拉、闪光再斩出。招式为快慢双镰连斩（先约 350ms 快斩，再约 640ms 慢斩）、疾步突刺（约 360ms），半血后红色「危」十字双镰横扫（约 540ms）。克制仍是 `利爪连挠`，必杀轻协同 `三连急啄`。
  - 第 3 关改为 `俯冲小鸟`（330 HP / 3 架势）：会升空，影子随高度缩小；破防时落地发晕。招式为升空悬停后的快俯冲（约 340ms）或假动作俯冲（约 650ms）、低空二连掠击（约 380ms + 380ms），半血后红色「危」疾风俯冲突袭（约 560ms）。克制仍是 `滞空二连啄`，必杀轻协同 `疾风翅闪`。
  - 第 1 关岩石甲虫、小鸡、背景、音效、震动、减负 HUD、装配页和 360/300/330 血量保持不变。
- **原因或依据**：Joe 选定下一里程碑，要求第二、三关有独立外形和招牌招式。
- **状态**：**已实现（待验收）**。本地 Playwright 已覆盖三关且无控制台错误；未做真机验收。
- **相关文件**：`docs/battle_prototype.html`。

### PU-129 · 2027-01-01 · 功能 · 对战原型加入手机震动反馈与开关

- **用户可见变化**（`docs/battle_prototype.html`）：
  - 音效开关旁新增 `震动开` / `震动关`（默认开）。支持 `navigator.vibrate` 的手机（如 Android Chrome）会按战斗事件给出不同震动。
  - 精准弹反、克制反击、普通格挡、破防、硬直连打与终结、滞空二连啄、必杀三拍、受伤、危招受伤、羽盾吸收、装配点选都有对应脉冲。
- **原因或依据**：Joe 要在 OnePlus 11 Chrome 上试战斗手感。
- **状态**：**已实现（待验收）**。本地 Playwright 已核对脉冲图案与关闭开关；未在 OnePlus 11 上实测。
- **相关文件**：`docs/battle_prototype.html`。

### PU-128 · 2027-01-01 · 体验打磨 · 对战原型战斗画面减负与小鸡部位命中特效

- **用户可见变化**（`docs/battle_prototype.html`）：
  - 战斗中去掉中央解说条（如「岩石甲虫发动连招！」），只保留短促动作字（`破防!` / `克制!` / `易伤!` / `羽盾!` / `精准!` / `格挡` / `漏接`）。
  - 连精准 3 点改到小鸡血条正下方，与 Boss 架势条对称，只显示发光/空心圆点。
  - 必杀技阶段去掉底部大黑框，只留贴底金色节奏条和技能名（`三连急啄` / `疾风翅闪` / `蓄力头槌`）。
  - 命中特效改为按部位：嘴啄四角星芒、爪挠三道斜痕、头槌金色冲击环、翅膀青金风弧。
- **原因或依据**：Joe 试玩后要求画面减负，并让打击特效贴合小鸡身体部位。
- **状态**：**已实现（待验收）**。本地 Playwright 无控制台错误；未做真机验收。
- **相关文件**：`docs/battle_prototype.html`。

### PU-128 · 2026-12-31 · 设计素材 · 衣橱穿戴贴片清理、45° 基准帧入库与 `wear_45` 绘制交接

- **具体变化**：
  - 用已验收的清理稿覆盖 16 张衣橱 PNG：`docs/design/wardrobe/wear/` 5 张正面穿戴、`wear_side/` 8 张侧身穿戴（含修好的 `wear_side/sunglasses.png` 与 `wear_side/plaid_scarf.png`）、`sprites/` 3 张（含补全对称双镜片的 `sprites/sunglasses.png`）。覆盖后宽高与原文件完全一致，其余衣橱文件未改。
  - 新增 45° 基准帧目录 `docs/design/wardrobe/base_45/`：`profile_rest` 第 300 帧的 1× / 2× / 品红底，以及 `turn` 第 269 帧，供后续绘制第三视角穿戴贴片对齐。
  - 新增可复用抠图清理脚本 `firmware/tools/clean_wardrobe_sprites.py`。
  - 新增中文交接文档 `docs/design/wardrobe/HANDOFF_WEAR_45.md`，说明为何需要 `wear_45/`、必读路径、8 张 496×558 交付规格与抠图验收规则。
- **原因或依据**：正面与侧面贴片无法对齐 `profile_rest` / `look` / `turn` / `preen` 等 45° 四分之三侧面动作；当前固件因此在穿戴头饰或颈饰时跳过这些动作。先把清理后的正/侧素材、45° 底图和绘制说明放进仓库，再制作缺失的 8 张 `wear_45/*.png`。
- **状态**：**设计素材已入库（待 `wear_45` 绘制与 2× 对齐验收）**。本次未重打包 `chick_wardrobe.bin`，未改固件运行时，真机换装观感仍以既有打包资源为准。
- **相关文件**：`docs/design/wardrobe/wear/`、`docs/design/wardrobe/wear_side/`、`docs/design/wardrobe/sprites/`、`docs/design/wardrobe/base_45/`、`docs/design/wardrobe/HANDOFF_WEAR_45.md`、`firmware/tools/clean_wardrobe_sprites.py`。

### PU-128 · 2026-12-31 · 性能与工程 · 活跃屏帧剖析开关、背景按需 PSRAM、低活动降频与 BSP 2.0.0 补丁对齐

- **变化**：
  - 新增默认关闭的 USB 命令 `FRAME_PROF_ON` / `FRAME_PROF_OFF`，开启后每秒输出实际场景帧率、解码耗时、渲染同步耗时与 SRAM/PSRAM 空闲。
  - 季节/鸡舍 `CBG1` 背景继续共用单块 411,640 B 缓冲，但启动不再预解码夜间图；夏季分层草地释放该缓冲，切换时按需解压，失败回退夏季草地。
  - 真机在趴窝睡觉/打盹循环将场景定时器降到 80 ms，静态待机停留降到 100 ms；触摸与动作播放仍保持 33 ms。主机视觉回归保持 33 ms。
  - `fixed_portrait_memory.patch` 对齐 Waveshare BSP 2.0.0 原文，并提供 `firmware/tools/apply_bsp_patches.sh` 一次施打三项显示补丁。
  - 删除已无法对接向量 `pet.c` 的旧精灵暂停测试；模拟器 `animation-preview` 仍保留旧 `lvgl-simulator/src/pet.c` 实验室路径。
- **原因**：类别 2/3 优化：降低非活跃背景常驻与低活动唤醒，同时让干净依赖解析后无需手改 `managed_components/`。
- **状态**：**已实现（待真机验收）**。主机回归见本任务 PR；电池态电流与真机 FPS 待实测。
- **相关文件**：`firmware/main/chick_vec/chick_frame_prof.*`、`chick_tick_policy.h`、`chick_bg.*`、`chick_scene.c`、`watch_clock.c`、`firmware/patches/fixed_portrait_memory.patch`、`firmware/tools/apply_bsp_patches.sh`、`firmware/tests/chick_vec/test_perf.c`、`firmware/tests/bsp_patches/`。

### PU-128 · 2026-12-31 · 体验打磨 · 抓蝴蝶/拍萤火虫改为预判顶点判定、方向技巧与风险目标

- **用户可见变化（`chick_catch.h` + `chick_catch_view.h` + `chick_fsm` + `chick_sfx`）**：
  - 去掉甜区减速，基础角速度改为 `1.65 + combo×0.30`（夜间萤火虫再 ×0.92）。扑翅收紧为 `420ms`，前 `14%`（约 `59ms`）微蹲蓄力，**判定顶点 `175ms`**；`0–175ms` 虫子继续沿真实轨道飞行，顶点才结算命中，需要提前量。
  - 点击横坐标决定扑向：距小鸡中心 `≥18px` 时朝点击侧扑出；点在中心附近则默认朝向虫子。点错方向仍会朝该侧扑出，并在顶点自然落空。
  - 命中改为相对嘴尖前探点 `lunge_x = pet_x + dir×14×scale` 的椭圆窗，并随连击缩小；`d≤0.48` 为 Perfect，`0.48<d≤1.0` 为 Good。
  - 连击 `≥1` 后出现高速金蝴蝶（15%，速度 ×1.38，命中 +2 分、金色粒子加倍）与蜜蜂/夜蜂（20%，停留 `3800ms` 后自行飞走并保留连击；`combo==0` 不出现、不连续两只）。飞 bee 期间扑咬触发 `CHICK_CATCH_EV_STUNG`：连击清零、`misses++`，复用惊讶表情。
  - 连击 `≥2` 后每 `1.6–2.4s` 触发 `320ms` 假动作：60% 突然加速 ×1.75，40% 停顿 `120ms` 后反向。
  - 命中顶点进入 `70ms` 顿帧，结束后 Perfect 爆 12 粒金白星、Good 爆 8 粒；连击音高按 `1.00/1.06/1.12/1.19/1.26` 递升，Perfect 叠加双高音叮，被蛰播放低鸣撞击。
- **验证**：主机 ASan/UBSan `-Werror` 新增预判/方向/分级/蜂/金蝶/假动作/顿帧与音效断言并通过；视觉回归抓虫场景 10/11 因飞行速度变化更新基线。真机手感待上手验收。
- **验收状态**：**已实现（待验收）**。
- **相关文件**：`firmware/main/chick_vec/chick_catch.h`、`chick_catch_view.h`、`chick_fsm.h/.c`、`chick_scene.c`、`chick_sfx.h/.c`、`firmware/tests/chick_vec/test_host.c`、`firmware/tests/visual_regression/baseline/frames/10_catch_butterfly.png`、`11_night_catch_firefly.png`。

### PU-127 · 2026-12-27 · 功能 · 固件与模拟器接入设置页「小鸡衣橱」与 4 套日常装正面/侧身实时换装

- **用户可见新能力**：
  - **设置页新增「小鸡衣橱」（`watch_settings.c` + `watch_font_24.c`）**：在设置首页列表新增「小鸡衣橱」入口（独立 400 段动作码 `400/410–412/420–424/430`，避免与 Wi-Fi 扫描及天气搜索结果码冲突），点击进入暖米白（`#FFF8EC`）极简衣橱页（暂不含点数与解锁机制，即点即穿）：上部暖阳草地圆角预览卡、中部 `毛色 / 头饰 / 颈饰` 三枚胶囊 Tab、下方单行横向滑动圆角卡片（内置 64×64 手绘单品图标 + 橙色选中框与对勾）、底部「穿戴中」返回宠物页，全部控件严格落在 111px/103px 圆角安全区内；同步补齐 269 字中文设置字体子集。
  - **4 套日常装正面/侧身实时换装、防穿帮动作约束与 NVS 持久化（`chick_wardrobe.h/.c` + `chick_pack.c` + `chick_fsm.h/.c` + `chick_store.h` + `chick_scene.c`）**：
    - 新增 `firmware/tools/pack_wardrobe.py` 将 8 件正面 1:1 穿戴贴片、8 件侧身 1:1 穿戴贴片（朝左自动镜像）、8 张 64×64 展示图标以及 13 段动画全部 1,580 帧逐帧锚点打包为单个 `WDRB v2` 二进制资源 `firmware/assets_vec/chick_wardrobe.bin`（仅 **97.2 KiB Flash**，运行时按需解压至 PSRAM、**0 内部 SRAM 增量**）；其中 `PECK_RIGHT`/`PECK_LEFT`（含低头啄地、闭眼打盹、慢转身等 10 个子段）直接依据 `render_peck.c` 精确数学公式导出逐帧锚点与正/侧/镜像/隐藏标志位，消除闭眼或转头时的光学漂移；
    - 毛色（原色鹅黄 / 樱花粉 / 奶白棉花）采用 `CHIK v3` 128 色调色板 O(128) 实时重映射（0 KB 额外 Flash）；
    - **穿戴防穿帮约束（`chick_fsm.c` + `chick_scene_coop.c` + `chick_scene.c`）**：佩戴头饰或颈饰（`dressed_acc`）时，自动跳过易穿模的 45° 侧身/低头/扭身动作——**挠羽毛**（`CHICK_PREEN`）、**东张西望/空盆张望**（`CHICK_LOOK`）、**45° 侧停**（`CHICK_SEG_PROFILE_REST`）、**慢转身**（`CHICK_SEG_TURN`）、**打盹**（`CHICK_NOD` / `CHICK_STATE_DOZE`）与**草地刨地/啄地**（`CHICK_SCRATCH` / `CHICK_PECK` / `forage`），散步停下后回正面待机或做直立扑棱翅膀（`CHICK_FLUTTER`）；佩戴颈饰（`dressed_neck`）时，将易被抬翅遮挡穿帮的害羞动作（`CHICK_CLIP_SHY`）平滑替换为开心/得意；趴窝睡觉（`sit_sleep`）自动收起挂件；仅换毛色或不穿配件时保留全部原动作；退出设置页（`watch_settings_exit`）即时清理 `s_content` 控件树释放内部 SRAM；
    - `chick_store_t` 向后兼容升级至 v2（自动迁移旧版 NVS 存档），换装结果即时持久化至 NVS；macOS 模拟器新增快捷键 `O` 一键循环试穿 4 套日常装。
- **验证与真机刷写证据**：
  - **主机全量回归**：macOS 模拟器构建通过；`sh firmware/tests/run_all.sh` 全量 5 阶段通过（核心 ASan/UBSan 全绿、7 个子系统含 `settings_ui` 衣橱点击交互与 3 页签 111px 圆角安全区校验全绿、17 场景视觉回归 `17 PASS, max_mae=0.0000`、7 项 HIL 单测全绿）。
  - **真机编译与烧录（v4，设备 MAC `b8:1f:3f:d8:96:74`，`/dev/cu.usbmodem1101`）**：ESP-IDF 5.4.2，`PET_PACK_RESOURCES=ON` / `PET_USE_PACKED_ASSETS=1`、`CHICK_USE_VEC_PET=ON`、`WATCH_ENABLE_POWER_MANAGEMENT=ON`、`WATCH_OPT_DEEP_IDLE=ON`；三项 BSP 补丁核验在位；`pet_watch.bin` **6,418,128 B（6.12 MiB）**，10 MiB 分区余量 **4,067,632 B（38.8%）**，SHA256 `a2a81a977b5a412e5aa77a3d8e8cc13d1f86c7912a3b26c3852c97f40000c701`（归档于 `firmware/backup/pet_watch_app_v1.2.0_20261227_vec-pu127-wardrobe-v4.bin`）；仅刷写应用分区 `0x10000`（压缩传输 5,414,685 B，49.6s，写入哈希校验通过，未动 bootloader/分区表/NVS）。
  - **冷启动 HIL 门禁**：**13 PASS, 0 WARN, 0 SKIP, 0 FAIL**——0 崩溃/重启、I2C 外设（ES7210/ES8311/QMI8658）在位、IMU 实时在线、内部 SRAM 空闲 **39 KB（最低 35 KB）**、PSRAM 余 **5,314 KB（最低 5,281 KB）**、空闲电源锁全 0（日志 `firmware/backup/v1.2.0_vec_pu127_wardrobe_v4_20261227.log`）。
- **验收状态**：**已编译、已刷入 v4、13/13 冷启动 HIL 门禁通过；真机穿戴状态下待机、互动、散步、扑棱与回窝睡觉的贴合度待人工上手实测**。
- **相关文件**：`firmware/tools/pack_wardrobe.py`、`firmware/assets_vec/chick_wardrobe.bin`、`firmware/main/chick_vec/chick_wardrobe.h/.c`、`chick_pack.h/.c`、`chick_fsm.h/.c`、`chick_store.h`、`chick_scene.h/.c`、`chick_scene_priv.h`、`chick_scene_coop.c`、`firmware/main/watch_settings.c`、`firmware/main/watch_font_24.c`、`firmware/main/CMakeLists.txt`、`lvgl-simulator/CMakeLists.txt`、`lvgl-simulator/tools/status_preview.c`、`firmware/tests/settings_ui/test.c`、`firmware/tests/visual_regression/run.sh`。

### PU-126 · 2026-12-27 · 体验打磨 · 日间鸡舍三餐自动切入与 360ms 暖光遮罩过渡

- **变化**：
  - **三餐饭点自动切入日间鸡舍（`chick_feed.h` + `chick_scene.c`）**：新增 `chick_feed_meal_slot()` 与 `chick_feed_should_auto_enter()`，覆盖早 `07:00–08:00`、午 `12:00–13:00`、晚 `18:00–19:00` 三餐窗口；白天非雨、非抓蝴蝶且小鸡空闲时，每餐仅自动切入日间鸡舍一次并标记饥饿（盆里有粮自动干饭，空盆张望后自立离家回草地觅食），同餐离开后绝不重复拉回；真机仅在 `watch_clock_time_valid()` 时触发（避免未校时默认 `12:00` 误触发），主机/模拟器静态启动守住既有视觉回归基线。
  - **草地 ↔ 日间鸡舍 360ms 暖光淡切（`chick_scene_coop.c` + `chick_scene.c`）**：复用既有 `s.sky.veil`（零新增 LVGL 对象与定时器），点击远景草窝、点击右侧小路、空盆走出门及三餐自动切入均经 `360ms` 暖浅色（`0xf6f4e8`）缓入缓出遮罩在全遮盖帧完成换景，且带过渡中防高频重入保护与熄屏/入夜 `snap` 兜底；夜间 520ms 深蓝切换始终优先。
- **验证与真机刷写证据**：
  - **主机全量回归**：`test_host.c` 新增三餐窗口与防重入断言，在 `-O2 -g -Wall -Wextra -Werror -fsanitize=address,undefined` 下全绿通过；`chick_scene.c`、`chick_scene_coop.c`、`chick_bg.c` 均通过 `-Werror` 编译检查。
  - **真机编译与烧录（设备 MAC `b8:1f:3f:d8:96:74`，`/dev/cu.usbmodem1101`）**：ESP-IDF 5.4.2，`PET_PACK_RESOURCES=ON` / `CHICK_USE_VEC_PET=ON` / `WATCH_OPT_DEEP_IDLE=ON`；`pet_watch.bin` **6,301,280 B（6.01 MiB）**，10 MiB 分区剩余 **4,184,480 B（39.9%）**，SHA256 `1a514d95dae6080fa0eb3908ed7064fef19afddc7fc5b673662cf5eab81a9011`（归档于 `firmware/backup/pet_watch_app_v1.2.0_20261227_vec-pu126.bin`）。仅刷写应用分区 `0x10000`（压缩传输 `5,316,049 B`，48.4s，Hash 校验通过）。
  - **冷启动 HIL 门禁**：**13 PASS, 0 WARN, 0 SKIP, 0 FAIL**——0 崩溃/重启、内部 SRAM 空闲 **40 KB（最低 36 KB）**、PSRAM 余 **5,412 KB（最低 5,380 KB）**、空闲电源锁归零（`cpu=0, awake=0, net=0`）、I2C（ES7210/ES8311/QMI8658）与休眠/计步均正常（日志 `firmware/backup/v1.2.0_vec_pu126_final_20261227.log`）。
- **验收状态**：**已编译、已刷入、13/13 冷启动 HIL 启动通过；实机点击草窝/小路 360ms 暖光过渡观感与三餐窗口自动切入待人工上手验收**。
- **相关文件**：`firmware/main/chick_vec/chick_feed.h`、`chick_scene_priv.h`、`chick_scene_coop.c`、`chick_scene.c`、`firmware/tests/chick_vec/test_host.c`。

### PU-125 · 2026-12-27 · 产品决策 · 规划“满意度点数换装”核心玩法与 Flash + OTA 扩展路线

- **决策内容**：
  - **核心玩法方向**：后续版本新增「满意度 → 点数 → 个性化换装」长期陪伴闭环，通过日常互动（喂食、安抚、抓蝴蝶、步数达标等）积累满意度并产出点数，用于解锁与穿戴个性化装扮。
  - **资源与渲染技术路线**：不按整套服装重烘序列帧，采用**调色板实时换毛色 + 展示图标与 1:1 本体穿戴贴片分离（`sprites/` 展示、`wear/` 按小鸡本体轮廓量身裁切）+ 双眼/橘嘴逐帧锚点 + 抬翅前景遮挡层（`shy` 40/80 帧椭圆回压，约 400 B Flash，0 额外贴图且兼容全部毛色）+ 场景静态摆件**的轻量化架构，控制 Flash 体积与内存水位，并支持自由混搭。
  - **扩展存储与分发路线**：**放弃 TF 卡作为装扮扩展载体**，统一走**板载 32 MB Flash 独立数据分区 + 空中升级/下发（OTA）**路线。
- **原因与依据**：
  - 避免引入常驻 SD/FATFS 驱动挤占紧俏的内部 SRAM（真机当前空闲 40 KB / 最低 36 KB，红线 30 KB / 20 KB）以及 TF 卡静态待机漏电。
  - 现有 32 MB 板载 Flash 余量充足（当前 App 仅 6.01 MiB），且未来面向无外置卡槽的防水成品穿戴主控（如思澈 SF32 等）时，Flash 数据分区 + OTA 可直接平滑延续，减少架构分叉。
- **状态**：**已确认（待实现）**。具体点数数值、首批装扮清单、32 MB 双 OTA + 数据分区表规划待进入下一阶段开发时细化；已在 [动画手册](docs/anim_catalog.html)「`5. 换装·联动（v1.3 试衣间）`」完成 **4 套主打日常装（夏日田园 / 樱花甜心 / 酷盖探险 / 冬日暖绒）的绘本级离线精绘透明 PNG 挂件（8 件）、平滑 HSV 调色板换毛色、小鸡轮廓裁剪接触阴影、全 8 段正面动作（736 帧）双眼/橘嘴离线光学动捕逐帧锚点（平移+歪头旋转+缩放+阻尼跟随）与草地纵深透视统一缩放**打样，并通过 `node --check` 语法校验与 4 套上身合成目视核验。
- **相关文件**：`PRODUCT_UPDATES.md`、`firmware/tools/export_anim_catalog.py`、`docs/anim_catalog.html`、`docs/design/wardrobe/wardrobe_outfits_4sets.jpg`、`docs/design/wardrobe/wardrobe_ui_mockup.jpg`、`docs/design/wardrobe/sprites/`（8 件展示图标）、`docs/design/wardrobe/wear/`（5 件正面 1:1 穿戴贴片）、`docs/design/wardrobe/wear_side/`（8 件侧身 1:1 穿戴贴片）。

### PU-124 · 2026-12-27 · 功能与质量工程 · 低功耗 IMU 抬腕亮屏、17 场景视觉回归补齐与仓库轻拆

- **用户可见新能力（抬腕亮屏）**：
  - **复用 QMI8658 计步采样实现零新增任务抬腕亮屏（`watch_wrist_wake.h` + `watch_steps.c` + `watch_clock.c`）**：在黑屏状态下，复用既有加速度计流（静止 1 Hz 巡检→检测到抬手动作自动切 12.5 Hz），通过纯 C 零堆分配两阶段防误触状态机判定「垂腕布防（`az > -6500`）→ `0.12–1.50 s` 内翻腕至看表姿态（`az <= -9800`、`0.70g–1.45g`）→ 稳定保持 ≥ 160 ms」后，经 `watch_power_signal_wake(WATCH_WAKE_WRIST)` 线程安全唤醒 LVGL 主线程，直接点亮进入宠物主屏（15 s 无操作自动回待机表盘、60 s 再黑屏）。
  - **防误触与功耗防线**：2.5 s 触发冷却 + 桌面平放微震/走路摆臂短时路过/高冲击跑跳过滤；零新增 FreeRTOS 任务、零新增定时器、零额外 I2C 轮询；提供独立编译开关 `WATCH_OPT_WRIST_WAKE`（默认 ON）。
- **质量与工程收口**：
  - **视觉回归扩至 17 场景**：在原有 13 场景基础上追加 `14_day_coop_feed`（日间鸡舍喂食，对比度 2.62）、`15_autumn_maple`（秋枫，2.48）、`16_winter_snow`（冬雪，2.33）与 `17_spring_sakura`（春樱，2.27），全部通过 111px/103px 圆角安全区、时钟可读性与逐像素确定性校验（`17 PASS, max_mae=0.0000`）。
  - **仓库减负与模块化轻拆**：清理根目录 828 MB 未跟踪归档与空临时目录，正式退役旧 192×192 精灵路线（`firmware/main/` 由 73 MB / 165 `.c` 缩至 9.7 MB / 31 `.c`，`pet.c` 由 1,318 行精简至 44 行），并将 `chick_scene.c`（1,086 行 → 718 行）轻拆出 `chick_bg.h/.c` 与 `chick_scene_coop.c`。
- **验证与真机刷写证据**：
  - **主机回归**：核心 44 项（ASan/UBSan `-Werror`）、7 个固件子系统（含抬腕 7 项正反例与黑屏 `WATCH_WAKE_WRIST` 联调）、17 场景视觉回归（`17 PASS, max_mae=0.0000, safe_viol=0`）、7 项 HIL 单测与 macOS 模拟器构建全部通过。
  - **真机编译与烧录（设备 MAC `b8:1f:3f:d8:96:74`，`/dev/cu.usbmodem101`）**：ESP-IDF 5.4.2，`PET_PACK_RESOURCES=ON` / `PET_USE_PACKED_ASSETS=1`、`CHICK_USE_VEC_PET=ON`、`WATCH_OPT_DEEP_IDLE=ON`、`WATCH_OPT_WRIST_WAKE=ON`；`pet_watch.bin` **6,300,448 B（6.01 MiB）**，10 MiB 分区剩余 **4,185,312 B（39.9%）**，SHA256 `9543a2d0bec28c14febbfd29a6a05ad8b118beffdef3478c15a6ecd5251369e6`（归档于 `firmware/backup/pet_watch_app_v1.2.0_20261227_vec-pu124.bin`）。三项 BSP 补丁核验在位；仅刷写应用分区 `0x10000`（压缩传输 5,315,370 B，48.5s，写入哈希校验通过）。
  - **冷启动 HIL 门禁**：**13 PASS, 0 WARN, 0 SKIP, 0 FAIL**——0 崩溃/重启、I2C 外设（ES7210/ES8311/QMI8658）在位、IMU 实时在线（`samples=47, errors=0, wrist_wakes=0`）、内部 SRAM 空闲 **40 KB（最低 36 KB）**、PSRAM 余 **5,412 KB（最低 5,379 KB）**、空闲电源锁全部归零（日志 `firmware/backup/v1.2.0_vec_pu124_final_20261227.log`）。
- **验收状态**：**已编译、已刷入、13/13 冷启动 HIL 门禁通过；真机抬腕角度阈值手感、防误触体验与电池态功耗待人工上手实测**。
- **相关文件**：`firmware/main/watch_wrist_wake.h`、`firmware/main/watch_steps.c`、`firmware/main/watch_clock.c`、`firmware/main/watch_power.h`、`firmware/main/CMakeLists.txt`、`firmware/main/pet.c`、`firmware/main/chick_vec/chick_bg.h/.c`、`chick_scene_priv.h`、`chick_scene_coop.c`、`chick_scene.c`、`firmware/tools/hil_check.py`、`firmware/tests/visual_regression/capture.c`、`firmware/tests/steps/test.c`、`firmware/tests/power/deep_idle.c`。

### PU-123 · 2026-12-27 · 功能与真机发布 · 接通日间鸡舍喂食、四季自动背景、步数反哺与 NVS 轻量持久化

- **用户可见新能力**：
  - **日间鸡舍喂食闭环（`chick_feed.h` + `chick_feed_view.h` + `chick_scene.c`）**：白天在草地点击右上角远景草窝（`x∈[324,398], y∈[202,268]`）进入日间鸡舍；点击黄色食盆每次加 `1/3` 粮（带金色掉粮粒子与 3 档粮堆可视化，满盆管 3 顿），饿了自动走去干饭，空盆张望后自立走出门回到草地自主刨地觅食；点击右侧草地小路可随时返回草地。模拟器支持 `F` 切换鸡舍、`H` 模拟饿了、`G` 切换四季。
  - **四季草地自动切换（0 额外 PSRAM）**：新增 `firmware/tools/pack_backgrounds.py`，将日间鸡舍与春樱/秋枫/冬雪 4 张 `410×502` 原画压为统一 `CBG1` 格式（合计 265.1 KiB），在 `chick_scene.c` 中复用现有单块 411 KB PSRAM 背景缓冲按需切换；真机按本地月份自动展示对应季节（3–5 月春樱、6–8 月夏草、9–11 月秋枫、12–2 月冬雪），非夏季自动隐藏夏草前景花草；主机默认夏季以保持既有 13 场景视觉回归基线完全一致。
  - **步数反哺与 NVS 轻量持久化（`chick_store.h`）**：NVS 原子持久化食盆余粮、抓蝴蝶历史最高连击与互动次数（`pet_chick/state_v1`）；每跨越 1,000 步新里程碑自动奖励 `+1` 份食盆余粮（上限 3 份）并提振小鸡精力，零新增 FreeRTOS 任务与定时器。
- **验证与真机刷写证据**：
  - **主机全量回归**：核心 44 项（ASan/UBSan `-Werror`，新增 `test_store_and_seasons`）、7 个固件子系统、13 场景无头视觉回归（`13 PASS, max_mae=0.0000, safe_viol=0`）与 macOS 模拟器构建全部通过。
  - **真机编译与烧录（设备 MAC `b8:1f:3f:d8:96:74`，`/dev/cu.usbmodem101`）**：ESP-IDF 5.4.2，`PET_PACK_RESOURCES=ON` / `PET_USE_PACKED_ASSETS=1`、`CHICK_USE_VEC_PET=ON`、`WATCH_OPT_DEEP_IDLE=ON`；`pet_watch.bin` **6,298,560 B（6.01 MiB）**，10 MiB 分区剩余 **4,187,200 B（39.9%）**，SHA256 `5f0472318ba622cdef4bed6fbec5ba79e539b6552e4ba85846b04c7f3ddb136d`（归档于 `firmware/backup/pet_watch_app_v1.2.0_20261227_vec-pu122.bin`）。仅刷写应用分区 `0x10000`（压缩传输 5,313,449 B，48.5s，哈希通过）。
  - **冷启动 HIL 门禁**：**13 PASS, 0 WARN, 0 SKIP, 0 FAIL**——0 崩溃/重启、内部 SRAM 空闲 **40 KB（最低 36 KB）**、PSRAM 余 **5,412 KB（最低 5,379 KB）**、空闲电源锁全部归零（日志 `firmware/backup/v1.2.0_vec_pu122_final_20261227.log`）。
- **验收状态**：**已编译、已刷入、13/13 冷启动 HIL 门禁通过；日间鸡舍喂食、冬雪背景观感与步数奖励待人工上手验收**。
- **相关文件**：`firmware/tools/pack_backgrounds.py`、`firmware/assets_vec/bg_coop_day.bin`、`bg_spring_sakura.bin`、`bg_autumn_maple.bin`、`bg_winter_snow.bin`、`firmware/main/chick_vec/chick_store.h`、`chick_feed_view.h`、`chick_scene.h/.c`、`firmware/main/CMakeLists.txt`、`lvgl-simulator/tools/status_preview.c`、`firmware/tests/chick_vec/test_host.c`。

### PU-122 · 2026-12-27 · 工具与文档 · 更新动画手册（接入四季草地设定与 11 类互动拟声试听）

- **具体变化**：
  - **1. 设定图 & 场景天气演播室**：收齐春（樱花）、秋（枫叶）、冬（雪景）410×502 四季草地与四季总览对照表（总计 21 项设定图）；背景下拉框与「2. 动画·自发 → 场景与天气演播室」新增四季草地切换，并补充 PU-116 Open-Meteo 真实天气联动说明。
  - **3. 互动（接入 PU-117 真机同源拟声）**：`export_anim_catalog.py` 导出时直接编译运行 `firmware/main/chick_vec/chick_sfx.c` 生成 14 段 22050 Hz PCM WAV（覆盖全部 11 类拟声 + 抓蝴蝶/萤火虫 1–4 连击递增）；新增「互动拟声试听台（11 类）」，手势互动条目新增「🔊 试听拟声」按钮，食盆喂食 / 抓蝴蝶 / 拍萤火虫 3 个实时演播室新增「🔊 互动音效」开关并实时发声。
- **验证状态**：已实现并通过导出脚本执行（21 项设定图、22 段动画、4 情节、4 实时天气演播、14 段拟声，`docs/anim_catalog.html` 7,054 KB）及 `node --check` 完整内联 JS 语法校验；页面视觉与音频播放待用户在浏览器打开复核。
- **相关文件**：[动画手册](docs/anim_catalog.html)、`firmware/tools/export_anim_catalog.py`。

### PU-121 · 2026-12-27 · 真机发布与排雷 · v1.2.0 向量主线首次真机编译刷写、3 项实机崩溃/内存根因修复与 13/13 HIL 全绿

- **真机首启实测暴露并根治的 3 项真机问题**：
  1. **`main_task` 11 KB 栈溢出崩溃（`chick_pack.c`）**：ESP32-S3 ROM 的 `tinfl_decompress_mem_to_mem()` 在调用栈上分配 ~11 KB `tinfl_decompressor`，直接撑爆 3.5 KB `main_task` 栈导致日志互斥锁断言失败循环重启。改为单实例 PSRAM BSS `static EXT_RAM_BSS_ATTR tinfl_decompressor s_tinfl` + 直接调用 `tinfl_decompress()`，零栈开销、零内部 DRAM 占用。
  2. **音频任务首次播音栈溢出（`watch_audio.c`）**：`audio_worker_task` 在 4 KB 栈上放置 `mono`/`stereo`/`zero`/`syn` 共 ~2.9 KB 缓冲，首次开启 ES8311/功放时触发栈溢出。全部迁入 PSRAM BSS（`EXT_RAM_BSS_ATTR`）并将任务栈提至 4,608 B。
  3. **内部 SRAM 水位告急与 TLS 风险（`sdkconfig.defaults`、`pet_resource_cache.h`、`hil_check.py`）**：首轮实机 `HIL_PROBE` 测得内部 SRAM 空闲仅 6–17 KB（最低 379 B）。将 `CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL` 收敛至 1,024 B、Wi-Fi 静态 RX 缓冲设为 6 / 动态 TX 缓冲、开启 `CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC` + `CONFIG_MBEDTLS_DYNAMIC_BUFFER`（HTTPS 天气握手改走 PSRAM），并将向量主线 `PET_RESOURCE_ENTRY_LIMIT` 从 192 缩至 16；同步更新 `hil_check.py` 兼容 PU-118 `STEP_STATUS` 新增的 `slow=/slow_polls=` 字段。
  4. **连网瞬间 `watch_weather` 栈溢出重启（`watch_weather.c`）**：真机连上 Wi-Fi 拿到 IP 瞬间自动触发 Open-Meteo HTTPS 拉取，原 8 KB 栈内叠加两份 `watch_wifi_status_t`（~3.4 KB）+ mbedTLS X.509 握手触发栈溢出重启（表现为连上后黑屏重启断开）。将 `s_wst` 移入 PSRAM BSS 并用 `xTaskCreateWithCaps` 将 `watch_weather` 12 KB TLS 栈迁入 PSRAM，实机连网 + 联网后运行稳定零重启，内部 SRAM 保持 **34 KB（最低 28.8 KB）**、PSRAM 余 **5.54 MB**、电源锁全归零。
- **构建、备份与烧录证据（设备 MAC `b8:1f:3f:d8:96:74`、32MB Flash、8MB PSRAM、`/dev/cu.usbmodem101`）**：
  - **恢复保护**：确认刷前机内 `0x10000` 与既有备份 `firmware/candidates/v1.2.0/pet_watch_app_v1.2.0_20261019_software-steps.bin` 摘要完全匹配并复用；另备份当前分区表与 24 KB NVS 至 `firmware/backup/pet_watch_partition_nvs_20261227_pre-vec-v120.bin`。三项 BSP 补丁（`qspi_flush_completion`、`fixed_portrait_memory`、`panel_handle_access`）均核验在位。
  - **构建产物**：ESP-IDF 5.4.2，`PET_PACK_RESOURCES=ON` / `PET_USE_PACKED_ASSETS=1`、`CHICK_USE_VEC_PET=ON`、`WATCH_ENABLE_POWER_MANAGEMENT=ON`、`WATCH_OPT_DEEP_IDLE=ON`；7 项分层资源无损 LZ4 往返通过（1,408,208 B → 511,945 B）；最终 `pet_watch.bin` 大小 **6,021,920 B（5.74 MiB）**，10 MiB 应用分区余量 **4,463,840 B（42.6%）**，SHA256 `6444c33ab96522e72dba5b072f2063fb44929e6913d5aaa7dac030a9d049387a`；镜像归档于 `firmware/backup/pet_watch_app_v1.2.0_20261227_vec-pu121.bin`。
  - **烧录与启动检查**：仅刷写应用分区 `0x10000`（压缩传输 5,037,664 B，46.4s，写入哈希校验通过，未动 bootloader/分区表/NVS）。冷启动全量 USB HIL 门禁 **13 PASS, 0 WARN, 0 SKIP, 0 FAIL**，连网后 27s 连续运行无崩溃、无重启，内部堆 34 KB（最低 28.8 KB）、PSRAM 余 5,542 KB、空闲锁全部归零。
- **验收状态**：**已编译、已刷入、冷启动与 13 项 HIL 门禁及真机连网防崩溃验证通过；人工功能与功耗验收待用户实测**（屏幕观感/圆角显示、触摸与抓蝴蝶手感、扬声器实际音质与音量、Wi-Fi 天气页实况显示、拔掉 USB 后电池态按键唤醒与等时续航）。
- **相关文件**：`firmware/main/chick_vec/chick_pack.c`、`firmware/main/watch_audio.c`、`firmware/main/watch_weather.c`、`firmware/main/pet_resource_cache.h`、`firmware/sdkconfig.defaults`、`firmware/tools/hil_check.py`。

### PU-120 · 2026-12-27 · 工程收口 · 死资产瘦身、PSRAM 修正与全量统一门禁合流

- **构建与内存瘦身**：
  - `pack_resources.py` 新增 `--vec-only` 并由 `firmware/main/CMakeLists.txt` 在 `CHICK_USE_VEC_PET=ON` 时自动启用，仅打包向量主线用到的 7 张草地分层图（实测原始 1,408,208 B → 压缩存储 511,945 B，较全量 129 项旧精灵打包节省 2 MB+ Flash 与构建时间）；`pet.c` 剔除向量主线无用的 12 处旧精灵 `#include`。
  - `pet_scene.h` 将 4 块前景植物像素缓冲改用 ESP32 显式 `heap_caps_malloc(..., MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)`，避免挤占内部 DRAM/DMA 堆；`sdkconfig.defaults` 关闭 8 个未使用的 `CONFIG_LV_USE_DEMO_*` 配置项。
- **多窗口合流与门禁统一**：
  - 修复 PU-117 接入音频调用后 `firmware/tests/visual_regression/capture.c` 缺少 `watch_audio_play` / `watch_audio_stop` / `watch_audio_set_night_quiet` 无头空桩导致的链接失败。
  - 将 `firmware/tests/power/run.sh`（PU-118）与 `firmware/tests/weather/run.sh`（PU-116）纳入 `firmware/tests/run_all.sh` 总门禁，并同步更新 `HANDOFF.md`。
- **状态**：已实现（待真机验收）。`sh firmware/tests/run_all.sh` 全部 5 阶段通过：核心 43 项（ASan/UBSan `-Werror`）、7 个固件子系统回归、13 场景无头视觉回归逐像素零差异（`13 PASS, 0 WARN, 0 FAIL, max_mae=0.0000, safe_viol=0`）、7 项 HIL 单测及资源/分区审计全部 PASS。尚未执行 ESP-IDF 5.4.2 真机编译、烧录及真机验收。
- **相关文件**：`firmware/tools/pack_resources.py`、`firmware/main/CMakeLists.txt`、`firmware/main/pet.c`、`firmware/main/pet_scene.h`、`firmware/sdkconfig.defaults`、`firmware/tests/visual_regression/capture.c`、`firmware/tests/run_all.sh`、`HANDOFF.md`。

### PU-119 · 2026-12-27 · 性能与功耗 · 消除 LVGL 全屏重绘与冗余合成开销

- **背景与根因**：在 410×502 QSPI（40 行内部 SRAM DMA 局部缓冲，`LV_DISPLAY_RENDER_MODE_PARTIAL`、`LV_INV_BUF_SIZE=32`）管线下，系统存在多处全屏失效或高频全层重绘源：雨天 10 Hz 整屏失效 `s->back`、微游戏起止显隐 410×502 覆盖层、小鸡每帧触发 4–9 次重叠失效且远景缩放仍按原尺寸失效、云朵使用 `opa_layered` 触发临时 ARGB 层分配、桌面/待机时钟每秒无条件重排对齐、以及全屏天空层无裁剪剔除导致局部刷新也提交全屏绘制任务。
- **具体优化**：
  - **天空与天气局部脏区 + 裁剪剔除（`chick_sky.h`）**：雨天稳态改用空间合并脏区（24 条雨丝 old+new 合并上限 10 块防溢出 `LV_INV_BUF_SIZE=32` 退化全屏）+ 水洼涟漪/伞沿水滴紧致脏区；夜间与黄昏 5 只背景萤火虫与绘制共用坐标源、暗息期间零失效、仅失效 ~15×15 紧致框；夜间隐藏 `s->back` 且不再因分钟变更触发无变化整屏重绘；`sky_draw` 全绘制路径加入 `l->_clip_area` 相交剔除。
  - **抓蝴蝶/萤火虫覆盖层零全屏失效（`chick_catch_view.h`、`chick_scene.c`）**：覆盖层保持透明常驻并在空闲时首行早退，消除显隐 410×502 对象导致的全屏重绘；拆分目标/粒子/连击条三块独立脏区，连击条静止期间零重复失效，绘制端同步增加 `l->_clip_area` 裁剪；场景昼夜渐变仅在 `fade_opa` 实际变化时更新样式。
  - **向量小鸡单次缩放紧致脏区（`chick_player.h/.c`）**：合并 `src`/`pivot`/`scale`/`pos` 过程中的中间自动失效（按 `lv_display_enable_invalidation` 引用计数成对包裹），改用尺寸不变时不重调 `lv_image_set_src`，并在 `parent` 上对前后帧变换后可见紧致框发单次失效（远景/避雨 `scale=0.6` 脏区面积缩减约 64%）。
  - **云朵零临时层与低频定时器（`pet_scene.h`）**：云朵 `lv_obj_set_style_opa_layered` 改为直混 `lv_obj_set_style_image_opa`（消除临时 ARGB 图层分配）；云朵定时器 `33ms → 250ms`（云移 1px 需 657ms），风吹定时器平静期 `40ms → 250ms`。
  - **时钟零无效每秒重排（`watch_home_clock.c`）**：`watch_home_clock_update` 与 `watch_standby_face_update` 仅在时间/日期/步数/电量/偏移实际变化时触发布局与对齐，待机时钟 59 秒静态期从每秒刷新降至 0 像素刷新。
- **验证状态与边界**：已实现（待真机验收）。主机 43 项回归 `test_host.c`（ASan/UBSan `-Werror`）、`sh firmware/tests/settings_ui/run.sh`、`sh firmware/tests/power/run.sh` 与 macOS 模拟器构建全部通过；在等价硬件参数的 LVGL v9 局部刷新（410×40 RGB565 + CO5300 偶数对齐 rounder）离线验证中，白天晴天（均 13.05%）、雨天稳态 10 Hz（均 5.63%，原 100%）、抓蝴蝶起止（均 10.61%）、雨后啄地（均 19.70%）、夜间睡眠萤火虫（均 14.60%）、夜间拍萤火虫（均 19.01%）与待机时钟 59s 静止（0.00%）全部达成 **0 次全屏刷新**，且 7 组主屏局部刷新帧缓冲与整屏重绘基准 **0 像素差异**（待机分钟切换仅 1-LSB 缩放文字条带舍入差）。尚未构建/烧录真机固件，真机实测 FPS 与电池电流待验收。
- **相关文件**：[向量小鸡说明](firmware/CHICK_VEC.md)、`firmware/main/chick_vec/chick_sky.h`、`chick_catch_view.h`、`chick_player.h/.c`、`chick_scene.c`、`firmware/main/pet_scene.h`、`firmware/main/watch_home_clock.c`。

### PU-118 · 2026-12-27 · 功耗与决策 · 打通黑屏深度轻睡眠（静止唤醒由 ~43.5 次/秒降至 ~1.1 次/秒）

- **用户确认的取舍决策**：
  - **软件计步黑屏策略**：采用**动静自适应降频**（连续静止 ≥8s 后从 80ms/12.5Hz 降至 1000ms/1Hz 巡检，检测到晃动或亮屏立即恢复 80ms 计步），规避未在 Rev 7C 核验的 QMI8658 FIFO 握手风险，同时兼顾黑屏走路计步。
  - **PWR 键策略**：电池态黑屏下以 `GPIO10` 电平唤醒 + 一次性中断替代 100ms I2C 轮询，插 USB 时保留 100ms 轮询；`BOOT`（`GPIO0`）中断随时可兜底唤醒。
  - **安全边界**：默认继续**保留 Wi-Fi 连接**（黑屏仅切 `WIFI_PS_MAX_MODEM`，不擅自断网），不改充电/电压参数，暂不开启 `CONFIG_PM_POWER_DOWN_PERIPHERAL_IN_LIGHT_SLEEP`；独立总开关 `WATCH_OPT_DEEP_IDLE`（默认 ON）用于真机等时 A/B 对照。
- **具体变化**：
  - `main.c` 改用 `bsp_display_start_with_config()`，将 LVGL `task_max_sleep_ms` 从 500ms 提至 30000ms。
  - `watch_power.h/.c` 新增深度轻睡眠唤醒协调器：保留 `GPIO0/GPIO10` 电平唤醒模式并挂载一次性电平 ISR，经由事件模式 `LV_INDEV_TYPE_ENCODER` 唤醒 LVGL 任务（零新增 FreeRTOS 任务、零补丁、不重置不活动计时）；联动通知 `watch_wifi` 与 `watch_steps` 切换黑屏省电态。
  - `watch_settings.c` 与 `watch_clock.c` 在无 USB 黑屏时暂停 BOOT 50ms 轮询、PWR 100ms I2C 轮询，将 `tick_cb` 从 1s 拉长到 30s 并跳过隐藏的桌面时钟重排；支持 1.5s 按键确认窗、误触自动回睡、SNTP 校时即时唤醒写 RTC 及面板唤醒失败保底重试。
  - `watch_steps.c` 实现黑屏动静自适应 80ms ↔ 1000ms 切换与 `xTaskNotifyGive` 即时唤醒，静止巡检不虚增异常间断计数。
  - `watch_wifi.c` 新增 `watch_wifi_set_power_save()`，黑屏切 `WIFI_PS_MAX_MODEM`，亮屏/扫描/连接恢复 `WIFI_PS_MIN_MODEM`。
- **状态**：已实现（待真机验收）。主机回归 `sh firmware/tests/power/run.sh`（`policy` + 新增端到端 `deep_idle`：60s 黑屏 0 次按键 I2C 轮询、0 次隐藏桌面刷新、仅 2 次慢检）、`sh firmware/tests/steps/run.sh`（静止降频/运动即醒/亮屏唤醒/UBSan）、`sh firmware/tests/settings_ui/run.sh`、`sh firmware/tests/panel/run.sh` 及 `test_host.c`（43 项）全部 PASS。当前无 USB 真机连接，尚未完成 ESP-IDF 5.4.2 真机编译、烧录、电池态物理按键唤醒及等时电流 A/B 实测。
- **相关文件**：[电源管理与调优](firmware/POWER_MANAGEMENT.md)、`firmware/main/CMakeLists.txt`、`firmware/main/main.c`、`firmware/main/watch_power.h/.c`、`firmware/main/watch_clock.c`、`firmware/main/watch_settings.h/.c`、`firmware/main/watch_steps.h/.c`、`firmware/main/watch_wifi.h/.c`、`firmware/tests/power/policy.c`、`firmware/tests/power/deep_idle.c`、`firmware/tests/power/run.sh`、`firmware/tests/steps/test.c`。

### PU-117 · 2026-12-27 · 功能 · 唤醒板载音频硬件：纯 C 程序化小鸡拟声与互动音效

- **用户决策与产品规则**：
  - **音源路线**：采用纯 C 零堆分配程序化拟声合成（`chick_sfx.h/.c`，22050 Hz 16-bit PCM，0 字节素材包增量），每次互动自带轻微音高/时长随机变奏不机械复读，macOS 模拟器（SDL2 Audio）与 ESP32-S3 真机（ES8311）共用同一份合成核心。
  - **触发与静音策略**：仅在用户主动互动时发声（单点「唧/唧唧」、连点催促、长按温柔安抚咕噜声、四连点生气三连哼唧、点空地/双点召唤应答、打盹/睡梦惊醒颤音、抓蝴蝶/拍萤火虫扑击/连击递增命中音/扑空下落音/5 连击满星庆祝）；自主散步、啄米、日常活动与天气一律静音；夜间鸡舍时段（23:00–07:00）自动静音防打扰。
  - **设置页「音效」子页**：设置首页转为圆角安全区内垂直可滚列表并新增「音效」入口，进入子页提供「互动音效」总开关、10%–100% 音量滑块（拖动实时调音、松手保存并试听）与「试听音效」按钮，持久化到 NVS（`pet_audio/enabled` 默认开启、`pet_audio/volume` 默认 60%），保存失败保留原值并提示「未保存，请重试」。
- **硬件驱动与功耗防线（`watch_audio.h/.c`）**：
  - 独立实现 **TX-only** I2S + ES8311 DAC 链路（复用共享 I2C 句柄与 BSP 引脚宏 MCLK 16 / BCLK 41 / LRCK 45 / DOUT 40 / 功放 GPIO 46，不开启 I2S RX、不触碰 ES7210 麦克风，规避 BSP `bsp_audio_init()` 双工常开阻塞轻睡眠的问题）。
  - **按需懒初始化 + 1.5 秒静默自动休眠**：启动及静音时保持音频外设未唤醒；播放由独立低优先级 FreeRTOS 任务异步执行（不阻塞 LVGL 渲染）并向 `watch_power` 短暂申请 `WATCH_POWER_AWAKE`；播完静默 1.5s 或进入时钟/设置/黑屏时自动静音、关闭功放 GPIO 46（回退输入下拉防轻睡眠漏电）、suspend ES8311、关闭 I2S TX 并释放电源锁。硬件增益收敛在安全上限（74）+ 波形软限幅与静音帧过渡，防止微型喇叭破音及 USB 无电池供电瞬态压降。
- **验证状态与边界**：已实现（待真机验收）。主机回归 `test_host.c` 全量 43 项（含新增 11 类音效无爆音/无削波/零直流漂移/分块一致/变奏测试，ASan/UBSan `-Werror`）PASS；`sh firmware/tests/settings_ui/run.sh`（含 `SOUND` 子页开关/滑块/试音/保存失败/静音及 111px+8px 圆角安全区与 4 张渲染图目视复核）PASS；`watch_font_24.c` 已重生成（238 字形 / 58 KB）；macOS 模拟器（含 SDL2 实时发声与 `M`/`[`/`]`/`S` 音频快捷键）编译链接通过；全套 11 段音效已导出 `.wav` 试听集。尚未执行 ESP-IDF 5.4.2 真机编译、烧录及真机扬声器听感/功耗实测。
- **相关文件**：`firmware/main/chick_vec/chick_sfx.h/.c`、`firmware/main/watch_audio.h/.c`、`firmware/main/chick_vec/chick_scene.c`、`firmware/main/watch_settings.c`、`firmware/main/watch_clock.c`、`firmware/main/main.c`、`firmware/main/watch_font_24.c`、`firmware/main/CMakeLists.txt`、`lvgl-simulator/tools/watch_audio_sdl.c`、`lvgl-simulator/tools/status_preview.c`、`lvgl-simulator/CMakeLists.txt`、`firmware/tests/chick_vec/test_host.c`、`firmware/tests/settings_ui/test.c`。

### PU-116 · 2026-12-27 · 功能 · 落地真实天气（Open-Meteo 实况、3 日预报、城市切换与草地联动，兑现 PU-096）

- **用户可见能力**：
  - **设置首页新增「天气」入口**：5 项设置一屏完整呈现且全部位于 111px+8px 圆角安全区内，直接预览当前城市、温度与天气状态（无数据或过期时如实标注）。
  - **天气页**：展示当前城市、实况温度、天气状况中文文案、湿度、观测时间、未来 3 天预报（今天/明天/后天）、真实更新/过期/失败/断网状态、以及底部「刷新」「切换城市」固定按钮；Wi-Fi 关闭或更新中自动禁用刷新。
  - **城市切换与搜索**：内置 20 个中国常用城市一键切换，并支持通过既有 QWERTY 键盘输入拼音或英文调用 Open-Meteo Geocoding API 搜索全球城市；选中城市原子持久化到 NVS（`pet_weather/city_v1`），保存失败时保留原城市并提示「保存失败，请重试」。
  - **小鸡草地真实天气联动**：真机联网取得有效天气后，由真实 WMO 天气驱动草地晴/多云/阵雨避雨（躲蘑菇），真实降雨停歇后自动保留 35 分钟雨后水洼踩水窗口；未联网或数据超 3 小时过期时，草地平滑回退本地模拟，天气页仍如实提示未更新/已过期。
- **工程与省电约束（修正前期静态审计全部 6 项隐患）**：
  - 纯 C 零堆分配严格 JSON 解析器（`watch_weather_core.c`）校验全部关键字段类型、范围与 ISO 时间，禁止缺字段静默归零；解析到临时结构后原子提交，失败完整保留旧缓存并给出明确失败/过期提示。
  - 后台 `watch_weather` worker 使用 `esp_http_client` + TLS 证书包（15s 超时、16 KiB 响应上限），仅请求必需字段（实测约 650 B）；每次请求前后通过 `watch_power` `WATCH_POWER_NETWORK` 租约保护并在所有退出路径释放；遵循 30 分钟自动刷新、3 小时过期、`120s→300s→900s→1800s` 有界退避，**黑屏息屏期间不自动联网**，不擅自开启用户关闭的 Wi-Fi。
  - 重新生成 `watch_font_24.c` 子集字体（229 字形 / 56 KB），覆盖全部预设城市与天气文案无缺字。
- **状态**：已实现（待真机验收）。主机验证通过：`sh firmware/tests/weather/run.sh`（ASan/UBSan `-Werror`）、`sh firmware/tests/settings_ui/run.sh`（全量圆角安全区与 7 张渲染图目视复核）、`test_host.c` 全量 41 项、`sh firmware/tests/steps/run.sh`、`chick_scene.c` 严格语法检查及本机 Open-Meteo HTTPS 实测均通过。尚未完成 ESP-IDF 5.4.2 真机编译、TLS 内存峰值、烧录与真机功耗/联网验收。
- **相关文件**：[天气实现说明](firmware/WEATHER.md)、`firmware/main/watch_weather_core.h/.c`、`firmware/main/watch_weather.h/.c`、`firmware/main/watch_settings.c`、`firmware/main/watch_wifi.c`、`firmware/main/watch_clock.c`、`firmware/main/main.c`、`firmware/main/chick_vec/chick_scene.c`、`firmware/main/watch_font_24.c`、`firmware/main/CMakeLists.txt`、`firmware/tools/generate_settings_font.py`、`firmware/tests/weather/`、`firmware/tests/settings_ui/`。

### PU-115 · 2026-12-27 · 质量工程 · 自动化视觉回归与硬件在环（HIL）自检体系

- **无头 LVGL 自动化视觉回归（`firmware/tests/visual_regression/`）**：
  - 直接链接固件真实运行时（`chick_scene.c`、`pet.c`、`watch_home_clock.c`、`liblvgl.a`），以无窗口 410×502 内存帧缓冲与确定性 33ms 虚拟时钟渲染 13 个关键场景（晨光/正午/晚霞/月夜/阵雨避雨/雨后水洼/啄地/45° 梳羽/打盹/抓蝴蝶/月夜拍萤火虫/夜间鸡舍/纯黑待机表盘），重复运行逐像素确定（`max_mae = 0.0000`）。
  - 自动校验 4 类视觉不变式：111px/103px 圆角安全区零裁切、顶部时钟与状态文字可读性对比度（主屏 ≥ 1.80、待机 ≥ 8.0）、非纯色黑屏活性与小鸡在场像素、以及场景语义状态（夜/雨/蝴蝶/萤火虫）。
  - 零第三方依赖（纯 macOS `/usr/bin/python3` 标准库）实现黄金基线对比与离线单文件 HTML 报告 `build/visual_regression/report.html`（基线 / 111px 圆角当前帧 / 4× 放大热力差分图三栏并排），已通过注入视觉退化变异测试验证拦截有效。
- **硬件在环（HIL）自检与发布门禁（`firmware/tools/hil_check.py` + 固件只读探针 `HIL_PROBE`）**：
  - 在 `firmware/main/watch_clock.c` 的 USB 串口手工命令轮询中新增只读命令 `HIL_PROBE`，并由 `chick_scene_get_diag()` 提供单一真源运行时诊断结构体；零后台任务、零新增定时器、零常驻日志与功耗开销，向下兼容旧固件。
  - `hil_check.py` 纯标准库支持 4 种模式：离线构建/素材/10 MiB 分区余量审计（`--audit-build`）、真机 USB 串口 7 项在环门禁（零 Panic/重启循环、显示与向量包就绪、I2C 外设快照、`BATLOG` 完整性、`PET_SLEEP`/`PET_WAKE` 闭环、`STEPS_STATUS` IMU 在线、`HIL_PROBE` 内存水位与电源锁审计）、串口日志离线回放（`--replay`）及等时功耗窗口回归接入（复用 `compare_power_windows.py`）。
  - 新增统一门禁总入口 `firmware/tests/run_all.sh` 与 7 项 HIL 解析/故障注入单测 `firmware/tests/hil/test_hil_check.py`。
- **状态**：已实现并通过主机验证——13 场景视觉回归全绿（`max_mae = 0.0000`）且变异测试有效拦截、7 项 HIL 单测全绿、资源与分区离线审计全绿、`test_host.c`（ASan/UBSan `-Werror`）全绿、macOS 模拟器 Release 构建通过。尚未构建 ESP-IDF 真机固件或接入真机 USB 跑实机 HIL（当前主机无 ESP-IDF 构建产物且未检测到 `/dev/cu.usbmodem*`）。
- **相关文件**：`firmware/main/chick_vec/chick_scene.h`、`firmware/main/chick_vec/chick_scene.c`、`firmware/main/watch_clock.c`、`firmware/tests/visual_regression/`（`capture.c`、`compare.py`、`run.sh`、`README.md`、`baseline/`）、`firmware/tools/hil_check.py`、`firmware/tests/hil/test_hil_check.py`、`firmware/tests/run_all.sh`。

### PU-114 · 2026-12-27 · 架构设计与质量加固 · 日间鸡舍食盆闭环、互动演播室与核心红队排雷

- **三场景生活动线与日间鸡舍食盆方案定稿**：
  - 确定「晨光草地（远景日常）↔ 日间鸡舍门口（中景饭点/投喂）↔ 夜间鸡舍窝内（近景 23:00–07:00 安睡）」的空间划分与轻量过渡规则；生成时钟安全构图底图 `bg_coop_day_feed_clock_410x502.png`（草窝下压 56px 留出顶部蓝天时钟区）。
  - 落地纯 C 食盆状态机 `firmware/main/chick_vec/chick_feed.h`（点食盆每次加 `1/3`、3 次填满、满盆管 3 顿；不画饥饿数值条，以食盆粮面为单一视觉真源；空盆且饥饿时小鸡张望后走出右侧过渡到草地自主刨地觅食，张望中途补粮可立即回头吃）。
- **动画手册升级（`docs/anim_catalog.html`）**：
  - 「3. 互动」新增 3 个 410×502 实时可玩演播室（日间鸡舍食盆喂食 / 白天抓蝴蝶 / 夜间拍萤火虫），支持模拟白色表盘时钟、111px 圆角遮罩与直接点击试玩；
  - 全库 22 段动画新增自动体检红绿灯（首尾无缝、四边留白防削边、包体 KB、单帧像素占比）及「✓ 采纳 / ✗ 待改 + 备注 + 一键复制评审清单」。
- **核心 C 代码红队体检修复 6 项真 Bug**：修复夜间拍萤火虫扑击次帧被强行拉回睡眠与 `night_wake_buffer_ms` 无符号下溢、滑屏切表盘松手误触戳击/召唤、小鸡转头时蝴蝶空中卡顿及白天转身残态泄漏进夜间、`chick_scene_set_paused` 混用两套时钟源、底部 `sqrtf` 负域 UB、以及 49.7 天 `uint32_t` 计时回绕。
- **状态**：纯 C 模块与红队修复已通过 `test_host.c` 全量回归（含 ASan/UBSan `-Werror`）及 `chick_scene.c` 严格语法编译校验；动画手册已通过真实浏览器截图验货与 `node --check`。日间鸡舍尚未接入 `chick_scene.c` 运行时视图，尚未构建或烧录真机固件。
- **相关文件**：`firmware/main/chick_vec/chick_feed.h`、`chick_fsm.c`、`chick_touch.c`、`chick_scene.c`、`chick_catch.h`、`firmware/tests/chick_vec/test_host.c`、`firmware/tools/export_anim_catalog.py`、`docs/anim_catalog.html`、`assets/runtime/backgrounds/bg_coop_day_feed_clock_410x502.png`。

### PU-113 · 2026-12-27 · 美术与动画 · 全量侧身动作手感升级、45° 嘴型修复与统一动画手册

- 引入程序化迪士尼动画规范（`disney-animation-rule-skill`）与手表专属互动手感规范（`pet-watch-motion`），完成全部 9 段 `render_peck.c` 侧身动作升级与色调统一：
  - **已采纳合入主线的 9 段动画优化**：
    - `peck` 啄地：起手微蹲后仰蓄力 + 触地弹性压扁（防右边界削顶）+ 尾羽/翅膀延迟跟随 + 隐形脖子顺滑过渡 + 抬头轻过冲；
    - `flutter` 扑翅：起拍微蹲蓄力 → 三拍轻盈微弹 + 尾羽滞后 → 落地缓冲；
    - `doze` 打盹惊醒：慢坠快收重力点头 + 39 帧一激灵拉长微弹炸翅 + 尾羽回弹；
    - `preen` 45° 梳羽 / `look` 张望 / `profile_rest` 侧身待机 / `turn` 转身：统一 `draw_34_face(0)` 与 `bill()` 嘴型几何和描边，彻底根治进出 45° 时嘴巴跳变；去掉 `profile_rest` 的 `round()` 阶梯顿挫并加 ±1.5% 柔和呼吸；`look` 加抬头微后仰与蝴蝶视线中心微悬停眨眼；`turn` 加中段微蹲与尾羽轻甩；
    - `scratch` 刨地：两次刨地叠加身体微前压、轻压扁、平衡张翅与尾羽滞后上翘；
    - `shelter` 避雨蹲下：落位加轻压扁缓冲。
  - **主体色调对齐**：将 `render_peck.c` 主体黄从 `0xffda52` 对齐至基础包主色 `#ffd64a`，消除行走切侧身时的轻微亮阶差。
  - **动画手册与废弃素材清理**：新增离线单文件「小鸡手表 · 动画手册」（`docs/anim_catalog.html` 与 `firmware/tools/export_anim_catalog.py`，整合 1.设定图 / 2.动画·自发含实时 410×502 天气演播室 / 3.互动 / 4.规范技能与 A/B 对照）；清理无引用的 5 张旧静态小鸡预览图及 2 张废弃场景原画（`moonlit_bedroom_source.png`、`kitchen_source.png`）。
- 状态：**已实现并重打 `CHIK v3` 资源包（`3,352,422 B`，MD5 `57f690f840da442e1c45533f435f22c5`），主机全量回归测试全部 PASS；尚未编译或烧录真机固件**（当前执行环境缺少 `cmake`/`ninja` 且手表 USB 串口未接入，待本机终端编译烧录后进行真机流畅度与功耗验收）。
- 相关文件：`firmware/tools/render_peck.c`、`firmware/assets_vec/chick_alpha_assets.bin`、`firmware/tools/export_anim_catalog.py`、`docs/anim_catalog.html`。

### PU-112 · 2026-12-27 · 美术与体验 · 场景光影、可读性与抓蝴蝶动画升级

- 针对实测渲染帧的美术与动画审美评审结果，统一优化昼夜氛围、信息可读性与微游戏手感：
  - **蝴蝶/萤火虫重绘与轨高调整**：蝴蝶改用柔和插画风双层圆翅、翅斑与细弯触角，去掉死板圆盘提示改为轻盈星芒；飞行带整体抬高至时钟下方与小鸡头顶之间（`y∈[216,294]`）绝不压脸，并随黄昏/入夜实时切换蝴蝶与萤火虫形态。
  - **扑击弹性与盯梢**：蝴蝶飞行期间空闲小鸡自动转向盯梢；扑击增加前 14% 微蹲蓄力与朝目标方向的小幅前扑位移。
  - **昼夜光影与可读性**：夜间小屋顶部与白天亮天空顶部新增柔和渐变暗角，提升电量与时钟对比度；月夜与黄昏底部新增渐变压暗使前景白花自然入夜，提纯黄昏落日色调；月夜草地（暗度 ≥110 且无雨）与夜间小屋边缘常驻 5 只忽明忽暗缓漂的微光背景萤火虫，与主目标大萤火虫形成主次层次。
  - **45° 双眼头升级与梳羽修复（替代 PU-105 过渡帧）**：将侧身梳羽、侧身张望/看蝴蝶与侧身待机统一升级为 45°（3/4 视角）双眼头，彻底消除原纯侧脸梳羽过渡帧中嘴部反拧 118°、睁眼错位与大翅膀挡脸的诡异问题；低头梳羽时双眼同步闭成弯弯笑眼，嘴尖轻蹭微伸的小翅尖，首尾平滑衔接原侧身姿态（素材包 3,132,946 字节，帧数与段数不变）。
  - **雨景与谷子细节**：雨丝改细并在时钟区自动减淡，水洼新增雨滴扩散涟漪与踩水波纹；谷子由单颗描边椭圆升级为带软阴影的 3 粒暖金小簇。
- 已实现（待验收）。零新素材包增量、无新增定时器。39 项主机测试与既有设置 UI 全量回归通过，macOS ARM64 模拟器构建并通过 11 场景重抓帧核对。未构建或烧录真机固件，真机显示与功耗待验收。
- 相关文件见 [向量小鸡说明](firmware/CHICK_VEC.md)、firmware/main/chick_vec/ 下的 chick_catch.h、chick_catch_view.h、chick_sky.h、chick_scene.c。

### PU-111 · 2026-12-27 · 功能 · 抓蝴蝶与夜间拍萤火虫微游戏

- 为让手表碎片互动更自然好玩，新增直接融入草地与昼夜场景的单指微游戏。白天晴/多云飘出彩色蝴蝶，夜间或暗黄昏切换为带呼吸光晕和微光尾迹的萤火虫；雨天避雨和睡眠中不打扰。
- 每隔 35–70 秒偶发出现，也可双击草地空地主动召唤（模拟器按 `B` 键）。小鸡随目标朝向，看准飞入甜区单击草地即扑翅跃起捕捉：扑中爆散微光并亮起 5 格星点连击条（越连越快，5 连击满星撒花庆祝），扑空蝴蝶惊逃、小鸡原地歪头张望，2 次扑空或 14 秒无人操作自动回到日常。夜间限制跳高并禁用高跳动画，确保不遮挡顶部时钟。
- 已实现（待验收）。零新素材包增量、无新增定时器，空闲隐藏覆盖层。39 项主机测试通过，既有设置 UI 回归通过，macOS ARM64 模拟器构建并启动。未构建或烧录真机固件，真机手感、帧率与功耗待验收。
- 相关文件见 [向量小鸡说明](firmware/CHICK_VEC.md)、firmware/main/chick_vec/ 下的 chick_catch.h、chick_catch_view.h、chick_scene.c/.h、chick_fsm.c/.h、firmware/tests/chick_vec/test_host.c 和 lvgl-simulator/tools/status_preview.c。

### PU-110 · 2026-12-26 · 体验 · 蹲在蘑菇下看雨

- 为让避雨更安静，延续 PU-109 的构图，冷色草地衬托暖色小鸡与蘑菇，减少雨线，伞沿偶尔滴水。小鸡朝水洼蹲下，间隔眨眼，雨后侧身起立再走，取消途中多余的转正和米粒。
- 已实现（待验收）。模拟器已构建并抓帧核对，38 项主机检查通过。原 1668 帧压缩数据未变，素材包增加 32457 字节。未构建或烧录真机固件，真机视觉与功耗待验收。
- 相关文件见 [向量小鸡说明](firmware/CHICK_VEC.md)、firmware/main/chick_vec/ 下的 chick_sky.h、chick_fsm.c/.h、chick_turn.h、chick_assets_index.h、firmware/tools/render_peck.c、pack_peck.py、firmware/assets_vec/ 和 firmware/tests/chick_vec/test_host.c。

### PU-109 · 2026-12-26 · 修正 · 避雨蘑菇的菇柄连接位置

- 根据截图反馈，修正 PU-108 的菇柄偏右问题。菇柄顶端和菌褶对齐伞盖底面中心，增加接缝阴影，下段向右弯曲，保留原有避雨站位。
- 已实现（待验收）。模拟器构建通过，已核对雨天圆角表盘抓帧及小鸡与菇柄的间距。未构建或烧录真机固件。
- 相关文件为 firmware/tools/render_weather.c、firmware/main/chick_vec/weather_art.inc 和 chick_sky.h。

### PU-108 · 2026-12-26 · 修正 · 蘑菇避雨站位与回窝、出窝过渡

- 针对 PU-107 中头顶穿过伞盖、嘴贴近菇柄和换景突兀的问题，调整菇柄、落脚点与伞下缩放，同步触摸范围。回窝和出窝时场景渐暗再渐亮，表盘信息保持可见。
- 已实现（待验收）。模拟器构建成功，已核对圆角遮罩下避雨和双向切换采样帧，38 项主机检查通过。未构建或烧录真机固件，真机流畅度与功耗待核验。
- 相关文件见 [向量小鸡说明](firmware/CHICK_VEC.md)、firmware/main/chick_vec/ 下的 chick_scene.c、chick_weather.h、chick_sky.h、chick_fsm.c/.h、weather_art.inc，以及 firmware/tools/render_weather.c、firmware/tests/chick_vec/test_host.c。

### PU-107 · 2026-12-26 · 功能 · 草地昼夜与天气互动

- 为让小鸡随环境变化有事可做，草地从晨光、白天、晚霞渐变到月夜。晴天、多云、阵雨和雨后由本地模拟。小鸡会跑到蘑菇下避雨，雨后去水洼扑翅溅水。保留 23:00 至次日 07:00 回窝休息。
- 已实现（待验收）。模拟器构建通过，已观察避雨和雨后玩水，38 项主机检查通过。未构建或烧录真机固件，真机显示、帧率和功耗待核验。
- 相关文件见 [向量小鸡说明](firmware/CHICK_VEC.md)、firmware/main/chick_vec/ 下的 chick_weather.h、chick_sky.h、weather_art.inc、chick_scene.c、chick_fsm.c/.h、firmware/tools/render_weather.c、firmware/tests/chick_vec/test_host.c、[模拟器说明](lvgl-simulator/README.md) 和 lvgl-simulator/tools/status_preview.c。

### PU-106 · 2026-12-26 · 修正 · 侧身动作衔接

- 用户反馈侧身啄米后有时突然转正。调整 PU-103、PU-104 的动作收尾。侧身啄米和日常动作结束后保留朝向，侧身眨眼待机。需要转正或换向时经过中间姿势，低头啄食被打断时先抬头。
- 已实现（待验收）。保留原 1498 帧，新增左右转身和侧身待机。37 项主机检查通过，模拟器构建成功。未编译、烧录或验收真机。
- 相关文件见 firmware/main/chick_vec/chick_turn.h、chick_scene.c、chick_fsm.c、firmware/tools/render_peck.c、pack_peck.py、firmware/assets_vec/、firmware/tests/chick_vec/test_host.c、[向量宠物说明](firmware/CHICK_VEC.md)。

### PU-105 · 2026-12-26 · 修正 · 侧身梳羽动作

- 根据侧身梳羽异常反馈修正 PU-104。先抬翅，再低头沿羽缘梳理两次，最后抬头收翅。调整眼、嘴和翅膀的间距与遮挡。
- 已实现（待验收）。核对左右关键帧，打包前后对比仅左右侧身第 116–178 帧变化，首尾姿态及其他动作未变。35 项主机测试通过，模拟器重新构建并启动，未刷写或验收真机。
- 文件为 firmware/tools/render_peck.c、firmware/assets_vec/、firmware/main/chick_vec/chick_assets_index.h。

### PU-104 · 2026-12-26 · 功能 · 小鸡按时段自主活动

- 扩展 PU-103，替代其固定觅食概率。早晚偏向找谷子，可能先刨后啄。散步后可以看蝴蝶、梳羽、打盹或扑翅。点到打盹的小鸡会惊醒，其他日常动作可被触摸打断。
- 主屏隐藏至少 30 秒后，符合条件的白天自主状态在返回时重新选取活动。沿用暂停机制，不在后台播放，不增加抬腕检测。
- 已实现（待验收）。模拟器构建、启动和梳羽预览通过，主机 35 项通过，解码 1498 帧。未构建或刷写真机，分区余量、功耗、长时间返回和触摸体验仍需设备验收。
- 文件见 [向量宠物说明](firmware/CHICK_VEC.md)、firmware/main/chick_vec/、firmware/assets_vec/、firmware/tools/render_peck.c、firmware/tools/pack_peck.py、firmware/tests/chick_vec/test_host.c、lvgl-simulator/tools/status_preview.c。

### PU-103 · 2026-12-26 · 调整 · 小鸡主动寻找谷子

- 用户反馈小鸡长时间站着。原自主等待 15–35 秒，主屏闲置 15 秒即切时钟。调整 PU-100、PU-101 的自主节奏与觅食触发，保留 PU-099 的低频摆动和 PU-102 细屑。白天首次自主活动提前，可能先去找谷子，啄完抬头后有时再走几步。待机、夜间和息屏策略不变。
- 已实现（待验收）。主机 34 项通过，100 组初始条件的 15 秒模拟中均开始活动，78 次觅食、50 次觅食后短走。macOS 模拟器编译通过，无点击观察到谷子、啄地和换位置。未构建、刷写或验收真机。
- 相关文件为 firmware/main/chick_vec/chick_fsm.c、chick_fsm.h、chick_scene.c、firmware/tests/chick_vec/test_host.c 和 [向量宠物说明](firmware/CHICK_VEC.md)。

### PU-102 · 2026-12-26 · 调整 · 啄地时偶尔弹起泥点和草屑

- 根据轻微、随机的反馈，在 PU-101 两次触地时分别随机产生 0–2 粒细屑，第二次更轻。跟随朝向和透视，随动作自然消失。
- 已实现（待验收）。模拟器编译通过，主机回归 33 项通过，检查左右动作的触地时段、颗粒位置和消失，未构建、烧录或验收真机。
- 文件见 firmware/main/chick_vec/chick_peck_dust.h、chick_scene.c、firmware/tests/chick_vec/test_host.c 和 [向量宠物说明](firmware/CHICK_VEC.md)。

### PU-101 · 2026-12-26 · 功能 · 草地觅食

- 为散步增加自然停顿。白天自主散步到达后，小鸡偶尔沿行走方向低头啄两下、抬头眨眼。触摸可打断，夜间和点击召唤到达时不自动啄地。
- 已实现（待验收）。主机解码 13 段共 1058 帧，检查啄地圆角边界、方向、触摸打断、夜间切换和间隔。macOS 模拟器编译运行，按 P 观察到俯身动作。未构建或刷写真机。
- 相关文件见 [向量宠物说明](firmware/CHICK_VEC.md)、firmware/main/chick_vec/、firmware/assets_vec/、firmware/tools/render_peck.c、firmware/tools/pack_peck.py、firmware/tests/chick_vec/test_host.c、lvgl-simulator/tools/status_preview.c。

### PU-100 · 2026-12-26 · 功能 · 白天草地透视散步

- 依据用户希望利用草地纵深的反馈，白天可自主斜行或点空地召唤，脚底由近到远移动，角色、阴影、步行速度和触摸范围随距离变化。保留 PU-099 的安静停顿和夜间鸡舍规则。
- 已实现（待验收）。主机测试通过，macOS 模拟器构建成功并观察到近景向左侧远景移动、缩小和停步。沿用左右侧身素材，未构建、烧录或验收真机。
- 相关文件见 [向量宠物说明](firmware/CHICK_VEC.md)、firmware/main/chick_vec/、firmware/tests/chick_vec/test_host.c。

### PU-099 · 2026-12-26 · 调整 · 降低向量小鸡白天待机摆动频率

- **用户反馈**：左右晃动过于频繁。原 idle_life 为 120 帧 × 40ms，4.8秒连续循环；不改变散步及触摸反馈。
- **变化**：白天待机按 0.8 倍速播放一次（约6秒），以接近首帧的居中末帧随机停留6–9秒，之后再播放；触摸等高优先级事件可立即打断。停留期间不执行重复解码或申请CPU需求。夜间惊醒缓冲不变。
- **状态**：已实现（待用户视觉验收）。macOS模拟器主线重新编译成功；28条主机测试PASS输出（新增节奏、停顿、可打断检查），未构建或刷写真机。
- **相关文件**：`firmware/main/chick_vec/chick_fsm.c`、`chick_fsm.h`、`chick_scene.c`、`firmware/tests/chick_vec/test_host.c`、[向量宠物说明](firmware/CHICK_VEC.md)。



### PU-098 · 2026-12-26 · 新增与调整 · 1.2 主线透明向量小鸡及昼夜场景

- **用户选择与依据**：用户确认整合 `feat/chick-vec-alpha-v1`（基线 `bbf5f16`，来源 `5bbe9ab`）进入 1.2 主线。校验补丁 SHA256 一致，20文件无冲突应用，保留既有主线计步、时钟及设置。
- **变化**：0.69x透明新角色、11个动画 clip（含镜像），白天草地/夜间小屋、23:00–07:00自动切换；触摸反馈、空白召唤、四连点生气、长按安抚；夜间入睡回窝 x=245，走动限域，唤醒缓冲后睡眠，夜间非跳跃反馈。整合补充日出自动起身、圆角触摸防护及夜间隐藏背景暂停刷新。默认模拟器使用同一份固件向量运行时代码，N 切换昼夜，不恢复独立开心跳实验。
- **状态**：已实现（待验收）。macOS ARM64 模拟器构建成功，实际查看日间、点击反应、夜间窝睡、日间恢复；主机 968帧/11 clip、27条 PASS 输出，既有设置UI回归通过；参考圆角遮罩非真机校准。夜间电量文字可读性、真机性能和功耗待验收。
- **固件发布边界**：ESP-IDF组件管理器受环境进程权限限制，离线配置依赖名解析失败；未完成新固件构建及压缩/分区余量核验、未刷机。三项板级补丁反向预检查通过，Wi-Fi策略不变。1.2.0仍为候选线。
- **相关文件**：[向量小鸡说明](firmware/CHICK_VEC.md)、`firmware/main/chick_vec/`、`firmware/assets_vec/`、`firmware/tests/chick_vec/`、`lvgl-simulator/CMakeLists.txt`、`lvgl-simulator/tools/status_preview.c`。



### PU-097 · 2026-12-26 · 决策与调整 · 模拟器恢复固件 1.2.0 主线预览

- **用户选择**：退出开心跳实验版本，回到主线 1.2。本条替代 PU-092 的默认只循环开心跳决策。
- **变化**：完整工作区默认 `bin/main` 直接编译当前固件 `pet.c`、`watch_home_clock.c` 及相关字体，显示原草地宠物、主屏和待机时钟；日常动画与点击响应沿用固件实现，不再自动循环实验跳跃。实验代码和素材保留，独立 `animation-preview` CMake 目标按需构建，不进入默认目标。
- **依据与边界**：`firmware/version.txt` 为 1.2.0，沿用候选版；桌面预览使用未压缩素材、固定演示时钟/步数/电量及主机电源桩，不模拟完整设置页、硬件按键、真实传感器、网络或实际功耗。本次未修改、构建或刷写真机固件。
- **状态**：已实现（待用户验收）。默认目标在 macOS ARM64 Release 构建通过；实际图形窗口显示 1.2.0 主屏、原场景和状态信息，截图包含111px参考圆角遮罩，点击小鸡后观察到表情变化；已退出旧实验窗口。既有设置 UI 主机回归通过，覆盖1440种时间、长文字/步数极值、失败状态、键盘、BOOT和圆角边界；非真机验收。可选实验目标及 Windows 脚本本次未构建/实测。
- **相关文件**：`lvgl-simulator/CMakeLists.txt`、`lvgl-simulator/tools/status_preview.c`、[预览入口](README.md#三常用命令)、`lvgl-simulator/PREVIEW_WORKSPACE.md`。



### PU-096 · 2026-10-28 · 决策 · 天气功能采用 Open-Meteo 路线

- **用户选择**：同意采用 Open-Meteo 方案并开始工作；以此前研究的天气数据模块为移植参考，天气页和城市设置适配手表。
- **依据**：参考项目与现有 ESP-IDF 技术路线较接近，具备天气及城市搜索模块；仍需修正字段校验、缓存和刷新策略。
- **状态**：已确认（待实现）。服务连通性、具体页面、固件构建、烧录及真机功能和功耗均待验证；未确认商业服务条款。
- **相关文件**：[天气研究](docs/research/weather-station-assessment.md)、[项目比较](docs/research/weather-project-comparison.md)。


### PU-095 · 2026-10-24 · 调整 · 小鸡模型脸型改为饱满圆脸

- **用户反馈与依据**：用户指出脸部侧壁板直，要求原设定中肥嘟嘟的脸型，并补充两张三维截图，明确两侧鼓脸与圆润脸下缘的形态。
- **变化**：新增 v4，增大侧脸颊和前脸下部体积，形成脸下缘与腹部衔接弧线，收圆底部；中空鸟喙、内部舌头及基础控制沿用 v3。保留历史模型。
- **状态**：已实现（待外形与动画验收）；提供可编辑 Blender 文件、GLB 和三视图，渲染与基础结构检查结果见目录。不宣称与参考精确一致。
- **检查**：三视图渲染已输出；权重/UV/壳体及闭合、半开、全开三种状态的舌头相交检查通过。外形仍待用户确认。
- **范围与文件**：仅离线模型调整，未改固件或模拟器；[v4 使用说明](assets/chick_character_design_pack/3d/reference_chick_v4/README.md)。

### PU-094 · 2026-10-24 · 调整 · 小鸡三维嘴部改为中空锥形鸟喙

- **用户反馈与决策**：用户指出 PU-093 模型嘴形不对，明确要求中空锥形、张开后内部有舌头；本条替代 PU-093 嘴部结构，其他造型沿用。
- **变化**：在独立 v3 文件重建上下喙锥壳、真实内壁、嘴部凹槽及口腔衬里，舌头置于下喙内部；新增 `beak_open` 开合属性，驱动下喙与舌头，保留 v2 便于对比。
- **状态**：已实现（待外形与动画验收）。提供 Blender 原文件、GLB 默认张嘴快照、全身与嘴部特写及验证脚本；GLB 不包含开合驱动，动画以 blend 为准。不是完整口型系统，不宣称严格还原或大动作验收通过。
- **检查结果**：最终三角度与开合特写已输出；闭合/半开/全开三种采样状态舌头与上下喙相交数均为0，驱动、壳体边界、权重和UV检查通过；外形仍待用户确认。
- **范围与文件**：离线资产优化，未修改/构建/烧录固件；[v3 模型说明](assets/chick_character_design_pack/3d/reference_chick_v3/README.md)。

### PU-093 · 2026-10-24 · 新增 · 参考设定图的小鸡三维动画源模型

- **用户目标**：严格依据用户提供的同一小鸡多角度设定制作 Blender 模型，供后续动画使用。
- **变化**：新增独立 v2 模型目录，保留旧模型；提供 Blender 原文件、GLB、四视图对照、基础骨骼、眨眼和整体挤压控制，以及可复现脚本。沿用黄色蛋形小鸡、双瓣头毛、橙嘴、腮红、扇形翅膀和三趾脚设定。
- **状态与证据**：已实现（待外形与动画验收）。Blender 5.0.1 实际渲染并迭代，重开/权重/UV/材质/眨眼驱动/小幅组合姿态检查见模型目录；二维未明确的厚度仍含推断，不宣称严格一致或完整生产绑定。尚无完整口型、IK及大动作修形。
- **范围**：仅离线制作资产，未接入固件或模拟器，未构建/烧录；不改变 PU-092 当前只保留开心跳动画的决策。
- **相关文件**：[模型及使用说明](assets/chick_character_design_pack/3d/reference_chick_v2/README.md)。

### PU-092 · 2026-10-24 · 决策 · 模拟器当前只保留开心跳动画

- **决策**：用户明确当前阶段模拟器只保留开心跳（happy jump）动画，冻结呼吸、眨眼、扇翅、转头、走路、睡觉、风吹等所有日常行为动画。
- **实现**：`lvgl-simulator/src/main.c` 默认 `happy_demo=true`，启动即进入 `pet_set_demo_mode(true)` 冻结日常行为，循环播放开心跳。无需命令行 `--happy-demo` 参数。
- **原因**：聚焦开心跳动画本身的打磨，其他动画后续再恢复。
- **状态**：已实现（待验收），仅模拟器，未进固件。
- **相关文件**：`lvgl-simulator/src/main.c:144`、`lvgl-simulator/src/pet.c`（happy_progress_cb 段1关键帧曲线）。

### PU-091 · 2026-10-19 · 新增与决策 · Bangle.js软件计步候选版

- **首轮行走反馈（2026-10-19）**：用户走51步、结束显示115，随后确认未记录开始数字。不能将日累计115当本次净增，准确度仍未完成验收；不据此认定已定位双计或计算误差。随后20秒串口采集触发新启动，已保存累计115恢复，四次total均115、gaps2、errors0，不当作该51步同步日志。未清零、未调参/改算法/刷写；下一轮需要明确起止累计。
- **用户目标与选择**：用户要求移植简单、准确稳定且耗电少，并明确开工；本阶段复用Bangle.js C算法，以QMI8658C加速度作为输入，先保留默认参数、不加入陀螺仪融合。替代PU-088～090继续调内置计步参数的后续路线，保留历史诊断结论；不把设备多轮失败扩大成所有C型号不支持硬件计步。
- **用户可见行为**：现有步数改由主控软件算法累计，默认连续6步确认后补记；保留显示、开关联动、日历史与保存失败提示。采样中断/重启会清未确认短步串，已累计步数保留。未变更UI布局或NVS格式。
- **实现与省电边界**：传感器±2g/62.5Hz、LPF2，主控12.5Hz输入，陀螺仪/硬件计步关闭；单worker，重复/倒退时间戳和采样间断保护，单位/平方溢出处理，实际工作持AWAKE且等待释放。默认Wi-Fi保留。按需60秒捕获和离线回放已加入；FIFO未实现，较旧2秒轮询增加唤醒频率，功耗未测。
- **验证与局限**：工作线程、历史/保存失败、UBSan极值/复位、捕获回放与损坏拒绝、既有界面圆角回归通过。上游固定节奏数据1834→1773、2350→2164、静止0→0、驾驶0→58；保留记录间断的1834数据1354步。外部数据有漏计/误计，不代表本手表精度，不标为已验收。
- **构建与状态**：1.2.0应用4,105,568字节，10MiB分区余6,380,192字节，SHA256 `6dd40667862a9246e315c826915b557e36ef5d4a1805a6d1880970f7e4de3528`；实际素材压缩ON/宏1、129项素材往返通过，三个板级补丁核对通过。**已实现（待验收）**；随后用户明确要求刷机，应用压缩刷写及哈希、92秒启动/息屏后采样检查通过；佩戴/电池功耗未验收。
- **刷写核验（2026-10-19）**：同设备MAC/32MB及分区表确认，当前1.1.7与回退digest匹配，复用应用备份并新增当前分区表/24KB NVS小备份。仅应用0x10000，压缩传输2,956,651字节、哈希通过；初次USB复位无输出，调整控制线后92秒日志完整应用初始化一次，显示/8MB PSRAM及软件计步正常，无已发现panic/重启循环，保留既有swap_xy不支持提示。22/76/86秒samples240/916/1041、gaps11/11/11、errors0，面板约62秒休眠后仍读取；早期间断不隐去。731条捕获回放delta全部匹配、累计0，仅验证采样与处理，非行走/功耗验收。设备运行1.2.0。
- **文件**：[移植与回放说明](docs/reference/software-steps-port-20261019.md)、[候选固件](firmware/candidates/v1.2.0/README.md)、`watch_steps.c`、`watch_step_algorithm.c/.h`、`third_party/bangle_stepcount/`（MPL-2.0）、`firmware/tools/replay_steps.py`、`firmware/tests/steps/`、`STEPS.md`及`POWER_MANAGEMENT.md`。

### PU-090 · 2026-10-19 · 诊断 · 官方适配试走仍0，增加无运动中断自检

- **修复后用户反馈**：随后用户确认1.1.7试走仍不行。命令中断自检通过未转化为计步功能验收；尚无本项目成功行走案例，软件计步尚未接入。本次核对原厂文档与外部软件案例，未再刷写。

- **资料补充**：随后用户提供2021 Rev0.6手册，与已读2022 RevA的计步能力及寄存器定义有差异；未将任一版本直接映射到设备7c/01031e。软件计步仍为候选方向，尚未实现或验收，本次未再刷写。见[本地手册对照](docs/reference/qmi8658c-user-manual-rev06-review-20261019.md)。

- **依据**：用户报告1.1.5走几十步仍0，随后按需快照raw/IRQ均0、加速度和时间戳正常；不能把随后快照当完整行走同步记录。继续排查中断链路，避免反复要求用户试走。
- **实现**：1.1.6-irq增加显式STEPS_IRQ_TEST，唯一worker仅在会话raw=0时临时启用CTRL9命令INT1，再调用原库命令，测GPIO21边沿并恢复/读回原CTRL8；非0跳过，恢复失败停止worker释放AWAKE。原库/计步参数不变，日历史不写入。只检查命令中断链路，不等于计步事件有效。
- **保护与构建**：MAC/32MB核对，设备1.1.5与回退镜像摘要匹配，复用同设备NVS备份，仅应用刷写。压缩ON/实际宏1、129项资源往返通过，适配编译和现有UI回归通过，板级补丁核对通过。应用4,108,464字节，分区余6,377,296字节；SHA256 `cb7ba0421ff2d84874bb9c603cefe56629060e94bfc0101aa86c404fab22dcf1`。
- **定位与后续修复**：1.1.6刷写哈希、80秒启动通过；命令自检command=0、edges=0、restored=1。原理图INT1→GPIO21核对后，发现原库setPins参数自赋值导致成员仍-1，IDF适配又漏配INPUT。1.1.7在适配器显式gpio_config输入/ANYEDGE，无需改vendor；这解释该适配IRQ=0的证据限制，不据此称全部原始0步均已找到根因。1.1.7构建通过，4,108,544字节，分区余6,377,216字节，SHA256 `9b47a20417c5ecbdeeff5029b2e07a7712dd6a325415d66e6e7bfcfbf8d177b5`；仅应用刷写、压缩2,957,924字节及哈希通过；80秒完整单次启动、显示/8MB PSRAM及面板休眠后读取通过，无已发现panic/重启循环。同一命令自检从0变2个边沿，CTRL8=d0恢复成功，确认命令中断接收路径已修复；两个边沿不是两步，不等于计步事件有效。用户休息，修复后实际行走未复测。软件外置清单已同步1.1.7和待验收边界；正常OFF分支编译通过。
- **文件**：[适配说明](experiments/qmi-official/README.md)、[候选说明](firmware/candidates/v1.1.6-irq/README.md)、`watch_steps_official.cpp`、`watch_steps.h`、`watch_clock.c`、`CMakeLists.txt`，私有postwalk/irq启动/刷写日志。

### PU-089 · 2026-10-19 · 诊断对照 · 刷入官方包计步示例适配版

- **随后用户试走反馈**：走几十步仍显示0；本次按需采集的随后快照也raw=0、IRQ=0，加速度/时间戳可读。非行走全过程同步采样，不声称已记录全部步行；官方适配版行走验收未通过。

- **用户授权**：用户明确要求刷官方示例后去休息，助手继续编译/刷写/启动核验，实际行走留待之后。
- **来源与边界**：直接使用本地Waveshare仓库b099739附带的未修改SensorLib（45文件SHA核对），保留原计步示例的软复位/COPY_USID初始化、参数、INT1回调和500ms循环；适配本板I2C14/15、GPIO21及原生ESP-IDF。保留现有宠物显示与电源外壳，属于官方包示例适配对照，不是完整原版Arduino固件或出厂镜像；不宣称计步已修复。
- **数据与体验**：构建时替换生产计步worker，屏幕显示测试会话raw，测试计数只在RAM，不写日历史；生产格式实验命令拒绝。额外10分钟每2秒诊断，之后按需；实际工作持统一AWAKE并在500ms等待释放。Wi-Fi/显示省电策略沿用，无本次续航验收。
- **构建与保护**：独立build-official，PROJECT_VER=1.1.5-official，正常version.txt和默认OFF分支保留。实际PET_PACK_RESOURCES=ON、宏1、129素材往返核对；应用4,107,520字节，分区余6,378,240字节，SHA256 `07a768f1e96dcc030100411154f5e3af06a3f3679706fe95681d3577ad3d4628`。板级补丁核对通过。初次编译遇C/C++头文件声明冲突，已仅修适配器后重建通过；原库未改。设备MAC/32MB核对，1.1.4回退镜像设备摘要匹配，新备份当前24KB NVS。
- **状态**：仅应用0x10000压缩刷写2,957,303字节、哈希通过；95秒完整启动单次ROM头，1.1.5-official、显示/8MB PSRAM正常，原库begin/配置及GPIO21中断注册完成。芯片修订7c、内部固件01031e；CTRL1/2/5/7/8读回68/07/01/01/d0。面板休眠后仍有正常加速度/时间戳/计数读取，无已发现panic或反复重启。静置raw0、IRQ边沿0，不能当行走/硬件中断边沿验收。用户休息，实际行走及功耗未测。正常OFF分支重新构建通过，软件外置清单同步候选/待验收说明。
- **相关文件**：[示例适配说明](experiments/qmi-official/README.md)、[候选固件](firmware/candidates/v1.1.5-official/README.md)、`firmware/main/CMakeLists.txt`、`experiments/qmi-official/watch_steps_official.cpp`与vendor SHA清单，私有`firmware/backup/official_recovery_20261019.json`和启动/刷写日志。

### PU-088 · 2026-10-19 · 诊断 · 计步参数格式单项对照

- **用户要求与决策**：继续验证参数格式差异，不跳过验证便转软件算法。QST手册表格组号位域与正文/示例不一致，另有未使用字节和阈值定点编码差异；均作为待验证假说，不认定为根因。
- **实现**：1.1.4提供三种互不叠加的显式USB试验：CAL4_H高四位组号、CAL4_L清零、阈值按CC/66编码。实验raw仅串口记录，不加入日累计；120秒自动恢复，CPU重启重新下发基线，避免IMU遗留临时参数。保留传感器/无线省电策略和UI布局。
- **验证**：三格式字节、非法编号拒绝、实验计数隔离、超时恢复和原计步/界面主机测试通过；压缩构建通过，实际ON/宏1，129项素材往返通过。应用4,106,192字节，10MiB分区余6,379,568字节，SHA256 `67a9cf78e450a0d57d4ebdf09c7e9797482f6f616259e53bdc648b6663cf67f9`。三项板级补丁核对通过。
- **设备/状态**：MAC b8:1f:3f:d8:96:74及32MB核对，设备现有1.1.3与本机回退镜像摘要匹配；仅应用刷写、压缩传输2,956,785字节及哈希通过，捕获1.1.4启动、8MB PSRAM/显示及传感器初始化正常；三格式的读回与握手均通过；用户三轮各30步，格式1/2/3分别52/49/24份快照raw均0且三轴变化。第三轮后段串口中断，不当作全程证据；格式对照未找到有效修复。显式恢复日志确认格式0和experimental=0，日累计保留；外置刷机清单同步诊断/失败状态。未改变NVS结构，计步功能仍未验收。
- **相关文件**：[对照方案](docs/reference/steps-format-comparison-20261019.md)、[1.1.4候选说明](firmware/candidates/v1.1.4/README.md)、`firmware/main/watch_steps.c/.h`、`watch_clock.c`、`firmware/tests/steps/test.c`、私有`firmware/backup/steps-format-20261019/`日志。

### PU-087 · 2026-10-19 · 诊断 · 计步运动失败复核与1.1.3受控重新初始化

- **真机证据**：用户两轮报告32步/显示0、30步/显示0。首轮59份快照raw均0且三轴明显变化，面板休眠前已经复现；第二轮延长串口为空，不当作完整运动证据。计步未验收，不只归因UI，也不据USB试验排除电池轻睡眠交互。
- **变化**：新增两组参数逐字节读回、命令完成/ACK、按需状态和采样时间戳诊断；显式STEPS_REINIT由单一worker执行，保留日累计并重建raw基线，失败停止累计并释放AWAKE。保留原阈值/常规读取保存频率/UI与Wi-Fi省电策略。参数读回不证明算法内部已采用。
- **测试/构建**：新增读回不一致拒绝、重新初始化保留日累计/基线及worker恢复测试，计步和现有UI回归通过。实际素材压缩ON、宏1、129项往返校验，应用4,105,632字节，分区余6,380,128字节。三项板级补丁核对通过。
- **刷写/运行**：设备MAC b8:1f:3f:d8:96:74和32MB核对，设备1.1.2与本机回退镜像摘要匹配；仅刷0x10000应用，压缩传输2,956,487字节，哈希通过，NVS未改。已执行STEPS_REINIT，两组CAL逐字节匹配、0D/0D/0F握手及使能位通过，raw基线0，加速度/时间戳更新。本次串口打开后未捕获完整启动头，不能宣称完整启动日志已核验；后续日志无已发现panic。
- **状态（2026-10-19运动复测）**：诊断版已刷入，重新配置流程已核对；用户30步/显示0，同步快照加速度与时间戳变化、raw仍0，采集到的STATUS1计步事件位均0。原参数受控重配未解决故障，计步验收失败；外置软件清单已同步1.1.3及失败状态，无需重编译；准确度及功耗未验收。SHA256 `b0fad6df7090997f54d5377eae176cf543a56971021c629ae975f6f07d94125e`。
- **相关文件**：[计步说明](firmware/STEPS.md)、[日志分析](docs/reference/steps-log-review-20261019.md)、[候选版](firmware/candidates/v1.1.3/README.md)、`firmware/main/watch_steps.c/.h`、`watch_clock.c`、`firmware/tests/steps/test.c`，私有日志`firmware/backup/steps-reinit-20261019/serial.log`、`v1.1.3_steps_flash_20261019.log`。

### PU-086 · 2026-10-18 · 修复 · 计步热重启初始化退出，v1.1.2已刷写核验

- **2026-10-19复核**：用户实际走路仍无步数；保存的启动记录及本次串口快照确认使能位/通信正常，样本raw均0，但未记录行走全过程。本次采集包含重启日志，不能当作跨夜连续日志；计步功能仍未验收。证据与边界见[日志分析](docs/reference/steps-log-review-20261019.md)，此次未改固件。

- **真机故障**：用户1.1.1试走先显示0步，随后显示计步暂不可用。串口确认1.1.1和`Pedometer unavailable: ESP_ERR_INVALID_STATE`。旧程序将主控重启后仍启用的自身IMU配置当成占用，退出任务；此证据不证明此前0步都由该问题造成。
- **修复**：完整匹配本固件CTRL1/2/5/7/8配置时恢复读取，未知启用配置仍拒绝；重建原始计数基线，避免旧计数重复累加并保留日累计。新增启动配置与按需STEPS_STATUS诊断，不增加常规采样/读取/保存频率或持续日志。UI、开关联动和存储规则沿用。软件外置清单新增1.1.2与更新说明，未重编译软件即确认列表显示。
- **构建/测试**：恢复既有配置、raw=123不重放且保留日累计50、未知启用ODR拒绝等主机测试及原计步/界面回归通过；IDF5.4.2压缩构建通过，实际压缩开关/资源宏已核对，129项素材往返校验通过；应用4,104,368字节，10MiB分区余6,381,392字节。SHA256 `07dfb16908f7314e1dd69dfed28b35c3887a5bab204cd60a495f2ef243cb35f1`。
- **烧录**：用户明确授权助手刷写手表。设备MAC/32MB容量及实际分区核对，旧1.1.1镜像与设备摘要匹配并复用作回退，1.0.0稳定镜像保留；仅刷应用0x10000，压缩传输2,955,784字节，写入哈希通过。未改bootloader/分区表，不全片擦除。
- **启动与验证状态**：90秒单次启动，版本1.1.2、显示与8MB PSRAM正常，IMU既有配置恢复成功，不再报初始化占用退出。8/22/76秒原始计数及三轴读取成功；约62秒面板休眠后76秒仍可读，无panic/重启循环。设备静置raw=0，用户已休息，未做真实步行。初始化恢复与息屏后读取已核验（2026-10-18日志）；行走计数、准确度、触摸/按键及耗电仍待验收，不把静置读数或构建成功当作计步可用性验收。
- **相关文件**：[计步说明及证据](firmware/STEPS.md)、[v1.1.2交付说明](firmware/candidates/v1.1.2/README.md)、[固件台账](firmware/MANIFEST.md)、`firmware/main/watch_steps.c/.h`、`watch_clock.c`、`firmware/tests/steps/test.c`、本机私有`firmware/backup/v1.1.2_steps_release_20261018.json`及刷写/启动日志。

### PU-085 · 2026-10-18 · 新增 · 刷机软件接入1.1.1与外置固件清单

- **原因与变化**：用户在软件里看不到新固件，确认需要放入软件并维护更新说明；后续询问更灵活方式。旧软件仅加载应用内catalog且引擎只支持0x0。本轮更新当前使用的“宠物手表 2.app”到软件0.5.1，保留已验收睡眠版，新增手表固件1.1.1候选版及更新详情；Swift及Python引擎均支持0x10000应用镜像，拒绝其他任意地址，不使用全片擦除。
- **后续维护**：读取`~/Library/Application Support/ChickDeviceCenter/Firmware/`的catalog.json、每版manifest与bin，点“更换版本”重新读取，无需重编译或重启；外置同版本优先，保留不重复内置版本。新固件及说明已有应用内和外置副本，1.1.1明确标待真机验收，旧版仍推荐。
- **验证**：53项后端测试（新增应用地址及非法地址拒绝）与17项Swift校验测试通过；软件编译、引擎打包/自检及应用签名验证通过。桌面UI已确认1.1.1出现在版本列表，更新详情正确显示功能、开关联动、应用地址及待验收状态。
- **状态与边界**：软件接入已验收（2026-10-18桌面UI证据），手表固件真机验收独立。助手未点击设备连接或刷写；核对界面期间用户自行开始更新，未中断操作。另一份“宠物手表.app”未替换，使用已更新的“宠物手表 2.app”。
- **相关文件**：[软件清单维护说明](firmware/UPDATER_CATALOG.md)、`tools/chick-device-center/`（本机源码/清单维护副本，沿用tools忽略规则，未宣称已入版本控制）、[固件台账](firmware/MANIFEST.md)。

### PU-084 · 2026-10-18 · 调整 · 主屏时钟开关联动步数，保留电量

- **用户确认及变化**：用户明确要求电量保留、步数隐藏。关闭“桌面时钟”时主屏时间、日期、步数一起隐藏，开启时一起恢复；电量继续显示。黑底待机时钟显示与后台计步/按日保存策略沿用。替代PU-082/083关于主屏步数独立显示的规则。
- **验证与交付**：设置开关、保存失败与重启配置恢复等主机UI测试及计步存储测试通过，压缩固件构建通过；实际PET_PACK_RESOURCES=ON、PET_USE_PACKED_ASSETS=1，129项资源往返校验通过。新增v1.1.1候选镜像，内部版本已核对；大小4,103,536字节，10MiB分区余6,382,224字节，SHA256 `d64c306c89b225f68658e6025838e00e097b63b7b6b744e4bd0af71a0677eb18`。v1.1.0文件保留便于区分；本次应选v1.1.1，应用地址0x10000。
- **状态**：已实现（待真机验收）；未烧录、未检查启动及人工交互。仅改显示开关联动，不改变计步数据。
- **相关文件**：[候选固件说明](firmware/candidates/v1.1.1/README.md)、[固件台账](firmware/MANIFEST.md)、[计步说明](firmware/STEPS.md)、[UI规范](docs/design/watch-ui-ux-guidelines.md)、`firmware/main/watch_home_clock.c`、`firmware/tests/settings_ui/test.c`、`firmware/version.txt`。

### PU-083 · 2026-10-18 · 调整与候选交付 · 严格对稿校准并生成v1.1.0

- **变化及依据**：用户要求严格按附图处理，修正PU-082的比例偏差：主屏时间/信息行上移8px，日期26px、步数数字30px、间距20px；黑底日期/电量24px、间距24px，主时间缩放464/256，胶囊数字24px、STEP18px、垂直内边距4px。10000示例胶囊约158×38px。修复长内容切回单行后锚点遗留造成横向偏移的问题。既有场景/宠物动画素材沿用，不宣称与设计图逐像素一致。
- **模拟器**：新增双窗口入口`sh lvgl-simulator/tools/run_status_preview.sh`，直接使用固件pet.c及实际状态组件；主屏/待机屏显示演示08:30、10000步、75%，参考圆角遮罩。窗口已启动并通过桌面截图核对主屏显示，不代替真机验收。
- **交付**：按用户要求新增v1.1.0候选版供自制软件自行刷写；内部镜像版本1.1.0已核对。应用文件`pet_watch_app_v1.1.0_20261018_steps-status.bin`，地址0x10000，4,103,552字节，SHA256 `9391680bf60fb9518c9d0bebfc478f61f2a1ceedb1e1c401424a4f7ca69e6270`。提供校验清单/机器可读元数据/刷写说明，未假定自制软件支持JSON。新建candidates目录与已验收release分开，保留正式v1.0.0。
- **验证/状态**：已实现（待真机验收）。UI极限值、异常/未知、9种移位及圆角边界测试、计步测试通过；IDF5.4.2压缩构建通过，实际资源宏1、129项往返校验通过，10MiB分区余6,382,208字节。三项板级补丁反向check通过。未刷写、未检查设备启动，计步准确度、真机交互/显示、按日恢复及耗电仍待验收。
- **时钟开关说明**：当前实现仍仅隐藏主屏时间与日期，主屏步数/电量继续显示。用户本轮询问是否一起控制，尚未指示更改，因此本记录不确认新的联动规则。
- **相关文件**：[候选版说明](firmware/candidates/v1.1.0/README.md)、[固件台账](firmware/MANIFEST.md)、[计步说明](firmware/STEPS.md)、[UI规范](docs/design/watch-ui-ux-guidelines.md)、[设计说明](docs/design/watch-battery-steps-concept.md)、`firmware/main/watch_home_clock.c`、`watch_step_numbers_30.c`、`watch_pill_numbers_24.c`、`watch_date_26.c`、`firmware/version.txt`、`lvgl-simulator/tools/status_preview.c`、[最新主屏预览](assets/previews/watch-status-20261018/strict/home.png)、[最新待机预览](assets/previews/watch-status-20261018/strict/standby.png)。

### PU-082 · 2026-10-18 · 新增 · 按设计稿接入两屏步数与电量

- **用户确认与变化**：用户附图要求落地计步、两个界面显示电量。主界面电量置顶，卡通时间下方日期与中文步数同排；黑底待机时钟日期/电量同排，下方浅灰黑字圆角胶囊显示加粗数字＋STEP。落地PU-081设计方向，替代PU-070主屏底部步数布局。桌面时钟开关仅隐藏时间/日期，保留步数及电量。
- **数据与异常**：复用实际计步快照及原PMU状态文本，亮屏每5秒检查电量、切入时钟/返回主屏时立即检查，完全黑屏不增加该项读取；无新定时器或联网。数字0/10000/UINT32_MAX完整显示，过长布局允许换行；计步不可用、保存失败、未知电量、USB/NO BATTERY及充电/FULL均有对应状态。黑底整组沿用分钟级±4px移位。
- **验证**：现有时钟1440种时间、设置/键盘测试及计步存储测试通过；新增两屏数值极限、电量状态、计步/保存失败、未知时间、9种移位组合的完整边界检查（含放大时钟），按111px参考圆角＋8px安全余量通过。使用实际固件pet.c场景与状态组件生成离屏预览，时间08:30、10000步、75%为演示数据，不是真机截图或实测圆角验收。
- **构建**：ESP-IDF 5.4.2正式压缩构建通过；`PET_PACK_RESOURCES=ON`、实际宏`PET_USE_PACKED_ASSETS=1`，129项资源逐字节往返通过；应用4,069,136字节，10MiB分区余6,416,624字节（约61%）。新增28px加粗数字子集仅10个字形，不替换日期/中文设置字体。
- **状态**：已实现（待真机验收）；未烧录、未检查设备启动，实际低亮度可读性、佩戴准确度、触摸/按键与圆角完整性、新增耗电仍待真机核验。完全息屏继续为黑屏。
- **相关文件**：[计步说明](firmware/STEPS.md)、[UI规范](docs/design/watch-ui-ux-guidelines.md)、[显示说明](firmware/WATCH_DISPLAY.md)、[设计稿记录](docs/design/watch-battery-steps-concept.md)、`firmware/main/watch_home_clock.c/.h`、`watch_clock.c`、`watch_step_numbers_28.c`、`firmware/tools/generate_step_numbers.py`、`firmware/tests/settings_ui/`、[主界面预览](assets/previews/watch-status-20261018/implemented/home.png)、[黑底时钟预览](assets/previews/watch-status-20261018/implemented/standby.png)。

### PU-081 · 2026-10-18 · 设计调整 · 黑底表盘步数使用英文单位

- **变化**：按用户明确要求，左侧黑底表盘胶囊改为10000 STEP；右侧沿用顶部电量、日期旁10000步的最新布局。按最近稿继续调整，用户“第3个方案”所指编号未独立核实，不将此表述记录为对某历史版本的最终验收。
- **状态**：设计稿（未实现、待确认）；替代PU-080两屏统一中文的提案，未改固件与交互。五位数字及圆角留白目视检查，实际字号、最长内容、异常与真机可读性待验证。
- **相关文件**：[v11设计稿](assets/previews/watch-status-20261018/battery-steps-v11.png)、[说明](docs/design/watch-battery-steps-concept.md)。

### PU-080 · 2026-10-18 · 设计探索 · 主屏顶部状态与中文步数

- **变化与依据**：按用户要求试作步数放顶部的v9；用户进一步提出电量顶部、原电量位置换步数，并授权助手选择单位。v10采用顶部小号电量、时间下方日期与10000步同排；两表盘单位选择中文“步”，原因是主屏中文日期协调、比STEP紧凑。此为助手推荐，待视觉确认。
- **状态**：设计稿（未实现、待确认）；探索并调整PU-079布局及单位提案，未改变已确认运行规则。图示圆角和五位数留白目视检查，精确坐标、最长日期/步数、等待/充电/失败、低亮度及真机仍待验证。示例75%与10000步不代表设备读数。
- **相关文件**：[推荐v10](assets/previews/watch-status-20261018/battery-steps-v10-top-battery.png)、[顶部步数对比v9](assets/previews/watch-status-20261018/battery-steps-v9-top-steps.png)、[说明](docs/design/watch-battery-steps-concept.md)。

### PU-079 · 2026-10-18 · 设计调整 · 五位步数与字体整体协调

- **用户澄清**：“数字感”指加粗、硬朗字形，非PU-078数码管；单位可用对应中文或STEP。要求展示10000步，并反馈首轮窄粗字体突兀、需要整体优化。
- **变化**：v7用10000 STEP展示五位数，用户否定其突兀表现；v8改为正常宽度中等加粗数字，STEP缩小，统一两表盘步数层级。左侧沿用浅底黑字胶囊并按五位数适度加宽，右侧保持无底板的白色小字。五位数完整显示，不缩写为1万；内容适配为设计方向，尚未实现。
- **状态**：设计稿（未实现、待确认），替代PU-078数码管提案。AI效果图仅目视检查圆角与五位数字，实际字体资源、全部数字组合、更长步数及失败状态、低亮度与真机仍待核验。未改固件或新增交互。
- **相关文件**：[v8设计稿](assets/previews/watch-status-20261018/battery-steps-v8.png)、[v7被否定稿](assets/previews/watch-status-20261018/battery-steps-v7.png)、[说明](docs/design/watch-battery-steps-concept.md)。

### PU-078 · 2026-10-18 · 设计调整 · 步数数字采用电子表字形

- **变化**：按用户要求增强数字感，v6将左侧步数胶囊内数字改为数码管风格等宽字形，“步”保留小号普通字形；沿用v5胶囊与信息布局。
- **状态**：设计稿（未实现、待确认），调整PU-077字体提案。AI效果图非精确字体交付，最终字体、段间隙和小屏可读性待验证；示例数据、目视圆角检查不代表真机验收。未改固件或新增交互。
- **相关文件**：[v6设计稿](assets/previews/watch-status-20261018/battery-steps-v6.png)、[说明](docs/design/watch-battery-steps-concept.md)。

### PU-077 · 2026-10-18 · 设计调整 · 步数胶囊减弱视觉重量

- **依据与变化**：用户认为PU-076胶囊仍不好看，v5收窄胶囊、改柔和浅灰底，并缩小数字与单位，单位“步”进一步弱化；右侧小鸡主屏保持供对比。
- **状态**：设计稿（未实现、待确认）；调整PU-076提案，不新增按钮行为、不改变固件规则。图示为AI效果图，存在轻微底色明暗，精确尺寸及纯色落地仍待实现。示例数据、圆角目视检查不代表真机验收；最长数字/失败文案和低亮度待验证。
- **相关文件**：[v5设计稿](assets/previews/watch-status-20261018/battery-steps-v5.png)、[说明](docs/design/watch-battery-steps-concept.md)。

### PU-076 · 2026-10-18 · 设计调整 · 极简时钟步数采用白底黑字胶囊

- **变化**：按用户要求，v4将左侧极简时钟日期下方步数改为白底黑字圆角胶囊；右侧小鸡主屏沿用v3供对比。时间、电量和步数区域层级保持。
- **状态**：设计稿（未实现、待确认），调整PU-075左侧样式；胶囊仅为信息容器，不新增点击行为。示例数字不代表设备读数。已目视检查圆角及留白，最长步数、异常状态、低亮度与真机检查待完成。
- **相关文件**：[v4设计稿](assets/previews/watch-status-20261018/battery-steps-v4.png)、[说明](docs/design/watch-battery-steps-concept.md)。

### PU-075 · 2026-10-18 · 设计调整 · 步数归入上方信息区

- **变化**：用户认可时间与电池表现，并要求制作步数位置调整稿。v3保留v2时间和日期电量行，将两表盘步数上移至日期下方，缩小为次要文字；小鸡主屏底部草地不再叠加步数。
- **状态**：设计稿（未实现、待视觉确认），调整PU-074设计提案；未改变固件或已确认运行规则。75%与1234步为示例；圆角遮罩及内容留白已目视检查，精确坐标、最长文字、失败状态与真机验收待完成。
- **相关文件**：[v3设计稿](assets/previews/watch-status-20261018/battery-steps-v3.png)、[设计说明](docs/design/watch-battery-steps-concept.md)。

### PU-074 · 2026-10-18 · 设计调整 · 表盘状态信息减量

- **依据**：用户否定PU-073首版，认为信息填得过满。
- **变化**：第二版取消独立电量行和脚印图标，日期与小号电量合为一行，步数保留为底部单行文字，扩大留白。延续原参考风格。
- **状态**：设计稿（未实现、待确认）；替代PU-073首版设计提案，未替代已确认固件规则。示例数据非设备读数；仅目视检查圆角与留白，精确像素安全区、异常/长文字及真机可读性待验证。
- **相关文件**：[v2设计稿](assets/previews/watch-status-20261018/battery-steps-v2.png)、[说明](docs/design/watch-battery-steps-concept.md)。

### PU-073 · 2026-10-18 · 设计 · 双表盘电池与步数显示

- **变化**：按用户两张参考图提供并排设计稿；极简时钟保留电量行、下方新增脚印图标与当日步数；小鸡桌面日期下方新增电池图标及百分比，底部保留步数并增加脚印图标。
- **状态**：设计稿（未实现、待用户确认）；75%与1234步均为示例。使用内置imagegen生成，图示圆角与内容留白已目视检查；非410×502逐像素布局校验，非真机验收。未改变固件、按键、超时及已确认界面规则。电量等待/失败、充电、最长步数与低亮度状态待后续实现验证。
- **相关文件**：[设计稿](assets/previews/watch-status-20261018/battery-steps-v1.png)、[设计说明](docs/design/watch-battery-steps-concept.md)。

### PU-072 · 2026-10-18 · 新增 · 计步每日历史存储与重启保存

- **变化**：按用户确认的日期＋当日步数保存；每分钟有变化才写入，跨日额外保存，正常软件重启前保存内存快照。新增按日期读取接口，供后续每日/周/月统计界面使用；本轮未增加历史查询页面。
- **容量选择**：当前NVS分区24KB，第一版保留最近366个有记录的日期，满后替换最旧日期，不补空白日期；原生u64高32位日期、低32位步数，历史条目约12KB另加管理开销。旧版单日快照兼容，之后保存时纳入历史。此为本轮实现取值，后续可调整；不承诺无限历史。
- **异常规则**：跨日先保存旧日，失败则保留累计并每分钟重试，成功前步数暂归旧日。未校时步数首次有效日期归日；时钟回拨沿用不重复清零规则。突然断电通常可能丢失约1分钟未保存数据，失败期间更长；正常重启仍可能遗漏约2秒尚未读取的传感器增量。
- **验证**：主机测试通过，覆盖多日读取、366槽滚动替换、旧快照迁移、重启保存去重、跨日保存失败保留及原计步/电源锁测试。ESP-IDF 5.4.2正式压缩构建通过，应用4,052,000字节，10MiB分区余6,433,760字节；`PET_PACK_RESOURCES=ON`、编译宏`PET_USE_PACKED_ASSETS=1`，129项资源往返校验通过。
- **状态**：已实现（待真机验收）；本轮未烧录、未检查启动，准确度、息屏计步、实际NVS写入/重启恢复及新增耗电未实测。不改变现有采样、联网与界面规则。落实PU-071及保存策略；既有PU-070硬件计步验收限制仍适用。
- **相关文件**：[计步说明](firmware/STEPS.md)、`firmware/main/watch_steps.c/.h`、`firmware/tests/steps/`。

### PU-071 · 2026-10-18 · 决策 · 计步第一版保存每日历史

- **决策**：用户确认第一版即按“日期＋当日步数”保存数据，保留各日记录；跨日创建新一天记录，保留过去日期的步数。界面可后续增加每日查询及周/月汇总。
- **理由**：只保存累计值无法还原过去每天的步数，从第一版开始保留按日统计所需数据。
- **保存策略（用户于2026-10-18确认）**：每分钟检查保存，有步数变化才写入；跨日和正常重启前额外保存。突然断电通常可能丢失最近约1分钟未保存步数，保存失败时窗口更长。此为已确认策略，实际接入及失败重试仍待实现核验。
- **状态**：已确认（待实现）；本条不代表现有计步存档已支持多日历史，保留期限、空间上限、未校准时间及校时跨日的处理仍需在实现时明确。
- **关联**：补充并调整 PU-070 的存储范围；[现有计步说明](firmware/STEPS.md)。

### PU-070 · 2026-10-18 · 新增 · 计步基础版：桌面步数、跨日归零与定期保存

- **用户需求**：增加步数功能。基础版范围由本轮开发采用默认方案：桌面显示当天步数，按北京时间有效日期归日，每分钟保存，重启恢复最后成功存档；不随桌面时钟开关隐藏。运动目标与历史统计未加入，界面位置/范围尚待用户验收。
- **变化**：接入QMI8658内置计步器（示例初始参数：±2g、62.5Hz、连续10步起计、每4步更新）；主控2秒读取一次，实际工作通过统一电源需求保护，读取间隔释放，无新增联网需求或GPIO唤醒路线。传感器失败显示“计步暂不可用”，存储失败显示“保存失败”并重试；时钟回拨不重复清零。突然断电可能丢失最近约1分钟未保存步数，保存失败时窗口更长；跨日边界按下一次成功读取划分。原按键、Wi-Fi及息屏流程沿用。
- **依据及限制**：重新核对微雪产品说明与本地官方示例包SensorLib计步实现；官方QMI8658C手册链接被访问拦截，未完成手册审阅。芯片计步支持、步数准确度、误计率、息屏运行及新增耗电仍需本机核验，不引用示例当作真机能力。
- **状态**：已实现（待真机验收）。硬件配置模拟、通信/握手超时、累计、跨日、时钟回拨、计数倒退、饱和、保存失败及电源锁清理测试通过；0/最长数字/失败文案完整圆角边界检查与LVGL图层离屏渲染检查通过（不含完整宠物场景）。修复布局测试原静态绘制缓冲造成空白截图的问题。
- **构建**：ESP-IDF 5.4.2 / BSP 2.0.0 / LVGL 9.6.0~1，正式无损压缩构建通过；已核对 `PET_PACK_RESOURCES=ON`、实际编译宏 `PET_USE_PACKED_ASSETS=1`，资源129项逐字节往返通过（11,907,808 → 3,714,643字节）。应用4,051,440字节，10MiB应用分区余量6,434,320字节（约61%）。
- **烧录/启动/人工功能验收**：未检测到手表串口，本轮未烧录、未检查真机启动，未做佩戴步数对照或等时功耗测试。未改设备当前固件、未声称真机验收通过。
- **相关文件**：[计步说明](firmware/STEPS.md)、`firmware/main/watch_steps.c/.h`、`watch_steps_font_24.c`、`watch_home_clock.c`、`watch_clock.c`、`main.c`、`firmware/tests/steps/`、`firmware/tests/settings_ui/`、[UI规范](docs/design/watch-ui-ux-guidelines.md)、[显示说明](firmware/WATCH_DISPLAY.md)、[功耗说明](firmware/POWER_MANAGEMENT.md)。

### PU-069 · 2026-10-18 · 决策 · 动画生产与运行路线：关键帧 + 程序补间为主，Lottie 保留，AI 视频只借动作

- **决策（按用户要求补记）**：后续新增的日常与情绪动作动画统一采用"清晰 PNG 关键帧 + 程序时序/位移补间"作为生产与运行路线（日常场景动画继续沿用部件贴图 + 程序补间）：① 关键帧先验收颜色、比例、站位、表情，再谈补间与节奏；② 触发式情绪序列固定为"常态帧 N → 情绪关键帧 → 常态帧 N"（PU-060），轻量情绪可直接切换、需要回待机时再补首尾；③ AI 图生视频只用于动作方向参考和倒推运动曲线（起跳/到顶/落地时间、跳幅），不把视频或 GIF 像素当最终素材，GIF 仅作预览；④ 关键帧统一以 `00_front_reference.png` 为身份锚点，校色用整体增益，禁止逐像素强制 H/S。Lottie + ThorVG 已完成最小验证并保留在模拟器，自 2026-10-11 后未再用于日常/情绪动画，固件未引入 ThorVG/Lottie 运行时；是否重新启用未记录，本条目不预设。
- **依据**：LOTTIE.md 记录的手写 JSON 兼容规范与最小验证；PU-058 决策（后续动作动画优先倒推曲线 + 清晰关键帧程序补间）；PU-057/PU-054 实测（AI 逐帧重绘造成色差与形体漂移，逐像素强制 H/S 校色会平涂失真）；PU-060 首尾常态帧；动画序列说明书与动画生产经验沉淀。补记 PU-002 中"尚无统一替代决策记录"的空白，不改写 PU-002 原文。
- **状态**：已确认并记录（2026-10-18 补记）。生产链路仍在模拟器验证：开心/生气已有模拟器预览，全部 8 组关键帧仍待肉眼验收；情绪序列均未进 runtime/固件、未刷机。Lottie 造型精修与嵌入日常行为不再列入待办。
- **相关文件**：[LOTTIE.md](LOTTIE.md)、[动画序列说明书.md](assets/chick_character_design_pack/动画序列说明书.md)、[动画生产经验.md](assets/chick_character_design_pack/happy_keyframes/动画生产经验.md)、[README 决策 6](README.md)、PU-058、PU-060。

### PU-068 · 2026-10-17 · 完善 · 《动画序列说明书》补全通用规则/编号表/三分类/总览

- **变化**：说明书补入身份锚点路径与色板、三类情绪划分（爆发触发/轻量/待机状态）、校色与身体锚点对齐规则、GIF 仅预览规则；补全 E/P/H/F/Z/K 帧命名表；开心目标链编号由 H 改 K，避免与害羞 H1 冲突；新增速览总表。
- **状态**：文档完善；各帧仍为待肉眼验收，未进模拟器/固件。
- **相关文件**：[动画序列说明书.md](assets/chick_character_design_pack/动画序列说明书.md)。

### PU-067 · 2026-10-17 · 新增 · 害怕 2 帧 F1/F2（待肉眼验收，无眼白）

- **变化**：轻量情绪害怕 2 帧：F1 警觉（眉轻皱、抿嘴、微缩）、F2 害怕（抱翅、缩肩、闭合喙不露口腔；首版 F2 张嘴露红腔、眉偏深粗，已重抽）；眼睛照基准纯黑圆、无眼白，害怕不靠睁大加白。整体增益校色完成。
- **状态**：2 帧待肉眼验收；无位移、无视频、未进模拟器/runtime/固件。
- **相关文件**：[fear_keyframes/](assets/chick_character_design_pack/fear_keyframes/)、[动画序列说明书.md](assets/chick_character_design_pack/动画序列说明书.md)。

### PU-066 · 2026-10-17 · 新增 · 害羞单帧 H1（待肉眼验收，眼睛不垂皮）

- **变化**：轻量情绪害羞单帧：黑圆眼照基准不变、淡眉保留、抿嘴、一侧翅贴脸颊、腮红加深偏红；害羞不靠垂眼皮/半眯眼（前两版被画成垂眼皮，已重抽）。整体增益校色完成。
- **状态**：单帧待肉眼验收；无位移、无视频、未进模拟器/runtime/固件。
- **相关文件**：[shy_keyframes/](assets/chick_character_design_pack/shy_keyframes/)、[动画序列说明书.md](assets/chick_character_design_pack/动画序列说明书.md)。

### PU-065 · 2026-10-17 · 新增 · 得意单帧 P1（待肉眼验收，无眼白）

- **变化**：轻量情绪得意单帧：头微抬后仰、闭合喙浅笑、一侧翅轻扬；眼睛改傲慢半眯纯黑斜缝（连高光白点也省略、无任何白色），作专用眼型。整体增益校色完成。
- **状态**：单帧待肉眼验收；无位移、无视频、未进模拟器/runtime/固件。
- **相关文件**：[proud_keyframes/](assets/chick_character_design_pack/proud_keyframes/)、[动画序列说明书.md](assets/chick_character_design_pack/动画序列说明书.md)。

### PU-064 · 2026-10-17 · 新增 · 惊讶 2 帧 E1/E2（待肉眼验收，无眼白修正）

- **变化**：轻量情绪惊讶 2 帧：E1 轻惊讶（眉微抬、小嘴微张、翅轻离）、E2 大吃惊（眉高挑、O 嘴、翅抬起微后缩）。首版 E2 误加白色眼圈，已重抽；情绪靠挑眉+O 嘴+抬翅，眼睛始终照基准纯黑圆、无眼白。整体增益校色完成。
- **状态**：2 帧待肉眼验收；无位移、无视频、未进模拟器/runtime/固件。
- **相关文件**：[surprise_keyframes/](assets/chick_character_design_pack/surprise_keyframes/)、[动画序列说明书.md](assets/chick_character_design_pack/动画序列说明书.md)。

### PU-063 · 2026-10-17 · 新增 · 睡觉站立打盹单帧 Z1（待肉眼验收，未进固件）

- **变化**：决策白天犯困/待机用**站着睡**（双脚贴基线站立、闭眼弧线、闭合喙、翅放松），不做躺卧；躺卧深睡仅在需要独立夜间状态时另做。出 `sleep_keyframes/frame_01_sleeping.png`，整体增益校色完成；Zzz/被褥走 UI，不烤进帧。
- **状态**：单帧待肉眼验收；可配极轻呼吸/眨眼循环，无位移、未进模拟器/固件。
- **相关文件**：[sleep_keyframes/](assets/chick_character_design_pack/sleep_keyframes/)、[动画序列说明书.md](assets/chick_character_design_pack/动画序列说明书.md)。

### PU-062 · 2026-10-17 · 新增 · 悲伤表情 3 张静态关键帧（待肉眼验收，未生成视频/未进固件）

- **变化**：以基准为锚点按路线 A 衍生悲伤 3 帧：S1 难过初起、S2 委屈加深、S3 峰值靠细浅悲眉加大下垂角度+低头+垂眼表达，不把眉加深变粗（首版 S3 眉太深像人，已重抽）；嘴全程闭合小三角喙只轻下撇，不张嘴不哭嘴（首版 S2/S3 嘴张开/下弧太突兀，已重抽）；细悲伤眉只加下垂幅度不加粗，纯黑圆眼珠无眼白，身体等比平涂。序列 `N→S1→S2→S3→N`（PU-060）。整体增益校色完成。
- **状态**：3 帧待肉眼验收；无位移、无 AI 视频、未进模拟器/runtime/固件。
- **相关文件**：[sad_keyframes/](assets/chick_character_design_pack/sad_keyframes/)、[动画序列说明书.md](assets/chick_character_design_pack/动画序列说明书.md)。

### PU-061 · 2026-10-17 · 新增 · 建立《动画序列说明书》，统一各情绪帧角色与序列链

- **变化**：新增 `assets/chick_character_design_pack/动画序列说明书.md`：固化 PU-060 首尾常态帧规则、N/A/S/B 帧命名约定；登记生气完整链（N→A1→A2→A3→S1→S2→A4→N）与开心目标链（N→H1→H2→H3→H4→H5→N，历史版本待重构），预留悲伤等扩展模板。
- **状态**：文档建立；生气待肉眼验收，开心历史版本待按 PU-060 重构。
- **相关文件**：[动画序列说明书.md](assets/chick_character_design_pack/动画序列说明书.md)。

### PU-060 · 2026-10-17 · 决策 · 所有情绪片段首尾统一用常态帧 frame_00_neutral.png

- **决策**：无论生气、开心、悲伤等任何情绪片段，开始帧和结束帧都用同一张定义好的常态帧 `angry_keyframes/graded/frame_00_neutral.png`（保留基准淡眉弧、平嘴、双翅贴身收起、平和）；结构为「常态帧 → 情绪关键帧序列 → 常态帧」，首尾同帧天然闭合。
- **理由**：统一进出场，避免每情绪另拼休息帧/旧底座导致的拼帧跳变（开心 v2 踩过）；常态帧只作首尾公共帧，情绪序列内部不重复插帧。
- **状态**：决策记录，待生气预览验收后按此结构接模拟器；开心历史序列后续如需回归也按此规则对齐。
- **相关文件**：[angry_keyframes/README.md](assets/chick_character_design_pack/angry_keyframes/README.md)、`.user_skills/生成动画/references/pitfalls.md`。

### PU-059 · 2026-10-17 · 新增 · 生气表情关键帧与跺脚序列（待肉眼验收，未生成视频/未进固件）

- **变化**：以 `00_front_reference.png` 为唯一身份锚点，按路线 A 衍生生气序列（纯表情+跺脚，无位移）：A1 起气抿嘴、A2 生气小喊翅微张、A3 大怒大张嘴翅抬起、S1 提脚、S2 踩下、A4 收势中性；另抽 `frame_00_neutral.png` 作全局常态基础帧（保留基准淡眉弧、平嘴、双翅贴身收起、平和，不进生气循环，A4 仅段内收势；首版误删淡眉/翅未收，已按基准重抽）。身体等比、圆胖比例、呆毛、腮红位置不变，扁平平涂无描边无渐变无投影。首版 A2/A3 误加白色眼白、眉毛突然变粗黑浓眉，均已按基准重抽为纯黑圆眼珠无眼白、细眉只变角度。
- **状态**：4 帧已定稿、整体增益校色完成（身体黄→#FDD649，非身体区 0 改动）；补 S1 提脚、S2 踩下两张跺脚关键帧（同帧上下平移只是震动，已弃用）；预览按黄色身体锚点等比缩放整帧（避免整图包围盒缩放导致身体忽大忽小），6 帧硬切循环 GIF（≈3.17s，12fps）待肉眼验收；S2 首版身体被画宽、双翅撑开显大，已重抽为双翅收回贴身、身体比例与其他帧一致、仅双脚踩实微沉。无 AI 视频、未进模拟器/runtime/固件。确认节奏后再接模拟器。
- **相关文件**：[angry_keyframes/](assets/chick_character_design_pack/angry_keyframes/)（4 帧、`_contact_sheet.png`、README）。

### PU-058 · 2026-10-17 · 决策 · 后续动作动画优先"倒推运动曲线+清晰关键帧程序补间"，省 token、避免重绘失真

- **背景**：开心 v2 用 5s 图生视频，本地实测 5.08s 里真正在动的仅约 1s（f36–f46，起跳→到顶→落地），34/61 帧近静止属浪费；AI 逐帧重绘导致身体偏暗、脸型/翅膀漂移，两次像素级校色（强制 H/S、整体增益）都出现失真。AI 单源首尾身体色差仅 (1.8,2.4,1.8)，循环接缝本身很小，之前的跳变来自另拼 F1 休息帧/旧底座。
- **决策（后续动作动画采用）**：先从已确认样片本地倒推运动曲线（起跳点、到顶、落地时间、跳幅、翅膀节拍），不再为补间反复调用图生视频；画面用已验收清晰关键帧，由程序按曲线做垂直位移+帧切换补间，时长压到动作所需（单跳约 1.5s 内）。AI 视频只在需要全新动作灵感时使用，且只借动作不借像素。
- **状态**：决策记录，本轮不重做、不改模拟器；当前 `--happy-demo` 维持现状待肉眼验收，未进 runtime/固件。
- **相关文件**：[动画生产经验.md §四 第12–14条](assets/chick_character_design_pack/happy_keyframes/动画生产经验.md)。

### PU-057 · 2026-10-17 · 调整 · 开心 v2：基准锚点重出关键帧+5s 图生视频，模拟器只循环单一来源序列（待肉眼验收）

- **决策与变化**：按新工作流重做开心——以 `00_front_reference.png` 为唯一身份锚点逐帧衍生六张关键帧（身体等比、只改表情/翅膀小角度），再图生 5 秒单跳循环 mp4，抽 61 帧 480 宽共享调色板 GIF 仅作动作方向预览。模拟器 `--happy-demo` 改为直接从 mp4 抽 12fps→抠近白底与浅灰投影→1px 收边→192 画布（角色高 156、脚 y=179、中心 x=96）→抽稀 6fps/30 帧 ARGB8888，按时间选帧、不再叠加程序位移（避免双跳）。
- **决策（用户确认）**：① GIF 只当预览参照，定稿走清晰 PNG，任何环节不回读 GIF 当素材；② 进入与 800ms 空档只停序列自身首帧，不另拼基准 F1、不回旧程序化底座（不同来源色差会产生切换跳变）；③ 跳幅按视频自然幅度保留，不再为安全边距压跳；④ 仅改模拟器，不动 `firmware/`。
- **修正**：抽帧归一化腾空偏移符号写反导致到顶帧被下压出底边，已修正为 `y=179+相对偏移(负值)-帧高`；30 描述符齐全、帧间有变化、日志无 panic。
- **状态**：已在 `--happy-demo` 模拟器循环（待人工肉眼验收），未进 `runtime/`、未进固件、未刷机；序列为 AI 重绘视频帧，身体黄已按帧均值整体增益校到 #FDD649（保留明暗渐变，未用逐像素强制 H/S——该法会平涂溢色失真，已弃用）；翅膀大小、脸型仍是 AI 重绘版，定稿需回清晰 PNG。
- **相关文件**：`happy_keyframes/v2_strict/`（六帧、`happy_5s.mp4`、`happy_preview_v2.gif`、README、`color_shape_compare.png`、`seq_extract_qa.png`）、[经验沉淀](assets/chick_character_design_pack/happy_keyframes/动画生产经验.md)、[工作台](lvgl-simulator/PREVIEW_WORKSPACE.md)、`lvgl-simulator/src/pet.c`、`lvgl-simulator/src/pet_happy_seq.c`、`lvgl-simulator/tools/prepare_happy_seq_v2.py`。

### PU-056 · 2026-10-17 · 决策 · 开心改用图生视频自动补间出顺滑循环 GIF（方向预览待验收）

- **决策与变化**：关键帧硬切缺中间姿态、观感跳，用户要求"直接生成完整 GIF、不过度发挥、先把基础动作做好且能在固件还原"。改用图生视频（seedance 2.0 fast，5s、1:1）以金黄站立帧为首帧自动补间，转 12fps 永久循环 GIF；动作只保留"笑→垂直单跳到顶→落下回位"，身体全程等比不变形、无二次弹跳、不加粒子/光效/道具/文字/新场景，刻意保持可由程序用垂直位移+表情变化在固件复现。
- **帧率认知**：流畅取决于相邻帧补间与播放帧率，不是凑 24 帧；卡通小角色 12fps 一拍二即可，24fps 为电影标准、手表小屏无需，且翻倍体积。
- **状态**：方向预览（待肉眼验收），未进 `runtime/`、未进固件、未刷机。产物 `happy_keyframes/ai_happy_loop.gif`（61 帧/480）与原始 5s 视频短链；关键帧方案（PU-055）保留，后续以验收结果决定走补间还是回关键帧。
- **相关文件**：[开心帧表](assets/chick_character_design_pack/happy_keyframes/README.md)、`happy_keyframes/ai_happy_loop.gif`。

### PU-055 · 2026-10-17 · 调整 · 开心去第二次小弹跳、身体全程等比不变形（待验收）

- **决策与变化**：用户明确"跳起下降后去掉小弹跳、整个过程不需要变形"。① demo 时间线删除 F5 小跳帧（slot 4）与落地后 −9px echo，只保留一次主跳到顶（−22px）→ 落下 → 复位，流程 F1 准备 0–150 / F2 蹬地 150–250 / F3 到顶 250–700 / F4 落地 700–950 / F6 复位 950–1600；② 六帧宽高比全部拉齐到 0.88（F1 宽扁/F2 瘦长/F4 扁宽/F6 原瘦长 0.764 一并收宽，F3/F5 本已圆润），192 宽度统一 129–131、体积一致，高度差只靠程序垂直位移，不再拉长/压扁凑。修正初版把 F6 当瘦长基准保留导致的循环 F6→F1 整体大一圈。
- **范围**：仅 `--happy-demo` 模拟器预览分支（`happy_frame_for_t`、demo hop 曲线、素材比例）；非 demo 程序化固件分支的 squash/双跳未改，未改 `firmware/`、未进 `runtime/`、未刷机。F5 文件保留但 demo 不再引用。
- **状态**：已在模拟器循环（待人工肉眼验收）；帧日志确认序列 0→1→2→3→5、无 frame 4。
- **相关文件**：[开心帧表](assets/chick_character_design_pack/happy_keyframes/README.md)、[工作台](lvgl-simulator/PREVIEW_WORKSPACE.md)、`lvgl-simulator/src/pet.c`、`lvgl-simulator/src/pet_happy_frames.c`。

### PU-054 · 2026-10-17 · 调整 · 开心六帧金黄统一、F2/F4 形变收敛，修复 AI 帧被旧身体遮挡（待验收）

- **色调统一（向母版饱和金黄靠）**：用户反馈六帧色调不统一、有偏白帧。量化定位 F2/F6 偏奶白（身体黄饱和仅 0.61–0.68，母版 0.783）；本地 HSV 把六帧身体黄饱和拉齐到 0.75–0.76、色相微调到母版 47°，只动身体黄，腮红/嘴/脚/眼/背景未改。
- **姿态收敛**：用户反馈跳起拉伸（F2）和落地触底形变（F4）偏大。F2 宽高比 0.654→0.811（拉宽略压短，保留抬翅动势），F4 1.077→0.930（收窄抬高，保留轻压缓冲）；F1/F3/F5/F6 未改。
- **显示修复（模拟器）**：AI 帧最初贴在旧身体 `s_pet.img`，被旧身体/眼层覆盖导致画面停在圆眼底座、看似"关键帧没出来"；改为与旧身体平级的独立图层 `s_demo_img`，demo 播放时隐藏整个旧身体，空档切回底座。
- **状态**：已在 `--happy-demo` 模拟器预览（待人工肉眼验收），未改 `firmware/`、未进 `runtime/`、未刷机。原始 v1 六帧备份于 `happy_keyframes/_original_v1_backup/`。本地数学拉平/几何收敛，非 AI 重绘；硬切无补间、空档 800ms 回旧底座与金黄帧有色差，均待后续处理。
- **相关文件**：[开心帧表](assets/chick_character_design_pack/happy_keyframes/README.md)、[模拟器工作台](lvgl-simulator/PREVIEW_WORKSPACE.md)、`lvgl-simulator/src/pet.c`、`lvgl-simulator/src/pet_happy_frames.c`。

### PU-053 · 2026-10-17 · 决策 · 模拟器动作预览工作区（先开心，待开发）

- **决策与变化**：不把动画直接塞进正式固件，改为在 PC 模拟器 `lvgl-simulator/` 内逐条动作观看程序补间效果并反复调整；只改模拟器、不动 `firmware/`。先做开心：约定 `--happy-demo` 自动循环播放现有 1600ms 开心、跳过日常推进与 2500ms 冷却，后续按 `--walk-demo`/`--idle-demo` 同约定逐条扩展。补间复用现有 `happy_progress_cb` smoothstep，预览阶段不接 AI 位图帧。
- **状态**：`--happy-demo` 已在模拟器实现并接入 AI 开心六帧（待人工肉眼验收），未改 `firmware/`。进入即冻结日常阶段/走路/自发眨眼/轻叫；六帧姿态按时间点硬切（蹲→伸展→腾空→落地压缩→小跳→复位），只叠加垂直小跳位移、不重复压扁，800ms 空档回站立底座、绕过冷却。姿态间为硬切（位图无法自动补间），流畅度后续靠加中间帧或淡入解决。其余动作开关（`--walk-demo`/`--idle-demo`）按同约定待做。
- **素材**：六帧已抠白底、缩 192、居中贴基线，生成 `lvgl-simulator/src/pet_happy_frames.c`（预览专用，非定稿、未进 runtime、未进固件）。
- **相关文件**：[模拟器动作预览工作台](lvgl-simulator/PREVIEW_WORKSPACE.md)、`lvgl-simulator/src/main.c`、`lvgl-simulator/src/pet.c`、`lvgl-simulator/src/pet.h`。

### PU-052 · 2026-10-17 · 决策 · 开心回应 AI 关键帧方向与素材规范（草版待验收）

- **决策与变化**：为现有程序化开心回应（`pet_play_happy_once`，1600ms 单条时间线）建立 AI 关键帧方向参考，先出 6 个手绘关键姿势（F1 蓄力下蹲 100ms / F2 蹬地伸展 180ms / F3 主跳最高 380ms / F4 落地压缩 760ms / F5 小跳 1030ms / F6 复位 1460–1600ms），中间补间仍由程序 smoothstep 插值，不逐帧 AI 绘制。笑眼 F2–F5 连贯、F6 收回圆眼。
- **素材规范决策**：定稿整身帧沿用 192×192 RGBA（与 walk/daily/states 一致），不放大画布；水平居中、脚底贴基准线、头顶留约 25px（对应主跳 −22px）；跳跃高低差靠程序位移、等体积压缩，不靠缩放凑高低；设计源稿（2048 白底）与运行打包帧两层目录分离，一动作一夹、`frame_XX_描述.png` 编号、夹内配帧表 README。
- **状态**：设计草版（待视觉验收）。六帧为 2048 RGB 白底、未抠透明、未缩放、未进 `runtime/`、未接入固件、未刷机；临时预览 GIF 仅看动作顺序与表情。动作方向与规范经用户确认后再抠图缩放定稿。
- **相关文件**：[开心帧表](assets/chick_character_design_pack/happy_keyframes/README.md)、[关键帧素材规范](assets/chick_character_design_pack/关键帧素材规范.md)、现有程序化实现 `firmware/main/pet.c` `happy_progress_cb`。

### PU-051 · 2026-10-16 · 决策 · 固件管理规范与存量整理

- **变化与依据**：按用户要求建立固件管理规范并整理存量：命名统一为 `pet_watch_<类型>_<版本>_<YYYYMMDD>_<标识>.bin`（full/app/nvs/sys 四类，分区快照不带版本）；`firmware/backup/` 28 个备份全部按规范重命名，改名前后 SHA256 逐一校验一致（不改变任何字节）；新建权威台账 `firmware/MANIFEST.md`（旧名↔新名、SHA256、变更说明、验收状态）与 `firmware/release/v1.0.0/`（最新验收版睡眠 v1 + SHA256SUMS）；规范写入 FIRMWARE.md §8，`.gitignore` 增加 `/firmware/release/`。
- **版本指派**：按时间线为存量镜像指派语义版本：出厂 v0.0.0 → Wi-Fi/时钟 v0.2.x → 电源 v0.3.x → 网络/休眠/诊断 v0.4.x → **最新验收版 v1.0.0（睡眠 v1，PU-044）**。后续发版按该体系递增并与 PU 编号挂钩。
- **状态**：已实施（存量重命名+台账+release 完成；未刷机、未影响设备）。
- **相关文件**：[固件台账](firmware/MANIFEST.md)、[管理规范](FIRMWARE.md#8-固件管理规范2026-10-16)、`firmware/release/v1.0.0/`、`firmware/backup/`。

### PU-050 · 2026-10-15 · 发布 · mac 固件刷新工具 v0.5.0 安装包

- **变化与依据**：固件刷新工具（应用名“宠物手表”，旧名“小鸡设备中心”，bundle id `local.chick.devicecenter`，arm64）最新版 v0.5.0 (build 52) 已安装到 `/Applications/小鸡设备中心.app`（替换旧 v0.1.2），并产出可分发安装包 `宠物手表-v0.5.0.dmg`（22M，含拖入 Applications 快捷方式）随仓库发布。
- **状态**：已交付；dmg 挂载验证通过。应用为本地签名（未公证），分发到其他 Mac 首开如提示无法验证开发者，右键打开或 `xattr -dr com.apple.quarantine` 解除隔离。
- **相关文件**：`宠物手表-v0.5.0.dmg`。

### PU-049 · 2026-10-15 · 调整 · 开心起跳蓄力与落地缓冲

- **问题与变化**：用户反馈“干拔弹跳”，此前只有位移，缺少身体发力。本次用同一开心时间线加入脚底枢轴(96,170)的轻微横向展开/纵向压缩：100ms蓄力（264/246）、180ms蹬地伸展（250/264）、380ms主跳最高22px、760ms落地压缩（265/246），随后9px小跳和逐渐复位。相邻关键姿态平滑插值；笑眼与1600ms总长沿用。
- **恢复与范围**：临时形变在pet父层，眼嘴/身体一起变化，img原呼吸保留；完成、睡眠、切换状态及固件隐藏取消时恢复父层X/Y比例256与跳跃位移0。无新增图片或计时器。替代PU-046的仅位移弹跳曲线。
- **状态**：已实现（待视觉验收）；模拟器构建、蓄力/伸展/复位及12日常阶段交互回归通过，固件源码宿主编译通过；完整触摸矩形含形变的参考圆角检查见本次交付。未刷机，连续自然感及真机性能待验收。
- **相关文件**：`lvgl-simulator/src/pet.c`、`firmware/main/pet.c`、`lvgl-simulator/tools/verify_happy_animation.c`、[动作说明](lvgl-simulator/DAILY_ANIMATION.md)。

### PU-048 · 2026-10-15 · 修复 · 开心回应缺少可辨识表情

- **问题与变化**：用户实际观看反馈“还是弹跳，没有看到开心”。此前实现只有开头短眨眼和跳跃，时间线重构未补足表情，本次新增150–1400ms持续的上拱笑眼，复用局部眼部覆盖与LVGL线条，区别于睡眠下弯闭眼；落地仍保持笑眼，结束恢复原眼部状态。保留统一一次性时间线、两次跳跃、原待机恢复与冷却，不生成新图片。
- **状态**：已实现（待视觉验收）；模拟器构建与开心表情/12阶段恢复回归、固件源码宿主编译检查见本次交付。未刷机，开心辨识度和连续自然感待用户观看确认。
- **相关文件**：`lvgl-simulator/src/pet.c`、`firmware/main/pet.c`、`lvgl-simulator/tools/verify_happy_animation.c`、[动作说明](lvgl-simulator/DAILY_ANIMATION.md)。

### PU-047 · 2026-10-15 · 调整 · 点击统一由完整开心时间线控制

- **决策与变化**：按用户确认，取消独立“点击弹跳”的控制方式，点击只派发完整开心回应；开心本身保留眨眼、主跳、小跳和收尾。检查时已无第二个旧点击入口，本次将日常timer驱动改为单条1600ms LVGL时间线，日常timer在期间让出控制权；完成或取消只清理这条时间线并归零，不删除呼吸动画。替代PU-046中的开心逐帧驱动方式，2500ms触发间隔沿用。
- **状态**：已实现（待验收）；模拟器构建、固件源码宿主编译及交互回归见本次交付。未刷机，连续视觉自然感待验收。
- **相关文件**：`lvgl-simulator/src/pet.c`、`firmware/main/pet.c`、`lvgl-simulator/tools/verify_happy_animation.c`、[动作说明](lvgl-simulator/DAILY_ANIMATION.md)。

### PU-046 · 2026-10-15 · 功能 · 点击小鸡开心回应 V0

- **变化与依据**：按用户要求，点击角色播放一次1600ms回应：150ms局部眨眼、650ms主弹跳（22px）、400ms小弹跳（9px）、400ms安静收尾；不新增图片、不接入喂食或数值系统，不增加常驻HAPPY状态。替代旧点击循环弹跳/强制正面扇翅/重新进入阶段行为。
- **交互与恢复**：播放期间忽略连点，成功触发间隔至少2500ms；复用当前姿态和已有呼吸循环，暂停日常与随机眼嘴推进，结束补偿时间并继续原阶段；睡眠或显式切换状态取消并归零。固件隐藏页面取消动作、释放CPU需求；睡眠不响应点击。可复用接口`pet_play_happy_once()`返回是否成功触发。
- **状态**：已实现（待验收），模拟器构建及12阶段/冷却/恢复/饥饿/睡眠取消/完整触摸矩形参考圆角安全区检查通过；固件源码宿主编译检查通过。未进行本次ESP-IDF完整发布构建、未烧录；连续视觉自然感与真机功能待验收。
- **相关文件**：`lvgl-simulator/src/pet.c/.h`、`firmware/main/pet.c/.h`、`lvgl-simulator/tools/verify_happy_animation.c`、[动作说明](lvgl-simulator/DAILY_ANIMATION.md)。

### PU-045 · 2026-10-15 · 演示 · 模拟器循环入睡与醒来

- **变化与依据**：用户要求直接循环播放以观看效果。--sleep-demo持续重复清醒约3秒、入睡、睡眠保持5秒、醒来；根据实际睡眠阶段推进，默认启动与真机作息不变。
- **状态**：模拟器演示已实现；构建和原生启动检查见本次交付，视觉自然感待用户观看。
- **相关文件**：`lvgl-simulator/src/main.c`、`lvgl-simulator/DAILY_ANIMATION.md`。

### PU-044 · 2026-10-15 · 发布 · 睡眠v1与已有优化合并刷入

- **变化与依据**：用户明确要求刷固件，并把之前优化一起刷入。同步模拟器最新克制Y轴呼吸、独立弹跳父层、眨眼保护及睡眠三阶段到真机；保留时钟/日期/电量、Wi-Fi开关/退避/离线15分钟策略、联网校时、后台记录、80–240MHz与屏幕休眠等当前固件已有功能。未绑定自动作息，三睡眠阶段不响应点击。
- **手动验证入口**：USB命令PET_SLEEP/PET_WAKE/PET_SLEEP_STATUS，复用原时钟1秒计时器，无新增后台任务；当前USB为副控制台，修复初次验证发现的stdin走UART0导致命令未收到问题。设置页内拒绝睡眠命令，返回宠物后可操作。
- **省电与内存**：头部缓冲放PSRAM；局部像素处理期间通过pet_sleep CPU需求客户端获取/释放；隐藏页面暂停普通呼吸、睡眠呼吸、头部下垂及四个动画计时器，返回补偿时间，仅恢复当前阶段所需系统。
- **验证状态**：已编译、已应用分区刷入、写入哈希与启动检查通过；设备MAC与32MB Flash核对、当前稳定应用备份digest匹配、最新配置另备份。129项素材实际压缩与逐项无损验证；固件4044896字节、10MiB应用分区剩6440864字节。原始/压缩版108帧一致、12日常阶段进入、步态/呆毛与电源策略回归、隐藏ENTER/LOOP/EXIT各10秒暂停恢复通过。真机显示/8MB PSRAM/RTC/电源/资源初始化正常，USB状态确认SLEEP_LOOP与醒后SLEEP_NONE，无panic或反复重启（本次25秒观察）；触摸与连续视觉自然感待用户验收。
- **相关文件**：`firmware/main/pet.c/.h`、`firmware/main/watch_clock.c`、[睡眠说明](firmware/SLEEP_V1.md)、`firmware/backup/sleep_v1_release_20261014.json`。配置备份不公开。

### PU-043 · 2026-10-14 · 功能 · 小鸡睡眠v1模拟器

- **变化与依据**：按用户要求新增SLEEP_ENTER/SLEEP_LOOP/SLEEP_EXIT和手动睡眠/醒来接口。窝坐入睡1.8秒，行走先落脚、转正并窝下；闭眼后2px局部头部下垂，睡眠只保留4.4秒、256↔254的轻微Y轴呼吸。醒来1.4秒，先闭眼回窝坐、回正再睁眼，延后随机行为。三阶段忽略点击，普通状态不能跳过睡眠流程；未接自动作息。
- **素材与冲突**：原睡眠图为站立张嘴抬翅姿态，改复用其闭眼部分与窝坐身体合成静止睡眠图，不新增绘制素材；修复关闭清醒状态后嘴部补绘停止、遮罩露出背景的问题。
- **状态**：模拟器已实现（待用户视觉验收）。编译与108帧真实LVGL渲染、12阶段进入、左右落脚、饥饿兼容、排队醒来、睡眠互斥及醒后恢复检查通过；原10,000步态采样和呆毛回归通过。未同步真机源码、未刷机。
- **相关文件**：`lvgl-simulator/src/pet.c/.h`、`lvgl-simulator/src/main.c`、`lvgl-simulator/tools/verify_sleep_animation.c`、[动画说明](lvgl-simulator/DAILY_ANIMATION.md)。

### PU-042 · 2026-10-14 · 调整 · 呼吸小幅增强

- **变化与依据**：用户确认PU-041效果接近预期，希望稍明显；仅img.scale_y 256↔253改为256↔252，pet.translate_y继续0、周期3200ms与枢轴(96,170)沿用，保留全屏弹跳层防裁切与安静状态不重启周期。
- **状态**：模拟器已实现（待用户视觉确认），编译与参数/状态/左右裁切回归检查，重启演示；真机尚未同步，未刷机。
- **相关文件**：`lvgl-simulator/src/pet.c`、[动画说明](lvgl-simulator/DAILY_ANIMATION.md)。

### PU-041 · 2026-10-14 · 修复 · 走路裁切与呼吸跳变

- **问题与变化**：用户截图确认走路时角色被直线裁切，反馈收缩后弹一下。PU-040新增192×192弹跳父层限制子对象绘制范围，改为全屏透明jump层、宠物原位置保留；单纯overflow不足，已用真实渲染核对。呼吸按用户减弱顺序改为img.scale_y 256↔253、pet.translate_y固定0，消除整数0/1px切换；安静状态及开心点击已有动画时保持原周期，不先复位重启。周期3200ms、枢轴(96,170)、X固定256。
- **验证**：构建通过，30秒LVGL模拟时间状态/渲染检查通过；左右极限位置与旧192父层对照各恢复1945像素，画面角色轮廓完整。WALK/SLEEP复位、HUNGRY/HAPPY开启及弹跳属性独立继续通过。修正版模拟器已重启；连续视觉自然感待用户确认，不声称已人工看懂实时动画。真机未改。
- **相关文件**：`lvgl-simulator/src/pet.c`、[动画说明](lvgl-simulator/DAILY_ANIMATION.md)。

### PU-040 · 2026-10-14 · 功能 · 克制Y轴呼吸替代旧试验

- **变化与依据**：按用户明确方案img仅Y轴256→252→256、pet.translate_y 0→1→0px，枢轴(96,170)，半程1600ms、ease_in_out无限循环。替代PU-034至039；删除胸腹分层/形变、旧缓冲及呼吸驱动呆毛周期，胸毛已去掉，不再全身等比放大。
- **状态与冲突**：REST/STAND/PAUSE开启，走路/起坐/转向暂停复位；HUNGRY与点击HAPPY开启，SLEEP暂停。新增jump父容器只负责开心弹跳，pet只负责呼吸Y偏移与原走路X偏移，img负责Y压缩与原走路旋转。嘴部补绘保留pet绘制并同步img Y压缩/枢轴，修复遮罩吞掉嘴部问题。
- **验证**：构建通过；真实LVGL模拟时间30秒运行/渲染检查通过，端点252/256与0/1、X固定256、WALK/SLEEP取消复位、HUNGRY/HAPPY开启、弹跳独立。81帧端点画面眼嘴完整。原生模拟器已启动，仅现有调试检查及重复链接库警告，无新增错误。工具无法持续读取原生窗口，机械重复与自然感待用户视觉验收，未把模拟时间检查当作人工观看。未改真机。
- **相关文件**：`lvgl-simulator/src/pet.c`、[动画说明](lvgl-simulator/DAILY_ANIMATION.md)。

### PU-039 · 2026-10-14 · 调整 · 加大分离胸腹起伏

- **变化与依据**：用户反馈PU-038仍不明显，分离胸腹局部水平比例调整为100→112%、上提最多3px，保留头脸/脚固定、整体100%及3.2秒周期；仍仅正面窝坐演示。
- **状态**：已实现（待用户视觉验收）。重新编译、渲染检查与模拟器启动核对；未修改真机固件。
- **相关文件**：`lvgl-simulator/src/pet.c`、[动画说明](lvgl-simulator/DAILY_ANIMATION.md)。

### PU-038 · 2026-10-14 · 原型 · 还原胸毛并尝试分离胸腹

- **变化与依据**：用户要求还原去掉胸毛并尝试分离式；移除PU-037浅黄色胸毛，保留原画，运行时将胸腹像素层与头脸/翅膀/脚前景分开采样合成。正面窝坐吸气时局部水平比例最高106.5%、局部上提最高1.5px，脚底附近归零，头部连接10px渐变重叠；整体比例100%，半程1600ms。
- **状态**：模拟器原型已实现（待用户视觉验收）。构建及81帧LVGL渲染确认外轮廓alpha变化、头脸区域逐字节不变、实心橙色脚像素不变、走路停呼吸。先只启用正面窝坐，转头/开心/扇翅暂停，站立/饥饿及侧面尚未扩展；程序分层遮罩不是手工精修素材，需检查连接及透明脚边，不声称完成全姿态验收。模拟器启动只有原有调试检查警告，未修改真机。
- **相关文件**：`lvgl-simulator/src/pet.c`、[动画说明](lvgl-simulator/DAILY_ANIMATION.md)。

### PU-037 · 2026-10-14 · 演示 · 扁平浅黄色胸毛呼吸

- **变化与依据**：用户选定胸口浅黄色毛区并要求试效果；替代PU-035/036内部形变，新增纯色#FFF09A胸毛叠加层，不改变原身体/头脸/脚。胸毛宽44→50px、高约16→19px、上提最多1.5px，半程1600ms。先显示正面双眼姿态，转头/侧面及睡眠隐藏，走路/开心暂停呼吸；侧面素材尚未扩展。
- **状态**：模拟器演示已实现（待用户视觉验收）。构建通过，含日常计时器的81帧LVGL渲染确认胸毛面积476→638像素，走路暂停、睡眠隐藏、整体100%检查通过。运行仅现有调试警告；原生窗口工具无法识别程序，视觉核对使用离屏画面。未改或烧录真机固件。
- **相关文件**：`lvgl-simulator/src/pet.c`、[动画说明](lvgl-simulator/DAILY_ANIMATION.md)。

### PU-036 · 2026-10-14 · 调整 · 增强胸腹呼吸可见程度

- **变化与依据**：用户反馈PU-035起伏不明显，局部位移提高至原来的3倍，胸腹最大上抬3px，两侧舒展同步提高；保持原局部范围、头脸及脚像素保护、整体100%比例与3.2秒周期。
- **状态**：已实现（待用户视觉验收）；重新编译并启动模拟器演示，未修改真机固件。
- **相关文件**：`lvgl-simulator/src/pet.c`、[动画说明](lvgl-simulator/DAILY_ANIMATION.md)。

### PU-035 · 2026-10-14 · 功能 · 胸腹局部呼吸替代整体缩放

- **变化与依据**：用户指出整体放大不自然，确认局部胸腹起伏方案；替代PU-034的全身缩放。固定整体100%比例及头脸/翅根/脚像素，胸腹局部最多上抬1px、轻微向两侧舒展，边界柔和归零；半程1600ms、ease_in_out循环。安静状态与饥饿启用，走路/过渡/睡眠/开心暂停，转头或扇翅时收回并平滑恢复。
- **状态**：已实现（待用户视觉验收）。构建成功；81帧真实LVGL离屏渲染确认胸腹变化、区域外像素不变、容器100%、走路/睡眠/转头抑制和饥饿恢复检查通过。仅现有重复库及调试检查警告；模拟器重启演示。原生窗口工具无法识别独立程序，视觉核对采用离屏画面，未修改或刷写真机。
- **相关文件**：`lvgl-simulator/src/pet.c`、[动画说明](lvgl-simulator/DAILY_ANIMATION.md)。


### PU-034 · 2026-10-14 · 功能 · 模拟器轻微呼吸

- **变化与依据**：按用户要求宠物容器缩放256→264（100%→103.125%），去程/回程各1600ms，ease_in_out无限循环，锚点(96,170)，与开心弹跳位移独立。安静窝坐/站立/停留、开心和饥饿启用；走路、起坐、转向过渡及睡眠取消并恢复原尺寸。替代安静状态不缩放的旧规则。
- **状态**：已实现（待用户视觉验收）。模拟器构建通过；实际LVGL离屏渲染确认缩放端点、走路/过渡/睡眠取消和饥饿恢复；画面对照确认身体轻微变宽变高、脸部附着。初次接入换帧意外取消动画已修正并重启。运行日志仅现有调试检查警告，链接有重复库警告，无新增错误。原生窗口读取工具无法识别独立程序，视觉核对采用离屏画面；未修改或烧录真机固件。
- **相关文件**：`lvgl-simulator/src/pet.c`、[动画说明](lvgl-simulator/DAILY_ANIMATION.md)。


### PU-033 · 2026-10-14 · 诊断 · 闲置外设只读快照

- **变化与依据**：用户选择核对运动传感器、音频芯片与功放真实状态。现有固件无寄存器导出接口，新增开机/首次黑屏各一次的只读快照，读取QMI8658身份与控制寄存器、ES8311/ES7210身份或电源控制寄存器、GPIO46配置；不初始化传感器/音频、不写外设配置，不轮询IRQ/FIFO状态。编译选项WATCH_IDLE_DIAGNOSTICS可关闭。
- **状态**：已实现（待验收）。单字节寄存器地址读取、最多两次、重复调用及缺失设备/读取失败/句柄清理模拟通过，压缩构建4039984字节（分区剩6445776字节），129项素材与三项BSP补丁核对通过；当前屏幕休眠版备份匹配，配置已另备份，已应用刷写及哈希通过，启动与首次黑屏快照均取得且一致；QMI采样关闭但未设powerDown位，ES7210未采用完整stop，ES8311已有多项关断设置，功放控制脚实读低电平。未写外设配置，待机优化和耗电收益尚未实施/测量。见[真实快照报告](docs/reference/peripheral-state-snapshot-20261014.md)。
- **相关文件**：`firmware/main/watch_idle_diag.c/.h`、`firmware/tests/idle_diag/`、[电源管理](firmware/POWER_MANAGEMENT.md)。

### PU-032 · 2026-10-14 · 功能 · 黑屏进入CO5300屏幕睡眠

- **变化与依据**：用户要求实施屏幕真正休眠与恢复。保留原15秒宠物转时钟、60秒时钟转黑屏规则，黑屏在零亮度下关显示、发送SLPIN并暂停屏幕刷新；电源键/BOOT恢复SLPOUT、显示与刷新，完整重绘后恢复目标亮度。RTC走时、CPU轻睡眠、Wi-Fi策略和充电参数沿用，触摸芯片没有断电或新增触摸唤醒。
- **时序依据**：已保存微雪CO5300 V0.01手册，仅审阅pp143～146、155～158等相关章节；睡眠进入/退出各等待120ms，命令失败等待后尝试恢复，不宣称已测面板电流。新增BSP借用句柄补丁保留既有DMA/竖屏补丁。
- **状态**：已实现（待验收）。真实LVGL刷新暂停/恢复、QSPI命令顺序、延时、重复调用及进入/退出失败恢复测试通过，既有设置和电源回归通过。正式压缩构建4036464字节（分区剩6449296字节）、129资源/实际宏和三项BSP补丁核对通过；原退避版备份匹配且配置另备份，已应用刷写与哈希通过，启动确认显示/8MB PSRAM/RTC/电源与记录正常，无panic或反复重启（本次观察）；运行62.114秒记录DISPOFF/SLPIN complete和刷新暂停，历史记录兼容导出通过，2026-10-14用户确认电源键能正常恢复小鸡、亮度正常且无花屏；用户进一步确认休眠后BOOT进入设置、触摸及返回小鸡均正常；两条按键恢复路径已确认，长时间重复循环及电池供电唤醒仍待验收。节电量未测。
- **相关文件**：[屏幕休眠](firmware/SCREEN_SLEEP.md)、`firmware/main/watch_panel.c/.h`、`firmware/main/watch_clock.c`、`firmware/patches/panel_handle_access.patch`、`firmware/tests/panel/`。

### PU-031 · 2026-10-14 · 硬件信息 · 用户确认电池标称规格

- **变化与依据**：用户补充并明确容量单位，当前安装聚合物锂电池标称3.7V、400mAh，402728、PH1.25 2P公头、25mm线长。后续功耗估算可引用此标称容量；此前容量未知的记录保留为当时状态。
- **状态**：用户已确认规格，非容量实测；未调整充电参数，未验证接口极性、内阻或老化情况。
- **相关文件**：[硬件记录](HARDWARE.md)、[电源管理](firmware/POWER_MANAGEMENT.md)。

### PU-030 · 2026-10-14 · 功能 · 无网络时逐步延长重连等待

- **变化与依据**：用户要求实现重连退避。连续失败后每轮结束等待30秒、1分钟、2分钟、最长5分钟；手动选网/重新开启立即处理，成功联网或手动重新连接重置阶梯。保留每轮最多两次尝试、15分钟自动关闭配置及后台联网需求保护，不改变开关默认状态。
- **状态**：已实现（待验收）。阶梯/上限/时间边界/重置及独立关闭计时模拟通过，电源需求保护回归通过；压缩构建4035376字节、129项资源及实际宏/BSP补丁核对通过；原开关版应用备份匹配，配置和记录已备份；仅应用刷入、压缩传输及哈希通过。启动确认显示/8MB PSRAM/RTC/电源和记录初始化、历史导出正常，无panic或反复重启（本次观察）。真机失败日志依次在8.835/45.657/112.480秒安排30/60/120秒等待；连接本身约6.8秒不计入等待。5分钟上限与重置模拟通过，真机长阶梯、手动恢复和节电收益待验收。
- **相关文件**：`firmware/main/watch_wifi.c`、`firmware/main/watch_wifi_policy.h`、[Wi-Fi说明](firmware/WIFI_SETTINGS.md)、[电源管理](firmware/POWER_MANAGEMENT.md)、`firmware/tests/battery_log/offline_policy.c`。

### PU-029 · 2026-10-14 · 界面调整 · 网络状态使用明确开关

- **变化与依据**：用户反馈两个操作按钮难区分当前状态，要求与桌面时钟一致。Wi-Fi及“离线15分钟关闭”改为滑动开关样式，旁列“已开启/已关闭”；自动关闭原因独立展示。保留15分钟阈值和设置保存行为，缩短可滚动网络列表给固定开关让位。
- **状态**：已实现（待验收），交互与保存失败/状态回显、完整触摸边界及圆角遮罩检查通过，压缩编译4035088字节（分区剩6450672字节），实际129项压缩资源和BSP补丁核对通过；匹配原应用备份、最新NVS及测试CSV已保存；仅应用刷写与哈希通过，启动确认显示/8MB PSRAM/RTC/电源管理和记录初始化，无panic或反复重启（本次观察），历史记录再次导出通过。离线超时行为已有独立真机证据；手动恢复及新开关真机触摸待验收。
- **相关文件**：`firmware/main/watch_settings.c`、[Wi-Fi说明](firmware/WIFI_SETTINGS.md)、[统一规范](docs/design/watch-ui-ux-guidelines.md)。

### PU-028 · 2026-10-14 · 决策 · 保留离线15分钟自动关闭Wi-Fi

- **选择与依据**：用户提出5分钟后明确取消，保留PU-027的15分钟策略。已撤回本次阈值、界面和技术文档调整；本次未刷入固件。原有配置开关及默认关闭规则保持。
- **状态**：已确认；设备仍为15分钟版。5分钟版未完成编译、未刷入，未做真实超时或续航测试。
- **相关文件**：`firmware/main/watch_wifi_policy.h`、[Wi-Fi说明](firmware/WIFI_SETTINGS.md)。

### PU-027 · 2026-10-14 · 功能与诊断 · 可选离线15分钟自动关闭Wi-Fi

- **变化**：网络页增加“离线15分钟关闭”按钮，点击切换并保存；默认关闭，沿用Wi-Fi保持开启策略。启用后，连续离线约15分钟、无应用联网需求时关闭Wi-Fi，区分“离线超时，已关闭”与手动关闭；在网络页手动开启恢复。成功联网或处理开关后重新计时，不因亮屏自动开启。不改变充电设置或外设供电。
- **依据**：用户说明白天外出无家庭Wi-Fi，日志显示大量无IP样本；现有工作线程失败后等待30秒再启动最多两次连接。用户授权实现按需超时关闭，保留配置取舍，不承诺未经对照的节电幅度。
- **诊断**：新增区间连接尝试次数与轻睡眠路径计时比例；开启IDF PM诊断，USB导出附带锁和成功/拒绝睡眠计数。路径计时包含调用开销及拒绝，不能直接冒充精确睡眠占比；第一条/旧记录标为未知。
- **状态**：已实现（待验收）。压缩编译4034880字节、129项素材验证及BSP补丁检查通过；15分钟边界、开关/联网条件、后台联网保护与现有UI模拟通过，圆角遮罩和控件边界通过，保存失败提示/自动关闭状态预览通过。稳定备份与设备匹配，全天CSV及NVS已保存。仅应用刷写与哈希校验通过，用户确认正常显示；2026-10-14正常拔插后日志恢复，显示/8MB PSRAM/RTC/省电与记录初始化正常；旧记录兼容导出及新增13列输出通过，PM锁/模式/成功与拒绝睡眠计数可读，USB锁阻止睡眠符合预期，无panic或反复重启（本次观察）。2026-10-14真机离线超时已确认：用户观察“离线超时，已关闭”，214条记录导出中同一启动15:02仍开、18:02已关，区间内每3分钟约10次连接尝试随后停止；真实手动恢复及节电对照待验收。
- **相关文件**：[Wi-Fi说明](firmware/WIFI_SETTINGS.md)、[电源管理](firmware/POWER_MANAGEMENT.md)、[后台记录](firmware/BATTERY_LOG.md)、`firmware/main/watch_wifi_policy.h`、`firmware/main/watch_wifi.c`、`firmware/main/watch_settings.c`。

### PU-026 · 2026-10-14 · 决策 · 复用官方电源检测，补充后台耗电记录

- **选择与依据**：用户授权选择记录字段，并提出整合本地微雪官方源码。以已保存的官方 `port_axp2101.cpp` 及配套库为检测依据，统一界面与记录的只读电源读取；历史保存、导出及屏幕/Wi-Fi/省电策略关联由项目实现。官方初始化包含充电参数与中断配置，不能作为添加日志的附带改动直接移植。
- **状态**：已实现（待验收）。检测已统一，后台记录与导出工具已完成，本轮压缩编译及格式/导出/既有电源测试通过；2026-10-14仅应用刷入并通过哈希校验，原稳定备份匹配，配置已另备份；正常重连后确认显示/8MB PSRAM和记录初始化；已导出两条真实记录，证明保存与重启恢复，最新电池100%、4121mV，无panic或反复重启（观察期间）；2026-10-14已导出174条日间记录，主放电区间及局限见[观察报告](docs/reference/battery-observation-20261014.md)，未完成优化前后对照；已从另一对话检索确认完整官方包路径 `/Users/Zhuanz1/esp/waveshare-2.06`，定位 ESP-IDF `01_AXP2101` 与 Arduino `05_LVGL_AXP2101_ADC_Data`；已定位配套检测库，整合与验证继续进行，不能称完整包已通读。一天数据采集与续航分析待完成，百分比/电压不用于推算精确电流或增加小时数。
- **相关文件**：[官方电源驱动](docs/reference/waveshare-assets/port_axp2101.cpp)、[电源管理](firmware/POWER_MANAGEMENT.md)、[后台记录说明](firmware/BATTERY_LOG.md)、`firmware/main/watch_battery_log.c`。

### PU-025 · 2026-10-14 · 功能与决策 · 可配置、可扩展的续航优化第一轮

- **变化**：隐藏宠物场景停止后台云/风任务，取消5ms周期LVGL tick并使用真实经过时间；空闲CPU可80MHz降频，保留最高240MHz，黑屏允许自动轻睡眠。提供独立调优开关、后台应用CPU/保持清醒/联网需求接口和持有时长诊断，内置校时接入联网需求保护。
- **依据与决策**：用户授权自主逐步优化、刷前备份，并要求后续应用快速调优、策略可配置以及等时单项比较。最终默认保留Wi-Fi；可选息屏停网底层配置保存到NVS，无后台联网需求才自动停止，避免一刀切。用户设置开关仍待确认/待实现。保留亮度10～100%、15/60秒超时和实体按键规则。深睡眠、屏幕休眠及外设断电暂未实施，先根据短时数据评估体验取舍。
- **状态**：已实现（待验收）。正式压缩构建4027120字节，10MiB应用分区剩6458640字节，129项素材压缩/往返校验及实际编译宏已核对；隐藏场景、双应用需求、重复调用、保存失败、创建失败清理及既有设置/时钟/键盘/安全区模拟通过。原稳定应用与设备摘要匹配，已另备份启动/分区/NVS。最终可配置版仅应用刷写、传输压缩及哈希通过；95秒确认显示/8MB PSRAM/RTC、联网校时与RTC写回、自动黑屏且保持Wi-Fi，无panic或反复重启，原swap_xy提示仍在。已准备未刷入的独立压缩对照固件。本次未测电池侧电流、真实睡眠唤醒或等时续航，不承诺增加小时数；电池容量未知。
- **官方资产**：保存原理图和AXP2101手册，阅读相关电路/电源/ADC章节及官方驱动；来源与SHA256保留，不将其他板型通用库睡眠例程当本板验证。补充综合方案、产品取舍矩阵和10分钟A/B方法。
- **补充核验（2026-10-14）**：只读排查确认黑屏只发亮度0，非显示关闭/屏幕睡眠；历史诊断支持休眠路径曾运行，但不能当精确成功睡眠占比或节电数据；未调用音频/IMU初始化不代表芯片断电，寄存器/电平仍待测。见[排查报告](docs/reference/idle-power-audit-20261014.md)。本轮未刷机、未改电源参数。
- **相关文件**：[电源管理及证据](firmware/POWER_MANAGEMENT.md)、[官方资产](docs/reference/waveshare-assets/README.md)、`firmware/main/watch_power.c/.h`、[统一规范](docs/design/watch-ui-ux-guidelines.md)。

### PU-024 · 2026-10-13 · 文档与协作决策 · 官方资料本地开发资产

- **变化**：按官方产品导航阅读主页、相关资料、出厂固件、Arduino、ESP-IDF、AI应用、FAQ及技术支持八页正文，整理本地开发与诊断指引，包含来源/覆盖范围、硬件引脚、示例选用、项目差异、问题诊断及功耗测量模板；README和AGENTS增加入口。
- **依据**：用户要求通读官方Wiki并生成本地资产，便于后续开发与问题诊断；旧Wiki正文不可用，采用微雪中文文档站的本型号章节。官方说明、当前代码和建议分开记录，避免把黑屏当睡眠、参考续航当实际验收。
- **状态**：文档已创建并核对来源及本地链接；不是全文镜像，未递归通读所有外链教程/视频/芯片手册或仓库源码。原理图及若干手册链接未返回可解析PDF，图纸、电源支路及具体唤醒路线待核验。未改动、编译或烧录固件，续航优化未实现、未真机验收。
- **相关文件**：[本地指引](docs/reference/waveshare-2.06-guide.md)、[项目入口](README.md)、[协作规则](AGENTS.md)。

### PU-023 · 2026-10-13 · 设计调整 · 日期与电量同一行

- **变化**：v8将桌面电量移至中文日期和星期右侧，同基线一行居中，使用小号电池图标及百分比，保持无阴影、无底板。
- **依据**：用户要求“电量可以跟日期同一行”；替代PU-022第三行电量布局。电量独立常显仍为建议，待确认。
- **状态**：设计稿（未实现）；百分比为示例，最长日期与100%/充电/USB/无电池/失败组合的安全区、可读性待实现核验。本次未修改、编译或烧录固件。
- **相关文件**：[设计说明](docs/design/home-clock.md)、[v8设计图](docs/design/previews/home-clock-battery-design-v8.png)、[统一规范](docs/design/watch-ui-ux-guidelines.md)。

### PU-022 · 2026-10-12 · 功能设计 · 桌面电量显示

- **变化**：在已实现v5时间、中文日期基础上绘制v7电量补充稿，日期下方显示小号电池图标与百分比，沿用纯色暖白、无底板及无阴影。
- **依据**：用户要求“再加个显示电量”“更新设计图”；布局选择用于集中信息并避免覆盖小鸡。电量独立常显、不随桌面时钟开关隐藏为设计建议（待确认）。
- **状态**：设计稿（未实现）；78%为示例，充电/充满/USB/无电池/读取失败状态已在设计说明定义，精确圆角安全区和真机可读性待实现核验。本次未修改、编译或烧录电量功能。
- **相关文件**：[桌面电量设计](docs/design/home-clock.md)、[v7设计图](docs/design/previews/home-clock-battery-design-v7.png)、[统一规范](docs/design/watch-ui-ux-guidelines.md)。

### PU-021 · 2026-10-12 · 功能与决策 · v5桌面时钟、日期及持久化开关

- **变化**：小鸡桌面上方显示暖白圆润大号时分，下方中文日期与星期，无阴影、描边及底板。设置首页增加「桌面时钟」开关，同时控制时间和日期；成功保存后立即生效，失败保持原状态并提示重试。
- **依据与决策**：用户要求开发已确认v5（PU-020）。实现采用首次默认开启、重启保留选择，以支持直接看时间并记住个人选择。桌面仅在RTC有效或网络校时成功时显示时间，其他情况显示「--:--」且隐藏日期，避免将编译时间冒充可靠时间；独立时钟页、按键和息屏规则沿用。
- **状态**：已实现（待人工验收）；全天1440时间组合、12×31×7日期/星期文字布局、111px参考模型+8px安全区、跨午夜/跨年、无效时间、开关保存/失败/重启读取及原键盘/BOOT模拟检查通过。最终压缩构建4009184字节，10MiB应用分区剩6476576字节（约62%）；129个资源均为压缩资源，实际编译宏为1。ESP32-S3设备MAC b8:1f:3f:d8:96:74、32MB Flash已核验，稳定应用备份与设备摘要一致；仅应用分区刷写，压缩传输及哈希通过。启动日志确认8MB PSRAM、显示、RTC及Wi-Fi初始化，后续取得IP/校时成功写回RTC，未见panic或反复重启；BSP原有`swap_xy is not supported`提示仍存在，不将本次启动描述为无任何错误日志。真机字形、白云/低亮度可读性、触摸开关、重启保留及按键/息屏待人工验收。
- **相关文件**：[显示及实现说明](firmware/WATCH_DISPLAY.md)、[设计与实际LVGL预览](docs/design/home-clock.md)、`firmware/main/watch_home_clock.c`、`firmware/main/watch_settings.c`、`firmware/tests/settings_ui/test.c`。最终应用副本`firmware/backup/pet_watch_app_v0.2.4_20261012_home-clock-v5.bin`；SHA256 `dd24c37d970b51117ec525226e13324d8dc3811fb368eab98af746edaf87987d`。

### PU-020 · 2026-10-12 · 决策 · 确认采用v5桌面时钟设计

- **选择**：采用v5：上方大号卡通时间，下方中文月日与星期，纯色暖白，无阴影、描边或底板；设置「桌面时钟」开关控制时间与日期显隐。
- **依据**：用户明确要求“使用 v5 设计稿”；选择理由未记录。确认PU-018中的v5视觉方向，替代PU-019的英文日期方向，历史记录及预览保留。
- **状态**：已确认（待实现）；本次同步设计文档，未修改固件、编译或烧录。精确圆角安全区、背景变化可读性及真机交互验收待实现后核验。默认开启及保存选择仍为建议。
- **相关文件**：[已确认设计](docs/design/home-clock.md)、[v5设计图](docs/design/previews/home-clock-design-v5.png)、[统一规范](docs/design/watch-ui-ux-guidelines.md)、[设置页设计](docs/design/watch-settings.md)。

### PU-019 · 2026-10-12 · 设计调整 · 英文日期与星期

- **变化**：桌面时钟下方日期改为英文月份及星期缩写，示例「Oct 12 · Mon」，沿用小字居中、纯色无阴影的预览样式。
- **依据**：用户要求日期与星期用英文以显得简洁；替代PU-017中的中文日期设计表现，时区仍为北京时间。
- **状态**：设计稿（未实现）；月份/星期组合、跨午夜更新、完整字形圆角安全区及场景可读性待实现验证。未编译、烧录或真机验收。
- **相关文件**：[设计说明](docs/design/home-clock.md)、[v6设计图](docs/design/previews/home-clock-design-v6.png)、[统一规范](docs/design/watch-ui-ux-guidelines.md)。

### PU-018 · 2026-10-12 · 设计预览 · 时钟与日期去除阴影

- **变化**：提供v5纯色暖白时间与日期预览，去除两者阴影，保留卡通数字、字号、位置及间距。
- **依据**：用户要求“时钟和日期去掉阴影看看”；作为PU-017设计的对比版本，尚未确认替代最终样式，历史设计图保留。
- **状态**：设计稿（未实现）；生成式圆角视觉预览，完整字形安全区、白云经过及低亮度可读性待实现验证。未编译、烧录或真机验收。
- **相关文件**：[设计说明](docs/design/home-clock.md)、[v5设计图](docs/design/previews/home-clock-design-v5.png)、[统一规范](docs/design/watch-ui-ux-guidelines.md)。

### PU-017 · 2026-10-12 · 功能设计 · 桌面时钟下方日期

- **变化**：大号卡通时间下方增加一行居中小字日期，示例为「10月12日 周一」；时间与日期随桌面时钟开关一同显隐。
- **依据**：用户要求“下面可以加一行小字日期”；在PU-016视觉设计基础上补充日期。
- **状态**：设计稿（未实现）；约22px字号及14px间距为视觉参考，跨午夜同步、长日期、无有效时间、场景可读性及完整字形/阴影安全区待实现验证。未编译、烧录或真机验收。
- **相关文件**：[设计说明](docs/design/home-clock.md)、[v4设计图](docs/design/previews/home-clock-design-v4.png)、[统一规范](docs/design/watch-ui-ux-guidelines.md)。

### PU-016 · 2026-10-12 · 设计调整 · 大号卡通桌面时钟

- **变化**：桌面时间数字放大，采用饱满圆润的活泼卡通字形；沿用无底板、暖白数字与轻微天空蓝阴影的融合方向。
- **依据**：用户要求“数字大点，可以使用比较活泼卡通的数字”；替代PU-015视觉稿的较小数字表现。
- **状态**：设计稿（未实现）；约68px为视觉参考，实际字体资源、完整数字及阴影的圆角安全区、明暗场景和低亮度可读性待实现验证。未编译、烧录或真机验收。
- **相关文件**：[设计说明](docs/design/home-clock.md)、[v3设计图](docs/design/previews/home-clock-design-v3.png)、[统一规范](docs/design/watch-ui-ux-guidelines.md)。

### PU-015 · 2026-10-12 · 设计调整 · 桌面时钟融入背景

- **变化**：桌面时钟设计去掉深色底板，改为上方居中的柔白数字与轻微阴影，减弱视觉占用。
- **依据**：用户要求“跟背景融合一些不要突兀”；替代PU-014设计图中的深色卡片表现，桌面开关需求沿用。
- **状态**：设计稿（未实现）；生成式视觉预览，文字与阴影的精确安全区、白云经过及低亮度可读性仍待实现和真机验证。未编译或烧录。
- **相关文件**：[设计说明](docs/design/home-clock.md)、[v2设计图](docs/design/previews/home-clock-design-v2.png)、[统一规范](docs/design/watch-ui-ux-guidelines.md)。

### PU-014 · 2026-10-12 · 功能设计 · 小鸡桌面时钟与设置开关

- **变化**：根据用户要求绘制桌面开启、桌面关闭和设置首页三状态设计；时间位于小鸡桌面上方，设置首页增加「桌面时钟」开关。
- **依据与决策**：用户明确要求桌面显示时钟且可在设置关闭；替代PU-005中不提供时间开关的设计限制，范围为桌面叠加时钟。默认开启与重启保留仅为建议（待确认）。独立时钟页及现有按键、息屏规则沿用。
- **状态**：设计稿（未实现）；圆角遮罩及主要控件完整边界通过111px参考模型加8px余量检查，尚未编译、烧录或真机验收。
- **相关文件**：[桌面时钟设计](docs/design/home-clock.md)、[三状态设计图](docs/design/previews/home-clock-design-v1.png)。

### PU-013 · 2026-10-12 · 功能与规则 · 联网自动校时及Wi-Fi开关

- **变化**：网络页增加Wi-Fi关闭/开启操作；开启后重连已保存网络，未保存时扫描。每次成功取得IP后触发一次后台SNTP校时，包含开机重连、手动开启与断线恢复；成功更新北京时间系统时钟并写回PCF85063 RTC，失败保留当前时间，不阻塞界面。
- **依据**：用户要求开机联网、Wi-Fi关闭后开启时自动校时；采用乐鑫官方SNTP/取得IP事件机制。属于常见联网设备设计做法，不能描述成所有行业强制统一规则。连接路由器、取得IP、访问校时服务器分别判断。
- **决策**：每次连接做一次有界校时周期，单服务器最多15秒，备用服务器再尝试15秒；成功后停止SNTP，不追加常驻定时校时。Wi-Fi关闭保留凭据，本次开关状态不持久化，开机默认开启以满足启动联网场景。
- **状态**：已实现（部分验收）；压缩构建、开关/键盘/安全区模拟检查及刷写哈希通过。联网重试栈溢出已修复，最终55秒日志确认自动连接取得IP、SNTP同步到2026-10-12 07:26:23北京时间、RTC写回ESP_OK，无反复重启。再次重启确认读取PCF85063时间；后续重连仍出现连接失败reason=205，不能保证当前持续联网，离线由RTC走时。手动Wi-Fi开关与完全关机场景待物理验收。最终应用副本 `firmware/backup/pet_watch_app_v0.2.3_20261012_wifi-time-sync.bin`。
- **相关文件**：`firmware/main/watch_time_sync.c`、`firmware/main/watch_wifi.c`、`firmware/main/watch_clock.c`、[校时说明](firmware/TIME_SYNC.md)。

### PU-012 · 2026-10-12 · 规范 · 统一UI / UE设计文档

- **变化**：创建独立设计规范，包含圆角安全区、配色字体、控件与键盘、实体按键导航、等待和错误反馈、Wi-Fi、亮度息屏、未来OTA流程、开发注意事项及验收清单；README增加入口，AGENTS要求界面开发先读并同步维护。
- **依据**：用户要求创建包含UI、UE及设计注意事项的规范，统一记录已发现的圆角裁切与密码可读性问题，防止后续重复。
- **状态**：规范文档已创建；建议与未验收参数明确标注，未将文档创建等同于固件升级。对照当前代码纠正相关设置页/时钟说明中的历史行为差异。
- **相关文件**：[设计规范](docs/design/watch-ui-ux-guidelines.md)、[项目规则](AGENTS.md)、[项目总览](README.md)。

### PU-011 · 2026-10-12 · 修复与准则 · 圆角矩形屏安全区

- **变化**：依据用户反馈将设置返回按钮向内移动，收窄并上移键盘底边，上移底部操作按钮；所有后续界面须核对重要内容及完整触摸目标的圆角安全区。
- **依据**：用户确认微雪2.06 S3方形手表套件，并反馈返回按钮及边角内容被裁切。官方同型号Demo使用9.2mm圆角模型，换算约111px；暂加8px内缩，尚需真机校准，不冒称面板实测半径。
- **状态**：已实现（待验收）；用户照片确认旧返回按钮位于圆角被裁切，已关闭性能监视叠字。安全区准则已写入AGENTS；实际LVGL检查验证返回按钮、键盘及直接操作按钮四角满足111px模型及8px余量，带圆角遮罩预览检查通过。压缩构建、烧录哈希及12秒启动日志通过，显示和Wi-Fi初始化正常；真机裁切改善待用户确认。照片不是面板半径实测。
- **相关文件**：[安全区依据](firmware/DISPLAY_SAFE_AREA.md)、[项目规则](AGENTS.md)、`firmware/main/watch_settings.c`。

### PU-010 · 2026-10-12 · 修复 · Wi-Fi密码文字可读性

- **变化**：Wi-Fi密码输入框的已输入文字、遮掩圆点与光标使用白色；占位提示保留浅灰色，提升深色背景下可读性。
- **依据**：用户反馈密码字体看不清，要求设为白色。
- **状态**：已实现（待验收）；压缩编译、现有键盘交互检查、烧录哈希校验及12秒启动检查通过，显示与Wi-Fi驱动正常初始化，无panic或反复重启。手表上的视觉可读性待用户确认。
- **相关文件**：`firmware/main/watch_settings.c`、[Wi-Fi及设置说明](firmware/WIFI_SETTINGS.md)。

### PU-009 · 2026-10-12 · 功能与决策 · 亮度开放到100%

- **变化**：屏幕亮度上限由50%恢复为100%，范围10–100%，默认仍为50%；松手保存并在重启后恢复。时钟低亮度与黑屏规则不变。
- **依据**：用户明确要求最高亮度应为100%；替代PU-007中的临时50%上限。满亮度供电稳定性仍需实际设备验收。
- **状态**：已实现（待验收）；2026-10-12已验证滑条可达到100%，交互测试、压缩构建与烧录哈希校验通过。15秒启动日志显示显示/Wi-Fi初始化正常，无panic或反复重启。实际100%亮度、供电稳定性及重启保留待人工验收。
- **相关文件**：`firmware/main/watch_settings.c`、[Wi-Fi及设置说明](firmware/WIFI_SETTINGS.md)。

### PU-008 · 2026-10-12 · 决策 · 固件压缩与发布作为标准流程

- **选择**：后续正式固件默认启用无损素材压缩，执行压缩产物核对、编译与相关验证、保护可恢复备份、烧录哈希校验、启动检查、功能验收及记录更新。传输压缩与运行素材压缩分别核对。
- **依据**：用户要求“后面都作为标准流程”；本次启动内存异常说明编译与烧录成功不能替代启动和功能检查。
- **状态**：已确认并写入项目协作规则；本次Wi-Fi构建已核对素材压缩开启，内存修复版已刷入且15秒启动日志检查通过（2026-10-12），功能操作仍待验收。
- **相关文件**：[协作规则](AGENTS.md)、[发布流程](firmware/RELEASE_WORKFLOW.md)。

### PU-007 · 2026-10-11 · 功能与决策 · 手表直接 Wi-Fi 配网

- **变化**：BOOT短按进入设置，网络页扫描并选择2.4GHz Wi-Fi；使用全屏英文键盘输入密码，支持大小写、数字、符号、删除、空格与密码显隐。连接成功保存网络，开机自动连接，断线后尝试恢复；屏幕亮度松手保存。系统更新仍为待接入入口。
- **决策**：依用户要求采用设计图中的手表直接配网流程，参考官方Demo及LVGL键盘；替代PU-005手机辅助配网方向。亮度当前限10–50%，替代设计稿10–100%范围，依据已有USB供电满亮度跌压记录，待真机电源验收后再扩大。
- **状态**：已实现（部分验收）；2026-10-12用户真机照片显示「网络 已连接」，确认一次实际连接结果。固件构建、键盘交互模拟和实际LVGL布局检查通过，内存修复后刷写哈希与15秒启动检查通过。保存重启重连、断线恢复、供电与功耗未验收。OTA尚未实现。刷写前16MiB备份已完成。亮度上限由PU-009替代，圆角问题由PU-011修复。
- **相关文件**：[实现及验收说明](firmware/WIFI_SETTINGS.md)、[设置页设计](docs/design/watch-settings.md)、`firmware/main/watch_wifi.c`、`firmware/main/watch_settings.c`。

### PU-006 · 2026-10-11 · 决策 · 独立记录并自动维护

- **变化**：产品更新和产品决策统一记录在本文件；每次新增功能或确认决策后自动补录。
- **依据**：用户要求“独立一份，自动记录每个新增功能和产品决策”，方便跨任务追踪。
- **状态**：已实现；已新增项目协作规则与文档入口。
- **相关文件**：[AGENTS.md](AGENTS.md)、[README.md](README.md)。

### PU-005 · 2026-10-11 · 功能设计与决策 · 手表设置入口

- **变化**：设计 BOOT 进入和返回设置，首页提供网络、屏幕亮度、系统更新；亮度默认 50%，范围 10%–100%，步进 5%，计划保存并在重启后恢复。设置页独立采用 60 秒闲置退出规则。
- **决策**：不再提供默认时间开关；保留现有开机、唤醒及自动熄屏规则。网络采用手机辅助配网方向，具体传输方式待定。系统更新需校验、回退并保留用户数据，首版仅在 USB/充电供电满足条件时安装。
- **依据**：小屏避免输入长密码；独立计时避免宠物页 15 秒计时打断设置；亮度在松手后保存以减少频繁写入。其他选择理由未记录。
- **状态**：设计稿（未实现）；配网、OTA 和持久化待开发，电池阈值待真机验证。
- **相关文件**：[设置页设计](docs/design/watch-settings.md)。

### PU-004 · 2026-10-11 · 功能与决策 · 时钟和息屏交互

- **变化**：宠物页短按电源键进入时钟，时钟页短按或触摸返回；宠物页闲置 15 秒进入时钟，时钟显示 60 秒后全黑。黑屏仅电源键唤醒，充电时同样执行超时。
- **决策**：时间横排、不显示秒数；时钟亮度 10%，宠物页 50%；进入时钟暂停动画，保留原有长按关机行为。
- **依据**：短时显示与超时黑屏用于屏幕保护；其他选择理由未记录。
- **状态**：文档记载已实现（待真机验收）；本次未核验设备。
- **相关文件**：[手表显示规则](firmware/WATCH_DISPLAY.md)。

### PU-003 · 2026-10-11 · 功能与决策 · 清醒日常和场景动画

- **变化**：小鸡在清晨草地场景中窝坐、起身、观察、散步并返回中心；包含眨眼、转头、望天空、看地面、短暂停步、翅膀和呆毛跟随动作；白云缓慢移动，草花随阵风摆动。
- **决策**：日常行为按动作完成流转，饥饿和睡觉由显式状态切换触发；保留原稿固有色、身体比例和统一地面落点，环境光独立处理。
- **依据**：文档明确保留原画并采用连续动作；更早的产品选择理由未记录。
- **状态**：模拟器文档记载已实现；真机覆盖范围及验收结果待核实。
- **相关文件**：[日常动画说明](lvgl-simulator/DAILY_ANIMATION.md)。

### PU-002 · 2026-10-11 · 决策 · 产品载体和角色路线

- **选择**：微雪 ESP32-S3-Touch-AMOLED-2.06 为唯一硬件基线，410×502 竖屏；角色采用用户提供的小黄鸡形象；本地文件作为交付文档。
- **动画路线**：README 记录用户认可 Lottie + ThorVG；后续日常动画文档也记录了贴图与部件动画实现，尚无统一替代决策记录，不推定全部动画必须使用单一路线。
- **依据**：用户确认硬件、角色参考图和本地文档要求；动画路线按现有文档补录。
- **状态**：已确认；README 记载固件于 2026-10-11 烧录，真机验收中。Flash 已实测为 32MB，PSRAM 等仍待核验。
- **相关文件**：[项目总览](README.md)、[硬件基线](HARDWARE.md)、[Lottie 说明](LOTTIE.md)。

### PU-001 · 2026-10-11 · 功能 · 基础宠物动画

- **变化**：小黄鸡具备呼吸、心跳、眨眼和待机微动；已完成模拟器基础动画及 Lottie 最小播放验证。
- **依据**：建立宠物生命感，验证动画呈现路线。
- **状态**：README 记载模拟器已验收；触摸开心、摇一摇仍列为待排期，本次未复核运行效果。
- **相关文件**：[项目总览](README.md)。
