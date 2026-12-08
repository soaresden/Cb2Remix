/* Têtes des riders redessinées (visages.c) : icônes 16 x 16 à 4 bits remplacées en x2..x4 par le portrait 64 x 64 du
 * menu dont elles sont la réduction. */
#ifndef VISAGES_H
#define VISAGES_H
#include "psx.h"

/* lit les portraits du menu (TITLE/MAIN_SEL.FBD du disque du joueur) ; une fois, le disque ouvert */
void visages_init(void);
/* image 64 x 64 (4 fois plus fine, 0 = transparent) de l'icône 16 x 16 à 4 bits en (u0, v0) de la page (px, py), palette
 * (cx, cy), si c'est la tête d'un rider ; sinon 0. vram : mémoire vidéo lue par le dessin ; pass : lot en cours (cache) */
const u16 *visages_image(const u16 *vram, int px, int py, int cx, int cy, int u0, int v0, u32 pass);
/* portrait 64 x 64 du rider k (bande BOARDER : YAGGI JIN CINDY IRIN JICCHI NICK KELLY BOSS GRAY SNOWMAN), 0 s'il manque */
const u16 *visages_portrait(int k);

#endif
