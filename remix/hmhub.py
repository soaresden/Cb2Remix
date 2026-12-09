# Mod `hardmirror` : le mode HARD / MIRROR / HARD MIRROR en grand sur le hub de la Compétition (MAIN_SEL), à la place
# du panneau OPTIONS (en haut à droite), en vrais graphismes dessinés ici ; les mêmes, en petit, sur les écrans BOARDER
# et de la tenue (WEAR) à la place des lignes de texte de v112 / v115.
#
# 1. Où. Après la manip (L1 / R1 / L1 + R1 + X sur Competition NEW) et la vidéo de présentation, on arrive au hub
#    (BOARDER / COURSE / BOARD / START, bulle de musique). Ses six cases : la case 1, en haut à droite, est le panneau
#    « options » (sprite 112 x 48 de MAIN_SEL.FBD, page 448,256, u,v 0x90,0x90, palette 784,455), qui n'existe qu'en
#    Free Style / Big Air / Half Pipe (modes 2, 3, 4 : menu_has_item1). En Compétition (mode 0) le coin reste vide
#    (le grillage du fond). La fonction qui le dessine, options_sign (0x800726A0 : ots, p, état, x, et y sur la pile ;
#    appelée par la couche 1 du hub 0x80071D98 avec x 205, y 8 et par l'écran des options et celui de la carte avec
#    x 8, y 8) sort aussitôt hors des modes 2..4 (0x8007273C `bne v1, v0, fin`). Le même hub revient entre les manches
#    (GEAR SELECT du menu de manche) et après un LOAD.
# 2. Place pour le code. MAIN_SEL n'a plus de fonction morte libre. options_sign est écrite sans économie (270 mots :
#    l'adresse de la primitive relue en mémoire avant chaque octet, GetTPage / GetClut appelées pour des constantes,
#    table de 16 octets recopiée sur la pile) : elle est réécrite ici à l'identique (mêmes écritures dans la
#    primitive, mêmes compteurs 0x8007D0F0 / 0x8007D0F4, même pointeur 0x8007D10C, même entrée de la table d'ordre ;
#    vérifié image par image et compteurs compris dans Beetle PSX, panneau visé, quitté, écran des options) ; le
#    reste de la place reçoit le code des étiquettes. Le mot 0x80072AD0 (`jr ra` d'origine, délai `nop` gardé) est le
#    site de l'interrupteur `hardmirror` du hub : la sortie « pas de panneau » de la réécriture y saute avec v0 = p ;
#    coupé, c'est `jr ra` (rien de dessiné, comme le jeu) ; en service, `j hmhub`.
# 3. Dessin (hml, feuille, sans pile) : selon G_HARD / G_MIRROR, une liste de sprites POLY_FT4 (texture brute, sans
#    teinte ; position relative à une base x / y, page et palette propres) chaînés dans la table d'ordre à l'entrée
#    du panneau mis en avant (+0x7FE8) ; le premier de la liste est devant. Les flammes de HARD MIRROR s'animent :
#    deux images qui alternent toutes les 8 images et 4 palettes qui tournent toutes les 4 (compteur dans le code).
#    Entrées : hmhub (le hub : seulement l'appel x = 205), hmtx (écran BOARDER : site hmlabel.SITE, 0x800627B8) et
#    hmtw (écran de la tenue : hmlabel.SITE2, 0x80062A60), qui rendent comme avant a0 = s4, a1 = p, a2 = 0, a3 = 1.
#    Le code et les textes de v112 / v115 (hmlabel CODE, DATA, TAIL) ne servent plus : ces fins de fonctions mortes
#    redeviennent libres.
# 4. Graphismes (dessinés ici, police libre Noto Sans Black Italic, rien du jeu) : HARD orange, MIRROR turquoise
#    (dégradé « chromé » avec ligne d'horizon, contour sombre, ombre portée, liseré et brillant sur le haut des
#    lettres ; MIRROR a en plus son reflet renversé dessous), flammes orange derrière HARD et turquoise derrière
#    MIRROR pour HARD MIRROR, « le défi ultime ». Images 4 bits dans des coins de MAIN_SEL.FBD vides et jamais
#    réécrits par les écrans de MAIN_SEL (vérifié dans Beetle PSX : hub, choix du rider (tous), tenue, planches
#    (toutes catégories et types ; leurs images vont jusqu'à x 655)) : page 640,256 : grands mots x 656..687,
#    y 448..511 ; flammes x 688..703, y 368..447 ; page 896,256 : petits mots x 928..959, y 352..383 ; palettes
#    x 928..991, y 344..346.
# 5. Boss en noir (v131). Les grands mots et les flammes sont dans la colonne de texture de Boss (x 640..703,
#    y 256..511). Quand Boss en noir (2e tenue, mod crew : remix/bossout.py) est montré sur l'écran BOARDER ou WEAR,
#    crew.mshow remplace toute cette colonne par sa texture (et en garde l'originale à MENU_SAVE + 0x404) ; elle y
#    restait en revenant au hub : plus de HARD / MIRROR en haut à droite (vu par le propriétaire : Boss « Arctique »,
#    costume perso du portage qui habille cette tenue ; même chose sans le portage). Le hub ne montre pas le modèle :
#    hmhub (appel x = 205) remet d'abord la colonne d'origine par crew.munsh (une fois : MENU_SAVE = 0 ensuite ;
#    l'écran BOARDER refait mshow s'il remontre Boss en noir), seulement si MENU_SAVE dit « modèle 4 » (Boss en noir)
#    et si munsh est bien là (un de ses mots vérifié : crew peut être coupé). Pas d'autre place libre de cette taille
#    dans MAIN_SEL.FBD (32 x 64 + 16 x 80 demi-mots).
import os, struct
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from asm import asm

OVL = 0x8005AEA8
MS = '/MAIN_SEL.BIN'
FBD = '/TITLE/MAIN_SEL.FBD'
FONT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'fonts', 'NotoSans-BlackItalic.ttf')
G_HARD, G_MIRROR = 0x8005742C, 0x8005742E

# --- mémoire vidéo (demi-mots) ; textures 4 bits
def tpage(x, y): return (y // 256) << 4 | x // 64      # GetTPage(0, 0, x, y)
BIG_V = (656, 448)                                      # HARD (128 x 32) puis MIRROR (128 x 32) dessous : page 640,256
FLAME_V = (688, 368)                                    # flammes : 2 images 64 x 40 l'une sous l'autre : page 640,256
SMALL_V = (928, 352)                                    # petits HARD (128 x 16) puis MIRROR : page 896,256
CLUT_V = (928, 344)                                     # palettes : ligne 344 mots, 345 feu orange, 346 feu turquoise
WW, WH, SH = 128, 32, 16
FW, FH = 64, 40


def uvp(vx, vy):
    """-> (u, v, page) d'une image 4 bits en (vx, vy)"""
    px, py = vx // 64 * 64, vy // 256 * 256
    return (vx - px) * 4, vy - py, tpage(px, py)


def clut(x, y): return (y << 6) | (x >> 4)


# ---------------------------------------------------------------- graphismes
def _mask(text, size, w, h, dy=0):
    """lettres en 1 bit (tracé 4x plus grand puis réduit), centrées dans w x h"""
    f = ImageFont.truetype(FONT, size * 4)
    x0, y0, x1, y1 = f.getbbox(text)
    im = Image.new('L', (x1 - x0 + 16, y1 - y0 + 16), 0)
    ImageDraw.Draw(im).text((8 - x0, 8 - y0), text, font=f, fill=255)
    im = im.resize((im.width // 4, im.height // 4), Image.BOX)
    m = np.array(im) >= 128
    ys, xs = np.where(m); m = m[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    out = np.zeros((h, w), bool)
    mh, mw = m.shape; oy = (h - mh) // 2 + dy; ox = (w - mw) // 2
    out[oy:oy + mh, ox:ox + mw] = m
    return out


def _grow(m, n=1):
    d = m.copy()
    for _ in range(n):
        e = d.copy(); e[1:] |= d[:-1]; e[:-1] |= d[1:]; e[:, 1:] |= d[:, :-1]; e[:, :-1] |= d[:, 1:]; d = e
    return d


def word(text, size, h_used, h=WH, reflect=False, top=2):
    """-> h x WW indices : 0 transparent, 1 contour, 2 ombre, 3..9 dégradé (haut -> bas), 10 brillant, 11 blanc,
    12 biseau sombre, 13 / 14 reflet clair / sombre, 15 liseré clair"""
    M = np.zeros((h, WW), bool)
    M[:h_used] = _mask(text, size, WW, h_used)
    M = np.roll(M, top, 0)
    ys, xs = np.where(M); t0, t1 = ys.min(), ys.max()
    out = np.zeros((h, WW), np.uint8)
    if reflect:          # reflet renversé, écrasé de moitié, qui s'efface (une ligne sur deux, puis rien)
        R = M[t0:t1 + 1][::-1][::2]
        for k, row in enumerate(R):
            y = t1 + 3 + k
            if y >= h or k > 7: break
            sel = row.copy()
            if k >= 3: sel &= (np.arange(WW) + k) % 2 == 0
            out[y][sel] = 13 if k < 3 else 14
    sh = np.zeros_like(M); sh[2:, 2:] = M[:-2, :-2] if h > 16 else 0     # ombre portée (bas droite)
    if h <= 16: sh[1:, 1:] = M[:-1, :-1]
    O = _grow(M, 1)
    out[_grow(sh, 1) & ~O] = 2
    out[O & ~M] = 1
    for y in range(t0, t1 + 1):                            # dégradé chromé : clair en haut, ligne d'horizon, sombre en bas
        t = (y - t0) / max(1, t1 - t0)
        lv = 3 + int(t * 2.2) if t < 0.48 else 6 + int((t - 0.48) / 0.52 * 3.99)
        out[y][M[y]] = lv
    out[M & ~np.roll(M, 1, 0)] = 15                          # première ligne de chaque lettre : liseré clair
    if h > 16:
        out[M & np.roll(M, 1, 0) & ~np.roll(M, 2, 0)] = 10   # deuxième : brillant
        bot = M & ~np.roll(M, -1, 0); rgt = M & ~np.roll(M, -1, 1)
        out[(bot | rgt) & (out >= 6)] = 12                   # dernière ligne et bord droit : biseau sombre
        for x in range(WW):                                  # éclats blancs
            col = np.where(M[:, x])[0]
            if len(col) and x % 23 == 5: out[col[0] + 1, x] = 11
    return out


def flames(frame):
    """-> FH x FW indices 0 (transparent) ou 1..15 (chaleur) ; deux images (frame 0 / 1) qui montent. La moitié gauche
    d'un feu de 128 de large : le bord extérieur est à gauche (x 0), la copie retournée fait la moitié droite."""
    rs = np.random.RandomState(1234)
    nx = rs.rand(8, 3)
    X = np.arange(FW)[None, :] / FW; Y = np.arange(FH)[:, None] / FH          # Y = 0 en haut
    ph = frame * 0.5
    turb = sum(nx[k, 0] * np.sin(2 * np.pi * ((k + 2) * X + nx[k, 1] + ph * (k + 1) * 0.35 + (k + 1) * 1.7 * Y)) / (k + 1) for k in range(8))
    tips = 0.5 + 0.3 * np.sin(2 * np.pi * (3 * X + 0.1 + ph * 0.3)) + 0.2 * np.sin(2 * np.pi * (7 * X + 0.6 - ph * 0.5))
    hgt = (0.35 + 0.6 * tips) * np.clip(0.25 + 1.6 * X, 0, 1)     # langues plus basses vers le bord extérieur
    up = 1 - Y                                               # 0 en bas, 1 en haut
    base = 0.10 + 0.08 * np.sin(2 * np.pi * (5 * X + nx[0, 2] + ph * 0.4)) + 0.05 * np.sin(2 * np.pi * 11 * X)
    heat = 1 - (up - base) / np.maximum(hgt, 0.05) + 0.18 * turb
    heat = np.where(up < base, 0, heat)                      # bas déchiqueté (caché derrière les lettres)
    heat = heat * np.clip(X * 5, 0, 1)                       # bord extérieur
    q = np.clip(np.round(heat * 15), 0, 15).astype(np.uint8)
    q[heat <= 0.06] = 0
    return q


def _rgb555(c):
    r, g, b = (max(1, v >> 3) if i == 0 and False else v >> 3 for i, v in enumerate(c))
    v = r | g << 5 | b << 10
    return v if v else 0x0421                                # jamais 0 (transparent)


ORANGE = [(40, 12, 0), (12, 6, 6), (255, 250, 190), (255, 226, 96), (255, 192, 40), (255, 140, 0), (238, 98, 0), (206, 62, 0),
          (160, 34, 0), (255, 255, 236), (255, 255, 255), (104, 26, 0), (150, 72, 22), (86, 38, 12), (255, 214, 140)]
TURQ = [(0, 22, 44), (6, 6, 16), (224, 255, 255), (150, 250, 246), (76, 234, 230), (0, 208, 210), (0, 172, 184), (0, 136, 158),
        (0, 96, 128), (236, 255, 255), (255, 255, 255), (0, 58, 88), (40, 124, 144), (20, 72, 92), (170, 255, 250)]
FIRE_O = [(70, 0, 0), (110, 8, 0), (150, 20, 0), (185, 34, 0), (215, 52, 0), (238, 76, 0), (252, 104, 0), (255, 132, 0),
          (255, 160, 10), (255, 186, 30), (255, 208, 60), (255, 226, 100), (255, 240, 150), (255, 250, 200), (255, 255, 240)]
FIRE_T = [(0, 16, 60), (0, 28, 90), (0, 44, 120), (0, 64, 150), (0, 88, 176), (0, 114, 198), (0, 140, 214), (0, 166, 222),
          (0, 192, 226), (20, 214, 228), (60, 230, 232), (110, 242, 240), (160, 250, 246), (210, 255, 252), (245, 255, 255)]
FLICK = [0, 1, 0, -1]                                       # les 4 palettes du feu : chaleur décalée


def palettes():
    """-> {nom: [16 x u16]} ; feu : 4 palettes chacun"""
    P = {'hard': [0] + [_rgb555(c) for c in ORANGE], 'mirror': [0] + [_rgb555(c) for c in TURQ]}
    for nm, base in (('fo', FIRE_O), ('ft', FIRE_T)):
        for k, d in enumerate(FLICK):
            P[f'{nm}{k}'] = [0] + [_rgb555(base[min(14, max(0, i + d))]) for i in range(15)]
    return P


CLUTS = {'hard': (CLUT_V[0], CLUT_V[1]), 'mirror': (CLUT_V[0] + 16, CLUT_V[1]),
         **{f'fo{k}': (CLUT_V[0] + 16 * k, CLUT_V[1] + 1) for k in range(4)},
         **{f'ft{k}': (CLUT_V[0] + 16 * k, CLUT_V[1] + 2) for k in range(4)}}


def textures():
    """-> [(vram x, vram y, indices h x w)]"""
    return [(BIG_V[0], BIG_V[1], word('HARD', 25, 28)), (BIG_V[0], BIG_V[1] + WH, word('MIRROR', 21, 22, reflect=True)),
            (FLAME_V[0], FLAME_V[1], flames(0)), (FLAME_V[0], FLAME_V[1] + FH, flames(1)),
            (SMALL_V[0], SMALL_V[1], word('HARD', 13, 13, h=SH, top=1)), (SMALL_V[0], SMALL_V[1] + SH, word('MIRROR', 13, 13, h=SH, top=1))]


# ---------------------------------------------------------------- listes de sprites
# un sprite : (x, y relatifs à la base, w, h, (vram x, vram y) de l'image, palette, drapeaux) ;
# drapeaux : 1 retourné, 2 feu animé (image + 40 lignes une fois sur deux, palette + 0..3), 4 image décalée
HUB_X, HUB_Y = 261 - 160, 0 - 128                       # base du hub : centre du panneau options (x 205..317), haut
BOARDER_XY = (158 - 160, 20 - 128)                      # écran BOARDER : centré au-dessus du rider (lignes de v112)
WEAR_XY = (106 - 160, 220 - 128)                        # écran WEAR : en bas à gauche, entre la poubelle et le rider (v115)
DY = 15                                                 # pas entre les deux petites lignes


def hub_sprites(mode):
    ch, cm = CLUTS['hard'], CLUTS['mirror']; co, ct = CLUTS['fo0'], CLUTS['ft0']
    big_h, big_m, fl = BIG_V, (BIG_V[0], BIG_V[1] + WH), FLAME_V
    x0 = -WW // 2
    if mode == 1: return [(x0, 16, WW, WH, big_h, ch, 0)]
    if mode == 2: return [(x0, 14, WW, WH, big_m, cm, 0)]
    yh, ym = 0, 28
    return [(x0, ym, WW, WH, big_m, cm, 0), (x0, yh, WW, WH, big_h, ch, 0),
            (-FW, ym + 24 - FH, FW, FH, fl, ct, 2), (0, ym + 24 - FH, FW, FH, fl, ct, 2 | 1 | 4),
            (-FW, yh + 26 - FH, FW, FH, fl, co, 2 | 4), (0, yh + 26 - FH, FW, FH, fl, co, 2 | 1)]


def small_sprites(mode):
    sh_, sm = SMALL_V, (SMALL_V[0], SMALL_V[1] + SH)
    out = []
    if mode & 1: out.append((-WW // 2, 0, WW, SH, sh_, CLUTS['hard'], 0))
    if mode & 2: out.append((-WW // 2, DY * (mode == 3), WW, SH, sm, CLUTS['mirror'], 0))
    return out


def preview(path, bg, sprs, base, frame=0, scale=4, crop=None):
    """aperçu (rendu comme le GPU : POLY_FT4 1:1, texture brute) sur une capture 350 x 288 (image 320 x 256 en 15, 16)"""
    P = palettes(); V = {}
    for vx, vy, a in textures():
        for j in range(a.shape[0]):
            for i in range(a.shape[1]): V[(vx * 4 + i, vy + j)] = a[j, i]
    img = Image.open(bg).convert('RGB') if bg else Image.new('RGB', (350, 288), (60, 60, 60))
    px = img.load()
    names = {v: k for k, v in CLUTS.items()}
    for x, y, w, h, (vx, vy), cl, fl in reversed(sprs):
        cn = names[cl]
        if fl & 2:
            cn = cn[:2] + str(((frame >> 2) + int(cn[2])) & 3)
            if ((frame >> 3) ^ (fl >> 2)) & 1: vy += FH
        pal = P[cn]
        for j in range(h):
            for i in range(w):
                c = pal[V.get((vx * 4 + ((w - 1 - i) if fl & 1 else i), vy + j), 0)]
                if c == 0: continue
                sx, sy = base[0] + x + 160 + i + 15, base[1] + y + 128 + j + 16
                if 0 <= sx < img.width and 0 <= sy < img.height:
                    px[sx, sy] = ((c & 31) << 3, (c >> 5 & 31) << 3, (c >> 10 & 31) << 3)
    if crop: img = img.crop(crop)
    img.resize((img.width * scale, img.height * scale), Image.NEAREST).save(path)


# ---------------------------------------------------------------- code
OSIGN, HOOK, HOOK_NEXT, NEXTFN = 0x800726A0, 0x80072AD0, 0x80072AD4, 0x80072AD8
HOOK_OLD = 0x03E00008                                       # jr ra (délai : nop en 0x80072AD4, gardé)
WOBBLE = 0x8007A6E0                                         # 8 u16 : écart du panneau mis en avant
CNT_A, CNT_B, CUR_PRIM = 0x8007D0F0, 0x8007D0F4, 0x8007D10C
SITE, SITE_OLD = 0x800627B8, 0x02802021                     # hmlabel.SITE : sel_drawBoarderInfo, move a0, s4
SITE2, SITE2_OLD = 0x80062A60, 0x00003021                   # hmlabel.SITE2 : sel_drawBoarderCard, move a2, zero


def _hi(a): return (a + 0x8000) >> 16
def _lo(a): return a - (_hi(a) << 16)


def osign_code():
    """options_sign réécrite (mêmes effets que les 270 mots du jeu) ; « pas de panneau » -> hook avec v0 = p"""
    return [
        'osign:', 'lui t0, 0x8005', 'lw t1, 0x7420(t0)', 'move v0, a1', 'addiu t2, t1, -2', 'sltiu t2, t2, 2',
        'bnez t2, os1', 'xori t1, t1, 4', 'bnez t1, hook', 'nop',
        'os1:', f'lui t8, {_hi(CNT_A):#x}', 'sll t3, a2, 16', 'sra t3, t3, 16', 'addiu t4, zero, 1',
        'bne t3, t4, os2', 'move t5, zero',
        f'lhu t5, {_lo(CNT_A)}(t8)', f'lhu t6, {_lo(CNT_B)}(t8)', 'addiu t5, t5, 1', 'sll t7, t5, 16', 'sra t7, t7, 16',
        'slti t7, t7, 8', 'bnez t7, os3', 'addiu t6, t6, 1', 'addiu t5, zero, 7',
        'os3:', 'sll t7, t6, 16', 'sra t7, t7, 16', 'slti t7, t7, 31', 'bnez t7, os4', 'nop', 'move t5, zero',
        'os2:', 'move t6, zero',
        'os4:', f'sh t5, {_lo(CNT_A)}(t8)', f'sh t6, {_lo(CNT_B)}(t8)',
        'sll t7, t5, 16', 'sra t7, t7, 15', f'lui t0, {_hi(WOBBLE):#x}', 'addu t7, t7, t0', f'lhu t7, {_lo(WOBBLE)}(t7)',
        f'sw a1, {_lo(CUR_PRIM)}(t8)', 'addiu t0, zero, 9', 'sb t0, 3(a1)', 'addiu t0, zero, 0x2c', 'sb t0, 7(a1)',
        'lui t0, 0x71f1', 'ori t0, t0, 0x9090', 'sw t0, 12(a1)', 'lui t0, 0x17', 'ori t0, t0, 0x90ff', 'sw t0, 20(a1)',
        'ori t0, zero, 0xbf90', 'sh t0, 28(a1)', 'ori t0, zero, 0xbfff', 'sh t0, 36(a1)',
        'lhu t9, 0x10(sp)',
        'addiu t0, t7, 0xa0', 'subu t0, a3, t0', 'sh t0, 8(a1)', 'sh t0, 24(a1)',
        'addiu t0, t7, 0x80', 'subu t0, t9, t0', 'sh t0, 10(a1)', 'sh t0, 18(a1)',
        'addiu t0, t7, -0x30', 'addu t0, a3, t0', 'sh t0, 16(a1)', 'sh t0, 32(a1)',
        'addiu t0, t7, -0x50', 'addu t0, t9, t0', 'sh t0, 26(a1)', 'sh t0, 34(a1)',
        'addiu t0, zero, 0x7f', 'addiu t1, zero, 0x7fe8', 'beq t3, t4, os5', 'addiu t2, zero, 9', 'beq t3, t2, os5',
        'addiu t2, zero, 11', 'addiu t1, zero, 0x7ff8', 'bne t3, t2, os5', 'addiu t0, zero, 0x4c', 'addiu t0, zero, 0x32',
        'os5:', 'sb t0, 4(a1)', 'sb t0, 5(a1)', 'sb t0, 6(a1)', 'lui t2, 0x8006', 'lh t2, -0x5184(t2)',
        'lui t8, 0xff', 'ori t8, t8, 0xffff', 'sll t5, t2, 2', 'addu t5, t5, t2', 'sll t5, t5, 2', 'addu t5, t5, a0',
        'lw t5, 4(t5)', 'lui t9, 0xff00', 'addu t5, t5, t1', 'lw t6, 0(t5)', 'lw t7, 0(a1)', 'nop',
        'and t7, t7, t9', 'and t0, t6, t8', 'or t7, t7, t0', 'sw t7, 0(a1)',
        'and t6, t6, t9', 'and t0, a1, t8', 'or t6, t6, t0', 'sw t6, 0(t5)',
        'jr ra', 'addiu v0, a1, 0x28']


def boss_fix(cr):
    """Boss en noir dans la colonne de Boss (crew : MENU_SAVE = MENU_SHOWN + 4, ou + 12 avec la palette de la 2e
    tenue) -> crew.munsh y remet la texture d'origine, et REDO = 1 (§ 5) ; garde v0 (p) et a0 (ots)"""
    if cr is None: return []
    import crew
    munsh = cr['munsh']; w = asm([f'lw s0, {crew.L(crew.MENU_SAVE)}(at)'], 0)[0][0][1]       # 5e mot de munsh (crew.routines)
    k4 = crew.MENU_SHOWN + 4
    return [f'lui t0, {_hi(crew.MENU_SAVE):#x}', f'lw t1, {_lo(crew.MENU_SAVE)}(t0)', f'lui t2, {_hi(k4):#x}', f'addiu t2, t2, {_lo(k4)}',
            'subu t1, t1, t2', 'addiu t2, zero, -9', 'and t1, t1, t2', 'bnez t1, hb9',
            f'lui t0, {_hi(munsh + 16):#x}', f'lw t1, {_lo(munsh + 16)}(t0)', f'lui t2, {w >> 16:#x}', f'ori t2, t2, {w & 0xffff:#x}',
            'bne t1, t2, hb9', 'nop',
            'addiu sp, sp, -0x20', 'sw ra, 0x10(sp)', 'sw v0, 0x14(sp)', 'sw a0, 0x18(sp)', f'jal {munsh:#x}', 'nop',
            'lui t0, %hi(redo)', 'addiu t1, zero, 1', 'sw t1, %lo(redo)(t0)',
            'lw ra, 0x10(sp)', 'lw v0, 0x14(sp)', 'lw a0, 0x18(sp)', 'addiu sp, sp, 0x20', 'hb9:']


def boss_redo(cr):
    """écran BOARDER (hmtx, chaque image) : REDO -> crew.mshow(4) remontre Boss en noir (le jeu ne refait pas le
    modèle en revenant du hub : c'est crew.mdl, au changement de rider, qui le montre) ; garde a1 (p)"""
    if cr is None: return []
    return ['lui t0, %hi(redo)', 'lw t1, %lo(redo)(t0)', 'nop', 'beqz t1, hr9', 'nop', 'sw zero, %lo(redo)(t0)',
            'addiu sp, sp, -0x20', 'sw ra, 0x10(sp)', 'sw a1, 0x14(sp)', f'jal {cr["mshow"]:#x}', 'addiu a0, zero, 4',
            'lw ra, 0x10(sp)', 'lw a1, 0x14(sp)', 'addiu sp, sp, 0x20', 'hr9:']


def label_code(cr=None):
    """hmhub (depuis osign : v0 = p, a0 ots, a3 x), hmtx / hmtw (jal des sites : a1 = p, s4 = ots) -> hml :
    v1 / a1 = base x / y, t7 = table des listes (3 pointeurs : HARD, MIRROR, HARD MIRROR) ; sortie hx : v0 = a1 = p,
    a2 = 0, a3 = 1 (a0 = s4 pour les deux écrans) ; cr : adresses de crew.munsh / mshow (§ 5)"""
    bx, by = BOARDER_XY; wx, wy = WEAR_XY
    return [
        'hmhub:', 'addiu t0, zero, 205', 'bne a3, t0, hx', 'nop', *boss_fix(cr), f'addiu v1, zero, {HUB_X}', 'lui t7, %hi(tabh)',
        'addiu t7, t7, %lo(tabh)', 'b hmc', f'addiu a1, zero, {HUB_Y}',
        'hmtx:', *boss_redo(cr), f'addiu v1, zero, {bx}', 'b hme', f'addiu t0, zero, {by}',
        'hmtw:', f'addiu v1, zero, {wx}', f'addiu t0, zero, {wy}',
        'hme:', 'move v0, a1', 'move a1, t0', 'move a0, s4', 'lui t7, %hi(tabs)', 'addiu t7, t7, %lo(tabs)',
        'hmc:', f'lui t0, {_hi(G_HARD):#x}', f'lhu t1, {_lo(G_HARD)}(t0)', f'lhu t2, {_lo(G_MIRROR)}(t0)',
        'sltu t1, zero, t1', 'sltu t2, zero, t2', 'sll t2, t2, 1', 'or t1, t1, t2', 'beqz t1, hx', 'sll t1, t1, 2',
        'addu t7, t7, t1', 'lw t7, -4(t7)',
        'lui t0, 0x8006', 'lh t0, -0x5184(t0)', 'lui t5, %hi(cnt)', 'lw t6, %lo(cnt)(t5)',
        'sll t1, t0, 2', 'addu t1, t1, t0', 'sll t1, t1, 2', 'addu t1, t1, a0', 'lw t9, 4(t1)', 'addiu t6, t6, 1',
        'sw t6, %lo(cnt)(t5)', 'addiu t9, t9, 0x7fe8', 'lui t8, 0xff', 'ori t8, t8, 0xffff',
        'hl:', 'lw t0, 0(t7)', 'lw t1, 4(t7)', 'beqz t0, hx', 'lw t2, 8(t7)', 'addiu t7, t7, 12',
        'lw t3, 0(t9)', 'lui t4, 0x900', 'and t3, t3, t8', 'or t3, t3, t4', 'sw t3, 0(v0)', 'and t3, v0, t8', 'sw t3, 0(t9)',
        'lui t3, 0x2d80', 'ori t3, t3, 0x8080', 'sw t3, 4(v0)',
        'sll t3, t0, 16', 'sra t3, t3, 16', 'addu t3, t3, v1', 'sra t0, t0, 16', 'addu t0, t0, a1',
        'srl t4, t1, 16', 'andi t4, t4, 0xff', 'srl t5, t1, 24', 'addu a2, t3, t4', 'addu a3, t0, t5',
        'sh t3, 8(v0)', 'sh t0, 10(v0)', 'sh a2, 16(v0)', 'sh t0, 18(v0)', 'sh t3, 24(v0)', 'sh a3, 26(v0)',
        'sh a2, 32(v0)', 'sh a3, 34(v0)',
        'andi t3, t1, 0xffff', 'srl a2, t2, 16',
        'andi a3, a2, 2', 'beqz a3, hn', 'srl a3, t6, 2', 'andi a3, a3, 3', 'addu t2, t2, a3',
        'srl a3, t6, 3', 'srl t0, a2, 2', 'xor a3, a3, t0', 'andi a3, a3, 1', 'beqz a3, hn', 'nop', f'addiu t3, t3, {FH << 8}',
        'hn:', 'addu t1, t3, t4', 'addiu t1, t1, -1', 'andi a3, a2, 1', 'beqz a3, hf', 'nop',
        'move a3, t3', 'move t3, t1', 'move t1, a3',
        'hf:', 'sll a3, t2, 16', 'or a3, a3, t3', 'sw a3, 12(v0)', 'srl a3, a2, 8', 'sll a3, a3, 16', 'or a3, a3, t1',
        'sw a3, 20(v0)', 'addiu a3, t5, -1', 'sll a3, a3, 8', 'addu t3, t3, a3', 'sw t3, 28(v0)', 'addu t1, t1, a3',
        'sw t1, 36(v0)', 'b hl', 'addiu v0, v0, 40',
        'hx:', 'move a1, v0', 'move a2, zero', 'jr ra', 'addiu a3, zero, 1']


def _rec(spr):
    x, y, w, h, (vx, vy), (cx, cy), fl = spr
    u, v, tp = uvp(vx, vy)
    assert -0x8000 <= x < 0x8000 and -0x8000 <= y < 0x8000 and u + w <= 256 and v + h + (FH if fl & 2 else 0) <= 256
    assert 0 < w < 256 and 0 < h < 256 and fl < 256 and tp < 256
    return [(x & 0xffff) | ((y & 0xffff) << 16), u | v << 8 | w << 16 | h << 24, clut(cx, cy) | fl << 16 | tp << 24]


HUB_DATA = (0x80079020, 0x800790B8)    # hmlabel.CODE (fin d'une fonction morte, libre depuis que hmtx est ici) : compteur, hub
SMALL_DATA = (0x80077F30, 0x80077FA8)  # hmlabel.TAIL : petites étiquettes


def _lists(fn, org):
    """-> mots : 3 pointeurs (HARD, MIRROR, HARD MIRROR) puis les listes (fin : un mot 0 ; x, y jamais tous deux 0)"""
    data = [0, 0, 0]
    for m in (1, 2, 3):
        data[m - 1] = org + 4 * len(data)
        for spr in fn(m): r = _rec(spr); assert r[0] != 0; data += r
        data.append(0)
    return data


def crew_addr(disc):
    """adresses de crew.munsh et crew.mshow (crew.LABELS, posé par crew.ops ; build_package.py le fait passer avant)"""
    import crew
    if not getattr(crew, 'LABELS', None): crew.ops(disc)
    return {k: crew.LABELS[k] for k in ('munsh', 'mshow')}


def assemble(cr=None):
    """-> [(adresse, mot)], labels"""
    lines = osign_code() + label_code(cr)
    cnt, tabh, tabs = HUB_DATA[0], HUB_DATA[0] + 4, SMALL_DATA[0]
    hd = [0] + _lists(hub_sprites, tabh); sd = _lists(small_sprites, tabs)
    redo = cnt + 4 * len(hd); hd.append(0)                  # REDO (§ 5), dans les données de MAIN_SEL : 0 à chaque chargement
    m = {'%hi(tabh)': hex(_hi(tabh)), '%lo(tabh)': _lo(tabh), '%hi(tabs)': hex(_hi(tabs)), '%lo(tabs)': _lo(tabs),
         '%hi(cnt)': hex(_hi(cnt)), '%lo(cnt)': _lo(cnt), '%hi(redo)': hex(_hi(redo)), '%lo(redo)': _lo(redo)}
    def sub(l):
        for k, v in m.items(): l = l.replace(k, str(v))
        return l
    words, lab = asm([sub(l) for l in lines], OSIGN, {'hook': HOOK})
    assert words[-1][0] < HOOK, hex(words[-1][0])
    words += [(cnt + 4 * i, w) for i, w in enumerate(hd)] + [(tabs + 4 * i, w) for i, w in enumerate(sd)]
    assert cnt + 4 * len(hd) <= HUB_DATA[1] and tabs + 4 * len(sd) <= SMALL_DATA[1], (len(hd), len(sd))
    return words, lab


def _vo(x, y): return 20 + (y * 704 + x - 320) * 2


def fbd_ops(fbd):
    out = []
    for vx, vy, a in textures():
        h, w = a.shape
        for j in range(h):
            row = bytes(int(a[j, i]) | int(a[j, i + 1]) << 4 for i in range(0, w, 2))
            o = _vo(vx, vy + j); assert fbd[o:o + len(row)] == bytes(len(row)), (vx, vy + j)
            out.append(['b', FBD, o, row.hex()])
    P = palettes()
    for nm, (x, y) in CLUTS.items():
        row = struct.pack('<16H', *P[nm]); o = _vo(x, y); assert fbd[o:o + 32] == bytes(32), (nm, x, y)
        out.append(['b', FBD, o, row.hex()])
    return out


def ops(disc):
    ms = disc.read_file(MS); wm = lambda a: struct.unpack_from('<I', ms, a - OVL)[0]
    assert wm(OSIGN) == 0x27BDFFC0 and wm(0x8007273C) == 0x146200DC and wm(0x80072740) == 0x02601021
    assert wm(HOOK) == HOOK_OLD and wm(HOOK_NEXT) == 0 and wm(NEXTFN) == 0x27BDFF90 and wm(HOOK - 4) == 0x27BD0040
    assert wm(0x80071D98) == 0x0C01C9A8 and wm(0x80071D9C) == 0x240700CD                 # le hub : x 205
    for a in (0x80071758, 0x800717E0, 0x80073DA0): assert wm(a) == 0x0C01C9A8 and wm(a - 0x10) == 0x24070008   # x 8
    assert struct.unpack_from('<8H', ms, WOBBLE - OVL) == (0, 15, 30, 20, 16, 12, 8, 0)
    assert wm(SITE) == SITE_OLD and wm(SITE + 4) == 0x00003021                            # move a0, s4 / move a2, zero
    assert wm(SITE2 - 4) == SITE_OLD and wm(SITE2) == SITE2_OLD and wm(SITE2 + 4) == 0x24070001
    words, lab = assemble(crew_addr(disc))
    J = lambda op, t: (op << 26) | (t >> 2 & 0x3ffffff)
    out = [['w', MS, a - OVL, wm(a), w] for a, w in words]
    out += [['w', MS, HOOK - OVL, HOOK_OLD, J(2, lab['hmhub'])],
            ['w', MS, SITE - OVL, SITE_OLD, J(3, lab['hmtx'])], ['w', MS, SITE2 - OVL, SITE2_OLD, J(3, lab['hmtw'])]]
    return out + fbd_ops(disc.read_file(FBD))


def mine(op):
    if op[0] == 'w' and op[1] == MS:
        a = op[2] + OVL
        return OSIGN <= a <= HOOK or a in (SITE, SITE2) or HUB_DATA[0] <= a < HUB_DATA[1] or SMALL_DATA[0] <= a < SMALL_DATA[1]
    if op[0] == 'b' and op[1] == FBD:
        o = (op[2] - 20) // 2; x, y = o % 704 + 320, o // 704
        return (656 <= x < 688 and 448 <= y < 512) or (688 <= x < 704 and 368 <= y < 448) or \
            (928 <= x < 960 and 352 <= y < 384) or (CLUT_V[0] <= x < CLUT_V[0] + 64 and CLUT_V[1] <= y < CLUT_V[1] + 3)
    return False


def merge(disc, hm_ops):
    return [op for op in hm_ops if not mine(op)] + ops(disc)


if __name__ == '__main__':
    import sys
    out, bg = sys.argv[1], (sys.argv[2] if len(sys.argv) > 2 else None)
    for m in (1, 2, 3):
        preview(f'{out}_hub{m}.png', bg, hub_sprites(m), (HUB_X, HUB_Y), crop=(190, 0, 350, 90))
    preview(f'{out}_hub3b.png', bg, hub_sprites(3), (HUB_X, HUB_Y), frame=12, crop=(190, 0, 350, 90))
    for m in (1, 2, 3):
        preview(f'{out}_small{m}.png', None, small_sprites(m), BOARDER_XY, crop=(80, 20, 270, 70))
    w, lab = assemble(); print(len(w), 'mots', hex(w[0][0]), '..', hex(w[-1][0]), {k: hex(v) for k, v in lab.items() if k.startswith('hm')})
