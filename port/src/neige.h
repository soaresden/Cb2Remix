/* Neige du sol redessinée (neige.c) : chaque texture de neige reconnue (fx_classify) est redessinée NEIGE_F fois plus
 * fine, avec ses mipmaps, à partir des texels lus dans la mémoire vidéo (disque du joueur : rien n'est stocké). */
#ifndef NEIGE_H
#define NEIGE_H
#include "psx.h"

#define NEIGE_F 16                      /* points fins par texel (niveau 0) */
#define NEIGE_L 4                       /* log2(NEIGE_F) : niveaux 0..NEIGE_L (NEIGE_L : un point par texel) */
#define NEIGE_B 32                      /* bloc calculé d'un coup : 32 x 32 texels d'une page */
#define NEIGE_M 2                       /* marge lue autour du bloc (texels) */
#define NEIGE_SRC (NEIGE_B + 2 * NEIGE_M)
/* niveaux 0..4 d'un bloc : 16, 8, 4, 2, 1 point(s) par texel ; décalage de chacun dans le bloc */
#define NEIGE_N0 (NEIGE_B * NEIGE_F * NEIGE_B * NEIGE_F)
#define NEIGE_PX (NEIGE_N0 + NEIGE_N0 / 4 + NEIGE_N0 / 16 + NEIGE_N0 / 64 + NEIGE_N0 / 256)
static const int neige_off[NEIGE_L + 1] = { 0, NEIGE_N0, NEIGE_N0 + NEIGE_N0 / 4, NEIGE_N0 + NEIGE_N0 / 4 + NEIGE_N0 / 16,
                                            NEIGE_N0 + NEIGE_N0 / 4 + NEIGE_N0 / 16 + NEIGE_N0 / 64 };

/* src : texels (couleurs 15 bits, 0 = transparent) du bloc et de sa marge, NEIGE_SRC x NEIGE_SRC, le texel (u0, v0) de
 * la page en (NEIGE_M, NEIGE_M) ; lim : pour chaque texel du bloc (NEIGE_B x NEIGE_B), sa zone u0, u1, v0, v1 dans la page
 * (texture dont il fait partie : la déformation n'en sort pas) ; out : NEIGE_PX points (niveaux 0 à NEIGE_L), chaque niveau rangé par carreaux de
 * 8 x 8 points (neige_idx : un carreau = 128 octets, les points voisins à l'écran restent proches en mémoire) */
void neige_bloc(const u16 *src, const u8 *lim, int u0, int v0, u16 *out);

/* choix du niveau : log2 de la taille d'un point du niveau 0 à l'écran, décalé (réglage « lb », NEIGE_TUNE) */
extern float neige_lb;
/* seuils (0..255) du choix entre deux niveaux, par case (64 x 64, répétés) ; neige_init : avant les premiers blocs */
extern u8 neige_seuil[64 * 64];
void neige_init(void);

/* place du point (x, y) dans un niveau de largeur w points (multiple de 8) */
static inline int neige_idx(int x, int y, int w) { return (((y >> 3) * (w >> 3) + (x >> 3)) << 6) | (y & 7) << 3 | (x & 7); }

#endif
