# Mod `hardmirror`, v128 : l'ordre des déblocages de la Compétition (« finir le Mirror m'a débloqué le Hard, et je
# n'aurais pas dû avoir le Mirror + Hard »).
#
#   Compétition normale sur le podium -> MIRROR (le jeu) ;
#   Compétition MIRROR sur le podium  -> HARD, et seulement HARD (le jeu) ;
#   Compétition HARD sur le podium    -> HARD MIRROR (Remix : L1 + R1 + X sur Competition).
#
# Avant la v128, la manip L1 + R1 + X (crochet `hm`, remix/hmlabel.py) et la bulle « H+M L1+R1+X » de la télé de
# l'écran des modes suivaient le déblocage du Hard : finir le Mirror ouvrait les deux d'un coup. Le jeu n'a pas de
# drapeau pour la fin du Hard (ENDING ne regarde que le Mirror du mode en cours : un podium en HARD ne débloque rien,
# seule une 1re place y donne Snowman), il en faut un, gardé dans la sauvegarde :
#
#   bit 2 (valeur 4) du mot « Hard débloqué » 0x80057446 (u16, le jeu n'y écrit que 0 ou 1 et ne le teste que
#   contre 0 : ENDING beqz / bnez, MODE_SEL beqz, la télé « non nul = affichée », progress `sltu`, news `beqz`).
#   Il fait partie de la copie 0x80057434..0x8005744D de la progression : sauvegardé, rechargé, jamais effacé par
#   le jeu (seul INIT, pour une nouvelle sauvegarde, remet 0).
#
# 1. ENDING (func_8005D208, la fin de la Compétition, place finale 0x80057460) : la branche « podium, pas en Mirror »
#    (0x8005D32C..0x8005D37C : Mirror débloqué + pistes si ce n'est pas déjà fait, sinon message de Snowman) est
#    réécrite dans ses 21 mots, sans place en plus ni cadre de pile (la pile de cette fin descend bas, CLAUDE.md) :
#    le même travail, plus « si le mode en cours est HARD (0x8005742C), 0x80057446 |= 4 ». En HARD MIRROR, le jeu
#    passe par la branche Mirror (Hard déjà débloqué : rien) : la fin du H+M ne débloque rien de plus.
#    Pas de message à l'écran pour ce déblocage (le jeu n'a d'images que pour MIRROR, HARD et Snowman) : la bulle
#    H+M de la télé apparaît au retour sur l'écran des modes, la page de progression passe à OK.
# 2. MODE_SEL, la manip : le saut `j hm` (0x8005B81C) avait un délai `nop` ; il devient `lhu v1, 0x7446(at)`
#    (at = 0x80050000 : le jeu vient d'écrire 0x80057432). `hm` (remix/hmlabel.py) ne pose le Mirror que si R1 est
#    tenu ET le bit 4 levé (v1 & 4, décalé sur le bit de R1). v1 est libre là (la suite appelle rand(), puis le
#    jeu le recalcule). Sans le bit : L1 + R1 + X = HARD, comme L1 + X.
# 3. MODE_SEL, la télé (func_80064798, a2 = numéro de bulle) : la bulle 2 (H+M) passe par le chemin de la bulle 0
#    (HARD) depuis la v17 (0x800647DC) : t2 = 0x80057446, non nul = affichée. 0x800647F8 / 0x800647FC
#    (`j 0x80064824` / `addiu t1, zero, 0x2C0`) deviennent `j 0x80064820` / `srlv t2, t2, a2` : t2 >> 0 pour HARD
#    (inchangé), t2 >> 2 pour H+M (le bit 4). 0x80064820 fait le même `addiu t1, zero, 0x2C0`.
# 4. Tout débloquer : `unlock` (INIT, nouvelle sauvegarde : 0x8005B268 `lui at, 0x8005` -> `addiu v1, zero, 5`, at
#    vaut déjà 0x80050000 et 0x8005B26C écrit v1 dans 0x80057446) et UNLOCK EVERYTHING de l'écran REMIX
#    (options.UNLOCK : 5 au lieu de 1) ouvrent aussi le HARD MIRROR.
#
# Sauvegardes : une partie de Compétition HARD MIRROR déjà sauvegardée se recharge en HARD MIRROR (le bloc de
# Compétition garde ses deux drapeaux, docs/progression.md) ; le bit, une fois levé, reste. Une carte qui avait le
# Hard avant la v128 n'avait aucune trace d'un HARD fini (le jeu ne l'écrit nulle part) : le H+M s'y rouvre en
# finissant le HARD sur le podium (le bit 4 n'existait pas).
import struct
from asm import asm

OVL = 0x8005AEA8
MO, EN, INIT = '/MODE_SEL.BIN', '/ENDING.BIN', '/INIT.BIN'
HM_BIT = 4                                   # bit de 0x80057446 : HARD MIRROR débloqué
G_HARD, G_UNLOCK_HARD = 0x8005742C, 0x80057446
HM_SITE = 0x8005B81C                         # MODE_SEL : j hm (son délai suit)
TV = (0x800647F8, 0x800647FC)                # MODE_SEL : j 0x80064824 / addiu t1, zero, 0x2C0
END = (0x8005D32C, 0x8005D380)               # ENDING : la branche « podium, pas en Mirror »
UNL = 0x8005B268                             # INIT (`unlock`) : lui at, 0x8005 (avant sh v1, 0x7446(at))
UNLOCK_OLD, UNLOCK_NEW = (0x240F0001, 0xA70F7446), (0x240F0000 | (1 | HM_BIT), 0xA70F7446)   # options : addiu t7 / sh t7, 0x7446(t8)


def ending_words():
    src = ['lui at, 0x8005', 'lh v0, 0x7444(at)', 'lh v1, 0x742c(at)',
           'bnez v0, mok', 'addiu v0, zero, 1',
           'sh v0, 0x7444(at)', 'addiu v0, zero, 3', 'sh v0, 0x743e(at)', 'addiu v0, zero, 10', 'sh v0, 0x743c(at)',
           'j 0x8005d380', 'addiu s1, zero, 1',
           'mok:', 'beqz v1, snow', 'lhu v0, 0x7446(at)', 'nop', f'ori v0, v0, {HM_BIT}', 'sh v0, 0x7446(at)',
           'snow:', 'addiu v0, s1, -3', 'bnez v0, 0x8005d380', 'addiu s1, zero, -1', 'addiu s1, zero, 2']
    w, _ = asm(src, END[0])
    assert len(w) == (END[1] - END[0]) // 4 and w[-1][0] == END[1] - 4, len(w)
    return w


def hm_gate():
    """mots de `hm` qui testent R1 et le bit HARD MIRROR (v1 = 0x80057446, chargé dans le délai de j hm) -> v0"""
    assert HM_BIT == 4                       # décalé d'un bit : celui de R1 (8) dans la manette 0x800832BA
    return ['lui v0, 0x8008', 'lhu v0, 0x32ba(v0)', f'andi v1, v1, {HM_BIT}', 'sll v1, v1, 1', 'and v0, v0, v1']


def ops(disc):
    mo, en = disc.read_file(MO), disc.read_file(EN)
    wo = lambda a: struct.unpack_from('<I', mo, a - OVL)[0]
    we = lambda a: struct.unpack_from('<I', en, a - OVL)[0]
    # le jeu tel que décrit plus haut
    assert wo(HM_SITE) == 0x08016E16 and wo(HM_SITE + 4) == 0 and wo(HM_SITE - 8) == 0x3C018005
    assert wo(0x800647F0) == 0x3C0A8005 and wo(0x800647F4) == 0x954A7446 and wo(TV[0]) == 0x08019209 and wo(TV[1]) == 0x240902C0
    assert wo(0x80064820) == 0x240902C0 and wo(0x800647C8) == 0x10C00006    # beqz a2 (bulle 0) -> 0x800647E4
    assert we(0x8005D2F0) == 0x1040000E and we(0x8005D32C) == 0x3C028005 and we(0x8005D330) == 0x84427444
    assert we(0x8005D348) == 0xA4227444 and we(0x8005D360) == 0xA422743C and we(0x8005D37C) == 0x24110002
    assert we(0x8005D380) == 0x00111400                                  # sll v0, s1, 16
    out = [['w', MO, HM_SITE + 4 - OVL, 0, 0x94237446],                  # lhu v1, 0x7446(at)
           ['w', MO, TV[0] - OVL, wo(TV[0]), (2 << 26) | ((0x80064820 >> 2) & 0x3FFFFFF)],
           ['w', MO, TV[1] - OVL, wo(TV[1]), (6 << 21) | (10 << 16) | (10 << 11) | 6]]   # srlv t2, t2, a2
    out += [['w', EN, a - OVL, we(a), x] for a, x in ending_words()]
    return out


def mine(op):
    if op[0] != 'w': return False
    a = op[2] + OVL
    return (op[1] == MO and a in (HM_SITE + 4, TV[0], TV[1])) or (op[1] == EN and END[0] <= a < END[1])


def merge(disc, hm_ops):
    return [op for op in hm_ops if not mine(op)] + ops(disc)


def unlock_merge(disc, unlock_ops):
    init = disc.read_file(INIT); old = struct.unpack_from('<I', init, UNL - OVL)[0]
    assert old == 0x3C018005 and struct.unpack_from('<I', init, UNL + 4 - OVL)[0] == 0xA4207446
    keep = [op for op in unlock_ops if not (op[0] == 'w' and op[1] == INIT and op[2] == UNL - OVL)]
    assert any(op[0] == 'w' and op[1] == INIT and op[2] == UNL + 4 - OVL and op[4] == 0xA4237446 for op in keep)
    return keep + [['w', INIT, UNL - OVL, old, 0x24030000 | (1 | HM_BIT)]]


def options_fix(opt_ops):
    """UNLOCK EVERYTHING : 1 -> 5 dans 0x80057446, dans les ops déjà construites de `options` (même mot que
    options.UNLOCK reconstruit ; évite de refaire les lettres du mod sous Windows) -> nombre de mots changés"""
    a, b = struct.pack('<2I', *UNLOCK_OLD), struct.pack('<2I', *UNLOCK_NEW)
    n = 0
    for op in opt_ops:
        if op[0] == 'append' and isinstance(op[2], str):
            d = bytes.fromhex(op[2]); n += d.count(a); op[2] = d.replace(a, b).hex()
    words = [op for op in opt_ops if op[0] == 'w']
    for i in range(len(words) - 1):
        if words[i][4] == UNLOCK_OLD[0] and words[i + 1][4] == UNLOCK_OLD[1] and words[i + 1][2] == words[i][2] + 4:
            words[i][4] = UNLOCK_NEW[0]; n += 1
    return n
