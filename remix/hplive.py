# Half-pipe judges live (mod `hplive`, v26): during the run, the five judges' marks and the total are shown at the top
# right, drawn by the game's own score panel routines (the panel of the end of the run).
#
# HP.BIN: the score comes from accumulators of the run (D_8009AC48..D_8009AC6B), turned into five marks of 0..100 tenths
# by func_8006A81C (total) / func_8006A5C4 (panel): standard = AC5C / 20, rotation = (min(AC5E, 7000) + AC60) / 95,
# amplitude = AC62 / 8, landing = min(AC48 * 10, 100) - AC64, technical = min(sum / 4, 100) - 3 (AC68 + AC69 + AC6A + AC6B)
# (each one 0..100). The panel draws one line with func_80086E50 (OT, prim, line, mark, x, y) and the total with
# func_800871B8 (OT, prim, total, x + 16, y + 92); OT entry = *(*(D_8009BE4C) + 4) + 0xC, primitives at D_80058E0C.
# Hook: the main loop's per-frame call of func_800757EC (0x8005C2FC) -> hpj (dead function func_8006AFFC), which calls
# it, then draws.
import struct
from asm import asm

OVL = 0x8005AEA8
HOOK, HOOK_FN = 0x8005C2FC, 0x800757EC
CAVE, CAVE_END = 0x8006AFFC, 0x8006B3E0             # dead functions of HP.BIN (no call, jump or pointer to them)
LINE_FN, TOTAL_FN = 0x80086E50, 0x800871B8
FRAME, PRIMS = 0x8009BE4C, 0x80058E0C
OPT_FLAGS, OPT_BIT = 0x80057438, 2          # in-game options (mod options): bit set = live marks off
# v123 compact panel: labels at X (STANDARD, AMPLITUDE, LANDING, ROTATION, TECHNICAL, TOTAL; LW texels at most), the
# marks in small digits at X + LW + 4, lines every DY from Y (v26..v122: the game's own lines, 210 x 92 texels)
X, Y, DY, LW = 208, 28, 13, 68
BOX = (X - 4, Y - 4, LW + 4 + 32 + 8, 6 * DY + 6)      # translucent dark box behind (x, y, w, h)
LABELS = [(88, 48, 58), (128, 0, 64), (192, 0, 56), (0, 12, 64), (64, 12, 68), (208, 24, 40)]   # u, v, w on the sheet (320, 0)
DIGIT_FN = 0x800874A4                                 # hp_digit_sprt(ot, p, d, x, y, big): 8 x 12 digit, 10 = the comma
CLUT = (466 << 6) | (768 >> 4)                         # GetClut(768, 466), the panel's palette
DRAW_MODE = 0xE1000400 | (320 >> 6)                   # GetTPage(4 bits, 0, 320, 0), as func_80086A9C


def H(a): return (a + 0x8000) >> 16
def L(a): return a - (H(a) << 16)


def code(tab=0x8006B000):
    S = ['hpj:', 'addiu sp, sp, -0x48', 'sw ra, 0x44(sp)', 'sw s0, 0x30(sp)', 'sw s1, 0x34(sp)', 'sw s2, 0x38(sp)', 'sw s3, 0x3c(sp)',
         f'jal {HOOK_FN}', 'nop', 'sw v0, 0x40(sp)', 'lui t0, 0x8005', f'lbu t0, {OPT_FLAGS & 0xffff:#x}(t0)', 'nop', f'andi t0, t0, {OPT_BIT}', 'bnez t0, hpx', 'nop',
         f'lui s3, {H(0x8009AC48)}']
    # marks at 0x18.. 0x28(sp): standard, amplitude, landing, rotation, technical (as the panel's lines 0..4)
    S += [f'lh t0, {L(0x8009AC5C)}(s3)', 'lui at, 0x6666', 'ori at, at, 0x6667', 'mult t0, at', 'sra t1, t0, 31', 'mfhi t2', 'sra t2, t2, 3', 'subu t2, t2, t1']
    S += ['slti at, t2, 101', 'bnez at, hs0', 'nop', 'addiu t2, zero, 100', 'hs0:', 'sw t2, 0x18(sp)']
    S += [f'lh t0, {L(0x8009AC5E)}(s3)', 'nop', 'slti at, t0, 7001', 'bnez at, ha0', 'nop', 'addiu t0, zero, 7000', 'ha0:',
          f'lh t1, {L(0x8009AC60)}(s3)', 'nop', 'addu t0, t0, t1', 'lui at, 0xac76', 'ori at, at, 0x9185', 'mult t0, at', 'sra t1, t0, 31',
          'mfhi t2', 'addu t2, t2, t0', 'sra t2, t2, 6', 'subu t2, t2, t1', 'slti at, t2, 101', 'bnez at, ha1', 'nop', 'addiu t2, zero, 100',
          'ha1:', 'sw t2, 0x24(sp)']
    S += [f'lh t0, {L(0x8009AC62)}(s3)', 'nop', 'bgez t0, hr0', 'nop', 'addiu t0, t0, 7', 'hr0:', 'sra t2, t0, 3', 'slti at, t2, 101', 'bnez at, hr1',
          'nop', 'addiu t2, zero, 100', 'hr1:', 'sw t2, 0x1c(sp)']
    S += [f'lh t0, {L(0x8009AC48)}(s3)', 'nop', 'sll t1, t0, 2', 'addu t1, t1, t0', 'sll t1, t1, 1', 'slti at, t1, 101', 'bnez at, hl0', 'nop',
          'addiu t1, zero, 100', 'hl0:', f'lh t0, {L(0x8009AC64)}(s3)', 'nop', 'subu t1, t1, t0', 'bgez t1, hl1', 'nop', 'move t1, zero',
          'hl1:', 'sw t1, 0x20(sp)']
    S += ['lw t0, 0x18(sp)', 'lw t1, 0x1c(sp)', 'lw t2, 0x20(sp)', 'lw t3, 0x24(sp)', 'addu t0, t0, t1', 'addu t0, t0, t2', 'addu t0, t0, t3',
          'move t9, t0', 'bgez t0, ht0', 'nop', 'addiu t0, t0, 3', 'ht0:', 'sra t0, t0, 2', 'slti at, t0, 101', 'bnez at, ht1', 'nop', 'addiu t0, zero, 100',
          'ht1:', f'lbu t1, {L(0x8009AC68)}(s3)', f'lbu t2, {L(0x8009AC69)}(s3)', f'lbu t3, {L(0x8009AC6A)}(s3)', f'lbu t4, {L(0x8009AC6B)}(s3)',
          'addu t1, t1, t2', 'addu t1, t1, t3', 'addu t1, t1, t4', 'sll t2, t1, 1', 'addu t1, t1, t2', 'subu t0, t0, t1', 'bgez t0, ht2', 'nop',
          'move t0, zero', 'ht2:', 'sw t0, 0x28(sp)', 'addu t9, t9, t0', 'sw t9, 0x2c(sp)']     # v123: total (the four + technical)
    # v123: the compact panel (the owner: « il prend trop de place, faudrait pas que ce soit si gros ») : six lines of
    # the panel's own sheet drawn with `spr` (the game's sprt_add is inlined, not callable), STANDARD and TECHNICAL
    # cut to their first word, marks and total in the small digits (hp_digit_sprt) through `ten`, no PTS
    S += [f'lui t0, {H(FRAME)}', f'lw t0, {L(FRAME)}(t0)', 'nop', 'lw s1, 4(t0)', f'lui t0, {H(PRIMS)}', f'lw s2, {L(PRIMS)}(t0)', 'addiu s1, s1, 0xc',
          'move s0, zero', f'addiu s3, zero, {Y}',
          'hln:', 'sll t0, s0, 2', f'lui t1, {H(tab)}', 'addu t1, t1, t0', f'lw t0, {L(tab)}(t1)', 'nop', 'andi a1, t0, 0xffff', 'srl t1, t0, 16',
          'lui t2, 12', 'or a3, t2, t1', 'addiu t3, s3, -120', 'sll t3, t3, 16', f'ori a2, t3, {X - 160}', 'jal spr', 'move a0, s2',
          'sll t0, s0, 2', 'addu t0, t0, sp', 'lw a1, 0x18(t0)', 'move a0, v0', f'addiu a2, zero, {X + LW + 4}', 'jal ten', 'move a3, s3',
          'move s2, v0', f'addiu s3, s3, {DY}', 'addiu s0, s0, 1', 'slti at, s0, 6', 'bnez at, hln', 'nop', 'move v0, s2',
          # translucent dark box (TILE, half transparent with the panel's blending mode), drawn after the mode, before the text
          'move a0, v0', 'jal lnk', 'lui a1, 0x300',
          'lui t0, 0x6200', 'sw t0, 4(v0)', f'lui t0, {(BOX[1] - 120) & 0xffff:#x}', f'ori t0, t0, {(BOX[0] - 160) & 0xffff:#x}', 'sw t0, 8(v0)',
          f'lui t0, {BOX[3]:#x}', f'ori t0, t0, {BOX[2]:#x}', 'sw t0, 0xc(v0)', 'addiu v0, v0, 16',
          # texture page of the panel (4 bits, VRAM x 320, y 0), linked last = drawn first, as the panel does
          'lui t1, 0xe100', f'ori t1, t1, {DRAW_MODE & 0xffff:#x}', 'sw t1, 4(v0)', 'move a0, v0', 'jal lnk', 'lui a1, 0x100',
          'addiu v0, v0, 8',
          f'lui t0, {H(PRIMS)}', f'sw v0, {L(PRIMS)}(t0)',
          'hpx:', 'lw v0, 0x40(sp)', 'lw ra, 0x44(sp)', 'lw s0, 0x30(sp)', 'lw s1, 0x34(sp)', 'lw s2, 0x38(sp)', 'lw s3, 0x3c(sp)', 'jr ra', 'addiu sp, sp, 0x48']
    # spr(a0 packet, a1 = v << 8 | u, a2 = y << 16 | x (centred), a3 = h << 16 | w): SPRT of the panel's sheet (palette
    # (768, 466), white 128 as sprt_add), linked into the OT entry s1; returns the next packet
    S += ['spr:', 'lui t0, 0x6480', 'ori t0, t0, 0x8080', 'sw t0, 4(a0)', 'sw a2, 8(a0)', f'lui t0, {CLUT:#x}', 'or t0, t0, a1', 'sw t0, 12(a0)',
          'sw a3, 16(a0)', 'addiu v0, a0, 20', 'lui a1, 0x400',
          # lnk(a0 packet, a1 = its length << 24): links it at the head of the OT entry s1 (v0 kept)
          'lnk:', 'lw t0, 0(s1)', 'lui t2, 0xff', 'ori t2, t2, 0xffff', 'and t1, t0, t2', 'or t1, t1, a1', 'sw t1, 0(a0)', 'lui t3, 0xff00',
          'and t0, t0, t3', 'and t4, a0, t2', 'or t0, t0, t4', 'jr ra', 'sw t0, 0(s1)']
    # ten(a0 packet, a1 n in tenths, a2 x, a3 y, screen): "C" (if not 0), "D", ",", "U" in the small digits at x, x+8...
    S += ['ten:', 'addiu sp, sp, -0x40', 'sw ra, 0x3c(sp)', 'sw s4, 0x28(sp)', 'sw s5, 0x2c(sp)', 'sw s6, 0x30(sp)', 'move v0, a0',
          'move s5, a2', 'move s6, a3', 'addiu t0, zero, 10', 'div a1, t0', 'mflo t1', 'mfhi t2', 'sw t2, 0x24(sp)', 'sw t0, 0x20(sp)', 'div t1, t0',
          'mflo t4', 'mfhi t5', 'sw t5, 0x1c(sp)', 'sw t4, 0x18(sp)', 'sltiu s4, t4, 1',      # digits C D , U at 0x18..; C skipped when 0
          'tnl:', 'sll t0, s4, 2', 'addu t0, t0, sp', 'lw a2, 0x18(t0)', 'sll a3, s4, 3', 'addu a3, a3, s5', 'move a0, s1', 'move a1, v0',
          'sw s6, 0x10(sp)', f'jal {DIGIT_FN}', 'sw zero, 0x14(sp)', 'addiu s4, s4, 1', 'slti at, s4, 4', 'bnez at, tnl', 'nop',
          'lw ra, 0x3c(sp)', 'lw s4, 0x28(sp)', 'lw s5, 0x2c(sp)', 'lw s6, 0x30(sp)', 'jr ra', 'addiu sp, sp, 0x40', 'tabl:']
    c, l = asm(S, CAVE)
    if l['tabl'] != tab: return code(l['tabl'])          # the table's address, known after a first pass
    c += [(l['tabl'] + 4 * i, w << 16 | v << 8 | u) for i, (u, v, w) in enumerate(LABELS)]
    assert c[-1][0] < CAVE_END, hex(c[-1][0])
    return c, l


def ops(disc):
    hp = disc.read_file('/HP.BIN')
    w = lambda a: struct.unpack_from('<I', hp, a - OVL)[0]
    J = lambda t: (3 << 26) | ((t >> 2) & 0x3ffffff)
    assert w(HOOK) == J(HOOK_FN) and w(HOOK + 4) == 0x03C02021              # jal func_800757EC / addu a0, fp, zero
    c, l = code()
    P = [(a, x) for a, x in c] + [(HOOK, J(l['hpj']))]
    return [['w', '/HP.BIN', a - OVL, w(a), x] for a, x in P]
