/* Journal général du portage (journal.c) : cb2native.log à côté de l'exe, utile au joueur (« en cas de problème,
 * envoyez cb2native.log ») comme aux essais. Horodaté (date à l'ouverture, puis secondes et image du jeu), écrit par
 * blocs et vidé chaque seconde ; on garde les 3 dernières sessions (cb2native.log, .1.log, .2.log), coupé à 5 Mo.
 * Compteur d'images (F3, ligne « Compteur d'images (FPS) » du menu F1) : mesures faites ici, dessin dans main.c. */
#ifndef JOURNAL_H
#define JOURNAL_H
#include <stdio.h>

extern int journal_off;                       /* journal=0 dans cb2native.ini : rien n'est écrit */
void journal_ouvre(const char *path);         /* ouvre (et décale les anciens journaux) ; sans effet si journal_off */
void journal(const char *fmt, ...);           /* une ligne (sans le \n) : « [  12.34 s | image 5480] texte » ; aussi
                                               * depuis d'autres fils (manettes : journal("manette : ...")) */
void journal_vide(void);                      /* écrit tout de suite ce qui attend */
void journal_ferme(void);                     /* résumé (durée, images, FPS moyen, lags) et fermeture */
FILE *journal_fichier(void);                  /* pour les modules qui écrivent eux-mêmes leurs lignes (0 si fermé) */
void journal_fichier_texte(const char *titre, const char *path);   /* recopie un petit fichier texte (le .ini) */

/* suivi, une fois par VBlank (fenêtre et tests) : changements d'écran (overlay du jeu) et de mode de jeu */
void journal_vblank(void);
const char *journal_ecran(void);              /* nom de l'overlay chargé (« FREE.BIN »…), « ? » si inconnu */

/* mesures des images affichées (une par image montrée ; pause : menu ouvert, accéléré, chargement d'état) */
void journal_image(double now_ms, int pause);
void journal_options(const char *txt);        /* réglages actifs, rappelés à chaque lag */
typedef struct { float fps, pire_ms, jeu_fps; int ok; } JournalFps;
JournalFps journal_fps(void);                 /* images affichées par seconde (sur 0,5 s), pire image de la dernière
                                               * seconde (ms), images du jeu par seconde (25 ou 50 en PAL) */

/* chien de garde (fenêtre) : un fil à part note « GEL » au journal quand la boucle principale ne progresse plus depuis
 * plus de 3 s (étape en cours, dernier événement reçu, état donné par etat() : écran, pc, menu F1…), puis toutes les
 * 10 s tant que ça dure, et la reprise ; il vide aussi le journal chaque seconde (rien de perdu si le processus est
 * tué ou fermé de force). */
void journal_chien(void (*etat)(char *buf, size_t n));
void journal_progres(void);                   /* la boucle principale avance (à chaque tour) */
void journal_etape(const char *etape);        /* où en est le fil principal (chaîne constante) */
void journal_evenement(const char *fmt, ...); /* dernier événement reçu (touche, manette, menu, fenêtre) */
#endif
