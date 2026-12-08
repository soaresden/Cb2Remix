# Retry dans la pause de la Compétition (mod `retry`, demande du propriétaire : « dans le jeu de base y'a pas de
# retry pour recommencer la course, juste Retire. J'aimerais ajouter un Retry mais limité à 3 durant la compétition »).
#
# En Compétition, le menu de pause de la course (1re épreuve, SBC1 : Continue / Exit ; Boarder Cross, SBC2 :
# Continue / Retire / Exit) gagne une ligne « Retry (n) », n = essais restants (3 par compétition). Retry relance
# l'épreuve en cours depuis son départ, comme si elle venait d'être chargée : même piste, même manche, mêmes
# adversaires et mêmes écarts de départ, le score ou le temps de la descente interrompue n'est pas compté. Sans
# essai restant, la ligne disparaît (menu d'origine). Écran REMIX, onglet COMP : PAUSE RETRY (3 PER CUP) (ligne 37 =
# bit 10 de 0x80057440, bit à 1 = coupé, comme SPEEDOMETER / TRICK NAMES ; une nouvelle partie le met à 0 : actif).
#
# Le mécanisme du jeu réutilisé : les deux overlays de course ont la même boucle d'épreuve (SBC1 func_80062804,
# SBC2 func_800645C0) : tant que l'état rendu par la course n'est pas une fin (0, 1, 10..13), elle refait
# initRace(piste, état) puis la course (SBC1 func_8005BFB8, SBC2 func_8005C278). L'état 2 est celui que le jeu
# prend lui-même pour le 2e essai de la 1re épreuve : initRace remet tout (rider au départ, chrono, adversaires et
# leurs écarts lus dans l'effectif 0x80057464, caméra, sons), et la course repart avec son compte à rebours. Rendre 2
# sans rien enregistrer = la même descente rejouée. À la 1re épreuve, les adversaires refont aussi leur essai (le
# tableau « 1stTRY » repasse) : leurs notes peuvent changer, comme à chaque essai du jeu (elles dépendent du rand()
# du BIOS et du temps : remettre la graine 0xA0009010 n'a redonné que la 1re, essayé puis retiré).
#   SBC1 : le menu de pause (func_80074280, lignes = 6 pointeurs de textes en 0x800911B8, ligne nulle = absente)
#     n'a que les lignes 2 (Continue) et 5 (Exit), mais sa table de sauts (0x8008AAD8, choix + 2) mène déjà la ligne
#     3 au code de sortie 1 (0x8008EA54), que la course traduit en 2... puis passe à l'enregistrement de l'essai
#     (sbc1_record_run 0x8005FBB4 : points dans l'effectif, essai suivant). `rres` (sur ce `jal`, 0x8005D494) rend 2
#     sans enregistrer quand le code de sortie vaut 1 (seule la ligne 3, donc Retry, le donne).
#   SBC2 : la ligne 3 est Retire ; elle passe en ligne 4 (sbc2_init_race 0x8005B95C : `sw` en +16 au lieu de +12,
#     et les mots 5 et 6 de la table de sauts 0x8008D414 échangés : la ligne 4 mène au code de Retire, la ligne 3 à
#     `rsel`, qui pose le code de sortie 1, jamais utilisé par SBC2). Après la boucle, la course appelle l'écran de
#     résultats (func_80061914, 0x8005DA3C) qui rend l'état suivant : `rres` rend 2 sans résultats pour le code 1.
#   Le menu : son appel (SBC1 0x8005CB34, SBC2 0x8005D0D0) passe par `rmenu`, qui écrit la ligne 3 (le texte
#     « Retry (n) » de la grotte, chiffre mis à jour) en Compétition (mode 0x80057420 : 0 en SBC1, 1 en SBC2), mod
#     actif et essais restants, sinon la laisse nulle, puis saute au menu (a0..a3 et la pile intacts). Même police,
#     mêmes couleurs que Continue / Exit (c'est le menu du jeu qui l'écrit).
# Compteur : essais utilisés, mot 0x80028CF8 de l'exe (fonction morte 0x80028CC4, après `hmv` de hardmirror ; mis
# à 0 par le patch ; l'exe reste en mémoire : le compteur survit aux chargements des overlays et aux écrans du
# championnat). `rres` l'augmente au moment où la course est vraiment relancée.
# vNN (retrysave, demande du propriétaire : « quand on load, on retrouve les 3 retry [...] faut conserver hein les
# retry utilisés ») : le compteur est sauvegardé avec la Compétition et rechargé au LOAD.
#   - NEW : remis à 0 à la sortie de l'écran des modes (MODE_SEL 0x8005B6E0..0x8005B708, le choix de l'écran suivant :
#     Compétition (mode 0x80057420 = 0) à la manche 0 (0x80057458) = une NOUVELLE Compétition, l'état 3 ; réécrit sans
#     changer ce choix, avec `sw zero` au compteur sur ce seul chemin). Avant (v115..v119), `rnew` le remettait à 0 à
#     TOUTE sortie de l'écran (0x8005B70C), donc aussi après un LOAD, qui passe avant cette sortie : 3 Retry rendus.
#   - fichier de la carte : un octet par case de sauvegarde après les cases de saves (fichier 0xED0 + case - 1, place
#     libre du fichier, gardée par les écritures du jeu qui relisent et réécrivent tout le fichier) : (0xA0 | essais
#     utilisés) xor l'octet bas de la somme du bloc de la case (case 1 : 0x218 ; cases 2..4 : le mot devant le bloc).
#     Un fichier sans cet octet (0) ou dont le bloc a changé sans lui (autre somme) se lit « 0 utilisé » (3 Retry).
#   - SAVE de la case 1 (SBC2, la sauvegarde 0x8008601C) : la somme du bloc (0x8008609C, `jal 0x80018320`) passe par
#     `rsv`, qui écrit l'octet de la case 1 avec cette somme (s0 = le bloc, en 0xBB4 du fichier). Le mod saves, pour
#     une case 2..4, écrit lui-même l'octet de sa case et revient après cet appel (la case 1 n'a pas changé) : `rsv`
#     ne voit que les SAVE de la case 1 (jeu d'origine, saves absent ou coupé, ou case 1 choisie).
#   - LOAD de la case 1 (exe 0x8001961C, le LOAD du jeu, appelé seulement par MODE_SEL 0x800684BC) : réécrit (même
#     logique, mêmes codes de retour) pour lire 0xD00 octets du fichier (0x200..0xEFF, cadre 0xD40 au lieu de 0xAC0)
#     au lieu de 0xA80, puis, après le chargement du bloc (0x800197EC), poser le compteur d'après l'octet de la case 1.
#     Le mod saves pose celui d'une case 2..4 dans son propre LOAD.
# Le RETRY ROUND du GAME OVER (mod radar, boost.py) garde son propre compteur (0x801F3FEC) et ne touche pas celui-ci.
# Grottes : fonctions mortes vérifiées (aucun appel, saut, pointeur ni mot du Remix) : SBC1 0x80073D70 (ancienne
# variante du menu), SBC2 0x80077CE4 ; exe 0x80028CF8 (le compteur ; 0x80028CEC..0x80028CF7, `rnew` jusqu'à v119, rendus).
import struct
from asm import asm

OVL, EXE_BASE = 0x8005AEA8, 0x8000F800
EXE = '/SCES_009.92'
RETRIES = 3
CNT = 0x80028CF8                       # exe : essais utilisés dans cette compétition (0..3)
EXE_CAVE = (0x80028CF8, 0x80028CFC)    # le compteur, dans la fonction morte 0x80028CC4 (après hmv de hardmirror)
SWITCH, OFF_BIT = 0x80057440, 0x0400   # bit 10 : 1 = coupé (ligne 37 de l'écran REMIX)
MODE = 0x80057420
TEXT = b'Retry (3)\0'
DIGIT = TEXT.index(b'3')
NEW_SITE, NEW_END = 0x8005B6E0, 0x8005B70C     # MODE_SEL : le choix de l'écran suivant, avant la sortie (0x8005B70C)
NEW_OLD = [0x3C028005, 0x8C427420, 0x00000000, 0x14400007, 0x00000000, 0x3C028005, 0x8C427458, 0x00000000,
           0x14400002, 0x24110006, 0x24110003]
# sauvegarde : un octet par case (fichier 0xED0 + case - 1) = (MARK | essais utilisés) xor l'octet bas de la somme du bloc
FILE_BYTE, MARK, SLOT1 = 0xED0, 0xA0, 0xBB4
CSUM = 0x80018320                              # exe : somme de contrôle (a0, a1 = longueur)
SAVE_CSUM = 0x8008609C                         # SBC2, dans la sauvegarde 0x8008601C : jal CSUM (le bloc de la case 1, s0)
LOAD_FN, LOAD_END = 0x8001961C, 0x80019724     # exe : le LOAD du jeu (appelé seulement par MODE_SEL 0x800684BC)
LOAD_MD5 = 'ee6c364962e01d742a703efaf6bd9c71'   # ses octets d'origine
CARD_A, CARD_B, CARD_C, CARD_END = 0x80017A04, 0x80017C9C, 0x80017E34, 0x80017B38
OPEN, SEEK, READ, CLOSE = 0x8003CC1C, 0x8003CC2C, 0x8003CC3C, 0x8003CC5C
NAME, HDR_CHECK, COMP_LOAD = 0x80010514, 0x80019724, 0x800197EC
# fichier, mode, grotte, menu (6 mots), appel du menu, fonction du menu, appel remplacé par rres et sa fonction,
# code de sortie de la course
SITES = {
    '/SBC1.BIN': dict(mode=0, cave=(0x80073D70, 0x80073F20), menu=0x800911B8, msite=0x8005CB34, mfn=0x80074280,
                      rsite=0x8005D494, rfn=0x8005FBB4, code=0x8008EA54),
    '/SBC2.BIN': dict(mode=1, cave=(0x80077CE4, 0x80077ED0), menu=0x8009BD80, msite=0x8005D0D0, mfn=0x800752A8,
                      rsite=0x8005DA3C, rfn=0x80061914, code=0x80091450,
                      table=0x8008D414, retire=0x8005B95C, back=0x8005D198, retire_fn=0x8005D10C, code2_fn=0x8005D160,
                      csite=SAVE_CSUM),
}
CAVE_HEAD = {'/SBC1.BIN': 0x27BDFFB8, '/SBC2.BIN': 0x3C03800A}   # 1er mot des fonctions mortes


def H(a): return (a + 0x8000) >> 16
def L(a): return a - (H(a) << 16)
def J(op, t): return (op << 26) | ((t >> 2) & 0x3FFFFFF)


def code(s):
    """routines d'un overlay ; le texte « Retry (3) » après le code"""
    S = ['rmenu:', 'lui t0, 0x8005', f'lw t1, {L(MODE)}(t0)', f'lhu t2, {L(SWITCH)}(t0)', f'addiu t7, zero, {s["mode"]}',
         'bne t1, t7, rm0', f'andi t2, t2, {OFF_BIT:#x}', 'bnez t2, rm0', f'lui t3, {H(CNT):#x}', f'lw t3, {L(CNT)}(t3)', 'nop',
         f'slti t4, t3, {RETRIES}', 'beqz t4, rm0', f'addiu t4, zero, {ord("0") + RETRIES}', 'subu t4, t4, t3',
         f'lui t5, {H(0):#x}', 'addiu t5, t5, 0',          # remplacés plus bas par l'adresse du texte
         'b rm1', f'sb t4, {DIGIT}(t5)',
         'rm0:', 'move t5, zero',
         'rm1:', f'lui t6, {H(s["menu"]):#x}', f'j {s["mfn"]:#x}', f'sw t5, {L(s["menu"]) + 12}(t6)',
         # rres : code de sortie 1 (Retry) -> état 2 (la même épreuve rejouée), essai compté ; sinon la fonction du jeu
         'rres:', f'lui t0, {H(s["code"]):#x}', f'lw t0, {L(s["code"])}(t0)', 'addiu t1, zero, 1', 'bne t0, t1, rr9',
         f'lui t2, {H(CNT):#x}', f'lw t3, {L(CNT)}(t2)', 'addiu v0, zero, 2', 'addiu t3, t3, 1', 'jr ra', f'sw t3, {L(CNT)}(t2)',
         'rr9:', f'j {s["rfn"]:#x}', 'nop']
    if 'table' in s:   # SBC2 : la ligne 3 (Retry) pose le code de sortie 1, comme les autres lignes posent le leur
        S += ['rsel:', 'addiu v0, zero, 1', f'lui at, {H(s["code"]):#x}', f'sw v0, {L(s["code"])}(at)', f'j {s["back"]:#x}',
              'addiu a1, zero, -1']
    if 'csite' in s:   # rsv : la somme du bloc de la case 1 (a0 = s0 = le bloc), puis l'octet de la case 1 (essais utilisés)
        S += ['rsv:', 'addiu sp, sp, -0x18', 'sw ra, 0x10(sp)', f'jal {CSUM:#x}', 'nop',
              f'lui t0, {H(CNT):#x}', f'lw t0, {L(CNT)}(t0)', 'lw ra, 0x10(sp)', f'ori t0, t0, {MARK:#x}', 'xor t0, t0, v0',
              f'sb t0, {FILE_BYTE - SLOT1:#x}(s0)', 'jr ra', 'addiu sp, sp, 0x18']
    org = s['cave'][0]
    c, lab = asm(S, org)
    text = org + 4 * len(c)
    S[S.index(f'lui t5, {H(0):#x}')] = f'lui t5, {H(text):#x}'; S[S.index('addiu t5, t5, 0')] = f'addiu t5, t5, {L(text)}'
    c, lab = asm(S, org)
    blob = b''.join(struct.pack('<I', w) for _, w in c) + TEXT
    blob += bytes((-len(blob)) % 4)
    assert org + len(blob) <= s['cave'][1], hex(org + len(blob))
    return blob, lab


def new_code():
    """MODE_SEL 0x8005B6E0..0x8005B708 : le même choix de l'écran suivant (s1), et le compteur à 0 pour une NOUVELLE
    Compétition (mode 0, manche 0 -> s1 = 3) ; 0x8005B70C (la sortie) inchangé"""
    c, _ = asm(['lui v0, 0x8005', 'lw v0, 0x7420(v0)', 'lui v1, 0x8005', f'bnez v0, {NEW_END:#x}', 'lw v0, 0x7458(v1)', 'nop',
                f'bnez v0, {NEW_END:#x}', 'addiu s1, zero, 6', f'lui v1, {H(CNT):#x}', f'sw zero, {L(CNT)}(v1)', 'addiu s1, zero, 3'],
               NEW_SITE)
    assert NEW_SITE + 4 * len(c) == NEW_END
    return [w for _, w in c]


def load_code():
    """exe 0x8001961C : le LOAD du jeu, réécrit (mêmes appels, mêmes codes de retour : 1 chargée, 0 bloc refusé ou
    fichier absent, -1 pas de carte, -2 / -6 carte, -4 en-tête) ; lit 0xD00 octets (fichier 0x200..0xEFF) au lieu de
    0xA80 et pose le compteur d'après l'octet de la case 1 (FILE_BYTE) et la somme du bloc (0x218)"""
    F, CTX = 0xD40, 0xD10
    S = [f'addiu sp, sp, -{F:#x}', f'sw s1, {F - 12:#x}(sp)', f'sw s0, {F - 16:#x}(sp)', f'sw ra, {F - 8:#x}(sp)',
         f'jal {CARD_A:#x}', f'addiu a0, sp, {CTX:#x}', f'jal {CARD_B:#x}', f'addiu a0, sp, {CTX:#x}', 'bltz v0, end', 'addiu s1, zero, -1',
         f'jal {CARD_C:#x}', f'addiu a0, sp, {CTX:#x}', 'bnez v0, e2', 'addiu v1, zero, 1', 'move s1, zero',
         f'lui a0, {H(NAME):#x}', f'addiu a0, a0, {L(NAME)}', f'jal {OPEN:#x}', 'addiu a1, zero, 1', 'move s0, v0', 'bltz s0, end',
         'move a0, s0', 'addiu a1, zero, 0x200', f'jal {SEEK:#x}', 'move a2, zero',
         'move a0, s0', 'addiu a1, sp, 0x10', f'jal {READ:#x}', 'addiu a2, zero, 0xD00', 'addiu v1, zero, 0xD00', 'bne v0, v1, e6',
         'addiu a0, sp, 0x10', f'jal {HDR_CHECK:#x}', 'addiu s1, zero, -4', 'bltz v0, cl', 'andi v0, v0, 2', 'beqz v0, cl',
         'addiu a0, sp, 0x10', f'jal {COMP_LOAD:#x}', f'addiu a1, sp, {0x10 + SLOT1 - 0x200:#x}',
         # l'octet de la case 1 xor l'octet bas de la somme du bloc (fichier 0x218) : MARK | n, n = 0..3, sinon 0
         f'lbu t0, {0x10 + FILE_BYTE - 0x200:#x}(sp)', f'lbu t1, {0x10 + 0x218 - 0x200:#x}(sp)', 'sltiu s1, v0, 1', 'xor t0, t0, t1',
         f'addiu t0, t0, -{MARK:#x}', f'sltiu t1, t0, {RETRIES + 1}', 'bnez t1, ok', f'lui t1, {H(CNT):#x}', 'move t0, zero',
         'ok:', 'b cl', f'sw t0, {L(CNT)}(t1)',
         'e2:', 'bne v0, v1, end', 'addiu s1, zero, -6', 'b end', 'addiu s1, zero, -2',
         'e6:', 'addiu s1, zero, -6',
         'cl:', f'jal {CLOSE:#x}', 'move a0, s0',
         'end:', f'jal {CARD_END:#x}', f'addiu a0, sp, {CTX:#x}', 'move v0, s1', f'lw ra, {F - 8:#x}(sp)', f'lw s1, {F - 12:#x}(sp)',
         f'lw s0, {F - 16:#x}(sp)', 'jr ra', f'addiu sp, sp, {F:#x}']
    c, _ = asm(S, LOAD_FN)
    assert LOAD_FN + 4 * len(c) <= LOAD_END, hex(LOAD_FN + 4 * len(c))
    w = [x for _, x in c]
    return w + [0] * ((LOAD_END - LOAD_FN) // 4 - len(w))


def ops(disc):
    out = []
    for f, s in SITES.items():
        b = disc.read_file(f)
        w = lambda a: struct.unpack_from('<I', b, a - OVL)[0]
        lo, hi = s['cave']
        assert w(lo) == CAVE_HEAD[f] and w(lo - 8) == 0x03E00008, f          # la fonction morte (après un jr ra)
        assert w(s['msite']) == J(3, s['mfn']) and w(s['rsite']) == J(3, s['rfn']), f
        blob, lab = code(s)
        for i in range(0, len(blob), 4):
            out.append(['w', f, lo + i - OVL, w(lo + i), struct.unpack_from('<I', blob, i)[0]])
        out.append(['w', f, s['msite'] - OVL, w(s['msite']), J(3, lab['rmenu'])])
        out.append(['w', f, s['rsite'] - OVL, w(s['rsite']), J(3, lab['rres'])])
        if 'table' in s:
            t3, t4 = s['table'] + 4 * (3 + 2), s['table'] + 4 * (4 + 2)      # entrées des lignes 3 et 4 (choix + 2)
            assert w(t3) == s['retire_fn'] and w(t4) == s['code2_fn'], f
            out.append(['w', f, t3 - OVL, w(t3), lab['rsel']])
            out.append(['w', f, t4 - OVL, w(t4), s['retire_fn']])
            old = w(s['retire'])                                              # sw v0, 12(menu) -> 16(menu) : Retire en ligne 4
            assert old == 0xAC220000 | (L(s['menu']) + 12) & 0xFFFF, (f, hex(old))
            out.append(['w', f, s['retire'] - OVL, old, 0xAC220000 | (L(s['menu']) + 16) & 0xFFFF])
    # SBC2 : la somme du bloc de la case 1 dans la sauvegarde -> rsv
    sb = disc.read_file('/SBC2.BIN')
    s, site = SITES['/SBC2.BIN'], SITES['/SBC2.BIN']['csite']
    assert struct.unpack_from('<I', sb, site - OVL)[0] == J(3, CSUM)
    out.append(['w', '/SBC2.BIN', site - OVL, J(3, CSUM), J(3, code(s)[1]['rsv'])])
    # MODE_SEL : NEW remet le compteur à 0
    m = disc.read_file('/MODE_SEL.BIN')
    for i, x in enumerate(new_code()):
        a = NEW_SITE + 4 * i
        old = struct.unpack_from('<I', m, a - OVL)[0]
        assert old == NEW_OLD[i], hex(a)
        if old != x: out.append(['w', '/MODE_SEL.BIN', a - OVL, old, x])
    # exe : le compteur (0) ; le LOAD du jeu
    e = disc.read_file(EXE)
    we = lambda a: struct.unpack_from('<I', e, a - EXE_BASE)[0]
    assert we(0x80028CC4) == 0x27BDFFE8 and we(0x80028CFC) == 0x03E00008      # la fonction morte 0x80028CC4 (fin : jr ra)
    out.append(['w', EXE, CNT - EXE_BASE, we(CNT), 0])
    import hashlib
    assert hashlib.md5(e[LOAD_FN - EXE_BASE:LOAD_END - EXE_BASE]).hexdigest() == LOAD_MD5
    for i, x in enumerate(load_code()):
        a = LOAD_FN + 4 * i
        if we(a) != x: out.append(['w', EXE, a - EXE_BASE, we(a), x])
    return out


def check(pkg):
    """aucun autre mod n'écrit les mots de retry"""
    mine = {(op[1], op[2]) for op in pkg['ops']['retry'] if op[0] == 'w'}
    for feat, L_ in pkg['ops'].items():
        if feat == 'retry': continue
        for op in L_:
            if op[0] == 'w' and (op[1], op[2]) in mine: raise ValueError('mot de retry aussi écrit par %s : %s 0x%x' % (feat, op[1], op[2]))
            if op[0] in ('b', 'bs') and op[1] in {f for f, _ in mine}:
                n = len(op[3]) // 2 if op[0] == 'b' else sum(x[1] if x[0] == 0 else len(x[1]) // 2 for x in op[3])
                if any(f == op[1] and op[2] <= o < op[2] + n for f, o in mine): raise ValueError('octets de retry écrits par ' + feat)
    return len(mine)


if __name__ == '__main__':
    import sys, os
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools'))
    import cb2disc
    for op in ops(cb2disc.Disc(sys.argv[1])):
        base = EXE_BASE if op[1] == EXE else OVL
        print(op[0], op[1], hex(op[2] + base), '%08X -> %08X' % (op[3], op[4]))
