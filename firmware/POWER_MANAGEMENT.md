# 续航优化、产品取舍与后续调优

2026-10-14（Asia/Shanghai）。设备：ESP32-S3-Touch-AMOLED-2.06。第一轮机制已实现；电池侧功耗及等时对比尚未实测。

## 1. 当前选择

优先消除黑屏后台工作、降低空闲CPU消耗；保留最高240MHz、亮度10～100%、原15秒进入时钟/时钟60秒黑屏及BOOT/PWR交互。**Wi-Fi默认保持连接**；息屏停Wi-Fi是独立持久化底层配置，用户可操作的设置开关尚未实现，留待用户确认。

用户授权自主优化、要求刷前备份；后续明确策略可配置、未来应用可快速调优、使用相同时间的修改前后比较，不做完整放电。已确认安装电池，容量未知，不填写假定容量或虚构增加的续航小时数。

## 2. 官方依据

入口：[官方资料阅读指引](../docs/reference/waveshare-2.06-guide.md)。原资产及SHA256：[清单](../docs/reference/waveshare-assets/manifest.json)。

| 来源 | 本次核对 | 对方案的影响 |
|---|---|---|
| [官方V1.0原理图](../docs/reference/waveshare-assets/schematic-v1.0.pdf)，第1页 | DCDC1→VCC3V3，RTC独立RTCLDO，PWR→SYS_OUT/GPIO10；AXP_IRQ标为EXIO5 | 共用供电不能按器件名切断；不把AXP_IRQ猜成某个ESP GPIO |
| [AXP2101手册](../docs/reference/waveshare-assets/axp2101-datasheet-v1.0.pdf)，20～21、37～40、54～55页相关段落 | 睡眠/恢复、ADC及输出寄存器 | PMU和CPU休眠分别处理；不改当前充电/电压参数 |
| [官方PMU初始化代码](../docs/reference/waveshare-assets/port_axp2101.cpp) | 许多通道配置为注释，存在其他板型器件注释；含充电参数 | 不盲抄注释或把示例参数当本设备实测值 |
| 官方Arduino_GFX的Arduino_CO5300.cpp/.h | displayOff包含DISPOFF/SLPIN与120ms等待；displayOn有退出休眠等待 | 亮度0不等于面板休眠，下一轮单独移植/测试 |
| 官方示例包内XPowersLib AXP2101_Sleep_Example | 通用库示例，引脚不同，关闭多条供电，注释的电流来自其他板型 | 不能直接烧录到本手表，也不能引用其微安数据承诺本板续航 |
| [乐鑫5.4电源管理](https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32s3/api-reference/system/power_management.html) | DFS、tickless idle、驱动锁和定时事件决定睡眠窗口 | 先清理高频工作，再启用自动轻睡眠 |
| [乐鑫5.4睡眠说明](https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32s3/api-reference/system/sleep_modes.html) | 轻睡眠保留状态；保持无线需modem sleep+自动轻睡眠；GPIO唤醒/泄漏优化 | 不用手动睡眠强制破坏连接，不直接关闭Flash供电 |

本项目IDF5.4.2；图纸第2～3页为布局/装配资产，本轮电路追踪依据第1页。AXP手册只读相关章节，未声称64页通读；设备板修订及电池态GPIO10唤醒尚未物理验收。网页/手册不是当前固件的功耗测试报告。

## 3. 优化点、当前证据与产品取舍

| 优化点 | 当前实现和验证 | 续航提升数据 | 产品建议 |
|---|---|---|---|
| 隐藏场景暂停 | 暂停云33ms/风40ms定时器，恢复时补偿暂停时间；10秒模拟无隐藏场景刷新，重复调用通过 | 已证明该项后台工作停止；电池收益未测 | 基本不影响可见体验，建议保留 |
| 取消周期LVGL tick | 停止原5ms tick，用真实经过时间并保持切换连续 | 该周期源约200次/秒→0；其他定时任务仍在，总唤醒不为0；电池收益未测 | 建议保留；不能再调用lvgl_port_resume重启周期tick |
| 动态降频 | 空闲80MHz，忙时最高240MHz；配置、构建、启动检查通过 | 未测平均频率/电流，不能据240/80声称3倍续航 | 建议保留，40MHz留作后续实验 |
| 黑屏自动轻睡眠 | PM+tickless，亮屏禁止轻睡眠，黑屏释放限制；GPIO0/10唤醒输入，原按键轮询保留 | USB连接会阻止实际自动轻睡眠；电池态占比、电流和物理唤醒未测 | 待机重点，需真实唤醒/显示恢复验证 |
| 按需停Wi-Fi | NVS配置默认false，网络应用需求保护；无需求时才允许按策略停网 | 临时版本日志确认无线停止，但未测电流；最终默认保持连接 | 连接即时性与省电交换，作为可选策略，不能一刀切 |
| 面板/触摸休眠 | 已核对CO5300官方序列，尚未移植 | 未测 | 第二轮独立实验，验证等待时序、DMA结束、显示/触摸恢复 |
| 外设及PMU通道/ADC | 原理图及相关手册已登记，未改器件运行/供电 | 未测 | 先读实际状态，再按需处理；保护共用电源、RTC、充电 |
| 深睡眠/夜间模式 | 未实现 | 未测 | 醒来重启及状态恢复代价大，暂缓，先看前几项数据 |
| 亮度/超时时间变化 | 本轮未改 | 未测 | 用户100%上限保留；未来可配置，不混算底层收益 |

每项都留独立实验开关。收益有交互：暂停任务/取消tick扩大睡眠窗口，Wi-Fi及应用又会限制睡眠，不能将单项百分比相加。所有“增加多少小时”目前为未测，不用官方其他固件的参考续航补齐。

供产品快速阅读的表格见[本轮取舍报告](../docs/reference/power-product-review-20261014.md)。

## 4. 后续应用接入统一电源层

入口：`main/watch_power.h`。应用不得自行覆盖全局esp_pm设置或关闭共享Wi-Fi。

- `WATCH_POWER_CPU`：处理动画、计算/解码期间需要最高配置频率。
- `WATCH_POWER_AWAKE`：当前工作不允许轻睡眠，例如尚不能安全恢复的外设操作。
- `WATCH_POWER_NETWORK`：保护无线保持开启；不代表取得IP，不自动替应用开启网络。
- 创建一次客户端，仅在实际工作期间acquire；成功、失败、超时和取消最终都release；释放后才delete。
- 重复acquire/release返回错误，不额外累计锁；held时禁止delete。调用者不得并发删除仍被使用的句柄，不能在ISR调用。
- 客户端标识使用唯一的1～31字节名称。`watch_power_dump_clients()`打印需求、持有状态及持有毫秒数，便于定位新应用长期占用。

```c
watch_power_client_t job;
ESP_ERROR_CHECK(watch_power_client_create("download",
    WATCH_POWER_NETWORK | WATCH_POWER_CPU, &job));
/* 先由网络服务完成Wi-Fi开启/连接，再检查IP与业务可达性。 */
if(watch_power_client_acquire(job) == ESP_OK) {
    /* 有界任务；成功/错误/取消最终都进入release路径。 */
    watch_power_client_release(job);
}
watch_power_client_delete(job);
```

获取网络需求与自动停网入队使用同一互斥锁。若停网先入队，enabled已false，新的网络需求拒绝获取，应用应恢复网络后重试。两个应用持有需求时，必须都释放才允许按策略自动停网。用户手动关闭Wi-Fi仍优先，应用应处理连接中断。SNTP已接入网络需求保护，完成有界校时后释放。

客户端诊断只覆盖应用层需求，不等于系统全部电源锁。应用没有持有需求但仍不省电时，继续检查USB连接、Wi-Fi、SPI/I2S等驱动锁及周期计时；必要时启用IDF PM profiling做对照，测试后关闭。

新应用发布前检查：隐藏页面不持续刷新、不长期持最高CPU/禁止睡眠锁；新增驱动是否持有系统电源锁；退出、取消、失败是否释放；唤醒后资源是否恢复。模块初始化失败时自动停网禁用，优先安全回退。

### 息屏Wi-Fi配置

`watch_power_set_sleep_wifi_off(bool)`写入 `pet_power/sleep_wifi_off`；成功提交才改变运行策略，失败保持原值。`watch_power_sleep_wifi_off()`读取。无保存配置时默认false。

true：黑屏、没有联网应用需求时停网，重启仍启动联网，唤醒不自动重连，原网络页可手动开启。false：保持当前连接，但不会擅自重新开启用户已关闭的无线。未来设置界面应说明这个区别并提供网络开启入口。**底层接口已实现；用户设置开关待确认/待实现。**

## 5. 快速调优与分项构建

正式默认无损压缩素材、80～240MHz，各机制ON。工具目录先加入PATH，再加载IDF环境，避免idf.py使用错误Python。

```sh
export PATH=/Users/Zhuanz1/Documents/trae_projects/mini/tools/venv/bin:$PATH
source /Users/Zhuanz1/esp/esp-idf-5.4/export.sh
idf.py -C firmware -B build-power -D PET_PACK_RESOURCES=ON \
  -D WATCH_ENABLE_POWER_MANAGEMENT=ON \
  -D WATCH_OPT_DFS=ON -D WATCH_OPT_TICK=ON \
  -D WATCH_OPT_SCENE=ON -D WATCH_OPT_SLEEP=ON \
  -D WATCH_CPU_MIN_MHZ=80 -D WATCH_CPU_MAX_MHZ=240 build
```

| 参数 | 默认 | 独立实验 |
|---|---|---|
| WATCH_ENABLE_POWER_MANAGEMENT | ON | OFF复现优化前相关逻辑，仅用于对照 |
| WATCH_OPT_DFS | ON | OFF保持最低频率等于最高值 |
| WATCH_OPT_TICK | ON | OFF保留原5ms周期tick |
| WATCH_OPT_SCENE | ON | OFF保留隐藏云/风定时器 |
| WATCH_OPT_SLEEP | ON | OFF不自动轻睡眠，仍可降频 |
| WATCH_OPT_DEEP_IDLE | ON | OFF恢复黑屏50ms/100ms/1s/80ms轮询与500ms LVGL上限，用于等时对照 |
| WATCH_CPU_MIN_MHZ | 80 | 40/80；40为实验值，未验收 |
| WATCH_CPU_MAX_MHZ | 240 | 80/160/240；降低上限需测动画/触摸 |

测试后恢复全部默认，并核对CMakeCache/编译宏。基准开关是新工程的相关逻辑复现，不等于原备份逐字节版本。精准回退用匹配备份。调试日志/PM profiling/采样开销两组一致；正式固件不引入高频诊断日志。

IDF的S3 GPIO-reset workaround会在tickless模式选择 `PM_SLP_DISABLE_GPIO`，不能只把defaults设n便声称禁用。当前实现对GPIO0、4～15及38明确调用 `gpio_sleep_sel_dis`，保留显示/触摸复位、QSPI、共享I2C及按键输入状态。后续新增外设必须核对其睡眠引脚和驱动保持能力，不能因CPU睡眠支持就假定所有外设可无条件恢复。

## 6. 等时A/B：不做完整放电

默认每组10分钟，噪声大可选20～30分钟。同一设备、电池、相近起始电量与温度，相同亮度/屏幕状态/无线环境/操作次数；先稳定60秒，再开始窗口。**断开USB供电/充电**；插USB则该窗口作废，插拔造成的瞬时回弹不计入。

优先用电池侧电流记录仪，记录均值/峰值及电压。普通USB表测的是USB输入，不能直接当电池放电。仪表串联压降、采样频率和接线两组保持相同。今晚不要求用户拆电池，仪器与物理操作留到早上。

若只有AXP电压/百分比，记录起止各30秒的中位数、VBUS及充电状态；没有掉1%不等于没耗电，不能从电压下降比例换算小时数。这种方式只能给弱证据，不满足每项精确量化。

| 实验 | 相同场景 | 唯一改变 |
|---|---|---|
| A | 黑屏，关联同一路由器，默认保持连接 | 原基准 vs 第一轮组合 |
| B1 | 黑屏，其他机制相同 | 隐藏场景暂停开/关 |
| B2 | 黑屏，无线与其他机制相同 | DFS开/关 |
| B3 | 黑屏，其余相同 | 周期tick vs 真实时间tick |
| B4 | 黑屏，tick已优化，无线条件固定 | 自动轻睡眠开/关 |
| B5 | 黑屏、没有网络应用需求，其余相同 | 保持Wi-Fi vs 按策略停Wi-Fi |
| C | 每180秒PWR返回宠物，随后按原15/60秒超时，两组同节奏 | 组合前/后，同时验交互 |

先A确认组合，再优先B4/B5，B1～B3按需要补测；最后C回归。需要排除测试顺序偏差时A-B-B-A复测，不只选最好的一次。每项效果不是整块主板功耗减少量，必须用电池侧数据判断。

### 计算

有电流记录时：`I_avg=Σ(I×Δt)/ΣΔt`；节省比例 `1-I_new/I_old`；相同可用容量和使用模式下，条件性续航倍率约 `I_old/I_new`。电压差异较大还应比较 `Σ(V×I×Δt)`。这些是估算，不保证覆盖所有使用模式。

只有旧版同模式实际续航T已知，才估算增加时长 `T×(I_old/I_new-1)`。当前无实测T、容量也未知，**不编造小时数**。最终产品表列平均电流/耗能、同窗口电压/百分比、估算倍率、连接保持、唤醒延迟、证据可信度、采纳/可选/暂缓建议。

### 数据分析工具

`tools/compare_power_windows.py old.csv new.csv`读取列 `elapsed_s,battery_voltage_v,battery_current_ma,usb_connected`，电流以正值mA表示放电，窗口USB标志必须全部0。电流列可空，但此时只报告电压变化，不计算续航倍率；不输出未经测量的增加小时数。默认时长允许2秒采样边界误差，明显不等时拒绝比较。

工具按时间积分电流/耗能；`tests/power/window_analysis.py`使用明确的合成数据验证计算、USB拒绝和时长拒绝，**不是设备测试结果**。应用机制测试用 `sh firmware/tests/power/run.sh`，既有UI回归用 `sh firmware/tests/settings_ui/run.sh`。

采样CSV空模板为 `tests/power/window_template.csv`，没有填入任何虚构设备数据。

## 7. 下一轮与验收门槛

1. 第一轮：当前已实现，先做电池真实唤醒与等时A/B，不将配置开启写成省电验收。
2. 面板/触摸：等待DMA完成再按CO5300序列休眠；唤醒恢复面板、重绘、最后恢复亮度；测真实恢复延迟。未实现。
3. 外设：读回状态后处理闲置IMU采样/陀螺仪、音频Codec/功放、ADC；保留RTC及电池保护，共用电源不切断。未实现。
4. 深睡眠/夜间：仅当前措施不足时考虑；需存档、重启恢复与后台任务设计。暂缓。

每轮检查正常/等待/失败/取消、PWR/BOOT、显示/触摸恢复、网络/校时、设置保留、100%亮度供电、panic/重启。未来设置控件仍须验证长文字及圆角安全区。编译/烧录/启动与人工功能验收分别记录。

## 8. 发布证据

设备MAC `b8:1f:3f:d8:96:74`、32MB Flash已核对；原稳定应用 `backup/pet_watch_app_v0.2.4_20261012_home-clock-v5.bin` 与设备verify_flash摘要一致，复用备份。另备份0～0x10000启动/分区/NVS：`backup/pet_watch_sys_20261013_pre-power.bin`，清单 `backup/pre_power_20261014_manifest.json`。不公开含设置的备份内容。

临时首版4026192字节，仅应用0x10000刷写，传输压缩/哈希通过。95秒日志确认显示、8MB PSRAM、RTC、取得IP、SNTP和RTC写回，约60秒黑屏并停止无线，无panic/反复重启；原swap_xy提示仍存在。该版本的强制息屏停网已按用户后续要求调整，不作为最终规则。

host测试覆盖隐藏场景停止/恢复、默认保留Wi-Fi、双应用需求保护、重复调用、保存失败、创建失败清理；原时钟/设置/键盘/圆角模拟通过。真实轻睡眠电流、物理唤醒及固定时间A/B待用户早上操作。最终可配置版本的构建/烧录/启动证据在下方追加。

### 最终可配置版本（2026-10-14）

- 构建：IDF5.4.2，应用4027120字节，10MiB应用分区剩6458640字节（约62%）；129项资源均使用压缩描述符并完成往返校验，实际宏 `PET_USE_PACKED_ASSETS=1`；四个独立优化开关ON，80/240MHz，USB禁止自动轻睡眠，GPIO保持已实现。
- 恢复保护：原稳定应用及系统/NVS备份保留；最终副本 `backup/pet_watch_app_v0.3.1_20261014_power-configurable.bin`，SHA256 `c1ad97876df656843ddb04ae81874d013be4ff0e2ed14048b61937c6709ab262`。未改启动程序/分区/NVS布局。
- 烧录：仅应用0x10000，压缩传输4027120→2915786字节，写入哈希通过；不把传输压缩冒充素材压缩。
- 启动：95秒，只有一次启动；显示、8MB PSRAM、RTC、取得IP、SNTP、RTC写回正常；约60秒黑屏，日志确认策略为保持Wi-Fi，未出现自动停止无线、panic或反复重启。原swap_xy不支持日志仍在。证据已保存到本地私有备份 `power_final_startup_20261014.log` / `power_final_flash_20261014.log`，发布摘要 `power_stage1_20261014_release.json`。
- 对照：独立 `build-power-baseline` 压缩构建通过，`WATCH_POWER_ENABLED=0`；副本 `backup/pet_watch_app_v0.3.2_20261014_power-baseline.bin` 仅供相关机制等时对照，**未刷入、未做电池测量**，不是原稳定备份的替代品。
- 人工验收：电池真实轻睡眠/唤醒、显示完整性、真实按键/触摸和短时功耗未完成。USB启动正常不能升级为电池续航验收。

## 一天后台观察

已新增共享官方语义检测与低频历史记录，使用方法、限制和发布状态见[BATTERY_LOG.md](BATTERY_LOG.md)。记录固件本轮编译及应用刷写哈希通过，正常重连后启动及记录恢复/导出已确认；不把已有优化固件误称为已具备历史记录。

## 2026-10-14 离线超时策略

网络页“离线15分钟关闭”默认关，点击切换并保存到pet_network/offline_off，失败提示“未保存，请重试”且保留原值。连续离线计时由既有工作线程处理，启动连接失败及30秒检查粒度会带来延迟，因此是约15分钟，不承诺秒级截止。成功联网或处理Wi-Fi开关后重置计时；手动刷新/连接工作先完成，超时检查在空闲轮次执行。无已保存网络也可在离线超时后关闭。

超时停止经过统一电源需求锁，后台应用持有NETWORK需求时暂缓，下次空闲检查再试。自动关闭显示“离线超时，已关闭”；手动开启后可重新连接或扫描。亮屏不自动开启。每次开机仍默认开启Wi-Fi；策略开关本身持久化。默认保留Wi-Fi决策不变。模拟保存失败/圆角布局通过；15分钟真实超时与手动恢复待真机验收。

诊断已启用CONFIG_PM_PROFILING与PM_LIGHT_SLEEP_CALLBACKS，退出回调仅做短临界区计时，不记录日志、不访问Flash、不阻塞；下一轮电池记录用于判断实际路径，USB下不把0%当故障。100ms PMU按键轮询仍保留，暂不牺牲唤醒可靠性。

## 2026-10-14 重连退避

连续连接失败后，按每一轮结束计时，等待30秒→60秒→120秒→300秒，后续上限300秒。每轮仍最多尝试两次，不把两次内部尝试误称两轮。使用单调时钟，不受RTC/网络校时变化影响；等待由现有队列30秒检查执行，实际发起时间可稍晚，不额外创建任务或阻塞手动操作。

手动选择网络或手动重新开启Wi-Fi立即处理并重置退避；成功联网重置。手动刷新列表不清空已有退避进度，不用反复扫描绕过等待；刷新后无IP可继续按原截止时间重连。未保存网络不自行选择陌生网络。已取得IP不额外重连。

15分钟自动关闭配置及开机默认开启规则保留；超时检查每30秒进行，与重试截止时间独立，后台联网需求仍保护停止动作。此更新替代此前固定每30秒启动一轮的自动重连行为，不改变UI、不更改凭据或充电参数。

验证：纯策略测试覆盖全部阶梯、上限、截止前后、重置与独立关闭计时；现有电源需求保护测试通过。真实完整5分钟阶梯、人工联网恢复及耗电收益需单独验收；不能将重试次数减少比例当整机节电比例。

## 用户确认的电池规格（2026-10-14）

聚合物锂电池，标称3.7V、400mAh，402728，PH1.25 2P公头，线长25mm。容量单位已由用户明确确认。标称能量约1.48Wh（3.7V×0.4Ah），不是实测可用能量；实际容量、老化状态、内阻及接口极性尚未测量。不由此更改充电电流、电压或保护参数。

## 2026-10-14 只读闲置排查

见[完整报告](../docs/reference/idle-power-audit-20261014.md)。已确认黑屏只设亮度0、未发显示关闭/睡眠；历史有约92%的睡眠路径计时，但电量回升，不能当纯放电或精确睡眠比例。应用未初始化音频/IMU不等同芯片断电。优先核对屏幕真正休眠与恢复；外设寄存器和功放电平本轮未测。未改固件及充电/供电参数。

## 2026-10-14 屏幕休眠更新

最新黑屏流程加入CO5300 DISPOFF/SLPIN及显示刷新暂停；按键恢复SLPOUT/DISPON、重绘后恢复亮度。原15/60秒规则、RTC、Wi-Fi、充电参数及黑屏不触摸唤醒规则保留。手册转换等待及错误处理见[屏幕休眠说明](SCREEN_SLEEP.md)；不将编译/传输成功当作电流或全部人工验收。

## 2026-10-14 外设快照已取得

[真实读取报告](../docs/reference/peripheral-state-snapshot-20261014.md)：开机与黑屏寄存器一致。QMI采样关、powerDown位未设；ES7210不等于完整stop；ES8311已有多项关断；GPIO46低。只读诊断版已刷入，本轮未实施外设待机，不能许诺节电幅度。


## 2026-10-15 睡眠v1动画合并发布

睡眠v1、最新日常呼吸与弹跳层已同步并应用刷入，既有电源参数及Wi-Fi策略沿用。新增头部像素处理以pet_sleep CPU客户端短暂获取/释放，不在睡眠循环长期持锁。隐藏场景同时暂停普通/睡眠呼吸及头部下垂，时间补偿恢复。入睡/睡眠/醒来各10秒隐藏模拟通过，真机睡眠/醒来状态通过；未进行本次耗电对照，不报告续航收益。见[SLEEP_V1.md](SLEEP_V1.md)。

## 2026-10-19 软件计步候选版

1.2.0默认worker改为每80ms读取QMI加速度并运行Bangle.js算法；传感器±2g/62.5Hz、LPF2，陀螺仪与硬件计步关闭。只有读数/计算/存储时持AWAKE，等待释放，Wi-Fi策略不变，无默认高频日志。显式60秒采集会增加日志负载，不用于功耗对比。相比旧每2秒读硬件计数会增加主控唤醒，尚无功耗改善证据；FIFO批量读取尚未实现。构建/主机测试通过；随后应用刷写/哈希及92秒USB启动、面板休眠后采样通过。USB阻止实际CPU自动轻睡眠，电池侧等时开/关对比与轻睡眠采样连续性均待验收。见[技术说明](../docs/reference/software-steps-port-20261019.md)。

## 2026-12-27 黑屏深度轻睡眠（唤醒降频与事件化）

新增独立编译开关 `WATCH_OPT_DEEP_IDLE`（默认 ON，受 `WATCH_POWER_ENABLED` 总控），针对黑屏息屏期间仍存在的 ~43.5 次/秒高频唤醒逐项降频或事件化：

- **LVGL 空闲睡眠上限**：`main.c` 改用 `bsp_display_start_with_config()`，将 `task_max_sleep_ms` 从 500ms 提至 30000ms（触摸已走 GPIO38 事件中断）。
- **单次触发电平中断 + 事件型 LVGL 输入设备**：`watch_power.c` 保留 `GPIO0(LOW_LEVEL)` / `GPIO10(HIGH_LEVEL)` 轻睡眠电平唤醒配置，在已有 GPIO ISR 服务上挂载一次性中断（进 ISR 即 `gpio_intr_disable` 防长按中断风暴），并通过未占用的 `LV_INDEV_TYPE_ENCODER` 事件模式设备调用 `lvgl_port_task_wake` 即时唤醒 LVGL 任务（零新增 FreeRTOS 任务、零改动 `esp_lvgl_port`、不重置不活动计时）。
- **BOOT (50ms) / PWR (100ms) 按键事件化**：黑屏且未插 USB 时暂停 BOOT 50ms 定时器与 PWR 100ms I2C 轮询并布防对应中断；触发后进入 1.5s 消抖/AXP `0x49` 短按确认窗口，未唤醒且按键释放后自动重新暂停并布防；插 USB 时保留 100ms PWR 轮询与 1s 时钟；若 `watch_panel_wake()` 失败保持定时器运行确保重试按键可用。
- **主时钟 `tick_cb` 黑屏降频**：黑屏无 USB 时从 1000ms 拉长至 30000ms，并跳过隐藏的 `watch_home_clock_update()` 布局重算；SNTP 校时完成时主动触发 `WATCH_WAKE_TIME` 立即写 RTC；亮屏瞬间恢复 1000ms 并即时刷新桌面时间与步数。
- **软件计步黑屏动静自适应**：沿用已验证的 QMI8658 `0x30` 读数（不引入未在 Rev 7C 核验的 FIFO 握手）；黑屏且连续静止 ≥8s（三轴 L1 变化 <900 LSB 且无新步数、非采集状态）后降为 1000ms (1Hz) 巡检，一旦检测到晃动/姿态变化、亮屏或诊断/采集请求，通过 `xTaskNotifyGive` 立即恢复 80ms (12.5Hz) 计步（静止态不增加 `s_gaps`、保持 `s_available=true`）。
- **Wi-Fi 保持连接下切 `WIFI_PS_MAX_MODEM`**：黑屏切 `MAX_MODEM`，亮屏及扫描/连接阶段切回 `MIN_MODEM`，严格保留既有默认联网与离线超时策略，不擅自断网；不修改充电参数，暂不开启 `CONFIG_PM_POWER_DOWN_PERIPHERAL_IN_LIGHT_SLEEP`。

验证边界：主机回归 `sh firmware/tests/power/run.sh`（`policy` + `deep_idle`）、`sh firmware/tests/steps/run.sh`、`sh firmware/tests/settings_ui/run.sh`、`sh firmware/tests/panel/run.sh` 与 `test_host.c` 全部 PASS；当前环境无 USB 真机连接，尚未完成 ESP-IDF 5.4.2 固件构建、电池态 GPIO10/GPIO0 物理唤醒实测与等时电流 A/B 对照（不声称未经测量的续航增加小时数）。
