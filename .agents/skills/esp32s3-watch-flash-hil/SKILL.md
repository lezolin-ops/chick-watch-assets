---
name: esp32s3-watch-flash-hil
description: >-
  Build, audit, app-only flash, recover from download mode, and run live USB HIL
  verification for the Waveshare ESP32-S3-Touch-AMOLED-2.06 chick-watch firmware
  (ESP-IDF 5.4.2). Use whenever compiling real-device firmware, flashing via USB,
  debugging boot panics/stack overflows, or verifying Wi-Fi/TLS/audio/IMU on hardware.
---

# ESP32-S3 手表固件编译、刷写与 HIL 真机验证手册

## 1. 环境初始化（必须按此顺序）

```sh
export PATH="$PWD/tools/venv/bin:$PATH"
source /Users/Zhuanz1/esp/esp-idf-5.4/export.sh
```

> 所有离线 Python 工具（`hil_check.py`、`pack_backgrounds.py`、`pack_peck.py`）使用 `/usr/bin/python3`，避免本机 PATH 中的 Python 3.14 静默退出。

## 2. 刷前检查与备份保护

1. 核对三项 BSP 板级补丁均已在位（切勿反向实际执行）：
   ```sh
   for p in qspi_flush_completion.patch fixed_portrait_memory.patch panel_handle_access.patch; do
     git apply --reverse --check "firmware/patches/$p" && echo "OK: $p"
   done
   ```
2. 检测端口与芯片容量，核对机内 `0x10000` 是否匹配已有备份；必要时备份分区表与 24 KB NVS（`0x8000` 长度 `0x7000`）：
   ```sh
   ls /dev/cu.usbmodem*
   esptool.py --chip esp32s3 -p /dev/cu.usbmodem101 -b 460800 read_flash 0x8000 0x7000 firmware/backup/pet_watch_partition_nvs_$(date +%Y%m%d).bin
   ```

## 3. 压缩固件编译与审计

若修改了 `firmware/sdkconfig.defaults`，先删除旧 `firmware/sdkconfig` 再重建，防止旧配置覆盖新默认值：

```sh
idf.py -C firmware -B firmware/build \
  -D PET_PACK_RESOURCES=ON -D CHICK_USE_VEC_PET=ON \
  -D WATCH_ENABLE_POWER_MANAGEMENT=ON -D WATCH_OPT_DEEP_IDLE=ON build
/usr/bin/python3 firmware/tools/hil_check.py --audit-build
shasum -a 256 firmware/build/pet_watch.bin
```

核对：`PET_USE_PACKED_ASSETS=1`、`resource_manifest.json` 往返通过、`pet_watch.bin` 远小于 10 MiB 分区上限。

## 4. 仅刷应用分区（保留 Bootloader / 分区表 / NVS）

```sh
esptool.py --chip esp32s3 -p /dev/cu.usbmodem101 -b 460800 \
  --before default_reset --after hard_reset write_flash -z \
  --flash_mode dio --flash_size 32MB --flash_freq 80m \
  0x10000 firmware/build/pet_watch.bin
```

### 故障恢复：循环重启或卡在下载模式
- **快速重启循环无法自动握手**：请用户拔掉 USB → 按住 `BOOT` 键不松 → 重新插回 USB（1 秒后松开），改用 `--before no_reset` 刷写。
- **手动下载模式刷完停在 `boot:0x23 (DOWNLOAD)`**：无需反复拔插，先用看门狗软复位退出下载模式：
  ```sh
  esptool.py --chip esp32s3 -p /dev/cu.usbmodem101 --before no_reset --after watchdog_reset chip_id
  ```

## 5. 真机 HIL 门禁与连网复核

```sh
/usr/bin/python3 firmware/tools/hil_check.py \
  --audit-build --port auto --reset --boot-wait 12 --require-device \
  --expect-boot --expect-hil-probe --expect-sleep --expect-steps \
  --save-log firmware/backup/startup_$(date +%Y%m%d).log
```

- **通过门槛**：13/13 PASS、0 Panic/重启、内部 SRAM 空闲 ≥30 KB（最低 ≥20 KB）、空闲电源锁全 0。
- **崩溃定位**：若出现 `Backtrace`，立即用 `xtensa-esp32s3-elf-addr2line -pfiaC -e firmware/build/pet_watch.elf <addrs>` 解码栈帧。
- **连网任务必测**：涉及 Wi-Fi / HTTPS / TLS 改动时，拿 IP 后须额外监听 15–30 秒确认无连网瞬态栈溢出重启。
