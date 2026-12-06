// CB2 Remix – the Costume Editor and the Board Editor as a few questions, one per screen (big cards; the answers stay at
// the top, each one clickable to go back to its question), then the paint workshop, then « Et maintenant ? » (how to put
// it in the game). app.js paints and renders, studio.js reads the PC game's folder and the files dropped on the page.
// The game allows no extra outfit: a rider has 3 jackets x 3 pants (Cindy, Irin: + 3 hidden outfits; Boss, Gray,
// Snowman: 2 colours), each a texture file of the disc, and a custom outfit always takes the place of one of them, on
// the PlayStation (disc rebuilt) as in the PC port (customcostumes/ : « rider » + « slot »). So « duplicate » = start
// from another outfit of the rider, copied onto the one you replace.
(() => {
  const $ = (s) => document.querySelector(s), $$ = (s) => [...document.querySelectorAll(s)], t = I18N.t;
  const App = window.CB2App, S = App.S, BD = App.BD, Wz = window.CB2Wizard, St = window.CB2Studio, { RIDERS } = CB2;
  const mk = (tag, cls, txt) => { const e = document.createElement(tag); if (cls) e.className = cls; if (txt != null) e.textContent = txt; return e; };
  const E = { game: null };                                        // « Où est ton jeu ? » : 'disc' | 'folder' | 'none' (both editors)
  const C = { step: 'game', r: null, top: null, bot: 1, all: false };   // Costume Editor: rider, top (jacket / outfit), bottom (pants)
  const B = { step: 'game', pick: null };                          // Board Editor: the board started from
  let wait = null;                                                 // a question waiting for the folder or the disc ('c' | 'b')

  // ---------- icons of the cards (the site's colours)
  const I = {
    disc: '<svg viewBox="0 0 64 64"><circle cx="32" cy="32" r="26" fill="#c9d3de"/><circle cx="32" cy="32" r="26" fill="none" stroke="#8fd3ff" stroke-width="2"/><circle cx="32" cy="32" r="8" fill="#1a2e4a"/><path d="M18 22a17 17 0 0 1 12-9" stroke="#fff" stroke-width="3" fill="none" opacity=".7"/></svg>',
    folder: '<svg viewBox="0 0 64 64"><path d="M6 16a4 4 0 0 1 4-4h14l6 6h24a4 4 0 0 1 4 4v28a4 4 0 0 1-4 4H10a4 4 0 0 1-4-4z" fill="#ff7a1a"/><path d="M6 26h52v24a4 4 0 0 1-4 4H10a4 4 0 0 1-4-4z" fill="#ffb15e"/><rect x="22" y="32" width="20" height="14" rx="2" fill="#132339"/><path d="M26 42l4-6 3 4 2-2 3 4z" fill="#8fd3ff"/></svg>',
    none: '<svg viewBox="0 0 64 64"><circle cx="32" cy="12" r="7" fill="#c9d3de"/><path d="M22 22h20l3 18h-5l-1 18h-5l-2-14-2 14h-5l-1-18h-5z" fill="#c9d3de"/><path d="M8 60h48" stroke="#8fd3ff" stroke-width="3" stroke-linecap="round"/></svg>',
    star: '<svg viewBox="0 0 64 64"><path d="M32 6l7.6 16.4L58 24.6 44.6 37.4 48 56 32 47l-16 9 3.4-18.6L6 24.6l18.4-2.2z" fill="#ffd25e"/><path d="M32 16l4 9 10 1-7.4 7 2 10-8.6-5-8.6 5 2-10-7.4-7 10-1z" fill="#ff7a1a"/></svg>',
    copy: '<svg viewBox="0 0 64 64"><rect x="8" y="16" width="30" height="40" rx="5" fill="#1a2e4a" stroke="#8fd3ff" stroke-width="2.5"/><rect x="26" y="8" width="30" height="40" rx="5" fill="#ff7a1a"/><path d="M41 20v16M33 28h16" stroke="#1a0d02" stroke-width="4" stroke-linecap="round"/></svg>',
    blank: '<svg viewBox="0 0 64 64"><path d="M20 6 6 14l6 14 5-3v33h30V25l5 3 6-14-14-8c-1 5-6 8-12 8s-11-3-12-8z" fill="#f4fbff" stroke="#8fd3ff" stroke-width="2"/></svg>',
    plus: '<svg viewBox="0 0 64 64"><rect x="4" y="20" width="56" height="24" rx="12" fill="#f4fbff" stroke="#8fd3ff" stroke-width="2"/><circle cx="32" cy="32" r="13" fill="#ff7a1a"/><path d="M32 25v14M25 32h14" stroke="#1a0d02" stroke-width="4" stroke-linecap="round"/></svg>',
    pc: '<svg viewBox="0 0 64 48"><rect x="6" y="6" width="52" height="32" rx="4" fill="#132339" stroke="#8fd3ff" stroke-width="2"/><path d="M14 30 24 16l6 8 4-5 8 11z" fill="#ff7a1a"/><rect x="26" y="38" width="12" height="4" fill="#8fd3ff"/><rect x="18" y="42" width="28" height="3" rx="1.5" fill="#8fd3ff"/></svg>',
    psx: '<svg viewBox="0 0 64 48"><rect x="6" y="10" width="52" height="30" rx="5" fill="#c9d3de"/><circle cx="22" cy="25" r="9" fill="#9aa8b8"/><circle cx="22" cy="25" r="3" fill="#c9d3de"/><rect x="36" y="16" width="16" height="3" rx="1.5" fill="#8fa1b5"/><rect x="36" y="22" width="16" height="3" rx="1.5" fill="#8fa1b5"/><circle cx="40" cy="33" r="2" fill="#ff7a1a"/><circle cx="47" cy="33" r="2" fill="#5fd38d"/></svg>',
    card: '<svg viewBox="0 0 64 48"><rect x="14" y="4" width="36" height="40" rx="3" fill="#c9d3de"/><rect x="18" y="8" width="28" height="14" rx="2" fill="#1a2e4a"/><path d="M20 30h24M20 35h24M20 40h16" stroke="#8fa1b5" stroke-width="2.5"/><circle cx="40" cy="15" r="3" fill="#ff7a1a"/></svg>',
    file: '<svg viewBox="0 0 64 48"><path d="M18 4h20l10 10v30H18z" fill="#f4fbff"/><path d="M38 4v10h10" fill="#c9d3de"/><path d="M33 20v14m-6-6 6 6 6-6M24 40h18" stroke="#ff7a1a" stroke-width="3" fill="none" stroke-linecap="round"/></svg>',
    share: '<svg viewBox="0 0 64 48"><circle cx="18" cy="24" r="7" fill="#8fd3ff"/><circle cx="46" cy="10" r="7" fill="#ff7a1a"/><circle cx="46" cy="38" r="7" fill="#ff7a1a"/><path d="M24 21l16-8M24 27l16 8" stroke="#c9d3de" stroke-width="3"/></svg>',
  };
  const riderSvg = (r) => `<svg viewBox="0 0 64 64"><circle cx="32" cy="32" r="28" fill="#1a2e4a" stroke="#8fd3ff" stroke-width="2"/><text x="32" y="43" text-anchor="middle" font-family="Bungee,Impact,sans-serif" font-size="30" fill="#ff7a1a">${r.name[0]}</text></svg>`;

  // ---------- the question screen: a title, big cards (paged to fit: never a scroll bar), a footer
  const ED = { c: { box: $('#cQ'), ws: $('#cWS'), crumbs: $('#cCrumbs'), page: 0 }, b: { box: $('#bQ'), ws: $('#bWS'), crumbs: $('#bCrumbs'), page: 0 } };
  const PARK = ['bMeta', 'bPsx', 'skinWhere', 'brdWhere', 'bPCInfo'].map((id) => [$('#' + id), $('#' + id).parentElement]);
  const park = () => PARK.forEach(([n, home]) => { if (n.parentElement !== home) home.append(n); });
  function card(c) {
    const b = mk('button', 'qcard' + (c.rec ? ' rec' : '') + (c.on ? ' on' : '') + (c.cls ? ' ' + c.cls : '')); b.type = 'button';
    if (c.tag || c.rec) b.append(mk('span', 'qtag', c.tag || t('eqRec')));
    if (c.dot) { const d = mk('span', 'qdot'); d.title = t('eqPainted'); b.append(d); }
    const th = mk('div', 'qthumb' + (c.wide ? ' wide' : ''));
    if (c.canvas) th.append(c.canvas);
    else if (c.img) { th.innerHTML = c.svg || ''; Promise.resolve(c.img).then((u) => { if (!u) return; const im = new Image(); im.alt = ''; im.src = u; th.innerHTML = ''; th.append(im); }).catch(() => {}); }
    else if (c.svg) th.innerHTML = c.svg;
    b.append(th);
    const tx = mk('span', 'qtxt'); tx.append(mk('b', null, c.title)); if (c.sub) tx.append(mk('span', 'sub', c.sub)); b.append(tx);
    b.title = c.tip || c.title; if (c.disabled) b.disabled = true;
    b.onclick = () => { try { const r = c.go && c.go(); if (r && r.catch) r.catch((e) => App.say(e.message)); } catch (e) { App.say(e.message); } };
    return b;
  }
  function q(ed, o) {   // o: { h, p, kind: 'big' | 'tall' | 'wide', cards, head: [nodes], foot: [nodes] }
    const E2 = ED[ed], box = E2.box; park();
    E2.ws.hidden = true; box.hidden = false;
    const hd = box.querySelector('.eqhead'); hd.querySelector('h3').textContent = o.h; const p = hd.querySelector('p'); p.textContent = o.p || ''; p.hidden = !o.p;
    [...hd.children].slice(2).forEach((n) => n.remove()); (o.head || []).forEach((n) => n && hd.append(n));
    const grid = box.querySelector('.cards'); grid.innerHTML = ''; grid.dataset.kind = o.kind || 'big';
    o.cards.forEach((c) => grid.append(card(c)));
    const x = box.querySelector('.eqx'); x.innerHTML = ''; (o.foot || []).forEach((n) => n && x.append(n));
    if (o.page !== true) E2.page = 0;
    layout(ed); St.status();
  }
  function layout(ed) {
    const box = ED[ed].box; if (box.hidden || !box.offsetParent) return;
    const grid = box.querySelector('.cards'), bar = box.querySelector('.pager'), items = [...grid.children], n = items.length;
    const W = grid.clientWidth, H = grid.clientHeight, gap = 12, list = W < 600;
    grid.classList.toggle('list', list); if (!n || !W || !H) { bar.hidden = true; return; }
    const [cw, chMax, chMin] = list ? [W, 86, 70] : { big: [250, 310, 170], tall: [170, 300, 200], wide: [250, 190, 130] }[grid.dataset.kind || 'big'];
    const cols = list ? 1 : Math.max(1, Math.floor((W + gap) / (cw + gap))), rows = Math.max(1, Math.floor((H + gap) / (Math.min(chMin, H) + gap)));
    const per = cols * rows, pages = Math.ceil(n / per); ED[ed].page = Math.max(0, Math.min(ED[ed].page, pages - 1));
    const shown = Math.min(n - ED[ed].page * per, per), uc = Math.min(cols, Math.max(shown, pages > 1 ? cols : 1)), ur = Math.ceil(Math.min(n, per) / uc);
    const ch = Math.max(56, Math.min(chMax, Math.floor((H - gap * (ur - 1)) / ur))), colW = list ? W : Math.min(Math.floor((W - gap * (uc - 1)) / uc), Math.round(cw * 1.3));
    grid.style.gridTemplateColumns = `repeat(${uc},${colW}px)`; grid.style.gridAutoRows = ch + 'px';
    items.forEach((it, i) => (it.style.display = Math.floor(i / per) === ED[ed].page ? '' : 'none'));
    bar.hidden = pages < 2; bar.querySelector('span').textContent = (ED[ed].page + 1) + ' / ' + pages;
    bar.querySelector('.pp').disabled = ED[ed].page === 0; bar.querySelector('.pn').disabled = ED[ed].page >= pages - 1;
  }
  for (const ed of ['c', 'b']) {
    const box = ED[ed].box, bar = box.querySelector('.pager');
    bar.querySelector('.pp').onclick = () => { ED[ed].page--; layout(ed); }; bar.querySelector('.pn').onclick = () => { ED[ed].page++; layout(ed); };
    new ResizeObserver(() => layout(ed)).observe(box.querySelector('.cards'));
  }
  const CARDX = '.mcd,.mcr,.srm,.mc,.mem,.vm1,.ddf,.gme,.vmp,.mcs,.ps1,.psx';   // memory cards (Board.cardFrom)
  const link = (txt, f) => { const b = mk('button', 'linkish', txt); b.type = 'button'; b.onclick = f; return b; };
  const note = (txt) => mk('p', 'note', txt);
  // the answers, at the top: each one goes back to its question
  function crumbs(ed, list, cur) {   // list: [step, label, value]
    const ol = ED[ed].crumbs; ol.innerHTML = '';
    for (const [k, lab, val] of list) {
      const li = mk('li', k === cur ? 'on' : ''), b = mk('button'); b.type = 'button'; b.append(mk('small', null, lab), val || '');
      b.title = lab + (val ? ' ' + val : ''); b.disabled = k === cur; b.onclick = () => (ed === 'c' ? cGo(k) : bGo(k)); li.append(b); ol.append(li);
    }
  }
  const gameVal = () => (!E.game ? '…' : E.game === 'folder' && St.G ? '📁 ' + St.G.name : E.game === 'disc' && S.disc ? S.file.name.replace(/\.(chd|cue|bin|iso|img)$/i, '') : t('crNone'));

  // ---------- 1. « Où est ton jeu ? » (asked once for both editors; in the installer the disc is already chosen)
  function gameQ(ed) {
    const cards = [], many = several();
    // several discs in the folder (or the drop), e.g. PAL and USA: the question becomes « which one? », one card each
    // (the advised one: PAL first, see wizard.js regroup; it is already loaded for the preview)
    if (many) for (const r of discList()) cards.push({ svg: I.disc, rec: r === Wz.usable()[0], title: discTitle(r), sub: r.item.main.name, go: async () => {
      if (r !== S.info) { Wz.W.base = r; await App.useDisc(r); } answered(ed, St.G ? 'folder' : 'disc'); } });
    else if (S.disc) cards.push({ svg: I.disc, title: t('eqUseDisc'), sub: S.file.name, rec: true, go: () => answered(ed, 'disc') });
    if (St.saved && !St.G) cards.push({ cls: 'folder', svg: I.folder, title: t('eqReopen', St.saved.name), sub: t('eqReopenSub'), rec: !S.disc, go: async () => { wait = ed; if (!(await St.reopen())) wait = null; } });
    cards.push({ cls: 'folder', svg: I.folder, title: t('eqFolder'), sub: t('eqFolderSub'), go: () => { wait = ed; St.pickFolder(); } });
    cards.push({ svg: I.disc, title: t('eqDisc'), sub: t('eqDiscSub'), go: () => pickFiles(ed) });
    cards.push({ svg: I.none, title: t('eqNone'), sub: t(ed === 'c' ? 'eqNoneSubC' : 'eqNoneSubB'), go: () => answered(ed, 'none') });
    const st = mk('p', 'gstat'); st.setAttribute('aria-live', 'polite');
    q(ed, { h: t(many ? 'qWhichDisc' : 'qGame'), p: many ? t('qWhichDiscP', discList().length) : t('qGameP'), kind: 'big', cards, foot: [st, mk('p', 'privacy', t('wPrivacy'))] });
  }
  const discList = () => (Wz.W.busy ? [] : Wz.usable().filter((r) => r.item && r.item.main));
  const several = () => discList().length > 1;
  const discTitle = (r) => t(r.region === 'us' ? 'wUS' : 'wPAL') + (/remix/.test(r.state) ? ' · Remix' : '');
  function pickFiles(ed) {
    const inp = mk('input'); inp.type = 'file'; inp.multiple = true; inp.accept = '.chd,.cue,.bin,.img,.iso,' + CARDX + ',.json,.cb2skin,.png,.jpg,.jpeg,.webp,.gif,.ini';
    inp.onchange = async () => { const fs = [...inp.files]; if (!fs.length) return; wait = ed; await St.take(fs); if (S.disc && wait === ed && !several()) answered(ed, 'disc'); else if (wait === ed) { wait = null; rerender(); } };
    inp.click();
  }
  function answered(ed, how) {
    wait = null; E.game = how;
    if (ed === 'c') cGo('rider'); else bGo('board');
  }
  // a folder or discs just chosen: straight on, unless there are several discs (then the question asks which one)
  document.addEventListener('cb2:folder', () => { if (wait && !several()) answered(wait, 'folder'); else { wait = null; rerender(); } });
  document.addEventListener('cb2:discs', () => { if (wait && S.disc && !several()) answered(wait, 'disc'); else { if (several()) wait = null; rerender(); } });
  document.addEventListener('cb2:folderlists', () => rerender());

  // ---------- Costume Editor
  const isCombo = (s) => s.lab[0] === 'combo';
  const tops = (r) => { const L = []; if (r.slots.some(isCombo)) for (let j = 1; j <= 3; j++) L.push({ j }); r.slots.filter((s) => !isCombo(s)).forEach((s) => L.push({ s })); return L; };
  const topLab = (tp) => (tp.j ? t('jacketN', tp.j) : App.slotLabel(tp.s));
  const slotOf = (r = C.r, tp = C.top, p = C.bot) => tp.s || r.slots.find((s) => isCombo(s) && s.lab[1] === tp.j && s.lab[2] === (p || 1));
  const painted = (s) => !!(S.slots[s.id] && S.slots[s.id].dirty);
  const TC = new Map();   // pictures of the outfits: disc + outfit + its paint
  function pic(r, s, over, key) {
    if (!S.disc) return null;
    const sl = S.slots[s.id], k = (S.discGen || 0) + '|' + s.id + '|' + (key || (sl && sl.dirty ? sl.ver : 0));
    if (!TC.has(k)) TC.set(k, App.thumb(r, s, over).catch(() => null));
    return TC.get(k);
  }
  // each rider's colour (behind his icon) and his portrait of the BOARDER screen, read from the player's disc
  // (MAIN_SEL.FBD, 8-bit, the places of crew.py's FACE_* tables: Yaggi Jin Cindy Irin Boss Gray Snowman; Jicchi Nick
  // Kelly: the portraits that the mod crew cuts from the Competition movie, its 'face' op, already there on a Remix disc)
  const RCOL = { yaggi: '#e5383b', jin: '#ff8a1a', cindy: '#d6409f', irin: '#2f7bff', boss: '#d4a24a', gray: '#5fa89a', snow: '#36cfe6',
    jicchi: '#e6c229', nick: '#3a5bd9', kelly: '#9ad8f5' };   // their clothes in the portraits
  const FACE = { x: [320, 352, 352, 320, 352, 320, 384], v: [80, 80, 160, 160, 0, 0, 176], cy: [0x1C8, 0x1C9, 0x1CB, 0x1CA, 0x1CD, 0x1CC, 0x1CE] };
  let faceP = null, faceG = -1;
  function faces() {   // promise of [picture URL or null] x 7, null without a disc
    if (!S.disc) return null;
    if (faceG !== S.discGen) {
      faceG = S.discGen;
      const dsc = S.disc, crewFaces = async (d) => {   // -> [MAIN_SEL.FBD with them, the op's places]
        let op = (await App.modsPkg()).ops.crew.find((x) => x[0] === 'face'); if (S.crewLoc) return [d, op[3]];
        // the USA disc: the same movie as SBCMOVA.STR, at 30 frames a second (the same cards at Jicchi 382, Nick 411, Kelly 393)
        if (!dsc.files[op[2]] && dsc.files['/MOVIE/SBCMOVA.STR']) op = [op[0], op[1], '/MOVIE/SBCMOVA.STR', { ...op[3], cards: op[3].cards.map((c, k) => [[382, 411, 393][k], ...c.slice(1)]) }];
        const c = d.slice(), m = dsc.files[op[2]]; await dsc.faceOp(c, (k) => dsc.user(m.lba + k), Math.floor(m.size / 2048), op); return [c, op[3]];
      };
      faceP = dsc.readFile('/TITLE/MAIN_SEL.FBD').then(async (d0) => {
        const cr = await crewFaces(d0).catch(() => null);
        return RIDERS.map((r, i) => {
          const k = r.crew; if (k != null && !cr) return null;
          const d = k != null ? cr[0] : d0, vo = (x, y) => 20 + (y * 704 + x - 320) * 2, rd = (o) => d[o] | (d[o + 1] << 8);
          const [fx, y0, c0, nc] = k != null ? [cr[1].face[0] + 32 * k, cr[1].face[1], vo(cr[1].clut[0], cr[1].clut[1] + k), cr[1].n] : [FACE.x[i], 256 + FACE.v[i] + 4, vo(0x300, FACE.cy[i]), 256];
          if (vo(fx + 32, y0 + 64) > d.length || c0 + 2 * nc > d.length) return null;
          const cv = mk('canvas'); cv.width = cv.height = 64; const cx = cv.getContext('2d'), im = cx.createImageData(64, 64); let n = 0;
          for (let y = 0; y < 64; y++) { const row = vo(fx, y0 + y);
            for (let x = 0; x < 64; x++) { const ci = d[row + x], v = ci < nc ? rd(c0 + 2 * ci) : 0, o = (y * 64 + x) * 4; if (!v) continue; n++;
              im.data[o] = (v & 31) << 3; im.data[o + 1] = ((v >> 5) & 31) << 3; im.data[o + 2] = ((v >> 10) & 31) << 3; im.data[o + 3] = 255; } }
          if (n < 64 * 64 * 0.15) return null;   // not a portrait (another disc): the letter stays
          cx.putImageData(im, 0, 0); return cv.toDataURL();
        });
      }).catch(() => null);
    }
    return faceP;
  }
  function syncC() {   // the answers from the outfit being edited (a skin opened, an example applied)
    if (!S.cur) return; const s = S.cur.s; C.r = S.cur.r;
    if (isCombo(s)) { C.top = { j: s.lab[1] }; C.bot = s.lab[2]; } else { C.top = { s }; C.bot = 1; }
  }
  async function cGo(step) {   // the rider, the top and the bottom are chosen in the workshop's lists: no question for them
    if (['rider', 'top', 'bot', 'start'].includes(step)) step = 'paint';
    if (step !== 'game') {
      if (!C.r) C.r = RIDERS[0];
      if (!C.top) { C.top = tops(C.r)[0]; C.bot = 1; }
      const s = slotOf(); if (!S.cur || S.cur.s !== s) await App.selectSlot(C.r, s);
    }
    C.step = step; cRender();
  }
  function cCrumbs() {
    const L = [];
    if (Wz.W.mode !== 'wizard') L.push(['game', t('crGame'), gameVal()]);
    if (C.step !== 'game') L.push(['paint', t('crOutfit'), !C.r ? '…' : C.r.name + (C.top ? ' · ' + topLab(C.top) + (C.top.j ? ' · ' + t('pantsN', C.bot) : '') : '')]);
    if (C.step === 'pick') L.push(['pick', t('stExample'), '']);
    if (C.step === 'copy') L.push(['copy', t('stCopy'), '']);
    if (C.step === 'done') L.push(['done', t('crDone'), '']);
    crumbs('c', L, C.step);
  }
  function cRender() {
    if (!E.game && Wz.W.mode === 'wizard') E.game = 'disc';
    if (C.step === 'game' && E.game) C.step = 'paint';
    if (C.step !== 'game' && (!C.r || !C.top || !S.cur || S.cur.s !== slotOf())) { if (!cRender.busy) { cRender.busy = true; cGo(C.step).finally(() => (cRender.busy = false)); } return; }
    cCrumbs();
    if (C.step === 'paint') { park(); ED.c.box.hidden = true; ED.c.ws.hidden = false; $('#title').textContent = S.cur ? S.cur.r.name + ' — ' + App.slotLabel(S.cur.s) : ''; fillPick(); return; }
    ({ game: () => gameQ('c'), pick: cPick, copy: cCopy, done: cDone })[C.step]();
  }
  // ---------- the lists left of the rider: Rider, Haut (or Tenue), Bas, and « Partir de… »; a click zooms on the part
  const PK = (() => {
    const col = mk('div', 'col pcol'); col.id = 'cpick';
    // Haut / Bas: lists of buttons, each with a little picture of the outfit (top or bottom of its 3D picture)
    const blk = (id) => { const d = mk('div', 'pblk'), h = mk('div', 'plab'), s = mk('div', 'blist clist'); s.id = id; s.setAttribute('role', 'listbox'); h.id = id + 'L'; s.setAttribute('aria-labelledby', h.id); d.append(h, s); col.append(d); return { d, h, s }; };
    const R = blk('pkR'), T = blk('pkT'), Bo = blk('pkB'), acts = mk('div', 'pacts'); col.append(acts);
    R.s.remove(); R.icons = mk('div', 'ricons'); R.d.append(R.icons);
    $('#work').prepend(col);
    return { R, T, B: Bo, acts };
  })();
  // the rider's stats, as on the game's BOARDER screen: MAIN_SEL.BIN's table (7 riders x 6 s16, copied at run time to
  // D_8007B328; 84 bytes at a place of each version, checked by their CRC); Jicchi, Nick, Kelly: the Remix's own
  // (remix/crew.py STAT_BARS, shown by the mod crew)
  const RST_AT = [128024, 127928], RST_CRC = 0x55d73f59, RST_LAB = ['JUMP', 'TECHNIQUE', 'POWER', 'BALANCE', 'QUICKNESS', 'MAXSPEED'];
  const RST_CREW = [[3, 4, 4, 6, 6, 8], [2, 4, 6, 4, 8, 6], [6, 8, 6, 6, 4, 4]], RST_BAR = [['#80feff', '#0000fe'], ['#c0fec0', '#00fe00'], ['#ff8080', '#fe0000']];
  let rstP = null, rstG = -1;
  const rstTable = () => { if (!S.disc) return Promise.resolve(null);
    if (rstG !== S.discGen) { rstG = S.discGen; rstP = S.disc.readFile('/MAIN_SEL.BIN').then((m) => { for (const o of RST_AT) { const t6 = m.subarray(o, o + 84);
      if (t6.length === 84 && S.disc.crc32(t6) === RST_CRC) { const v = new DataView(t6.buffer, t6.byteOffset, 84); return (r, n) => v.getInt16(r * 12 + n * 2, true); } } return null; }).catch(() => null); }
    return rstP; };
  const RS = mk('div', 'rstats'); $('#view').append(RS);
  async function riderStats(r) {
    RS.innerHTML = ''; RS.hidden = true; if (!r) return;
    const k = RIDERS.indexOf(r), f = r.crew != null ? (rr, n) => RST_CREW[r.crew][n] : await rstTable(); if (C.r !== r || !f) return;
    RST_LAB.forEach((lab, n) => { const v = Math.max(0, Math.min(10, f(k, n))), row = mk('div', 'bsr'), bar = mk('div', 'bsb');
      bar.style.setProperty('--a', RST_BAR[n % 3][0]); bar.style.setProperty('--b', RST_BAR[n % 3][1]);
      for (let i = 0; i < 10; i++) bar.append(mk('i', i < v ? 'f' : null)); row.append(mk('span', null, lab), bar); RS.append(row); });
    RS.hidden = false;
  }
  const sameTop = (a, b) => !!(a && b && (a.j ? a.j === b.j : a.s === b.s));
  const topDot = (r, tp) => (tp.j ? r.slots.some((x) => isCombo(x) && x.lab[1] === tp.j && painted(x)) : painted(tp.s));
  const narrow = matchMedia('(max-width:900px)');
  async function pickGo(focus) { S.setFocus(focus); await App.selectSlot(C.r, slotOf()); fillPick(); cCrumbs(); }
  const pickRider = (r) => { if (r === C.r) return; C.r = r; C.top = tops(r)[0]; C.bot = 1; pickGo('all'); };
  // a row: the picture (jacket: top half of the outfit with pants 1; pants: bottom half with the chosen jacket), the name
  const row = (list, txt, on, s, part, go) => {
    const b = mk('button', 'brow crow' + (on ? ' on' : '')); b.type = 'button'; b.setAttribute('role', 'option'); b.setAttribute('aria-selected', !!on); b.title = txt;
    const ic = mk('span', 'cth ' + part); b.append(ic, mk('span', 'bnm', txt)); b.onclick = go; list.append(b);
    const p = s && pic(C.r, s); if (p) p.then((u) => u && crop(u, part)).then((c) => c && ic.append(c));
  };
  // the part of the outfit's picture: the rider's box (opaque pixels), then its middle (jacket), its bottom (pants) or all
  const crop = (u, part) => new Promise((ok) => { const im = new Image(); im.onload = () => {
    const w = im.width, h = im.height, c0 = mk('canvas'); c0.width = w; c0.height = h; const x0 = c0.getContext('2d'); x0.drawImage(im, 0, 0);
    const a = x0.getImageData(0, 0, w, h).data; let l = w, r = -1, tp = h, bt = -1;
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) if (a[(y * w + x) * 4 + 3] > 40) { if (x < l) l = x; if (x > r) r = x; if (y < tp) tp = y; if (y > bt) bt = y; }
    if (r < 0) return ok(null);
    const H = bt - tp + 1, [f0, f1] = part === 'up' ? [0.16, 0.52] : part === 'down' ? [0.5, 1] : [0, 1], y0 = tp + H * f0, sz = Math.max(H * (f1 - f0), (r - l + 1) * (part === 'all' ? 1 : 0.6));
    const cx = (l + r) / 2, c = mk('canvas'); c.width = c.height = 60; const x = c.getContext('2d'); x.imageSmoothingQuality = 'high';
    x.drawImage(im, cx - sz / 2, part === 'all' ? tp + H / 2 - sz / 2 : y0 + (H * (f1 - f0) - sz) / 2, sz, sz, 0, 0, 60, 60); ok(c); };
    im.onerror = () => ok(null); im.src = u; });
  function fillPick() {
    const r = C.r; if (!r) return; riderStats(r);
    PK.R.h.textContent = t('crRider') + ' · ' + r.name; PK.R.icons.innerHTML = '';
    RIDERS.forEach((x) => { const b = mk('button', 'ricon' + (x === r ? ' on' : '')); b.type = 'button'; b.title = x.name; b.setAttribute('aria-label', x.name); b.setAttribute('aria-pressed', x === r);
      b.style.setProperty('--rc', RCOL[x.id] || '#8fd3ff'); b.append(mk('span', 'rlet', x.name[0]));
      const F = faces(), k = RIDERS.indexOf(x); if (F) F.then((L) => { const src = L && L[k]; if (!src) return; const im = new Image(); im.alt = ''; im.src = src; b.querySelector('.rlet').replaceWith(im); });
      if (x.slots.some(painted)) b.append(mk('span', 'qdot')); b.onclick = () => pickRider(x); PK.R.icons.append(b); });
    const combo = r.slots.some(isCombo);
    PK.T.h.textContent = t(combo ? 'crTop' : 'crOutfit'); PK.T.s.innerHTML = '';
    tops(r).forEach((tp) => row(PK.T.s, topLab(tp) + (topDot(r, tp) ? '  •' : ''), sameTop(tp, C.top), slotOf(r, tp, tp.j ? (sameTop(tp, C.top) ? C.bot : 1) : 1), tp.j ? 'up' : 'all',
      () => { C.top = tp; pickGo(tp.j ? 'top' : 'all'); }));
    PK.B.d.hidden = !(C.top && C.top.j); PK.B.h.textContent = t('crBot'); PK.B.s.innerHTML = '';
    if (C.top && C.top.j) [1, 2, 3].forEach((p) => row(PK.B.s, t('pantsN', p) + (painted(slotOf(r, C.top, p)) ? '  •' : ''), p === C.bot, slotOf(r, C.top, p), 'down', () => { C.bot = p; pickGo('bot'); }));
    const all = examples(), ex = all.filter((x) => !needsDisc(x)); probe(all, () => C.step === 'paint' && fillPick());
    const A = PK.acts; A.innerHTML = ''; A.append(mk('h4', null, t('pickFrom')));
    const btn = (txt, tip, f, off) => { const b = mk('button', null, txt); b.type = 'button'; b.title = tip; b.disabled = !!off; b.onclick = f; A.append(b); };
    const mine = ex.filter((x) => x.rider === r.id).length;
    btn('★ ' + t('stExample'), mine ? t('stExampleSub', mine, r.name) : ex.length ? t('stExampleNone', r.name, ex.length) : t('stExampleDisc', all.filter((x) => x.rider === r.id).length, r.name), () => { C.all = null; cGo('pick'); }, !ex.length);
    if (S.cur && copyable(r).length) btn('⧉ ' + t('stCopy'), t('stCopySub', r.name), () => cGo('copy'));
    btn('◻ ' + t('stBlank'), t('stBlankSub'), () => App.blankSlot());
  }
  // the community gallery (galerie.js: galerie/index.json, creations checked by the owner), read once
  const COMM = { tenue: [], planche: [] };
  if (window.Galerie) for (const ty of ['tenue', 'planche']) Galerie.chargerIndex('galerie/', { type: ty }).then((l) => { COMM[ty] = l; if (l.length) rerender(); }).catch(() => {});
  const examples = () => {   // the site's examples, the folder's outfits (customcostumes/), the community's
    const L = (S.skinIdx || []).map((k) => ({ src: 'site', rider: k.rider, slot: k.slot, name: (I18N.lang === 'en' && k.name_en) || k.name, author: k.author, json: () => fetchJson('skins/' + k.file), key: 'site:' + k.file }));
    // a copy of one of the site's examples in the folder (the PC kit puts them there) is shown once, as the example
    const isEx = (c) => (S.skinIdx || []).some((k) => k.file === c.file && k.name === c.j.name && k.slot === c.slot);
    if (St.G) St.G.costumes.filter((c) => !isEx(c)).forEach((c) => L.push({ src: 'mine', rider: c.j.rider, slot: c.slot, name: c.name, file: c.file, json: async () => c.j, key: 'mine:' + c.file }));
    COMM.tenue.forEach((c) => L.push({ src: 'comm', rider: c.rider, slot: c.slot, name: c.name, author: c.author, comm: c, key: 'comm:' + c.dir }));
    return L.filter((x) => RIDERS.some((r) => r.id === x.rider && r.slots.some((s) => s.id === x.slot)));
  };
  // an example that recolours the game's own texture (a "recipe") can only be seen and used with the disc
  const RC = new Map(), needsDisc = (x) => !S.disc && RC.get(x.key) === true;
  const probe = (list, again) => { const todo = list.filter((x) => !x.comm && !RC.has(x.key)); if (S.disc || !todo.length) return;
    Promise.all(todo.map((x) => x.json().then((j) => RC.set(x.key, !!j.recipe)).catch(() => RC.set(x.key, false)))).then(again); };
  const JS = new Map(); const fetchJson = (u) => { if (!JS.has(u)) JS.set(u, fetch(u).then((r) => r.json())); return JS.get(u); };
  function cPick() {
    const r = C.r, all = examples(), shown = C.all ?? !all.some((x) => x.rider === r.id && !needsDisc(x));   // the others' when this rider has none usable
    const list = (shown ? all : all.filter((x) => x.rider === r.id)).sort((a, b) => needsDisc(a) - needsDisc(b));
    probe(all, () => C.step === 'pick' && cRender());
    const cards = list.map((x) => {
      const xr = RIDERS.find((y) => y.id === x.rider), xs = xr.slots.find((y) => y.id === x.slot);
      const img = x.comm ? x.comm.vignette : S.disc ? (TC.get('ex|' + S.discGen + '|' + x.key) || TC.set('ex|' + S.discGen + '|' + x.key, x.json().then((j) => App.skinOver(j, xr, xs)).then((o) => (o ? App.thumb(xr, xs, o) : null)).catch(() => null)).get('ex|' + S.discGen + '|' + x.key))
        : x.json().then((j) => j.png || null).catch(() => null);
      return { img, svg: riderSvg(xr), title: x.name, sub: needsDisc(x) ? t('exNeedDisc') : (x.author ? t('byA', x.author) + ' · ' : '') + xr.name + ' — ' + App.slotLabel(xs), disabled: needsDisc(x), tag: t(x.src === 'mine' ? 'tagMine' : x.src === 'comm' ? 'tagComm' : 'tagExample'),
        go: async () => {
          if (x.comm) { const { rgba } = await Galerie.chargerCalque(x.comm); await App.selectSlot(xr, xs); App.applyOver(Galerie.enSurcouche(rgba)); }
          else { const j = await x.json(); await App.applySkin(j, x.file ? { file: x.file } : null); }
          syncC(); C.step = 'paint'; cRender(); } };
    });
    const others = all.length - all.filter((x) => x.rider === r.id).length;
    const foot = [note(t('pickNote'))];
    if (others) foot.push(link(shown ? t('pickOnly', r.name) : t('pickAll', others), () => { C.all = !shown; cPick(); }));
    foot.push(link('◀ ' + t('goBack'), () => cGo('paint')));
    q('c', { h: shown ? t('qPickAll') : t('qPick', r.name), p: S.disc ? '' : t('pickNoDisc'), kind: 'tall', cards, foot });
  }
  const copyable = (r) => r.slots.filter((s) => s !== S.cur.s && (S.disc || painted(s)));   // without the disc, they are all the same mannequin
  function cCopy() {
    const r = C.r, cur = S.cur.s;
    q('c', { h: t('qCopy', App.slotLabel(cur)), p: t('qCopyP'), kind: 'tall', cards: copyable(r).map((s) => ({
      img: pic(r, s), svg: riderSvg(r), title: App.slotLabel(s).split(' · ')[0], sub: App.slotLabel(s).split(' · ')[1] || '', dot: painted(s), go: async () => { await App.copyFrom(r, s); C.step = 'paint'; cRender(); } })),
      foot: [link('◀ ' + t('goBack'), () => cGo('paint'))] });
  }
  function cDone() {
    const r = C.r, s = S.cur.s, G = St.G, inst = Wz.W.mode === 'wizard', psxWiz = inst && Wz.W.target === 'psx', any = Object.values(S.slots).some((x) => x.dirty);
    const cards = [];
    if (!inst || Wz.W.target === 'pc') cards.push({ svg: I.pc, rec: true, tag: t('tagPC'), title: t('doPC'), sub: G && G.handle ? t('doPCDir', G.name) : t('doPCSub'), disabled: !S.cur.dirty,
      go: async () => { const x = await App.saveSkin(true); if (x && x.how && x.how !== 'cancel') { C.saved = true; $('#skinWhere').hidden = false; } } });
    if (psxWiz) cards.push({ svg: I.psx, rec: true, tag: 'PlayStation', title: t('doPSXWiz'), sub: t('doPSXWizSub'), go: () => Wz.next() });
    else if (!inst) cards.push({ svg: I.psx, tag: 'PlayStation', title: t('doPSX'), sub: S.disc ? t('doPSXSub') : t('doPSXNeed'), disabled: !S.disc || !any, go: () => App.openBuild() });
    cards.push({ svg: I.file, title: t('doFile'), sub: t('doFileSub'), disabled: !S.cur.dirty, go: () => App.saveSkin(false) });
    if (window.Galerie) cards.push({ svg: I.share, tag: t('tagComm'), title: t('doShare'), sub: t('doShareSub'), disabled: !S.cur.dirty, go: shareC });
    const w = $('#skinWhere'); w.hidden = !C.saved;
    q('c', { h: t('qDone'), p: S.cur.dirty ? t('qDoneP', r.name, App.slotLabel(s)) : t('qDoneNone'), kind: 'big', cards,
      foot: [w, link('◀ ' + t('backPaint'), () => cGo('paint')), link(t('another'), () => cGo('paint'))] });
  }
  $('#cDone').onclick = () => cGo('done');
  // « Partager ma création » (galerie.js): a file (only the painted pixels) is downloaded, the GitHub form opens
  async function who(name) {   // -> [name, author] or null
    let au = ''; try { au = localStorage.getItem('cb2author') || ''; } catch (e) {}
    const f = mk('div'); f.innerHTML = '<p class="mut"></p><label></label><input type="text" maxlength="40"><label></label><input type="text" maxlength="30">';
    f.children[0].textContent = t('shareHow'); f.children[1].textContent = t('shareName'); f.children[2].value = name || ''; f.children[3].textContent = t('authorLbl'); f.children[4].value = au;
    const r = await S.dialog(t('doShare'), f, [[t('cancel'), null], [t('shareGo'), () => [f.children[2].value.trim(), f.children[4].value.trim()], true]]);
    if (r) try { localStorage.setItem('cb2author', r[1]); } catch (e) {}
    return r;
  }
  async function shareC() {
    const sl = S.cur, w = await who((sl.meta && sl.meta.name) || ''); if (!w) return;
    const calque = sl.blank ? Galerie.exporterCalque(sl.over, null) : Galerie.exporterCalque(App.composite(), sl.orig);
    const r = await Galerie.partager(calque, { type: 'tenue', rider: sl.r.id, slot: sl.s.id, partie: 'tout', base: sl.blank ? 'vierge' : 'original:' + sl.s.id, name: w[0], author: w[1] });
    App.say(t('shareDone', r.fichier));
  }
  async function shareB() {
    const w = await who($('#bName').value.trim()); if (!w) return;
    const k = BD.baseIdx, base = k != null && BD.origs[k] ? BD.origs[k].rgba : Galerie.fondNeutre('planche');
    const r = await Galerie.partager(Galerie.exporterCalque(BD.rgba, base), { type: 'planche', style: +$('#bStyle').value, boardType: +$('#bType').value,
      base: k != null ? 'original:' + k : 'vierge', name: w[0], author: w[1] });
    App.say(t('shareDone', r.fichier));
  }

  // ---------- Board Editor
  const B2C = (rgba) => {   // a board as a picture: the top face above the bottom one, both rounded like the game's
    const src = mk('canvas'); src.width = Board.W; src.height = Board.H; src.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(rgba), Board.W, Board.H), 0, 0);
    const c = mk('canvas'); c.width = 270; c.height = 84; const x = c.getContext('2d'); x.imageSmoothingEnabled = false;
    for (const k of [0, 1]) { x.save(); x.beginPath(); x.roundRect(2, 2 + k * 42, 266, 38, 19); x.clip(); x.drawImage(src, 0, k * 32, 128, 32, 2, 2 + k * 42, 266, 38); x.restore(); }
    return c;
  };
  // « Planche de ma carte mémoire » : the board of the game's own editor (BOARD EDIT, the « mode board perso »), kept on
  // the player's memory card (file BESCES-00992BOARD1 / BASCUS-94358BOARD1), read here in the page, nothing is sent.
  // It goes into the workshop with a place of the game proposed (the cb2slot of the PC export, the slot grid of the
  // Remix): design 6 of its style, or the next free one going down, then the style's SPECIAL (like the PC port's
  // planche_carte_place=auto, which lays the card's board by itself)
  function cardPick() {
    const inp = mk('input'); inp.type = 'file'; inp.accept = CARDX;
    inp.onchange = async () => {
      const f = inp.files[0]; if (!f) return;
      const c = Board.cardFrom(new Uint8Array(await f.arrayBuffer())); if (!c) return App.say(t('bNotCard'));
      const file = Board.readFile(c, Board.NAMES.eu) || Board.readFile(c, Board.NAMES.us);
      if (!file) { BD.setCard(c, f.name, true); fillBoards(); return App.say(t('boardNone', f.name)); }
      let d; try { d = Board.decode(file); } catch (e) { BD.setCard(c, f.name, true); return App.say(t('boardBad', f.name)); }
      BD.setCard(c, f.name);   // into the editor, with the style and the type kept on the card
      const st = d.style < 3 ? d.style : 0, taken = new Set(BD.placedList().map((x) => x.slot));
      const slot = [5, 4, 3, 2, 1, 0].map((k) => st * 6 + k).concat(18 + st).find((x) => !taken.has(x)) ?? st * 6 + 5;
      $('#bSlot').value = slot; $('#bSlot').dispatchEvent(new Event('change')); $('#bType').value = d.type;
      $('#bName').value = t('bCardName'); paint({ name: t('bCardName'), k: 'card' });
      App.say(t('bFromCardOk', f.name, Board.slotName(slot).toUpperCase()));
    };
    inp.click();
  }
  const cardBoard = () => { const c = BD.card; if (!c) return null; const f = Board.readFile(c, Board.NAMES.eu) || Board.readFile(c, Board.NAMES.us); if (!f) return null; try { return { ...Board.decode(f), name: BD.cardName, file: null }; } catch (e) { return null; } };
  async function bGo(step) { if (step === 'board' || step === 'start') step = 'paint'; B.step = step; bRender(); }
  function bRender() {
    if (!E.game && Wz.W.mode === 'wizard') E.game = 'disc';
    if (B.step === 'game' && E.game) B.step = 'paint';
    const L = [];
    if (Wz.W.mode !== 'wizard') L.push(['game', t('crGame'), gameVal()]);
    if (B.step !== 'game') L.push(['paint', t('crBoard'), B.pick ? B.pick.name : t('bNewShort')]);
    if (B.step === 'done') L.push(['done', t('crDone'), '']);
    crumbs('b', L, B.step);
    if (B.step === 'paint') { park(); ED.b.box.hidden = true; ED.b.ws.hidden = false; fillBoards(); requestAnimationFrame(BD.fitFaces); return; }
    ({ game: () => gameQ('b'), done: bDone })[B.step]();
  }
  // ---------- the lists left of the board (a little picture of each board next to its name): the game's boards, one
  // style at a time, then YOURS apart (your files, the card, the Remix's examples, the community's). Above the two
  // faces, the showcase of the game's BOARD screen: the board upright and leaning, turning on its length (top, then
  // bottom), with its stats.
  const STC = ['#6888a8', '#70a888', '#988088', '#a8905a', '#9a7ab8'];   // + the riders' tab   // the style banners of the game's BOARD screen (FREESTYLE ALL-AROUND ALPINE)
  const BK = (() => {
    const col = mk('div', 'col pcol bpcol'); col.id = 'bpick';
    const blk = (k) => { const d = mk('div', 'pblk'), h = mk('div', 'plab'), l = mk('div', 'blist'); l.setAttribute('role', 'listbox'); h.dataset.k = k; d.append(h, l); col.append(d); return { d, h, l }; };
    const G = blk('bListGame'), M = blk('bListMine'); M.d.classList.add('mine');
    G.seg = mk('span', 'seg bseg'); G.h.after(G.seg);   // the 3 styles, one at a time (like the game's BOARD screen)
    [...Board.STYLES, 'Riders', 'Edit'].forEach((n, i) => { const b = mk('button', null, n); b.type = 'button'; b.dataset.s = i; b.style.setProperty('--sc', STC[i]); b.onclick = () => { B.gs = i; fillBoards(); }; G.seg.append(b); });   // 4th: the boards of Jicchi, Nick, Kelly
    const acts = mk('div', 'pacts'); col.append(acts);
    $('#bwork').prepend(col);
    const show = mk('div', 'bshow'), pc = mk('canvas'), info = mk('div', 'bstats'); pc.width = 190; pc.height = 190; show.append(pc, info); $('#faces').prepend(show);
    return { pc, info, G, M, acts };
  })();
  // the stats of the game (MAXSPEED, RESPONSE, STABILITY for each style and type, SPECIAL = type 4), read from
  // MAIN_SEL.BIN of the player's disc: 72 bytes at a place of each version, checked by their CRC
  const STAT_AT = [128852, 128752], STAT_CRC = 0x18592bf9;
  let statP = null, statG = -1;
  function stats() {
    if (!S.disc) return null;
    if (statG !== S.discGen) { statG = S.discGen; statP = S.disc.readFile('/MAIN_SEL.BIN').then((m) => {
      for (const o of STAT_AT) { const t6 = m.subarray(o, o + 72); if (t6.length === 72 && S.disc.crc32(t6) === STAT_CRC) { const v = new DataView(t6.buffer, t6.byteOffset, 72); return (s, ty, n) => v.getInt16(s * 24 + ty * 6 + n * 2, true); } }
      return null; }).catch(() => null); }
    return statP;
  }
  const BAR = [['#80feff', '#0000fe'], ['#c0fec0', '#00fe00'], ['#ff8080', '#fe0000']];   // bar gradients, as on that screen
  async function showStats() {
    const I = BK.info, st = +($('#bStyle') || {}).value || 0, pk = B.pick && /^g\d+$/.test(B.pick.k || '') && BD.origs[+B.pick.k.slice(1)];
    const ty = pk && pk.special ? 3 : +($('#bType') || {}).value || 0;
    I.innerHTML = ''; const ban = mk('div', 'bban', Board.STYLES[st].toUpperCase()); ban.style.setProperty('--sc', STC[st]); I.append(ban, mk('div', 'btyp', ty === 3 ? '★ SPECIAL' : 'TYPE-' + (ty + 1)));
    const f = await stats(); if (+($('#bStyle') || {}).value !== st && $('#bStyle')) return;
    if (!f) { I.append(mk('p', 'mut small', t(S.disc ? 'bStatsNo' : 'bStatsDisc'))); return; }
    ['MAXSPEED', 'RESPONSE', 'STABILITY'].forEach((lab, n) => { const v = Math.max(0, Math.min(10, f(st, ty, n))), row = mk('div', 'bsr'), bar = mk('div', 'bsb');
      bar.style.setProperty('--a', BAR[n][0]); bar.style.setProperty('--b', BAR[n][1]); bar.style.setProperty('--v', v);
      for (let k = 0; k < 10; k++) bar.append(mk('i', k < v ? 'f' : null)); row.append(mk('span', null, lab), bar); I.append(row); });
  }
  for (const id of ['bStyle', 'bType']) { const e = $('#' + id); if (e) e.addEventListener('change', showStats); }
  // the board turning: one face at a time, its width following the cosine of the angle (a turn on its length)
  let BF = null, bLast = -1;
  const faceC = (rgba, k) => { const c = mk('canvas'); c.width = Board.W; c.height = Board.H / 2; c.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(rgba.slice(k * Board.W * Board.H * 2, (k + 1) * Board.W * Board.H * 2)), Board.W, Board.H / 2), 0, 0); return c; };
  (function spin(now) {
    const pc = BK.pc;
    if (pc.offsetParent) {
      if (BD.ver !== bLast) { bLast = BD.ver; BF = [faceC(BD.rgba, 0), faceC(BD.rgba, 1)]; }
      const x = pc.getContext('2d'), Wc = pc.width, Hc = pc.height, L = 168, Wd = 46, a = (now || 0) / 1000 * Math.PI * 2 / 4.5, s = Math.cos(a), w = Math.max(1.5, Wd * Math.abs(s));
      x.clearRect(0, 0, Wc, Hc); x.save(); x.translate(Wc / 2, Hc / 2); x.rotate(-0.36); x.rotate(Math.PI / 2);   // upright, leaning left, nose up
      x.fillStyle = 'rgba(0,0,0,.35)'; x.beginPath(); x.roundRect(-L / 2 + 3, -w / 2 + 4, L, w, w / 2); x.fill();     // its shadow
      x.beginPath(); x.roundRect(-L / 2, -w / 2, L, w, w / 2); x.save(); x.clip(); x.imageSmoothingEnabled = false;
      x.drawImage(BF[s >= 0 ? 0 : 1], -L / 2, -w / 2, L, w);
      x.fillStyle = `rgba(0,0,0,${(1 - Math.abs(s)) * 0.45})`; x.fillRect(-L / 2, -w / 2, L, w); x.restore();
      x.strokeStyle = 'rgba(0,0,0,.5)'; x.lineWidth = 1.5; x.stroke(); x.restore();
      x.font = '700 10px ' + getComputedStyle(document.body).fontFamily; x.fillStyle = 'rgba(232,244,255,.75)'; x.textAlign = 'center';
      x.fillText(t(s >= 0 ? 'top' : 'bottom'), Wc / 2, Hc - 4);
    }
    requestAnimationFrame(spin);
  })();
  const paint = (pick) => { B.pick = pick; B.step = 'paint'; bRender(); };
  const thumb = (rgba) => { const c = faceC(rgba, 0), o = mk('canvas'); o.width = 64; o.height = 16; const x = o.getContext('2d'); x.imageSmoothingEnabled = false;
    x.beginPath(); x.roundRect(0, 0, 64, 16, 8); x.clip(); x.drawImage(c, 0, 0, 64, 16); o.className = 'bth'; return o; };
  function fillBoards() {
    const G = BK.G, M = BK.M; G.h.textContent = t('bListGame'); M.h.textContent = t('bListMine');
    const add = (list, name, pic, go, on) => { const b = mk('button', 'brow' + (on ? ' on' : '')); b.type = 'button'; b.setAttribute('role', 'option'); b.setAttribute('aria-selected', !!on); b.title = name;
      if (pic instanceof HTMLElement) b.append(pic); else { const e = mk('span', 'bth'); b.append(e); if (pic) { const im = new Image(); im.alt = ''; im.className = 'bth'; im.src = pic; e.replaceWith(im); } }
      b.append(mk('span', 'bnm', name)); b.onclick = () => { for (const l of [BK.G.l, BK.M.l]) l.querySelectorAll('.brow.on').forEach((r) => { r.classList.remove('on'); r.setAttribute('aria-selected', false); }); b.classList.add('on'); b.setAttribute('aria-selected', true); Promise.resolve(go()).catch((e) => App.say(e.message)); };
      list.append(b); };
    const grp = (list, k) => list.append(mk('div', 'bgh', t(k)));
    G.l.innerHTML = '';
    if (B.gs == null) B.gs = B.pick && /^g\d+$/.test(B.pick.k) && BD.origs[+B.pick.k.slice(1)] ? BD.origs[+B.pick.k.slice(1)].style : 0;
    G.seg.querySelectorAll('button').forEach((x) => x.classList.toggle('on', +x.dataset.s === B.gs));
    const edTab = G.seg.querySelector('[data-s="4"]'); edTab.textContent = t('bTabEd'); edTab.title = t('bTabEdTip');
    BD.origs.forEach((o, idx) => { if (o.style !== B.gs) return;   // its 6 boards, then its SPECIAL board
      const name = o.special ? '★ SPECIAL' : Board.STYLES[o.style] + ' ' + (o.n + 1);
      add(G.l, name, thumb(o.rgba), () => { BD.load({ rgba: o.rgba, style: o.style, type: 0, name: '', origIdx: idx }); paint({ name: o.special ? 'SPECIAL ' + Board.STYLES[o.style] : name, k: 'g' + idx }); }, B.pick && B.pick.k === 'g' + idx); });
    if (B.gs === 3) BD.cpu.forEach((o, k) => add(G.l, o.name, thumb(o.rgba), () => { BD.load({ rgba: o.rgba, style: 0, type: 0, name: o.name }); paint({ name: o.name, k: 'r' + k }); }, B.pick && B.pick.k === 'r' + k));
    if (B.gs === 4) BD.editor.forEach((o) => add(G.l, 'BASE DESIGN No.' + o.n, thumb(o.rgba), () => { BD.load({ rgba: o.rgba, style: 0, type: 0, name: '' }); paint({ name: 'BASE DESIGN No.' + o.n, k: 'e' + o.n }); }, B.pick && B.pick.k === 'e' + o.n));   // the base designs of the game's BOARD EDIT
    if (!(B.gs === 3 ? BD.cpu : B.gs === 4 ? BD.editor : BD.origs).length) G.l.append(mk('p', 'mut small', t(S.disc ? 'bListWait' : 'bListNoDisc')));
    M.l.innerHTML = '';
    const own = (x, k) => () => { const name = x.name || t('bNameDef'); BD.load(x, !x.file); paint({ name, mine: true, b: x, copy: !x.file, k }); };
    // the folder's copies of the Remix examples (same pixels, give or take the canvas's anti-aliasing of another
    // browser) stay in « Exemples du Remix » only
    const exPx = BD.EX.map((k) => BD.exRGBA(k));
    const same = (a, b) => { if (!a || a.length !== b.length) return false; let d = 0; for (let i = 0; i < a.length; i++) d += Math.abs(a[i] - b[i]); return d < a.length * 2; };
    const mine = (St.G ? St.G.boards : []).filter((x) => !exPx.some((e) => same(x.rgba, e))), cb = cardBoard();
    if (mine.length || cb) { grp(M.l, 'bGrpMine'); mine.forEach((x, i) => add(M.l, x.name || x.file || t('bNameDef'), x.rgba ? thumb(x.rgba) : null, own(x, 'm' + i), B.pick && B.pick.k === 'm' + i));
      if (cb) add(M.l, (cb.name || t('bNameDef')) + ' · ' + t('tagCard'), cb.rgba ? thumb(cb.rgba) : null, own(cb, 'card'), B.pick && B.pick.k === 'card'); }
    grp(M.l, 'bGrpEx');
    BD.EX.forEach((k, j) => { const name = t('ex' + k[0].toUpperCase() + k.slice(1)); add(M.l, name, thumb(exPx[j]), () => { BD.load({ rgba: BD.exRGBA(k), style: 0, type: 0, name }); paint({ name, k: 'x' + k }); }, B.pick && B.pick.k === 'x' + k); });
    if (COMM.planche.length) { grp(M.l, 'tagComm'); COMM.planche.forEach((c, i) => add(M.l, c.name + ' · ' + c.author, c.vignette, async () => {
      const { rgba } = await Galerie.chargerCalque(c), m = /^original:(\d+)$/.exec(c.base || ''), o = m && BD.origs[+m[1]];
      BD.load({ rgba: Galerie.recomposer(o ? o.rgba : Galerie.fondNeutre('planche'), rgba), style: c.style || 0, type: c.boardType || 0, name: c.name, origIdx: o ? +m[1] : null }); paint({ name: c.name, k: 'c' + i }); }, B.pick && B.pick.k === 'c' + i)); }
    const A = BK.acts; A.innerHTML = '';
    const btn = (txt, tip, f) => { const b = mk('button', null, txt); b.type = 'button'; b.title = tip; b.onclick = f; A.append(b); };
    btn('＋ ' + t('bNew'), t('bNewSub'), () => { BD.blank(); paint({ name: t('bNewShort'), k: 'new' }); });
    btn('▣ ' + t('bFromCard'), t('bFromCardSub'), cardPick);
    if (B.pick && B.pick.mine && B.pick.b && B.pick.b.file && !B.pick.copy) btn('⧉ ' + t('bCopy'), t('bCopySub'), () => { BD.load(B.pick.b, true); B.pick.copy = true; B.pick.name = t('bCopyOf', B.pick.name); bRender(); });
    showStats();
  }
  narrow.addEventListener('change', () => B.step === 'paint' && fillBoards());
  function bDone() {
    const G = St.G, inst = Wz.W.mode === 'wizard', psx = $('#bPsx');
    const cards = [];
    if (!inst || Wz.W.target === 'pc') cards.push({ svg: I.pc, rec: true, tag: t('tagPC'), title: t('doPCb'), sub: G && G.handle ? t('doPCDirB', G.name) : t('doPCSubB'), go: () => BD.savePC() });
    if (!inst || Wz.W.target === 'psx') cards.push({ svg: I.psx, rec: inst, tag: 'Remix', title: t('doSlot'), sub: t('doSlotSub'), go: () => { SL.hidden = false; slotGrid(); layout('b'); } });
    cards.push({ svg: I.file, title: t('doPng'), sub: t('doPngSub'), go: () => $('#bExport').click() });
    if (window.Galerie) cards.push({ svg: I.share, tag: t('tagComm'), title: t('doShare'), sub: t('doShareSub'), go: shareB });
    psx.hidden = true; SL.hidden = !BD.placedList().length; slotGrid();
    q('b', { h: t('qDoneB'), p: t('qDonePB'), kind: 'big', cards, head: [$('#bMeta')],
      foot: [SL, $('#bPCInfo'), link('◀ ' + t('backPaint'), () => bGo('paint')), link(t('anotherB'), () => bGo('paint'))] });
  }
  // ---------- our boards in the game: the 21 places of the game's BOARD screen (3 styles x 6 designs, then the SPECIAL
  // of each style; a design serves the three types and MAX of its style). A click lays the board being edited there;
  // at the patch (Créer le Remix), app.js writes them into BOARD.DAT and the menus' picture (Board.placeBoards).
  const SL = mk('div', 'bslots'); SL.hidden = true;
  function slotGrid() {
    SL.innerHTML = ''; const g = mk('div', 'bsgrid'); g.append(mk('span'));
    Board.STYLES.forEach((n, i) => { const h = mk('b', 'bsh', ['FREESTYLE', 'ALL AROUND', 'ALPINE'][i]); h.style.setProperty('--sc', STC[i]); g.append(h); });
    const laid = new Map(BD.placedList().map((x) => [x.slot, x]));
    for (let r = 0; r < 7; r++) {
      g.append(mk('b', 'bsr', r < 6 ? t('bDesign', r + 1) : 'SPECIAL'));
      for (let st = 0; st < 3; st++) {
        const slot = r < 6 ? st * 6 + r : 18 + st, mine = laid.get(slot), o = BD.origs[slot], cell = mk('div', 'bscell' + (mine ? ' on' : ''));
        const b = mk('button'); b.type = 'button'; b.title = t('bSlotPut', Board.slotName(slot));
        const px = mine ? mine.rgba : o && o.rgba; if (px) b.append(thumb(px)); else b.append(mk('span', 'bth'));
        b.append(mk('small', null, mine ? mine.name || t('bNameDef') : t('bSlotOrig')));
        b.onclick = () => { if (!BD.origs.length) return App.say(t('bListNoDisc')); $('#bSlot').value = slot; $('#bSlot').dispatchEvent(new Event('change')); BD.place(slot, BD.rgba, $('#bName').value.trim() || (B.pick && B.pick.name) || t('bNameDef')); };
        cell.append(b);
        if (mine) { const x = mk('button', 'bsx', '↺'); x.type = 'button'; x.title = t('bSlotBack'); x.onclick = () => BD.unplace(slot); cell.append(x); }
        g.append(cell);
      }
    }
    const n = laid.size;
    SL.append(mk('p', 'mut small', t('bSlotHelp')), g, mk('p', 'small' + (n ? '' : ' mut'), n ? t('bSlotN', n) : t('bSlotNone')));
  }
  for (const ev of ['cb2:placed', 'cb2:boards']) document.addEventListener(ev, () => { if (!SL.hidden) slotGrid(); });
  $('#bDone').onclick = () => bGo('done');
  document.addEventListener('cb2:boards', () => { if (B.step === 'paint') fillBoards(); });

  // ---------- entering a pane, files dropped, language
  const here = () => (Wz.W.mode === 'studio' ? Wz.W.pos.studio : Wz.W.step);
  function rerender() {
    const s = here(); if (s === 'costumes' && C.step !== 'paint') cRender(); else if (s === 'boards' && B.step !== 'paint') bRender(); else if (s === 'costumes' || s === 'boards') (s === 'costumes' ? cCrumbs : bRender)();
  }
  function enter(s) { if (s === 'costumes') cRender(); else if (s === 'boards') bRender(); }
  document.addEventListener('cb2:edit', (e) => {   // a skin, a board, an image dropped: straight to the workshop
    if (!E.game) E.game = S.disc ? 'disc' : St.G ? 'folder' : 'none';
    if (e.detail.ed === 'costumes') { syncC(); C.step = 'paint'; if (here() === 'costumes') cRender(); }
    else { B.pick = B.pick || { name: $('#bName').value || t('bNameDef') }; B.step = 'paint'; if (here() === 'boards') bRender(); }
  });
  document.addEventListener('cb2:slot', () => { if (here() === 'costumes' && C.step === 'paint') { syncC(); cCrumbs(); fillPick(); } });
  I18N.onChange(() => { const s = here(); if (s === 'costumes' || s === 'boards') enter(s); });

  // music: its list cut into pages that fit (wizard.js's pager)
  $('#mList').dataset.cell = 40; $('#mList').dataset.minw = 440;
  Wz.pager($('#mList'), $('#mPager'), () => [...$('#mList').querySelectorAll('.mrow')]);

  window.CB2Editors = { enter, E, C, B };
  const s0 = here(); if (s0 === 'costumes' || s0 === 'boards') enter(s0);
})();
