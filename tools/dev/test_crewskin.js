// Outfits of Jicchi / Nick / Kelly (mod crew) in the Costume Editor, checked under Node with the site's code:
//   1. the model and the 2 textures the editor computes from the original disc (CB2.crewModel, disc.js crewTex) are
//      those the Remix writes (package built by Python: crew's 'sec' and 'crewtex' ops), found with CB2Id.crewLoc;
//   2. an outfit painted for each of them goes into those files (same steps as app.js configuredSectors).
// node tools/dev/test_crewskin.js [--disc out.bin] [--base remix.bin] [--skins dir] [--dump file]   (env CB2_CHD)
//   --disc: the Remix with the 3 outfits (from CB2_WORK/pal_t1.bin, for lr.py); --base: the same Remix without them;
//   --skins: the 3 outfits as .cb2skin.json files (customcostumes/ of the PC port); --dump: their sectors in the format
//   of the port's --perso-dump (4-byte LBA + 2048 bytes, sorted): cb2native --perso dir --perso-dump must give the same
const SITE = process.env.CB2_SITE || __dirname + '/../../site/remix', CHD = process.env.CB2_CHD || '/home/user/work/cb2/pal.chd';
const fs = require('fs'), zlib = require('zlib'), crypto = require('crypto'), Disc = require(SITE + '/disc.js');
global.window = {}; require(SITE + '/patches.js');
const CB2 = require(SITE + '/cb2.js'), { crewLoc } = require(SITE + '/ident.js'), { TW, TH } = CB2;
const open = async (p) => { const fd = fs.openSync(p, 'r'), size = fs.fstatSync(fd).size;
  return Disc.open(async (a, b) => { const buf = Buffer.alloc(b - a); fs.readSync(fd, buf, 0, b - a, a); return new Uint8Array(buf); }, size, p); };
const arg = (k) => { const i = process.argv.indexOf(k); return i > 0 ? process.argv[i + 1] : null; };
function png(rgba, w, h) {   // RGBA, no filter
  const crc = (b) => { let c = ~0; for (const x of b) { c ^= x; for (let k = 0; k < 8; k++) c = c & 1 ? (c >>> 1) ^ 0xedb88320 : c >>> 1; } return ~c >>> 0; };
  const chunk = (t, d) => { const b = Buffer.alloc(12 + d.length); b.writeUInt32BE(d.length, 0); b.write(t, 4, 'latin1'); d.copy(b, 8); b.writeUInt32BE(crc(b.subarray(4, 8 + d.length)), 8 + d.length); return b; };
  const raw = Buffer.alloc(h * (1 + w * 4)); for (let y = 0; y < h; y++) Buffer.from(rgba.buffer, rgba.byteOffset + y * w * 4, w * 4).copy(raw, y * (1 + w * 4) + 1);
  const hd = Buffer.alloc(13); hd.writeUInt32BE(w, 0); hd.writeUInt32BE(h, 4); hd[8] = 8; hd[9] = 6;
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', hd), chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]);
}
const md5 = (u) => crypto.createHash('md5').update(Buffer.from(u)).digest('hex').slice(0, 12);
let bad = 0; const ok = (c, m) => { console.log((c ? 'ok   ' : 'FAUX ') + m); if (!c) bad++; };
(async () => {
  const d = await open(CHD), pkg = JSON.parse(zlib.gunzipSync(Buffer.from(window.REMIX_MODS.pkg, 'base64')).toString());
  const feats = ['unlock', 'crew', 'outfits', 'options', 'ridersel', 'boardlist', 'sign'];
  let sec = await d.applyMods(pkg, feats);
  const user = async (l) => (sec[l] ? (sec[l] instanceof Uint8Array ? sec[l] : sec[l].data) : d.user(l));
  const readAt = async (lba, size) => { const out = new Uint8Array(Math.ceil(size / 2048) * 2048); for (let k = 0; k < out.length / 2048; k++) out.set(await user(lba + k), k * 2048); return out.subarray(0, size); };
  const putFile = async (lba, bytes) => { for (let k = 0; k < Math.ceil(bytes.length / 2048); k++) { const u = (await user(lba + k)).slice(); u.set(bytes.subarray(k * 2048, Math.min(bytes.length, (k + 1) * 2048)));
    sec[lba + k] = sec[lba + k] && !(sec[lba + k] instanceof Uint8Array) ? { sub: sec[lba + k].sub, data: u } : u; } };
  ok(crewLoc(await d.readFile('/SCES_009.92')) === null, 'disque d’origine : pas de fichiers crew');
  const e = d.files['/SCES_009.92'], loc = crewLoc(await readAt(e.lba, e.size));
  ok(!!loc, 'Remix avec crew : fichiers de Jicchi / Nick / Kelly trouvés dans l’exe');
  const noCrew = await d.applyMods(pkg, feats.filter((f) => f !== 'crew')), s0 = sec; sec = noCrew;
  ok(crewLoc(await readAt(e.lba, e.size)) === null, 'Remix sans crew : rien'); sec = s0;
  const p0 = await d.readFile('/DATA/CHR/PLAYER0.DAT'), ops = pkg.ops.crew.filter((x) => x[0] === 'crewtex');
  const strip = (P) => JSON.stringify(P.map((p) => [p.nv, p.v, p.uv, p.clut, p.tp, p.tex, p.obj]));
  const slots = [];
  for (let k = 0; k < 3; k++) {
    const r = CB2.RIDERS.find((x) => x.crew === k), mine = CB2.crewModel(p0, k), theirs = CB2.readPMD(await readAt(loc[k].model.lba, loc[k].model.size));
    ok(strip(mine) === strip(theirs), r.name + ' : modèle calculé = modèle du Remix (' + mine.length + ' primitives)');
    const pm = CB2.palMap(mine), n = pm.reduce((s, v) => s + (v >= 0), 0);
    for (const s of r.slots) {
      const o = s.crew[1], op = ops[k], p = o ? op[5] : { ...op[5], skip: [...Array(32).keys()] };
      const tex = d.crewTex(await d.readFile(op[2]), await d.readFile(op[3]), await d.readFile(op[4]), p), on = await readAt(loc[k].tex[o].lba, loc[k].tex[o].size);
      ok(md5(tex) === md5(on), r.name + ' tenue ' + (o + 1) + ' : texture calculée = celle du Remix (' + md5(tex) + ', ' + n + ' texels peignables)');
      slots.push({ r, s, pm, f: CB2.readFBD(tex) });
    }
  }
  const base = { ...sec }, written = new Set(), WORK = process.env.CB2_WORK;
  const writeBin = async (out, sm) => {
    const t1 = await open(WORK + '/pal_t1.bin'), r = await t1.build(sm), fd = fs.openSync(out, 'w'), src = fs.openSync(WORK + '/pal_t1.bin', 'r');
    for (const p of r.parts) { if (p instanceof Uint8Array) { fs.writeSync(fd, p); continue; } const b = Buffer.alloc(1 << 20); for (let a = p.a; a < p.b; a += b.length) { const n = fs.readSync(src, b, 0, Math.min(b.length, p.b - a), a); fs.writeSync(fd, b, 0, n); } }
    fs.closeSync(fd); fs.closeSync(src); console.log('disque de test :', out);
  };
  // paint: a band of colour across the jacket (rows 40..110) of 3 of the 6 outfits, as the brush would
  const paint = { JICCHI0: [255, 0, 0], NICK1: [0, 220, 0], KELLY0: [255, 0, 255] };
  for (const x of slots) {
    const c = paint[x.s.id]; if (!c) continue;
    const orig = CB2.toRGBA(x.f, x.pm), over = new Uint8ClampedArray(TW * TH * 4), ch = new Uint8Array(TW * TH);
    for (let y = 40; y < 110; y++) for (let i = y * TW; i < (y + 1) * TW; i++) if (x.pm[i] >= 0 && orig[i * 4 + 3]) { over.set([...c, 255], i * 4); ch[i] = 1; }
    const comp = new Uint8ClampedArray(orig); for (let i = 0; i < TW * TH; i++) if (over[i * 4 + 3] && x.pm[i] >= 0) { comp.set(over.subarray(i * 4, i * 4 + 3), i * 4); comp[i * 4 + 3] = 255; }
    const bytes = CB2.writeFBD(CB2.fromRGBA(x.f, x.pm, comp, ch)), at = loc[x.r.crew].tex[x.s.crew[1]];
    await putFile(at.lba, bytes); for (let q = 0; q < Math.ceil(bytes.length / 2048); q++) written.add(at.lba + q);
    if (arg('--skins')) { fs.mkdirSync(arg('--skins'), { recursive: true }); const j = { format: 'cb2skin', version: 1, name: 'test ' + x.s.id, author: 'test', rider: x.r.id, slot: x.s.id, replaces: x.r.name, png: 'data:image/png;base64,' + png(over, TW, TH).toString('base64') };
      fs.writeFileSync(arg('--skins') + '/' + x.s.id + '.cb2skin.json', JSON.stringify(j, null, 2) + '\n'); }
    ok(md5(await readAt(at.lba, at.size)) === md5(bytes), x.r.name + ' — ' + x.s.id + ' peinte : ' + md5(bytes) + ' au secteur ' + at.lba);
  }
  if (arg('--dump')) { const L = [...written].sort((a, b) => a - b), out = [];
    for (const l of L) { const h = Buffer.alloc(4); h.writeUInt32LE(l); out.push(h, Buffer.from(await user(l))); }
    fs.writeFileSync(arg('--dump'), Buffer.concat(out)); console.log('secteurs des tenues :', L.length, '->', arg('--dump')); }
  if (arg('--disc')) await writeBin(arg('--disc'), sec);
  if (arg('--base')) await writeBin(arg('--base'), base);
  if (bad) { console.log(bad + ' échec(s)'); process.exit(1); }
})().catch((e) => { console.error(e); process.exit(1); });
