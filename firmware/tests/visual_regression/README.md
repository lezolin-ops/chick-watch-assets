# 自动化视觉回归与硬件在环（HIL）自检

## 一键总控命令

```sh
# 1. 全量本地门禁（主机 ASan/UBSan 单测 + 13 场景无头视觉回归 + HIL 单测 + 资源/构建审计 + 自动感应 USB 手表）
sh firmware/tests/run_all.sh

# 2. 有意修改视觉效果后，复核 build/visual_regression/report.html 并刷新黄金基线
sh firmware/tests/visual_regression/run.sh --update-baseline

# 3. 真机发布前强制在环验收（硬复位采集完整启动日志 + I2C + 计步 + 睡眠闭环 + HIL_PROBE 内存/电源锁）
/usr/bin/python3 firmware/tools/hil_check.py --audit-build --port auto --reset --require-device \
    --save-log build/hil_boot.log --report build/hil_report.json

# 4. 离线回放任意保存的真机串口日志
/usr/bin/python3 firmware/tools/hil_check.py --replay build/hil_boot.log \
    --expect-boot --expect-hil-probe --expect-sleep --expect-steps
```

## 1. 无头视觉回归（`firmware/tests/visual_regression/`）

- **单一真源**：`capture.c` 直接链接固件真实 `chick_scene.c`、`pet.c`、`watch_home_clock.c` 与 `liblvgl.a`，以无窗口内存帧缓冲和确定性 33ms 虚拟时钟渲染 13 个关键场景（晨光/正午/晚霞/月夜/阵雨避雨/雨后水洼/啄地/45° 梳羽/打盹/抓蝴蝶/月夜拍萤火虫/夜间鸡舍/纯黑待机表盘），重复运行逐像素确定（`MAE = 0.000`）。
- **视觉不变式**：
  - **111px/103px 圆角安全区**：逐控件校验所有可见文字标签四角及小鸡交互中心点，0 违规。
  - **顶部时钟可读性对比度**：实测时钟字形与局部背景亮度对比度（宠物主屏 ≥ 1.80，纯黑待机 ≥ 8.0），防亮天/屋顶压字。
  - **活性与场景语义**：非纯色黑屏、小鸡像素在场、夜间/雨天/蝴蝶/萤火虫状态准确。
- **黄金基线与报告**：基线存放在 `baseline/frames/*.png` 与 `baseline/manifest.json`；每次比对自动生成离线单文件 HTML 报告 `build/visual_regression/report.html`（三栏并排：基线 / 111px 圆角当前帧 / 4× 放大红热力差分图）。

## 2. 硬件在环自检（`firmware/tools/hil_check.py` + 固件 `HIL_PROBE`）

- **零功耗侵入固件探针**：在 `firmware/main/watch_clock.c` 的 USB 串口手工命令循环中新增只读命令 `HIL_PROBE`，零后台任务、零新增定时器、零常驻日志；仅在收到串口指令时返回 `HIL_HEALTH`（场景就绪态、包体积、内部 DRAM/PSRAM 空闲与最低水位、电源锁客户端计数）及 `watch_power_dump_clients()`。兼容未烧录新命令的旧固件（降级为 `WARN`）。
- **7 项真机门禁**：零 Panic/重启循环守卫、显示与向量包就绪、`IDLE_BEGIN..IDLE_END` I2C 外设检查（QMI8658 / ES8311 / ES7210）、`BATLOG` 完整性、`PET_SLEEP`/`PET_WAKE` USB 闭环、`STEPS_STATUS` IMU 在线且非全零、`HIL_PROBE` 内存水位与电源锁泄漏检查。
- **离线构建门禁**：核对 `CHIK v3` 与 `CBG1` 素材完整性、`partitions.csv` 10 MiB 分区余量，以及存在 ESP-IDF 构建目录时的 `PET_PACK_RESOURCES=ON` / 压缩清单 / 镜像体积。支持通过 `--power-old` / `--power-new` 接入等时功耗窗口回归。
