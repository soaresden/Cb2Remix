// CB2 Remix – Atelier : UI
(() => {
  const $ = (s) => document.querySelector(s);
  const { RIDERS, TW, TH } = CB2;
  const t = I18N.t;
  const slotLabel = (s) => t(...s.lab);
  const S = { disc: null, file: null, models: {}, slots: {}, cur: null, tool: 'brush', hist: [] };
  const log = (t) => { $('#log').textContent += t + '\n'; $('#log').scrollTop = 1e9; };

  // ---------- the disc (chosen by the assistant, wizard.js): identified by ident.js, then used by every tool
  const { remixPatch, remixLoc, crewLoc } = CB2Id, _P = {};
  async function useDisc(info) { // info: CB2Id.identify(...) of a Cool Boarders 2 disc
    $('#log').textContent = '';
    try {
      const d = info.disc, f = info.file;
      // what was painted before (on the mannequin, or on another disc) goes onto this disc's own outfits
      const keep = Object.values(S.slots).filter((x) => x.dirty).map((x) => [x.r, x.s, x.over, x.meta]), was = S.cur ? [S.cur.r, S.cur.s] : [RIDERS[0], RIDERS[0].slots[0]];
      S.disc = d; S.file = f; S.info = info; S.discGen = (S.discGen || 0) + 1; if (window.CB2Music) CB2Music.setDisc(d, f.name); S.slots = {}; S.models = {}; S.cur = null; S.hist = []; S.patchedName = null;
      S.state = info.state || 'other'; S.cfgOnDisc = info.cfg || null; S.loc = info.loc || null;
      try { S.chr = await d.readFile('/TITLE/CHR.DAT'); S.menu = MenuSkin.scan(S.chr); } catch (e) { S.chr = null; }
      S.menuMaps = {};
      try { S.crewLoc = crewLoc(await d.readFile('/SCES_009.92')); } catch (e) { S.crewLoc = null; }   // a Remix with Jicchi, Nick, Kelly
      $('#discname').textContent = f.name; discState();
      $('#discline').style.display = 'flex';
      BD.init(); patchState();
      initGL();
      for (const [r, s, over, meta] of keep) { const sl = await getSlot(r, s); sl.over.set(over); sl.meta = meta; sl.dirty = true; }
      await selectSlot(...was);
    } catch (e) { log(t('error', e.message)); console.error(e); }
  }
  // no disc: the Costume Editor paints on our mannequin (blank texture of the outfit format) for the rider picked in the list
  async function noDisc() {
    if (S.disc || S.cur) return;
    initGL(); await selectSlot(RIDERS[0], RIDERS[0].slots[0]);
  }
  // the USA disc whose music goes on the European one (a .chd with its CD audio, base disc in .chd too), or null
  function setUS(info) { S.us = info ? info.disc : null; S.usFile = info ? info.file : null; patchState(); }

  // ---------- in-page dialogs
  function dialog(title, body, buttons) { // buttons: [[label, value, primary?]] -> Promise(value | null)
    return new Promise((done) => {
      const m = $('#dlg'); $('#dlgTitle').textContent = title; const b = $('#dlgBody'); b.innerHTML = '';
      if (typeof body === 'string') { const p = document.createElement('p'); p.className = 'mut'; p.textContent = body; b.appendChild(p); } else if (body) b.appendChild(body);
      const acts = $('#dlgActs'); acts.innerHTML = '';
      const close = (v) => { m.style.display = 'none'; document.removeEventListener('keydown', key); done(v); };
      const key = (e) => { if (e.key === 'Escape') close(null); };
      for (const [lab, v, pri] of buttons) { const x = document.createElement('button'); x.textContent = lab; if (pri) x.className = 'pri'; x.onclick = () => close(typeof v === 'function' ? v() : v); acts.appendChild(x); }
      m.onclick = (e) => { if (e.target === m) close(null); };
      document.addEventListener('keydown', key); m.style.display = 'flex';
      const first = b.querySelector('input') || acts.lastChild; if (first) first.focus();
    });
  }
  const say = (msg) => dialog('Cool Boarders 2 Remix', msg, [[t('ok'), true, true]]);
  S.dialog = dialog;

  // ---------- the outfit being edited (editors.js asks which one: rider, top, bottom)
  function markList() { $('#btnBuild').disabled = !S.disc || !(Object.values(S.slots).some((x) => x.dirty) || (BD && BD.placedList().length)); }
  // ---------- the mannequin (no disc): our own figure (no game data), its UVs laid out in named areas of the 128 x 256
  // outfit texture. The .cb2skin.json keeps the painted texels as they are: on the game's model they land where the
  // game's own texture puts them (the 3D view shows it as soon as a disc is there).
  const MAN_AREAS = [['head', 0, 0, 64, 40], ['hands', 64, 0, 32, 40], ['feet', 96, 0, 32, 40], ['torso', 0, 40, 128, 72], ['armL', 0, 112, 64, 36],
    ['armR', 64, 112, 64, 36], ['hips', 0, 148, 128, 28], ['legL', 0, 176, 64, 80], ['legR', 64, 176, 64, 80]];
  const MANNEQUIN = { mannequin: true, prims: [], pm: new Int8Array(TW * TH) };   // every texel paintable
  const BLANK = new Uint8ClampedArray(TW * TH * 4).map((_, i) => ((i & 3) === 3 ? 255 : (i & 3) === 2 ? 232 : 226));
  let manGeo = null;
  function mannequinGeo() {
    if (manGeo) return manGeo;
    const pos = [], uv = [], col = [], V = (x, y, z) => new THREE.Vector3(x, y, z), L = V(-0.6, 0.75, 0.45).normalize();   // col: a light from the front, above
    const add = (g, area, at, rz = 0, sc = V(1, 1, 1)) => {
      g = g.toNonIndexed(); g.applyMatrix4(new THREE.Matrix4().compose(at, new THREE.Quaternion().setFromEuler(new THREE.Euler(0, 0, rz)), sc));
      g.applyMatrix4(new THREE.Matrix4().makeRotationY(-Math.PI / 2));   // front towards -x, like the game's models (« Face »)
      const [, x, y, w, h] = MAN_AREAS.find((a) => a[0] === area), p = g.attributes.position.array, u = g.attributes.uv.array, cl = (v) => Math.min(1, Math.max(0, v));
      for (let i = 0; i < p.length; i++) pos.push(p[i]);
      const nr = g.attributes.normal.array; for (let i = 0; i < nr.length; i += 3) { const c = 0.58 + 0.42 * Math.max(0, nr[i] * L.x + nr[i + 1] * L.y + nr[i + 2] * L.z); col.push(c, c, c); }
      for (let i = 0; i < u.length; i += 2) uv.push((x + 0.5 + cl(u[i]) * (w - 1)) / TW, (y + 0.5 + (1 - cl(u[i + 1])) * (h - 1)) / TH);
    };
    const cyl = (rt, rb, h, n = 18) => new THREE.CylinderGeometry(rt, rb, h, n, 4, false, Math.PI);   // seam at the back
    const ball = (r) => new THREE.SphereGeometry(r, 18, 12, -Math.PI / 2);
    add(ball(112), 'head', V(0, 1655, 0), 0, V(1, 1.08, 1));
    add(cyl(185, 158, 540), 'torso', V(0, 1270, 0), 0, V(1, 1, 0.62));
    add(cyl(160, 172, 200), 'hips', V(0, 905, 0), 0, V(1, 1, 0.66));
    for (const s of [-1, 1]) {
      add(cyl(78, 58, 800, 14), s < 0 ? 'legL' : 'legR', V(s * 92, 420, 0), s * 0.05);
      add(new THREE.BoxGeometry(120, 90, 250), 'feet', V(s * 112, 45, 35));
      add(cyl(62, 46, 620, 14), s < 0 ? 'armL' : 'armR', V(s * 262, 1215, 0), s * 0.16);
      add(ball(56), 'hands', V(s * 312, 860, 0));
    }
    return (manGeo = { pos, uv, col });
  }
  async function getModel(path) {
    if (!S.models[path]) { const crew = /^crew:/.test(path), prims = crew ? await crewModel(+path.slice(5)) : CB2.readPMD(await S.disc.readFile(path));
      // Jicchi, Nick, Kelly: their own board is in their texture (its last 64 rows): left alone, the brush goes through it
      S.models[path] = { prims, pm: CB2.palMap(prims), head: CB2.headMap(prims), lock: crew ? new Uint8Array(TW * TH).fill(1, 192 * TW) : null }; }
    return S.models[path];
  }
  const free = (m, i) => m.pm[i] >= 0 && !(m.lock && m.lock[i]);   // a texel that the brush may change
  // Jicchi, Nick, Kelly (cb2.js: CREW): their files as the Remix's mod crew makes them, read where it put them on a Remix
  // disc with crew (S.crewLoc), computed from the CPU riders' files on the game's own disc
  const readLba = async (d, e) => { const out = new Uint8Array(Math.ceil(e.size / 2048) * 2048); for (let k = 0; k < out.length / 2048; k++) out.set(await d.user(e.lba + k), k * 2048); return out.subarray(0, e.size); };
  async function crewModel(k) {
    if (S.crewLoc) return CB2.readPMD(await readLba(S.disc, S.crewLoc[k].model));
    return CB2.crewModel(await S.disc.readFile('/DATA/CHR/PLAYER0.DAT'), k);
  }
  async function crewTexture(s) {   // outfit 1: the CPU rider's texture; outfit 2: the same recoloured (crew's 'crewtex' op)
    const [k, o] = s.crew; if (S.crewLoc) return readLba(S.disc, S.crewLoc[k].tex[o]);
    const op = (await modsPkg()).ops.crew.filter((x) => x[0] === 'crewtex')[k], p = o ? op[5] : { ...op[5], skip: [...Array(32).keys()] };
    return S.disc.crewTex(await S.disc.readFile(op[2]), await S.disc.readFile(op[3]), await S.disc.readFile(op[4]), p);
  }
  async function getSlot(r, s) {
    if (!S.slots[s.id] && !S.disc) S.slots[s.id] = { r, s, m: MANNEQUIN, f: null, orig: BLANK, over: new Uint8ClampedArray(TW * TH * 4), dirty: false, blank: true };
    if (!S.slots[s.id]) {
      const m = await getModel(r.model); const f = CB2.readFBD(s.crew ? await crewTexture(s) : await S.disc.readFile(s.file));
      S.slots[s.id] = { r, s, m, f, orig: CB2.toRGBA(f, m.pm), over: new Uint8ClampedArray(TW * TH * 4), dirty: false };
    }
    return S.slots[s.id];
  }
  async function selectSlot(r, s) {
    S.cur = await getSlot(r, s); S.hist = [];
    $('#title').textContent = slotTitle();
    setModel(S.cur.m); redraw(); markList();
    document.dispatchEvent(new CustomEvent('cb2:slot'));
  }
  const slotTitle = (sl = S.cur) => sl.r.name + ' — ' + slotLabel(sl.s) + (sl.blank ? ' · ' + t('manTitle') : '');

  // ---------- texture composite & 2D editor
  const ZOOM = 3, tex = $('#tex'); tex.width = TW * ZOOM; tex.height = TH * ZOOM;
  const tctx = tex.getContext('2d');
  const small = document.createElement('canvas'); small.width = TW; small.height = TH; const sctx = small.getContext('2d'); S.texCanvas = small;   // also the ride's (ride.js)
  function composite(sl = S.cur, over = sl.over) {
    const out = new Uint8ClampedArray(sl.orig);
    for (let i = 0; i < TW * TH; i++) if (over[i * 4 + 3] && sl.m.pm[i] >= 0) { out[i * 4] = over[i * 4]; out[i * 4 + 1] = over[i * 4 + 1]; out[i * 4 + 2] = over[i * 4 + 2]; out[i * 4 + 3] = 255; }
    return out;
  }
  const RIDX = (r) => RIDERS.indexOf(r);
  const menuSlot = (sl) => S.chr && RIDX(sl.r) < 4 && sl.s.lab[0] === 'combo' ? { r: RIDX(sl.r), j: sl.s.lab[1] - 1, p: sl.s.lab[2] - 1 } : null;
  function menuMap(r) { if (!S.menuMaps[r]) S.menuMaps[r] = MenuSkin.buildMap(S.chr, r, S.cur.m.prims); return S.menuMaps[r]; }
  // menu textures (upper TIM j over rows 0-143, lower TIM p over rows 144-255) with the given skins applied
  function menuTextures(r, j, p, slots) {
    const R = S.menu[r]; let up = MenuSkin.timRGBA(S.chr, R.up[j]), lo = MenuSkin.timRGBA(S.chr, R.lo[p]);
    for (const sl of slots) { const ms = menuSlot(sl); if (!ms || ms.r !== r) continue;
      const map = S.menuMaps[r] || (S.menuMaps[r] = MenuSkin.buildMap(S.chr, r, sl.m.prims));
      const res = MenuSkin.apply(map.map, up, lo, sl.over, sl.orig);
      if (ms.j === j) up = res.up; if (ms.p === p) lo = res.lo; }
    return { up, lo };
  }
  function redraw() {
    const c = composite(); sctx.putImageData(new ImageData(c, TW, TH), 0, 0); if (CP) sctx.drawImage(ocv, 0, 0);
    tctx.imageSmoothingEnabled = false; tctx.clearRect(0, 0, tex.width, tex.height); tctx.drawImage(small, 0, 0, tex.width, tex.height);
    if (S.cur && S.cur.m.lock) {   // the rider's own board (Jicchi, Nick, Kelly): left alone, greyed with its label
      const y0 = 192 * ZOOM; tctx.fillStyle = 'rgba(10,22,38,.6)'; tctx.fillRect(0, y0, tex.width, tex.height - y0);
      tctx.font = '700 12px system-ui,sans-serif'; tctx.fillStyle = '#e8f4ff'; tctx.textAlign = 'center'; tctx.fillText('🔒 ' + t('crewBoardLock'), tex.width / 2, y0 + 32 * ZOOM + 4); tctx.textAlign = 'start';
    }
    if ($('#uvs').checked) {
      tctx.strokeStyle = 'rgba(61,181,255,.55)'; tctx.lineWidth = 1;
      if (S.cur.m.mannequin) { tctx.font = '11px system-ui,sans-serif'; tctx.fillStyle = 'rgba(61,181,255,.9)';
        for (const [k, x, y, w, h] of MAN_AREAS) { tctx.strokeRect(x * ZOOM + 0.5, y * ZOOM + 0.5, w * ZOOM - 1, h * ZOOM - 1); tctx.fillText(t('manAreas')[k], x * ZOOM + 4, y * ZOOM + 13); } }
      for (const p of S.cur.m.prims) { if (!p.tex || (p.tp & 0xf) !== 9) continue; const u = p.nv === 4 ? [p.uv[0], p.uv[1], p.uv[3], p.uv[2]] : p.uv; tctx.beginPath(); u.forEach(([x, y], k) => (k ? tctx.lineTo : tctx.moveTo).call(tctx, x * ZOOM + 1.5, y * ZOOM + 1.5)); tctx.closePath(); tctx.stroke(); }
    }
    if (glTex) {
      glCanvasCtx.clearRect(0, 0, TW, TH);
      if (S.view === 'menu' && menuSlot(S.cur)) { const ms = menuSlot(S.cur), tx = menuTextures(ms.r, ms.j, ms.p, [S.cur]);
        glCanvasCtx.putImageData(new ImageData(tx.up, 128, 144), 0, 0); glCanvasCtx.putImageData(new ImageData(tx.lo, 128, 112), 0, 144); }
      else glCanvasCtx.drawImage(small, 0, 0);
      glTex.needsUpdate = true;
    }
    if (S.onTex) S.onTex();   // ride.js: the same picture on the rider going down
  }
  $('#uvs').onchange = redraw;
  // ---- an image laid on the pattern as a layer: drag = move, wheel = size, a transparent colour; Valider bakes it
  let CP = null; const ocv = document.createElement('canvas'); ocv.width = TW; ocv.height = TH; const octx = ocv.getContext('2d');
  function placeDraw() {   // the layer, in texels
    octx.clearRect(0, 0, TW, TH); if (!CP) return;
    const s = CP.s0 * 2 ** CP.z; octx.imageSmoothingEnabled = true; octx.save(); octx.translate(CP.x, CP.y); octx.rotate(CP.a); octx.scale(CP.flip ? -s : s, s);
    octx.drawImage(CP.kc, -CP.kc.width / 2, -CP.kc.height / 2); octx.restore();
  }
  function placeKey() { CP.kc = keyed(CP.im, $('#cKeyOn').checked ? $('#cKey').value : null, +$('#cKeyTol').value); placeDraw(); redraw(); }
  function placeStart(im, f) {
    const bg = corner(im); $('#cKey').value = bg || '#ffffff'; $('#cKeyOn').checked = !!bg && !/png|gif|webp/i.test(f.type);
    CP = { im, x: TW / 2, y: TH / 4, s0: Math.min(TW * 0.8 / im.width, TH * 0.4 / im.height), z: 0, a: 0, flip: false };
    $('#cZoom').value = 0; $('#cRot').value = 0; $('#cPlace').hidden = false; $('#texwrap').classList.add('placing'); placeKey();
  }
  function placeEnd(keep) {
    if (!CP) return;
    if (keep) { placeDraw(); const p = octx.getImageData(0, 0, TW, TH).data, ov = S.cur.over, m = S.cur.m; pushHist();
      for (let i = 0; i < TW * TH; i++) { const a = i * 4, al = p[a + 3]; if (al < 128 || !free(m, i)) continue; ov[a] = p[a]; ov[a + 1] = p[a + 1]; ov[a + 2] = p[a + 2]; ov[a + 3] = 255; } }
    CP = null; octx.clearRect(0, 0, TW, TH); $('#cPlace').hidden = true; $('#texwrap').classList.remove('placing'); if (keep) changed(); else redraw();
  }
  $('#cZoom').oninput = (e) => { if (CP) { CP.z = e.target.value / 100; placeDraw(); redraw(); } };
  $('#cRot').oninput = (e) => { if (CP) { CP.a = e.target.value * Math.PI / 180; placeDraw(); redraw(); } };
  $('#cFlip').onclick = () => { if (CP) { CP.flip = !CP.flip; placeDraw(); redraw(); } };
  for (const id of ['#cKeyOn', '#cKey', '#cKeyTol']) $(id).oninput = () => CP && placeKey();
  $('#cPlaceOk').onclick = () => placeEnd(true); $('#cPlaceCancel').onclick = () => placeEnd(false);
  document.addEventListener('cb2:slot', () => placeEnd(false));
  document.querySelectorAll('#tools .t').forEach((b) => (b.onclick = () => { document.querySelectorAll('#tools .t').forEach((x) => x.classList.remove('on')); b.classList.add('on'); S.tool = b.dataset.tool; }));
  const SW = ['#000000', '#ffffff', '#3a3a3a', '#8a8a8a', '#c8102e', '#ff8a3d', '#f2c14e', '#4fd18b', '#2e86de', '#1b3a6b', '#8e44ad', '#f4a6c0', '#f1c9a5', '#d9a07a', '#a86b45', '#5b3a24', '#e07a2e', '#fbe3c8'];
  SW.forEach((c) => { const i = document.createElement('i'); i.style.background = c; i.title = c; i.onclick = () => ($('#color').value = c); $('#swatches').appendChild(i); });
  const hex2 = (h) => [parseInt(h.slice(1, 3), 16), parseInt(h.slice(3, 5), 16), parseInt(h.slice(5, 7), 16)];
  const pushHist = () => { S.hist.push(S.cur.over.slice()); if (S.hist.length > 40) S.hist.shift(); };
  function paintAt(x, y) {
    const sl = S.cur, sz = +$('#size').value, [r, g, b] = hex2($('#color').value), h = Math.floor((sz - 1) / 2);
    for (let yy = y - h; yy < y - h + sz; yy++) for (let xx = x - h; xx < x - h + sz; xx++) {
      if (xx < 0 || yy < 0 || xx >= TW || yy >= TH || !free(sl.m, yy * TW + xx)) continue;
      const i = (yy * TW + xx) * 4;
      if (S.tool === 'erase') sl.over[i + 3] = 0;
      else if (S.tool === 'tint') { const o = sl.orig, L = (0.3 * o[i] + 0.59 * o[i + 1] + 0.11 * o[i + 2]) / 160; sl.over[i] = Math.min(255, r * L); sl.over[i + 1] = Math.min(255, g * L); sl.over[i + 2] = Math.min(255, b * L); sl.over[i + 3] = 255; }
      else { sl.over[i] = r; sl.over[i + 1] = g; sl.over[i + 2] = b; sl.over[i + 3] = 255; }
    }
  }
  function fillAt(x, y) {
    const sl = S.cur, c = composite(), [r, g, b] = hex2($('#color').value), i0 = y * TW + x;
    if (!free(sl.m, i0)) return;
    const tol = +$('#tol').value, near = (i) => Math.abs(c[i * 4] - c[i0 * 4]) + Math.abs(c[i * 4 + 1] - c[i0 * 4 + 1]) + Math.abs(c[i * 4 + 2] - c[i0 * 4 + 2]) <= tol;
    const seen = new Uint8Array(TW * TH), st = [i0], tint = $('#filltint').checked, o = sl.orig;
    while (st.length) { const i = st.pop(); if (seen[i]) continue; seen[i] = 1; if (!free(sl.m, i) || !near(i)) continue;
      const L = tint ? (0.3 * o[i * 4] + 0.59 * o[i * 4 + 1] + 0.11 * o[i * 4 + 2]) / 160 : 1;
      sl.over[i * 4] = Math.min(255, r * L); sl.over[i * 4 + 1] = Math.min(255, g * L); sl.over[i * 4 + 2] = Math.min(255, b * L); sl.over[i * 4 + 3] = 255;
      const X = i % TW, Y = (i / TW) | 0; if (X > 0) st.push(i - 1); if (X < TW - 1) st.push(i + 1); if (Y > 0) st.push(i - TW); if (Y < TH - 1) st.push(i + TW); }
  }
  let drawing = false, pan = null;
  const texel = (e) => { const r = tex.getBoundingClientRect(); return [Math.max(0, Math.min(TW - 1, Math.floor((e.clientX - r.left) / r.width * TW))), Math.max(0, Math.min(TH - 1, Math.floor((e.clientY - r.top) / r.height * TH)))]; };
  // the pattern (the flat texture) always fits its box, whole-pixel scale when there is room; wheel = zoom, right or
  // middle button drag = move (never a scroll bar)
  const TZ = { z: 1, x: 0, y: 0, s: 1 };
  function fitTex() {
    const box = $('#texwrap'), W = box.clientWidth, H = box.clientHeight; if (!W || !H) return;
    let s = Math.min((W - 4) / TW, (H - 4) / TH); if (s >= 1) s = Math.floor(s); TZ.s = s;
    const w = TW * s * TZ.z, h = TH * s * TZ.z, cl = (v, room) => (room >= 0 ? 0 : Math.max(room / 2, Math.min(-room / 2, v)));
    TZ.x = cl(TZ.x, W - w); TZ.y = cl(TZ.y, H - h);
    Object.assign(tex.style, { width: w + 'px', height: h + 'px', left: (W - w) / 2 + TZ.x + 'px', top: (H - h) / 2 + TZ.y + 'px' });
  }
  new ResizeObserver(fitTex).observe($('#texwrap'));
  tex.onwheel = (e) => { e.preventDefault(); if (CP) { CP.z = Math.max(-3, Math.min(3, CP.z + (e.deltaY < 0 ? 0.1 : -0.1))); $('#cZoom').value = Math.round(CP.z * 100); placeDraw(); redraw(); return; } const box = $('#texwrap').getBoundingClientRect(), r = tex.getBoundingClientRect(), fx = (e.clientX - r.left) / r.width, fy = (e.clientY - r.top) / r.height;
    const z = Math.max(1, Math.min(8, TZ.z * (e.deltaY < 0 ? 1.25 : 0.8))); TZ.z = z; const w = TW * TZ.s * z, h = TH * TZ.s * z;
    TZ.x = e.clientX - box.left - fx * w - (box.width - w) / 2; TZ.y = e.clientY - box.top - fy * h - (box.height - h) / 2; fitTex(); };
  tex.oncontextmenu = (e) => e.preventDefault();
  tex.onpointerdown = (e) => {
    if (!S.cur) return;
    if (CP && e.button === 0) { tex.setPointerCapture(e.pointerId); CP.drag = [e.clientX, e.clientY]; return; }
    if (e.button === 1 || e.button === 2) { e.preventDefault(); pan = [e.clientX, e.clientY]; tex.setPointerCapture(e.pointerId); return; }
    S.hold(); const [x, y] = texel(e);
    if (S.tool === 'pick') { const c = composite(); const i = (y * TW + x) * 4; $('#color').value = '#' + [c[i], c[i + 1], c[i + 2]].map((v) => v.toString(16).padStart(2, '0')).join(''); return; }
    pushHist();
    if (S.tool === 'fill') { fillAt(x, y); changed(); return; }
    drawing = true; tex.setPointerCapture(e.pointerId); last = null; strokeTo(x, y); changed();
  };
  let last = null;
  const strokeTo = (x, y) => { if (last) { const n = Math.max(Math.abs(x - last[0]), Math.abs(y - last[1])); for (let k = 1; k <= n; k++) paintAt(Math.round(last[0] + (x - last[0]) * k / n), Math.round(last[1] + (y - last[1]) * k / n)); } else paintAt(x, y); last = [x, y]; };
  tex.onpointermove = (e) => { if (CP && CP.drag) { const r = tex.getBoundingClientRect(); CP.x += (e.clientX - CP.drag[0]) * TW / r.width; CP.y += (e.clientY - CP.drag[1]) * TH / r.height; CP.drag = [e.clientX, e.clientY]; placeDraw(); redraw(); return; } if (pan) { TZ.x += e.clientX - pan[0]; TZ.y += e.clientY - pan[1]; pan = [e.clientX, e.clientY]; fitTex(); return; } if (drawing) { const [x, y] = texel(e); strokeTo(x, y); changed(); } };
  tex.onpointerup = () => { if (CP) CP.drag = null; drawing = false; last = null; pan = null; S.release(); };
  S.paintUV = (x, y, down) => { // painting from the 3D view
    if (S.tool === 'pick') { const c = composite(); const i = (y * TW + x) * 4; $('#color').value = '#' + [c[i], c[i + 1], c[i + 2]].map((v) => v.toString(16).padStart(2, '0')).join(''); return; }
    if (down) { pushHist(); last = null; if (S.tool === 'fill') { fillAt(x, y); changed(); return; } }
    if (S.tool !== 'fill') { if (last && Math.abs(last[0] - x) + Math.abs(last[1] - y) > 12) last = null; strokeTo(x, y); changed(); }
  };
  S.endUV = () => { last = null; };
  function changed() { S.cur.dirty = S.cur.over.some((v, i) => (i & 3) === 3 && v); S.cur.ver = (S.cur.ver || 0) + 1; redraw(); markList(); }
  // starting points (editors.js): another outfit of the same rider copied here, or a blank outfit
  async function copyFrom(r, s) {
    const src = await getSlot(r, s), c = composite(src), o = S.cur.orig, ov = S.cur.over, m = S.cur.m; pushHist(); ov.fill(0);
    for (let i = 0; i < TW * TH; i++) { const a = i * 4; if (!free(m, i) || Math.abs(c[a] - o[a]) + Math.abs(c[a + 1] - o[a + 1]) + Math.abs(c[a + 2] - o[a + 2]) < 3) continue;
      ov[a] = c[a]; ov[a + 1] = c[a + 1]; ov[a + 2] = c[a + 2]; ov[a + 3] = 255; }
    changed();
  }
  function applyOver(over) { pushHist(); S.cur.over.set(over); changed(); }   // a paint layer (the community gallery's calques)
  function blankSlot() { pushHist(); const ov = S.cur.over, m = S.cur.m; for (let i = 0; i < TW * TH; i++) if (free(m, i)) ov.set([236, 240, 245, 255], i * 4); changed(); }
  $('#undo').onclick = () => { if (S.hist.length) { S.cur.over = S.hist.pop(); changed(); } };
  $('#reset').onclick = async () => { if (await dialog(t('resetTitle'), t('confirmReset'), [[t('cancel'), false], [t('reset'), true, true]])) { pushHist(); S.cur.over.fill(0); changed(); } };
  // template export / PNG import (same size as the texture, or any multiple)
  $('#tpl').onclick = () => { const c = document.createElement('canvas'); c.width = TW; c.height = TH; c.getContext('2d').putImageData(new ImageData(composite(), TW, TH), 0, 0);
    c.toBlob((b) => dl(b, `${S.cur.s.id}_${t('templateSuffix')}.png`)); };
  $('#imp').onchange = (e) => { const f = e.target.files[0]; e.target.value = ''; if (f) importTex(f); };
  async function importTex(f) {
    if (!S.cur) return;
    const img = await loadImg(URL.createObjectURL(f));
    if (img.width % TW || img.height % TH || img.width / TW !== img.height / TH) return placeStart(img, f);   // not a pattern: a layer to place
    const c = document.createElement('canvas'); c.width = TW; c.height = TH;
    const x = c.getContext('2d'); x.imageSmoothingEnabled = false; x.drawImage(img, 0, 0, TW, TH); const p = x.getImageData(0, 0, TW, TH).data;
    pushHist(); const o = S.cur.orig, ov = S.cur.over;
    for (let i = 0; i < TW * TH; i++) { const a = i * 4; if (p[a + 3] < 128) continue; const same = Math.abs(p[a] - o[a]) + Math.abs(p[a + 1] - o[a + 1]) + Math.abs(p[a + 2] - o[a + 2]) < 6;
      if (same) ov[a + 3] = 0; else { ov[a] = p[a]; ov[a + 1] = p[a + 1]; ov[a + 2] = p[a + 2]; ov[a + 3] = 255; } }
    changed();
  }
  const loadImg = (src) => new Promise((ok, ko) => { const i = new Image(); i.onload = () => ok(i); i.onerror = ko; i.src = src; });
  // an imported image laid as a layer: one of its colours (a JPG's background) can be made transparent
  function keyed(im, hex, tol) {
    const c = document.createElement('canvas'); c.width = im.width; c.height = im.height; const x = c.getContext('2d'); x.drawImage(im, 0, 0);
    if (hex == null) return c;
    const d = x.getImageData(0, 0, c.width, c.height), p = d.data, [r, g, b] = hex2(hex);
    for (let i = 0; i < p.length; i += 4) { const e = Math.abs(p[i] - r) + Math.abs(p[i + 1] - g) + Math.abs(p[i + 2] - b); if (e <= tol) p[i + 3] = 0; else if (e <= tol * 1.5) p[i + 3] = Math.min(p[i + 3], Math.round(255 * (e - tol) / (tol * 0.5 + 1))); }
    x.putImageData(d, 0, 0); return c;
  }
  function corner(im) {   // the image's background colour, if its 4 corners agree (a JPG on a plain background): '#rrggbb' or null
    const c = document.createElement('canvas'); c.width = im.width; c.height = im.height; const x = c.getContext('2d'); x.drawImage(im, 0, 0);
    const px = [[0, 0], [im.width - 1, 0], [0, im.height - 1], [im.width - 1, im.height - 1]].map(([a, b]) => x.getImageData(a, b, 1, 1).data);
    const hex = '#' + [0, 1, 2].map((k) => px[0][k].toString(16).padStart(2, '0')).join('');
    return px.every((q) => q[3] > 200 && Math.abs(q[0] - px[0][0]) + Math.abs(q[1] - px[0][1]) + Math.abs(q[2] - px[0][2]) < 40) ? hex : null;
  }
  function dl(blob, name) { const a = document.createElement('a'); a.href = URL.createObjectURL(blob); a.download = name; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 60000); }

  // ---------- skin files: only the painted texels are stored (never the game's own pixels)
  // where a finished file goes: downloaded here; studio.js writes it into the PC game's folder when it has one
  S.out = async (blob, name) => { dl(blob, name); return { how: 'dl', name }; };
  // saveSkin(true): for the PC port (same .cb2skin.json, customcostumes/), saveSkin(false): the file, downloaded
  async function saveSkin(pc) {
    if (!S.cur) return;
    if (!S.cur.dirty) return say(t('noEdit'));
    const meta = S.cur.meta || {};
    let prev = meta.author || ''; try { prev = prev || localStorage.getItem('cb2author') || ''; } catch (e) {}
    const form = document.createElement('div');
    form.innerHTML = '<p class="mut"></p><label></label><input type="text" id="dlgName" maxlength="60"><label></label><input type="text" id="dlgAuthor" maxlength="40">';
    form.children[0].textContent = t('replacesLbl') + ' : ' + S.cur.r.name + ' — ' + slotLabel(S.cur.s);
    form.children[1].textContent = t('nameLbl'); form.children[2].value = meta.name || t('skinDefault'); form.children[3].textContent = t('authorLbl'); form.children[4].value = prev;
    const res = await dialog(t('skinTitle'), form, [[t('cancel'), null], [t('save'), () => [form.children[2].value.trim(), form.children[4].value.trim()], true]]);
    if (!res || !res[0]) return; const [name, author] = res;
    try { localStorage.setItem('cb2author', author); } catch (e) {}
    const c = document.createElement('canvas'); c.width = TW; c.height = TH; c.getContext('2d').putImageData(new ImageData(S.cur.over.slice(), TW, TH), 0, 0);
    const j = { format: 'cb2skin', version: 1, name, author, rider: S.cur.r.id, slot: S.cur.s.id, replaces: S.cur.r.name + ' — ' + slotLabel(S.cur.s), png: c.toDataURL('image/png') };
    const file = meta.file && meta.name === name ? meta.file : name.replace(/[^\w\- ]+/g, '_') + '.cb2skin.json';   // reopened from the game's folder: same file
    const blob = new Blob([JSON.stringify(j, null, 2) + "\n"], { type: 'application/json' });
    const r = pc ? await S.out(blob, file, 'customcostumes') : (dl(blob, file), { how: 'dl', name: file });
    if (r.how !== 'cancel') S.cur.meta = { name, author, file };
    if (pc) $('#skinWhere').textContent = r.how === 'game' ? t('gSaved', file, 'customcostumes') : r.how === 'dl' ? t('pcSkinWhere') + (r.err ? ' (' + r.err + ')' : '') : $('#skinWhere').textContent;
    return r;
  }
  async function applySkin(j, meta) {
    if (j.format !== 'cb2skin') throw new Error(t('unknownSkin'));
    const r = RIDERS.find((x) => x.id === j.rider), s = r && r.slots.find((x) => x.id === j.slot);
    if (!s) throw new Error(t('unknownSlot', j.slot));
    if (j.recipe && !S.disc) throw new Error(t('recipeNeedDisc'));   // a recolouring of the game's own texture
    await selectSlot(r, s);
    S.cur.meta = { name: j.name || '', author: j.author || '', ...(meta || {}) };
    if (j.recipe) { pushHist(); recolor(S.cur.orig, S.cur.over, j.recipe, S.cur.r.id !== 'snow' && S.cur.m.head); changed(); return; }
    const img = await loadImg(j.png); const c = document.createElement('canvas'); c.width = TW; c.height = TH; const x = c.getContext('2d'); x.drawImage(img, 0, 0);
    pushHist(); S.cur.over.set(x.getImageData(0, 0, TW, TH).data); changed();
  }
  // ---- recipe outfits (version 2): a colour transformation applied to the player's own texture (no game pixels stored).
  // recipe = { op: 'hue' (deg, sat, light) | 'duo' (a, b: dark / light colours) | 'mono' (contrast) | 'tri' (a, b, c),
  //            keepSkin (default true): skin-like colours are left alone, and the head of the model (head: CB2.headMap,
  //            not Snowman's: his head is snow, keepWhite) }
  function recolor(orig, over, R, head) {
    const hx = (h) => [parseInt(h.slice(1, 3), 16), parseInt(h.slice(3, 5), 16), parseInt(h.slice(5, 7), 16)];
    const hsl = (r, g, b) => { r /= 255; g /= 255; b /= 255; const mx = Math.max(r, g, b), mn = Math.min(r, g, b), l = (mx + mn) / 2; let h = 0, s = 0;
      if (mx !== mn) { const d = mx - mn; s = l > 0.5 ? d / (2 - mx - mn) : d / (mx + mn); h = mx === r ? (g - b) / d + (g < b ? 6 : 0) : mx === g ? (b - r) / d + 2 : (r - g) / d + 4; h *= 60; } return [h, s, l]; };
    const rgb = (h, s, l) => { const f = (n) => { const k = (n + h / 30) % 12, a = s * Math.min(l, 1 - l); return Math.round(255 * (l - a * Math.max(-1, Math.min(k - 3, 9 - k, 1)))); }; return [f(0), f(8), f(4)]; };
    const mix = (p, q, t) => p.map((v, i) => Math.round(v + (q[i] - v) * t));
    const keep = R.keepSkin !== false;
    for (let i = 0; i < orig.length; i += 4) {
      if (orig[i + 3] === 0 || (keep && head && head[i >> 2])) continue;
      const [r, g, b] = [orig[i], orig[i + 1], orig[i + 2]], [h, s, l] = hsl(r, g, b);
      if (keep && h >= 5 && h <= 45 && s >= 0.18 && (s <= 0.8 || l >= 0.8) && l >= 0.3 && l <= 0.88) continue;   // skin (light skin: HSL saturation up to 1)
      if (R.keepWhite && s < 0.2 && l > 0.62) continue;                                                // snow (Snowman's body)
      let c;
      if (R.op === 'hue') c = rgb((h + (R.deg || 0) + 360) % 360, Math.min(1, s * (R.sat ?? 1)), Math.max(0, Math.min(1, l + (R.light || 0))));
      else if (R.op === 'mono') { const v = Math.max(0, Math.min(1, (l - 0.5) * (R.contrast || 1.2) + 0.5)); c = [v * 255, v * 255, v * 255].map(Math.round); }
      else if (R.op === 'duo') c = mix(hx(R.a), hx(R.b), l);
      else if (R.op === 'tri') c = l < 0.5 ? mix(hx(R.a), hx(R.b), l * 2) : mix(hx(R.b), hx(R.c), (l - 0.5) * 2);
      else continue;
      if (Math.abs(c[0] - r) + Math.abs(c[1] - g) + Math.abs(c[2] - b) < 6) continue;
      over[i] = c[0]; over[i + 1] = c[1]; over[i + 2] = c[2]; over[i + 3] = 255;
    }
  }
  $('#loadSkin').onchange = async (e) => { const f = e.target.files[0]; e.target.value = ''; if (!f) return; try { await applySkin(JSON.parse(await f.text())); } catch (err) { say(err.message); } };
  // a .cb2skin.json's paint layer on outfit s of rider r, without changing anything (previews of the examples)
  async function skinOver(j, r, s) {
    const sl = await getSlot(r, s), over = new Uint8ClampedArray(TW * TH * 4);
    if (j.recipe) { if (!S.disc) return null; recolor(sl.orig, over, j.recipe, r.id !== 'snow' && sl.m.head); return over; }
    const img = await loadImg(j.png), c = document.createElement('canvas'); c.width = TW; c.height = TH; const x = c.getContext('2d'); x.drawImage(img, 0, 0);
    over.set(x.getImageData(0, 0, TW, TH).data); return over;
  }

  // ---------- 3D view (three.js): the rider fills the view's height and turns slowly on himself, like on the game's
  // rider screen; he stops while the pointer is on him (to paint or turn him by hand) and starts again a moment after
  const FOV = 30;
  let renderer, scene, camera, mesh, group, glTex, glCanvasCtx, ground, yaw = -Math.PI / 2 + 0.6, pitch = 0.1, zoom = 1, spinOn = true, hold = 0, radius = 400;
  S.hold = () => (hold = Infinity); S.release = () => (hold = performance.now() + 1500);
  // the framing: the whole rider, or a close-up of the top (jacket) or of the bottom (pants), chosen with the lists of
  // the Costume Editor or the Tout / Haut / Bas buttons; [centre height, half-height shown], reached smoothly
  const FOC = { all: [0, 1060], top: [460, 640], bot: [-470, 600] }; let fy = 0, fh = 1060;
  S.focus = 'all'; S.setFocus = (k) => { S.focus = FOC[k] ? k : 'all'; document.querySelectorAll('#vFoc button').forEach((b) => b.classList.toggle('on', b.dataset.f === S.focus)); };
  const camAt = (cam, yw, R, z = 1, cy = 0, hh = 1060) => {   // far enough to see the height asked (1966 = all) and the width (2 R) of the model
    const tf = Math.tan(FOV * Math.PI / 360), d = (Math.max(hh / tf, R * (hh < 1000 ? 0.8 : 1.15) / (tf * cam.aspect)) + R * 0.6) * z;
    cam.position.set(Math.sin(yw) * Math.cos(pitch) * d, cy + Math.sin(pitch) * d, Math.cos(yw) * Math.cos(pitch) * d); cam.lookAt(0, cy, 0);
  };
  function initGL() {
    if (renderer) return;
    const cv = $('#gl'); renderer = new THREE.WebGLRenderer({ canvas: cv, antialias: true }); renderer.setPixelRatio(devicePixelRatio);
    scene = new THREE.Scene(); scene.background = new THREE.Color(0x16243a);
    camera = new THREE.PerspectiveCamera(FOV, 1, 10, 40000);
    const gc = document.createElement('canvas'); gc.width = TW; gc.height = TH; glCanvasCtx = gc.getContext('2d');
    glTex = new THREE.CanvasTexture(gc); glTex.magFilter = THREE.NearestFilter; glTex.minFilter = THREE.NearestFilter; glTex.flipY = false;
    ground = new THREE.Mesh(new THREE.CircleGeometry(1, 48), new THREE.MeshBasicMaterial({ color: 0x2a4062, transparent: true, opacity: 0.6 })); ground.rotation.x = -Math.PI / 2; ground.position.y = -990; scene.add(ground);
    let drag = null, painting = false, over = false; const ray = new THREE.Raycaster();
    const pick = (e) => { if (S.view === 'menu') return null; const r = cv.getBoundingClientRect(); ray.setFromCamera({ x: ((e.clientX - r.left) / r.width) * 2 - 1, y: -((e.clientY - r.top) / r.height) * 2 + 1 }, camera);
      // the first face hit that may be painted (through a locked board: what is behind it)
      for (const h of mesh ? ray.intersectObject(mesh) : []) { if (!h.uv) continue; const x = Math.min(TW - 1, Math.floor(h.uv.x * TW)), y = Math.min(TH - 1, Math.floor(h.uv.y * TH));
        if (S.cur && S.cur.m.lock && S.cur.m.lock[y * TW + x]) continue; return [x, y]; }
      return null; };
    cv.oncontextmenu = (e) => e.preventDefault();
    // the rider stops while the pointer is ON him: a narrow band in the middle of the view, not the whole width
    const onRider = (e) => { const r = cv.getBoundingClientRect(), half = Math.min(0.22 * r.width, 0.16 * r.height); return Math.abs(e.clientX - r.left - r.width / 2) < half; };
    const hover = (e) => { const o = onRider(e); if (o === over) return; over = o; if (o) S.hold(); else if (!drag && !painting) S.release(); };
    cv.onpointerenter = hover;
    cv.onpointerleave = () => { if (over) { over = false; if (!drag && !painting) S.release(); } };
    cv.onpointerdown = (e) => { cv.setPointerCapture(e.pointerId); S.hold();
      if (e.button === 0 && $('#paint3d').checked) { const t = pick(e); if (t) { painting = true; S.paintUV(t[0], t[1], true); return; } }
      drag = [e.clientX, e.clientY]; };
    cv.onpointermove = (e) => { if (!drag && !painting) hover(e); if (painting) { const t = pick(e); if (t) S.paintUV(t[0], t[1], false); else S.endUV(); return; }
      if (!drag) return; yaw -= (e.clientX - drag[0]) * 0.01; pitch = Math.max(-0.5, Math.min(0.9, pitch + (e.clientY - drag[1]) * 0.01)); drag = [e.clientX, e.clientY]; };
    cv.onpointerup = cv.onpointercancel = (e) => { drag = null; painting = false; S.endUV(); if (!over || e.pointerType === 'touch') S.release(); };
    cv.onwheel = (e) => { e.preventDefault(); zoom = Math.max(0.35, Math.min(2.2, zoom * (e.deltaY > 0 ? 1.1 : 0.9))); };
    const turn = (f) => () => { f(); hold = performance.now() + 4000; };
    $('#rotL').onclick = turn(() => (yaw += Math.PI / 4)); $('#rotR').onclick = turn(() => (yaw -= Math.PI / 4));
    $('#rotF').onclick = turn(() => (yaw = S.view === 'menu' && menuSlot(S.cur) ? 0 : -Math.PI / 2)); $('#rotB').onclick = turn(() => (yaw = S.view === 'menu' && menuSlot(S.cur) ? Math.PI : Math.PI / 2));
    $('#spin').onclick = () => { spinOn = !spinOn; $('#spin').classList.toggle('on', spinOn); };
    document.querySelectorAll('#vFoc button').forEach((b) => (b.onclick = () => S.setFocus(b.dataset.f)));
    const loop = () => {
      const w = cv.clientWidth, h = cv.clientHeight;
      if (w && h && (cv.width !== Math.floor(w * devicePixelRatio) || cv.height !== Math.floor(h * devicePixelRatio))) { renderer.setSize(w, h, false); camera.aspect = w / Math.max(1, h); camera.updateProjectionMatrix(); }
      if (spinOn && performance.now() > hold) yaw += 0.006;
      const [ty, th] = FOC[S.focus]; fy += (ty - fy) * 0.12; fh += (th - fh) * 0.12;
      camAt(camera, yaw, radius, zoom, fy, fh);
      if (w && h && !S.rideFull) renderer.render(scene, camera); requestAnimationFrame(loop);   // not under the ride enlarged (ride.js)
    };
    loop();
  }
  // the race model in a group: height 1966, feet at -983, centred (the riders' models are not all at the same size and
  // height: Snowman sank below the ground); radius = its half-width, for the camera
  function raceGroup(m, map) {
    let pos = [], uv = [], col = [];
    if (m.mannequin) { const g = mannequinGeo(); pos = g.pos.slice(); uv = g.uv.slice(); col = g.col.slice(); }
    const push = (p, k, textured) => { const v = p.v[k]; pos.push(v[0], -v[1], v[2]); if (textured) uv.push((p.uv[k][0] + 0.5) / TW, (p.uv[k][1] + 0.5) / TH); else uv.push(0, 0); const c = textured ? 1 : 0.55; col.push(c, c, c); };
    const gpos = [];
    for (const p of m.prims) {
      const t = p.tex && (p.tp & 0xf) === 9;
      if (!t) { for (const k of (p.nv === 4 ? [0, 1, 2, 1, 3, 2] : [0, 1, 2])) gpos.push(p.v[k][0], -p.v[k][1], p.v[k][2]); continue; }
      for (const k of [0, 1, 2]) push(p, k, t);
      if (p.nv === 4) for (const k of [1, 3, 2]) push(p, k, t);
    }
    const grp = new THREE.Group();
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); g.setAttribute('uv', new THREE.Float32BufferAttribute(uv, 2)); g.setAttribute('color', new THREE.Float32BufferAttribute(col, 3));
    const ms = new THREE.Mesh(g, new THREE.MeshBasicMaterial({ map, vertexColors: true, side: THREE.DoubleSide, alphaTest: 0.5 })); grp.add(ms);
    if (gpos.length) { const gg = new THREE.BufferGeometry(); gg.setAttribute('position', new THREE.Float32BufferAttribute(gpos, 3)); grp.add(new THREE.Mesh(gg, new THREE.MeshBasicMaterial({ color: 0x5b6b80, side: THREE.DoubleSide }))); }
    let x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9, z0 = 1e9, z1 = -1e9;
    for (const a of [pos, gpos]) for (let i = 0; i < a.length; i += 3) { x0 = Math.min(x0, a[i]); x1 = Math.max(x1, a[i]); y0 = Math.min(y0, a[i + 1]); y1 = Math.max(y1, a[i + 1]); z0 = Math.min(z0, a[i + 2]); z1 = Math.max(z1, a[i + 2]); }
    let R = 400;
    if (y1 > y0) {
      const sc = 1966 / (y1 - y0), cx = (x0 + x1) / 2, cz = (z0 + z1) / 2; grp.scale.setScalar(sc); grp.position.set(-cx * sc, -983 - y0 * sc, -cz * sc);
      R = 0; for (const a of [pos, gpos]) for (let i = 0; i < a.length; i += 3) R = Math.max(R, Math.hypot(a[i] - cx, a[i + 2] - cz)); R *= sc;
    }
    return { grp, mesh: ms, R };
  }
  function show(res) {
    if (group) { scene.remove(group); group.traverse((o) => { if (o.geometry) o.geometry.dispose(); if (o.material) o.material.dispose(); }); }
    group = res.grp; mesh = res.mesh; radius = Math.max(250, res.R); scene.add(group); ground.scale.setScalar(Math.min(radius * 1.15, 700));
  }
  function setModel(m) {
    const ms = S.view === 'menu' && menuSlot(S.cur);
    if (S.view === 'menu' && !ms) $('#title').textContent = slotTitle() + ' · ' + t('menuNA');
    if (ms) return setMenuModel(ms.r);
    show(raceGroup(m, glTex));
  }
  function setMenuModel(r) {
    const M = menuMap(r), pos = [], uv = [], col = [];
    let ylo = 1e9, yhi = -1e9; M.V.flat().forEach((v) => { ylo = Math.min(ylo, v[1]); yhi = Math.max(yhi, v[1]); });
    const sc = 1966 / (yhi - ylo); let R = 0;
    M.objs.forEach((o, k) => o.prims.forEach((pr) => {
      const tpx = (pr.tp & 0xf) * 64, tpy = ((pr.tp >> 4) & 1) * 256, x0 = M.R.x0;
      const push = (i) => { const v = M.V[k][pr.idx[i]]; if (!v) return; pos.push(v[0] * sc, -(v[1] - yhi) * sc - 983, v[2] * sc); R = Math.max(R, Math.hypot(v[0], v[2]) * sc);
        uv.push(((tpx - x0) * 2 + pr.uv[i][0] + 0.5) / 128, (tpy + pr.uv[i][1] + 0.5) / 256); col.push(1, 1, 1); };
      for (const i of [0, 1, 2]) push(i); if (pr.idx.length === 4) for (const i of [1, 3, 2]) push(i);
    }));
    const g = new THREE.BufferGeometry(), grp = new THREE.Group();
    g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); g.setAttribute('uv', new THREE.Float32BufferAttribute(uv, 2)); g.setAttribute('color', new THREE.Float32BufferAttribute(col, 3));
    const ms = new THREE.Mesh(g, new THREE.MeshBasicMaterial({ map: glTex, vertexColors: true, side: THREE.DoubleSide, alphaTest: 0.5 })); grp.add(ms);
    show({ grp, mesh: ms, R });
  }
  // a 3/4 view of rider r in outfit s (its own paint, or `over`), as an image URL (null without a disc): the cards of
  // the Costume Editor's questions. One small renderer, one picture at a time.
  let TQ = null, tq = Promise.resolve();
  function thumb(r, s, over) {
    const job = tq.then(async () => {
      if (!S.disc) return null;
      const sl = await getSlot(r, s), rgba = composite(sl, over || sl.over);
      if (!TQ) { const cv = document.createElement('canvas'); cv.width = 210; cv.height = 280; TQ = { cv, rr: new THREE.WebGLRenderer({ canvas: cv, antialias: true, alpha: true, preserveDrawingBuffer: true }), sc: new THREE.Scene(), cam: new THREE.PerspectiveCamera(FOV, 210 / 280, 10, 40000) }; }
      const c = document.createElement('canvas'); c.width = TW; c.height = TH; c.getContext('2d').putImageData(new ImageData(rgba, TW, TH), 0, 0);
      const tx = new THREE.CanvasTexture(c); tx.magFilter = THREE.NearestFilter; tx.minFilter = THREE.NearestFilter; tx.flipY = false;
      const res = raceGroup(sl.m, tx); TQ.sc.add(res.grp); camAt(TQ.cam, -Math.PI / 2 + 0.55, Math.max(250, res.R));
      TQ.rr.render(TQ.sc, TQ.cam); const url = TQ.cv.toDataURL('image/png');
      TQ.sc.remove(res.grp); res.grp.traverse((o) => { if (o.geometry) o.geometry.dispose(); if (o.material) o.material.dispose(); }); tx.dispose();
      return url;
    });
    tq = job.catch(() => null); return job;
  }
  S.view = 'race';
  const setView = (v) => { S.view = v; $('#vRace').classList.toggle('on', v === 'race'); $('#vMenu').classList.toggle('on', v === 'menu'); if (S.cur) { $('#title').textContent = slotTitle(); setModel(S.cur.m); redraw(); } };
  $('#vRace').onclick = () => setView('race'); $('#vMenu').onclick = () => setView('menu');

  // ---------- build the modified game
  $('#btnBuild').onclick = () => {
    if (!S.disc) return;
    const mods = Object.values(S.slots).filter((x) => x.dirty), esc = (x) => x.replace(/[&<>"]/g, (c) => '&#' + c.charCodeAt(0) + ';');
    const lines = mods.map((x) => '• ' + x.r.name + ' — ' + slotLabel(x.s)).concat(BD.placedList().map((x) => '• ' + Board.slotName(x.slot) + ' — ' + esc(x.name || t('bNameDef'))));
    $('#buildInfo').innerHTML = t('buildInfo', lines.length, lines.join('<br>'), S.disc.kind.toUpperCase(), S.disc.kind === 'bin');
    $('#buildLog').textContent = ''; $('#buildGo').disabled = false; $('#build').style.display = 'flex'; $('#withRemixRow').hidden = S.state !== 'original';
  };
  $('#buildClose').onclick = () => ($('#build').style.display = 'none');
  $('#buildGo').onclick = async () => {
    $('#buildGo').disabled = true; const L = (t) => ($('#buildLog').textContent += t + '\n');
    try {
      const d = S.disc, withRemix = S.state === 'original' && $('#withRemix').checked, code = Seed.encode(S.cfg);
      const sec = await configuredSectors(d, { mods: withRemix ? S.cfg.mods : null, slots: Object.values(S.slots).filter((y) => y.dirty) }, L);
      if (withRemix) { await d.markConfig(sec, code); L('✓ ' + code); }
      L(t('assembling'));
      const r = await d.build(sec, L);
      const blob = new Blob(r.parts.map((p) => (p instanceof Uint8Array ? p : S.file.slice(p.a, p.b))));
      const base = S.file.name.replace(/\.(chd|bin|img|iso)$/i, '');
      const name = d.kind === 'bin' ? S.file.name : base + (withRemix ? ' (Remix v' + window.REMIX_MODS.version + ')' : '') + t('skinsSuffix') + (d.kind === 'iso' ? '.iso' : '.chd');
      dl(blob, name); L(t('downloading', name, (blob.size / 1048576).toFixed(0)));
    } catch (e) { L(lowMemory(e) ? t('noMemory') : t('error', e.message)); console.error(e); }
  };

  // ---------- board designer
  const BD = (() => {
    // the card's board image is 128x64: rows 0-31 = top face, rows 32-63 = bottom face (nose on the left).
    // Each face has its own canvas, stretched to the board's proportions (PX = width of a texel in display units).
    const W = Board.W, H = Board.H, FH = 32, PX = (540 / 78) / (W / FH), FW = W * PX;
    const faces = [...document.querySelectorAll('#faces .face')].map((el) => { const cv = el.querySelector('canvas'); return { el, wrap: el.querySelector('.fwrap'), cv, cx: cv.getContext('2d'), k: +el.dataset.face }; });
    let region = 'eu', img = new Uint8ClampedArray(W * H * 4), card = null, cardName = 'carte.srm', tool = 'brush', hist = [], header = null, cardHeader = null, src = null, ready = false;
    let P = null; // image being placed: {face, im, ux, uy, s0, z, a, flip}  (ux, uy, scale in display units)
    const fillAll = (c) => { for (let i = 0; i < W * H; i++) img.set([...c, 255], i * 4); };
    fillAll([245, 245, 245]);
    function composite(f) { // the face as it will be written: its pixels, plus the image being placed
      const c = document.createElement('canvas'); c.width = W; c.height = FH; const x = c.getContext('2d');
      x.putImageData(new ImageData(img.slice(f.k * FH * W * 4, (f.k + 1) * FH * W * 4), W, FH), 0, 0);
      if (P && P.face === f.k) {
        const s = P.s0 * 2 ** P.z; x.imageSmoothingEnabled = true; x.imageSmoothingQuality = 'high';
        x.save(); x.scale(1 / PX, 1); x.translate(P.ux, P.uy); x.rotate(P.a); x.scale(P.flip ? -s : s, s);
        x.drawImage(P.im, -P.im.width / 2, -P.im.height / 2); x.restore();
      }
      return c;
    }
    function draw() {
      for (const f of faces) { f.cx.clearRect(0, 0, W, FH); f.cx.drawImage(composite(f), 0, 0); f.wrap.classList.toggle('placing', !!P && P.face === f.k); }
      palSoon(); ver++;
    }
    let ver = 0;
    // the board's own colours: it is saved in 32 colours (15 bits), so these are the 32 the game will really get
    let palT = 0;
    const palSoon = () => { clearTimeout(palT); palT = setTimeout(palette, 250); };
    function palette() {
      const px = [], seen = new Map();
      for (let i = 0; i < W * H; i++) { const r = img[i * 4] & 0xf8, g = img[i * 4 + 1] & 0xf8, b = img[i * 4 + 2] & 0xf8; px.push([r, g, b]); const k = (r << 16) | (g << 8) | b; seen.set(k, (seen.get(k) || 0) + 1); }
      const cols = seen.size <= 32 ? [...seen.entries()].sort((a, b) => b[1] - a[1]).map(([k]) => [k >> 16, (k >> 8) & 255, k & 255]) : Board.quant(px, 32);
      const box = $('#bPal'); box.innerHTML = '';
      for (const c of cols) { const i = document.createElement('i'), h = '#' + c.map((v) => Math.round(v).toString(16).padStart(2, '0')).join(''); i.style.background = h; i.title = h; i.onclick = () => ($('#bColor').value = h); box.appendChild(i); }
      $('.palh').textContent = t('bPalTitle') + ' · ' + t('bPalN', seen.size);
    }
    // the two faces as large as the centre column allows (no scroll bar)
    function fitFaces() {
      const c = $('.bcenter'), W2 = c.clientWidth - 24, H2 = c.clientHeight - 24; if (W2 <= 0 || H2 <= 0) return;
      const sh = document.querySelector('.bshow'), shH = sh && sh.offsetParent ? sh.offsetHeight + 8 : 0;   // the showcase above the faces
      const fw = Math.max(200, Math.min(W2, (H2 - shH - 2 * 30 - 2 * 18 - 12 * 2 - 22) / 2 * 540 / 78, 1100)); $('#faces').style.setProperty('--fw', fw + 'px');
    }
    new ResizeObserver(fitFaces).observe($('.bcenter'));
    const BSW = ['#000000', '#ffffff', '#3a3a3a', '#8a8a8a', '#c8102e', '#ff8a3d', '#f2c14e', '#4fd18b', '#2e86de', '#1b3a6b', '#8e44ad', '#f4a6c0', '#0a1626', '#ff7a1a', '#8fd3ff', '#2f7a5a', '#6b3b1a', '#e8f4ff'];
    BSW.forEach((c) => { const i = document.createElement('i'); i.style.background = c; i.title = c; i.onclick = () => ($('#bColor').value = c); $('#bSw').appendChild(i); });
    function init() {   // called for every opened disc: the save name and header follow its version
      ready = true;
      header = null; regUI();
      S.disc.bootExe().then((p) => { region = p === '/SCUS_943.58' ? 'us' : 'eu'; regUI(); return S.disc.readFile(p); }).then((exe) => { header = Board.header(exe); if (card) setCard(card, cardName, true); }).catch((e) => ($('#mcInfo').textContent = t('error', e.message)));
      S.disc.readFile('/DATA/CHR/BOARD.DAT').then((dat) => { origs = Board.originals(dat); showOrig(); }).catch(() => { origs = []; showOrig(); });
      editor = []; S.disc.readFile('/EDIT/DESIGN.FBD').then((f) => { editor = Board.editorDesigns(f); showOrig(); }).catch(() => {});   // the base designs of the game's own editor
      // Jicchi, Nick, Kelly: their board is the last 64 rows of their texture (outfit 1, the one their model wears in
      // race): top rows 192-223 in sub-palette 22 (CLUT 494, x 864), bottom 224-255 in 23 (x 880), nose on the left
      const disc0 = S.disc; cpu = [];
      Promise.all(RIDERS.filter((r) => r.crew != null).map(async (r) => {
        const f = CB2.readFBD(await crewTexture(r.slots[0])), rgba = new Uint8ClampedArray(W * H * 4);
        for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
          const c = f.clut[(y < 32 ? 22 : 23) * 16 + f.pix[(192 + y) * TW + x]], i = (y * W + x) * 4;
          if (!c) { rgba.set([235, 235, 235, 255], i); continue; }   // colour 0: outside the outline (as Board.originals)
          rgba.set([(c & 31) << 3 | (c & 31) >> 2, (c >> 5 & 31) << 3 | (c >> 5 & 31) >> 2, (c >> 10 & 31) << 3 | (c >> 10 & 31) >> 2, 255], i);
        }
        return { name: r.name, rgba };
      })).then((L) => { if (S.disc === disc0) { cpu = L; showOrig(); } }).catch(() => {});
      draw();
    }
    // the game's own designs (from the player's disc): editors.js shows them as cards
    let origs = [], cpu = [], editor = [];   // cpu: the boards of Jicchi, Nick and Kelly (their texture); editor: the 32 base designs of BOARD EDIT
    // ---- our boards laid on the game's places (Board.placeBoards at the patch): slot -> { name, rgba }, kept in the
    // browser (PNG data URLs) until the player takes them back
    const placed = new Map(), PKEY = 'cb2placed';
    function savePlaced() { try { const o = {}; for (const [k, v] of placed) { const c = document.createElement('canvas'); c.width = W; c.height = H; c.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(v.rgba), W, H), 0, 0); o[k] = { name: v.name, png: c.toDataURL('image/png') }; }
      localStorage.setItem(PKEY, JSON.stringify(o)); } catch (e) {} }
    (async () => { try { const o = JSON.parse(localStorage.getItem(PKEY) || '{}');
      for (const [k, v] of Object.entries(o)) { const im = await loadImg(v.png), c = document.createElement('canvas'); c.width = W; c.height = H; const x = c.getContext('2d'); x.drawImage(im, 0, 0);
        if (+k >= 0 && +k < Board.SLOTS) placed.set(+k, { name: v.name || '', rgba: new Uint8ClampedArray(x.getImageData(0, 0, W, H).data) }); }
      if (placed.size) { markList(); document.dispatchEvent(new CustomEvent('cb2:placed')); } } catch (e) {} })();
    function place(slot, rgba, name) { placed.set(slot, { name: name || '', rgba: new Uint8ClampedArray(rgba) }); savePlaced(); markList(); document.dispatchEvent(new CustomEvent('cb2:placed')); }
    function unplace(slot) { placed.delete(slot); savePlaced(); markList(); document.dispatchEvent(new CustomEvent('cb2:placed')); }
    const placedList = () => [...placed].sort((a, b) => a[0] - b[0]).map(([slot, v]) => ({ slot, name: v.name, rgba: v.rgba }));
    function showOrig() { document.dispatchEvent(new CustomEvent('cb2:boards')); }
    // the version decides the save's name: the disc's, or without a disc the one chosen here (or the card's own board)
    function regUI() { $('#bRegRow').hidden = !!S.disc; $('#bReg').value = region; }
    $('#bReg').onchange = (e) => { region = e.target.value; if (card) setCard(card, cardName, true); };
    function setCard(c, name, keep) {   // keep: the picture being drawn stays (only the card changes)
      card = c; cardName = name;
      if (!S.disc && !Board.readFile(c, Board.NAMES[region]) && Board.readFile(c, Board.NAMES[region === 'us' ? 'eu' : 'us'])) { region = region === 'us' ? 'eu' : 'us'; regUI(); }
      const other = region === 'us' ? 'eu' : 'us'; let f = Board.readFile(c, Board.NAMES[region]), conv = false;
      if (!f) { f = Board.readFile(c, Board.NAMES[other]); conv = !!f; }   // board of the other version: converted on save
      cardHeader = f && f[0] === 0x53 && f[1] === 0x43 && f[4] === 0x82 ? f.slice(0, 0x200) : null;   // the player's own save header, used when there is no disc
      if (f) { try { const d = Board.decode(f); if (!keep) { endPlace(false); hist.push(img.slice()); img = d.rgba; $('#bStyle').value = d.style; $('#bType').value = d.type; src = null; } if (!keep || conv) $('#mcInfo').textContent = conv ? t('boardConv', name, t(other === 'us' ? 'verUS' : 'verEU'), t(region === 'us' ? 'verUS' : 'verEU')) : t('boardFound', name); } catch (e) { $('#mcInfo').textContent = t('boardBad', name); } }
      else $('#mcInfo').textContent = t('boardNone', name);
      draw();
    }
    // a board from a file: { rgba 128x64, style, type, name, file } (game folder's customboards/, .cb2board.png, card, raw save)
    let baseIdx = null;   // index in origs of the game's board started from (the gallery's « base »), or null
    function load(b, copy) {   // copy: a new board from this one (its file is not replaced when saving)
      endPlace(false); hist.push(img.slice()); if (hist.length > 40) hist.shift(); baseIdx = b.origIdx != null ? b.origIdx : null;
      img = new Uint8ClampedArray(b.rgba); $('#bStyle').value = b.style || 0; $('#bType').value = b.type || 0; $('#bSlot').value = b.slot != null ? b.slot : '';
      if (b.name != null) $('#bName').value = copy && b.file ? t('bCopyOf', b.name) : b.name; src = b.file && !copy ? { file: b.file, name: b.name || '' } : null; draw();
      $('#mcInfo').textContent = t('gBoardLoaded', b.file || b.name || '');
      document.dispatchEvent(new CustomEvent('cb2:board'));
    }
    function blank() { endPlace(false); hist.push(img.slice()); baseIdx = null; fillAll([245, 245, 245]); $('#bName').value = ''; $('#bSlot').value = ''; src = null; draw(); }
    // the place in the game (cb2slot of the PC file, 0-20 as Board.placeBoards): its style follows
    for (let k = 0; k < Board.SLOTS; k++) { const o = document.createElement('option'); o.value = k; o.textContent = Board.slotName(k).toUpperCase(); $('#bSlot').append(o); }
    $('#bSlot').onchange = (e) => { if (e.target.value !== '') { const s = +e.target.value; $('#bStyle').value = s < 18 ? (s / 6) | 0 : s - 18; $('#bStyle').dispatchEvent(new Event('change')); } };
    $('#mcFile').onchange = async (e) => { const f = e.target.files[0]; e.target.value = ''; if (!f) return; const c = new Uint8Array(await f.arrayBuffer()); if (!Board.cardOK(c)) return S.dialog('Cool Boarders 2 Remix', t('notCard'), [[t('ok'), true, true]]); setCard(c, f.name); };
    $('#mcNew').onclick = () => setCard(Board.newCard(), 'carte' + $('#bFmt').value, true);
    document.querySelectorAll('#btools .bt').forEach((b) => (b.onclick = () => { document.querySelectorAll('#btools .bt').forEach((x) => x.classList.remove('on')); b.classList.add('on'); tool = b.dataset.tool; }));
    const col = () => hex2($('#bColor').value), BASE = [245, 245, 245];
    // ---- painting (brush / fill / picker), on either face
    // tint: the chosen colour at the pixel's own brightness (the drawing stays readable); erase: back to the white base
    const tintOf = (i, c) => { const L = (0.3 * img[i] + 0.59 * img[i + 1] + 0.11 * img[i + 2]) / 160; return c.map((v) => Math.min(255, v * L)); };
    function dot(x, y, f) { const s = +$('#bSize').value, h = Math.floor((s - 1) / 2), c = col();
      for (let yy = y - h; yy < y - h + s; yy++) for (let xx = x - h; xx < x - h + s; xx++) if (xx >= 0 && yy >= 0 && xx < W && yy < FH) {
        const i = ((yy + f.k * FH) * W + xx) * 4; img.set([...(tool === 'erase' ? BASE : tool === 'tint' ? tintOf(i, c) : c), 255], i); } }
    let last = null;
    function line(x, y, f) { if (last) { const n = Math.max(Math.abs(x - last[0]), Math.abs(y - last[1])); for (let k = 1; k <= n; k++) dot(Math.round(last[0] + (x - last[0]) * k / n), Math.round(last[1] + (y - last[1]) * k / n), f); } else dot(x, y, f); last = [x, y]; }
    function fill(x, y, f) { const c = col(), o = f.k * FH * W, tol = +$('#bTol').value, src = img.slice(), i0 = (o + y * W + x) * 4, seen = new Uint8Array(W * FH), st = [y * W + x];
      const near = (i) => { const a = (o + i) * 4; return Math.abs(src[a] - src[i0]) + Math.abs(src[a + 1] - src[i0 + 1]) + Math.abs(src[a + 2] - src[i0 + 2]) <= tol; };
      while (st.length) { const i = st.pop(); if (seen[i]) continue; seen[i] = 1; if (!near(i)) continue; img.set([...(tool === 'tint' ? tintOf((o + i) * 4, c) : c), 255], (o + i) * 4); const X = i % W, Y = (i / W) | 0;
        if (X > 0) st.push(i - 1); if (X < W - 1) st.push(i + 1); if (Y > 0) st.push(i - W); if (Y < FH - 1) st.push(i + W); } }
    // ---- placing an imported image: drag = move, wheel or two fingers = zoom / rotate
    const ptrs = new Map(); let gest = null, painting = null;
    const texel = (e, f) => { const r = f.cv.getBoundingClientRect(); return [Math.max(0, Math.min(W - 1, Math.floor((e.clientX - r.left) / r.width * W))), Math.max(0, Math.min(FH - 1, Math.floor((e.clientY - r.top) / r.height * FH)))]; };
    const unit = (f) => { const r = f.cv.getBoundingClientRect(); return [FW / r.width, FH / r.height]; };
    function syncSliders() { $('#bZoom').value = Math.round(P.z * 100); $('#bRot').value = Math.round(P.a * 180 / Math.PI); }
    function startGesture() { const p = [...ptrs.values()]; gest = p.length === 2 ? { d: Math.hypot(p[1].x - p[0].x, p[1].y - p[0].y), ang: Math.atan2(p[1].y - p[0].y, p[1].x - p[0].x), z: P.z, a: P.a } : null; }
    for (const f of faces) {
      f.cv.onpointerdown = (e) => {
        if (P) { if (P.face !== f.k) return; f.cv.setPointerCapture(e.pointerId); ptrs.set(e.pointerId, { x: e.clientX, y: e.clientY }); startGesture(); return; }
        const [x, y] = texel(e, f);
        if (tool === 'pick') { const i = ((y + f.k * FH) * W + x) * 4; $('#bColor').value = '#' + [img[i], img[i + 1], img[i + 2]].map((v) => v.toString(16).padStart(2, '0')).join(''); return; }
        hist.push(img.slice()); if (hist.length > 40) hist.shift();
        if (tool === 'fill' || (tool === 'tint' && e.shiftKey)) { fill(x, y, f); draw(); return; }
        painting = f; last = null; f.cv.setPointerCapture(e.pointerId); line(x, y, f); draw();
      };
      f.cv.onpointermove = (e) => {
        if (painting === f) { const [x, y] = texel(e, f); line(x, y, f); draw(); return; }
        if (!P || P.face !== f.k || !ptrs.has(e.pointerId)) return;
        const prev = ptrs.get(e.pointerId); ptrs.set(e.pointerId, { x: e.clientX, y: e.clientY });
        if (ptrs.size === 1) { const [ux, uy] = unit(f); P.ux += (e.clientX - prev.x) * ux; P.uy += (e.clientY - prev.y) * uy; }
        else if (gest) { const p = [...ptrs.values()]; const d = Math.hypot(p[1].x - p[0].x, p[1].y - p[0].y), ang = Math.atan2(p[1].y - p[0].y, p[1].x - p[0].x);
          P.z = Math.max(-3, Math.min(3, gest.z + Math.log2(d / gest.d))); P.a = gest.a + ang - gest.ang; syncSliders(); }
        draw();
      };
      f.cv.onpointerup = f.cv.onpointercancel = (e) => { painting = null; last = null; ptrs.delete(e.pointerId); if (P) startGesture(); };
      f.cv.onwheel = (e) => { if (!P || P.face !== f.k) return; e.preventDefault();
        if (e.shiftKey) P.a += (e.deltaY > 0 ? 5 : -5) * Math.PI / 180; else P.z = Math.max(-3, Math.min(3, P.z + (e.deltaY > 0 ? -0.08 : 0.08)));
        syncSliders(); draw(); };
      const input = f.el.querySelector('input[type=file]');
      input.onchange = (e) => { const file = e.target.files[0]; e.target.value = ''; importImage(file, f.k); };
      f.wrap.ondragover = (e) => { e.preventDefault(); f.wrap.classList.add('hov'); };
      f.wrap.ondragleave = () => f.wrap.classList.remove('hov');
      f.wrap.ondrop = (e) => { e.preventDefault(); e.stopPropagation(); f.wrap.classList.remove('hov'); importImage(e.dataTransfer.files[0], f.k); };
    }
    function fit(cover) { const m = cover ? Math.max : Math.min; P.s0 = m(FW / P.im.width, FH / P.im.height); P.z = 0; P.a = 0; P.ux = FW / 2; P.uy = FH / 2; syncSliders(); draw(); }
    async function importImage(file, k) {
      if (!file || !/^image\//.test(file.type)) return;
      const im = await loadImg(URL.createObjectURL(file)), bg = corner(im);
      $('#bKey').value = bg || '#ffffff'; $('#bKeyOn').checked = !!bg && !/png|gif|webp/i.test(file.type);
      P = { face: k, src: im, im: keyed(im, $('#bKeyOn').checked ? $('#bKey').value : null, +$('#bKeyTol').value), ux: FW / 2, uy: FH / 2, s0: 1, z: 0, a: 0, flip: false }; fit(true);
      $('#bPlace').hidden = false;
    }
    function endPlace(keep) {
      if (!P) return;
      if (keep) { hist.push(img.slice()); if (hist.length > 40) hist.shift(); img.set(composite(faces[P.face]).getContext('2d').getImageData(0, 0, W, FH).data, P.face * FH * W * 4); }
      P = null; ptrs.clear(); gest = null; $('#bPlace').hidden = true; draw();
    }
    $('#bZoom').oninput = (e) => { if (P) { P.z = e.target.value / 100; draw(); } };
    $('#bRot').oninput = (e) => { if (P) { P.a = e.target.value * Math.PI / 180; draw(); } };
    $('#bCover').onclick = () => P && fit(true);
    $('#bContain').onclick = () => P && fit(false);
    $('#bFlip').onclick = () => { if (P) { P.flip = !P.flip; draw(); } };
    for (const id of ['#bKeyOn', '#bKey', '#bKeyTol']) $(id).oninput = () => { if (P) { P.im = keyed(P.src, $('#bKeyOn').checked ? $('#bKey').value : null, +$('#bKeyTol').value); draw(); } };
    $('#bPlaceOk').onclick = () => endPlace(true);
    $('#bPlaceCancel').onclick = () => endPlace(false);
    document.addEventListener('keydown', (e) => { if (!P) return; if (e.key === 'Enter') endPlace(true); else if (e.key === 'Escape') endPlace(false); });
    $('#bUndo').onclick = () => { if (P) return endPlace(false); if (hist.length) { img = hist.pop(); draw(); } };
    $('#bClear').onclick = () => { endPlace(false); hist.push(img.slice()); fillAll(col()); draw(); };
    // ready-made examples, drawn on the spot (top = rows 0-31, bottom = rows 32-63, nose on the left)
    const EX = {
      // the Remix's own: night peak with its ski track; the logo on the bottom (Bungee, free font of the site)
      peak(x) {
        let g = x.createLinearGradient(0, 0, 0, 32); g.addColorStop(0, '#071222'); g.addColorStop(1, '#1f4f86'); x.fillStyle = g; x.fillRect(0, 0, W, 32);
        x.fillStyle = '#fff'; for (const [a, b] of [[8, 4], [20, 10], [33, 3], [95, 5], [108, 12], [120, 4], [70, 3], [44, 9]]) x.fillRect(a, b, 1, 1);
        x.fillStyle = '#fdf3c8'; x.beginPath(); x.arc(112, 8, 4, 0, 7); x.fill(); x.fillStyle = '#0b1b33'; x.beginPath(); x.arc(114, 7, 3.4, 0, 7); x.fill();
        x.fillStyle = '#3d6a9c'; x.beginPath(); x.moveTo(0, 32); x.lineTo(0, 22); x.lineTo(14, 14); x.lineTo(26, 20); x.lineTo(40, 11); x.lineTo(58, 22); x.lineTo(76, 13); x.lineTo(92, 21); x.lineTo(106, 15); x.lineTo(128, 24); x.lineTo(128, 32); x.fill();
        x.fillStyle = '#e8f4ff'; x.beginPath(); x.moveTo(30, 32); x.lineTo(58, 5); x.lineTo(66, 12); x.lineTo(74, 7); x.lineTo(104, 32); x.fill();
        x.fillStyle = '#9db8d4'; x.beginPath(); x.moveTo(58, 5); x.lineTo(62, 18); x.lineTo(56, 32); x.lineTo(44, 32); x.fill(); x.beginPath(); x.moveTo(74, 7); x.lineTo(80, 20); x.lineTo(76, 32); x.lineTo(68, 32); x.fill();
        x.strokeStyle = '#ff7a1a'; x.lineWidth = 1.5; x.beginPath(); x.moveTo(58, 6); x.bezierCurveTo(70, 14, 50, 20, 64, 26); x.bezierCurveTo(70, 29, 66, 31, 62, 32); x.stroke();
        g = x.createLinearGradient(0, 32, 0, 64); g.addColorStop(0, '#0e223d'); g.addColorStop(1, '#060f1d'); x.fillStyle = g; x.fillRect(0, 32, W, 32);
        for (let i = -40; i < W + 40; i += 14) { x.fillStyle = 'rgba(255,122,26,.18)'; x.beginPath(); x.moveTo(i, 32); x.lineTo(i + 6, 32); x.lineTo(i - 10, 64); x.lineTo(i - 16, 64); x.fill(); }
        x.textBaseline = 'alphabetic'; x.textAlign = 'left'; x.lineJoin = 'round';
        x.font = '22px Bungee,Impact,sans-serif'; const w1 = x.measureText('CB2').width; x.font = '13px Bungee,Impact,sans-serif'; const w2 = x.measureText('REMIX').width, l = (W - (w1 + 3 + w2)) / 2;
        x.font = '22px Bungee,Impact,sans-serif'; x.lineWidth = 3; x.strokeStyle = '#000'; x.strokeText('CB2', l, 57); x.fillStyle = '#e8f4ff'; x.fillText('CB2', l, 57);
        x.font = '13px Bungee,Impact,sans-serif'; x.save(); x.translate(l + w1 + 3, 57); x.transform(1, 0, -0.25, 1, 0, 0); x.strokeText('REMIX', 0, 0); x.fillStyle = '#ff7a1a'; x.fillText('REMIX', 0, 0); x.restore();
        x.fillStyle = '#ff7a1a'; x.fillRect(l + w1 + 3, 59, w2, 2);
      },
      xmas(x) {
        let g = x.createLinearGradient(0, 0, 0, 32); g.addColorStop(0, '#b3121f'); g.addColorStop(1, '#7a0a14'); x.fillStyle = g; x.fillRect(0, 0, W, 32);
        x.fillStyle = '#fff'; x.beginPath(); x.moveTo(0, 32); for (let i = 0; i <= W; i += 8) x.quadraticCurveTo(i + 4, 24 + (i % 16 ? 2 : -1), i + 8, 27); x.lineTo(W, 32); x.fill();
        for (const [cx2, cy, r] of [[14, 8, 3], [30, 18, 2], [100, 7, 2], [116, 16, 3], [88, 20, 1.5], [22, 22, 1.5]]) { x.strokeStyle = '#fff'; x.lineWidth = 1; for (let a = 0; a < 3; a++) { x.beginPath(); x.moveTo(cx2 - Math.cos(a) * r * 1.6, cy - Math.sin(a) * r * 1.6); x.lineTo(cx2 + Math.cos(a) * r * 1.6, cy + Math.sin(a) * r * 1.6); x.stroke(); } }
        x.fillStyle = '#1e7a3c'; x.beginPath(); x.moveTo(64, 2); x.lineTo(54, 14); x.lineTo(58, 14); x.lineTo(50, 24); x.lineTo(78, 24); x.lineTo(70, 14); x.lineTo(74, 14); x.closePath(); x.fill();
        x.fillStyle = '#6b3b1a'; x.fillRect(62, 24, 4, 3); x.fillStyle = '#ffd34d'; x.fillRect(63, 1, 2, 2);
        for (const [a, b, c] of [[60, 12, '#ffd34d'], [68, 18, '#fff'], [58, 20, '#ffd34d'], [70, 11, '#fff']]) { x.fillStyle = c; x.fillRect(a, b, 2, 2); }
        x.fillStyle = '#0f5a2b'; x.fillRect(0, 32, W, 32);
        for (let i = -32; i < W + 32; i += 10) { x.fillStyle = (i / 10) & 1 ? '#fff' : '#c8102e'; x.beginPath(); x.moveTo(i, 32); x.lineTo(i + 5, 32); x.lineTo(i - 3, 64); x.lineTo(i - 8, 64); x.fill(); }
        x.fillStyle = '#0f5a2b'; x.fillRect(16, 36, 96, 24);
        x.fillStyle = '#fff'; x.font = 'bold 13px system-ui,sans-serif'; x.textAlign = 'center'; x.textBaseline = 'middle'; x.fillText('HO HO HO', 64, 48);
      },
      // hot-rod flames from the nose: 4 tongues curled at the tip, red outlined in dark, orange then yellow inside
      flames(x) {
        for (const y0 of [0, 32]) { const g = x.createLinearGradient(0, y0, 0, y0 + 32); g.addColorStop(0, '#202020'); g.addColorStop(0.5, '#080808'); g.addColorStop(1, '#202020'); x.fillStyle = g; x.fillRect(0, y0, W, 32); }
        const T = [[5, 92, 4.6, -6], [12.5, 70, 4.8, 5], [19.5, 110, 5, -5], [27, 80, 4.6, 6]];   // centre, length, half thickness, curl
        const path = (y0, s, ts, base, flip) => { x.beginPath(); x.rect(-2, y0, base + 2, 32);
          for (const [yc0, len0, th0, c0] of T) { const yc = y0 + (flip ? 32 - yc0 : yc0), len = len0 * s, th = th0 * ts, c = (flip ? -c0 : c0) * ts;
            x.moveTo(base - 2, yc - th); x.bezierCurveTo(len * 0.5, yc - th * 1.15, len * 0.82, yc - th * 0.9 + c * 0.2, len, yc + c);
            x.bezierCurveTo(len * 0.86, yc + c * 0.15, len * 0.8, yc + th * 0.4, len * 0.62, yc + th * 0.75); x.bezierCurveTo(len * 0.4, yc + th * 1.1, base, yc + th * 1.1, base - 2, yc + th); x.closePath(); } };
        for (const [y0, flip] of [[0, false], [32, true]]) { x.save(); x.beginPath(); x.rect(0, y0, W, 32); x.clip();
          x.fillStyle = '#e81600'; path(y0, 1, 1, 20, flip); x.lineWidth = 2.2; x.lineJoin = 'round'; x.strokeStyle = '#300600'; x.stroke(); x.fill();
          x.fillStyle = '#ff7400'; path(y0, 0.8, 0.62, 12, flip); x.fill(); x.fillStyle = '#ffd21a'; path(y0, 0.56, 0.34, 6, flip); x.fill(); x.restore(); }
      },
    };
    // ready-made examples, drawn on the spot -> RGBA 128 x 64
    const exRGBA = (k) => { const c = document.createElement('canvas'); c.width = W; c.height = H; const x = c.getContext('2d'); EX[k](x); return new Uint8ClampedArray(x.getImageData(0, 0, W, H).data); };
    // board for the PC port (customboards/ next to cb2native.exe): 128 x 64 PNG as drawn, name and style in tEXt chunks
    function pngText(png, kv) {
      const crc = (u8) => { let c = ~0; for (const x of u8) { c ^= x; for (let k = 0; k < 8; k++) c = (c >>> 1) ^ (0xedb88320 & -(c & 1)); } return ~c >>> 0; };
      const latin1 = (str) => Uint8Array.from([...str].map((ch) => (ch.charCodeAt(0) < 256 ? ch.charCodeAt(0) : 63)));
      const chunks = Object.entries(kv).map(([k, v]) => { const d = new Uint8Array([...latin1(k), 0, ...latin1(v)]), c = new Uint8Array(12 + d.length), dv = new DataView(c.buffer);
        dv.setUint32(0, d.length); c.set([116, 69, 88, 116], 4); c.set(d, 8); dv.setUint32(8 + d.length, crc(c.subarray(4, 8 + d.length))); return c; });
      const at = 33, out = new Uint8Array(png.length + chunks.reduce((n, c) => n + c.length, 0));   // after the signature and IHDR
      out.set(png.subarray(0, at)); let o = at; for (const c of chunks) { out.set(c, o); o += c.length; } out.set(png.subarray(at), o);
      return out;
    }
    async function savePC() {
      endPlace(true);
      const c = document.createElement('canvas'); c.width = W; c.height = H; c.getContext('2d').putImageData(new ImageData(img.slice(), W, H), 0, 0);
      const name = $('#bName').value.trim() || t('bNameDef'), style = Board.STYLES[+$('#bStyle').value] || Board.STYLES[0], type = 'Type-' + (+$('#bType').value + 1);
      const png = new Uint8Array(await (await new Promise((r) => c.toBlob(r, 'image/png'))).arrayBuffer());
      const file = src && src.name === name && /\.png$/i.test(src.file) ? src.file : name.replace(/[^\w\- ]+/g, '_') + '.cb2board.png';   // reopened from the folder: same file
      const kv = { cb2name: name, cb2style: style, cb2type: type }; if ($('#bSlot').value !== '') kv.cb2slot = String(+$('#bSlot').value);   // cb2slot: the port lays it on that place
      const r = await S.out(new Blob([pngText(png, kv)], { type: 'image/png' }), file, 'customboards');
      if (r.how === 'cancel') return;
      src = { file, name };
      $('#bPCInfo').textContent = r.how === 'game' ? t('gSaved', file, 'customboards') : t('pcBoardSaved', file) + (r.err ? ' (' + r.err + ')' : '');
      return r;
    }
    $('#bExport').onclick = () => { const c = document.createElement('canvas'); c.width = W; c.height = H; c.getContext('2d').putImageData(new ImageData(img, W, H), 0, 0); c.toBlob((b) => dl(b, 'planche.png')); };
    // PlayStation: the board written into a memory card (the one opened, or a blank one), downloaded; never into the game's folder
    $('#bSave').onclick = () => {
      endPlace(true);
      try {
        if (!card) { card = Board.newCard(); cardName = 'cb2_' + t('board').toLowerCase() + $('#bFmt').value; }
        const own = !header && !cardHeader, f = Board.encode(img, +$('#bStyle').value, +$('#bType').value, header || cardHeader || Board.ownHeader()); const c = Board.writeFile(card, Board.NAMES[region], f); setCard(c, cardName);
        dl(new Blob([c]), cardName); $('#mcInfo').textContent = t('boardWritten', cardName) + (own ? ' ' + t('bOwnHeader') : ''); }
      catch (e) { S.dialog('Cool Boarders 2 Remix', e.message, [[t('ok'), true, true]]); }
    };
    $('#bFmt').onchange = (e) => { if (card && /^cb2_|^carte\./.test(cardName)) cardName = cardName.replace(/\.(srm|mcd)$/i, e.target.value); };
    if (document.fonts) document.fonts.load('22px Bungee').then(showOrig, () => {});   // the examples' logo font
    regUI(); draw();
    return { init, redraw: draw, lang: () => { showOrig(); palette(); }, setCard, load, blank, importImage, png: pngText, savePC, exRGBA, EX: Object.keys(EX), fitFaces,
      place, unplace, placedList, get editor() { return editor; },
      get origs() { return origs; }, get cpu() { return cpu; }, get baseIdx() { return baseIdx; }, get card() { return card; }, get cardName() { return cardName; }, get rgba() { return img; }, get ver() { return ver; } };
  })();

  // ---------- patch panel (Remix)
  // ---------- soundtrack of the USA version (the player's own CD): European BGM n -> USA track (menus identical,
  // the rest one track later from BGM 13: see docs/pal_vs_usa.md of cb2-decomp)
  const US_MUSIC = {}; for (let k = 2; k <= 20; k++) US_MUSIC[k] = k <= 12 ? k : k + 1;
  function discState() {
    const p = $('#discstate'); if (!S.disc) return;
    p.className = 'pill ' + (S.state === 'other' ? 'warn' : 'ok');
    p.textContent = S.cfgOnDisc ? t('stRemixCfg', S.cfgOnDisc) : { original: t('stOriginal'), remix: t('stRemix'), 'original-us': t('stOriginalUS'), 'remix-us': t('stRemixUS') }[S.state] || t('stOther');
    $('.usmus').hidden = /us$/.test(S.state);
    const us = /us$/.test(S.state); $('#modList').hidden = us; $('.cfg').hidden = us; $('#usNote').hidden = !us; $('#usNote').textContent = t('patchNeedUS');
    $('#skinList').parentElement && ($('#skinList').hidden = us);
  }
  function patchState() {
    const isUS = S.state === 'original-us', wantUS = $('#usMus').checked && !isUS;
    $('#patchGo').disabled = !S.disc || S.patching || !(S.state === 'original' || isUS) || (wantUS && !S.us);
    if (S.patching || S.patchedName) return;
    $('#patchStatus').textContent = !S.disc ? '' : S.cfgOnDisc ? t('patchAlreadyCfg', S.cfgOnDisc) : S.state === 'remix' || S.state === 'remix-us' ? t('patchAlready') : S.state === 'other' ? t('patchSource') : '';
  }
  // ---------- mods, configuration code, ready-to-wear outfits
  const MODS = Seed.IDS.filter((m) => m !== 'lift' && m !== 'sign'), PRESETS = { all: MODS, earn: MODS.filter((m) => m !== 'unlock' && m !== 'special'), none: [] };
  S.cfg = { mods: MODS.filter((m) => m !== 'unlock'), usMusic: false, skins: [] }; S.skinIdx = [];   // 'Tout débloqué' off by default
  async function modsPkg() {
    if (!_P.mods) { const b = Uint8Array.from(atob(window.REMIX_MODS.pkg), (c) => c.charCodeAt(0));
      _P.mods = JSON.parse(await new Response(new Blob([b]).stream().pipeThrough(new DecompressionStream('gzip'))).text()); }
    return _P.mods;
  }
  function renderMods() {
    const box = $('#modList'); box.innerHTML = '';
    for (const id of MODS) {
      const [name, desc] = t('mods')[id], l = document.createElement('label'); l.className = 'mod' + (S.cfg.mods.includes(id) ? ' on' : '');
      l.innerHTML = '<input type="checkbox" class="sw"><div><b></b><p></p></div><img alt="" loading="lazy" hidden>';
      const cb = l.firstChild; cb.checked = S.cfg.mods.includes(id); cb.onchange = () => { S.cfg.mods = MODS.filter((m) => m === id ? cb.checked : S.cfg.mods.includes(m)); cfgChanged(); };
      l.querySelector('b').textContent = name; l.querySelector('p').textContent = desc;
      const im = l.querySelector('img'); im.onload = () => (im.hidden = false); im.src = 'screens/mod_' + id + '.png'; im.alt = name;
      im.onclick = (e) => { e.preventDefault(); im.classList.toggle('big'); };
      box.appendChild(l);
    }
    const sk = $('#skinList'); sk.innerHTML = '';
    if (!S.skinIdx.length) { sk.innerHTML = '<span class="mut"></span>'; sk.firstChild.textContent = t('skinsNone'); }
    const en = I18N.lang === 'en', groups = {};
    S.skinIdx.forEach((k, i) => (groups[k.rider] = groups[k.rider] || []).push([k, i]));
    for (const [rid, items] of Object.entries(groups)) {
      const g = document.createElement('div'); g.className = 'skgrp'; const h = document.createElement('b'); h.textContent = (RIDERS.find((r) => r.id === rid) || { name: rid }).name; g.appendChild(h);
      for (const [k, i] of items) { const l = document.createElement('label'); l.className = S.cfg.skins.includes(i) ? 'on' : '';
        l.innerHTML = '<input type="checkbox" class="sw"><span><b></b><br><small></small></span>'; const cb = l.firstChild; cb.checked = S.cfg.skins.includes(i);
        cb.onchange = () => { S.cfg.skins = S.skinIdx.map((_, n) => n).filter((n) => n === i ? cb.checked : S.cfg.skins.includes(n)); cfgChanged(); };
        l.querySelector('b').textContent = ((en && k.name_en) || k.name) + (k.author ? t('by', k.author) : '');
        l.querySelector('small').textContent = t('replacesLbl') + ' : ' + ((en && k.replaces_en) || k.replaces); g.appendChild(l); }
      sk.appendChild(g);
    }
    $('#usMus').checked = S.cfg.usMusic; $('#musEU').checked = !S.cfg.usMusic;
    $('#cfgOut').textContent = Seed.encode(S.cfg); $('#cfgSum').textContent = t('summary', S.cfg.mods.length, MODS.length);
    document.querySelectorAll('.presets button').forEach((b) => b.classList.toggle('on', PRESETS[b.dataset.preset].join() === S.cfg.mods.join()));
  }
  function cfgChanged() { renderMods(); try { history.replaceState(null, '', '#' + Seed.encode(S.cfg)); localStorage.setItem('cb2cfg', Seed.encode(S.cfg)); } catch (e) {} patchState(); }
  function loadCode(code, quiet) { const c = Seed.decode(code); if (!c) { if (!quiet) $('#cfgMsg').textContent = t('cfgBad'); return false; }
    c.skins = c.skins.filter((i) => i < Math.max(S.skinIdx.length, 64)); S.cfg = c; cfgChanged(); if (!quiet) $('#cfgMsg').textContent = t('cfgLoaded', Seed.encode(c)); return true; }
  document.querySelectorAll('.presets button').forEach((b) => (b.onclick = () => { S.cfg.mods = [...PRESETS[b.dataset.preset]]; cfgChanged(); }));
  $('#cfgLoad').onclick = () => loadCode($('#cfgIn').value);
  $('#cfgIn').onkeydown = (e) => { if (e.key === 'Enter') loadCode($('#cfgIn').value); };
  const copy = async (x) => { try { await navigator.clipboard.writeText(x); $('#cfgMsg').textContent = t('cfgCopied'); } catch (e) { $('#cfgMsg').textContent = x; } };
  $('#cfgCopy').onclick = () => copy(Seed.encode(S.cfg));
  $('#cfgLink').onclick = () => copy(location.href.split('#')[0] + '#' + Seed.encode(S.cfg));
  $('#musEU').onchange = $('#usMus').onchange = () => { S.cfg.usMusic = $('#usMus').checked; cfgChanged(); };
  (async () => {
    try { S.skinIdx = await (await fetch('skins/index.json')).json(); } catch (e) { S.skinIdx = []; }
    let start = /^CB2-/i.test(location.hash.slice(1)) ? location.hash.slice(1) : '';   // other anchors are screens (wizard.js) try { start = start || localStorage.getItem('cb2cfg') || ''; } catch (e) {}
    if (!start || !loadCode(start, true)) renderMods();
  })();
  // the game as configured: mods + outfits (+ the Workshop's own edits) -> sector map, ready for d.build / composeSoundtrack
  async function configuredSectors(d, { mods, skins, slots = [] }, L) {
    let sec = {}, loc = S.loc, chr0 = S.chr, crew = S.crewLoc;
    const crewOff = () => { const n = [...new Set(slots.filter((x) => x.s.crew).map((x) => x.r.name))]; return n.length ? new Error(t('crewNeed', n.join(', '))) : null; };
    if (!(mods ? mods.includes('crew') : crew) && crewOff()) throw crewOff();   // Jicchi, Nick, Kelly: only in a Remix with crew
    const user = async (l) => (sec[l] ? (sec[l] instanceof Uint8Array ? sec[l] : sec[l].data) : d.user(l));
    const putFile = async (lba, bytes) => { for (let k = 0; k < Math.ceil(bytes.length / 2048); k++) { const u = (await user(lba + k)).slice(); u.set(bytes.subarray(k * 2048, Math.min(bytes.length, (k + 1) * 2048)));
      sec[lba + k] = sec[lba + k] && !(sec[lba + k] instanceof Uint8Array) ? { sub: sec[lba + k].sub, data: u } : u; } };
    const readF = async (p) => { const e = d.files[p], out = new Uint8Array(Math.ceil(e.size / 2048) * 2048); for (let k = 0; k < out.length / 2048; k++) out.set(await user(e.lba + k), k * 2048); return out.subarray(0, e.size); };
    if (mods) { L(t('patchApplying')); sec = await d.applyMods(await modsPkg(), mods, L); const exe = await readF('/SCES_009.92'); loc = remixLoc(exe); crew = crewLoc(exe); if (S.chr) chr0 = await readF('/TITLE/CHR.DAT'); }
    for (const i of skins || []) { const k = S.skinIdx[i]; if (!k) continue; L(t('skinApplying', k.name)); await applySkin(await (await fetch('skins/' + k.file)).json()); slots.push(S.cur); }
    slots = [...new Set(slots)];
    if (!crew && crewOff()) throw crewOff();
    await placeLaid(d, sec, L);
    for (const x of slots) {
      const nf = CB2.fromRGBA(x.f, x.m.pm, composite(x), (() => { const ch = new Uint8Array(TW * TH); for (let i = 0; i < TW * TH; i++) ch[i] = x.over[i * 4 + 3] ? 1 : 0; return ch; })());
      const bytes = CB2.writeFBD(nf); await putFile(x.s.crew ? crew[x.s.crew[0]].tex[x.s.crew[1]].lba : d.files[x.s.file].lba, bytes); L('✓ ' + x.r.name + ' — ' + slotLabel(x.s));
      if (x.s.enemy && loc) { const e = loc[x.s.enemy]; const raw = new Uint8Array(Math.ceil(e.size / 2048) * 2048); for (let k = 0; k < raw.length / 2048; k++) raw.set(await user(e.lba + k), k * 2048);
        await putFile(e.lba, CB2.patchEnemy(raw.subarray(0, e.size), bytes)); L(t('compTex')); }
    }
    if (S.chr) {
      const chr = chr0.slice(); let touched = false; const dirty = slots.filter((y) => menuSlot(y));
      for (let r = 0; r < 4; r++) {
        const mine = dirty.filter((y) => menuSlot(y).r === r); if (!mine.length) continue;
        const js = [...new Set(mine.map((y) => menuSlot(y).j))], ps = [...new Set(mine.map((y) => menuSlot(y).p))];
        for (const j of js) { const tx = menuTextures(r, j, 0, mine.filter((y) => menuSlot(y).j === j)); MenuSkin.writeTIM(chr, S.menu[r].up[j], tx.up, Board.quant); }
        for (const p of ps) { const tx = menuTextures(r, 0, p, mine.filter((y) => menuSlot(y).p === p)); MenuSkin.writeTIM(chr, S.menu[r].lo[p], tx.lo, Board.quant); }
        touched = true;
      }
      if (touched) { await putFile(d.files['/TITLE/CHR.DAT'].lba, chr); L(t('menuTex')); }
    }
    return sec;
  }
  // our boards on the game's places (Board Editor, « Dans le jeu »): BOARD.DAT (races), then the menus' video memory
  // picture (MAIN_SEL.FBD), over the sectors already changed (sec: lba -> 2048 bytes or { sub, data }, changed in place)
  async function placeLaid(d, sec, L) {
    const laid = BD.placedList(); if (!laid.length || !d.files['/DATA/CHR/BOARD.DAT']) return;
    const user = async (l) => (sec[l] ? (sec[l] instanceof Uint8Array ? sec[l] : sec[l].data) : d.user(l));
    const readF = async (p) => { const e = d.files[p], out = new Uint8Array(Math.ceil(e.size / 2048) * 2048); for (let k = 0; k < out.length / 2048; k++) out.set(await user(e.lba + k), k * 2048); return out.subarray(0, e.size); };
    const putFile = async (lba, bytes) => { for (let k = 0; k < Math.ceil(bytes.length / 2048); k++) { const u = (await user(lba + k)).slice(); u.set(bytes.subarray(k * 2048, Math.min(bytes.length, (k + 1) * 2048)));
      sec[lba + k] = sec[lba + k] && !(sec[lba + k] instanceof Uint8Array) ? { sub: sec[lba + k].sub, data: u } : u; } };
    const nd = Board.placeBoards(await readF('/DATA/CHR/BOARD.DAT'), laid); await putFile(d.files['/DATA/CHR/BOARD.DAT'].lba, nd);
    if (d.files['/TITLE/MAIN_SEL.FBD']) await putFile(d.files['/TITLE/MAIN_SEL.FBD'].lba, Board.placeMenu(await readF('/TITLE/MAIN_SEL.FBD'), nd, laid.map((x) => x.slot)));
    for (const x of laid) L('✓ ' + Board.slotName(x.slot) + ' : ' + (x.name || t('bNameDef')));
  }
  // the browser ran out of memory (phones, tablets: a 300 to 700 MB disc), or lost access to the file
  const lowMemory = (e) => e instanceof RangeError || /memory|allocation|array buffer|quota/i.test(String(e && e.message)) || (e && (e.name === 'NotReadableError' || e.name === 'QuotaExceededError'));
  $('#patchGo').onclick = async () => {
    const st = (x) => ($('#patchStatus').textContent = x); S.patching = true; S.patchedName = null; patchState();
    try {
      st(t('patchApplying')); const d = S.disc;
      const isUS = S.state === 'original-us', withUS = !isUS && S.cfg.usMusic && S.us, code = Seed.encode(S.cfg);
      let mods;
      if (isUS) { mods = await d.applyDelta(await remixPatch(true), (x) => st(t('patchApplying') + ' ' + x)); await placeLaid(d, mods, st); }
      else { mods = await configuredSectors(d, { mods: S.cfg.mods, skins: S.cfg.skins, slots: S.target === 'psx' ? Object.values(S.slots).filter((y) => y.dirty) : [] }, st); await d.markConfig(mods, code); }
      st(t('assembling'));
      const r = withUS ? await d.composeSoundtrack(S.us, mods, US_MUSIC, (x) => st(t('assembling') + ' ' + x)) : await d.build(mods, (x) => st(t('assembling') + ' ' + x));
      const blob = new Blob(r.parts.map((p) => (p instanceof Uint8Array ? p : (p.f ? S.usFile : S.file).slice(p.a, p.b))));
      const base = S.file.name.replace(/\.(chd|iso)$/i, '').replace(/ \(Remix[^)]*\)$/, ''), ext = d.kind === 'iso' ? '.iso' : '.chd';
      const name = d.kind === 'bin' ? S.file.name : base + (isUS ? ' (Remix US v' + window.REMIX_MODS.version + ')' + ext : ' (Remix v' + window.REMIX_MODS.version + ')' + ext);
      dl(blob, name); S.patchedName = name; st(t('patchDone', name) + (isUS ? '' : '\n' + t('cfgCode') + ' : ' + code));
      document.dispatchEvent(new CustomEvent('cb2:patched', { detail: { name, code: isUS ? null : code } }));
    } catch (e) { st(e.code === 'source' ? t('patchSource') : lowMemory(e) ? t('noMemory') : t('error', e.message)); console.error(e); }
    S.patching = false; $('#patchGo').disabled = false;
  };

  // ---------- falling snow in the hero (skipped with reduced motion)
  (() => {
    const cv = $('#snow'); if (!cv || matchMedia('(prefers-reduced-motion: reduce)').matches) return;
    const x = cv.getContext('2d'); let W = 0, H = 0, vis = true; const F = [];
    const size = () => { W = cv.width = cv.clientWidth; H = cv.height = cv.clientHeight; };
    size(); addEventListener('resize', size);
    for (let i = 0; i < 110; i++) F.push({ x: Math.random(), y: Math.random(), r: 0.6 + Math.random() * 2.2, s: 0.15 + Math.random() * 0.5, w: Math.random() * 6 });
    new IntersectionObserver((e) => (vis = e[0].isIntersecting)).observe(cv);
    const step = (ts) => {
      if (vis) { x.clearRect(0, 0, W, H); x.fillStyle = 'rgba(244,251,255,.8)';
        for (const f of F) { f.y += f.s / H * 2.2; f.x += Math.sin(ts / 1400 + f.w) * 0.0002; if (f.y > 1.02) { f.y = -0.02; f.x = Math.random(); }
          x.globalAlpha = 0.35 + f.r / 4; x.beginPath(); x.arc(f.x * W, f.y * H, f.r, 0, 7); x.fill(); } }
      requestAnimationFrame(step);
    };
    requestAnimationFrame(step);
  })();

  // ---------- language
  document.querySelectorAll('[data-lang]').forEach((b) => (b.onclick = () => I18N.set(b.dataset.lang)));
  I18N.onChange(() => {
    renderMods(); discState(); patchState();
    BD.redraw(); BD.lang();
    if (!S.cur) return;
    $('#title').textContent = slotTitle(); redraw();
  });
  I18N.apply();

  window.CB2App = { S, modsPkg, useDisc, setUS, renderMods, patchState, discState, cfgChanged, MODS, BD, applySkin, importTex, noDisc, dl, configuredSectors,
    selectSlot, getSlot, thumb, mannequinGeo, skinOver, copyFrom, blankSlot, applyOver, composite: () => composite(), saveSkin, slotLabel, openBuild: () => $('#btnBuild').onclick(), say };
})();
