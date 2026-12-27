#!/usr/bin/python3
"""Pure-stdlib visual regression comparator, invariant checker, and HTML report generator.

Zero third-party dependencies (works directly with macOS /usr/bin/python3).
"""
import argparse
import base64
import datetime
import hashlib
import html
import json
import struct
import sys
import zlib
from pathlib import Path

W, H, CORNER_R = 410, 502, 111


def build_watch_mask():
    """Precompute visible rounded-rectangle pixel mask (DISPLAY_SAFE_AREA.md 111px model)."""
    mask = bytearray(W * H)
    r2 = CORNER_R * CORNER_R
    for y in range(H):
        in_y = y < CORNER_R or y > H - CORNER_R
        cy = CORNER_R if y < CORNER_R else (H - CORNER_R)
        dy2 = (y - cy) * (y - cy) if in_y else 0
        row = y * W
        for x in range(W):
            if in_y and (x < CORNER_R or x > W - CORNER_R):
                cx = CORNER_R if x < CORNER_R else (W - CORNER_R)
                dx = x - cx
                if dx * dx + dy2 > r2:
                    continue
            mask[row + x] = 1
    return bytes(mask)


WATCH_MASK = build_watch_mask()


def read_ppm(path: Path):
    data = path.read_bytes()
    if not data.startswith(b"P6"):
        raise ValueError(f"Not a binary P6 PPM: {path}")
    idx = 2
    tokens = []
    n = len(data)
    while len(tokens) < 3 and idx < n:
        while idx < n and data[idx] in b" \t\r\n":
            idx += 1
        if idx < n and data[idx] == ord("#"):
            while idx < n and data[idx] != ord("\n"):
                idx += 1
            continue
        start = idx
        while idx < n and data[idx] not in b" \t\r\n":
            idx += 1
        tokens.append(int(data[start:idx]))
    idx += 1  # single whitespace after maxval
    w, h, maxv = tokens
    if w != W or h != H or maxv != 255:
        raise ValueError(f"Unexpected PPM header {w}x{h} max={maxv} in {path}")
    rgb = data[idx:]
    if len(rgb) != W * H * 3:
        raise ValueError(f"Truncated PPM payload in {path}: {len(rgb)}")
    return rgb


def _png_chunk(tag: bytes, payload: bytes) -> bytes:
    crc = zlib.crc32(tag + payload) & 0xFFFFFFFF
    return struct.pack(">I", len(payload)) + tag + payload + struct.pack(">I", crc)


def encode_png_rgb(rgb: bytes, w: int = W, h: int = H) -> bytes:
    stride = w * 3
    raw = bytearray((stride + 1) * h)
    for y in range(h):
        dst = y * (stride + 1)
        raw[dst] = 0  # filter type 0 (None)
        raw[dst + 1 : dst + 1 + stride] = rgb[y * stride : (y + 1) * stride]
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)
    idat = zlib.compress(bytes(raw), level=6)
    return (
        b"\x89PNG\r\n\x1a\n"
        + _png_chunk(b"IHDR", ihdr)
        + _png_chunk(b"IDAT", idat)
        + _png_chunk(b"IEND", b"")
    )


def decode_png_rgb(data: bytes):
    if not data.startswith(b"\x89PNG\r\n\x1a\n"):
        raise ValueError("Not a PNG")
    pos = 8
    w = h = 0
    idat_parts = []
    while pos + 8 <= len(data):
        length, tag = struct.unpack(">I4s", data[pos : pos + 8])
        payload = data[pos + 8 : pos + 8 + length]
        pos += 12 + length
        if tag == b"IHDR":
            w, h, bit_depth, color_type, comp, filt, interlace = struct.unpack(">IIBBBBB", payload)
            if (bit_depth, color_type, comp, filt, interlace) != (8, 2, 0, 0, 0):
                raise ValueError(f"Unsupported PNG format: {bit_depth}/{color_type}/{interlace}")
        elif tag == b"IDAT":
            idat_parts.append(payload)
        elif tag == b"IEND":
            break
    raw = zlib.decompress(b"".join(idat_parts))
    stride = w * 3
    out = bytearray(w * h * 3)
    prev = bytes(stride)
    src = 0
    for y in range(h):
        ftype = raw[src]
        src += 1
        line = bytearray(raw[src : src + stride])
        src += stride
        if ftype == 0:
            pass
        elif ftype == 1:  # Sub
            for i in range(3, stride):
                line[i] = (line[i] + line[i - 3]) & 0xFF
        elif ftype == 2:  # Up
            for i in range(stride):
                line[i] = (line[i] + prev[i]) & 0xFF
        elif ftype == 3:  # Average
            for i in range(stride):
                left = line[i - 3] if i >= 3 else 0
                line[i] = (line[i] + ((left + prev[i]) >> 1)) & 0xFF
        elif ftype == 4:  # Paeth
            for i in range(stride):
                a = line[i - 3] if i >= 3 else 0
                b = prev[i]
                c = prev[i - 3] if i >= 3 else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                line[i] = (line[i] + pr) & 0xFF
        else:
            raise ValueError(f"Unsupported PNG filter {ftype}")
        out[y * stride : (y + 1) * stride] = line
        prev = bytes(line)
    return w, h, bytes(out)


def apply_bezel_mask(rgb: bytes) -> bytes:
    """Apply 111px rounded bezel mask (matching status_preview.c) for human inspection."""
    out = bytearray(rgb)
    for i, vis in enumerate(WATCH_MASK):
        if not vis:
            p = i * 3
            out[p] = 28
            out[p + 1] = 28
            out[p + 2] = 32
    return bytes(out)


def diff_frames(base_rgb: bytes, curr_rgb: bytes, pixel_tol: int = 6):
    """Compare visible watch pixels and produce a 4x amplified red heatmap diff PNG."""
    diff_img = bytearray(W * H * 3)
    vis_count = 0
    changed_count = 0
    abs_sum = 0
    max_delta = 0

    for i, vis in enumerate(WATCH_MASK):
        p = i * 3
        if not vis:
            diff_img[p] = 24
            diff_img[p + 1] = 24
            diff_img[p + 2] = 28
            continue
        vis_count += 1
        cr, cg, cb = curr_rgb[p], curr_rgb[p + 1], curr_rgb[p + 2]
        dr = abs(cr - base_rgb[p])
        dg = abs(cg - base_rgb[p + 1])
        db = abs(cb - base_rgb[p + 2])
        abs_sum += dr + dg + db
        dmax = dr if dr >= dg and dr >= db else (dg if dg >= db else db)
        if dmax > max_delta:
            max_delta = dmax
        if dmax > pixel_tol:
            changed_count += 1
            amp = min(255, 96 + dmax * 4)
            diff_img[p] = amp
            diff_img[p + 1] = min(220, dmax * 2)
            diff_img[p + 2] = 36
        else:
            # Subtle dimmed grayscale context so changed pixels stand out clearly
            gray = (cr * 30 + cg * 59 + cb * 11) // 320
            diff_img[p] = gray
            diff_img[p + 1] = gray
            diff_img[p + 2] = gray

    mae = abs_sum / (vis_count * 3.0) if vis_count else 0.0
    changed_pct = (changed_count * 100.0) / vis_count if vis_count else 0.0
    return {
        "mae": round(mae, 4),
        "changed_pct": round(changed_pct, 4),
        "max_delta": int(max_delta),
        "changed_px": int(changed_count),
        "visible_px": int(vis_count),
    }, bytes(diff_img)


def check_invariants(m: dict):
    """Evaluate semantic and visual quality invariants on one captured scene."""
    checks = []

    def add(name, ok, detail):
        checks.append({"name": name, "ok": bool(ok), "detail": detail})

    add("scene_ready", m["ready"], "ready=true" if m["ready"] else "scene init failed")
    add(
        "rounded_safe_area",
        m["label_safe_violations"] == 0 and m["hit_center_safe"],
        f"labels={m['labels_checked']} viol={m['label_safe_violations']} hit_center_safe={m['hit_center_safe']}",
    )
    add(
        "frame_not_blank",
        m["std_luma"] >= 8.0 and m["mean_luma"] >= 2.0,
        f"mean={m['mean_luma']:.1f} std={m['std_luma']:.1f}",
    )

    min_contrast = 8.0 if not m["is_pet_screen"] else 1.80
    add(
        "clock_readability",
        m["clock_contrast_ratio"] >= min_contrast,
        f"contrast={m['clock_contrast_ratio']:.2f} (min {min_contrast:.2f})",
    )

    if m["is_pet_screen"]:
        add(
            "chick_visible",
            m["chick_yellow_px"] >= 200,
            f"chick_yellow_px={m['chick_yellow_px']} (>=200)",
        )

    sid = m["id"]
    if sid == "12_night_coop_sleep":
        add("night_mode_active", m["night"] is True, f"night={m['night']}")
    elif sid == "05_rain_shelter":
        add("rain_weather_active", m["weather"] == 2, f"weather={m['weather']}")
    elif sid == "06_after_rain_puddle":
        add("after_rain_active", m["weather"] == 3, f"weather={m['weather']}")
    elif sid == "10_catch_butterfly":
        add(
            "butterfly_active",
            m["catch_active"] and (not m["catch_firefly"]),
            f"active={m['catch_active']} firefly={m['catch_firefly']}",
        )
    elif sid == "11_night_catch_firefly":
        add(
            "firefly_active",
            m["catch_active"] and m["catch_firefly"],
            f"active={m['catch_active']} firefly={m['catch_firefly']}",
        )
    return checks


def to_data_uri(png_bytes: bytes) -> str:
    return "data:image/png;base64," + base64.b64encode(png_bytes).decode("ascii")


def generate_html_report(report_path: Path, summary: dict, rows: list):
    cards_html = []
    for r in rows:
        status = r["status"]
        badge_cls = "pass" if status == "PASS" else ("warn" if status == "WARN" else "fail")
        checks_pills = []
        for c in r["checks"]:
            cls = "ok" if c["ok"] else "bad"
            icon = "✓" if c["ok"] else "✗"
            checks_pills.append(
                f'<span class="pill {cls}" title="{html.escape(c["detail"])}">'
                f'{icon} {html.escape(c["name"])}: {html.escape(c["detail"])}</span>'
            )
        diff_meta = r.get("diff")
        if diff_meta:
            diff_text = (
                f"MAE {diff_meta['mae']:.3f} · 变更像素 {diff_meta['changed_pct']:.2f}% "
                f"({diff_meta['changed_px']}/{diff_meta['visible_px']}) · MaxΔ {diff_meta['max_delta']}"
            )
        else:
            diff_text = "首次建立基线（无历史对照）"

        base_img_html = (
            f'<img src="{r["base_uri"]}" alt="baseline">'
            if r.get("base_uri")
            else '<div class="empty-slot">无历史基线</div>'
        )
        diff_img_html = (
            f'<img src="{r["diff_uri"]}" alt="diff">'
            if r.get("diff_uri")
            else '<div class="empty-slot">基线更新模式</div>'
        )
        cards_html.append(f"""
        <section class="card" data-status="{status}">
          <div class="card-head">
            <div>
              <span class="badge {badge_cls}">{status}</span>
              <strong>{html.escape(r['id'])}</strong>
              <span class="subtitle">{html.escape(r['title'])}</span>
            </div>
            <div class="diff-meta">{html.escape(diff_text)}</div>
          </div>
          <div class="tri-grid">
            <figure><figcaption>基线 Baseline (111px 圆角)</figcaption>{base_img_html}</figure>
            <figure><figcaption>当前 Current (111px 圆角)</figcaption><img src="{r['curr_uri']}" alt="current"></figure>
            <figure><figcaption>差分热力 Diff (4× 放大)</figcaption>{diff_img_html}</figure>
          </div>
          <div class="pills">{''.join(checks_pills)}</div>
        </section>""")

    page = f"""<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<title>小鸡手表 · 自动化视觉回归报告</title>
<style>
  :root {{ --bg:#0d1016; --card:#161b24; --line:#273041; --txt:#e7edf7; --mut:#94a3b8;
           --ok:#22c55e; --warn:#f59e0b; --fail:#ef4444; }}
  * {{ box-sizing:border-box; }}
  body {{ margin:0; padding:24px; background:var(--bg); color:var(--txt);
          font:14px/1.5 -apple-system,BlinkMacSystemFont,"SF Pro Text","PingFang SC",sans-serif; }}
  header {{ display:flex; flex-wrap:wrap; justify-content:space-between; align-items:flex-end;
            gap:16px; border-bottom:1px solid var(--line); padding-bottom:16px; margin-bottom:20px; }}
  h1 {{ margin:0; font-size:20px; }}
  .meta {{ color:var(--mut); font-size:12px; }}
  .kpis {{ display:flex; flex-wrap:wrap; gap:10px; margin-bottom:16px; }}
  .kpi {{ background:var(--card); border:1px solid var(--line); border-radius:10px; padding:10px 14px; min-width:120px; }}
  .kpi b {{ display:block; font-size:18px; }}
  .filters {{ display:flex; gap:8px; margin-bottom:16px; }}
  .filters button {{ background:var(--card); color:var(--txt); border:1px solid var(--line);
                     border-radius:8px; padding:6px 12px; cursor:pointer; }}
  .filters button.active {{ border-color:#60a5fa; background:#1e293b; }}
  .card {{ background:var(--card); border:1px solid var(--line); border-radius:12px;
           padding:14px; margin-bottom:16px; }}
  .card-head {{ display:flex; flex-wrap:wrap; justify-content:space-between; align-items:center;
                gap:8px; margin-bottom:12px; }}
  .subtitle {{ color:var(--mut); margin-left:8px; }}
  .diff-meta {{ font-family:ui-monospace,SFMono-Regular,Menlo,monospace; font-size:12px; color:#cbd5e1; }}
  .badge {{ display:inline-block; padding:2px 8px; border-radius:6px; font-weight:700; font-size:12px; margin-right:8px; }}
  .badge.pass {{ background:rgba(34,197,94,.18); color:var(--ok); }}
  .badge.warn {{ background:rgba(245,158,11,.18); color:var(--warn); }}
  .badge.fail {{ background:rgba(239,68,68,.2); color:var(--fail); }}
  .tri-grid {{ display:grid; grid-template-columns:repeat(3,minmax(180px,240px)); gap:14px; justify-content:start; }}
  figure {{ margin:0; text-align:center; }}
  figcaption {{ font-size:12px; color:var(--mut); margin-bottom:6px; }}
  figure img {{ width:100%; border-radius:20px; border:1px solid var(--line); display:block; background:#111; }}
  .empty-slot {{ height:260px; display:flex; align-items:center; justify-content:center; color:var(--mut);
                 border:1px dashed var(--line); border-radius:20px; }}
  .pills {{ display:flex; flex-wrap:wrap; gap:6px; margin-top:12px; }}
  .pill {{ font-size:12px; padding:3px 8px; border-radius:6px; font-family:ui-monospace,Menlo,monospace; }}
  .pill.ok {{ background:rgba(34,197,94,.12); color:#86efac; }}
  .pill.bad {{ background:rgba(239,68,68,.2); color:#fca5a5; font-weight:700; }}
</style>
</head>
<body>
<header>
  <div>
    <h1>小鸡手表 · 自动化视觉回归报告</h1>
    <div class="meta">生成时间：{html.escape(summary['generated_at'])} · 模式：{html.escape(summary['mode'])} · 分辨率 410×502 (圆角 111px / 安全内缩 8px) · 素材包 {summary['pack_bytes']:,} B</div>
  </div>
</header>
<div class="kpis">
  <div class="kpi"><span class="meta">总场景</span><b>{summary['total']}</b></div>
  <div class="kpi"><span class="meta">PASS</span><b style="color:var(--ok)">{summary['passed']}</b></div>
  <div class="kpi"><span class="meta">WARN</span><b style="color:var(--warn)">{summary['warned']}</b></div>
  <div class="kpi"><span class="meta">FAIL</span><b style="color:var(--fail)">{summary['failed']}</b></div>
  <div class="kpi"><span class="meta">最大 MAE</span><b>{summary['max_mae']:.3f}</b></div>
  <div class="kpi"><span class="meta">安全区违规</span><b>{summary['safe_violations']}</b></div>
</div>
<div class="filters">
  <button class="active" onclick="filterCards('ALL',this)">全部 ({summary['total']})</button>
  <button onclick="filterCards('FAIL',this)">FAIL ({summary['failed']})</button>
  <button onclick="filterCards('WARN',this)">WARN ({summary['warned']})</button>
  <button onclick="filterCards('PASS',this)">PASS ({summary['passed']})</button>
</div>
{''.join(cards_html)}
<script>
function filterCards(st, btn) {{
  document.querySelectorAll('.filters button').forEach(b => b.classList.remove('active'));
  btn.classList.add('active');
  document.querySelectorAll('.card').forEach(c => {{
    c.style.display = (st === 'ALL' || c.dataset.status === st) ? '' : 'none';
  }});
}}
</script>
</body>
</html>
"""
    report_path.write_text(page, encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--work-dir", type=Path, required=True)
    parser.add_argument("--baseline-dir", type=Path, required=True)
    parser.add_argument("--update-baseline", action="store_true")
    parser.add_argument("--mae-fail", type=float, default=4.0)
    parser.add_argument("--mae-warn", type=float, default=0.5)
    parser.add_argument("--changed-fail-pct", type=float, default=5.0)
    parser.add_argument("--changed-warn-pct", type=float, default=0.5)
    args = parser.parse_args()

    metrics_path = args.work_dir / "metrics.json"
    metrics_doc = json.loads(metrics_path.read_text(encoding="utf-8"))
    scenes = metrics_doc["scenes"]

    frames_out = args.work_dir / "frames"
    diffs_out = args.work_dir / "diffs"
    frames_out.mkdir(parents=True, exist_ok=True)
    diffs_out.mkdir(parents=True, exist_ok=True)

    base_frames_dir = args.baseline_dir / "frames"
    if args.update_baseline:
        base_frames_dir.mkdir(parents=True, exist_ok=True)

    rows = []
    manifest_scenes = []
    passed = warned = failed = 0
    max_mae = 0.0
    total_safe_viol = 0
    pack_bytes = 0

    for m in scenes:
        sid = m["id"]
        if m["pack_bytes"]:
            pack_bytes = m["pack_bytes"]
        raw_rgb = read_ppm(args.work_dir / "raw" / f"{sid}.ppm")
        raw_png = encode_png_rgb(raw_rgb)
        masked_png = encode_png_rgb(apply_bezel_mask(raw_rgb))
        (frames_out / f"{sid}.png").write_bytes(masked_png)

        sha256 = hashlib.sha256(raw_rgb).hexdigest()
        checks = check_invariants(m)
        inv_ok = all(c["ok"] for c in checks)
        total_safe_viol += m["label_safe_violations"]

        diff_meta = None
        base_uri = None
        diff_uri = None
        base_file = base_frames_dir / f"{sid}.png"

        if args.update_baseline:
            base_file.write_bytes(raw_png)
            base_uri = to_data_uri(masked_png)
            status = "PASS" if inv_ok else "FAIL"
        else:
            if not base_file.exists():
                checks.append({
                    "name": "baseline_exists",
                    "ok": False,
                    "detail": f"missing {base_file.name}; run --update-baseline",
                })
                inv_ok = False
                status = "FAIL"
            else:
                bw, bh, base_rgb = decode_png_rgb(base_file.read_bytes())
                if bw != W or bh != H:
                    raise ValueError(f"Baseline dimension mismatch {bw}x{bh} for {sid}")
                diff_meta, diff_rgb = diff_frames(base_rgb, raw_rgb)
                diff_png = encode_png_rgb(diff_rgb)
                (diffs_out / f"{sid}.png").write_bytes(diff_png)
                base_uri = to_data_uri(encode_png_rgb(apply_bezel_mask(base_rgb)))
                diff_uri = to_data_uri(diff_png)
                max_mae = max(max_mae, diff_meta["mae"])

                if not inv_ok or diff_meta["mae"] > args.mae_fail or diff_meta["changed_pct"] > args.changed_fail_pct:
                    status = "FAIL"
                elif diff_meta["mae"] > args.mae_warn or diff_meta["changed_pct"] > args.changed_warn_pct:
                    status = "WARN"
                else:
                    status = "PASS"

        if status == "PASS":
            passed += 1
        elif status == "WARN":
            warned += 1
        else:
            failed += 1

        rows.append({
            "id": sid,
            "title": m["title"],
            "status": status,
            "checks": checks,
            "diff": diff_meta,
            "curr_uri": to_data_uri(masked_png),
            "base_uri": base_uri,
            "diff_uri": diff_uri,
        })
        manifest_scenes.append({
            "id": sid,
            "title": m["title"],
            "raw_rgb_sha256": sha256,
            "clock_contrast_ratio": m["clock_contrast_ratio"],
            "mean_luma": m["mean_luma"],
            "chick_yellow_px": m["chick_yellow_px"],
            "label_safe_violations": m["label_safe_violations"],
        })

    now_str = datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    summary = {
        "generated_at": now_str,
        "mode": "update-baseline" if args.update_baseline else "verify",
        "pack_bytes": pack_bytes,
        "total": len(scenes),
        "passed": passed,
        "warned": warned,
        "failed": failed,
        "max_mae": round(max_mae, 4),
        "safe_violations": total_safe_viol,
    }

    if args.update_baseline:
        manifest = {
            "updated_at": now_str,
            "pack_bytes": pack_bytes,
            "scenes": manifest_scenes,
        }
        (args.baseline_dir / "manifest.json").write_text(
            json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
        )

    summary_out = {
        "summary": summary,
        "scenes": [
            {
                "id": r["id"],
                "title": r["title"],
                "status": r["status"],
                "diff": r["diff"],
                "checks": r["checks"],
            }
            for r in rows
        ],
    }
    (args.work_dir / "summary.json").write_text(
        json.dumps(summary_out, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )
    report_path = args.work_dir / "report.html"
    generate_html_report(report_path, summary, rows)

    for r in rows:
        d = r["diff"]
        d_str = f"mae={d['mae']:.3f} chg={d['changed_pct']:.2f}%" if d else "baseline-updated"
        bad = [c["name"] for c in r["checks"] if not c["ok"]]
        bad_str = f" FAIL={bad}" if bad else ""
        print(f"  [{r['status']:4s}] {r['id']:<22s} {d_str}{bad_str}")

    print(
        f"\nVisual regression ({summary['mode']}): "
        f"{passed} PASS, {warned} WARN, {failed} FAIL | max_mae={max_mae:.4f} | report: {report_path}"
    )
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
