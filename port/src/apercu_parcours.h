/* Aperçu des parcours (apercu_parcours.c) : vue du vrai parcours à la place de la photo du parcours ou de l'épreuve,
 * fabriquée par un processus enfant (--fabrique-apercu) et gardée dans apercus\ à côté de l'exe. */
#ifndef APERCU_PARCOURS_H
#define APERCU_PARCOURS_H
#include "psx.h"
extern int gpu_sans_hud;                    /* gpu.c : l'interface (2D après la 3D) n'est pas dessinée dans l'image agrandie */
extern int apc_pc_on;                       /* main.c (run_frame) : appeler apercu_parcours_pc avant chaque bloc */
void apercu_parcours_pc(void);
int  apercu_parcours_vue(const char *arg);  /* essais : --vue-parcours F0-F1:droite,haut,avant,lacet,tangage[:pose 2] */

/* cache : --apercu-sortie F0-F1:fichier.apc (essais), --apercu-cache dossier */
extern int apc_actif, apc_mode, apc_f0, apc_f1;
int  apercu_parcours_sortie(const char *arg);
void apercu_parcours_ajoute(const u32 *fb, int w, int h);
int  apercu_parcours_ferme(void);
void apercu_parcours_cache(const char *dir);
void apercu_parcours_init(const char *exe_dir, const char *disque, const char *bios);   /* fenêtre : apercus\ */
void apercu_parcours_mode(int m);           /* 1 image, 2 survol animé, 0 photo d'origine (menu F1) */
int  apercu_parcours_taille(int w, int h);
const u16 *apercu_parcours_image(const u16 *tex, int w, int h, int *F);
void apercu_parcours_tick(int en_course);  /* à chaque VBlank (fenêtre) : fabrique en fond les vues qui manquent */

/* fabrication (processus enfant) : --fabrique-apercu fichier[:survol] */
int  apercu_fab_debut(const char *arg, int *frames);
void apercu_fab_dossier(const char *dir);
u16  apercu_fab_pad(int f);
int  apercu_fab_vblank(int f, int en_course);   /* 1 : x4 maintenant, 2 : fini, 3 : image d'essai, -1 : échec */
void apercu_fab_png(char *buf, int n);
#endif
