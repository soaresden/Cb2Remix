# Le Boss de l'ordinateur revient en Compétition (partie du mod `riders`, vNN (boss)).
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


def code_sbc2():
    S = ['eff:', 'lui at, 0x8005', f'lh at, {G_RIDER & 0xffff:#x}(at)', 'move t1, s5', f'xori at, at, {BOSS}', 'bnez at, ef9',
         'xori at, s5, 7', 'bnez at, ef9', 'nop', f'addiu t1, zero, {BOSS}',
         'ef9:', 'subu t2, t1, s5', 'sll t2, t2, 4', 'lui at, 0x8009', 'addu t2, t2, at', 'jr ra', 'sll a3, t1, 1',
         # sl2 : a2 = 4 (place + 1) ; joueur Boss : 0x14 <-> 0x20 (seules valeurs dont a2 ^ 0x34 <= 0x20)
         'sl2:', 'lui t0, 0x8005', f'lh t0, {G_RIDER & 0xffff:#x}(t0)', 'xori at, a2, 0x34', f'xori t0, t0, {BOSS}', 'bnez t0, sl9',
         'sltiu t0, at, 0x21', 'beqz t0, sl9', 'nop', 'move a2, at',
         'sl9:', 'addu a2, a2, v0', 'jr ra', 'lw a2, 0(a2)',
         'bp2:', *_local(_plates(0x30, GC2), 'bp2'),
         # endsw : liste du podium (a1, s16[3]) : 4 <-> 7 quand le joueur est Boss ; a0 / a1 rendus intacts
         'endsw:', 'lui at, 0x8005', f'lh t0, {G_RIDER & 0xffff:#x}(at)', f'addiu t1, zero, {BOSS}', 'bne t0, t1, en9', 'addiu t2, a1, 6',
         'en1:', 'lh t0, 0(a1)', 'addiu at, zero, 7', 'beq t0, t1, en2', 'nop', 'bne t0, at, en3', 'nop',
         'en2:', 'xori t0, t0, 3', 'sh t0, 0(a1)',
         'en3:', 'addiu a1, a1, 2', 'bne a1, t2, en1', 'nop', 'addiu a1, a1, -6',
         'en9:', f'j {END_LOAD:#x}', 'nop']
    c, l = asm(S, C2[0])
    assert c[-1][0] < C2[1], hex(c[-1][0])
    return c, l


def code_sbc1():
    S = ['c1:', 'lui at, 0x8005', f'lh at, {G_RIDER & 0xffff:#x}(at)', 'move s4, a1', f'xori at, at, {BOSS}', 'bnez at, c19',
         'xori at, a1, 7', 'bnez at, c19', 'nop', f'addiu s4, zero, {BOSS}',
         'c19:', f'j {OPP_SITE + 8:#x}', 'nop',
         'bp1:', *_local(_plates(0x28, GC1), 'bp1')]
    c, l = asm(S, C1[0])
    assert c[-1][0] < C1[1], hex(c[-1][0])
    return c, l


def ops(disc):
    out = []
    for f, (c, l), cave, head, sites in (
            ('/SBC2.BIN', code_sbc2(), C2, C2_HEAD,
             [(EFF_SITE, 0x00153840, 'eff'), (SPEED_SITE, 0x00151880, asm(['sll v1, t1, 2'], 0)[0][0][1]),
              (START_SITE, 0x3C038009, asm(['move v1, t2'], 0)[0][0][1]),
              (SL_SITE, 0x00C23021, 'sl2'), (PL2_SITE, 0x3C058009, 'bp2'), (END_SITE, J(3, END_LOAD), 'endsw')]),
            ('/SBC1.BIN', code_sbc1(), C1, C1_HEAD, [(OPP_SITE, 0x00A0A021, 'c1'), (PL1_SITE, 0x3C058009, 'bp1')])):
        d = disc.read_file(f); w = lambda a: struct.unpack_from('<I', d, a - OVL)[0]
        assert w(cave[0]) == head and w(cave[0] - 8) == 0x03E00008, f           # la fonction morte (après un jr ra)
        out += [['w', f, a - OVL, w(a), x] for a, x in c]
        for a, old, new in sites:
            assert w(a) == old, (f, hex(a), hex(w(a)))
            if isinstance(new, str): new = J(3 if a in (EFF_SITE, SL_SITE, END_SITE) else 2, l[new])   # jal / j
            out.append(['w', f, a - OVL, old, new])
            if a == SL_SITE: out.append(['w', f, a + 4 - OVL, w(a + 4), 0])           # lw a2, 0(a2) : dans sl2
    return out


def _mine(op):
    if op[0] == 'bs' and op[1] == ENEMY1: return True                                # l'ancien échange fixe des palettes
    if op[0] == 'w' and op[1] == '/SCES_009.92' and OLD_SL[0] <= op[2] + EXE_BASE < OLD_SL[1]: return True
    if op[0] == 'w' and op[1] == '/SBC2.BIN' and (C2[0] <= op[2] + OVL < C2[1] or op[2] + OVL in (EFF_SITE, SPEED_SITE, START_SITE, SL_SITE, SL_SITE + 4, PL2_SITE, END_SITE)): return True
    if op[0] == 'w' and op[1] == '/SBC1.BIN' and (C1[0] <= op[2] + OVL < C1[1] or op[2] + OVL in (OPP_SITE, PL1_SITE)): return True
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
