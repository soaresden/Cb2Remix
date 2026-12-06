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


# ---- v110: the 5 trees in blue
DRAW_SITE, DRAW_SCENERY = 0x8005DB9C, 0x8005DF58      # free_draw_player_view: jal free_draw_scenery
CAVE, CAVE_END = 0x80074F70, 0x800752D0               # dead function of FREE.BIN (864 bytes)
COURSE, OBJS, RIDERS = 0x800A3FEC, 0x800A3D78, 0x800A3DA0   # course description (+20 s16 track), course objects, riders
PHASE, DEMO = 0x8009E230, 8                           # the race loop's state word: 8 in the demo (remix/boost.py)
TRACK = 2                                             # Bear in the Forest
LIST, COUNT = 2114, 2124                              # rider: lines of attribute 55 crossed in this run, their count
NORMAL = 0x808080                                     # the trees' colour word (r, g, b: neutral)
BLUE = 0xFF5030                                       # r 0x30, g 0x50, b 0xFF: needles deep blue, snow light blue
# (trigger line, scenery segment, offset of the tree's 1st polygon from the primitives of the segment's layer +36)
TREES = [(255, 14, 192), (256, 64, 1184), (257, 82, 128), (258, 117, 896), (351, 133, 184)]
NPRIM = 12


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
        f'andi t3, t3, {BIT}',                  # the secret already unlocked: every tree back to normal
        f'lui v1, {BLUE >> 16}', f'ori v1, v1, {BLUE & 0xFFFF}',
        f'lui at, {NORMAL >> 16}', f'ori at, at, {NORMAL & 0xFFFF}',
        'lui t5, TABLE_HI', 'addiu t5, t5, TABLE_LO',
        f'addiu t6, zero, {len(TREES)}',
        'tree:',
        'move v0, at',
        'bnez t3, paint',
        'lhu t7, 0(t5)',                        # its trigger line
        f'lh t8, {COUNT}(t4)',
        f'addiu t9, t4, {LIST}',
        'scan:',
        'blez t8, blue',
        'nop',
        'lh t1, 0(t9)',
        'addiu t8, t8, -1',
        'beq t1, t7, paint',                    # crossed in this run: normal
        'addiu t9, t9, 2',
        'b scan',
        'nop',
        'blue:',
        'move v0, v1',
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
        'bne t8, t0, ft3',
        'nop',
        'lw t9, 20(t1)',                        # FT4: colour at +20
        'nop',
        'beq t9, at, w4',
        'nop',
        'bne t9, v1, next',                     # neither NORMAL nor BLUE: not the tree, leave it
        'nop',
        'w4:',
        'sw v0, 20(t1)',
        'b step',
        'addiu t1, t1, 32',
        'ft3:',
        'addiu t0, zero, 0x25',
        'bne t8, t0, next',
        'nop',
        'lw t9, 16(t1)',                        # FT3: colour at +16
        'nop',
        'beq t9, at, w3',
        'nop',
        'bne t9, v1, next',
        'nop',
        'w3:',
        'sw v0, 16(t1)',
        'addiu t1, t1, 28',
        'step:',
        'addiu t7, t7, -1',
        'bgtz t7, prim',
        'nop',
        'next:',
        'addiu t6, t6, -1',
        'bgtz t6, tree',
        'addiu t5, t5, 8',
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
    src = tree_code()
    n = sum(1 for x in src if not x.endswith(':'))
    table = CAVE + 4 * n
    src = [x.replace('TABLE_HI', str(H(table))).replace('TABLE_LO', str(L(table))) for x in src]
    code, labels = asm(src, CAVE)
    data = b''.join(struct.pack('<4H', ln, seg, off, 0) for ln, seg, off in TREES)
    words = [x for _, x in code] + list(struct.unpack('<%dI' % (len(data) // 4), data))
    assert CAVE + 4 * len(words) <= CAVE_END
    out = [['w', FILE, CAVE + 4 * i - OVL, w(CAVE + 4 * i), x] for i, x in enumerate(words)]
    return out + [['w', FILE, DRAW_SITE - OVL, J(DRAW_SCENERY), J(CAVE)]]


if __name__ == '__main__':
    import sys, os
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools'))
    import cb2disc
    for op in ops(cb2disc.Disc(sys.argv[1])): print(op[0], op[1], hex(op[2] + OVL), '%08X -> %08X' % (op[3], op[4]))
