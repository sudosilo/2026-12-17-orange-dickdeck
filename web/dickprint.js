// PURPLE EDIT
// Turns a picture into a Dick Print card: a 640 by 1024 JPEG for the printer and a 125 by 200 picture for the deck's screen.
export const W = 640, H = 1024, PW = 125, PH = 200;

export async function readPicture(file) {
  const url = URL.createObjectURL(file);
  try {
    const img = new Image();
    img.src = url;
    await img.decode();
    if (!img.naturalWidth) throw 0;
    return img;
  } catch (e) { throw new Error(file.name + " is not a picture this browser can open"); }
  finally { setTimeout(() => URL.revokeObjectURL(url), 1000); }
}
// the color around the outside of the card, so the leftover edge blends in
function edgeColor(img) {
  const c = document.createElement("canvas"); c.width = c.height = 32;
  const x = c.getContext("2d"); x.fillStyle = "#fff"; x.fillRect(0, 0, 32, 32); x.drawImage(img, 0, 0, 32, 32);
  const d = x.getImageData(0, 0, 32, 32).data, v = [[], [], []];
  for (let j = 0; j < 32; j++) for (let i = 0; i < 32; i++) if (i < 2 || j < 2 || i > 29 || j > 29) for (let k = 0; k < 3; k++) v[k].push(d[(j * 32 + i) * 4 + k]);
  return "rgb(" + v.map((a) => a.sort((p, q) => p - q)[a.length >> 1]).join(",") + ")";
}
// opt.fill crops the picture to cover the paper, otherwise the whole picture shows. opt.pink is 0 to 100
export function drawCard(img, opt) {
  const c = document.createElement("canvas"); c.width = W; c.height = H;
  const x = c.getContext("2d", { willReadFrequently: true });
  x.fillStyle = "#fff"; x.fillRect(0, 0, W, H);
  if (!opt.fill) { x.fillStyle = edgeColor(img); x.fillRect(0, 0, W, H); }
  const iw = img.naturalWidth, ih = img.naturalHeight, wide = iw > ih, a = wide ? ih : iw, b = wide ? iw : ih;
  const s = opt.fill ? Math.max(W / a, H / b) : Math.min(W / a, H / b);
  x.imageSmoothingQuality = "high";
  x.translate(W / 2, H / 2);
  if (wide) x.rotate(Math.PI / 2);
  x.drawImage(img, -iw * s / 2, -ih * s / 2, iw * s, ih * s);
  x.setTransform(1, 0, 0, 1, 0, 0);
  return c;
}
// browsers tuck a color profile into the file, and the printer wants a plain one
function plain(u) {
  const out = [u.subarray(0, 2)];
  for (let i = 2; i + 4 < u.length;) {
    if (u[i] !== 0xFF || u[i + 1] === 0xDA) { out.push(u.subarray(i)); break; }
    const n = 2 + (u[i + 2] << 8 | u[i + 3]), m = u[i + 1];
    if (!(m > 0xE0 && m <= 0xEF) && m !== 0xFE) out.push(u.subarray(i, i + n));
    i += n;
  }
  const r = new Uint8Array(out.reduce((a, p) => a + p.length, 0));
  let at = 0;
  for (const p of out) { r.set(p, at); at += p.length; }
  return r;
}
const blob = (c, q) => new Promise((r) => c.toBlob(r, "image/jpeg", q));
export async function makeCard(img, opt) {
  const c = drawCard(img, opt), x = c.getContext("2d", { willReadFrequently: true });
  const s = document.createElement("canvas"); s.width = PW; s.height = PH;
  const sx = s.getContext("2d", { willReadFrequently: true }); sx.imageSmoothingQuality = "high"; sx.drawImage(c, 0, 0, PW, PH);
  const t = sx.getImageData(0, 0, PW, PH).data, pic = new Uint8Array(PW * PH * 2);
  for (let i = 0; i < PW * PH; i++) { const p = (t[i * 4] >> 3) << 11 | (t[i * 4 + 1] >> 2) << 5 | t[i * 4 + 2] >> 3; pic[i * 2] = p; pic[i * 2 + 1] = p >> 8; }
  // the printer leans pink, so the middle greens go up a little. White and black stay put
  if (opt.pink) {
    const lift = new Uint8ClampedArray(256);
    for (let v = 0; v < 256; v++) { const m = v / 255; lift[v] = Math.round(v + 255 * opt.pink / 100 * 0.1 * 4 * m * (1 - m)); }
    const d = x.getImageData(0, 0, W, H);
    for (let i = 1; i < d.data.length; i += 4) d.data[i] = lift[d.data[i]];
    x.putImageData(d, 0, 0);
  }
  let jpg;
  for (const q of [0.93, 0.85, 0.7, 0.5]) { jpg = plain(new Uint8Array(await (await blob(c, q)).arrayBuffer())); if (jpg.length < 700000) break; }
  if (jpg[0] !== 0xFF || jpg[1] !== 0xD8) throw new Error("this browser could not make the print file");
  return { jpg, pic };
}
export function cleanName(s) { return s.replace(/\.[^.]*$/, "").replace(/[^A-Za-z0-9 _-]+/g, " ").replace(/\s+/g, " ").trim().slice(0, 24).trim() || "Card"; }
const T = Array.from({ length: 256 }, (_, n) => { for (let k = 0; k < 8; k++) n = n & 1 ? 0xEDB88320 ^ (n >>> 1) : n >>> 1; return n >>> 0; });
export function crc32(u) { let c = 0xFFFFFFFF; for (const b of u) c = T[(c ^ b) & 255] ^ (c >>> 8); return (c ^ 0xFFFFFFFF) >>> 0; }
