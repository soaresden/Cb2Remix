// Colours of the two editors (Costume, Board): under the colour square and the fixed swatches, a gradient to pick
// any colour (saturation × brightness, then the hue strip) and « My colours », the player's own swatches: ＋ keeps the
// current colour, a click takes it back, a right click (or the little ×) removes it. Kept in this browser
// (localStorage 'cb2colors'), the same list in both editors.
(() => {
  'use strict';
  const KEY = 'cb2colors', MAX = 24;
  const t = (k, ...a) => (window.I18N ? I18N.t(k, ...a) : k);
  const load = () => { try { const a = JSON.parse(localStorage.getItem(KEY) || '[]'); return Array.isArray(a) ? a.filter((c) => /^#[0-9a-f]{6}$/.test(c)).slice(0, MAX) : []; } catch (e) { return []; } };
  const save = (a) => { try { localStorage.setItem(KEY, JSON.stringify(a)); } catch (e) { /* private mode: kept for this visit only */ } document.dispatchEvent(new CustomEvent('cb2:colors')); };
  let mine = load();

  const hex = (r, g, b) => '#' + [r, g, b].map((v) => Math.round(Math.max(0, Math.min(255, v))).toString(16).padStart(2, '0')).join('');
  function hsv2rgb(h, s, v) { const f = (n) => { const k = (n + h / 60) % 6; return v - v * s * Math.max(0, Math.min(k, 4 - k, 1)); }; return [f(5) * 255, f(3) * 255, f(1) * 255]; }
  function rgb2hsv(r, g, b) {
    r /= 255; g /= 255; b /= 255; const mx = Math.max(r, g, b), mn = Math.min(r, g, b), d = mx - mn;
    let h = 0; if (d) h = mx === r ? ((g - b) / d) % 6 : mx === g ? (b - r) / d + 2 : (r - g) / d + 4;
    return [(h * 60 + 360) % 360, mx ? d / mx : 0, mx];
  }
  const parse = (c) => [parseInt(c.slice(1, 3), 16), parseInt(c.slice(3, 5), 16), parseInt(c.slice(5, 7), 16)];

  function attach(input) {
    if (!input || input.dataset.grad) return; input.dataset.grad = '1';
    const row = input.closest('.colorrow');
    const box = document.createElement('div'); box.className = 'cgrad';
    const sv = document.createElement('canvas'); sv.className = 'cgsv';
    const hue = document.createElement('canvas'); hue.className = 'cghue';
    const my = document.createElement('div'); my.className = 'cmine';
    const lab = document.createElement('span'); lab.className = 'cmlab';
    const list = document.createElement('div'); list.className = 'swatches cmlist';
    const add = document.createElement('button'); add.type = 'button'; add.className = 'cmadd'; add.textContent = '＋';
    my.append(lab, list, add); box.append(sv, hue); row.after(box, my);

    let [H, Sa, V] = rgb2hsv(...parse(input.value)), quiet = false;
    // the value set from elsewhere (the swatches, the dropper) moves the gradient's markers too
    const desc = Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, 'value');
    Object.defineProperty(input, 'value', { configurable: true, get() { return desc.get.call(this); }, set(v) { desc.set.call(this, v); if (!quiet) { const o = rgb2hsv(...parse(desc.get.call(this))); if (o[1] > 0.02 && o[2] > 0.02) H = o[0]; Sa = o[1]; V = o[2]; draw(); } } });
    input.addEventListener('input', () => { if (quiet) return; const o = rgb2hsv(...parse(input.value)); if (o[1] > 0.02 && o[2] > 0.02) H = o[0]; Sa = o[1]; V = o[2]; draw(); });
    const set = () => { quiet = true; input.value = hex(...hsv2rgb(H, Sa, V)); input.dispatchEvent(new Event('input', { bubbles: true })); quiet = false; draw(); };

    function size(c) { const r = c.getBoundingClientRect(), d = devicePixelRatio || 1, w = Math.max(1, Math.round(r.width * d)), h = Math.max(1, Math.round(r.height * d)); if (c.width !== w || c.height !== h) { c.width = w; c.height = h; } return [w, h, d]; }
    function draw() {
      if (!box.offsetParent) return;
      let [w, h, d] = size(sv), x = sv.getContext('2d');
      x.fillStyle = hex(...hsv2rgb(H, 1, 1)); x.fillRect(0, 0, w, h);
      let g = x.createLinearGradient(0, 0, w, 0); g.addColorStop(0, '#fff'); g.addColorStop(1, 'rgba(255,255,255,0)'); x.fillStyle = g; x.fillRect(0, 0, w, h);
      g = x.createLinearGradient(0, 0, 0, h); g.addColorStop(0, 'rgba(0,0,0,0)'); g.addColorStop(1, '#000'); x.fillStyle = g; x.fillRect(0, 0, w, h);
      const mx = Sa * w, my2 = (1 - V) * h; x.lineWidth = 2 * d; x.strokeStyle = V > 0.55 && Sa < 0.5 ? '#000' : '#fff'; x.beginPath(); x.arc(mx, my2, 5 * d, 0, 7); x.stroke();
      [w, h, d] = size(hue); x = hue.getContext('2d'); g = x.createLinearGradient(0, 0, w, 0);
      for (let k = 0; k <= 6; k++) g.addColorStop(k / 6, hex(...hsv2rgb(k * 60, 1, 1)));
      x.fillStyle = g; x.fillRect(0, 0, w, h);
      const hx = H / 360 * w; x.lineWidth = 2 * d; x.strokeStyle = '#fff'; x.strokeRect(hx - 3 * d, d, 6 * d, h - 2 * d); x.strokeStyle = '#000'; x.lineWidth = d; x.strokeRect(hx - 4 * d, 0.5 * d, 8 * d, h - d);
    }
    const drag = (c, f) => { c.addEventListener('pointerdown', (e) => { c.setPointerCapture(e.pointerId); f(e); const mv = (ev) => f(ev), up = () => { c.removeEventListener('pointermove', mv); c.removeEventListener('pointerup', up); input.dispatchEvent(new Event('change', { bubbles: true })); }; c.addEventListener('pointermove', mv); c.addEventListener('pointerup', up); }); };
    const at = (c, e) => { const r = c.getBoundingClientRect(); return [Math.max(0, Math.min(1, (e.clientX - r.left) / r.width)), Math.max(0, Math.min(1, (e.clientY - r.top) / r.height))]; };
    drag(sv, (e) => { const [u, v] = at(sv, e); Sa = u; V = 1 - v; set(); });
    drag(hue, (e) => { H = at(hue, e)[0] * 359.9; if (Sa < 0.05) Sa = 1; if (V < 0.05) V = 1; set(); });

    function fill() {
      lab.textContent = t('myColors'); add.title = t('myColorsAdd'); list.innerHTML = '';
      if (!mine.length) { const p = document.createElement('span'); p.className = 'cmnone'; p.textContent = t('myColorsNone'); list.append(p); }
      mine.forEach((c, k) => { const i = document.createElement('i'); i.style.background = c; i.title = c + ' · ' + t('myColorsDel');
        const x = document.createElement('b'); x.textContent = '×'; x.onclick = (e) => { e.stopPropagation(); del(k); }; i.append(x);
        i.onclick = () => (input.value = c); i.oncontextmenu = (e) => { e.preventDefault(); del(k); }; list.append(i); });
    }
    const del = (k) => { mine.splice(k, 1); save(mine); };
    add.onclick = () => { const c = input.value.toLowerCase(); mine = [c, ...mine.filter((x) => x !== c)].slice(0, MAX); save(mine); };
    document.addEventListener('cb2:colors', () => { mine = load(); fill(); });
    if (window.I18N && I18N.onChange) I18N.onChange(fill);
    new ResizeObserver(draw).observe(box);
    fill(); draw();
  }
  window.CB2Colors = { attach };
  const go = () => { attach(document.getElementById('color')); attach(document.getElementById('bColor')); };
  if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', go); else go();
})();
