# Mod `hardmirror`, v112 : le mode HARD / MIRROR / HARD MIRROR écrit sur l'écran BOARDER, et le son de la manip
# Hard + Mirror réglable par une seule constante.
#
# 1. Étiquette de l'écran BOARDER (choix du rider, MAIN_SEL). Le jeu garde le mode choisi sur l'écran des modes dans
#    deux s16 de l'exe, remis à 0 à l'entrée de MODE_SEL (0x8005B094 / 0x8005B09C) et posés à la validation
#    (mode_sel_cursor_input, 0x8005B750) : G_HARD 0x8005742C (L1 + X sur Competition, avec 10 manches en
#    0x80057432) et G_MIRROR 0x8005742E (R1 + X ; le crochet `hm` de remix.py pose les deux avec L1 + R1 + X).
#    (0x80057444 / 0x80057446 sont les déblocages du Mirror et du Hard, pas le mode en cours.)
#    sel_drawBoarderInfo (MAIN_SEL 0x800625E4, la fiche du rider de l'écran BOARDER, appelée seulement par
#    sel_drawBoarderStats 0x80061164 / 0x80061394 / 0x80061788) : après les six caractéristiques, 0x800627B8
#    `move a0, s4` (le délai `move a2, zero` suit) devient `jal hmtx`. hmtx écrit, quand le mode est actif, « HARD »
#    puis « MIRROR » (une ligne chacun, les deux pour HARD MIRROR, rien en mode normal) avec la fonction de texte du
#    menu (main_sel_draw_text 0x8005E784 : police 1 du jeu, 8 x 12, lettres blanches cernées de sombre, comme
#    « R1 : MAX » ; teintes du jeu : 3 rouge pour HARD, 5 bleu pour MIRROR), en haut de l'écran entre le titre
#    BOARDER et le portrait (gris uni du mur : rien n'y est dessiné), centré au-dessus du rider. Il rend la main avec
#    a1 = la primitive suivante (le jeu la range aussitôt dans 0x80058E0C), a0 = s4 et a2 = 0 comme le jeu.
#    Code : fin de la fonction morte 0x80078F54..0x800790B8 de MAIN_SEL (news y range ses textes jusqu'à 0x8007901C :
#    news.MS_STR s'arrête désormais à CODE[0]) ; textes : fin de la fonction morte 0x80079F3C..0x8007A074 (ncomp de
#    news jusqu'à 0x8007A040 : news.MS_CODE2 s'arrête à DATA[0]). Interrupteur de l'écran REMIX : 0x800627B8 est un
#    site de `hardmirror` (remix/toggle_sites.py) : mod coupé = mot d'origine, plus d'étiquette.
#
# 2. Le son de la manip. Le jeu (mode_sel_cursor_input) joue, à la validation de Competition avec L1 (Hard) ou R1
#    (Mirror), un cri d'encouragement tiré au hasard : rand() % 2 + 15, son 15 ou 16 de la banque 1 (bank1_play
#    0x80015EA4, voix 0x20000), qui est SEL_VO.VB dans les menus (jeu de sons 3, 17 sons, 16 kHz) ; s1 = 1 empêche
#    alors le bip de validation (bruitage 4 de SEL_SE). Le crochet `hm` (L1 + R1 + X : Hard, puis Mirror si R1 est
#    tenu) repart dans le même tirage (0x8005B858) : HARD, MIRROR et HARD MIRROR font donc le même son, 15 ou 16 au
#    hasard (vérifié dans Beetle PSX : corrélation 0,96 avec le son 15 dans les trois cas, même état de départ).
#    HM_SOUND = None garde ce comportement (les 9 mots de `hm` de remix.py, inchangés). HM_SOUND = n (0..16, un son
#    de SEL_VO) : `hm` joue le son n, toujours le même, à la place du tirage : 10 mots (le 10e mot de la cave,
#    0x8004F89C, était libre) ; at vaut déjà 0x80050000 au crochet (le jeu vient d'écrire 0x80057432) ; la suite
#    saute dans le code du jeu en 0x8005B878 (`jal bank1_play` / délai `addiu a1, v0, 15`) avec a0 = 0x20000,
#    v0 = n - 15, s1 = 1, puis le jeu reprend en 0x8005B880 comme après son cri.
import struct
from asm import asm

OVL, EXE_BASE = 0x8005AEA8, 0x8000F800
MS = '/MAIN_SEL.BIN'
EXE = '/SCES_009.92'
G_HARD, G_MIRROR = 0x8005742C, 0x8005742E
TEXT = 0x8005E784                          # main_sel_draw_text(ots, p, texte, x, y, couleur, police) -> p suivant
SITE, SITE_OLD = 0x800627B8, 0x0280_2021   # sel_drawBoarderInfo : move a0, s4
CODE = (0x80079020, 0x800790B8)            # fin d'une fonction morte de MAIN_SEL (après les textes de news)
DATA = (0x8007A044, 0x8007A074)            # fin d'une autre (après ncomp de news)
FONT = 1                                   # police du menu : blanc cerné de sombre, 8 x 12
LINES = [('HARD', G_HARD, 3), ('MIRROR', G_MIRROR, 5)]   # texte, drapeau, teinte du jeu (3 rouge, 5 bleu)
CX, Y0, DY = 158, 22, 14                   # centre (x écran 0..319), 1re ligne, pas entre les lignes

# son de la manip L1 + R1 + X : None = celui du jeu (cri 15 ou 16 au hasard, comme HARD et MIRROR) ;
# un nombre n = le son n de SEL_VO.VB (banque 1 des menus), toujours le même
HM_SOUND = 7                               # v113 : « Show me what you got! », choisi par le propriétaire
HM, HM_END = 0x8004F878, 0x8004F8A0        # la cave de `hm` (remix.py)
HM_SITE = 0x8005B81C                       # MODE_SEL : j hm


def H(a): return (a + 0x8000) >> 16
def L(a): return a - (H(a) << 16)
def J(op, t): return (op << 26) | ((t >> 2) & 0x3ffffff)


def strings():
    """-> (octets à DATA[0], adresses des textes)"""
    out, at = b'', []
    for t, _, _ in LINES:
        at.append(DATA[0] + len(out)); out += t.encode() + b'\0'; out += bytes((-len(out)) % 4)
    return out, at


def label_code():
    _, at = strings()
    c = ['hmtx:', 'addiu sp, sp, -0x28', 'sw ra, 0x24(sp)', f'addiu t4, zero, {Y0}', 'sw t4, 0x20(sp)']
    for k, ((t, flag, col), sa) in enumerate(zip(LINES, at)):
        c += [f'lui t0, {H(flag)}', f'lh t0, {L(flag)}(t0)', f'lui a2, {H(sa)}', f'beqz t0, hmn{k}', f'addiu a2, a2, {L(sa)}',
              'lw t4, 0x20(sp)', f'addiu t5, zero, {col}', 'sw t4, 0x10(sp)', 'addiu t4, t4, %d' % DY, 'sw t4, 0x20(sp)',
              'sw t5, 0x14(sp)', f'addiu t5, zero, {FONT}', 'sw t5, 0x18(sp)', 'move a0, s4',
              f'jal {TEXT}', f'addiu a3, zero, {CX - 4 * len(t)}', 'move a1, v0', f'hmn{k}:']
    c += ['lw ra, 0x24(sp)', 'move a0, s4', 'move a2, zero', 'jr ra', 'addiu sp, sp, 0x28']
    return c


def assemble():
    """-> mots [(adresse, mot)] de MAIN_SEL (code dans CODE puis DATA, textes dans DATA), adresse de hmtx"""
    st, _ = strings()
    src = label_code()
    ins = [l for l in src if not l.endswith(':')]
    room = (CODE[1] - CODE[0]) // 4
    tail = DATA[0] + len(st)
    if len(ins) > room:    # la fin du code passe dans DATA, après les textes (saut de CODE vers DATA)
        BR = ('j', 'jal', 'jr', 'beq', 'bne', 'beqz', 'bnez', 'bgez', 'bltz', 'blez', 'bgtz')
        cut, k = None, 0
        for i, l in enumerate(src):      # dernier point de coupe possible : ni après un saut, ni dans un délai
            if l.endswith(':'): continue
            k += 1
            if k > room - 2: break
            prev = [x for x in src[:i] if not x.endswith(':')]
            if not (prev and prev[-1].split()[0] in BR): cut = i
        head, rest = src[:cut] + [f'j {tail}', 'nop'], src[cut:]
    else:
        head, rest = src, []
    lab, pc = {}, CODE[0]                # adresses des labels, puis assemblage des deux parties
    for part, org in ((head, CODE[0]), (rest, tail)):
        pc = org
        for l in part:
            if l.endswith(':'): lab[l[:-1]] = pc
            else: pc += 4
    words, la = asm(head, CODE[0], lab)
    if rest:
        b, _ = asm(rest, tail, lab); words += b
        assert b[-1][0] < DATA[1], hex(b[-1][0])
    assert words[len([l for l in head if not l.endswith(':')]) - 1][0] < CODE[1]
    la = lab
    assert words[0][0] == CODE[0] and all(CODE[0] <= x < CODE[1] or DATA[0] <= x < DATA[1] for x, _ in words)
    words += [(DATA[0] + i, struct.unpack_from('<I', st, i)[0]) for i in range(0, len(st), 4)]
    assert len({x for x, _ in words}) == len(words), 'code et textes se chevauchent'
    return words, la['hmtx']


def hm_words(sound):
    """les mots de la cave `hm` : sound None = ceux de remix.py (tirage du jeu) ; sinon le son `sound` de SEL_VO"""
    if sound is None:
        src = ['hm:', 'lui v0, 0x8008', 'lhu v0, 0x32ba(v0)', 'nop', 'andi v0, v0, 8', 'beqz v0, 0x8005b858', 'addiu v0, zero, 1',
               'lui at, 0x8005', 'j 0x8005b858', 'sh v0, 0x742e(at)']
    else:
        assert 0 <= sound <= 16, sound           # SEL_VO.VB : 17 sons
        src = ['hm:', 'lui v0, 0x8008', 'lhu v0, 0x32ba(v0)', 'lui a0, 2', 'andi v0, v0, 8', 'beqz v0, 0x8005b858', 'addiu v0, zero, 1',
               'sh v0, 0x742e(at)', 'addiu s1, zero, 1', 'j 0x8005b878', f'addiu v0, zero, {sound - 15}']
    w, _ = asm(src, HM)
    assert w[-1][0] < HM_END
    return w


def ops(disc, sound=HM_SOUND):
    """ops ajoutées au mod `hardmirror` (étiquette de l'écran BOARDER, mots de `hm`)"""
    ms = disc.read_file(MS); exe = disc.read_file(EXE); mo = disc.read_file('/MODE_SEL.BIN')
    wm = lambda a: struct.unpack_from('<I', ms, a - OVL)[0]
    we = lambda a: struct.unpack_from('<I', exe, a - EXE_BASE)[0]
    wo = lambda a: struct.unpack_from('<I', mo, a - OVL)[0]
    # le jeu tel que décrit plus haut
    assert wm(SITE) == SITE_OLD and wm(SITE + 4) == 0x00003021, hex(wm(SITE))            # move a0, s4 / move a2, zero
    assert wm(SITE + 0x14) == 0xAC258E0C                                                  # sw a1, -0x71F4(at) (0x80058E0C)
    assert wm(0x800625E4) == 0x27BDFFB0 and wm(SITE - 0xD4) == 0x0C01731E                 # sel_drawBoarderInfo, jal label
    assert wm(TEXT) == 0x27BDFF20                                                         # addiu sp, sp, -0xE0
    assert wm(0x8007901C) == 0x0C00A861 and wm(0x800790B0) == 0x03E00008                  # la fonction morte (fin : jr ra)
    assert wm(0x8007A06C) == 0x03E00008 and wm(0x8007A074) == 0x3C038006                  # l'autre ; la suivante commence
    assert wo(HM_SITE) == 0x08016E16 and wo(HM_SITE - 8) == 0x3C018005 and wo(HM_SITE - 4) == 0xA4227432
    assert wo(0x8005B878) == 0x0C0057A9 and wo(0x8005B87C) == 0x2445000F and wo(0x8005B880) == 0x08016E4A
    words, hmtx = assemble()
    out = [['w', MS, a - OVL, wm(a), w] for a, w in words]
    out.append(['w', MS, SITE - OVL, SITE_OLD, J(3, hmtx)])
    out += [['w', EXE, a - EXE_BASE, we(a), w] for a, w in hm_words(sound)]
    return out


def mine(op):
    """op d'une version précédente de ce module (à remplacer)"""
    if op[0] != 'w': return False
    if op[1] == MS:
        a = op[2] + OVL
        return a == SITE or CODE[0] <= a < CODE[1] or DATA[0] <= a < DATA[1]
    return op[1] == EXE and HM <= op[2] + EXE_BASE < HM_END


def merge(disc, hm_ops, sound=HM_SOUND):
    return [op for op in hm_ops if not mine(op)] + ops(disc, sound)
