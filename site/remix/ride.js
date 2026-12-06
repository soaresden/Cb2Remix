// CB2 Remix – Costume Editor: « En descente », the rider on his board going down a slope, in a small window of the 3D
// view, wearing the outfit being painted (the same picture as the pattern, S.texCanvas, sent again at each stroke).
// The rider is the race model read from the player's disc (app.js getModel, CB2.readPMD): its 12 pieces (head, torso,
// arms, forearms, thighs, shins, feet + board; the same for every rider but Snowman) get joints placed from their
// boxes, so the knees bend (two-bone IK, the feet stay on the board), the arms open along the board and the head looks
// down the slope; the board wears the Board Editor's current board (else the disc's first one). Snowman (on his pan,
// facing the way down) and the mannequin go down in one piece. Slope, fir trees, mountains, snow spray, tracks: drawn here, no data of the game.
// Its own small renderer, 30 images a second at most and nothing while it is hidden: the painting never waits for it.
(() => {
  const App = window.CB2App, S = App.S, t = I18N.t, { TW, TH } = CB2;
  const $ = (s) => document.querySelector(s);
  const mk = (tag, cls, txt) => { const e = document.createElement(tag); if (cls) e.className = cls; if (txt != null) e.textContent = txt; return e; };
  const H = 1966, SLOPE = 0.27, SPEED = 8200;          // rider's height (as raceGroup), slope (rad), speed (units / s)
  const P = { on: true, big: false, cam: 0 };
  try { Object.assign(P, JSON.parse(localStorage.getItem('cb2ride') || '{}')); P.big = false; } catch (e) {}
  const keep = () => { try { localStorage.setItem('cb2ride', JSON.stringify({ on: P.on, cam: P.cam })); } catch (e) {} };

  // ---------- the window: its canvas, a bar (title, camera, enlarge, hide), and a pill to bring it back
  const box = mk('div', 'ride'), cv = mk('canvas'), bar = mk('div', 'rbar'), lab = mk('span', 'rlab'), bCam = mk('button'), bBig = mk('button'), bX = mk('button', null, '✕'), pill = mk('button', 'ridepill');
  for (const b of [bCam, bBig, bX, pill]) b.type = 'button';
  box.id = 'ride'; bar.append(lab, bCam, bBig, bX); box.append(cv, bar); $('#view').append(box, pill);
  function ui() {
    box.hidden = !P.on; pill.hidden = P.on; box.classList.toggle('big', P.big); S.rideFull = P.on && P.big;
    lab.textContent = t('rideTitle'); bCam.textContent = '🎥 ' + t('rideCam')[P.cam]; bCam.title = cv.title = t('rideCamTip');
    bBig.textContent = P.big ? '⤡' : '⤢'; bBig.title = t(P.big ? 'rideSmall' : 'rideBig'); bX.title = t('rideClose'); pill.textContent = '▶ ' + t('rideTitle');
  }
  const nextCam = () => { P.cam = (P.cam + 1) % 3; keep(); ui(); };
  cv.onclick = bCam.onclick = nextCam;
  bBig.onclick = () => { P.big = !P.big; ui(); };
  bX.onclick = () => { P.on = false; P.big = false; keep(); ui(); };
  pill.onclick = () => { P.on = true; keep(); ui(); };
  I18N.onChange(ui); ui();

  // ---------- the scene (built once, at the first image shown)
  let R = null, scene, cam, world, carve, edge, trick, body, rideTex, boardTex, boardCv, trees, treeAt, track, spray, shadow, model = null, rig = null, boardSrc = null;
  const V3 = (x, y, z) => new THREE.Vector3(x, y, z);
  let seed = 7; const rnd = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
  const canvasTex = (w, h, draw) => { const c = mk('canvas'); c.width = w; c.height = h; draw(c.getContext('2d'), w, h); return new THREE.CanvasTexture(c); };
  // vertex colours of a geometry: c(y, normal) -> [r, g, b], lit from the front, above
  const LIGHT = V3(-0.55, 0.75, 0.35).normalize();
  function colored(g, c) {
    g = g.toNonIndexed(); g.computeVertexNormals();
    const p = g.attributes.position.array, n = g.attributes.normal.array, col = [];
    for (let i = 0; i < p.length; i += 3) { const l = 0.72 + 0.28 * Math.max(0, n[i] * LIGHT.x + n[i + 1] * LIGHT.y + n[i + 2] * LIGHT.z), k = c(p[i + 1], i); col.push(k[0] * l, k[1] * l, k[2] * l); }
    g.setAttribute('color', new THREE.Float32BufferAttribute(col, 3)); return g;
  }
  const merge = (list) => {   // non-indexed geometries with position + color -> one
    const pos = [], col = []; for (const g of list) { pos.push(...g.attributes.position.array); col.push(...g.attributes.color.array); }
    const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); g.setAttribute('color', new THREE.Float32BufferAttribute(col, 3)); return g;
  };
  const hex = (h) => [((h >> 16) & 255) / 255, ((h >> 8) & 255) / 255, (h & 255) / 255];
  const mixc = (a, b, k) => a.map((v, i) => v + (b[i] - v) * k);

  function init() {
    R = new THREE.WebGLRenderer({ canvas: cv, antialias: true }); R.setPixelRatio(Math.min(devicePixelRatio, 1.5));
    scene = new THREE.Scene();
    scene.background = canvasTex(4, 256, (x, w, h) => { const g = x.createLinearGradient(0, 0, 0, h); g.addColorStop(0, '#2c5f9e'); g.addColorStop(0.55, '#8ab8e2'); g.addColorStop(1, '#dce9f5'); x.fillStyle = g; x.fillRect(0, 0, w, h); });
    scene.fog = new THREE.Fog(0xdce9f5, 16000, 72000);
    cam = new THREE.PerspectiveCamera(38, 4 / 3, 60, 260000);
    // far mountains around (not on the slope: they stay put), snow on their tops
    const mts = [];
    for (let k = 0; k < 11; k++) {
      const a = k / 11 * Math.PI * 2 + rnd() * 0.3, r = 120000 + rnd() * 30000, hgt = 26000 + rnd() * 26000, g = new THREE.ConeGeometry(28000 + rnd() * 22000, hgt, 7, 1);
      g.translate(Math.sin(a) * r, hgt / 2 - 22000, Math.cos(a) * r);
      const top = -22000 + hgt;
      mts.push(colored(g, (y) => mixc(hex(0x8aa6c8), hex(0xf4f8ff), Math.max(0, Math.min(1, (y - top + hgt * 0.42) / (hgt * 0.3))))));
    }
    scene.add(new THREE.Mesh(merge(mts), new THREE.MeshBasicMaterial({ vertexColors: true, fog: false })));
    // the slope: the world group is tilted, downhill = +z; the rider stays at z = 0, the world goes by
    world = new THREE.Group(); world.rotation.x = SLOPE; scene.add(world);
    const snow = canvasTex(256, 256, (x) => {
      x.fillStyle = '#eef4fb'; x.fillRect(0, 0, 256, 256);
      for (let i = 0; i < 2600; i++) { x.fillStyle = `rgba(${150 + rnd() * 40 | 0},${182 + rnd() * 40 | 0},${215 + rnd() * 30 | 0},${0.08 + rnd() * 0.2})`; x.fillRect(rnd() * 256, rnd() * 256, 1 + rnd() * 3, 1 + rnd() * 2); }
      for (let k = 0; k < 3; k++) { x.strokeStyle = 'rgba(170,196,226,.2)'; x.lineWidth = 2 + rnd() * 2; const x0 = rnd() * 256, a = 10 + rnd() * 22; x.beginPath();
        for (let y = -8; y <= 264; y += 8) x.lineTo(x0 + a * Math.sin(y / 256 * Math.PI * 2 * (1 + (k % 2))), y); x.stroke(); }
    });
    snow.wrapS = snow.wrapT = THREE.RepeatWrapping; snow.repeat.set(26, 30); snow.anisotropy = R.capabilities.getMaxAnisotropy();
    const slope = new THREE.Mesh(new THREE.PlaneGeometry(130000, 150000), new THREE.MeshBasicMaterial({ map: snow }));
    slope.rotation.x = -Math.PI / 2; slope.position.z = 20000; world.add(slope); world.userData.snow = snow;
    // fir trees: a trunk, three cones, their tips white; standing upright (against the slope's tilt)
    const brown = hex(0x5a4030), green = hex(0x1f5a3c), white = hex(0xf2f7fc), parts = [colored(new THREE.CylinderGeometry(70, 95, 520, 6).translate(0, 260, 0), () => brown)];
    [[950, 1500, 1200], [740, 1300, 1900], [500, 1100, 2550]].forEach(([r, h, y]) => { const g = new THREE.ConeGeometry(r, h, 8).translate(0, y, 0); parts.push(colored(g, (yy) => mixc(green, white, Math.max(0, (yy - (y + h * 0.18)) / (h * 0.32))))); });
    trees = new THREE.InstancedMesh(merge(parts), new THREE.MeshBasicMaterial({ vertexColors: true }), 64); world.add(trees);
    treeAt = []; for (let i = 0; i < 64; i++) treeAt.push(newTree(-60000 + rnd() * 92000));
    // the board's track in the snow, a ribbon behind it
    track = { pts: [], mesh: new THREE.Mesh(new THREE.BufferGeometry(), new THREE.MeshBasicMaterial({ color: 0xb9cde4, transparent: true, opacity: 0.75, depthWrite: false })) };
    track.mesh.geometry.setAttribute('position', new THREE.Float32BufferAttribute(new Float32Array(120 * 6 * 3), 3)); track.mesh.frustumCulled = false; world.add(track.mesh);
    // its shadow
    shadow = new THREE.Group(); const sh = new THREE.Mesh(new THREE.CircleGeometry(1, 28), new THREE.MeshBasicMaterial({ color: 0x3d5a7c, transparent: true, opacity: 0.25, depthWrite: false }));
    sh.rotation.x = -Math.PI / 2; sh.scale.set(330, 1000, 1); shadow.add(sh); shadow.userData.m = sh.material; world.add(shadow);
    // snow sprayed by the board's edge
    const N = 240, pg = new THREE.BufferGeometry(); pg.setAttribute('position', new THREE.Float32BufferAttribute(new Float32Array(N * 3).fill(-1e6), 3));
    const dot = canvasTex(32, 32, (x) => { const g = x.createRadialGradient(16, 16, 0, 16, 16, 16); g.addColorStop(0, 'rgba(255,255,255,1)'); g.addColorStop(0.5, 'rgba(240,247,255,.85)'); g.addColorStop(1, 'rgba(240,247,255,0)'); x.fillStyle = g; x.fillRect(0, 0, 32, 32); });
    spray = { N, v: new Float32Array(N * 3), life: new Float32Array(N), next: 0, acc: 0, pts: new THREE.Points(pg, new THREE.PointsMaterial({ size: 240, map: dot, transparent: true, depthWrite: false, color: 0xf6faff })) };
    spray.pts.frustumCulled = false; world.add(spray.pts);
    // the rider: carve (place on the slope, heading) > edge (leaning into the turn) > trick (turns in the air, about the
    // middle of the body) > body (the pieces)
    carve = new THREE.Group(); edge = new THREE.Group(); trick = new THREE.Group(); body = new THREE.Group();
    trick.position.y = H / 2; body.position.y = -H / 2; carve.add(edge); edge.add(trick); trick.add(body); world.add(carve);
    rideTex = new THREE.CanvasTexture(S.texCanvas); rideTex.magFilter = rideTex.minFilter = THREE.NearestFilter; rideTex.flipY = false;
    boardCv = mk('canvas'); boardCv.width = 128; boardCv.height = 64;
    boardTex = new THREE.CanvasTexture(boardCv); boardTex.magFilter = boardTex.minFilter = THREE.NearestFilter; boardTex.flipY = false;
  }
  function newTree(z) {   // [x, z, scale, turn]: on both sides of the run, never on it
    const s = rnd() < 0.5 ? -1 : 1, x = s * (7200 + Math.pow(rnd(), 1.6) * 30000);
    return [x, z, 0.7 + rnd() * 1.5, rnd() * 6.28];
  }
  const M4 = new THREE.Matrix4(), Q = new THREE.Quaternion(), E = new THREE.Euler(), SC = V3(1, 1, 1), PV = V3(0, 0, 0);
  function placeTrees(dz) {
    for (let i = 0; i < treeAt.length; i++) {
      const a = treeAt[i]; a[1] -= dz; if (a[1] < -62000) treeAt[i] = newTree(a[1] + 94000);
      const b = treeAt[i]; PV.set(b[0], 0, b[1]); Q.setFromEuler(E.set(-SLOPE, b[3], 0, 'XYZ')); SC.setScalar(b[2]);
      trees.setMatrixAt(i, M4.compose(PV, Q, SC));
    }
    trees.instanceMatrix.needsUpdate = true;
  }

  // ---------- the board's picture: the Board Editor's board, else the disc's first board, else plain
  function boardPicture() {
    const BD = App.BD; let px = BD.rgba, plain = true;
    for (let i = 4; i < px.length; i += 4) if (px[i] !== px[0] || px[i + 1] !== px[1] || px[i + 2] !== px[2]) { plain = false; break; }
    if (plain && BD.origs && BD.origs.length) px = BD.origs[0].rgba;
    const key = (plain ? 'o' + (BD.origs ? BD.origs.length : 0) : 'b') + BD.ver;
    if (key === boardSrc) return; boardSrc = key;
    boardCv.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(px), 128, 64), 0, 0); boardTex.needsUpdate = true;
  }

  // ---------- the rider's pieces and joints
  // pieces of the race model (PMD objects): 0 head, 4 torso, 5 hips, 3 feet + board; z+ side (front: the nose of the
  // board is at +z, the rider looks at -x, a regular stance) 6 arm, 7 forearm, 10 thigh, 11 shin; z- side 8, 9, 1, 2
  const PART = { 0: 'head', 1: 'thighB', 2: 'shinB', 3: 'root', 4: 'torso', 5: 'hips', 6: 'uarmF', 7: 'farmF', 8: 'uarmB', 9: 'farmB', 10: 'thighF', 11: 'shinF' };
  function build(m) {
    const geo = {}, bb = {}, mats = { skin: new THREE.MeshBasicMaterial({ map: rideTex, vertexColors: true, side: THREE.DoubleSide, alphaTest: 0.5 }),
      board: new THREE.MeshBasicMaterial({ map: boardTex, vertexColors: true, side: THREE.DoubleSide }), plain: new THREE.MeshBasicMaterial({ vertexColors: true, side: THREE.DoubleSide }) };
    const objs = new Set(m.prims.map((p) => p.obj)), rigged = !m.mannequin && [...Array(12).keys()].every((k) => objs.has(k));
    const G = (part, kind) => geo[part + '|' + kind] || (geo[part + '|' + kind] = { part, kind, pos: [], uv: [], col: [] });
    // the model's height to H, its bottom at 0, centred (as raceGroup)
    let x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9, z0 = 1e9, z1 = -1e9;
    for (const p of m.prims) for (const v of p.v) { x0 = Math.min(x0, v[0]); x1 = Math.max(x1, v[0]); y0 = Math.min(y0, -v[1]); y1 = Math.max(y1, -v[1]); z0 = Math.min(z0, v[2]); z1 = Math.max(z1, v[2]); }
    const sc = y1 > y0 ? H / (y1 - y0) : 1, cx = (x0 + x1) / 2, cz = (z0 + z1) / 2, N = (v) => [(v[0] - cx) * sc, (-v[1] - y0) * sc, (v[2] - cz) * sc];
    const tri = (p, ks) => { const a = N(p.v[ks[0]]), b = N(p.v[ks[1]]), c = N(p.v[ks[2]]), u = V3(b[0] - a[0], b[1] - a[1], b[2] - a[2]), w = V3(c[0] - a[0], c[1] - a[1], c[2] - a[2]).cross(u).normalize();
      return { vs: [a, b, c], l: 0.7 + 0.3 * Math.abs(w.dot(LIGHT)) }; };
    for (const p of m.prims) {
      const page9 = p.tex && (p.tp & 0xf) === 9, b8 = p.tex && !page9 && ((p.tp >> 7) & 3) === 1 && p.uv.every((q) => q[1] < 64);
      if (p.tex && !page9 && !b8) continue;   // the board's shine (4-bit, another page): a second layer over its faces
      const kind = page9 ? 'skin' : b8 ? 'board' : 'plain', part = rigged ? PART[p.obj] : 'root', g = G(part, kind);
      const base = kind === 'board' ? Math.min(1.2, (p.col & 255) / 128) : 1, rgb = kind === 'plain' ? [(p.col & 255) / 255, ((p.col >> 8) & 255) / 255, ((p.col >> 16) & 255) / 255] : [base, base, base];
      for (const ks of p.nv === 4 ? [[0, 1, 2], [1, 3, 2]] : [[0, 1, 2]]) {
        const T = tri(p, ks);
        ks.forEach((k, j) => { g.pos.push(...T.vs[j]); g.col.push(rgb[0] * T.l, rgb[1] * T.l, rgb[2] * T.l);
          if (kind === 'skin') g.uv.push((p.uv[k][0] + 0.5) / TW, (p.uv[k][1] + 0.5) / TH); else if (kind === 'board') g.uv.push((p.uv[k][0] + 0.5) / 128, (p.uv[k][1] + 0.5) / 64); else g.uv.push(0, 0); });
      }
    }
    if (m.mannequin) {   // our mannequin (app.js), and a board of our own: top / bottom faces of the board's picture
      const mg = App.mannequinGeo(), g = G('root', 'skin'), lift = 60;
      for (let i = 0; i < mg.pos.length; i += 3) g.pos.push(mg.pos[i], mg.pos[i + 1] + lift, mg.pos[i + 2]);
      g.uv.push(...mg.uv); g.col.push(...mg.col);
      const bd = G('root', 'board'), L = 1750, Wd = 300;
      const quad = (y, v0, sh) => { const c = [[-Wd, -L / 2, 0], [Wd, -L / 2, 1], [Wd, L / 2, 2], [-Wd, L / 2, 3]], uvs = [[0, v0 + 31], [0, v0], [127, v0], [127, v0 + 31]];
        for (const k of [0, 1, 2, 0, 2, 3]) { bd.pos.push(c[k][0] * 0.5, y, c[k][1]); bd.uv.push((uvs[k][0] + 0.5) / 128, (uvs[k][1] + 0.5) / 64); bd.col.push(sh, sh, sh); } };
      quad(lift, 0, 1); quad(lift - 40, 32, 0.7);
    }
    // the boxes of the pieces, then the joints
    for (const k in geo) { const g = geo[k], b = bb[g.part] || (bb[g.part] = { x0: 1e9, x1: -1e9, y0: 1e9, y1: -1e9, z0: 1e9, z1: -1e9 });
      for (let i = 0; i < g.pos.length; i += 3) { b.x0 = Math.min(b.x0, g.pos[i]); b.x1 = Math.max(b.x1, g.pos[i]); b.y0 = Math.min(b.y0, g.pos[i + 1]); b.y1 = Math.max(b.y1, g.pos[i + 1]); b.z0 = Math.min(b.z0, g.pos[i + 2]); b.z1 = Math.max(b.z1, g.pos[i + 2]); } }
    const ct = (k, a) => (bb[k][a + '0'] + bb[k][a + '1']) / 2, hh = (k) => bb[k].y1 - bb[k].y0;
    const J = { root: [0, 0, 0] };
    if (rigged) {
      for (const s of ['F', 'B']) {
        const th = 'thigh' + s, sh = 'shin' + s, ua = 'uarm' + s, fa = 'farm' + s;
        J[sh] = [ct(sh, 'x'), bb[sh].y0 + 0.07 * hh(sh), ct(sh, 'z')];                                          // ankle
        J[th] = [(ct(th, 'x') + ct(sh, 'x')) / 2, (bb[th].y0 + bb[sh].y1) / 2, (ct(th, 'z') + ct(sh, 'z')) / 2];  // knee
        J['hip' + s] = [ct(th, 'x'), bb[th].y1 - 0.1 * hh(th), ct(th, 'z')];
        J[ua] = [ct(ua, 'x'), bb[ua].y1 - 0.08 * hh(ua), ct(ua, 'z')];                                          // shoulder
        J[fa] = [(ct(ua, 'x') + ct(fa, 'x')) / 2, (bb[ua].y0 + bb[fa].y1) / 2, (ct(ua, 'z') + ct(fa, 'z')) / 2];  // elbow
      }
      J.hips = J.hipF.map((v, i) => (v + J.hipB[i]) / 2);
      J.torso = [ct('hips', 'x'), (bb.torso.y0 + bb.hips.y1) / 2, ct('hips', 'z')];                              // waist
      J.head = [ct('head', 'x'), bb.head.y0 + 0.06 * hh('head'), ct('head', 'z')];                              // neck
    }
    // a group per piece, its meshes around its joint
    const grp = {};
    for (const k in geo) {
      const g = geo[k], j = J[g.part] || [0, 0, 0], pos = g.pos.map((v, i) => v - j[i % 3]);
      const bg = new THREE.BufferGeometry(); bg.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); bg.setAttribute('uv', new THREE.Float32BufferAttribute(g.uv, 2)); bg.setAttribute('color', new THREE.Float32BufferAttribute(g.col, 3));
      (grp[g.part] || (grp[g.part] = new THREE.Group())).add(new THREE.Mesh(bg, mats[g.kind]));
    }
    const at = (part, parent, from) => { const gp = grp[part] || new THREE.Group(), j = J[part]; gp.position.set(j[0] - from[0], j[1] - from[1], j[2] - from[2]); parent.add(gp); return gp; };
    const root = new THREE.Group(); at('root', root, [0, 0, 0]);
    if (!rigged && !m.mannequin) root.rotation.y = Math.PI;   // Snowman looks at -z in his model (on his pan): down the slope too
    let rg = { root, rigged, J, len: (bb.root ? bb.root.z1 - bb.root.z0 : 1800) };
    if (rigged) {
      const O = [0, 0, 0];
      for (const s of ['F', 'B']) { rg['shin' + s] = at('shin' + s, root, O); rg['thigh' + s] = at('thigh' + s, root, O); }
      rg.hips = at('hips', root, O); rg.torso = at('torso', rg.hips, J.hips); rg.head = at('head', rg.torso, J.torso);
      for (const s of ['F', 'B']) { rg['uarm' + s] = at('uarm' + s, rg.torso, J.torso); rg['farm' + s] = at('farm' + s, rg['uarm' + s], J['uarm' + s]); }
      for (const s of ['F', 'B']) {   // the legs' lengths in the side plane (x, y): shin = ankle-knee, thigh = knee-hip
        const A = J['shin' + s], K = J['thigh' + s], Hp = J['hip' + s];
        rg['leg' + s] = { A, K, H: Hp, L1: Math.hypot(K[0] - A[0], K[1] - A[1]), L2: Math.hypot(Hp[0] - K[0], Hp[1] - K[1]), a1: Math.atan2(K[1] - A[1], K[0] - A[0]), a2: Math.atan2(Hp[1] - K[1], Hp[0] - K[0]) };
      }
    }
    return rg;
  }
  function setModel(m) {
    if (rig) { body.remove(rig.root); rig.root.traverse((o) => { if (o.geometry) o.geometry.dispose(); if (o.material) o.material.dispose(); }); }
    model = m; rig = m ? build(m) : null; if (rig) body.add(rig.root);
  }
  // the pose: d = how low the hips go, lean = hips forward (+ = towards the chest, -x), arms open, head towards the nose
  function pose(q) {
    if (!rig || !rig.rigged) return;
    const J = rig.J, hp = rig.hips, c = Math.cos(q.lean), s = Math.sin(q.lean);
    hp.position.set(J.hips[0] + q.d * 0.28, J.hips[1] - q.d, J.hips[2]); hp.rotation.set(0, 0, q.lean);
    for (const side of ['F', 'B']) {
      const L = rig['leg' + side], A = L.A, rx = L.H[0] - J.hips[0], ry = L.H[1] - J.hips[1];
      const T = [hp.position.x + rx * c - ry * s, hp.position.y + rx * s + ry * c];   // where this hip goes
      const D = Math.max(Math.abs(L.L1 - L.L2) + 1, Math.min(L.L1 + L.L2 - 1, Math.hypot(T[0] - A[0], T[1] - A[1])));
      const phi = Math.atan2(T[1] - A[1], T[0] - A[0]), al = Math.acos(Math.max(-1, Math.min(1, (L.L1 * L.L1 + D * D - L.L2 * L.L2) / (2 * L.L1 * D))));
      const fk = phi + al, K = [A[0] + L.L1 * Math.cos(fk), A[1] + L.L1 * Math.sin(fk)];   // the knee forward (-x)
      rig['shin' + side].rotation.z = fk - L.a1;
      const th = rig['thigh' + side]; th.position.set(K[0], K[1], L.K[2]); th.rotation.z = Math.atan2(T[1] - K[1], T[0] - K[0]) - L.a2;
    }
    rig.torso.rotation.set(0, q.tw, q.tl);
    rig.head.rotation.set(0, q.hy, q.hp);
    rig.uarmF.rotation.set(-q.aF, 0, q.sF); rig.farmF.rotation.set(0, 0, q.eF);
    rig.uarmB.rotation.set(q.aB, 0, q.sB); rig.farmB.rotation.set(0, 0, q.eB);
  }

  // ---------- the run
  const CAMS = [[-3300, 1500, 2500, 0, 950, 250], [3300, 1500, 2500, 0, 950, 250], [700, 2400, -4700, 0, 800, 1800]];   // face, back, behind: [eye], [look at]
  const st = { t: 0, X: 0, eye: null, look: V3(0, 900, 0) };
  const ease = (u) => u * u * (3 - 2 * u);
  const TMP = V3(0, 0, 0), TMP2 = V3(0, 0, 0);
  function step(dt) {
    st.t += dt; const T = st.t, w = Math.PI * 2 / 2.8;
    // S turns: heading, the lean into the turn, how low the rider is (lowest in the middle of a turn)
    const h = 0.42 * Math.sin(w * T), cw = Math.cos(w * T);
    st.X += SPEED * Math.sin(h) * dt; st.X *= 1 - 0.15 * dt;
    let d = H * (0.07 + 0.06 * Math.abs(cw)), y = 0, aUp = 0, tr = [0, 0, 0];
    // a jump every 7 s: a 360, a back flip or a nose-up tweak, in turn
    const cyc = T % 7, kind = Math.floor(T / 7) % 3, jt = cyc - 5.5;
    if (jt > 0 && jt < 0.25) d += H * 0.1 * (jt / 0.25);
    else if (jt >= 0.25 && jt < 1.35) { const u = (jt - 0.25) / 1.1; y = 4 * 1500 * u * (1 - u); d = H * (0.1 + 0.1 * Math.sin(Math.PI * u)); aUp = Math.sin(Math.PI * u);
      if (kind === 0) tr[1] = -Math.PI * 2 * ease(u); else if (kind === 1) tr[2] = -Math.PI * 2 * ease(u); else tr[0] = -0.55 * Math.sin(Math.PI * u); }
    else if (jt >= 1.35 && jt < 1.6) d += H * 0.08 * Math.sin(Math.PI * (jt - 1.35) / 0.25);
    const air = y > 1;
    carve.position.set(st.X, y, 0); carve.rotation.y = h; edge.rotation.z = air ? 0 : -0.3 * cw; trick.rotation.set(tr[0], tr[1], tr[2]);
    pose({ d, lean: 0.16 + 0.05 * Math.abs(cw) + 0.15 * aUp, tl: 0.1, tw: 0.33, hy: 0.78, hp: 0.12,
      aF: 0.8 + 0.15 * cw + 0.6 * aUp, sF: -0.25, eF: -0.45 - 0.3 * aUp, aB: 0.5 - 0.12 * cw + 0.5 * aUp, sB: 0.18, eB: -0.35 });
    // the world goes by
    const dz = SPEED * Math.cos(h) * dt; world.userData.snow.offset.y -= dz / 5000; placeTrees(dz);
    shadow.position.set(st.X, 6, 0); shadow.rotation.y = h + (air ? tr[1] : 0); shadow.userData.m.opacity = 0.25 * Math.max(0.15, 1 - y / 1500);
    // the track: the board's middle on the snow
    for (const p of track.pts) p[1] -= dz;
    track.pts.unshift([st.X, 0, h, air]); if (track.pts.length > 120) track.pts.pop();
    const pa = track.mesh.geometry.attributes.position.array; let n = 0;
    for (let i = 0; i + 1 < track.pts.length; i++) { const a = track.pts[i], b = track.pts[i + 1], wa = a[3] || b[3] ? 0 : 190, ca = Math.cos(a[2]) * wa, sa = Math.sin(a[2]) * wa, cb = Math.cos(b[2]) * wa, sb = Math.sin(b[2]) * wa;
      const q = [[a[0] - ca, a[1] + sa], [a[0] + ca, a[1] - sa], [b[0] + cb, b[1] - sb], [b[0] - cb, b[1] + sb]];
      for (const k of [0, 1, 2, 0, 2, 3]) { pa[n++] = q[k][0]; pa[n++] = 3; pa[n++] = q[k][1]; } }
    pa.fill(0, n); track.mesh.geometry.attributes.position.needsUpdate = true;
    // spray: from the tail's edge, more in the turns, carried back up the slope
    const sp = spray, pp = sp.pts.geometry.attributes.position.array;
    if (!air && rig) {
      sp.acc += dt * (30 + 260 * Math.abs(cw));
      world.updateMatrixWorld(true);   // the board where it is now
      while (sp.acc >= 1) { sp.acc--; const i = sp.next; sp.next = (sp.next + 1) % sp.N;
        TMP.set((cw > 0 ? 1 : -1) * 170, 20, -rig.len * (0.25 + rnd() * 0.25)); body.localToWorld(TMP); world.worldToLocal(TMP);
        pp[i * 3] = TMP.x; pp[i * 3 + 1] = TMP.y; pp[i * 3 + 2] = TMP.z; sp.life[i] = 0.45 + rnd() * 0.35;
        TMP2.set((cw > 0 ? 1 : -1) * (600 + rnd() * 1400), 700 + rnd() * 1300, -900 - rnd() * 1300).applyAxisAngle(V3(0, 1, 0), h);
        sp.v[i * 3] = TMP2.x; sp.v[i * 3 + 1] = TMP2.y; sp.v[i * 3 + 2] = TMP2.z; }
    }
    for (let i = 0; i < sp.N; i++) { if (sp.life[i] <= 0) continue; sp.life[i] -= dt; if (sp.life[i] <= 0) { pp[i * 3 + 1] = -1e6; continue; }
      sp.v[i * 3 + 1] -= 5200 * dt; pp[i * 3] += sp.v[i * 3] * dt; pp[i * 3 + 1] = Math.max(0, pp[i * 3 + 1] + sp.v[i * 3 + 1] * dt); pp[i * 3 + 2] += (sp.v[i * 3 + 2] - SPEED) * dt; }
    sp.pts.geometry.attributes.position.needsUpdate = true;
    // the camera follows from where it was asked, smoothly
    world.updateMatrixWorld(true);
    const c = CAMS[P.cam], fx = st.X * 0.75, k = 1 - Math.exp(-dt * 4), far = Math.max(1, 1.2 / cam.aspect);   // a tall window: further
    const fy = y * 0.85;   // up with the jumps
    const eye = world.localToWorld(V3(fx + c[3] + (c[0] - c[3]) * far, fy + c[4] + (c[1] - c[4]) * far, c[5] + (c[2] - c[5]) * far)), look = world.localToWorld(V3(fx + c[3], fy + c[4], c[5]));
    if (!st.eye) st.eye = eye.clone(); st.eye.lerp(eye, k); st.look.lerp(look, k);
    cam.position.copy(st.eye); cam.lookAt(st.look);
  }

  // ---------- the loop: at most 30 images a second, only while the window is seen
  let last = 0, texDirty = true, paused = false;
  S.onTex = () => { texDirty = true; };
  function frame(now) {
    requestAnimationFrame(frame);
    if (!P.on || !S.cur || !box.offsetParent || document.hidden) { last = 0; return; }
    if (last && now - last < 1000 / 31) return;
    const dt = last ? Math.min(0.1, (now - last) / 1000) : 1 / 30; last = now;
    if (!R) init();
    if (S.cur.m !== model) { setModel(S.cur.m); texDirty = true; }
    if (texDirty) { rideTex.needsUpdate = true; texDirty = false; }
    boardPicture();
    const w = cv.clientWidth, h = cv.clientHeight; if (!w || !h) return;
    const pr = R.getPixelRatio(); if (cv.width !== Math.floor(w * pr) || cv.height !== Math.floor(h * pr)) { R.setSize(w, h, false); cam.aspect = w / h; cam.updateProjectionMatrix(); }
    step(paused ? 0 : dt); R.render(scene, cam);
  }
  requestAnimationFrame(frame);
  window.CB2Ride = { P, st, get rig() { return rig; }, ui, pause: (v) => (paused = v) };   // for tests (the page's console)
})();
