const zlib = require('zlib');
const fs = require('fs');

function crc32(buf) {
  let c = 0xffffffff;
  for (let i = 0; i < buf.length; i++) {
    c ^= buf[i];
    for (let k = 0; k < 8; k++) c = (c >>> 1) ^ (0xedb88320 & -(c & 1));
  }
  return (c ^ 0xffffffff) >>> 0;
}

function pngChunk(type, data) {
  const len = Buffer.alloc(4);
  len.writeUInt32BE(data.length, 0);
  const t = Buffer.from(type, 'ascii');
  const crc = Buffer.alloc(4);
  crc.writeUInt32BE(crc32(Buffer.concat([t, data])), 0);
  return Buffer.concat([len, t, data, crc]);
}

function savePng(filePath, size, rgba) {
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(size, 0);
  ihdr.writeUInt32BE(size, 4);
  ihdr[8] = 8; // 8-bit depth
  ihdr[9] = 6; // RGBA
  const raw = Buffer.alloc(size * (size * 4 + 1));
  for (let y = 0; y < size; y++) {
    const row = y * (size * 4 + 1);
    raw[row] = 0;
    rgba.copy(raw, row + 1, y * size * 4, (y + 1) * size * 4);
  }
  const idat = zlib.deflateSync(raw, { level: 9 });
  const sig = Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]);
  const out = Buffer.concat([sig, pngChunk('IHDR', ihdr), pngChunk('IDAT', idat), pngChunk('IEND', Buffer.alloc(0))]);
  fs.writeFileSync(filePath, out);
}

const clamp = (v, lo, hi) => (v < lo ? lo : v > hi ? hi : v);

function sdCircle(x, y, cx, cy, r) {
  return Math.hypot(x - cx, y - cy) - r;
}

function sdBox(x, y, cx, cy, hw, hh, r = 0) {
  const dx = Math.abs(x - cx) - (hw - r);
  const dy = Math.abs(y - cy) - (hh - r);
  return Math.hypot(Math.max(dx, 0), Math.max(dy, 0)) + Math.min(Math.max(dx, dy), 0) - r;
}

function sdSeg(x, y, ax, ay, bx, by, r = 0) {
  const px = x - ax, py = y - ay;
  const dx = bx - ax, dy = by - ay;
  const t = clamp((px * dx + py * dy) / (dx * dx + dy * dy + 1e-9), 0, 1);
  return Math.hypot(px - dx * t, py - dy * t) - r;
}

function sdDiamond(x, y, cx, cy, rx, ry) {
  const dx = Math.abs(x - cx) / rx;
  const dy = Math.abs(y - cy) / ry;
  return (dx + dy - 1) * Math.min(rx, ry) * 0.7071;
}

function sdStar4(x, y, cx, cy, rOuter, rInner) {
  const ax = Math.abs(x - cx), ay = Math.abs(y - cy);
  const bx = Math.max(ax, ay), by = Math.min(ax, ay);
  const k = rOuter / rInner;
  return ((bx + by * (k - 1)) / Math.hypot(1, k - 1)) - (rOuter / Math.hypot(1, k - 1));
}

function sdPoly(x, y, pts) {
  let d = 1e9, s = 1;
  for (let i = 0, j = pts.length - 1; i < pts.length; j = i++) {
    const [ax, ay] = pts[j], [bx, by] = pts[i];
    const ex = bx - ax, ey = by - ay;
    const wx = x - ax, wy = y - ay;
    const t = clamp((wx * ex + wy * ey) / (ex * ex + ey * ey + 1e-9), 0, 1);
    const dist = Math.hypot(wx - ex * t, wy - ey * t);
    if (dist < d) d = dist;
    const c1 = y >= ay, c2 = y < by, c3 = ex * wy > ey * wx;
    if ((c1 && c2 && c3) || (!c1 && !c2 && !c3)) s = -s;
  }
  return s * d;
}

// Renders SDF in normalized [-1, 1] coords with GTA VI crisp white fill + dark outline.
function renderIcon(size, evalSdf) {
  const buf = Buffer.alloc(size * size * 4);
  const px = 2.0 / size;
  const outline = px * 2.6;
  const aa = px * 0.9;
  for (let iy = 0; iy < size; iy++) {
    const y = ((iy + 0.5) / size) * 2 - 1;
    for (let ix = 0; ix < size; ix++) {
      const x = ((ix + 0.5) / size) * 2 - 1;
      const d = evalSdf(x, y);
      const fillA = clamp(0.5 - d / aa, 0, 1);
      const outA = clamp(0.5 - (d - outline) / aa, 0, 1);
      const idx = (iy * size + ix) * 4;
      if (outA <= 0.002) continue;
      // White interior over dark outline (premultiplied-safe straight RGBA)
      const rgb = Math.round(fillA * 255);
      buf[idx] = rgb;
      buf[idx + 1] = rgb;
      buf[idx + 2] = rgb;
      buf[idx + 3] = Math.round(outA * 255);
    }
  }
  return buf;
}

module.exports = { savePng, renderIcon, sdCircle, sdBox, sdSeg, sdDiamond, sdStar4, sdPoly };
