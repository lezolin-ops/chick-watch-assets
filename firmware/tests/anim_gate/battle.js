#!/usr/bin/env node
// Motion gate for docs/battle_prototype.html. Plays every move frame by frame on a fixed
// 33 ms clock and checks the numeric rules of docs/design/animation-production-standard.md.
//
//   node battle.js                   all moves, report in build/anim_gate/
//   node battle.js --only 螳螂        only cases whose name contains the text
//   node battle.js --no-media        skip videos and contact sheets
const fs = require("fs");
const http = require("http");
const path = require("path");
const { spawnSync } = require("child_process");
const { chromium } = require("playwright");

const ROOT = path.resolve(__dirname, "../../..");
const DOCS = path.join(ROOT, "docs");
const OUT = path.join(ROOT, "build/anim_gate");
const argv = process.argv.slice(2);
const ONLY = argv.includes("--only") ? argv[argv.indexOf("--only") + 1] : "";
const MEDIA = !argv.includes("--no-media");

const FRAME_MS = 100 / 3;
const W = 410, H = 502;
const BOSSES = ["岩石甲虫", "青刃螳螂", "俯冲小鸟"];
const BOSS_SHEETS = ["battle_beetle_sheet.png", "battle_mantis_sheet.png", "battle_bird_sheet.png"];
const CHICK_SHEET = "battle_chick_sheet.png";

// Limits, explained in the standard. Change them there first.
const RULE = {
  cell: 160, margin: 4, baseline: 151, baselineTol: 1, poseIouMax: 0.85, poseAreaSpread: 0.30, eyeDist: 6,
  leadMs: 500,
  jumpPx: 72, jumpAcrossPx: 48, turnDeg: 40,
  volumeMin: 0.75, volumeMax: 1.30,
  idleFootDrift: 1,
  hudBottom: 92, hudFrames: 2,
  homePx: 8, homeScale: 0.05, homeDeg: 3,
  flashDelta: 0.10, flashPerSecond: 3,
  textOverlap: 0.15, textOverlapFrames: 3,
  safeR: 103, safeC: 111, safeEdge: 8
};
const BANNED_TEXT = /霸王鸡|探险鸡|幼雏|[A-Za-z]{2,}/;

const apply = (m, x, y) => [m[0] * x + m[2] * y + m[4], m[1] * x + m[3] * y + m[5]];
function relative(cam, m) {
  const det = cam[0] * cam[3] - cam[1] * cam[2];
  const inv = [cam[3] / det, -cam[1] / det, -cam[2] / det, cam[0] / det];
  const mul = (x, y) => [inv[0] * x + inv[2] * y, inv[1] * x + inv[3] * y];
  const [a, b] = mul(m[0], m[1]);
  const [c, d] = mul(m[2], m[3]);
  const [e, f] = mul(m[4] - cam[4], m[5] - cam[5]);
  return [a, b, c, d, e, f];
}
function insideSafeArea(x, y) {
  if (x < RULE.safeEdge || x > W - RULE.safeEdge || y < RULE.safeEdge || y > H - RULE.safeEdge) return false;
  const cx = x < RULE.safeC ? RULE.safeC : x > W - RULE.safeC ? W - RULE.safeC : null;
  const cy = y < RULE.safeC ? RULE.safeC : y > H - RULE.safeC ? H - RULE.safeC : null;
  return cx === null || cy === null || Math.hypot(x - cx, y - cy) <= RULE.safeR;
}
const bounds = (pts) => [Math.min(...pts.map((p) => p[0])), Math.min(...pts.map((p) => p[1])), Math.max(...pts.map((p) => p[0])), Math.max(...pts.map((p) => p[1]))];
const corners = (m, b) => [apply(m, b[0], b[1]), apply(m, b[2], b[1]), apply(m, b[0], b[3]), apply(m, b[2], b[3])];
const overlap = (a, b) => Math.max(0, Math.min(a[2], b[2]) - Math.max(a[0], b[0])) * Math.max(0, Math.min(a[3], b[3]) - Math.max(a[1], b[1]));
const area = (b) => (b[2] - b[0]) * (b[3] - b[1]);

// The fighting sprite is the last opaque, non-avatar draw of its sheet: ghosts are translucent
// and drawn earlier, HUD avatars are scaled to half size.
function actor(frame, sheet) {
  const hits = frame.sprites.filter((s) => s.sheet === sheet && s.alpha > 0.95 && s.dw > 100);
  if (!hits.length) return null;
  const s = hits[hits.length - 1];
  const m = relative(frame.camera, s.m);
  const scaleX = Math.hypot(m[0], m[1]);
  const scaleY = Math.hypot(m[2], m[3]);
  const foot = apply(m, 0, s.dy + s.dh * (sheet === CHICK_SHEET ? 690 / 700 : 1) * (sheet === CHICK_SHEET ? 1 : 152 / 160));
  return { x: m[4], y: m[5], foot, scaleX, scaleY, deg: Math.atan2(m[1], m[0]) * 180 / Math.PI, pose: Math.round(s.sx / s.sw), sprite: s };
}

async function openPage(browser, url) {
  const page = await browser.newPage({ viewport: { width: 1180, height: 900 }, deviceScaleFactor: 1 });
  const errors = [];
  page.on("console", (m) => { if (m.type() === "error" && !/favicon/.test(m.location().url)) errors.push(m.text()); });
  page.on("pageerror", (e) => errors.push(String(e)));
  await page.addInitScript({ path: path.join(__dirname, "hooks.js") });
  await page.goto(url);
  await page.waitForFunction(() => { const s = window.__CHICK_BATTLE__.getState(); return s.arenaBgReady && s.chickSheetReady && s.beetleSheetReady && s.mantisSheetReady && s.birdSheetReady; });
  return { page, errors };
}
const step = (page, capture) => page.evaluate(([ms, c]) => window.__GATE__.step(ms, c), [FRAME_MS, capture]);
const call = (page, name, ...args) => page.evaluate(([n, a]) => window.__CHICK_BATTLE__[n](...a), [name, args]);

async function playCase(browser, url, c, capture) {
  const { page, errors } = await openPage(browser, url);
  const frames = [];
  const tick = async () => { const f = await step(page, capture); frames.push(f); return f; };
  await page.evaluate((s) => document.querySelector(`[data-stage="${s}"]`).click(), c.stage);
  if (c.pattern) await page.evaluate(([s, p]) => { const list = window.__CHICK_BATTLE__.STAGE_PATTERNS[s]; list.length = 0; list.push({ ...p, halfHpOnly: false }); }, [c.stage, c.pattern]);
  let f = await tick();
  if (f.state.mode === "INTRO") { await call(page, "startBattle"); f = await tick(); }
  const dom = await page.evaluate(() => {
    const o = document.getElementById("watchCanvas").getBoundingClientRect();
    const k = 410 / o.width;
    return [...document.querySelectorAll("#watchTapArea button")].filter((b) => b.offsetParent && !b.closest("[hidden]")).map((b) => {
      const r = b.getBoundingClientRect();
      return { text: b.textContent.trim(), box: [(r.left - o.left) * k, (r.top - o.top) * k, (r.right - o.left) * k, (r.bottom - o.top) * k] };
    });
  });

  if (c.kind === "idle") {
    // The loadout screen freezes the fight but keeps the idle animation running.
    await call(page, "openLoadout");
    for (let i = 0; i < 60; i++) await tick();
  } else if (c.kind === "move") {
    let ringFrames = 0, playerFrames = 0, started = false, prevMode = "";
    for (let i = 0; i < 330; i++) {
      f = await tick();
      const { mode } = f.state;
      if (mode === "ENEMY_TELL" && prevMode !== "ENEMY_TELL" && f.state.step === 0) {
        if (started) break;
        started = true;
      }
      prevMode = mode;
      if (mode === "DEFEAT") break;
      ringFrames = mode === "ENEMY_RING" ? ringFrames + 1 : 0;
      playerFrames = mode === "PLAYER_RING" ? playerFrames + 1 : 0;
      const pause = ringFrames && c.pattern.steps[f.state.step].includes("feint") ? 200 : 0;
      if (c.play === "perfect" && ringFrames && ringFrames * FRAME_MS >= f.state.ringMs + pause) await call(page, "input", f.state.wei ? "left" : f.state.dir);
      if (playerFrames * FRAME_MS > 800) await call(page, "perfectNow");
      if (mode === "STAGGER" && i % 6 === 0) await call(page, "input", "right");
    }
  } else {
    for (let i = 0; i < 6; i++) await tick();
    await page.evaluate(([ult, kill]) => {
      const b = window.__CHICK_BATTLE__;
      b.config.ultId = ult;
      if (kill) b.ULTS[ult].beatDmg = [200, 200, 200];
    }, [c.ult, c.kind === "clear"]);
    await call(page, "startUltimateNow");
    let beat = 0;
    for (let i = 0; i < 210; i++) {
      f = await tick();
      if (f.state.mode === "ULT_SWEEP" && beat < 3 && f.state.ultMs >= f.state.ultDots[beat] * f.state.ultTotal) { beat += 1; await call(page, "input", "right"); }
      if (f.state.mode === "ENEMY_TELL") break;
      if (c.kind === "clear" && f.state.mode === "STAGE_CLEAR" && ++beat > 90) break;
    }
  }
  await page.close();
  return { frames, errors, dom };
}

// Highest visible pixel of the sprite on screen; insets hold the transparent rows above each pose.
function topOf(a, inset) {
  const s = a.sprite;
  const k = s.dh / s.sh;
  const empty = inset[`${s.sx},${s.sy}`] * k;
  return a.y + Math.cos(a.deg * Math.PI / 180) * (s.dy + empty) * a.scaleY;
}

async function measureInsets(browser, url) {
  const page = await browser.newPage();
  await page.goto(url);
  const out = {};
  for (const [sheet, w, h] of [[CHICK_SHEET, 124, 140], ...BOSS_SHEETS.map((b) => [b, RULE.cell, RULE.cell])]) {
    out[sheet] = await page.evaluate(async ({ sheet, w, h }) => {
      const img = new Image();
      img.src = sheet;
      await img.decode();
      const c = document.createElement("canvas");
      c.width = img.naturalWidth; c.height = img.naturalHeight;
      const g = c.getContext("2d");
      g.drawImage(img, 0, 0);
      const inset = {};
      for (let y = 0; y + h <= c.height; y += h) for (let x = 0; x + w <= c.width; x += w) {
        const d = g.getImageData(x, y, w, h).data;
        let i = 3;
        while (i < d.length && d[i] <= 32) i += 4;
        inset[`${x},${y}`] = Math.floor((i >> 2) / w);
      }
      return inset;
    }, { sheet, w, h });
  }
  await page.close();
  return out;
}

function judgeMotion(c, run, seen, insets) {
  const bad = [];
  const info = {};
  const { frames } = run;
  const t0 = frames[0].t;
  const at = (f) => `${Math.round(f.t - t0)}ms`;
  const fail = (rule, text, f) => bad.push({ rule, text, at: f ? Math.round(f.t - t0) : null });

  if (run.errors.length) fail("E1", `控制台报错：${run.errors[0]}`);

  // R1 reading time: first changed boss frame until the hit lands
  if (c.kind === "move") {
    let start = null;
    let lead = Infinity;
    frames.forEach((f, i) => {
      const prev = frames[i - 1];
      if (f.state.mode === "ENEMY_TELL" && (!prev || prev.state.mode !== "ENEMY_TELL")) start = f;
      if (prev && prev.state.mode === "ENEMY_RING" && f.state.mode !== "ENEMY_RING" && start) { lead = Math.min(lead, f.t - start.t); start = null; }
    });
    info.leadMs = Math.round(lead);
    if (lead < RULE.leadMs) fail("R1", `读招时间只有 ${Math.round(lead)}ms，低于 ${RULE.leadMs}ms`);
  }

  for (const [who, sheet] of [["小鸡", CHICK_SHEET], [BOSSES[c.stage], BOSS_SHEETS[c.stage]]]) {
    const track = frames.map((f) => actor(f, sheet));
    let worst = { d: 0 }, spin = { d: 0 }, vol = null;
    track.forEach((a, i) => {
      const p = track[i - 1];
      if (!a) return;
      const v = a.scaleX * a.scaleY;
      if (frames[i].state.mode !== "ULT_ANIM" && (v < RULE.volumeMin || v > RULE.volumeMax) && (!vol || Math.abs(Math.log(v)) > Math.abs(Math.log(vol.v)))) vol = { v, f: frames[i] };
      if (!p) return;
      const d = Math.hypot(a.x - p.x, a.y - p.y);
      const from = frames[i - 1].state.mode, to = frames[i].state.mode;
      const limit = from === to ? RULE.jumpPx : RULE.jumpAcrossPx;
      if (d / limit > worst.d / (worst.limit || 1)) worst = { d, limit, f: frames[i], from, to };
      const turn = Math.abs(((a.deg - p.deg + 540) % 360) - 180);
      if (turn > spin.d) spin = { d: turn, f: frames[i] };
    });
    info[`${who}最大位移`] = Math.round(worst.d);
    if (worst.d > worst.limit) fail("M1", `${who}一帧移动 ${Math.round(worst.d)}px（${worst.from}→${worst.to}），上限 ${worst.limit}px`, worst.f);
    if (spin.d > RULE.turnDeg) fail("M2", `${who}一帧转了 ${Math.round(spin.d)}°，上限 ${RULE.turnDeg}°`, spin.f);
    if (vol) fail("M3", `${who}挤压后体积变为 ${vol.v.toFixed(2)} 倍，允许 ${RULE.volumeMin}～${RULE.volumeMax}`, vol.f);

    if (c.kind === "idle" && !(c.stage === 2 && who !== "小鸡")) {
      const ys = track.filter(Boolean).map((a) => a.foot[1]);
      const drift = Math.max(...ys) - Math.min(...ys);
      info[`${who}脚底漂移`] = +drift.toFixed(1);
      if (drift > RULE.idleFootDrift) fail("M4", `${who}待机时脚底上下漂 ${drift.toFixed(1)}px，上限 ${RULE.idleFootDrift}px`);
    }
    const high = track.map((a, i) => ({ a, f: frames[i] })).filter(({ a }) => a && topOf(a, insets[sheet]) < RULE.hudBottom);
    if (high.length >= RULE.hudFrames) {
      const peak = high.reduce((x, y) => topOf(y.a, insets[sheet]) < topOf(x.a, insets[sheet]) ? y : x);
      fail("M6", `${who}飞进顶部血条区 ${high.length} 帧，最高到 y=${Math.round(topOf(peak.a, insets[sheet]))}，不得高于 y=${RULE.hudBottom}`, peak.f);
    }
    const last = track[track.length - 2];
    const base = track[0];
    const ended = frames[frames.length - 1].state.mode === "ENEMY_TELL";
    if (last && base && ended) {
      const off = Math.hypot(last.x - base.x, last.y - base.y);
      const sc = Math.max(Math.abs(last.scaleX - base.scaleX), Math.abs(last.scaleY - base.scaleY));
      const grace = c.stage === 2 && who !== "小鸡" ? 12 : 0;
      if (off > RULE.homePx + grace || sc > RULE.homeScale || Math.abs(last.deg - base.deg) > RULE.homeDeg) fail("M5", `${who}收势后没回到待机位：偏 ${off.toFixed(1)}px，缩放差 ${sc.toFixed(2)}，角度差 ${Math.abs(last.deg - base.deg).toFixed(1)}°`, frames[frames.length - 2]);
    }
  }

  // F1 flashes: opposing whole-screen luminance swings, counted in any one-second window
  const swings = [];
  let ref = frames[0].luma, dir = 0;
  frames.forEach((f) => {
    const d = f.luma - ref;
    if (Math.sign(d) === dir || dir === 0) { if (Math.abs(d) > 0 && dir !== 0) ref = f.luma; }
    if (Math.abs(d) >= RULE.flashDelta && Math.sign(d) !== dir) { dir = Math.sign(d); swings.push(f.t); ref = f.luma; }
  });
  const perSecond = Math.max(0, ...swings.map((t) => swings.filter((u) => u >= t && u < t + 1000).length / 2));
  info["闪光次数每秒"] = perSecond;
  if (perSecond > RULE.flashPerSecond) fail("F1", `1 秒内全屏闪光 ${perSecond} 次，上限 ${RULE.flashPerSecond} 次`);

  // U1/U2/U3 text: overlap, safe area, wording
  const pairs = new Map(), unsafe = new Map(), words = new Set();
  const note = (map, key, f) => { const e = map.get(key) || { n: 0, f }; e.n += 1; map.set(key, e); };
  for (const f of frames) {
    const shown = f.texts.filter((t) => t.alpha > 0.35 && /[\u4e00-\u9fff\dA-Za-z]/.test(t.text)).map((t) => ({ text: t.text.replace(/\d+/g, "#"), raw: t.text, box: bounds(corners(relative(f.camera, t.m), t.box)) }));
    shown.forEach((a, i) => {
      if (BANNED_TEXT.test(a.raw)) words.add(a.raw);
      if (![[0, 1], [2, 1], [0, 3], [2, 3]].every(([x, y]) => insideSafeArea(a.box[x], a.box[y]))) note(unsafe, a.text, f);
      for (const b of shown.slice(i + 1).concat(run.dom)) if (overlap(a.box, b.box) > RULE.textOverlap * Math.min(area(a.box), area(b.box))) note(pairs, `「${a.text}」与「${b.text.replace(/\d+/g, "#")}」`, f);
    });
  }
  for (const [k, e] of pairs) if (e.n >= RULE.textOverlapFrames && !seen.has(k) && (c.kind !== "idle" || seen.add(k))) fail("U1", `文字重叠：${k}，共 ${e.n} 帧`, e.f);
  for (const [k, e] of unsafe) if (e.n >= RULE.textOverlapFrames && !seen.has(k) && (c.kind !== "idle" || seen.add(k))) fail("U2", `文字越出圆角安全区：「${k}」，共 ${e.n} 帧`, e.f);
  if (words.size) fail("U3", `出现英文或禁用词：${[...words].join("、")}`);

  // H1 a weaker vibration must not cancel an unfinished stronger one
  const vib = frames.flatMap((f) => f.vibrations);
  vib.forEach((v, i) => {
    const n = vib[i + 1];
    const len = (e) => e.pattern.reduce((s, x) => s + x, 0);
    if (n && n.t < v.t + len(v) && len(n) < len(v)) fail("H1", `震动被打断：${v.pattern.join("/")} 只播了 ${Math.round(n.t - v.t)}ms 就被 ${n.pattern.join("/")} 顶掉`, { t: v.t });
  });

  info["平均变化像素"] = `${Math.round(100 * frames.reduce((s, f) => s + f.changed, 0) / frames.length)}%`;
  info["单帧最多模糊/滤镜"] = Math.max(...frames.map((f) => f.costly));
  info["时长"] = at(frames[frames.length - 1]);
  return { bad, info };
}

async function judgeSheets(browser, url) {
  const page = await browser.newPage();
  await page.goto(url);
  const html = fs.readFileSync(path.join(DOCS, "battle_prototype.html"), "utf8");
  const eyes = Function(`return {${/const BOSS_EYES = \{([\s\S]*?)\};/.exec(html)[1]}}`)();
  const results = [];
  for (let b = 0; b < BOSSES.length; b++) {
    const m = await page.evaluate(async ({ src, eyes, N }) => {
      const img = new Image();
      img.src = src;
      await img.decode();
      const c = document.createElement("canvas");
      c.width = img.naturalWidth; c.height = img.naturalHeight;
      const g = c.getContext("2d");
      g.drawImage(img, 0, 0);
      const cells = [];
      for (let p = 0; p < 4; p++) {
        const d = g.getImageData(p * N, 0, N, N).data;
        const mask = new Uint8Array(N * N);
        let l = N, t = N, r = -1, bt = -1, n = 0, eye = 1e9;
        for (let i = 0; i < N * N; i++) {
          const x = i % N, y = (i / N) | 0, o = i * 4;
          if (d[o + 3] <= 32) continue;
          mask[i] = 1; n++;
          l = Math.min(l, x); r = Math.max(r, x); t = Math.min(t, y); bt = Math.max(bt, y);
          if (d[o] > 190 && d[o + 1] > 90 && d[o + 1] < 215 && d[o + 2] < 110) eye = Math.min(eye, Math.hypot(x - eyes[p][0], y - eyes[p][1]));
        }
        cells.push({ l, t, r: N - 1 - r, b: bt, n, eye: +eye.toFixed(1), mask });
      }
      const iou = [];
      for (let a = 0; a < 4; a++) for (let z = a + 1; z < 4; z++) {
        let i = 0, u = 0;
        for (let k = 0; k < N * N; k++) { i += cells[a].mask[k] & cells[z].mask[k]; u += cells[a].mask[k] | cells[z].mask[k]; }
        iou.push([a, z, +(i / u).toFixed(2)]);
      }
      return { w: img.naturalWidth, h: img.naturalHeight, iou, cells: cells.map(({ mask, ...x }) => x) };
    }, { src: BOSS_SHEETS[b], eyes: eyes[b], N: RULE.cell });
    const bad = [];
    const fail = (rule, text) => bad.push({ rule, text, at: null });
    if (m.w !== RULE.cell * 4 || m.h !== RULE.cell) fail("S1", `尺寸 ${m.w}×${m.h}，应为 640×160`);
    m.cells.forEach((c, p) => {
      if (Math.min(c.l, c.r, c.t) < RULE.margin) fail("S2", `姿势 ${p} 留白不足：左 ${c.l}、右 ${c.r}、上 ${c.t}px`);
      if (Math.abs(c.b - RULE.baseline) > RULE.baselineTol) fail("S3", `姿势 ${p} 脚底线 y=${c.b}，应为 ${RULE.baseline}±${RULE.baselineTol}`);
      if ((p === 1 || p === 2) && c.eye > RULE.eyeDist) fail("S6", `姿势 ${p} 眼光坐标离琥珀色眼睛 ${c.eye}px，上限 ${RULE.eyeDist}px`);
    });
    m.iou.filter((x) => x[2] > RULE.poseIouMax).forEach((x) => fail("S4", `姿势 ${x[0]} 与 ${x[1]} 剪影重合 ${x[2]}，上限 ${RULE.poseIouMax}`));
    const ns = m.cells.map((c) => c.n);
    const spread = (Math.max(...ns) - Math.min(...ns)) / Math.max(...ns);
    if (spread > RULE.poseAreaSpread) fail("S5", `四姿势面积差 ${Math.round(spread * 100)}%，上限 ${RULE.poseAreaSpread * 100}%`);
    results.push({ name: `精灵 · ${BOSSES[b]}`, bad, info: { 剪影最大重合: Math.max(...m.iou.map((x) => x[2])), 面积差: `${Math.round(spread * 100)}%`, 眼光偏差: m.cells.slice(1, 3).map((c) => c.eye).join("/") } });
  }
  await page.close();
  return results;
}

async function writeMedia(browser, slug, frames) {
  const dir = path.join(OUT, "frames", slug);
  fs.mkdirSync(dir, { recursive: true });
  frames.forEach((f, i) => fs.writeFileSync(path.join(dir, `${String(i).padStart(4, "0")}.jpg`), Buffer.from(f.image.split(",")[1], "base64")));
  const ff = spawnSync("ffmpeg", ["-v", "error", "-y", "-framerate", "30", "-i", path.join(dir, "%04d.jpg"), "-c:v", "libx264", "-pix_fmt", "yuv420p", "-crf", "20", path.join(OUT, `${slug}.mp4`)]);
  const page = await browser.newPage();
  const picks = frames.filter((f, i) => i % 3 === 0).map((f) => ({ image: f.image, label: `${Math.round(f.t - frames[0].t)}ms ${f.state.mode}` }));
  const data = await page.evaluate(async (list) => {
    const cw = 205, ch = 190, cols = 8;
    const c = document.createElement("canvas");
    c.width = cw * cols; c.height = (ch + 16) * Math.ceil(list.length / cols);
    const g = c.getContext("2d");
    g.fillStyle = "#14171d"; g.fillRect(0, 0, c.width, c.height);
    g.font = "11px sans-serif";
    for (let i = 0; i < list.length; i++) {
      const img = new Image();
      img.src = list[i].image;
      await img.decode();
      const x = (i % cols) * cw, y = ((i / cols) | 0) * (ch + 16);
      g.drawImage(img, 0, 110, 410, 380, x, y, cw - 2, ch);
      g.fillStyle = "#e7edf7"; g.fillText(list[i].label, x + 4, y + ch + 12);
    }
    return c.toDataURL("image/jpeg", 0.85);
  }, picks);
  await page.close();
  fs.rmSync(dir, { recursive: true });
  fs.writeFileSync(path.join(OUT, `${slug}.jpg`), Buffer.from(data.split(",")[1], "base64"));
  return !ff.error && ff.status === 0;
}

function writeReport(results) {
  const esc = (s) => String(s).replace(/[&<>"]/g, (c) => `&#${c.charCodeAt(0)};`);
  const failed = results.filter((r) => r.bad.length).length;
  const cards = results.map((r) => `<section class="${r.bad.length ? "bad" : "ok"}"><h2>${r.bad.length ? "未通过" : "通过"} · ${esc(r.name)}</h2>
<ul>${r.bad.map((b) => `<li><b>${b.rule}</b> ${esc(b.text)}${b.at !== null && r.video ? ` <button data-t="${b.at}">看 ${b.at}ms</button>` : ""}</li>`).join("")}</ul>
<p>${Object.entries(r.info).map(([k, v]) => `${esc(k)} ${esc(v)}`).join(" · ")}</p>
${r.video ? `<div class="media"><div><video src="${r.video}" controls muted loop playsinline></video><p><button data-rate="1">原速</button> <button data-rate="0.25">四分之一速</button> <button data-step="-1">上一帧</button> <button data-step="1">下一帧</button></p></div><a href="${r.sheet}"><img src="${r.sheet}" loading="lazy" alt="逐帧图"></a></div>` : ""}</section>`).join("\n");
  fs.writeFileSync(path.join(OUT, "report.html"), `<!doctype html><html lang="zh-CN"><meta charset="utf-8"><title>战斗动画验收报告</title>
<style>body{font:15px/1.6 system-ui,sans-serif;background:#12151b;color:#e7edf7;margin:24px}section{border:1px solid #2b3444;border-left:5px solid #22c55e;border-radius:8px;padding:12px 16px;margin:0 0 16px}section.bad{border-left-color:#ef4444}h2{font-size:17px;margin:0}section>p{color:#9fb0c6}.media{display:flex;gap:16px;align-items:flex-start}video{width:246px;border-radius:30px}.media img{max-width:100%;max-height:420px}button{cursor:pointer}</style>
<h1>战斗动画验收报告</h1><p>${results.length - failed} 项通过，${failed} 项未通过。数值规则不过就不进入人工评审；全过之后再按标准第 5 节看视频。</p>${cards}
<script>document.addEventListener("click",(e)=>{const b=e.target.closest("button");if(!b)return;const v=b.closest("section").querySelector("video");if(b.dataset.rate){v.playbackRate=+b.dataset.rate;v.play()}else{v.pause();v.currentTime=b.dataset.t?b.dataset.t/1000:v.currentTime+b.dataset.step/30}})</script></html>`);
}

(async () => {
  fs.rmSync(OUT, { recursive: true, force: true });
  fs.mkdirSync(OUT, { recursive: true });
  const types = { ".html": "text/html; charset=utf-8", ".png": "image/png", ".jpg": "image/jpeg" };
  const server = http.createServer((req, res) => {
    const file = path.join(DOCS, path.normalize(decodeURIComponent(req.url.split("?")[0])));
    if (!file.startsWith(DOCS) || !fs.statSync(file, { throwIfNoEntry: false })?.isFile()) { res.writeHead(404).end(); return; }
    res.writeHead(200, { "Content-Type": types[path.extname(file)] || "application/octet-stream" }).end(fs.readFileSync(file));
  });
  await new Promise((r) => server.listen(0, "127.0.0.1", r));
  const url = `http://127.0.0.1:${server.address().port}/battle_prototype.html`;
  const browser = await chromium.launch();
  const { page } = await openPage(browser, url);
  const patterns = await page.evaluate(() => window.__CHICK_BATTLE__.STAGE_PATTERNS);
  const ults = await page.evaluate(() => window.__CHICK_BATTLE__.ULTS.map((u) => u.shortName));
  await page.close();

  const cases = BOSSES.map((b, i) => ({ kind: "idle", stage: i, slug: `boss${i + 1}_idle`, name: `待机与界面 · ${b}` }));
  patterns.forEach((list, stage) => list.forEach((pattern, i) => ["perfect", "miss"].forEach((play) => cases.push({
    kind: "move", stage, pattern, play, slug: `boss${stage + 1}_move${i + 1}_${play}`, name: `${BOSSES[stage]} · ${pattern.name} · ${play === "perfect" ? "精准" : "漏接"}`
  }))));
  ults.forEach((u, i) => cases.push({ kind: "ult", stage: 0, ult: i, slug: `ult${i + 1}`, name: `必杀技 · ${u}` }));
  BOSSES.forEach((b, i) => cases.push({ kind: "clear", stage: i, ult: 0, slug: `boss${i + 1}_clear`, name: `净化演出 · ${b}` }));

  const results = ONLY ? [] : await judgeSheets(browser, url);
  const selected = cases.filter((c) => c.name.includes(ONLY));
  if (!selected.length) { console.error(`没有名称包含「${ONLY}」的用例`); process.exit(2); }

  const twice = [await playCase(browser, url, selected[0], false), await playCase(browser, url, selected[0], false)];
  const same = twice[0].frames.length === twice[1].frames.length && twice[0].frames.every((f, i) => f.hash === twice[1].frames[i].hash);
  results.push({ name: "可重复性 · 同一招连播两次", bad: same ? [] : [{ rule: "E2", text: "两次播放的画面不一致", at: null }], info: { 帧数: twice[0].frames.length } });

  const seen = new Set();
  const insets = await measureInsets(browser, url);
  for (const c of selected) {
    const run = await playCase(browser, url, c, MEDIA);
    const r = { name: c.name, ...judgeMotion(c, run, seen, insets) };
    if (MEDIA) { r.sheet = `${c.slug}.jpg`; if (await writeMedia(browser, c.slug, run.frames)) r.video = `${c.slug}.mp4`; }
    results.push(r);
  }
  await browser.close();
  server.close();

  for (const r of results) {
    console.log(`  [${r.bad.length ? "FAIL" : "PASS"}] ${r.name}`);
    r.bad.forEach((b) => console.log(`         ${b.rule} ${b.text}${b.at !== null ? ` @${b.at}ms` : ""}`));
  }
  const failed = results.filter((r) => r.bad.length).length;
  fs.writeFileSync(path.join(OUT, "battle.json"), JSON.stringify(results, null, 2));
  writeReport(results);
  console.log(`Battle gate: ${results.length - failed} PASS, ${failed} FAIL | ${path.relative(ROOT, path.join(OUT, "report.html"))}`);
  process.exit(failed ? 1 : 0);
})();
