# The Bear in the Forest secret (fix `bear`, v109: applied with any mod, as `brand`; no line on the site).
#
# The game: in Free Style on Bear in the Forest (course 2), FREE.BIN's trigger lines of attribute 55 (5 lines, each
# from a fir tree's trunk) are counted per run (rider +2114: 5 line numbers, +2124: count; reset at each start). When
# the 5th different one is crossed (FREE 0x80072230..), the game sets the save's "to be saved" flag (0x80048054 = 1),
# writes 0xFFFF into 0x80057438 and 0x8005743A (through the pointer 0x800A3DAC = 0x80057434, +4 / +6: in the block
# saved on the memory card) and plays voice 26 of the Free Style bank. When a Free Style race is set up (FREE
# 0x80062CE8, func_80062C34: from the menu; not on the pause menu's Restart, checked) the two halfwords are copied: 0x8005743A -> 0x8005744E (flag A), 0x80057438 ->
# 0x80057450 (flag B) (pointer 0x800A3FE0 = 0x8005744E). The other race overlays (SBC1, SBC2, BP, HP, OMT, TM, VS,
# COMB) clear both instead (sh zero, 0 / 2(a2)): the secret only works in Free Style. In the race (func_8005C1C8,
# Circle held):
#   - Circle + L2, flag B set: 0x800A3FB4 flips = the marks of the last trick, per criterion (TOTAL SPEED FAKIE
#     BACKSIDE TRICK1 TRICK2 HOLD LANDING SPIN FLIP 3D LENGTH, func_8006C404);
#   - Circle + R2, flag A set: the trick names under the rider flip (0x800A2CB8, see remix/tricknames.py), and flag A
#     shows them from the start (func_800630EC).
#
# The Remix keeps its 32 switches in 0x80057438 (remix/options.py, bit set = off), so with a Remix save:
#   - a switch off among bits 0..15 (or 16..31: UNLOCK EVERYTHING done, the R-E-M-I-X letters) made Circle + L2
#     (or R2 / the names) work in Free Style without the secret;
#   - the secret set all 32 switches to off at once.
# The fix (FREE.BIN, words only, old words checked; no code cave):
#   - the secret sets bit 11 of the riders mask 0x80057440 instead (saved; a new game sets the mask to 15, as the
#     game cleared 0x80057438 / 0x8005743A; the game uses bits 0..6, the Remix bits 12..15): its 8 words become
#       lui v0, 0x8005 / lhu t0, 0x7440(v0) / li t1, 1 / ori t0, t0, 0x800 / sh t0, 0x7440(v0) / lui at, 0x8005 /
#       jal voice (a0 = 26, set before) / sw t1, 0x8054(at)       (the same voice, the same "to be saved" flag)
#   - the start of the run copies that bit into both flags: lhu v0, 0xC(v1) (0x80057440) / ... / andi v0, v0, 0x800 /
#     sh v0, 0(a2) / ... / sh v0, 2(a2) (the game's own last store, in the jal's delay slot).
# The Remix's REAR VIEW of the mode (options.REAR_RT) was in 0x8005744E too, overwritten at each start: it moves to
# 0x80057456 (remix/options.py, remix/rear.py).
#
# v110, the 5 fir trees drawn in BLUE (the owner: « tu saurais les identifier et […] les dessiner spécifiquement en
# BLEU ? »): while the secret is not unlocked (bit 11 of 0x80057440 clear), in Free Style on Bear in the Forest, the
# 5 trees whose trigger line counts are tinted blue, and each one goes back to its colours as soon as its line is
# crossed in this run (rider +2114: the lines already crossed, +2124: their count). Each tree of the course is 12
# textured polygons without lighting in the layer +36 of a scenery segment (course objects *0x800A3D78, 56 bytes;
# the GsDOBJ2 of +36 -> +8 TMD object -> +16 primitives, packets of GsSortObject4J): 2 FT4 (32 bytes, colour word
# at +20), 4 FT3 (28 bytes, colour at +16), 2 FT4, 4 FT3, crossed planes around the trunk. Their colour word is
# 0x808080 (neutral) and the sort functions draw them modulated (the GPU code keeps the TMD mode without its bit 0):
# writing BLUE there tints the tree, on the console and in the native port (its redrawn trees, port/src/arbres.c,
# are modulated the same way). Found in the port's RAM (scratchpad tools, not in the repo): the 12 polygons around
# each line's trunk point; the tree of line 255 is at its end (-10200, -59900) (its other end, (-8500, -57660), is
# on a rock), the others at the vertices 83, 116, 176, 371 (attribute-57 points, the trunks).
#   FREE 0x8005DB9C (free_draw_player_view: jal draw_scenery, once per frame and view, before the course is sorted)
#   -> `sapins` in the dead function 0x80074F70..0x800752D0 (no call, jump, branch or pointer to it in FREE.BIN
#   or the exe; unused by the other mods): track 2 only, not in the demo; for each tree, colour = BLUE unless the
#   secret is unlocked or its line is in the rider's list, then written into its 12 polygons (each checked: code
#   0x2D / 0x25 and colour word NORMAL or BLUE, else the tree is left alone); then j draw_scenery (a0..a3 and the
#   stack argument kept).
#
# vNN (sapins), the owner: « je voudrais que les sapins soient bleus pour débloquer, mais quand on a débloqué le secret,
# tu les mets en vert constant […] Faudrait expliquer ça quelque part aussi » and, for the setting: « Tree in Blue then
# in green validated (tu sais le vert fluo qui casse les yeux) ; Tree always Blue ; Tree Normal (normal game) ».
#   - three modes, the 2-bit field 0x80057442 >> 13 (line 49 SECRET TREES of the REMIX screen, tab FREE, X cycles;
#     the native port's F1 menu writes the same bits): 0 BLUE+GREEN (a new game): blue while locked, a tree whose line
#     is crossed in this run turns fluorescent GREEN at once, and all 5 are GREEN once the secret is unlocked;
#     1 ALWAYS BLUE: blue, cut or not, locked or not; 2 NORMAL: the game's colours, no message, no explanation.
#   - a polygon is only rewritten when its code is FT4 / FT3 and its colour one of NORMAL, BLUE, GREEN (COLS).
#   - the explanation before the run: see ovl_code (padh, ovm, ovd) below.
import struct

OVL = 0x8005AEA8
FILE = '/FREE.BIN'
WORD, BIT = 0x80057440, 0x0800          # the secret's flag: bit 11 of the riders mask (saved)
SAVE_FLAG = 0x80048054                  # the autosave's "to be saved" flag
VOICE = 0x8006ADFC                      # free_play_voice(a0)
SECRET = 0x80072314                     # after `li a0, 26`: lui v0 / lw v0, ptr / li t0, 1 / lui at / sw t0 / sh s7, 4(v0) / jal / sh s7, 6(v0)
COPY = 0x80062CF8                       # race start: lhu v0, 6(v1) / lui s4 / addiu s4 / sh v0, 0(a2) / lhu v0, 4(v1) / move s2 / jal / sh v0, 2(a2)
PTR_SAVE = 0x800A3DAC                   # FREE's pointer to 0x80057434 (the saved block)


def H(a): return (a + 0x8000) >> 16
def L(a): return a - (H(a) << 16)


def ops(disc):
    b = disc.read_file(FILE)
    w = lambda a: struct.unpack_from('<I', b, a - OVL)[0]
    J = lambda t: 3 << 26 | (t >> 2) & 0x3FFFFFF
    # the secret's last steps (5th tree)
    old = [w(SECRET + 4 * i) for i in range(8)]
    assert w(SECRET - 4) == 0x2404001A, FILE                                         # li a0, 26 (the voice)
    assert old == [0x3C020000 | H(PTR_SAVE), 0x8C420000 | L(PTR_SAVE) & 0xFFFF, 0x24080001, 0x3C010000 | H(SAVE_FLAG),
                   0xAC280000 | L(SAVE_FLAG) & 0xFFFF, 0xA4570004, J(VOICE), 0xA4570006], [hex(x) for x in old]
    new = [0x3C020000 | H(WORD), 0x94480000 | L(WORD) & 0xFFFF,        # lui v0 / lhu t0, mask(v0)
           0x24090001, 0x35080000 | BIT,                                # li t1, 1 / ori t0, t0, BIT
           0xA4480000 | L(WORD) & 0xFFFF, 0x3C010000 | H(SAVE_FLAG),   # sh t0, mask(v0) / lui at
           J(VOICE), 0xAC290000 | L(SAVE_FLAG) & 0xFFFF]               # jal voice / sw t1, flag(at)
    # the copy at the start of the run (v1 = *0x800A3DAC = 0x80057434, a2 = *0x800A3FE0 = 0x8005744E)
    c = [w(COPY + 4 * i) for i in range(8)]
    assert w(COPY - 16) == 0x3C030000 | H(PTR_SAVE) and w(COPY - 12) == 0x8C630000 | L(PTR_SAVE) & 0xFFFF, FILE
    assert c[0] == 0x94620006 and c[3] == 0xA4C20000 and c[4] == 0x94620004 and c[6] >> 26 == 3 and c[7] == 0xA4C20002, [hex(x) for x in c]
    assert all((x >> 16) & 31 != 2 and (x >> 11) & 31 != 2 for x in (c[1], c[2], c[5])), FILE      # v0 untouched between
    nc = list(c)
    nc[0] = 0x94620000 | (WORD - 0x80057434)      # lhu v0, 0xC(v1)
    nc[3] = 0x30420000 | BIT                       # andi v0, v0, BIT
    nc[4] = 0xA4C20000                             # sh v0, 0(a2)   (then the game's sh v0, 2(a2))
    out = [['w', FILE, SECRET + 4 * i - OVL, o, n] for i, (o, n) in enumerate(zip(old, new)) if o != n]
    out += [['w', FILE, COPY + 4 * i - OVL, o, n] for i, (o, n) in enumerate(zip(c, nc)) if o != n]
    return out + tree_ops(b)


# ---- v110: the 5 trees in blue; vNN (sapins): three modes, green once unlocked, the secret explained before the run
DRAW_SITE, DRAW_SCENERY = 0x8005DB9C, 0x8005DF58      # free_draw_player_view: jal free_draw_scenery
CAVE, CAVE_END = 0x80074F70, 0x800752D0               # dead function of FREE.BIN (864 bytes)
COURSE, OBJS, RIDERS = 0x800A3FEC, 0x800A3D78, 0x800A3DA0   # course description (+20 s16 track), course objects, riders
PHASE, DEMO = 0x8009E230, 8                           # the race loop's state word: 8 in the demo (remix/boost.py)
TRACK = 2                                             # Bear in the Forest
LIST, COUNT = 2114, 2124                              # rider: lines of attribute 55 crossed in this run, their count
NORMAL = 0x808080                                     # the trees' colour word (r, g, b: neutral)
BLUE = 0xFF5030                                       # r 0x30, g 0x50, b 0xFF: needles deep blue, snow light blue
GREEN = 0x14FF30                                      # vNN: r 0x30, g 0xFF, b 0x14: fluorescent green (#39FF14-like)
# (trigger line, scenery segment, offset of the tree's 1st polygon from the primitives of the segment's layer +36)
TREES = [(255, 14, 192), (256, 64, 1184), (257, 82, 128), (258, 117, 896), (351, 133, 184)]
NPRIM = 12
# vNN (sapins): the trees' mode, a 2-bit field of 0x80057442 (bits 13..14; the game only uses bits 0..2 there, the
# Remix's INIT writes 0xFF, `saves` uses bit 15): 0 = blue, then fluorescent green once the secret is unlocked (and a
# cut tree turns green at once in the run); 1 = always blue; 2 = normal (the game: no colour, no message, no
# explanation). REMIX screen: line 49 (remix/options.py), the port's F1 menu writes the same bits.
MODEW, MODE_SHIFT = 0x80057442, 13
MODE_GREEN, MODE_BLUE, MODE_NORMAL = 0, 1, 2


def tree_code():
    return [
        'sapins:',
        f'lui t0, {H(COURSE)}',
        f'lw t1, {L(COURSE)}(t0)',              # course description
        f'lw t2, {L(OBJS)}(t0)',                # course objects (56 bytes each)
        f'lw t5, {L(PHASE)}(t0)',               # the race loop's state
        'beqz t1, out',
        f'lw t4, {L(RIDERS)}(t0)',              # the player's rider
        'lh t1, 20(t1)',                        # track
        f'addiu t0, zero, {DEMO}',
        'beq t5, t0, out',                      # not in the demo (attract mode)
        f'addiu t0, zero, {TRACK}',
        'bne t1, t0, out',
        f'lui t3, {H(WORD)}',
        'beqz t2, out',
        f'lhu t3, {L(WORD)}(t3)',
        'beqz t4, out',
        f'andi t3, t3, {BIT}',                  # the secret unlocked
        f'lui t9, {H(MODEW)}',
        f'lhu t9, {L(MODEW)}(t9)',
        'lui t8, %hi(COLS)',
        'addiu t8, t8, %lo(COLS)',              # NORMAL, BLUE, GREEN, then uncut / cut colours and the mode
        f'srl t9, t9, {MODE_SHIFT}',
        'andi t9, t9, 3',                       # the mode
        'lw v1, 4(t8)',                         # uncut: BLUE
        'lw at, 8(t8)',                         # cut: GREEN
        'beqz t9, m0',
        'addiu t7, zero, 1',
        'beq t9, t7, cset',                     # always blue: cut ones too
        'move at, v1',
        'lw v1, 0(t8)',                         # normal: the game's colours
        'b cset',
        'move at, v1',
        'm0:',
        'beqz t3, cset',
        'nop',
        'move v1, at',                          # unlocked: every tree green
        'cset:',
        'sw v1, 12(t8)',
        'sw at, 16(t8)',
        'sw t9, 20(t8)',
        'lui t5, %hi(TABLE)',
        'addiu t5, t5, %lo(TABLE)',
        f'addiu t6, zero, {len(TREES)}',
        'tree:',
        'lui t8, %hi(COLS)',
        'lw v0, %lo(COLS)+12(t8)',              # uncut colour
        'lw at, %lo(COLS)+16(t8)',              # cut colour
        'lhu t7, 0(t5)',                        # its trigger line
        'beq v0, at, paint',                    # the same: no need to look
        f'lh t8, {COUNT}(t4)',
        f'addiu t9, t4, {LIST}',
        'scan:',
        'blez t8, paint',
        'nop',
        'lh t1, 0(t9)',
        'addiu t8, t8, -1',
        'beq t1, t7, cut',                      # crossed in this run
        'addiu t9, t9, 2',
        'b scan',
        'nop',
        'cut:',
        'move v0, at',
        'paint:',
        'lhu t8, 2(t5)',                        # segment
        'lhu t9, 4(t5)',                        # offset of the first polygon
        'sll t1, t8, 6',
        'sll t8, t8, 3',
        'subu t1, t1, t8',                      # segment * 56
        'addu t1, t1, t2',
        'lw t1, 36(t1)',                        # GsDOBJ2 of the layer +36
        'nop',
        'beqz t1, next',
        'nop',
        'lw t1, 8(t1)',                         # TMD object
        'nop',
        'beqz t1, next',
        'nop',
        'lw t1, 16(t1)',                        # its primitives
        f'addiu t7, zero, {NPRIM}',
        'addu t1, t1, t9',
        'prim:',
        'lbu t8, 3(t1)',                        # code of the polygon
        'addiu t0, zero, 0x2D',
        'beq t8, t0, pcol',
        'addiu t9, zero, 20',                   # FT4: colour at +20, 32 bytes
        'addiu t0, zero, 0x25',
        'bne t8, t0, next',                     # neither FT4 nor FT3: not the tree, leave it
        'addiu t9, zero, 16',                   # FT3: colour at +16, 28 bytes
        'pcol:',
        'addu t9, t9, t1',
        'lw t8, 0(t9)',
        'lui t0, %hi(COLS)',
        'lw at, %lo(COLS)(t0)',
        'nop',
        'beq t8, at, pw',                       # NORMAL, BLUE or GREEN: a colour of ours, else leave the tree
        'lw at, %lo(COLS)+4(t0)',
        'nop',
        'beq t8, at, pw',
        'lw at, %lo(COLS)+8(t0)',
        'nop',
        'bne t8, at, next',
        'nop',
        'pw:',
        'sw v0, 0(t9)',
        'addiu t1, t9, 12',                     # the next polygon (colour offset + 12 = its size)
        'addiu t7, t7, -1',
        'bgtz t7, prim',
        'nop',
        'next:',
        'addiu t6, t6, -1',
        'bgtz t6, tree',
        'addiu t5, t5, 8',
        'lui t8, %hi(COLS)',
        'lw t8, %lo(COLS)+20(t8)',
        'nop',
        f'sltiu t8, t8, {MODE_NORMAL}',
        'beqz t8, out',                         # normal: no message, no explanation (the game)
        'nop',
        'j %abs(ovd)',                          # the explanation, then v112's messages (t3, t4 kept)
        'nop',
        'out:',
        f'j {DRAW_SCENERY}',
        'nop',
    ]


def tree_ops(b):
    from asm import asm
    w = lambda a: struct.unpack_from('<I', b, a - OVL)[0]
    J = lambda t: 3 << 26 | (t >> 2) & 0x3FFFFFF
    assert w(DRAW_SITE) == J(DRAW_SCENERY) and w(DRAW_SITE + 4) == 0xAFA20010, FILE   # jal / sw v0, 16(sp)
    assert w(CAVE - 8) == 0x03E00008 and w(CAVE) == 0x27BDFFA0, FILE                  # jr ra / addiu sp, sp, -0x60
    assert w(CAVE_END - 8) == 0x03E00008 and w(CAVE_END - 4) == 0, FILE                 # jr ra / nop
    msg_checks(w)
    ovl_checks(w)
    # the explanation (OV_CODE, OV_DATA) first: its labels are used by the trees
    odata, osyms = ovl_data(OV_DATA[0])
    assert OV_DATA[0] + len(odata) <= OV_DATA[1], hex(OV_DATA[0] + len(odata))
    src = tree_code()
    n = sum(1 for x in src if not x.endswith(':'))
    table = CAVE + 4 * n
    cols = table + 8 * len(TREES)
    data, syms = msg_data(cols + 24)
    syms.update(TABLE=table, COLS=cols)
    osyms.update(COLS=cols)
    ocode, olab = asm([subst(x, osyms) for x in ovl_code()], OV_CODE[0], {'msg': MSG})
    assert OV_CODE[0] + 4 * len(ocode) <= OV_CODE[1], hex(OV_CODE[0] + 4 * len(ocode))
    syms.update({'ovd': olab['ovd']})
    src = [subst(x, syms) for x in src]
    code, labels = asm(src, CAVE)
    data = b''.join(struct.pack('<4H', ln, seg, off, 0) for ln, seg, off in TREES) + \
        struct.pack('<6I', NORMAL, BLUE, GREEN, BLUE, GREEN, 0) + data
    words = [x for _, x in code] + list(struct.unpack('<%dI' % (len(data) // 4), data))
    assert CAVE + 4 * len(words) <= CAVE_END, hex(CAVE + 4 * len(words))
    out = [['w', FILE, CAVE + 4 * i - OVL, w(CAVE + 4 * i), x] for i, x in enumerate(words)]
    mcode, _ = asm([subst(x, syms) for x in msg_code()], MSG, {'tree_out': labels['out']})
    assert MSG + 4 * len(mcode) <= MSG_END, hex(MSG + 4 * len(mcode))
    out += [['w', FILE, a - OVL, w(a), x] for a, x in mcode]
    out += [['w', FILE, a - OVL, w(a), x] for a, x in ocode]
    out += [['w', FILE, OV_DATA[0] + i - OVL, w(OV_DATA[0] + i), struct.unpack_from('<I', odata, i)[0]] for i in range(0, len(odata), 4)]
    hazards(code + mcode + ocode)
    return out + [['w', FILE, DRAW_SITE - OVL, J(DRAW_SCENERY), J(CAVE)],
                  ['w', FILE, PAD_SITE - OVL, J(PADS_READ), J(olab['padh'])],
                  ['w', FILE, MENU_SITE - OVL, J(RACE_MENU), J(olab['ovm'])]]



# ---- v112: the secret explained in the race (the owner: « le jeu ne dit pas que tu l'as débloqué, et on ne nous dit
# jamais "fais cette combinaison de touches" »). Same place (after the trees, in the same dead function), same
# conditions (Free Style, track 2, not in the demo, the player's rider): `msg` follows the rider's count of trigger
# lines (+2124) from frame to frame (VARS, in the dead function: last count, timer, message, locked last frame):
#   - a new line counted while the secret is still locked: "SECRET TREE n/5" for PROG_FRAMES frames;
#   - the 5th line, the frame the secret becomes unlocked (bit 11 of 0x80057440 set by the game's own code, see
#     above): "SECRET UNLOCKED!", then "(Circle)+L2 : TRICK POINTS" and, when the game's Circle + R2 key is still
#     there (FREE 0x8005C804 `beq v0, zero` = 0x1040....: not with the mod `tricknames`, which turns it into `b` and
#     shows the names from the REMIX screen), "(Circle)+R2 : TRICK NAMES", for UNL_FRAMES frames. The two debug flags
#     0x8005744E / 0x80057450 (copied from the bit at each start from the menu, see COPY) are set at once, so that
#     both keys work in this very run;
#   - a lower count (new run, Restart, Retry): the message stops.
# Drawn like the game's own race texts (the pause menu, the demo's "Press X Button"): the HUD's 8 x 12 font, sprite
# n = *0x800A3FC4 of the race's sprite list, free_print(entry 3 of the order table, n, string, -1 = centred, row,
# 0) tinted with free_sprite_color(n, 0, r, g, b) and put back to 128, 128, 128 (the game's own value, free_hud_init)
# after. Rows of 12 pixels from the top of the 256-line screen, 9..11: under the "Bust a Trick!!" sprite, above the
# rider, clear of the HUD. The Circle: the race effects' own Circle button (EFCT_*.FBD, VRAM 444, 384, palette
# 992, 469: the memory card question's sign, redrawn in colour by the mod `touches`), a 16 x 16 SPRT + DR_MODE (page
# 384, 256) added with the overlay's own routines (0x80095148 / 0x800951CC), on the two blanks that start the line.
# The draw code saves a0..a3 and keeps the caller's stack argument (its frame is below), then jumps to draw_scenery.
COUNT_W = 2124
MSG, MSG_END = 0x80074DC0, 0x80074F70     # the dead function just before CAVE (432 bytes; no call, jump, branch or
                                          # pointer to it in FREE.BIN with every mod applied, nor in the exe)
FONTSLOT = 0x800A3FC4                     # s32: the HUD font's sprite number (8 x 12, VRAM 320, 256)
SPRITE_COLOR, PRINT = 0x800946A0, 0x80094378
ADD_SPRT, ADD_MODE = 0x80095148, 0x800951CC
KEYW = 0x8005C804                         # the Circle + R2 key's test of flag A: beq v0, zero (0x1040....) in the game
FLAG_A, FLAG_B = 0x8005744E, 0x80057450
PROG_FRAMES, UNL_FRAMES = 75, 90          # 3 s and 3.6 s (the race draws 25 images a second, PAL)
ROW = 9                                   # rows of 12 pixels from the top (y = 12 row - 128)
BLUE_TXT = (72, 120, 255)                 # SECRET TREE n/5 (as the blue trees)
GOLD_TXT = (255, 170, 40)                 # SECRET UNLOCKED!
WHITE_TXT = (128, 128, 128)
S_PROG = b'SECRET TREE 0/5'
S_UNL = b'SECRET UNLOCKED!'
S_L2 = b'  +L2 : TRICK POINTS'
S_R2 = b'  +R2 : TRICK NAMES'
CIRCLE = (444, 384, 992, 469)             # VRAM x, y of the 16 x 16 sign, palette x, y


def subst(x, syms):
    """%hi(X) / %lo(X) / %lo(X)+N (same %hi as X, checked) / %abs(X) -> numbers"""
    import re
    def lo(m):
        a, n = syms[m.group(1)], int(m.group(2) or 0)
        assert H(a) == H(a + n), (x, hex(a), n)
        return str(L(a) + n)
    x = re.sub(r'%abs\(([A-Za-z_0-9]+)\)', lambda m: str(syms[m.group(1)]), x)
    x = re.sub(r'%lo\(([A-Za-z_0-9]+)\)(?:\+(\d+))?', lo, x)
    return re.sub(r'%hi\(([A-Za-z_0-9]+)\)', lambda m: str(H(syms[m.group(1)])), x)


DRAW_ARGS = [0x02E02021, 0x02C02821, 0x26860004, 0x8EC201A4, 0x24070001]   # FREE 0x8005DB88: a0 = s7, a1 = s6, a2 = s4 + 4, (lw v0), a3 = 1


def msg_checks(w):
    assert [w(DRAW_SITE - 20 + 4 * i) for i in range(5)] == DRAW_ARGS, FILE
    assert w(MSG - 8) == 0x03E00008 and w(MSG) == 0x27BDFFB8, FILE                    # jr ra / addiu sp, sp, -72
    assert w(MSG_END - 8) == 0x03E00008 and w(MSG_END - 4) == 0 and MSG_END == CAVE, FILE
    assert w(SPRITE_COLOR) == 0x3C08800A and w(SPRITE_COLOR + 4) == 0x25083DC8, FILE   # lui t0 / addiu t0 (SPRITES)
    assert w(PRINT) == 0x27BDFFB8, FILE                                                 # addiu sp, sp, -72
    assert w(ADD_SPRT) == 0x3C0600FF and w(ADD_MODE) == 0x3C0600FF, FILE
    assert w(KEYW) >> 16 == 0x1040 and w(KEYW - 8) == 0x84420000, FILE                  # lh v0, 0(v0) / nop / beq v0, zero


def msg_data(org):
    """-> (bytes, symbols) of the message data at org (after the trees' table)"""
    d = bytearray(); syms = {}
    def put(name, b, align=4):
        while (org + len(d)) % align: d.append(0)
        syms[name] = org + len(d); d.extend(b)
    def rgbrow(rgb, row): return bytes(rgb) + bytes([row])
    def xy(text, row):                        # the Circle on the two blanks at the start of the centred line
        x = -(len(text) >> 1) * 8; y = 12 * row - 128 - 2
        return struct.pack('<hh', x, y)
    put('VARS', bytes(8))                     # s16 last count, timer, message (1..5), locked last frame
    cx, cy, px, py = CIRCLE
    put('CSPRT', struct.pack('<5I', 0x04000000, 0x64808080, 0, (py << 6 | px >> 4) << 16 | (cy - 256) << 8 | (cx - 384) * 4,
                             16 << 16 | 16))
    put('CMODE', struct.pack('<3I', 0x02000000, 0xE1000000 | 0x10 | 384 >> 6, 0))
    for k, s in (('SP', S_PROG), ('SU', S_UNL), ('SL', S_L2), ('SR', S_R2)): put(k, s + b'\0', 1)
    syms['DIGIT'] = syms['SP'] + S_PROG.index(b'0')
    ent = lambda s, rgb, row, circ: struct.pack('<I', syms[s]) + rgbrow(rgb, row) + (xy({'SL': S_L2, 'SR': S_R2}[s], row) if circ else bytes(4))
    # unlocked: [R2, UNLOCKED, L2, end]; started at UNL (R2 there) or UNL + 12 (without it)
    put('UNL', ent('SR', WHITE_TXT, ROW + 2, 1) + ent('SU', GOLD_TXT, ROW, 0) + ent('SL', WHITE_TXT, ROW + 1, 1) + bytes(4))
    put('PROG', ent('SP', BLUE_TXT, ROW, 0) + bytes(4))
    return bytes(d) + bytes((-len(d)) % 4), syms


def msg_code():
    """after the trees (t3 = the secret's bit, t4 = the player's rider; a0..a3 and the stack argument for draw_scenery)"""
    return [
        'msg:',
        'lui t9, %hi(VARS)',
        'addiu t9, t9, %lo(VARS)',
        f'lh t1, {COUNT_W}(t4)',               # lines counted in this run
        'lh t2, 0(t9)',                         # last frame's count
        'lh t5, 6(t9)',                         # locked last frame
        'sltiu t6, t3, 1',                      # locked now
        'sh t6, 6(t9)',
        'sh t1, 0(t9)',
        'slt t7, t1, t2',
        'beqz t7, m1',
        'slt t7, t2, t1',                       # a new line counted
        'sh zero, 2(t9)',                       # fewer: a new run, no message
        'm1:',
        'beqz t7, show',
        'addiu t0, zero, 5',
        'bne t1, t0, m2',
        f'addiu t8, zero, {PROG_FRAMES}',
        'beqz t5, show',                        # the 5th, but the secret was already there
        f'addiu t8, zero, {UNL_FRAMES}',
        f'lui at, {H(FLAG_A)}',                 # unlocked now: both keys work in this run
        'addiu t0, zero, 0x800',
        f'sh t0, {L(FLAG_A)}(at)',
        'b m3',
        f'sh t0, {L(FLAG_B)}(at)',
        'm2:',
        'beqz t6, show',                        # already unlocked: no count
        'nop',
        'm3:',
        'sh t8, 2(t9)',
        'sh t1, 4(t9)',
        'show:',
        'lh t8, 2(t9)',
        'nop',
        'blez t8, tree_out',                  # nothing to show: the trees' exit (j draw_scenery)
        'addiu t8, t8, -1',
        'sh t8, 2(t9)',
        'addiu sp, sp, -56',                    # (the caller's stack argument stays at 56 + 16)
        'sw ra, 48(sp)',
        'sw s0, 40(sp)',
        'sw s1, 44(sp)',
        'lw s0, 4(a0)',                         # the order table
        'lh t1, 4(t9)',                         # message
        'addiu s0, s0, 12',                     # its 4th entry (the HUD's)
        'addiu t0, t1, 0x30',
        'lui at, %hi(DIGIT)',
        'sb t0, %lo(DIGIT)(at)',
        'lui s1, %hi(PROG)',
        'addiu t0, zero, 5',
        'bne t1, t0, line',
        'addiu s1, s1, %lo(PROG)',
        'lui s1, %hi(UNL)',
        f'lui t0, {H(KEYW)}',
        f'lhu t0, {L(KEYW) + 2}(t0)',           # the Circle + R2 key still there?
        'addiu s1, s1, %lo(UNL)',
        'addiu t2, zero, 0x1040',
        'beq t0, t2, line',
        'nop',
        'addiu s1, s1, 12',                     # no: from the 2nd entry
        'line:',
        'lw t0, 0(s1)',                         # string
        'lw t1, 4(s1)',                         # r, g, b, row
        'beqz t0, done',
        f'lui a0, {H(FONTSLOT)}',
        f'lw a0, {L(FONTSLOT)}(a0)',
        'srl t2, t1, 16',
        'andi t2, t2, 0xff',
        'sw t2, 16(sp)',                        # b
        'andi a2, t1, 0xff',                    # r
        'srl a3, t1, 8',
        'andi a3, a3, 0xff',                    # g
        f'jal {SPRITE_COLOR}',
        'move a1, zero',                        # opaque
        'lbu t1, 7(s1)',                        # row
        f'lui a1, {H(FONTSLOT)}',
        f'lw a1, {L(FONTSLOT)}(a1)',
        'sw t1, 16(sp)',
        'sw zero, 20(sp)',                      # no wrap
        'lw a2, 0(s1)',
        'move a0, s0',
        f'jal {PRINT}',
        'addiu a3, zero, -1',                   # centred
        'lw t0, 8(s1)',                         # the Circle's place (or 0)
        'lui a1, %hi(CSPRT)',
        'beqz t0, nxt',
        'addiu a1, a1, %lo(CSPRT)',
        'sw t0, 8(a1)',
        f'jal {ADD_SPRT}',
        'move a0, s0',
        'lui a1, %hi(CMODE)',
        'addiu a1, a1, %lo(CMODE)',
        f'jal {ADD_MODE}',                      # (added last: drawn first, before the sprite)
        'move a0, s0',
        'nxt:',
        'b line',
        'addiu s1, s1, 12',
        'done:',
        'addiu t0, zero, 128',                  # the font's colour back (free_hud_init)
        'sw t0, 16(sp)',
        f'lui a0, {H(FONTSLOT)}',
        f'lw a0, {L(FONTSLOT)}(a0)',
        'addiu a2, zero, 128',
        'addiu a3, zero, 128',
        f'jal {SPRITE_COLOR}',
        'move a1, zero',
        'lw ra, 48(sp)',
        'lw s0, 40(sp)',
        'lw s1, 44(sp)',
        'move a0, s7',                          # draw_scenery's arguments, as the caller sets them (DRAW_ARGS)
        'move a1, s6',
        'addiu a2, s4, 4',
        'addiu a3, zero, 1',
        f'j {DRAW_SCENERY}',
        'addiu sp, sp, 56',
    ]


# ---- vNN (sapins): the secret explained before the run (the owner: « un petit overlay à valider qui explique (en
# anglais donc) », juste avant la course). In Free Style on Bear in the Forest, at the first frame of the run (the START
# banner, before READY / GO), the game's own pause is opened by a START press added to the pad (padh) and, while the
# pause lasts, a panel in the race menus' style (the HUD's 8 x 12 font, the race effects' Circle and Cross buttons, a
# dark panel with a gold rim, OT entry 1: over the HUD and the pause menu) explains the secret; the Cross (Continue,
# the cursor kept on it) closes it and the run goes on. Shown once per power-on for each state of the secret
# (locked, unlocked: the shown bits 0 / 1 of 0x80057457, the free byte after REAR_RT 0x80057456, zero at boot, not
# saved), never in the trees' mode NORMAL, nor in the demo or a replay (race state 2 only).
#   padh (FREE 0x8005C50C, the race loop's `jal free_pads_read`): the pad as read; state 0 + conditions -> START added
#     (only when the last frame had no START, else wait), state 1. While state 1: only START, Triangle, Circle, Cross,
#     Square reach the game (no Up / Down / SELECT: the menu cursor cannot move, the menu cannot be hidden); if the
#     pause menu was not run in the last frame (after 2 frames of grace), state 2 (the pause did not open: nothing shown).
#   ovm (FREE 0x8005CDB8, the pause's `jal free_menu`, no stack frame: its stack arguments are the caller's): state 1:
#     MENU_CURSOR = 2 (Continue), the menu, `seen`; a result other than -1 (Continue, or START / Triangle / Circle /
#     Square: the game resumes) -> state 2.
#   ovd (after the trees, before the messages): state 1 and the menu seen this frame -> the panel.
PADS_READ, PAD_SITE = 0x800765F4, 0x8005C50C          # free_pads_read, called once a frame by the race loop
RACE_MENU, MENU_SITE = 0x800752D0, 0x8005CDB8         # free_menu (pause), its one call
MENU_CURSOR, CONTINUE = 0x800A2F38, 2                 # the pause menu's line (2 = Continue, 0x800A4170 + 8)
SHOWN = 0x80057457                                    # bit 0: explained while locked, bit 1: while unlocked
OV_CODE = (0x8008BF5C, 0x8008C320)                    # dead functions of FREE.BIN (no call, jump, branch or pointer to
OV_DATA = (0x8005F530, 0x8005F88C)                    # them or into them in FREE.BIN with every mod, nor in the exe)
START_K, KEEP = 0x800, 0x08F0                         # pad bits: START; START + Triangle, Circle, Cross, Square
CROSS = (444, 400, 976, 469)                          # the race effects' Cross (VRAM x, y, palette x, y), as CIRCLE
PANEL = (-150, -78, 300, 140)                         # x, y, w, h (screen centred), rows 5..14 inside
RIM_RGB, PANEL_RGB = (200, 150, 30), (14, 20, 44)
GOLD, WHITE, GREEN_TXT, BLUE_T = (255, 170, 40), (128, 128, 128), (70, 255, 50), (72, 120, 255)
R2ONLY = 1                                            # entry flag: only when the game's Circle + R2 key is there
# entries: (key, text, colour, row, sprite: None / 'circ' / 'cross', flags); the Circle / Cross on the two blanks
ENTRIES = [
    ('tl', 'BEAR SECRET', GOLD, 5, None, 0),
    ('tu', 'BEAR SECRET UNLOCKED!', GOLD, 5, None, 0),
    ('l1', 'Cut through the 5 blue fir trees', WHITE, 7, None, 0),
    ('l2', 'in one run to unlock the secret.', WHITE, 8, None, 0),
    ('l3', 'Then in Free Style, hold', WHITE, 9, None, 0),
    ('k1', '  +L2 : trick marks', WHITE, 10, 'circ', 0),
    ('k2', '  +R2 : trick names', WHITE, 11, 'circ', R2ONLY),
    ('lg', 'Unlocked, the trees turn green.', GREEN_TXT, 12, None, 0),
    ('lb', 'Unlocked, the trees stay blue.', BLUE_T, 12, None, 0),
    ('ug', 'The 5 secret trees are green:', GREEN_TXT, 7, None, 0),
    ('ub', 'The 5 secret trees stay blue:', BLUE_T, 7, None, 0),
    ('u2', 'cut them again, just for fun.', WHITE, 8, None, 0),
    ('u3', 'In Free Style, hold', WHITE, 10, None, 0),
    ('j1', '  +L2 : trick marks', WHITE, 11, 'circ', 0),
    ('j2', '  +R2 : trick names', WHITE, 12, 'circ', R2ONLY),
    ('ok', '  OK', WHITE, 14, 'cross', 0)]
# texts: locked (green mode, blue mode), unlocked (green, blue)
PAGES = [['tl', 'l1', 'l2', 'l3', 'k1', 'k2', 'lg', 'ok'], ['tl', 'l1', 'l2', 'l3', 'k1', 'k2', 'lb', 'ok'],
         ['tu', 'ug', 'u2', 'u3', 'j1', 'j2', 'ok'], ['tu', 'ub', 'u2', 'u3', 'j1', 'j2', 'ok']]
assert all(len(t) <= 34 for _, t, *_ in ENTRIES)


def ovl_checks(w):
    J = lambda t: 3 << 26 | (t >> 2) & 0x3FFFFFF
    assert w(PAD_SITE) == J(PADS_READ) and w(PAD_SITE + 4) == 0, FILE                 # jal free_pads_read / nop
    assert w(PAD_SITE + 8) == 0x8FB30030 and w(PAD_SITE + 12) == 0xAFA20030, FILE      # lw s3, 0x30(sp) / sw v0, 0x30(sp)
    assert w(MENU_SITE) == J(RACE_MENU) and w(MENU_SITE + 4) == 0xAFA20010, FILE      # jal free_menu / sw v0, 16(sp)
    assert w(PADS_READ) == 0x27BDFFE0 and w(RACE_MENU) == 0x3C03800A, FILE         # addiu sp / lui v1, 0x800A
    for lo, hi in (OV_CODE, OV_DATA):
        assert w(lo - 8) == 0x03E00008 and w(lo) >> 16 == 0x27BD and w(hi - 8) == 0x03E00008, (FILE, hex(lo))


def ovl_data(org):
    d = bytearray(); syms = {}
    def put(name, b, align=4):
        while (org + len(d)) % align: d.append(0)
        syms[name] = org + len(d); d.extend(b)
    put('OSTATE', bytes(4)); put('OSEEN', bytes(4)); put('OGRACE', bytes(4)); put('OPREV', bytes(4)); put('ORA', bytes(4))
    tpg = lambda cx, cy, px, py: (py << 6 | px >> 4) << 16 | (cy - 256) << 8 | (cx - 384) * 4
    put('OCIRC', struct.pack('<5I', 0x04000000, 0x64808080, 0, tpg(*CIRCLE), 16 << 16 | 16))
    put('OCROSS', struct.pack('<5I', 0x04000000, 0x64808080, 0, tpg(*CROSS), 16 << 16 | 16))
    put('OMODE', struct.pack('<3I', 0x02000000, 0xE1000000 | 0x10 | 384 >> 6, 0))
    x, y, wd, ht = PANEL
    tile = lambda rgb, x, y, wd, ht: struct.pack('<5I', 0x03000000, 0x60000000 | rgb[2] << 16 | rgb[1] << 8 | rgb[0],
                                                 (y & 0xFFFF) << 16 | (x & 0xFFFF), ht << 16 | wd, 0)
    put('ORIM', tile(RIM_RGB, x, y, wd, ht)); put('OIN', tile(PANEL_RGB, x + 2, y + 2, wd - 4, ht - 4))
    texts = {}
    for k, t, *_ in ENTRIES:
        if t not in texts: put('s_' + k, t.encode() + b'\0', 1); texts[t] = syms['s_' + k]
    ent = b''
    for k, t, rgb, row, spr, fl in ENTRIES:
        xy = 0
        if spr: xy = (12 * row - 128 - 2 & 0xFFFF) << 16 | (-(len(t) >> 1) * 8 & 0xFFFF)     # the two blanks at the start
        tpl = {None: 0, 'circ': syms['OCIRC'], 'cross': syms['OCROSS']}[spr]
        ent += struct.pack('<I4BII', texts[t], *rgb, row, xy, tpl | fl)
    put('OENT', ent)
    keys = [k for k, *_ in ENTRIES]
    for i, p in enumerate(PAGES): put('opg%d' % i, bytes(keys.index(k) for k in p) + b'\xff', 1)
    put('OTBL', b''.join(struct.pack('<I', syms['opg%d' % i]) for i in range(len(PAGES))))
    assert H(syms['OSTATE']) == H(syms['ORA'] + 4)
    return bytes(d) + bytes((-len(d)) % 4), syms


def ovl_code():
    J = lambda t: 3 << 26 | (t >> 2) & 0x3FFFFFF
    return [
        # padh: free_pads_read, then the explanation's pause
        'padh:',
        'addiu sp, sp, -24',
        'sw ra, 16(sp)',
        f'jal {PADS_READ}',
        'nop',
        'lw ra, 16(sp)',
        'addiu sp, sp, 24',
        'lui t0, %hi(OSTATE)',
        'lw t1, %lo(OSTATE)(t0)',
        'addiu t2, zero, 1',
        'beq t1, t2, pshow',
        'nop',
        'bnez t1, pret',                        # 2: done for this run
        f'lui t3, {H(PHASE)}',
        f'lw t3, {L(PHASE)}(t3)',
        'addiu t2, zero, 2',
        'bne t3, t2, pret',                     # the race only (not the demo, not a replay)
        f'lui t3, {H(COURSE)}',
        f'lw t3, {L(COURSE)}(t3)',
        'nop',
        'beqz t3, pret',
        'nop',
        'lh t3, 20(t3)',
        f'addiu t2, zero, {TRACK}',
        'bne t3, t2, pdone',
        'lui t3, 0x8005',
        f'lhu t4, {MODEW & 0xFFFF:#x}(t3)',
        f'lhu t5, {WORD & 0xFFFF:#x}(t3)',
        f'srl t4, t4, {MODE_SHIFT}',
        'andi t4, t4, 3',
        f'sltiu t4, t4, {MODE_NORMAL}',
        'beqz t4, pdone',                       # normal: never
        f'andi t5, t5, {BIT}',
        'sltu t5, zero, t5',                    # 0 locked, 1 unlocked
        'addiu t6, zero, 1',
        'sllv t6, t6, t5',                      # its shown bit
        f'lbu t7, {SHOWN & 0xFFFF:#x}(t3)',
        'nop',
        'and t8, t7, t6',
        'bnez t8, pdone',                       # already explained since power-on
        'lw t8, %lo(OPREV)(t0)',
        'nop',
        f'andi t8, t8, {START_K}',
        'bnez t8, pret',                        # START held: wait for a frame without it
        'or t7, t7, t6',
        f'sb t7, {SHOWN & 0xFFFF:#x}(t3)',
        f'ori v0, v0, {START_K}',               # the game's pause
        'addiu t2, zero, 1',
        'sw t2, %lo(OSTATE)(t0)',
        'addiu t2, zero, 2',
        'sw t2, %lo(OGRACE)(t0)',
        'b pret',
        'sw zero, %lo(OSEEN)(t0)',
        'pshow:',
        'lw t2, %lo(OSEEN)(t0)',
        'lw t3, %lo(OGRACE)(t0)',
        'sw zero, %lo(OSEEN)(t0)',
        'bnez t2, pkeep',                       # the pause menu ran in the last frame
        'nop',
        'blez t3, pdone',                       # no pause: give up
        'addiu t3, t3, -1',
        'sw t3, %lo(OGRACE)(t0)',
        'pkeep:',
        f'andi v0, v0, {KEEP}',
        'pret:',
        'jr ra',
        'sw v0, %lo(OPREV)(t0)',
        'pdone:',
        'addiu t2, zero, 2',
        'b pret',
        'sw t2, %lo(OSTATE)(t0)',
        # ovm: the pause menu (no stack frame: the stack arguments are the caller's)
        'ovm:',
        'lui t0, %hi(OSTATE)',
        'lw t1, %lo(OSTATE)(t0)',
        'addiu t2, zero, 1',
        'bne t1, t2, ovm0',
        f'addiu t2, zero, {CONTINUE}',
        f'lui at, {H(MENU_CURSOR)}',
        f'sw t2, {L(MENU_CURSOR)}(at)',
        'sw ra, %lo(ORA)(t0)',
        f'jal {RACE_MENU}',
        'nop',
        'lui t0, %hi(OSTATE)',
        'lw ra, %lo(ORA)(t0)',
        'addiu t1, zero, 1',
        'sw t1, %lo(OSEEN)(t0)',
        'addiu t2, zero, -1',
        'beq v0, t2, ovm1',
        'addiu t1, zero, 2',
        'sw t1, %lo(OSTATE)(t0)',               # the menu acts: the run goes on
        'ovm1:',
        'jr ra',
        'nop',
        'ovm0:',
        f'j {RACE_MENU}',
        'nop',
        # ovd: the panel (from the trees' code: a0..a3, the caller's stack argument, t3 and t4 kept), then the messages
        'ovd:',
        'lui t0, %hi(OSTATE)',
        'lw t1, %lo(OSTATE)(t0)',
        'lw t2, %lo(OSEEN)(t0)',
        'addiu t5, zero, 1',
        'bne t1, t5, ovx',
        'nop',
        'beqz t2, ovx',
        'nop',
        'addiu sp, sp, -72',
        'sw ra, 68(sp)',
        'sw s0, 52(sp)',
        'sw s1, 56(sp)',
        'sw s2, 60(sp)',
        'sw s3, 64(sp)',
        'sw a0, 24(sp)',
        'sw a1, 28(sp)',
        'sw a2, 32(sp)',
        'sw a3, 36(sp)',
        'sw t3, 40(sp)',
        'sw t4, 44(sp)',
        'lw s0, 4(a0)',                         # the order table
        'lui t0, %hi(COLS)',
        'lw t1, %lo(COLS)+20(t0)',              # the trees' mode (0 green, 1 blue)
        'addiu s0, s0, 4',                      # its entry 1: over the HUD and the pause menu (entry 3)
        'sltu t2, zero, t3',
        'sll t2, t2, 1',
        'addu t2, t2, t1',
        'sll t2, t2, 2',
        'lui t0, %hi(OTBL)',
        'addu t0, t0, t2',
        'lw s1, %lo(OTBL)(t0)',                 # the page: its entries
        f'lui t0, {H(KEYW)}',
        f'lhu t0, {L(KEYW) + 2}(t0)',           # the game's Circle + R2 key still there? (not with tricknames)
        'nop',
        'xori s2, t0, 0x1040',                  # 0: yes
        'oline:',
        'lbu t0, 0(s1)',
        'addiu t1, zero, 0xFF',
        'beq t0, t1, opan',
        'sll t0, t0, 4',
        'lui s3, %hi(OENT)',
        'addiu s3, s3, %lo(OENT)',
        'addu s3, s3, t0',
        'lw t0, 12(s3)',                        # sprite | flags
        'nop',
        f'andi t0, t0, {R2ONLY}',
        'beqz t0, o1',
        'nop',
        'bnez s2, onx',                         # R2 taken by the mod tricknames: no R2 line
        'nop',
        'o1:',
        f'lui a0, {H(FONTSLOT)}',
        f'lw a0, {L(FONTSLOT)}(a0)',
        'lw t1, 4(s3)',                         # r, g, b, row
        'nop',
        'srl t2, t1, 16',
        'andi t2, t2, 0xff',
        'sw t2, 16(sp)',                        # b
        'andi a2, t1, 0xff',                    # r
        'srl a3, t1, 8',
        'andi a3, a3, 0xff',                    # g
        f'jal {SPRITE_COLOR}',
        'move a1, zero',
        'lbu t1, 7(s3)',                        # row
        f'lui a1, {H(FONTSLOT)}',
        f'lw a1, {L(FONTSLOT)}(a1)',
        'sw t1, 16(sp)',
        'sw zero, 20(sp)',
        'lw a2, 0(s3)',
        'move a0, s0',
        f'jal {PRINT}',
        'addiu a3, zero, -1',                   # centred
        'lw a1, 12(s3)',
        'lw t0, 8(s3)',                         # the button's place
        'srl a1, a1, 1',
        'sll a1, a1, 1',                        # its sprite
        'beqz a1, onx',
        'nop',
        'sw t0, 8(a1)',
        f'jal {ADD_SPRT}',
        'move a0, s0',
        'lui a1, %hi(OMODE)',
        'addiu a1, a1, %lo(OMODE)',
        f'jal {ADD_MODE}',                      # (added last: drawn first, before the sprite)
        'move a0, s0',
        'onx:',
        'b oline',
        'addiu s1, s1, 1',
        'opan:',
        'addiu t0, zero, 128',                  # the font's colour back (free_hud_init)
        'sw t0, 16(sp)',
        f'lui a0, {H(FONTSLOT)}',
        f'lw a0, {L(FONTSLOT)}(a0)',
        'addiu a2, zero, 128',
        'addiu a3, zero, 128',
        f'jal {SPRITE_COLOR}',
        'move a1, zero',
        'lui a1, %hi(OIN)',                     # the panel (added after the texts: drawn before them)
        'addiu a1, a1, %lo(OIN)',
        f'jal {ADD_SPRT}',
        'move a0, s0',
        'lui a1, %hi(ORIM)',
        'addiu a1, a1, %lo(ORIM)',
        f'jal {ADD_SPRT}',                      # (5 words copied, a TILE's 4 used: its tag says 3)
        'move a0, s0',
        'lw ra, 68(sp)',
        'lw s0, 52(sp)',
        'lw s1, 56(sp)',
        'lw s2, 60(sp)',
        'lw s3, 64(sp)',
        'lw a0, 24(sp)',
        'lw a1, 28(sp)',
        'lw a2, 32(sp)',
        'lw a3, 36(sp)',
        'lw t3, 40(sp)',
        'lw t4, 44(sp)',
        'addiu sp, sp, 72',
        'ovx:',
        'j msg',
        'nop',
    ]


def hazards(words):
    """R3000: a loaded register is not there yet for the next instruction (nor at a branch's or jump's target)"""
    def reads(w):
        op = w >> 26; rs = (w >> 21) & 31; rt = (w >> 16) & 31
        if op == 0:
            fn = w & 63
            if fn in (0, 2, 3): return {rt}
            if fn in (8, 9): return {rs}
            if fn in (0x10, 0x12): return set()
            return {rs, rt}
        if op in (2, 3, 15): return set()
        if op in (4, 5): return {rs, rt}
        if op in (1, 6, 7): return {rs}
        if op >= 0x28: return {rs, rt}
        return {rs}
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
                    raise ValueError('read in the load delay: 0x%08x -> 0x%08x' % (a, n))

if __name__ == '__main__':
    import sys, os
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools'))
    import cb2disc
    for op in ops(cb2disc.Disc(sys.argv[1])): print(op[0], op[1], hex(op[2] + OVL), '%08X -> %08X' % (op[3], op[4]))
