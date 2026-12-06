# Numéro de version du Remix (« v109 » en petit, en bas à droite de l'écran titre) : tables de port/src/hd2d_version.c.
#
# Le Remix écrit sa version dans les texels de l'image du titre quand son paquet est fait (cb2-remix, remix/title.py,
# sign() : 'v' + VERSION, Liberation Sans de 8 points, gris (130, 130, 130) ramené à la couleur la plus proche de la
# palette, aligné à droite sur x = 312, y = 242). Une recette à empreinte ne marcherait que pour une version : l'exe lit
# donc le numéro dans les texels (hd2d.c, hd2d_version_lit) et le redessine avec les contours de la police.
#
# Ce script écrit, pour les 11 glyphes « v0123456789 » de port/polices/LiberationSans-Regular.ttf (la même police que
# remix/fonts) :
#   - leurs contours (unités de la police, y vers le haut) et leur avance : le dessin vectoriel ;
#   - leur rendu à 8 points par Pillow (comme title.py : alpha 0..255, 8 lignes x 6 colonnes depuis le point de plume,
#     avance de 4 texels) : les modèles de la reconnaissance. C'est un rendu de la police libre, pas une image du jeu.
# Usage : python hd2d_version.py (aucun vidage nécessaire).
import os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from ttf import Font

NL = chr(10)
ICI = os.path.dirname(os.path.abspath(__file__))
POLICE = os.path.join(ICI, '..', 'polices', 'LiberationSans-Regular.ttf')
GLYPHES = 'v0123456789'
TAILLE, MW, MH = 8, 6, 8            # taille de title.py (VER_SIZE) ; modèle : 6 colonnes x 8 lignes depuis la plume


def modele(f, ch):
    m = Image.new('L', (24, 16), 0); ImageDraw.Draw(m).text((8, 0), ch, font=f, fill=255)
    a = np.array(m).astype(int)
    assert not a[:, :8].any() and not a[:, 8 + MW:].any() and not a[MH:].any(), ch
    return a[:MH, 8:8 + MW]


def main():
    font = Font(POLICE); f = ImageFont.truetype(POLICE, TAILLE)
    adv_px = [int(round(f.getlength(c))) for c in GLYPHES]
    assert len(set(adv_px)) == 1, adv_px      # chasse de 4 texels pour tous (avances arrondies par l'optimisation)
    L = ['/* Généré par port/tools/hd2d_version.py : glyphes « v0123456789 » de Liberation Sans (port/polices, licence',
         ' * SIL OFL) pour le numéro de version du Remix sur l\'écran titre (hd2d.c). Contours et rendu de la police libre :',
         ' * aucune image du jeu. */', '#include "hd2d.h"', '']
    pts, cnt, gl = [], [], []
    for c in GLYPHES:
        g = font.cmap[ord(c)]; cs = font.contours(g)
        gl.append((c, font.advance(g), len(pts) // 2, len(cnt), len(cs)))
        for C in cs:
            cnt.append(len(C))
            for x, y, on in C: pts += [int(x) * 2 + (1 if on else 0), int(y)]
    L.append('const short hd2d_vg_pts[] = {')
    L += ['    ' + ', '.join(map(str, pts[k:k + 20])) + ',' for k in range(0, len(pts), 20)]
    L.append('};')
    L.append('const unsigned short hd2d_vg_cnt[] = { %s };' % ', '.join(map(str, cnt)))
    L.append('/* glyphe, avance (unités de la police), premier point, premier contour, nombre de contours */')
    L.append('const Hd2dVGlyphe hd2d_vg[HD2D_VG_N] = {')
    L += ["    { '%s', %d, %d, %d, %d }," % g for g in gl]
    L.append('};')
    L.append('const int hd2d_vg_upem = %d, hd2d_vg_asc = %d, hd2d_vg_pas = %d;' % (font.upem, f.getmetrics()[0], adv_px[0]))
    L.append('/* rendu à %d points (Pillow, comme title.py) : alpha de %d lignes x %d colonnes depuis la plume, ligne 0 = haut de la ligne */' % (TAILLE, MH, MW))
    L.append('const unsigned char hd2d_vg_alpha[HD2D_VG_N][HD2D_VG_MH][HD2D_VG_MW] = {')
    for c in GLYPHES:
        a = modele(f, c)
        L.append('    { ' + ', '.join('{ ' + ', '.join('%3d' % v for v in r) + ' }' for r in a) + ' },   /* %s */' % c)
    L.append('};')
    out = os.path.join(ICI, '..', 'src', 'hd2d_version.c')
    open(out, 'w', encoding='utf-8', newline=NL).write(NL.join(L) + NL)
    print(out, len(pts) // 2, 'points', len(cnt), 'contours')


if __name__ == '__main__':
    main()
