// ORANGE PHONE EDIT
// The Dick Deck in a browser. emulator/build.py compiles the real menu and the real games to WebAssembly,
// and this file plays the part of the board: clock, tasks, touch, tilt, flash, saved scores, memory card and restart.

const W = 172, H = 320, SECTOR = 4096;
const SLOT0 = 0xE0000, slotAt = (i) => SLOT0 + i * 0x80000, slotSize = (i) => (i === 11 ? 0x180000 : 0x80000);
const enc = new TextEncoder(), dec = new TextDecoder();
const b64 = (u) => { let s = ""; for (let i = 0; i < u.length; i += 8192) s += String.fromCharCode(...u.subarray(i, i + 8192)); return btoa(s); };
const unb64 = (s) => Uint8Array.from(atob(s), (c) => c.charCodeAt(0));
const load = (k) => { try { return JSON.parse(localStorage.getItem(k)) || {}; } catch (e) { return {}; } };
const save = (k, v) => { try { localStorage.setItem(k, JSON.stringify(v)); } catch (e) {} };

// ---------- flash and saved settings, kept in this browser ----------
class Flash {
  constructor() { this.sec = new Map(); for (const [k, v] of Object.entries(load("deckFlash"))) this.sec.set(+k, unb64(v)); }
  read(at, out) {
    for (let i = 0; i < out.length;) {
      const s = Math.floor((at + i) / SECTOR), o = (at + i) % SECTOR, n = Math.min(SECTOR - o, out.length - i), d = this.sec.get(s);
      if (d) out.set(d.subarray(o, o + n), i); else out.fill(255, i, i + n);
      i += n;
    }
  }
  write(at, d) {
    for (let i = 0; i < d.length;) {
      const s = Math.floor((at + i) / SECTOR), o = (at + i) % SECTOR, n = Math.min(SECTOR - o, d.length - i);
      // only the front of a game slot matters here, the game itself comes from the site
      const inSlot = s * SECTOR >= SLOT0 && (s * SECTOR - (s * SECTOR >= slotAt(11) ? slotAt(11) : SLOT0)) % 0x80000 !== 0;
      if (!inSlot) { if (!this.sec.has(s)) this.sec.set(s, new Uint8Array(SECTOR).fill(255)); this.sec.get(s).set(d.subarray(i, i + n), o); }
      i += n;
    }
    this.keep();
  }
  erase(at, n) { for (const s of [...this.sec.keys()]) if (s * SECTOR >= at && s * SECTOR < at + n) this.sec.delete(s); this.keep(); }
  keep() { clearTimeout(this.t); this.t = setTimeout(() => this.now(), 200); }
  now() { clearTimeout(this.t); this.t = 0; const o = {}; for (const [k, v] of this.sec) o[k] = b64(v); save("deckFlash", o); }
}
class Settings {
  constructor() { this.m = load("deckSettings"); }
  get(k) { return this.m[k] === undefined ? null : unb64(this.m[k]); }
  set(k, d) { if (d) this.m[k] = b64(d); else delete this.m[k]; save("deckSettings", this.m); }
}

// ---------- the memory card ----------
function gameHeader(g) {
  const h = new Uint8Array(SECTOR), v = new DataView(h.buffer);
  h[0] = 0xE9; h[1] = 1; v.setUint16(12, 13, true);
  v.setUint32(32, 0xABCD5432, true); v.setUint32(40, g.size, true);
  h.set(enc.encode(g.id), 32 + 48);
  h.set(enc.encode(g.id.padEnd(32, ".").slice(0, 32)), 32 + 144);
  return h;
}
class Card {
  constructor(games) {
    this.in = true; this.files = new Map(); this.open = new Map(); this.next = 1;
    for (const g of games) this.files.set(`/sd/games/${g.name[0].toUpperCase()}/${g.name}.bin`, { size: g.size, head: gameHeader(g) });
  }
  list(dir) {
    const seen = new Map();
    for (const p of this.files.keys()) if (p.startsWith(dir + "/")) { const rest = p.slice(dir.length + 1), cut = rest.indexOf("/"); seen.set(cut < 0 ? rest : rest.slice(0, cut), cut < 0 ? 1 : 2); }
    return [...seen];
  }
  op(op, a, b, buf, n) {
    if (!this.in) return op === 5 ? 0 : op === 0 || op === 1 ? 0 : -1;
    const f = this.open.get(op === 3 || op === 4 ? +a : n);
    switch (op) {
      case 0: return 1;
      case 1: return a === "/" || this.files.has("/sd" + a) ? 1 : 0;
      case 2: {
        if (b[0] === "w") this.files.set(a, { size: 0, head: new Uint8Array(SECTOR), whole: a.includes("/cards/") });  // PURPLE EDIT: Dick Print cards are kept whole
        const file = this.files.get(a);
        if (!file) return -1;
        this.open.set(this.next, { file, at: 0 });
        return this.next++;
      }
      case 3: {
        if (!f) return 0;
        const k = Math.max(0, Math.min(n, f.file.size - f.at)), out = buf(k);
        out.fill(0);
        if (f.at < f.file.head.length) out.set(f.file.head.subarray(f.at, Math.min(f.file.head.length, f.at + k)));
        f.at += k;
        return k;
      }
      case 4: {
        if (!f) return 0;
        if (f.file.whole && f.at + n > f.file.head.length) { const big = new Uint8Array((f.at + n) * 2); big.set(f.file.head); f.file.head = big; }
        if (f.at < f.file.head.length) f.file.head.set(buf(n).subarray(0, f.file.head.length - f.at), f.at);
        f.at += n; f.file.size = Math.max(f.file.size, f.at);
        return n;
      }
      case 5: this.open.delete(n); return 0;
      case 6: return this.files.has(a) ? this.files.get(a).size : -1;
      case 7: {
        const l = this.list(a);
        if (n < 0) return l.length ? 0 : -1;
        if (n >= l.length) return 0;
        const name = enc.encode(l[n][0]), o = buf(name.length + 1);
        o.set(name); o[name.length] = 0;
        return l[n][1];
      }
      case 8: return this.files.delete(a) ? 0 : -1;
      case 9: { const x = this.files.get(a); if (!x) return -1; this.files.delete(a); this.files.set(b, x); return 0; }
      case 10: return 0;
      case 11: if (f) f.at = 0; return 0;
    }
    return -1;
  }
}

class Restart extends Error {}

// ---------- the board ----------
export class Deck {
  constructor(base, games, on = {}) {
    this.base = base; this.games = games; this.on = on;
    this.flash = new Flash(); this.set = new Settings(); this.card = new Card(games);
    this.mods = new Map();
    this.boot = -1; this.running = -1;
    this.touches = []; this.held = []; this.liftAt = 0; this.bootPin = false;
    this.g = [0, 0, 1];
    this.air = []; this.id = 0xDDC600;
    this.frame = new Uint16Array(W * H); this.fresh = false; this.light = 255;
    this.bulbs = +(this.set.get("page/bulbs") || [0])[0]; this.joinAt = 0;
    this.gen = 0; this.ex = null; this.clip = null; this.fault = "";
  }
  slotGame(i) {
    const h = new Uint8Array(256);
    this.flash.read(slotAt(i) + 32, h);
    if (new DataView(h.buffer).getUint32(0, true) !== 0xABCD5432) return null;
    const id = dec.decode(h.subarray(48, 80)).replace(/\0.*$/s, "");
    return this.games.find((g) => g.id === id) || null;
  }
  async module(id) {
    if (!this.mods.has(id)) {
      const r = await fetch(`${this.base}${id}.wasm`, { cache: "no-cache" });
      if (!r.ok) throw new Error("could not load " + id);
      this.mods.set(id, await WebAssembly.compile(await r.arrayBuffer()));
    }
    return this.mods.get(id);
  }
  // power on, or what RESET does: run whatever the boot partition says
  async reset() {
    const gen = ++this.gen;
    this.ex = null; this.light = 0; this.fault = "";
    const g = this.boot >= 0 ? this.slotGame(this.boot) : null;
    if (!g) this.boot = -1;
    this.running = this.boot; this.game = g;
    this.on.start && this.on.start(g);
    let mod;
    try { mod = await this.module(g ? g.id : "dickdeck"); }
    catch (e) { if (gen === this.gen) { this.fault = "The page could not load that. Check the connection and press RESET."; this.boot = -1; } return; }
    if (gen !== this.gen) return;
    this.now = 0; this.budget = 0; this.tasks = []; this.cur = null; this.serial = []; this.said = "";
    const none = new Proxy({}, { get: () => () => 8 });
    const imp = { deck: this.imports() };
    for (const i of WebAssembly.Module.imports(mod)) if (!imp[i.module]) imp[i.module] = none;
    const ex = (await WebAssembly.instantiate(mod, imp)).exports;
    if (gen !== this.gen) return;
    this.ex = ex;
    if (ex._initialize) ex._initialize();
    if (g && g.id === "badapple" && this.clip) this.putClip();
    this.addTask(0, 0);
  }
  putClip() {
    const u = new Uint8Array(this.ex.memory.buffer), m = enc.encode("DDVIDEO0");
    for (let i = 0; i + 16 < u.length; i += 4) {
      if (u[i] !== m[0] || m.some((c, k) => u[i + k] !== c)) continue;
      const cap = u[i + 8] | u[i + 9] << 8 | u[i + 10] << 16;
      if (cap < 100000) continue;
      u.fill(0, i, i + cap); u.set(this.clip, i);
      return;
    }
  }

  // ---------- tasks: each has its own stack and sleeps inside hal_delay ----------
  addTask(fn, arg) {
    const e = this.ex, size = 65536, asy = 16384, stack = fn ? e.hal_alloc(size) + size : e.__stack_pointer.value, buf = e.hal_alloc(asy);
    this.tasks.push({ fn, arg, top: stack, sp: stack, buf, end: buf + asy, wake: this.now, on: false });
  }
  runTask(t) {
    const e = this.ex, back = e.__stack_pointer.value;
    this.cur = t;
    if (t.on) e.asyncify_start_rewind(t.buf);
    t.on = true;
    e.__stack_pointer.value = t.sp;
    if (t.fn) e.hal_run(t.fn, t.arg); else e.hal_main();
    if (e.asyncify_get_state() === 1) e.asyncify_stop_unwind();
    else this.tasks.splice(this.tasks.indexOf(t), 1);
    e.__stack_pointer.value = back;
    this.cur = null;
  }
  // runs the board up to this many more milliseconds
  step(ms) {
    if (!this.ex) return;
    this.budget += ms;
    if (this.now - this.budget > 200) this.budget = this.now;
    const gen = this.gen;
    try {
      if (this.irq) { this.irq = false; this.ex.hal_irq(); }
      for (let guard = 0; guard < 20000; guard++) {
        let t = null;
        for (const q of this.tasks) if (!t || q.wake < t.wake) t = q;
        if (!t || t.wake > this.budget || this.now > this.budget) break;
        this.now = Math.max(this.now, t.wake);
        this.runTask(t);
        if (gen !== this.gen) return;
      }
    } catch (e) {
      if (e instanceof Restart) { this.reset(); return; }
      this.ex = null; this.gen++; this.boot = -1;
      this.fault = "The game crashed: " + e.message + ". Press RESET.";
      console.error(e);
    }
  }

  // ---------- touch ----------
  touch(list) {
    if (list.length) { if (!this.held.length) this.irq = true; this.held = list; this.seen = false; this.touches = list; }
    else { this.touches = []; if (this.held.length) this.liftAt = (this.now || 0) + 90; }
  }

  imports() {
    const D = this, u8 = (p, n) => new Uint8Array(D.ex.memory.buffer, p, n);
    const str = (p) => { const u = new Uint8Array(D.ex.memory.buffer); let e = p; while (u[e]) e++; return dec.decode(u.subarray(p, e)); };
    const slotIx = (s) => s;
    return {
      hal_delay(ms) {
        const e = D.ex;
        if (e.asyncify_get_state() === 2) { e.asyncify_stop_rewind(); return; }
        const t = D.cur, wake = D.now + ms;
        if (wake <= D.budget && D.tasks.every((q) => q === t || q.wake > wake)) { D.now = wake; return; }
        t.wake = wake; t.sp = e.__stack_pointer.value;
        const v = new Int32Array(e.memory.buffer, t.buf, 2);
        v[0] = t.buf + 8; v[1] = t.end;
        e.asyncify_start_unwind(t.buf);
      },
      hal_now() { D.now += 0.002; return D.now; },
      hal_spend(ms) { D.now += ms; },
      hal_restart() { throw new Restart(); },
      hal_random: () => (Math.random() * 4294967296) | 0,
      hal_present(p) { D.frame.set(new Uint16Array(D.ex.memory.buffer, p, W * H)); D.fresh = true; },
      hal_light(l) { D.light = l; },
      hal_touch(p) {
        const o = u8(p, 14);
        let l = D.touches;
        if (!l.length && D.held.length) { if (D.now < D.liftAt || !D.seen) l = D.held; else D.held = []; }
        D.seen = true;
        o[1] = l.length;
        l.slice(0, 2).forEach((t, i) => { const x = W - 1 - t.x, q = 2 + i * 6; o[q] = x >> 8; o[q + 1] = x; o[q + 2] = t.y >> 8; o[q + 3] = t.y; });
      },
      hal_imu(p) { new Float32Array(D.ex.memory.buffer, p, 3).set(D.g.map((v) => v + (Math.random() - 0.5) * 0.004)); },
      hal_pin(p) { return p === 9 ? (D.bootPin ? 0 : 1) : p === 21 ? (D.touches.length ? 0 : 1) : 1; },
      hal_task(fn, arg) { D.addTask(fn, arg); },
      hal_serial_out(p, n) { D.said += dec.decode(u8(p, n).slice()); let k; while ((k = D.said.indexOf("\n")) >= 0) { const s = D.said.slice(0, k).trim(); D.said = D.said.slice(k + 1); D.on.serial && D.on.serial(s); } },
      hal_serial_in(take) { return take ? (D.serial.length ? D.serial.shift() : -1) : D.serial.length; },
      hal_nvs_get(ns, k, p, n) { const d = D.set.get(str(ns) + "/" + str(k)); if (!d) return -1; if (n) u8(p, Math.min(n, d.length)).set(d.subarray(0, n)); return d.length; },
      hal_nvs_set(ns, k, p, n) { D.set.set(str(ns) + "/" + str(k), n < 0 ? null : u8(p, n).slice()); },
      // ESP-NOW: a page running several decks passes these between them
      hal_air_out(p, n) { D.on.air && D.on.air(u8(p, n).slice()); },
      hal_air_in(p, cap) { const m = D.air.shift(); if (!m) return 0; u8(p, cap).set(m); return m.length; },
      hal_chip_id: () => D.id,
      hal_flash_read(at, p, n) { D.flash.read(at >>> 0, u8(p, n)); },
      hal_flash_write(at, p, n) { D.flash.write(at >>> 0, u8(p, n).slice()); },
      hal_flash_erase(at, n) { D.flash.erase(at >>> 0, n >>> 0); },
      hal_boot_get(r) { return r ? D.running : D.boot; },
      hal_boot_set(s) { D.boot = slotIx(s); },
      hal_sd(op, a, b, p, n) { return D.card.op(op, str(a), str(b), (k) => u8(p, k), n); },
      hal_bulbs(op, r, g, b) {
        if (op === 0) {
          if (D.joinAt && D.now > D.joinAt && D.bulbs < 3) { D.bulbs++; D.joinAt = D.bulbs < 3 ? D.now + 1500 : 0; D.set.set("page/bulbs", new Uint8Array([D.bulbs])); D.on.bulbs && D.on.bulbs(D.bulbs, null); }
          return D.bulbs;
        }
        if (op === 1) D.on.bulbs && D.on.bulbs(D.bulbs, `rgb(${r},${g},${b})`);
        if (op === 4) D.joinAt = D.now + 2500;
        if (op === 5) { D.bulbs = 0; D.joinAt = 0; D.set.set("page/bulbs", null); }
        return 0;
      }
    };
  }
  send(line) { for (const c of enc.encode(line + "\n")) this.serial.push(c); }
}

// ---------- Easy Mellow's phone half: one loop per part, every change lands on the bar line ----------
export class Mellow {
  constructor() { this.cur = [-1, -1, -1, -1]; this.next = [-2, -2, -2, -2]; this.voice = []; this.last = -1; this.start = 0; }
  async open() {
    if (this.ac) return this.ready;
    const ac = this.ac = new AudioContext();
    this.out = ac.createDynamicsCompressor(); this.out.connect(ac.destination);
    const page = ["intro", "verse", "chorus", "breakdown"], part = ["drums", "bass", "hook", "weird"];
    this.ready = Promise.all(Array.from({ length: 16 }, async (_, i) => ac.decodeAudioData(await (await fetch(`mellow-loops/${page[i >> 2]}-${part[i & 3]}.wav`)).arrayBuffer())))
      .then((b) => { this.bufs = b; this.len = b[0].duration; this.bar = this.len / 2; });
    this.timer = setInterval(() => this.tick(), 25);
    return this.ready;
  }
  async press(p) {
    await this.open();
    if (this.ac.state !== "running") await this.ac.resume();
    const k = p & 3, quiet = this.cur.every((c) => c < 0) && this.next.every((n) => n < 0);
    const want = this.next[k] === -2 ? this.cur[k] : this.next[k], to = want === p ? -1 : p;
    this.next[k] = to === this.cur[k] ? -2 : to;
    if (quiet && this.next[k] !== -2) { this.start = this.ac.currentTime + 0.05; this.last = -1; }
    this.tick();
  }
  tick() {
    if (!this.bufs || this.next.every((n) => n === -2)) return;
    const t = this.ac.currentTime;
    let at = this.start + Math.max(0, Math.ceil((t - this.start) / this.bar - 1e-6)) * this.bar;
    if (at <= this.last + 1e-4) at += this.bar;
    if (at - t > 0.12) return;
    this.last = at;
    const off = (at - this.start) % this.len;
    for (let k = 0; k < 4; k++) {
      if (this.next[k] === -2) continue;
      const v = this.voice[k];
      if (v) { v.g.gain.setValueAtTime(1, at); v.g.gain.linearRampToValueAtTime(0, at + 0.006); v.s.stop(at + 0.01); this.voice[k] = null; }
      if (this.next[k] >= 0) {
        const s = this.ac.createBufferSource(), g = this.ac.createGain();
        s.buffer = this.bufs[this.next[k]]; s.loop = true;
        g.gain.setValueAtTime(0, at); g.gain.linearRampToValueAtTime(1, at + 0.006);
        s.connect(g); g.connect(this.out); s.start(at, off);
        this.voice[k] = { s, g };
      }
      this.cur[k] = this.next[k]; this.next[k] = -2;
    }
  }
  state() {
    const s = new Array(16).fill(0);
    for (let k = 0; k < 4; k++) { if (this.cur[k] >= 0) s[this.cur[k]] = this.next[k] === -2 ? 2 : 3; if (this.next[k] >= 0) s[this.next[k]] = 1; }
    return s.join("");
  }
  close() { clearInterval(this.timer); if (this.ac) this.ac.close(); }
}
