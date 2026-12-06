# Competition: skip the qualifying stage (mod `skipq`, v25).
#
# Each round of the Tour Competition is "1st STAGE" (the qualifying trick event, overlay SBC1, mode 0x80057420 = 0)
# then "2nd STAGE" Boarder Cross (SBC2, mode 1). The Boarder Cross starts as a handicap race: every rider of the
# roster (8 entries of 0xA8 bytes at 0x80057464, indexed by rider) has a start gap at +0x8E (halfword, 1/100 s)
# and the same x10 at +0x90 (word), written by SBC1 from the qualifying ranking (best = 0, last = about 22 s).
#
# Here, SBC1 runs its stage through func_80062804 (the event, the results) and then handles the end of the stage by
# mode. The choice is the player's, on the "1st STAGE" screen: START = play the qualifying as usual, SELECT held
# while pressing START = skip it. When the mode is 0 (competition qualifying) and SELECT is held (pad 0x8004FBF0,
# bit 0x100), that call is replaced: the gaps are written
# directly (the player gets the 4th one, the CPU riders the others, rotated each round), the qualifying scores are set
# to 0, the stage counter (0x8005745C) goes up by one and the course of the stage (0x8005741C) becomes the round's
# course (0x80057458), as after a played stage, and the call "returns" exit code 3: SBC1's own end-of-stage code then
# goes to the Boarder Cross (mode 1, its files queued by the game). See docs/competition.md.
# Code in func_800291CC of the exe (never referenced).
from asm import asm

SK = 0x800291CC; SK_END = 0x8002934C
HOOK = 0x8005B058; HOOK_OLD = 0x0C018A01          # SBC1: jal func_80062804 (the stage), exit code in v0
GAPS = [0, 400, 790, 1150, 1370, 1580, 1820, 2220]  # 1/100 s, as the game's own gaps for ranks 1..8
PLAYER_SLOT = 3                                      # 4th
# v98: the player's place after the qualifying (0 = 1st), written by the game when a played qualifying ends and shown
# as START RANK by the "2nd STAGE" screen (exe 0x8001CC1C: lw 8(s4), s4 = 0x80057458, into the screen's block
# 0x800583E0); a new Competition sets 7. Skipped qualifying: the player's slot (v25..v97: 7 stayed, "START RANK 8th"
# for a 4th place start)
START_RANK = 0x80057460
CPU_SLOTS = [s for s in range(8) if s != PLAYER_SLOT]
JL = lambda t: (3 << 26) | ((t >> 2) & 0x3ffffff)


def code():
    data = SK_END - 0x20     # 16 bytes of gaps (halfwords) + 7 slots
    hi = (data + 0x8000) >> 16; lo = data - (hi << 16)
    L = ['skq:', 'lui t1, 0x8005', 'lw t2, 0x7420(t1)', 'lw t9, -0x410(t1)', 'bnez t2, run', 'andi t9, t9, 0x100',
         'beqz t9, run', 'nop',
         'lh t3, 0x7408(t1)', 'lw t4, 0x7458(t1)', 'addiu t5, t1, 0x7464', 'move t6, zero', 'move t7, zero',
         'lp:', 'beq t6, t3, pl', 'nop',
         'addu t8, t7, t4', 'm7:', 'slti t9, t8, 7', 'bnez t9, m7d', 'nop', 'j m7', 'addiu t8, t8, -7',
         'm7d:', f'lui t9, {hi}', 'addu t9, t9, t8', f'lbu t8, {lo + 16}(t9)', 'j sg', 'addiu t7, t7, 1',
         'pl:', f'addiu t8, zero, {PLAYER_SLOT}',
         'sg:', 'sll t8, t8, 1', f'lui t9, {hi}', 'addu t9, t9, t8', f'lhu t9, {lo}(t9)', 'nop',
         'sh t9, 0x8e(t5)', 'sll t8, t9, 2', 'addu t8, t8, t9', 'sll t8, t8, 1', 'sw t8, 0x90(t5)', 'sh zero, 2(t5)', 'sh zero, 4(t5)',
         'addiu t6, t6, 1', 'slti t9, t6, 8', 'bnez t9, lp', 'addiu t5, t5, 0xa8',
         'lw t0, 0x745c(t1)', 'sh t4, 0x741c(t1)', 'addiu t0, t0, 1', 'sw t0, 0x745c(t1)',
         f'addiu t0, zero, {PLAYER_SLOT}', f'sw t0, {START_RANK & 0xffff:#x}(t1)',     # v98: START RANK of the 2nd STAGE screen
         'jr ra', 'addiu v0, zero, 3',
         'run:', 'j 0x80062804', 'nop']
    c, l = asm(L, SK)
    assert c[-1][0] < data, hex(c[-1][0])
    import struct
    blob = b''.join(struct.pack('<H', g) for g in GAPS) + bytes(CPU_SLOTS) + bytes(16 - len(CPU_SLOTS))
    c += [(data + i, struct.unpack_from('<I', blob, i)[0]) for i in range(0, len(blob), 4)]
    return c, l


def patches(exe, sbc1):
    import struct
    c, l = code()
    old = lambda a: struct.unpack_from('<I', exe, a - 0x8000f800)[0]
    assert struct.unpack_from('<I', sbc1, HOOK - 0x8005AEA8)[0] == HOOK_OLD
    return [('/SCES_009.92', a, old(a), w) for a, w in c] + [('/SBC1.BIN', HOOK, HOOK_OLD, JL(l['skq']))]


def skip_ops(exe, sbc1):
    """v98: the operations of code() and its hook (before: from the v25 package only)"""
    return [['w', f, a - (0x8000F800 if f == '/SCES_009.92' else 0x8005AEA8), old, new] for f, a, old, new in patches(exe, sbc1)]


# The "1st STAGE" screen is the game's loading screen (exe func_80014450, run by the main loop before the overlay
# entry): it waits for START or CROSS (mask 0x840 on the new presses, two sites). SELECT is added (0x940), so SELECT
# alone leaves that screen, and it is still held (pad copy 0x8004FBF0) when the stage starts: the qualifying is skipped.
SELECT_SITES = [0x800149B4, 0x80014984]


def select_ops(exe):
    out = []
    for a in SELECT_SITES:
        o = a - 0x8000F800; w = int.from_bytes(exe[o:o + 4], 'little'); assert w == 0x32020840, hex(w)   # andi v0, s0, 0x840
        out.append(['w', '/SCES_009.92', o, w, 0x32020940])
    return out


# v68: "SELECT TO SKIP TO RACE", one yellow line under PRESS START on the "1st STAGE" screen (competition, mode 0,
# stage 0 of the round): the screen's per-frame ClearOTag call (0x800149D8; its ordering table has 2 entries, every
# sprite goes to entry 0, the last linked drawn first) goes through `sktx` (dead function func_80013940 of the exe):
# ClearOTag, then the line, linked first into entry 0 (so drawn last, on top of the pictures), with the game's text
# routine (func_80012CA0, the screen's own font structure at sp + 0x2228, palette 0x733E), into a private primitive
# buffer (0x801F6000, two halves by frame).
TX, TX_END = 0x80013940, 0x80013A34
TX_SITE, RAND = 0x800149D8, 0x80029D08   # v68: the screen's ClearOTag call (entry 0 first: drawn last, on top)
TX_LINES, TX_RIGHT, TX_Y, TX_DY, TX_RGB = [b'SELECT TO SKIP TO RACE'], 301, 82, 12, (128, 128, 0)   # one yellow line under PRESS START
TX_PRIMS = 0x801F6000


def text_code():
    data = TX_END - 0x28                     # ra, half, OT entry, colour, string
    H = lambda a: (a + 0x8000) >> 16; L = lambda a: a - (H(a) << 16)
    S = ['sktx:', f'lui t9, {H(data)}', f'sw ra, {L(data)}(t9)', f'sw a0, {L(data) + 8}(t9)', f'jal {RAND:#x}', 'nop', f'lui t9, {H(data)}',
         'lui t1, 0x8005', 'lw t2, 0x7420(t1)', 'lw t3, 0x745c(t1)', 'nop', 'or t2, t2, t3', 'bnez t2, sk9', 'nop',
         f'lw t3, {L(data) + 4}(t9)', 'nop', 'xori t3, t3, 1', f'sw t3, {L(data) + 4}(t9)', 'sll t3, t3, 10',
         f'lui a1, {TX_PRIMS >> 16:#x}', f'ori a1, a1, {TX_PRIMS & 0xffff:#x}', 'addu a1, a1, t3',
         f'lw a0, {L(data) + 8}(t9)', 'addiu a2, sp, 0x2228', 'addiu a3, zero, 0x733e',
         *[x for k, t in enumerate(TX_LINES) for x in (
             *(['move a0, s4', 'move a1, v0', 'addiu a2, sp, 0x2228', 'addiu a3, zero, 0x733e'] if k else []),
             f'addiu t0, zero, {TX_RIGHT - 8 * len(t)}', 'sw t0, 0x10(sp)', f'addiu t0, zero, {TX_Y + TX_DY * k}', 'sw t0, 0x14(sp)',
             f'lui t0, {H(data + 16 + sum(len(u) + 1 for u in TX_LINES[:k]))}', f'addiu t0, t0, {L(data + 16 + sum(len(u) + 1 for u in TX_LINES[:k]))}', 'sw t0, 0x18(sp)',
             *([] if k else [f'lui t0, {H(data + 12)}', f'addiu t0, t0, {L(data + 12)}', 'sw t0, 0x1c(sp)', 'sw zero, 0x20(sp)']),
             'jal 0x80012CA0', 'nop')],
         'sk9:', f'lui t9, {H(data)}', f'lw ra, {L(data)}(t9)', 'nop', 'jr ra', 'nop']
    c, l = asm(S, TX)
    assert c[-1][0] < data, hex(c[-1][0])
    import struct
    blob = bytes(12) + bytes([*TX_RGB, 32]) + b''.join(t + b'\0' for t in TX_LINES)
    blob += bytes(-len(blob) % 4); assert data + len(blob) <= TX_END
    c += [(data + i, struct.unpack_from('<I', blob, i)[0]) for i in range(0, len(blob), 4)]
    return c, l


def text_ops(exe):
    import struct
    c, l = text_code()
    w = lambda a: struct.unpack_from('<I', exe, a - 0x8000F800)[0]
    assert w(TX_SITE) == JL(RAND) and w(TX) == 0x27BDFF80
    return [['w', '/SCES_009.92', a - 0x8000F800, w(a), x] for a, x in c + [(TX_SITE, JL(l['sktx']))]]


# v68: skip the 2nd try of the qualifying. SBC1's stage loop (func_80062804) runs each try with func_8005BFB8 (the
# jump, then its results screen; called at 0x800629E4 and 0x80062AF0), which returns 2 after the 1st try (on to the
# 2nd) and 1 after the 2nd (the stage is over; logged in the emulator). `sk2` (dead function func_80071BD4 of SBC1)
# turns the 2 into a 1 when SELECT is held as it returns (pad copy 0x8004FBF0, refreshed by the system every frame;
# competition, mode 0): on the 1st try's results, START with SELECT held, the stage ends (the 2nd try stays "not
# played") and the Boarder Cross loads. (SELECT alone does not leave that screen: its START test is not found.)
SK2, SK2_END = 0x80071BD4, 0x80071D38
SK2_SITE, RESULTS = 0x80062AF0, 0x8005BFB8
SK2_SITE2 = 0x800629E4                      # its other call (the stage loop's first state)


def try2_code():
    data = SK2_END - 8                    # ra
    H = lambda a: (a + 0x8000) >> 16; L = lambda a: a - (H(a) << 16)
    S = ['sk2:', f'lui t9, {H(data)}', f'sw ra, {L(data)}(t9)', f'jal {RESULTS:#x}', 'nop',
         f'lui t9, {H(data)}', f'lw ra, {L(data)}(t9)', 'addiu t0, zero, 2', 'bne v0, t0, s29',
         'lui t1, 0x8005', 'lw t2, 0x7420(t1)', 'lhu t4, -0x410(t1)', 'bnez t2, s29', 'andi t4, t4, 0x100',
         'beqz t4, s29', 'nop', 'addiu v0, zero, 1',
         's29:', 'jr ra', 'nop']
    c, l = asm(S, SK2)
    assert c[-1][0] < data
    return c, l


def try2_ops(sbc1):
    import struct
    c, l = try2_code()
    w = lambda a: struct.unpack_from('<I', sbc1, a - 0x8005AEA8)[0]
    assert w(SK2_SITE) == JL(RESULTS) and w(SK2_SITE2) == JL(RESULTS)
    return [['w', '/SBC1.BIN', a - 0x8005AEA8, w(a), x] for a, x in c + [(SK2_SITE, JL(l['sk2'])), (SK2_SITE2, JL(l['sk2']))]]
