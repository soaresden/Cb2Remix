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
    return out


if __name__ == '__main__':
    import sys, os
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools'))
    import cb2disc
    for op in ops(cb2disc.Disc(sys.argv[1])): print(op[0], op[1], hex(op[2] + OVL), '%08X -> %08X' % (op[3], op[4]))
