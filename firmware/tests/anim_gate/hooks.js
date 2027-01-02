// Runs inside the page before the prototype. Replaces the clock, the random source and the
// frame loop so every run is identical, and records what is drawn instead of trusting game state.
(() => {
  let now = 0;
  let seed = 0x51f15e;
  let queue = [];
  let frame = null;
  let inText = false;
  const vibrations = [];

  Math.random = () => {
    seed = (seed + 0x6d2b79f5) | 0;
    let t = Math.imul(seed ^ (seed >>> 15), 1 | seed);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
  performance.now = () => now;
  window.requestAnimationFrame = (fn) => queue.push(fn);
  Object.defineProperty(navigator, "vibrate", {
    value: (pattern) => { vibrations.push({ t: now, pattern: [].concat(pattern) }); return true; }
  });

  const proto = CanvasRenderingContext2D.prototype;
  const matrix = (c) => { const m = c.getTransform(); return [m.a, m.b, m.c, m.d, m.e, m.f]; };
  const isWatch = (c) => c.canvas.id === "watchCanvas";

  const drawImage = proto.drawImage;
  proto.drawImage = function (img, ...a) {
    if (frame && isWatch(this)) {
      const sheet = (img.src || "").split("/").pop();
      if (a.length === 8) frame.sprites.push({ sheet, m: matrix(this), alpha: this.globalAlpha, sx: a[0], sy: a[1], sw: a[2], sh: a[3], dx: a[4], dy: a[5], dw: a[6], dh: a[7] });
      else if (sheet === "battle_arena_bg.jpg") frame.camera = matrix(this);
    }
    return drawImage.call(this, img, ...a);
  };

  const fillText = proto.fillText;
  proto.fillText = function (text, x, y) {
    if (frame && isWatch(this) && !inText) {
      const b = this.measureText(text);
      const style = String(this.fillStyle);
      const rgba = /rgba\(.*,\s*([\d.]+)\)/.exec(style);
      frame.texts.push({
        text: String(text), m: matrix(this), alpha: this.globalAlpha * (rgba ? +rgba[1] : 1),
        box: [x - b.actualBoundingBoxLeft, y - b.actualBoundingBoxAscent, x + b.actualBoundingBoxRight, y + b.actualBoundingBoxDescent]
      });
    }
    return fillText.apply(this, arguments);
  };

  for (const prop of ["shadowBlur", "filter"]) {
    const d = Object.getOwnPropertyDescriptor(proto, prop);
    Object.defineProperty(proto, prop, {
      get() { return d.get.call(this); },
      set(v) { if (frame && v && v !== "none") frame.costly += 1; d.set.call(this, v); }
    });
  }

  window.__GATE__ = {
    step(ms, capture) {
      frame = { sprites: [], texts: [], camera: [1, 0, 0, 1, 0, 0], costly: 0 };
      now += ms;
      const run = queue;
      queue = [];
      run.forEach((fn) => fn(now));
      const out = frame;
      frame = null;
      const canvas = document.getElementById("watchCanvas");
      const px = canvas.getContext("2d").getImageData(0, 0, canvas.width, canvas.height).data;
      let luma = 0, hash = 2166136261, changed = 0;
      const last = this.last;
      for (let i = 0; i < px.length; i += 4) {
        luma += 0.2126 * px[i] + 0.7152 * px[i + 1] + 0.0722 * px[i + 2];
        const v = (px[i] << 16) | (px[i + 1] << 8) | px[i + 2];
        hash = Math.imul(hash ^ v, 16777619);
        if (last && (last[i] !== px[i] || last[i + 1] !== px[i + 1] || last[i + 2] !== px[i + 2])) changed += 1;
      }
      this.last = px;
      out.t = now;
      out.luma = luma / (px.length / 4) / 255;
      out.hash = hash >>> 0;
      out.changed = changed / (px.length / 4);
      out.vibrations = vibrations.splice(0);
      const s = window.__CHICK_BATTLE__.getState();
      out.state = {
        mode: s.mode, step: s.patternStep, pattern: s.patternName, dir: s.expectedDir, wei: s.unblockableNow,
        ringMs: s.ringDurationMs, combo: s.combo, enemyHp: s.enemyHp, playerHp: s.playerHp,
        ultMs: s.ultElapsedMs, ultTotal: s.ultDurationMs, ultDots: s.ultDots
      };
      if (capture) out.image = canvas.toDataURL("image/jpeg", 0.82);
      return out;
    }
  };
})();
