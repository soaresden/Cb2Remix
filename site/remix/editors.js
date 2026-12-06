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
    const cards = [];
    if (S.disc) cards.push({ svg: I.disc, title: t('eqUseDisc'), sub: S.file.name, rec: true, go: () => answered(ed, 'disc') });
    cards.push({ cls: 'folder', svg: I.folder, title: t('eqFolder'), sub: t('eqFolderSub'), go: () => { wait = ed; St.pickFolder(); } });
    cards.push({ svg: I.disc, title: t('eqDisc'), sub: t('eqDiscSub'), go: () => pickFiles(ed) });
    cards.push({ svg: I.none, title: t('eqNone'), sub: t(ed === 'c' ? 'eqNoneSubC' : 'eqNoneSubB'), go: () => answered(ed, 'none') });
    const st = mk('p', 'gstat'); st.setAttribute('aria-live', 'polite');
    q(ed, { h: t('qGame'), p: t('qGameP'), kind: 'big', cards, foot: [st, mk('p', 'privacy', t('wPrivacy'))] });
  }
  function pickFiles(ed) {
    const inp = mk('input'); inp.type = 'file'; inp.multiple = true; inp.accept = '.chd,.cue,.bin,.img,.iso,.mcd,.srm,.mcr,.mc,.json,.cb2skin,.png,.jpg,.jpeg,.webp,.gif,.ini';
    inp.onchange = async () => { const fs = [...inp.files]; if (!fs.length) return; wait = ed; await St.take(fs); if (S.disc && wait === ed) answered(ed, 'disc'); };
    inp.click();
  }
  function answered(ed, how) {
    wait = null; E.game = how;
    if (ed === 'c') cGo('rider'); else bGo('board');
  }
  document.addEventListener('cb2:folder', () => { if (wait) answered(wait, 'folder'); else rerender(); });
  document.addEventListener('cb2:discs', () => { if (wait && S.disc) answered(wait, 'disc'); else rerender(); });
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
  function syncC() {   // the answers from the outfit being edited (a skin opened, an example applied)
    if (!S.cur) return; const s = S.cur.s; C.r = S.cur.r;
    if (isCombo(s)) { C.top = { j: s.lab[1] }; C.bot = s.lab[2]; } else { C.top = { s }; C.bot = 1; }
  }
  async function cGo(step) {
    if (step === 'start' || step === 'paint' || step === 'done' || step === 'pick' || step === 'copy') {   // an outfit is needed
      if (!C.r || !C.top) step = C.r ? 'top' : 'rider';
      else { const s = slotOf(); if (!S.cur || S.cur.s !== s) await App.selectSlot(C.r, s); }
    }
    C.step = step; cRender();
  }
  function cCrumbs() {
    const L = [];
    if (Wz.W.mode !== 'wizard') L.push(['game', t('crGame'), gameVal()]);
    if (C.step !== 'game') L.push(['rider', t('crRider'), C.r ? C.r.name : '…']);
    if (C.r && C.top && C.step !== 'rider') L.push(['top', tops(C.r).some((x) => x.j) ? t('crTop') : t('crOutfit'), topLab(C.top)]);
    else if (C.step === 'top') L.push(['top', t('crTop'), '…']);
    if (C.top && C.top.j && !['rider', 'top'].includes(C.step)) L.push(['bot', t('crBot'), C.step === 'bot' ? '…' : t('pantsN', C.bot)]);
    if (['start', 'pick', 'copy', 'paint', 'done'].includes(C.step)) L.push(['start', t('crStart'), '']);
    if (['paint', 'done'].includes(C.step)) L.push(['paint', t('crPaint'), '']);
    if (C.step === 'done') L.push(['done', t('crDone'), '']);
    const cur = C.step === 'pick' || C.step === 'copy' ? 'start' : C.step;
    crumbs('c', L, cur);
  }
  function cRender() {
    if (!E.game && Wz.W.mode === 'wizard') E.game = 'disc';
    if (C.step === 'game' && E.game) C.step = 'rider';
    if (['start', 'pick', 'copy', 'paint', 'done'].includes(C.step) && (!C.r || !C.top || !S.cur || S.cur.s !== slotOf())) { if (C.r && C.top && !cRender.busy) { cRender.busy = true; cGo(C.step).finally(() => (cRender.busy = false)); } else if (!C.r || !C.top) { C.step = C.r ? 'top' : 'rider'; cRender(); } return; }
    cCrumbs();
    if (C.step === 'paint') { park(); ED.c.box.hidden = true; ED.c.ws.hidden = false; $('#title').textContent = S.cur ? S.cur.r.name + ' — ' + App.slotLabel(S.cur.s) : ''; return; }
    ({ game: () => gameQ('c'), rider: cRider, top: cTop, bot: cBot, start: cStart, pick: cPick, copy: cCopy, done: cDone })[C.step]();
  }
  function cRider() {
    q('c', { h: t('qRider'), p: S.disc ? t('qRiderP') : t('qRiderPNo'), kind: 'tall', cards: RIDERS.map((r) => ({
      img: pic(r, r.slots[0]), svg: riderSvg(r), title: r.name, sub: t(r.slots.some(isCombo) ? 'nOutfits' : 'nColours', r.slots.length), on: C.r === r, dot: r.slots.some(painted),
      go: () => { if (C.r !== r) { C.r = r; C.top = null; C.bot = 1; } cGo('top'); } })) });
  }
  function cTop() {
    const r = C.r, combo = r.slots.some(isCombo);
    q('c', { h: t(combo ? 'qTop' : 'qColour', r.name), p: t(combo ? 'qTopP' : 'qColourP'), kind: 'tall', cards: tops(r).map((tp) => {
      const s = slotOf(r, tp, C.bot), on = C.top && (tp.j ? C.top.j === tp.j : C.top.s === tp.s);
      return { img: pic(r, s), svg: riderSvg(r), title: topLab(tp), sub: tp.s && tp.s.lab[0] === 'hidden' ? t('hiddenSub') : '', on,
        dot: tp.j ? r.slots.some((x) => isCombo(x) && x.lab[1] === tp.j && painted(x)) : painted(tp.s), go: () => { C.top = tp; cGo(tp.j ? 'bot' : 'start'); } }; }) });
  }
  function cBot() {
    const r = C.r;
    q('c', { h: t('qBot', topLab(C.top)), p: t('qBotP'), kind: 'tall', cards: [1, 2, 3].map((p) => {
      const s = slotOf(r, C.top, p); return { img: pic(r, s), svg: riderSvg(r), title: t('pantsN', p), on: C.bot === p, dot: painted(s), go: () => { C.bot = p; cGo('start'); } }; }) });
  }
  // the community gallery (galerie.js: galerie/index.json, creations checked by the owner), read once
  const COMM = { tenue: [], planche: [] };
  if (window.Galerie) for (const ty of ['tenue', 'planche']) Galerie.chargerIndex('galerie/', { type: ty }).then((l) => { COMM[ty] = l; if (l.length) rerender(); }).catch(() => {});
  const examples = () => {   // the site's examples, the folder's outfits (customcostumes/), the community's
    const L = (S.skinIdx || []).map((k) => ({ src: 'site', rider: k.rider, slot: k.slot, name: (I18N.lang === 'en' && k.name_en) || k.name, author: k.author, json: () => fetchJson('skins/' + k.file), key: 'site:' + k.file }));
    if (St.G) St.G.costumes.forEach((c) => L.push({ src: 'mine', rider: c.j.rider, slot: c.slot, name: c.name, file: c.file, json: async () => c.j, key: 'mine:' + c.file }));
    COMM.tenue.forEach((c) => L.push({ src: 'comm', rider: c.rider, slot: c.slot, name: c.name, author: c.author, comm: c, key: 'comm:' + c.dir }));
    return L.filter((x) => RIDERS.some((r) => r.id === x.rider && r.slots.some((s) => s.id === x.slot)));
  };
  // an example that recolours the game's own texture (a "recipe") can only be seen and used with the disc
  const RC = new Map(), needsDisc = (x) => !S.disc && RC.get(x.key) === true;
  const probe = (list, again) => { const todo = list.filter((x) => !x.comm && !RC.has(x.key)); if (S.disc || !todo.length) return;
    Promise.all(todo.map((x) => x.json().then((j) => RC.set(x.key, !!j.recipe)).catch(() => RC.set(x.key, false)))).then(again); };
  const JS = new Map(); const fetchJson = (u) => { if (!JS.has(u)) JS.set(u, fetch(u).then((r) => r.json())); return JS.get(u); };
  function cStart() {
    const r = C.r, s = S.cur.s, all = examples(), ex = all.filter((x) => !needsDisc(x)), mine = ex.filter((x) => x.rider === r.id).length;
    probe(all, () => C.step === 'start' && cRender());
    const cards = [
      { img: pic(r, s), svg: riderSvg(r), rec: true, title: S.cur.dirty ? t('stKeep') : t('stThis'), sub: S.cur.dirty ? t('stKeepSub') : t('stThisSub'), go: () => cGo('paint') },
      { svg: I.star, title: t('stExample'), sub: mine ? t('stExampleSub', mine, r.name) : ex.length ? t('stExampleNone', r.name, ex.length) : t('stExampleDisc', all.filter((x) => x.rider === r.id).length, r.name), disabled: !ex.length, go: () => { C.all = null; cGo('pick'); } },
    ];
    if (copyable(r).length) cards.push({ svg: I.copy, title: t('stCopy'), sub: t('stCopySub', r.name), go: () => cGo('copy') });
    cards.push({ svg: I.blank, title: t('stBlank'), sub: t('stBlankSub'), go: () => { App.blankSlot(); cGo('paint'); } });
    q('c', { h: t('qStart'), p: t('qStartP', r.name, App.slotLabel(s)), kind: 'big', cards });
  }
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
    foot.push(link('◀ ' + t('goBack'), () => cGo('start')));
    q('c', { h: shown ? t('qPickAll') : t('qPick', r.name), p: S.disc ? '' : t('pickNoDisc'), kind: 'tall', cards, foot });
  }
  const copyable = (r) => r.slots.filter((s) => s !== S.cur.s && (S.disc || painted(s)));   // without the disc, they are all the same mannequin
  function cCopy() {
    const r = C.r, cur = S.cur.s;
    q('c', { h: t('qCopy', App.slotLabel(cur)), p: t('qCopyP'), kind: 'tall', cards: copyable(r).map((s) => ({
      img: pic(r, s), svg: riderSvg(r), title: App.slotLabel(s).split(' · ')[0], sub: App.slotLabel(s).split(' · ')[1] || '', dot: painted(s), go: async () => { await App.copyFrom(r, s); C.step = 'paint'; cRender(); } })),
      foot: [link('◀ ' + t('goBack'), () => cGo('start'))] });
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
      foot: [w, link('◀ ' + t('backPaint'), () => cGo('paint')), link(t('another'), () => { C.top = null; cGo('rider'); })] });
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
  const cardBoard = () => { const c = BD.card; if (!c) return null; const f = Board.readFile(c, Board.NAMES.eu) || Board.readFile(c, Board.NAMES.us); if (!f) return null; try { return { ...Board.decode(f), name: BD.cardName, file: null }; } catch (e) { return null; } };
  async function bGo(step) { if ((step === 'start' && !B.pick) || ((step === 'paint' || step === 'done') && !B.pick)) step = 'board'; B.step = step; bRender(); }
  function bRender() {
    if (!E.game && Wz.W.mode === 'wizard') E.game = 'disc';
    if (B.step === 'game' && E.game) B.step = 'board';
    const L = [];
    if (Wz.W.mode !== 'wizard') L.push(['game', t('crGame'), gameVal()]);
    if (B.step !== 'game') L.push(['board', t('crBoard'), B.pick ? B.pick.name : '…']);
    if (B.pick && B.pick.mine && ['start', 'paint', 'done'].includes(B.step)) L.push(['start', t('crStart'), B.pick.copy === false ? t('bEditShort') : t('bCopyShort')]);
    if (['paint', 'done'].includes(B.step)) L.push(['paint', t('crPaint'), '']);
    if (B.step === 'done') L.push(['done', t('crDone'), '']);
    crumbs('b', L, B.step);
    if (B.step === 'paint') { park(); ED.b.box.hidden = true; ED.b.ws.hidden = false; requestAnimationFrame(BD.fitFaces); return; }
    ({ game: () => gameQ('b'), board: bBoard, start: bStart, done: bDone })[B.step]();
  }
  const paint = (pick) => { B.pick = pick; B.step = 'paint'; bRender(); };
  function bBoard() {
    const cards = [{ svg: I.plus, title: t('bNew'), sub: t('bNewSub'), go: () => { BD.blank(); paint({ name: t('bNewShort') }); } }];
    const own = (x, tag) => ({ canvas: B2C(x.rgba), wide: true, title: x.name || t('bNameDef'), sub: Board.STYLES[x.style || 0] + ' · Type-' + ((x.type || 0) + 1), tag,
      go: () => { B.pick = { name: x.name || t('bNameDef'), mine: true, b: x }; if (x.file) bGo('start'); else { BD.load(x, true); B.pick.copy = true; paint(B.pick); } } });
    if (St.G) St.G.boards.forEach((x) => cards.push(own(x, t('tagMine'))));
    const cb = cardBoard(); if (cb) cards.push(own(cb, t('tagCard')));
    BD.EX.forEach((k) => { const name = t('ex' + k[0].toUpperCase() + k.slice(1)), rgba = BD.exRGBA(k);
      cards.push({ canvas: B2C(rgba), wide: true, title: name, sub: t('bExSub'), tag: t('tagExample'), go: () => { BD.load({ rgba, style: 0, type: 0, name }); paint({ name }); } }); });
    COMM.planche.forEach((c) => cards.push({ img: c.vignette, wide: true, title: c.name, sub: t('byA', c.author), tag: t('tagComm'), go: async () => {
      const { rgba } = await Galerie.chargerCalque(c), k = /^original:(\d+)$/.exec(c.base || ''), o = k && BD.origs[+k[1]];
      BD.load({ rgba: Galerie.recomposer(o ? o.rgba : Galerie.fondNeutre('planche'), rgba), style: c.style || 0, type: c.boardType || 0, name: c.name, origIdx: o ? +k[1] : null }); paint({ name: c.name }); } }));
    BD.origs.forEach((o, idx) => { const name = o.special ? 'SPECIAL ' + Board.STYLES[o.style] : Board.STYLES[o.style] + ' ' + (o.n + 1);
      cards.push({ canvas: B2C(o.rgba), wide: true, title: name, sub: t('bGameSub'), tag: t('tagGame'), go: () => { BD.load({ rgba: o.rgba, style: o.style, type: 0, name: '', origIdx: idx }); paint({ name }); } }); });
    q('b', { h: t('qBoard'), p: t('qBoardP'), kind: 'wide', cards, foot: [S.disc ? null : note(t('bNoDiscNote'))] });
  }
  function bStart() {
    const x = B.pick.b;
    q('b', { h: t('qBStart', B.pick.name), p: t('qBStartP'), kind: 'big', cards: [
      { canvas: B2C(x.rgba), wide: true, rec: true, title: t('bCopy'), sub: t('bCopySub'), go: () => { BD.load(x, true); B.pick.copy = true; paint(B.pick); } },
      { canvas: B2C(x.rgba), wide: true, title: t('bEdit'), sub: t('bEditSub', x.file), go: () => { BD.load(x); B.pick.copy = false; paint(B.pick); } }] });
  }
  function bDone() {
    const G = St.G, inst = Wz.W.mode === 'wizard', psx = $('#bPsx');
    const cards = [];
    if (!inst || Wz.W.target === 'pc') cards.push({ svg: I.pc, rec: true, tag: t('tagPC'), title: t('doPCb'), sub: G && G.handle ? t('doPCDirB', G.name) : t('doPCSubB'), go: () => BD.savePC() });
    if (!inst || Wz.W.target === 'psx') cards.push({ svg: I.card, tag: 'PlayStation', title: t('doCard'), sub: t('doCardSub'), go: () => { psx.hidden = false; layout('b'); } });
    cards.push({ svg: I.file, title: t('doPng'), sub: t('doPngSub'), go: () => $('#bExport').click() });
    if (window.Galerie) cards.push({ svg: I.share, tag: t('tagComm'), title: t('doShare'), sub: t('doShareSub'), go: shareB });
    psx.hidden = true;
    q('b', { h: t('qDoneB'), p: t('qDonePB'), kind: 'big', cards, head: [$('#bMeta')],
      foot: [psx, $('#bPCInfo'), link('◀ ' + t('backPaint'), () => bGo('paint')), link(t('anotherB'), () => { B.pick = null; bGo('board'); })] });
  }
  $('#bDone').onclick = () => bGo('done');
  document.addEventListener('cb2:boards', () => { if (B.step === 'board') rerender(); });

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
  document.addEventListener('cb2:slot', () => { if (here() === 'costumes' && C.step === 'paint') { syncC(); cCrumbs(); } });
  I18N.onChange(() => { const s = here(); if (s === 'costumes' || s === 'boards') enter(s); });

  // music: its list cut into pages that fit (wizard.js's pager)
  $('#mList').dataset.cell = 40; $('#mList').dataset.minw = 440;
  Wz.pager($('#mList'), $('#mPager'), () => [...$('#mList').querySelectorAll('.mrow')]);

  window.CB2Editors = { enter, E, C, B };
  const s0 = here(); if (s0 === 'costumes' || s0 === 'boards') enter(s0);
})();
