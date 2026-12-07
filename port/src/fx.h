/* Effets de rendu dans l'image agrandie (x2 à x4) : neige poudreuse et éclairage plus réaliste (fx.c).
 * Rien ne touche la mémoire vidéo d'origine ni l'état du jeu : les effets lisent un tampon d'informations par pixel
 * (profondeur, matière, ombrage de la neige) rempli en même temps que l'image agrandie, puis retouchent l'image
 * affichée (couleurs 24 bits). */
#ifndef FX_H
#define FX_H
#include "psx.h"

extern int fx_snow, fx_light;          /* réglages du menu (0 : coupé) */
extern int fx_speed;                   /* sensation de vitesse (vitesse.c) : demande aussi le tampon d'informations */

/* ce que le GTE sait d'un sommet de polygone (position exacte) */
typedef struct { float vx, vy, vz, m[3]; int ok; float pc[3]; int ps; } FxV;
                                       /* vx, vy, vz : position dans l'espace de la caméra (gardée telle quelle par les
                                        * images interpolées) ; m : coordonnées dans le modèle ; ok : connu ;
                                        * pc, ps (premier sommet d'un triangle de neige, fx_fix) : caméra dans le repère
                                        * de son morceau de décor (unités de la caméra), image du jeu notée + 1 (0 : inconnu) */

/* polygone tel que le jeu l'envoie, pour le classer (neige ou pas) */
typedef struct {
    int textured, raw, semi, gouraud, pg_x, pg_y, pg_depth, clut_x, clut_y, tw;
    int u[3], v[3], r[3], g[3], b[3];
    int has3d;                         /* tous les sommets ont une profondeur et des coordonnées dans le modèle */
} FxPoly;
int fx_classify(const FxPoly *p);      /* 1 : neige, 0 : autre */
extern u16 fx_snow_moy;                /* après fx_classify : texture de neige, 0x8000 | sa table de teinte (0 : pas de la neige ;
                                        * 0x8000 seul : sans table) */
/* texel tx de la texture de neige id (fx_snow_moy), aux UV (fu, fv), couleur des sommets r, g, b (128 = 1), au pixel
 * (X, Y) de l'image agrandie -> couleur 15 bits : niveau local de la texture (blocs de 8 x 8 texels interpolés)
 * + part nc de l'écart des texels à ce niveau (fx.c).
 * q : les 4 texels autour du point (UV - 0,5), mêlés selon (bx, by) : plus de carrés quand un texel couvre plusieurs
 *     pixels ; NULL : texel tx seul.
 * wr : part gardée de cet écart (1 : texels de 2 pixels ou plus, 0 : moins d'un pixel ; il s'efface alors vers le niveau
 *      local, la teinte moyenne reste la même : pas de grouillement au loin).
 * fr : non NULL : la couleur est arrondie au 1/8 de pas de 5 bits, la fraction (3 bits par couleur) va dans *fr
 *      (bits FX_FRAC du tampon d'informations, ajoutée à l'image 24 bits par fx_post) ; NULL : tramage 4 x 4. */
/* écriture dans la mémoire vidéo d'origine (gpu.c) : les tables de teinte des pages touchées seront revérifiées ;
 * fx_vread change quand fx.c lit les dates des carreaux (le dessin doit alors être noté de nouveau) */
void fx_vram_dirty(int x, int y, int w, int h);
extern u32 fx_vread;
#define FX_NB 32
#define FX_NTN 256   /* (puissance de 2 : le modulo de chaque pixel de neige est un masque) */
extern float fx_nbase[FX_NTN][FX_NB * FX_NB][3], fx_nk;   /* par bloc de 8 x 8 texels : niveau local */
#define FX_FRAC_SH 16
#define FX_FRAC (0x1ffu << FX_FRAC_SH)
static inline u16 fx_neige_tx(int id, u16 tx, const u16 *q, float bx, float by, float wr, double fu, double fv, float r, float g, float b, int raw, int X, int Y, u32 *fr) {
    static const float BAY[16] = { 0.5f, 8.5f, 2.5f, 10.5f, 12.5f, 4.5f, 14.5f, 6.5f, 3.5f, 11.5f, 1.5f, 9.5f, 15.5f, 7.5f, 13.5f, 5.5f };
    const float (*B)[3] = fx_nbase[((id & 0x7fff) - 1) % FX_NTN];
    float gx = (float)fu * 0.125f - 0.5f, gy = (float)fv * 0.125f - 0.5f;
    gx = gx < 0 ? 0 : gx > FX_NB - 1 ? FX_NB - 1 : gx; gy = gy < 0 ? 0 : gy > FX_NB - 1 ? FX_NB - 1 : gy;
    int i0 = (int)gx, j0 = (int)gy, i1 = i0 < FX_NB - 1 ? i0 + 1 : i0, j1 = j0 < FX_NB - 1 ? j0 + 1 : j0;
    float ax = gx - (float)i0, ay = gy - (float)j0, k = fx_nk * wr;
    const float *c00 = B[j0 * FX_NB + i0], *c10 = B[j0 * FX_NB + i1], *c01 = B[j1 * FX_NB + i0], *c11 = B[j1 * FX_NB + i1];
    float col[3] = { r, g, b }, w00 = (1 - bx) * (1 - by), w10 = bx * (1 - by), w01 = (1 - bx) * by, w11 = bx * by;
    int o[3]; u32 f = 0;
    for (int c = 0; c < 3; c++) {
        int sh = c * 5;
        float top = c00[c] + (c10[c] - c00[c]) * ax, bot = c01[c] + (c11[c] - c01[c]) * ax;
        float v = top + (bot - top) * ay;
        if (k > 0) {
            float t = q ? (float)((q[0] >> sh) & 31) * w00 + (float)((q[1] >> sh) & 31) * w10 + (float)((q[2] >> sh) & 31) * w01 + (float)((q[3] >> sh) & 31) * w11
                        : (float)((tx >> sh) & 31);
            v += k * (t - v);
        }
        if (!raw) v *= col[c] * (1.0f / 128);
        if (fr) { int n = (int)(v * 8 + 0.5f); n = n < 0 ? 0 : n > 255 ? 255 : n; o[c] = n >> 3; f |= (u32)(n & 7) << (FX_FRAC_SH + 3 * c); }
        else { int n = (int)(v + BAY[(Y & 3) * 4 + (X & 3)] * (1.0f / 16)); o[c] = n < 0 ? 0 : n > 31 ? 31 : n; }
    }
    if (fr) *fr = f;
    return (u16)((tx & 0x8000) | o[0] | o[1] << 5 | o[2] << 10);
}
/* triangle de neige (sommets connus), dans l'ordre où le jeu les envoie ; tag : image du jeu. Un triangle cohérent
 * (même repère du modèle pour ses trois sommets) note le passage caméra -> modèle de son morceau de décor ; un triangle
 * à cheval sur deux morceaux voit ses coordonnées du modèle refaites dans le repère de l'un d'eux. */
void fx_fix(FxV *v0, FxV *v1, FxV *v2, u32 tag);

/* tampon d'informations d'une cible agrandie, un élément par pixel */
typedef struct { float *w; u32 *info; u8 *sh; int S; u32 gen; } FxG;   /* gen : change à chaque dessin ; sh : éclairage du
                                       * jeu d'un pixel de neige (luminance des couleurs de sommets, 128 = 1), lissé par fx_post */
#define FX_3D   0x80000000u            /* profondeur connue (w = 1/z) */
#define FX_SNOW 0x40000000u            /* neige : octet 0 = ombrage (128 = 1), octet 1 = paillette */
#define FX_OBJ  0x10000000u            /* objet à petite échelle (rider, planche) : pas d'occlusion sur lui */
#define FX_SKY  0x08000000u            /* ciel (dôme autour de la caméra) : à l'infini, w = 0 */
extern FxG *fx_cur;                    /* cible du lot en cours (NULL : pas d'effet) */
void fx_begin(const u16 *buf, int S);  /* avant de dessiner un lot dans buf ; fx_cur = son tampon ou NULL */
void fx_end(void);
void fx_clear_rect(const u16 *buf, int S, int x, int y, int w, int h);   /* pixels d'origine posés tels quels */

/* triangle : préparé une fois, puis un appel par pixel dessiné. (dx, dy) : pixel relatif au coin (X1, Y1) ;
 * w, A, B, inv : fonctions d'arêtes du rasteriseur de gpu.c en ce coin (aire = 1 / inv). */
typedef struct {
    int mode;                          /* 0 : effacer (2D), 1 : profondeur (info), 2 : neige, 3 : ciel */
    u32 info;
    double q0, qx, qy;                 /* 1/z */
    double m0[3], mx[3], my[3];        /* m/z */
    float n[3], c[3], L[3];           /* verticale (côté caméra), caméra, soleil (dans le modèle) */
    float k;                           /* échelle modèle -> caméra (le bruit est réglé en unités de la caméra) */
    float o[3];                        /* décalage de son morceau de décor dans le repère commun (fx_fix) */
    float fpk;                         /* unités de la caméra par pixel agrandi, par unité de profondeur */
    int X1, Y1;                        /* coin du triangle (neige différée) */
} FxTri;
void fx_tri_begin(FxTri *t, const float z[3], const FxV *v[3], int mat, const s64 w[3], const s64 A[3], const s64 B[3], double inv, int S);
u32 fx_snow_px(const FxTri *t, double q, int dx, int dy);
/* neige différée : le triangle est rangé (cœur t) et ses pixels ne notent que son numéro ; fx_resolve calcule à la fin
 * du lot les seuls pixels restés visibles (le décor se recouvre beaucoup) */
#define FX_DEF 0x20000000u             /* (numéro du triangle : bits 0..13, FX_FRAC restent libres) */
#define FX_TR 64                       /* tranches au plus (gpu.c, gpu_rows) */
void gpu_rows(int t, int N, int *y0, int *y1);   /* lignes de la tranche t sur N (gpu.c) */
void fx_defer(FxTri *f, int t, int X1, int Y1, int X2, int Y2);
void fx_resolve(int t, int N);

/* fr : fraction de la couleur (bits FX_FRAC, fx_neige_tx), 0 pour les autres pixels */
static inline void fx_px(FxG *G, const FxTri *t, size_t i, int dx, int dy, int semi, u32 fr) {
    if (semi) return;                  /* transparences (ombres, éclaboussures) : on garde ce qui est dessous */
    if (!t->mode) { G->w[i] = 0; G->info[i] = 0; return; }
    if (t->mode == 3) { G->w[i] = 0; G->info[i] = FX_SKY; return; }
    double q = t->q0 + t->qx * dx + t->qy * dy;
    G->w[i] = (float)q;
    G->info[i] = (t->mode == 2 ? fx_snow_px(t, q, dx, dy) : t->info) | fr;
}
static inline void fx_clr(FxG *G, size_t i, int n) { for (int k = 0; k < n; k++) { G->w[i + k] = 0; G->info[i + k] = 0; } }

/* image affichée (couleurs 0xRRGGBB, W x H) tirée de buf à l'échelle S depuis le pixel agrandi (X, Y) */
void fx_post(u32 *fb, const u16 *buf, int S, int X, int Y, int W, int H);
/* tampon d'informations de l'image tirée de buf (vitesse.c), NULL s'il n'est pas tenu à jour */
const FxG *fx_info(const u16 *buf, int S);

void gpu_parallel(void (*f)(int t, int N));   /* gpu.c : fait f sur tous les cœurs */
#endif
