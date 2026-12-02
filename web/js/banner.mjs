// The HOME Menu version's banner: the game's title logo, from the visitor's ROM, on the upper screen. The release's
// .cia has a placeholder banner (no game content); the logo gets in here, in the browser (or `make cia ROM=...`).

export const BANNER_W = 256, BANNER_H = 128;
const CGFX_HEADER = 0x1580, CGFX_SIZE = CGFX_HEADER + BANNER_W * BANNER_H * 2;  // bannertool's model, then its texture
const CBMD_HEADER = 0x88;

// A file of the ROM's file system by its path ("menu/title/bg_us.bch"), or null.
export function romFile(rom, path) {
  const v = new DataView(rom.buffer, rom.byteOffset, rom.byteLength);
  const fnt = v.getUint32(0x40, true), fat = v.getUint32(0x48, true);
  let dir = 0;
  const parts = path.split("/");
  for (let p = 0; p < parts.length; p++) {
    let at = fnt + v.getUint32(fnt + dir * 8, true), id = v.getUint16(fnt + dir * 8 + 4, true), found = false;
    for (let len = rom[at++]; len; len = rom[at++]) {
      const name = String.fromCharCode(...rom.subarray(at, at + (len & 0x7f)));
      at += len & 0x7f;
      if (len & 0x80) {
        const sub = v.getUint16(at, true) & 0xfff;
        at += 2;
        if (name === parts[p] && p < parts.length - 1) { dir = sub; found = true; break; }
      } else {
        if (name === parts[p] && p === parts.length - 1) return rom.subarray(v.getUint32(fat + id * 8, true), v.getUint32(fat + id * 8 + 4, true));
        id++;
      }
    }
    if (!found) return null;
  }
  return null;
}

// The DS's LZ77 (type 0x10, here after a "LZ77" tag or not) and LZ11 (type 0x11) unpacked.
export function unpack(data) {
  if (String.fromCharCode(...data.subarray(0, 4)) === "LZ77") data = data.subarray(4);
  const type = data[0], size = data[1] | (data[2] << 8) | (data[3] << 16);
  if (type !== 0x10 && type !== 0x11) throw new Error("Not LZ77 or LZ11.");
  const out = new Uint8Array(size);
  let at = 4, n = 0;
  while (n < size) {
    const flags = data[at++];
    for (let bit = 0x80; bit && n < size; bit >>= 1) {
      if (!(flags & bit)) { out[n++] = data[at++]; continue; }
      let len, disp;
      const b0 = data[at], b1 = data[at + 1];
      if (type === 0x10) len = (b0 >> 4) + 3, disp = ((b0 & 15) << 8 | b1) + 1, at += 2;
      else if (b0 >> 4 === 0) len = ((b0 & 15) << 4 | b1 >> 4) + 0x11, disp = ((b1 & 15) << 8 | data[at + 2]) + 1, at += 3;
      else if (b0 >> 4 === 1)
        len = ((b0 & 15) << 12 | b1 << 4 | data[at + 2] >> 4) + 0x111, disp = ((data[at + 2] & 15) << 8 | data[at + 3]) + 1, at += 4;
      else len = (b0 >> 4) + 1, disp = ((b0 & 15) << 8 | b1) + 1, at += 2;
      if (disp > n) throw new Error("Bad LZ data.");
      for (; len > 0 && n < size; len--, n++) out[n] = out[n - disp];
    }
  }
  return out;
}

// The title screen's logo (menu/title/bg_us: a 256x256 BG, its tiles numbered from 0x140, palettes 8-15) cut out
// without the copyright line below it, scaled to the banner's height by area and centred, as RGBA 0-255.
export function logoImage(rom) {
  const file = (name) => {
    const f = romFile(rom, "menu/title/" + name);
    if (!f) throw new Error("The ROM has no title logo.");
    return unpack(f);
  };
  const pal = file("bg_us.bpl"), screen = file("bg_us.bsc"), chars = file("bg_us.bch");
  const X = 35, Y = 10, W = 190, H = 156;  // the logo's box in the USA ROM's BG (the "(c) 2005 Nintendo" below it)
  const src = new Float32Array(W * H * 4);  // (each pixel opaque or empty)
  for (let y = 0; y < H; y++)
    for (let x = 0; x < W; x++) {
      const sx = X + x, sy = Y + y, e = screen[((sy >> 3) * 32 + (sx >> 3)) * 2] | (screen[((sy >> 3) * 32 + (sx >> 3)) * 2 + 1] << 8);
      const tile = (e & 0x3ff) - 0x140, px = e & 0x400 ? 7 - (sx & 7) : sx & 7, py = e & 0x800 ? 7 - (sy & 7) : sy & 7;
      if (tile < 0 || tile * 32 + 32 > chars.length) continue;
      const c = (chars[tile * 32 + py * 4 + (px >> 1)] >> ((px & 1) * 4)) & 15;
      if (!c) continue;
      const k = ((((e >> 12) - 8) & 7) * 16 + c) * 2, p = pal[k] | (pal[k + 1] << 8), o = (y * W + x) * 4;
      src.set([(p & 31) * 255 / 31, ((p >> 5) & 31) * 255 / 31, ((p >> 10) & 31) * 255 / 31, 255], o);
    }
  const outH = BANNER_H - 4, outW = Math.round(W * outH / H), s = H / outH;
  const left = (BANNER_W - outW) >> 1, top = 2;
  const img = new Uint8Array(BANNER_W * BANNER_H * 4);
  for (let y = 0; y < outH; y++)
    for (let x = 0; x < outW; x++) {
      const acc = [0, 0, 0, 0];
      let area = 0;
      for (let sy = Math.floor(y * s); sy < Math.min(H, Math.ceil((y + 1) * s)); sy++)
        for (let sx = Math.floor(x * s); sx < Math.min(W, Math.ceil((x + 1) * s)); sx++) {
          const w = (Math.min(sx + 1, (x + 1) * s) - Math.max(sx, x * s)) * (Math.min(sy + 1, (y + 1) * s) - Math.max(sy, y * s));
          for (let i = 0; i < 4; i++) acc[i] += src[(sy * W + sx) * 4 + i] * (i < 3 ? src[(sy * W + sx) * 4 + 3] / 255 : 1) * w;
          area += w;
        }
      const a = acc[3] / area, o = ((top + y) * BANNER_W + left + x) * 4;
      if (a > 0) img.set([acc[0] / acc[3] * 255, acc[1] / acc[3] * 255, acc[2] / acc[3] * 255, a].map(Math.round), o);
    }
  return img;
}

// An RGBA image as the banner's texture: RGBA4444, in 8x8 tiles whose pixels are in Z order (as bannertool's).
export function bannerTexture(img) {
  const out = new Uint8Array(BANNER_W * BANNER_H * 2), o = new DataView(out.buffer);
  for (let y = 0; y < BANNER_H; y++)
    for (let x = 0; x < BANNER_W; x++) {
      const i = (((y >> 3) * (BANNER_W >> 3) + (x >> 3)) << 6) |
        (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
      const [r, g, b, a] = [0, 1, 2, 3].map((c) => Math.round(img[(y * BANNER_W + x) * 4 + c] / 17));
      o.setUint16(i * 2, (r << 12) | (g << 8) | (b << 4) | a, true);
    }
  return out;
}

// bannertool's .bnr with its model stored, not packed (LZ11 with no references: every 8 bytes behind a flag byte 0),
// so that the texture is at fixed places and the browser can write the logo there without laying the .cia out again.
export function storedBanner(bnr) {
  const v = new DataView(bnr.buffer, bnr.byteOffset, bnr.byteLength);
  if (String.fromCharCode(...bnr.subarray(0, 4)) !== "CBMD" || v.getUint32(8, true) !== CBMD_HEADER) throw new Error("Not a bannertool .bnr.");
  const cwav = v.getUint32(0x84, true), cgfx = unpack(bnr.subarray(CBMD_HEADER, cwav));
  if (cgfx.length !== CGFX_SIZE) throw new Error("Not a bannertool .bnr.");
  const stream = new Uint8Array(4 + CGFX_SIZE / 8 * 9);
  stream.set([0x11, CGFX_SIZE & 255, (CGFX_SIZE >> 8) & 255, CGFX_SIZE >> 16]);
  for (let g = 0; g < CGFX_SIZE / 8; g++) stream.set(cgfx.subarray(g * 8, g * 8 + 8), 4 + g * 9 + 1);
  const newCwav = (CBMD_HEADER + stream.length + 15) & ~15;
  const out = new Uint8Array(newCwav + bnr.length - cwav);
  out.set(bnr.subarray(0, CBMD_HEADER));
  new DataView(out.buffer).setUint32(0x84, newCwav, true);
  out.set(stream, CBMD_HEADER);
  out.set(bnr.subarray(cwav), newCwav);
  return out;
}

// Writes a texture into a stored banner (the .cia's ExeFS file "banner", at `at`) in place; false if it isn't one.
export function writeBannerTexture(buf, at, size, texture) {
  const s = at + CBMD_HEADER, groups = CGFX_SIZE / 8;
  const stored = size >= CBMD_HEADER + 4 + groups * 9 && String.fromCharCode(...buf.subarray(at, at + 4)) === "CBMD" &&
    buf[s] === 0x11 && (buf[s + 1] | (buf[s + 2] << 8) | (buf[s + 3] << 16)) === CGFX_SIZE;
  if (!stored) return false;
  for (let g = 0; g < groups; g++) if (buf[s + 4 + g * 9]) return false;
  for (let g = CGFX_HEADER / 8; g < groups; g++)
    buf.set(texture.subarray(g * 8 - CGFX_HEADER, g * 8 - CGFX_HEADER + 8), s + 4 + g * 9 + 1);
  return true;
}
