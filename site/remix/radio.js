// The radiocassette of the top bar (the boombox of the game's hub): a music player for the game's soundtrack (CD audio tracks of the player's disc, read
// in the page, nothing uploaded), with the game's own titles. Drawn in CSS like the hub's boombox (dark body, two
// speakers, handle, cassette keys on top): the display shows the title and the time, the keys are previous /
// play-pause / stop / next.
//
// Titles: the music menu of the hub (boombox) keeps them in MAIN_SEL.BIN, 26 bytes each (two lines of 12 characters +
// NUL), found here by their shape (no text of the game in this file). Which CD track each one is, as the game plays it
// (measured in the native port, December 2026): the titles 0..8 follow the default race list of the executable
// (s16[9] at 0x80048030 in Europe, 0x80047CF8 in the USA: 4 5 6 7 8 10 9 11 12, so title 5 is track 10 and title 6
// track 9), title 11 is the Big Air track (Europe 13, USA 14), title 13 the Half-pipe track (Europe 14, USA 15). The
// other tracks get a name from i18n (menus, end of race, results, ending, Board Park), else « Track N ».
(function () {
  const $ = (s) => document.querySelector(s), t = I18N.t;
  const REC = 26, HALF = 13, NREC = 14;
  const LIST = { eu: 0x80048030, us: 0x80047CF8 }, EXE_BASE = 0x80010000 - 0x800;
  // fixed roles (track numbers, Europe; the USA has one more track from 13 on)
  const ROLE_EU = { 2: 'rtModes', 3: 'rtMenus', 16: 'rtFinish', 17: 'rtResults', 18: 'rtEnding', 19: 'rtPark' };
  const SPECIAL = { 11: { eu: 13, us: 14 }, 13: { eu: 14, us: 15 } };
  let disc = null, gen = 0, tracks = [], cur = -1, url = null, loading = false, raf = 0;
  const A = new Audio(); A.preload = 'auto';
  const box = $('#rtv'), scr = $('#rtvT'), tim = $('#rtvTime'), led = $('#rtvLed'), bPlay = $('#rtvPlay');

  // ---- titles from MAIN_SEL.BIN: 14 records of two 13-byte halves, text or empty, each ending with a NUL
  function half(b, o) {
    if (b[o + 12] !== 0) return null;
    let empty = true, letter = false;
    for (let i = 0; i < 12; i++) { const c = b[o + i]; if (c) empty = false; if (c && (c < 32 || c > 126)) return null; if ((c | 32) >= 97 && (c | 32) <= 122) letter = true; }
    if (empty) return '';
    return letter ? String.fromCharCode(...b.subarray(o, o + 12)).replace(/\0.*$/, '') : null;
  }
  function titles(b) {
    for (let o = 0; o + REC * NREC <= b.length; o += 2) {
      const out = [];
      for (let k = 0; k < NREC; k++) { const a = half(b, o + k * REC), c = half(b, o + k * REC + HALF); if (!a || c === null) break; out.push((a + ' ' + c).trim().replace(/\s+/g, ' ')); }
      if (out.length === NREC) return out;
    }
    return null;
  }
  async function names(d) {
    const byTrack = {};
    let us = false;
    try { us = /SCUS/i.test(await d.bootExe()); } catch (e) {}
    const reg = us ? 'us' : 'eu';
    try {
      const T = titles(await d.readFile('/MAIN_SEL.BIN')), exe = await d.readFile(await d.bootExe());
      if (T) {
        const o = LIST[reg] - EXE_BASE, dv = new DataView(exe.buffer, exe.byteOffset);
        for (let i = 0; i < 9; i++) { const n = dv.getInt16(o + 2 * i, true); if (n > 0 && n < 40 && !byTrack[n]) byTrack[n] = T[i]; }
        for (const [i, r] of Object.entries(SPECIAL)) if (!byTrack[r[reg]]) byTrack[r[reg]] = T[i];
      }
    } catch (e) { console.warn('radio: titres', e); }
    return { byTrack, us };
  }
  const roleKey = (n, us) => ROLE_EU[us && n >= 13 ? n - 1 : n];
  const label = (tr) => tr.title || (tr.role ? t(tr.role) : t('mTrack', tr.n));
  const mmss = (s) => (s = Math.max(0, Math.floor(s || 0)), Math.floor(s / 60) + ':' + String(s % 60).padStart(2, '0'));

  // ---- screen
  function show() {
    const tr = tracks[cur];
    scr.textContent = tr ? label(tr) : t('rtIdle');
    box.querySelector('.bub').title = tr ? t('mTrack', tr.n) + ' · ' + label(tr) : '';
    scr.classList.remove('run'); scr.classList.toggle('run', scr.scrollWidth > scr.parentNode.clientWidth + 2);
    box.classList.toggle('on', !A.paused && !loading);
    led.classList.toggle('on', !A.paused && !loading);
    bPlay.innerHTML = !A.paused && !loading ? PAUSE : PLAY;
    bPlay.title = t(!A.paused && !loading ? 'rtPause' : 'rtPlay'); bPlay.setAttribute('aria-label', bPlay.title);
    tick();
  }
  function tick() {
    cancelAnimationFrame(raf);
    if (!loading) tim.textContent = cur < 0 ? '' : mmss(A.currentTime) + ' / ' + mmss(tracks[cur].frames / 75);
    if (!A.paused) raf = requestAnimationFrame(() => setTimeout(tick, 250));
  }
  async function load(i, play) {
    if (!tracks.length) return;
    i = (i + tracks.length) % tracks.length;
    const g = ++gen; cur = i; loading = true; A.pause(); show();
    if (window.CB2Music && CB2Music.pause) CB2Music.pause();
    try {
      const pcm = await disc.readAudio(tracks[i], (x) => { if (g === gen) tim.textContent = t('rtLoading', Math.round(x * 100)); });
      if (g !== gen) return;
      if (url) URL.revokeObjectURL(url);
      url = URL.createObjectURL(new Blob([wav(pcm)], { type: 'audio/wav' }));
      A.src = url; loading = false;
      if (play) await A.play().catch(() => {});
    } catch (e) { if (g === gen) { loading = false; tim.textContent = t('error', e.message); console.error(e); } return; }
    show();
  }
  function wav(pcm) {
    const b = new ArrayBuffer(44 + pcm.length * 2), v = new DataView(b), w = (o, s) => { for (let i = 0; i < 4; i++) v.setUint8(o + i, s.charCodeAt(i)); };
    w(0, 'RIFF'); v.setUint32(4, 36 + pcm.length * 2, true); w(8, 'WAVE'); w(12, 'fmt '); v.setUint32(16, 16, true); v.setUint16(20, 1, true); v.setUint16(22, 2, true);
    v.setUint32(24, 44100, true); v.setUint32(28, 44100 * 4, true); v.setUint16(32, 4, true); v.setUint16(34, 16, true); w(36, 'data'); v.setUint32(40, pcm.length * 2, true);
    new Int16Array(b, 44).set(pcm); return new Uint8Array(b);
  }
  const PLAY = '<svg viewBox="0 0 16 16" aria-hidden="true"><path d="M5 3v10l8-5z" fill="currentColor"/></svg>';
  const PAUSE = '<svg viewBox="0 0 16 16" aria-hidden="true"><path d="M4 3h3v10H4zM9 3h3v10H9z" fill="currentColor"/></svg>';

  // ---- knobs
  bPlay.onclick = () => {
    if (loading) return;
    if (cur < 0 || !A.src) return load(cur < 0 ? 0 : cur, true);
    if (A.paused) { if (window.CB2Music && CB2Music.pause) CB2Music.pause(); A.play().catch(() => {}); } else A.pause();
  };
  $('#rtvStop').onclick = () => { gen++; loading = false; A.pause(); if (A.src) A.currentTime = 0; show(); };
  $('#rtvPrev').onclick = () => (A.currentTime > 3 && !loading ? ((A.currentTime = 0), show()) : load(cur - 1, true));
  $('#rtvNext').onclick = () => load(cur + 1, true);
  A.onplay = A.onpause = show;
  A.onended = () => load(cur + 1, true);

  // ---- the disc (called by music.js when a disc is loaded)
  async function setDisc(d) {
    gen++; A.pause(); A.removeAttribute('src'); loading = false; cur = -1; disc = d; tracks = [];
    let list = [];
    try { list = d && d.audioTracks ? d.audioTracks() : []; } catch (e) {}
    box.hidden = !list.length;
    if (!list.length) return;
    const g = gen, { byTrack, us } = await names(d);
    if (g !== gen) return;
    tracks = list.map((tr) => ({ ...tr, title: byTrack[tr.n] || null, role: roleKey(tr.n, us) }));
    // start on the first race song (track 4), the menus are behind
    const first = tracks.findIndex((tr) => tr.n === 4);
    cur = first < 0 ? 0 : first;
    show();
  }
  I18N.onChange(show);
  addEventListener('resize', () => { if (!box.hidden) show(); });
  window.CB2Radio = { setDisc, pause: () => A.pause(), tracks: () => tracks.map((tr) => [tr.n, label(tr)]) };
  show();
})();
