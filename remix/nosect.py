# No section times (mod `nosect`, v107; the owner: « un mod où on enlève les sect 1 2 et 3 ... c'est trop arcade ...
# on met juste le chrono de base »): the race HUD keeps TIME (and TOTAL TRICK, the RECORD's TOTAL and TRICK) but no
# longer shows the three section lines (SECT1 / SECT2 / SECT3 and their times, left) nor the record of the current
# section (SECTn and its time, the RECORD panel's second line, right).
#
# The game (FREE, decompiled in port/src/game: free_drawRaceHud 0x8006CF34, free_hud_draw_panel 0x80076DDC,
# free_hud_draw_kind 0x80077074, free_hud_records 0x80078ED0), the same code in SBC1 (Competition, 1st stage), VS and
# COMB (two players: COMB has the race HUD twice):
#   - the HUD panel (kind 0, the race) adds the sprites 9 (TIME), 5, 6, 7 (SECT1, SECT2, SECT3: 24 x 8 at x -152,
#     y -87 / -78 / -69) and 10 (TOTAL TRICK), each with its DR_MODE: two `jal` per sprite (FREE_ADD_SPRT 0x80095148,
#     FREE_ADD_MODE 0x800951CC; a1 = the template + 20 i, the mode + 12 i);
#   - drawRaceHud's loop over the 3 sections: the time of a section passed (`jal` HUD_TIME_SMALL, text M'SS"mmm) or
#     the empty one (`jal` HUD_DRAW_TEXT, -'--"---);
#   - the RECORD panel: the label of the current section, a copy of sprite 5 / 6 / 7 put at (60, -90) (two `jal`),
#     and hud_records' second time (y + 9, `jal` 0x80078944 ... draw_time_text).
# The mod: these `jal` become `nop` (11 words in FREE, SBC1 and VS; 13 in COMB, whose loop is there twice); their delay
# slots (argument moves, the label's y) are harmless alone. Words only, each original word checked.
import struct

OVL = 0x8005AEA8
NOP = 0
# per file: the panel's first `jal` (sprite 5; then mode 5, sprite 6, mode 6, sprite 7, mode 7 every 0x14 bytes),
# the section loop's two `jal` (once or twice), the RECORD label's two `jal`, the RECORD's second time
SITES = {
    '/FREE.BIN': dict(panel=0x80076E40, loops=[0x8006D148], kind=0x80077150, rec=0x80078F44),
    '/SBC1.BIN': dict(panel=0x80075DF0, loops=[0x8006C04C], kind=0x80076100, rec=0x80077EF4),
    '/VS.BIN':   dict(panel=0x80076338, loops=[0x8006C700], kind=0x80076648, rec=0x8007843C),
    '/COMB.BIN': dict(panel=0x800767B8, loops=[0x8006C3D0, 0x8006C5C0], kind=0x80076AC8, rec=0x800788BC),
}


def jal_target(w): return 0x80000000 | ((w & 0x3FFFFFF) << 2) if w >> 26 == 3 else None


def sites(f, s):
    """[(address, what)] of the `jal` to clear in file f"""
    out = [(s['panel'] + 0x14 * i, 'panel') for i in range(6)]
    for lp in s['loops']: out += [(lp, 'loop time'), (lp + 0x2C, 'loop empty')]
    out += [(s['kind'], 'record label'), (s['kind'] + 0x20, 'record label mode'), (s['rec'], 'record time')]
    return out


def ops(disc):
    out = []
    for f, s in SITES.items():
        b = disc.read_file(f)
        w = lambda a: struct.unpack_from('<I', b, a - OVL)[0]
        L = sites(f, s)
        tg = [jal_target(w(a)) for a, _ in L]
        assert None not in tg, (f, [hex(a) for (a, _), t in zip(L, tg) if t is None])
        sprt, mode = tg[0], tg[1]          # the overlay's add-sprite / add-mode (FREE: 0x80095148 / 0x800951CC)
        assert tg[:6] == [sprt, mode] * 3 and tg[-3:-1] == [sprt, mode], (f, [hex(t) for t in tg])
        out += [['w', f, a - OVL, w(a), NOP] for a, _ in L]
    return out
