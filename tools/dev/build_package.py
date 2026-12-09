# Rebuild remix/cb2remix_mods.json.gz: re-runs every module's ops() / merge() on top of the stored package.
# Run it after ANY change in remix/*.py. usage: CB2_CHD=/path/pal.chd python3 tools/dev/build_package.py
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'tools')); sys.path.insert(0, os.path.join(ROOT, 'remix'))
CHD = os.environ.get('CB2_CHD', '/home/user/work/cb2/pal.chd')          # the player's original PAL disc (never in the repo)
import cb2disc, modular, crew, rear
O = cb2disc.Disc(CHD)
P = os.path.join(ROOT, 'remix', 'cb2remix_mods.json.gz')
pkg = modular.load(P)
import boardmax; print('maxfix', boardmax.fix_label_y(pkg['ops']['max']))
print('maxdown', boardmax.fix_down(pkg['ops']['max']))
# v81: no rider MAX in the Big Air Master (TM.BIN; OMT.BIN is the Big Air contest: its hook back)
_omt = ['w', '/OMT.BIN', 0x80063c58 - 0x8005AEA8, 0x00431021, 0x0C00A576]
if not any(op[0] == 'w' and op[1] == '/OMT.BIN' and op[2] == _omt[2] for op in pkg['ops']['max']): pkg['ops']['max'].append(_omt); print('max OMT rétabli')
_n = len(pkg['ops']['max']); pkg['ops']['max'] = [op for op in pkg['ops']['max'] if not (op[0] == 'w' and op[1] == '/TM.BIN' and op[2] == 0x80063c38 - 0x8005AEA8)]
print('max sans TM', _n - len(pkg['ops']['max']))
import maxanim; pkg['ops']['max'] = maxanim.merge(O, pkg['ops']['max']); print('maxanim ok')
import bamstop; pkg['ops']['bam'] = bamstop.merge(O, pkg['ops']['bam']); print('bamstop ok')
import bamlive; pkg['ops']['bam'] = bamlive.merge(O, pkg['ops']['bam']); print('bamlive ok')
import bamjump; pkg['ops']['bam'] = bamjump.merge(O, pkg['ops']['bam']); print('bamjump ok')
import maxlabel; pkg['ops']['max'] = maxlabel.merge(O, pkg['ops']['max']); print('maxlabel ok')
print('maxgray', boardmax.fix_gray(pkg['ops']['max'], O.read_file('/SCES_009.92')))   # v125: MAX row 12 / 13 for Gray / Snowman
import skipq
pkg['ops']['skipq'] = [op for op in pkg['ops']['skipq'] if not (op[0] == 'w' and ((op[1] == '/SCES_009.92' and skipq.SK <= op[2] + 0x8000F800 < skipq.SK_END) or (op[1] == '/SBC1.BIN' and op[2] + 0x8005AEA8 == skipq.HOOK)))] + skipq.skip_ops(O.read_file('/SCES_009.92'), O.read_file('/SBC1.BIN'))   # v98
pkg['ops']['skipq'] = [op for op in pkg['ops']['skipq'] if not (op[0]=='w' and op[2]+0x8000F800 in skipq.SELECT_SITES)] + skipq.select_ops(O.read_file('/SCES_009.92'))
pkg['ops']['skipq'] = [op for op in pkg['ops']['skipq'] if not (op[0] == 'w' and (skipq.TX <= op[2] + 0x8000F800 < skipq.TX_END or op[2] + 0x8000F800 == skipq.TX_SITE))] + skipq.text_ops(O.read_file('/SCES_009.92'))
pkg['ops']['skipq'] = [op for op in pkg['ops']['skipq'] if not (op[0] == 'w' and op[1] == '/SBC1.BIN' and (skipq.SK2 <= op[2] + 0x8005AEA8 < skipq.SK2_END or op[2] + 0x8005AEA8 in [skipq.SK2_SITE, skipq.SK2_SITE2]))] + skipq.try2_ops(O.read_file('/SBC1.BIN')); print('skipq', len(pkg['ops']['skipq']))
import snowtod; pkg['ops']['riders'] = snowtod.merge(O, pkg['ops']['riders']); print('snow', sum(1 for op in pkg['ops']['riders'] if op[0]=='sec'))
import voices; pkg['ops']['riders'] = voices.merge(O, pkg['ops']['riders']); print('voices', sum(1 for op in pkg['ops']['riders'] if op[0]=='sec'))
import endvoice; pkg['ops']['riders'] = endvoice.merge(O, pkg['ops']['riders']); print('endvoice', sum(1 for op in pkg['ops']['riders'] if op[0]=='sec'))
import bosscpu; pkg['ops']['riders'] = bosscpu.merge(O, pkg['ops']['riders']); pkg['ops']['air'] = bosscpu.air_merge(pkg['ops']['air']); print('bosscpu', len(pkg['ops']['riders']), len(pkg['ops']['air']))   # vNN (boss)
c = crew.ops(O); print('crew ops', len(c))
import bossout; pkg['ops']['riders'] = bossout.tex_merge(O, pkg['ops']['riders']); print('tex ok')
import graybx; pkg['ops']['riders'] = graybx.merge(O, pkg['ops']['riders']); print('graybx', len(pkg['ops']['riders']))   # v126: Gray's saucer in the Boarder Cross
import endpodium; pkg['ops']['riders'] = endpodium.merge(O, pkg['ops']['riders']); print('endpodium', len(pkg['ops']['riders']))   # v129: Gray / Snowman on the ending podium
pkg['ops']['crew'] = c
pkg['ops']['rear'] = rear.ops(O)
import news; pkg['ops']['news'] = news.ops(O); print('news', len(pkg['ops']['news']))
import hplive; pkg['ops']['hplive'] = hplive.ops(O); print('hplive', len(pkg['ops']['hplive']))
import struct
for op in pkg['ops']['progress']:
    if op[0] == 'append':
        bb = bytearray.fromhex(op[2]); i = bb.find(struct.pack('<I', 0x36D62000))
        if i >= 0: struct.pack_into('<I', bb, i, 0x36D64000); op[2] = bb.hex(); print('progress buffer moved')
import progress as _pgb   # v128: the page's code / texts rebuilt (HARD+MIRROR line)
for op in pkg['ops']['progress']:
    if op[0] == 'append' and op[1] == '/MODE_SEL.BIN': op[2] = _pgb.block()[1].hex(); print('progress', len(op[2]) // 2)
import wearprev   # v79: the hidden outfits' preview buffers moved off the switches' block
for op in pkg['ops']['outfits']:
    if op[0] == 'append' and op[1] == '/MAIN_SEL.BIN':
        _old = bytes.fromhex(op[2]); _wb, _ = wearprev.block(); assert len(_old) == 2 + len(_wb); op[2] = (_old[:2] + _wb).hex(); print('wearprev', hex(wearprev.BUF[0]))
import radar; pkg['ops']['radar'] = radar.ops(O, crew.ALIASV, crew.BASEV, crew.MODESV, crew.FBD, crew.ICON_X, crew.ICON_Y, crew.ICON_CLUT_X, crew.ICON_CLUT_Y, [crew.face_op(), crew.icons_op()]); print('radar', len(pkg['ops']['radar']))
import speedo; pkg['ops']['speedo'] = speedo.ops(O); print('speedo', len(pkg['ops']['speedo']))
import camview; pkg['ops']['camview'] = camview.ops(O); print('camview', len(pkg['ops']['camview']))
import ridersel; pkg['ops']['ridersel'] = ridersel.ops(O); print('ridersel', len(pkg['ops']['ridersel']))
import boardlist; pkg['ops']['boardlist'] = boardlist.ops(O); print('boardlist', len(pkg['ops']['boardlist']))
import touches; pkg['ops']['touches'] = touches.ops(O); print('touches', len(pkg['ops']['touches']))
pkg['ops']['hardmirror'] = [op for op in pkg['ops']['hardmirror'] if op[0] != 'px4'] + touches.tv_hint_ops(O); print('hardmirror (bulles de la télé, v98)', len(pkg['ops']['hardmirror']))
import hmlabel; pkg['ops']['hardmirror'] = hmlabel.merge(O, pkg['ops']['hardmirror']); print('hardmirror (étiquette BOARDER, son de la manip, v112)', len(pkg['ops']['hardmirror']), 'son', hmlabel.HM_SOUND)
import hmhub; pkg['ops']['hardmirror'] = hmhub.merge(O, pkg['ops']['hardmirror']); print('hardmirror (étiquette du hub de la Compétition)', len(pkg['ops']['hardmirror']))
import hmorder; pkg['ops']['hardmirror'] = hmorder.merge(O, pkg['ops']['hardmirror']); pkg['ops']['unlock'] = hmorder.unlock_merge(O, pkg['ops']['unlock']); print('hardmirror (ordre des déblocages, v128)', len(pkg['ops']['hardmirror']))
import tricknames; pkg['ops']['tricknames'] = tricknames.ops(O); print('tricknames', len(pkg['ops']['tricknames']))
import nosect; pkg['ops']['nosect'] = nosect.ops(O); print('nosect', len(pkg['ops']['nosect']))
import retry; pkg['ops']['retry'] = retry.ops(O); print('retry', len(pkg['ops']['retry']))
import saves; pkg['ops']['saves'] = saves.ops(O); print('saves', len(pkg['ops']['saves']))
import bearsecret; pkg['ops'][modular.BEAR] = bearsecret.ops(O) + bosscpu.load_ops(O); print('bear', len(pkg['ops'][modular.BEAR]))   # v109: with any mod ; v132 : + la lecture de l'alias de la sauvegarde de Compétition (remix/bosscpu.py)
import cups; pkg['ops'][modular.CUPS] = cups.ops(O); print('cups', len(pkg['ops'][modular.CUPS]))   # v111: with any mod
import typo; pkg['ops'][modular.TYPO] = typo.ops(O); print('typo', len(pkg['ops'][modular.TYPO]))   # v123: with any mod
import cris; pkg['ops'][modular.CRIS] = cris.ops(O); print('cris', len(pkg['ops'][modular.CRIS]))   # v124: with any mod
import options; pkg['ops']['options'] = options.ops(O, pkg); print('options', len(pkg['ops']['options']))
import titlesign; pkg['ops']['sign'], pkg['ops']['sign_r'] = titlesign.ops(O, pkg); print('sign', len(pkg['ops']['sign']), len(pkg['ops']['sign_r']))
pkg['features'] = [{'id': f, 'fr': a, 'en': b, 'dfr': cc, 'den': d} for f, a, b, cc, d in modular.FEATURES]
print('retry : mots à lui seul', retry.check(pkg))
print('saves : mots à lui seul', saves.check(pkg))
modular.save(pkg, P); print(len(pkg['ops']['rear']))
