# Trick boost (part of the mod `radar`, v43): in the Boarder Cross of the competition, airs and tricks fill a boost
# meter (an SSX / Speed Freaks style bar under the times, top left); R2 on the ground spends it: the rider goes 50 %
# faster and leaves a trail of his colour. REMIX OPTIONS, RACE: SSX STYLE BOOST (bit 19 of the options, on by default).
#
# Where: the code (`bmain`, ~1.3 KB) lives in free static RAM (BASE 0x801F3100, the snowtod helper below it, the packed
# TOD A of the Boarder Cross above 0x801F4000); its work words just under B_PTR (VARS).
#   SBC1: the entry's call of func_8001BFD4 (0x8005AEC0, every start of SBC1: the 1st stage always comes before the
#         Boarder Cross, skipq included) goes to `bins` (dead function func_8007E4D8; the image in it and in func_80073F20, func_8005EF1C): the image (MAGIC + code + tables)
#         copied to BASE, VARS zeroed, FlushCache, then func_8001BFD4.
#   SBC2: the race loop's call of the falls function func_8006D0C0 (0x8005F33C, once per game frame, 25/s; s0 = the
#         player's racer) goes to `btr` (end of radar's data function): `bmain` when BASE holds MAGIC, else the
#         function as before. bmain keeps a0..a3 and ends with a jump to func_8006D0C0.
# bmain, each frame (when the player moved: not in the pause):
#   - air (racer + 0x3E != 0): pending + 1, + 2 while a trick motion plays (racer + 0x6C4 != 47, the plain air),
#     + 1 while a trick button is held (L1 L2 R1 triangle circle square); a stumble (+ 0x740) loses it;
#   - landing: LAND frames later, without a stumble, meter += pending (+ BONUS after an air of 15 frames or more);
#   - R2 held on the ground, meter > 0, no stumble: the racer's velocity (+ 0x48F0, three words, about 400 x the move
#     of a frame) grows by 1/8 each frame (v70; before 1/32) while the move is under CAP (normal top speed ~ 230; v43..v47 added half
#     the move to the position afterwards, which the camera showed as jerks), meter - COST, the trail shown TRAILF
#     more frames;
#   - a fall (racer + 0x738 != 0: after the wobble, + 0x740 counting up from about -30 to 0) drains DRAIN a frame (v104);
#   - a move of more than 4000 (a new race, a retry) clears everything.
# Drawing: the bar (ordering-table entry BAR_ENT: light border, black inside, the meter in the rider's colour, the
# pending part translucent white, quarter ticks; a full bar blinks) and the trail (entry TRAIL_ENT, drawn before the
# HUD): the last NH positions projected with the view (GsWSMATRIX 0x80058E20, translation 0x80058E34: the rider is
# the origin of the world; sx = x * H / z, H = camera + 0xA), a translucent ribbon (half-and-half blending) tapering
# away from the rider, a lighter core, clipped at z = ZMIN (the trail runs between the rider and the camera).
import struct
from asm import asm

OVL = 0x8005AEA8
BASE = 0x801F30B0                          # v105: was 0x801F3100; right after snowtod's helper (0x801F3000..0x801F30B0)
MAGIC = 0x424F5354                         # 'TSOB'
VARS = 0x801F3F40                          # work words (< 0x801F3FF0: snowtod's B_PTR)
BASE_END = VARS
SBC1_SITE, SBC1_TAIL = 0x8005AEC0, 0x8001BFD4  # jal func_8001BFD4 in SBC1's entry
CAVES = [(0x8007E4D8, 0x8007E4D8 + 0x66C), (0x80073F20, 0x80073F20 + 0x360), (0x8005EF1C, 0x8005EF1C + 0x354), (0x8006FAD8, 0x8006FAD8 + 0x278)]   # dead functions of SBC1
SBC2_SITE, SBC2_TAIL = 0x8005F33C, 0x8006D0C0  # jal func_8006D0C0 (falls) in SBC2's race loop
BTR = 0x8007C700                           # after radar's rfall, in radar's data function (DATA_END 0x8007C81C)
FLUSH = 0x8003CB2C
OPT_FLAGS, BOOST_BIT = 0x80057438, 19
# RETRY (v50): 3 retries of a failed Boarder Cross per cup (REMIX OPTIONS, RACE: RETRY ROUND (3 PER CUP), bit 20)
RETRY_BIT, RETRIES = 20, 3
COMP, COMP_END = 0x80057458, 0x800579A4      # round, stage, ..., the roster (8 x 0xA8): what a RETRY of the game resets
SNAP = 0x801F2AB0                             # its copy at the start of the Boarder Cross (free RAM in every scene)
SNAPR, TRIES = 0x801F3FE8, 0x801F3FEC         # snapshot taken (cleared at each start of SBC1); retries used this cup
SAVE_SITE = 0x8008262C        # results of a Boarder Cross: "beq v1 (round), 2" (or 5): the menu gets its SAVE line only
                              # after rounds 3 and 6 -> always ("b"): the cup can be saved (and LOADed) after every round
EXIT_SITE, EXIT_BACK, BX_AGAIN = 0x8005B084, 0x8005B08C, 0x8005B1A0   # sbc2_entry: exit code -> s0; reload the BX
RIDERS, G_RIDER, PAD = 0x8009B9A8, 0x80057408, 0x8004FBF0
WS, PRIMS = 0x80058E20, 0x80058E0C
VEL, CAP = 0x48F0, 340                     # the racer's velocity (about 400 x its move per frame); boost cap (move per frame)
MAX, COST, BONUS, LAND, TRAILF = 480, 4, 25, 10, 10
# v105 (the owner: « placer un shuffle c'est plus compliqué, ça devrait donner plus. faut que ce soit comme tony
# hawks ! et pas abuser de tjs la même figure ») : at the landing, the meter gets the jump's own notation from the game
# (the jump card, racer + CARD, filled by the game's jump score at the contact): the trick's points (+4: 50..150 by
# trick, the harder the more; +5: the linked second trick, 1.5 x its points) and a quarter of the rotations' points
# (+10 flips, +12 spins), halved for each time the same trick (+28: its place k in the rider's trick table) is among the
# last 4 tricks landed (HISTW: 4 bytes, k + 1, newest in the low byte); nothing from the card after a fall.
HISTW = 0x801F3FF4                          # free word (0x801F2000..0x801F3FFC: free in every scene), shared in VS
CMDQ_ADD, SND_BOOST = 0x800168EC, 18        # v105: the game's sound queue; v110: 18 (was 3, the board's pop of a jump; the owner:
# « on dirait qu'on saute »), the rising power-up of the Free Style menus, played twice as fast (owner's choice by ear).
# `bfix` (exe, end of rear's dead-function cave, resident in every scene), called right after cmdq_add: if the sound was
# queued (v0 = 0), its entry becomes kind 1 (bank 0 sound on voice 15 at the entry's own pitch, +6; nothing else in the
# game uses kind 1 / voice 15), pitch 2 x 1486 (16 kHz)
CMDQ, CMDQ_TAIL, BOOST_PITCH = 0x80058F88, 0x8005AAEC, 2 * 1486
BFIX, BFIX_END = 0x80028124, 0x8002815C          # after rear's code (rear.CAVE .. 0x80028120), before max's ovh
DRAIN = 3                                  # v104: meter lost per frame on the ground after a fall (~ 1/4 of the bar)
NH, ZMIN = 8, 60
TRAIL_ENT, BAR_ENT = 12, 4
BX, BY, BW, BH = -140, -54, 80, 6          # the bar (HUD coordinates: centre of the screen = 0, 0)
TPAGE = 0xE100041C                         # half-and-half blending (as radar's)
# trail colours: the dominant colour of the jacket worn (read in the emulator on the BOARDWEAR screen), by rider
# (g_rider 0..9; Jicchi, Nick, Kelly = 10..12, crew.ALIASV) and jacket (g_jacket, 0..5; the hidden outfits of Cindy and
# Irin are 3..5, Irin's schoolgirl one in blue); dark jackets in steel grey, so that the trail shows
ALIAS = 0x8001FBC4                          # crew.ALIASV (crew.DATA)
_C = dict(pink=(255, 105, 180), gold=(255, 200, 30), sky=(120, 195, 245), orange=(255, 140, 20), yellow=(250, 225, 30),
          camo=(80, 140, 60), red=(230, 40, 60), peri=(140, 140, 250), green=(60, 190, 70), steel=(150, 155, 175),
          cyan=(70, 200, 245), brown=(170, 115, 60), teal=(90, 210, 200), navy=(50, 90, 230), blue=(40, 120, 220),
          silver=(205, 210, 225), ice=(130, 175, 240))
# v70: by the stored jacket (g_jacket): the WEAR screen shows them in the order 0, 2, 1 (checked: Jin's camo = 1)
JACKETS = [['pink', 'sky', 'gold'], ['orange', 'camo', 'yellow'], ['red', 'green', 'peri', 'steel', 'cyan', 'brown'],
           ['teal', 'gold', 'pink', 'navy', 'blue', 'pink'],
           ['gold', 'steel'], ['silver'], ['red'],                     # g_rider 4..6: Boss (v57: black outfit 1), Gray, Snowman
           ['gold'], ['silver'], ['red'],                              # 7..9 (not used)
           ['yellow', 'green'] * 3, ['blue', 'red'] * 3, ['ice', 'peri'] * 3]   # Jicchi, Nick, Kelly (v78: odd jacket = 2nd outfit; Kelly's violet: peri, no room for one more colour)
JNAMES = sorted(_C)
JPAL_WORDS = [(_C[n][2] << 16) | (_C[n][1] << 8) | _C[n][0] for n in JNAMES]
JTAB_BYTES = bytes(JNAMES.index(j[min(k, len(j) - 1)]) for j in JACKETS for k in range(6))
JTAB, JPAL = 0x8007C760, 0x8007C7B0          # SBC2, after btr / rtr (radar's data function, to 0x8007C81C)
SBC2_DIRS = JPAL + 4 * len(JPAL_WORDS)       # v70: the speed lines' directions here (the image at BASE was full)
assert len(JTAB_BYTES) <= JPAL - JTAB and SBC2_DIRS + 4 * 10 <= 0x8007C81C
WTAB = [max(8, 48 - 14 * i) for i in range(NH + 1)]   # half width of the ribbon at history point i (world units)
import math
DIRS = [(round(128 * math.cos(math.radians(a))), round(-128 * math.sin(math.radians(a)))) for a in (-15, 10, 35, 60, 82, 98, 120, 145, 170, 195)]
STREAK_UP = 40                              # the speed lines' centre: that much above the rider's feet
# VARS offsets
LX, METER, PEND, WAIR, LTIM, BFR, HN, FLASH, AIRF, FRM, CA, CB, HIST = 0, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 60, 72
VARS_LEN = HIST + 12 * NH


def H(a): return (a + 0x8000) >> 16
def L(a): return a - (H(a) << 16)
def J(op, t): return (op << 26) | ((t >> 2) & 0x3ffffff)
def la(r, a): return [f'lui {r}, {H(a)}', f'addiu {r}, {r}, {L(a)}']
def li(r, v):
    v &= 0xffffffff
    if v < 0x8000 or v >= 0xffff8000: return [f'addiu {r}, zero, {v - (1 << 32) if v >= 0x80000000 else v}']
    return [f'lui {r}, {v >> 16:#x}', f'ori {r}, {r}, {v & 0xffff:#x}']
def xy(x, y): return ((y & 0xffff) << 16) | (x & 0xffff)


# v66: the boost in the Free Style too (FREE.BIN: the same race loop, the racer's fields from about 0x4800 on 8 bytes
# lower). Per race overlay: where the player's racer pointer is, the velocity, the function the hook replaced, the
# jacket tables, the switch (REMIX screen: COMP bit 19, FREE bit 21)
SBC2_P = dict(riders=RIDERS, vel=VEL, tail=SBC2_TAIL, jtab=JTAB, jpal=JPAL, bit=BOOST_BIT, phase=0x8009144C, dirs=SBC2_DIRS, card=2140, human=18727)   # v71: the race loop's state (6: replay)
FREE_SITE, FREE_TAIL = 0x8005EFAC, 0x8006D274    # jal func_8006D274 in FREE's race loop (func_8005EEB0, s0 = the racer)
FREE_ENTRY, FREE_ENTRY_TAIL = 0x8005AED0, 0x8001BFD4   # free_entry's call of func_8001BFD4
FREE_SLOT = 0x801F3FF8                     # the racer pointer, stored by the FREE hook (`bft`) (v70: was 0x801F3FFC = toggles.NEXTA:
                                           # the exit of the Free Style crashed in the loading)
FREE_CAVES = [(0x80070A40, 0x80070E4C), (0x8008F534, 0x8008F878), (0x8007F378, 0x8007F528), (0x80094864, 0x800949D4),
              (0x8006CD10, 0x8006CE78), (0x80072D1C, 0x80072E80), (0x80094C40, 0x80094D08), (0x800617C8, 0x80061868),
              (0x8006A8D0, 0x8006A948)]    # dead functions of FREE.BIN (as BP's: the same engine)
FREE_BFT = (0x80093A44, 0x80093B50)        # `bft` and the jacket tables
FREE_BIT = 21
FREE_JPAL = FREE_BFT[0] + 0x40; FREE_JTAB = FREE_JPAL + 4 * len(JPAL_WORDS)     # after bft (in FREE: no room left at BASE)
FREE_DIRS = (FREE_JTAB + len(JTAB_BYTES) + 3) & ~3
assert FREE_DIRS + 40 <= FREE_BFT[1]
FREE_P = dict(riders=FREE_SLOT, vel=VEL - 8, tail=FREE_TAIL, jtab=FREE_JTAB, jpal=FREE_JPAL, bit=FREE_BIT, bx=-140, by=-28, phase=0x8009E230, dirs=FREE_DIRS)   # v70: bar under TOTAL TRICK's points


BRANCHES = {'beq', 'bne', 'beqz', 'bnez', 'blez', 'bgez', 'bltz', 'bgtz', 'b', 'j', 'jal', 'jr', 'jalr'}
LOADS = {'lw', 'lh', 'lhu', 'lb', 'lbu', 'lwl', 'lwr'}
NOMOVE = LOADS | BRANCHES | {'mult', 'multu', 'div', 'divu', 'mflo', 'mfhi', 'mtlo', 'mthi', 'nop', 'syscall', 'break'}
STORES = {'sw', 'sh', 'sb', 'swl', 'swr'}


def _ops(x):
    op, _, rest = x.partition(' ')
    return op, [a.strip() for a in rest.split(',')] if rest else []


def _regs(a):
    """registers named in an operand ('t0', '12(s1)' -> s1)"""
    if '(' in a: a = a[a.index('(') + 1:a.index(')')]
    return {a} if a and (a[0].isalpha() and not a.startswith('0x')) else set()


def fill_slots(S):
    """v105: fills the `nop` after a branch with the instruction just before it (the classic delay-slot fill), when
    that is plainly the same: the instruction is not a load, a branch, a mult/div or an HI/LO access, nothing
    (label) lies between it and the branch, it does not write a register the branch reads, it is not itself in a delay
    slot, and the instruction before it is not a load the branch would then read too early. Room for v105's code."""
    out = list(S)
    i = 0
    while i + 2 < len(out):
        I, B, N = out[i], out[i + 1], out[i + 2]
        if N == 'nop' and not I.endswith(':') and not B.endswith(':'):
            op, args = _ops(I); bop, bargs = _ops(B)
            prev = out[i - 1] if i > 0 else 'nop'
            pop, pargs = _ops(prev)
            if bop in BRANCHES and op not in NOMOVE and not prev.endswith(':') and pop not in BRANCHES:
                dest = set() if op in STORES else (_regs(args[0]) if args else set())
                reads = set().union(*[_regs(a) for a in (bargs[:-1] if bop not in ('jr', 'jalr') else bargs)]) if bargs else set()
                pdest = _regs(pargs[0]) if pop in LOADS and pargs else set()
                if not (dest & reads) and not (pdest & reads) and 'ra' not in dest:
                    out[i:i + 3] = [B, I]
                    continue
        i += 1
    return out


def main_code(tables, P=None):
    P = P or SBC2_P
    RIDERS, VEL, SBC2_TAIL, JTAB, JPAL, BOOST_BIT = P['riders'], P['vel'], P['tail'], P['jtab'] or tables['jtab'], P['jpal'] or tables['jpal'], P['bit']
    BX, BY = P.get('bx', globals()['BX']), P.get('by', globals()['BY'])
    C, HUMAN = P.get('card', 2132), P.get('human', 18719)     # v105: the jump card, the sound parameter (FREE / VS; SBC2 below)
    V = lambda o: f'{o}(s1)'
    S = ['bsnap:', f'lui t0, {H(SNAPR)}', f'lw t1, {L(SNAPR)}(t0)', 'lui t2, 0x8005', 'bnez t1, bsn9', 'lw t3, 0x7420(t2)',
         'addiu t4, zero, 1', 'bne t3, t4, bsn9', 'lw t3, 0x745c(t2)', 'nop', 'bne t3, t4, bsn9', 'lw t3, 0x7458(t2)', 'nop',
         'bltz t3, bsn9', 'nop', f'sw t4, {L(SNAPR)}(t0)', *la('t5', COMP), *la('t6', SNAP), *la('t7', COMP_END),
         'bsn1:', 'lw t8, 0(t5)', 'addiu t5, t5, 4', 'sw t8, 0(t6)', 'bne t5, t7, bsn1', 'addiu t6, t6, 4',
         'bsn9:', 'j bmain', 'nop']
    # rrest (sbc2_entry, the exit code in s0): RETRY chosen on GAME OVER (round = -1) in the competition, option on,
    # a snapshot and retries left: the championship as it was at the start of this Boarder Cross, which is loaded again
    S += ['rrest:', 'lui t2, 0x8005', 'lw t3, 0x7420(t2)', 'addiu t4, zero, 1', 'bne t3, t4, rr9', 'lw t3, 0x7458(t2)', 'nop',
          'bgez t3, rr9', f'lw t3, {OPT_FLAGS & 0xffff:#x}(t2)', f'lui t5, {(1 << RETRY_BIT) >> 16:#x}', 'and t3, t3, t5', 'bnez t3, rr9',
          f'lui t0, {H(SNAPR)}', f'lw t1, {L(SNAPR)}(t0)', f'lw t6, {L(TRIES)}(t0)', 'beqz t1, rr9', f'slti at, t6, {RETRIES}',
          'beqz at, rr9', 'addiu t6, t6, 1', f'sw t6, {L(TRIES)}(t0)', *la('t5', SNAP), *la('t6', COMP), *la('t7', COMP_END),
          'rr1:', 'lw t8, 0(t5)', 'addiu t5, t5, 4', 'sw t8, 0(t6)', 'addiu t6, t6, 4', 'bne t6, t7, rr1', 'nop',
          # the whole round again from its 1st STAGE (as after a won round: SBC1 loaded by func_8001C748(ctx, 1))
          'lui t2, 0x8005', 'sw zero, 0x7420(t2)', 'sw zero, 0x745c(t2)', 'addiu t4, zero, 2', f'sw t4, {L(SNAPR)}(t0)',
          f'j {BX_AGAIN}', 'nop',
          'rr9:', f'j {EXIT_BACK}', 'slti v0, s0, 5']
    if P is not SBC2_P: S = []                  # FREE: no cup snapshot / retry
    S += ['bmain:', 'addiu sp, sp, -0x70', 'sw ra, 0x10(sp)', 'sw a0, 0x14(sp)', 'sw a1, 0x18(sp)', 'sw a2, 0x1c(sp)', 'sw a3, 0x20(sp)',
         'sw s0, 0x24(sp)', 'sw s1, 0x28(sp)', 'sw s2, 0x2c(sp)', 'sw s3, 0x30(sp)', 'sw s4, 0x34(sp)', 'sw s5, 0x38(sp)',
         'sw s6, 0x3c(sp)', 'sw s7, 0x40(sp)',
         f'lui t0, {H(OPT_FLAGS)}', f'lw t0, {L(OPT_FLAGS)}(t0)', f'lui t1, {(1 << BOOST_BIT) >> 16:#x}', 'and t0, t0, t1', 'bnez t0, bout',
         # v71: nothing in the replay (the race loop's state word P['phase'] is 6; 2 in the race); v102: nor in the demo
         # (attract mode: 8, measured in FREE; the owner: « pas de barre de boost dans la demo »)
         f'lui t0, {H(P["phase"])}', f'lw t0, {L(P["phase"])}(t0)', 'addiu t1, zero, 6', 'beq t0, t1, bout', 'addiu t1, zero, 8',
         'beq t0, t1, bout',
         f'lui t0, {H(RIDERS)}', f'lw s0, {L(RIDERS)}(t0)', 'nop', 'beqz s0, bout',
         *(la('s1', VARS) if not P.get('vs') else [f'lui t0, {H(VS_CUR)}', f'lw s1, {L(VS_CUR) + 4}(t0)']),
         # this frame's move
         'lw t0, 0x2c(s0)', 'lw t1, 0x30(s0)', 'lw t2, 0x34(s0)', 'lw t3, 0(s1)', 'lw t4, 4(s1)', 'lw t5, 8(s1)',
         'subu s5, t0, t3', 'subu s6, t1, t4', 'subu s7, t2, t5', 'sw t0, 0(s1)', 'sw t1, 4(s1)', 'sw t2, 8(s1)']
    for k, r in enumerate(('s5', 's6', 's7')):
        S += [f'sra t7, {r}, 31', f'xor t6, {r}, t7', 'subu t6, t6, t7', 'slti at, t6, 4000', 'beqz at, breset', 'nop']
    S += ['or t6, s5, s6', 'or t6, t6, s7', 'beqz t6, bdraw', 'nop',
          f'lw t9, {V(FRM)}', 'nop', 'addiu t9, t9, 1', f'sw t9, {V(FRM)}',
          # v104: a fall (racer + 0x738 != 0, about 40 frames on the ground) drains the meter by DRAIN a frame (the
          # owner: « quand on se viande, faudrait que la barre de boost tombe un peu »)
          'lw t3, 0x738(s0)', f'lw t4, {V(METER)}', 'beqz t3, bfl9', f'addiu t4, t4, -{DRAIN}', 'bgez t4, bfl9',
          f'sw t4, {V(METER)}', f'sw zero, {V(METER)}', 'bfl9:',
          'lbu t0, 0x3e(s0)', 'lh t1, 0x740(s0)',
          *([f'lui t2, {H(PAD)}', f'lhu t2, {L(PAD)}(t2)', 'nop'] if not P.get('vs') else
            [f'lui t2, {H(VS_CUR)}', f'lw t2, {L(VS_CUR) + 8}(t2)', 'nop', 'lhu t2, 0(t2)', 'nop']),
          'beqz t0, bground', 'nop',
          # in the air
          f'lw t3, {V(PEND)}', 'nop', 'addiu t3, t3, 1',
          'ba2:', 'beqz t1, ba3', 'nop', 'move t3, zero',
          'ba3:', f'sw t3, {V(PEND)}', 'addiu t4, zero, 1', f'sw t4, {V(WAIR)}', f'sw zero, {V(LTIM)}',
          f'lw t4, {V(AIRF)}', 'nop', 'addiu t4, t4, 1', f'sw t4, {V(AIRF)}', 'j bhist', 'nop',
          # on the ground
          'bground:', f'lw t3, {V(WAIR)}', 'nop', 'beqz t3, bg1', 'nop', f'sw zero, {V(WAIR)}', f'addiu t3, zero, {LAND}', f'sw t3, {V(LTIM)}',
          'bg1:', f'lw t3, {V(LTIM)}', 'nop', 'blez t3, bg3', 'nop', 'beqz t1, bg2', 'nop',
          f'sw zero, {V(PEND)}', f'sw zero, {V(LTIM)}', f'sw zero, {V(AIRF)}', 'j bg3', 'nop',
          'bg2:', 'addiu t3, t3, -1', f'sw t3, {V(LTIM)}', 'bnez t3, bg3', 'nop',
          f'lw t4, {V(METER)}', f'lw t5, {V(PEND)}', f'lw t6, {V(AIRF)}', 'addu t4, t4, t5',
          # v105: the jump card (see HISTW)
          'lw v0, 0x738(s0)', f'lui t7, {H(HISTW)}', 'bnez v0, btk9', f'lw t8, {L(HISTW)}(t7)',
          f'lh a0, {C + 28}(s0)', f'lbu a2, {C + 4}(s0)', f'lbu a3, {C + 5}(s0)', 'bltz a0, btk5', 'addiu a0, a0, 1',
          'move v0, t8', 'addiu v1, zero, 4',
          'btk1:', 'andi at, v0, 0xff', 'bne at, a0, btk2', 'srl v0, v0, 8', 'srl a2, a2, 1', 'srl a3, a3, 1',
          'btk2:', 'addiu v1, v1, -1', 'bnez v1, btk1', 'nop',
          'sll t8, t8, 8', 'or t8, t8, a0', f'sw t8, {L(HISTW)}(t7)',
          'btk5:', 'addu t4, t4, a2', 'addu t4, t4, a3', f'lh a0, {C + 10}(s0)', f'lh a1, {C + 12}(s0)', 'nop',
          'addu a0, a0, a1', 'sra a0, a0, 2', 'addu t4, t4, a0',
          'btk9:',
          'slti at, t6, 15', 'bnez at, bg2b', 'nop', f'addiu t4, t4, {BONUS}',
          'bg2b:', f'slti at, t4, {MAX + 1}', 'bnez at, bg2c', 'nop', f'addiu t4, zero, {MAX}',
          'bg2c:', f'sw t4, {V(METER)}', f'sw zero, {V(PEND)}', f'sw zero, {V(AIRF)}', 'beqz t5, bg3', 'nop',
          'addiu t5, zero, 12', f'sw t5, {V(FLASH)}',
          # boost
          'bg3:', 'andi t5, t2, 2', 'beqz t5, bhist', 'nop', 'bnez t1, bhist', 'nop',
          f'lw t4, {V(METER)}', 'nop', 'blez t4, bhist', 'nop', f'addiu t4, t4, -{COST}', 'bgez t4, bb1', 'nop', 'move t4, zero',
          'bb1:', f'sw t4, {V(METER)}', f'lw t5, {V(BFR)}', 'nop', 'bnez t5, bb2', f'addiu a0, zero, {SND_BOOST}',
          f'jal {CMDQ_ADD:#x}', f'lbu a1, {HUMAN}(s0)',      # v105: a boost that starts (none in the last TRAILF frames); v110: a1 in the
          f'jal {BFIX:#x}', 'nop',                           # delay slot (cmdq_add reads it late), then bfix (pitch)
          'bb2:', f'addiu t5, zero, {TRAILF + 1}', f'sw t5, {V(BFR)}',
          # speed of this frame ~ max(|d|) + (the two others) / 4; below CAP, the velocity (racer + VEL) grows by 1/8 (v70)
          'sra t5, s5, 31', 'xor t6, s5, t5', 'subu t6, t6, t5', 'sra t5, s6, 31', 'xor t7, s6, t5', 'subu t7, t7, t5',
          'sra t5, s7, 31', 'xor t8, s7, t5', 'subu t8, t8, t5', 'addu t9, t6, t7', 'addu t9, t9, t8', 'move t5, t6',
          'slt at, t5, t7', 'beqz at, bv1', 'nop', 'move t5, t7', 'bv1:', 'slt at, t5, t8', 'beqz at, bv2', 'nop', 'move t5, t8',
          'bv2:', 'subu t9, t9, t5', 'sra t9, t9, 2', 'addu t5, t5, t9', f'slti at, t5, {CAP}', 'beqz at, bhist', 'nop',
          f'lw t6, {VEL}(s0)', f'lw t7, {VEL + 4}(s0)', f'lw t8, {VEL + 8}(s0)', 'sra t5, t6, 3', 'addu t6, t6, t5',
          'sra t5, t7, 3', 'addu t7, t7, t5', 'sra t5, t8, 3', 'addu t8, t8, t5',
          f'sw t6, {VEL}(s0)', f'sw t7, {VEL + 4}(s0)', f'sw t8, {VEL + 8}(s0)']
    # history: shift, the position now at HIST
    S += ['bhist:', *la('t0', VARS + HIST + 12 * (NH - 1)), *la('t1', VARS + HIST),
          'bh1:', 'lw t2, -12(t0)', 'lw t3, -8(t0)', 'lw t4, -4(t0)', 'sw t2, 0(t0)', 'sw t3, 4(t0)', 'sw t4, 8(t0)',
          'addiu t0, t0, -12', 'bne t0, t1, bh1', 'nop',
          'lw t2, 0x2c(s0)', 'lw t3, 0x30(s0)', 'lw t4, 0x34(s0)', f'sw t2, {V(HIST)}', f'sw t3, {V(HIST + 4)}', f'lw t2, {V(HN)}',
          f'sw t4, {V(HIST + 8)}', f'slti at, t2, {NH}', 'beqz at, bh2', 'nop', 'addiu t2, t2, 1', f'sw t2, {V(HN)}',    # v110: the store in the load's delay (a word for the boost's bfix call)
          'bh2:']
    for o in (BFR, FLASH):
        S += [f'lw t2, {V(o)}', 'nop', f'blez t2, bd{o}', 'nop', 'addiu t2, t2, -1', f'sw t2, {V(o)}', f'bd{o}:']
    S += ['j bdraw', 'nop',
          'breset:', *[f'sw zero, {V(o)}' for o in (METER, PEND, WAIR, LTIM, BFR, HN, FLASH, AIRF)],
          f'lui at, {H(HISTW)}', f'sw zero, {L(HISTW)}(at)',
          'bdraw:', f'lui t0, {H(PRIMS)}', f'lw s2, {L(PRIMS)}(t0)', 'lw t0, 0x14(sp)', 'nop', 'lw s3, 4(t0)',
          f'lw t0, {V(BFR)}', 'nop', 'blez t0, bbar', 'nop', 'jal btrail', 'nop',
          'bbar:', 'jal bbarf', 'nop', f'lui t0, {H(PRIMS)}', f'sw s2, {L(PRIMS)}(t0)',
          'bout:', 'lw a0, 0x14(sp)', 'lw a1, 0x18(sp)', 'lw a2, 0x1c(sp)', 'lw a3, 0x20(sp)', 'lw s0, 0x24(sp)', 'lw s1, 0x28(sp)',
          'lw s2, 0x2c(sp)', 'lw s3, 0x30(sp)', 'lw s4, 0x34(sp)', 'lw s5, 0x38(sp)', 'lw s6, 0x3c(sp)', 'lw s7, 0x40(sp)',
          'lw ra, 0x10(sp)', f'j {SBC2_TAIL}', 'addiu sp, sp, 0x70']
    # btrail: the ribbon from HIST[0] (the rider) back through the history
    S += ['btrail:', 'sw ra, 0x44(sp)', f'lw t0, {V(HN)}', 'nop', 'slti at, t0, 2', 'bnez at, btr9', 'nop',
          f'addiu s4, zero, {TRAIL_ENT}', *la('a0', VARS + HIST), *la('a1', VARS + CA), 'jal bproj', 'nop',
          *la('a1', VARS + CA), 'jal bscr', 'move a2, zero', 'sw t0, 0x68(sp)', f'addiu t1, t1, -{STREAK_UP}', 'sw t1, 0x6c(sp)',
          # colours: main (rider's) and core (half way to white), semi-transparent POLY_F4 (0x2A)
          'jal bcol', 'nop', 'move t0, v0', 'lui t2, 0x2a00', 'or t1, t0, t2', 'sw t1, 0x60(sp)',
          'lui t3, 0x00fe', 'ori t3, t3, 0xfefe', 'and t0, t0, t3', 'srl t0, t0, 1', 'lui t3, 0x2a7f', 'ori t3, t3, 0x7f7f', 'addu t0, t0, t3', 'sw t0, 0x64(sp)',
          'move s5, zero',
          'btl:', 'addiu t0, s5, 1', f'lw t1, {V(HN)}', 'nop', 'slt at, t0, t1', 'beqz at, btr8', 'nop',
          'sll t2, t0, 2', 'sll t3, t0, 3', 'addu t2, t2, t3', *la('a0', VARS + HIST), 'addu a0, a0, t2', *la('a1', VARS + CB),
          'jal bproj', 'nop',
          f'lw t0, {V(CA + 8)}', f'lw t1, {V(CB + 8)}', 'move s6, zero', f'slti at, t0, {ZMIN + 1}', 'bnez at, btr8', 'nop',
          f'slti at, t1, {ZMIN}', 'beqz at, bnc', 'nop',
          f'addiu t2, t0, -{ZMIN}', 'sll t2, t2, 12', 'subu t3, t0, t1', 'div t2, t3', 'mflo t4', 'nop', 'nop']
    for k in (0, 4):
        S += [f'lw t5, {V(CA + k)}', f'lw t6, {V(CB + k)}', 'nop', 'subu t6, t6, t5', 'mult t6, t4', 'mflo t6', 'nop', 'nop',
              'sra t6, t6, 12', 'addu t6, t6, t5', f'sw t6, {V(CB + k)}']
    S += [f'addiu t1, zero, {ZMIN}', f'sw t1, {V(CB + 8)}', 'addiu s6, zero, 1',
          'bnc:', *la('a1', VARS + CA), 'jal bscr', 'move a2, s5', 'sw t0, 0x48(sp)', 'sw t1, 0x4c(sp)', 'sw t4, 0x50(sp)',
          *la('a1', VARS + CB), 'jal bscr', 'addiu a2, s5, 1', 'sw t0, 0x54(sp)', 'sw t1, 0x58(sp)', 'sw t4, 0x5c(sp)',
          'lw a0, 0x64(sp)', 'jal bquad', 'addiu a1, zero, 2', 'lw a0, 0x60(sp)', 'jal bquad', 'move a1, zero',
          f'lw t0, {V(CB)}', f'lw t1, {V(CB + 4)}', f'lw t2, {V(CB + 8)}', f'sw t0, {V(CA)}', f'sw t1, {V(CA + 4)}', f'sw t2, {V(CA + 8)}',
          'bnez s6, btr8', 'addiu s5, s5, 1', f'slti at, s5, {NH - 1}', 'bnez at, btl', 'nop',
          'btr8:', 'jal bstreak', 'nop', 'jal btp', 'nop',
          'btr9:', 'lw ra, 0x44(sp)', 'nop', 'jr ra', 'nop']
    # bstreak: speed lines around the rider (thin semi-transparent POLY_F3 in the core colour), moving outwards
    S += ['bstreak:', 'sw ra, 0x48(sp)', *la('s6', tables['dirs']), 'move s5, zero',
          'bsl:', f'lw t0, {V(FRM)}', 'addiu t2, zero, 23', 'mult t0, t2', 'mflo t3', 'nop', 'nop', 'addiu t2, zero, 37', 'mult s5, t2',
          'mflo t4', 'addu t3, t3, t4', 'andi t3, t3, 127', 'addiu t7, t3, 28', 'andi t8, s5, 1', 'sll t8, t8, 4', 'addu t8, t8, t7',
          'addiu t8, t8, 40', 'lh t5, 0(s6)', 'lh t6, 2(s6)', 'lw t0, 0x68(sp)', 'lw t1, 0x6c(sp)',
          'mult t5, t7', 'mflo t2', 'nop', 'nop', 'sra t2, t2, 7', 'addu t2, t2, t0',            # tip x
          'mult t6, t7', 'mflo t3', 'nop', 'nop', 'sra t3, t3, 7', 'addu t3, t3, t1',            # tip y
          'sll t3, t3, 16', 'andi t2, t2, 0xffff', 'or t2, t2, t3', 'sw t2, 8(s2)',
          'mult t5, t8', 'mflo t2', 'nop', 'nop', 'sra t2, t2, 7', 'addu t2, t2, t0',            # base x
          'mult t6, t8', 'mflo t3', 'nop', 'nop', 'sra t3, t3, 7', 'addu t3, t3, t1',            # base y
          'sra t4, t6, 5', 'sra t7, t5, 5',                                                       # half width (2 px) across
          'subu t0, t2, t4', 'addu t1, t3, t7', 'sll t1, t1, 16', 'andi t0, t0, 0xffff', 'or t0, t0, t1', 'sw t0, 12(s2)',
          'addu t0, t2, t4', 'subu t1, t3, t7', 'sll t1, t1, 16', 'andi t0, t0, 0xffff', 'or t0, t0, t1', 'sw t0, 16(s2)',
          'lui t0, 0x400', 'sw t0, 0(s2)', 'lw t0, 0x64(sp)', 'lui t1, 0x00ff', 'ori t1, t1, 0xffff', 'and t0, t0, t1', 'lui t1, 0x2200',
          'or t0, t0, t1', 'sw t0, 4(s2)', 'move a0, s2', 'jal badd', 'addiu s2, s2, 20',
          'addiu s6, s6, 4', 'addiu s5, s5, 1', f'slti at, s5, {len(DIRS)}', 'bnez at, bsl', 'nop',
          'lw ra, 0x48(sp)', 'nop', 'jr ra', 'nop']
    # bproj: a0 = history point, a1 = out: (R (p - HIST[0]) >> 12) + T
    S += ['bproj:', 'lw t0, 0(a0)', 'lw t1, 4(a0)', 'lw t2, 8(a0)', f'lw t3, {V(HIST)}', f'lw t4, {V(HIST + 4)}', f'lw t5, {V(HIST + 8)}',
          'subu t0, t0, t3', 'subu t1, t1, t4', 'subu t2, t2, t5', *la('t9', WS)]
    for r in range(3):
        S += [f'lh t3, {6 * r}(t9)', f'lh t4, {6 * r + 2}(t9)', f'lh t5, {6 * r + 4}(t9)', 'nop',
              'mult t3, t0', 'mflo t6', 'nop', 'nop', 'mult t4, t1', 'mflo t7', 'nop', 'nop', 'mult t5, t2', 'mflo t8',
              'addu t6, t6, t7', 'addu t6, t6, t8', 'sra t6, t6, 12', f'lw t3, {0x14 + 4 * r}(t9)', 'nop', 'addu t6, t6, t3',
              f'sw t6, {4 * r}(a1)']
    S += ['jr ra', 'nop']
    # bscr: a1 = camera point, a2 = history index -> t0 = sx, t1 = sy, t4 = half width (clamped)
    S += ['bscr:', 'lw t0, 0(a1)', 'lw t1, 4(a1)', 'lw t2, 8(a1)', 'lw t3, 0x6d8(s0)', 'nop', 'lh t3, 0xa(t3)', 'nop',
          'mult t0, t3', 'mflo t0', 'nop', 'nop', 'div t0, t2', 'mflo t0', 'nop', 'nop',
          'mult t1, t3', 'mflo t1', 'nop', 'nop', 'div t1, t2', 'mflo t1', 'nop', 'nop',
          *la('t4', tables['wtab']), 'sll t5, a2, 2', 'addu t4, t4, t5', 'lw t4, 0(t4)', 'nop',
          'mult t4, t3', 'mflo t4', 'nop', 'nop', 'div t4, t2', 'mflo t4']
    for r, m in (('t0', 900), ('t1', 480), ('t4', 200)):
        S += [f'slti at, {r}, {m}', f'bnez at, bc{r}a', 'nop', f'addiu {r}, zero, {m}', f'bc{r}a:',
              f'slti at, {r}, -{m}', f'beqz at, bc{r}b', 'nop', f'addiu {r}, zero, -{m}', f'bc{r}b:']
    S += ['jr ra', 'nop']
    # bquad: a0 = code + colour, a1 = width shift; A at 0x48.., B at 0x54..
    S += ['bquad:', 'move t9, ra', 'lw t0, 0x48(sp)', 'lw t1, 0x4c(sp)', 'lw t2, 0x50(sp)', 'lw t3, 0x54(sp)', 'lw t4, 0x58(sp)', 'lw t5, 0x5c(sp)',
          'srav t2, t2, a1', 'srav t5, t5, a1', 'lui t6, 0x500', 'sw t6, 0(s2)', 'sw a0, 4(s2)', 'sll t1, t1, 16', 'sll t4, t4, 16']
    for k, (x, s, w, y) in enumerate((('t0', 'subu', 't2', 't1'), ('t0', 'addu', 't2', 't1'), ('t3', 'subu', 't5', 't4'), ('t3', 'addu', 't5', 't4'))):
        S += [f'{s} t6, {x}, {w}', 'andi t6, t6, 0xffff', f'or t6, t6, {y}', f'sw t6, {8 + 4 * k}(s2)']
    S += ['move a0, s2', 'jal badd', 'addiu s2, s2, 24', 'jr t9', 'nop']
    # btp: DR_TPAGE (half-and-half) linked last in entry s4: drawn first
    S += ['btp:', 'move t9, ra', 'lui t4, 0x100', 'sw t4, 0(s2)', *li('t4', TPAGE), 'sw t4, 4(s2)', 'move a0, s2', 'jal badd',
          'addiu s2, s2, 8', 'jr t9', 'nop']
    # btile: TILE a3 (code + colour) at a1 (y << 16 | x), size a2 (h << 16 | w)
    S += ['btile:', 'move t9, ra', 'lui t4, 0x300', 'sw t4, 0(s2)', 'sw a3, 4(s2)', 'sw a1, 8(s2)', 'sw a2, 12(s2)', 'move a0, s2',
          'jal badd', 'addiu s2, s2, 16', 'jr t9', 'nop']
    # badd: link a0 into entry s4 of the ordering table s3
    S += ['badd:', 'sll t0, s4, 2', 'addu t0, s3, t0', 'lw t1, 0(t0)', 'lui t2, 0xff', 'ori t2, t2, 0xffff', 'lw t3, 0(a0)',
          'and t4, t1, t2', 'lui t5, 0xff00', 'and t3, t3, t5', 'or t3, t3, t4', 'sw t3, 0(a0)', 'and t1, t1, t5', 'and t4, a0, t2',
          'or t1, t1, t4', 'jr ra', 'sw t1, 0(t0)']
    # bbarf: the bar (linked last = drawn first: border, inside, meter, pending, ticks)
    S += ['bbarf:', 'sw ra, 0x44(sp)', f'addiu s4, zero, {BAR_ENT}']
    for k in (1, 2, 3):
        S += [*li('a1', xy(BX + BW * k // 4, BY)), *li('a2', xy(1, BH)), *li('a3', 0x60404040), 'jal btile', 'nop']
    S += [f'lw t0, {V(METER)}', f'lw t1, {V(PEND)}', f'addiu t2, zero, {MAX // BW}', 'divu t0, t2', 'mflo s5', 'nop', 'nop',
          'divu t1, t2', 'mflo s6', f'addiu t3, zero, {BW}', 'subu t3, t3, s5', 'slt at, t3, s6', 'beqz at, bp1', 'nop', 'move s6, t3',
          'bp1:', 'blez s6, bp2', 'nop', f'addiu a1, s5, {BX}', 'andi a1, a1, 0xffff', f'lui t0, {BY & 0xffff:#x}', 'or a1, a1, t0',
          f'lui a2, {BH}', 'or a2, a2, s6', *li('a3', 0x62FFFFFF), 'jal btile', 'nop',
          'bp2:', 'blez s5, bp5', 'nop',
          'jal bcol', 'nop', 'move a3, v0', f'lw t0, {V(FRM)}', f'lw t1, {V(FLASH)}', 'andi t2, t0, 2', 'andi t1, t1, 2', 'bnez t1, bp3', 'nop',
          f'lw t1, {V(METER)}', f'addiu t3, zero, {MAX}', 'bne t1, t3, bp4', 'nop', 'beqz t2, bp4', 'nop',
          'bp3:', *li('a3', 0xFFFFFF),
          'bp4:', 'lui t0, 0x6000', 'or a3, a3, t0', *li('a1', xy(BX, BY)), f'lui a2, {BH}', 'or a2, a2, s5', 'jal btile', 'nop',
          'bp5:', *li('a1', xy(BX - 1, BY - 1)), *li('a2', xy(BW + 2, BH + 2)), *li('a3', 0x60000000), 'jal btile', 'nop',
          *li('a1', xy(BX - 2, BY - 2)), *li('a2', xy(BW + 4, BH + 4)), *li('a3', 0x60C0C0C0), 'jal btile', 'nop',
          'jal btp', 'nop', 'lw ra, 0x44(sp)', 'nop', 'jr ra', 'nop']
    # bcol -> v0: the colour of the jacket worn (g_rider, g_jacket 0..5), tables in SBC2 (the boost is in the competition
    # only, where Jicchi / Nick / Kelly are not playable: their rows are for later)
    S += (['bcol:', 'lui t1, 0x8005', 'lh v0, 0x7408(t1)', 'lh t2, 0x740c(t1)', f'lui t3, {H(ALIAS)}', f'lw t3, {L(ALIAS)}(t3)', 'nop'] if not P.get('vs') else
          # VS: the player's rider / jacket (0x80057408 / 0x80057412 + 0, + 4) and alias (crew ALIASV / ALIAS2) from VS_CUR
          ['bcol:', f'lui t3, {H(VS_CUR)}', f'lw t1, {L(VS_CUR) + 12}(t3)', f'lw t3, {L(VS_CUR) + 16}(t3)', 'lh v0, 0(t1)', 'lh t2, 4(t1)', 'lw t3, 0(t3)', 'nop'])
    S += [
          'beqz t3, bco1', 'nop', 'addiu v0, t3, 9', 'bco1:',
          'sll t1, v0, 1', 'addu t1, t1, v0', 'sll t1, t1, 1', 'addu t1, t1, t2', *la('t2', JTAB), 'addu t1, t1, t2',
          'lbu t1, 0(t1)', *la('t2', JPAL), 'sll t1, t1, 2', 'addu t1, t1, t2', 'lw v0, 0(t1)', 'jr ra', 'nop']
    return fill_slots(S)


def image(P=None):
    """the words copied to BASE: MAGIC, the code, the tables (FREE: the jacket tables too)"""
    def build(tables):
        c, l = asm(main_code(tables, P), BASE + 4)
        return c, l
    c, l = build({'wtab': 0, 'dirs': 0, 'jtab': 0, 'jpal': 0})
    t0 = c[-1][0] + 4
    tb = JTAB_BYTES + bytes(-len(JTAB_BYTES) % 4)
    P_ = P or SBC2_P
    tables = {'wtab': t0, 'dirs': P_['dirs'], 'jpal': 0, 'jtab': 0}
    c, l = build(tables)
    words = [MAGIC] + [w for _, w in c] + WTAB
    if P is not None and P['jtab'] is None:
        words += JPAL_WORDS + list(struct.unpack('<%dI' % (len(tb) // 4), tb))
    assert BASE + 4 * len(words) <= BASE_END and VARS + VARS_LEN <= 0x801F3FF0
    import snowtod
    assert snowtod.HELPER + 4 * len(snowtod.helper_code(bytes(8), bytes(8))) <= BASE   # v105: the image starts at its end
    return words, l


def sbc1_code(img, CAVES=CAVES, SBC1_TAIL=SBC1_TAIL, snap=True, clear2=False):
    """`bins`: copies the image to BASE (in pieces: CAVES), clears VARS, FlushCache, then the call it replaces"""
    def S(chunks):
        out = ['bins:', 'addiu sp, sp, -0x20', 'sw ra, 0x10(sp)', 'sw a0, 0x14(sp)', 'sw a1, 0x18(sp)', 'sw a2, 0x1c(sp)', *la('t1', BASE)]
        for k, (src, n) in enumerate(chunks):
            out += [*la('t0', src), *la('t2', src + 4 * n), f'bi{k}:', 'lw t3, 0(t0)', 'addiu t0, t0, 4', 'sw t3, 0(t1)',
                    f'bne t0, t2, bi{k}', 'addiu t1, t1, 4']
        if snap: out += [f'lui t1, {H(SNAPR)}', f'lw t5, {L(SNAPR)}(t1)', 'lui t2, 0x8005', f'sw zero, {L(SNAPR)}(t1)', 'addiu t6, zero, 2',
                'beq t5, t6, bit1', 'lw t3, 0x7458(t2)', 'lw t4, 0x745c(t2)',     # SNAPR 2: a retry, not a new cup
                'nop', 'or t3, t3, t4', 'bnez t3, bit1', 'nop', f'sw zero, {L(TRIES)}(t1)', 'bit1:'] if snap else []
        out += [*la('t1', VARS2 if clear2 else VARS), *la('t2', VARS + VARS_LEN), 'biz:', 'addiu t1, t1, 4', 'bne t1, t2, biz', 'sw zero, -4(t1)',
                f'jal {FLUSH}', 'nop', 'lw ra, 0x10(sp)', 'lw a0, 0x14(sp)', 'lw a1, 0x18(sp)', 'lw a2, 0x1c(sp)',
                f'j {SBC1_TAIL}', 'addiu sp, sp, 0x20']
        return out
    c0, _ = asm(S([(c, 1) for c, _ in CAVES]), CAVES[0][0])
    first = c0[-1][0] + 4
    room = [(first, CAVES[0][1])] + CAVES[1:]
    chunks, rest = [], list(img)
    for a, e in room:
        n = min(len(rest), (e - a) // 4)
        chunks.append((a, n)); rest = rest[n:]
    assert not rest, len(rest)
    chunks = [(a, n) for a, n in chunks if n]
    c, l = asm(S(chunks), CAVES[0][0])
    assert c[-1][0] + 4 == first or len(chunks) < len(CAVES)
    k = 0
    for a, n in chunks:
        c += [(a + 4 * i, w) for i, w in enumerate(img[k:k + n])]; k += n
    return c, l


def sbc2_code(bsnap, rrest):
    S = ['btr:', f'lui t0, {H(BASE)}', f'lw t0, {L(BASE)}(t0)', *li('t1', MAGIC), 'bne t0, t1, bt9', 'nop', f'j {bsnap}', 'nop',
         'bt9:', f'j {SBC2_TAIL}', 'nop',
         # rtr: sbc2_entry's "addu s0, v0, zero" moved into the delay slot of the jump here
         'rtr:', f'lui t0, {H(BASE)}', f'lw t0, {L(BASE)}(t0)', *li('t1', MAGIC), 'bne t0, t1, rt9', 'nop', f'j {rrest}', 'nop',
         'rt9:', f'j {EXIT_BACK}', 'slti v0, s0, 5']
    return asm(S, BTR)


def ops(disc):
    s1 = disc.read_file('/SBC1.BIN'); s2 = disc.read_file('/SBC2.BIN')
    w1 = lambda a: struct.unpack_from('<I', s1, a - OVL)[0]
    w2 = lambda a: struct.unpack_from('<I', s2, a - OVL)[0]
    assert w1(SBC1_SITE) == J(3, SBC1_TAIL) and w1(CAVES[0][0]) == 0x27BDFFA8, hex(w1(CAVES[0][0]))
    assert w2(SBC2_SITE) == J(3, SBC2_TAIL)
    img, l = image()
    c1, l1 = sbc1_code(img)
    c2, l2 = sbc2_code(l['bsnap'], l['rrest'])
    assert w2(EXIT_SITE) == 0x00408021 and w2(EXIT_SITE + 4) == 0x2A020005 and w2(BX_AGAIN) == J(3, 0x8005B220)
    assert c2[-1][0] < JTAB
    tb = JTAB_BYTES + bytes(-len(JTAB_BYTES) % 4)
    c2 += [(JTAB + i, struct.unpack_from('<I', tb, i)[0]) for i in range(0, len(tb), 4)] + [(JPAL + 4 * i, w) for i, w in enumerate(JPAL_WORDS)]
    c2 += [(SBC2_DIRS + 4 * i, (dx & 0xffff) | ((dy & 0xffff) << 16)) for i, (dx, dy) in enumerate(DIRS)]
    out = [['w', '/SBC1.BIN', a - OVL, w1(a), x] for a, x in c1 + [(SBC1_SITE, J(3, l1['bins']))]]
    assert w2(SAVE_SITE) == 0x10620004 and w2(SAVE_SITE + 0x14) == 0x24040001
    c2 = c2 + [(SAVE_SITE, 0x10000004)]
    out += [['w', '/SBC2.BIN', a - OVL, w2(a), x] for a, x in c2 + [(SBC2_SITE, J(3, l2['btr'])),
                                                                      (EXIT_SITE, J(2, l2['rtr'])), (EXIT_SITE + 4, 0x00408021)]]
    return out + free_ops(disc) + exit_ops(disc) + vs_ops(disc) + bfix_ops(disc)


def bfix_code():
    """v110: the entry cmdq_add just queued (v0 = 0) becomes kind 1 at BOOST_PITCH; leaf, t5..t7"""
    assert H(CMDQ) == H(CMDQ_TAIL)
    S = ['bfix:', 'bnez v0, bf9', f'lui t6, {H(CMDQ)}', f'lw t5, {L(CMDQ_TAIL)}(t6)', 'addiu t7, zero, 1', 'addiu t5, t5, -1',
         'andi t5, t5, 15', 'sll t5, t5, 3', 'addu t5, t5, t6', f'sw t7, {L(CMDQ)}(t5)', f'addiu t7, zero, {BOOST_PITCH}',
         f'sh t7, {L(CMDQ) + 6}(t5)', 'bf9:', 'jr ra', 'nop']
    c, l = asm(S, BFIX)
    import rear
    rc, _ = rear.code()
    assert max(a for a, _ in rc if a < rear.CAVE_END) < BFIX and c[-1][0] < BFIX_END == rear.CAVE_END
    return c


def bfix_ops(disc):
    exe = disc.read_file('/SCES_009.92')
    w = lambda a: struct.unpack_from('<I', exe, a - 0x8000F800)[0]
    return [['w', '/SCES_009.92', a - 0x8000F800, w(a), x] for a, x in bfix_code()]


def free_ops(disc):
    """v66: the Free Style: FREE's entry copies its own image (the boost with FREE_P) to BASE; its race loop's call of
    func_8006D274 goes through `bft` (racer s0 -> FREE_SLOT; bsnap -> bmain when BASE holds MAGIC)"""
    fr = disc.read_file('/FREE.BIN'); wf = lambda a: struct.unpack_from('<I', fr, a - OVL)[0]
    assert wf(FREE_SITE) == J(3, FREE_TAIL) and wf(FREE_ENTRY) == J(3, FREE_ENTRY_TAIL)
    img, l = image(FREE_P)
    c1, l1 = sbc1_code(img, FREE_CAVES, FREE_ENTRY_TAIL, snap=False)
    S = ['bft:', f'lui at, {H(FREE_SLOT)}', f'sw s0, {L(FREE_SLOT)}(at)', f'lui t0, {H(BASE)}', f'lw t0, {L(BASE)}(t0)', *li('t1', MAGIC),
         'bne t0, t1, bf9', 'nop', f'j {l["bmain"]}', 'nop', 'bf9:', f'j {FREE_TAIL}', 'nop']
    c2, l2 = asm(S, FREE_BFT[0]); assert c2[-1][0] < FREE_JPAL
    tb = JTAB_BYTES + bytes(-len(JTAB_BYTES) % 4)
    c2 += [(FREE_JPAL + 4 * i, w) for i, w in enumerate(JPAL_WORDS)] + [(FREE_JTAB + i, struct.unpack_from('<I', tb, i)[0]) for i in range(0, len(tb), 4)]
    c2 += [(FREE_DIRS + 4 * i, (dx & 0xffff) | ((dy & 0xffff) << 16)) for i, (dx, dy) in enumerate(DIRS)]
    return [['w', '/FREE.BIN', a - OVL, wf(a), x] for a, x in c1 + c2 + [(FREE_ENTRY, J(3, l1['bins'])), (FREE_SITE, J(3, l2['bft']))]]


if __name__ == '__main__':
    img, l = image(); c1, _ = sbc1_code(img)
    print('image', len(img) * 4, 'bytes; last word', hex(c1[-1][0]), 'labels', {k: hex(v) for k, v in l.items() if k in ('bmain', 'btrail', 'bbarf')})


# v74: EXIT under SAVE on the won round's menu (NEXT ROUND / GEAR SELECT / SAVE: SBC2 func_80085AFC draws them from a
# table of sprites (10 bytes: uv, w, h, clut, tpage), at y 0x60 + 0x18 i, cursor in + 0x38 of the menu's context, the
# SAVE flag in + 0x34 (always 1 with SAVE_SITE)). EXIT is the GAME OVER menu's sprite (func_80085804's table): drawn
# 4th by `exd` (on the loop's exit, 0x80085D3C), the cursor may go one further (0x80083310: flag + 2), and X on it
# (`exs`, on the "not SAVE" path) gives the menu's result -1, the GAME OVER's EXIT: back to the title.
EX_CAVE, EX_CAVE_END = 0x80070D08, 0x80070E9C             # dead function of SBC2
EX_DRAW_SITE, EX_BOUND, EX_SEL_SITE, EX_BACK = 0x80085D3C, 0x80083310, 0x80083390, 0x80083548
EX_SAVE_TEST, EX_SAVE, EX_OTHER = 0x80083354, 0x80083360, 0x80083380   # "addiu v0, 2 / bne v1, v0": the SAVE test
EX_SPR = (0x9088, 40, 16, 0x747B, 22)                      # EXIT (GAME OVER menu)
EX_X, EX_Y = 144, 0x60 + 0x18 * 3
SPRITE_FN, TPAGE_FN = 0x800129C0, 0x80012BDC


def exit_ops(disc):
    s2 = disc.read_file('/SBC2.BIN'); w2 = lambda a: struct.unpack_from('<I', s2, a - OVL)[0]
    assert w2(EX_DRAW_SITE) == 0x02C02021 and w2(EX_BOUND) == 0x24420001 and w2(EX_SEL_SITE) == 0x24020001
    assert w2(EX_SEL_SITE + 4) == J(2, EX_BACK) and w2(EX_SEL_SITE + 8) == 0xAE62003C
    spr = EX_CAVE_END - 12
    # v77: EXIT is line s5 (2 + the SAVE flag: after a save the game clears the flag and SAVE goes away)
    S = ['exd:', 'addiu sp, sp, -0x28', 'sw ra, 0x20(sp)', 'addiu at, zero, 2', 'slt at, s5, at', 'bnez at, ex9', 'nop',
         'lw t0, 0x38(fp)', 'addiu t1, zero, 0x60', 'bne t0, s5, ex1', 'nop', 'lbu t1, 0xc0(sp)',      # caller's 0x98
         'ex1:', 'sw t1, 0x14(sp)', *la('t2', spr), 'sw t2, 0x10(sp)', 'move a0, s6', 'move a1, s2',
         'sll a3, s5, 1', 'addu a3, a3, s5', 'sll a3, a3, 3', 'addiu a3, a3, 0x60',
         f'jal {SPRITE_FN:#x}', f'addiu a2, zero, {EX_X}',
         'move a0, s6', 'move a1, v0', *la('t2', spr), f'jal {TPAGE_FN:#x}', 'lhu a2, 8(t2)', 'move s2, v0',
         'ex9:', 'lw ra, 0x20(sp)', 'addiu sp, sp, 0x28', 'move a0, s6', 'jr ra', 'move a1, s2',
         # exs: X on the menu, not SAVE: v1 = cursor (1 = GEAR SELECT, 3 = EXIT)
         'exs:', 'lw at, 0x34(s3)', 'addiu v0, zero, 1', 'addiu at, at, 2', 'bne v1, at, es1', 'nop', 'addiu v0, zero, -1',
         'es1:', f'j {EX_BACK:#x}', 'sw v0, 0x3c(s3)',
         # exv (X, in place of "cursor == 2: SAVE"): SAVE only while the flag is up, else the other lines
         'exv:', 'lw at, 0x34(s3)', 'addiu t9, zero, 0xa', 'beqz at, ev1', 'addiu v0, zero, 2', 'bne v1, v0, ev1', 'nop',
         f'j {EX_SAVE:#x}', 'nop', 'ev1:', f'j {EX_OTHER:#x}', 'nop']
    c, l = asm(S, EX_CAVE); assert c[-1][0] < spr
    blob = struct.pack('<HHHHH', *EX_SPR) + bytes(2)
    c += [(spr + i, struct.unpack_from('<I', blob, i)[0]) for i in range(0, 12, 4)]
    assert w2(EX_SAVE_TEST) == 0x24020002 and w2(EX_SAVE_TEST + 4) == 0x14620009 and w2(EX_SAVE) == 0x2419000B and w2(EX_OTHER) == 0x2418000D
    c += [(EX_DRAW_SITE, J(3, l['exd'])), (EX_BOUND, 0x24420002), (EX_SEL_SITE, J(2, l['exs'])), (EX_SEL_SITE + 4, 0),
          (EX_SAVE_TEST, J(2, l['exv'])), (EX_SAVE_TEST + 4, 0)]
    return [['w', '/SBC2.BIN', a - OVL, w2(a), x] for a, x in c]


# v76: the boost in the 2-player Free Style (VS.BIN). The per-player HUD function func_8005F354 (s0 = the player's
# racer, called once per player and frame) calls func_8006C150 at 0x8005F464: that call goes through `bvt`, which
# picks the player (racer == D_800A3668[1]: player 2) and fills VS_CUR (racer, work words VARS / VARS2, pad word
# 0x800A2810 / 0x800A2812, rider / jacket 0x80057408 / 0x80057412, alias crew.ALIASV / ALIAS2), then bmain (image
# image(VS_P), copied at VS's entry from dead functions of VS). Same switch as the Free Style (bit 21).
VS_CUR = 0x801F3E80                          # racer, vars, pad pointer, rider base, alias pointer
VARS2 = VS_CUR + 0x14
assert VARS2 + VARS_LEN <= VARS
VS_SITE, VS_TAIL = 0x8005F464, 0x8006C150
VS_ENTRY, VS_RACERS = 0x8005AEC0, 0x800A3668
VS_CAVES = [(0x8007F22C, 0x8007FA10), (0x80070034, 0x80070440), (0x8008EEF4, 0x8008F0F8), (0x800722E4, 0x80072448)]
VS_BVT = (0x800932C4, 0x800933D0)
VS_JPAL = 0x800944C0; VS_DIRS = VS_JPAL + 4 * len(JPAL_WORDS); VS_JTAB = 0x80093D44
assert VS_DIRS + 40 <= 0x80094588 and VS_JTAB + len(JTAB_BYTES) <= 0x80093DB8
VS_ALIAS2 = 0x8001FC98                       # crew.ALIAS2
VS_P = dict(riders=VS_CUR, vel=VEL - 8, tail=VS_TAIL, jtab=VS_JTAB, jpal=VS_JPAL, bit=FREE_BIT, bx=-68, by=-46,
            phase=0x8009DABC, dirs=VS_DIRS, vs=True)


def vs_ops(disc):
    vs = disc.read_file('/VS.BIN'); wv = lambda a: struct.unpack_from('<I', vs, a - OVL)[0]
    assert wv(VS_SITE) == J(3, VS_TAIL) and wv(VS_ENTRY) == J(3, SBC1_TAIL)
    img, l = image(VS_P)
    assert BASE + 4 * len(img) <= VS_CUR, hex(BASE + 4 * len(img))
    c1, l1 = sbc1_code(img, VS_CAVES, SBC1_TAIL, snap=False, clear2=True)
    S = ['bvt:', f'lui t0, {H(VS_CUR)}', f'sw s0, {L(VS_CUR)}(t0)', f'lui t1, {H(VS_RACERS)}', f'lw t1, {L(VS_RACERS) + 4}(t1)',
         *la('t2', VARS), *li('t3', 0x800A2810), *li('t4', G_RIDER), *la('t5', ALIAS),
         'bne t1, s0, bv1', 'nop', *la('t2', VARS2), 'addiu t3, t3, 2', 'addiu t4, t4, 10', *la('t5', VS_ALIAS2),
         'bv1:', f'sw t2, {L(VS_CUR) + 4}(t0)', f'sw t3, {L(VS_CUR) + 8}(t0)', f'sw t4, {L(VS_CUR) + 12}(t0)', f'sw t5, {L(VS_CUR) + 16}(t0)',
         f'lui t0, {H(BASE)}', f'lw t0, {L(BASE)}(t0)', *li('t1', MAGIC), 'bne t0, t1, bv9', 'nop', f'j {l["bmain"]}', 'nop',
         'bv9:', f'j {VS_TAIL}', 'nop']
    c2, _ = asm(S, VS_BVT[0]); assert c2[-1][0] < VS_BVT[1]
    tb = JTAB_BYTES + bytes(-len(JTAB_BYTES) % 4)
    c2 += [(VS_JPAL + 4 * i, w) for i, w in enumerate(JPAL_WORDS)] + [(VS_JTAB + i, struct.unpack_from('<I', tb, i)[0]) for i in range(0, len(tb), 4)]
    c2 += [(VS_DIRS + 4 * i, (dx & 0xffff) | ((dy & 0xffff) << 16)) for i, (dx, dy) in enumerate(DIRS)]
    # bins also clears VARS2 (the work words of player 2): VARS2 .. VARS is cleared with VARS by widening its range
    return [['w', '/VS.BIN', a - OVL, wv(a), x] for a, x in c1 + c2 + [(VS_ENTRY, J(3, l1['bins'])), (VS_SITE, J(3, l2_bvt(c2)))]]


def l2_bvt(c2):
    return VS_BVT[0]
