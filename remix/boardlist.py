# Planches en tableau (mod `boardlist` : liste en v88, groupes en v95, mosaïque en v100, tableau en v104, planches
# debout et 21 places partout en v109) : l'écran
# BOARD (carrousel 3D d'une planche qui tourne, puis l'écran DESIGN) devient deux étapes dans le style du jeu :
#
# 1. Un tableau style x type, comme le propriétaire l'a dessiné :
#        _        FREESTYLE   ALL AROUND   ALPINE
#        TYPE 1
#        TYPE 2
#        TYPE 3
#        SPECIAL
#                             [   MAX   ]
#    Colonnes = style de planche (x CX0 + CXP x style ; en-têtes en police 1),
#    lignes = genre (y Y0 + RH x rang ; étiquettes à gauche en police 1, comme les en-têtes, depuis v109 : avant,
#    les images orange du jeu, func_8007021C, d'une autre taille et d'un autre dessin ; couleur 1 (blanc) pour la ligne
#    du curseur, 0 (gris) pour les autres, comme l'en-tête de sa colonne ; la ligne de la planche perso « ORIGINAL »
#    n'est plus jamais là depuis v108 : CST = -1, voir plus bas). Chaque case montre ses trois stats en petites barres
#    (MAXSPEED, RESPONSE, STABILITY de haut en bas ; 7 px par point sur un fond sombre de 70 px ; couleurs du jeu
#    D_8007D0A4 + 4, doublées dans la case du curseur) ; la case du curseur est encadrée en jaune. Une case n'existe que
#    si la planche est permise : SPECIAL verrouillée = « LOCKED ». Ligne MAX (si le mod max est actif) : une seule case,
#    au milieu du tableau, marquée « MAX » et encadrée de gris (v109 ; avant : une case par style) ; le style de la
#    planche MAX est celui de la colonne d'où l'on vient (bannière en haut), Gauche / Droite le changent.
#    Haut / Bas parcourt la colonne, Gauche / Droite change de colonne en gardant le genre (sinon le plus proche
#    au-dessus) ; Half-pipe (mode 7) : une seule colonne, comme le jeu. En haut à droite : la bannière du style
#    (func_80070450) et l'étiquette du jeu du genre de la case (func_8007021C, msp du mod max pour MAX) ; en bas, ses
#    stats en grand avec les routines du jeu (étiquettes func_8005CC78, ids D_8007D048 ; barres en dégradé
#    func_8005C6F4, couleurs D_8007D0A4, 9 x valeur). X : choix du design ; Triangle / Rond : retour au hub (annulé).
# 2. Le design (v109) : une mosaïque des 21 places de BOARD.DAT pour toutes les cases (les planches perso posées par
#    le site ou le portage sont sur ces places : toutes se choisissent, quel que soit le style de la case), planches
#    debout : ligne = style (FREESTYLE, ALL AROUND, ALPINE), colonnes = designs 1..6 puis la SPECIAL du style ; la
#    planche du curseur est aussi dessinée en grand à droite. Chaque planche tourne sur sa longueur (POLY_FT4 depuis
#    l'image déjà en VRAM, chargée de BOARD.DAT par le jeu, tournée d'un quart de tour : spatule en haut ; largeur =
#    demi-largeur x cos, table COS de 33 valeurs sur un tour de 128 VBlank, décalé de 6 VBlank par planche ; cos < 0 :
#    face du dessous, lignes 32..63 de l'image, retournée). Le curseur part du motif actuel ; la planche du curseur est
#    plus grande et pleine lumière. Haut / Bas changent de ligne, Gauche / Droite de colonne (en boucle), X valide la
#    planche et le motif, Triangle / Rond revient au tableau.
#    Gommettes CUSTOM (v110) : chaque place qui porte une de nos planches (posée par le site ou par le portage) a une
#    petite gommette jaune « CUSTOM » en étoile, comme une étiquette de prix « NEW », collée de biais (-6 degrés) sur le
#    bas de la planche ; la planche du curseur en grand en a une plus grande (-8 degrés) si elle est perso. Les places
#    perso sont reconnues à la signature « CUST » des couleurs 254-255 de leur palette (voir SIG plus bas), lue en
#    mémoire vidéo à l'entrée ; les deux images (dessinées ici, aucune donnée du jeu ni police) sont posées en mémoire
#    vidéo le temps de l'écran.
# - Un son par mouvement : 1 Haut / Bas, 2 colonne, 3 design, 4 X (valider), 5 Triangle / Rond (retour), ceux du jeu.
#
# Verrous : SPECIAL seulement si le bit du style est mis dans 0x80057442 ou si le mod special est en place (son mot
# 0x3405FFFF en 0x8006C5C8, lu en mémoire pour suivre l'écran REMIX) ; MAX (joueur 1 seulement, comme
# le mod max) si le mod max est en place et actif : son crochet 0x8006B68C (jal maxb) n'est pas revenu au mot
# d'origine (l'écran REMIX le remet en coupant max) ; son drapeau FLAGB est lu dans le code de max (ovh = 0x8002815C,
# 2e mot `lw t0, FLAGB(at)`, at = 0x80030000). Planche MAX = la dernière du style (SPECIAL si permise, sinon TYPE-3),
# comme la ligne MAX d'origine ; X écrit FLAGB (1 sur MAX, 0 sinon) que le crochet de course de max lit.
#
# Plus d'éditeur de planches (v108) : les planches perso se posent sur les places de BOARD.DAT depuis le site, au
# moment du patch. Le jeu d'origine gardait la planche de l'éditeur BDEDIT (OPTIONS > BOARD EDIT, outil Load de la
# carte) en 0x80057452 (style) / 0x80057454 (type) et la proposait (motif 23, modèle 23 chargé par MAIN_SEL dans les
# modes 2, 5, 7, 8) ; blist garde CST = CTY = -1, donc ni ligne ORIGINAL ni motif 23. Dans l'écran OPTIONS de MODE_SEL,
# BOARD EDIT n'est plus dessinée ni atteignable (voir options_ops) : rien n'écrit plus 0x80057452 (INIT y met -1, seul
# BDEDIT l'écrivait ; la sauvegarde ne le contient pas), donc aucune course ne prend le motif 23.
#
# MAIN_SEL : func_8006A998(ots, joueur) copie la planche 0x8005740A et le motif 0x80057410 (joueur 2 : 0x80057414 /
# 0x8005741A) dans 0x8007D03C + 2 j / 0x8007D040 + 2 j, appelle func_8006B2D0 (carrousel : 0 = annulé) puis
# func_8006CED4 (DESIGN : 1 = validé) et recopie les cases. Ici 0x8006AB74 `jal func_8006B2D0` -> `jal blist`,
# 0x8006AB88 `jal func_8006CED4` -> `addiu v0, zero, 1`. Les deux fonctions n'ont pas d'autre appelant : leur place
# reçoit le code, en évitant les mots qu'écrivent max et special (l'écran REMIX les remet à l'origine). Le code est
# posé automatiquement dans les trous (un `j` relie deux morceaux, jamais entre un saut et son créneau).
# Mémoire : rien hors du cadre de pile de blist (0xB0 octets) et des fonctions mortes ; aucune zone libre utilisée.
# Gommettes (v110) : deux trous des fonctions mortes réservés (RESERVED : images, zone de mémoire vidéo gardée, signatures
# lues) ; mémoire vidéo RTEX (vide dans MAIN_SEL.FBD) gardée à l'entrée et rendue à la sortie.
# Primitives (TILE 16 octets, POLY_FT4 40) dans le tampon du jeu (0x80058E0C), entrée 10 de l'OT courante : au plus
# 12 cases x 6 TILE + 8 (cadres) en tableau, 22 POLY_FT4 en mosaïque (+ 22 gommettes au plus), moins que le modèle 3D du
# rider du hub.
# Image : fond func_8005C2AC(ots, p, 12), titre func_8006ED18(ots, p, 16, 24, 10), badge 1P / 2P func_8005CEF8 en
# 2 joueurs, textes func_8005E784 (police 1), fin d'image func_8005BFD0. Manette : 0x8007D186 appuis, 0x8007D182
# répétition (Haut / Bas) ; en 2 joueurs l'écran du joueur 2 recopie sa manette sur celle du joueur 1 (comme le jeu).
import math
import struct
from asm import asm

OVL = 0x8005AEA8
MS = '/MAIN_SEL.BIN'
CALL1, CALL1_ORIG = 0x8006AB74, 0x0C01ACB4     # jal func_8006B2D0
CALL2, CALL2_ORIG = 0x8006AB88, 0x0C01B3B5     # jal func_8006CED4
DEAD = (0x8006B2D0, 0x8006E940)
DATA, DATA_END = 0x8006E65C, 0x8006E940        # fin de func_8006CED4 (après 0x8006E658, max)
# mots des fonctions mortes qu'écrivent les mods special et max (l'écran REMIX les remet à l'origine) : on les saute
PROTECT = {0x8006B4F0, 0x8006BCA0, 0x8006C1CC, 0x8006C2B4, 0x8006C5C8, 0x8006C910,
           0x8006B544, 0x8006B68C, 0x8006BA80, 0x8006BCF4, 0x8006BE3C, 0x8006C0C0, 0x8006C964, 0x8006CAAC, 0x8006D38C,
           0x8006D42C, 0x8006D430, 0x8006D478, 0x8006D614, 0x8006D618, 0x8006DBB8, 0x8006DC58, 0x8006DC5C, 0x8006DC98,
           0x8006DEA0, 0x8006DEA4, 0x8006E0A8, 0x8006E0AC, 0x8006E120, 0x8006E124, 0x8006E1CC, 0x8006E3CC, 0x8006E46C,
           0x8006E470, 0x8006E4B8, 0x8006E654, 0x8006E658}
SPECIAL_SITE, SPECIAL_ON = 0x8006C5C8, 0x3405FFFF
SPECIAL_ORIG = 0x94A57442
MAXB_SITE, MAXB_ORIG = 0x8006B68C, 0x0C01731E  # jal func_8005CC78 ; mod max : jal maxb
OVH_LW = 0x80028160                            # 2e mot de ovh (mod max) : lw t0, FLAGB - 0x80030000(at)
MSP = 0x8001B790                               # msp du mod max (boardmax.MSP) : étiquette « MAX »
# présentation (écran 320 x 240 ; textes en police 1 : 8 px par lettre, dessinés au-dessus de leur y)
CX0, CXP = 112, 82              # tableau : centre de la colonne FREESTYLE, écart des colonnes
LX = 14                         # x des étiquettes des lignes (bord gauche ; police 1 comme les en-têtes)
Y0, RH = 79, 19                 # centre de la 1re ligne, écart des lignes
LTY = 3                         # étiquette d'une ligne (police 1, haut des lettres à y - 8 en coordonnées de TILE) : y
                                # par rapport au centre de la ligne
MXY = 3                         # étiquette MAX (msp, en haut à droite) : décalage en y
HY = 67                         # y des en-têtes des colonnes
BW, BL, BT = 35, 7, 0x60181818  # mini-barres : demi-largeur, px par point, fond (TILE)
# couleurs des mini-barres (0xBBGGRR, case du curseur ; les autres à moitié) : cyan, vert, rouge comme les barres du jeu
BARC = (0xF0C820, 0x30E030, 0x3030F0)
FRAME = 0x6000D0F0              # cadre de la case du curseur (TILE, jaune)
MAXBOX = 0x60606060             # cadre de la case MAX quand le curseur n'y est pas (TILE, gris)
BNX, BNY = 128, 30              # bannière du style de la case (en haut)
TLX, TLY = 244, 34              # étiquette du genre de la case (en haut à droite)
SBX, SBP, SBY = 18, 100, 215    # grandes stats en bas : x de la 1re, écart, y
ON, OFF = 0x808080, 0x404040    # mosaïque : planche du curseur, les autres
SPIN = 6                        # décalage du tour d'une planche à la suivante (VBlank)
# mosaïque (planches debout, v109) : 3 lignes (styles) x 7 colonnes (designs 1..6, puis la SPECIAL du style), et la
# planche du curseur en grand à droite ; demi-longueur (verticale) / demi-largeur (qui tourne) ; l'image fait 128 x 32
GX0, GXP, GAP = 24, 29, 8       # x de la 1re colonne, écart, écart de plus avant la colonne SPECIAL
GY0, GYP = 84, 62               # y de la 1re ligne, écart
GHH, GHW = 27, 7                # planche de la mosaïque
GCH, GCW = 4, 2                 # en plus pour celle du curseur
PVX, PVY, PHH, PHW = 268, 146, 88, 22   # planche du curseur en grand
FONT = 1
HEADS = [b'FREESTYLE', b'ALL AROUND', b'ALPINE']
# étiquettes des lignes, police 1 comme les en-têtes (v109) ; sans tiret : dans cette police « - » est un trait en haut,
# et « _ » (trait du milieu) n'a pas de dessin HD dans le portage (hd2d), qui le décale après le chiffre
LABELS = [b'TYPE 1', b'TYPE 2', b'TYPE 3', b'SPECIAL']
STRS = [('s_h0', HEADS[0]), ('s_h1', HEADS[1]), ('s_h2', HEADS[2]), ('s_lock', b'LOCKED'), ('s_max', b'MAX')] + \
       [(f's_l{g}', s) for g, s in enumerate(LABELS)] + [('s_gray', b'GRAY'), ('s_snow', b'SNOWMAN')]
# ---- Gray et Snowman (v125, demande du propriétaire : « c'est possible pour gray et snowman qu'on leur propose aussi
# une planche max ? »). Le jeu ne leur ouvre pas l'écran BOARD : leur planche est fixe (MAIN_SEL 0x8005B448
# `slti v0, v0, 5` : rider 5 ou 6 -> son 6 de refus ; en course, les places 5 et 6 prennent les lignes 12 et 13 de la
# table des planches, quel que soit 0x8005740A). Ici : le hub les laisse entrer (crochet `hubok` en 0x8005B440, à la
# place de `lh v0, 0x7408(at)`) si c'est le joueur 1 et que la ligne MAX existe (mod max en place et actif, mêmes tests
# que FLB) ; blist passe alors en « mode Gray » (GM, pile K = adresse de leurs stats) : une colonne (celle du milieu,
# sans bannière), leur nom à la place des en-têtes, deux cases : leur planche (ligne SPECIAL, comme « SP » au hub) et
# MAX ; X écrit seulement le drapeau FLAGB (pas de mosaïque : leur planche et leur motif ne changent pas). Le crochet
# de course du mod max vise alors leur ligne 12 / 13 (boardmax.fix_gray).
# Leurs stats sur l'échelle 0..10 de l'écran (MAXSPEED, RESPONSE, STABILITY) : estimées depuis leurs lignes 12 / 13 de
# la table de course (vitesse 117 / 165, réactivité 100 / 95, stabilité 80 / 48) en les plaçant parmi les 12 planches
# du jeu (vitesse 113 -> 2, 119 -> 3, 157 -> 9 ; réactivité 94 -> 8, 100 -> 10 ; stabilité 48 -> 4, 80 -> 10).
GST = {5: (3, 10, 10), 6: (10, 8, 4)}
HUB_SITE, HUB_ORIG = 0x8005B440, 0x84227408     # lh v0, 0x7408(at) (rider du joueur du hub ; at = 0x80050000 + 10 j)
# pile de blist
FR = 0xB0
ROWS = 0x20                     # 6 octets : genre de chaque ligne de la colonne (0 perso, 1..4 type 0..3, 5 MAX)
K, M, FLB, CST, CTY, LO, HI, RO = 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C, 0x40, 0x44
LOT, LI, LY, LK, TT, SEL = 0x48, 0x4C, 0x50, 0x54, 0x58, 0x5C
CUR, COL, PH, DI, DN, DB = 0x60, 0x64, 0x68, 0x6C, 0x70, 0x74   # K, DN, DB : plus utilisés depuis v109
DG, RA2, CXS, PT = 0x78, 0x7C, 0x80, 0x84
SAVE = 0x88                     # s0..s7, fp, ra
CMK = DB                        # gommettes (v110) : masque des places perso (bit d = place d), puis v0 à la sortie
# ---- gommettes CUSTOM (v110, demande du propriétaire : « une petite gommette jaune avec écrit Custom en style NEW,
# tu sais, les prix »). Une planche perso posée sur une place (site : board.js placeBoards / placeMenu ; portage :
# custom.c, PNG cb2slot et planche de la carte) n'a que 253 couleurs : ses couleurs 254 et 255 portent la signature
# « CUST » (0x5543, 0x5453), copiée avec la palette dans MAIN_SEL.FBD, donc en mémoire vidéo en (768 + 254, 491 + d).
# Aucune des 21 palettes d'origine ne l'a (couleur 255 = 0x0421 partout, PAL et US). À l'entrée de blist : StoreImage
# des 21 paires (1022, 491, 2, 21) -> SIGBUF, bit d du masque CMK si le mot vaut SIG ; la zone de mémoire vidéo des
# gommettes (RTEX, vide dans MAIN_SEL.FBD PAL / US / Remix et à l'écran BOARD) est gardée dans SAVEBUF, reçoit les
# images (TEXBUF), et est rendue à la sortie (out). Les deux tampons sont dans des trous des fonctions mortes, réservés
# (RESERVED : le code n'y est pas posé).
SIG = 0x54535543                # couleurs 254 (« CU ») et 255 (« ST ») de la palette d'une planche posée
RSIG = (1022, 491, 2, 21)       # mémoire vidéo : couleurs 254-255 des 21 palettes de la mosaïque
RTEX = (640, 448, 16, 43)       # mémoire vidéo : gommettes (4 bits) : grande (56 x 26, lignes 0-25), petite (36 x 16,
                                # lignes 26-41), palette de 16 couleurs (ligne 42)
BIGW, BIGH, SMW, SMH = 56, 26, 36, 16
SAVEBUF = 0x8006CAB0            # zone RTEX d'avant (16 x 43 mots de 16 bits = 1376 octets), puis SIGBUF
SIGBUF = SAVEBUF + 2 * RTEX[2] * RTEX[3]   # 21 mots
TEXBUF = 0x8006D61C             # images des gommettes (1376 octets)
RESERVED = ((0x8006CAB0, 0x8006D38C), (0x8006D61C, 0x8006DBB8))
TPAGE = RTEX[0] // 64 | (RTEX[1] // 256) << 4   # page 4 bits (640, 256)
STCLUT = (RTEX[1] + 42) << 6 | RTEX[0] >> 4     # palette (640, 490)
STV = RTEX[1] - 256             # v de la ligne 0 de RTEX dans la page
TILT_S, TILT_B = -6, -8         # inclinaison des gommettes (degrés ; < 0 : le bout droit plus haut)
SDX, SDY = 4, 17                # petite gommette : par rapport au centre de la planche de la mosaïque (bas de la planche)
BDX, BDY = 8, 58                # grande : par rapport au centre de la planche du curseur en grand
# couleurs (r, g, b) : 0 transparent, contour brun, (2 inutilisé), jaune, jaune clair (reflet), rouge, rouge sombre
STPAL = [(0, 0, 0), (72, 36, 0), (232, 120, 0), (255, 214, 0), (255, 240, 120), (200, 16, 16), (104, 0, 0)]
# lettres dessinées ici (pas de police) : 3 x 5 (M : 5 x 5) pour la petite, 5 x 7 grasses (T : 6, M : 7) pour la grande
GL_S = {'C': ['###', '#..', '#..', '#..', '###'], 'U': ['#.#', '#.#', '#.#', '#.#', '###'],
        'S': ['###', '#..', '###', '..#', '###'], 'T': ['###', '.#.', '.#.', '.#.', '.#.'],
        'O': ['###', '#.#', '#.#', '#.#', '###'], 'M': ['#...#', '##.##', '#.#.#', '#...#', '#...#']}
GL_B = {'C': ['.####', '##...', '##...', '##...', '##...', '##...', '.####'], 'U': ['##.##'] * 6 + ['.###.'],
        'S': ['.####', '##...', '##...', '.###.', '...##', '...##', '####.'], 'T': ['######'] + ['..##..'] * 6,
        'O': ['.###.'] + ['##.##'] * 5 + ['.###.'],
        'M': ['##...##', '###.###', '##.#.##', '##.#.##', '##...##', '##...##', '##...##']}


def H(a): return ((a + 0x8000) >> 16) & 0xffff
def L(a): return a - (((a + 0x8000) >> 16) << 16)


def starburst(w, h, n, depth):
    """gommette : étoile à n pointes dans l'ellipse w x h (jaune 3), contour brun (1), reflet en haut (4) ; chaque
    texel est plein si au moins 8 de ses 16 points (4 x 4) sont dedans (calcul entier en sortie : rien d'aléatoire)"""
    px = [[0] * w for _ in range(h)]
    for y in range(h):
        for x in range(w):
            k = 0
            for sy in range(4):
                for sx in range(4):
                    nx = (x + (sx + 0.5) / 4 - w / 2) / (w / 2); ny = (y + (sy + 0.5) / 4 - h / 2) / (h / 2)
                    t = (math.atan2(ny * h / w, nx) * n / (2 * math.pi) + 0.5) % 1.0
                    k += math.hypot(nx, ny) <= 1 - depth * (1 - abs(2 * t - 1))
            px[y][x] = 3 if k >= 8 else 0
    edge = [[px[y][x] == 3 and any(not (0 <= x + dx < w and 0 <= y + dy < h) or px[y + dy][x + dx] == 0
                                   for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))) for x in range(w)] for y in range(h)]
    for y in range(h):
        for x in range(w):
            if edge[y][x]: px[y][x] = 1
    for y in range(1, int(h * 0.32) + 1):
        for x in range(w):
            if px[y][x] == 3 and px[y - 1][x] == 1: px[y][x] = 4
    return px


def letters(px, gl, y0, shadow=False):
    """CUSTOM en rouge (5), centré, haut des lettres en y0 ; ombre rouge sombre (6) en bas à droite"""
    wd = sum(len(gl[c][0]) for c in 'CUSTOM') + 5; x0 = (len(px[0]) - wd) // 2
    for d, col in ((1, 6), (0, 5)) if shadow else ((0, 5),):
        x = x0
        for c in 'CUSTOM':
            for gy, row in enumerate(gl[c]):
                for gx, ch in enumerate(row):
                    y1, x1 = y0 + gy + d, x + gx + d
                    if ch == '#' and (d == 0 or px[y1][x1] in (3, 4)): px[y1][x1] = col
            x += len(gl[c][0]) + 1
    return px


def stickers():
    """image de la zone RTEX (16 x 43 mots, texels de 4 bits) : grande gommette (0, 0), petite (0, 26), palette (ligne 42)"""
    big = letters(starburst(BIGW, BIGH, 16, 0.2), GL_B, 9, True)
    small = letters(starburst(SMW, SMH, 14, 0.2), GL_S, 5)
    W, H = RTEX[2] * 4, RTEX[3]
    t = [[0] * W for _ in range(H)]
    for y in range(BIGH): t[y][:BIGW] = big[y]
    for y in range(SMH): t[BIGH + y][:SMW] = small[y]
    out = bytearray()
    for y in range(H - 1): out += bytes(t[y][x] | t[y][x + 1] << 4 for x in range(0, W, 2))
    for r, g, b in STPAL + [(0, 0, 0)] * (16 - len(STPAL)): out += struct.pack('<H', r >> 3 | (g >> 3) << 5 | (b >> 3) << 10)
    assert len(out) == 2 * RTEX[2] * RTEX[3] and STPAL[0] == (0, 0, 0) and all(STPAL[1:])
    return bytes(out)


def data():
    """chaînes ASCII (0 final), table COS (33 octets : 64 cos(2 pi k / 128)), rectangles des gommettes"""
    b = bytearray(); lab = {}
    for k, r in (('rsig', RSIG), ('rtex', RTEX)):
        lab[k] = DATA + len(b); b += struct.pack('<4h', *r)
    for k, s in STRS:
        lab[k] = DATA + len(b); b += s + b'\0'
        b += bytes(-len(b) % 4)
    lab['cos'] = DATA + len(b); b += bytes(round(64 * math.cos(2 * math.pi * k / 128)) for k in range(33))
    b += bytes(-len(b) % 4)
    for r, st in GST.items():
        lab[f'gst{r}'] = DATA + len(b); b += struct.pack('<3h', *st) + bytes(2)
    return bytes(b), lab


def sound(n): return [f'addiu a0, zero, {n}', 'jal 0x80015BFC', 'addiu a1, zero, 127']


def text(lbl, x, y, hl='zero'):
    """texte en police 1 ; x : immédiat ou registre (pas t0 ni a0..a2), y : immédiat ; hl : registre (0 / 1 surligné)"""
    xs = f'move a3, {x}' if isinstance(x, str) else f'addiu a3, zero, {x}'
    return [f'lui a2, {H(lbl)}', f'addiu a2, a2, {L(lbl)}', 'move a0, s0', 'move a1, s7', xs,
            f'addiu t0, zero, {y}', 'sw t0, 0x10(sp)', f'sw {hl}, 0x14(sp)', f'addiu t0, zero, {FONT}', 'jal 0x8005E784',
            'sw t0, 0x18(sp)', 'move s7, v0']


def box(color):
    '''cadre d'une case (4 TILE) autour de (CXS, LY) de la pile'''
    S = []
    for dx, dy, w, h in ((-39, -9, 78, 1), (-39, 8, 78, 1), (-39, -9, 1, 18), (38, -9, 1, 18)):
        S += [f'lw a0, {CXS}(sp)', f'lw a1, {LY}(sp)', f'addiu a2, zero, {w}', f'addiu a0, a0, {dx}', f'addiu a1, a1, {dy}',
              f'lui t0, {color >> 16:#x}', f'ori t0, t0, {color & 0xffff:#x}', 'jal tile', f'addiu a3, zero, {h}']
    return S


def maxx(dst):
    """dst = x de la case MAX, au milieu du tableau : CX0 + CXP x (LO + HI - 1) / 2 (t2, t3 détruits)"""
    assert CXP % 2 == 0
    return [f'lw t2, {LO}(sp)', f'lw t3, {HI}(sp)', 'nop', f'addu {dst}, t2, t3', f'addiu {dst}, {dst}, -1',
            f'addiu t3, zero, {CXP // 2}', f'mult {dst}, t3', f'mflo {dst}', f'addiu {dst}, {dst}, {CX0}']


def rowy(dst, g):
    """dst = y du centre de la ligne du genre g (registre) : Y0 + RH x (g - RO)"""
    return [f'lw t1, {RO}(sp)', f'addiu t3, zero, {RH}', f'subu {dst}, {g}, t1', f'mult {dst}, t3', f'mflo {dst}',
            f'addiu {dst}, {dst}, {Y0}']


def colx(dst):
    """dst = x du centre de la colonne s6 : CX0 + CXP x s6"""
    return [f'addiu t3, zero, {CXP}', 'mult s6, t3', f'mflo {dst}', f'addiu {dst}, {dst}, {CX0}']


def statp(g, tg):
    """t5 = 0x8007D050 + s6 x 24 + type x 6 (stats du jeu) ; type = CTY pour la planche perso, sinon g - 1 ;
    mode Gray (v125) : genre 4 (leur planche) -> leurs stats (pile K) ; tg : préfixe des étiquettes"""
    return [f'lw t5, {K}(sp)', f'xori t1, {g}, 4', f'beqz t5, {tg}n', 'nop', f'beqz t1, {tg}9', 'nop',
            f'{tg}n:', f'lw t1, {CTY}(sp)', 'nop', f'beqz {g}, {tg}1', 'nop', f'addiu t1, {g}, -1',
            f'{tg}1:', 'sll t2, t1, 1', 'addu t1, t1, t2', 'sll t1, t1, 1', 'sll t2, s6, 3', 'sll t3, s6, 4', 'addu t2, t2, t3',
            'addu t1, t1, t2', 'lui t5, 0x8008', 'addiu t5, t5, -12208', 'addu t5, t5, t1', f'{tg}9:']


def sticker(name, w, h, v0, deg):
    """feuille : POLY_FT4 de la gommette w x h (lignes v0.. de la page TPAGE, u 0..w), centre (a1, a2), tournée de deg
    degrés (sommets calculés ici, entiers) ; texels bruts (0x808080), palette STCLUT"""
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    S = [f'{name}:', 'lui t0, 0x2C80', 'ori t0, t0, 0x8080', 'sw t0, 4(s7)']
    for k, (x, y) in enumerate(((-w / 2, -h / 2), (w / 2, -h / 2), (-w / 2, h / 2), (w / 2, h / 2))):
        dx, dy = round(x * c - y * s), round(x * s + y * c)
        S += [f'addiu t1, a2, {dy - 120}', 'sll t1, t1, 16', f'addiu t2, a1, {dx - 160}', 'andi t2, t2, 0xFFFF', 'or t1, t1, t2',
              f'sw t1, {8 + 8 * k}(s7)']
    assert v0 + h < 256 and w < 256
    for k, wd in enumerate((v0 << 8 | STCLUT << 16, w | v0 << 8 | TPAGE << 16, (v0 + h) << 8, w | (v0 + h) << 8)):
        S += [f'lui t1, {wd >> 16:#x}', f'ori t1, t1, {wd & 0xffff:#x}', f'sw t1, {12 + 8 * k}(s7)']
    return S + ['j link', 'lui t8, 0x0900']


_n = [0]


def local(src):
    """étiquettes locales « 1: » / « 1f » -> uniques"""
    _n[0] += 1; tag = f'L{_n[0]}_'
    return [x.replace('1:', tag + ':') if x == '1:' else x.replace(', 1f', ', ' + tag) for x in src]


def source(lab):
    S = ['blist:', f'addiu sp, sp, -{FR}'] + [f'sw {r}, {SAVE + 4 * i}(sp)' for i, r in enumerate('s0 s1 s2 s3 s4 s5 s6 s7 fp ra'.split())]
    S += ['move s0, a0', 'sll s1, a1, 16', 'sra s1, s1, 16', 'sll t0, s1, 1',
          'lui s4, 0x8008', 'addiu s4, s4, -12228', 'addu s4, s4, t0',          # 0x8007D03C + 2 j : planche
          'lui s5, 0x8008', 'addiu s5, s5, -12224', 'addu s5, s5, t0',          # 0x8007D040 + 2 j : motif
          # SPECIAL : fp = bits des styles permis ; t9 = mode
          'lui t0, 0x8005', 'lhu fp, 0x7442(t0)', f'lui t1, {H(SPECIAL_SITE)}', f'lw t1, {L(SPECIAL_SITE)}(t1)',
          f'lui t2, {SPECIAL_ON >> 16:#x}', f'ori t2, t2, {SPECIAL_ON & 0xffff:#x}', 'bne t1, t2, e1', 'lw t9, 0x7420(t0)', 'addiu fp, zero, 7',
          # MAX : FLB = adresse du drapeau du mod max (0 : pas de ligne MAX)
          'e1:', f'sw zero, {FLB}(sp)', 'bnez s1, e2', f'lui t0, {H(MAXB_SITE)}', f'lw t1, {L(MAXB_SITE)}(t0)',
          f'lui t2, {MAXB_ORIG >> 16:#x}', f'ori t2, t2, {MAXB_ORIG & 0xffff:#x}', 'beq t1, t2, e2', 'lui t0, 0x8003',
          f'lw t1, {OVH_LW - 0x80030000}(t0)', 'ori t3, zero, 0x8C28', 'srl t2, t1, 16', 'bne t2, t3, e2', 'sll t1, t1, 16',
          'sra t1, t1, 16', 'addu t1, t1, t0', f'sw t1, {FLB}(sp)',
          # colonnes : styles LO .. HI - 1 (mode 7 : celui de la planche)
          # mode Gray (v125) : rider 5 / 6 -> K = leurs stats, une colonne (1), SPECIAL « permise » (leur planche) ;
          # sans ligne MAX (le hub ne les laisse pas entrer), rien à choisir : retour aussitôt (annulé)
          'e2:', f'sw zero, {K}(sp)', 'sll t0, s1, 2', 'addu t0, t0, s1', 'sll t0, t0, 1', 'lui t1, 0x8005', 'addu t1, t1, t0',
          'lh t1, 0x7408(t1)', 'addiu t2, zero, 5', 'beq t1, t2, g5', 'addiu t2, zero, 6', 'bne t1, t2, e2n', 'nop',
          f'lui t3, {H(lab["gst6"])}', 'j g7', f'addiu t3, t3, {L(lab["gst6"])}',
          'g5:', f'lui t3, {H(lab["gst5"])}', f'addiu t3, t3, {L(lab["gst5"])}',
          'g7:', f'lw t1, {FLB}(sp)', 'nop', 'beqz t1, out0', 'nop', f'sw t3, {K}(sp)', 'addiu fp, zero, 7', 'addiu s6, zero, 1',
          'addiu t1, zero, 1', f'sw t1, {LO}(sp)', 'addiu t1, zero, 2', 'j e3', f'sw t1, {HI}(sp)',
          'e2n:', 'lh t3, 0(s4)', f'sw zero, {LO}(sp)', 'sra s6, t3, 2', 'addiu t1, zero, 3', f'sw t1, {HI}(sp)', 'addiu t1, zero, 7',
          'bne t9, t1, e3', 'addiu t1, s6, 1', f'sw s6, {LO}(sp)', f'sw t1, {HI}(sp)',
          # planche perso (ligne ORIGINAL) : jamais (v108, plus d'éditeur BDEDIT) : CST = CTY = -1
          'e3:', 'addiu t1, zero, -1', f'sw t1, {CST}(sp)', f'sw t1, {CTY}(sp)',
          # motif : M = motif actuel (< 21, sinon 0) ; la mosaïque propose les 21 places à toutes les cases (v109)
          'e5:', 'lh t8, 0(s5)', f'sw zero, {M}(sp)', 'slti t1, t8, 21', 'beqz t1, e8', 'nop', f'sw t8, {M}(sp)',
          # ligne de départ : MAX si le drapeau est mis, planche perso si motif 23, sinon le type de la planche
          'e8:', 'lh t3, 0(s4)', 'addiu t1, zero, 23', 'andi a0, t3, 3', 'bne t8, t1, e9', 'addiu a0, a0, 1', 'move a0, zero',
          'e9:', f'lw t1, {FLB}(sp)', 'nop', 'beqz t1, e10', 'nop', 'lw t1, 0(t1)', 'nop', 'beqz t1, e10', 'nop', 'addiu a0, zero, 5',
          'e10:', 'jal mkrows', 'sw a0, 0x10(sp)', 'jal findk', 'lw a0, 0x10(sp)',
          # gommettes (v110) : signatures des 21 palettes -> SIGBUF ; zone RTEX gardée dans SAVEBUF ; images posées
          f'lui a0, {H(lab["rsig"])}', f'addiu a0, a0, {L(lab["rsig"])}', f'lui a1, {H(SIGBUF)}', 'jal 0x80029BE0',
          f'addiu a1, a1, {L(SIGBUF)}',
          f'lui a0, {H(lab["rtex"])}', f'addiu a0, a0, {L(lab["rtex"])}', f'lui a1, {H(SAVEBUF)}', 'jal 0x80029BE0',
          f'addiu a1, a1, {L(SAVEBUF)}',
          f'lui a0, {H(lab["rtex"])}', f'addiu a0, a0, {L(lab["rtex"])}', f'lui a1, {H(TEXBUF)}', 'jal 0x80029B7C',
          f'addiu a1, a1, {L(TEXBUF)}',
          'jal 0x800298B8', 'move a0, zero',                                    # DrawSync(0) : SIGBUF est lu
          f'lui t0, {H(SIGBUF)}', f'addiu t0, t0, {L(SIGBUF)}', f'lui t2, {SIG >> 16:#x}', f'ori t2, t2, {SIG & 0xffff:#x}',
          'move t3, zero', 'move t4, zero',
          'cm1:', 'lw t1, 0(t0)', 'addiu t0, t0, 4', 'bne t1, t2, cm2', 'addiu t5, zero, 1', 'sllv t5, t5, t4', 'or t3, t3, t5',
          'cm2:', 'addiu t4, t4, 1', 'slti t1, t4, 21', 'bnez t1, cm1', 'nop', f'sw t3, {CMK}(sp)',
          # étape 1 (tableau) ; RO = 1 sans planche perso (sa ligne n'est pas dessinée)
          f'sw zero, {PH}(sp)', f'lw t1, {CST}(sp)', 'nop', 'slti t1, t1, 0', 'j frame', f'sw t1, {RO}(sp)']
    # ---- genres permis dans la colonne s6 -> octets ROWS, s3 = nombre
    S += ['mkrows:', f'lw t1, {K}(sp)', f'addiu t0, sp, {ROWS}', 'beqz t1, mkn', 'addiu t1, zero, 4',
          'sb t1, 0(t0)', 'addiu t1, zero, 5', 'sb t1, 1(t0)', 'jr ra', 'addiu s3, zero, 2',      # mode Gray : SPECIAL, MAX
          'mkn:', 'move s3, zero', f'lw t1, {CST}(sp)', 'nop', 'bne t1, s6, mk1', 'nop',
          'sb zero, 0(t0)', 'addiu t0, t0, 1', 'addiu s3, s3, 1',
          'mk1:', 'addiu t1, zero, 1', 'sb t1, 0(t0)', 'addiu t1, zero, 2', 'sb t1, 1(t0)', 'addiu t1, zero, 3', 'sb t1, 2(t0)',
          'addiu t0, t0, 3', 'addiu s3, s3, 3', 'srlv t1, fp, s6', 'andi t1, t1, 1', 'beqz t1, mk2', 'addiu t1, zero, 4',
          'sb t1, 0(t0)', 'addiu t0, t0, 1', 'addiu s3, s3, 1',
          'mk2:', f'lw t1, {FLB}(sp)', 'nop', 'beqz t1, mk3', 'addiu t1, zero, 5', 'sb t1, 0(t0)', 'addiu s3, s3, 1',
          'mk3:', 'jr ra', 'nop']
    # ---- s2 = ligne du genre a0 (sinon du genre a0 - 1, ..., sinon 0)
    S += ['findk:', 'move s2, zero',
          'fk0:', 'bltz a0, fk9', 'move t0, zero',
          'fk1:', 'slt t1, t0, s3', 'beqz t1, fk3', 'addu t1, sp, t0', f'lbu t1, {ROWS}(t1)', 'nop', 'beq t1, a0, fk8', 'nop',
          'j fk1', 'addiu t0, t0, 1',
          'fk3:', 'j fk0', 'addiu a0, a0, -1',
          'fk8:', 'move s2, t0', 'fk9:', 'jr ra', 'nop']
    # ---- étiquette du jeu du genre t7 (a2 x, a3 y du haut, t8 = 10 choisie / 11) ; appelle le jeu : ra dans RA2
    S += ['glab:', f'sw ra, {RA2}(sp)', 'move a0, s0', 'move a1, s7', 'sw t8, 0x10(sp)', 'bnez t7, gl2', 'addiu t1, zero, 5',
          'jal 0x80070704', 'nop', 'j gl9', 'nop',
          'gl2:', 'beq t7, t1, gl3', 'addiu t1, t7, -1', 'jal 0x8007021C', 'sw t1, 0x14(sp)', 'j gl9', 'nop',
          'gl3:', 'xori t4, t8, 11', f'jal {MSP:#x}', f'addiu a3, a3, {MXY}',
          'gl9:', f'lw ra, {RA2}(sp)', 'move s7, v0', 'jr ra', 'nop']
    # ---- primitives (feuilles) : TILE (a0 x, a1 y, a2 l, a3 h, t0 couleur 0x60BBGGRR) ; POLY_FT4 (t4 motif, a1 x et a2 y
    # du centre, a3 demi-largeur, t3 demi-hauteur signée : < 0 = face du dessous, retournée ; t0 couleur 0x2CBBGGRR) ;
    # link : chaîne s7 (t8 = longueur << 24) en tête de l'entrée 10 de l'OT, s7 += taille
    S += ['tile:', 'sw t0, 4(s7)', 'addiu t1, a1, -120', 'sll t1, t1, 16', 'addiu t2, a0, -160', 'andi t2, t2, 0xFFFF',
          'or t1, t1, t2', 'sw t1, 8(s7)', 'sll t1, a3, 16', 'or t1, t1, a2', 'sw t1, 0xC(s7)', 'j link', 'lui t8, 0x0300']
    # planche debout (v109) : a3 = demi-longueur (verticale), t3 = demi-largeur signée (le tour) ; l'image est tournée
    # d'un quart de tour dans le sens des aiguilles : spatule (colonne u = 0) en haut, bord v = 0 à droite
    S += ['quad:', 'sw t0, 4(s7)', 'subu t5, a1, t3', 'addiu t5, t5, -160', 'addu t6, a1, t3', 'addiu t6, t6, -160',
          'subu t1, a2, a3', 'addiu t1, t1, -120', 'addu t2, a2, a3', 'addiu t2, t2, -120', 'sll t1, t1, 16', 'sll t2, t2, 16',
          'andi t5, t5, 0xFFFF', 'andi t6, t6, 0xFFFF',
          'or t0, t1, t5', 'sw t0, 8(s7)', 'or t0, t1, t6', 'sw t0, 0x10(s7)', 'or t0, t2, t5', 'sw t0, 0x18(s7)', 'or t0, t2, t6', 'sw t0, 0x20(s7)',
          # dd = d < 16 ? d : d - 16 ; u = (dd & 1) x 128 ; v = (dd >> 2) x 64 + 32 (dessous)
          'slti t9, t3, 0', 'sll t9, t9, 5', 'slti t5, t4, 16', 'move t6, t4', 'bnez t5, q3', 'nop', 'addiu t6, t4, -16',
          'q3:', 'andi t7, t6, 1', 'sll t7, t7, 7', 'srl t6, t6, 2', 'sll t6, t6, 6', 'addu t6, t6, t9', 'addiu t5, t6, 31',
          # sommets haut-gauche (u0, v0 + 31), haut-droit (u0, v0), bas-gauche (u0 + 127, v0 + 31), bas-droit (u0 + 127, v0)
          'sb t7, 0xC(s7)', 'sb t5, 0xD(s7)', 'sb t7, 0x14(s7)', 'sb t6, 0x15(s7)',
          'addiu t8, t7, 127', 'sb t8, 0x1C(s7)', 'sb t5, 0x1D(s7)', 'sb t8, 0x24(s7)', 'sb t6, 0x25(s7)',
          # palette (768, 491 + d) ; page 8 bits, x 768 / 896, y 0 / 256
          'addiu t5, t4, 491', 'sll t5, t5, 6', 'ori t5, t5, 48', 'sh t5, 0xE(s7)',
          'andi t5, t4, 2', 'addiu t5, t5, 0x8C', 'slti t6, t4, 16', 'bnez t6, q4', 'nop', 'addiu t5, t5, 0x10',
          'q4:', 'sh t5, 0x16(s7)', 'j link', 'lui t8, 0x0900']
    # gommettes (v110) : POLY_FT4 inclinée, centre (a1, a2) ; stks petite (mosaïque), stkb grande (planche du curseur)
    S += sticker('stks', SMW, SMH, STV + BIGH, TILT_S) + sticker('stkb', BIGW, BIGH, STV, TILT_B)
    S += ['link:', f'lw t1, {LOT}(sp)', 'lui t6, 0xFF', 'ori t6, t6, 0xFFFF', 'lw t5, 0(t1)', 'nop', 'and t7, t5, t6', 'or t7, t7, t8',
          'sw t7, 0(s7)', 'lui t2, 0xFF00', 'and t5, t5, t2', 'and t7, s7, t6', 'or t5, t5, t7', 'sw t5, 0(t1)',
          'srl t2, t8, 22', 'addiu t2, t2, 4', 'jr ra', 'addu s7, s7, t2']
    # ---- v0 = 64 cos(2 pi a0 / 128)
    S += ['cosv:', 'andi a0, a0, 127', 'slti t1, a0, 65', 'bnez t1, cv1', 'nop', 'addiu t1, zero, 128', 'subu a0, t1, a0',
          'cv1:', 'slti t1, a0, 33', f'lui t2, {H(lab["cos"])}', 'beqz t1, cv2', f'addiu t2, t2, {L(lab["cos"])}',
          'addu t2, t2, a0', 'lbu v0, 0(t2)', 'jr ra', 'nop',
          'cv2:', 'addiu t1, zero, 64', 'subu a0, t1, a0', 'addu t2, t2, a0', 'lbu v0, 0(t2)', 'nop', 'jr ra', 'subu v0, zero, v0']
    # ---- une image
    S += ['frame:', 'jal 0x8005DAC4', 'nop',
          'move a0, s0', 'lui a1, 0x8006', 'lw a1, -29172(a1)', 'jal 0x8005C2AC', 'addiu a2, zero, 12',
          'move a0, s0', 'move a1, v0', 'addiu a2, zero, 16', 'addiu a3, zero, 24', 'addiu t0, zero, 10', 'jal 0x8006ED18', 'sw t0, 0x10(sp)',
          'move s7, v0', 'lui t0, 0x8005', 'lw t0, 0x7420(t0)', 'addiu t1, zero, 3', 'bne t0, t1, f1', 'move a0, s0',
          'move a1, s7', 'addiu a2, zero, 16', 'addiu a3, zero, 32', 'addiu t0, zero, 10', 'sw t0, 0x10(sp)', 'sw s1, 0x14(sp)',
          'addiu t0, zero, 1', 'jal 0x8005CEF8', 'sw t0, 0x18(sp)', 'move s7, v0',
          # bannière du style de la case
          'f1:', f'lw t1, {K}(sp)', 'nop', 'bnez t1, f1b', 'move a0, s0', 'move a1, s7', f'addiu a2, zero, {BNX}', f'addiu a3, zero, {BNY}', 'addiu t0, zero, 10', 'sw t0, 0x10(sp)',
          'jal 0x80070450', 'sw s6, 0x14(sp)', 'move s7, v0',
          # entrée 10 de l'OT courante : *(ots + 20 i + 4) + 40
          'f1b:', 'jal 0x8002E228', 'nop', 'sll t0, v0, 2', 'addu t0, t0, v0', 'sll t0, t0, 2', 'addu t0, t0, s0', 'lw t0, 4(t0)', 'nop',
          'addiu t0, t0, 40', f'sw t0, {LOT}(sp)',
          # temps (VSync(-1)) ; genre de la case (DG) et son étiquette en haut à droite
          'jal 0x8003BE30', 'addiu a0, zero, -1', f'sw v0, {TT}(sp)',
          'addu t0, sp, s2', f'lbu t7, {ROWS}(t0)', f'addiu a2, zero, {TLX}', f'sw t7, {DG}(sp)', f'addiu a3, zero, {TLY}',
          'jal glab', 'addiu t8, zero, 10',
          f'lw t0, {PH}(sp)', 'nop', 'bnez t0, dsg', 'nop']
    # ==== étape 1 : le tableau
    # en-têtes des colonnes : couleur 1 (blanc 127) pour la colonne du curseur, 0 (gris 76) pour les autres ; même chose
    # pour les étiquettes des lignes et la case MAX (v109)
    S += [f'lw t1, {K}(sp)', 'nop', 'bnez t1, hdg', 'nop']
    for s, h in enumerate(HEADS):
        x = CX0 + CXP * s - 4 * len(h)
        S += [f'xori t1, s6, {s}', 'sltiu t1, t1, 1'] + text(lab[f's_h{s}'], x, HY, 't1')
    # mode Gray : leur nom au-dessus de la colonne du milieu, en blanc
    S += ['j hd9', 'nop', 'hdg:', f'lui t2, {H(lab["gst6"])}', f'addiu t2, t2, {L(lab["gst6"])}', 'bne t1, t2, hg5', 'addiu t1, zero, 1']
    S += text(lab['s_snow'], CX0 + CXP - 4 * 7, HY, 't1') + ['j hd9', 'nop', 'hg5:']
    S += text(lab['s_gray'], CX0 + CXP - 4 * 4, HY, 't1') + ['hd9:']
    # étiquettes des lignes TYPE-1..3, SPECIAL : police 1, comme les en-têtes (v109 ; avant : les images du jeu, plus
    # grosses et orange). RO vaut toujours 1 (plus de ligne perso depuis v108) : y fixes. La ligne MAX n'a pas
    # d'étiquette : sa case unique, au milieu, porte « MAX ».
    for g in range(1, 5):
        if g == 1: S += [f'lw t1, {K}(sp)', 'nop', 'bnez t1, rl4', 'nop']
        if g == 4: S += ['rl4:']
        S += [f'lw t1, {DG}(sp)', 'nop', f'xori t1, t1, {g}', 'sltiu t1, t1, 1'] + text(lab[f's_l{g - 1}'], LX, Y0 + RH * (g - 1) + LTY, 't1')
    # cases : boucle des colonnes (styles LO .. HI - 1), puis retour à celle du curseur
    S += [f'sw s6, {CUR}(sp)', f'lw t0, {LO}(sp)', 'nop', f'sw t0, {COL}(sp)',
          'col:', f'lw s6, {COL}(sp)', f'lw t1, {HI}(sp)', 'nop', 'slt t0, s6, t1', 'beqz t0, cold', 'nop',
          'jal mkrows', f'sw zero, {LI}(sp)'] + colx('t1') + [f'sw t1, {CXS}(sp)',
          # SPECIAL verrouillée : LOCKED
          'srlv t1, fp, s6', 'andi t1, t1, 1', 'bnez t1, row', 'addiu t7, zero, 4'] + rowy('t2', 't7') + [
          f'addiu t2, t2, 5', 'sw t2, 0x10(sp)', f'lw a3, {CXS}(sp)', f'lui a2, {H(lab["s_lock"])}', f'addiu a2, a2, {L(lab["s_lock"])}',
          'addiu a3, a3, -24', 'move a0, s0', 'move a1, s7', 'sw zero, 0x14(sp)', f'addiu t0, zero, {FONT}', 'jal 0x8005E784',
          'sw t0, 0x18(sp)', 'move s7, v0', 'j row', 'nop',
          'coln:', f'lw t0, {COL}(sp)', 'nop', 'addiu t0, t0, 1', 'j col', f'sw t0, {COL}(sp)',
          # ligne MAX : une seule case, au milieu du tableau, marquée « MAX » (v109 ; le style reste celui de la colonne
          # d'où l'on vient, montré par la bannière ; Gauche / Droite le changent)
          # (cadre gris quand le curseur n'y est pas : le cadre jaune du curseur prend sa place)
          'cold:', f'lw t1, {FLB}(sp)', 'nop', 'beqz t1, cold2', 'nop'] + maxx('t4') + [
          f'lw t1, {DG}(sp)', 'addiu t4, t4, -12', 'xori t1, t1, 5', 'sltiu t1, t1, 1'] + text(lab['s_max'], 't4', Y0 + RH * 4 + LTY, 't1') + [
          f'lw t1, {DG}(sp)', 'addiu t0, zero, 5', 'beq t1, t0, cold2', 'nop'] + maxx('t1') + [f'sw t1, {CXS}(sp)', f'addiu t2, zero, {Y0 + RH * 4}',
          f'sw t2, {LY}(sp)'] + box(MAXBOX) + [
          'cold2:', f'lw s6, {CUR}(sp)', 'jal mkrows', 'nop', 'j cursor', 'nop']
    # lignes d'une colonne : y (LY), case du curseur (SEL), stats du jeu (PT), trois mini-barres ; pas la ligne MAX
    S += ['row:', f'lw t9, {LI}(sp)', 'nop', 'slt t0, t9, s3', 'beqz t0, coln', 'addu t0, sp, t9', f'lbu t7, {ROWS}(t0)', 'nop',
          'addiu t0, zero, 5', 'beq t7, t0, rnx', 'nop',
          f'sw t7, {LK}(sp)'] + rowy('t2', 't7') + [f'sw t2, {LY}(sp)',
          f'lw t1, {CUR}(sp)', 'move t0, zero', 'bne s6, t1, rs1', 'nop', 'bne t9, s2, rs1', 'nop', 'addiu t0, zero, 1',
          'rs1:', f'sw t0, {SEL}(sp)'] + statp('t7', 'spr') + [f'sw t5, {PT}(sp)']
    for n in range(3):
        S += [f'lw t5, {PT}(sp)', 'nop', f'lh t1, {2 * n}(t5)', 'nop',
              'sll a2, t1, 3', 'subu a2, a2, t1',
              f'lui t0, {BARC[n] >> 16:#x}', f'ori t0, t0, {BARC[n] & 0xffff:#x}', f'lw t1, {SEL}(sp)', 'lui t2, 0x7F', f'bnez t1, rc{n}',
              'ori t2, t2, 0x7F7F', 'srl t0, t0, 1', 'and t0, t0, t2',
              f'rc{n}:', 'lui t1, 0x6000', 'or t0, t0, t1',
              f'lw a0, {CXS}(sp)', f'lw a1, {LY}(sp)', f'addiu a0, a0, -{BW}', f'addiu a1, a1, {-5 + 4 * n}', 'jal tile', 'addiu a3, zero, 3',
              f'lw a0, {CXS}(sp)', f'lw a1, {LY}(sp)', f'addiu a0, a0, -{BW}', f'addiu a1, a1, {-5 + 4 * n}', f'addiu a2, zero, {2 * BW}',
              f'lui t0, {BT >> 16:#x}', f'ori t0, t0, {BT & 0xffff:#x}', 'jal tile', 'addiu a3, zero, 3']
    S += ['rnx:', f'lw t9, {LI}(sp)', 'nop', 'addiu t9, t9, 1', 'j row', f'sw t9, {LI}(sp)']
    # cadre de la case du curseur (MAX : la case du milieu)
    S += ['cursor:', f'lw t7, {DG}(sp)'] + colx('t1') + ['addiu t0, zero, 5', 'bne t7, t0, cu1', 'nop'] + maxx('t1') + [
          'cu1:', f'sw t1, {CXS}(sp)'] + rowy('t2', 't7') + [f'sw t2, {LY}(sp)']
    S += box(FRAME)
    # stats de la case en grand : étiquette du jeu + barre en dégradé (9 x valeur ; MAX : 10)
    S += ['stats:', f'lw t7, {DG}(sp)', 'nop'] + statp('t7', 'sps') + [f'sw t5, {PT}(sp)', f'sw zero, {LI}(sp)',
          'st2:', f'lw t9, {LI}(sp)', f'addiu t0, zero, {SBP}', 'mult t9, t0', 'mflo a2', 'lui t8, 0x8008', 'sll t0, t9, 1', 'addu t0, t0, t8',
          'lh t0, -12216(t0)', f'addiu a2, a2, {SBX}', f'addiu a3, zero, {SBY}', 'move a0, s0', 'move a1, s7', 'jal 0x8005CC78', 'sw t0, 0x10(sp)',
          'move s7, v0',
          f'lw t9, {LI}(sp)', f'lw t5, {PT}(sp)', 'sll t0, t9, 1', 'addu t5, t5, t0', 'lh t1, 0(t5)', f'lw t7, {DG}(sp)', 'addiu t0, zero, 5',
          'bne t7, t0, st3', 'nop', 'addiu t1, zero, 10',
          'st3:', 'sll t0, t1, 3', 'addu t1, t1, t0', 'sw t1, 0x10(sp)', 'addiu t0, zero, 1', 'sw t0, 0x14(sp)',
          'lui t8, 0x8008', 'sll t0, t9, 3', 'addu t0, t0, t8', 'addiu t0, t0, -12124', 'sw t0, 0x18(sp)',
          f'addiu t0, zero, {SBP}', 'mult t9, t0', 'mflo a2', f'addiu a3, zero, {SBY}', f'addiu a2, a2, {SBX}', 'move a0, s0', 'jal 0x8005C6F4', 'move a1, s7',
          'move s7, v0', f'lw t9, {LI}(sp)', 'nop', 'addiu t9, t9, 1', f'sw t9, {LI}(sp)', 'slti t0, t9, 3', 'bnez t0, st2', 'nop',
          'j pad', 'nop']
    # ==== étape 2 : la mosaïque des 21 places (planches debout), ligne = style, colonne = design (7e : SPECIAL), puis la
    # planche du curseur (DI) en grand à droite
    # gommettes CUSTOM d'abord (v110) : posées en tête de l'entrée 10 avant les planches, elles sont dessinées après
    # elles, donc par-dessus ; la grande si la planche du curseur est perso, puis une petite par place perso
    S += ['dsg:', f'lw t9, {DI}(sp)', f'lw t1, {CMK}(sp)', 'nop', 'srlv t1, t1, t9', 'andi t1, t1, 1', 'beqz t1, ds1', 'nop',
          f'addiu a1, zero, {PVX + BDX}', 'jal stkb', f'addiu a2, zero, {PVY + BDY}',
          'ds1:', f'sw zero, {LI}(sp)',
          'ds2:', f'lw t9, {LI}(sp)', f'lw t1, {CMK}(sp)', 'slti t2, t9, 21', 'beqz t2, dsg0', 'srlv t1, t1, t9',
          'andi t1, t1, 1', 'beqz t1, ds3', 'nop', 'jal rc', 'move a0, t9',
          f'addiu t1, zero, {GXP}', 'mult t4, t1', 'mflo a1', f'addiu a1, a1, {GX0 + SDX}', 'slti t1, t4, 6', 'bnez t1, ds4',
          f'addiu t1, zero, {GYP}', f'addiu a1, a1, {GAP}',
          'ds4:', 'mult t3, t1', 'mflo a2', 'jal stks', f'addiu a2, a2, {GY0 + SDY}',
          'ds3:', f'lw t9, {LI}(sp)', 'nop', 'addiu t9, t9, 1', 'j ds2', f'sw t9, {LI}(sp)']
    S += ['dsg0:', f'sw zero, {LI}(sp)',
          'dgl:', f'lw t9, {LI}(sp)', 'nop', 'slti t1, t9, 21', 'beqz t1, dgp', 'nop',
          'jal rc', 'move a0, t9',
          f'addiu t1, zero, {GXP}', 'mult t4, t1', 'mflo a1', f'addiu a1, a1, {GX0}', 'slti t1, t4, 6', 'bnez t1, dg1', 'nop',
          f'addiu a1, a1, {GAP}',
          'dg1:', f'addiu t1, zero, {GYP}', 'mult t3, t1', 'mflo a2', f'addiu a2, a2, {GY0}',
          f'addiu a3, zero, {GHH}', f'addiu t3, zero, {GHW}', f'lw t1, {DI}(sp)', f'lui t0, {OFF >> 16 | 0x2C00:#x}', f'ori t0, t0, {OFF & 0xffff:#x}',
          'bne t9, t1, dg2', 'nop', f'addiu a3, a3, {GCH}', f'addiu t3, t3, {GCW}', f'lui t0, {ON >> 16 | 0x2C00:#x}', f'ori t0, t0, {ON & 0xffff:#x}',
          # tour : demi-largeur x cos((temps + SPIN x i) & 127)
          'dg2:', f'lw a0, {TT}(sp)', 'sll t1, t9, 1', 'addu t1, t1, t9', 'sll t1, t1, 1', 'addu a0, a0, t1', 'jal cosv', 'nop',
          'mult t3, v0', 'mflo t3', 'sra t3, t3, 6', 'jal quad', 'move t4, t9',
          f'lw t9, {LI}(sp)', 'nop', 'addiu t9, t9, 1', 'j dgl', f'sw t9, {LI}(sp)',
          # la planche du curseur en grand, au même angle que dans la mosaïque
          'dgp:', f'lw t9, {DI}(sp)', f'lw a0, {TT}(sp)', 'sll t1, t9, 1', 'addu t1, t1, t9', 'sll t1, t1, 1', 'jal cosv', 'addu a0, a0, t1',
          f'addiu t3, zero, {PHW}', 'mult t3, v0', 'mflo t3', 'sra t3, t3, 6', f'addiu a1, zero, {PVX}', f'addiu a2, zero, {PVY}',
          f'addiu a3, zero, {PHH}', f'lui t0, {ON >> 16 | 0x2C00:#x}', f'ori t0, t0, {ON & 0xffff:#x}', 'jal quad', 'move t4, t9',
          'j pad', 'nop']
    assert SPIN == 6
    # ---- place a0 (0..20) -> t3 = ligne (style), t4 = colonne (design 0..5, 6 = SPECIAL) ; feuille (t1, t2)
    S += ['rc:', 'slti t1, a0, 18', 'bnez t1, rc1', 'addiu t2, zero, 6', 'addiu t3, a0, -18', 'jr ra', 'addiu t4, zero, 6',
          'rc1:', 'divu a0, t2', 'mflo t3', 'mfhi t4', 'jr ra', 'nop']
    # ---- fin de l'image, manette
    S += ['pad:', 'lui at, 0x8006', 'sw s7, -29172(at)', 'jal 0x8005BFD0', 'move a0, s0',
          'lui t0, 0x8005', 'lw t0, 0x7420(t0)', 'addiu t1, zero, 3', 'bne t0, t1, pd1', 'addiu t1, zero, 1', 'bne s1, t1, pd1', 'lui t0, 0x8008',
          'lhu t1, -11896(t0)', 'lhu t2, -11904(t0)', 'lhu t3, -11900(t0)', 'sh t1, -11898(t0)', 'sh t2, -11906(t0)', 'sh t3, -11902(t0)',
          'pd1:', 'lui t0, 0x8008', 'lhu s7, -11898(t0)', 'lhu t9, -11902(t0)', f'lw t8, {PH}(sp)', f'lw t7, {DG}(sp)',
          'andi t1, s7, 0x40', 'bnez t8, dpad', 'nop',
          # tableau : X -> la mosaïque des 21 places (toutes les planches posées, quel que soit leur style ; v109),
          # curseur DI = motif actuel
          'beqz t1, pd2', 'andi t1, s7, 0x30', f'lw t0, {K}(sp)', 'nop', 'bnez t0, pxg', 'nop',
          f'lw t4, {M}(sp)', 'addiu t0, zero, 1', f'sw t4, {DI}(sp)', f'sw t0, {PH}(sp)'] + sound(4) + ['j frame', 'nop',
          'pd2:', 'beqz t1, pd3', 'nop'] + sound(5) + ['j out', 'move v0, zero',
          # Haut / Bas (répétition) : ligne
          'pd3:', 'andi t1, t9, 0x1000', 'beqz t1, pd4', 'andi t1, t9, 0x4000', 'addiu s2, s2, -1', 'bgez s2, pdm', 'nop', 'addiu s2, s3, -1', 'j pdm', 'nop',
          'pd4:', 'beqz t1, pd5', 'nop', 'addiu s2, s2, 1', 'slt t1, s2, s3', 'bnez t1, pdm', 'nop', 'move s2, zero',
          'pdm:'] + sound(1) + ['j frame', 'nop',
          # Gauche / Droite : colonne (style), en gardant le genre de la ligne
          'pd5:', 'andi t1, s7, 0xA000', 'beqz t1, frame', f'lw t2, {HI}(sp)', f'lw t3, {LO}(sp)', 'nop', 'subu t0, t2, t3', 'slti t0, t0, 2',
          'bnez t0, frame', 'andi t1, s7, 0x2000', 'beqz t1, pd6', 'addiu s6, s6, -1', 'addiu s6, s6, 2',
          'pd6:', 'slt t0, s6, t3', 'beqz t0, pd6b', 'nop', 'addiu s6, t2, -1',
          'pd6b:', 'slt t0, s6, t2', 'bnez t0, pd6c', 'nop', 'move s6, t3',
          'pd6c:', 'jal mkrows', 'sw t7, 0x10(sp)', 'jal findk', 'lw a0, 0x10(sp)'] + sound(2) + ['j frame', 'nop']
    # mosaïque : X valide (M = motif choisi), Triangle / Rond revient au tableau ; Haut / Bas changent de ligne (style),
    # Gauche / Droite de colonne, en boucle
    S += ['dpad:', 'beqz t1, dp2', f'lw t4, {DI}(sp)', 'j px', f'sw t4, {M}(sp)',
          'dp2:', 'andi t1, s7, 0x30', 'beqz t1, dp3', 'nop', f'sw zero, {PH}(sp)'] + sound(5) + ['j frame', 'nop',
          'dp3:', f'lw a0, {DI}(sp)', 'jal rc', 'nop', 'move t5, zero',
          'andi t1, t9, 0x1000', 'beqz t1, dp4', 'nop', 'addiu t3, t3, 2', 'addiu t5, zero, 1',
          'dp4:', 'andi t1, t9, 0x4000', 'beqz t1, dp5', 'nop', 'addiu t3, t3, 1', 'addiu t5, zero, 1',
          'dp5:', 'andi t1, s7, 0x8000', 'beqz t1, dp6', 'nop', 'addiu t4, t4, 6', 'addiu t5, zero, 1',
          'dp6:', 'andi t1, s7, 0x2000', 'beqz t1, dp7', 'nop', 'addiu t4, t4, 1', 'addiu t5, zero, 1',
          # ligne % 3, colonne % 7 (deux instructions entre mfhi et la division suivante)
          'dp7:', 'beqz t5, frame', 'addiu t1, zero, 3', 'divu t3, t1', 'mfhi t3', 'addiu t1, zero, 7', 'nop', 'divu t4, t1', 'mfhi t4',
          # place = colonne < 6 ? 6 x ligne + colonne : 18 + ligne
          'slti t1, t4, 6', 'bnez t1, dp8', 'sll t2, t3, 1', 'j dp9', 'addiu t0, t3, 18',
          'dp8:', 'addu t2, t2, t3', 'sll t2, t2, 1', 'addu t0, t2, t4',
          'dp9:', f'sw t0, {DI}(sp)'] + sound(3) + ['j frame', 'nop']
    # X : planche et motif dans les cases de travail, drapeau MAX, 1 (t7 = genre 1..5 ; plus de planche perso, v108)
    S += ['px:', 'sll t1, s6, 2', 'addiu t0, zero, 5', 'bne t7, t0, px2', 'nop',
          'srlv t3, fp, s6', 'andi t3, t3, 1', 'addiu t3, t3, 2', 'j pxw', 'addu t1, t1, t3',
          'px2:', 'addu t1, t1, t7', 'addiu t1, t1, -1',
          'pxw:', f'lw t2, {M}(sp)', 'sh t1, 0(s4)', 'sh t2, 0(s5)', f'lw t0, {FLB}(sp)', 'xori t1, t7, 5', 'beqz t0, px9', 'sltiu t1, t1, 1', 'sw t1, 0(t0)',
          'px9:'] + sound(4) + ['j out', 'addiu v0, zero, 1',
          # mode Gray : X écrit seulement le drapeau MAX (1 sur MAX, 0 sur leur planche)
          'pxg:', f'lw t0, {FLB}(sp)', 'xori t1, t7, 5', 'sltiu t1, t1, 1', 'beqz t0, px9', 'nop', 'j px9', 'sw t1, 0(t0)',
          # ra d'abord : `jr ra` juste après `lw ra` lirait l'ancien ra (délai de chargement du R3000)
          # zone RTEX rendue telle qu'elle était (v110 ; v0 gardé dans CMK le temps des appels)
          'out:', f'sw v0, {CMK}(sp)', f'lui a0, {H(lab["rtex"])}', f'addiu a0, a0, {L(lab["rtex"])}', f'lui a1, {H(SAVEBUF)}',
          'jal 0x80029B7C', f'addiu a1, a1, {L(SAVEBUF)}', 'jal 0x800298B8', 'move a0, zero', f'lw v0, {CMK}(sp)',
          f'lw ra, {SAVE + 36}(sp)'] + [f'lw {r}, {SAVE + 4 * i}(sp)' for i, r in enumerate('s0 s1 s2 s3 s4 s5 s6 s7 fp'.split())] + ['jr ra', f'addiu sp, sp, {FR}']
    S += ['out0:', 'move v0, zero', f'lw ra, {SAVE + 36}(sp)'] + [f'lw {r}, {SAVE + 4 * i}(sp)' for i, r in enumerate('s0 s1 s2 s3 s4 s5 s6 s7 fp'.split())] + \
         ['jr ra', f'addiu sp, sp, {FR}']
    # ---- hub (v125), à la place de `lh v0, 0x7408(at)` (0x8005B440) : v0 = rider du joueur, sauf Gray / Snowman du
    # joueur 1 avec la ligne MAX (mêmes tests que FLB) : 0, que le `slti v0, v0, 5` du jeu laisse passer
    S += ['hubok:', 'lh v0, 0x7408(at)', 'lui t0, 0x8005', 'bne at, t0, hk9', 'addiu t1, v0, -5', 'sltiu t1, t1, 2', 'beqz t1, hk9',
          f'lui t0, {H(MAXB_SITE)}', f'lw t1, {L(MAXB_SITE)}(t0)', f'lui t2, {MAXB_ORIG >> 16:#x}', f'ori t2, t2, {MAXB_ORIG & 0xffff:#x}',
          'beq t1, t2, hk9', 'lui t0, 0x8003', f'lw t1, {OVH_LW - 0x80030000}(t0)', 'ori t3, zero, 0x8C28', 'srl t2, t1, 16',
          'bne t2, t3, hk9', 'nop', 'move v0, zero',
          'hk9:', 'jr ra', 'nop']
    return S


BR = {'b', 'beq', 'bne', 'beqz', 'bnez', 'blez', 'bgtz', 'bltz', 'bgez', 'j', 'jal', 'jr'}


def ranges():
    """trous libres de [DEAD[0], DATA) : mots consécutifs hors PROTECT et hors RESERVED (tampons des gommettes, v110)"""
    out = []; a = DEAD[0]
    res = lambda x: any(r0 <= x < r1 for r0, r1 in RESERVED)
    while a < DATA:
        if a in PROTECT or res(a): a += 4; continue
        b = a
        while b < DATA and b not in PROTECT and not res(b): b += 4
        out.append((a, b)); a = b
    return out


def place(src):
    """pose le code dans les trous ; un `j` + `nop` relie deux morceaux, jamais entre un saut et son créneau"""
    units = []; pend = []; i = 0
    lines = [l for l in src if l.strip()]
    while i < len(lines):
        l = lines[i]
        if l.endswith(':'): pend.append(l); i += 1; continue
        u = [l]
        if l.split()[0] in BR: u.append(lines[i + 1]); i += 1
        assert not u[-1].endswith(':'), l
        units.append((pend, u)); pend = []; i += 1
    R = ranges(); ri = 0; pc = R[0][0]; chunks = [(pc, [])]; n = 0
    for k, (lab, u) in enumerate(units):
        last = k == len(units) - 1
        while pc + 4 * (len(u) + (0 if last else 2)) > R[ri][1]:
            ri += 1; pc = R[ri][0]; chunks[-1][1].extend([f'j {pc:#x}', 'nop']); chunks.append((pc, []))
        chunks[-1][1].extend(lab + u); pc += 4 * len(u); n += len(u)
    # étiquettes : une passe à blanc par morceau (les adresses ne dépendent pas des étiquettes)
    labels = {}
    for org, ch in chunks:
        _, lb = asm([x if x.endswith(':') else 'nop' for x in ch], org); labels.update({k: v for k, v in lb.items()})
    return chunks, labels


def code(lab):
    chunks, labels = place(source(lab))
    syms = dict(lab); syms.update(labels)
    out = []
    for org, ch in chunks:
        c, _ = asm(ch, org, syms); out += c
    for a, _ in out: assert a not in PROTECT and DEAD[0] <= a < DATA and not any(r0 <= a < r1 for r0, r1 in RESERVED), hex(a)
    return out, syms


# ---- MODE_SEL : l'écran OPTIONS du jeu sans BOARD EDIT (v108)
# func_80064C10 (écran OPTIONS) : grille de 2 colonnes, curseur 0 VOLUME, 1 BOARD EDIT, 2 RANKING, 3 YOUR NAME,
# 4 AUTO SAVE ; func_80064E5C dessine les étiquettes (BOARD EDIT : func_80065878, son seul appel en 0x80064EA8) ;
# func_8006617C (seul appel 0x80064D3C) déplace le curseur ; X saute par la table 0x800702C0 (case 1 : BDEDIT).
OPT_DRAW, OPT_DRAW_ORIG = 0x80064EA8, 0x0C01961E          # jal func_80065878 (BOARD EDIT) -> nop
OPT_NAV, OPT_NAV_END = 0x8006617C, 0x80066318             # func_8006617C, réécrite à sa place
OPT_JT, OPT_LOOP = 0x800702C0, 0x80064C54                 # table des 6 cases ; retour à la boucle (rien)
# déplacements (Haut, Bas, Droite, Gauche) depuis les cases 0..5 : la colonne de droite n'a plus que YOUR NAME
#   VOLUME            Droite -> YOUR NAME ; Haut / Bas depuis YOUR NAME -> VOLUME / AUTO SAVE
#   RANKING  YOUR NAME
#   AUTO SAVE
NAV = [(4, 3, 0, 0, 2, 3), (2, 3, 4, 4, 0, 3), (3, 3, 3, 3, 4, 3), (0, 0, 2, 2, 4, 4)]


def nav_source():
    """func_8006617C(curseur) : X -> curseur | 0x8000 (son 4), flèches -> NAV (son 0), Triangle / Rond -> | 0x4000 (son 5)"""
    tab = OPT_NAV_END - 32
    S = ['nav:', 'addiu sp, sp, -0x18', 'sw s0, 0x10(sp)', 'move s0, a0', 'sw ra, 0x14(sp)',
         'lui t0, 0x8008', 'lhu t2, 0x32C2(t0)', 'nop',
         'andi t1, t2, 0x40', 'beqz t1, nv1', 'nop', 'addiu a0, zero, 4', 'jal 0x80015BFC', 'addiu a1, zero, 0x7f',
         'j nvo', 'ori v0, s0, 0x8000',
         'nv1:', 'andi t1, t2, 0x1000', 'bnez t1, nvd', 'move t3, zero',
         'andi t1, t2, 0x4000', 'bnez t1, nvd', 'addiu t3, zero, 8',
         'andi t1, t2, 0x2000', 'bnez t1, nvd', 'addiu t3, zero, 16',
         'andi t1, t2, 0x8000', 'bnez t1, nvd', 'addiu t3, zero, 24',
         'andi t1, t2, 0x30', 'beqz t1, nvo', 'move v0, s0',
         'addiu a0, zero, 5', 'jal 0x80015BFC', 'addiu a1, zero, 0x7f', 'j nvo', 'ori v0, s0, 0x4000',
         'nvd:', 'andi t4, s0, 7', 'addu t3, t3, t4', f'lui t4, {H(tab)}', 'addu t4, t4, t3', f'lbu s0, {L(tab)}(t4)',
         'move a0, zero', 'jal 0x80015BFC', 'addiu a1, zero, 0x7f', 'move v0, s0',
         'nvo:', 'sll v0, v0, 16', 'sra v0, v0, 16', 'lw ra, 0x14(sp)', 'lw s0, 0x10(sp)', 'jr ra', 'addiu sp, sp, 0x18']
    c, _ = asm(S, OPT_NAV)
    assert c[-1][0] + 4 <= tab
    tb = b''.join(bytes(row) + bytes(2) for row in NAV)
    return c + [(tab + i, struct.unpack_from('<I', tb, i)[0]) for i in range(0, 32, 4)]


def options_ops(disc):
    d = disc.read_file('/MODE_SEL.BIN')
    w = lambda a: struct.unpack_from('<I', d, a - OVL)[0]
    assert w(OPT_DRAW) == OPT_DRAW_ORIG and w(OPT_NAV) == 0x3C038008 and w(OPT_NAV_END - 8) == 0x03E00008
    assert w(OPT_JT + 4) == 0x80064DB8 and w(OPT_JT + 20) == 0x80064E24
    out = [['w', '/MODE_SEL.BIN', OPT_DRAW - OVL, OPT_DRAW_ORIG, 0]]
    out += [['w', '/MODE_SEL.BIN', a - OVL, w(a), n] for a, n in nav_source()]
    out += [['w', '/MODE_SEL.BIN', OPT_JT + k - OVL, w(OPT_JT + k), OPT_LOOP] for k in (4, 20)]   # cases 1 et 5 : rien
    return out


def ops(disc):
    d = disc.read_file(MS)
    w = lambda a: struct.unpack_from('<I', d, a - OVL)[0]
    assert w(CALL1) == CALL1_ORIG and w(CALL2) == CALL2_ORIG and w(CALL1 + 4) == 0x02002821 and w(CALL2 + 4) == 0x02002821
    assert w(SPECIAL_SITE) == SPECIAL_ORIG and w(MAXB_SITE) == MAXB_ORIG
    db, lab = data()
    c, l = code(lab)
    assert DATA + len(db) <= DATA_END
    out = [['w', MS, a - OVL, w(a), n] for a, n in c]
    out += [['w', MS, DATA + i - OVL, w(DATA + i), struct.unpack_from('<I', db, i)[0]] for i in range(0, len(db), 4)]
    tx = stickers()       # images des gommettes (v110), dans leur trou réservé
    assert TEXBUF + len(tx) <= RESERVED[1][1] and SIGBUF + 84 <= RESERVED[0][1]
    out += [['w', MS, TEXBUF + i - OVL, w(TEXBUF + i), struct.unpack_from('<I', tx, i)[0]] for i in range(0, len(tx), 4)]
    out.append(['w', MS, CALL1 - OVL, CALL1_ORIG, (3 << 26) | ((l['blist'] >> 2) & 0x3ffffff)])
    out.append(['w', MS, CALL2 - OVL, CALL2_ORIG, 0x24020001])
    assert w(HUB_SITE) == HUB_ORIG and w(HUB_SITE + 4) == 0 and w(HUB_SITE + 8) == 0x28420005   # lh ; nop ; slti v0, v0, 5
    out.append(['w', MS, HUB_SITE - OVL, HUB_ORIG, (3 << 26) | ((l['hubok'] >> 2) & 0x3ffffff)])   # v125 : Gray, Snowman
    return out + options_ops(disc)


if __name__ == '__main__':
    db, lab = data(); c, l = code(lab)
    print(len(c), 'mots', 'données', len(db), {k: hex(l[k]) for k in ('blist', 'frame', 'pad', 'stats')}, 'trous', len(ranges()))
