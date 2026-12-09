# Le Boss de l'ordinateur revient en Compétition (partie du mod `riders`, v116).
#
# Avant (v26..v114) : l'échange était fixe, quel que soit le rider du joueur.
#   - ENEMY1.FBD (textures des adversaires de SBC2) : 8 ops `bs` du paquet échangeaient les lignes de palette 8/9 et
#     14/15 de son CLUT (VRAM 768, 493 + n). Les lignes 8/9 (501/502) sont celles du modèle du Boss ; 14/15 (507/508)
#     celles de Kelly, pas de Jicchi (503/504) : en jouant Yaggi, le Boss et Kelly de l'ordinateur avaient des couleurs
#     fausses ; en jouant Boss, le joueur pose sa propre palette en 501/502 (493 + 2 x sa place 4) et le CPU 7 était
#     son clone.
#   - plaques de nom (10 octets par rider, u v largeur en +0) : entrées 4 (JICCHI) et 7 (BOSS) échangées dans les tables
#     de SBC1 0x8008C118, SBC2 0x8008E888, OMT 0x80093AF0, COMB 0x80099D48 (ops classées dans `air` par le générateur).
#     Le CPU 7 s'appelait JICCHI dans les résultats ; le CPU 4 (Jicchi) s'appelait BOSS.
#   - le niveau ne changeait pas : le CPU 7 gardait les réglages du Boss.
# Niveau d'un adversaire (place = numéro du rider : YAGGI 0, JIN 1, CINDY 2, IRIN 3, JICCHI 4, NICK 5, KELLY 6, BOSS 7 ;
# le joueur prend la place g_rider, donc Boss 4, Gray 5, Snowman 6) :
#   - SBC2 (Boarder Cross), sbc2_initRacers 0x80065944 : TBL_SPEED 0x8008D80C (s32, ligne x 8 places : images par
#     segment, plus petit = plus rapide ; la colonne du Boss est la plus petite), TBL_LEVEL 0x8008DA8C (s16, ligne x 8)
#     et START_SLOTS 0x8008F1F8 (16 octets par place, réglages de la planche : force du saut... ; Boss 5120 / 5120,
#     Jicchi 2560 / 3072, le plus faible), tous lus avec la place s5 (0x80065B74, 0x80065BB8, 0x80065BD8).
#   - SBC1 (épreuves de figures), sbc1_opponent_run 0x800692F0 (a1 = n) : note de base OPP_BASE_A / B 0x8008B358 /
#     0x8008B3B8 [jeu][piste][n], chance de rater OPP_MISS_CHANCE 0x8008B478 [jeu][n], nombre de figures plafonné selon
#     n (0 et 7 : 4 ; 3 et 6 : 3 ; les autres : 2), OPP_MISSED[n]. Toutes les figures sont celles du joueur.
#
# Maintenant : le choix se fait en course, selon g_rider (0x80057408). Joueur Boss (4) : le CPU 7 devient Jicchi
# (sa place 4 est prise par le joueur, donc pas de doublon) ; sinon rien ne change et le Boss de l'ordinateur est le
# vrai (modèle et palette noire d'ENEMY1, plaque BOSS, tête BOSS du radar, réglages du Boss). Gray (place 5) et Snowman
# (place 6) remplacent Nick et Kelly : pas de doublon non plus. Les alias Jicchi / Nick / Kelly du joueur (crew) ne
# vont pas en Compétition (crew.MODES).
#   SBC2 (fonction morte 0x80072FBC..0x80073120, 89 mots ; aucun appel, saut, branche ni pointeur dans SBC2, patché ou
#   non, ni dans l'exe ; jamais exécutée dans les parcours du portage) :
#     eff  : 0x80065B74 `sll a3, s5, 1` -> `jal eff` : t1 = 4 pour le CPU 7 quand le joueur est Boss (sinon s5),
#            a3 = 2 t1 (TBL_LEVEL), t2 = 0x80090000 + 16 (t1 - s5) ; 0x80065BB8 `sll v1, s5, 2` -> `sll v1, t1, 2`
#            (TBL_SPEED) ; 0x80065BDC `lui v1, 0x8009` -> `move v1, t2` (START_SLOTS + 16 t1 sans toucher v0 = 16 s5,
#            que le crochet `maxc` du mod max compare à 16 g_rider).
#     sl2  : remplace `sl` (exe 0x8004F940, 11 mots, rendus au jeu) appelé en 0x800666EC (modèle de chaque place) :
#            joueur Boss : places 4 et 7 échangées (le joueur a le modèle du Boss avec sa palette en 501/502, le CPU 7 le
#            modèle de Jicchi, palette 503/504 d'ENEMY1).
#     bp2  : 0x800847AC (`j` vers la cave `gc` des plaques de Gray / Snowman) -> `j bp2` : joueur Boss : plaque BOSS
#            pour l'entrée 4 et JICCHI pour l'entrée 7 de la copie sur la pile (sp + 0x30), puis `gc`.
#     endsw: 0x8005B0B8 `jal 0x8001C490` (chargement des modèles de la fin, liste du podium a1 = 0x8009BBEC, s16[3])
#            -> `jal endsw` : joueur Boss : 4 <-> 7 dans la liste (le joueur a le modèle de fin du Boss, ED_CHR41, le
#            CPU 7 celui de Jicchi, ED_CHR51), puis le jeu.
#   SBC1 (fonction morte 0x800613CC..0x8006146C, 40 mots, mêmes vérifications) :
#     c1   : 0x80069300 `move s4, a1` -> `j c1` (le délai `sw s5, 0x19C(sp)` s'exécute ; ra pas encore rangé) :
#            s4 = 4 si n = 7 et joueur Boss : note de base, chance de rater et plafond de Jicchi. Effet de bord : la
#            boucle « note unique » saute la place 4 au lieu de la 7 (un saut raté du CPU 7 peut valoir 1 au lieu de 0,
#            ce que le jeu fait déjà entre deux CPU).
#     bp1  : 0x800832DC -> `j bp1`, comme bp2 (copie en sp + 0x28).
#   radar (remix/radar.py) : la tête du CPU dont la place vaut la tête du joueur (7 : Boss) prend la tête g_rider (4 :
#   JICCHI).
# Les ops fixes sont retirées du paquet : ENEMY1 (riders) et plaques de SBC1 / SBC2 (air) ; OMT et COMB gardent
# l'échange fixe (pas d'adversaire : seul le joueur Boss, place 4, y a une plaque).
import struct
from asm import asm

OVL, EXE_BASE = 0x8005AEA8, 0x8000F800
G_RIDER = 0x80057408
BOSS = 4                                     # g_rider du Boss (sa place en course)
C2 = (0x80072FBC, 0x80073120)                # SBC2 : fonction morte
C1 = (0x800613CC, 0x8006146C)                # SBC1 : fonction morte
C2_HEAD, C1_HEAD = 0x27BDFFA8, 0x27BDFFE0    # leur premier mot (addiu sp, sp, -N), après un jr ra
CAVE_GRAYBX = 0x800730F0                     # fin de C2 : remix/graybx.py
# SBC2
EFF_SITE, SPEED_SITE, START_SITE = 0x80065B74, 0x80065BB8, 0x80065BDC
SL_SITE = 0x800666EC                         # jal sl (exe) / nop
PL2_SITE, GC2 = 0x800847AC, 0x800902A8       # j gc (riders) ; sa cave
END_SITE, END_LOAD = 0x8005B0B8, 0x8001C490
# SBC1
OPP_SITE = 0x80069300
PL1_SITE, GC1 = 0x800832DC, 0x8008D8C8
# exe : l'ancien `sl`
OLD_SL = (0x8004F940, 0x8004F96C)
# plaques : u v largeur de BOSS et de JICCHI (les mêmes dans SBC1 et SBC2)
BOSS_UVW, JICCHI_UVW = (0x58, 0xB0, 0x28), (0xC0, 0x18, 0x30)
PLATES = {'/SBC1.BIN': 0x8008C118, '/SBC2.BIN': 0x8008E888}
ENEMY1 = '/DATA/CHR/ENEMY1.FBD'


def J(op, t): return (op << 26) | ((t >> 2) & 0x3ffffff)


def _plates(sp_base, back):
    e4, e7 = sp_base + 40, sp_base + 70
    return ['lui at, 0x8005', f'lh at, {G_RIDER & 0xffff:#x}(at)', f'addiu v0, zero, {BOSS}', 'bne at, v0, 9f',
            f'ori at, zero, {BOSS_UVW[0] | BOSS_UVW[1] << 8:#x}', f'sh at, {e4:#x}(sp)', f'addiu at, zero, {BOSS_UVW[2]:#x}', f'sb at, {e4 + 2:#x}(sp)',
            f'ori at, zero, {JICCHI_UVW[0] | JICCHI_UVW[1] << 8:#x}', f'sh at, {e7:#x}(sp)', f'addiu at, zero, {JICCHI_UVW[2]:#x}', f'sb at, {e7 + 2:#x}(sp)',
            '9:', f'j {back:#x}', 'nop']


def _local(lines, p):
    return [l.replace('9f', p + '9').replace('9:', p + '9:') for l in lines]


# v130 : alias de crew en Compétition (Jicchi / Nick / Kelly, base Yaggi / Jin / Cindy) : g_rider = b (la base), alias
# k = b + 1 (crew.BASE = [0, 1, 2]) ; le joueur est à la place b, le CPU de sa place q = b + 4 = k + 3 était un doublon.
# `ali` (t1 = q, ou 0 ; at, t1) : crew actif (son crochet 0x8001D07C posé) et ALIASV = g_rider + 1 <= 3. Avec un alias,
# les places b et q échangent leurs rôles : eff (réglages, aussi pour le joueur : ceux de q, comme `rpg` de crew en
# Free Style), sl2 (modèle du bundle : le joueur a le modèle simple de q, le CPU q le modèle détaillé de b avec la
# texture chargée pour le joueur), plaques (bp1 / bp2), c1 (niveau du CPU q en 1re épreuve), endsw (liste du podium).
CREW_SITE, CREW_OLD = 0x8001D07C, J(3, 0x80013BD0)     # crew.COMP_SITES[0] : jal ENQ tant que crew n'est pas actif
ALIASV = 0x8001FBC4                                     # crew.ALIASV
C2B = (0x800610E0, 0x80061214)                          # SBC2 : 2e fonction morte (v130 ; aucun appel, saut, branche ni pointeur)
C1B = (0x80068D64, 0x80068E78)                          # SBC1 : idem
C2C = (0x80063168, 0x80063208)                          # SBC2 : 3e fonction morte (v130)
C2B_HEAD, C1B_HEAD, C2C_HEAD = 0x27BDFFE8, 0x27BDFFD8, 0x27BDFFE0


def H(a): return (a + 0x8000) >> 16
def L(a): return a - (H(a) << 16)


def _ali():
    return ['ali:', f'lui at, {H(CREW_SITE):#x}', f'lw at, {L(CREW_SITE)}(at)', f'lui t1, {CREW_OLD >> 16:#x}', f'ori t1, t1, {CREW_OLD & 0xffff:#x}',
            'beq at, t1, al0', 'lui at, 0x8005', f'lh at, {G_RIDER & 0xffff:#x}(at)', f'lui t1, {H(ALIASV):#x}', f'lw t1, {L(ALIASV)}(t1)',
            'addiu at, at, 1', 'bne at, t1, al0', 'sltiu at, t1, 4', 'beqz at, al0', 'nop', 'jr ra', 'addiu t1, t1, 3',
            'al0:', 'jr ra', 'move t1, zero']


def _bpa(base, p):
    """plaques, joueur alias (at, v0, v1, a0 libres ; sinon vers p + 'b', le cas du Boss) : entrées b et q (= b + 4) de la
    copie sur la pile (sp + base, 10 octets par rider : u, v, largeur) échangées"""
    return [f'lui at, {H(CREW_SITE):#x}', f'lw at, {L(CREW_SITE)}(at)', f'lui v0, {CREW_OLD >> 16:#x}', f'ori v0, v0, {CREW_OLD & 0xffff:#x}',
            f'beq at, v0, {p}b', 'lui at, 0x8005', f'lh at, {G_RIDER & 0xffff:#x}(at)', f'lui v0, {H(ALIASV):#x}', f'lw v0, {L(ALIASV)}(v0)',
            'addiu at, at, 1', f'bne at, v0, {p}b', 'sltiu at, v0, 4', f'beqz at, {p}b',
            'sll at, v0, 3', 'sll v0, v0, 1', 'addu at, at, v0', 'addu at, at, sp',                     # at = sp + 10 k
            # (ordre réglé sur le délai des chargements du R3000 : jamais un registre lu juste après son chargement ; a0 est
            # libre aussi, rechargé par le jeu ensuite)
            f'lhu v0, {base - 10}(at)', f'lhu v1, {base + 30}(at)', f'lbu a0, {base + 32}(at)', f'sh v1, {base - 10}(at)',
            f'sh v0, {base + 30}(at)', f'lbu v0, {base - 8}(at)', f'sb a0, {base - 8}(at)', f'sb v0, {base + 32}(at)',
            f'{p}b:']


def _place(blocks, caves, ext=None):
    """blocs (listes de lignes, un label en tête) posés dans l'ordre, chacun dans la 1re cave où il tient"""
    room = [list(c) for c in caves]; where = []
    for b in blocks:
        n = 4 * sum(1 for l in b if not l.endswith(':'))
        k = next(i for i, c in enumerate(room) if c[0] + n <= c[1]); where.append((room[k][0], b)); room[k][0] += n
    labels = dict(ext or {})
    for org, b in where:
        pc = org
        for l in b:
            if l.endswith(':'): labels[l[:-1]] = pc
            else: pc += 4
    words = []
    for org, b in where: words += asm(b, org, labels)[0]
    return words, labels


# v132 : les trois limites de la v131 levées.
# (a) 2e tenue de l'alias au Boarder Cross (`rcl`) : le joueur alias a le modèle simple de sa place q, qui lit les
#     palettes de la zone de q en VRAM : lignes 503 + 2 k et 504 + 2 k (k = alias - 1, x 768..1023 ; celles
#     d'ENEMY1.FBD, envoyées par UPLOAD_IMAGE2, puis 864..895 de la 2e ligne par sbc2_upload_rider_tex 0x80066A38 :
#     ses deux TIM du paquet). sbc2_loadRaceData 0x80064C9C, après les textures des 8 places : 0x80064E20
#     `jal FREE` (a0 = le paquet, chargé juste avant) -> `jal rcl` : alias actif (`ali`) et veste impaire (g_jacket & 1,
#     comme les chargeurs de crew) : StoreImage des 2 lignes sur la pile, chaque couleur passée par la règle de
#     crew.RECOLOR[k] (celle de modular.recolor : tests, matrice >> 4 bornée à 0..31, noir gardé, noir obtenu -> 0x421,
#     bit 15 gardé ; palettes 22 et 23 sautées, comme modular.crew_tex), LoadImage ; puis `j FREE`. Vérifié en
#     modifiant la VRAM d'un état : seules ces deux lignes colorent le joueur. Caves : deux fonctions mortes de SBC2
#     de plus, 0x8007921C..0x80079374 (code) et 0x800865B8..0x800866E8 (code, puis les règles : 24 octets par alias,
#     3 tests [a, b, c, t] (tests absents : [0, 0, 0, 1]) + matrice 3 x 3, en octets signés) ; aucun appel, saut,
#     branche ni pointeur vers elles (SBC2, exe), aucune op du paquet.
# (b) l'alias gardé dans la sauvegarde de Compétition : le bloc de 0xC4 octets est plein ; le rider (+6, s16, 0..6)
#     prend l'alias dans son octet haut : rider | (k << 8). Remplissage SBC2 0x80086140 (toutes les cases du mod saves
#     y passent) : ses 28 mots 0x80086158..0x800861C4 réécrits sans les `nop` de chargement (mêmes champs, mêmes
#     registres à la sortie : t1 = 0, t0 = a0) ; l'octet haut n'est posé que si crew est actif et ALIASV = g_rider + 1.
#     Lecture exe 0x800197EC (LOAD de toutes les cases) : 0x80019844..0x800198A8 réécrits : g_rider = octet bas,
#     ALIASV = octet haut (0 : pas d'alias ; ALIASV est dans une fonction morte de l'exe sans crew). Cette lecture
#     est dans le correctif `bear` (appliqué avec n'importe quel mod) : un Remix sans `riders` relit quand même une
#     sauvegarde d'alias sans planter (le jeu d'origine, lui, lirait un rider 256 + base).
# (c) podium : ENDING 0x8005B984 fait tourner les images de la tenue de la colonne de fin de g_rider g_jacket fois
#     (StoreImage / MoveImage) : le rider de base de l'ordinateur portait la veste du joueur. 0x8005B9DC
#     `lui s4, 0x8005 / lhu s4, 0x740C(s4)` -> `jal jk / nop` : s4 = g_jacket, ou 0 avec un alias (sa tenue de
#     course, la 1re). Cave : fonction morte d'ENDING 0x800626F0..0x8006278C (aucun appel, saut ni pointeur).
RCL_SITE, FREE = 0x80064E20, 0x8001F448
STOREIMAGE, LOADIMAGE, DRAWSYNC = 0x80029BE0, 0x80029B7C, 0x800298B8
C2D, C2E = (0x8007921C, 0x80079374), (0x800865B8, 0x800866E8)
C2D_HEAD, C2E_HEAD = 0x27BDFFB8, 0x27BDFEF0
RULES = C2E[1] - 72                                       # 3 x 24 octets, fin de C2E
FILL = (0x80086158, 0x800861C8)                           # SBC2 : 28 mots du remplissage du bloc
LOADX = (0x80019844, 0x800198AC)                          # exe : 26 mots de la lecture du bloc
JK_SITE, ENC, ENC_HEAD = 0x8005B9DC, (0x800626F0, 0x8006278C), 0x27BDFFE8   # ENDING


def _rules():
    from crew import RECOLOR
    out = b''
    for r in RECOLOR:
        t = [list(x) for x in r['test']] + [[0, 0, 0, 1]] * (3 - len(r['test']))
        out += bytes(v & 0xff for row in t for v in row) + bytes(v & 0xff for row in r['mat'] for v in row) + bytes(3)
    assert len(out) == 72
    return out


def _rcl():
    """2e tenue de l'alias au Boarder Cross (voir (a)) ; a0 (le paquet) rendu tel quel à FREE"""
    F = 0x430   # cadre : sp + 0x10 tampon (2 x 256 couleurs), + 0x410 rectangle, + 0x41C.. registres
    rcl = ['rcl:', f'addiu sp, sp, -{F:#x}', 'sw ra, 0x428(sp)', 'sw a0, 0x424(sp)', 'sw s0, 0x420(sp)', 'sw s1, 0x41c(sp)',
           'jal ali', 'nop', 'beqz t1, rcx', 'lui at, 0x8005', 'lh t0, 0x740c(at)', 'nop', 'andi t0, t0, 1', 'beqz t0, rcx',
           'addiu s0, t1, -4',                                                    # k = 0..2
           'sll t0, s0, 1', 'addiu t0, t0, 503', 'addiu t2, zero, 768', 'sh t2, 0x410(sp)', 'sh t0, 0x412(sp)',
           'addiu t2, zero, 256', 'sh t2, 0x414(sp)', 'addiu t2, zero, 2', 'sh t2, 0x416(sp)',
           'addiu a0, sp, 0x410', f'jal {STOREIMAGE:#x}', 'addiu a1, sp, 0x10', f'jal {DRAWSYNC:#x}', 'move a0, zero',
           'sll t0, s0, 3', 'sll t1, s0, 4', 'addu t0, t0, t1', f'lui s1, {H(RULES):#x}', f'addiu s1, s1, {L(RULES)}', 'addu s1, s1, t0',
           'addiu s0, sp, 0x10', 'addiu t9, sp, 0x410',
           'rc1:', 'lhu t8, 0(s0)', 'subu t0, s0, sp', f'addiu t0, t0, {-(0x10 + 2 * 352)}', 'sltiu t0, t0, 64',   # palettes 22, 23
           'bnez t0, rc8', 'nop', 'jal rco', 'nop', 'sh t8, 0(s0)',
           'rc8:', 'addiu s0, s0, 2', 'bne s0, t9, rc1', 'nop',
           'addiu a0, sp, 0x410', f'jal {LOADIMAGE:#x}', 'addiu a1, sp, 0x10', f'jal {DRAWSYNC:#x}', 'move a0, zero',
           'rcx:', 'lw ra, 0x428(sp)', 'lw a0, 0x424(sp)', 'lw s0, 0x420(sp)', 'lw s1, 0x41c(sp)', f'j {FREE:#x}', f'addiu sp, sp, {F:#x}']
    # rco : t8 = la couleur t8 passée par la règle s1 (modular.recolor) ; ra gardé dans a1 (dot ne s'en sert pas)
    rco = ['rco:', 'move a1, ra', 'andi t0, t8, 0x7fff', 'beqz t0, ro9', 'andi t5, t8, 31',
           'srl t6, t8, 5', 'andi t6, t6, 31', 'srl t7, t8, 10', 'andi t7, t7, 31',
           'move t4, s1', 'addiu t3, s1, 12',
           'ro2:', 'jal dot', 'nop', 'lb t0, 3(t4)', 'nop', 'addu v0, v0, t0', 'blez v0, ro9', 'addiu t4, t4, 4', 'bne t4, t3, ro2', 'nop',
           'move a3, zero', 'move v1, zero',
           'ro3:', 'jal dot', 'nop', 'sra v0, v0, 4', 'bltz v0, ro4', 'slti t0, v0, 32', 'bnez t0, ro5', 'nop', 'b ro5', 'addiu v0, zero, 31',
           'ro4:', 'move v0, zero',
           'ro5:', 'sllv v0, v0, v1', 'or a3, a3, v0', 'addiu v1, v1, 5', 'slti t0, v1, 15', 'bnez t0, ro3', 'addiu t4, t4, 3',
           'bnez a3, ro6', 'andi t8, t8, 0x8000', 'addiu a3, zero, 0x421',
           'ro6:', 'or t8, t8, a3',
           'ro9:', 'jr a1', 'nop']
    # dot : v0 = a r + b g + c b (octets signés en t4 ; r g b = t5 t6 t7 ; t0..t2, a2) ; deux instructions entre mflo et mult
    dot = ['dot:', 'lb t0, 0(t4)', 'lb t1, 1(t4)', 'lb t2, 2(t4)', 'mult t0, t5', 'mflo v0', 'nop', 'nop', 'mult t1, t6', 'mflo a2',
           'addu v0, v0, a2', 'nop', 'mult t2, t7', 'mflo a2', 'jr ra', 'addu v0, v0, a2']
    return rcl, rco, dot


def fill_words():
    """SBC2 0x80086158..0x800861C4 : le remplissage du bloc de Compétition, rider | (alias << 8) (voir (b))"""
    c = ['lui v1, 0x8005', 'lhu v0, 0x742c(v1)', 'lhu t0, 0x742e(v1)', 'sh v0, 0x10(a0)', 'sh t0, 0x12(a0)',
         'lhu v0, 0x740a(v1)', 'lhu t0, 0x740c(v1)', 'sh v0, 8(a0)', 'sh t0, 0xa(a0)',
         'lhu v0, 0x740e(v1)', 'lhu t0, 0x7410(v1)', 'sh v0, 0xc(a0)', 'sh t0, 0xe(a0)',
         'lhu v0, 0x7408(v1)', f'lui t0, {H(ALIASV):#x}', f'lw t0, {L(ALIASV)}(t0)', 'addiu t1, v0, 1', 'bne t0, t1, sv',
         f'lui t1, {H(CREW_SITE):#x}', f'lw t1, {L(CREW_SITE)}(t1)', f'lui a2, {CREW_OLD >> 16:#x}', f'ori a2, a2, {CREW_OLD & 0xffff:#x}',
         'beq t1, a2, sv', 'sll t0, t0, 8', 'or v0, v0, t0',
         'sv:', 'sh v0, 6(a0)', 'move t1, zero', 'move t0, a0']
    out = asm(c, FILL[0])[0]
    assert len(out) == (FILL[1] - FILL[0]) // 4
    return out


def load_words():
    """exe 0x80019844..0x800198A8 : lecture du bloc, g_rider = octet bas, ALIASV = octet haut (voir (b))"""
    c = ['lhu v0, 0x10(s0)', 'lhu t0, 0x12(s0)', 'lui at, 0x8005', 'sh v0, 0x742c(at)', 'sh t0, 0x742e(at)',
         'lhu v0, 8(s0)', 'lhu t0, 0xa(s0)', 'lhu t1, 0xc(s0)', 'sh v0, 0x740a(at)', 'sh t0, 0x740c(at)', 'sh t1, 0x740e(at)',
         'lhu v0, 0xe(s0)', 'lbu t0, 6(s0)', 'lbu t1, 7(s0)', 'sh v0, 0x7410(at)', 'sh t0, 0x7408(at)',
         f'lui at, {H(ALIASV):#x}', f'sw t1, {L(ALIASV)}(at)',
         'addiu v1, v1, 0xa0', 'move a0, s0', 'move a1, s0', 'move t1, zero', 'move t2, zero', 'nop', 'nop', 'nop']
    out = asm(c, LOADX[0])[0]
    assert len(out) == (LOADX[1] - LOADX[0]) // 4
    return out


def load_ops(disc):
    """ops du correctif `bear` (avec n'importe quel mod) : la lecture du rider et de l'alias (voir (b))"""
    d = disc.read_file('/SCES_009.92'); w = lambda a: struct.unpack_from('<I', d, a - EXE_BASE)[0]
    assert w(0x8001985C) == 0x96020006 and w(0x800198A8) == 0xA4227410 and w(LOADX[1]) == 0x00004021
    return [['w', '/SCES_009.92', a - EXE_BASE, w(a), x] for a, x in load_words()]


def _jk():
    return ['jk:', 'lui s4, 0x8005', 'lhu s4, 0x740c(s4)', f'lui t0, {H(CREW_SITE):#x}', f'lw t0, {L(CREW_SITE)}(t0)',
            f'lui t1, {CREW_OLD >> 16:#x}', f'ori t1, t1, {CREW_OLD & 0xffff:#x}', 'beq t0, t1, jk9', f'lui t0, {H(ALIASV):#x}',
            f'lw t0, {L(ALIASV)}(t0)', 'lui t1, 0x8005', 'lh t1, 0x7408(t1)', 'nop', 'addiu t1, t1, 1', 'bne t0, t1, jk9', 'nop',
            'move s4, zero',
            'jk9:', 'jr ra', 'nop']


def code_sbc2():
    eff = ['eff:', 'move t2, ra', 'jal ali', 'nop', 'move ra, t2', 'beqz t1, efb', 'move t2, s5',
           'bne s5, t1, ef1', 'addiu at, t1, -4', 'j ef9', 'move t1, at',                       # CPU q -> b
           'ef1:', 'beq s5, at, ef9', 'nop', 'j ef9', 'move t1, s5',                            # joueur b -> q ; autres : s5
           'efb:', 'lui at, 0x8005', f'lh at, {G_RIDER & 0xffff:#x}(at)', 'move t1, s5', f'xori at, at, {BOSS}', 'bnez at, ef9',
           'xori at, s5, 7', 'bnez at, ef9', 'nop', f'addiu t1, zero, {BOSS}',
           'ef9:', 'subu t2, t1, s5', 'sll t2, t2, 4', 'lui at, 0x8009', 'addu t2, t2, at', 'jr ra', 'sll a3, t1, 1']
    # sl2 : a2 = 4 (place + 1) ; alias : 4 (b + 1) <-> 4 (q + 1) ; joueur Boss : 0x14 <-> 0x20 (a2 ^ 0x34 <= 0x20)
    sl2 = ['sl2:', 'move t0, ra', 'jal ali', 'nop', 'move ra, t0', 'beqz t1, slb', 'sll t0, t1, 2',
           'addiu t0, t0, 4', 'bne a2, t0, sl1', 'addiu at, t0, -16', 'j sl9', 'move a2, at',      # q -> b
           'sl1:', 'bne a2, at, sl9', 'nop', 'j sl9', 'move a2, t0',                              # b -> q
           'slb:', 'lui t0, 0x8005', f'lh t0, {G_RIDER & 0xffff:#x}(t0)', 'xori at, a2, 0x34', f'xori t0, t0, {BOSS}', 'bnez t0, sl9',
           'sltiu t0, at, 0x21', 'beqz t0, sl9', 'nop', 'move a2, at',
           'sl9:', 'addu a2, a2, v0', 'jr ra', 'lw a2, 0(a2)']
    bp2 = ['bp2:', *_bpa(0x30, 'bq'), *_local(_plates(0x30, GC2), 'bp2')]
    # endsw : liste du podium (a1, s16[3]) : alias : b <-> q ; joueur Boss : 4 <-> 7 ; a0 / a1 rendus intacts
    endsw = ['endsw:', 'move t3, ra', 'jal ali', 'nop', 'move ra, t3', 'beqz t1, enb', 'addiu t2, a1, 6', 'addiu t3, t1, -4',
             'ea1:', 'lh t0, 0(a1)', 'nop', 'bne t0, t1, ea2', 'nop', 'sh t3, 0(a1)',
             'ea2:', 'bne t0, t3, ea3', 'nop', 'sh t1, 0(a1)',
             'ea3:', 'addiu a1, a1, 2', 'bne a1, t2, ea1', 'nop', 'j en9', 'addiu a1, a1, -6',
             'enb:', 'lui at, 0x8005', f'lh t0, {G_RIDER & 0xffff:#x}(at)', f'addiu t1, zero, {BOSS}', 'bne t0, t1, en9', 'addiu t2, a1, 6',
             'en1:', 'lh t0, 0(a1)', 'addiu at, zero, 7', 'beq t0, t1, en2', 'nop', 'bne t0, at, en3', 'nop',
             'en2:', 'xori t0, t0, 3', 'sh t0, 0(a1)',
             'en3:', 'addiu a1, a1, 2', 'bne a1, t2, en1', 'nop', 'addiu a1, a1, -6',
             'en9:', f'j {END_LOAD:#x}', 'nop']
    rcl, rco, dot = _rcl()
    c, l = _place([eff, sl2, endsw, _ali(), bp2, rcl, rco, dot], [(C2[0], CAVE_GRAYBX), C2B, C2C, C2D, (C2E[0], RULES)])
    rd = _rules()
    c += [(RULES + i, struct.unpack_from('<I', rd, i)[0]) for i in range(0, len(rd), 4)]
    return c, l


def code_sbc1():
    # c1 : ra pas encore rangé (t0 libre à l'entrée de la fonction) ; alias : CPU q -> b ; joueur Boss : 7 -> 4
    c1 = ['c1:', 'move t0, ra', 'jal ali', 'nop', 'move ra, t0', 'move s4, a1', 'beqz t1, c1b', 'nop',
          'bne a1, t1, c19', 'nop', 'j c19', 'addiu s4, t1, -4',
          'c1b:', 'lui at, 0x8005', f'lh at, {G_RIDER & 0xffff:#x}(at)', f'xori at, at, {BOSS}', 'bnez at, c19',
          'xori at, a1, 7', 'bnez at, c19', 'nop', f'addiu s4, zero, {BOSS}',
          'c19:', f'j {OPP_SITE + 8:#x}', 'nop']
    bp1 = ['bp1:', *_bpa(0x28, 'bq'), *_local(_plates(0x28, GC1), 'bp1')]
    return _place([c1, _ali(), bp1], [C1, C1B])


def ops(disc):
    out = []
    for f, (c, l), caves, sites in (
            ('/SBC2.BIN', code_sbc2(), [(C2, C2_HEAD), (C2B, C2B_HEAD), (C2C, C2C_HEAD), (C2D, C2D_HEAD), (C2E, C2E_HEAD)],
             [(EFF_SITE, 0x00153840, 'eff'), (SPEED_SITE, 0x00151880, asm(['sll v1, t1, 2'], 0)[0][0][1]),
              (START_SITE, 0x3C038009, asm(['move v1, t2'], 0)[0][0][1]),
              (SL_SITE, 0x00C23021, 'sl2'), (PL2_SITE, 0x3C058009, 'bp2'), (END_SITE, J(3, END_LOAD), 'endsw'),
              (RCL_SITE, J(3, FREE), 'rcl')]),
            ('/SBC1.BIN', code_sbc1(), [(C1, C1_HEAD), (C1B, C1B_HEAD)], [(OPP_SITE, 0x00A0A021, 'c1'), (PL1_SITE, 0x3C058009, 'bp1')])):
        d = disc.read_file(f); w = lambda a: struct.unpack_from('<I', d, a - OVL)[0]
        for cave, head in caves:
            assert w(cave[0]) == head and w(cave[0] - 8) == 0x03E00008, f       # la fonction morte (après un jr ra)
            assert w(cave[1] - 8) == 0x03E00008 or cave[1] == CAVE_GRAYBX
        assert all(any(cv[0] <= a < (CAVE_GRAYBX if cv == C2 else cv[1]) for cv, _ in caves) for a, _ in c)
        out += [['w', f, a - OVL, w(a), x] for a, x in c]
        for a, old, new in sites:
            assert w(a) == old, (f, hex(a), hex(w(a)))
            if isinstance(new, str): new = J(3 if a in (EFF_SITE, SL_SITE, END_SITE, RCL_SITE) else 2, l[new])   # jal / j
            out.append(['w', f, a - OVL, old, new])
            if a == SL_SITE: out.append(['w', f, a + 4 - OVL, w(a + 4), 0])           # lw a2, 0(a2) : dans sl2
        if f == '/SBC2.BIN':
            assert w(FILL[0]) == 0x3C028005 and w(FILL[1] - 4) == 0xA482000E and w(FILL[1]) == 0x00003821
            out += [['w', f, a - OVL, w(a), x] for a, x in fill_words()]
    # ENDING : la tenue du rider de base sur le podium (c)
    d = disc.read_file('/ENDING.BIN'); w = lambda a: struct.unpack_from('<I', d, a - OVL)[0]
    assert w(ENC[0]) == ENC_HEAD and w(ENC[0] - 8) == 0x03E00008 and w(ENC[1] - 8) == 0x03E00008
    assert w(JK_SITE) == 0x3C148005 and w(JK_SITE + 4) == 0x9694740C
    c, l = asm(_jk(), ENC[0])
    assert c[-1][0] < ENC[1]
    out += [['w', '/ENDING.BIN', a - OVL, w(a), x] for a, x in c]
    out += [['w', '/ENDING.BIN', JK_SITE - OVL, w(JK_SITE), J(3, l['jk'])], ['w', '/ENDING.BIN', JK_SITE + 4 - OVL, w(JK_SITE + 4), 0]]
    return out


def _mine(op):
    if op[0] == 'bs' and op[1] == ENEMY1: return True                                # l'ancien échange fixe des palettes
    if op[0] == 'w' and op[1] == '/SCES_009.92' and OLD_SL[0] <= op[2] + EXE_BASE < OLD_SL[1]: return True
    if op[0] == 'w' and op[1] == '/SBC2.BIN' and (C2[0] <= op[2] + OVL < C2[1] or C2B[0] <= op[2] + OVL < C2B[1] or C2C[0] <= op[2] + OVL < C2C[1] or op[2] + OVL in (EFF_SITE, SPEED_SITE, START_SITE, SL_SITE, SL_SITE + 4, PL2_SITE, END_SITE)): return True
    if op[0] == 'w' and op[1] == '/SBC2.BIN' and (C2D[0] <= op[2] + OVL < C2D[1] or C2E[0] <= op[2] + OVL < C2E[1] or FILL[0] <= op[2] + OVL < FILL[1] or op[2] + OVL == RCL_SITE): return True
    if op[0] == 'w' and op[1] == '/ENDING.BIN' and (ENC[0] <= op[2] + OVL < ENC[1] or op[2] + OVL in (JK_SITE, JK_SITE + 4)): return True
    if op[0] == 'w' and op[1] == '/SBC1.BIN' and (C1[0] <= op[2] + OVL < C1[1] or C1B[0] <= op[2] + OVL < C1B[1] or op[2] + OVL in (OPP_SITE, PL1_SITE)): return True
    return False


def merge(disc, riders_ops):
    """ops de `riders` : sans l'échange fixe d'ENEMY1 ni l'ancien `sl` de l'exe, avec celles de ce module"""
    return [op for op in riders_ops if not _mine(op)] + ops(disc)


def air_merge(air_ops):
    """ops de `air` sans l'échange fixe des plaques 4 / 7 de SBC1 et SBC2 (OMT et COMB le gardent)"""
    def plate(op):
        if op[0] != 'bs' or op[1] not in PLATES: return False
        a = op[2] + OVL; t = PLATES[op[1]]
        return a in (t + 40, t + 70)
    return [op for op in air_ops if not plate(op)]
