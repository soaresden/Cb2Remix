/* Aperçu des parcours (prototype, apercu_parcours.c) : vue du vrai parcours à la place de la photo du parcours. */
#ifndef APERCU_PARCOURS_H
#define APERCU_PARCOURS_H
#include "psx.h"
extern int gpu_sans_hud;                    /* gpu.c : l'interface (2D après la 3D) n'est pas dessinée dans l'image agrandie */
int apercu_parcours_vue(const char *arg);   /* test : --vue-parcours F0-F1:droite,haut,avant,lacet,tangage[:pose 2] */

/* cache : --apercu-sortie F0-F1:fichier.apc (fabrication), --apercu-cache dossier (affichage) */
extern int apc_actif;
int  apercu_parcours_sortie(const char *arg);
void apercu_parcours_ajoute(const u32 *fb, int w, int h);
void apercu_parcours_ferme(void);
void apercu_parcours_cache(const char *dir);
int  apercu_parcours_taille(int w, int h);
const u16 *apercu_parcours_image(const u16 *tex, int w, int h, int *F);
#endif
