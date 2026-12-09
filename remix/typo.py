# The Half-pipe judges' label "STANDARD MANEOUVRES" (fix `typo`, v123: applied with any mod, as `bear` / `cups`; no
# line on the site). A typo of the original game (the panel's picture): the owner « y'a une typo c'est MANOEUVRES non ? ».
#
# The picture: /DATA/EFFECT/EFCT_HP.FBD, 4 bits, 384 bytes a row (VRAM page (320, 0)); the label is at u 88..224,
# v 48..60, i.e. the file offset 0x6240 for (u 88, v 48). Letters (columns from u 88, background index 15, one free
# column between letters): ... M 60-67, A 68-75, N 76-83, E 84-88, O 90-95, U 97-103 ...
# The fix: one 'px4' op (texels of the player's disc, moved): columns 84..96 cleared to 15, then O (6 wide) at 84 and
# E (5 wide) at 91: "MANOEUVRES", the same width, the U unmoved. The panel draws the label as one sprite: no code.
# Native port: its redrawn texts (hd2d) say MANOEUVRES for both pictures (original and fixed).
# US disc (not ported, as `bear`): the label is not checked there.
HDR, W = 0x6240, 192                      # (u 88, v 48) of the picture in the file; halfwords a row
E, O, Y0, H = (84, 5), (90, 6), 0, 12      # (first column, width) from u 88
OP = ['px4', '/DATA/EFFECT/EFCT_HP.FBD', HDR, W, [84, 0, 13, 12, 15], 15, [[O[0], 0, O[1], H, 84, 0], [E[0], 0, E[1], H, 91, 0]]]


def ops(O_):
    d = O_.read_file('/DATA/EFFECT/EFCT_HP.FBD')
    px = lambda x, y: (d[HDR + y * W * 2 + x // 2] >> (4 * (x & 1))) & 15
    # the free columns around E and O on every row, ink in each letter: the picture is the one described above
    for x in (83, 89, 96): assert all(px(x, y) == 15 for y in range(H)), 'EFCT_HP.FBD : colonne %d' % x
    for x0, w in (E, O): assert all(any(px(x, y) != 15 for y in range(H)) for x in range(x0, x0 + w)), 'EFCT_HP.FBD : lettre en %d' % x0
    return [OP]
