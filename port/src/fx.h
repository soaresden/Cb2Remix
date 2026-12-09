/* Effets de rendu dans l'image agrandie (x2 à x4) : neige du sol reconnue (redessinée par neige.c) et éclairage plus
 * réaliste (fx.c). Rien ne touche la mémoire vidéo d'origine ni l'état du jeu : l'éclairage lit un tampon
 * d'informations par pixel (profondeur, matière) rempli en même temps que l'image agrandie, puis retouche l'image
 * affichée (couleurs 24 bits). */
#ifndef FX_H
#define FX_H
#include "psx.h"

extern int fx_snow, fx_light;          /* réglages du menu (0 : coupé) */
extern int fx_speed;                   /* sensation de vitesse (vitesse.c) : demande aussi le tampon d'informations */

/* ce que le GTE sait d'un sommet de polygone (position exacte) */
typedef struct { float vx, vy, vz, m[3]; int ok; } FxV;
                                       /* vx, vy, vz : position dans l'espace de la caméra (gardée telle quelle par les
                                        * images interpolées) ; m : coordonnées dans le modèle ; ok : connu */

/* polygone tel que le jeu l'envoie, pour le classer (neige ou pas) */
typedef struct {
    int textured, raw, semi, gouraud, pg_x, pg_y, pg_depth, clut_x, clut_y, tw;
    int u[3], v[3], r[3], g[3], b[3];
    int has3d;                         /* tous les sommets ont une profondeur et des coordonnées dans le modèle */
} FxPoly;
int fx_classify(const FxPoly *p);      /* 1 : neige, 0 : autre */
/* écriture dans la mémoire vidéo d'origine (gpu.c) : les textures des pages touchées seront revérifiées ;
 * fx_vread change quand fx.c lit les dates des carreaux (le dessin doit alors être noté de nouveau) */
void fx_vram_dirty(int x, int y, int w, int h);
extern u32 fx_vread;

/* tampon d'informations d'une cible agrandie, un élément par pixel */
typedef struct { float *w; u32 *info; int S; u32 gen; } FxG;   /* gen : change à chaque dessin */
#define FX_3D   0x80000000u            /* profondeur connue (w = 1/z) */
#define FX_SNOW 0x40000000u            /* neige (l'occlusion la teinte un peu de bleu) */
#define FX_OBJ  0x10000000u            /* objet à petite échelle (rider, planche) : pas d'occlusion sur lui */
#define FX_SKY  0x08000000u            /* ciel (dôme autour de la caméra) : à l'infini, w = 0 */
extern FxG *fx_cur;                    /* cible du lot en cours (NULL : pas d'effet) */
void fx_begin(const u16 *buf, int S);  /* avant de dessiner un lot dans buf ; fx_cur = son tampon ou NULL */
void fx_end(void);
void fx_clear_rect(const u16 *buf, int S, int x, int y, int w, int h);   /* pixels d'origine posés tels quels */

/* triangle : préparé une fois, puis un appel par pixel dessiné. (dx, dy) : pixel relatif au coin (X1, Y1) ;
 * w, A, B, inv : fonctions d'arêtes du rasteriseur de gpu.c en ce coin (aire = 1 / inv). */
typedef struct {
    int mode;                          /* 0 : effacer (2D), 1 : profondeur (info), 3 : ciel */
    u32 info;
    double q0, qx, qy;                 /* 1/z */
} FxTri;
void fx_tri_begin(FxTri *t, const float z[3], const FxV *v[3], int mat, const s64 w[3], const s64 A[3], const s64 B[3], double inv);
#define FX_TR 64                       /* tranches au plus (gpu.c, gpu_rows) */
void gpu_rows(int t, int N, int *y0, int *y1);   /* lignes de la tranche t sur N (gpu.c) */

static inline void fx_px(FxG *G, const FxTri *t, size_t i, int dx, int dy, int semi) {
    if (semi) return;                  /* transparences (ombres, éclaboussures) : on garde ce qui est dessous */
    if (!t->mode) { G->w[i] = 0; G->info[i] = 0; return; }
    if (t->mode == 3) { G->w[i] = 0; G->info[i] = FX_SKY; return; }
    G->w[i] = (float)(t->q0 + t->qx * dx + t->qy * dy);
    G->info[i] = t->info;
}
static inline void fx_clr(FxG *G, size_t i, int n) { for (int k = 0; k < n; k++) { G->w[i + k] = 0; G->info[i + k] = 0; } }

/* image affichée (couleurs 0xRRGGBB, W x H) tirée de buf à l'échelle S depuis le pixel agrandi (X, Y) */
void fx_post(u32 *fb, const u16 *buf, int S, int X, int Y, int W, int H);
/* tampon d'informations de l'image tirée de buf (vitesse.c), NULL s'il n'est pas tenu à jour */
const FxG *fx_info(const u16 *buf, int S);

void gpu_parallel(void (*f)(int t, int N));   /* gpu.c : fait f sur tous les cœurs */
#endif
