# Plusieurs sauvegardes de Compétition (mod `saves`, demande du propriétaire : « on devrait pouvoir faire plusieurs
# sauvegardes non ? personnage / points / type de compétition »).
#
# Le jeu n'a qu'une sauvegarde de Compétition : le bloc de 0xC4 octets du fichier de la carte mémoire
# bu00:BESCES-00992SAVE0 (8 Ko, un bloc de carte ; voir docs/progression.md, « Le fichier en détail »), en 0xBB4, sa
# somme de contrôle dans l'en-tête (0x218). Le mod en garde QUATRE dans ce même fichier, toujours de vraies
# sauvegardes de carte PS1 :
#   - case 1 = le bloc du jeu (0xBB4) : les sauvegardes du jeu d'origine et des Remix jusqu'à v116 sont la case 1 ;
#   - cases 2 à 4 = la place libre du fichier (0xC78..0x1FFF, jamais écrite par le jeu, gardée par toutes ses écritures
#     qui relisent et réécrivent le fichier entier, exe 0x80018B5C) : en 0xC78 + 0xC8·(k - 2), [u32 somme du bloc
#     (exe 0x80018320, celle du jeu)][bloc de 0xC4 octets, le même que celui du jeu]. La dernière finit en 0xED0.
# Au LOAD (écran des modes, COMPETITION > LOAD) et au SAVE (menu de manche du Boarder Cross), un choix de case, dans la
# police des boîtes de dialogue du jeu, sur la bande bleue de « Now loading! » agrandie : par case, le rider, le type
# (NORMAL, HARD en rouge, MIRROR en bleu, ou les deux), la manche à jouer (« Round 2/10 » : 10 manches en HARD, 9
# sinon) et les points (somme des places de l'équipe du rider, table du jeu 0x80010CD4) ; une case vide : EMPTY.
# Manette seulement : Haut / Bas, Croix = OK (aussi Start au SAVE, comme le jeu), Rond (ou Triangle) = annuler.
# Écran REMIX, onglet COMP : MULTIPLE SAVES (4 SLOTS) (ligne 48 = bit 15 de 0x80057442, bit à 1 = coupé : le jeu ne
# lit que les bits 0..2 de ce mot, les planches SPECIAL ; sauvegardé avec la progression, INIT du Remix y met 0xFF :
# actif). Coupé : les crochets rendent la main au code du jeu, comme le jeu d'origine (une seule sauvegarde, case 1).
#
# Lecture de la carte (`card`, copie de exe 0x8001961C, le LOAD du jeu) : 0x80017A04 / 0x80017C9C / 0x80017E34 (carte,
# formatage), open / seek 0x200 / read 0xD00 octets (fichier 0x200..0xEFF, multiples de 128) / close, 0x80017B38.
#   - résumé (a0 = 0) : en-tête vérifié (« CB2ASAVE », sa somme), case 1 si l'offset 0x210 vaut 0x9B4 et la somme du
#     bloc celle de 0x218, cases 2..4 par leur propre somme ; statut 0 fichier lu, 1 pas de fichier, < 0 carte absente
#     (-1), non formatée (-2), erreur (-6).
#   - chargement d'une case k > 1 (MODE_SEL seulement) : comme le jeu, 0x80019724 (en-tête) puis 0x800197EC(a0, bloc)
#     qui ne lit que la somme en a0 + 0x18 : a0 = la case - 0x18. Rend 1 (chargée), 0 ou < 0 (erreur), comme le jeu.
# MODE_SEL (la boîte de dialogue de la carte, func 0x80067E28 ; état 0x8007222C, 5 = LOAD ; tables indexées par
# état + 7 : dessin 0x80070568, action 0x800705B8) :
#   - action de l'état 5 (0x800684BC, `jal 0x8001961C`) -> `ld_act` : 1re fois, le résumé ; s'il n'y a pas de fichier,
#     pas de case pleine ou une erreur de carte : le LOAD du jeu (ses messages). Sinon le choix (curseur sur la 1re
#     case pleine) ; Croix sur la case 1 : le LOAD du jeu ; sur une case k > 1 : `card(k - 1)` et la suite du jeu
#     (0x800684C4 : 1 = Compétition chargée, sinon son message d'erreur) ; Rond : 0x80068628 (dialogue fermé).
#   - dessin de l'état 5 (0x80068070, « Now loading! ») -> `ld_draw` : pendant le choix, `chs` (textes et bande) dans un
#     tampon de primitives à part (0x801F8800 + 0x2000 par tampon d'image : celui de l'écran REMIX, mod options, ne sert
#     qu'à son étiquette pendant le dialogue), entrée 1 de l'OT comme le dialogue ; puis le compteur 0x80072234 comme
#     le jeu et son aiguillage (0x80068664 / 0x8006834C) sans sa bande.
#   - code et données : 87e secteur de MODE_SEL (0x80085EA8.., après l'écran REMIX de options, toggles.SCREEN) ; le tas
#     de MODE_SEL (exe 0x800100B4) part après (mod appliqué après options).
# SBC2 (menu de manche, func 0x80082854 ; état 11 = « Now saving... », s3 + 0x24 = attente ; 0x800913C0 = vérifier
# d'abord si le fichier existe) :
#   - 0x8008340C (`beqz v0, 0x8008345C` : sauver tout de suite si 0x800913C0 = 0) -> `j sv_in` : 1re fois, le résumé
#     (carte absente / non formatée : chemin du jeu, ses messages et son formatage, case 1) ; puis le choix (curseur :
#     la case du même rider et du même type, sinon la 1re vide, sinon la 1) ; Croix : case vide ou pas de fichier ->
#     sauvegarde (0x8008345C), case pleine -> « Overwrite Ok? » du jeu (état 13, qui revient ici avec 0x800913C0 = 0 :
#     sauvegarde) ; Rond / Triangle -> 0x80083534 (retour au menu, comme Annuler).
#   - dessin de l'état 11 (table 0x8008E850, 0x80083B00) -> `sv_draw` : pendant le choix, les réglages de l'écran de
#     0x80083B00 (classement assombri) puis `chs` dans le tampon de primitives du jeu (0x2000 octets ; ~0xAB0 pris par
#     le menu, le choix en prend au plus ~0xF60).
#   - 0x80086090 (`jal 0x80086140`, le remplissage du bloc dans la sauvegarde 0x8008601C) -> `jal sv_fill` : case 1 =
#     le jeu ; case k > 1 : le bloc rempli par la fonction du jeu à sa place, sa somme devant ; la case 1 reste comme
#     sur la carte (le jeu recalcule sa somme) et si elle n'était pas une vraie sauvegarde, l'offset 0x210 passe à 0
#     (« No data! » pour le jeu d'origine, EMPTY ici).
#   - code et données : fonctions mortes de SBC2 (DEAD, vérifiées : aucun appel, saut, pointeur ni mot du Remix), sauf les
#     512 premiers octets des deux premières, les anneaux de radar.py (RAM écrite pendant la course) -> CAVES.
# v120 : le compteur de Retry (mod retry, exe 0x80028CF8, essais utilisés 0..3) est gardé par case, un octet
# en fichier 0xED0 + case - 1 (après la case 4 : (0xA0 | compteur) xor l'octet bas de la somme du bloc de la case, voir
# retry.py). Ici, les cases 2..4 : `sv_fill` l'écrit (sans le mod retry : un octet lu « 0 utilisé ») puis revient
# après la somme du bloc de la case 1 (0x800860A4 : la case 1 n'a pas changé, sa somme reste celle de 0x218), et
# `card(k)` le relit après le bloc (rien sans le mod retry). La case 1 : le jeu, donc retry (`rsv`, LOAD de l'exe).
import struct
from asm import asm
from retry import CNT as RCNT, RETRIES, FILE_BYTE, MARK   # l'octet de Retry de chaque case (v120)

OVL, EXE_BASE = 0x8005AEA8, 0x8000F800
MS, SB, EXE = '/MODE_SEL.BIN', '/SBC2.BIN', '/SCES_009.92'
SWITCH, OFF_BIT = 0x80057442, 0x8000          # bit 15 : 1 = coupé (ligne 48 de l'écran REMIX)
LINE = 48
# exe
TEXT, CSUM, SOUND = 0x80012CA0, 0x80018320, 0x80015BFC
SPRT, TPAGE = 0x800129C0, 0x80012BDC           # sprite (a0 OT, a1 prim, a2 x, a3 y, [0x10] fiche, [0x14] lumière) ; DR_TPAGE
OPEN, SEEK, READ, CLOSE = 0x8003CC1C, 0x8003CC2C, 0x8003CC3C, 0x8003CC5C
CARD_A, CARD_B, CARD_C, CARD_END = 0x80017A04, 0x80017C9C, 0x80017E34, 0x80017B38
NAME, SIG = 0x80010514, 0x8001052C            # "bu00:BESCES-00992SAVE0", "CB2ASAVE"
HDR_CHECK, COMP_LOAD = 0x80019724, 0x800197EC
POINTS = 0x80010CD4                            # s16[8] : points selon la place
G_RIDER, G_HARD, G_MIRROR = 0x80057408, 0x8005742C, 0x8005742E
ALIASV = 0x8001FBC4                             # crew.ALIASV (v132 : alias gardé dans la sauvegarde, remix/bosscpu.py)
CLUT = 0x733E
# fichier
SLOTS = 4
EXTRA = 0xC78                                   # case 2 (fichier) ; pas 0xC8 = somme + bloc
STEP, BLK = 0xC8, 0xC4
READ_AT, READ_LEN = 0x200, 0xD00
FR, BUF, CTX = 0xD60, 0x10, 0xD10               # cadre de `card` : tampon, contexte de carte (0x20 octets)
ENT, RND, PTS = 32, 4, 20                       # résumé : 32 octets par case ; +0 pleine, +1 rider, +2 hard, +3 mirror
# MODE_SEL
MS_DRAW, MS_DRAW_OLD = 0x80070568 + 4 * 12, 0x80068070
MS_ACT, MS_ACT_OLD = 0x800705B8 + 4 * 12, 0x800684BC
MS_AFTER, MS_NONE, MS_CANCEL, MS_SWITCH = 0x800684C4, 0x80068664, 0x80068628, 0x8006834C
MS_PAD, MS_CNT = 0x800832C2, 0x80072234
MS_FONT, MS_TP = 0x80070648, 0x08               # police des dialogues (VRAM 0x200, 0x30), page de texture 8
MS_CODE = 0x80085EA8                            # 87e et 88e secteurs (après toggles.SCREEN)
MS_SECTORS = 88
MS_PRIMS = 0x801F8800                           # + 0x2000 par tampon d'image (options.PRIMS + 0x800)
HEAP_WORD = 0x800100B4
# SBC2
SB_SITE, SB_SITE_OLD = 0x8008340C, 0x10400013   # beqz v0, 0x8008345C
SB_FILL, SB_FILL_FN = 0x80086090, 0x80086140
SB_DRAW, SB_DRAW_OLD = 0x8008E850 + 4 * 11, 0x80083B00
SB_SAVE, SB_CHECK, SB_PROMPT, SB_CANCEL, SB_IDLE, SB_DRAWN = 0x8008345C, 0x80083414, 0x800834BC, 0x80083534, 0x80083548, 0x80083DB0
SB_FLAG = 0x800913C0
SB_FONT, SB_TP = 0x800913A8, 0x15               # police du menu (VRAM 0x140, 0x100)
DEAD = [(0x8006C488, 0x8006C880), (0x80074F48, 0x800752A8), (0x80086218, 0x800862C0), (0x800862C0, 0x80086358),
        (0x80086358, 0x8008655C), (0x8007F020, 0x8007F210), (0x8007F210, 0x8007F258), (0x8007F258, 0x8007F368),
        (0x80081B68, 0x80081D14), (0x8008AC24, 0x8008ADBC)]  # fonctions mortes de SBC2 (aucun appel, saut, branche, pointeur)
RINGS = [(0x8006C488, 0x8006C688), (0x80074F48, 0x80075148)]    # radar.RINGS : 512 octets chacune, RAM pendant la course
CAVES = [(0x8006C688, 0x8006C880), (0x80075148, 0x800752A8), (0x80086218, 0x8008655C), (0x8007F020, 0x8007F368),
         (0x80081B68, 0x80081D14), (0x8008AC24, 0x8008ADBC)]  # DEAD sans RINGS, les voisines réunies
# dessin (centre de la boîte : MODE_SEL en coordonnées centrées, SBC2 depuis le coin haut gauche)
GEOM = {MS: (0, 4), SB: (160, 124)}
MOVE_SND = {MS: (3, 0x7F), SB: (0, 0x80)}      # bip du curseur de chaque écran
BAND = 0x2ADDBF85                               # POLY_F4 semi-transparent, la couleur de la bande du dialogue du jeu
HILITE = 0x2A602810                             # la case du curseur, plus sombre
RIDERS = ['YAGGI', 'JIN', 'CINDY', 'IRIN', 'BOSS', 'GRAY', 'SNOWMAN', 'JICCHI', 'NICK', 'KELLY']   # v132 : 7 + k = l'alias k (octet haut du rider, remix/bosscpu.py)
TITLES = {'tload': 'Choose a save to load', 'tsave': 'Choose a slot to save'}
HELP = ('Ok', 'Cancel')                         # aide : [Croix] Ok   [Rond] Cancel
# Les touches de l'aide sont les signes des questions de carte de chaque écran, dessinés par les fonctions de l'exe
# 0x800129C0 (sprite : fiche u, v, largeur, hauteur, palette) et 0x80012BDC (page de texture), comme le fait SBC2 :
#   MODE_SEL (func 0x80067B44) : page 704,256 ; Croix u 240 v 16 palette 864,459 ; Rond u 240 v 48 palette 896,459 ;
#   SBC2 (fiches 0x8008E71C) : page 384,256 ; Rond u 240 v 128 palette 0x757E ; Croix u 240 v 144 palette 0x757D.
# Le mod `touches` redessine ces cases en vraies touches PlayStation (Croix bleue, Rond rouge) ; sans lui ce sont les
# signes d'origine du jeu, ceux de ses propres questions de carte (« Overwrite Ok? »).
BTN = {MS: (0x1B, (0xF0, 0x10, 16, 16, 459 << 6 | 864 >> 4), (0xF0, 0x30, 16, 16, 459 << 6 | 896 >> 4)),
       SB: (0x16, (0xF0, 0x90, 16, 16, 0x757D), (0xF0, 0x80, 16, 16, 0x757E))}
COLORS = {'rgbt': (150, 150, 150), 'rgbn': (110, 110, 110), 'rgbs': (255, 220, 60), 'rgbe': (80, 80, 95),
          'rgbh': (255, 80, 60), 'rgbm': (90, 160, 255), 'rgbk': (120, 120, 120)}


def H(a): return (a + 0x8000) >> 16
def L(a): return a - (H(a) << 16)
def J(op, t): return (op << 26) | ((t >> 2) & 0x3FFFFFF)


def data(f):
    """-> [(nom, octets)] : variables, résumé, textes, couleurs"""
    D = [('ph', bytes(4)), ('cur', bytes(4)), ('st', bytes(4)), ('slot', struct.pack('<I', 1)), ('sum', bytes(ENT * SLOTS))]
    D += [(k, bytes(c) + b' ') for k, c in COLORS.items()]                 # r, g, b, 1er caractère de la police (0x20)
    D += [('dig', b''.join(b'%d\0' % (i + 1) for i in range(SLOTS)))]
    D += [(f'r{i}', n.encode() + b'\0') for i, n in enumerate(RIDERS)]
    D += [('empty', b'EMPTY\0'), ('normal', b'NORMAL\0'), ('hard', b'HARD\0'), ('mirror', b'MIRROR\0'),
          ('round', b'Round \0'), ('pts', b' Pts\0'), ('ok', HELP[0].encode() + b'\0'), ('cancel', HELP[1].encode() + b'\0')]
    D += [('bcr', struct.pack('<BBHHH', *BTN[f][1])), ('bci', struct.pack('<BBHHH', *BTN[f][2]))]   # fiches Croix, Rond
    D += [('tsave' if f == SB else 'tload', TITLES['tsave' if f == SB else 'tload'].encode() + b'\0')]
    D += [('names', bytes(4 * len(RIDERS)))]                              # pointeurs, remplis à la construction
    return D


def source(f, V):
    """-> [blocs de lignes] (chaque bloc finit par un saut) ; V : adresses (0 au 1er passage)"""
    cx, cy = GEOM[f]
    snd, vol = MOVE_SND[f]
    font, tp = (MS_FONT, MS_TP) if f == MS else (SB_FONT, SB_TP)
    la = lambda r, a: [f'lui {r}, {H(a)}', f'addiu {r}, {r}, {L(a)}']
    lv = lambda r, k: [f'lui {r}, {H(V[k])}', f'lw {r}, {L(V[k])}({r})', 'nop']
    sv = lambda r, k: [f'lui at, {H(V[k])}', f'sw {r}, {L(V[k])}(at)']
    off = ['lui t0, 0x8005', f'lhu t0, {L(SWITCH)}(t0)', 'nop', f'andi t0, t0, {OFF_BIT:#x}']   # t0 != 0 : coupé
    mul200 = lambda d, s: [f'sll {d}, {s}, 7', f'sll t9, {s}, 6', f'addu {d}, {d}, t9', f'sll t9, {s}, 3', f'addu {d}, {d}, t9']
    load = f == MS
    B = []
    # card(a0) : a0 = 0 résumé ; a0 = k (1..3) charge la case k + 1 (MODE_SEL)
    c = ['card:', f'addiu sp, sp, -{FR}', f'sw ra, {FR - 4}(sp)', f'sw s0, {FR - 8}(sp)', f'sw s1, {FR - 12}(sp)', f'sw s2, {FR - 16}(sp)',
         'move s2, a0', *la('t0', V['sum'])] + [f'sb zero, {ENT * i}(t0)' for i in range(SLOTS)] + [
         f'addiu a0, sp, {CTX}', f'jal {CARD_A:#x}', 'nop', f'addiu a0, sp, {CTX}', f'jal {CARD_B:#x}', 'nop',
         'bltz v0, cd9', 'addiu s1, zero, -1', f'addiu a0, sp, {CTX}', f'jal {CARD_C:#x}', 'nop',
         'beqz v0, cd1', 'addiu t0, zero, 1', 'bne v0, t0, cd9', 'addiu s1, zero, -6', 'b cd9', 'addiu s1, zero, -2',
         'cd1:', *la('a0', NAME), f'jal {OPEN:#x}', 'addiu a1, zero, 1', 'move s0, v0', 'bltz s0, cd9', 'sltiu s1, s2, 1',
         'move a0, s0', f'addiu a1, zero, {READ_AT:#x}', f'jal {SEEK:#x}', 'move a2, zero',
         'move a0, s0', f'addiu a1, sp, {BUF}', f'jal {READ:#x}', f'addiu a2, zero, {READ_LEN:#x}',
         f'addiu t0, zero, {READ_LEN:#x}', 'bne v0, t0, cd8', 'addiu s1, zero, -6']
    if load: c += ['bnez s2, cdl', 'nop']
    c += [f'addiu a0, sp, {BUF}', 'jal parse', 'move s1, zero', 'b cd8', 'nop']
    if load:   # comme exe 0x8001961C : en-tête, puis 0x800197EC(case - 0x18 (sa somme en + 0x18), bloc)
        c += ['cdl:', f'addiu a0, sp, {BUF}', f'jal {HDR_CHECK:#x}', 'nop', 'bltz v0, cd8', 'addiu s1, zero, -4',
              'addiu t0, s2, -1', *mul200('t1', 't0'), f'addiu t1, t1, {BUF + EXTRA - READ_AT}', 'addu t1, t1, sp',
              'addiu a0, t1, -0x18', f'jal {COMP_LOAD:#x}', 'addiu a1, t1, 4', 'sltiu s1, v0, 1',
              # Retry (mod retry, compteur RCNT 0..3, sinon absent) : l'octet de la case xor l'octet bas de sa somme
              'addiu t0, s2, -1', *mul200('t1', 't0'), 'addu t1, t1, sp', f'lw t2, {BUF + EXTRA - READ_AT}(t1)',
              'addu t3, sp, s2', f'lbu t4, {BUF + FILE_BYTE - READ_AT}(t3)', f'lui t5, {H(RCNT)}', f'lw t6, {L(RCNT)}(t5)',
              'xor t4, t4, t2', 'andi t4, t4, 0xff', f'addiu t4, t4, -{MARK:#x}', f'sltiu t7, t4, {RETRIES + 1}', 'bnez t7, cd7',
              f'sltiu t7, t6, {RETRIES + 1}', 'move t4, zero',
              'cd7:', 'beqz t7, cd8', 'nop', f'sw t4, {L(RCNT)}(t5)']
    c += ['cd8:', f'jal {CLOSE:#x}', 'move a0, s0',
          'cd9:', f'addiu a0, sp, {CTX}', f'jal {CARD_END:#x}', 'nop', *sv('s1', 'st'), 'move v0, s1',
          f'lw ra, {FR - 4}(sp)', f'lw s0, {FR - 8}(sp)', f'lw s1, {FR - 12}(sp)', f'lw s2, {FR - 16}(sp)', 'jr ra', f'addiu sp, sp, {FR}']
    B.append(c)
    # parse(a0 = fichier 0x200..) : les cases pleines -> fill
    c = ['parse:', 'addiu sp, sp, -0x28', 'sw ra, 0x20(sp)', 'sw s0, 0x10(sp)', 'sw s1, 0x14(sp)', 'sw s2, 0x18(sp)', 'move s0, a0',
         f'lui t0, {H(SIG)}', f'lw t1, {L(SIG)}(t0)', f'lw t2, {L(SIG) + 4}(t0)', 'lw t3, 0(s0)', 'lw t4, 4(s0)',
         'bne t1, t3, pa9', 'nop', 'bne t2, t4, pa9', 'nop',
         'addiu a0, s0, 12', f'jal {CSUM:#x}', 'addiu a1, zero, 16', 'lw t0, 8(s0)', 'nop', 'bne v0, t0, pa9', 'nop',
         'lw t0, 0x10(s0)', 'addiu t1, zero, 0x9B4', 'bne t0, t1, pa2', 'nop',
         'lw t0, 0x9B4(s0)', f'addiu t1, zero, {BLK:#x}', 'bne t0, t1, pa2', 'nop',
         'addiu a0, s0, 0x9B4', f'jal {CSUM:#x}', f'addiu a1, zero, {BLK:#x}', 'lw t0, 0x18(s0)', 'nop', 'bne v0, t0, pa2', 'nop',
         'addiu a0, s0, 0x9B4', *la('a1', V['sum']), 'jal fill', 'nop',
         'pa2:', 'addiu s1, zero, 1', f'addiu s2, s0, {EXTRA - READ_AT + 4:#x}',
         'pa3:', 'lw t0, 0(s2)', f'addiu t1, zero, {BLK:#x}', 'bne t0, t1, pa4', 'nop',
         'move a0, s2', f'jal {CSUM:#x}', f'addiu a1, zero, {BLK:#x}', 'lw t0, -4(s2)', 'nop', 'bne v0, t0, pa4', 'nop',
         'move a0, s2', *la('a1', V['sum']), 'sll t0, s1, 5', 'jal fill', 'addu a1, a1, t0',
         'pa4:', 'addiu s1, s1, 1', f'slti t0, s1, {SLOTS}', 'bnez t0, pa3', f'addiu s2, s2, {STEP:#x}',
         'pa9:', 'lw ra, 0x20(sp)', 'lw s0, 0x10(sp)', 'lw s1, 0x14(sp)', 'lw s2, 0x18(sp)', 'jr ra', 'addiu sp, sp, 0x28']
    B.append(c)
    # fill(a0 = bloc, a1 = case du résumé) : rider, type, « Round n/N », « p Pts »
    c = ['fill:', 'addiu sp, sp, -0x28', 'sw ra, 0x20(sp)', 'sw s0, 0x18(sp)', 'sw s1, 0x1c(sp)', 'move s0, a0', 'move s1, a1',
         'addiu t0, zero, 1', 'sb t0, 0(s1)', 'lbu t0, 6(s0)', 'lbu t9, 7(s0)', 'sltiu t1, t0, 8', 'bnez t1, fi1', 'nop', 'move t0, zero',
         # v132 : octet haut = alias k (1..3) de Jicchi / Nick / Kelly : son nom (6 + k) ; l'équipe reste celle de la base (t0)
         'fi1:', 'addiu t1, t9, -1', 'sltiu t1, t1, 3', 'beqz t1, fi0', 'move t1, t0', 'addiu t1, t9, 6',
         'fi0:', 'sb t1, 1(s1)', 'sll t1, t0, 4', 'sll t2, t0, 2', 'addu t1, t1, t2', 'addu t1, t1, s0', 'addiu t1, t1, 0x24',
         'move t3, zero', 'addiu t4, zero, 10', *la('t6', POINTS),
         'fi2:', 'lh t2, 0(t1)', 'nop', 'sltiu t5, t2, 8', 'beqz t5, fi3', 'sll t2, t2, 1', 'addu t2, t2, t6', 'lh t2, 0(t2)', 'nop', 'addu t3, t3, t2',
         'fi3:', 'addiu t4, t4, -1', 'bnez t4, fi2', 'addiu t1, t1, 2', 'sw t3, 0x10(sp)',
         'lh t0, 0x10(s0)', 'lh t1, 0x12(s0)', 'sltu t0, zero, t0', 'sltu t1, zero, t1', 'sb t0, 2(s1)', 'sb t1, 3(s1)',
         'addiu t0, t0, 9', 'sw t0, 0x14(sp)',
         *la('a0', V['round']), 'jal scpy', f'addiu a1, s1, {RND}',
         'lh a0, 4(s0)', 'move a1, v0', 'jal itoa', 'addiu a0, a0, 1',
         'addiu t0, zero, 0x2F', 'sb t0, 0(v0)', 'addiu a1, v0, 1', 'lw a0, 0x14(sp)', 'jal itoa', 'nop',
         'lw a0, 0x10(sp)', 'jal itoa', f'addiu a1, s1, {PTS}', *la('a0', V['pts']), 'jal scpy', 'move a1, v0',
         'lw ra, 0x20(sp)', 'lw s0, 0x18(sp)', 'lw s1, 0x1c(sp)', 'jr ra', 'addiu sp, sp, 0x28']
    B.append(c)
    # scpy(a0 = source, a1 = destination) -> v0 = le zéro final ; itoa(a0 = 0..999, a1) -> v0 = le zéro final
    B.append(['scpy:', 'lbu t0, 0(a0)', 'addiu a0, a0, 1', 'sb t0, 0(a1)', 'bnez t0, scpy', 'addiu a1, a1, 1', 'jr ra', 'addiu v0, a1, -1',
              'itoa:', 'move v0, a1', 'sltiu t0, a0, 100', 'bnez t0, it1', 'addiu t1, zero, 100',
              'divu a0, t1', 'mflo t2', 'mfhi a0', 'addiu t2, t2, 48', 'sb t2, 0(v0)', 'b it2', 'addiu v0, v0, 1',
              'it1:', 'sltiu t0, a0, 10', 'bnez t0, it3', 'nop',
              'it2:', 'addiu t1, zero, 10', 'divu a0, t1', 'mflo t2', 'mfhi a0', 'addiu t2, t2, 48', 'sb t2, 0(v0)', 'addiu v0, v0, 1',
              'it3:', 'addiu a0, a0, 48', 'sb a0, 0(v0)', 'addiu v0, v0, 1', 'jr ra', 'sb zero, 0(v0)'])
    # chs(a0 = entrée de l'OT, a1 = primitives, a2 = titre, a3 = x du titre) -> v0 = primitives suivantes
    y0 = cy - 46
    c = ['chs:', 'addiu sp, sp, -0x40', 'sw s0, 0x20(sp)', 'sw s1, 0x24(sp)', 'sw s2, 0x28(sp)', 'sw s3, 0x2c(sp)', 'sw s4, 0x30(sp)',
         'sw s5, 0x34(sp)', 'sw ra, 0x38(sp)', 'move s0, a0', 'move s1, a1',
         'move a0, a2', 'move a1, a3', f'addiu a2, zero, {cy - 64}', *la('a3', V['rgbt']), 'jal tx', 'nop',
         'move s2, zero', *la('s3', V['sum']),
         'cs0:', 'sll t1, s2, 4', 'sll t2, s2, 3', 'addu t1, t1, t2', 'sll t2, s2, 1', 'addu t1, t1, t2', f'addiu s4, t1, {y0}',
         *lv('t0', 'cur'), *la('s5', V['rgbn']), 'bne t0, s2, cs1', 'nop', *la('s5', V['rgbs']),
         'cs1:', *la('a0', V['dig']), 'sll t0, s2, 1', 'addu a0, a0, t0', f'addiu a1, zero, {cx - 140}', 'move a2, s4', 'jal tx', 'move a3, s5',
         'lbu t0, 0(s3)', 'nop', 'bnez t0, cs2', 'nop',
         *la('a0', V['empty']), f'addiu a1, zero, {cx - 124}', 'move a2, s4', *la('a3', V['rgbe']), 'jal tx', 'nop', 'j cs6', 'nop',
         'cs2:', 'lbu t0, 1(s3)', *la('t1', V['names']), 'sll t0, t0, 2', 'addu t1, t1, t0', 'lw a0, 0(t1)', f'addiu a1, zero, {cx - 124}',
         'move a2, s4', 'jal tx', 'move a3, s5',
         'lbu t0, 2(s3)', 'lbu t1, 3(s3)', 'nop', 'or t2, t0, t1', 'bnez t2, cs3', 'nop',
         *la('a0', V['normal']), f'addiu a1, zero, {cx + 10}', 'move a2, s4', 'jal tx', 'move a3, s5', 'j cs5', 'nop',
         'cs3:', f'addiu t2, zero, {cx + 10}', 'sw t2, 0x10(sp)', 'lbu t0, 2(s3)', 'nop', 'beqz t0, cs4', 'nop',
         *la('a0', V['hard']), f'addiu a1, zero, {cx + 10}', 'move a2, s4', *la('a3', V['rgbh']), 'jal tx', 'nop',
         f'addiu t2, zero, {cx + 50}', 'sw t2, 0x10(sp)',
         'cs4:', 'lbu t0, 3(s3)', 'nop', 'beqz t0, cs5', 'nop',
         *la('a0', V['mirror']), 'lw a1, 0x10(sp)', 'move a2, s4', *la('a3', V['rgbm']), 'jal tx', 'nop',
         'cs5:', f'addiu a0, s3, {RND}', f'addiu a1, zero, {cx - 124}', 'addiu a2, s4, 12', 'jal tx', 'move a3, s5',
         f'addiu a0, s3, {PTS}', f'addiu a1, zero, {cx + 10}', 'addiu a2, s4, 12', 'jal tx', 'move a3, s5',
         'cs6:', 'addiu s2, s2, 1', f'slti t0, s2, {SLOTS}', 'bnez t0, cs0', f'addiu s3, s3, {ENT}',
         # aide : [Croix] Ok   [Rond] Cancel (touches 2 pixels plus haut que le texte, comme la question du jeu)
         *la('a0', V['ok']), f'addiu a1, zero, {cx - 44}', f'addiu a2, zero, {cy + 58}', *la('a3', V['rgbk']), 'jal tx', 'nop',
         *la('a0', V['cancel']), f'addiu a1, zero, {cx + 16}', f'addiu a2, zero, {cy + 58}', *la('a3', V['rgbk']), 'jal tx', 'nop',
         *la('a0', V['bcr']), f'addiu a1, zero, {cx - 64}', 'jal spr', f'addiu a2, zero, {cy + 56}',
         *la('a0', V['bci']), f'addiu a1, zero, {cx - 4}', 'jal spr', f'addiu a2, zero, {cy + 56}',
         'move a0, s0', 'move a1, s1', f'jal {TPAGE:#x}', f'addiu a2, zero, {BTN[f][0]:#x}', 'move s1, v0',
         # la case du curseur, puis la bande, puis le mode de dessin (50 % : bande et case semi-transparentes)
         *lv('t0', 'cur'), 'sll t1, t0, 4', 'sll t2, t0, 3', 'addu t1, t1, t2', 'sll t2, t0, 1', 'addu t1, t1, t2',
         *la('a0', HILITE), f'addiu a1, zero, {cx - 146}', f'addiu a2, zero, {cx + 146}', f'addiu a3, t1, {y0 - 2}', 'jal quad', f'addiu t9, t1, {y0 + 25}',
         *la('a0', BAND), f'addiu a1, zero, {cx - 150}', f'addiu a2, zero, {cx + 150}', f'addiu a3, zero, {cy - 70}', 'jal quad', f'addiu t9, zero, {cy + 72}',
         'lui t0, 0xE100', f'ori t0, t0, {tp:#x}', 'sw t0, 4(s1)', 'jal lnk', 'addiu t5, zero, 1',
         'move v0, s1', 'lw ra, 0x38(sp)', 'lw s0, 0x20(sp)', 'lw s1, 0x24(sp)', 'lw s2, 0x28(sp)', 'lw s3, 0x2c(sp)', 'lw s4, 0x30(sp)',
         'lw s5, 0x34(sp)', 'jr ra', 'addiu sp, sp, 0x40']
    B.append(c)
    # tx(a0 = texte, a1 = x, a2 = y, a3 = couleur) : la fonction de texte de l'exe (s0 = OT, s1 = primitives)
    # quad(a0 = code + couleur, a1 = x0, a2 = x1, a3 = y0, t9 = y1) : POLY_F4 ; lnk(t5 = longueur) : chaîné dans l'OT
    # spr(a0 = fiche, a1 = x, a2 = y) : un signe de touche (sa page de texture : TPAGE après les sprites)
    B.append(['spr:', 'addiu sp, sp, -0x20', 'sw ra, 0x1c(sp)', 'sw a0, 0x10(sp)', 'addiu t0, zero, 0x80', 'sw t0, 0x14(sp)',
              'move a3, a2', 'move a2, a1', 'move a0, s0', f'jal {SPRT:#x}', 'move a1, s1',
              'move s1, v0', 'lw ra, 0x1c(sp)', 'nop', 'jr ra', 'addiu sp, sp, 0x20'])
    B.append(['tx:', 'addiu sp, sp, -0x28', 'sw ra, 0x24(sp)', 'sw a1, 0x10(sp)', 'sw a2, 0x14(sp)', 'sw a0, 0x18(sp)', 'sw a3, 0x1c(sp)',
              'sw zero, 0x20(sp)', 'move a0, s0', 'move a1, s1', *la('a2', font), f'jal {TEXT:#x}', f'addiu a3, zero, {CLUT:#x}',
              'move s1, v0', 'lw ra, 0x24(sp)', 'nop', 'jr ra', 'addiu sp, sp, 0x28',
              'quad:', 'sw a0, 4(s1)', 'andi a1, a1, 0xffff', 'andi a2, a2, 0xffff', 'sll a3, a3, 16', 'sll t9, t9, 16',
              'or t1, a1, a3', 'sw t1, 8(s1)', 'or t1, a2, a3', 'sw t1, 12(s1)', 'or t1, a1, t9', 'sw t1, 16(s1)', 'or t1, a2, t9', 'sw t1, 20(s1)',
              'addiu t5, zero, 5',
              'lnk:', 'lw t1, 0(s0)', 'lui t2, 0xff', 'ori t2, t2, 0xffff', 'and t3, t1, t2', 'sll t4, t5, 24', 'or t3, t3, t4', 'sw t3, 0(s1)',
              'lui t4, 0xff00', 'and t1, t1, t4', 'and t3, s1, t2', 'or t1, t1, t3', 'sw t1, 0(s0)',
              'addiu t5, t5, 1', 'sll t5, t5, 2', 'jr ra', 'addu s1, s1, t5'])
    up_down = lambda pad, pre, done: [  # t1 = cur ; Haut / Bas (bip du curseur) -> done
        f'andi t2, {pad}, 0x1000', f'beqz t2, {pre}2', 'nop', 'addiu t1, t1, 3', f'b {pre}m', 'nop',
        f'{pre}2:', f'andi t2, {pad}, 0x4000', f'beqz t2, {pre}3', 'nop', 'addiu t1, t1, 1',
        f'{pre}m:', 'andi t1, t1, 3', *sv('t1', 'cur'), f'addiu a0, zero, {snd}', f'jal {SOUND:#x}', f'addiu a1, zero, {vol}', f'j {done}', 'nop',
        f'{pre}3:']
    full = lambda r: [*la('t2', V['sum']), 'sll t3, t1, 5', 'addu t2, t2, t3', 'lbu t2, 0(t2)', 'nop']   # case t1 pleine ? (t2)
    if f == MS:
        # ld_draw : à la place du dessin de l'état 5 (s1 = OT, s3 = tampon d'image)
        B.append(['ld_draw:', *off, 'bnez t0, ldo', 'nop', *lv('t0', 'ph'), 'bnez t0, ld1', 'nop',
                  'ldo:', f'j {MS_DRAW_OLD:#x}', 'nop',
                  'ld1:', 'sll t0, s3, 2', 'addu t0, t0, s3', 'sll t0, t0, 2', 'addu t0, t0, s1', 'lw a0, 4(t0)', 'nop', 'addiu a0, a0, 4',
                  'sll t1, s3, 13', *la('a1', MS_PRIMS), 'addu a1, a1, t1', *la('a2', V['tload']), 'jal chs',
                  f'addiu a3, zero, {GEOM[MS][0] - 4 * len(TITLES["tload"])}',
                  f'lui t0, {H(MS_CNT)}', f'lhu t1, {L(MS_CNT)}(t0)', 'nop', 'addiu t1, t1, 1', f'sh t1, {L(MS_CNT)}(t0)',
                  'sll t1, t1, 16', 'sra t1, t1, 16', 'slti t1, t1, 5', 'beqz t1, ld2', 'nop', f'j {MS_NONE:#x}', 'nop',
                  'ld2:', f'j {MS_SWITCH:#x}', 'nop'])
        # ld_act : à la place de l'action de l'état 5 (le LOAD du jeu)
        B.append(['ld_act:', *off, 'bnez t0, lao', 'nop', *lv('t0', 'ph'), 'bnez t0, la1', 'nop',
                  'jal card', 'move a0, zero', 'bnez v0, lao', 'nop',
                  *la('t0', V['sum']), 'move t1, zero',
                  'la0:', 'lbu t2, 0(t0)', 'nop', 'bnez t2, laf', f'addiu t0, t0, {ENT}', 'addiu t1, t1, 1', f'slti t2, t1, {SLOTS}', 'bnez t2, la0', 'nop',
                  'b lao', 'nop',
                  'laf:', *sv('t1', 'cur'), 'addiu t0, zero, 1', *sv('t0', 'ph'),
                  'lan:', f'j {MS_NONE:#x}', 'nop',
                  'lao:', *sv('zero', 'ph'), f'j {MS_ACT_OLD:#x}', 'nop',
                  'la1:', f'lui t0, {H(MS_PAD)}', f'lhu t0, {L(MS_PAD)}(t0)', *lv('t1', 'cur'),
                  *up_down('t0', 'lu', 'lan'),
                  'andi t2, t0, 0x30', 'beqz t2, la4', 'nop', *sv('zero', 'ph'), f'j {MS_CANCEL:#x}', 'nop',
                  'la4:', 'andi t2, t0, 0x40', 'beqz t2, lan', 'nop', *full('t1'), 'beqz t2, lan', 'nop',
                  *sv('zero', 'ph'), 'beqz t1, lao', 'nop', 'jal card', 'move a0, t1', f'j {MS_AFTER:#x}', 'nop'])
    else:
        # sv_in : en 0x8008340C (v0 = 0x800913C0, t6 = touches, s3 = menu)
        B.append(['sv_in:', *off, 'beqz t0, si0', 'addiu t2, zero, 1', *sv('t2', 'slot'),
                  'bnez v0, sic', 'nop',
                  'sis:', f'j {SB_SAVE:#x}', 'nop',
                  'sic:', f'j {SB_CHECK:#x}', 'nop',
                  'si0:', 'beqz v0, sis', 'nop', *lv('t0', 'ph'), 'bnez t0, si1', 'nop',
                  'jal card', 'move a0, zero', 'bltz v0, sie', 'nop',
                  # curseur : la case de ce rider et de ce type, sinon la 1re vide, sinon la 1
                  'lui t0, 0x8005', f'lh t3, {L(G_RIDER)}(t0)', f'lh t4, {L(G_HARD)}(t0)', f'lh t5, {L(G_MIRROR)}(t0)',
                  # v132 : l'alias de crew (ALIASV = g_rider + 1) : le nom de la case est 6 + k
                  f'lui t6, {H(ALIASV)}', f'lw t6, {L(ALIASV)}(t6)', 'addiu t7, t3, 1', 'bne t6, t7, sdx', 'nop', 'addiu t3, t6, 6',
                  'sdx:',
                  'sltu t4, zero, t4', 'sltu t5, zero, t5', *la('t0', V['sum']), 'move t1, zero',
                  'sd1:', 'lbu t2, 0(t0)', 'lbu t7, 1(t0)', 'beqz t2, sd2', 'lbu t8, 2(t0)', 'bne t7, t3, sd2', 'lbu t9, 3(t0)',
                  'bne t8, t4, sd2', 'nop', 'bne t9, t5, sd2', 'nop', 'b sdf', 'nop',
                  'sd2:', 'addiu t1, t1, 1', f'slti t2, t1, {SLOTS}', 'bnez t2, sd1', f'addiu t0, t0, {ENT}',
                  *la('t0', V['sum']), 'move t1, zero',
                  'sd3:', 'lbu t2, 0(t0)', 'nop', 'beqz t2, sdf', 'nop', 'addiu t1, t1, 1', f'slti t2, t1, {SLOTS}', 'bnez t2, sd3',
                  f'addiu t0, t0, {ENT}', 'move t1, zero',
                  'sdf:', *sv('t1', 'cur'), 'addiu t0, zero, 1', *sv('t0', 'ph'),
                  'siw:', f'j {SB_IDLE:#x}', 'nop',
                  'sie:', 'addiu t2, zero, 1', *sv('t2', 'slot'), f'j {SB_CHECK:#x}', 'nop',
                  'si1:', *lv('t1', 'cur'), *up_down('t6', 'su', 'siw'),
                  'andi t2, t6, 0x30', 'beqz t2, si4', 'nop', *sv('zero', 'ph'), f'j {SB_CANCEL:#x}', 'nop',
                  'si4:', 'andi t2, t6, 0x840', 'beqz t2, siw', 'nop',
                  *sv('zero', 'ph'), 'addiu t2, t1, 1', *sv('t2', 'slot'),
                  *lv('t3', 'st'), 'addiu t4, zero, 1', 'beq t3, t4, sis', 'nop',
                  *full('t1'), 'beqz t2, sis', 'nop', f'j {SB_PROMPT:#x}', 'addiu t9, zero, 13'])
        # sv_draw : à la place du dessin de l'état 11
        B.append(['sv_draw:', *off, 'bnez t0, sdo', 'nop', f'lui t0, {H(SB_FLAG)}', f'lw t0, {L(SB_FLAG)}(t0)', 'nop', 'beqz t0, sdo', 'nop',
                  *lv('t0', 'ph'), 'bnez t0, sw1', 'nop',
                  'sdo:', f'j {SB_DRAW_OLD:#x}', 'nop',
                  'sw1:', 'addiu t8, zero, 0x30', 'sw t8, 0x168(sp)', 'addiu t9, zero, 9', 'sw t9, 0x180(sp)', 'addiu t8, zero, 2', 'sw t8, 0x188(sp)',
                  'addiu t9, zero, -0x78', 'sw t9, 0x190(sp)', 'addiu t8, zero, -0x8e', 'sw t8, 0x198(sp)', 'addiu s6, zero, -1', 'addiu s4, zero, 2',
                  'move a0, s7', 'move a1, s2', *la('a2', V['tsave']), 'jal chs', f'addiu a3, zero, {GEOM[SB][0] - 4 * len(TITLES["tsave"])}',
                  'move s2, v0', f'j {SB_DRAWN:#x}', 'nop'])
        # sv_fill : à la place de `jal 0x80086140` (a0 = case 1 dans le tampon du fichier, a1 = manche)
        B.append(['sv_fill:', *off, 'bnez t0, sfo', 'nop', *lv('t0', 'slot'), 'slti t1, t0, 2', 'beqz t1, sf1', 'nop',
                  'sfo:', f'j {SB_FILL_FN:#x}', 'nop',
                  'sf1:', 'addiu sp, sp, -0x28', 'sw ra, 0x20(sp)', 'sw s0, 0x18(sp)', 'sw s1, 0x1c(sp)', 'move s1, a0', 'sw a1, 0x14(sp)', 'sw t0, 0x10(sp)',
                  # la case 1 du fichier : vraie sauvegarde (taille, somme de l'en-tête en 0x218) ? sinon offset 0x210 = 0
                  'lw t1, 0(s1)', f'addiu t2, zero, {BLK:#x}', 'bne t1, t2, sfz', 'nop',
                  'move a0, s1', f'jal {CSUM:#x}', f'addiu a1, zero, {BLK:#x}', f'lw t1, {0x218 - 0xBB4}(s1)', 'nop', 'beq v0, t1, sf2', 'nop',
                  'sfz:', f'sw zero, {0x210 - 0xBB4}(s1)',
                  'sf2:', 'lw t0, 0x10(sp)', 'nop', 'addiu t0, t0, -2', *mul200('t1', 't0'), 'addu s0, s1, t1', f'addiu s0, s0, {EXTRA - 0xBB4 + 4:#x}',
                  'move a0, s0', f'jal {SB_FILL_FN:#x}', 'lw a1, 0x14(sp)',
                  'move a0, s0', f'jal {CSUM:#x}', f'addiu a1, zero, {BLK:#x}', 'sw v0, -4(s0)',
                  # l'octet de Retry de la case (fichier FILE_BYTE + case - 1) : (MARK | compteur) xor l'octet bas de la somme ;
                  # sans le mod retry (le mot RCNT n'est pas 0..3), un octet qui se lit « 0 utilisé »
                  f'lui t0, {H(RCNT)}', f'lw t1, {L(RCNT)}(t0)', 'lw t2, 0x10(sp)', f'sltiu t3, t1, {RETRIES + 1}', 'bnez t3, sf3',
                  f'ori t1, t1, {MARK:#x}', 'move t1, zero',
                  'sf3:', 'xor t1, t1, v0', 'addu t2, t2, s1', f'sb t1, {FILE_BYTE - 0xBB4 - 1:#x}(t2)',
                  # la case 1 n'a pas changé : retour après la somme de son bloc (0x800860A4, ra + 12 ; l'octet de Retry de la
                  # case 1 n'y est pas réécrit), v0 = sa somme déjà sur la carte (0x218), que le jeu remet dans l'en-tête
                  f'lw v0, {0x218 - 0xBB4}(s1)',
                  'lw ra, 0x20(sp)', 'lw s0, 0x18(sp)', 'lw s1, 0x1c(sp)', 'addiu ra, ra, 12', 'jr ra', 'addiu sp, sp, 0x28'])
    return B


def size(lines): return 4 * sum(1 for l in lines if l.strip() and not l.strip().endswith(':'))


def reads(w):
    """registres lus par l'instruction w"""
    op, rs, rt = w >> 26, (w >> 21) & 31, (w >> 16) & 31
    if op == 0:
        fn = w & 63
        if fn in (0, 2, 3): return {rt}                       # sll/srl/sra
        if fn in (8, 9): return {rs}                          # jr/jalr
        if fn in (16, 18): return set()                       # mfhi/mflo
        return {rs, rt}
    if op in (2, 3, 15): return set()                         # j/jal/lui
    if op == 1 or op in (6, 7): return {rs}                   # bltz.. / blez / bgtz
    if op in (4, 5) or op >= 0x28: return {rs, rt}            # beq/bne, stores
    return {rs}


def hazards(words):
    """R3000 : le registre chargé n'est pas encore là pour l'instruction suivante (lw ra / jr ra -> l'ancien ra)"""
    code = dict(words)
    for a, w in words:
        if 0x20 <= w >> 26 <= 0x26 and w >> 26 not in (0x22, 0x26):
            rt = (w >> 16) & 31
            nxt = [a + 4]
            p = code.get(a - 4, 0)
            if (p >> 26) in (2, 3): nxt = [(a & 0xF0000000) | ((p & 0x3FFFFFF) << 2)]
            elif (p >> 26) in (1, 4, 5, 6, 7): nxt = [a + 4, a + ((p & 0xFFFF) - ((p & 0x8000) << 1)) * 4]
            for n in nxt:
                if n in code and rt and rt in reads(code[n]):
                    raise ValueError('lecture dans le délai de chargement : 0x%08x -> 0x%08x' % (a, n))


def build(f):
    """-> (mots [(adresse, mot)], labels)"""
    D = data(f)
    if f == MS:
        caves = [(MS_CODE, MS_CODE + 0x800 * (MS_SECTORS - 86))]
    else:
        caves = list(CAVES)
    V0 = {k: 0 for k, _ in D}
    blocks = source(f, V0)
    # placement : les blocs de code puis les données, du plus grand au plus petit, chacun dans la grotte la plus juste
    free = [list(c) for c in caves]
    def put(n):
        ok = [c for c in free if c[1] - c[0] >= n]
        if not ok: raise ValueError('plus de place pour %d octets (%s)' % (n, f))
        c = min(ok, key=lambda c: c[1] - c[0]); a = c[0]; c[0] += (n + 3) // 4 * 4; return a
    at = [0] * len(blocks)
    for i in sorted(range(len(blocks)), key=lambda i: -size(blocks[i])): at[i] = put(size(blocks[i]))
    V = {}
    for k, b in sorted(D, key=lambda kb: -len(kb[1])): V[k] = put(len(b))
    # labels de tous les blocs
    lab = {}
    for b, org in zip(blocks, at):
        pc = org
        for l in b:
            l = l.strip()
            if not l: continue
            if l.endswith(':'): lab[l[:-1]] = pc
            else: pc += 4
    blocks = source(f, V)
    assert [size(b) for b in blocks] == [size(b) for b in source(f, V0)]
    words = []
    for b, org in zip(blocks, at):
        w, _ = asm(b, org, lab); words += w
    names = {k: b for k, b in D}
    names['names'] = b''.join(struct.pack('<I', V[f'r{i}']) for i in range(len(RIDERS)))
    for k, b in D:
        b = names[k]; b += bytes((-len(b)) % 4)
        words += [(V[k] + i, struct.unpack_from('<I', b, i)[0]) for i in range(0, len(b), 4)]
    assert len({a for a, _ in words}) == len(words), 'chevauchement'
    hazards(words[:sum(size(b) for b in blocks) // 4])
    lab.update(V)
    return words, lab


def ops(disc):
    out = []
    ms = disc.read_file(MS); sb = disc.read_file(SB); ex = disc.read_file(EXE)
    wm = lambda a: struct.unpack_from('<I', ms, a - OVL)[0]
    wb = lambda a: struct.unpack_from('<I', sb, a - OVL)[0]
    we = lambda a: struct.unpack_from('<I', ex, a - EXE_BASE)[0]
    # le jeu tel que décrit plus haut
    assert wm(MS_DRAW) == MS_DRAW_OLD and wm(MS_ACT) == MS_ACT_OLD
    assert wm(MS_ACT_OLD) == J(3, 0x8001961C) and wm(MS_AFTER) == 0x3C018007                 # jal LOAD ; lui at (état)
    assert wm(MS_SWITCH) == 0x3C028007 and wm(MS_SWITCH - 4) == 0xAC820004                    # aiguillage des actions
    assert wm(0x80067F50) == 0x00409821                                                        # s3 = tampon d'image
    assert wb(SB_SITE) == SB_SITE_OLD and wb(SB_SITE + 4) == 0 and wb(SB_FILL) == J(3, SB_FILL_FN) and wb(SB_DRAW) == SB_DRAW_OLD
    assert wb(SB_SAVE) == 0x8E640004 and wb(SB_SAVE + 4) == J(3, 0x8008601C) and wb(SB_PROMPT) == 0xAFB90158
    assert wb(SB_CANCEL) == 0x24190008 and wb(SB_FILL + 4) == 0xAFA20220                      # 0x210 = 0x9B4 (délai)
    assert [wb(a) for a in range(SB_FILL + 8, SB_FILL + 0x24, 4)] == [0x02002021, J(3, CSUM), 0x240500C4, 0x27A4021C,
                                                                     0x24050010, J(3, CSUM), 0xAFA20228]   # retour de sv_fill (k > 1) : + 0x14
    assert wb(SB_DRAW_OLD) == 0x24180030 and wb(SB_DRAWN) == 0x8FB901B0
    assert we(TEXT) == 0x27BDFFD8 and we(CSUM) == 0x27BDFFF8 and we(0x8001961C) == 0x27BDF540
    assert ex[NAME - EXE_BASE:NAME - EXE_BASE + 23] == b'bu00:BESCES-00992SAVE0\0' and ex[SIG - EXE_BASE:SIG - EXE_BASE + 8] == b'CB2ASAVE'
    assert struct.unpack_from('<8h', ex, POINTS - EXE_BASE) == (9, 7, 5, 4, 3, 2, 1, 0)
    # les signes de touches (BTN) : ceux des questions de carte de MODE_SEL (func 0x80067B44) et de SBC2 (0x8008E71C)
    assert [wm(a) for a in range(0x80067C0C, 0x80067C28, 4)] == [0x241602C0, 0x24150100, 0x24120360, 0x241101CB, 0x241300F0,
                                                                  0x08019F17, 0x24140010]          # Croix
    assert [wm(a) for a in range(0x80067C44, 0x80067C5C, 4)] == [0x241602C0, 0x24150100, 0x24120380, 0x241101CB, 0x241300F0,
                                                                  0x24140030]                      # Rond
    assert sb[0x8008E71C - OVL:0x8008E71C - OVL + 20] == struct.pack('<BBHHHHBBHHHH', *BTN[SB][2], 0x16, *BTN[SB][1], 0x16)
    assert we(SPRT) == 0x8FA80010 and we(TPAGE) == 0x27BDFFD8
    for lo, hi in DEAD:    # fonctions mortes (entre deux jr ra)
        assert wb(lo - 8) == 0x03E00008 and wb(hi - 8) == 0x03E00008, hex(lo)
    # MODE_SEL : 87 secteurs, le code au 87e, le tas après
    end = MS_CODE + 0x800 * (MS_SECTORS - 86)
    out.append(['padto', MS, end - OVL])
    words, lab = build(MS)
    for a, w in words:
        o = a - OVL; out.append(['w', MS, o, struct.unpack_from('<I', ms, o)[0] if o + 4 <= len(ms) else 0, w])
    out.append(['w', MS, MS_DRAW - OVL, MS_DRAW_OLD, lab['ld_draw']])
    out.append(['w', MS, MS_ACT - OVL, MS_ACT_OLD, lab['ld_act']])
    out.append(['b', EXE, HEAP_WORD - EXE_BASE, struct.pack('<I', end).hex()])
    # SBC2
    words, lab = build(SB)
    out += [['w', SB, a - OVL, wb(a), w] for a, w in words]
    out.append(['w', SB, SB_SITE - OVL, SB_SITE_OLD, J(2, lab['sv_in'])])
    out.append(['w', SB, SB_FILL - OVL, J(3, SB_FILL_FN), J(3, lab['sv_fill'])])
    out.append(['w', SB, SB_DRAW - OVL, SB_DRAW_OLD, lab['sv_draw']])
    return out


def check(pkg):
    """aucun autre mod n'écrit les mots de saves (le mot du tas de MODE_SEL est réécrit après options, voulu)"""
    mine = {(op[1], op[2]) for op in pkg['ops']['saves'] if op[0] == 'w'}
    for feat, L_ in pkg['ops'].items():
        if feat == 'saves': continue
        for op in L_:
            if op[0] == 'w' and (op[1], op[2]) in mine: raise ValueError('mot de saves aussi écrit par %s : %s 0x%x' % (feat, op[1], op[2]))
            if op[0] in ('b', 'bs') and op[1] in {f for f, _ in mine}:
                n = len(op[3]) // 2 if op[0] == 'b' else sum(x[1] if x[0] == 0 else len(x[1]) // 2 for x in op[3])
                if any(f == op[1] and op[2] <= o < op[2] + n for f, o in mine): raise ValueError('octets de saves écrits par ' + feat)
    return len(mine)


if __name__ == '__main__':
    for f in (MS, SB):
        w, lab = build(f)
        print(f, len(w) * 4, 'octets', {k: hex(v) for k, v in lab.items() if k in ('card', 'chs', 'ld_draw', 'ld_act', 'sv_in', 'sv_draw', 'sv_fill', 'sum', 'ph')})
