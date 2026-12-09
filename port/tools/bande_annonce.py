"""Bande-annonce du Remix, v6 (site/promo/cb2remix_promo.mp4) : UNE descente qui se transforme en direct, puis les
nouveautés et les menus.

Ouverture : noir, la musique (passage calme avant la reprise de la batterie) monte en deux temps, quatre éclairs de plans (un temps chacun), « COOL BOARDERS 2 / IS BACK »,
puis le READY / GO de la descente, sur la reprise de la batterie.
Partie 1 : la 3e piste du Free Style (Bear in the Forest) avec Yaggi, en graphismes d'origine (x1, 4:3, 25 i/s). Juste
après le GO, les nouveautés s'allument une à une et restent allumées (16:9 ; image HD et 60 i/s ; neige du sol
redessinée, avec un « punch-in » sur le sol avant qu'elle s'allume ; vues caméra ; tissus ; textes et HUD ; GPS ; poudre
et flocons ; boost) : `--menu-key F:onglet:ligne` (Entrée dans le menu F1 à l'image F, appliquée tout de suite par
hl_apply dans main.c). Une pastille par nouveauté s'empile à droite (le GPS est à gauche).
Partie 2 : la neige redessinée de près, de jour (White Resort) et de nuit (Freezing Point), en volet AVANT / APRÈS (deux
enregistrements des mêmes images, neige d'origine puis redessinée) ; HARD / MIRROR / HARD MIRROR sur le hub de la
Compétition (L1 / R1 / L1 + R1 + Croix sur NEW), puis la course en miroir avec le GPS (têtes des adversaires) ; le secret
de l'ours (Remix v121 : panneau BEAR SECRET au départ, sapin bleu coupé qui passe au vert fluo, SECRET TREE 1/5, puis le
secret débloqué) avec le Père Noël du site ; les écrans 2D en 16:9 (volet des bandes noires vers l'image recomposée) ;
riders cachés, Jicchi / Nick / Kelly et leur course en écran partagé, tenues, Boss en noir, planches MAX ; le site
(éditeurs de costumes et de planches, repris de la v5 : --site-v5) puis le Père Noël et la planche dans le jeu ;
4 sauvegardes de Compétition ; menu F1 ; le carton « AND MANY OTHERS! » ; le logo « REMIX by Soaresden ».
Le rider a toujours la planche « CB 2 Remix » (sur les 21 places, perso_tous ; dessinée ici, images_planche).
Textes de la vidéo en anglais.
Pilotage : `--gps-pilote 1` (gps.c) tient le stick le long de la piste (chemin des riders de l'ordinateur), le GPS
affiché ou non ; quelques appuis ajoutés (Gauche pour couper la ligne du 1er sapin bleu, Triangle, R2).
Musique : la piste 10 du disque du joueur avec ses 2 s de prégap (--musique, .wav), 158 bpm : un temps = 0,3797 s =
18,98 images du jeu à 50 Hz ; le GO tombe à 50,59 s (reprise de la batterie), les coupes sont calées sur les temps.
Les bruitages du jeu sont mélangés dessous (enregistrés avec --no-cd-audio).

    python bande_annonce.py --exe ../build/cb2native.exe --remix remix_complet.chd --pal original.chd --card carte.mcd
        --bios scph5502.bin --ffmpeg ffmpeg.exe --musique piste10.wav --costume pere-noel.cb2skin.json --work D:/travail
        --site-v5 cb2remix_promo_v5.mp4 --out cb2remix_promo.mp4 [--seulement course,hm_h] [--monter] [--jobs 2]

La carte doit avoir tout débloqué et une Compétition sauvée (case 1) ; les cases 2 à 4 des 4 sauvegardes sont remplies
sur une copie (carte_saves). Rien du jeu n'est écrit dans le dépôt par ce script : seulement le mp4 final (exception
décidée par le propriétaire).
"""
import argparse, os, shutil, subprocess, sys, struct, json
from concurrent.futures import ThreadPoolExecutor
from PIL import Image, ImageDraw, PngImagePlugin

HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import promo                                         # polices, fond des cartons, logo
W, H, FPS = 1280, 720, 60
BEAT = 60 / 158.03                                   # piste 10 : 158 bpm
TEMPS = 50 * BEAT                                    # un temps en images du jeu (50 Hz)

ORIG = ['--scale', '1', '--no-subpixel', '--no-perspective', '--no-textes', '--no-hdtex', '--no-ciel', '--no-tissus-hd', '--no-arbres']
FULL = ['--scale', '4', '--interp', '--neige', '--eclairage', '--vitesse', '--arbres', '--tissus-hd']
SANS_NEIGE = [x for x in FULL if x != '--neige']
WIDE, NARROW = ['--poke', '2100:80057438:0020'], ['--poke', '2100:80057438:0000']   # WIDESCREEN du Remix (bit 5)
BOOST_OFF, BOOST_ON = '8024', '8004'                 # 0x8005743A : jauge du boost coupée / allumée (bit 21)
NOBOOST = ['--poke', f'2100:8005743A:{BOOST_OFF}']
PILOTE = ['--gps-pilote', '1']
# menu F1 (src/menu.c) : onglets 0..5 du Remix (5 GAME : ligne 5 WIDESCREEN), 6 ÉCRAN (4 résolution, 6 images fluides,
# 8 sommets, 9 perspective), 7 GRAPHISMES (0 textes, 2 fonds, 3 arbres, 4 tissus, 5 neige, 6 éclairage, 7 poudre),
# 9 JEU (2 GPS, 4 sapins du secret : 0 bleus puis verts, 1 bleus, 2 normaux)
SAPINS_NORMAUX = ['--menu-key', '3420:9:4', '--menu-key', '3430:9:4']   # pas de panneau BEAR SECRET dans la partie 1
MENU = [(2200, 'START'), (2400, 'START'), (2550, 'DOWN'), (2700, 'CROSS'), (2900, 'CROSS')]   # Free Style 1P -> hub (3400)

def choix(r, w=0):
    """hub -> rider r (0 Yaggi 1 Jin 2 Cindy 3 Irin 4 Jicchi 5 Nick 6 Kelly 7 Boss 8 Gray 9 Snowman), tenue +w ;
    renvoie (appuis, image du choix du rider, image de la validation de la tenue)"""
    p = [(3450, 'CROSS')] + [(3600 + 70 * i, 'RIGHT') for i in range(r)]
    ts = 3600 + 70 * r + 110; p.append((ts, 'CROSS'))
    p += [(ts + 200 + 100 * j, 'RIGHT') for j in range(w)]
    tw = ts + 200 + 100 * w + 100
    return p, ts, tw
def course(r, w=0):                                  # -> appuis jusqu'au départ (White Resort), image du GO
    p, ts, tw = choix(r, w)
    return p + [(tw, 'CROSS'), (tw + 250, 'DOWN'), (tw + 350, 'DOWN'), (tw + 450, 'CROSS')], tw + 1200

# ------------------------------------------------------------------ partie 1 : ce qui s'allume, et quand
HUB3 = [(3600, 'DOWN'), (3700, 'CROSS'), (3900, 'RIGHT'), (4100, 'RIGHT'), (4300, 'CROSS'), (4600, 'DOWN'), (4700, 'CROSS')]
A0, AGO = 5300, 5480                                 # START / READY de la descente, GO (sur un temps fort de la musique)
P1 = AGO - round(9 * TEMPS)                          # début de la partie 1 au montage : 9 temps avant le GO (sur la grille)
def temps(n): return round(AGO + n * TEMPS)          # image du jeu du n-ième temps après le GO
ZOOM_TISSU = (0.50, 0.66, 2.4)                       # zoom (centre x, y en part de l'image, facteur) : le rider
ZOOM_HUD = (0.17, 0.10, 2.6)                         # le chrono
ZOOM_GPS = (0.105, 0.56, 2.2)                        # le cadre du GPS, à gauche
ETAPES = [   # image du jeu, touches du menu (onglet, ligne), titre, sous-titre, zoom
    (temps(6), [(5, 5)], 'WIDESCREEN 16:9', 'the whole slope, no black bars', None),
    (temps(12), [(6, 4)] * 3 + [(6, 8), (6, 9), (7, 2), (7, 3), (7, 6), (6, 6)], 'HD GRAPHICS · 60 FPS', 'four times sharper, smooth instead of 25 fps', None),
    (temps(20), [(7, 5)], 'REDRAWN SNOW', 'grain, wind-blown ridges, sparkling crystals', None),
    (temps(26), [], 'CAMERA VIEWS', 'low, far and first person, on Triangle', None),
    (temps(32), [(7, 4)], 'HD FABRIC OUTFITS', 'see every stitch', ZOOM_TISSU),
    (temps(38), [(7, 0)], 'REDRAWN TEXT', 'crisp timer, HUD and messages', ZOOM_HUD),
    (temps(44), [(9, 2)], 'LIVE GPS MAP', 'the next turns, shortcuts and rivals', ZOOM_GPS),
    (temps(50), [(7, 7)], 'SPEED SPRAY', 'powder and flakes, tinted by the light', None),
    (temps(56), [], 'BOOST', 'tricks fill it, R2 to blast', None),   # bandeau en haut, retiré avant R2
]
A1 = temps(72)
CAMERA = [temps(26) + 8, temps(28), temps(30), temps(31.6)]          # Triangle : basse, lointaine, subjective, normale
R2 = (temps(62), temps(62) + 180)                    # boost : R2 tenu, jauge pleine (elle se vide en ~4 s)
POKES = [(ETAPES[-1][0], '8005743A', BOOST_ON), (ETAPES[-1][0] + 3, '801F3F4C', '01E0')]   # jauge allumée, puis pleine
RALENTI = 5796                                       # un temps de ralenti (x0,5) : le saut de la corniche
BOOST_HAUT = temps(61.5)                             # le bandeau BOOST s'efface avant R2
ZOOM_NEIGE = (temps(17), temps(25.5), (0.50, 0.80, 1.9))   # le sol devant le rider, deux temps avant que la neige s'allume
ZOOMS = [ZOOM_NEIGE]

# ------------------------------------------------------------------ partie 2
WR = [(3600, 'DOWN'), (3700, 'DOWN'), (3800, 'CROSS')]                        # hub -> START : White Resort (GO 4592)
FP = [(3600, 'DOWN'), (3700, 'CROSS')] + [(3900 + 200 * i, 'RIGHT') for i in range(6)] + [(5100, 'CROSS'), (5400, 'DOWN'), (5500, 'CROSS')]   # Freezing Point, de nuit (GO ~6280)
def comp(mode):                                      # Compétition NEW, HARD (L1) / MIRROR (R1) / les deux, vidéo passée : hub ~3300
    p = [(2200, 'START'), (2400, 'START'), (2550, 'CROSS'), (2700, 'CROSS'), (2900, 'START')]
    if 'h' in mode: p.append((2650, 2730, 'L1'))
    if 'm' in mode: p.append((2650, 2730, 'R1'))
    return p
COURSE_HM = [(3400, 'DOWN'), (3500, 'DOWN'), (3600, 'CROSS'), (4100, 'SELECT'), (4500, 'START')]   # START, 1re épreuve passée (SELECT), Boarder Cross : GO ~5100
NOEL_INI = 'costume_yaggi=pere-noel.cb2skin.json'
NOEL_MENU = [(3450, 'CROSS'), (3710, 'CROSS'), (4000, 'CROSS'), (4200, 'DOWN'), (4270, 'RIGHT'), (4340, 'CROSS'), (4450, 'CROSS'),
             (4800, 'CROSS'), (5000, 'LEFT'), (5100, 'CROSS'), (5300, 'RIGHT'), (5500, 'RIGHT'), (5700, 'CROSS'), (6000, 'DOWN'),
             (6100, 'CROSS')]                         # WEAR (le Père Noël), BOARD (mosaïque), COURSE : Bear in the Forest ; GO ~6882
OURS = [(6960, 'CROSS'), (7350, 7470, 'LEFT')]       # panneau BEAR SECRET fermé ; Gauche : entre le panneau jaune et le 1er sapin bleu
OURS_VERT = 7495                                     # le sapin coupé passe au vert fluo, « SECRET TREE 1/5 »
SECRET_BIT = '087F'                                  # 0x80057440 : masque des riders de la carte (0x7F) + bit 11 (secret débloqué)
SAVES = [(2200, 'START'), (2400, 'START'), (2550, 'CROSS'), (2650, 'RIGHT'), (2700, 'CROSS'), (2960, 'DOWN'), (3060, 'DOWN'), (3160, 'DOWN')]   # Compétition > LOAD : le choix des 4 cases (~2880)

def seq_course():
    p = MENU + HUB3 + [(f, f + 3, 'TRIANGLE') for f in CAMERA] + [(R2[0], R2[1], 'R2')]
    keys = [(3440, 9, 2)] + [(f, t, l) for f, ks, *_ in ETAPES for t, l in ks]      # GPS caché au départ
    pk = NOBOOST + [x for f, a_, v in POKES for x in ('--poke', f'{f}:{a_}:{v}')]
    return dict(nom='course', press=p, keys=keys, debut=A0, fin=A1, opts=ORIG + NARROW + pk + SAPINS_NORMAUX + PILOTE)

def seqs():
    S = [seq_course(), dict(nom='titre', disque='pal', press=[(2200, 'START')], debut=2300, fin=2302, opts=['--scale', '4', '--hdtex'])]
    # neige de près, avant / après : mêmes images avec et sans la neige redessinée
    for k, o in (('a', SANS_NEIGE), ('b', FULL)):
        S.append(dict(nom=f'jour_{k}', press=MENU + WR, debut=4700, fin=4960, opts=o + WIDE + NOBOOST + SAPINS_NORMAUX + PILOTE))
        S.append(dict(nom=f'nuit_{k}', press=MENU + FP, debut=6360, fin=6620, opts=o + WIDE + NOBOOST + SAPINS_NORMAUX + PILOTE))
    # HARD / MIRROR / HARD MIRROR sur le hub, puis la course en miroir (GPS : têtes des adversaires)
    for m in ('h', 'm', 'hm'):
        S.append(dict(nom=f'hm_{m}', press=comp(m), debut=3300, fin=3440, opts=FULL + WIDE + NOBOOST))
    S.append(dict(nom='hm_course', press=comp('hm') + COURSE_HM, debut=5110, fin=5560, opts=FULL + WIDE + NOBOOST + PILOTE))
    # le secret de l'ours avec le Père Noël du site : panneau, 1er sapin bleu coupé ; puis le secret débloqué
    p = MENU + NOEL_MENU + OURS
    S.append(dict(nom='ours', press=p, debut=6870, fin=7600, opts=FULL + WIDE + NOBOOST + PILOTE, perso='un', ini=[NOEL_INI]))
    S.append(dict(nom='ours_ok', press=p, debut=6870, fin=7560, opts=FULL + WIDE + NOBOOST + PILOTE, perso='un', ini=[NOEL_INI],
                  pokes=[(3400, '80057440', SECRET_BIT)]))
    S.append(dict(nom='noel_menu', press=MENU + NOEL_MENU[:8], debut=3740, fin=4600, opts=FULL + WIDE, perso='un', ini=[NOEL_INI]))
    # écrans 2D : titre, modes, chargement, hub ; bandes noires (a) puis recomposés en 16:9 (b)
    for k, o in (('a', ['--no-large']), ('b', [])):
        S.append(dict(nom=f'e2d_{k}', press=MENU, debut=2260, fin=3560, opts=FULL + WIDE + o))
    # riders de Irin à Snowman (Jicchi Nick Kelly Boss Gray Snowman)
    p = MENU + [(3450, 'CROSS'), (3600, 'RIGHT'), (3670, 'RIGHT'), (3740, 'RIGHT')] + [(3800 + 60 * i, 'RIGHT') for i in range(6)]
    S.append(dict(nom='riders', press=p, debut=3790, fin=4170, opts=FULL + WIDE))
    for nom, r, nw in (('tenues_cindy', 2, 3), ('tenues_irin', 3, 3), ('tenue_boss', 7, 1)):
        p, ts, tw = choix(r, 0)
        p = MENU + p + [(ts + 130 + 60 * j, 'RIGHT') for j in range(nw)]
        S.append(dict(nom=nom, press=p, debut=ts + 100, fin=ts + 130 + 60 * nw + 60, opts=FULL + WIDE))
    for nom, r, w in (('c_jicchi', 4, 0), ('c_nick', 5, 0), ('c_kelly', 6, 0), ('c_cindy', 2, 1), ('c_irin', 3, 1), ('c_boss', 7, 1)):
        p, go = course(r, w)
        S.append(dict(nom=nom, press=MENU + p, debut=go + 40, fin=go + 600, opts=FULL + WIDE + NOBOOST + PILOTE))
    p = MENU + [(3450, 'RIGHT'), (3520, 'DOWN'), (3600, 'CROSS')] + [(3700 + 20 * i, 'DOWN') for i in range(12)]
    S.append(dict(nom='planches', press=p, debut=3660, fin=3960, opts=FULL + WIDE, perso='un'))
    S.append(dict(nom='saves', press=SAVES, debut=2860, fin=3220, opts=FULL + WIDE, carte='carte_saves.mcd'))
    # menu F1 (captures, --menu-shot) pendant la descente de la partie 1, tout allumé
    for t, l in ((7, 5), (6, 4), (9, 2), (5, 5)):
        S.append(dict(nom=f'menu{t}', press=MENU + HUB3, fin=6620, menu=(t, l), opts=FULL + WIDE + NOBOOST + SAPINS_NORMAUX + PILOTE))
    return S

def images_planche(dossier):
    """les deux faces de la planche « CB 2 Remix » (512x128) : dessus bleu nuit « CB2 REMIX », dessous orange, montagne"""
    NAVY, SKY, BLANC = (19, 35, 57), (143, 211, 255), (244, 251, 255)
    fa, fn = promo.font('ArchivoBlack-Regular.ttf', 60), promo.font('NotoSans-BlackItalic.ttf', 68)
    im = Image.new('RGB', (512, 128), NAVY); d = ImageDraw.Draw(im)
    for i, x in enumerate((44, 70, 482, 508)):
        d.polygon([(x, 0), (x + 18, 0), (x - 22, 128), (x - 40, 128)], fill=ORANGE if i % 2 == 0 else SKY)
    wa = d.textlength('CB2 ', font=fa); wn = d.textlength('REMIX', font=fn); x0 = (512 - wa - wn) / 2
    d.text((x0, 66), 'CB2 ', font=fa, fill=BLANC, anchor='lm'); d.text((x0 + wa, 68), 'REMIX', font=fn, fill=ORANGE, anchor='lm')
    haut = os.path.join(dossier, 'planche_dessus.png'); im.save(haut)
    im = Image.new('RGB', (512, 128), ORANGE); d = ImageDraw.Draw(im)
    d.polygon([(50, 128), (100, 50), (125, 75), (160, 30), (225, 128)], fill=NAVY)
    d.polygon([(160, 30), (176, 52), (166, 49), (157, 58), (146, 47)], fill=BLANC)
    d.text((450, 68), 'REMIX', font=promo.font('NotoSans-BlackItalic.ttf', 58), fill=NAVY, anchor='rm')
    bas = os.path.join(dossier, 'planche_dessous.png'); im.save(bas)
    return haut, bas


def sh(cmd, log):
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding='utf-8', errors='replace')
    open(log, 'a', encoding='utf-8').write(' '.join(map(str, cmd)) + '\n' + r.stdout[-4000:] + '\n')
    if r.returncode: raise RuntimeError(f'échec ({r.returncode}) : {cmd[0]}\n{r.stdout[-2000:]}')
    return r.stdout


# ------------------------------------------------------------------ préparation : planche, costume, carte aux 4 sauvegardes
def preparer_perso(a):
    """dossiers --perso du jeu : le costume (--costume) et la planche « CB 2 Remix » (dessinée par images_planche, 128 x 64 :
    dessus puis dessous) ; perso_un : la planche sur sa place (FREE STYLE 1, celle de Yaggi) ; perso_tous : la même sur
    les 21 places (le rider garde la planche CB 2 Remix dans toutes les séquences)"""
    haut, bas = images_planche(a.work)
    b = Image.new('RGBA', (128, 64))
    b.paste(Image.open(haut).convert('RGBA').resize((128, 32), Image.LANCZOS), (0, 0))
    b.paste(Image.open(bas).convert('RGBA').resize((128, 32), Image.LANCZOS), (0, 32))
    def pose(path, place):
        info = PngImagePlugin.PngInfo()
        for c, v in (('cb2name', 'CB 2 Remix'), ('cb2style', 'Free Style'), ('cb2type', 'Type-1'), ('cb2slot', str(place))): info.add_text(c, v)
        b.save(path, pnginfo=info)
    for nom in ('perso_un', 'perso_tous'):
        for sd in ('customcostumes', 'customboards'):
            q = os.path.join(a.work, nom, sd); shutil.rmtree(q, True); os.makedirs(q)
        shutil.copy(a.costume, os.path.join(a.work, nom, 'customcostumes', NOEL_INI.split('=')[1]))
    pose(os.path.join(a.work, 'perso_un', 'customboards', 'cb2remix.cb2board.png'), 0)
    for k in range(21): pose(os.path.join(a.work, 'perso_tous', 'customboards', f'cb2remix_{k:02d}.cb2board.png'), k)

def carte_saves(a):
    """copie de la carte avec les cases 2 à 4 du mod `saves` remplies (docs/progression.md, branche remix) : le bloc de
    Compétition de la case 1 (0xBB4, 0xC4 octets) recopié avec un autre rider, une autre manche et un autre type, sa
    somme devant (exe 0x80018320 : rotation + ou exclusif, graine 0x6B383658)"""
    c = bytearray(open(a.card, 'rb').read())
    def somme(b):
        t = 0x6B383658
        for i, x in enumerate(b): t ^= ((x << (i & 31)) | (x << ((32 - i) & 31))) & 0xFFFFFFFF
        return t
    blk = [i for i in range(1, 16) if c[i * 128] == 0x51 and c[i * 128 + 10:i * 128 + 30].rstrip(b'\0') == b'BESCES-00992SAVE0'][0]
    f0 = blk * 8192; b1 = bytes(c[f0 + 0xBB4:f0 + 0xBB4 + 0xC4])
    if struct.unpack_from('<I', c, f0 + 0x218)[0] != somme(b1): sys.exit('carte : pas de Compétition sauvée en case 1')
    for k, (rider, manche, hard, mirror) in zip((2, 3, 4), ((2, 4, 0, 1), (1, 9, 1, 0), (3, 3, 0, 0))):   # Cindy MIRROR, Jin HARD, Irin
        b = bytearray(b1); struct.pack_into('<HH', b, 4, manche, rider); struct.pack_into('<HH', b, 0x10, hard, mirror)
        o = f0 + 0xC78 + 0xC8 * (k - 2); struct.pack_into('<I', c, o, somme(b)); c[o + 4:o + 4 + 0xC4] = b
    open(os.path.join(a.work, 'carte_saves.mcd'), 'wb').write(c)

def site_v5(a, log):
    """le site (éditeurs de costumes et de planches, filmés pour la v5 avec Playwright) : repris de la vidéo v5
    (--site-v5), bandeaux compris, sans le son"""
    for nom, t0, t1 in (('site_costume', 53.42, 56.70), ('site_planche', 56.86, 60.88)):
        out = os.path.join(a.work, nom + '.mkv')
        if os.path.exists(out) and not a.refaire: continue
        sh([a.ffmpeg, '-y', '-v', 'error', '-ss', f'{t0:.3f}', '-t', f'{t1 - t0:.3f}', '-i', a.site_v5, '-an', '-vf', f'fps={FPS},format=yuv420p',
            '-c:v', 'libx264', '-preset', 'fast', '-crf', '12', out], log)

# ------------------------------------------------------------------ enregistrement
def enregistrer(a, s, log):
    if s.get('menu'):                                 # capture du menu F1 à la fin (--menu-shot)
        out = os.path.join(a.work, s['nom'] + '.png')
        if os.path.exists(out) and not a.refaire: return out
        carte = os.path.join(a.work, 'mc_' + s['nom'] + '.mcd'); shutil.copy(a.card, carte)
        cmd = [a.exe, '--bios', a.bios, '--card', carte, '--headless', str(s['fin']), '--no-cd-audio', '--menu-taille', f'{W}x{H}',
               '--menu-ligne', str(s['menu'][1]), '--menu-shot', str(s['menu'][0]), out, '--perso', os.path.join(a.work, 'perso_tous')] + s['opts']
        for x in s['press']: cmd += ['--press', f'{x[0]}-{x[1] if len(x) == 3 else x[0] + 4}:{x[-1]}']
        sh(cmd + [a.remix], log); os.remove(carte); print('  capturé :', s['nom'], flush=True); return out
    out = os.path.join(a.work, s['nom'] + '.mkv')
    if os.path.exists(out) and not a.refaire: return out
    d = os.path.join(a.work, 'raw_' + s['nom']); os.makedirs(d, exist_ok=True)
    carte = os.path.join(a.work, 'mc_' + s['nom'] + '.mcd')
    shutil.copy(os.path.join(a.work, s['carte']) if s.get('carte') else a.card, carte)
    cmd = [a.exe, '--bios', a.bios, '--card', carte, '--headless', str(s['fin'] + 2), '--no-cd-audio',
           '--record', f"{s['debut']}-{s['fin']}:{d}:{W}x{H}"] + s['opts']
    for x in s['press']: cmd += ['--press', f'{x[0]}-{x[1] if len(x) == 3 else x[0] + 4}:{x[-1]}']
    for f, t, l in s.get('keys', []): cmd += ['--menu-key', f'{f}:{t}:{l}']
    for f, ad, v in s.get('pokes', []): cmd += ['--poke', f'{f}:{ad}:{v}']
    if s.get('disque') != 'pal':                      # la planche « CB 2 Remix » partout (et le costume du site)
        cmd += ['--perso', os.path.join(a.work, 'perso_un' if s.get('perso') == 'un' else 'perso_tous')]
        for l in s.get('ini', []): cmd += ['--perso-ini', l]
    sh(cmd + [a.pal if s.get('disque') == 'pal' else a.remix], log)
    sh([a.ffmpeg, '-y', '-v', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{W}x{H}', '-r', str(FPS), '-i', os.path.join(d, 'video.rgb'),
        '-i', os.path.join(d, 'audio.wav'), '-c:v', 'libx264', '-preset', 'fast', '-crf', '12', '-pix_fmt', 'yuv420p', '-c:a', 'pcm_s16le',
        out], log)
    shutil.rmtree(d, True); os.remove(carte)
    print('  enregistré :', s['nom'], flush=True)
    return out

# ------------------------------------------------------------------ images des incrustations (1280x720, transparentes)
def F(nom, taille): return promo.font(nom, int(taille))

ORANGE = (255, 122, 26)
def bandeau(d, titre, sous=None, haut=False):
    """sous : texte, ou liste de morceaux (texte, couleur) pour mettre un mot en évidence"""
    f1, f2 = F('ArchivoBlack-Regular.ttf', 46), F('Tinos-Bold.ttf', 27)
    if isinstance(sous, list): morceaux = sous; sous = ''.join(t for t, _ in morceaux)
    else: morceaux = [(sous, (201, 218, 236))] if sous else []
    pw = int(max(d.textlength(titre, font=f1), d.textlength(sous or '', font=f2))) + 80
    hh = 104 if sous else 70
    x0 = (W - pw) // 2; y0 = 40 if haut else H - 46 - hh
    d.rounded_rectangle((x0, y0, x0 + pw, y0 + hh), 14, fill=(10, 22, 38, 225))
    d.rounded_rectangle((x0 + 18, y0 + 16, x0 + 25, y0 + hh - 16), 4, fill=(255, 122, 26))
    d.text((x0 + 42, y0 + 8), titre, font=f1, fill=(244, 251, 255))
    x = x0 + 44
    for t, c in morceaux: d.text((x, y0 + 66), t, font=f2, fill=c); x += d.textlength(t, font=f2)

def bandeau_png(path, titre, sous=None, haut=False):
    im = Image.new('RGBA', (W, H), (0, 0, 0, 0)); bandeau(ImageDraw.Draw(im), titre, sous, haut); im.save(path)


def intro_png(path, ligne1, ligne2=None):
    """ouverture : « COOL BOARDERS 2 » puis « IS BACK » (orange), au centre, sur fond transparent"""
    im = Image.new('RGBA', (W, H), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    f1, f2 = F('ArchivoBlack-Regular.ttf', 78), F('ArchivoBlack-Regular.ttf', 120)
    promo.texte_ombre(d, (W / 2, 300), ligne1, f1, (244, 251, 255), sw=4, anchor='mm')
    if ligne2: promo.texte_ombre(d, (W / 2, 430), ligne2, f2, ORANGE, sw=5, anchor='mm')
    im.save(path)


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

class Graphe:
    """un filtre ffmpeg construit pas à pas : entrées, puis chaînes nommées"""
    def __init__(s): s.ins, s.fc, s.n, s.k = [], [], 0, 0
    def entree(s, *args): s.ins += list(args); s.n += 1; return s.n - 1
    def lab(s): s.k += 1; return f'x{s.k}'


def pastilles(path, faites, titre=None, sous=None, haut=False):
    """à droite (le GPS est à gauche), la pile des nouveautés déjà allumées ; en bas (ou en haut), le titre de celle qui
    vient de s'allumer"""
    im = Image.new('RGBA', (W, H), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    fp = F('ArchivoBlack-Regular.ttf', 16); y = 190                    # sous RECORD / TRICK du jeu
    for t in faites:
        tw = d.textlength(t, font=fp); x1 = W - 14; x0 = x1 - tw - 40
        d.rounded_rectangle((x0, y, x1, y + 28), 14, fill=(10, 22, 38, 210))
        d.ellipse((x0 + 8, y + 7, x0 + 22, y + 21), fill=ORANGE)
        d.text((x0 + 30, y + 3), t, font=fp, fill=(244, 251, 255)); y += 32
    if titre: bandeau(d, titre, sous, haut)
    im.save(path)

def etiquettes_png(path, gauche, droite):
    """AVANT / APRÈS du volet : une étiquette au bas de chaque moitié"""
    im = Image.new('RGBA', (W, H), (0, 0, 0, 0)); d = ImageDraw.Draw(im); f = F('ArchivoBlack-Regular.ttf', 30)
    for x, t, c in ((W / 4, gauche, (201, 218, 236)), (3 * W / 4, droite, ORANGE)):
        tw = d.textlength(t, font=f)
        d.rounded_rectangle((x - tw / 2 - 22, H - 82, x + tw / 2 + 22, H - 32), 14, fill=(10, 22, 38, 225))
        d.text((x, H - 57), t, font=f, fill=c, anchor='mm')
    im.save(path)

def menu_png(src, path, titre, sous):
    """capture du menu F1 (1280 x 720, la course derrière), un peu réduite, bandeau en bas"""
    im = promo.fond(W, H).convert('RGBA'); m = Image.open(src).convert('RGBA')
    m = m.resize((int(W * 0.84), int(H * 0.84)), Image.LANCZOS); im.alpha_composite(m, ((W - m.width) // 2, 10))
    bandeau(ImageDraw.Draw(im), titre, sous); im.save(path)

AUTRES = [   # ce que la vidéo ne montre pas (mods du Remix, options du portage)
    'Announcer subtitles', 'km/h or mph speedometer', 'Rival radar', 'R.E.M.I.X letters in the Board Park',
    'Real PlayStation buttons, in colour', 'Quick rider select', 'Endings for Boss, Gray & Snowman',
    'Retry in the Competition (3 per cup)', 'The real CPU Boss is back', 'Trick names & trick points',
    'Air control & Boarder Cross ramming', 'Big Air Master coach', 'Batocera & PC patcher', 'PAL and US discs, music swap', '...']

def autres_anim(a, P, dl):
    """carton « AND MANY OTHERS! » : les lignes tombent sur les temps (deux par temps, deux colonnes), puis la ligne finale"""
    f0, f1 = F('ArchivoBlack-Regular.ttf', 64), F('ArchivoBlack-Regular.ttf', 25)
    bg = promo.fond(W, H).convert('RGBA'); n = int(dl * FPS); out = P('autres.mkv')
    ff = subprocess.Popen([a.ffmpeg, '-y', '-v', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{W}x{H}', '-r', str(FPS), '-i', '-',
                           '-c:v', 'libx264', '-preset', 'fast', '-crf', '12', '-pix_fmt', 'yuv420p', out], stdin=subprocess.PIPE)
    moit = (len(AUTRES) + 1) // 2
    pos = [(110 + 560 * (i // moit), 190 + 52 * (i % moit)) for i in range(len(AUTRES))]
    fin = 1 + (len(AUTRES) + 1) // 2 + 1                       # temps de la ligne finale
    for k in range(n):
        tt = k / FPS; im = bg.copy(); d = ImageDraw.Draw(im)
        u = min(1, tt / 0.2); promo.texte_ombre(d, (W / 2, 100 + int(20 * (1 - u))), 'AND MANY OTHERS!', f0, tuple(int(c * u) for c in (244, 251, 255)), sw=4, anchor='mm')
        for i, (t, (x, y)) in enumerate(zip(AUTRES, pos)):
            t0 = (1 + i // 2) * BEAT * 0.5 + BEAT * 0.5
            if tt < t0: continue
            w8 = min(1, (tt - t0) / 0.15); xx = x - int(40 * (1 - w8))
            if t != '...': d.ellipse((xx, y + 9, xx + 12, y + 21), fill=ORANGE)
            promo.texte_ombre(d, (xx + 24, y), t, f1, tuple(int(c * w8) for c in (244, 251, 255)), sw=2)
        t0 = fin * BEAT * 0.5 + BEAT
        if tt >= t0:
            w8 = min(1, (tt - t0) / 0.12); s2 = 1 + 0.6 * (1 - w8) ** 2
            f4 = F('ArchivoBlack-Regular.ttf', int(40 * s2))
            d.rounded_rectangle((150, 600, W - 150, 670), 16, fill=(10, 22, 38, 235))
            promo.texte_ombre(d, (W / 2, 635), 'EVERYTHING CAN BE SWITCHED ON OR OFF', f4, ORANGE, sw=3, anchor='mm')
        ff.stdin.write(im.convert('RGB').tobytes())
    ff.stdin.close(); ff.wait()
    return out

# ------------------------------------------------------------------ montage
INTRO = 12 * BEAT                                     # ouverture : noir, éclairs, « COOL BOARDERS 2 IS BACK »
ECLAIRS = [('nuit_b', 2.4), ('hm_hm', 1.2), ('ours', (OURS_VERT - 6870) / 50 - 0.1), ('hm_course', 1.6)]   # un temps chacun

def monter(a, log):
    w = a.work; P = lambda n: os.path.join(w, n)
    g = Graphe(); fc = g.fc
    def clip(nom, t0, dur, crop=None, gel=0, son=True):
        """morceau d'un enregistrement (t0 en s depuis le début), -> étiquette vidéo 1280x720 et étiquette son ;
        gel : les dernières secondes sont la dernière image figée"""
        i = g.entree('-i', P(nom + '.mkv')); v, au = g.lab(), g.lab(); t1 = t0 + dur - gel
        cr = f",crop={crop[0]}:{H}:{crop[1]}:0" if crop else ''
        tp = f",tpad=stop_mode=clone:stop_duration={gel:.3f}" if gel else ''
        fc.append(f"[{i}:v]trim={t0:.3f}:{t1:.3f},setpts=PTS-STARTPTS{cr},fps={FPS}{tp},trim=0:{dur:.3f},format=yuv420p,setsar=1[{v}]")
        if son is None: return v, au
        if son: fc.append(f"[{i}:a]atrim={t0:.3f}:{t1:.3f},asetpts=PTS-STARTPTS,apad,atrim=0:{dur:.3f}[{au}]")
        else: fc.append(f"anullsrc=r=44100:cl=stereo,atrim=0:{dur:.3f}[{au}]")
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
    def eclair(v, ts, fort=0.35):
        if not ts: return v
        o = g.lab(); fc.append(f"[{v}]" + ','.join(f"eq=brightness={fort}:enable='between(t,{t:.3f},{t + 0.07:.3f})'" for t in ts) + f"[{o}]"); return o
    def noir(d):
        v, au = g.lab(), g.lab()
        fc.append(f"color=c=black:s={W}x{H}:r={FPS}:d={d:.3f},format=yuv420p,setsar=1[{v}]")
        fc.append(f"anullsrc=r=44100:cl=stereo,atrim=0:{d:.3f}[{au}]"); return v, au
    def colle(parts):
        v, au = g.lab(), g.lab()
        fc.append(''.join(f'[{x}][{y}]' for x, y, *_ in parts) + f"concat=n={len(parts)}:v=1:a=1[{v}][{au}]"); return v, au
    def image(png, d, z0=1.0, z1=1.04):
        """une image fixe (menu F1), lent zoom avant"""
        i = g.entree('-loop', '1', '-framerate', str(FPS), '-t', f'{d:.3f}', '-i', png); v, au = g.lab(), g.lab(); n = int(d * FPS)
        fc.append(f"[{i}:v]scale={2 * W}:{2 * H},zoompan=z='{z0}+{z1 - z0:.3f}*on/{n}':x='(iw-iw/zoom)/2':y='(ih-ih/zoom)/2':d=1:s={W}x{H}:fps={FPS},format=yuv420p,setsar=1[{v}]")
        fc.append(f"anullsrc=r=44100:cl=stereo,atrim=0:{d:.3f}[{au}]"); return v, au, d
    def accelere(nom, t0, t1, d, son=False):
        """passage t0..t1 d'un enregistrement ramené à la durée d"""
        i = g.entree('-i', P(nom + '.mkv')); v, au = g.lab(), g.lab(); k = (t1 - t0) / d
        fc.append(f"[{i}:v]trim={t0:.3f}:{t1:.3f},setpts={1 / k:.5f}*(PTS-STARTPTS),fps={FPS},trim=0:{d:.3f},format=yuv420p,setsar=1[{v}]")
        if son and k < 2: fc.append(f"[{i}:a]atrim={t0:.3f}:{t1:.3f},asetpts=PTS-STARTPTS,atempo={k:.4f},apad,atrim=0:{d:.3f}[{au}]")
        else: fc.append(f"anullsrc=r=44100:cl=stereo,atrim=0:{d:.3f}[{au}]")
        return v, au, d
    def morceau(nom, t0, d, fen=None, gel=0):
        v, au = clip(nom, t0, d, gel=gel)
        return zoom(v, fen), au, d
    def volet(na, nb, t0, d, mode='volet', etiq=None, loupe=None):
        """avant / après : deux enregistrements des mêmes images ; volet : AVANT à gauche de la ligne, qui va du bord droit
        au milieu (tenu) puis au bord gauche ; portes : APRÈS au milieu, qui s'ouvre de la largeur du 4:3 à tout l'écran"""
        va, aa = clip(na, t0, d); vb, _ = clip(nb, t0, d, son=None); o = g.lab()
        if mode == 'volet':
            t1, t2 = 0.9 * BEAT, d - 2.2 * BEAT
            p = f"(1-0.5*clip((T-{t1:.3f})/0.35,0,1)-0.5*clip((T-{t2:.3f})/0.35,0,1))"
            ex = lambda lw, wv: f"if(lt(abs(X-W*{p}),{lw}),{wv},if(lt(X,W*{p}),A,B))"
        else:
            t1 = 0.35 * BEAT
            p = f"(0.75+0.25*clip((T-{t1:.3f})/0.45,0,1))"
            ex = lambda lw, wv: f"if(lt(abs(abs(X-W/2)-W*{p}/2),{lw})*lt(T,{t1 + 0.5:.3f})*gte(T,{t1:.3f}),{wv},if(lt(abs(X-W/2),W*{p}/2),B,A))"
        lp = ''
        if loupe:                                     # grossissement fixe (centre x, y en part de l'image, facteur)
            cx, cy, z = loupe; cw, ch = round(W / z / 2) * 2, round(H / z / 2) * 2
            lp = f",crop={cw}:{ch}:{min(max(0, round(cx * W - cw / 2)), W - cw)}:{min(max(0, round(cy * H - ch / 2)), H - ch)},scale={W}:{H}:flags=lanczos,setsar=1"
        fc.append(f"[{va}][{vb}]blend=c0_expr='{ex(3, 235)}':c1_expr='{ex(1.5, 128)}':c2_expr='{ex(1.5, 128)}',format=yuv420p{lp}[{o}]")
        if etiq and mode == 'volet':
            png = P(f'etiq_{na}.png'); etiquettes_png(png, *etiq); o = calque(o, png, t1 + 0.35, t2, 0.15)
        return o, aa, d
    def pose(parts, titre=None, sous=None, haut=False, t_bandeau=0.1):
        """parties (vidéo, son, durée) recollées, un bandeau par-dessus, ajoutées au montage"""
        d = sum(p[2] for p in parts)
        v, au = (parts[0][0], parts[0][1]) if len(parts) == 1 else colle(parts)
        if titre: png = P(f'b_{len(segs)}.png'); bandeau_png(png, titre, sous, haut); v = calque(v, png, t_bandeau, d)
        ajoute(v, au, d)
    horloge = [0.0]
    def ajoute(v, au, d):
        """segment du montage, recalé sur la grille des temps : sa fin tombe sur l'image la plus proche de la fin voulue
        (les arrondis à l'image ne s'accumulent pas d'un segment à l'autre)"""
        f0 = round(horloge[0] * FPS); horloge[0] += d; n = round(horloge[0] * FPS) - f0; o, oa = g.lab(), g.lab()
        fc.append(f"[{v}]fps={FPS},tpad=stop_mode=clone:stop_duration=0.3,trim=end_frame={n},setpts=PTS-STARTPTS[{o}]")
        fc.append(f"[{au}]apad,atrim=0:{n / FPS:.6f},asetpts=PTS-STARTPTS[{oa}]")
        segs.append((o, oa, n / FPS))
    def partage(noms, t0s, d):
        """écran partagé : une colonne par enregistrement (le milieu de chacun), coupe franche sur le temps"""
        n = len(noms); cw = W // n; aus = []
        o = g.lab(); fc.append(f"color=c=black:s={W}x{H}:r={FPS}:d={d:.3f},format=yuv420p,setsar=1[{o}]")
        for j, (nom, t0) in enumerate(zip(noms, t0s)):
            v, au = clip(nom, t0, d, crop=(cw, (W - cw) // 2)); aus.append(au); o2 = g.lab()
            fc.append(f"[{o}][{v}]overlay=x={j * cw}:y=0:shortest=1[{o2}]"); o = o2
        oa = g.lab()
        fc.append(''.join(f'[{x}]' for x in aus) + f"amix=inputs={n}:normalize=0,volume={1 / n:.2f}[{oa}]")
        return o, oa, d
    segs = []                                         # (vidéo, son, durée)
    coupes = []                                       # début des grandes parties : un éclair

    # ouverture : noir, quatre éclairs d'un temps (fondu court), puis le titre
    parts = [noir(2 * BEAT)]
    for nom, t in ECLAIRS:
        v, au = clip(nom, t, BEAT); o = g.lab(); oa = g.lab()
        fc.append(f"[{v}]fade=t=in:d=0.05,fade=t=out:st={BEAT * 0.55:.3f}:d={BEAT * 0.45:.3f}[{o}]")
        fc.append(f"[{au}]volume=0[{oa}]"); parts.append((o, oa))
    parts.append(noir(INTRO - 6 * BEAT))
    v, au = colle(parts)
    intro_png(P('intro1.png'), 'COOL BOARDERS 2'); intro_png(P('intro2.png'), 'COOL BOARDERS 2', 'IS BACK')
    v = calque(v, P('intro1.png'), 6 * BEAT, 8 * BEAT, 0.3); v = calque(v, P('intro2.png'), 8 * BEAT, INTRO, 0.06)
    v = eclair(v, [8 * BEAT], 0.5); ajoute(v, au, INTRO)

    # partie 1 : la descente (temps du jeu ; le ralenti est inséré à la fin, il décale tout d'un temps exactement)
    coupes.append(len(segs))
    dur = (A1 - P1) / 50; T = lambda f: (f - P1) / 50
    v, au = clip('course', (P1 - A0) / 50, dur)
    fen = [(T(f), T(ETAPES[k + 1][0] if k + 1 < len(ETAPES) else A1), z) for k, (f, _, _, _, z) in enumerate(ETAPES) if z]
    v = zoom(v, sorted(fen + [(T(f0), T(f1), z) for f0, f1, z in ZOOMS]))
    faites, ts = [], []
    for k, (f, _, titre, sous, _) in enumerate(ETAPES):
        t = T(f); tf = T(ETAPES[k + 1][0]) if k + 1 < len(ETAPES) else dur
        dernier = k == len(ETAPES) - 1
        png = P(f'etape_{k}.png'); pastilles(png, faites, titre, sous, haut=dernier)
        v = calque(v, png, t, (T(BOOST_HAUT) if dernier else tf) - 0.02, 0.15)
        faites.append(titre.split(' ·')[0]); ts.append(t)
    png = P('etape_fin.png'); pastilles(png, faites); v = calque(v, png, T(BOOST_HAUT), dur + 1, 0.2)
    v = eclair(v, ts)
    tr = T(RALENTI); parts = []
    vs, aus = [g.lab() for _ in range(3)], [g.lab() for _ in range(3)]
    fc.append(f"[{v}]split=3" + ''.join(f'[{x}]' for x in vs)); fc.append(f"[{au}]asplit=3" + ''.join(f'[{x}]' for x in aus))
    for (t0, t1, k), x, y in zip(((0, tr, 1), (tr, tr + BEAT, 2), (tr + BEAT, dur, 1)), vs, aus):
        o, oa = g.lab(), g.lab(); parts.append((o, oa))
        fc.append(f"[{x}]trim={t0:.3f}:{t1:.3f},setpts={k}*(PTS-STARTPTS)" + (f",minterpolate=fps={FPS}:mi_mode=blend" if k > 1 else '') + f"[{o}]")
        fc.append(f"[{y}]atrim={t0:.3f}:{t1:.3f},asetpts=PTS-STARTPTS" + (",atempo=0.5" if k > 1 else '') + f"[{oa}]")
    v, au = colle(parts); ajoute(v, au, dur + BEAT)

    # partie 2 -- la neige de près : jour, nuit (volets AVANT / APRÈS)
    coupes.append(len(segs))
    pose([volet('jour_a', 'jour_b', 1.4, 9 * BEAT, etiq=('ORIGINAL', 'REMIX'), loupe=(0.5, 0.72, 1.3))], 'REDRAWN SNOW, UP CLOSE', 'same frames, original texture vs. Remix', True)
    pose([volet('nuit_a', 'nuit_b', 0.6, 8 * BEAT, etiq=('ORIGINAL', 'REMIX'))], 'DAY AND NIGHT', 'Freezing Point, after dark', True)
    # HARD / MIRROR / HARD MIRROR, puis la course en miroir avec le GPS
    coupes.append(len(segs))
    pose([morceau('hm_m', 0.5, 3 * BEAT), morceau('hm_h', 0.5, 3 * BEAT), morceau('hm_hm', 0.5, 5 * BEAT)],
         'HARD · MIRROR · HARD MIRROR', 'L1, R1 or both + ✕ on NEW: your mode, in style')
    dh = 9 * BEAT
    pose([morceau('hm_course', 0.2, dh, fen=[(2.6 * BEAT, dh - 0.5 * BEAT, ZOOM_GPS)])], 'MIRRORED RACE, LIVE GPS', "rivals' heads on the map, shortcuts in orange", True)
    # le secret de l'ours
    coupes.append(len(segs))
    tv = (OURS_VERT - 6870) / 50
    t1 = tv - 0.36; t0 = t1 - 3 * BEAT                # le sapin bleu passe au vert sous le rider : au ralenti (x0,5)
    pose([morceau('ours', 0.36, 4 * BEAT), morceau('ours', t0, 3 * BEAT), accelere('ours', t1, t1 + 1.5 * BEAT, 3 * BEAT, son=True),
          morceau('ours', t1 + 1.5 * BEAT, 2 * BEAT)], "THE BEAR'S SECRET", 'cut through the 5 blue trees in one run')
    pose([morceau('ours_ok', 0.36, 3 * BEAT), morceau('ours_ok', tv - 1.8, 5 * BEAT)], 'SECRET UNLOCKED', 'the trees turn neon green')
    # écrans 2D en 16:9 : titre, modes, hub (bandes noires -> écran recomposé)
    coupes.append(len(segs))
    pose([volet('e2d_a', 'e2d_b', 3.4, 3 * BEAT, 'portes'), volet('e2d_a', 'e2d_b', 9.0, 3 * BEAT, 'portes'),
          volet('e2d_a', 'e2d_b', 23.0, 4 * BEAT, 'portes')], '2D SCREENS IN 16:9', 'title, menus and hub rebuilt to the full width')
    # riders, tenues, planches
    coupes.append(len(segs))
    pose([accelere('riders', 0.35, 3.8, 6 * BEAT, son=True)], 'JICCHI, NICK & KELLY', 'the CPU riders, finally playable', True)
    pose([partage(['c_jicchi', 'c_nick', 'c_kelly'], [1.0, 3.5, 6.0], 6 * BEAT)], 'ALL THREE ON THE SLOPE', 'race as any of them', t_bandeau=0.35)
    pose([accelere('riders', 3.9, 7.55, 6 * BEAT, son=True)], 'BOSS, GRAY & SNOWMAN', 'hidden riders, unlocked from the start', True)
    pose([accelere('tenues_cindy', 0.3, 5.0, 4 * BEAT), accelere('tenues_irin', 0.3, 5.0, 4 * BEAT)], 'HIDDEN OUTFITS', 'Cindy and Irin', True)
    pose([partage(['c_cindy', 'c_irin'], [2.0, 5.0], 4 * BEAT)], 'ON THE SLOPE TOO', 'race in any outfit', t_bandeau=0.35)
    pose([morceau('tenue_boss', 0.3, 4 * BEAT), morceau('c_boss', 2.0, 3 * BEAT)], 'BOSS IN BLACK',
         [('his black outfit, ', (201, 218, 236)), ('FINALLY', ORANGE), (' playable!', (201, 218, 236))], True)
    pose([accelere('planches', 0.4, 2.45, 4 * BEAT)], 'MAX BOARDS', 'every board, maxed out', True)
    # le site (repris de la v5, bandeaux compris), puis le Père Noël et la planche dans le jeu
    coupes.append(len(segs))
    pose([accelere('site_costume', 0.0, 3.28, 8 * BEAT)])
    pose([accelere('site_planche', 0.0, 4.02, 10 * BEAT)])
    pose([accelere('noel_menu', 0.2, 1.7, 3 * BEAT, son=True), accelere('noel_menu', 15.6, 16.7, 2 * BEAT, son=True)],
         'STRAIGHT INTO THE GAME', 'outfit & board from the site', True)
    # 4 sauvegardes, menu F1
    coupes.append(len(segs))
    v, au, d = accelere('saves', 0.4, 5.6, 6 * BEAT)
    pose([(zoom(v, [(-1, 99, (0.5, 0.62, 1.3))]), au, d)], '4 SAVE SLOTS', 'one Competition per rider, real button icons', True)
    menus = []
    for t, d in ((7, 2.5), (6, 1.5), (9, 1.5), (5, 1.5)):
        png = P(f'menu{t}_carte.png'); menu_png(P(f'menu{t}.png'), png, 'F1 MENU: EVERY OPTION, LIVE', 'white: original game · orange: added by the Remix')
        menus.append(image(png, d * BEAT))
    pose(menus)
    # « AND MANY OTHERS! », puis le logo
    coupes.append(len(segs))
    da = 10 * BEAT; i = g.entree('-i', autres_anim(a, P, da)); v = g.lab(); au = g.lab()
    fc.append(f"[{i}:v]fps={FPS},format=yuv420p,setsar=1[{v}]")
    fc.append(f"anullsrc=r=44100:cl=stereo,atrim=0:{da:.3f}[{au}]"); ajoute(v, au, da)
    dl = 12 * BEAT; i = g.entree('-i', logo_final(a, P, dl)); v = g.lab(); au = g.lab()
    fc.append(f"[{i}:v]fps={FPS},format=yuv420p,setsar=1[{v}]")
    fc.append(f"anullsrc=r=44100:cl=stereo,atrim=0:{dl:.3f}[{au}]"); ajoute(v, au, dl)

    # assemblage, musique par-dessus (courte montée au début, fondu de fin), bruitages du jeu dessous
    tot = sum(d for *_, d in segs); debut = [sum(d for *_, d in segs[:k]) for k in range(len(segs))]
    vc, ac = g.lab(), g.lab()
    fc.append(''.join(f'[{v}][{au}]' for v, au, _ in segs) + f"concat=n={len(segs)}:v=1:a=1[{vc}][{ac}]")
    vc = eclair(vc, [debut[k] for k in coupes] + [debut[-1]], 0.45)
    mi = g.entree('-ss', f'{a.depart:.3f}', '-t', f'{tot:.3f}', '-i', a.musique); mus, fin, sfx = g.lab(), g.lab(), g.lab()
    fc.append(f"[{mi}:a]volume=0.9,afade=t=in:st=0:d={2 * BEAT:.3f},afade=t=out:st={tot - 2.2:.3f}:d=2.2[{mus}]")
    fc.append(f"[{ac}]volume=0.45[{sfx}]")
    fc.append(f"[{mus}][{sfx}]amix=inputs=2:normalize=0:duration=first,alimiter=limit=0.95[{fin}]")
    script = P('montage.txt'); open(script, 'w', encoding='utf-8').write(';\n'.join(fc))
    json.dump({'total': tot, 'segments': [round(x, 3) for x in debut], 'coupes': coupes}, open(P('montage.json'), 'w'), indent=1)
    # deux passes à débit visé : la taille tombe juste sous --max-mo (téléphone), la meilleure image pour cette taille
    vk = int(((a.max_mo - 0.6) * 8e6 / tot - 128e3) / 1e3)
    base = [a.ffmpeg, '-y', '-v', 'error'] + g.ins + ['-/filter_complex', script, '-map', f'[{vc}]', '-map', f'[{fin}]', '-t', f'{tot:.3f}',
            '-c:v', 'libx264', '-preset', 'slow', '-b:v', f'{vk}k', '-profile:v', 'high', '-pix_fmt', 'yuv420p', '-r', str(FPS)]
    sh(base + ['-pass', '1', '-passlogfile', P('x264'), '-an', '-f', 'mp4', os.devnull if os.name != 'nt' else 'NUL'], log)
    sh(base + ['-pass', '2', '-passlogfile', P('x264'), '-c:a', 'aac', '-b:a', '128k', '-movflags', '+faststart', a.out], log)
    mo = os.path.getsize(a.out) / 1e6; print(f'  {a.out} : {mo:.1f} Mo, {tot:.1f} s ({vk} kb/s)', flush=True)
    sh([a.ffmpeg, '-y', '-v', 'error', '-ss', f'{a.affiche if a.affiche else debut[coupes[1]] + 4.5 * BEAT:.2f}', '-i', a.out, '-frames:v', '1', '-q:v', '3',
        os.path.splitext(a.out)[0] + '.jpg'], log)

def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--exe', default=os.path.join(os.path.dirname(HERE), 'build', 'cb2native.exe'))
    p.add_argument('--remix', required=True); p.add_argument('--pal', required=True, help='disque européen d’origine du joueur (logo de l’écran titre)')
    p.add_argument('--card', required=True, help='carte tout débloqué, une Compétition sauvée (case 1)'); p.add_argument('--bios', required=True)
    p.add_argument('--ffmpeg', default='ffmpeg'); p.add_argument('--work', required=True); p.add_argument('--out', required=True)
    p.add_argument('--musique', default='', help='piste 10 du disque du joueur en .wav, avec ses 2 s de prégap (44,1 kHz stéréo)')
    p.add_argument('--depart', type=float, default=50.59 - (AGO - P1) / 50 - 12 * 60 / 158.03, help='début de la musique (s) : le GO tombe sur la reprise de la batterie')
    p.add_argument('--noto', default=os.path.join(os.path.dirname(os.path.dirname(HERE)), '..', 'cb2-remix', 'remix', 'fonts', 'NotoSans-BlackItalic.ttf'))
    p.add_argument('--jobs', type=int, default=2); p.add_argument('--seulement', default=''); p.add_argument('--refaire', action='store_true')
    p.add_argument('--monter', action='store_true', help='montage seul (enregistrements déjà faits)')
    p.add_argument('--max-mo', type=float, default=29.5)
    p.add_argument('--affiche', type=float, default=0, help='instant (s) de l’image d’affiche (.jpg)')
    p.add_argument('--site-v5', required=True, help='la vidéo v5 (site/promo/cb2remix_promo.mp4 du commit 1ea2b94) : les plans du site')
    p.add_argument('--costume', required=True, help='costume du Père Noël (.cb2skin.json, exemple du site)')
    a = p.parse_args(); os.makedirs(a.work, exist_ok=True); log = os.path.join(a.work, 'bande_annonce.log')
    if not a.musique: sys.exit('--musique : la piste 10 du disque du joueur, extraite en .wav (44,1 kHz stéréo)')
    if not a.monter:
        preparer_perso(a); carte_saves(a); site_v5(a, log)
        S = [s for s in seqs() if not a.seulement or s['nom'] in a.seulement.split(',')]
        with ThreadPoolExecutor(a.jobs) as ex: list(ex.map(lambda s: enregistrer(a, s, log), S))
    if not a.seulement: monter(a, log)

if __name__ == '__main__':
    main()
