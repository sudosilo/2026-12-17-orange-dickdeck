// GREEN PHONE EDIT
// Turns a video file into a one bit clip and puts it inside the Bad Apple player for the Dick Deck.
// games/badapple/deck_video.h unpacks what pack() makes, so the two have to change together.
const HEAD = 24;

// ---------- packing ----------
class Coder {
  constructor(cap) { this.out = new Uint8Array(cap); this.n = 0; this.low = 0; this.range = 0xFFFFFFFF; this.cache = 0; this.wait = 1; this.full = false; }
  put(b) { if (this.n < this.out.length) this.out[this.n++] = b; else this.full = true; }
  shift() {
    if (this.low < 0xFF000000 || this.low >= 0x100000000) {
      const carry = this.low >= 0x100000000 ? 1 : 0;
      let c = this.cache;
      do { this.put((c + carry) & 255); c = 255; } while (--this.wait);
      this.cache = Math.floor(this.low / 0x1000000) & 255;
    }
    this.wait++;
    this.low = (this.low % 0x1000000) * 256;
  }
  bit(t, i, b) {
    const p = t[i], bound = (this.range >>> 16) * p;
    if (!b) { this.range = bound; t[i] = p + ((65536 - p) >> 5); }
    else { this.low += bound; this.range -= bound; t[i] = p - (p >> 5); }
    while (this.range < 0x1000000) { this.range = (this.range * 256) >>> 0; this.shift(); }
  }
  end() { for (let i = 0; i < 5; i++) this.shift(); }
}

// get(i) gives frame i as w times h bytes of 0 and 1. Returns null when the clip is over cap bytes.
export async function pack(get, w, h, frames, fps, cap, tick) {
  const co = new Coder(cap - HEAD), pix = new Uint16Array(2048).fill(32768), same = new Uint16Array(3).fill(32768);
  const S = w + 4;
  let cur = new Uint8Array(S * (h + 3)), old = new Uint8Array(S * (h + 3));
  for (let f = 0; f < frames; f++) {
    [cur, old] = [old, cur];
    const img = get(f);
    let before = 0;
    for (let y = 0; y < h; y++) {
      const r = (y + 2) * S + 2;
      let diff = 0;
      for (let x = 0; x < w; x++) { const v = img[y * w + x]; cur[r + x] = v; if (v !== old[r + x]) diff = 1; }
      co.bit(same, y ? 1 + before : 0, diff);
      before = diff;
      if (!diff) continue;
      for (let x = 0; x < w; x++) {
        const n = r + x;
        const k = cur[n - 1] | cur[n - 2] << 1 | cur[n - S - 1] << 2 | cur[n - S] << 3 | cur[n - S + 1] << 4 | cur[n - 2 * S] << 5
          | old[n] << 6 | old[n + 1] << 7 | old[n - 1] << 8 | old[n + S] << 9 | old[n - S] << 10;
        co.bit(pix, k, cur[n]);
      }
    }
    if (co.full) return null;
    if (tick && f % 60 === 59) await tick(f / frames);
  }
  co.end();
  if (co.full) return null;
  const out = new Uint8Array(HEAD + co.n), v = new DataView(out.buffer);
  out.set(new TextEncoder().encode("DDVIDEO1"));
  v.setUint32(8, co.n, true);
  v.setUint16(12, w, true); v.setUint16(14, h, true); v.setUint16(16, frames, true); v.setUint16(18, Math.round(fps * 100), true);
  out.set(co.out.subarray(0, co.n), HEAD);
  return out;
}

// ---------- the player image ----------
// The player ships with an empty space marked DDVIDEO0. The clip goes there, then the image's own checks are redone.
export function room(bin) {
  const mark = new TextEncoder().encode("DDVIDEO0");
  for (let i = 0; i + 16 < bin.length; i += 4) {
    let k = 0;
    while (k < 8 && bin[i + k] === mark[k]) k++;
    if (k === 8) { const cap = new DataView(bin.buffer, bin.byteOffset).getUint32(i + 8, true); if (cap > 100000 && i + cap <= bin.length) return { at: i, cap }; }
  }
  throw new Error("the player download is not right");
}
export async function insert(player, clip) {
  const bin = player.slice(), v = new DataView(bin.buffer), { at, cap } = room(bin);
  if (clip.length > cap) throw new Error("the clip is too big");
  bin.fill(0, at, at + cap);
  bin.set(clip, at);
  // a different clip has to look like a different build, or the launcher would play the old copy
  const id = new Uint8Array(await crypto.subtle.digest("SHA-256", clip));
  if (v.getUint32(32, true) !== 0xABCD5432) throw new Error("the player download is not right");
  bin.set(id, 32 + 144);
  let p = 24, sum = 0xEF;
  for (let s = 0; s < bin[1]; s++) {
    const len = v.getUint32(p + 4, true);
    p += 8;
    for (let i = 0; i < len; i++) sum ^= bin[p + i];
    p += len;
  }
  p = (p + 16) & ~15;
  bin[p - 1] = sum;
  if (bin[23] === 1) bin.set(new Uint8Array(await crypto.subtle.digest("SHA-256", bin.subarray(0, p))), p);
  return bin;
}

// ---------- reading the video ----------
const FPS = 15;
const once = (el, ev, ms) => new Promise((ok, no) => {
  const t = setTimeout(() => { off(); no(new Error("the browser stopped reading the video")); }, ms);
  const good = () => { off(); ok(); }, bad = () => { off(); no(new Error("this browser cannot play that file")); };
  const off = () => { clearTimeout(t); el.removeEventListener(ev, good); el.removeEventListener("error", bad); };
  el.addEventListener(ev, good); el.addEventListener("error", bad);
});

export async function readVideo(file, show) {
  const vid = document.createElement("video");
  vid.muted = true; vid.playsInline = true; vid.preload = "auto";
  // it has to be on the page, or some phones will not draw it
  vid.style.cssText = "position:fixed;left:0;top:0;width:2px;height:2px;opacity:0.01;pointer-events:none";
  document.body.append(vid);
  const url = URL.createObjectURL(file);
  try {
    const ready = once(vid, "loadeddata", 30000);
    vid.src = url;
    await ready;
    if (!vid.videoWidth) throw new Error("that file has no picture");
    if (!isFinite(vid.duration) || vid.duration <= 0) throw new Error("that file does not say how long it is");
    if (vid.duration > 600) throw new Error("that video is over ten minutes");
    const k = Math.min(320 / vid.videoWidth, 172 / vid.videoHeight);
    const w = Math.max(8, Math.round(vid.videoWidth * k)), h = Math.max(8, Math.round(vid.videoHeight * k));
    const n = Math.max(1, Math.floor(vid.duration * FPS));
    const cv = document.createElement("canvas");
    cv.width = w; cv.height = h;
    const g = cv.getContext("2d", { willReadFrequently: true });
    g.imageSmoothingQuality = "high";
    const got = new Array(n).fill(null), miss = new Float64Array(n).fill(9);
    const grab = (i, off) => {
      g.drawImage(vid, 0, 0, w, h);
      const d = g.getImageData(0, 0, w, h).data, a = new Uint8Array(w * h);
      for (let q = 0, z = 0; q < a.length; q++, z += 4) a[q] = (d[z] * 77 + d[z + 1] * 150 + d[z + 2] * 29) >> 8;
      got[i] = squeeze(a); miss[i] = off;
    };
    // first pass plays it fast and keeps every frame that shows up near its time
    if (vid.requestVideoFrameCallback) {
      let last = performance.now(), live = true;
      const onFrame = (now, meta) => {
        if (!live) return;
        last = performance.now();
        const i = Math.round(meta.mediaTime * FPS), off = Math.abs(meta.mediaTime - i / FPS);
        if (i < n && off < miss[i] && off < 0.6 / FPS) grab(i, off);
        show(Math.min(1, meta.mediaTime / vid.duration) * 0.7);
        vid.requestVideoFrameCallback(onFrame);
      };
      vid.requestVideoFrameCallback(onFrame);
      vid.playbackRate = 3;
      try {
        await vid.play();
        while (!vid.ended && performance.now() - last < 4000) await new Promise((r) => setTimeout(r, 100));
      } catch (e) {}
      live = false;
      vid.pause();
    }
    // second pass steps to whatever the first one missed
    const gaps = [];
    for (let i = 0; i < n; i++) if (!got[i]) gaps.push(i);
    for (let q = 0; q < gaps.length; q++) {
      const i = gaps[q], seek = once(vid, "seeked", 15000);
      vid.currentTime = Math.min(vid.duration - 0.001, (i + 0.25) / FPS);
      await seek;
      grab(i, 0);
      if (q % 8 === 0) show(0.7 + 0.3 * q / gaps.length);
    }
    return { w, h, n, fps: FPS, got };
  } finally {
    URL.revokeObjectURL(url);
    vid.removeAttribute("src");
    vid.load();
    vid.remove();
  }
}
// grey is kept as two bits a pixel: dark, a little dark, a little light, light
const LO = 116, HI = 140;
function squeeze(a) {
  const o = new Uint8Array((a.length + 3) >> 2);
  for (let i = 0; i < a.length; i++) o[i >> 2] |= (a[i] < LO ? 0 : a[i] < 128 ? 1 : a[i] < HI ? 2 : 3) << ((i & 3) * 2);
  return o;
}

// tries the sharpest clip first and steps down until it fits
export const STEPS = [[1, 1], [0.75, 1], [1, 2], [0.75, 2], [0.5, 1], [0.5, 2], [0.375, 2]];
export async function makeClip(v, cap, show) {
  for (const [scale, skip] of STEPS) {
    const w = Math.max(8, Math.round(v.w * scale)), h = Math.max(8, Math.round(v.h * scale));
    const held = new Uint8Array(w * h), frames = Math.ceil(v.n / skip);
    const get = (f) => {
      const s = v.got[f * skip];
      for (let y = 0, q = 0; y < h; y++) {
        const sy = Math.min(v.h - 1, Math.floor((y + 0.5) * v.h / h)) * v.w;
        for (let x = 0; x < w; x++, q++) {
          const i = sy + Math.min(v.w - 1, Math.floor((x + 0.5) * v.w / w)), t = s[i >> 2] >> ((i & 3) * 2) & 3;
          // greys in the middle keep what they were, which stops the edges from flickering
          if (t === 0) held[q] = 0; else if (t === 3) held[q] = 1; else if (f === 0) held[q] = t >> 1;
        }
      }
      return held;
    };
    const clip = await pack(get, w, h, frames, v.fps / skip, cap, async (p) => { show(p); await new Promise((r) => setTimeout(r, 0)); });
    if (clip) return clip;
  }
  throw new Error("that video has too much going on to fit");
}
