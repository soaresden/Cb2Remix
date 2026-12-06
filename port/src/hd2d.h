/* Textes redessinés : éléments 2D du jeu refaits en vectoriel (recettes de port/tools/hd2d.py). */
#ifndef HD2D_H
#define HD2D_H
typedef struct {
    unsigned sum;                 /* empreinte des couleurs décodées de l'élément (FNV-1a sur les texels) */
    short w, h;                   /* taille de l'élément en texels */
    const short *pts;             /* points des contours : x * 2 + (1 si sur la courbe), y ; en 1/32 de texel */
    const unsigned short *cnt;    /* nombre de points de chaque contour */
    short ncont;
    const unsigned short *rows;   /* couleur de remplissage de chaque ligne de texels (bandes, dégradés) */
    unsigned short shadow;        /* couleur de l'ombre et du contour */
    signed char sdx, sdy;         /* décalage de l'ombre en texels */
    unsigned char orad;           /* rayon du contour en 1/16 de texel */
    signed char wgt;              /* graisse : remplissage grossi (+) ou aminci (-) en 1/16 de texel */
    short ew, eh, ox, oy;         /* élément porteur : taille, et position de la zone w x h dedans. Recette entière : ew = w,
                                     eh = h, ox = oy = 0. Recette partielle (texte incrusté dans une image : « Now Loading »,
                                     REMIX du titre) : l'empreinte porte sur la partie de la zone qui tombe dans l'élément
                                     (la zone peut déborder : texte à cheval sur deux images), le reste de l'image est gardé */
} Hd2dRecette;
extern const Hd2dRecette hd2d_recettes[];
extern const int hd2d_nrecettes;
typedef struct {                  /* colonne du HUD (correction d'affichage : le jeu ne change pas) : sur la ligne d'une
                                     étiquette ancre (recette sum, w x h), les cases cw x ch posées à x + dx + k pas
                                     (k < n) sont décalées de decal texels (valeurs SECT1-3 alignées sur celle de TIME) */
    unsigned sum; short w, h; short cw, ch, dx, pas, n, decal;
} Hd2dColonne;
extern const Hd2dColonne hd2d_colonnes[];
extern const int hd2d_ncolonnes;
int hd2d_find(unsigned sum, int w, int h);                 /* indice de la recette, -1 si aucune */
const unsigned short *hd2d_image(int i, int F);            /* image (w F x h F, couleurs 15 bits, 0 = transparent) */
int hd2d_partiels(const int **out);                        /* indices des recettes partielles (calculés une fois) */
extern const unsigned hd2d_chasse[];                       /* empreintes des glyphes de la petite police (chasse fixe de 8) */
extern const int hd2d_nchasse;
int hd2d_chasse_encre(int i, float *l, float *r);          /* 1 si la recette i en est un ; bords de son encre (texels) */
extern const unsigned hd2d_chasse8[];                      /* empreintes des glyphes de la police système (cases 8 x 8) */
extern const int hd2d_nchasse8;
int hd2d_chasse8_encre(int i, float *l, float *r);         /* idem pour la police système (2 : trait plat, - _) */
/* Numéro de version du Remix sur l'écran titre (« v109 », écrit dans les texels par cb2-remix remix/title.py) : lu dans
 * les texels (glyphes « v0123456789 » reconnus d'après leur rendu par la police, hd2d_version.c) et redessiné avec les
 * contours de la même police libre. Marche pour toute version sans recette nouvelle. */
#define HD2D_VG_N 11
#define HD2D_VG_MH 8
#define HD2D_VG_MW 6
typedef struct { char ch; short adv, pt0, c0, nc; } Hd2dVGlyphe;
extern const Hd2dVGlyphe hd2d_vg[HD2D_VG_N];
extern const short hd2d_vg_pts[];
extern const unsigned short hd2d_vg_cnt[];
extern const int hd2d_vg_upem, hd2d_vg_asc, hd2d_vg_pas;
extern const unsigned char hd2d_vg_alpha[HD2D_VG_N][HD2D_VG_MH][HD2D_VG_MW];
typedef struct {
    char txt[8];                  /* « v109 » */
    int px, ty;                   /* plume du « v » et haut de la ligne (ligne 0 des modèles), en texels de la zone lue */
    int x0, y0, x1, y1;           /* encre (bornes comprises) */
    unsigned short fill;          /* gris plein, mesuré sur les texels (couleur à couverture entière) */
    int err;                      /* texels d'encre différents du rendu attendu */
} Hd2dVersion;
int hd2d_version_lit(const unsigned short *t, int w, int h, Hd2dVersion *v);   /* 1 si la zone w x h ne porte que ce numéro */
/* recette du numéro lu dans la zone posée en (zx, zy) d'un élément ew x eh : indice virtuel (hd2d_nrecettes, à lire
 * par hd2d_recette ; hd2d_image le dessine) */
int hd2d_version_recette(const Hd2dVersion *v, int zx, int zy, int ew, int eh);
const Hd2dRecette *hd2d_recette(int i);                    /* recette i (les indices virtuels compris) */
#endif
