# Gray et Snowman sur le podium de fin de la Compétition (partie du mod `riders`, v129).
#
# Le problème : à la fin de la Compétition, SBC2 (0x8005B0B8) appelle func_8001C490 (exe) avec la liste du podium
# (0x8009BBEC, s16[3] : la place de course des trois premiers). Pour chaque marche, le numéro de fichier vient de la table
# 0x80010C94 (4 rangées de 8 s16, copiées sur la pile) : rangée 0 = modèle principal par g_rider, rangées 1..3 = marches
# 1..3 par place de course. Places 4..7 : 0x80 ED_CHR51 (Jicchi), 0x83 ED_CHR61 (Nick), 0x86 ED_CHR71 (Kelly), 0x89
# ED_CHR41 (Boss en noir). Gray (place 5) et Snowman (place 6) prenaient donc le modèle de fin de Nick et de Kelly :
# le jeu n'en a pas pour eux.
#
# Correctif : leurs modèles de fin sont fabriqués par le patcheur depuis le disque du joueur (op `endmdl`,
# modular.end_podium) : l'archive CHR de Nick (Gray) ou de Kelly (Snowman) pour la même marche, dont le TMD (16 parties :
# 0 trophée, 1 tête, 2 buste, 3 hanches, 4..6 / 7..9 bras, avant-bras, main, 10..12 / 13..15 cuisse, tibia, pied, en
# position debout, y vers le bas, face vers +z) garde le trophée et reçoit la géométrie de course (GRAY.PMD /
# SNOW.PMD, regard vers -x pour les humains et Gray, vers -z pour Snowman) ; les animations (TOD, entrées 1..4)
# restent celles de Nick / Kelly.
#   Gray : ses 12 objets sont ceux des humains (mêmes animations en course). Pour chaque partie de fin, la
#     transformation qui pose l'objet d'un humain (FRM1.PMD) sur la partie de Nick (demi-tour, échelle du corps, puis
#     par partie : centre, et pour les membres axe et longueur) est appliquée à l'objet de Gray. Les bottes (objet 3,
#     palette BOOT) vont aux pieds selon leur côté ; la soucoupe n'est pas reprise (le podium n'a pas de planches) ;
#     les mains sont dans les avant-bras.
#   Snowman : ses 7 objets (boules, rubans, bras en bâtons, petite planche) n'ont pas d'articulations humaines : tout
#     va, d'un bloc, aux hanches de Kelly (demi-tour, même échelle que les humains, le bas sur le sol, la boule du corps
#     sous les hanches). Il suit la marche et la montée sur le podium ; le trophée reste près de son bras.
#   Primitives : triangles éclairés lissés (TMD 0x34), normales calculées par le patcheur ; texture 4 bits dans la
#   mémoire vidéo de la fin : ENDING.FBD x 384..447, y 256..511 (jamais lue de toute la fin : relevé sur 29 images du
#   podium au générique dans le portage), Gray en x 384 (u 0..127), Snowman en x 416 (u 128..255), page 0x16 ; leurs
#   palettes (GRAY0.FBD / SNOW0.FBD, 2 lignes) en x 768, lignes 492/493 et 494/495 (inutilisées). Copiées du disque
#   (fcopy) : la tenue 0, la seule en Compétition.
#   Disque : les 6 archives avant la voix de fin (remix/endvoice.py) à la fin du générique STAFFE.STR, raccourci
#   d'autant. Leurs entrées de fichier (MSF + taille, 8 octets) dans deux fonctions mortes de l'exe (0x8003C178 Gray,
#   0x8001ED20 Snowman, retirées de crew.CAVES) : numéros (adresse - 0x800583E8) / 8, négatifs mais dans un s16.
#   SBC2 : 0x8005B0B8 `jal endsw` (remix/bosscpu.py) -> `jal endg` (fin de la fonction morte de retry, 0x80077E60) :
#   colonnes 5 et 6 des rangées 1..3 de la table = Gray / Snowman si c'est le joueur, sinon Nick / Kelly (la table
#   est dans l'exe : réécrite à chaque fin), puis `j endsw`.
import struct
import numpy as np
from asm import asm
from iso import msf_bcd

OVL, EXE_BASE = 0x8005AEA8, 0x8000F800
FILE_TABLE = 0x800583E8
G_RIDER = 0x80057408
TABLE = 0x80010C94                       # rangées de 8 numéros de fichiers (s16)
SITE = 0x8005B0B8                        # SBC2 : jal endsw (bosscpu) / jal 0x8001C490 (jeu)
CAVE, CAVE_END = 0x80077E60, 0x80077ED0  # SBC2 : fin de la fonction morte de retry (retry.py s'arrête avant)
PMD_HUMAN = '/DATA/CHR/FR/1P/FRM1.PMD'
TSB = 0x16                               # page 4 bits x 384, y 256
BOOT = 0x7BB1                            # palette des bottes (objet 3 des humains et de Gray)
# rider : place de course (colonne), fichiers du jeu de la même place (marches 1..3), modèle de course, texture,
# x de la texture dans ENDING.FBD, lignes de ses palettes, décalage de ligne des palettes, décalage de u, entrées
RIDERS = {
    5: dict(name='GRAY', base=0x83, files=['/ENDING/S_CHR/ED_CHR61.DAT', '/ENDING/S_CHR/ED_CHR62.DAT', '/ENDING/S_CHR/ED_CHR63.DAT'],
            pmd='/DATA/CHR/FR/1P/GRAY.PMD', tex='/DATA/CHR/FR/FBD3/GRAY0.FBD', x=384, rows=(492, 493), drow=-1, du=0, ent=0x8003C178),
    6: dict(name='SNOWMAN', base=0x86, files=['/ENDING/S_CHR/ED_CHR71.DAT', '/ENDING/S_CHR/ED_CHR72.DAT', '/ENDING/S_CHR/ED_CHR73.DAT'],
            pmd='/DATA/CHR/FR/1P/SNOW.PMD', tex='/DATA/CHR/FR/FBD3/SNOW0.FBD', x=416, rows=(494, 495), drow=1, du=128, ent=0x8001ED20)}
# partie de fin -> objet de course des humains et de Gray (None : vide ; [3, BOOT, côté] : bottes de l'objet 3 du côté
# z < 0 / > 0) ; la face (-x en course) va vers +z, donc z > 0 en course -> x > 0 à la fin
HUMAN = {1: 0, 2: 4, 3: 5, 4: 6, 5: 7, 7: 8, 8: 9, 10: 10, 11: 11, 12: [3, BOOT, 1], 13: 1, 14: 2, 15: [3, BOOT, -1]}
LIMB = {4, 5, 7, 8, 10, 11, 13, 14}
HANDS = {5: 6, 8: 9}                     # avant-bras de course (main comprise) : axe ajusté sur avant-bras + main de fin
G_RACE = np.array([[0, 0, 1], [0, 1, 0], [-1, 0, 0]], float)   # course -> fin : -x (visage) -> +z, +z -> +x
SNOW_BODY, SNOW_BASE = 3, 4              # objets de Snowman : boule du corps, petite planche (le bas)
PK = {0x12: (0x50, 3), 0x13: (0x68, 4), 0x11: (0x50, 3)}


def H(a): return (a + 0x8000) >> 16
def L(a): return a - (H(a) << 16)
def J(op, t): return (op << 26) | ((t >> 2) & 0x3FFFFFF)


def race_points(pmd, src):
    """sommets (float) des triangles d'un objet de course (src : objet ou [3, palette, côté])"""
    pp, vp, nobj = struct.unpack_from('<3I', pmd, 4); o = 16; objs = []
    for i in range(nobj):
        n = struct.unpack_from('<I', pmd, o)[0]; objs.append(list(struct.unpack_from('<%dI' % n, pmd, o + 4))); o += 4 + 4 * n
    ob, clut, side = (src, None, 0) if isinstance(src, int) else src
    out = []
    for p in objs[ob]:
        n, t = struct.unpack_from('<HH', pmd, p); pk, nv = PK[t]; q = p + 4
        for _ in range(n):
            V = [struct.unpack_from('<3h', pmd, q + pk + 8 * j) for j in range(nv)]
            cba = struct.unpack_from('<I', pmd, q + 12)[0] >> 16
            if clut is None or (cba == clut and side * sum(v[2] for v in V[:3]) > 0): out += V
            q += pk + 8 * nv
    return np.array(out, float)


def end_points(arch):
    import cgrider
    return [V.astype(float) for V, _ in cgrider.tmd_parts(arch)]


def axis(P):
    c = P.mean(0); u, s, vt = np.linalg.svd(P - c, full_matrices=False); return c, vt[0] / np.linalg.norm(vt[0])


def arc(a, b):
    v = np.cross(a, b); c = float(np.dot(a, b))
    if np.linalg.norm(v) < 1e-9: return np.eye(3)
    K = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + K + K @ K * (1 / (1 + c))


def scale(human, E):
    allR = np.concatenate([race_points(human, k) for k in HUMAN.values()])
    allE = np.concatenate([E[i] for i in HUMAN])
    return np.ptp(allE[:, 1]) / np.ptp(allR[:, 1])


def human_xf(human, arch):
    """partie de fin -> [m00..m22 (x 4096), tx, ty, tz] : l'objet de course d'un humain posé sur la partie"""
    E = end_points(arch); s = scale(human, E); out = []
    for i, k in sorted(HUMAN.items()):
        tgt = np.concatenate([E[i], E[HANDS[i]]]) if i in HANDS else E[i]
        P = (race_points(human, k) @ G_RACE.T) * s
        cp, ap = axis(P); ce, ae = axis(tgt)
        if i in LIMB:
            if np.dot(ap, ae) < 0: ae = -ae
            Ra = arc(ap, ae); kk = np.ptp((tgt - ce) @ ae) / np.ptp((P - cp) @ ap)
        else: Ra = np.eye(3); kk = 1.0
        M = kk * Ra @ G_RACE * s; t = ce - kk * Ra @ cp
        out.append([i, k, [int(round(x * 4096)) for x in M.flatten()] + [int(round(x)) for x in t]])
    return out


def snow_xf(human, snow, arch):
    """Snowman d'un bloc sur les hanches : demi-tour (-z -> +z), échelle des humains, le bas de sa planche au sol, sa
    boule du corps sous le centre des hanches"""
    E = end_points(arch); s = scale(human, E)
    pmd_n = struct.unpack_from('<I', snow, 12)[0]
    body = race_points(snow, SNOW_BODY); base = race_points(snow, SNOW_BASE)
    R = np.diag([-1.0, 1.0, -1.0])
    cb = body.mean(0); hips = E[3].mean(0)
    t = np.array([hips[0] - s * (-cb[0]), -s * base[:, 1].max(), hips[2] - s * (-cb[2])])
    m = [int(round(x * 4096)) for x in (R * s).flatten()] + [int(round(x)) for x in t]
    return [[3, k, m] for k in range(pmd_n)]


def params(rd, rider, k):
    """paramètres de l'op endmdl (entiers) pour la marche k + 1"""
    r = RIDERS[rider]; arch = rd(r['files'][k]); human = rd(PMD_HUMAN)
    parts = human_xf(human, arch) if rider == 5 else snow_xf(human, rd(r['pmd']), arch)
    return {'parts': parts, 'drow': r['drow'], 'du': r['du'], 'tsb': TSB}


def code(idx):
    """endg (SBC2) : idx = {5: premier numéro de Gray, 6: de Snowman} ; ensuite endsw (bosscpu)"""
    import bosscpu
    _, lb = bosscpu.code_sbc2()
    row1 = TABLE + 16 - 0x80010000
    S = ['endg:', 'lui at, 0x8005', f'lh t0, {G_RIDER & 0xffff:#x}(at)', 'lui t3, 0x8001',
         'xori at, t0, 5', 'beqz at, eg1', f'addiu t1, zero, {idx[5]}', f'addiu t1, zero, {RIDERS[5]["base"]}',
         'eg1:', 'xori at, t0, 6', 'beqz at, eg2', f'addiu t2, zero, {idx[6]}', f'addiu t2, zero, {RIDERS[6]["base"]}',
         'eg2:', 'addiu t4, t3, 0x30',
         'eg3:', f'sh t1, {row1 + 10:#x}(t3)', f'sh t2, {row1 + 12:#x}(t3)', 'addiu t1, t1, 1', 'addiu t3, t3, 16',
         'bne t3, t4, eg3', 'addiu t2, t2, 1',
         f'j {lb["endsw"]:#x}', 'nop']
    c, l = asm(S, CAVE)
    assert c[-1][0] < CAVE_END, hex(c[-1][0])
    return c, l


def sizes(disc):
    """taille de chaque archive (rider, marche) : celle de l'archive du jeu moins son TMD, plus le nouveau TMD"""
    import modular
    rd = disc.read_file; out = {}
    for r in RIDERS:
        for k in range(3):
            out[(r, k)] = len(modular.end_podium(rd(RIDERS[r]['files'][k]), rd(RIDERS[r]['pmd']), params(rd, r, k)))
    return out


def ops(disc):
    import endvoice, voices
    rd = disc.read_file
    sz = sizes(disc)
    # disque : avant la voix de fin, elle-même avant le TOD tassé de Snowman (voices.layout)
    ev = -(-len(endvoice.bank(disc)[2]) // 2048)
    first = voices.layout(disc)['tsmA'] - ev
    keys = [(r, k) for r in sorted(RIDERS) for k in range(3)]
    nsec = {key: -(-sz[key] // 2048) for key in keys}
    lba = {}; at = first - sum(nsec.values())
    start = at
    for key in keys: lba[key] = at; at += nsec[key]
    assert at == first
    sl = disc.files['/MOVIE/STAFFE.STR'][0]
    out = [['rec', '/MOVIE/STAFFE.STR', sl, (start - sl) * 2048]]
    for (r, k) in keys:
        R = RIDERS[r]
        out.append(['endmdl', lba[(r, k)], R['files'][k], R['pmd'], params(rd, r, k)])
    # exe : les entrées de fichier
    ex = rd('/SCES_009.92'); we = lambda a: struct.unpack_from('<I', ex, a - EXE_BASE)[0]
    idx = {}
    for r in sorted(RIDERS):
        e = RIDERS[r]['ent']; assert e % 8 == 0 and (e - FILE_TABLE) % 8 == 0
        idx[r] = (e - FILE_TABLE) // 8; assert -0x8000 <= idx[r] and idx[r] + 2 < 0x8000
        data = b''.join(msf_bcd(lba[(r, k)]) + struct.pack('<I', sz[(r, k)]) for k in range(3))
        for i in range(0, 24, 4): out.append(['w', '/SCES_009.92', e + i - EXE_BASE, we(e + i), struct.unpack_from('<I', data, i)[0]])
    # ENDING.FBD : textures et palettes (tenue 0)
    vo = lambda x, y: 20 + (y * 704 + x - 320) * 2
    for r in sorted(RIDERS):
        R = RIDERS[r]; t = rd(R['tex'])
        assert t[:4] == b'FB\x01\x00' and len(t) == 20 + 1024 + 128 * 256 // 2
        segs = [[20 + 1024 + 64 * y, vo(R['x'], 256 + y), 64] for y in range(256)]
        segs += [[20 + 512 * j, vo(768, R['rows'][j]), 512] for j in range(2)]
        out.append(['fcopy', R['tex'], '/ENDING/ENDING.FBD', segs])
    # SBC2 : endg, et l'appel
    s2 = rd('/SBC2.BIN'); w2 = lambda a: struct.unpack_from('<I', s2, a - OVL)[0]
    c, l = code(idx)
    import bosscpu
    _, lb = bosscpu.code_sbc2()
    assert w2(SITE) == J(3, 0x8001C490)
    out += [['w', '/SBC2.BIN', a - OVL, w2(a), x] for a, x in c]
    out.append(['w', '/SBC2.BIN', SITE - OVL, J(3, 0x8001C490), J(3, l['endg'])])
    return out


def _mine(op):
    if op[0] in ('endmdl',): return True
    if op[0] == 'fcopy' and op[2] == '/ENDING/ENDING.FBD' and op[1] in [R['tex'] for R in RIDERS.values()]: return True
    if op[0] == 'w' and op[1] == '/SBC2.BIN' and (CAVE <= op[2] + OVL < CAVE_END or op[2] + OVL == SITE): return True
    if op[0] == 'w' and op[1] == '/SCES_009.92' and any(R['ent'] <= op[2] + EXE_BASE < R['ent'] + 24 for R in RIDERS.values()): return True
    if op[0] == 'rec' and op[1] == '/MOVIE/STAFFE.STR': return True
    return False


def merge(disc, riders_ops):
    """ops de `riders` (après endvoice et bosscpu) : l'appel de endsw passe par endg ; le générique raccourci de plus"""
    return [op for op in riders_ops if not _mine(op)] + ops(disc)
