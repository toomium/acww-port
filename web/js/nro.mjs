// The game's own icon in the Switch's Homebrew Menu: the .nro's icon (libnx's default) replaced by the one in the
// visitor's ROM. The release's .nro has no game content; the icon gets in here, in the browser.
import { romIcon } from "./cia.mjs";

// The ROM's 32x32 icon at 8 times its size, as the 256x256 JPEG the Homebrew Menu shows. At that scale each of the
// JPEG's 8x8 blocks is one pixel of the icon, a single colour, so a block is its DC value alone: no DCT, no AC
// table but the end of the block, nothing lost but the rounding (quantised by 1).
export function iconJpeg(rom) {
  const rgb = romIcon(rom);
  const out = [];
  const seg = (marker, body) => out.push(0xff, marker, (body.length + 2) >> 8, (body.length + 2) & 255, ...body);
  out.push(0xff, 0xd8);
  seg(0xe0, [0x4a, 0x46, 0x49, 0x46, 0, 1, 1, 0, 0, 1, 0, 1, 0, 0]);  // JFIF 1.1: Y'CbCr, as decoders expect
  seg(0xdb, [0, ...new Array(64).fill(1)]);
  seg(0xc0, [8, 1, 0, 1, 0, 3, 1, 0x11, 0, 2, 0x11, 0, 3, 0x11, 0]);  // 256x256, three components, no subsampling
  // the DC table: the standard luminance one (categories 0-11); the AC table: one code, "0", for the end of block
  const dcBits = [0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0];
  seg(0xc4, [0x00, ...dcBits, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0x10, 1, ...new Array(15).fill(0), 0x00]);
  seg(0xda, [3, 1, 0x00, 2, 0x00, 3, 0x00, 0, 63, 0]);
  const dcCode = [];  // [code, length] by category, from the table's bit counts
  for (let len = 1, code = 0; len <= 16; len++, code <<= 1)
    for (let i = 0; i < dcBits[len - 1]; i++) dcCode.push([code++, len]);
  let acc = 0, n = 0;
  const put = (code, len) => {
    for (let i = len - 1; i >= 0; i--) {
      acc = (acc << 1) | ((code >> i) & 1);
      if (++n === 8) {
        out.push(acc);
        if (acc === 0xff) out.push(0);
        acc = n = 0;
      }
    }
  };
  const pred = [0, 0, 0];
  for (let y = 0; y < 32; y++)
    for (let x = 0; x < 32; x++) {
      const [r, g, b] = rgb(x, y);
      const ycc = [0.299 * r + 0.587 * g + 0.114 * b, 128 - 0.168736 * r - 0.331264 * g + 0.5 * b,
                   128 + 0.5 * r - 0.418688 * g - 0.081312 * b];
      for (let c = 0; c < 3; c++) {
        const dc = Math.round(8 * (ycc[c] - 128)), diff = dc - pred[c];  // a flat block's DC: 8 times its offset
        pred[c] = dc;
        const cat = diff ? 32 - Math.clz32(Math.abs(diff)) : 0;
        put(...dcCode[cat]);
        if (cat) put(diff > 0 ? diff : diff + (1 << cat) - 1, cat);
        put(0, 1);  // end of block
      }
    }
  if (n) put(0x7f, 8 - n);  // padded with ones
  out.push(0xff, 0xd9);
  return Uint8Array.from(out);
}

// A copy of this .nro with the ROM's icon. After the program (its size at 0x18) come the assets: "ASET", then the
// icon, the NACP and the RomFS as offset and size from the assets' start. They are laid out again, the icon first.
export function nroWithIcon(nro, rom) {
  const v = new DataView(nro.buffer, nro.byteOffset, nro.byteLength);
  const text = (at) => String.fromCharCode(...nro.subarray(at, at + 4));
  const bad = () => new Error("This .nro is not laid out as expected.");
  if (nro.length < 0x80 || text(0x10) !== "NRO0") throw bad();
  const aset = v.getUint32(0x18, true);
  if (aset + 0x38 > nro.length || text(aset) !== "ASET") throw bad();
  const part = (i) => {
    const at = aset + Number(v.getBigUint64(aset + 8 + i * 16, true)), size = Number(v.getBigUint64(aset + 16 + i * 16, true));
    if (at + size > nro.length) throw bad();
    return nro.subarray(at, at + size);
  };
  const parts = [iconJpeg(rom), part(1), part(2)];  // the icon, the NACP, the RomFS (empty when there is none)
  const out = new Uint8Array(aset + 0x38 + parts.reduce((n, p) => n + p.length, 0)), o = new DataView(out.buffer);
  out.set(nro.subarray(0, aset + 8));  // the program and the assets' magic and version
  let at = 0x38;
  parts.forEach((p, i) => {
    o.setBigUint64(aset + 8 + i * 16, BigInt(p.length && at), true);
    o.setBigUint64(aset + 16 + i * 16, BigInt(p.length), true);
    out.set(p, aset + at);
    at += p.length;
  });
  return out;
}
