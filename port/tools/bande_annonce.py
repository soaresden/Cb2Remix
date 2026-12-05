"""Bande-annonce du Remix (site/promo/cb2remix_promo.mp4) : UNE descente qui se transforme en direct, puis les menus.

Partie 1 : la 1re course du Free Style avec Yaggi, en graphismes d'origine (x1, 4:3, 25 i/s). Juste après le GO, les
nouveautés s'allument une à une pendant la descente et restent allumées (16:9, vues caméra, image HD, 60 i/s, neige,
tissus, HUD, sapins, montagnes, éclairage, vitesse) : `--menu-key F:onglet:ligne` (Entrée dans le menu F1 à l'image F,
appliqué tout de suite par hl_apply dans main.c). Une pastille par nouveauté s'empile sur le côté.
Partie 2 : les menus (riders cachés, Jicchi / Nick / Kelly puis leur course en écran partagé, tenues, Boss en noir,
planches MAX, menu F1), puis le logo « REMIX by Soaresden ».
Textes de la vidéo en anglais (bandeaux, pastilles, carton du menu F1, logo).
Pilotage : le rider tourne (appuis Gauche / Droite de 12 à 20 images, VIRAGES, trouvés par un pilote glouton qui essaie
chaque appui depuis une sauvegarde rapide et garde celui qui avance le plus le long de la piste en restant près du
milieu) et saute trois fois avec une vrille et un grab (X tenu, direction pendant l'élan, rond ou carré en l'air). Les
riders de l'écran partagé reprennent ces appuis, décalés sur leur propre GO.
Musique : une piste audio du disque du joueur (--musique, en .wav ; la piste 10, rock, choisie par le propriétaire),
158 bpm (beat.py) : un temps = 0,3797 s = 18,98 images du jeu à 50 Hz. --depart cale le GO sur la reprise de la
batterie (50,59 s dans la piste), les nouveautés s'allument tous les 6 temps et les coupes de la partie 2 tombent sur
les temps. Les bruitages du jeu sont mélangés dessous (enregistrés avec --no-cd-audio : pas de musique du jeu).

    python bande_annonce.py --exe ../build/cb2native.exe --remix remix_complet.chd --card carte.mcd --bios scph5502.bin
        --ffmpeg ffmpeg.exe --musique piste10.wav --work D:/travail --out cb2remix_promo.mp4 [--seulement course,riders] [--monter]

Le disque Remix doit avoir tous les mods (code CB2-0BZZ-ZZW5) et la carte tout débloqué. Rien du jeu n'est écrit dans
le dépôt par ce script : seulement le mp4 final (exception décidée par le propriétaire).
"""
import argparse, os, shutil, subprocess, sys, wave, struct
from concurrent.futures import ThreadPoolExecutor
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import promo                                         # polices, fond des cartons, logo
W, H, FPS = 1280, 720, 60
BEAT = 60 / 158.03                                   # piste 10 : 158 bpm (beat.py)
TEMPS = 50 * BEAT                                    # un temps en images du jeu (50 Hz)
CARTE = W / 1920

ORIG = ['--scale', '1', '--no-subpixel', '--no-perspective', '--no-textes', '--no-hdtex', '--no-ciel', '--no-tissus-hd', '--no-arbres']
FULL = ['--scale', '4', '--interp', '--neige', '--eclairage', '--vitesse', '--arbres', '--tissus-hd']
WIDE, NARROW = ['--poke', '2100:80057438:0020'], ['--poke', '2100:80057438:0000']   # WIDESCREEN du Remix (bit 5)
MENU = [(2200, 'START'), (2400, 'START'), (2550, 'DOWN'), (2700, 'CROSS'), (2900, 'CROSS')]   # Free Style 1P -> hub (3400)

def choix(r, w=0):
    """hub -> rider r (0 Yaggi 1 Jin 2 Cindy 3 Irin 4 Jicchi 5 Nick 6 Kelly 7 Boss 8 Gray 9 Snowman), tenue +w ;
    renvoie (appuis, image du choix du rider, image de la validation de la tenue)"""
    p = [(3450, 'CROSS')] + [(3600 + 70 * i, 'RIGHT') for i in range(r)]
    ts = 3600 + 70 * r + 110; p.append((ts, 'CROSS'))
    p += [(ts + 200 + 100 * j, 'RIGHT') for j in range(w)]
    tw = ts + 200 + 100 * w + 100
    return p, ts, tw
def course(r, w=0):                                  # -> appuis jusqu'au départ, image du GO
    p, ts, tw = choix(r, w)
    return p + [(tw, 'CROSS'), (tw + 250, 'DOWN'), (tw + 350, 'DOWN'), (tw + 450, 'CROSS')], tw + 1200

# ------------------------------------------------------------------ partie 1 : ce qui s'allume, et quand
HUB3 = [(3600, 'DOWN'), (3700, 'CROSS'), (3900, 'RIGHT'), (4100, 'RIGHT'), (4300, 'CROSS'), (4600, 'DOWN'), (4700, 'CROSS')]
                                                     # hub -> COURSE, Droite x2 : 3e piste (Bear in the forest, des sapins partout)
A0, AGO = 5300, 5480                                 # START / READY de la descente, GO (sur un temps fort de la musique)
def temps(n): return round(AGO + n * TEMPS)          # image du jeu du n-ième temps après le GO
# Jauge du boost (mod du Remix, bit 21 des options 0x80057438 : 1 = coupé) : coupée au départ, allumée à l'étape BOOST.
# Le mot du haut (0x8005743A) de la carte de la vidéo vaut 0x8004 (bits 18 et 31).
BOOST_OFF, BOOST_ON = '8024', '8004'
ZOOM_TISSU = (0.50, 0.66, 2.4)                       # zoom (centre x, y en part de l'image, facteur) : le rider
ZOOM_HUD = (0.14, 0.10, 2.8)                         # le chrono (pas de place affichée en Free Style)
ETAPES = [   # image du jeu, touches du menu (onglet, ligne), titre, sous-titre, zoom
    # gardées : ce qui se voit à l'image (essais avant / après) ; retirés : éclairage, neige de la piste (écart
    # moyen < 7 / 255), sapins redessinés (aucune recette pour les sapins de cette piste), montagnes et ciel (allumés
    # avec l'image HD : le ciel se voit à peine dans cette forêt)
    (temps(8), [(5, 5)], 'WIDESCREEN 16:9', 'the whole slope, no black bars', None),
    (temps(14), [], 'CAMERA VIEWS', 'low and far, on Triangle', None),
    (temps(20), [(6, 3)] * 3 + [(6, 4), (6, 5), (6, 8)], 'HD GRAPHICS', 'four times sharper, rock steady', None),
    (temps(26), [(6, 12)], '60 FPS', 'smooth, instead of 25', None),
    (temps(32), [(6, 16)], 'HD FABRIC OUTFITS', 'see every stitch', ZOOM_TISSU),
    (temps(40), [(6, 6)], 'REDRAWN HUD', 'crisp timer, speedometer and text', ZOOM_HUD),
    (temps(48), [(6, 14)], 'POWDER SNOW', 'kicked up by the board', None),
    (temps(60), [], 'BOOST', 'tricks fill it, R2 to blast', None),
]
A1 = temps(80)
CAMERA = [temps(14) + 10 + round(3 * TEMPS * i) for i in range(4)]   # Triangle : vues du Remix puis retour à la vue normale
R2 = (temps(71) + 1, temps(71) + 61)                     # boost dépensé (la jauge s'est remplie aux sauts)
# appuis de la descente (image de début, image de fin, bouton), trouvés par le pilote glouton (voir l'en-tête ; il part
# d'une sauvegarde rapide, après laquelle les appuis arrivent une image plus tard : +1 ici pour un démarrage complet) :
# virages Gauche / Droite et trois sauts (X tenu, vrille pendant l'élan, grab en l'air)
VIRAGES = [   # 3e piste : la descente de la partie 1
    (5480, 5491, 'RIGHT'), (5504, 5523, 'RIGHT'), (5528, 5547, 'RIGHT'), (5552, 5571, 'RIGHT'),
    (5576, 5595, 'RIGHT'), (5600, 5619, 'RIGHT'), (5624, 5643, 'LEFT'), (5648, 5667, 'LEFT'), (5672, 5691, 'LEFT'),
    (5696, 5726, 'CROSS'), (5712, 5726, 'RIGHT'), (5729, 5738, 'CIRCLE'), (5750, 5761, 'LEFT'), (5774, 5785, 'LEFT'),
    (5798, 5809, 'LEFT'), (5822, 5841, 'LEFT'), (5846, 5865, 'LEFT'), (5870, 5889, 'RIGHT'), (5894, 5913, 'RIGHT'),
    (5918, 5937, 'RIGHT'), (5942, 5961, 'RIGHT'), (5966, 5977, 'LEFT'), (6014, 6033, 'RIGHT'), (6038, 6057, 'RIGHT'),
    (6062, 6081, 'RIGHT'), (6086, 6105, 'RIGHT'), (6134, 6145, 'LEFT'), (6182, 6201, 'LEFT'), (6206, 6217, 'LEFT'),
    (6230, 6282, 'CROSS'), (6285, 6294, 'SQUARE'), (6306, 6325, 'RIGHT'), (6330, 6349, 'RIGHT'),
    (6370, 6389, 'RIGHT'), (6394, 6413, 'RIGHT'), (6418, 6429, 'RIGHT'), (6442, 6453, 'RIGHT'),
    (6490, 6509, 'RIGHT'), (6514, 6533, 'LEFT'), (6538, 6557, 'LEFT'), (6562, 6581, 'LEFT'), (6586, 6597, 'RIGHT'),
    (6610, 6629, 'LEFT'), (6634, 6653, 'RIGHT'), (6658, 6669, 'RIGHT'), (6682, 6701, 'LEFT'), (6706, 6717, 'LEFT'),
    (6730, 6741, 'RIGHT'), (6754, 6765, 'RIGHT'), (6778, 6797, 'RIGHT'), (6802, 6821, 'RIGHT'),
    (6826, 6845, 'RIGHT'), (6850, 6869, 'RIGHT'), (6874, 6893, 'RIGHT'), (6898, 6917, 'LEFT'), (6922, 6941, 'LEFT'),
    (6946, 6965, 'RIGHT'), (6970, 6989, 'RIGHT'),
]
VIRAGES1 = [   # 1re piste : courses de l'écran partagé
    (4560, 4579, 'LEFT'), (4585, 4596, 'RIGHT'), (4609, 4620, 'RIGHT'), (4633, 4644, 'RIGHT'), (4657, 4668, 'RIGHT'),
    (4681, 4700, 'LEFT'), (4705, 4742, 'CROSS'), (4721, 4742, 'RIGHT'), (4745, 4754, 'CIRCLE'), (4767, 4786, 'LEFT'),
    (4791, 4810, 'RIGHT'), (4815, 4834, 'LEFT'), (4839, 4858, 'LEFT'), (4863, 4882, 'LEFT'), (4887, 4906, 'LEFT'),
    (4911, 4930, 'LEFT'), (4935, 4946, 'LEFT'), (4959, 4978, 'LEFT'), (4983, 4994, 'LEFT'), (5007, 5018, 'LEFT'),
    (5031, 5050, 'LEFT'), (5055, 5074, 'RIGHT'), (5079, 5090, 'RIGHT'), (5103, 5114, 'RIGHT'), (5127, 5138, 'RIGHT'),
    (5151, 5162, 'RIGHT'), (5175, 5186, 'RIGHT'), (5199, 5210, 'LEFT'), (5223, 5242, 'RIGHT'), (5247, 5258, 'LEFT'),
    (5271, 5282, 'RIGHT'), (5295, 5306, 'RIGHT'), (5319, 5330, 'LEFT'), (5343, 5354, 'RIGHT'), (5367, 5378, 'RIGHT'),
    (5391, 5402, 'RIGHT'), (5415, 5426, 'RIGHT'), (5463, 5474, 'RIGHT'), (5487, 5498, 'LEFT'), (5511, 5557, 'CROSS'),
    (5560, 5569, 'SQUARE'), (5581, 5600, 'RIGHT'), (5605, 5624, 'RIGHT'), (5629, 5640, 'LEFT'), (5653, 5672, 'LEFT'),
    (5677, 5696, 'LEFT'), (5701, 5720, 'LEFT'), (5725, 5744, 'RIGHT'), (5749, 5768, 'LEFT'), (5773, 5792, 'LEFT'),
    (5797, 5816, 'LEFT'), (5821, 5840, 'LEFT'), (5845, 5864, 'RIGHT'), (5869, 5888, 'RIGHT'), (5893, 5923, 'CROSS'),
    (5909, 5923, 'RIGHT'), (5926, 5935, 'CIRCLE'), (5947, 5958, 'LEFT'), (5971, 5990, 'LEFT'), (5995, 6006, 'LEFT'),
    (6019, 6038, 'RIGHT'), (6043, 6062, 'RIGHT'),
]

def seq_course():
    p = MENU + HUB3 + [(f, 'TRIANGLE') for f in CAMERA] + [(R2[0], R2[1], 'R2')] + VIRAGES
    keys = [(f, t, l) for f, ks, *_ in ETAPES for t, l in ks]
    boost = ['--poke', f'2100:8005743A:{BOOST_OFF}', '--poke', f"{ETAPES[-1][0]}:8005743A:{BOOST_ON}"]
    return dict(nom='course', press=p, keys=keys, debut=A0, fin=A1, opts=ORIG + NARROW + boost)

def seqs():
    S = [seq_course(), dict(nom='titre', disque='pal', press=[(2200, 'START')], debut=2300, fin=2302, opts=['--scale', '4', '--hdtex'])]
    # riders de Irin à Snowman (Jicchi Nick Kelly Boss Gray Snowman), une seconde et un temps chacun
    p = [(f, b) for f, b in MENU] + [(3450, 'CROSS'), (3600, 'RIGHT'), (3670, 'RIGHT'), (3740, 'RIGHT')] + [(3800 + 60 * i, 'RIGHT') for i in range(6)]
    S.append(dict(nom='riders', press=p, debut=3790, fin=4170, opts=FULL + NARROW))
    for nom, r, nw in (('tenues_cindy', 2, 3), ('tenues_irin', 3, 3), ('tenue_boss', 7, 1)):
        p, ts, tw = choix(r, 0)
        p = [(f, b) for f, b in MENU] + p + [(ts + 130 + 60 * j, 'RIGHT') for j in range(nw)]
        S.append(dict(nom=nom, press=p, debut=ts + 100, fin=ts + 130 + 60 * nw + 60, opts=FULL + NARROW))
    for nom, r, w in (('c_jicchi', 4, 0), ('c_nick', 5, 0), ('c_kelly', 6, 0), ('c_cindy', 2, 1), ('c_irin', 3, 1), ('c_boss', 7, 1)):
        p, go = course(r, w)
        d = go + 10 - 4560                           # leur GO réel : 760 images après le dernier X (1re piste : GO à 4560)
        vir = [(f + d, g + d, b) for f, g, b in VIRAGES1 if f < 4560 + 360]                    # mêmes virages, sur leur GO
        S.append(dict(nom=nom, press=[(f, b) for f, b in MENU] + p + vir, debut=go + 60, fin=go + 360, opts=FULL + WIDE,
                      ecran=go + 300 if nom == 'c_boss' else None))
    p = [(f, b) for f, b in MENU] + [(3450, 'RIGHT'), (3520, 'DOWN'), (3600, 'CROSS')] + [(3700 + 20 * i, 'DOWN') for i in range(12)]
    S.append(dict(nom='planches', press=p, debut=3660, fin=3960, opts=FULL + NARROW))
    return S

# ------------------------------------------------------------------ enregistrement
def sh(cmd, log):
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding='utf-8', errors='replace')
    open(log, 'a', encoding='utf-8').write(' '.join(map(str, cmd)) + '\n' + r.stdout[-4000:] + '\n')
    if r.returncode: raise RuntimeError(f'échec ({r.returncode}) : {cmd[0]}\n{r.stdout[-2000:]}')
    return r.stdout

def enregistrer(a, s, log):
    out = os.path.join(a.work, s['nom'] + '.mkv')
    if os.path.exists(out) and not a.refaire: return out
    d = os.path.join(a.work, 'raw_' + s['nom']); os.makedirs(d, exist_ok=True)
    carte = os.path.join(a.work, 'carte_' + s['nom'] + '.mcd'); shutil.copy(a.card, carte)
    cmd = [a.exe, '--bios', a.bios, '--card', carte, '--headless', str(s['fin'] + 2), '--no-cd-audio',
           '--record', f"{s['debut']}-{s['fin']}:{d}:{W}x{H}"] + s['opts']
    for x in s['press']: cmd += ['--press', f'{x[0]}-{x[1] if len(x) == 3 else x[0] + 4}:{x[-1]}']
    for f, t, l in s.get('keys', []): cmd += ['--menu-key', f'{f}:{t}:{l}']
    if s.get('ecran'): cmd += ['--menu-taille', '1280x720', '--ecran', f"{s['ecran']}:{os.path.join(a.work, 'menu_f1.png')}"]
    sh(cmd + [a.pal if s.get('disque') == 'pal' else a.remix], log)
    sh([a.ffmpeg, '-y', '-v', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{W}x{H}', '-r', str(FPS), '-i', os.path.join(d, 'video.rgb'),
        '-i', os.path.join(d, 'audio.wav'), '-c:v', 'libx264', '-preset', 'fast', '-crf', '12', '-pix_fmt', 'yuv420p', '-c:a', 'pcm_s16le',
        out], log)
    shutil.rmtree(d, True); os.remove(carte)
    print('  enregistré :', s['nom'], flush=True)
    return out

# ------------------------------------------------------------------ images des incrustations (1280x720, transparentes)
def F(nom, taille): return promo.font(nom, int(taille))

def pastilles(path, faites, titre=None, sous=None):
    """à gauche, la pile des nouveautés déjà allumées ; en bas, le titre de celle qui vient de s'allumer"""
    im = Image.new('RGBA', (W, H), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    fp = F('ArchivoBlack-Regular.ttf', 16); y = 318              # sous le HUD du jeu (chrono, temps des secteurs, figures)
    for t in faites:
        tw = d.textlength(t, font=fp)
        d.rounded_rectangle((14, y, 14 + tw + 40, y + 28), 14, fill=(10, 22, 38, 210))
        d.ellipse((22, y + 7, 36, y + 21), fill=(255, 122, 26))
        d.text((44, y + 3), t, font=fp, fill=(244, 251, 255)); y += 32
    if titre: bandeau(d, titre, sous)
    im.save(path)

def bandeau(d, titre, sous=None, haut=False):
    f1, f2 = F('ArchivoBlack-Regular.ttf', 46), F('Tinos-Bold.ttf', 27)
    pw = int(max(d.textlength(titre, font=f1), d.textlength(sous or '', font=f2))) + 80
    hh = 104 if sous else 70
    x0 = (W - pw) // 2; y0 = 40 if haut else H - 46 - hh
    d.rounded_rectangle((x0, y0, x0 + pw, y0 + hh), 14, fill=(10, 22, 38, 225))
    d.rounded_rectangle((x0 + 18, y0 + 16, x0 + 25, y0 + hh - 16), 4, fill=(255, 122, 26))
    d.text((x0 + 42, y0 + 8), titre, font=f1, fill=(244, 251, 255))
    if sous: d.text((x0 + 44, y0 + 66), sous, font=f2, fill=(201, 218, 236))

def bandeau_png(path, titre, sous=None, haut=False):
    im = Image.new('RGBA', (W, H), (0, 0, 0, 0)); bandeau(ImageDraw.Draw(im), titre, sous, haut); im.save(path)

def menu_png(src, path):
    im = promo.fond(W, H).convert('RGBA'); m = Image.open(src).convert('RGBA')
    m.thumbnail((W - 160, H - 190)); im.alpha_composite(m, ((W - m.width) // 2, 40))
    d = ImageDraw.Draw(im); bandeau(d, 'TWEAK IT LIVE', 'F1 menu: change everything live'); im.save(path)

# ------------------------------------------------------------------ zoom et logo final
def zoom_expr(fen):
    """fen : [(t0, t1, (cx, cy, z))] -> expressions zoompan (facteur, x, y) : entrée en 0,4 s, tenu, retour en 0,4 s"""
    T = 'in/%d' % FPS
    def e(t0, t1):                                    # 0 -> 1 -> 0, adouci
        a, b = t0 + 0.25, t1 - 0.35
        u = f"clip(min(({T}-{a:.3f})/0.4,({b:.3f}-{T})/0.4),0,1)"
        return f"({u}*{u}*(3-2*{u}))"
    z = '1' + ''.join(f"+{zz - 1:.3f}*{e(t0, t1)}" for t0, t1, (cx, cy, zz) in fen)
    def pos(i, n):                                    # centre de la fenêtre en cours (n : 'iw' / 'ih')
        x = '0.5'
        for t0, t1, c in reversed(fen): x = f"if(between({T},{t0:.3f},{t1:.3f}),{c[i]},{x})"
        return f"clip({x}*{n}-{n}/zoom/2,0,{n}-{n}/zoom)"
    return z, pos(0, 'iw'), pos(1, 'ih')

def logo_final(a, P, dl):
    """logo du jeu (écran titre du disque du joueur, enregistré en x4) + « REMIX » qui frappe sur le 5e temps, puis
    « by Soaresden » et la ligne du bas ; images calculées ici, encodées dans le dossier de travail (jamais dans le dépôt)"""
    import numpy as np
    src = P('titre.png')
    sh([a.ffmpeg, '-y', '-v', 'error', '-i', P('titre.mkv'), '-frames:v', '1', src], P('bande_annonce.log'))
    t = Image.open(src).convert('RGB'); A = np.asarray(t).astype(np.int32)
    lum = A.max(2); rows = np.where(lum[: int(t.height * 0.72)].max(1) > 40)[0]; cols = np.where(lum[: int(t.height * 0.72)].max(0) > 40)[0]
    lg = t.crop((cols[0] - 8, rows[0] - 8, cols[-1] + 8, rows[-1] + 8)).convert('RGBA')
    al = np.clip(np.asarray(lg.convert('RGB')).astype(np.int32).max(2) * 6, 0, 255).astype(np.uint8)   # détourage : fond noir -> transparent
    lg.putalpha(Image.fromarray(al)); lw = 820; lg = lg.resize((lw, int(lg.height * lw / lg.width)), Image.LANCZOS)
    rx = promo.mot_remix(a.noto); rx = rx.resize((560, int(rx.height * 560 / rx.width)), Image.LANCZOS)
    f1, f2 = promo.font('CaveatBrush-Regular.ttf', 70), promo.font('Tinos-Bold.ttf', 28)
    bg = promo.fond(W, H).convert('RGBA'); n = int(dl * FPS); out = P('logo_anim.mkv')
    ff = subprocess.Popen([a.ffmpeg, '-y', '-v', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{W}x{H}', '-r', str(FPS), '-i', '-',
                           '-c:v', 'libx264', '-preset', 'fast', '-crf', '12', '-pix_fmt', 'yuv420p', out], stdin=subprocess.PIPE)
    ly = 50; ry = ly + lg.height + 70; frappe = 4 * BEAT
    for k in range(n):
        tt = k / FPS; im = bg.copy()
        u = min(1, tt / (2 * BEAT)); sc = 1.10 - 0.10 * (1 - (1 - u) ** 3)
        l2 = lg.resize((int(lg.width * sc), int(lg.height * sc)), Image.BILINEAR)
        if tt < 0.3: l2.putalpha(Image.fromarray((np.asarray(l2.getchannel('A')) * (tt / 0.3)).astype(np.uint8)))
        dx = dy = 0
        if tt >= frappe:                               # REMIX : frappe (de x3 à x1 en 0,1 s), tremblement, éclair
            v = min(1, (tt - frappe) / 0.10); s2 = 1 + 2.0 * (1 - v) ** 2
            amp = max(0, 1 - (tt - frappe) / 0.45) * 12; dx = int(amp * ((k * 7919) % 3 - 1)); dy = int(amp * ((k * 104729) % 3 - 1))
        im.alpha_composite(l2, ((W - l2.width) // 2 + dx, ly + (lg.height - l2.height) // 2 + dy))
        if tt >= frappe:
            r2 = rx.resize((int(rx.width * s2), int(rx.height * s2)), Image.BILINEAR)
            if v < 1: r2.putalpha(Image.fromarray((np.asarray(r2.getchannel('A')) * v).astype(np.uint8)))
            im.alpha_composite(r2, (W // 2 - r2.width // 2 + dx, ry - r2.height // 2 + dy))
        d = ImageDraw.Draw(im)
        for t0, y, txt, f, c in ((6 * BEAT, 600, 'by Soaresden', f1, (244, 251, 255)), (8 * BEAT, 682, 'decompiled · native PC port · mods', f2, (157, 179, 204))):
            if tt >= t0:
                w8 = min(1, (tt - t0) / 0.35); y2 = y + int(18 * (1 - w8))
                promo.texte_ombre(d, (W / 2, y2), txt, f, tuple(int(cc * w8) for cc in c) , stroke=(10, 16, 28), sw=3 if f is f1 else 1, anchor='mm')
        if frappe <= tt < frappe + 0.25:              # éclair blanc
            im = Image.blend(im, Image.new('RGBA', (W, H), (255, 255, 255, 255)), 0.7 * (1 - (tt - frappe) / 0.25))
        ff.stdin.write(im.convert('RGB').tobytes())
    ff.stdin.close(); ff.wait()
    return out

# ------------------------------------------------------------------ montage
class Graphe:
    """un filtre ffmpeg construit pas à pas : entrées, puis chaînes nommées"""
    def __init__(s): s.ins, s.fc, s.n, s.k = [], [], 0, 0
    def entree(s, *args): s.ins += list(args); s.n += 1; return s.n - 1
    def lab(s): s.k += 1; return f'x{s.k}'

def monter(a, log):
    w = a.work; P = lambda n: os.path.join(w, n)
    g = Graphe(); fc = g.fc; vids = []
    def clip(nom, t0, dur, crop=None):
        """morceau d'un enregistrement (t0 en s depuis le début), -> étiquette vidéo 1280x720 et étiquette son"""
        i = g.entree('-i', P(nom + '.mkv')); v, au = g.lab(), g.lab()
        cr = f",crop={crop[0]}:{H}:{crop[1]}:0" if crop else ''
        fc.append(f"[{i}:v]trim={t0:.3f}:{t0 + dur:.3f},setpts=PTS-STARTPTS{cr},fps={FPS},format=yuv420p,setsar=1[{v}]")
        fc.append(f"[{i}:a]atrim={t0:.3f}:{t0 + dur:.3f},asetpts=PTS-STARTPTS[{au}]")
        return v, au
    def calque(v, png, t0=0.0, t1=None, fondu=0.25):
        i = g.entree('-loop', '1', '-framerate', str(FPS), '-i', png); o, c = g.lab(), g.lab()
        en = f":enable='between(t,{t0:.3f},{t1:.3f})'" if t1 is not None else (f":enable='gte(t,{t0:.3f})'" if t0 else '')
        fc.append(f"[{i}:v]format=rgba,fade=t=in:st={t0:.3f}:d={fondu}:alpha=1[{c}]")
        fc.append(f"[{v}][{c}]overlay=0:0:shortest=1{en}[{o}]"); return o
    def zoom(v, fen):
        if not fen: return v
        z, x, y = zoom_expr(fen); o = g.lab()
        fc.append(f"[{v}]scale={2 * W}:{2 * H},zoompan=z='{z}':x='{x}':y='{y}':d=1:s={W}x{H}:fps={FPS},setsar=1[{o}]"); return o
    def eclair(v, ts):
        o = g.lab(); fc.append(f"[{v}]" + ','.join(f"eq=brightness=0.35:enable='between(t,{t:.3f},{t + 0.07:.3f})'" for t in ts) + f"[{o}]"); return o
    segs = []                                         # (vidéo, son, durée)

    # partie 1 : la descente
    dur = (A1 - A0) / 50
    v, au = clip('course', 0, dur)
    faites, ts = [], []
    v = zoom(v, [((f - A0) / 50, ((ETAPES[k + 1][0] if k + 1 < len(ETAPES) else A1) - A0) / 50, z) for k, (f, _, _, _, z) in enumerate(ETAPES) if z])
    for k, (f, _, titre, sous, _) in enumerate(ETAPES):
        t = (f - A0) / 50; tf = (ETAPES[k + 1][0] - A0) / 50 if k + 1 < len(ETAPES) else dur
        png = P(f'etape_{k}.png'); pastilles(png, faites, titre, sous); v = calque(v, png, t, tf - 0.02, 0.15)
        faites.append(titre); ts.append(t)
    png = P('etape_fin.png'); pastilles(png, faites); v = calque(v, png, dur - 0.0001, dur + 1)
    v = eclair(v, ts); segs.append((v, au, dur))

    # partie 2 : les menus et les riders
    def morceau(nom, t0, d, titre=None, sous=None, haut=False):
        v, au = clip(nom, t0, d)
        if titre: png = P(f'b_{nom}_{int(t0 * 10)}.png'); bandeau_png(png, titre, sous, haut); v = calque(v, png, 0.1, d)
        segs.append((v, au, d))
    def partage(noms, t0, d, titre, sous):
        n = len(noms); cw = W // n; parts = []; aus = []
        for nom in noms: v, au = clip(nom, t0, d, crop=(cw, (W - cw) // 2)); parts.append(v); aus.append(au)
        o, oa = g.lab(), g.lab()
        fc.append(''.join(f'[{p}]' for p in parts) + f"hstack=inputs={n},scale={W}:{H},setsar=1[{o}]")
        fc.append(''.join(f'[{x}]' for x in aus) + f"amix=inputs={n}:normalize=0,volume={1 / n:.2f}[{oa}]")
        png = P(f'b_partage_{n}.png'); bandeau_png(png, titre, sous); o = calque(o, png, 0.1, d)
        segs.append((o, oa, d))
    morceau('riders', 0.2, 8 * BEAT, 'JICCHI, NICK & KELLY', 'the CPU riders, finally playable', True)
    partage(['c_jicchi', 'c_nick', 'c_kelly'], 0.6, 12 * BEAT, 'ALL THREE RACING', 'with their own voices and tricks')
    morceau('riders', 3.8, 8 * BEAT, 'BOSS, GRAY & SNOWMAN', 'hidden riders, unlocked from the start', True)
    morceau('tenues_cindy', 0.4, 8 * BEAT, 'HIDDEN OUTFITS IN THE GAME', 'Cindy…', True)
    morceau('tenues_irin', 0.4, 8 * BEAT, 'HIDDEN OUTFITS IN THE GAME', '…and Irin', True)
    partage(['c_cindy', 'c_irin'], 0.6, 12 * BEAT, 'ON THE SLOPE TOO', 'race in any outfit')
    morceau('tenue_boss', 0.3, 4 * BEAT, 'BOSS IN BLACK', 'his second outfit', True)
    morceau('c_boss', 0.6, 8 * BEAT)
    morceau('planches', 0.4, 8 * BEAT, 'MAX BOARDS', 'every board, maxed out', True)
    menu_png(P('menu_f1.png'), P('menu_f1_carte.png'))
    i = g.entree('-loop', '1', '-framerate', str(FPS), '-t', f'{8 * BEAT:.3f}', '-i', P('menu_f1_carte.png')); v = g.lab(); au = g.lab()
    n = int(8 * BEAT * FPS)
    fc.append(f"[{i}:v]scale={int(W * 1.05)}:{int(H * 1.05)},zoompan=z='1.05-0.05*on/{n}':x='(iw-iw/zoom)/2':y='(ih-ih/zoom)/2':d=1:s={W}x{H}:fps={FPS},format=yuv420p,setsar=1[{v}]")
    fc.append(f"anullsrc=r=44100:cl=stereo,atrim=0:{8 * BEAT:.3f}[{au}]"); segs.append((v, au, 8 * BEAT))

    # final : logo du jeu, REMIX qui frappe sur un temps, by Soaresden
    dl = 16 * BEAT; i = g.entree('-i', logo_final(a, P, dl)); v = g.lab(); au = g.lab()
    fc.append(f"[{i}:v]fps={FPS},format=yuv420p,setsar=1[{v}]")
    fc.append(f"anullsrc=r=44100:cl=stereo,atrim=0:{dl:.3f}[{au}]"); segs.append((v, au, dl))

    # assemblage, musique par-dessus (fondu de fin), bruitages du jeu dessous
    tot = sum(d for *_, d in segs)
    vc, ac = g.lab(), g.lab()
    fc.append(''.join(f'[{v}][{au}]' for v, au, _ in segs) + f"concat=n={len(segs)}:v=1:a=1[{vc}][{ac}]")
    mi = g.entree('-ss', f'{a.depart:.3f}', '-t', f'{tot:.3f}', '-i', a.musique); mus, fin, sfx = g.lab(), g.lab(), g.lab()
    fc.append(f"[{mi}:a]volume=0.9,afade=t=out:st={tot - 2.2:.3f}:d=2.2[{mus}]")
    fc.append(f"[{ac}]volume=0.45[{sfx}]")
    fc.append(f"[{mus}][{sfx}]amix=inputs=2:normalize=0:duration=first,alimiter=limit=0.95[{fin}]")
    vf = g.lab(); fc.append(f"[{vc}]fade=t=in:d=0.3[{vf}]")
    script = P('montage.txt'); open(script, 'w', encoding='utf-8').write(';\n'.join(fc))
    for crf in (21, 23, 25, 27):
        sh([a.ffmpeg, '-y', '-v', 'error'] + g.ins + ['-/filter_complex', script, '-map', f'[{vf}]', '-map', f'[{fin}]', '-t', f'{tot:.3f}',
            '-c:v', 'libx264', '-preset', 'slow', '-crf', str(crf), '-profile:v', 'high', '-pix_fmt', 'yuv420p', '-r', str(FPS),
            '-c:a', 'aac', '-b:a', '160k', '-movflags', '+faststart', a.out], log)
        mo = os.path.getsize(a.out) / 1e6; print(f'  {a.out} : {mo:.1f} Mo, {tot:.1f} s (crf {crf})', flush=True)
        if mo <= a.max_mo: break
    sh([a.ffmpeg, '-y', '-v', 'error', '-ss', '9', '-i', a.out, '-frames:v', '1', '-q:v', '3', os.path.splitext(a.out)[0] + '.jpg'], log)

def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--exe', default=os.path.join(os.path.dirname(HERE), 'build', 'cb2native.exe'))
    p.add_argument('--remix', required=True); p.add_argument('--pal', required=True, help='disque européen d’origine du joueur (logo de l’écran titre)'); p.add_argument('--card', required=True); p.add_argument('--bios', required=True)
    p.add_argument('--ffmpeg', default='ffmpeg'); p.add_argument('--work', required=True); p.add_argument('--out', required=True)
    p.add_argument('--musique', default='', help='piste audio du disque du joueur en .wav (piste 10, rock, 158 bpm)')
    p.add_argument('--depart', type=float, default=50.59 - (AGO - A0) / 50, help='début de la musique (s) : le GO tombe sur la reprise de la batterie')
    p.add_argument('--noto', default=os.path.join(os.path.dirname(os.path.dirname(HERE)), '..', 'cb2-remix', 'remix', 'fonts', 'NotoSans-BlackItalic.ttf'))
    p.add_argument('--jobs', type=int, default=3); p.add_argument('--seulement', default=''); p.add_argument('--refaire', action='store_true')
    p.add_argument('--monter', action='store_true', help='montage seul (enregistrements déjà faits)')
    p.add_argument('--max-mo', type=float, default=38)
    a = p.parse_args(); os.makedirs(a.work, exist_ok=True); log = os.path.join(a.work, 'bande_annonce.log')
    if not a.musique: sys.exit('--musique : la piste 10 du disque du joueur, extraite en .wav (44,1 kHz stéréo)')
    if not a.monter:
        S = [s for s in seqs() if not a.seulement or s['nom'] in a.seulement.split(',')]
        with ThreadPoolExecutor(a.jobs) as ex: list(ex.map(lambda s: enregistrer(a, s, log), S))
    if not a.seulement: monter(a, log)

if __name__ == '__main__':
    main()
