#!/usr/bin/env python3
"""Tests de creation.py avec des fichiers SYNTHÉTIQUES fabriqués ici (jamais une image du jeu).

  python3 .github/galerie/test_creation.py [--tmp DOSSIER] [--garder]

1. validateur : calques corrects (tenue, planche, PNG RVBA / RVB / palette) et une série de refus attendus ;
2. vignettes : dimensions et quelques pixels (mannequin neutre, planche vierge) ;
3. simulation complète de l'Action : dépôt « origin » local (branche remix), faux `gh` qui note ses appels,
   événement d'issue comme celui de GitHub ; vérifie branche poussée, fichiers, index.json, PR, commentaire ;
   puis une édition de l'issue (nouveau nom) et une issue refusée.
"""
import argparse, json, os, shutil, struct, subprocess, sys, tempfile, zlib

ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, ICI)
import creation as C  # noqa: E402


def effacer(d):
    """rmtree qui passe aussi les objets git en lecture seule (Windows)."""
    import stat
    shutil.rmtree(d, onerror=lambda f, p, e: (os.chmod(p, stat.S_IWRITE), f(p))) if os.path.exists(d) else None

OK, KO = 0, 0


def verif(cond, quoi):
    global OK, KO
    if cond:
        OK += 1
    else:
        KO += 1
        print('  ÉCHEC :', quoi)


# ---- fabrication d'images synthétiques -----------------------------------------------------------------------------
def motif(w, h, zones, couleur=(200, 30, 60)):
    """RVBA transparent avec des rectangles opaques (x, y, l, h) ; un dégradé pour avoir plusieurs couleurs."""
    px = bytearray(w * h * 4)
    for (x0, y0, zw, zh) in zones:
        for y in range(y0, y0 + zh):
            for x in range(x0, x0 + zw):
                i = (y * w + x) * 4
                px[i:i + 4] = bytes(((couleur[0] + x) & 255, (couleur[1] + y) & 255, couleur[2], 255))
    return px


def meta_txt(**m):
    return json.dumps(dict({'format': 'cb2calque', 'version': 1}, **m), ensure_ascii=True)


def png_rgb(w, h, rgb):
    lignes = b''.join(b'\0' + bytes(rgb[y * w * 3:(y + 1) * w * 3]) for y in range(h))
    return C.SIG + C._bloc(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + C._bloc(b'IDAT', zlib.compress(lignes)) + C._bloc(b'IEND', b'')


def png_palette4(w, h, idx, pal, trns):
    """Palette 4 bits, filtre Sub sur chaque ligne (pour tester les filtres et le dépaquetage)."""
    ligne = (w + 1) // 2
    brut = b''
    for y in range(h):
        r = bytearray(ligne)
        for x in range(w):
            r[x // 2] |= idx[y * w + x] << (4 if x % 2 == 0 else 0)
        f = bytearray(r[i] - (r[i - 1] if i else 0) & 255 for i in range(ligne))
        brut += b'\1' + bytes(f)
    return (C.SIG + C._bloc(b'IHDR', struct.pack('>IIBBBBB', w, h, 4, 3, 0, 0, 0)) + C._bloc(b'PLTE', bytes(sum(pal, ())))
            + C._bloc(b'tRNS', bytes(trns)) + C._bloc(b'IDAT', zlib.compress(brut)) + C._bloc(b'IEND', b''))


FORM_T = {'type': 'tenue', 'rider': 'yaggi', 'partie': 'haut', 'code': '', 'base': '', 'nom': 'Veste rouge', 'auteur': 'Testeur'}
FORM_P = {'type': 'planche', 'rider': '', 'partie': '', 'code': '', 'base': '', 'nom': 'Flammes', 'auteur': 'Testeur'}


def refus(png, form, attendu):
    try:
        C.valider(png, form)
    except C.Refus as e:
        verif(attendu.lower() in e.fr.lower(), f'refus « {attendu} » attendu, reçu « {e.fr} »')
        return
    verif(False, f'refus « {attendu} » attendu, accepté')


def tests_validateur(tmp):
    print('1. validateur')
    tenue = C.ecrire_png(128, 256, motif(128, 256, [(10, 50, 40, 30), (70, 120, 20, 20)]),
                         {'cb2calque': meta_txt(type='tenue', rider='yaggi', slot='FRM1_00', partie='haut', base='original:FRM1_00', name='x', author='y')})
    meta, calque, vign, av = C.valider(tenue, FORM_T)
    verif(meta['slot'] == 'FRM1_00' and meta['base'] == 'original:FRM1_00' and meta['partie'] == 'haut', 'méta tenue')
    verif(meta['name'] == 'Veste rouge' and meta['author'] == 'Testeur', 'nom/auteur du formulaire prioritaires')
    w, h, px, tx = C.lire_png(calque)
    verif((w, h) == (128, 256) and json.loads(tx['cb2calque'])['slot'] == 'FRM1_00', 'calque ré-encodé lisible')
    verif(px[(55 * 128 + 15) * 4 + 3] == 255 and px[3] == 0 and px[0:3] == b'\0\0\0', 'alpha conservé, RVB nul sous alpha 0')
    open(os.path.join(tmp, 'vignette_tenue.png'), 'wb').write(vign)
    vw, vh, vpx, _ = C.lire_png(vign)
    verif((vw, vh) == (280, 272), 'vignette tenue 280 × 272')
    verif(tuple(vpx[(100 * 280 + 75) * 4:(100 * 280 + 75) * 4 + 3]) != C.FOND, 'le mannequin est dessiné au centre')
    # sans métadonnées dans le PNG (si GitHub les retirait) : le formulaire suffit
    nu = C.ecrire_png(128, 256, motif(128, 256, [(0, 0, 64, 40)]))
    meta, *_ = C.valider(nu, dict(FORM_T, code='FRM1_21', base='vierge'))
    verif(meta['slot'] == 'FRM1_21' and meta['base'] == 'vierge', 'tenue sans méta : code du formulaire')
    # planche vierge en RVB (tout opaque), via le code du formulaire
    rgb = bytes((x * 2 & 255, y * 4 & 255, 90)[c] for y in range(64) for x in range(128) for c in range(3))
    meta, calque, vign, av = C.valider(png_rgb(128, 64, rgb), dict(FORM_P, code='AA-3', base='vierge'))
    verif(meta['style'] == 1 and meta['boardType'] == 2 and meta['couverture'] == 1.0, 'planche RVB, style AA type 3')
    open(os.path.join(tmp, 'vignette_planche.png'), 'wb').write(vign)
    verif(C.lire_png(vign)[:2] == (272, 104), 'vignette planche 272 × 104')
    # planche sur un original, palette 4 bits + transparence, filtre Sub
    idx = [(x // 16) % 3 if 20 <= x < 100 and 8 <= y < 24 else 3 for y in range(64) for x in range(128)]
    pal = [(250, 120, 0), (0, 90, 200), (255, 255, 255), (0, 0, 0)]
    p = png_palette4(128, 64, idx, pal, [255, 255, 255, 0])
    meta, calque, vign, av = C.valider(p, dict(FORM_P, code='FS-1', base='original:7'))
    _, _, px, _ = C.lire_png(calque)
    verif(meta['base'] == 'original:7' and px[(10 * 128 + 50) * 4:(10 * 128 + 50) * 4 + 4] == bytes((250, 120, 0, 255)) and px[3] == 0, 'palette 4 bits décodée')
    verif(not av, 'pas d\'avertissement à faible couverture')
    full = C.ecrire_png(128, 64, motif(128, 64, [(0, 0, 128, 64)]))
    verif(C.valider(full, dict(FORM_P, code='FS-1', base='original:3'))[3], 'avertissement : base originale couverte à 100 %')
    # refus attendus
    refus(b'GIF89a....', FORM_T, "pas une image PNG")
    refus(C.ecrire_png(128, 128, motif(128, 128, [(0, 0, 9, 9)])), dict(FORM_T, code='FRM1_00'), '128 × 256')
    refus(C.ecrire_png(128, 64, motif(128, 64, [(0, 0, 9, 9)])), dict(FORM_T, code='FRM1_00'), '128 × 256')
    semi = motif(128, 256, [(0, 0, 9, 9)]); semi[3] = 128
    refus(C.ecrire_png(128, 256, semi), dict(FORM_T, code='FRM1_00'), 'transparence partielle')
    refus(C.ecrire_png(128, 256, bytearray(128 * 256 * 4)), dict(FORM_T, code='FRM1_00'), 'calque vide')
    bon = C.ecrire_png(128, 256, motif(128, 256, [(0, 0, 9, 9)]))
    refus(bon, dict(FORM_T, code='FRM2_00'), "code d'emplacement")
    refus(bon, dict(FORM_T, code='FRM1_00', rider=''), 'rider manquant')
    refus(bon, dict(FORM_T, code='FRM1_00', nom='<script>'), 'seulement des lettres')
    refus(bon, dict(FORM_T, code='FRM1_00', nom='voir https://x.y'), 'pas de lien')
    refus(bon, dict(FORM_T, code='FRM1_00', nom='a' * 41), 'entre 2 et 40')
    refus(bon, dict(FORM_T, code='FRM1_00', auteur=''), 'auteur manquant')
    refus(bon, dict(FORM_T, code='FRM1_00', base='original:FRM2_00'), 'pas un emplacement')
    refus(bon, dict(FORM_T, code='FRM1_00', base='copie'), 'base')
    jin = C.ecrire_png(128, 256, motif(128, 256, [(0, 0, 9, 9)]), {'cb2calque': meta_txt(type='tenue', rider='jin', slot='FRM2_00')})
    refus(jin, FORM_T, 'tenue de Jin mais le formulaire dit Yaggi')
    pl = C.ecrire_png(128, 64, motif(128, 64, [(0, 0, 9, 9)]), {'cb2calque': meta_txt(type='planche', style=0, boardType=0)})
    refus(pl, FORM_T, 'le fichier est une planche')
    refus(C.ecrire_png(128, 256, motif(128, 256, [(0, 0, 9, 9)]), {'cb2calque': meta_txt(type='tenue', version=9)}), FORM_T, 'trop récent')
    refus(C.ecrire_png(128, 64, motif(128, 64, [(0, 0, 9, 9)])), dict(FORM_P, code='ZZ-1'), 'style-type')
    refus(C.ecrire_png(128, 64, motif(128, 64, [(0, 0, 9, 9)])), dict(FORM_P, code='FS-1', base='original:21'), 'de 0 à 20')
    abime = bytearray(bon); abime[40] ^= 0xff
    refus(bytes(abime), dict(FORM_T, code='FRM1_00'), 'abîmé')
    refus(bon + b'\0' * C.TAILLE_MAX, dict(FORM_T, code='FRM1_00'), 'trop lourd')
    # bombe zlib : IDAT qui se décompresse bien au-delà de la taille attendue
    bombe = C.SIG + C._bloc(b'IHDR', struct.pack('>IIBBBBB', 128, 256, 8, 6, 0, 0, 0)) + C._bloc(b'IDAT', zlib.compress(b'\0' * 50_000_000, 9)) + C._bloc(b'IEND', b'')
    refus(bombe, dict(FORM_T, code='FRM1_00'), 'abîmé')
    seize = C.SIG + C._bloc(b'IHDR', struct.pack('>IIBBBBB', 128, 256, 16, 6, 0, 0, 0)) + C._bloc(b'IDAT', zlib.compress(b'')) + C._bloc(b'IEND', b'')
    refus(seize, dict(FORM_T, code='FRM1_00'), '16 bits')
    # lecture du formulaire tel que GitHub le rend
    verif(C.slug('Père Noël !') == 'pere-noel' and C.slug('***') == 'creation', 'slug')


CORPS = """### Type de création / Creation type

{type}

### Rider (tenue) / Rider (outfit)

{rider}

### Emplacement / Part

Haut (veste) / Top (jacket)

### Code technique (rempli par l'éditeur) / Technical code (filled in by the editor)

{code}

### Base (remplie par l'éditeur) / Base (filled in by the editor)

_No response_

### Nom de la création / Creation name

{nom}

### Auteur (pseudo) / Author (nickname)

Testeur

### Fichier du calque / Layer file

<img width="128" height="256" alt="veste.cb2calque.png" src="https://github.com/user-attachments/assets/{asset}" />

### Licence / License

- [{coche}] J'ai créé ceci moi-même et j'accepte qu'il soit publié sous licence CC BY 4.0 (avec mon pseudo). / I made this myself
"""

FAUX_GH = r'''
import json, sys, os
etat = os.environ['FAUX_GH_ETAT']
s = json.load(open(etat)) if os.path.exists(etat) else {'appels': [], 'prs': [], 'coms': []}
a = sys.argv[1:]; entree = sys.stdin.read() if not sys.stdin.isatty() else ''
s['appels'].append({'args': a, 'stdin': entree})
out = ''
if a[:1] == ['api'] and a[-1:] != ['-'] and 'comments' in a[1]:
    out = chr(10).join(json.dumps({'id': c['id'], 'body': c['body'], 'login': 'github-actions[bot]'}) for c in s['coms'])
elif a[:1] == ['api'] and '-X' in a:
    cid = int(a[a.index('-X') + 2].rsplit('/', 1)[1]); [c.update(body=json.loads(entree)['body']) for c in s['coms'] if c['id'] == cid]
elif a[:1] == ['api']:
    s['coms'].append({'id': len(s['coms']) + 1, 'body': json.loads(entree)['body']})
elif a[:2] == ['pr', 'list']:
    out = json.dumps([{'url': u} for u in s['prs']])
elif a[:2] == ['pr', 'create']:
    s['prs'].append('https://github.com/o/r/pull/%d' % (len(s['prs']) + 1)); out = s['prs'][-1]
json.dump(s, open(etat, 'w'))
print(out)
'''


def tests_action(tmp, garder):
    print("2. simulation de l'Action")
    run = lambda *a, **k: subprocess.run(a, check=True, capture_output=True, text=True, **k).stdout
    origin, clone, assets = (os.path.join(tmp, n) for n in ('origin.git', 'remix', 'assets'))
    for d in (origin, clone, assets):
        effacer(d)
    os.makedirs(assets)
    run('git', 'init', '-q', '--bare', '-b', 'remix', origin)
    graine = os.path.join(tmp, 'graine'); effacer(graine)
    run('git', 'init', '-q', '-b', 'remix', graine)
    os.makedirs(os.path.join(graine, 'site', 'remix')); open(os.path.join(graine, 'site', 'remix', 'index.html'), 'w').write('x')
    run('git', '-C', graine, 'add', '-A'); run('git', '-C', graine, '-c', 'user.name=t', '-c', 'user.email=t@t', 'commit', '-qm', 'base')
    run('git', '-C', graine, 'push', '-q', origin, 'remix')
    run('git', 'clone', '-q', '-b', 'remix', '--depth', '1', 'file://' + origin.replace('\\', '/'), clone)
    faux = os.path.join(tmp, 'faux_gh.py'); open(faux, 'w').write(FAUX_GH)
    etat = os.path.join(tmp, 'faux_gh.json')
    if os.path.exists(etat):
        os.remove(etat)
    env = dict(os.environ, CB2_GH=f'"{sys.executable.replace(os.sep, "/")}" "{faux.replace(os.sep, "/")}"', CB2_TEST_ASSETS=assets, FAUX_GH_ETAT=etat)
    open(os.path.join(assets, 'a1'), 'wb').write(C.ecrire_png(128, 256, motif(128, 256, [(10, 50, 40, 30)]),
                                                              {'cb2calque': meta_txt(type='tenue', rider='yaggi', slot='FRM1_00', base='vierge')}))

    def issue(nom, coche='X', asset='a1', action='opened'):
        corps = CORPS.format(type='Tenue / Outfit', rider='Yaggi', code='FRM1_00', nom=nom, asset=asset, coche=coche)
        ev = {'action': action, 'issue': {'number': 7, 'title': '[Création] ' + nom, 'body': corps, 'state': 'open',
                                          'labels': [{'name': 'creation'}], 'user': {'login': 'joueur'}}}
        p = os.path.join(tmp, 'event.json'); json.dump(ev, open(p, 'w', encoding='utf-8'))
        return subprocess.run([sys.executable, os.path.join(ICI, 'creation.py'), '--event', p, '--remix', clone, '--repo', 'o/r'],
                              capture_output=True, text=True, env=env)

    r = issue('Veste rouge')
    verif(r.returncode == 0, 'exécution : ' + r.stderr[-500:])
    br = run('git', '--git-dir', origin, 'ls-tree', '-r', '--name-only', 'galerie/creation-7')
    verif('site/remix/galerie/tenue/veste-rouge-7/calque.png' in br and 'site/remix/galerie/tenue/veste-rouge-7/vignette.png' in br
          and 'site/remix/galerie/index.json' in br and 'site/remix/galerie/tenue/veste-rouge-7/meta.json' in br, 'fichiers poussés')
    idx = json.loads(run('git', '--git-dir', origin, 'show', 'galerie/creation-7:site/remix/galerie/index.json'))
    verif(len(idx['items']) == 1 and idx['items'][0]['dir'] == 'tenue/veste-rouge-7' and idx['items'][0]['slot'] == 'FRM1_00', 'index.json')
    s = json.load(open(etat))
    verif(len(s['prs']) == 1 and any(c['args'][:2] == ['pr', 'create'] and '--base' in c['args'] and 'remix' in c['args'] for c in s['appels']), 'PR créée vers remix')
    verif(len(s['coms']) == 1 and 'pull/1' in s['coms'][0]['body'] and C.MARQUE in s['coms'][0]['body'], 'commentaire avec le lien de la PR')
    # édition : nouveau nom -> même branche, même PR (mise à jour), ancien dossier retiré, un seul commentaire
    r = issue('Veste bleue', action='edited')
    verif(r.returncode == 0, 'édition : ' + r.stderr[-500:])
    br = run('git', '--git-dir', origin, 'ls-tree', '-r', '--name-only', 'galerie/creation-7')
    verif('veste-bleue-7' in br and 'veste-rouge-7' not in br, 'édition : dossier renommé')
    s = json.load(open(etat))
    verif(len(s['prs']) == 1 and any(c['args'][:2] == ['pr', 'edit'] for c in s['appels']) and len(s['coms']) == 1, 'édition : PR et commentaire mis à jour')
    # refus : case non cochée, puis fichier vide
    r = issue('Veste verte', coche=' ', action='edited')
    s = json.load(open(etat))
    verif(r.returncode == 0 and 'doit être cochée' in s['coms'][0]['body'] and 'must be ticked' in s['coms'][0]['body'], 'refus licence FR/EN')
    open(os.path.join(assets, 'a2'), 'wb').write(C.ecrire_png(128, 256, bytearray(128 * 256 * 4)))
    r = issue('Veste verte', asset='a2', action='edited')
    s = json.load(open(etat))
    verif('calque vide' in s['coms'][0]['body'] and len(s['coms']) == 1, 'refus calque vide (commentaire unique mis à jour)')
    if garder:
        print('  dépôt simulé :', origin)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--tmp'); ap.add_argument('--garder', action='store_true')
    a = ap.parse_args()
    tmp = a.tmp or tempfile.mkdtemp(prefix='cb2galerie-')
    os.makedirs(tmp, exist_ok=True)
    tests_validateur(tmp)
    tests_action(tmp, a.garder)
    print(f'{OK} vérifications réussies, {KO} échec(s)')
    if not a.garder and not a.tmp:
        effacer(tmp)
    return 1 if KO else 0


if __name__ == '__main__':
    sys.exit(main())
