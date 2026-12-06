#!/usr/bin/env python3
"""Galerie communautaire du Remix : traite une issue « Partager une création » (.github/ISSUE_TEMPLATE/creation.yml).

Appelé par .github/workflows/creation.yml (ouverture / édition d'une issue du formulaire, ou à la main). Étapes :
  1. lit l'issue (champs du formulaire) ;
  2. télécharge le fichier joint (un calque .cb2calque.png, hébergé par GitHub) ;
  3. le VALIDE (PNG, dimensions, alpha 0/255, métadonnées, nom, auteur, licence) ; sinon commente l'issue (FR/EN) ;
  4. le ré-encode proprement (aucun bloc du fichier d'origine n'est gardé), génère une vignette (mannequin neutre ou
     planche vierge dessinés ici, aucune donnée du jeu), écrit meta.json et met à jour site/remix/galerie/index.json ;
  5. pousse la branche galerie/creation-<n> et ouvre (ou met à jour) une pull request vers `remix` ; commente l'issue.

Format du calque : docs/galerie.md (branche remix). Aucune dépendance : Python 3.8+ seul (zlib, json, urllib).
Ne lance jamais rien qui vienne de l'issue : le texte n'est que lu, le PNG n'est que décodé (taille bornée).

Usage : creation.py --event $GITHUB_EVENT_PATH --remix <checkout de remix> [--repo owner/nom]
        creation.py --issue 12 --remix ...           (workflow_dispatch : l'issue est lue avec gh)
        creation.py --fichier calque.png --type tenue --sortie dossier/   (validation seule, en local)
Variables de test : CB2_GH (commande gh à utiliser), CB2_TEST_ASSETS (dossier local à la place des téléchargements).
"""
import argparse, datetime, hashlib, json, math, os, re, shlex, struct, subprocess, sys, unicodedata, urllib.request, zlib

FORMAT, VERSION, LICENCE = 'cb2calque', 1, 'CC-BY-4.0'
DIMS = {'tenue': (128, 256), 'planche': (128, 64)}
TAILLE_MAX = 256 * 1024                         # octets du fichier joint
MARQUE = '<!-- cb2-galerie -->'                 # repère du commentaire tenu à jour par l'Action
LABEL = 'creation'

# ---- riders et emplacements (identifiants seulement, comme site/remix/cb2.js) --------------------------------------
def _combos(pre):
    return [f'{pre}_{a}{b}' for a in '012' for b in '012']
RIDERS = {
    'yaggi': ('Yaggi', _combos('FRM1')), 'jin': ('Jin', _combos('FRM2')),
    'cindy': ('Cindy', _combos('FRFM1') + [f'FRFM1_S{k}' for k in range(3)]),
    'irin': ('Irin', _combos('FRFM2') + [f'FRFM2_S{k}' for k in range(3)]),
    'boss': ('Boss', ['BOSS0', 'BOSS1']), 'gray': ('Gray', ['GRAY0', 'GRAY1']), 'snow': ('Snowman', ['SNOW0', 'SNOW1']),
}
PARTIES = ('haut', 'bas', 'tout')
STYLES = ('FS', 'AA', 'AL')                    # Free Style, All-Around, Alpine (ordre de site/remix/board.js)
STYLES_NOMS = ('Free Style', 'All-Around', 'Alpine')
N_ORIGINAUX_PLANCHE = 21                        # BOARD.DAT : 18 motifs (6 par style) + 3 SPECIAL


class Refus(Exception):
    """Création refusée : (fr, en)."""
    def __init__(self, fr, en):
        super().__init__(fr)
        self.fr, self.en = fr, en


# ---- PNG : lecture stricte, écriture canonique --------------------------------------------------------------------
SIG = b'\x89PNG\r\n\x1a\n'


def lire_png(data):
    """Renvoie (w, h, rgba: bytearray, textes: dict). Couleurs 8 bits : RVBA, RVB, niveaux de gris (+alpha), palette."""
    bad = lambda fr, en: Refus(fr, en)
    if not data.startswith(SIG):
        raise bad("le fichier n'est pas une image PNG", 'the file is not a PNG image')
    pos, ihdr, idat, plte, trns, textes, fin = 8, None, [], None, None, {}, False
    while pos + 12 <= len(data):
        n, typ = struct.unpack('>I4s', data[pos:pos + 8])
        if n > len(data) - pos - 12:
            raise bad('PNG tronqué', 'truncated PNG')
        corps, crc = data[pos + 8:pos + 8 + n], data[pos + 8 + n:pos + 12 + n]
        if zlib.crc32(typ + corps) & 0xffffffff != struct.unpack('>I', crc)[0]:
            raise bad('PNG abîmé (somme de contrôle)', 'damaged PNG (checksum)')
        if not re.fullmatch(rb'[A-Za-z]{4}', typ):
            raise bad('PNG abîmé (bloc inconnu)', 'damaged PNG (bad chunk)')
        pos += 12 + n
        if ihdr is None and typ != b'IHDR':
            raise bad('PNG abîmé (IHDR absent)', 'damaged PNG (no IHDR)')
        if typ == b'IHDR':
            if n != 13 or ihdr is not None:
                raise bad('PNG abîmé (IHDR)', 'damaged PNG (IHDR)')
            ihdr = struct.unpack('>IIBBBBB', corps)
        elif typ == b'IDAT':
            idat.append(corps)
        elif typ == b'PLTE':
            plte = corps
        elif typ == b'tRNS':
            trns = corps
        elif typ == b'tEXt' and b'\0' in corps:
            k, v = corps.split(b'\0', 1)
            textes[k.decode('latin-1')] = v.decode('latin-1')
        elif typ == b'iTXt' and corps.count(b'\0') >= 3:
            k, reste = corps.split(b'\0', 1)
            comp, reste = reste[0], reste[2:]
            _, reste = reste.split(b'\0', 1)
            _, v = reste.split(b'\0', 1)
            if comp == 0:
                textes[k.decode('latin-1')] = v.decode('utf-8', 'replace')
        elif typ == b'IEND':
            fin = True
            break
        elif typ[0:1].isupper():
            raise bad('PNG avec un bloc critique inconnu', 'PNG with an unknown critical chunk')
    if not ihdr or not fin or not idat:
        raise bad('PNG incomplet', 'incomplete PNG')
    w, h, prof, coul, comp, filt, entrel = ihdr
    if comp or filt:
        raise bad('PNG non standard', 'non-standard PNG')
    if entrel:
        raise bad('PNG entrelacé : réexporte-le depuis l\'éditeur', 'interlaced PNG: export it again from the editor')
    canaux = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}.get(coul)
    if canaux is None or not (prof == 8 or (coul == 3 and prof in (1, 2, 4))):
        raise bad('PNG en couleurs 16 bits ou format inconnu : il faut du 8 bits', '16-bit or unknown PNG colour format: 8-bit needed')
    if w > 1024 or h > 1024 or w < 1 or h < 1:
        raise bad(f'image de {w} × {h} : beaucoup trop grande', f'{w} × {h} image: far too large')
    ligne = (w * canaux * prof + 7) // 8
    attendu = h * (1 + ligne)
    d = zlib.decompressobj()
    brut = d.decompress(b''.join(idat), attendu + 1)
    if len(brut) != attendu or d.unconsumed_tail or not d.eof:
        raise bad('PNG abîmé (données de l\'image)', 'damaged PNG (image data)')
    bpp = max(1, canaux * prof // 8)
    out, prec = bytearray(), bytearray(ligne)
    for y in range(h):
        f, r = brut[y * (ligne + 1)], bytearray(brut[y * (ligne + 1) + 1:(y + 1) * (ligne + 1)])
        if f == 1:
            for i in range(bpp, ligne): r[i] = (r[i] + r[i - bpp]) & 255
        elif f == 2:
            for i in range(ligne): r[i] = (r[i] + prec[i]) & 255
        elif f == 3:
            for i in range(ligne): r[i] = (r[i] + (((r[i - bpp] if i >= bpp else 0) + prec[i]) >> 1)) & 255
        elif f == 4:
            for i in range(ligne):
                a, b, c = (r[i - bpp] if i >= bpp else 0), prec[i], (prec[i - bpp] if i >= bpp else 0)
                p = a + b - c; pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                r[i] = (r[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        elif f != 0:
            raise bad('PNG abîmé (filtre)', 'damaged PNG (filter)')
        out += r
        prec = r
    rgba = bytearray(w * h * 4)
    if coul == 3:
        if not plte or len(plte) % 3:
            raise bad('PNG à palette sans palette', 'palette PNG without a palette')
        pal = [tuple(plte[i:i + 3]) + ((trns[i // 3] if trns and i // 3 < len(trns) else 255),) for i in range(0, len(plte), 3)]
        par = 8 // prof
        for y in range(h):
            for x in range(w):
                o = y * ligne
                v = (out[o + x // par] >> (8 - prof * (x % par + 1))) & ((1 << prof) - 1) if prof < 8 else out[o + x]
                if v >= len(pal):
                    raise bad('PNG abîmé (palette)', 'damaged PNG (palette)')
                rgba[(y * w + x) * 4:(y * w + x) * 4 + 4] = bytes(pal[v])
    else:
        cle = struct.unpack('>3H', trns) if (trns and coul == 2 and len(trns) == 6) else struct.unpack('>H', trns) * 3 if (trns and coul == 0 and len(trns) == 2) else None
        for i in range(w * h):
            p = out[i * canaux:(i + 1) * canaux]
            if coul == 6: px = p
            elif coul == 2: px = bytes(p) + (b'\0' if cle and tuple(p) == cle else b'\xff')
            elif coul == 4: px = bytes((p[0], p[0], p[0], p[1]))
            else: px = bytes((p[0], p[0], p[0], 0 if cle and (p[0],) * 3 == cle else 255))
            rgba[i * 4:i * 4 + 4] = px
    return w, h, rgba, textes


def _bloc(typ, corps):
    return struct.pack('>I', len(corps)) + typ + corps + struct.pack('>I', zlib.crc32(typ + corps) & 0xffffffff)


def ecrire_png(w, h, rgba, textes=None):
    """PNG RVBA 8 bits canonique (filtre 0, zlib 9), blocs tEXt en ASCII."""
    lignes = b''.join(b'\0' + bytes(rgba[y * w * 4:(y + 1) * w * 4]) for y in range(h))
    out = SIG + _bloc(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0))
    for k, v in (textes or {}).items():
        out += _bloc(b'tEXt', k.encode('latin-1') + b'\0' + v.encode('ascii'))
    return out + _bloc(b'IDAT', zlib.compress(lignes, 9)) + _bloc(b'IEND', b'')


# ---- vignettes (dessinées ici : mannequin neutre, planche vierge ; aucune donnée du jeu) -----------------------------
FOND, NEUTRE, BORD = (28, 32, 40), (226, 226, 232), (70, 76, 88)
# zones de la texture du mannequin (site/remix/app.js, MAN_AREAS) : nom, x, y, l, h
ZONES = {'head': (0, 0, 64, 40), 'hands': (64, 0, 32, 40), 'feet': (96, 0, 32, 40), 'torso': (0, 40, 128, 72),
         'armL': (0, 112, 64, 36), 'armR': (64, 112, 64, 36), 'hips': (0, 148, 128, 28), 'legL': (0, 176, 64, 80),
         'legR': (64, 176, 64, 80)}


class Toile:
    def __init__(self, w, h, c):
        self.w, self.h, self.px = w, h, bytearray(bytes(c) + b'\xff') * (w * h)

    def mettre(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[(y * self.w + x) * 4:(y * self.w + x) * 4 + 3] = bytes(c)

    def png(self):
        return ecrire_png(self.w, self.h, self.px)


def _texel(calque, tw, x, y, fond):
    i = (y * tw + x) * 4
    return tuple(calque[i:i + 3]) if calque[i + 3] else fond


def _damier(x, y):
    return (200, 200, 206) if ((x >> 3) + (y >> 3)) & 1 else (232, 232, 238)


def vignette_tenue(calque, base):
    """280 × 272 : mannequin de face (texture plaquée comme dans l'éditeur sans disque) + la feuille de texture."""
    tw, th = DIMS['tenue']
    t = Toile(280, 272, FOND)
    ech, ox, oy = 0.135, 8 + 64, 8 + 252           # unités du mannequin -> pixels

    def echan(zone, u, v):                           # u, v dans [0, 1] de la zone
        x0, y0, zw, zh = ZONES[zone]
        u, v = min(1, max(0, u)), min(1, max(0, v))
        return _texel(calque, tw, min(tw - 1, int(x0 + 0.5 + u * (zw - 1))), min(th - 1, int(y0 + 0.5 + v * (zh - 1))), NEUTRE)

    def ombre(c, k):
        return tuple(int(v * k) for v in c)

    def cylindre(zone, cx, cy, haut, rt, rb, rz=0.0):
        cs, sn, demi = math.cos(rz), math.sin(rz), haut / 2
        ext = max(rt, rb) + demi
        for py in range(int(oy - (cy + ext) * ech), int(oy - (cy - ext) * ech) + 2):
            for px in range(int(ox + (cx - ext) * ech) - 1, int(ox + (cx + ext) * ech) + 2):
                mx, my = (px + 0.5 - ox) / ech - cx, (oy - py - 0.5) / ech - cy
                lx, ly = mx * cs + my * sn, -mx * sn + my * cs      # rotation inverse
                if abs(ly) > demi:
                    continue
                tt = (demi - ly) / haut                              # 0 en haut, 1 en bas
                r = rt + (rb - rt) * tt
                s = lx / r
                if abs(s) > 1:
                    continue
                t.mettre(px, py, ombre(echan(zone, 0.5 + math.asin(s) / (2 * math.pi), tt), 0.55 + 0.45 * math.sqrt(1 - s * s)))

    def boule(zone, cx, cy, r, sy=1.0):
        for py in range(int(oy - (cy + r * sy) * ech) - 1, int(oy - (cy - r * sy) * ech) + 2):
            for px in range(int(ox + (cx - r) * ech) - 1, int(ox + (cx + r) * ech) + 2):
                dx, dy = ((px + 0.5 - ox) / ech - cx) / r, -((oy - py - 0.5) / ech - cy) / (r * sy)
                q = 1 - dy * dy
                if dx * dx + dy * dy > 1 or q <= 0:
                    continue
                s = max(-1, min(1, dx / math.sqrt(q)))
                t.mettre(px, py, ombre(echan(zone, 0.5 + math.asin(s) / (2 * math.pi), math.acos(-dy) / math.pi), 0.55 + 0.45 * math.sqrt(max(0, 1 - dx * dx - dy * dy))))

    def boite(zone, cx, cy, bw, bh):
        for py in range(int(oy - (cy + bh / 2) * ech), int(oy - (cy - bh / 2) * ech) + 1):
            for px in range(int(ox + (cx - bw / 2) * ech), int(ox + (cx + bw / 2) * ech) + 1):
                u, v = ((px + 0.5 - ox) / ech - cx) / bw + 0.5, -((oy - py - 0.5) / ech - cy) / bh + 0.5
                if 0 <= u <= 1 and 0 <= v <= 1:
                    t.mettre(px, py, ombre(echan(zone, u, v), 0.8))

    for s in (-1, 1):                                # même géométrie que mannequinGeo() de l'éditeur
        cylindre('legL' if s < 0 else 'legR', s * 92, 420, 800, 78, 58, s * 0.05)
        boite('feet', s * 112, 45, 120, 90)
    cylindre('hips', 0, 905, 200, 160, 172)
    cylindre('torso', 0, 1270, 540, 185, 158)
    for s in (-1, 1):
        cylindre('armL' if s < 0 else 'armR', s * 262, 1215, 620, 62, 46, s * 0.16)
        boule('hands', s * 312, 860, 56)
    boule('head', 0, 1655, 112, 1.08)
    # la feuille de texture telle quelle (damier là où la texture du disque restera, si la base est l'original)
    for y in range(th):
        for x in range(tw):
            t.mettre(144 + x, 8 + y, _texel(calque, tw, x, y, NEUTRE if base == 'vierge' else _damier(x, y)))
    for x in range(143, 273):
        t.mettre(x, 7, BORD); t.mettre(x, 264, BORD)
    for y in range(7, 265):
        t.mettre(143, y, BORD); t.mettre(272, y, BORD)
    return t.png()


def vignette_planche(calque, base):
    """272 × 104 : les deux faces (dessus, dessous) sur une silhouette de planche vierge dessinée ici."""
    tw, th = DIMS['planche']
    t = Toile(272, 104, FOND)
    FW, FH, RX = 256, 40, 26.0                         # face affichée, rayon horizontal des spatules
    for k in range(2):
        y0 = 8 + k * (FH + 8)
        for py in range(FH):
            for px in range(FW):
                cx = RX if px < RX else FW - RX if px > FW - RX else px + 0.5
                dx, dy = (px + 0.5 - cx) / RX, (py + 0.5 - FH / 2) / (FH / 2)
                d = dx * dx + dy * dy if cx != px + 0.5 else dy * dy
                if d > 1:
                    continue
                x, y = min(tw - 1, px * tw // FW), k * 32 + min(31, py * 32 // FH)
                c = BORD if d > 0.86 else _texel(calque, tw, x, y, (245, 245, 245) if base == 'vierge' else _damier(px, py))
                t.mettre(8 + px, y0 + py, c)
    return t.png()


# ---- validation ---------------------------------------------------------------------------------------------------
TEXTE_OK = re.compile(r"[\w \-.'’!,&+]+")


def texte_propre(v, quoi, quoi_en, mini, maxi):
    v = unicodedata.normalize('NFC', (v or '').strip())
    v = re.sub(r'\s+', ' ', v)
    if not v:
        raise Refus(f'{quoi} manquant', f'{quoi_en} missing')
    if not (mini <= len(v) <= maxi):
        raise Refus(f'{quoi} : entre {mini} et {maxi} caractères', f'{quoi_en}: {mini} to {maxi} characters')
    if not TEXTE_OK.fullmatch(v) or re.search(r'https?|www\.', v, re.I):
        raise Refus(f"{quoi} : seulement des lettres, chiffres, espaces et - . ' ! , & + (pas de lien)",
                    f"{quoi_en}: only letters, digits, spaces and - . ' ! , & + (no link)")
    return v


def slug(nom):
    s = unicodedata.normalize('NFKD', nom).encode('ascii', 'ignore').decode().lower()
    return re.sub(r'[^a-z0-9]+', '-', s).strip('-')[:32].strip('-') or 'creation'


def analyser_base(base, typ, rider):
    base = (base or '').strip().lower().replace(' ', '')
    if base in ('', 'vierge', 'blank'):
        return 'vierge'
    m = re.fullmatch(r'original(?::([a-z0-9_]+))?', base)
    if not m:
        raise Refus(f'base « {base} » inconnue (vierge ou original:<n>)', f'unknown base "{base}" (vierge or original:<n>)')
    ident = m.group(1)
    if typ == 'planche':
        if ident is None or not ident.isdigit() or int(ident) >= N_ORIGINAUX_PLANCHE:
            raise Refus('planche : base original:<n> avec n de 0 à 20', 'board: base original:<n> with n from 0 to 20')
        return f'original:{int(ident)}'
    if ident is None:
        return 'original'
    ident = ident.upper()
    if ident not in RIDERS[rider][1]:
        raise Refus(f'base original:{ident} : pas un emplacement de {RIDERS[rider][0]}', f'base original:{ident}: not a slot of {RIDERS[rider][0]}')
    return f'original:{ident}'


def valider(png, form):
    """png : octets du fichier joint ; form : champs lus dans l'issue (type, rider, partie, code, base, nom, auteur).
    Renvoie (meta, calque_png_canonique, vignette_png, avertissements). Lève Refus."""
    if len(png) > TAILLE_MAX:
        raise Refus(f'fichier trop lourd ({len(png) // 1024} Ko, maximum {TAILLE_MAX // 1024} Ko)',
                    f'file too large ({len(png) // 1024} KB, at most {TAILLE_MAX // 1024} KB)')
    w, h, rgba, textes = lire_png(png)
    pm = {}
    if 'cb2calque' in textes:
        try:
            pm = json.loads(textes['cb2calque'])
            assert isinstance(pm, dict)
        except Exception:
            raise Refus('métadonnées cb2calque illisibles dans le PNG', 'unreadable cb2calque metadata in the PNG')
        if pm.get('format') != FORMAT:
            raise Refus('métadonnées : format inconnu', 'metadata: unknown format')
        if not isinstance(pm.get('version'), int) or pm['version'] > VERSION:
            raise Refus(f"format de calque version {pm.get('version')} : trop récent pour ce validateur", f"layer format version {pm.get('version')}: too recent for this validator")
    typ = pm.get('type') or form.get('type')
    if typ not in DIMS:
        raise Refus('type de création inconnu (tenue ou planche)', 'unknown creation type (outfit or board)')
    if form.get('type') and pm.get('type') and form['type'] != pm['type']:
        raise Refus(f"le fichier est une {pm['type']} mais le formulaire dit {form['type']} : corrige le formulaire (modifie l'issue)",
                    f"the file is a {'board' if pm['type'] == 'planche' else 'outfit'} but the form says otherwise: fix the form (edit the issue)")
    if (w, h) != DIMS[typ]:
        raise Refus(f'{typ} : l\'image doit faire {DIMS[typ][0]} × {DIMS[typ][1]} pixels (reçu {w} × {h})',
                    f"{'board' if typ == 'planche' else 'outfit'}: the image must be {DIMS[typ][0]} × {DIMS[typ][1]} pixels (got {w} × {h})")
    # alpha : 0 (rien de peint, la texture de base reste) ou 255 (peint) ; rien entre les deux
    peints = 0
    for i in range(3, len(rgba), 4):
        a = rgba[i]
        if a == 255:
            peints += 1
        elif a == 0:
            rgba[i - 3:i] = b'\0\0\0'
        else:
            raise Refus('transparence partielle dans le calque : seuls « peint » (opaque) et « non peint » (transparent) sont admis ; réexporte depuis l\'éditeur',
                        'partial transparency in the layer: only painted (opaque) and unpainted (transparent) texels are allowed; export again from the editor')
    if peints < 8:
        raise Refus('calque vide : rien n\'a été peint', 'empty layer: nothing was painted')
    meta = {'format': FORMAT, 'version': VERSION, 'type': typ}
    if typ == 'tenue':
        rider = (pm.get('rider') or form.get('rider') or '').lower()
        if rider not in RIDERS:
            raise Refus('rider manquant ou inconnu', 'missing or unknown rider')
        if form.get('rider') and pm.get('rider') and form['rider'] != pm['rider']:
            raise Refus(f"le fichier est une tenue de {RIDERS[pm['rider']][0] if pm['rider'] in RIDERS else pm['rider']} mais le formulaire dit {RIDERS[form['rider']][0]} : corrige le formulaire",
                        f"the file is an outfit for {pm['rider']} but the form says {RIDERS[form['rider']][0]}: fix the form")
        slot = (pm.get('slot') or form.get('code') or '').upper()
        if slot not in RIDERS[rider][1]:
            raise Refus(f'code d\'emplacement « {slot or "?"} » inconnu pour {RIDERS[rider][0]} (rempli par l\'éditeur, ex. {RIDERS[rider][1][0]})',
                        f'unknown slot code "{slot or "?"}" for {RIDERS[rider][0]} (filled in by the editor, e.g. {RIDERS[rider][1][0]})')
        partie = form.get('partie') or pm.get('partie') or 'tout'
        if partie not in PARTIES:
            raise Refus('emplacement : haut, bas ou haut + bas', 'part: top, bottom or top + bottom')
        meta.update(rider=rider, slot=slot, partie=partie, base=analyser_base(pm.get('base') or form.get('base'), typ, rider))
    else:
        style, btype = pm.get('style'), pm.get('boardType')
        if style is None or btype is None:
            m = re.fullmatch(r'(FS|AA|AL)-([123])', (form.get('code') or '').upper().strip())
            if not m:
                raise Refus('planche : code style-type manquant (rempli par l\'éditeur, ex. FS-1)', 'board: missing style-type code (filled in by the editor, e.g. FS-1)')
            style, btype = STYLES.index(m.group(1)), int(m.group(2)) - 1
        if style not in (0, 1, 2) or btype not in (0, 1, 2):
            raise Refus('planche : style ou type invalide', 'board: invalid style or type')
        meta.update(style=style, boardType=btype, base=analyser_base(pm.get('base') or form.get('base'), typ, None))
    meta['name'] = texte_propre(form.get('nom') or pm.get('name'), 'nom de la création', 'creation name', 2, 40)
    meta['author'] = texte_propre(form.get('auteur') or pm.get('author'), 'auteur', 'author', 2, 30)
    meta['licence'] = LICENCE
    couverture = peints / (w * h)
    avert = []
    if meta['base'] != 'vierge' and couverture > 0.9:
        avert.append(f'le calque couvre {couverture:.0%} de la texture alors que la base est l\'original : vérifier qu\'il ne recopie pas la texture du jeu')
    meta['couverture'] = round(couverture, 4)
    texte_meta = json.dumps({k: meta[k] for k in meta if k != 'couverture'}, ensure_ascii=True, separators=(',', ':'))
    calque = ecrire_png(w, h, rgba, {'cb2calque': texte_meta})
    vign = vignette_tenue(rgba, meta['base']) if typ == 'tenue' else vignette_planche(rgba, meta['base'])
    return meta, calque, vign, avert


# ---- lecture de l'issue -------------------------------------------------------------------------------------------
TITRES = {   # libellés du formulaire (.github/ISSUE_TEMPLATE/creation.yml) -> champ
    'Type de création / Creation type': 'type', 'Rider (tenue) / Rider (outfit)': 'rider',
    'Emplacement / Part': 'partie', "Code technique (rempli par l'éditeur) / Technical code (filled in by the editor)": 'code',
    "Base (remplie par l'éditeur) / Base (filled in by the editor)": 'base', 'Nom de la création / Creation name': 'nom',
    'Auteur (pseudo) / Author (nickname)': 'auteur', 'Fichier du calque / Layer file': 'fichier', 'Licence / License': 'licence',
}


def lire_formulaire(corps):
    champs, cur = {}, None
    for ligne in (corps or '').replace('\r\n', '\n').split('\n'):
        m = re.match(r'^###\s+(.*?)\s*$', ligne)
        if m:
            cur = TITRES.get(m.group(1))
            if cur:
                champs[cur] = ''
            continue
        if cur:
            champs[cur] += ligne + '\n'
    champs = {k: ('' if v.strip() == '_No response_' else v.strip()) for k, v in champs.items()}
    return champs


def est_formulaire(corps):
    c = lire_formulaire(corps)
    return 'type' in c and 'fichier' in c


def normaliser_form(c):
    f = {}
    t = c.get('type', '').lower()
    f['type'] = 'tenue' if t.startswith('tenue') else 'planche' if t.startswith('planche') else ''
    r = c.get('rider', '').strip().lower()
    f['rider'] = next((k for k, (n, _) in RIDERS.items() if n.lower() == r), '')
    p = c.get('partie', '').lower()
    f['partie'] = 'tout' if p.startswith('haut + bas') else 'haut' if p.startswith('haut') else 'bas' if p.startswith('bas') else ''
    for k in ('code', 'base', 'nom', 'auteur'):
        f[k] = c.get(k, '').strip()
    f['licence'] = bool(re.search(r'^\s*-\s*\[[xX]\]', c.get('licence', ''), re.M))
    return f


URL_PJ = re.compile(r'https://(?:github\.com/user-attachments/(?:assets|files)/[\w\-./%]+'
                    r'|user-images\.githubusercontent\.com/[\w\-./%]+'
                    r'|github\.com/[\w.\-]+/[\w.\-]+/(?:assets|files)/[\w\-./%]+'
                    r'|private-user-images\.githubusercontent\.com/[\w\-./%?=&]+)')


def pieces_jointes(texte):
    return list(dict.fromkeys(u.rstrip('.,)') for u in URL_PJ.findall(texte or '')))


def telecharger(url):
    loc = os.environ.get('CB2_TEST_ASSETS')
    if loc:
        with open(os.path.join(loc, url.rstrip('/').rsplit('/', 1)[-1]), 'rb') as f:
            return f.read(TAILLE_MAX + 1)
    req = urllib.request.Request(url, headers={'User-Agent': 'cb2remix-galerie', 'Accept': '*/*'})
    with urllib.request.urlopen(req, timeout=30) as r:
        return r.read(TAILLE_MAX + 1)


# ---- git / gh -----------------------------------------------------------------------------------------------------
def gh(*args, entree=None):
    cmd = shlex.split(os.environ.get('CB2_GH', 'gh')) + list(args)
    return subprocess.run(cmd, check=True, capture_output=True, text=True, input=entree if entree is not None else '').stdout


def git(rep, *args):
    return subprocess.run(['git', '-C', rep] + list(args), check=True, capture_output=True, text=True).stdout


def commenter(repo, num, texte):
    """Un seul commentaire de l'Action par issue, tenu à jour."""
    corps = MARQUE + '\n' + texte
    try:
        sortie = gh('api', f'repos/{repo}/issues/{num}/comments', '--paginate', '--jq', '.[] | {id, body, login: .user.login}')
        coms = [json.loads(l) for l in sortie.splitlines() if l.strip()]
    except Exception:
        coms = []
    mien = next((c for c in coms if MARQUE in (c.get('body') or '') and c.get('login', '').endswith('[bot]')), None)
    if mien:
        gh('api', '-X', 'PATCH', f'repos/{repo}/issues/comments/{mien["id"]}', '--input', '-', entree=json.dumps({'body': corps}))
    else:
        gh('api', f'repos/{repo}/issues/{num}/comments', '--input', '-', entree=json.dumps({'body': corps}))


def refuser(repo, num, erreurs):
    fr = '\n'.join(f'- {e.fr}' for e in erreurs)
    en = '\n'.join(f'- {e.en}' for e in erreurs)
    commenter(repo, num, f"""**Création non acceptée pour l'instant** :

{fr}

Corrige l'issue (bouton « Edit » : formulaire ou fichier joint) et la vérification repartira toute seule.
Le fichier attendu est le calque `.cb2calque.png` produit par « Partager ma création » dans l'éditeur (voir `docs/galerie.md`).

---

**Creation not accepted yet**:

{en}

Edit the issue (form fields or attached file) and the check will run again by itself.
The expected file is the `.cb2calque.png` layer made by "Share my creation" in the editor.""")


def index_ajouter(chemin, entree):
    try:
        with open(chemin, encoding='utf-8') as f:
            idx = json.load(f)
    except FileNotFoundError:
        idx = {'version': 1, 'items': []}
    anciens = [e for e in idx['items'] if e.get('issue') == entree['issue']]
    idx['items'] = [e for e in idx['items'] if e.get('issue') != entree['issue']] + [entree]
    idx['items'].sort(key=lambda e: (e.get('date', ''), e.get('id', '')))
    with open(chemin, 'w', encoding='utf-8', newline='\n') as f:   # une création par ligne : diffs lisibles
        f.write('{"version": 1, "items": [\n' + ',\n'.join(json.dumps(e, ensure_ascii=False, sort_keys=True) for e in idx['items']) + '\n]}\n')
    return anciens


def publier(repo, rep, num, meta, calque, vign, avert, auteur_gh):
    ident = f"{slug(meta['name'])}-{num}"
    dossier = f"site/remix/galerie/{meta['type']}/{ident}"
    branche = f'galerie/creation-{num}'
    git(rep, 'checkout', '-B', branche)
    racine = os.path.join(rep, 'site', 'remix', 'galerie')
    os.makedirs(racine, exist_ok=True)
    date = datetime.date.today().isoformat()
    entree = {'id': ident, 'type': meta['type'], 'dir': f"{meta['type']}/{ident}", 'name': meta['name'], 'author': meta['author'],
              'base': meta['base'], 'licence': meta['licence'], 'issue': num, 'date': date}
    for k in ('rider', 'slot', 'partie', 'style', 'boardType'):
        if k in meta:
            entree[k] = meta[k]
    for e in index_ajouter(os.path.join(racine, 'index.json'), entree):
        if e.get('dir') and e['dir'] != entree['dir'] and os.path.isdir(os.path.join(racine, e['dir'])):
            git(rep, 'rm', '-r', '-q', '--', 'site/remix/galerie/' + e['dir'])
    os.makedirs(os.path.join(rep, dossier), exist_ok=True)
    with open(os.path.join(rep, dossier, 'calque.png'), 'wb') as f:
        f.write(calque)
    with open(os.path.join(rep, dossier, 'vignette.png'), 'wb') as f:
        f.write(vign)
    m = dict(meta, id=ident, issue=num, date=date, sha256=hashlib.sha256(calque).hexdigest(),
             fichiers={'calque': 'calque.png', 'vignette': 'vignette.png'})
    with open(os.path.join(rep, dossier, 'meta.json'), 'w', encoding='utf-8', newline='\n') as f:
        json.dump(m, f, ensure_ascii=False, indent=1, sort_keys=True)
        f.write('\n')
    git(rep, 'add', '-A', '--', 'site/remix/galerie')
    quoi = 'tenue' if meta['type'] == 'tenue' else 'planche'
    git(rep, '-c', 'user.name=github-actions[bot]', '-c', 'user.email=41898283+github-actions[bot]@users.noreply.github.com',
        'commit', '-q', '--allow-empty', '-m', f"Galerie : {quoi} « {meta['name']} » par {meta['author']} (#{num})")
    sha = git(rep, 'rev-parse', 'HEAD').strip()
    git(rep, 'push', '-q', '-f', 'origin', f'HEAD:refs/heads/{branche}')
    detail = (f"{RIDERS[meta['rider']][0]}, emplacement `{meta['slot']}` ({meta['partie']})" if quoi == 'tenue'
              else f"{STYLES_NOMS[meta['style']]}, Type-{meta['boardType'] + 1}")
    img = f'https://github.com/{repo}/blob/{sha}/{dossier}/vignette.png?raw=true'
    corps_pr = f"""Création envoyée par {auteur_gh} dans #{num} (formulaire de la galerie), validée automatiquement.

| | |
|---|---|
| Type | {quoi} — {detail} |
| Nom | {meta['name']} |
| Auteur | {meta['author']} |
| Base | `{meta['base']}` |
| Couverture du calque | {meta['couverture']:.1%} |
| Licence | CC BY 4.0 |

![vignette]({img})

{''.join(f'> **À vérifier** : {a}' + chr(10) for a in avert)}
Fichiers : `{dossier}/` (calque.png ré-encodé, vignette.png, meta.json) + `site/remix/galerie/index.json`.
Fusionner = publier dans la galerie. Fermer = refuser. Après la fusion, fermer l'issue #{num}.
"""
    ouvertes = json.loads(gh('pr', 'list', '--repo', repo, '--head', branche, '--base', 'remix', '--state', 'open', '--json', 'url') or '[]')
    if ouvertes:
        url = ouvertes[0]['url']
        gh('pr', 'edit', url, '--body-file', '-', entree=corps_pr)
    else:
        url = gh('pr', 'create', '--repo', repo, '--base', 'remix', '--head', branche,
                 '--title', f"Galerie : {quoi} « {meta['name']} » (#{num})", '--body-file', '-', entree=corps_pr).strip()
    commenter(repo, num, f"""**Merci !** Ta création « {meta['name']} » a passé la vérification. Elle sera publiée dans la galerie quand le propriétaire aura accepté la pull request : {url}

**Thanks!** Your creation passed the check. It will appear in the gallery once the owner accepts the pull request: {url}

![vignette]({img})""")
    return url


# ---- point d'entrée -----------------------------------------------------------------------------------------------
def traiter(issue, repo, rep):
    num, corps = issue['number'], issue.get('body') or ''
    if issue.get('state', 'open') != 'open' or issue.get('pull_request'):
        print('issue fermée ou pull request : rien à faire'); return 0
    if not est_formulaire(corps):
        print('pas une issue du formulaire de création'); return 0
    try:
        gh('label', 'create', LABEL, '--repo', repo, '--color', '1f6feb', '--description', 'Création pour la galerie (formulaire)')
    except Exception:
        pass
    try:
        gh('issue', 'edit', str(num), '--repo', repo, '--add-label', LABEL)
    except Exception:
        pass
    c = lire_formulaire(corps)
    form = normaliser_form(c)
    erreurs = []
    if not form['licence']:
        erreurs.append(Refus('la case « J\'ai créé ceci moi-même… licence CC BY 4.0 » doit être cochée', 'the "I made this myself… CC BY 4.0" box must be ticked'))
    pj = pieces_jointes(c.get('fichier'))
    if not pj:
        erreurs.append(Refus('aucun fichier joint : glisse le fichier .cb2calque.png dans le champ « Fichier du calque »', 'no attached file: drop the .cb2calque.png file into the "Layer file" field'))
    elif len(pj) > 1:
        erreurs.append(Refus('un seul fichier par issue, s\'il te plaît', 'one file per issue, please'))
    if erreurs:
        refuser(repo, num, erreurs); return 0
    try:
        donnees = telecharger(pj[0])
    except Exception as e:
        refuser(repo, num, [Refus(f'fichier joint impossible à télécharger ({type(e).__name__})', f'could not download the attached file ({type(e).__name__})')]); return 0
    try:
        meta, calque, vign, avert = valider(donnees, form)
    except Refus as e:
        refuser(repo, num, [e]); return 0
    url = publier(repo, rep, num, meta, calque, vign, avert, (issue.get('user') or {}).get('login', '?'))
    print('pull request :', url)
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--event'); ap.add_argument('--issue', type=int); ap.add_argument('--remix', default='remix')
    ap.add_argument('--repo', default=os.environ.get('GITHUB_REPOSITORY', 'soaresden/Cb2Remix'))
    ap.add_argument('--fichier'); ap.add_argument('--type'); ap.add_argument('--rider'); ap.add_argument('--code'); ap.add_argument('--base')
    ap.add_argument('--sortie', help='validation seule : dossier où écrire calque.png, vignette.png, meta.json')
    a = ap.parse_args()
    if a.fichier:                                  # validation locale d'un fichier
        with open(a.fichier, 'rb') as f:
            donnees = f.read()
        form = {'type': a.type or '', 'rider': a.rider or '', 'code': a.code or '', 'base': a.base or '', 'nom': 'Essai local', 'auteur': 'Atelier', 'partie': ''}
        try:
            meta, calque, vign, avert = valider(donnees, form)
        except Refus as e:
            print('REFUS :', e.fr, '/', e.en); return 1
        if a.sortie:
            os.makedirs(a.sortie, exist_ok=True)
            for n, b in (('calque.png', calque), ('vignette.png', vign)):
                with open(os.path.join(a.sortie, n), 'wb') as f:
                    f.write(b)
            with open(os.path.join(a.sortie, 'meta.json'), 'w', encoding='utf-8') as f:
                json.dump(meta, f, ensure_ascii=False, indent=1)
        print('OK', json.dumps(meta, ensure_ascii=False), *avert, sep='\n'); return 0
    if a.event:
        with open(a.event, encoding='utf-8') as f:
            ev = json.load(f)
        issue = ev.get('issue')
        if not issue and ev.get('inputs', {}).get('issue'):
            a.issue = int(ev['inputs']['issue'])
    if not a.event or not issue:
        if not a.issue:
            ap.error('--event ou --issue')
        issue = json.loads(gh('issue', 'view', str(a.issue), '--repo', a.repo, '--json', 'number,title,body,state,author'))
        issue['state'] = issue['state'].lower(); issue['user'] = issue.pop('author', None) or {}
    return traiter(issue, a.repo, a.remix)


if __name__ == '__main__':
    sys.exit(main())
