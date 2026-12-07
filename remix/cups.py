# The record cups of the COURSE screen (fix `cups`, v111: applied with any mod, as `brand` / `bear`; no line on the site).
#
# The game: on the COURSE screen (MAIN_SEL, mode Free Style and the others with records), the panel BEST on the
# right shows TIME, TRICK and TOTAL (labels in the panel's picture, main_sel_record_pieces: x 208..312 on the
# screen) and, for each record the player holds (bit `item` of 0x80057448 / 0x8005744A / 0x8005744C), a small gold
# cup: main_sel_item_records (MAIN_SEL 0x80067678) calls main_sel_record_mark (0x800694B4, ots, p, y) at y + 111,
# y + 128, y + 146 (calls 0x80067BB8, 0x80067C70, 0x80067D28; nothing else calls it). That function fills one
# POLY_FT4 (tpage 320,0, CLUT 800,464, u 80..96, v 224..240) with x0 = x2 = 40 and x1 = x3 = 56, i.e. screen
# x 200..215 (drawing offset +160): the cup covers the first 7 pixels of the labels, whose ink starts at x = 209
# (TIME, TRICK, TOTAL). A bug of the original game (PAL and US). The owner: « c'est une erreur du jeu d'origine, il
# faut pouvoir voir le texte ».
# The fix (MAIN_SEL.BIN, 2 words, old words checked; no code cave): the two immediates become 30 and 46, the cup is
# drawn at x 190..205, same rows: 3 free pixels before the labels, and 3 or more after the course arrow on its left
# (its ink goes up to x = 187 at the TRICK / TOTAL rows, over all its animation frames). Nothing else is drawn there.
#   0x800695A0  addiu a2, zero, 40 -> 30      (stored by sh a2, 8(a0) / sh a2, 24(a0): x0, x2)
#   0x800695EC  addiu v1, zero, 56 -> 46      (stored by sh v1, 16(a0) / sh v1, 32(a0): x1, x3)
# Native port: same result in 4:3 and in its 16:9 (the screen is recomposed around the 4:3 picture: only the cups
# move). US disc (not ported, as `bear`): the same function, MAIN_SEL.BIN offset 0xE700 (0x80069268, 0x800692B4).
import struct

OVL = 0x8005AEA8
FILE = '/MAIN_SEL.BIN'
MARK = 0x800694B4                       # main_sel_record_mark(ots, p, y)
X0 = 0x800695A0                         # addiu a2, zero, 40
X1 = 0x800695EC                         # addiu v1, zero, 56
SHIFT = 10                              # pixels to the left


def ops(disc):
    b = disc.read_file(FILE)
    w = lambda a: struct.unpack_from('<I', b, a - OVL)[0]
    assert w(MARK) == 0x27BDFFD8, FILE                                               # addiu sp, sp, -40
    assert w(X0) == 0x24060028 and w(X1) == 0x24030038, (hex(w(X0)), hex(w(X1)))
    assert w(0x80069614) == 0xA4860008 and w(0x80069618) == 0xA4860018, FILE       # sh a2, 8(a0) / sh a2, 24(a0)
    assert w(0x800695FC) == 0xA4830010 and w(0x80069600) == 0xA4830020, FILE       # sh v1, 16(a0) / sh v1, 32(a0)
    return [['w', FILE, X0 - OVL, w(X0), w(X0) - SHIFT],
            ['w', FILE, X1 - OVL, w(X1), w(X1) - SHIFT]]
