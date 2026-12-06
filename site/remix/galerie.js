// CB2 Remix – galerie communautaire : le format « calque » (.cb2calque.png) des tenues et des planches partagées.
// Un calque ne contient QUE ce que le joueur a peint (alpha 255), jamais un pixel de la texture du jeu (alpha 0 partout
// ailleurs) : chez chacun, l'éditeur recompose texture d'origine lue sur SON disque + calque. Spec : docs/galerie.md.
// Utilisable dans le navigateur (window.Galerie) et sous Node 18+ (module.exports) : aucune dépendance, la compression
// passe par CompressionStream / DecompressionStream ('deflate' = zlib, comme dans un PNG).
(function (root) {
  const FORMAT = 'cb2calque', VERSION = 1, LICENCE = 'CC-BY-4.0', REPO = 'soaresden/Cb2Remix';
  const DIMS = { tenue: [128, 256], planche: [128, 64] };
  const STYLES = ['FS', 'AA', 'AL'];   // Free Style, All-Around, Alpine (ordre de Board.STYLES)
  const PARTIES = ['haut', 'bas', 'tout'];
  // fonds neutres dessinés ici (aucune donnée du jeu) : mannequin de l'éditeur (226, 226, 232), planche blanche (245)
  const NEUTRE = { tenue: [226, 226, 232], planche: [245, 245, 245] };

  function fondNeutre(type) {
    const [w, h] = DIMS[type], c = NEUTRE[type], out = new Uint8ClampedArray(w * h * 4);
    for (let i = 0; i < w * h; i++) out.set([c[0], c[1], c[2], 255], i * 4);
    return out;
  }
  // (a) calque = différence pixel à pixel entre la texture modifiée et l'originale : un texel n'est gardé que s'il est
  // opaque dans la modifiée ET différent de l'original (un texel repeint de la même couleur n'apporte rien et serait un
  // pixel du jeu). original = null : `modifie` est déjà une surcouche (ex. S.cur.over de l'éditeur sur le mannequin) ;
  // elle est seulement normalisée. Résultat : alpha 0 ou 255 uniquement, RVB à 0 sous alpha 0.
  function exporterCalque(modifie, original) {
    const out = new Uint8ClampedArray(modifie.length);
    for (let i = 0; i < modifie.length; i += 4) {
      if (modifie[i + 3] < 128) continue;
      if (original && original[i + 3] >= 128 && original[i] === modifie[i] && original[i + 1] === modifie[i + 1] && original[i + 2] === modifie[i + 2]) continue;
      out[i] = modifie[i]; out[i + 1] = modifie[i + 1]; out[i + 2] = modifie[i + 2]; out[i + 3] = 255;
    }
    return out;
  }
  // (b) recomposition : base (texture d'origine lue sur le disque du joueur, ou fondNeutre) + calque
  function recomposer(base, calque) {
    if (base.length !== calque.length) throw new Error('calque et base de tailles différentes');
    const out = new Uint8ClampedArray(base);
    for (let i = 0; i < calque.length; i += 4) if (calque[i + 3] >= 128) { out[i] = calque[i]; out[i + 1] = calque[i + 1]; out[i + 2] = calque[i + 2]; out[i + 3] = 255; }
    return out;
  }
  // surcouche de l'éditeur (comme S.cur.over) depuis un calque
  const enSurcouche = (calque) => exporterCalque(calque, null);
  function compter(calque) { let n = 0; for (let i = 3; i < calque.length; i += 4) if (calque[i] >= 128) n++; return n; }
  // quelle texture de base recomposer : { neutre: true } ou { disque: 'tenue', slot } / { disque: 'planche', index }.
  // Tenue « vierge » (peinte sur le mannequin) : posée sur la texture de son emplacement si un disque est là (comme
  // l'éditeur le fait déjà avec un .cb2skin.json), sinon sur le fond neutre.
  function baseDe(m, avecDisque) {
    const b = m.base || 'vierge';
    if (m.type === 'planche') return b === 'vierge' || !avecDisque ? { neutre: true } : { disque: 'planche', index: +b.split(':')[1] };
    if (!avecDisque) return { neutre: true };
    return { disque: 'tenue', slot: b.startsWith('original:') ? b.slice(9) : m.slot };
  }

  // ---- métadonnées (mêmes règles que .github/galerie/creation.py sur main)
  const TEXTE = /^[\p{L}\p{N}_ \-.'’!,&+]+$/u;
  function texte(v, quoi, mini, maxi) {
    v = String(v || '').normalize('NFC').trim().replace(/\s+/g, ' ');
    if (v.length < mini || v.length > maxi) throw new Error(`${quoi} : entre ${mini} et ${maxi} caractères`);
    if (!TEXTE.test(v) || /https?|www\./i.test(v)) throw new Error(`${quoi} : seulement des lettres, chiffres, espaces et - . ' ! , & +`);
    return v;
  }
  // m : { type, name, author, base, rider, slot, partie } (tenue) ou { type, name, author, base, style, boardType } (planche)
  function meta(m) {
    if (!DIMS[m.type]) throw new Error('type : tenue ou planche');
    const o = { format: FORMAT, version: VERSION, type: m.type };
    if (m.type === 'tenue') {
      if (!/^[a-z]+$/.test(m.rider || '') || !/^[A-Z0-9_]+$/.test(m.slot || '')) throw new Error('tenue : rider et emplacement (slot) requis');
      Object.assign(o, { rider: m.rider, slot: m.slot, partie: PARTIES.includes(m.partie) ? m.partie : 'tout' });
    } else {
      if (![0, 1, 2].includes(m.style) || ![0, 1, 2].includes(m.boardType)) throw new Error('planche : style et type (0 à 2) requis');
      Object.assign(o, { style: m.style, boardType: m.boardType });
    }
    const b = m.base || 'vierge';
    if (!(b === 'vierge' || (m.type === 'tenue' ? /^original:[A-Z0-9_]+$/ : /^original:([0-9]|1[0-9]|20)$/).test(b))) throw new Error('base : vierge ou original:<id>');
    o.base = b;
    o.name = texte(m.name, 'nom', 2, 40); o.author = texte(m.author, 'auteur', 2, 30); o.licence = LICENCE;
    return o;
  }
  const asciiJSON = (o) => JSON.stringify(o).replace(/[\u007f-￿]/g, (c) => '\\u' + c.charCodeAt(0).toString(16).padStart(4, '0'));

  // ---- PNG (RVBA 8 bits, filtre 0) : écriture et lecture sans canvas (pas de gestion des couleurs, pas de prémultiplication)
  const CRC = (() => { const t = new Uint32Array(256); for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c >>> 0; } return t; })();
  function crc32(u8) { let c = ~0; for (const x of u8) c = CRC[(c ^ x) & 255] ^ (c >>> 8); return ~c >>> 0; }
  async function flux(u8, Stream, mode) {
    const s = new Blob([u8]).stream().pipeThrough(new Stream(mode));
    return new Uint8Array(await new Response(s).arrayBuffer());
  }
  function bloc(type, data) {
    const c = new Uint8Array(12 + data.length), dv = new DataView(c.buffer);
    dv.setUint32(0, data.length); for (let k = 0; k < 4; k++) c[4 + k] = type.charCodeAt(k); c.set(data, 8);
    dv.setUint32(8 + data.length, crc32(c.subarray(4, 8 + data.length))); return c;
  }
  const SIG = [137, 80, 78, 71, 13, 10, 26, 10];
  async function encoderPNG(rgba, w, h, m) {
    const ihdr = new Uint8Array(13), dv = new DataView(ihdr.buffer); dv.setUint32(0, w); dv.setUint32(4, h); ihdr[8] = 8; ihdr[9] = 6;
    const brut = new Uint8Array(h * (1 + w * 4));
    for (let y = 0; y < h; y++) brut.set(rgba.subarray(y * w * 4, (y + 1) * w * 4), y * (1 + w * 4) + 1);
    const parts = [new Uint8Array(SIG), bloc('IHDR', ihdr)];
    if (m) { const t = 'cb2calque\0' + asciiJSON(m); parts.push(bloc('tEXt', Uint8Array.from(t, (ch) => ch.charCodeAt(0)))); }
    parts.push(bloc('IDAT', await flux(brut, CompressionStream, 'deflate')), bloc('IEND', new Uint8Array(0)));
    const out = new Uint8Array(parts.reduce((n, p) => n + p.length, 0)); let o = 0; for (const p of parts) { out.set(p, o); o += p.length; }
    return out;
  }
  // lit un calque : RVBA ou RVB 8 bits non entrelacé (les fichiers de la galerie sont ré-encodés ainsi par l'Action)
  async function lirePNG(u8) {
    u8 = u8 instanceof Uint8Array ? u8 : new Uint8Array(u8);
    if (!SIG.every((v, k) => u8[k] === v)) throw new Error("ce n'est pas un PNG");
    const dv = new DataView(u8.buffer, u8.byteOffset, u8.length); let p = 8, w = 0, h = 0, ct = 0, idat = [], m = null;
    while (p + 12 <= u8.length) {
      const n = dv.getUint32(p), type = String.fromCharCode(...u8.subarray(p + 4, p + 8)), d = u8.subarray(p + 8, p + 8 + n); p += 12 + n;
      if (type === 'IHDR') { w = dv.getUint32(p - 12 - n + 8); h = dv.getUint32(p - 12 - n + 12); ct = d[9]; if (d[8] !== 8 || (ct !== 6 && ct !== 2) || d[12]) throw new Error('PNG : RVBA ou RVB 8 bits non entrelacé attendu'); }
      else if (type === 'IDAT') idat.push(d);
      else if (type === 'tEXt') { const z = d.indexOf(0); if (String.fromCharCode(...d.subarray(0, z)) === 'cb2calque') { try { m = JSON.parse(String.fromCharCode(...d.subarray(z + 1))); } catch (e) { m = null; } } }
      else if (type === 'IEND') break;
    }
    const bpp = ct === 6 ? 4 : 3, L = w * bpp, cat = new Uint8Array(idat.reduce((n, x) => n + x.length, 0)); let o = 0; for (const x of idat) { cat.set(x, o); o += x.length; }
    const brut = await flux(cat, DecompressionStream, 'deflate');
    if (brut.length < h * (L + 1)) throw new Error('PNG tronqué');
    const rgba = new Uint8ClampedArray(w * h * 4); let prec = new Uint8Array(L);
    for (let y = 0; y < h; y++) {
      const f = brut[y * (L + 1)], r = brut.slice(y * (L + 1) + 1, (y + 1) * (L + 1));
      for (let i = 0; i < L; i++) {
        const a = i >= bpp ? r[i - bpp] : 0, b = prec[i], c = i >= bpp ? prec[i - bpp] : 0;
        if (f === 1) r[i] += a; else if (f === 2) r[i] += b; else if (f === 3) r[i] += (a + b) >> 1;
        else if (f === 4) { const q = a + b - c, pa = Math.abs(q - a), pb = Math.abs(q - b), pc = Math.abs(q - c); r[i] += pa <= pb && pa <= pc ? a : pb <= pc ? b : c; }
      }
      for (let x = 0; x < w; x++) rgba.set([r[x * bpp], r[x * bpp + 1], r[x * bpp + 2], bpp === 4 ? r[x * bpp + 3] : 255], (y * w + x) * 4);
      prec = r;
    }
    return { w, h, rgba, meta: m };
  }

  // ---- partage : fichier à joindre + formulaire d'issue prérempli
  const slug = (s) => String(s).normalize('NFKD').replace(/[̀-ͯ]/g, '').toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-+|-+$/g, '').slice(0, 32) || 'creation';
  const nomFichier = (m) => slug(m.name) + '.cb2calque.png';
  const RIDER_NOMS = { yaggi: 'Yaggi', jin: 'Jin', cindy: 'Cindy', irin: 'Irin', boss: 'Boss', gray: 'Gray', snow: 'Snowman' };
  const PARTIE_TXT = { haut: 'Haut (veste) / Top (jacket)', bas: 'Bas (pantalon) / Bottom (pants)', tout: 'Haut + bas / Top + bottom' };
  // champs du formulaire (.github/ISSUE_TEMPLATE/creation.yml, ids) ; GitHub préremplit les champs texte d'après l'URL,
  // et les listes quand la valeur est exactement le texte d'une option (sinon le joueur les choisit : le fichier fait foi)
  function urlFormulaire(m, repo = REPO) {
    const q = new URLSearchParams({ template: 'creation.yml', title: '[Création] ' + m.name, nom: m.name, auteur: m.author, base: m.base || 'vierge',
      type: m.type === 'tenue' ? 'Tenue / Outfit' : 'Planche / Board',
      rider: m.type === 'tenue' ? RIDER_NOMS[m.rider] || '' : '— (planche / board)',
      partie: m.type === 'tenue' ? PARTIE_TXT[m.partie] || PARTIE_TXT.tout : '— (planche / board)',
      code: m.type === 'tenue' ? m.slot : STYLES[m.style] + '-' + (m.boardType + 1) });
    return `https://github.com/${repo}/issues/new?` + q.toString();
  }
  // calque prêt à joindre : { fichier, octets, blob, url, meta, peints }
  async function preparer(calque, m) {
    const mm = meta(m), [w, h] = DIMS[mm.type];
    if (calque.length !== w * h * 4) throw new Error(`calque de ${mm.type} : ${w} × ${h} attendu`);
    const peints = compter(calque); if (peints < 8) throw new Error('rien de peint à partager');
    const octets = await encoderPNG(calque, w, h, mm);
    return { fichier: nomFichier(mm), octets, blob: typeof Blob !== 'undefined' ? new Blob([octets], { type: 'image/png' }) : null, url: urlFormulaire(mm), meta: mm, peints };
  }
  // navigateur : télécharge le calque puis ouvre le formulaire (onglet neuf) ; renvoie le résultat de preparer()
  async function partager(calque, m) {
    const r = await preparer(calque, m);
    const a = document.createElement('a'); a.href = URL.createObjectURL(r.blob); a.download = r.fichier; document.body.appendChild(a); a.click(); a.remove();
    setTimeout(() => URL.revokeObjectURL(a.href), 30000);
    window.open(r.url, '_blank', 'noopener');
    return r;
  }

  // (c) la galerie publiée : site/remix/galerie/index.json (+ <type>/<id>/calque.png, vignette.png, meta.json)
  async function chargerIndex(base = 'galerie/', filtre = {}) {
    let idx;
    try { const r = await fetch(base + 'index.json', { cache: 'no-store' }); if (!r.ok) return []; idx = await r.json(); } catch (e) { return []; }
    return (idx.items || []).filter((e) => Object.entries(filtre).every(([k, v]) => v == null || e[k] === v))
      .map((e) => ({ ...e, vignette: base + e.dir + '/vignette.png', calque: base + e.dir + '/calque.png', metaUrl: base + e.dir + '/meta.json' }));
  }
  async function chargerCalque(item) {
    const r = await fetch(item.calque); if (!r.ok) throw new Error('calque introuvable : ' + item.calque);
    const p = await lirePNG(new Uint8Array(await r.arrayBuffer()));
    return { rgba: p.rgba, w: p.w, h: p.h, meta: { ...item, ...(p.meta || {}) } };
  }

  const api = { FORMAT, VERSION, LICENCE, REPO, DIMS, STYLES, PARTIES, NEUTRE, fondNeutre, exporterCalque, recomposer, enSurcouche, compter, baseDe,
    meta, encoderPNG, lirePNG, nomFichier, urlFormulaire, preparer, partager, chargerIndex, chargerCalque };
  if (typeof module !== 'undefined' && module.exports) module.exports = api; else root.Galerie = api;
})(this);
