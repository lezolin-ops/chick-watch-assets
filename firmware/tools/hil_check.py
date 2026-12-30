#!/usr/bin/python3
"""Hardware-in-the-Loop (HIL) self-check and release gate tool for chick-watch.

Supports:
  1. Offline asset & firmware build audit (--audit-build)
  2. Live USB serial HIL probe against ESP32-S3 watch (--port auto|/dev/cu.usbmodem...)
  3. Offline serial log replay verification (--replay path/to/boot.log)
  4. Equal-time battery power regression check (--power-old a.csv --power-new b.csv)

Zero third-party Python dependencies required on macOS/Linux (uses pyserial if
installed, otherwise falls back to POSIX termios/select).
"""
import argparse
import datetime
import fcntl
import glob
import hashlib
import json
import os
import re
import runpy
import select
import struct
import sys
import termios
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FIRMWARE_DIR = ROOT / "firmware"
ASSETS_VEC_DIR = FIRMWARE_DIR / "assets_vec"
PARTITIONS_CSV = FIRMWARE_DIR / "partitions.csv"

REQUIRED_I2C_CHIPS = {"QMI8658", "ES8311", "ES7210"}

FATAL_PATTERNS = [
    ("guru_meditation", re.compile(r"Guru Meditation Error", re.I)),
    ("backtrace", re.compile(r"\bBacktrace:")),
    ("abort", re.compile(r"abort\(\) was called")),
    ("esp_error_check", re.compile(r"ESP_ERROR_CHECK failed")),
    ("assert_failed", re.compile(r"assert failed:")),
    ("mem_fault", re.compile(r"\b(LoadProhibited|StoreProhibited|InstrFetchProhibited)\b")),
    ("stack_overflow", re.compile(r"Stack overflow|Stack canary watchpoint")),
    ("task_wdt", re.compile(r"Task watchdog got triggered")),
    ("psram_alloc_fail", re.compile(r"PSRAM allocation failed")),
    ("pack_invalid", re.compile(r"CHIK v3 asset pack invalid")),
    ("coop_decode_fail", re.compile(r"coop_sleep background decode failed")),
]


def _check(name: str, status: str, detail: str, data=None) -> dict:
    item = {"name": name, "status": status, "detail": detail}
    if data is not None:
        item["data"] = data
    return item


def parse_size_str(raw: str) -> int:
    s = raw.strip().upper()
    if s.startswith("0X"):
        return int(s, 16)
    if s.endswith("M"):
        return int(float(s[:-1]) * 1024 * 1024)
    if s.endswith("K"):
        return int(float(s[:-1]) * 1024)
    return int(s)


def parse_factory_partition_bytes(csv_path: Path = PARTITIONS_CSV):
    if not csv_path.exists():
        return None
    for line in csv_path.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        parts = [p.strip() for p in line.split(",")]
        if len(parts) >= 5 and parts[0] == "factory":
            return parse_size_str(parts[4])
    return None


def audit_assets() -> list:
    checks = []
    pack_path = ASSETS_VEC_DIR / "chick_alpha_assets.bin"
    if not pack_path.exists():
        checks.append(_check("asset_chik_pack", "FAIL", f"missing {pack_path}"))
    else:
        blob = pack_path.read_bytes()
        if len(blob) < 32 or blob[:4] != b"CHIK":
            checks.append(_check("asset_chik_pack", "FAIL", f"invalid CHIK magic ({len(blob)} B)"))
        else:
            version, clip_count = struct.unpack_from("<HH", blob, 4)
            max_px, max_rle = struct.unpack_from("<II", blob, 12)
            md5 = hashlib.md5(blob).hexdigest()
            if version != 3 or clip_count < 11 or max_px == 0:
                checks.append(
                    _check(
                        "asset_chik_pack",
                        "FAIL",
                        f"unexpected header v{version} clips={clip_count} max_px={max_px}",
                    )
                )
            else:
                checks.append(
                    _check(
                        "asset_chik_pack",
                        "PASS",
                        f"CHIK v{version}, {clip_count} clips, {len(blob):,} B, md5={md5[:10]}",
                        {"version": version, "clips": clip_count, "bytes": len(blob), "md5": md5, "max_frame_px": max_px, "max_rle_buf": max_rle},
                    )
                )

    coop_path = ASSETS_VEC_DIR / "bg_coop_sleep.bin"
    if not coop_path.exists():
        checks.append(_check("asset_coop_bg", "FAIL", f"missing {coop_path}"))
    else:
        blob = coop_path.read_bytes()
        if len(blob) < 16 or blob[:4] != b"CBG1":
            checks.append(_check("asset_coop_bg", "FAIL", f"invalid CBG1 header ({len(blob)} B)"))
        else:
            w, h, raw_len, def_len = struct.unpack_from("<HHII", blob, 4)
            if (w, h) != (410, 502) or raw_len != 410 * 502 * 2 or 16 + def_len > len(blob):
                checks.append(_check("asset_coop_bg", "FAIL", f"bad CBG1 {w}x{h} raw={raw_len} def={def_len}"))
            else:
                md5 = hashlib.md5(blob).hexdigest()
                checks.append(
                    _check(
                        "asset_coop_bg",
                        "PASS",
                        f"CBG1 {w}x{h}, {len(blob):,} B, md5={md5[:10]}",
                        {"width": w, "height": h, "bytes": len(blob), "md5": md5},
                    )
                )
    return checks


def audit_build(build_dir: Path) -> list:
    checks = audit_assets()
    part_bytes = parse_factory_partition_bytes()
    if part_bytes:
        checks.append(_check("partition_table", "PASS", f"factory partition = {part_bytes / (1024*1024):.2f} MiB ({part_bytes:,} B)"))
    else:
        checks.append(_check("partition_table", "FAIL", f"factory partition not found in {PARTITIONS_CSV}"))

    cache_path = build_dir / "CMakeCache.txt"
    if not cache_path.exists():
        checks.append(
            _check(
                "firmware_build_artifacts",
                "SKIP",
                f"no ESP-IDF build found at {build_dir} (run idf.py build before flashing)",
            )
        )
        return checks

    cache_txt = cache_path.read_text(encoding="utf-8", errors="replace")
    def cache_flag(key: str):
        m = re.search(rf"^{re.escape(key)}:BOOL=(.+)$", cache_txt, re.M)
        return m.group(1).strip() if m else None

    flags = {
        "PET_PACK_RESOURCES": cache_flag("PET_PACK_RESOURCES"),
        "CHICK_USE_VEC_PET": cache_flag("CHICK_USE_VEC_PET"),
        "WATCH_ENABLE_POWER_MANAGEMENT": cache_flag("WATCH_ENABLE_POWER_MANAGEMENT"),
    }
    bad_flags = [f"{k}={v}" for k, v in flags.items() if v != "ON"]
    if bad_flags:
        checks.append(_check("cmake_release_flags", "FAIL", "non-release flags: " + ", ".join(bad_flags), flags))
    else:
        checks.append(_check("cmake_release_flags", "PASS", "PET_PACK_RESOURCES=ON, CHICK_USE_VEC_PET=ON, POWER_MGMT=ON", flags))

    manifest_path = build_dir / "generated" / "resource_manifest.json"
    if manifest_path.exists():
        try:
            man = json.loads(manifest_path.read_text(encoding="utf-8"))
            count = len(man) if isinstance(man, (list, dict)) else 0
            checks.append(_check("packed_resource_manifest", "PASS", f"{manifest_path.name} valid ({count} items)"))
        except Exception as exc:
            checks.append(_check("packed_resource_manifest", "FAIL", f"invalid manifest JSON: {exc}"))
    else:
        checks.append(_check("packed_resource_manifest", "FAIL", f"missing {manifest_path}"))

    app_bin = None
    flasher_args = build_dir / "flasher_args.json"
    if flasher_args.exists():
        try:
            fa = json.loads(flasher_args.read_text(encoding="utf-8"))
            rel = fa.get("app", {}).get("file")
            if rel:
                cand = build_dir / rel
                if cand.exists():
                    app_bin = cand
        except Exception:
            pass
    if app_bin is None:
        bins = [p for p in build_dir.glob("*.bin") if p.name not in ("bootloader.bin", "partition-table.bin")]
        if bins:
            app_bin = max(bins, key=lambda p: p.stat().st_size)

    if app_bin is None:
        checks.append(_check("app_binary_size", "FAIL", f"no app .bin found in {build_dir}"))
    else:
        size = app_bin.stat().st_size
        if part_bytes:
            free = part_bytes - size
            pct = free * 100.0 / part_bytes
            if free < 0:
                st = "FAIL"
            elif pct < 10.0:
                st = "WARN"
            else:
                st = "PASS"
            checks.append(
                _check(
                    "app_binary_size",
                    st,
                    f"{app_bin.name} = {size:,} B ({size/(1024*1024):.2f} MiB), headroom {free:,} B ({pct:.1f}%)",
                    {"file": str(app_bin), "bytes": size, "partition_bytes": part_bytes, "headroom_pct": round(pct, 2)},
                )
            )
        else:
            checks.append(_check("app_binary_size", "PASS", f"{app_bin.name} = {size:,} B"))
    return checks


def analyze_hil_log(
    text: str,
    expect_boot: bool = False,
    expect_sleep_roundtrip: bool = False,
    expect_steps: bool = False,
    expect_hil_probe: bool = False,
) -> list:
    checks = []

    # 1. Crash / Panic / Reboot loop guard
    fatal_hits = []
    for tag, pat in FATAL_PATTERNS:
        m = pat.search(text)
        if m:
            fatal_hits.append(tag)
    resets = re.findall(r"rst:0x[0-9a-fA-F]+", text)
    if fatal_hits:
        checks.append(_check("no_crash_or_panic", "FAIL", f"detected fatal signatures: {', '.join(fatal_hits)}", {"hits": fatal_hits}))
    elif len(resets) > 1:
        checks.append(_check("no_crash_or_panic", "FAIL", f"repeated resets detected ({len(resets)}x rst:0x...)", {"resets": resets}))
    else:
        checks.append(_check("no_crash_or_panic", "PASS", f"0 crash signatures, {len(resets)} boot reset(s)"))

    # 2. Boot display & vector engine readiness
    has_display = "display started" in text
    m_vec = re.search(r"vector chick ready:\s*pack\s+(\d+)\s+bytes,\s*PSRAM buffers\s+(\d+)\s*KB", text)
    if expect_boot or has_display or m_vec:
        if has_display and m_vec:
            checks.append(
                _check(
                    "boot_display_and_vec_ready",
                    "PASS",
                    f"display started; vector chick pack={int(m_vec.group(1)):,} B, PSRAM={m_vec.group(2)} KB",
                    {"pack_bytes": int(m_vec.group(1)), "psram_kb": int(m_vec.group(2))},
                )
            )
        else:
            missing = []
            if not has_display:
                missing.append("display started")
            if not m_vec:
                missing.append("vector chick ready")
            checks.append(_check("boot_display_and_vec_ready", "FAIL", "missing boot milestones: " + ", ".join(missing)))

    # 3. I2C peripheral read-only snapshot (IDLE_BEGIN..IDLE_END)
    if "IDLE_BEGIN,boot" in text:
        if "IDLE_END,boot" not in text:
            checks.append(_check("i2c_idle_diag", "FAIL", "truncated IDLE_BEGIN,boot snapshot (missing IDLE_END,boot)"))
        else:
            seen_ok = set()
            reg_errors = []
            unavail = []
            for line in text.splitlines():
                if line.startswith("IDLE_REG,boot,"):
                    parts = line.split(",")
                    if len(parts) >= 6:
                        seen_ok.add(parts[2])
                elif line.startswith("IDLE_REG_ERROR,boot,"):
                    reg_errors.append(line)
                elif line.startswith("IDLE_DEVICE,boot,"):
                    parts = line.split(",")
                    if len(parts) >= 5 and parts[2] in REQUIRED_I2C_CHIPS:
                        unavail.append(f"{parts[2]}:{parts[4]}")
            missing_chips = sorted(REQUIRED_I2C_CHIPS - seen_ok)
            if reg_errors or unavail or missing_chips:
                checks.append(
                    _check(
                        "i2c_idle_diag",
                        "FAIL",
                        f"I2C errors={len(reg_errors)} unavail={unavail} missing={missing_chips}",
                        {"reg_errors": reg_errors[:5], "unavail": unavail, "missing": missing_chips},
                    )
                )
            else:
                checks.append(_check("i2c_idle_diag", "PASS", f"I2C OK: {', '.join(sorted(seen_ok))}"))

    # 4. Battery log protocol integrity (if emitted on USB connect)
    if "BATLOG_BEGIN," in text:
        if "BATLOG_END" not in text:
            checks.append(_check("batlog_integrity", "FAIL", "truncated BATLOG dump (missing BATLOG_END)"))
        else:
            bad_rows = 0
            row_count = 0
            in_block = False
            for line in text.splitlines():
                if line.startswith("BATLOG_BEGIN,"):
                    in_block = True
                elif line.startswith("BATLOG_END"):
                    in_block = False
                elif in_block and line.startswith("BATLOG,"):
                    row_count += 1
                    vals = line.split(",")[1:]
                    if len(vals) not in (11, 13):
                        bad_rows += 1
            if bad_rows:
                checks.append(_check("batlog_integrity", "FAIL", f"{bad_rows}/{row_count} malformed BATLOG rows"))
            else:
                checks.append(_check("batlog_integrity", "PASS", f"complete BATLOG dump ({row_count} records)"))

    # 5. USB sleep/wake FSM roundtrip
    phases = [int(x) for x in re.findall(r"pet_sleep:\s*(?:manual\s+(?:enter|exit);\s*)?phase=(\d+)", text)]
    enter_phases = [int(x) for x in re.findall(r"pet_sleep:\s*manual enter;\s*phase=(\d+)", text)]
    exit_phases = [int(x) for x in re.findall(r"pet_sleep:\s*manual exit;\s*phase=(\d+)", text)]
    if expect_sleep_roundtrip or enter_phases or exit_phases:
        ok_enter = any(p in (1, 2) for p in enter_phases)
        ok_exit = any(p in (0, 3) for p in exit_phases)
        if ok_enter and ok_exit:
            checks.append(
                _check(
                    "sleep_usb_roundtrip",
                    "PASS",
                    f"PET_SLEEP -> phase={enter_phases}, PET_WAKE -> phase={exit_phases}",
                    {"all_phases": phases},
                )
            )
        else:
            checks.append(
                _check(
                    "sleep_usb_roundtrip",
                    "FAIL",
                    f"incomplete sleep roundtrip (enter={enter_phases}, exit={exit_phases}, all={phases})",
                )
            )

    # 6. IMU / Pedometer online check (STEPS_STATUS)
    m_step = re.search(
        r"STEP_STATUS\s+software=(\d+)\s+total=(\d+)\s+samples=(\d+)\s+gaps=(\d+)\s+errors=(\d+)(?:\s+slow=\d+\s+slow_polls=\d+)?(?:\s+wrist_wakes=\d+)?\s+ax=(-?\d+)\s+ay=(-?\d+)\s+az=(-?\d+)",
        text,
    )
    if expect_steps or m_step:
        if not m_step:
            checks.append(_check("steps_imu_online", "FAIL", "no STEP_STATUS response received"))
        else:
            sw, total, samples, gaps, errs, ax, ay, az = map(int, m_step.groups())
            accel_nonzero = (ax != 0 or ay != 0 or az != 0)
            if errs > 0 or not accel_nonzero:
                checks.append(
                    _check(
                        "steps_imu_online",
                        "FAIL",
                        f"IMU error or dead bus: errors={errs} accel=({ax},{ay},{az}) samples={samples}",
                    )
                )
            else:
                checks.append(
                    _check(
                        "steps_imu_online",
                        "PASS",
                        f"IMU live: total={total} samples={samples} errors=0 accel=({ax},{ay},{az})",
                    )
                )

    # 7. HIL_PROBE memory watermarks, readiness & power-lock audit
    m_hil = re.search(r"^HIL_HEALTH,(.+)$", text, re.M)
    if expect_hil_probe or m_hil:
        if not m_hil:
            checks.append(
                _check(
                    "hil_probe_health",
                    "WARN",
                    "firmware did not reply to HIL_PROBE (legacy firmware compat mode; flash latest build to enable)",
                )
            )
        else:
            kv = {}
            for pair in m_hil.group(1).strip().split(","):
                if "=" in pair:
                    k, v = pair.split("=", 1)
                    kv[k.strip()] = int(v.strip())
            issues = []
            if kv.get("ready", 0) != 1:
                issues.append(f"ready={kv.get('ready')}")
            if kv.get("heap_free", 0) < 32768:
                issues.append(f"heap_free={kv.get('heap_free')} < 32KB")
            if kv.get("heap_min", 0) < 20480:
                issues.append(f"heap_min={kv.get('heap_min')} < 20KB")
            if kv.get("psram_free", 0) < 524288:
                issues.append(f"psram_free={kv.get('psram_free')} < 512KB")
            if kv.get("psram_min", 0) < 262144:
                issues.append(f"psram_min={kv.get('psram_min')} < 256KB")
            if kv.get("cpu_clients", 0) >= 2:
                issues.append(f"cpu_clients={kv.get('cpu_clients')} (possible power-lock leak)")
            summary = (
                f"ready={kv.get('ready')} heap={kv.get('heap_free',0)//1024}KB(min {kv.get('heap_min',0)//1024}KB) "
                f"psram={kv.get('psram_free',0)//1024}KB(min {kv.get('psram_min',0)//1024}KB) "
                f"locks(cpu={kv.get('cpu_clients',0)},awake={kv.get('awake_clients',0)},net={kv.get('net_clients',0)})"
            )
            if issues:
                checks.append(_check("hil_probe_health", "FAIL", "; ".join(issues) + " | " + summary, kv))
            else:
                checks.append(_check("hil_probe_health", "PASS", summary, kv))

    return checks


class PosixSerial:
    """Minimal zero-dependency POSIX serial driver for macOS/Linux USB-CDC/JTAG."""

    TIOCMGET = 0x4004746A if sys.platform == "darwin" else 0x5415
    TIOCMSET = 0x8004746D if sys.platform == "darwin" else 0x5418
    TIOCM_DTR = 0x002
    TIOCM_RTS = 0x004

    def __init__(self, port: str, baud: int = 115200):
        self.port = port
        self.baud = baud
        self.fd = -1
        self._pyserial = None

    def __enter__(self):
        try:
            import serial  # type: ignore

            self._pyserial = serial.Serial(self.port, self.baud, timeout=0.1)
            return self
        except Exception:
            self._pyserial = None

        self.fd = os.open(self.port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        attrs = termios.tcgetattr(self.fd)
        attrs[0] = 0  # iflag
        attrs[1] = 0  # oflag
        attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
        attrs[3] = 0  # lflag (raw)
        speed = getattr(termios, f"B{self.baud}", termios.B115200)
        attrs[4] = speed
        attrs[5] = speed
        attrs[6][termios.VMIN] = 0
        attrs[6][termios.VTIME] = 0
        termios.tcsetattr(self.fd, termios.TCSANOW, attrs)
        return self

    def __exit__(self, exc_type, exc, tb):
        if self._pyserial is not None:
            self._pyserial.close()
        elif self.fd >= 0:
            os.close(self.fd)
            self.fd = -1

    def reset_device(self):
        if self._pyserial is not None:
            self._pyserial.setDTR(False)
            self._pyserial.setRTS(True)
            time.sleep(0.15)
            self._pyserial.setRTS(False)
            return
        try:
            buf = bytearray(4)
            fcntl.ioctl(self.fd, self.TIOCMGET, buf, True)
            bits = struct.unpack("I", buf)[0]
            bits = (bits & ~self.TIOCM_DTR) | self.TIOCM_RTS
            fcntl.ioctl(self.fd, self.TIOCMSET, struct.pack("I", bits))
            time.sleep(0.15)
            bits &= ~self.TIOCM_RTS
            fcntl.ioctl(self.fd, self.TIOCMSET, struct.pack("I", bits))
        except OSError:
            pass

    def write_line(self, cmd: str):
        payload = (cmd + "\n").encode("ascii")
        if self._pyserial is not None:
            self._pyserial.write(payload)
            self._pyserial.flush()
        else:
            os.write(self.fd, payload)

    def read_until(self, timeout_s: float, stop_marker: str = None) -> str:
        chunks = []
        deadline = time.monotonic() + timeout_s
        while time.monotonic() < deadline:
            if self._pyserial is not None:
                data = self._pyserial.read(4096)
            else:
                rem = max(0.02, min(0.15, deadline - time.monotonic()))
                rlist, _, _ = select.select([self.fd], [], [], rem)
                data = os.read(self.fd, 4096) if rlist else b""
            if data:
                chunks.append(data.decode("utf-8", errors="replace"))
                if stop_marker and stop_marker in "".join(chunks):
                    break
        return "".join(chunks)


def discover_watch_port():
    patterns = ["/dev/cu.usbmodem*", "/dev/ttyACM*", "/dev/ttyUSB*"]
    found = []
    for pat in patterns:
        found.extend(sorted(glob.glob(pat)))
    return found[0] if found else None


def run_live_hil(port: str, baud: int, do_reset: bool, boot_wait: float, log_out: Path = None):
    raw_log = []
    with PosixSerial(port, baud) as dev:
        if do_reset:
            dev.reset_device()
            raw_log.append(dev.read_until(boot_wait, stop_marker="IDLE_END,boot"))
            # Give a short settle window after IDLE_END,boot to catch any late init errors
            raw_log.append(dev.read_until(2.5))
        else:
            raw_log.append(dev.read_until(0.6))

        # Probe 1: HIL_PROBE (memory/readiness/power locks)
        dev.write_line("HIL_PROBE")
        raw_log.append(dev.read_until(2.0, stop_marker="HIL_PROBE_END"))

        # Probe 2: STEPS_STATUS (IMU/pedometer online)
        dev.write_line("STEPS_STATUS")
        raw_log.append(dev.read_until(2.0, stop_marker="STEP_STATUS"))

        # Probe 3: PET_SLEEP -> verify -> PET_WAKE -> verify
        dev.write_line("PET_SLEEP_STATUS")
        raw_log.append(dev.read_until(0.8))
        dev.write_line("PET_SLEEP")
        raw_log.append(dev.read_until(1.2, stop_marker="manual enter"))
        dev.write_line("PET_SLEEP_STATUS")
        raw_log.append(dev.read_until(0.8))
        dev.write_line("PET_WAKE")
        raw_log.append(dev.read_until(1.2, stop_marker="manual exit"))
        dev.write_line("PET_SLEEP_STATUS")
        raw_log.append(dev.read_until(0.8))

    full_log = "".join(raw_log)
    if log_out is not None:
        log_out.parent.mkdir(parents=True, exist_ok=True)
        log_out.write_text(full_log, encoding="utf-8")

    return analyze_hil_log(
        full_log,
        expect_boot=do_reset,
        expect_sleep_roundtrip=True,
        expect_steps=True,
        expect_hil_probe=True,
    )


def run_power_compare(old_csv: Path, new_csv: Path, max_increase_pct: float) -> list:
    mod = runpy.run_path(str(FIRMWARE_DIR / "tools" / "compare_power_windows.py"))
    try:
        old_w = mod["read_window"](str(old_csv))
        new_w = mod["read_window"](str(new_csv))
        res = mod["compare"](old_w, new_w)
    except Exception as exc:
        return [_check("power_regression", "FAIL", f"invalid power windows: {exc}")]

    if "current_reduction_fraction" not in res:
        return [_check("power_regression", "WARN", res.get("limitation", "voltage-only comparison"), res)]

    increase_pct = -res["current_reduction_fraction"] * 100.0
    st = "FAIL" if increase_pct > max_increase_pct else "PASS"
    return [
        _check(
            "power_regression",
            st,
            f"mean_current old={old_w['mean_current_ma']:.2f}mA new={new_w['mean_current_ma']:.2f}mA "
            f"delta={increase_pct:+.2f}% (limit +{max_increase_pct:.1f}%)",
            res,
        )
    ]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--audit-build", action="store_true", help="Audit CHIK/CBG1 assets, partitions, and ESP-IDF build")
    parser.add_argument("--build-dir", type=Path, default=FIRMWARE_DIR / "build")
    parser.add_argument("--port", default=None, help="Serial port or 'auto'")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--reset", action="store_true", help="Hardware-reset watch and verify full boot sequence")
    parser.add_argument("--boot-wait", type=float, default=12.0)
    parser.add_argument("--require-device", action="store_true", help="Exit non-zero if no USB watch is connected")
    parser.add_argument("--replay", type=Path, default=None, help="Replay and validate a saved serial log file")
    parser.add_argument("--expect-boot", action="store_true")
    parser.add_argument("--expect-hil-probe", action="store_true")
    parser.add_argument("--expect-sleep", action="store_true")
    parser.add_argument("--expect-steps", action="store_true")
    parser.add_argument("--power-old", type=Path, default=None)
    parser.add_argument("--power-new", type=Path, default=None)
    parser.add_argument("--max-current-increase-pct", type=float, default=5.0)
    parser.add_argument("--save-log", type=Path, default=None)
    parser.add_argument("--report", type=Path, default=None)
    args = parser.parse_args()

    if not any([args.audit_build, args.port, args.replay, args.power_old]):
        args.audit_build = True
        args.port = "auto"

    checks = []
    if args.audit_build:
        checks.extend(audit_build(args.build_dir))

    if args.replay:
        text = args.replay.read_text(encoding="utf-8", errors="replace")
        checks.extend(
            analyze_hil_log(
                text,
                expect_boot=args.expect_boot,
                expect_sleep_roundtrip=args.expect_sleep,
                expect_steps=args.expect_steps,
                expect_hil_probe=args.expect_hil_probe,
            )
        )

    if args.port:
        port = discover_watch_port() if args.port == "auto" else args.port
        if not port or not Path(port).exists():
            st = "FAIL" if args.require_device else "SKIP"
            checks.append(
                _check(
                    "hil_usb_device",
                    st,
                    "no ESP32-S3 USB watch detected on /dev/cu.usbmodem* (connect watch via USB-C and re-run)",
                )
            )
        else:
            checks.append(_check("hil_usb_device", "PASS", f"connected on {port}"))
            try:
                checks.extend(run_live_hil(port, args.baud, args.reset, args.boot_wait, args.save_log))
            except Exception as exc:
                checks.append(_check("hil_serial_session", "FAIL", f"serial error on {port}: {exc}"))

    if args.power_old and args.power_new:
        checks.extend(run_power_compare(args.power_old, args.power_new, args.max_current_increase_pct))

    counts = {"PASS": 0, "WARN": 0, "FAIL": 0, "SKIP": 0}
    for c in checks:
        counts[c["status"]] = counts.get(c["status"], 0) + 1
        print(f"  [{c['status']:4s}] {c['name']:<28s} {c['detail']}")

    report = {
        "generated_at": datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S"),
        "counts": counts,
        "checks": checks,
    }
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")

    print(
        f"\nHIL check summary: {counts['PASS']} PASS, {counts['WARN']} WARN, "
        f"{counts['SKIP']} SKIP, {counts['FAIL']} FAIL"
    )
    sys.exit(1 if counts["FAIL"] > 0 else 0)


if __name__ == "__main__":
    main()
