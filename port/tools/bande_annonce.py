"""Bande-annonce du Remix (site/promo/cb2remix_promo.mp4) : UNE descente qui se transforme en direct, puis les menus.

Ouverture : noir, la musique monte en fondu, quatre éclairs de plans (un temps chacun), « COOL BOARDERS 2 / IS BACK »,
puis le READY / GO de la descente, toujours sur la reprise de la batterie.
Partie 1 : la 3e piste du Free Style avec Yaggi, en graphismes d'origine (x1, 4:3, 25 i/s). Juste après le GO, les
nouveautés s'allument une à une pendant la descente et restent allumées (16:9, vues caméra, image HD, 60 i/s, tissus,
HUD, poudreuse, boost) : `--menu-key F:onglet:ligne` (Entrée dans le menu F1 à l'image F, appliqué tout de suite par
hl_apply dans main.c). Une pastille par nouveauté s'empile sur le côté. Montage façon bande-annonce : zooms « punch-in »
(saut, virage avec Carré), un ralenti d'un temps sur le 1er saut, changements de vue caméra calés sur les temps.
Partie 2 : riders cachés, Jicchi / Nick / Kelly puis leur course en écran partagé (chacun sa trajectoire), tenues,
Boss en noir, planches MAX, puis (v5) le site : le costume Père Noël dans l'éditeur de costumes et la planche
« CB 2 Remix » dans l'éditeur de planches (filmés dans un navigateur sans fenêtre, --site), chargés dans le jeu (--perso :
le Père Noël à l'écran WEAR, la planche dans la mosaïque) ; le secret des ours de Bear in the Forest (2e piste du Free
Style) : le Père Noël passe entre les 5 sapins bleus (SECRET TREE n/5, SECRET UNLOCKED), puis le panneau des points de
figure (Rond + L2) ; menu F1, les lettres R.E.M.I.X du Board Park, le carton « AND MANY OTHERS! », puis le logo du jeu et
« REMIX by Soaresden ». Le rider a toujours la planche « CB 2 Remix » (sur toutes les places, perso_tous).
Textes de la vidéo en anglais (bandeaux, pastilles, cartons, logo).
Pilotage : le rider tourne (appuis Gauche / Droite de 12 à 20 images, seuls ou avec Carré tenu : virage serré), trouvés
par un pilote glouton qui essaie chaque appui depuis une sauvegarde rapide et garde celui qui avance le plus le long de
la piste en restant près du milieu (ou d'un biais latéral : un trajet par rider dans les écrans partagés ; au Board
Park, celui qui approche le plus de la lettre R), et saute (X tenu, direction pendant l'élan, rond ou carré en l'air).
Boost : jauge allumée à l'étape BOOST, remplie (0x801F3F4C = 480, remix/boost.py METER), puis R2 tenu.
Musique : une piste audio du disque du joueur (--musique, en .wav ; la piste 10, rock, choisie par le propriétaire),
158 bpm (beat.py) : un temps = 0,3797 s = 18,98 images du jeu à 50 Hz. --depart cale le GO sur la reprise de la
batterie (50,59 s dans la piste), les nouveautés s'allument sur les temps et les coupes de la partie 2 aussi.
Les bruitages du jeu sont mélangés dessous (enregistrés avec --no-cd-audio : pas de musique du jeu).

    python bande_annonce.py --exe ../build/cb2native.exe --remix remix_complet.chd --pal original.chd --card carte.mcd
        --bios scph5502.bin --ffmpeg ffmpeg.exe --musique piste10.wav --costume pere-noel.cb2skin.json --work D:/travail
        --out cb2remix_promo.mp4 [--site http://127.0.0.1:8765/index.html] [--seulement course,riders] [--monter]

Le site est servi en local (python -m http.server 8765 dans site/remix de la branche remix) ; Playwright et Edge
(venv) le filment. La musique : la piste 10 du disque du joueur avec ses 2 s de prégap (le GO tombe à 50,59 s).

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
    # menu F1 (src/menu.c, depuis le 6 décembre 2026) : onglet 5 GAME du Remix (ligne 5 : WIDESCREEN), 6 ÉCRAN (4 :
    # résolution, 6 : images fluides, 8 : sommets précis, 9 : perspective), 7 GRAPHISMES (0 : textes redessinés,
    # 2 : fonds réalistes, 4 : tissus HD, 7 : sensation de vitesse)
    (temps(8), [(5, 5)], 'WIDESCREEN 16:9', 'the whole slope, no black bars', None),
    (temps(14), [], 'CAMERA VIEWS', 'low and far, on Triangle', None),
    (temps(20), [(6, 4)] * 3 + [(6, 8), (6, 9), (7, 2)], 'HD GRAPHICS', 'four times sharper, rock steady', None),
    (temps(26), [(6, 6)], '60 FPS', 'smooth, instead of 25', None),
    (temps(32), [(7, 4)], 'HD FABRIC OUTFITS', 'see every stitch', ZOOM_TISSU),
    (temps(40), [(7, 0)], 'REDRAWN HUD', 'crisp timer, speedometer and text', ZOOM_HUD),
    (temps(48), [(7, 7)], 'POWDER SNOW', 'kicked up by the board', None),
    (temps(56), [], 'BOOST', 'tricks fill it, R2 to blast', None),   # bandeau en haut, retiré avant R2
]
A1 = temps(72)
CAMERA = [temps(14) + 10 + round(3 * TEMPS * i) for i in range(4)]   # Triangle : vues du Remix puis retour à la vue normale
CAMERA2 = [temps(52), 6520, 6528, 6536]               # vue basse sur la poudreuse, puis retour (3 appuis) avant BOOST
R2 = (temps(62), 6840)                                # boost : R2 tenu, jauge pleine (elle se vide en ~4 s)
POKES = [(ETAPES[-1][0], '8005743A', BOOST_ON), (ETAPES[-1][0] + 3, '801F3F4C', '01E0')]   # jauge allumée, puis pleine
SAUT1 = (5700, 5790)                                  # 1er saut (images du jeu, de l'élan à la réception)
RALENTI = 5727                                        # un temps de ralenti (x0,5) à partir de cette image : en l'air
BOOST_HAUT = temps(61.5)                              # le bandeau BOOST s'efface avant R2
ZOOMS = [   # « punch-in » hors des étapes à zoom : (image de début, image de fin, (centre x, y, facteur))
    (SAUT1[0], SAUT1[1], (0.50, 0.58, 1.5)),          # le 1er saut
    (temps(49), temps(52), (0.50, 0.70, 1.6)),        # virage avec Carré dans la poudreuse
]
# appuis de la descente (image de début, image de fin, bouton), trouvés par le pilote glouton (voir l'en-tête) ; il part
# d'une sauvegarde rapide faite au GO, dont les images sont celles d'un démarrage complet : appuis repris tels quels
VIRAGES = [   # 3e piste : la descente de la partie 1 (virages simples ou Carré tenu, deux sauts)
    (5479, 5490, 'LEFT'), (5503, 5522, 'RIGHT'), (5527, 5538, 'RIGHT'), (5527, 5538, 'SQUARE'),
    (5551, 5562, 'RIGHT'), (5551, 5562, 'SQUARE'), (5575, 5586, 'RIGHT'), (5575, 5586, 'SQUARE'),
    (5599, 5618, 'LEFT'), (5623, 5634, 'LEFT'), (5647, 5658, 'LEFT'), (5647, 5658, 'SQUARE'), (5671, 5690, 'LEFT'),
    (5695, 5725, 'CROSS'), (5711, 5725, 'RIGHT'), (5728, 5737, 'CIRCLE'), (5789, 5808, 'LEFT'),
    (5789, 5808, 'SQUARE'), (5813, 5832, 'LEFT'), (5813, 5832, 'SQUARE'), (5837, 5848, 'RIGHT'),
    (5837, 5848, 'SQUARE'), (5861, 5880, 'RIGHT'), (5861, 5880, 'SQUARE'), (5885, 5904, 'LEFT'),
    (5885, 5904, 'SQUARE'), (5909, 5928, 'RIGHT'), (5909, 5928, 'SQUARE'), (5933, 5952, 'RIGHT'),
    (5957, 5968, 'LEFT'), (5957, 5968, 'SQUARE'), (5981, 6000, 'LEFT'), (6005, 6016, 'RIGHT'),
    (6005, 6016, 'SQUARE'), (6029, 6048, 'RIGHT'), (6053, 6064, 'LEFT'), (6053, 6064, 'SQUARE'),
    (6101, 6112, 'RIGHT'), (6101, 6112, 'SQUARE'), (6125, 6136, 'LEFT'), (6149, 6168, 'LEFT'), (6173, 6184, 'RIGHT'),
    (6173, 6184, 'SQUARE'), (6197, 6216, 'LEFT'), (6221, 6232, 'RIGHT'), (6221, 6232, 'SQUARE'),
    (6245, 6281, 'CROSS'), (6284, 6293, 'SQUARE'), (6345, 6364, 'RIGHT'), (6345, 6364, 'SQUARE'),
    (6369, 6380, 'RIGHT'), (6369, 6380, 'SQUARE'), (6393, 6412, 'LEFT'), (6417, 6428, 'RIGHT'),
    (6417, 6428, 'SQUARE'), (6441, 6452, 'RIGHT'), (6465, 6476, 'RIGHT'), (6465, 6476, 'SQUARE'),
    (6489, 6500, 'RIGHT'), (6537, 6556, 'LEFT'), (6561, 6572, 'LEFT'), (6561, 6572, 'SQUARE'), (6585, 6596, 'LEFT'),
    (6585, 6596, 'SQUARE'), (6609, 6620, 'RIGHT'), (6633, 6652, 'RIGHT'), (6657, 6668, 'LEFT'),
    (6657, 6668, 'SQUARE'), (6681, 6692, 'LEFT'), (6681, 6692, 'SQUARE'), (6705, 6716, 'RIGHT'),
    (6729, 6740, 'RIGHT'), (6729, 6740, 'SQUARE'), (6753, 6764, 'RIGHT'), (6753, 6764, 'SQUARE'),
    (6777, 6788, 'RIGHT'), (6777, 6788, 'SQUARE'), (6801, 6820, 'LEFT'), (6825, 6844, 'LEFT'), (6849, 6860, 'RIGHT'),
    (6849, 6860, 'SQUARE'),
]
TRAJETS = {   # écrans partagés (1re piste) : une trajectoire par rider (biais à gauche / à droite, saut à son moment)
    'c_jicchi': [
        (5503, 5522, 'LEFT'), (5503, 5522, 'SQUARE'), (5528, 5539, 'RIGHT'), (5528, 5539, 'SQUARE'),
        (5552, 5563, 'RIGHT'), (5552, 5563, 'SQUARE'), (5576, 5606, 'CROSS'), (5592, 5606, 'RIGHT'),
        (5609, 5618, 'CIRCLE'), (5670, 5689, 'LEFT'), (5670, 5689, 'SQUARE'), (5694, 5713, 'LEFT'),
        (5694, 5713, 'SQUARE'), (5718, 5729, 'LEFT'), (5718, 5729, 'SQUARE'), (5742, 5761, 'LEFT'),
        (5766, 5785, 'LEFT'), (5766, 5785, 'SQUARE'), (5790, 5809, 'RIGHT'), (5790, 5809, 'SQUARE'),
    ],
    'c_nick': [
        (5574, 5593, 'LEFT'), (5599, 5610, 'RIGHT'), (5599, 5610, 'SQUARE'), (5623, 5642, 'RIGHT'),
        (5647, 5666, 'LEFT'), (5647, 5666, 'SQUARE'), (5695, 5725, 'CROSS'), (5728, 5737, 'SQUARE'),
        (5789, 5800, 'LEFT'), (5789, 5800, 'SQUARE'), (5813, 5832, 'LEFT'), (5837, 5848, 'RIGHT'),
        (5837, 5848, 'SQUARE'), (5861, 5872, 'LEFT'),
    ],
    'c_kelly': [
        (5643, 5662, 'RIGHT'), (5643, 5662, 'SQUARE'), (5668, 5687, 'LEFT'), (5668, 5687, 'SQUARE'),
        (5692, 5703, 'LEFT'), (5692, 5703, 'SQUARE'), (5716, 5727, 'LEFT'), (5740, 5751, 'LEFT'),
        (5764, 5775, 'LEFT'), (5788, 5799, 'LEFT'), (5812, 5831, 'LEFT'), (5836, 5866, 'CROSS'),
        (5852, 5866, 'LEFT'), (5869, 5878, 'CIRCLE'),
    ],
    'c_cindy': [
        (5464, 5483, 'RIGHT'), (5464, 5483, 'SQUARE'), (5489, 5508, 'LEFT'), (5489, 5508, 'SQUARE'),
        (5513, 5524, 'RIGHT'), (5513, 5524, 'SQUARE'), (5537, 5567, 'CROSS'), (5553, 5567, 'RIGHT'),
        (5570, 5579, 'SQUARE'), (5631, 5642, 'LEFT'), (5631, 5642, 'SQUARE'), (5655, 5666, 'LEFT'),
        (5655, 5666, 'SQUARE'), (5679, 5690, 'LEFT'), (5679, 5690, 'SQUARE'), (5703, 5714, 'RIGHT'),
        (5727, 5738, 'RIGHT'), (5727, 5738, 'SQUARE'), (5751, 5762, 'RIGHT'),
    ],
    'c_irin': [
        (5534, 5553, 'LEFT'), (5534, 5553, 'SQUARE'), (5559, 5578, 'RIGHT'), (5584, 5595, 'RIGHT'),
        (5584, 5595, 'SQUARE'), (5608, 5619, 'RIGHT'), (5632, 5651, 'RIGHT'), (5656, 5667, 'LEFT'),
        (5680, 5710, 'CROSS'), (5696, 5710, 'LEFT'), (5713, 5722, 'CIRCLE'), (5774, 5785, 'LEFT'),
        (5774, 5785, 'SQUARE'), (5798, 5809, 'RIGHT'), (5822, 5841, 'LEFT'),
    ],
    'c_boss': [
        (5813, 5832, 'LEFT'), (5838, 5849, 'RIGHT'), (5863, 5874, 'RIGHT'), (5887, 5898, 'RIGHT'),
        (5911, 5941, 'CROSS'), (5944, 5953, 'SQUARE'), (6005, 6016, 'LEFT'), (6005, 6016, 'SQUARE'),
        (6029, 6040, 'LEFT'), (6029, 6040, 'SQUARE'), (6053, 6064, 'LEFT'), (6077, 6088, 'RIGHT'),
        (6101, 6120, 'LEFT'),
    ],
}
PARC = [   # Board Park : vers la lettre R (derrière la porte du slalom, section 21)
    (4402, 4421, 'RIGHT'), (4424, 4443, 'RIGHT'), (4446, 4465, 'RIGHT'), (4468, 4487, 'RIGHT'),
    (4490, 4509, 'RIGHT'), (4512, 4531, 'RIGHT'), (4534, 4545, 'RIGHT'), (4556, 4567, 'LEFT'), (4578, 4589, 'LEFT'),
    (4600, 4611, 'RIGHT'), (4622, 4633, 'RIGHT'), (4644, 4655, 'LEFT'), (4666, 4677, 'RIGHT'), (4688, 4699, 'RIGHT'),
    (4710, 4721, 'RIGHT'), (4732, 4751, 'LEFT'), (4754, 4765, 'LEFT'), (4776, 4787, 'RIGHT'), (4798, 4809, 'RIGHT'),
    (4820, 4831, 'RIGHT'), (4842, 4853, 'LEFT'), (4886, 4897, 'LEFT'), (4908, 4919, 'LEFT'),
]

# ------------------------------------------------------------------ v5 : le Père Noël et la planche « CB 2 Remix » du site
# Écran WEAR (le costume choisi est proposé d'emblée : --perso-ini), écran BOARD (Type 1, puis la mosaïque des motifs :
# la planche du site est posée sur FREE STYLE 1, place 0), COURSE (Droite x2 : Bear in the Forest), START.
NOEL_INI = 'costume_yaggi=pere-noel.cb2skin.json'
NOEL_MENU = [(3450, 'CROSS'), (3710, 'CROSS'), (4000, 'CROSS'), (4200, 'DOWN'), (4270, 'RIGHT'), (4340, 'CROSS'), (4450, 'CROSS'),
             (4800, 'CROSS'), (5000, 'LEFT'), (5100, 'CROSS'), (5300, 'RIGHT'), (5500, 'RIGHT'), (5700, 'CROSS'), (6000, 'DOWN'),
             (6100, 'CROSS')]
NOEL_START = 6690                                     # START / READY de la descente du Père Noël
NOEL = 6880 - AGO                                     # même départ que la partie 1, 1 400 images plus tard (position identique)
# Le secret de Bear in the Forest (Remix v111 : sapins bleus, « SECRET TREE n/5 », « SECRET UNLOCKED! ») : les 5 lignes
# d'attribut 55 (255, 256, 257, 258, 351) coupées dans la même descente. Appuis trouvés par une recherche en faisceau
# (3 branches, un appui toutes les 36 images : rien, Gauche / Droite de 10 à 31 images, seuls ou avec Carré) ; chaque
# branche est rejouée depuis un démarrage complet (une partie rechargée d'une sauvegarde rapide diverge à la longue) :
# avancer le long des sections du parcours (*0x800A3D78, 56 octets, x / z à +0 / +8) et, avant chaque ligne, se
# rapprocher du segment (sommets x / z de la table de FREE.BIN) ; compte des lignes au rider (*0x800A3DA0) +2124.
SECRET = [(6880, 6890, 'LEFT'), (6916, 6932, 'RIGHT'), (6916, 6932, 'SQUARE'), (6952, 6962, 'RIGHT'),
    (6988, 7019, 'RIGHT'), (7024, 7052, 'LEFT'), (7024, 7052, 'SQUARE'), (7060, 7091, 'RIGHT'),
    (7096, 7112, 'LEFT'), (7096, 7112, 'SQUARE'), (7132, 7152, 'LEFT'), (7204, 7220, 'RIGHT'),
    (7204, 7220, 'SQUARE'), (7240, 7271, 'RIGHT'), (7276, 7296, 'RIGHT'), (7312, 7332, 'LEFT'),
    (7348, 7364, 'RIGHT'), (7348, 7364, 'SQUARE'), (7384, 7412, 'LEFT'), (7384, 7412, 'SQUARE'),
    (7420, 7436, 'LEFT'), (7420, 7436, 'SQUARE'), (7564, 7580, 'RIGHT'), (7564, 7580, 'SQUARE'),
    (7600, 7610, 'LEFT'), (7636, 7667, 'RIGHT'), (7672, 7688, 'LEFT'), (7672, 7688, 'SQUARE'),
    (7708, 7739, 'LEFT'), (7744, 7754, 'LEFT'), (7780, 7800, 'LEFT'), (7816, 7847, 'LEFT'), (7852, 7868, 'RIGHT'),
    (7852, 7868, 'SQUARE'), (7888, 7904, 'RIGHT'), (7888, 7904, 'SQUARE'), (7924, 7940, 'LEFT'),
    (7924, 7940, 'SQUARE'), (7960, 7976, 'RIGHT'), (7960, 7976, 'SQUARE'), (7996, 8006, 'LEFT'),
    (8032, 8048, 'RIGHT'), (8032, 8048, 'SQUARE'), (8104, 8120, 'LEFT'), (8104, 8120, 'SQUARE'),
    (8140, 8156, 'LEFT'), (8140, 8156, 'SQUARE'), (8176, 8196, 'RIGHT'), (8212, 8232, 'RIGHT'),
    (8248, 8279, 'RIGHT'), (8284, 8300, 'LEFT'), (8284, 8300, 'SQUARE'), (8320, 8340, 'RIGHT'),
    (8356, 8366, 'RIGHT'), (8392, 8423, 'RIGHT'), (8428, 8444, 'LEFT'), (8428, 8444, 'SQUARE'),
    (8464, 8484, 'LEFT'), (8500, 8520, 'RIGHT'), (8536, 8567, 'LEFT'), (8572, 8592, 'LEFT'), (8608, 8639, 'RIGHT'),
    (8644, 8654, 'LEFT'), (8680, 8696, 'LEFT'), (8680, 8696, 'SQUARE'), (8716, 8736, 'LEFT'), (8752, 8768, 'LEFT'),
    (8752, 8768, 'SQUARE'), (8788, 8808, 'LEFT'), (8824, 8855, 'LEFT'), (8860, 8891, 'LEFT'),
    (8896, 8924, 'RIGHT'), (8896, 8924, 'SQUARE'), (8932, 8960, 'RIGHT'), (8932, 8960, 'SQUARE'),
    (8968, 8999, 'LEFT'), (9004, 9035, 'LEFT'), (9040, 9056, 'RIGHT'), (9040, 9056, 'SQUARE'),
    (9076, 9096, 'RIGHT'), (9112, 9143, 'LEFT'), (9148, 9179, 'LEFT'), (9184, 9215, 'LEFT'), (9220, 9240, 'RIGHT'),
    (9256, 9272, 'RIGHT'), (9256, 9272, 'SQUARE'), (9292, 9312, 'LEFT'), (9364, 9395, 'LEFT'),
    (9400, 9428, 'RIGHT'), (9400, 9428, 'SQUARE'), (9436, 9452, 'LEFT'), (9436, 9452, 'SQUARE'),
    (9472, 9492, 'LEFT'), (9508, 9518, 'RIGHT'), (9544, 9564, 'LEFT'), (9580, 9596, 'LEFT'),
    (9580, 9596, 'SQUARE'), (9616, 9632, 'LEFT'), (9616, 9632, 'SQUARE'), (9652, 9662, 'RIGHT'),
    (9688, 9708, 'LEFT'), (9724, 9755, 'LEFT'), (9760, 9776, 'LEFT'), (9760, 9776, 'SQUARE'), (9797, 9825, 'LEFT'),
    (9797, 9825, 'SQUARE'), (9833, 9861, 'LEFT'), (9833, 9861, 'SQUARE'), (9869, 9885, 'LEFT'),
    (9869, 9885, 'SQUARE'), (9941, 9972, 'LEFT'), (9977, 10008, 'LEFT'), (10013, 10044, 'LEFT'),
    (10049, 10077, 'LEFT'), (10049, 10077, 'SQUARE'), (10085, 10116, 'RIGHT'), (10157, 10167, 'RIGHT'),
    (10193, 10203, 'RIGHT'), (10229, 10260, 'RIGHT'), (10301, 10317, 'RIGHT'), (10301, 10317, 'SQUARE'),
    (10337, 10353, 'RIGHT'), (10337, 10353, 'SQUARE'), (10373, 10389, 'RIGHT'), (10373, 10389, 'SQUARE'),
    (10409, 10440, 'LEFT'), (10445, 10461, 'RIGHT'), (10445, 10461, 'SQUARE'), (10481, 10501, 'RIGHT'),
    (10553, 10569, 'LEFT'), (10553, 10569, 'SQUARE'), (10589, 10605, 'LEFT'), (10589, 10605, 'SQUARE'),
    (10625, 10656, 'LEFT'), (10661, 10681, 'LEFT'), (10697, 10713, 'RIGHT'), (10697, 10713, 'SQUARE'),
    (10733, 10753, 'LEFT'), (10769, 10785, 'LEFT'), (10769, 10785, 'SQUARE'), (10805, 10821, 'RIGHT'),
    (10805, 10821, 'SQUARE'), (10841, 10869, 'LEFT'), (10841, 10869, 'SQUARE'), (10877, 10897, 'LEFT'),
    (10913, 10929, 'RIGHT'), (10913, 10929, 'SQUARE'), (10949, 10965, 'RIGHT'), (10949, 10965, 'SQUARE'),
    (10985, 11001, 'RIGHT'), (10985, 11001, 'SQUARE'), (11021, 11052, 'LEFT'), (11057, 11085, 'RIGHT'),
    (11057, 11085, 'SQUARE'), (11093, 11113, 'LEFT'), (11129, 11145, 'LEFT'), (11129, 11145, 'SQUARE'),
    (11165, 11175, 'LEFT'), (11201, 11221, 'LEFT'), (11237, 11257, 'RIGHT'), (11273, 11293, 'RIGHT'),
    (11309, 11319, 'LEFT'), (11345, 11365, 'LEFT'), (11381, 11391, 'LEFT'), (11417, 11433, 'RIGHT'),
    (11417, 11433, 'SQUARE'), (11453, 11473, 'LEFT'), (11489, 11509, 'LEFT'), (11525, 11535, 'LEFT'),
    (11561, 11581, 'LEFT'), (11669, 11689, 'RIGHT'), (11741, 11757, 'RIGHT'), (11741, 11757, 'SQUARE'),
    (11777, 11793, 'LEFT'), (11777, 11793, 'SQUARE'), (11813, 11833, 'LEFT'), (11849, 11865, 'LEFT'),
    (11849, 11865, 'SQUARE'), (11885, 11916, 'RIGHT'), (11921, 11937, 'RIGHT'), (11921, 11937, 'SQUARE'),
    (11957, 11988, 'LEFT'), (11993, 12009, 'RIGHT'), (11993, 12009, 'SQUARE'), (12029, 12045, 'RIGHT'),
    (12029, 12045, 'SQUARE'), (12065, 12096, 'LEFT'), (12101, 12132, 'LEFT'), (12137, 12153, 'LEFT'),
    (12137, 12153, 'SQUARE'), (12173, 12189, 'LEFT'), (12173, 12189, 'SQUARE'), (12209, 12225, 'LEFT'),
    (12209, 12225, 'SQUARE'), (12245, 12265, 'RIGHT'), (12281, 12301, 'RIGHT'), (12353, 12369, 'RIGHT'),
    (12353, 12369, 'SQUARE'), (12389, 12405, 'RIGHT'), (12389, 12405, 'SQUARE'), (12425, 12445, 'RIGHT'),
    (12461, 12481, 'RIGHT'), (12497, 12513, 'LEFT'), (12497, 12513, 'SQUARE'), (12533, 12549, 'LEFT'),
    (12533, 12549, 'SQUARE'), (12569, 12585, 'LEFT'), (12569, 12585, 'SQUARE'), (12641, 12672, 'LEFT'),
    (12677, 12705, 'RIGHT'), (12677, 12705, 'SQUARE'), (12713, 12729, 'RIGHT'), (12713, 12729, 'SQUARE'),
    (12749, 12765, 'RIGHT'), (12749, 12765, 'SQUARE'), (12785, 12805, 'LEFT'), (12821, 12837, 'RIGHT'),
    (12821, 12837, 'SQUARE'), (12857, 12877, 'LEFT'), (12893, 12909, 'LEFT'), (12893, 12909, 'SQUARE'),
    (12929, 12960, 'RIGHT'), (12965, 12985, 'RIGHT'), (13073, 13093, 'RIGHT'), (13217, 13233, 'RIGHT'),
    (13217, 13233, 'SQUARE'), (13253, 13284, 'LEFT')]
LIGNES = {255: 7418, 256: 9928, 257: 10959, 258: 12521, 351: 13287}   # image du jeu où chaque ligne est coupée (compte du secret)
NOEL_FIN = 24                                         # le plan de la ligne 255 s'arrête 0,5 s après, image figée (le rider tombe ensuite)
SECRET_BIT = '087F'                                   # 0x80057440 : masque des riders de la carte (0x7F) + bit 11 (secret)
NOEL_COUPES = [(0.2, 1.7, 1), (15.6, 16.7, 1)]         # noel_menu (s) : le Père Noël à l'écran WEAR, la planche dans la mosaïque
LIGNES_PLANS = {256: (-0.1, 3), 257: (-0.9, 4), 258: (-0.9, 4)}   # plans des sapins 2 à 4 : début (s, avant la coupe), durée (temps)
POINTS = [(5810 + NOEL, 5910 + NOEL, 'CIRCLE'), (5815 + NOEL, 5910 + NOEL, 'L2')]   # Rond + L2 : les notes de la dernière figure

def seq_course():
    p = MENU + HUB3 + [(f, 'TRIANGLE') for f in CAMERA + CAMERA2] + [(R2[0], R2[1], 'R2')] + VIRAGES
    keys = [(f, t, l) for f, ks, *_ in ETAPES for t, l in ks]
    pk = ['--poke', f'2100:8005743A:{BOOST_OFF}'] + [x for f, a_, v in POKES for x in ('--poke', f'{f}:{a_}:{v}')]
    return dict(nom='course', press=p, keys=keys, debut=A0, fin=A1, opts=ORIG + NARROW + pk)

BP = [(2200, 'START'), (2400, 'START'), (2550, 'DOWN'), (2600, 'DOWN'), (2650, 'DOWN'), (2700, 'DOWN'), (2750, 'CROSS'),
      (3600, 'DOWN'), (3700, 'DOWN'), (3800, 'CROSS')]  # Board Park, Yaggi
PARC_R = 4928                                         # la lettre R est prise (image du jeu)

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
        p, go = course(r, w)                          # chacun sa trajectoire (TRAJETS, à partir de son GO réel : go + 10)
        S.append(dict(nom=nom, press=[(f, b) for f, b in MENU] + p + TRAJETS[nom], debut=go + 60, fin=go + 360, opts=FULL + WIDE,
                      ecran=go + 300 if nom == 'c_boss' else None))
    p = [(f, b) for f, b in MENU] + [(3450, 'RIGHT'), (3520, 'DOWN'), (3600, 'CROSS')] + [(3700 + 20 * i, 'DOWN') for i in range(12)]
    S.append(dict(nom='planches', press=p, debut=3660, fin=3960, opts=FULL + NARROW, perso='un'))
    S.append(dict(nom='parc', press=BP + PARC, debut=PARC_R - 260, fin=PARC_R + 80, opts=FULL + WIDE))
    # v5 : le Père Noël (costume du site) choisi à l'écran WEAR, la planche du site dans la mosaïque de l'écran BOARD
    S.append(dict(nom='noel_menu', press=MENU + NOEL_MENU[:8], debut=3740, fin=4830, opts=FULL + NARROW, perso='un', ini=[NOEL_INI]))
    # la descente du secret, en morceaux (un enregistrement entier ferait ~20 Go d'images brutes)
    p = MENU + NOEL_MENU + SECRET
    if LIGNES:
        S.append(dict(nom='noel', press=p, debut=NOEL_START, fin=LIGNES[255] + NOEL_FIN, opts=FULL + WIDE, perso='un', ini=[NOEL_INI]))
        for n, (av, ap) in ((256, (110, 90)), (257, (110, 90)), (258, (110, 90)), (351, (150, 330))):
            if n in LIGNES: S.append(dict(nom=f'ligne{n}', press=p, debut=LIGNES[n] - av, fin=LIGNES[n] + ap, opts=FULL + WIDE, perso='un', ini=[NOEL_INI]))
    # le secret débloqué (bit 11 de 0x80057440 posé au hub) : premier saut de la partie 1, puis Rond + L2 tenus
    p = MENU + NOEL_MENU + [(a + NOEL, b + NOEL, k) for a, b, k in VIRAGES if a <= SAUT1[0] + 33] + POINTS
    S.append(dict(nom='points', press=p, debut=SAUT1[0] + NOEL - 20, fin=POINTS[0][1] + 10, opts=FULL + WIDE, perso='un', ini=[NOEL_INI],
                  pokes=[(3400, '80057440', SECRET_BIT)]))
    return S

# ------------------------------------------------------------------ le site : éditeurs de costumes et de planches (v5)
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

CURSEUR = """(() => { const c = document.createElement('div');
  c.style.cssText = 'position:fixed;left:0;top:0;width:26px;height:26px;z-index:2147483647;pointer-events:none;transform:translate(-3px,-2px)';
  c.innerHTML = '<svg width="26" height="26" viewBox="0 0 26 26"><path d="M3 2 L3 21 L8 16.5 L11.5 24 L15 22.5 L11.6 15 L18.5 15 Z" fill="#fff" stroke="#111" stroke-width="1.6" stroke-linejoin="round"/></svg>';
  const r = document.createElement('div');
  r.style.cssText = 'position:fixed;width:44px;height:44px;border-radius:50%;border:3px solid #ff7a1a;z-index:2147483646;pointer-events:none;opacity:0;transform:translate(-22px,-22px) scale(.4)';
  const add = () => { document.body.appendChild(c); document.body.appendChild(r); };
  if (document.body) add(); else addEventListener('DOMContentLoaded', add);
  addEventListener('mousemove', e => { c.style.left = e.clientX + 'px'; c.style.top = e.clientY + 'px'; }, true);
  addEventListener('mousedown', e => { r.style.transition = 'none'; r.style.left = e.clientX + 'px'; r.style.top = e.clientY + 'px'; r.style.opacity = 1; r.style.transform = 'translate(-22px,-22px) scale(.4)';
    requestAnimationFrame(() => { r.style.transition = 'opacity .45s, transform .45s'; r.style.opacity = 0; r.style.transform = 'translate(-22px,-22px) scale(1.2)'; }); }, true);
})();"""

def filmer_site(a, log):
    """filme le site du Remix servi en local (--site, dossier site/remix de la branche remix) dans un navigateur sans
    fenêtre (Playwright + Edge, images du « screencast » CDP) : l'éditeur de costumes (exemple Père Noël, une retouche,
    « For the PC game »), puis l'éditeur de planches (couleurs, les deux faces en image, nom « CB 2 Remix », place
    FREE STYLE 1, « For the PC game ») ; -> site.mkv (60 i/s), site_marques.json (secondes) et la planche téléchargée"""
    import base64, json, time
    out, mq = os.path.join(a.work, 'site.mkv'), os.path.join(a.work, 'site_marques.json')
    if os.path.exists(out) and os.path.exists(mq) and not a.refaire: return
    from playwright.sync_api import sync_playwright
    d = os.path.join(a.work, 'raw_site'); shutil.rmtree(d, True); os.makedirs(d)
    haut, bas = images_planche(a.work); images, marques = [], {}
    with sync_playwright() as p:
        b = p.chromium.launch(channel='msedge', headless=True)
        ctx = b.new_context(viewport={'width': W, 'height': H}, accept_downloads=True); ctx.add_init_script(CURSEUR)
        pg = ctx.new_page(); cdp = ctx.new_cdp_session(pg)
        def image(ev):
            open(os.path.join(d, f'f{len(images):05d}.jpg'), 'wb').write(base64.b64decode(ev['data'])); images.append(ev['metadata']['timestamp'])
            try: cdp.send('Page.screencastFrameAck', {'sessionId': ev['sessionId']})
            except Exception: pass
        cdp.on('Page.screencastFrame', image)
        pos = [640, 400]; wait = pg.wait_for_timeout
        def move(x, y, dur=0.5):                      # trajet adouci de la souris
            n = max(2, int(dur * 40)); x0, y0 = pos
            for i in range(1, n + 1):
                u = i / n; u = u * u * (3 - 2 * u); pg.mouse.move(x0 + (x - x0) * u, y0 + (y - y0) * u); wait(1000 * dur / n)
            pos[:] = [x, y]
        def clicxy(x, y, dur=0.5, apres=400): move(x, y, dur); pg.mouse.down(); wait(70); pg.mouse.up(); wait(apres)
        def clic(loc, dur=0.5, apres=400):
            if isinstance(loc, str): loc = pg.locator(loc).first
            bb = loc.bounding_box(); clicxy(bb['x'] + bb['width'] / 2, bb['y'] + bb['height'] / 2, dur, apres)
        def marque(nom): marques[nom] = images[-1] if images else 0
        def carte(q, texte): return pg.locator(f'{q} .cards > *:visible', has_text=texte)
        pg.goto(a.site); wait(1200); pg.get_by_role('button', name='EN', exact=True).click(); wait(400)
        cdp.send('Page.startScreencast', {'format': 'jpeg', 'quality': 92, 'maxWidth': W, 'maxHeight': H, 'everyNthFrame': 1})
        pg.mouse.move(*pos); wait(700); marque('debut')
        clic(pg.get_by_role('button', name='COSTUME EDITOR').first, 0.7, 900)
        with pg.expect_file_chooser() as fc: clic('#cQ .cards > *:nth-child(2)', 0.6, 100)   # « My game disc »
        fc.value.set_files(a.pal)
        for _ in range(120):
            if pg.locator('#cWS').is_visible(): break
            if carte('#cQ', 'Go on with this disc').count(): clic(carte('#cQ', 'Go on with this disc').first, 0.6, 1500)
            wait(500)
        wait(1500); marque('cos_atelier')
        clic('#tools [data-tool=fill]', 0.6, 300); clic('#swatches > *:nth-child(5)', 0.5, 300)   # seau, rouge
        bb = pg.locator('#tex').bounding_box(); T = lambda x, y: (bb['x'] + x * bb['width'] / 384, bb['y'] + y * bb['height'] / 768)
        for x, y in ((40, 100), (200, 40), (300, 170), (120, 60), (230, 190)): clicxy(*T(x, y), 0.45, 500)
        wait(800); marque('cos_rouge')
        clic(pg.get_by_text('Start from an example'), 0.7, 1200)
        clic(carte('#cQ', 'Père Noël'), 0.7, 2500); marque('cos_noel')
        clic('#rotF', 0.6, 2200); wait(1500)
        clic('#swatches > *:nth-child(2)', 0.5, 300); bb = pg.locator('#tex').bounding_box()
        clicxy(*T(60, 260), 0.5, 700); wait(1200)            # une retouche : sans elle la tenue n'est pas « modifiée »
        clic('#cDone', 0.7, 1500); marque('cos_fini')
        clic(carte('#cQ', 'For the PC game'), 0.7, 900); wait(600)
        with pg.expect_download() as dl: clic(pg.get_by_role('button', name='Save', exact=True).last, 0.6, 1500)
        dl.value.save_as(os.path.join(a.work, 'site_costume.cb2skin.json')); marque('cos_pc'); wait(1500)
        clic(pg.get_by_role('button', name='BOARD EDITOR').first, 0.8, 1200); marque('brd_clic')
        for _ in range(60):
            if pg.locator('#bWS').is_visible(): break
            for t in ('Go on with this disc', 'New board'):
                if carte('#bQ', t).count(): clic(carte('#bQ', t).first, 0.6, 1500); break
            else: wait(500)
        wait(800); marque('brd_atelier')
        clic('#btools [data-tool=fill]', 0.6, 300); clic('#bSw > *:nth-child(10)', 0.5, 300)
        clic(pg.locator('#faces .face[data-face="0"] canvas'), 0.6, 900)
        clic('#bSw > *:nth-child(6)', 0.5, 300); clic(pg.locator('#faces .face[data-face="1"] canvas'), 0.6, 900); marque('brd_couleurs')
        for k, img in ((0, haut), (1, bas)):
            with pg.expect_file_chooser() as fc: clic(pg.locator(f'#faces .face[data-face="{k}"] .fhead label'), 0.7, 200)
            fc.value.set_files(img); wait(1200)
            if pg.locator('#bCover').is_visible(): clic('#bCover', 0.5, 700)        # « Fill the face »
            if pg.locator('#bPlaceOk').is_visible(): clic('#bPlaceOk', 0.5, 1200)
            marque(f'brd_image{k}')
        wait(1500); clic('#bDone', 0.7, 1500); marque('brd_fini')
        clic('#bName', 0.6, 200); pg.keyboard.type('CB 2 Remix', delay=110); wait(500)
        pg.select_option('#bSlot', label='FREE STYLE 1'); wait(800)
        with pg.expect_download() as dl: clic(carte('#bQ', 'For the PC game'), 0.7, 1500)
        dl.value.save_as(os.path.join(a.work, 'site_planche.cb2board.png')); marque('brd_pc'); wait(1500)
        cdp.send('Page.stopScreencast'); marque('fin'); b.close()
    t0 = images[0]; liste = os.path.join(d, 'images.txt')
    with open(liste, 'w') as f:                       # images à intervalles irréguliers -> durées du démultiplexeur concat
        for k, t in enumerate(images):
            f.write(f"file 'f{k:05d}.jpg'\nduration {(images[k + 1] if k + 1 < len(images) else t + 0.1) - t:.4f}\n")
    sh([a.ffmpeg, '-y', '-v', 'error', '-f', 'concat', '-safe', '0', '-i', liste, '-vf', f'fps={FPS},format=yuv420p', '-c:v', 'libx264',
        '-preset', 'fast', '-crf', '12', out], log)
    json.dump({k: v - t0 for k, v in marques.items()}, open(mq, 'w'), indent=1)
    shutil.rmtree(d, True); print('  enregistré : site', flush=True)

def preparer_perso(a):
    """dossiers --perso du jeu : le costume (--costume) et la planche « CB 2 Remix » (--planche, sinon celle téléchargée
    du site) ; perso_un : la planche à sa place (FREE STYLE 1, celle de Yaggi) ; perso_tous : la même sur les 21 places
    (le rider garde la planche CB 2 Remix dans toutes les séquences)"""
    from PIL import PngImagePlugin
    planche = a.planche or os.path.join(a.work, 'site_planche.cb2board.png')
    for nom in ('perso_un', 'perso_tous'):
        for sd in ('customcostumes', 'customboards'):
            q = os.path.join(a.work, nom, sd); shutil.rmtree(q, True); os.makedirs(q)
        shutil.copy(a.costume, os.path.join(a.work, nom, 'customcostumes', NOEL_INI.split('=')[1]))
    shutil.copy(planche, os.path.join(a.work, 'perso_un', 'customboards', 'cb2remix.cb2board.png'))
    im = Image.open(planche); im.load()
    for k in range(21):
        info = PngImagePlugin.PngInfo()
        for c, v in im.text.items(): info.add_text(c, str(k) if c == 'cb2slot' else v)
        im.save(os.path.join(a.work, 'perso_tous', 'customboards', f'cb2remix_{k:02d}.cb2board.png'), pnginfo=info)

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
    for f, ad, v in s.get('pokes', []): cmd += ['--poke', f'{f}:{ad}:{v}']
    if s.get('disque') != 'pal':                      # la planche « CB 2 Remix » du site partout (et le costume du site)
        cmd += ['--perso', os.path.join(a.work, 'perso_un' if s.get('perso') == 'un' else 'perso_tous')]
        for l in s.get('ini', []): cmd += ['--perso-ini', l]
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

def pastilles(path, faites, titre=None, sous=None, haut=False):
    """à gauche, la pile des nouveautés déjà allumées ; en bas (ou en haut), le titre de celle qui vient de s'allumer"""
    im = Image.new('RGBA', (W, H), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    fp = F('ArchivoBlack-Regular.ttf', 16); y = 360              # sous le HUD du jeu et sous la jauge du boost
    for t in faites:
        tw = d.textlength(t, font=fp)
        d.rounded_rectangle((14, y, 14 + tw + 40, y + 28), 14, fill=(10, 22, 38, 210))
        d.ellipse((22, y + 7, 36, y + 21), fill=(255, 122, 26))
        d.text((44, y + 3), t, font=fp, fill=(244, 251, 255)); y += 32
    if titre: bandeau(d, titre, sous, haut)
    im.save(path)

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

def menu_png(src, path):
    im = promo.fond(W, H).convert('RGBA'); m = Image.open(src).convert('RGBA')
    m.thumbnail((W - 160, H - 190)); im.alpha_composite(m, ((W - m.width) // 2, 40))
    d = ImageDraw.Draw(im); bandeau(d, 'TWEAK IT LIVE', 'F1 menu: change everything live'); im.save(path)

def intro_png(path, ligne1, ligne2=None):
    """ouverture : « COOL BOARDERS 2 » puis « IS BACK » (orange), au centre, sur fond transparent"""
    im = Image.new('RGBA', (W, H), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    f1, f2 = F('ArchivoBlack-Regular.ttf', 78), F('ArchivoBlack-Regular.ttf', 120)
    promo.texte_ombre(d, (W / 2, 300), ligne1, f1, (244, 251, 255), sw=4, anchor='mm')
    if ligne2: promo.texte_ombre(d, (W / 2, 430), ligne2, f2, ORANGE, sw=5, anchor='mm')
    im.save(path)

AUTRES = [   # ce que la vidéo ne montre pas (mods du Remix, options du portage)
    'Announcer subtitles', 'km/h or mph speedometer', 'Rival radar', 'JUMP AT MAX', 'Real PlayStation buttons, in colour',
    'Quick rider select', 'Endings for Boss, Gray & Snowman', '16:9 menus and 2D screens',
    'PROGRESS page', 'Air control & Boarder Cross ramming', 'Hard + Mirror together',
    'Big Air Master coach', 'Batocera patcher', 'PC version', '...']

def autres_anim(a, P, dl):
    """carton « AND MANY OTHERS! » : les lignes tombent sur les temps (deux par temps, deux colonnes), puis la ligne finale"""
    f0, f1, f3 = F('ArchivoBlack-Regular.ttf', 64), F('ArchivoBlack-Regular.ttf', 25), F('ArchivoBlack-Regular.ttf', 40)
    bg = promo.fond(W, H).convert('RGBA'); n = int(dl * FPS); out = P('autres.mkv')
    ff = subprocess.Popen([a.ffmpeg, '-y', '-v', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{W}x{H}', '-r', str(FPS), '-i', '-',
                           '-c:v', 'libx264', '-preset', 'fast', '-crf', '12', '-pix_fmt', 'yuv420p', out], stdin=subprocess.PIPE)
    moit = (len(AUTRES) + 1) // 2
    pos = [(130 + 560 * (i // moit), 190 + 52 * (i % moit)) for i in range(len(AUTRES))]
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

INTRO = 12 * BEAT                                     # ouverture : noir, éclairs, « COOL BOARDERS 2 IS BACK »
ECLAIRS = [('course', (6700 - A0) / 50), ('c_boss', 2.2), ('parc', 4.0), ('course', (5745 - A0) / 50)]   # un temps chacun

def monter(a, log):
    w = a.work; P = lambda n: os.path.join(w, n)
    g = Graphe(); fc = g.fc
    def clip(nom, t0, dur, crop=None, gel=0):
        """morceau d'un enregistrement (t0 en s depuis le début), -> étiquette vidéo 1280x720 et étiquette son ;
        gel : les dernières secondes sont la dernière image figée (le son se tait)"""
        i = g.entree('-i', P(nom + '.mkv')); v, au = g.lab(), g.lab(); t1 = t0 + dur - gel
        cr = f",crop={crop[0]}:{H}:{crop[1]}:0" if crop else ''
        tp = f",tpad=stop_mode=clone:stop_duration={gel:.3f}" if gel else ''
        fc.append(f"[{i}:v]trim={t0:.3f}:{t1:.3f},setpts=PTS-STARTPTS{cr},fps={FPS}{tp},trim=0:{dur:.3f},format=yuv420p,setsar=1[{v}]")
        fc.append(f"[{i}:a]atrim={t0:.3f}:{t1:.3f},asetpts=PTS-STARTPTS,apad,atrim=0:{dur:.3f}[{au}]")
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
        fc.append(''.join(f'[{x}][{y}]' for x, y in parts) + f"concat=n={len(parts)}:v=1:a=1[{v}][{au}]"); return v, au
    segs = []                                         # (vidéo, son, durée)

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
    v = eclair(v, [8 * BEAT], 0.5); segs.append((v, au, INTRO))

    # partie 1 : la descente (temps du jeu ; le ralenti est inséré à la fin, il décale tout d'un temps exactement)
    dur = (A1 - A0) / 50; T = lambda f: (f - A0) / 50
    v, au = clip('course', 0, dur)
    fen = [(T(f), T(ETAPES[k + 1][0] if k + 1 < len(ETAPES) else A1), z) for k, (f, _, _, _, z) in enumerate(ETAPES) if z]
    v = zoom(v, sorted(fen + [(T(f0), T(f1), z) for f0, f1, z in ZOOMS]))
    faites, ts = [], []
    for k, (f, _, titre, sous, _) in enumerate(ETAPES):
        t = T(f); tf = T(ETAPES[k + 1][0]) if k + 1 < len(ETAPES) else dur
        dernier = k == len(ETAPES) - 1
        png = P(f'etape_{k}.png'); pastilles(png, faites, titre, sous, haut=dernier)
        v = calque(v, png, t, (T(BOOST_HAUT) if dernier else tf) - 0.02, 0.15)
        faites.append(titre); ts.append(t)
    png = P('etape_fin.png'); pastilles(png, faites); v = calque(v, png, T(BOOST_HAUT), dur + 1, 0.2)
    v = eclair(v, ts + [T(CAMERA2[0]), T(CAMERA2[1])])
    tr = T(RALENTI); parts = []
    vs, aus = [g.lab() for _ in range(3)], [g.lab() for _ in range(3)]
    fc.append(f"[{v}]split=3" + ''.join(f'[{x}]' for x in vs)); fc.append(f"[{au}]asplit=3" + ''.join(f'[{x}]' for x in aus))
    for (t0, t1, k), x, y in zip(((0, tr, 1), (tr, tr + BEAT, 2), (tr + BEAT, dur, 1)), vs, aus):
        o, oa = g.lab(), g.lab(); parts.append((o, oa))
        fc.append(f"[{x}]trim={t0:.3f}:{t1:.3f},setpts={k}*(PTS-STARTPTS)" + (f",minterpolate=fps={FPS}:mi_mode=blend" if k > 1 else '') + f"[{o}]")
        fc.append(f"[{y}]atrim={t0:.3f}:{t1:.3f},asetpts=PTS-STARTPTS" + (",atempo=0.5" if k > 1 else '') + f"[{oa}]")
    v, au = colle(parts); segs.append((v, au, dur + BEAT))

    # partie 2 : les menus et les riders
    def morceau(nom, t0, d, titre=None, sous=None, haut=False, fen=None, gel=0):
        v, au = clip(nom, t0, d, gel=gel)
        if fen: v = zoom(v, fen)
        if titre: png = P(f'b_{nom}_{int(t0 * 10)}.png'); bandeau_png(png, titre, sous, haut); v = calque(v, png, 0.1, d)
        segs.append((v, au, d))
    def partage(noms, t0, d, titre, sous):
        """écran partagé : les colonnes arrivent en glissant (de haut, de bas, en alternance)"""
        n = len(noms); cw = W // n; aus = []
        o = g.lab(); fc.append(f"color=c=black:s={W}x{H}:r={FPS}:d={d:.3f},format=yuv420p,setsar=1[{o}]")
        for j, nom in enumerate(noms):
            v, au = clip(nom, t0, d, crop=(cw, (W - cw) // 2)); aus.append(au); o2 = g.lab()
            t1 = 0.06 * j; sg = -1 if j % 2 == 0 else 1
            fc.append(f"[{o}][{v}]overlay=x={j * cw}:y='if(lt(t,{t1 + 0.3:.3f}),{sg}*{H}*pow(1-max(0,t-{t1:.3f})/0.3,2),0)':shortest=1[{o2}]"); o = o2
        oa = g.lab()
        fc.append(''.join(f'[{x}]' for x in aus) + f"amix=inputs={n}:normalize=0,volume={1 / n:.2f}[{oa}]")
        png = P(f'b_partage_{n}.png'); bandeau_png(png, titre, sous); o = calque(o, png, 0.35, d)
        segs.append((o, oa, d))
    def suite(nom, coupes, d, titre=None, sous=None, haut=True, son=True):
        """plusieurs passages d'un enregistrement, chacun accéléré (t0, t1, vitesse), recollés et mis à la durée d"""
        nat = sum((t1 - t0) / k for t0, t1, k in coupes); r = nat / d; parts = []
        i = g.entree('-i', P(nom + '.mkv')); vs, aus = [g.lab() for _ in coupes], [g.lab() for _ in coupes]
        fc.append(f"[{i}:v]split={len(coupes)}" + ''.join(f'[{x}]' for x in vs))
        if son: fc.append(f"[{i}:a]asplit={len(coupes)}" + ''.join(f'[{x}]' for x in aus))
        for (t0, t1, k), x, y in zip(coupes, vs, aus):
            o, oa = g.lab(), g.lab(); f = 1 / (k * r); parts.append((o, oa))
            fc.append(f"[{x}]trim={t0:.3f}:{t1:.3f},setpts={f:.5f}*(PTS-STARTPTS),fps={FPS},format=yuv420p,setsar=1[{o}]")
            if not son: fc.append(f"anullsrc=r=44100:cl=stereo,atrim=0:{(t1 - t0) / (k * r):.3f}[{oa}]"); continue
            fc.append(f"[{y}]atrim={t0:.3f}:{t1:.3f},asetpts=PTS-STARTPTS" + (f",atempo={min(4, k * r):.4f}" if abs(k * r - 1) > 0.01 else '')
                      + (f",volume=0" if k * r > 1.5 else '') + f",apad,atrim=0:{(t1 - t0) / (k * r):.3f}[{oa}]")
        v, au = colle(parts)
        if titre: png = P(f'b_{nom}_{len(segs)}.png'); bandeau_png(png, titre, sous, haut); v = calque(v, png, 0.1, d)
        segs.append((v, au, d))
    morceau('riders', 0.2, 6 * BEAT, 'JICCHI, NICK & KELLY', 'the CPU riders, finally playable', True)
    partage(['c_jicchi', 'c_nick', 'c_kelly'], 0.6, 8 * BEAT, 'ALL THREE RACING', 'each on their own line')
    morceau('riders', 3.8, 6 * BEAT, 'BOSS, GRAY & SNOWMAN', 'hidden riders, unlocked from the start', True)
    morceau('tenues_cindy', 0.4, 4 * BEAT, 'HIDDEN OUTFITS IN THE GAME', 'Cindy…', True)
    morceau('tenues_irin', 0.4, 4 * BEAT, 'HIDDEN OUTFITS IN THE GAME', '…and Irin', True)
    partage(['c_cindy', 'c_irin'], 0.6, 6 * BEAT, 'ON THE SLOPE TOO', 'race in any outfit')
    morceau('tenue_boss', 0.3, 4 * BEAT, 'BOSS IN BLACK', [('his black outfit, ', (201, 218, 236)), ('FINALLY', ORANGE), (' playable!', (201, 218, 236))], True)
    morceau('c_boss', 0.6, 4 * BEAT)
    morceau('planches', 0.4, 4 * BEAT, 'MAX BOARDS', 'every board, maxed out', True)
    # v5 : le site (éditeurs en ligne), puis le costume et la planche dans le jeu
    import json
    m = json.load(open(P('site_marques.json'))); coupes = [len(segs)]; affiche = [9]
    suite('site', [(m['cos_noel'] - 3.6, m['cos_noel'] + 0.2, 3), (m['cos_noel'] + 0.2, m['cos_noel'] + 3.5, 2.5),
                   (m['cos_fini'] - 0.6, m['cos_pc'] + 0.3, 4.5)], 9 * BEAT, 'DESIGN YOUR OWN OUTFIT', 'online costume editor', son=False)
    suite('site', [(m['brd_couleurs'] + 0.3, m['brd_image1'] + 1.0, 5), (m['brd_image1'] + 1.0, m['brd_image1'] + 1.8, 1),
                   (m['brd_fini'] + 0.6, m['brd_fini'] + 4.0, 2.5)], 11 * BEAT, 'AND YOUR OWN BOARD', 'online board editor', son=False)
    suite('noel_menu', NOEL_COUPES, 7 * BEAT, 'STRAIGHT INTO THE GAME', 'outfit & board from the site')
    # le secret des ours (Bear in the Forest) : les 5 sapins bleus, SECRET TREE n/5, puis SECRET UNLOCKED
    if os.path.exists(P('noel.mkv')):
        coupes.append(len(segs))
        dn, gn = 10 * BEAT, 2 * BEAT; tn = (LIGNES[255] + NOEL_FIN - NOEL_START) / 50 - (dn - gn) - 0.05
        morceau('noel', tn, dn, "THE BEARS' SECRET", 'pass between the 5 blue trees', True, gel=gn)
        for n in (256, 257, 258): morceau(f'ligne{n}', 110 / 50 + LIGNES_PLANS[n][0], LIGNES_PLANS[n][1] * BEAT)
        morceau('ligne351', 150 / 50 - 4 * BEAT, 11 * BEAT)        # le 5e sapin, SECRET UNLOCKED!, l'arrivée
        affiche[0] = sum(d for *_, d in segs[:-1]) + 4 * BEAT + 0.9    # l'image du .jpg : le Père Noël, SECRET UNLOCKED!
        dq = 8 * BEAT; tq = (POINTS[0][1] + 10 - (SAUT1[0] + NOEL - 20)) / 50 - dq - 0.1   # le saut, BOO!, puis le panneau
        morceau('points', tq, dq, 'TRICK POINTS', '○ + L2 once the secret is found', True, fen=[(dq - 1.9, dq + 0.6, (0.2, 0.56, 1.7))])
    menu_png(P('menu_f1.png'), P('menu_f1_carte.png'))
    dm = 4 * BEAT; i = g.entree('-loop', '1', '-framerate', str(FPS), '-t', f'{dm:.3f}', '-i', P('menu_f1_carte.png')); v = g.lab(); au = g.lab()
    n = int(dm * FPS)
    fc.append(f"[{i}:v]scale={int(W * 1.05)}:{int(H * 1.05)},zoompan=z='1.05-0.05*on/{n}':x='(iw-iw/zoom)/2':y='(ih-ih/zoom)/2':d=1:s={W}x{H}:fps={FPS},format=yuv420p,setsar=1[{v}]")
    fc.append(f"anullsrc=r=44100:cl=stereo,atrim=0:{dm:.3f}[{au}]"); segs.append((v, au, dm))
    # le point fort : les lettres R.E.M.I.X du Board Park, « punch-in » quand la lettre R est prise
    dp = 10 * BEAT; tp = (PARC_R - (PARC_R - 260)) / 50 - (dp - 2.2)        # la prise à 2,2 s de la fin du plan
    morceau('parc', tp, dp, 'R.E.M.I.X LETTERS', 'hidden in the Board Park', True,
            fen=[(dp - 3.4, dp - 1.0, (0.5, 0.55, 1.45)), (dp - 1.3, dp + 0.6, (0.08, 0.06, 2.2))])
    # « AND MANY OTHERS! », puis le logo
    da = 12 * BEAT; i = g.entree('-i', autres_anim(a, P, da)); v = g.lab(); au = g.lab()
    fc.append(f"[{i}:v]fps={FPS},format=yuv420p,setsar=1[{v}]")
    fc.append(f"anullsrc=r=44100:cl=stereo,atrim=0:{da:.3f}[{au}]"); segs.append((v, au, da))
    dl = 12 * BEAT; i = g.entree('-i', logo_final(a, P, dl)); v = g.lab(); au = g.lab()
    fc.append(f"[{i}:v]fps={FPS},format=yuv420p,setsar=1[{v}]")
    fc.append(f"anullsrc=r=44100:cl=stereo,atrim=0:{dl:.3f}[{au}]"); segs.append((v, au, dl))

    # assemblage, musique par-dessus (crescendo au début, fondu de fin), bruitages du jeu dessous ; éclairs entre les parties
    tot = sum(d for *_, d in segs); bornes = [sum(d for *_, d in segs[:k]) for k in range(1, len(segs))]
    vc, ac = g.lab(), g.lab()
    fc.append(''.join(f'[{v}][{au}]' for v, au, _ in segs) + f"concat=n={len(segs)}:v=1:a=1[{vc}][{ac}]")
    vc = eclair(vc, bornes[:2] + [bornes[k - 1] for k in coupes] + bornes[-3:-1], 0.45)   # READY, fin de la descente, site, secret, Board Park, carton
    mi = g.entree('-ss', f'{a.depart:.3f}', '-t', f'{tot:.3f}', '-i', a.musique); mus, fin, sfx = g.lab(), g.lab(), g.lab()
    fc.append(f"[{mi}:a]volume=0.9,afade=t=in:st=0:d={INTRO:.3f}:curve=exp,afade=t=out:st={tot - 2.2:.3f}:d=2.2[{mus}]")
    fc.append(f"[{ac}]volume=0.45[{sfx}]")
    fc.append(f"[{mus}][{sfx}]amix=inputs=2:normalize=0:duration=first,alimiter=limit=0.95[{fin}]")
    vf = vc
    script = P('montage.txt'); open(script, 'w', encoding='utf-8').write(';\n'.join(fc))
    for crf in (28, 29, 30, 32):   # 93 s en 1280x720 à 60 i/s : ~33 Mo en crf 28, ~26 en crf 30 (≤ 30 Mo : envoi sur téléphone)
        sh([a.ffmpeg, '-y', '-v', 'error'] + g.ins + ['-/filter_complex', script, '-map', f'[{vf}]', '-map', f'[{fin}]', '-t', f'{tot:.3f}',
            '-c:v', 'libx264', '-preset', 'slow', '-crf', str(crf), '-profile:v', 'high', '-pix_fmt', 'yuv420p', '-r', str(FPS),
            '-c:a', 'aac', '-b:a', '128k', '-movflags', '+faststart', a.out], log)
        mo = os.path.getsize(a.out) / 1e6; print(f'  {a.out} : {mo:.1f} Mo, {tot:.1f} s (crf {crf})', flush=True)
        if mo <= a.max_mo: break
    sh([a.ffmpeg, '-y', '-v', 'error', '-ss', f'{affiche[0]:.2f}', '-i', a.out, '-frames:v', '1', '-q:v', '3', os.path.splitext(a.out)[0] + '.jpg'], log)

def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--exe', default=os.path.join(os.path.dirname(HERE), 'build', 'cb2native.exe'))
    p.add_argument('--remix', required=True); p.add_argument('--pal', required=True, help='disque européen d’origine du joueur (logo de l’écran titre)'); p.add_argument('--card', required=True); p.add_argument('--bios', required=True)
    p.add_argument('--ffmpeg', default='ffmpeg'); p.add_argument('--work', required=True); p.add_argument('--out', required=True)
    p.add_argument('--musique', default='', help='piste audio du disque du joueur en .wav (piste 10, rock, 158 bpm)')
    p.add_argument('--depart', type=float, default=50.59 - (AGO - A0) / 50 - 12 * 60 / 158.03, help='début de la musique (s) : le GO tombe sur la reprise de la batterie')
    p.add_argument('--noto', default=os.path.join(os.path.dirname(os.path.dirname(HERE)), '..', 'cb2-remix', 'remix', 'fonts', 'NotoSans-BlackItalic.ttf'))
    p.add_argument('--jobs', type=int, default=3); p.add_argument('--seulement', default=''); p.add_argument('--refaire', action='store_true')
    p.add_argument('--monter', action='store_true', help='montage seul (enregistrements déjà faits)')
    p.add_argument('--max-mo', type=float, default=30)
    p.add_argument('--site', default='http://127.0.0.1:8765/index.html', help='site du Remix servi en local (site/remix de la branche remix)')
    p.add_argument('--costume', required=True, help='costume du Père Noël (.cb2skin.json, exemple du site)')
    p.add_argument('--planche', default='', help='planche « CB 2 Remix » (.cb2board.png) ; sinon celle téléchargée du site')
    a = p.parse_args(); os.makedirs(a.work, exist_ok=True); log = os.path.join(a.work, 'bande_annonce.log')
    if not a.musique: sys.exit('--musique : la piste 10 du disque du joueur, extraite en .wav (44,1 kHz stéréo)')
    if not a.monter:
        if not a.seulement or 'site' in a.seulement.split(','): filmer_site(a, log)
        preparer_perso(a)
        S = [s for s in seqs() if not a.seulement or s['nom'] in a.seulement.split(',')]
        with ThreadPoolExecutor(a.jobs) as ex: list(ex.map(lambda s: enregistrer(a, s, log), S))
    if not a.seulement: monter(a, log)

if __name__ == '__main__':
    main()
