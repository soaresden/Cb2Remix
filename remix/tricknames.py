# Trick names (mod `tricknames`, v94): the name of each trick the player lands ("360 Melancholy", "Fakie to BackFlip
# Indy Grab"...) shown in the race, as the game does in its demo (attract mode), in every event that has it: the
# Competition's 1st stage (SBC1), Free Style (FREE), Half-pipe (HP) and COMB. Not the Big Air: the Master (TM) always
# shows it (its trick box, see remix/bamlive.py) and the Contest (OMT, same code as FREE: INIT 0x80062924, KEY
# 0x8005C5C0) writes each jump's name in its ranking panel; left as the game has it (owner: "sauf en mode Big Air").
#
# The game: each race overlay builds the name with nameOf(record, buf, part) (record = the jump's 52-byte card, part
# 0 = "Fakie to ", "BackSide ", spin "360 " and grab, part 1 = the second trick: " to " ...) and draws it with
# drawTrickName(ot, record, &counter, on, 100): two lines that fade in and out under the rider for 100 frames, the
# counter (rider +2068 in FREE, +2060 in SBC1 / HP, -1 = nothing) is set to 0 when a jump is noted. The rider's
# HUD routine (FREE func_8005EEB0) calls it only when a halfword of the overlay, NAMES, is not 0:
#   FREE 0x8005EFC4: lui v0, 0x800A / lh v0, 0x2CB8(v0) / beq v0, zero, (skip the call 0x8005F000)
# NAMES comes from the race loop's setup (FREE func_800630EC): -1 in the demo (its argument a2), otherwise
# -(debug halfword 0x8005744E != 0):
#   FREE 0x80063150: bne s7, zero, demo / ... / lui v0, 0x800A / lw v0, 0x3FE0(v0) (= 0x8005744E) / nop / lh v0, 0(v0) /
#                    nop / sltu v0, zero, v0 / j next / subu fp, zero, v0 ; demo: li fp, -1 ; next: (fp -> NAMES)
# and a debug key flips it in the race (func_8005C1C8: Circle held, when 0x8005744E is not 0, R2 pressed -> NAMES =
# ~NAMES != 0). 0x8005744E is flag A of the Bear in the Forest secret (remix/bearsecret.py): FREE copies it at each
# start from the save (0x8005743A in the game; bit 11 of 0x80057440 with the fix `bear`), the other race overlays clear
# it, so without this mod the names come only in Free Style, after the secret. (v81..v108 the Remix's REAR VIEW was
# there too, options.REAR_RT, now 0x80057456; and FREE copied the Remix switches' high half into it: with UNLOCK
# EVERYTHING done or the R-E-M-I-X letters taken, the names showed in Free Style without this mod.)
# The mod (per overlay, words only, no code cave):
#   INIT: the debug test becomes the REMIX switch: lui v0, 0x8005 / lhu v0, 0x7440(v0) / nop / andi v0, v0, 0x1000 /
#         nop / sltiu v0, v0, 1 (then the game's j next / subu R, zero, v0): NAMES = -1 when bit 12 of 0x80057440 is 0.
#   KEY:  the debug key's test of 0x8005744E (beq v0, zero, over) becomes `b over`: R2 (the boost key) no longer flips
#         the names.
# In the demo the game's own path (li R, -1) is untouched. Switch: bit 12 of the riders mask 0x80057440 (saved; a new
# game sets it to 15; the game uses bits 0..6): bit set = off, line 35 of the REMIX screen (options.py, GAME tab).
# SBC2 (Boarder Cross), BP (Board Park) and VS (2-player race) have nameOf and drawTrickName too, but no call to the
# drawing (dead code: the Remix uses those functions' room for crewrank in BP and the radar in SBC2), so no names there.
import struct

OVL = 0x8005AEA8
WORD, OFF_BIT = 0x80057440, 0x1000
LINE = 35                                     # REMIX screen line: bit 47 - 35 = 12
# file, INIT (lui v0 before the debug test), its pointer to 0x8005744E, register of NAMES, KEY (lui v0 of the R2 key's
# test), NAMES (the halfword), the draw test (lui v0 before lh NAMES), drawTrickName
SITES = [('/SBC1.BIN', 0x80062C94, 0x80091028, 's6', 0x8005C5B4, 0x8008FD3C, 0x8005EB44, 0x8006B54C),
         ('/FREE.BIN', 0x80063158, 0x800A3FE0, 'fp', 0x8005C7F0, 0x800A2CB8, 0x8005EFC4, 0x8006C5BC),
         ('/HP.BIN', 0x800629D8, 0x8009BE90, 's7', 0x8005C5B0, 0x8009AB50, 0x8005EC40, 0x8006B694),
         ('/COMB.BIN', 0x8006383C, 0x800A6138, 's6', 0x8005C710, 0x800A4E18, 0x8005F338, 0x8006B900)]
REGS = {'s6': 22, 's7': 23, 'fp': 30}


def H(a): return (a + 0x8000) >> 16
def L(a): return a - (H(a) << 16)


def new_init():
    """the six words before `j next`: NAMES = -(switch on)"""
    return [0x3C020000 | (WORD >> 16), 0x94420000 | (WORD & 0xFFFF), 0, 0x30420000 | OFF_BIT, 0, 0x2C420001]


def ops(disc):
    out = []
    for f, init, ptr, reg, key, names, test, draw in SITES:
        b = disc.read_file(f)
        w = lambda a: struct.unpack_from('<I', b, a - OVL)[0]
        # INIT: lui v0 / lw v0, ptr / nop / lh v0, 0(v0) / nop / sltu v0, zero, v0 / j next / subu R, zero, v0,
        # demo path just before: bnez a2-copy, demo ; li s5, -1 ... and at `next - 4`: li R, -1
        old = [w(init + 4 * i) for i in range(8)]
        assert old[0] == 0x3C020000 | H(ptr) and old[1] == 0x8C420000 | (L(ptr) & 0xFFFF), f
        assert old[2:6] == [0, 0x84420000, 0, 0x0002102B], f
        assert old[6] >> 26 == 2 and old[7] == (REGS[reg] << 11 | 0x00020023), f
        nxt = (init & 0xF0000000) | (old[6] & 0x3FFFFFF) << 2
        assert w(nxt - 4) == 0x24000000 | REGS[reg] << 16 | 0xFFFF, f          # demo: li R, -1
        # setup: ptr = 0x8005744E (overlay entry: addiu v0, v1, 70 with v1 = 0x80057408, then sw v0, ptr)
        assert any(w(a) == 0x24620046 and w(a + 4) == 0x3C010000 | H(ptr) and w(a + 8) == 0xAC220000 | (L(ptr) & 0xFFFF)
                   for a in range(OVL + 4, OVL + 0x400, 4)), f
        # NAMES = R (sll a2, R, 16 / ... / sh) is checked by the draw test and the key: both read NAMES
        assert w(test) == 0x3C020000 | H(names) and w(test + 4) == 0x84420000 | (L(names) & 0xFFFF), f
        assert w(test + 12) >> 16 == 0x1040, f                                   # beq v0, zero, over
        over = test + 16 + 4 * (((w(test + 12) & 0xFFFF) ^ 0x8000) - 0x8000)
        calls = [a for a in range(test, over, 4) if w(a) == (3 << 26 | (draw >> 2) & 0x3FFFFFF)]
        assert len(calls) == 1, f
        # KEY: lui v0 / lw v0, ptr / nop / lh v0, 0(v0) / nop / beq v0, zero, over ; then R2 (0x2) pressed flips NAMES
        k = [w(key + 4 * i) for i in range(6)]
        assert k[0] == 0x3C020000 | H(ptr) and k[1] == 0x8C420000 | (L(ptr) & 0xFFFF) and k[2:5] == [0, 0x84420000, 0], f
        assert k[5] >> 16 == 0x1040, f
        tail = [w(key + 24 + 4 * i) for i in range(16)]
        assert 0x30420002 in tail and any(x == 0x3C020000 | H(names) for x in tail), f
        for i, x in enumerate(new_init()):
            if x != old[i]: out.append(['w', f, init + 4 * i - OVL, old[i], x])
        out.append(['w', f, key + 20 - OVL, k[5], k[5] & 0xFC1FFFFF])     # beq v0, zero -> beq zero, zero (b)
    return out


if __name__ == '__main__':
    import sys, os
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools'))
    import cb2disc
    for op in ops(cb2disc.Disc(sys.argv[1])): print(op[0], op[1], hex(op[2] + OVL), '%08X -> %08X' % (op[3], op[4]))
