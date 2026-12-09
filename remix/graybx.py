# Soucoupe de Gray en Boarder Cross (partie du mod `riders`, v126).
#
# Le problème (depuis que Gray est jouable en Compétition, mod `riders`) : en Boarder Cross (SBC2), le joueur Gray a
# le modèle de Free Style (GRAY.PMD) dont la texture est rangée dans la zone de la place 6 d'ENEMY1 (page 7 gauche,
# x 448..479, palettes 507 / 508 : remix.conv_model(…, 7, 14) et remix.enemy_variant('GRAY0.FBD')). Mais après
# ENEMY1, sbc2_upload_rider_tex (0x80066A38) envoie pour chaque adversaire (place 0..7 sauf celle du joueur) deux
# petites images (planche en y 192, tenue en y 224, 32 x 32 mots) en x = 384 + 32 (place - 4) et leurs palettes en
# (864 / 880, 494 + 2 c) avec c = place + 1 pour les places 4..6. Pour la place 6 : x 448, palettes ligne 508, soit
# exactement les lignes 192..255 de la texture de Gray et ses palettes (864 / 880, 508). Les 48 polygones de sa
# soucoupe (GRAY.PMD : v >= 192, palettes 864 / 880 de la ligne 494) y prenaient la planche et la tenue de
# l'adversaire 6 : taches orange, noires, blanches, traits bleus. (Snowman n'utilise pas les lignes >= 192.)
# Et l'adversaire de la place 6 a le modèle de la place 5 (remix.bundles : gray[6] = p0[5]), qui lit sa planche en
# x 416 / palettes 506 : la zone de la place 5, jamais remplie puisque c'est celle du joueur.
#
# Correctif : quand le joueur est Gray (g_rider 5), l'adversaire de la place 6 est envoyé à l'emplacement de la place 5
# (x 416, palettes 506). La texture de Gray reste entière et l'adversaire retrouve sa planche là où son modèle la lit.
#   0x80066A90 `addiu s7, zero, 0x20` -> `jal gx` (le délai `sw v0, 0x24(sp)` reste ; ra est déjà rangé sur la pile) ;
#   gx refait `addiu s7, zero, 0x20` puis a0 (place) 6 -> 5 si g_rider = 5. a0 ne sert ensuite qu'à x et c.
#   Code : fin de la fonction morte de SBC2 0x80072FBC..0x80073120 (le début est pris par remix/bosscpu.py, jusqu'à
#   0x800730A8).
import struct
from asm import asm

OVL = 0x8005AEA8
SITE, SITE_OLD = 0x80066A90, 0x24170020      # addiu s7, zero, 0x20
CAVE, CAVE_END = 0x800730F0, 0x80073120


def code():
    c, l = asm(['gx:', 'addiu s7, zero, 0x20', 'addiu at, zero, 6', 'bne a0, at, gx9', 'lui at, 0x8005',
                'lh at, 0x7408(at)', 'addiu v0, zero, 5', 'bne at, v0, gx9', 'nop', 'addiu a0, zero, 5',
                'gx9:', 'jr ra', 'nop'], CAVE)
    assert c[-1][0] < CAVE_END, hex(c[-1][0])
    return c


def mine(op):
    return op[0] == 'w' and op[1] == '/SBC2.BIN' and (CAVE <= op[2] + OVL < CAVE_END or op[2] + OVL == SITE)


def merge(O, ops):
    """ops du mod riders : retire les anciennes ops de ce correctif et ajoute les nouvelles (idempotent)"""
    d = O.read_file('/SBC2.BIN')
    w = lambda a: struct.unpack_from('<I', d, a - OVL)[0]
    assert w(SITE) == SITE_OLD and w(CAVE_END) == 0x27BDFFE0 and w(CAVE_END - 8) == 0x03E00008
    ops =[op for op in ops if not mine(op)]
    ops += [['w', '/SBC2.BIN', a - OVL, w(a), x] for a, x in code()]
    ops.append(['w', '/SBC2.BIN', SITE - OVL, SITE_OLD, (3 << 26) | ((CAVE >> 2) & 0x3FFFFFF)])
    return ops
