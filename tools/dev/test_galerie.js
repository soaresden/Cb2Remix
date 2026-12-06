// Tests de site/remix/galerie.js (Node 18+) avec des textures SYNTHÉTIQUES (jamais une image du jeu).
//   node tools/dev/test_galerie.js [dossier]   -> écrit aussi tenue.cb2calque.png / planche.cb2calque.png dans [dossier]
//   pour les passer au validateur de l'Action (branche main) :
//   python3 .github/galerie/creation.py --fichier dossier/tenue.cb2calque.png --sortie dossier/v
const G = require('../../site/remix/galerie.js'), fs = require('fs'), path = require('path');
let ok = 0, ko = 0;
const verif = (c, quoi) => { if (c) ok++; else { ko++; console.log('  ÉCHEC :', quoi); } };
// « originale » synthétique : un dégradé ; la « modifiée » : l'originale + deux rectangles peints + un texel repeint à l'identique
function texture(w, h) { const t = new Uint8ClampedArray(w * h * 4); for (let i = 0; i < w * h; i++) t.set([(i * 7) & 255, (i >> 7) & 255, 90, 255], i * 4); return t; }
function peindre(t, w, x0, y0, rw, rh, c) { for (let y = y0; y < y0 + rh; y++) for (let x = x0; x < x0 + rw; x++) t.set([...c, 255], (y * w + x) * 4); }
(async () => {
  const dir = process.argv[2]; if (dir) fs.mkdirSync(dir, { recursive: true });
  // (a) export : seuls les texels changés
  const [W, H] = G.DIMS.tenue, orig = texture(W, H), mod = orig.slice();
  peindre(mod, W, 10, 50, 40, 30, [220, 20, 40]); peindre(mod, W, 70, 120, 20, 20, [20, 160, 60]);
  const cal = G.exporterCalque(mod, orig);
  verif(G.compter(cal) === 40 * 30 + 20 * 20, 'compte des texels peints : ' + G.compter(cal));
  verif(cal[3] === 0 && cal[0] === 0, 'texel non peint : transparent, RVB nul');
  // (b) recomposition = la texture modifiée, exactement
  const re = G.recomposer(orig, cal);
  verif(re.every((v, i) => v === mod[i]), 'original + calque = texture modifiée');
  verif(G.recomposer(G.fondNeutre('tenue'), cal)[3] === 255, 'recomposition sur le fond neutre');
  // surcouche déjà faite (mannequin) : normalisée, alpha 0/255
  const over = new Uint8ClampedArray(W * H * 4); over.set([1, 2, 3, 200], 0); over.set([9, 9, 9, 40], 4);
  const n = G.enSurcouche(over); verif(n[3] === 255 && n[7] === 0 && n[4] === 0, 'surcouche normalisée');
  // PNG : aller-retour, métadonnées ASCII (accents échappés)
  const m = { type: 'tenue', rider: 'yaggi', slot: 'FRM1_00', partie: 'haut', base: 'original:FRM1_00', name: 'Père Noël', author: 'Testeur' };
  const r = await G.preparer(cal, m);
  verif(r.fichier === 'pere-noel.cb2calque.png', 'nom de fichier : ' + r.fichier);
  const lu = await G.lirePNG(r.octets);
  verif(lu.w === 128 && lu.h === 256 && lu.meta.name === 'Père Noël' && lu.meta.format === 'cb2calque' && lu.meta.licence === 'CC-BY-4.0', 'PNG relu avec ses métadonnées');
  verif(lu.rgba.every((v, i) => v === cal[i]), 'PNG relu : pixels identiques');
  const bin = Buffer.from(r.octets).toString('latin1'), tx = bin.slice(bin.indexOf('tEXt'), bin.indexOf('IDAT'));
  verif(tx.includes('P\\u00e8re') && ![...tx].some((ch) => ch.charCodeAt(0) > 127), 'bloc tEXt en ASCII (accents échappés)');
  const u = new URL(r.url);
  verif(u.pathname === '/soaresden/Cb2Remix/issues/new' && u.searchParams.get('template') === 'creation.yml' && u.searchParams.get('code') === 'FRM1_00'
    && u.searchParams.get('rider') === 'Yaggi' && u.searchParams.get('base') === 'original:FRM1_00' && u.searchParams.get('nom') === 'Père Noël', 'URL du formulaire');
  if (dir) fs.writeFileSync(path.join(dir, 'tenue.cb2calque.png'), r.octets);
  // planche partie d'un original (index 7)
  const [BW, BH] = G.DIMS.planche, bo = texture(BW, BH), bm = bo.slice(); peindre(bm, BW, 20, 8, 80, 16, [250, 120, 0]);
  const bc = G.exporterCalque(bm, bo);
  const rb = await G.preparer(bc, { type: 'planche', style: 1, boardType: 2, base: 'original:7', name: 'Flammes', author: 'Testeur' });
  verif(new URL(rb.url).searchParams.get('code') === 'AA-3', 'code de planche AA-3');
  verif(JSON.stringify(G.baseDe(rb.meta, true)) === '{"disque":"planche","index":7}' && G.baseDe(rb.meta, false).neutre, 'baseDe planche');
  verif(G.baseDe({ type: 'tenue', slot: 'FRM1_00', base: 'vierge' }, true).slot === 'FRM1_00', 'baseDe tenue vierge -> emplacement');
  if (dir) fs.writeFileSync(path.join(dir, 'planche.cb2calque.png'), rb.octets);
  // refus côté éditeur
  const refus = async (f, quoi) => { try { await f(); verif(false, quoi + ' : accepté'); } catch (e) { ok++; } };
  await refus(() => G.preparer(new Uint8ClampedArray(W * H * 4), m), 'calque vide');
  await refus(() => G.preparer(cal, { ...m, name: '<b>x</b>' }), 'nom avec balises');
  await refus(() => G.preparer(cal, { ...m, name: 'voir http://x' }), 'nom avec lien');
  await refus(() => G.preparer(bc, m), 'mauvaises dimensions');
  await refus(() => G.preparer(bc, { type: 'planche', style: 0, boardType: 0, base: 'original:21', name: 'Abc', author: 'Abc' }), 'original:21');
  // index de la galerie (fetch simulé)
  global.fetch = async (u) => ({ ok: true, json: async () => ({ version: 1, items: [{ id: 'a-1', type: 'tenue', dir: 'tenue/a-1', rider: 'jin' }, { id: 'b-2', type: 'planche', dir: 'planche/b-2' }] }) });
  const items = await G.chargerIndex('galerie/', { type: 'tenue' });
  verif(items.length === 1 && items[0].vignette === 'galerie/tenue/a-1/vignette.png' && items[0].calque === 'galerie/tenue/a-1/calque.png', 'chargerIndex + filtre');
  global.fetch = async () => ({ ok: false });
  verif((await G.chargerIndex()).length === 0, 'index absent : liste vide');
  console.log(`${ok} vérifications réussies, ${ko} échec(s)`);
  process.exit(ko ? 1 : 0);
})();
