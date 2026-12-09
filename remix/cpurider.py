# CPU-only riders (Jicchi, Nick, Kelly) as player riders: their competition model (low detail, PLAYER0.DAT slot) and
# texture (ENEMY1 / ENEMY2 column) converted to the free-ride player layout (texture page 9 left half, CLUT rows
# 493/494, file like FR/FBD/FRM1_00.FBD). Everything is computed from the player's own disc files.
import struct
from bundle import parse
from pmd import scan

# slot in the competition roster (YAGGI JIN CINDY IRIN JICCHI NICK KELLY BOSS): page, u offset, CLUT row (first of 2)
CPU = {'JICCHI': (4, 6, 0, 503), 'NICK': (5, 6, 128, 505), 'KELLY': (6, 7, 0, 507)}


def model(player0, name):
    """PMD of the CPU rider, texture refs moved to the player's (page 9, u 0..127, CLUT 493/494)"""
    slot, page, du, row = CPU[name]
    b = parse(player0)[slot]; W, pr = scan(b); W = list(W); n = 0
    for i, cmd, uvs, clut, tp in pr:
        if (tp & 0xf) != page or (clut >> 6) not in (row, row + 1): continue
        W[uvs[0]] = (W[uvs[0]] & 0xffff) | (((clut - ((row - 493) << 6)) & 0xffff) << 16)
        W[uvs[1]] = (W[uvs[1]] & 0xffff) | (((tp & ~0xf) | 9) << 16)
        if du:
            for k in uvs: W[k] = (W[k] & ~0xff) | (((W[k] & 0xff) - du) & 0xff)
        n += 1
    assert n > 400, (name, n)
    # v122 (crewboard): the board. The CPU model paints it in the rider's texture (two 4-bit faces of 128 x 32:
    # v 192..223 top, palette 22 = 864,494; v 224..255 bottom, palette 23 = 880,494), so the board the player chose
    # (shown on the hub) never appeared in races. Every race uploads the chosen board as an 8-bit image at 512,0
    # (rows 0-31 top, 32-63 bottom, nose on the left), palette 768,495, where the player models' board polygons
    # (FR/1P FRM1.PMD..., object 3) point: those polygons are turned to it (texpage page 8 in 8 bits, semi-
    # transparency kept, palette 768,495, v - 192, u unchanged: the same coordinates as Yaggi's model, polygon by
    # polygon). Player 2's copy follows (vs2p.to_p2: page 8 with v < 64 -> v + 64, palettes 7 rows lower: 512,64 and
    # 768,502, where the race puts player 2's board). Jicchi 15 polygons (+ the 3 small triangles of the bindings'
    # sides, on the bottom face), Nick and Kelly 12, each in both copies of its packet.
    nb = 0
    for i, cmd, uvs, clut, tp in pr:
        clut = W[uvs[0]] >> 16; tp = (W[uvs[1]] >> 16) & 0xffff
        if (tp & 0x19f) != 9 or clut >> 6 != 494 or (clut & 63) * 16 not in (864, 880): continue
        if min((W[k] >> 8) & 0xff for k in uvs) < 192: continue
        W[uvs[0]] = (W[uvs[0]] & 0xffff) | ((495 << 6 | 768 >> 4) << 16)
        W[uvs[1]] = (W[uvs[1]] & 0xffff) | (((tp & ~0x19f) | 0x88) << 16)
        for k in uvs: W[k] = (W[k] & ~0xff00) | ((((W[k] >> 8) & 0xff) - 192) << 8)
        nb += 1
    assert nb >= 24, (name, nb)
    return struct.pack('<%dI' % len(W), *W)


def texture(enemy1, enemy2, header_fbd, name):
    """player texture file (same layout as FR/FBD/FRM1_00.FBD): 20-byte header, 2 CLUT rows, 32 x 256 halfwords"""
    slot, page, du, row = CPU[name]
    out = bytearray(header_fbd[:20])
    c0 = 20 + (row - 493) * 512; out += enemy1[c0:c0 + 1024]
    if page == 6: src, w, x0 = enemy2, 64, du // 4            # ENEMY2: 64 halfwords wide (VRAM x 384..447)
    else: src, w, x0 = enemy1[16 * 512:], 192, du // 4         # ENEMY1 image after its 16 CLUT rows (x 448..639)
    for y in range(256):
        o = 20 + (y * w + x0) * 2; out += src[o:o + 64]
    assert len(out) == len(header_fbd), (len(out), len(header_fbd))
    return bytes(out)
