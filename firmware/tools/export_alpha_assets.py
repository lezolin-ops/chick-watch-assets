#!/usr/bin/env python3
"""
chick-watch-assets / feat/chick-vec-alpha-v1 : true-alpha vector chick exporter.

Renders the 10 frozen clips from /workspace/chick-demo/vec_rig/ (STRICTLY read-only)
with a real alpha channel + semi-transparent black foot shadow (alpha ~= 80), directly
at 0.69x during the 4x supersampled -> Lanczos downsample stage (single resample).

Outputs (relative to firmware/):
  assets_vec/chick_alpha_assets.bin     CHIK v3 pack
  main/chick_vec/chick_assets_index.h   generated constants
  assets_vec/bg_coop_sleep.bin          410x502 RGB565 (byte-swapped) raw deflate
  assets_vec/export_report.json         sizes, PSNR, apex checks
  assets_vec/qa/qa_meadow_2x.png        visual gate sheet on layered morning meadow
  assets_vec/qa/qa_coop_2x.png          visual gate sheet on coop_sleep

CHIK v3 layout (little endian):
  header 24B : 'CHIK', u16 version=3, u16 clip_count, u32 max_frame_px, u32 max_rle_buf,
               u32 total_size, u32 flags
  clip table : clip_count * 32B : u16 id, u16 flags, u16 src_w, u16 src_h, u16 crop_x,
               u16 crop_y, u16 crop_w, u16 crop_h, u16 frame_count, u16 frame_ms,
               u16 palette_count, u16 seg_count, u32 palette_offset, u32 frame_table_offset,
               u32 seg_table_offset, u32 data_bytes
  per clip   : palette (palette_count * 3B: u16 RGB565 LE + u8 A8; entry 0 = transparent),
               segments (8B each), frame table (12B each: u32 offset, u32 size,
               u16 raw_rle_size, u16 flags), payloads
  walk_left  : alias of walk_right (same offsets), flag MIRROR_X, crop_x mirrored.
Delta-RLE opcodes identical to CHIK v2 (see chick-fw tools/convert_assets.py).
"""
import sys, os, json, struct, zlib, hashlib, time
sys.dont_write_bytecode = True

HERE = os.path.dirname(os.path.abspath(__file__))
FW = os.path.dirname(HERE)
REPO = os.path.dirname(FW)
RIG = "/workspace/chick-demo/vec_rig"
HANDOFF = "/workspace/chick-demo/handoff_v1/gifs"
BG_DIR = os.path.join(REPO, "assets", "runtime", "backgrounds")
OUT_DIR = os.path.join(FW, "assets_vec")
QA_DIR = os.path.join(OUT_DIR, "qa")
HDR_PATH = os.path.join(FW, "main", "chick_vec", "chick_assets_index.h")
CACHE = os.environ.get("CHICK_ALPHA_CACHE", "/workspace/chick-alpha-work/frames")

sys.path.insert(0, RIG)
import numpy as np
from PIL import Image, ImageDraw, ImageFont

SCALE = 0.69
SHADOW_ALPHA = 80
SRC_W, SRC_H, SRC_GROUND = 360, 405, 370
SCREEN_W, SCREEN_H = 410, 502
CLOCK_BOTTOM_Y = 201
MEADOW_GROUND_Y = 446
COOP_GROUND_Y = 412
PALETTE_N = 128

# ---------------------------------------------------------------- alpha renderer
def _is_shadow(fill, bases):
    if fill is None or isinstance(fill, (int, float)) or len(fill) < 3:
        return False, 0.0
    f = np.array(fill[:3], float)
    for base in bases:
        b = np.array(base, float)
        k = (f * b).sum() / (b * b).sum()
        if 0.25 <= k <= 1.05 and np.abs(f - k * b).max() <= 2.0:
            return True, min(1.0, k)
    return False, 0.0

class MaskedDraw:
    """Draws into the frozen RGB canvas exactly as before, and mirrors coverage into a mask."""
    def __init__(self, cv):
        self.cv = cv
        self.rgb = ImageDraw.Draw(cv.im)
        self.m = ImageDraw.Draw(cv.mask)
    def _alpha(self, fill):
        sh, k = _is_shadow(fill, self.cv.shadow_bases)
        if sh:
            return int(round(self.cv.shadow_alpha * k)), True
        return 255, False
    def polygon(self, xy, fill=None, outline=None, width=1):
        r = self.rgb.polygon(xy, fill=fill, outline=outline, width=width)
        if fill is not None:
            a, sh = self._alpha(fill)
            self.m.polygon(xy, fill=a)
            if sh:
                self.cv.shadow_draws += 1
        if outline is not None:
            self.m.polygon(xy, outline=255, width=width)
        return r
    def line(self, xy, fill=None, width=0, joint=None):
        r = self.rgb.line(xy, fill=fill, width=width, joint=joint)
        if fill is not None:
            a, _ = self._alpha(fill)
            self.m.line(xy, fill=a, width=width, joint=joint)
        return r
    def ellipse(self, xy, fill=None, outline=None, width=1):
        r = self.rgb.ellipse(xy, fill=fill, outline=outline, width=width)
        if fill is not None:
            a, _ = self._alpha(fill)
            self.m.ellipse(xy, fill=a)
        if outline is not None:
            self.m.ellipse(xy, outline=255, width=width)
        return r
    def __getattr__(self, name):
        raise AttributeError("unhandled draw op " + name)

def patch_canvas(Canvas, bases):
    if getattr(Canvas, "_alpha_patched", False):
        return
    orig_init = Canvas.__init__
    def __init__(self, *a, **k):
        orig_init(self, *a, **k)
        self.mask = Image.new("L", self.im.size, 0)
        self.shadow_bases = bases
        self.shadow_alpha = SHADOW_ALPHA
        self.shadow_draws = 0
        self.d = MaskedDraw(self)
    def __setattr__(self, name, value):
        # build_walk (and shading passes) rebind cv.im / cv.d after numpy edits
        if name == "d" and isinstance(getattr(self, "d", None), MaskedDraw) and not isinstance(value, MaskedDraw):
            value = MaskedDraw(self)
        object.__setattr__(self, name, value)
    Canvas.__init__ = __init__
    Canvas.__setattr__ = __setattr__
    Canvas._alpha_patched = True

def compose_rgba_ss(rgb_im, mask):
    rgb = np.asarray(rgb_im.convert("RGB")).astype(np.uint8).copy()
    al = np.asarray(mask).astype(np.uint8)
    sh = (al > 0) & (al <= SHADOW_ALPHA)   # shadow -> pure black, alpha = shadow opacity
    rgb[sh] = 0
    return Image.fromarray(np.concatenate([rgb, al[..., None]], axis=2), "RGBA")

CAPTURED, RAW_RGB = [], []

def hook_finish(Canvas):
    if getattr(Canvas, "_finish_hooked", False):
        return
    orig = Canvas.finish
    def finish(self):
        CAPTURED.append(compose_rgba_ss(self.im, self.mask))
        out = orig(self)
        RAW_RGB.append(out)
        return out
    Canvas.finish = finish
    Canvas._orig_finish = orig
    Canvas._finish_hooked = True

def _collect(fn):
    CAPTURED.clear(); RAW_RGB.clear()
    fn()
    return list(CAPTURED), list(RAW_RGB)

STAND = [(44, 38, 28)]
WALK = [(51, 38, 23), (44, 38, 28)]   # walk shadow colour differs from standing rigs

def clip_actions(which):
    import vec_actions as A, build_actions as BA
    patch_canvas(A.Canvas, STAND); hook_finish(A.Canvas)
    poses = BA.idle_poses() if which == "idle_life" else BA.angry_poses()
    return _collect(lambda: [A.render(p) for p in poses])

def clip_happy():
    import vec_rig as V
    patch_canvas(V.Canvas, STAND); hook_finish(V.Canvas)
    return _collect(lambda: V.render_all())

def clip_sleep():
    import build_sleep as BS          # builds /tmp/sleep_vec_actions.py copy
    A = BS.A
    patch_canvas(A.Canvas, STAND); hook_finish(A.Canvas)
    return _collect(lambda: [A.render(p) for p in BS.sleep_poses()])

def clip_proud():
    import build_proud as BP          # builds /tmp/proud_actions.py copy
    BP.ensure_module()
    sys.path.insert(0, "/tmp")
    import proud_actions as A
    patch_canvas(A.Canvas, STAND); hook_finish(A.Canvas)
    return _collect(lambda: [A.render(p) for p in BP.proud_poses(A)])

def clip_sad():
    import build_sad as BS            # builds /tmp/sad_rig.py copy if missing
    A = BS.A
    patch_canvas(A.Canvas, STAND); hook_finish(A.Canvas)
    return _collect(lambda: [A.render(p) for p in BS.sad_poses()])

def clip_surprise():
    import build_surprise as BS       # rig exec'd in memory
    S = BS.S
    patch_canvas(S.Canvas, STAND); hook_finish(S.Canvas)
    return _collect(lambda: [S.render(p) for p in BS.poses()])

def clip_sit_sleep():
    import build_sit_sleep as BS      # rig exec'd in memory
    M = BS.M
    patch_canvas(M.Canvas, STAND); hook_finish(M.Canvas)
    return _collect(lambda: BS.render_frames(BS.poses()))

def clip_walk():
    import build_walk as BW
    patch_canvas(BW.Canvas, WALK); hook_finish(BW.Canvas)
    return _collect(lambda: BW.render_frames())

def clip_shy():
    """build_shy scales/blushes outside finish(): capture_render() grabs the supersampled
    canvas, the raised wing is drawn on a copy, blended, feathered blush painted, then the
    script resizes by itself. Mirror the coverage mask through the same steps."""
    import build_shy as B
    M = B.M
    patch_canvas(M.Canvas, STAND)
    hook_finish(M.Canvas)
    st = {}
    def capture_render(pose):
        holder = {}
        orig_finish = M.Canvas.finish
        def finish(self):
            holder["im"] = self.im.copy()
            holder["mask"] = self.mask.copy()
            return M.Canvas._orig_finish(self)
        M.Canvas.finish = finish
        try:
            _, info = M.render(pose)
        finally:
            M.Canvas.finish = orig_finish
        st["mask"] = holder["mask"]
        st["captured"] = True
        return holder["im"], info
    B.capture_render = capture_render

    orig_draw_wing = B.draw_shy_wing
    def draw_shy_wing(cv, pose, info, lift):
        cv.mask = st["mask"].copy()
        cv.d = MaskedDraw(cv)
        r = orig_draw_wing(cv, pose, info, lift)
        st["mask"] = cv.mask.copy()
        return r
    B.draw_shy_wing = draw_shy_wing

    orig_resize = Image.Image.resize
    def resize(self, size, *a, **k):
        if self.size == (M.OUT_W * M.SS, M.OUT_H * M.SS):
            st["final_ss"] = self.copy()
        return orig_resize(self, size, *a, **k)

    caps, raws = [], []
    for pose in B.shy_poses():
        CAPTURED.clear(); st.clear()
        Image.Image.resize = resize
        try:
            im, info = B.render_shy(pose)
        finally:
            Image.Image.resize = orig_resize
        raws.append(im)
        if st.get("captured"):
            caps.append(compose_rgba_ss(st["final_ss"], st["mask"]))
        else:
            caps.append(CAPTURED[-1])
    return caps, raws

CLIPS = [
    ("idle_life", lambda: clip_actions("idle_life"), [(0, 120, True)]),
    ("happy", clip_happy, [(0, 80, False)]),
    ("angry", lambda: clip_actions("angry"), [(0, 88, False)]),
    ("sleep", clip_sleep, [(0, 120, True)]),
    ("shy", clip_shy, [(0, 80, False)]),
    ("sad", clip_sad, [(0, 100, False)]),
    ("surprise", clip_surprise, [(0, 64, False)]),
    ("proud", clip_proud, [(0, 84, False)]),
    ("walk_right", clip_walk, [(0, 56, True)]),
    # sit_sleep: f36 == f84 and f0 == f119 (pixel exact). Disjoint segments:
    #   seg0 f0..f35 sit down, seg1 f36..f83 seamless sleep loop, seg2 f84..f119 stand up
    ("sit_sleep", clip_sit_sleep, [(0, 36, False), (36, 48, True), (84, 36, False)]),
]
GIF_NAME = {"walk_right": "vec_walk.gif"}


# ---------------------------------------------------------------- codec helpers
FRAME_FLAG_KEYFRAME = 1 << 0
FRAME_FLAG_DEFLATE = 1 << 1
CLIP_FLAG_MIRROR_X = 1 << 0

def delta_rle_encode(cur, prev):
    n = len(cur); out = bytearray(); i = 0
    if prev is None:
        while i < n:
            v = int(cur[i]); rl = 1
            while i + rl < n and rl < 65 and cur[i + rl] == v:
                rl += 1
            if rl >= 2:
                out.append(0x80 | (rl - 2)); out.append(v); i += rl
            else:
                ls = i; i += 1
                while i < n and (i - ls) < 64:
                    if i + 2 < n and cur[i] == cur[i + 1] == cur[i + 2]:
                        break
                    i += 1
                out.append(0xC0 | (i - ls - 1)); out.extend(cur[ls:i].tobytes())
        return bytes(out)
    same = (cur == prev)
    while i < n:
        if same[i]:
            sl = 1
            while i + sl < n and sl < 65535 and same[i + sl]:
                sl += 1
            if sl <= 127:
                out.append(sl - 1)
            else:
                out.append(0x7F); out.extend(struct.pack("<H", sl))
            i += sl
        else:
            v = int(cur[i]); rl = 1
            while i + rl < n and rl < 65 and (not same[i + rl]) and cur[i + rl] == v:
                rl += 1
            if rl >= 2:
                out.append(0x80 | (rl - 2)); out.append(v); i += rl
            else:
                ls = i; i += 1
                while i < n and (i - ls) < 64 and not same[i]:
                    if i + 2 < n and cur[i] == cur[i + 1] == cur[i + 2] and not same[i + 1] and not same[i + 2]:
                        break
                    i += 1
                out.append(0xC0 | (i - ls - 1)); out.extend(cur[ls:i].tobytes())
    return bytes(out)

def delta_rle_decode(blob, dst, is_keyframe):
    i = 0; pos = 0; n = len(blob)
    while i < n:
        ctrl = blob[i]; i += 1
        if ctrl < 0x7F:
            assert not is_keyframe; pos += ctrl + 1
        elif ctrl == 0x7F:
            assert not is_keyframe
            sl = struct.unpack_from("<H", blob, i)[0]; i += 2; pos += sl
        elif ctrl < 0xC0:
            rl = (ctrl & 0x3F) + 2; dst[pos:pos + rl] = bytes([blob[i]]) * rl; i += 1; pos += rl
        else:
            ll = (ctrl & 0x3F) + 1; dst[pos:pos + ll] = blob[i:i + ll]; i += ll; pos += ll
    assert pos == len(dst), (pos, len(dst))

def raw_deflate(data):
    co = zlib.compressobj(level=9, method=zlib.DEFLATED, wbits=-15)
    return co.compress(data) + co.flush()

def raw_inflate(data):
    return zlib.decompress(data, wbits=-15)

def align_crop_even(min_x, min_y, max_x, max_y, src_w, src_h):
    x = int(min_x) & ~1
    y = int(min_y) & ~1
    w = ((int(max_x) - x + 1) + 1) & ~1
    h = ((int(max_y) - y + 1) + 1) & ~1
    if x + w > src_w:
        w = (src_w - x) & ~1
    if y + h > src_h:
        h = (src_h - y) & ~1
    return x, y, w, h

def rgb565(rgb):
    rgb = np.asarray(rgb, np.int64)
    r = (rgb[..., 0] * 31 + 127) // 255
    g = (rgb[..., 1] * 63 + 127) // 255
    b = (rgb[..., 2] * 31 + 127) // 255
    return ((r << 11) | (g << 5) | b).astype(np.uint16)

def rgb565_to_888(c):
    c = np.asarray(c, np.int64)
    r5 = (c >> 11) & 31; g6 = (c >> 5) & 63; b5 = c & 31
    return np.stack([(r5 << 3) | (r5 >> 2), (g6 << 2) | (g6 >> 4), (b5 << 3) | (b5 >> 2)], -1).astype(np.uint8)

# ---------------------------------------------------------------- palette (F1 RGBA)
ALPHA_W = 1.0   # alpha weight in palette distance

def _assign(X, C, chunk=50000):
    out = np.empty(len(X), np.int32)
    for s in range(0, len(X), chunk):
        d = ((X[s:s + chunk, None, :] - C[None, :, :]) ** 2).sum(2)
        out[s:s + chunk] = d.argmin(1)
    return out

def _kmeans(X, W, k, iters=30, seed=1):
    rng = np.random.default_rng(seed)
    C = [X[rng.integers(len(X))]]
    d = ((X - C[0]) ** 2).sum(1) * W
    for _ in range(1, k):
        p = d / d.sum() if d.sum() > 0 else None
        C.append(X[rng.choice(len(X), p=p)])
        d = np.minimum(d, ((X - C[-1]) ** 2).sum(1) * W)
    C = np.array(C, float)
    for _ in range(iters):
        lab = _assign(X, C)
        for j in range(k):
            m = lab == j
            if m.any():
                C[j] = np.average(X[m], axis=0, weights=W[m])
    return C

def build_palette(frames, ncolors=PALETTE_N):
    """frames: (N,h,w,4) straight RGBA. Returns palette uint8 (ncolors,4) with entry 0 transparent."""
    F = frames.reshape(-1, 4).astype(np.float32)
    vis = F[F[:, 3] > 0]
    cols, inv, cnt = np.unique(vis.astype(np.uint8), axis=0, return_inverse=True, return_counts=True)
    X = cols.astype(np.float32).copy(); X[:, 3] *= ALPHA_W
    W = cnt.astype(np.float64)
    k = ncolors - 1
    if len(X) > 60000:
        rng = np.random.default_rng(3)
        sel = rng.choice(len(X), 60000, replace=False)
        C = _kmeans(X[sel], W[sel], k)
    else:
        C = _kmeans(X, W, k)
    # refine on all unique colours
    for _ in range(8):
        lab = _assign(X, C)
        for j in range(k):
            m = lab == j
            if m.any():
                C[j] = np.average(X[m], axis=0, weights=W[m])
    pal = np.zeros((ncolors, 4), np.uint8)
    lab = _assign(X, C)
    for j in range(k):
        m = lab == j
        if m.any():
            pal[j + 1] = np.clip(np.round(np.average(cols[m].astype(np.float64), axis=0, weights=W[m])), 0, 255)
    pal[1:, 3] = np.maximum(pal[1:, 3], 1)
    # snap palette RGB to RGB565 (what the device stores) before final assignment
    pal_rgb = rgb565_to_888(rgb565(pal[:, :3]))
    P = np.concatenate([pal_rgb.astype(np.float32), (pal[:, 3:4].astype(np.float32) * ALPHA_W)], 1)
    P[0] = 1e6
    allp = F.copy(); allp[:, 3] *= ALPHA_W
    idx = np.zeros(len(F), np.uint8)
    nz = F[:, 3] > 0
    idx[nz] = _assign(allp[nz], P).astype(np.uint8)
    return pal, idx.reshape(frames.shape[:3])

def decode_palette_rgba(pal, idx):
    rgb = rgb565_to_888(rgb565(pal[:, :3]))[idx]
    a = pal[:, 3][idx]
    return rgb, a

# ---------------------------------------------------------------- backgrounds
def load_bg(name):
    return np.asarray(Image.open(os.path.join(BG_DIR, name)).convert("RGB")).astype(np.uint8)

def parse_lvgl_argb(path):
    """Decode an LVGL C image (ARGB8888 byte order B,G,R,A) into RGBA numpy."""
    txt = open(path).read()
    import re
    m = re.search(r"static const uint8_t \w+_map\[\] = \{(.*?)\};", txt, re.S)
    data = np.frombuffer(bytes(int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{2})", m.group(1))), np.uint8)
    w = int(re.search(r"\.w\s*=\s*(\d+)", txt).group(1)); h = int(re.search(r"\.h\s*=\s*(\d+)", txt).group(1))
    cf = re.search(r"\.cf\s*=\s*(\w+)", txt).group(1)
    arr = data[:w * h * 4].reshape(h, w, 4)
    assert "ARGB8888" in cf, cf
    return arr[..., [2, 1, 0, 3]].copy()

def over(dst, rgb, a, x, y):
    h, w = a.shape
    x0, y0 = max(x, 0), max(y, 0)
    x1, y1 = min(x + w, dst.shape[1]), min(y + h, dst.shape[0])
    if x1 <= x0 or y1 <= y0:
        return
    sub_rgb = rgb[y0 - y:y1 - y, x0 - x:x1 - x].astype(np.float32)
    al = a[y0 - y:y1 - y, x0 - x:x1 - x].astype(np.float32)[..., None] / 255.0
    reg = dst[y0:y1, x0:x1].astype(np.float32)
    dst[y0:y1, x0:x1] = np.clip(np.round(sub_rgb * al + reg * (1 - al)), 0, 255).astype(np.uint8)

def meadow_layers():
    main = os.path.join(FW, "main")
    base = parse_lvgl_argb(os.path.join(main, "pet_scene_base.c"))
    clouds = [(parse_lvgl_argb(os.path.join(main, "pet_scene_cloud_near.c")), 0, 34, 245),
              (parse_lvgl_argb(os.path.join(main, "pet_scene_cloud_far.c")), 0, 88, 205)]
    fg = []
    for layer in ("grass", "flowers"):
        for half in (0, 1):
            fg.append((parse_lvgl_argb(os.path.join(main, f"pet_scene_{layer}_{half}.c")), half * 205, 340))
    return base, clouds, fg

_MEADOW_CACHE = {}
def meadow_layers_cached():
    if "layers" not in _MEADOW_CACHE:
        _MEADOW_CACHE["layers"] = meadow_layers()
    return _MEADOW_CACHE["layers"]

def meadow_back(foreground_base=False):
    """Pre-rendered layered meadow (base + clouds), without foreground plants."""
    if "back" not in _MEADOW_CACHE:
        _MEADOW_CACHE["back"] = compose_meadow(None, foreground=False)
    return _MEADOW_CACHE["back"]

def compose_meadow(chick=None, pos=(0, 0), foreground=True):
    base, clouds, fg = meadow_layers_cached()
    dst = base[..., :3].copy()
    over(dst, base[..., :3], base[..., 3], 0, 0)
    for img, x, y, opa in clouds:
        a = (img[..., 3].astype(np.uint16) * opa // 255).astype(np.uint8)
        over(dst, img[..., :3], a, x, y)
    if chick is not None:
        over(dst, chick[0], chick[1], pos[0], pos[1])
    if foreground:
        for img, x, y in fg:
            over(dst, img[..., :3], img[..., 3], x, y)
    return dst

def meadow_fg_overlay():
    return meadow_layers_cached()[2]

def compose_coop(coop, chick=None, pos=(0, 0)):
    dst = coop.copy()
    if chick is not None:
        over(dst, chick[0], chick[1], pos[0], pos[1])
    return dst

def psnr(a, b):
    m = ((a.astype(np.float64) - b.astype(np.float64)) ** 2).mean()
    return 99.0 if m == 0 else float(10 * np.log10(255.0 ** 2 / m))


# ---------------------------------------------------------------- rendering / cache
def render_all_clips(use_cache=True):
    import pickle
    os.makedirs(CACHE, exist_ok=True)
    data = {}
    for name, fn, segs in CLIPS:
        cp = os.path.join(CACHE, ("walk" if name == "walk_right" else name) + ".pkl")
        if use_cache and os.path.exists(cp):
            d = pickle.load(open(cp, "rb"))
        else:
            t = time.time()
            cap, raw = fn()
            out_wh = (int(round(SRC_W * SCALE)), int(round(SRC_H * SCALE)))
            d = dict(ss=[np.asarray(c.resize(out_wh, Image.LANCZOS)) for c in cap],
                     nat=[np.asarray(c.resize((SRC_W, SRC_H), Image.LANCZOS)) for c in cap],
                     raw=[np.asarray(r.convert("RGB")) for r in raw])
            pickle.dump(d, open(cp, "wb"))
            print(f"rendered {name}: {len(cap)} frames in {time.time() - t:.1f}s", flush=True)
        data[name] = d
    return data

def gif_frames(path):
    g = Image.open(path); out = []
    for i in range(g.n_frames):
        g.seek(i); out.append(np.asarray(g.convert("RGB")).astype(int))
    return out

# ---------------------------------------------------------------- pack builder
HEADER_FMT = "<4sHHIIII"          # 24 bytes
CLIP_FMT = "<HHHHHHHHHHHHIIII"    # 40 bytes
SEG_FMT = "<HHBBH"                # 8 bytes
FRAME_FMT = "<IIHH"               # 12 bytes

def build_pack(clips):
    """clips: list of dicts with name, flags, crop, frames(idx), palette, segments, alias_of"""
    n = len(clips)
    header_sz = struct.calcsize(HEADER_FMT)
    table_sz = n * struct.calcsize(CLIP_FMT)
    body = bytearray()
    base = header_sz + table_sz
    metas = []
    max_px = 0; max_rle = 0
    stored = {}
    for c in clips:
        if c.get("alias_of") is not None:
            src = stored[c["alias_of"]]
            m = dict(src)
            m["flags"] = c["flags"]
            m["crop_x"] = c["crop_x"]
            metas.append(m)
            continue
        pal = c["palette"]
        x, y, w, h = c["crop"]
        frames = c["frames"]
        keyframes = {0} | {s[0] for s in c["segments"]}
        pal_off = base + len(body)
        for i in range(len(pal)):
            c565 = int(rgb565(pal[i, :3]))
            body.extend(struct.pack("<HB", c565, int(pal[i, 3]) if i else 0))
        seg_off = base + len(body)
        for (sf, fc, loop) in c["segments"]:
            body.extend(struct.pack(SEG_FMT, sf, fc, 1 if loop else 0, 0, 0))
        ft_off = base + len(body)
        body.extend(b"\0" * (len(frames) * 12))
        payload_start = len(body)
        prev = None
        entries = []
        for fi, fr in enumerate(frames):
            cur = fr.reshape(-1)
            key = fi in keyframes
            rle = delta_rle_encode(cur, None if key else prev)
            dfl = raw_deflate(rle)
            flags = FRAME_FLAG_KEYFRAME if key else 0
            if len(dfl) < len(rle):
                payload = dfl; flags |= FRAME_FLAG_DEFLATE
            else:
                payload = rle
            entries.append((base + len(body), len(payload), len(rle), flags))
            body.extend(payload)
            max_rle = max(max_rle, len(rle))
            prev = cur
        for fi, e in enumerate(entries):
            struct.pack_into(FRAME_FMT, body, ft_off - base + fi * 12, *e)
        data_bytes = len(body) - payload_start
        max_px = max(max_px, w * h)
        m = dict(flags=c["flags"], src_w=c["src_w"], src_h=c["src_h"], crop_x=x, crop_y=y, crop_w=w, crop_h=h,
                 frame_count=len(frames), frame_ms=40, palette_count=len(pal), seg_count=len(c["segments"]),
                 palette_offset=pal_off, frame_table_offset=ft_off, seg_table_offset=seg_off,
                 data_bytes=data_bytes, payload_bytes=data_bytes,
                 table_bytes=(ft_off - pal_off) + len(frames) * 12)
        stored[c["name"]] = m
        metas.append(m)
    total = base + len(body)
    out = bytearray(struct.pack(HEADER_FMT, b"CHIK", 3, n, max_px, max_rle, total, 0))
    for i, m in enumerate(metas):
        out.extend(struct.pack(CLIP_FMT, i, m["flags"], m["src_w"], m["src_h"], m["crop_x"], m["crop_y"],
                               m["crop_w"], m["crop_h"], m["frame_count"], m["frame_ms"], m["palette_count"],
                               m["seg_count"], m["palette_offset"], m["frame_table_offset"],
                               m["seg_table_offset"], m["data_bytes"]))
    out.extend(body)
    assert len(out) == total
    return bytes(out), metas, max_px, max_rle

def read_pack(blob):
    magic, ver, n, max_px, max_rle, total, flags = struct.unpack_from(HEADER_FMT, blob, 0)
    assert magic == b"CHIK" and ver == 3
    clips = []
    for i in range(n):
        v = struct.unpack_from(CLIP_FMT, blob, 24 + i * 40)
        keys = ["id", "flags", "src_w", "src_h", "crop_x", "crop_y", "crop_w", "crop_h", "frame_count",
                "frame_ms", "palette_count", "seg_count", "palette_offset", "frame_table_offset",
                "seg_table_offset", "data_bytes"]
        clips.append(dict(zip(keys, v)))
    return dict(max_px=max_px, max_rle=max_rle, total=total, clips=clips)

def decode_clip(blob, meta):
    """Python reference decoder: returns list of index frames (h, w)."""
    pal = []
    for i in range(meta["palette_count"]):
        c565, a = struct.unpack_from("<HB", blob, meta["palette_offset"] + i * 3)
        pal.append((c565, a))
    w, h = meta["crop_w"], meta["crop_h"]
    frames = []
    idx = bytearray(w * h)
    for fi in range(meta["frame_count"]):
        off, size, rle_size, fl = struct.unpack_from(FRAME_FMT, blob, meta["frame_table_offset"] + fi * 12)
        payload = blob[off:off + size]
        if fl & FRAME_FLAG_DEFLATE:
            payload = raw_inflate(payload)
        assert len(payload) == rle_size
        delta_rle_decode(payload, idx, bool(fl & FRAME_FLAG_KEYFRAME))
        frames.append(np.frombuffer(bytes(idx), np.uint8).reshape(h, w).copy())
    return pal, frames


# ---------------------------------------------------------------- main
def font(sz):
    for p in ["/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
              "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf"]:
        if os.path.exists(p):
            return ImageFont.truetype(p, sz)
    return ImageFont.load_default()

def screen_pos(meta_crop_x, meta_crop_y, pet_x, ground_y, src_w, ground_scaled):
    sx = pet_x - src_w // 2 + meta_crop_x
    sy = ground_y - ground_scaled + meta_crop_y
    return sx, sy

def main():
    os.makedirs(QA_DIR, exist_ok=True)
    use_cache = "--no-cache" not in sys.argv
    data = render_all_clips(use_cache)
    src_w = int(round(SRC_W * SCALE)); src_h = int(round(SRC_H * SCALE))
    ground_scaled = int(round(SRC_GROUND * SCALE))
    report = dict(scale=SCALE, scaled_canvas=[src_w, src_h], ground_line_scaled=ground_scaled,
                  shadow_alpha=SHADOW_ALPHA, palette="F1-128 RGBA (RGB565+A8), idx0 transparent", clips={})

    coop = load_bg("bg_coop_night_sleep_410x502.png")
    meadow_full = compose_meadow()
    coop_565 = rgb565(coop)
    # LVGL RGB565 little-endian in memory; store low byte first (native LE)
    coop_bytes = coop_565.astype("<u2").tobytes()
    coop_def = raw_deflate(coop_bytes)
    bg_blob = struct.pack("<4sHHII", b"CBG1", SCREEN_W, SCREEN_H, len(coop_bytes), len(coop_def)) + coop_def
    open(os.path.join(OUT_DIR, "bg_coop_sleep.bin"), "wb").write(bg_blob)
    assert raw_inflate(coop_def) == coop_bytes
    report["bg_coop_sleep"] = dict(bytes=len(bg_blob), raw_rgb565=len(coop_bytes), deflate=len(coop_def),
                                   source="assets/runtime/backgrounds/bg_coop_night_sleep_410x502.png")

    pack_clips = []
    decoded = {}
    for name, fn, segs in CLIPS:
        d = data[name]
        ss = np.stack(d["ss"])
        nat = np.stack(d["nat"])
        raw = np.stack(d["raw"]).astype(int)
        # fidelity of the alpha render itself: native-size over black vs frozen RGB render
        a = nat[..., 3:4].astype(np.float32) / 255.0
        ob = np.clip(np.round(nat[..., :3].astype(np.float32) * a), 0, 255).astype(int)
        alpha_vs_raw = float(np.abs(ob - raw).mean())
        gname = GIF_NAME.get(name, f"vec_{name}.gif")
        gf = gif_frames(os.path.join(HANDOFF, gname))
        raw_vs_gif = float(np.mean([np.abs(raw[i] - gf[i]).mean() for i in range(len(gf))]))

        A = ss[..., 3]
        ys, xs = np.where((A > 0).any(axis=0))
        x0, y0, w, h = align_crop_even(xs.min(), ys.min(), xs.max(), ys.max(), src_w, src_h)
        crop = ss[:, y0:y0 + h, x0:x0 + w]
        t = time.time()
        pal, idx = build_palette(crop)
        pack_clips.append(dict(name=name, flags=0, src_w=src_w, src_h=src_h, crop=(x0, y0, w, h),
                               frames=[idx[i] for i in range(len(idx))], palette=pal, segments=segs))
        decoded[name] = dict(crop_frames=crop, pal=pal, idx=idx, ss=ss,
                             alpha_vs_raw=alpha_vs_raw, raw_vs_gif=raw_vs_gif, qsecs=round(time.time() - t, 1))
        print(f"quantized {name}: crop {(x0, y0, w, h)} pal {len(np.unique(idx))}", flush=True)

    wr = [c for c in pack_clips if c["name"] == "walk_right"][0]
    x, y, w, h = wr["crop"]
    pack_clips.append(dict(name="walk_left", flags=CLIP_FLAG_MIRROR_X, alias_of="walk_right",
                           crop_x=src_w - (x + w)))

    blob, metas, max_px, max_rle = build_pack(pack_clips)
    open(os.path.join(OUT_DIR, "chick_alpha_assets.bin"), "wb").write(blob)
    pk = read_pack(blob)

    # ---- decode back from the pack and verify
    names = [c["name"] for c in pack_clips]
    total_flash = len(blob)
    for i, name in enumerate(names):
        meta = pk["clips"][i]
        pal, idx_frames = decode_clip(blob, meta)
        if meta["flags"] & CLIP_FLAG_MIRROR_X:
            idx_frames = [fr[:, ::-1].copy() for fr in idx_frames]   # runtime row flip
        src_name = "walk_right" if name == "walk_left" else name
        D = decoded[src_name]
        mirror = bool(meta["flags"] & CLIP_FLAG_MIRROR_X)
        exp_idx = D["idx"][:, :, ::-1] if mirror else D["idx"]
        idx_err = max(int(np.abs(idx_frames[f].astype(int) - exp_idx[f].astype(int)).max()) for f in range(len(idx_frames)))
        pal_arr = np.array([[p[0], p[1]] for p in pal])
        pal_rgb = rgb565_to_888(pal_arr[:, 0])
        pal_a = pal_arr[:, 1].astype(np.uint8)
        dec = []
        for f in range(len(idx_frames)):
            dec.append((pal_rgb[idx_frames[f]], pal_a[idx_frames[f]]))
        decoded[name + "_dec"] = dec
        # reference true-alpha frames (cropped), mirrored for walk_left
        ref = D["crop_frames"][:, :, ::-1] if mirror else D["crop_frames"]
        cx, cy = meta["crop_x"], meta["crop_y"]
        cw, ch = meta["crop_w"], meta["crop_h"]
        q = {}
        for bgname, gy in (("meadow", MEADOW_GROUND_Y), ("coop", COOP_GROUND_Y)):
            ps, ps_roi, mx = [], [], 0
            for pet_x in (205,):
                sx, sy = screen_pos(cx, cy, pet_x, gy, src_w, ground_scaled)
                y0r, y1r = max(sy, 0), min(sy + ch, SCREEN_H)
                x0r, x1r = max(sx, 0), min(sx + cw, SCREEN_W)
                bg_full = meadow_back() if bgname == "meadow" else coop
                bg_roi = bg_full[y0r:y1r, x0r:x1r]
                # chick crop clipped to screen
                cy0, cx0 = y0r - sy, x0r - sx
                fg_roi = None
                if bgname == "meadow":
                    fg_roi = meadow_fg_overlay()
                for f in range(len(dec)):
                    refimg = bg_full.copy(); decimg = bg_full.copy()
                    over(refimg, ref[f][..., :3], ref[f][..., 3], sx, sy)
                    over(decimg, dec[f][0], dec[f][1], sx, sy)
                    if fg_roi is not None:
                        for img, fx, fy in fg_roi:
                            over(refimg, img[..., :3], img[..., 3], fx, fy)
                            over(decimg, img[..., :3], img[..., 3], fx, fy)
                    ps.append(psnr(decimg, refimg))
                    ps_roi.append(psnr(decimg[y0r:y1r, x0r:x1r], refimg[y0r:y1r, x0r:x1r]))
                    mx = max(mx, int(np.abs(decimg.astype(int) - refimg.astype(int)).max()))
            q[bgname] = dict(psnr_full_mean=round(float(np.mean(ps)), 2), psnr_full_min=round(float(np.min(ps)), 2),
                             psnr_crop_mean=round(float(np.mean(ps_roi)), 2), psnr_crop_min=round(float(np.min(ps_roi)), 2),
                             max_err=mx)
        m = metas[i]
        report["clips"][name] = dict(
            frames=meta["frame_count"], crop=[cx, cy, cw, ch],
            palette_count=meta["palette_count"], segments=[[s[0], s[1], s[2]] for s in CLIPS[[c[0] for c in CLIPS].index(src_name)][2]],
            flash_bytes=0 if name == "walk_left" else int(m["data_bytes"] + m["table_bytes"]),
            index_roundtrip_max_err=idx_err, mirrored=mirror,
            alpha_render_vs_frozen_rgb_mean=round(D["alpha_vs_raw"], 4),
            frozen_rgb_vs_handoff_gif_mean=round(D["raw_vs_gif"], 4),
            quality=q)
        print(name, json.dumps(report["clips"][name]["quality"]), "idx_err", idx_err, flush=True)

    overhead = total_flash - sum(v["flash_bytes"] for v in report["clips"].values())
    report["pack"] = dict(path="firmware/assets_vec/chick_alpha_assets.bin", bytes=total_flash,
                          kb=round(total_flash / 1024, 1), header_and_table_bytes=overhead,
                          max_frame_px=max_px, max_rle_buf=max_rle,
                          md5=hashlib.md5(blob).hexdigest(),
                          rgb565a8_frame_bytes_max=max_px * 3)

    # ---- apex checks (opaque chick pixels, alpha>=128)
    happy = decoded["happy"]["ss"]
    A = happy[..., 3]
    tops = [int(np.where((A[f] >= 128).any(axis=1))[0].min()) for f in range(len(A))]
    fap = int(np.argmin(tops))
    apex = {}
    for bgname, gy in (("meadow", MEADOW_GROUND_Y), ("coop", COOP_GROUND_Y)):
        apex[bgname] = dict(ground_y=gy, apex_frame=fap, apex_top_y=int(gy - ground_scaled + tops[fap]),
                            clear_of_clock=bool(gy - ground_scaled + tops[fap] > CLOCK_BOTTOM_Y))
    # any clip / any frame top
    all_tops = {}
    for name, fn, segs in CLIPS:
        AA = np.stack(data[name]["ss"])[..., 3]
        tmin = min(int(np.where((AA[f] >= 128).any(axis=1))[0].min()) for f in range(len(AA)))
        all_tops[name] = dict(top_row=tmin, meadow_y=MEADOW_GROUND_Y - ground_scaled + tmin,
                              coop_y=COOP_GROUND_Y - ground_scaled + tmin)
    report["happy_apex"] = apex
    report["clip_top_rows"] = all_tops

    # sit_sleep seam check on decoded frames
    sd = decoded["sit_sleep_dec"]
    def same(a, b):
        return bool(np.array_equal(a[0], b[0]) and np.array_equal(a[1], b[1]))
    report["sit_sleep_seams"] = dict(f36_eq_f84=same(sd[36], sd[84]), f0_eq_f119=same(sd[0], sd[119]))

    write_header(names, pk, metas, blob, src_w, src_h, ground_scaled, len(bg_blob))
    make_qa(decoded, pk, names, src_w, ground_scaled, coop, apex)
    json.dump(report, open(os.path.join(OUT_DIR, "export_report.json"), "w"), indent=1, default=int)
    print(json.dumps(dict(pack=report["pack"], bg=report["bg_coop_sleep"], apex=apex,
                          seams=report["sit_sleep_seams"]), indent=1))

def write_header(names, pk, metas, blob, src_w, src_h, ground_scaled, bg_bytes):
    L = []
    L.append("#pragma once")
    L.append("#include <stdint.h>")
    L.append("")
    L.append("/* Auto-generated by firmware/tools/export_alpha_assets.py -- do not edit.")
    L.append(" * CHIK v3: true-alpha vector chick, 0.69x, F1-128 RGBA palette (RGB565 + A8). */")
    L.append("#define CHICK_ASSET_MAGIC         0x4B494843u /* 'CHIK' */")
    L.append("#define CHICK_ASSET_VERSION       3u")
    L.append(f"#define CHICK_ASSET_CLIP_COUNT    {len(names)}u")
    L.append(f"#define CHICK_ASSET_PACK_BYTES    {len(blob)}u")
    L.append(f"#define CHICK_ASSET_MAX_FRAME_PX  {pk['max_px']}u")
    L.append(f"#define CHICK_ASSET_MAX_RLE_BUF   {pk['max_rle']}u")
    L.append(f"#define CHICK_ASSET_PALETTE_MAX   {PALETTE_N}u")
    L.append(f"#define CHICK_SRC_CANVAS_W        {src_w}")
    L.append(f"#define CHICK_SRC_CANVAS_H        {src_h}")
    L.append(f"#define CHICK_SRC_GROUND_Y        {ground_scaled}")
    L.append(f"#define CHICK_EXPORT_SCALE_PCT    {int(round(SCALE * 100))}")
    L.append("#define CHICK_CLIP_FLAG_MIRROR_X  (1u << 0)")
    L.append("#define CHICK_FRAME_FLAG_KEYFRAME (1u << 0)")
    L.append("#define CHICK_FRAME_FLAG_DEFLATE  (1u << 1)")
    L.append(f"#define CHICK_BG_COOP_BYTES       {bg_bytes}u")
    L.append("")
    L.append("typedef enum {")
    for i, n in enumerate(names):
        L.append(f"    CHICK_CLIP_{n.upper()} = {i},")
    L.append(f"    CHICK_CLIP_COUNT = {len(names)}")
    L.append("} chick_clip_id_t;")
    L.append("")
    L.append("/* vec_sit_sleep segments */")
    L.append("#define CHICK_SIT_SEG_DOWN  0u /* f0..f35   (36f, sit down) */")
    L.append("#define CHICK_SIT_SEG_LOOP  1u /* f36..f83  (48f, seamless loop; f36==f84) */")
    L.append("#define CHICK_SIT_SEG_UP    2u /* f84..f119 (36f, stand up; f119==f0) */")
    L.append("")
    os.makedirs(os.path.dirname(HDR_PATH), exist_ok=True)
    open(HDR_PATH, "w").write("\n".join(L))


# ---------------------------------------------------------------- QA sheets
QA_SAMPLES = [
    ("idle_life", 0, "idle_life f0"),
    ("idle_life", 60, "idle_life f60"),
    ("happy", 0, "happy f0"),
    ("happy", 24, "happy f24 APEX"),
    ("walk_right", 8, "walk_right f8"),
    ("walk_left", 8, "walk_left f8 (mirror)"),
    ("walk_right", 30, "walk_right f30"),
    ("shy", 40, "shy f40"),
    ("sit_sleep", 20, "sit_sleep f20"),
    ("sit_sleep", 36, "sit_sleep f36 loop"),
    ("sit_sleep", 60, "sit_sleep f60 loop"),
]

def _label(img, text, xy=(4, 4), fill=(255, 255, 0)):
    d = ImageDraw.Draw(img)
    d.text(xy, text, fill=(0, 0, 0), font=font(15), stroke_width=2, stroke_fill=(0, 0, 0))
    d.text(xy, text, fill=fill, font=font(15))

def make_qa(decoded, pk, names, src_w, ground_scaled, coop, apex):
    idx_of = {n: i for i, n in enumerate(names)}
    pet_x = 205
    for bgname, gy, path in (("meadow", MEADOW_GROUND_Y, "qa_meadow_2x.png"),
                             ("coop", COOP_GROUND_Y, "qa_coop_2x.png")):
        panels = []
        for clip, f, title in QA_SAMPLES:
            meta = pk["clips"][idx_of[clip]]
            dec = decoded[clip + "_dec"][f]
            sx, sy = screen_pos(meta["crop_x"], meta["crop_y"], pet_x, gy, src_w, ground_scaled)
            if bgname == "meadow":
                full = compose_meadow(dec, (sx, sy), foreground=True)
            else:
                full = compose_coop(coop, dec, (sx, sy))
            fim = Image.fromarray(full)
            dd = ImageDraw.Draw(fim)
            dd.line([(0, CLOCK_BOTTOM_Y), (SCREEN_W, CLOCK_BOTTOM_Y)], fill=(255, 0, 0), width=1)
            dd.text((4, CLOCK_BOTTOM_Y - 16), "clock/date bottom y=201", fill=(255, 60, 60), font=font(12))
            dd.line([(0, gy), (SCREEN_W, gy)], fill=(0, 255, 255), width=1)
            _label(fim, f"{title}", (4, 4))
            # crops: feet/shadow band and upper body edge, plus apex area for happy
            a = dec[1]
            rows = np.where((a > 0).any(axis=1))[0]
            cols = np.where((a > 0).any(axis=0))[0]
            foot_y = sy + rows.max()
            top_y = sy + rows.min()
            left_x = sx + cols.min(); right_x = sx + cols.max()
            crops = []
            # feet + shadow
            bw, bh = 120, 50
            cx0 = max(0, min(SCREEN_W - bw, (left_x + right_x) // 2 - bw // 2))
            cy0 = max(0, min(SCREEN_H - bh, foot_y - bh + 12))
            crops.append(("feet/shadow 2x", (cx0, cy0, cx0 + bw, cy0 + bh)))
            # left edge of body (upper half)
            bw2, bh2 = 60, 60
            ey = top_y + (foot_y - top_y) // 3
            crops.append(("left edge 2x", (max(0, left_x - 15), max(0, ey - 20), max(0, left_x - 15) + bw2, max(0, ey - 20) + bh2)))
            # top / tuft edge
            crops.append(("top edge 2x", (max(0, (left_x + right_x) // 2 - 30), max(0, top_y - 12),
                                          max(0, (left_x + right_x) // 2 - 30) + bw2, max(0, top_y - 12) + bh2)))
            zooms = []
            for lab, box in crops:
                c = fim.crop(box)
                z = c.resize((c.width * 2, c.height * 2), Image.NEAREST)
                _label(z, lab, (4, 2))
                zooms.append(z)
            zw = max(z.width for z in zooms)
            zh = sum(z.height + 4 for z in zooms)
            panel = Image.new("RGB", (SCREEN_W + 8 + zw, max(SCREEN_H, zh)), (24, 24, 24))
            panel.paste(fim, (0, 0))
            yy = 0
            for z in zooms:
                panel.paste(z, (SCREEN_W + 8, yy)); yy += z.height + 4
            panels.append(panel)
        cols_n = 2
        pw = max(p.width for p in panels); ph = max(p.height for p in panels)
        rows_n = (len(panels) + cols_n - 1) // cols_n
        sheet = Image.new("RGB", (cols_n * (pw + 10) + 10, rows_n * (ph + 10) + 40), (0, 0, 0))
        t = (f"QA {bgname}: decoded F1-128 alpha chick @0.69x, ground y={gy}, pet_x={pet_x}; "
             f"happy apex top y={apex[bgname]['apex_top_y']} (clock bottom y=201)")
        ImageDraw.Draw(sheet).text((10, 10), t, fill=(255, 255, 255), font=font(18))
        for i, p in enumerate(panels):
            r, c = divmod(i, cols_n)
            sheet.paste(p, (10 + c * (pw + 10), 40 + r * (ph + 10)))
        sheet.save(os.path.join(QA_DIR, path))
        print("wrote", os.path.join(QA_DIR, path), sheet.size)

if __name__ == "__main__":
    main()
