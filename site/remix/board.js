// Cool Boarders 2 custom board ("Original board", memory card file BESCES-00992BOARD1) + raw 128 KB memory cards
(function (root) {
  // same board format in both versions, only the save file name differs (converting = writing it under the other name)
  const W = 128, H = 64, NAME = 'BESCES-00992BOARD1', NAMES = { eu: 'BESCES-00992BOARD1', us: 'BASCUS-94358BOARD1' }, SIZE = 0x4000;
  const STYLES = ['Free Style', 'All-Around', 'Alpine'];
  function checksum(b, a, n) { let t = 0x6b383658; for (let i = 0; i < n; i++) { const x = b[a + i]; t = (t ^ ((x << (i & 31)) | (x << ((32 - i) & 31)))) >>> 0; } return t >>> 0; }
  // ---- memory card (raw 128 KB: .srm / .mcd)
  function newCard() {
    const c = new Uint8Array(131072); c[0] = 0x4d; c[1] = 0x43; c[127] = 0x0e;
    for (let i = 1; i < 16; i++) { const o = i * 128; c[o] = 0xa0; c[o + 8] = 0xff; c[o + 9] = 0xff; fix(c, i); }
    for (let i = 16; i < 36; i++) { const o = i * 128; c[o] = 0xff; c[o + 1] = 0xff; c[o + 2] = 0xff; c[o + 3] = 0xff; c[o + 8] = 0xff; c[o + 9] = 0xff; fix(c, i); }
    c.set(c.subarray(0, 128), 63 * 128); return c;
  }
  function fix(c, i) { const o = i * 128; let x = 0; for (let k = 0; k < 127; k++) x ^= c[o + k]; c[o + 127] = x; }
  function cardOK(c) { return c.length === 131072 && c[0] === 0x4d && c[1] === 0x43; }
  // a memory card file of an emulator or a card reader -> raw 128 KB card, or null: raw (.mcd .mcr .srm .mc .mem .vm1
  // .ddf), DexDrive .gme (3904-byte header), PSP / Vita .vmp (0x80-byte header), or one save exported alone (.mcs .ps1
  // .psx: its 128-byte directory frame, then its blocks), written on a blank card
  function cardFrom(u8) {
    if (cardOK(u8)) return u8;
    for (const o of [3904, 0x80]) if (u8.length === 131072 + o && u8[o] === 0x4d && u8[o + 1] === 0x43) return u8.slice(o);
    if (u8.length >= 128 + 8192 && (u8.length - 128) % 8192 === 0 && u8.length - 128 <= 15 * 8192 && u8[0] === 0x51) {
      const name = ename(u8, 0); if (!name) return null;
      try { return writeFile(newCard(), name, u8.subarray(128)); } catch (e) { return null; }
    }
    return null;
  }
  const ename = (c, i) => { let s = ''; for (let k = 10; k < 30 && c[i * 128 + k]; k++) s += String.fromCharCode(c[i * 128 + k]); return s; };
  function findFile(c, name) { for (let i = 1; i < 16; i++) if ((c[i * 128] & 0xf0) === 0x50 && c[i * 128] === 0x51 && ename(c, i) === name) return i; return -1; }
  function chain(c, first) { const out = []; let i = first, k = 0; while (i > 0 && i < 16 && k++ < 16) { out.push(i); const nx = c[i * 128 + 8] | (c[i * 128 + 9] << 8); if (nx === 0xffff) break; i = nx + 1; } return out; }
  function readFile(c, name) { const f = findFile(c, name); if (f < 0) return null; const bl = chain(c, f); const out = new Uint8Array(bl.length * 8192); bl.forEach((b, k) => out.set(c.subarray(b * 8192, (b + 1) * 8192), k * 8192)); return out; }
  function writeFile(c, name, data) { // data: multiple of 8192
    c = c.slice(); const nb = data.length / 8192;
    const old = findFile(c, name);
    if (old > 0) for (const b of chain(c, old)) { const o = b * 128; c.fill(0, o, o + 128); c[o] = 0xa0; c[o + 8] = 0xff; c[o + 9] = 0xff; fix(c, b); }
    const free = []; for (let i = 1; i < 16 && free.length < nb; i++) if (c[i * 128] === 0xa0 || c[i * 128] === 0xa1 || c[i * 128] === 0xa2 || c[i * 128] === 0xa3) free.push(i);
    if (free.length < nb) throw new Error('pas assez de place sur la carte mémoire (' + nb + ' blocs nécessaires)');
    free.forEach((b, k) => {
      const o = b * 128; c.fill(0, o, o + 128);
      c[o] = k === 0 ? 0x51 : k === nb - 1 ? 0x53 : 0x52;
      if (k === 0) { c[o + 4] = data.length & 0xff; c[o + 5] = (data.length >> 8) & 0xff; c[o + 6] = data.length >> 16; for (let j = 0; j < name.length; j++) c[o + 10 + j] = name.charCodeAt(j); }
      const nx = k === nb - 1 ? 0xffff : free[k + 1] - 1; c[o + 8] = nx & 0xff; c[o + 9] = nx >> 8; fix(c, b);
      c.set(data.subarray(k * 8192, (k + 1) * 8192), b * 8192);
    });
    return c;
  }
  // ---- board data
  // file: 0x200 save header (from the game exe) + "ORGBOARD", style word, checksum, 256-colour CLUT, 128x64 8bpp image
  function decode(file) {
    const d = file.subarray(0x200);
    if (String.fromCharCode(...d.subarray(0, 8)) !== 'ORGBOARD') throw new Error('planche illisible');
    const kind = d[8] | (d[9] << 8); const pal = new Uint16Array(256); for (let i = 0; i < 256; i++) pal[i] = d[0x10 + 2 * i] | (d[0x11 + 2 * i] << 8);
    const pix = d.slice(0x210, 0x210 + W * H);
    const rgba = new Uint8ClampedArray(W * H * 4);
    for (let i = 0; i < W * H; i++) { const c = pal[pix[i]]; rgba[i * 4] = ((c & 31) << 3) | ((c & 31) >> 2); rgba[i * 4 + 1] = (((c >> 5) & 31) << 3) | (((c >> 5) & 31) >> 2); rgba[i * 4 + 2] = (((c >> 10) & 31) << 3) | (((c >> 10) & 31) >> 2); rgba[i * 4 + 3] = 255; }
    return { style: kind >> 2, type: kind & 3, rgba };
  }
  function encode(rgba, style, type, header) { // header: 0x200 bytes
    const px = []; for (let i = 0; i < W * H; i++) px.push([rgba[i * 4], rgba[i * 4 + 1], rgba[i * 4 + 2]]);
    // 32 colours max (in 15-bit colour): exact palette when the image already fits, median cut otherwise
    const k15 = (p) => ((p[0] >> 3) << 10) | ((p[1] >> 3) << 5) | (p[2] >> 3), uniq = new Map();
    for (const p of px) { if (!uniq.has(k15(p))) uniq.set(k15(p), p); if (uniq.size > 32) break; }
    const cols = uniq.size <= 32 ? [...uniq.values()] : quant(px, 32);
    const f = new Uint8Array(SIZE); f.set(header, 0); const d = f.subarray(0x200);
    'ORGBOARD'.split('').forEach((ch, k) => (d[k] = ch.charCodeAt(0)));
    d[8] = style * 4 + type;
    cols.forEach((c, k) => { const v = 0x8000 | (c[0] >> 3) | ((c[1] >> 3) << 5) | ((c[2] >> 3) << 10); d[0x10 + 2 * k] = v & 0xff; d[0x11 + 2 * k] = v >> 8; });
    for (let k = cols.length; k < 256; k++) { d[0x10 + 2 * k] = 0; d[0x11 + 2 * k] = 0x80; }
    for (let i = 0; i < W * H; i++) { let b = 0, bd = 1e9; const p = px[i]; cols.forEach((c, k) => { const e = (c[0] - p[0]) ** 2 * 3 + (c[1] - p[1]) ** 2 * 4 + (c[2] - p[2]) ** 2 * 2; if (e < bd) { bd = e; b = k; } }); d[0x210 + i] = b; }
    const ck = checksum(d, 0x10, 0x2200); d[12] = ck & 0xff; d[13] = (ck >> 8) & 0xff; d[14] = (ck >> 16) & 0xff; d[15] = ck >>> 24;
    return f;
  }
  function header(exe) { // 'SC', 1-frame icon, 2 blocks, title + icon palette + icon bitmap taken from the game exe
    const h = new Uint8Array(0x200); h[0] = 0x53; h[1] = 0x43; h[2] = 0x11; h[3] = 0x02;
    h.set(exe.subarray(0x1248, 0x1248 + 64), 4); h.set(exe.subarray(0x128c, 0x128c + 32), 0x60); h.set(exe.subarray(0x12ac, 0x12ac + 128), 0x80);
    if (h[4] !== 0x82) throw new Error("en-tête de sauvegarde introuvable dans l'exécutable");
    return h;
  }
  // without the player's disc: our own save header (no byte of the game): title "ＣＯＯＬ ＢＯＡＲＤＥＲＳ ２ ＢＯＡＲＤ"
  // in Shift-JIS full-width letters, and a 16x16 icon drawn here (a snowboard). Only the console's memory card manager
  // shows it: the game's load (SCES_009.92, 0x8001B2B8) seeks past the 0x200 header, reads the board and checks only
  // "ORGBOARD" and the checksum (0x8001B3A8).
  function ownHeader() {
    const h = new Uint8Array(0x200); h[0] = 0x53; h[1] = 0x43; h[2] = 0x11; h[3] = 0x02;
    let o = 4; for (const ch of 'COOL BOARDERS 2 BOARD') { const v = ch === ' ' ? 0x8140 : ch >= '0' && ch <= '9' ? 0x824f + ch.charCodeAt(0) - 48 : 0x8260 + ch.charCodeAt(0) - 65; h[o++] = v >> 8; h[o++] = v & 0xff; }
    const pal = [0, 0x7fff, 0x0d7f, 0x021f, 0x5000, 0x2108];   // transparent, white, orange, dark orange, blue, dark grey (15-bit BGR)
    pal.forEach((c, k) => { h[0x60 + 2 * k] = c & 0xff; h[0x61 + 2 * k] = c >> 8; });
    const px = (x, y, c) => { const i = 0x80 + y * 8 + (x >> 1); h[i] = x & 1 ? (h[i] & 0x0f) | (c << 4) : (h[i] & 0xf0) | c; };
    for (let y = 0; y < 16; y++) for (let x = 0; x < 16; x++) {   // a board on a diagonal, white edge, bindings
      const d = Math.abs(x + y - 15) / Math.SQRT2, a = Math.abs(x - y) / Math.SQRT2;
      if (d <= 2.6 && a <= 7.2) px(x, y, d > 1.8 || a > 6.4 ? 1 : (x === 5 && y === 10) || (x === 10 && y === 5) ? 5 : x + y === 15 ? 3 : 2);
    }
    return h;
  }
  function quant(px, n) { // median cut + k-means (shared with the skins)
    let boxes = [px];
    while (boxes.length < n) {
      let bi = -1, br = 0, bc = 0;
      boxes.forEach((b, i) => { if (b.length < 2) return; for (let c = 0; c < 3; c++) { let lo = 255, hi = 0; for (const p of b) { if (p[c] < lo) lo = p[c]; if (p[c] > hi) hi = p[c]; } const s = (hi - lo) * Math.sqrt(b.length); if (s > br) { br = s; bi = i; bc = c; } } });
      if (bi < 0 || br === 0) break;
      const b = boxes[bi].slice().sort((p, q) => p[bc] - q[bc]); const m = b.length >> 1; boxes.splice(bi, 1, b.slice(0, m), b.slice(m));
    }
    let cols = boxes.map((b) => [0, 1, 2].map((c) => Math.round(b.reduce((s, p) => s + p[c], 0) / b.length)));
    for (let it = 0; it < 4; it++) {
      const acc = cols.map(() => [0, 0, 0, 0]);
      for (const p of px) { let bk = 0, bd = 1e9; cols.forEach((c, k) => { const d = (c[0] - p[0]) ** 2 + (c[1] - p[1]) ** 2 + (c[2] - p[2]) ** 2; if (d < bd) { bd = d; bk = k; } }); const a = acc[bk]; a[0] += p[0]; a[1] += p[1]; a[2] += p[2]; a[3]++; }
      cols = cols.map((c, k) => (acc[k][3] ? acc[k].slice(0, 3).map((v) => Math.round(v / acc[k][3])) : c));
    }
    return cols;
  }
  // ---- the game's own designs, read from the player's disc (/DATA/CHR/BOARD.DAT, same file in both versions):
  // a pack of TIM images; the 21 at 8 bpp, 128x64 (top face = rows 0-31, bottom = rows 32-63, like the card's board) are
  // the designs: 6 per style (shared by TYPE-1/2/3, in style order Free Style, All-Around, Alpine), then the 3 SPECIAL
  // boards (one per style). Colour 0 is the transparent outside of the outline: shown in light grey.
  function originals(dat) {
    const dv = new DataView(dat.buffer, dat.byteOffset, dat.length), out = [];
    for (let o = 0; o + 20 < dat.length; o += 4) {
      if (dv.getUint32(o, true) !== 0x10 || dv.getUint32(o + 4, true) !== 9) continue;
      const cl = dv.getUint32(o + 8, true), p = o + 8 + cl, w = dv.getUint16(p + 8, true), h = dv.getUint16(p + 10, true);
      if (dv.getUint16(o + 16, true) !== 256 || w !== W / 2 || h !== H || p + 12 + W * H > dat.length) continue;
      const rgba = new Uint8ClampedArray(W * H * 4);
      for (let i = 0; i < W * H; i++) {
        const c = dv.getUint16(o + 20 + 2 * dat[p + 12 + i], true);
        if (!c) { rgba.set([235, 235, 235, 255], i * 4); continue; }
        const r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31; rgba.set([(r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 255], i * 4);
      }
      const k = out.length; out.push({ style: k < 18 ? (k / 6) | 0 : k - 18, special: k >= 18, n: k < 18 ? k % 6 : 0, rgba });
      o = p + 12 + W * H - 4;
    }
    return out.length === 21 ? out : [];
  }
  // ---- the base designs of the game's own board editor (/EDIT/DESIGN.FBD of the player's disc): 20-byte header
  // ('FB', CLUT x y w h, image x y w h in VRAM words), 32 CLUTs of 256 colours, a 512 x 512 8-bpp picture holding the 32
  // designs (4 across, 8 down, 128 x 64 each, design k with CLUT k). No outline: the whole rectangle is painted.
  function editorDesigns(fbd) {
    const dv = new DataView(fbd.buffer, fbd.byteOffset, fbd.length);
    if (fbd.length < 20 || fbd[0] !== 0x46 || fbd[1] !== 0x42) return [];
    const nc = dv.getUint16(10, true), iw = dv.getUint16(16, true) * 2, ih = dv.getUint16(18, true), p = 20 + dv.getUint16(8, true) * nc * 2;
    if (dv.getUint16(8, true) !== 256 || iw % W || ih % H || p + iw * ih > fbd.length) return [];
    const out = [], per = iw / W;
    for (let k = 0; k < Math.min(nc, per * (ih / H)); k++) {
      const X = (k % per) * W, Y = ((k / per) | 0) * H, rgba = new Uint8ClampedArray(W * H * 4);
      for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
        const c = dv.getUint16(20 + (k * 256 + fbd[p + (Y + y) * iw + X + x]) * 2, true), r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31;
        rgba.set([(r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 255], (y * W + x) * 4);
      }
      out.push({ n: k, rgba });
    }
    return out;
  }
  // ---- our boards in the game: a board laid on one of the 21 places of BOARD.DAT (slot 0-17: style * 6 + design,
  // 18-20: the SPECIAL of each style; the same order as originals()). The file keeps its size and layout: header (its
  // second word = offset of the first TIM in words), then 42 TIMs: 3 small ones, the 21 designs (8 bpp 128 x 64, CLUT
  // 256), then 9 pairs of 4-bpp faces (128 x 32, CLUT 16: top then bottom) that copy designs 1-3 of each style
  // (pair = style * 3 + design). The board's outline is the original's own: its colour-0 texels (transparent) stay
  // transparent, every other texel takes the new picture, in its exact colours when they fit (253, or 15 for a small
  // face), else the nearest of a median-cut + k-means palette. Colour 0x0000 being transparent, black is written 0x0400.
  // A design's 256-colour palette ends with the signature 'CUST' (colours 254-255: 0x5543, 0x5453, never used by a
  // texel; no original palette has it, colour 255 is 0x0421 in all of them): it goes with the palette into the menus'
  // video memory (placeMenu), where the BOARD screen (remix/boardlist.py, v110) reads it to stick its yellow CUSTOM
  // sticker on the places that hold one of our boards. The PC port (port/src/custom.c, repaint) writes it too.
  function tims(dat) {
    const dv = new DataView(dat.buffer, dat.byteOffset, dat.length), out = [];
    let o = dv.getUint32(4, true) * 4;
    while (o + 20 <= dat.length && dv.getUint32(o, true) === 0x10) {
      const fl = dv.getUint32(o + 4, true); let p = o + 8, clut = null;
      if (fl & 8) { const cl = dv.getUint32(p, true); clut = { at: p + 12, n: dv.getUint16(p + 8, true) * dv.getUint16(p + 10, true), x: dv.getUint16(p + 4, true), y: dv.getUint16(p + 6, true) }; p += cl; }
      const il = dv.getUint32(p, true); out.push({ bpp: fl & 7 ? 8 : 4, clut, at: p + 12, x: dv.getUint16(p + 4, true), y: dv.getUint16(p + 6, true), w: dv.getUint16(p + 8, true) * ((fl & 7) ? 2 : 4), h: dv.getUint16(p + 10, true) });
      o = p + il;
    }
    return out;
  }
  const SIG = 0x54535543;   // 'CUST' (little-endian), colours 254-255 of a laid design's palette (remix/boardlist.py SIG)
  const c15 = (r, g, b) => (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10) || 0x0400;
  // a palette of at most n colours for these pixels ([r, g, b]), then the index of each
  function indexed(px, n) {
    const uniq = new Map(); for (const p of px) { const k = c15(...p); if (!uniq.has(k)) uniq.set(k, p); if (uniq.size > n) break; }
    const cols = (uniq.size <= n ? [...uniq.values()] : quant(px, n)).map((c) => c.map((v) => Math.max(0, Math.min(255, v))));
    const pal = cols.map((c) => c15(...c)), memo = new Map();
    const idx = px.map((p) => { const k = (p[0] << 16) | (p[1] << 8) | p[2]; if (memo.has(k)) return memo.get(k);
      let b = 0, bd = 1e9; cols.forEach((c, j) => { const e = (c[0] - p[0]) ** 2 * 3 + (c[1] - p[1]) ** 2 * 4 + (c[2] - p[2]) ** 2 * 2; if (e < bd) { bd = e; b = j; } }); memo.set(k, b); return b; });
    return { pal, idx };
  }
  // one image of BOARD.DAT (t: from tims) repainted with rows y0.. of rgba, keeping its transparent texels
  function repaint(dat, t, rgba, y0) {
    const dv = new DataView(dat.buffer, dat.byteOffset, dat.length), at = (x, y) => t.bpp === 8 ? dat[t.at + y * t.w + x] : (dat[t.at + ((y * t.w + x) >> 1)] >> ((x & 1) * 4)) & 15;
    const sig = t.clut.n === 256, n = t.clut.n - (sig ? 3 : 1), hole = (x, y) => dv.getUint16(t.clut.at + at(x, y) * 2, true) === 0;
    const where = [], px = [];
    for (let y = 0; y < t.h; y++) for (let x = 0; x < t.w; x++) if (!hole(x, y)) { const i = ((y0 + y) * W + x) * 4; where.push([x, y]); px.push([rgba[i], rgba[i + 1], rgba[i + 2]]); }
    const { pal, idx } = indexed(px, n);   // index 0 = transparent, the colours from 1
    for (let k = 0; k <= n; k++) dv.setUint16(t.clut.at + k * 2, k === 0 ? 0 : pal[k - 1] || 0x0400, true);
    if (sig) { dv.setUint16(t.clut.at + 254 * 2, SIG & 0xffff, true); dv.setUint16(t.clut.at + 255 * 2, SIG >>> 16, true); }   // 'CUST'
    if (t.bpp === 8) { for (let i = 0; i < t.w * t.h; i++) dat[t.at + i] = 0; where.forEach(([x, y], j) => (dat[t.at + y * t.w + x] = idx[j] + 1)); }
    else { for (let i = 0; i < t.w * t.h / 2; i++) dat[t.at + i] = 0; where.forEach(([x, y], j) => (dat[t.at + ((y * t.w + x) >> 1)] |= (idx[j] + 1) << ((x & 1) * 4))); }
  }
  // BOARD.DAT with these boards laid ({ slot, rgba 128 x 64 }): a new array, the same size
  function placeBoards(dat, list) {
    const out = dat.slice(), T = tims(out), D = T.filter((t) => t.bpp === 8 && t.w === W && t.h === H && t.clut && t.clut.n === 256), L = T.filter((t) => t.bpp === 4 && t.w === W && t.h === H / 2 && t.clut && t.clut.n === 16).slice(-18);   // the 3 small ones first: same size, not boards
    if (D.length !== 21 || L.length !== 18) throw new Error('BOARD.DAT inattendu');
    for (const { slot, rgba } of list) {
      if (!(slot >= 0 && slot < 21)) continue;
      repaint(out, D[slot], rgba, 0);
      if (slot < 18 && slot % 6 < 3) { const p = ((slot / 6) | 0) * 3 + (slot % 6); repaint(out, L[2 * p], rgba, 0); repaint(out, L[2 * p + 1], rgba, H / 2); }
    }
    return out;
  }
  // the menus do not read BOARD.DAT: /TITLE/MAIN_SEL.FBD is the whole picture of their video memory (header: 'FB', CLUT
  // rectangle, image rectangle x y w h in 16-bit words, then the words), the 21 designs and their CLUTs included at the
  // places of BOARD.DAT's TIMs. The slots laid are copied there from the new BOARD.DAT (dat: placeBoards' result).
  function placeMenu(fbd, dat, slots) {
    const out = fbd.slice(), dv = new DataView(out.buffer), sv = new DataView(dat.buffer, dat.byteOffset, dat.length);
    if (out[0] !== 0x46 || out[1] !== 0x42) return out;
    const ix = dv.getUint16(12, true), iy = dv.getUint16(14, true), iw = dv.getUint16(16, true), ih = dv.getUint16(18, true), img0 = 20 + dv.getUint16(8, true) * dv.getUint16(10, true) * 2;
    const put = (x, y, w, h, src) => { if (x < ix || y < iy || x + w > ix + iw || y + h > iy + ih) return false;   // w in words
      for (let r = 0; r < h; r++) out.set(dat.subarray(src + r * w * 2, src + (r + 1) * w * 2), img0 + ((y - iy + r) * iw + x - ix) * 2); return true; };
    const D = tims(dat).filter((t) => t.bpp === 8 && t.w === W && t.h === H && t.clut && t.clut.n === 256);
    for (const s of slots) { const t = D[s]; if (!t) continue; put(t.x, t.y, W / 2, H, t.at); put(t.clut.x, t.clut.y, 256, 1, t.clut.at); }
    return out;
  }
  const SLOTS = 21;
  const slotName = (s) => (s < 18 ? STYLES[(s / 6) | 0] + ' ' + ((s % 6) + 1) : 'SPECIAL ' + STYLES[s - 18]);
  const api = { originals, editorDesigns, placeBoards, placeMenu, SIG, SLOTS, slotName, W, H, NAME, NAMES, STYLES, newCard, cardOK, cardFrom, readFile, writeFile, decode, encode, header, ownHeader, checksum, quant };
  if (typeof module !== 'undefined') module.exports = api; else root.Board = api;
})(this);
