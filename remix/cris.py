# Gray's and Snowman's cries in the Competition's 1st stage (fix `cris`, v124: applied with any mod, as `typo`; no line
# on the site). A bug of the original game: the owner « gray fait aucun son en l'air quand je fais des figures en
# championnat (alors qu'en freestyle si) ».
#
# The rider's voice (voice 16) is said by each race overlay's say(n, kind), kind = the rider's voice set (rider data +3:
# 5 Gray, 6 Snowman). Their sound banks have only two cries where the other riders have a dozen clips (the rest are
# silences), so FREE, BP, HP, OMT, TM and COMB send any clip to one of the two (FREE 0x8006AE40: n 29..33 -> 26,
# otherwise 27; HP 49..53 -> 47 / 48...). SBC1's say (0x800692C8) has no such test: in the 1st stage Gray's and
# Snowman's clips 35..45 (trick cries 37..41, crash cries...) are the silences of their banks SBC1ST5 / SBC1ST6
# (sound sets 33 / 34: cries at 33 and 34, the layout of SBC1ST0, see remix/sndsets.json). SBC2 (Boarder Cross) has
# the same two functions (0x8006AF74, 0x8006AFB8); without the mod `riders` Gray and Snowman speak there with Jin's /
# Yaggi's bank (all clips); with it, with a bank of their own built from SBC1ST5 / SBC1ST6 (remix/voices.py: their two
# cries at 34 and 35, every other clip a silence): the owner, v125 « Gray fait toujours aucun bruit pendant les
# figures » (in the Boarder Cross). So the same fix there, as part of `riders` (voices.merge): n 39..43 -> 34,
# otherwise 35.
#
# The fix (words only, in the two voice functions of SBC1, 27 words): play_voice (0x80069284, voice 17, returns -1)
# rewritten in 10 words, its 7 freed words used by say, which keeps its address (all its callers pass the voice set in
# a1): kind 5 or 6 -> n 37..41 becomes 33 (first cry), any other clip 34 (second cry), as FREE.
# Native port: the readable functions are checked against the original code (checksum): with the fixed disc the
# port runs the disc's code. US disc (not ported, as `bear`): not checked there.
import struct
from asm import asm

OVL = 0x8005AEA8
CMDQ = 0x80016AB0                                         # cmdq_add_bank1(voice bits, n)
# file, play_voice, say, the next function, trick cries (FREE 29..33 + 8 / + 10), the two cries of the bank
SITES = {'SBC1': ('/SBC1.BIN', 0x80069284, 0x800692C8, 0x800692F0, 37, 41, 33, 34),     # SBC1ST5 / SBC1ST6
         'SBC2': ('/SBC2.BIN', 0x8006AF74, 0x8006AFB8, 0x8006AFE0, 39, 43, 34, 35)}     # their banks of voices.py
OLD = [0x27BDFFE8, 0x00802821, 0xAFB00010, 0x2410FFFF, 0x2402FFFF, 0x16020005, 0xAFBF0014, 0x04A00004, 0x02001021,
       0x0C005AAC, 0x3C040002, 0x02001021, 0x8FBF0014, 0x8FB00010, 0x27BD0018, 0x03E00008, 0x00000000,
       0x27BDFFE8, 0x00802821, 0x04A00003, 0xAFBF0010, 0x0C005AAC, 0x3C040001, 0x8FBF0010, 0x27BD0018, 0x03E00008,
       0x00000000]


def code(site='SBC1'):
    FILE, PLAY, SAY, END, FIRST, LAST, CRY1, CRY2 = SITES[site]
    src = ['play:',                                       # play_voice(n): voice 17, returns -1
           'addiu sp, sp, -24', 'sw ra, 16(sp)', 'bltz a0, pr', 'move a1, a0', 'jal %d' % CMDQ, 'lui a0, 2',
           'pr:', 'lw ra, 16(sp)', 'addiu sp, sp, 24', 'jr ra', 'addiu v0, zero, -1',
           'ret:', 'jr ra', 'nop',
           'cry:', 'lui a0, 1', 'addiu a1, zero, %d' % CRY2, 'j %d' % CMDQ, 'subu a1, a1, t1',
           'nop',
           'say:',                                        # say(n, kind): voice 16
           'addiu t0, a1, -5', 'sltiu t0, t0, 2', 'bltz a0, ret', 'move a1, a0', 'beqz t0, go', 'addiu t1, a0, -%d' % FIRST,
           'j cry', 'sltiu t1, t1, %d' % (LAST - FIRST + 1),
           'go:', 'j %d' % CMDQ, 'lui a0, 1']
    out, lab = asm(src, PLAY)
    assert lab['say'] == SAY and out[-1][0] + 4 == END and CRY2 - 1 == CRY1, (hex(lab['say']), hex(out[-1][0]))
    return [w for _, w in out]


def ops(disc, site='SBC1'):
    """SBC1: the fix `cris` (with any mod); SBC2: added to `riders` by voices.merge"""
    FILE, PLAY = SITES[site][:2]
    b = disc.read_file(FILE)
    old = list(struct.unpack_from('<27I', b, PLAY - OVL))
    assert old == OLD, FILE + ' : fonctions des voix'
    return [['w', FILE, PLAY + 4 * i - OVL, o, n] for i, (o, n) in enumerate(zip(old, code(site))) if o != n]


if __name__ == '__main__':
    import sys, os
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools'))
    import cb2disc
    for op in ops(cb2disc.Disc(sys.argv[1])) + ops(cb2disc.Disc(sys.argv[1]), 'SBC2'): print(op[0], op[1], hex(op[2] + OVL), '%08X -> %08X' % (op[3], op[4]))
