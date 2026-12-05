// CB2 Remix – the welcome screen's TV (the game's mode-select TV, redrawn): a slideshow of the Remix, and the trailer
// (site/promo/ of main, served at ../promo/) played inside it when it exists ("coming soon" otherwise).
(() => {
  const $ = (s) => document.querySelector(s), t = I18N.t;
  const SC = $('#hscreen'), PV = $('#promo'), SL = [...document.querySelectorAll('#hslides img')], DT = $('#hdots');
  if (!SC || !SL.length) return;
  const CAP = ['home_s1', 'home_s2', 'home_s3', 'home_s4', 'home_s5', 'home_s6'];
  let SI = 0, TM = null;
  const cap = () => ($('#hcap').textContent = t(SC.classList.contains('playing') ? 'home_v_cap' : CAP[SI % CAP.length]));
  function show(i) {
    SL[SI].classList.remove('on'); DT.children[SI].classList.remove('on');
    SI = (i + SL.length) % SL.length; SL[SI].classList.add('on'); DT.children[SI].classList.add('on'); cap();
  }
  const run = () => { clearInterval(TM); TM = setInterval(() => { if (!document.hidden && !$('#p-want').hidden) show(SI + 1); }, 4500); };
  SL.forEach((_, i) => { const b = document.createElement('button'); b.type = 'button'; b.ariaLabel = String(i + 1); b.onclick = () => { show(i); run(); }; DT.appendChild(b); });
  SL[0].classList.add('on'); DT.children[0].classList.add('on'); cap(); run();
  PV.addEventListener('loadedmetadata', () => SC.classList.add('ready'));
  // 1re visite (rien dans localStorage) : la bande-annonce s'ouvre en grand, AVEC le son. Si le navigateur refuse la
  // lecture sonore sans geste de l'utilisateur, l'image reste sur la 1re vue avec un gros bouton ▶ (un clic : lecture
  // avec le son). « Passer » la ferme. Ensuite, elle se lit dans la télé.
  const KEY = 'cb2_promo_vue';
  PV.addEventListener('loadedmetadata', () => {
    let seen = true; try { seen = !!localStorage.getItem(KEY); localStorage.setItem(KEY, '1'); } catch (e) {}
    if (seen || document.querySelector('.promo-big')) return;
    const box = document.createElement('div'), v = document.createElement('video'), bar = document.createElement('div');
    box.className = 'promo-big'; bar.className = 'pb-bar';
    v.src = PV.currentSrc || PV.src; v.muted = false; v.playsInline = true; v.poster = PV.poster;
    const btn = (k, f, par) => { const b = document.createElement('button'); b.type = 'button'; b.textContent = t(k); b.onclick = f; (par || bar).appendChild(b); return b; };
    const close = () => { v.pause(); box.remove(); document.removeEventListener('keydown', esc); };
    const esc = (e) => { if (e.key === 'Escape') close(); };
    btn('promo_skip', close);
    v.addEventListener('ended', close); document.addEventListener('keydown', esc);
    box.append(v, bar); document.body.appendChild(box);
    v.play().catch(() => {                                   // lecture sonore refusée : un clic suffit
      const big = btn('promo_play', () => { v.muted = false; v.play(); big.remove(); }, box);
      big.className = 'pb-play';
    });
  }, { once: true });
  PV.addEventListener('error', () => SC.classList.add('novideo'));
  $('#hplay').onclick = () => { SC.classList.add('playing'); cap(); PV.play(); };
  PV.addEventListener('ended', () => { SC.classList.remove('playing'); cap(); });
  document.addEventListener('cb2:screen', () => { if ($('#p-want').hidden && !PV.paused) PV.pause(); });   // leaving the welcome screen
  I18N.onChange(cap);
})();
