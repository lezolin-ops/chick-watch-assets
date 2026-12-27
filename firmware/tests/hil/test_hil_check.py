#!/usr/bin/python3
"""Unit tests for firmware/tools/hil_check.py covering healthy, fault, panic, and legacy logs."""
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "firmware" / "tools"))
import hil_check  # noqa: E402


HEALTHY_LOG = """
ESP-ROM:esp32s3-20210327
rst:0x1 (POWERON),boot:0x8 (SPI_FAST_FLASH_BOOT)
I (512) pet_watch: display started, creating pet
I (610) chick_vec: vector chick ready: pack 3352422 bytes, PSRAM buffers 734 KB
IDLE_BEGIN,boot,read_only
IDLE_REG,boot,QMI8658,0x6b,0x00,0x05
IDLE_REG,boot,ES8311,0x18,0x00,0x1f
IDLE_REG,boot,ES7210,0x40,0x00,0x00
IDLE_DEVICE,boot,QMI8658_ALT,0x6a,unavailable,ESP_ERR_NOT_FOUND
IDLE_END,boot
BATLOG_BEGIN,1
BATLOG,1,1766793600,10,4120,94,1,0,50,0,1,0,255,0
BATLOG_END
HIL_PROBE_BEGIN
HIL_HEALTH,ready=1,night=0,paused=0,sleep_phase=0,fsm_state=0,weather=0,catch_active=0,pack_bytes=3352422,uptime_ms=14500,heap_free=165000,heap_min=128000,psram_free=6800000,psram_min=6500000,cpu_clients=0,awake_clients=1,net_clients=0,screen_mode=0,time_valid=1
HIL_PROBE_END
I (15100) watch_steps: STEP_STATUS software=1 total=42 samples=120 gaps=0 errors=0 ax=120 ay=-45 az=16320 ts=15000
I (16200) pet_sleep: manual enter; phase=1
I (17400) pet_sleep: manual exit; phase=3
"""


def by_name(checks):
    return {c["name"]: c for c in checks}


def test_healthy_full_session():
    res = by_name(
        hil_check.analyze_hil_log(
            HEALTHY_LOG,
            expect_boot=True,
            expect_sleep_roundtrip=True,
            expect_steps=True,
            expect_hil_probe=True,
        )
    )
    for name, item in res.items():
        assert item["status"] == "PASS", f"Expected PASS for {name}, got {item}"


def test_panic_and_bootloop_detection():
    panic_log = HEALTHY_LOG + "\nGuru Meditation Error: Core  0 panic'ed (LoadProhibited)\nBacktrace: 0x42001234\n"
    res = by_name(hil_check.analyze_hil_log(panic_log, expect_boot=True))
    assert res["no_crash_or_panic"]["status"] == "FAIL"

    loop_log = HEALTHY_LOG + "\nrst:0xc (RTC_SW_CPU_RST),boot:0x8\n"
    res2 = by_name(hil_check.analyze_hil_log(loop_log, expect_boot=True))
    assert res2["no_crash_or_panic"]["status"] == "FAIL"


def test_i2c_and_batlog_failures():
    bad_i2c = HEALTHY_LOG.replace(
        "IDLE_REG,boot,QMI8658,0x6b,0x00,0x05",
        "IDLE_REG_ERROR,boot,QMI8658,0x6b,0x00,ESP_ERR_TIMEOUT",
    )
    res = by_name(hil_check.analyze_hil_log(bad_i2c))
    assert res["i2c_idle_diag"]["status"] == "FAIL"

    trunc_bat = HEALTHY_LOG.replace("BATLOG_END", "")
    res2 = by_name(hil_check.analyze_hil_log(trunc_bat))
    assert res2["batlog_integrity"]["status"] == "FAIL"


def test_hil_probe_memory_and_lock_guard():
    low_mem = HEALTHY_LOG.replace("heap_free=165000", "heap_free=12000").replace("cpu_clients=0", "cpu_clients=2")
    res = by_name(hil_check.analyze_hil_log(low_mem, expect_hil_probe=True))
    assert res["hil_probe_health"]["status"] == "FAIL"
    assert "heap_free" in res["hil_probe_health"]["detail"]
    assert "cpu_clients" in res["hil_probe_health"]["detail"]


def test_legacy_firmware_compat():
    legacy = "\n".join(line for line in HEALTHY_LOG.splitlines() if not line.startswith("HIL_"))
    res = by_name(hil_check.analyze_hil_log(legacy, expect_boot=True, expect_hil_probe=True))
    assert res["hil_probe_health"]["status"] == "WARN"
    assert res["boot_display_and_vec_ready"]["status"] == "PASS"


def test_dead_imu_detection():
    dead_imu = HEALTHY_LOG.replace("ax=120 ay=-45 az=16320", "ax=0 ay=0 az=0")
    res = by_name(hil_check.analyze_hil_log(dead_imu, expect_steps=True))
    assert res["steps_imu_online"]["status"] == "FAIL"


def test_build_audit_and_partition_headroom():
    # Real workspace asset + partition audit must pass
    real = by_name(hil_check.audit_build(ROOT / "firmware" / "build"))
    assert real["asset_chik_pack"]["status"] == "PASS", real["asset_chik_pack"]
    assert real["asset_coop_bg"]["status"] == "PASS", real["asset_coop_bg"]
    assert real["partition_table"]["status"] == "PASS", real["partition_table"]

    # Synthetic ESP-IDF build dir: test both passing and oversized firmware binary
    with tempfile.TemporaryDirectory() as td:
        bdir = Path(td)
        (bdir / "CMakeCache.txt").write_text(
            "PET_PACK_RESOURCES:BOOL=ON\nCHICK_USE_VEC_PET:BOOL=ON\nWATCH_ENABLE_POWER_MANAGEMENT:BOOL=ON\n"
        )
        (bdir / "generated").mkdir()
        (bdir / "generated" / "resource_manifest.json").write_text('{"entries": 4}\n')
        (bdir / "pet_watch.bin").write_bytes(b"\x00" * (4 * 1024 * 1024))
        ok_res = by_name(hil_check.audit_build(bdir))
        assert ok_res["cmake_release_flags"]["status"] == "PASS"
        assert ok_res["packed_resource_manifest"]["status"] == "PASS"
        assert ok_res["app_binary_size"]["status"] == "PASS"

        # Now flip PET_PACK_RESOURCES=OFF and exceed 10M partition -> must FAIL both
        (bdir / "CMakeCache.txt").write_text(
            "PET_PACK_RESOURCES:BOOL=OFF\nCHICK_USE_VEC_PET:BOOL=ON\nWATCH_ENABLE_POWER_MANAGEMENT:BOOL=ON\n"
        )
        (bdir / "pet_watch.bin").write_bytes(b"\x00" * (11 * 1024 * 1024))
        bad_res = by_name(hil_check.audit_build(bdir))
        assert bad_res["cmake_release_flags"]["status"] == "FAIL"
        assert bad_res["app_binary_size"]["status"] == "FAIL"


def main():
    tests = [
        test_healthy_full_session,
        test_panic_and_bootloop_detection,
        test_i2c_and_batlog_failures,
        test_hil_probe_memory_and_lock_guard,
        test_legacy_firmware_compat,
        test_dead_imu_detection,
        test_build_audit_and_partition_headroom,
    ]
    for fn in tests:
        fn()
        print(f"  [PASS] {fn.__name__}")
    print(f"ALL {len(tests)} HIL SELF-CHECK UNIT TESTS PASSED!")


if __name__ == "__main__":
    main()
