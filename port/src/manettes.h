#ifndef MANETTES_H
#define MANETTES_H
/* Manettes (manettes.c) : XInput, DualSense et DualShock 4 en HID brut (USB et Bluetooth), autres manettes par winmm.
 * Détection et branchement à chaud (fil à part, toutes les 2 s), correspondance des touches par type de manette
 * (onglet MANETTES du menu, cb2native.ini). */
#include "menu.h"

/* sources : boutons et directions d'une manette, dans un ordre commun à tous les types (bit = 1 << source) */
enum { S_SUD, S_EST, S_OUEST, S_NORD, S_L1, S_R1, S_L2, S_R2, S_SELECT, S_START, S_L3, S_R3, S_HOME, S_PAVE, S_MICRO,
       S_HAUT, S_BAS, S_GAUCHE, S_DROITE, S_SGH, S_SGB, S_SGG, S_SGD, S_SDH, S_SDB, S_SDG, S_SDD,
       S_FNG, S_FND, S_PALG, S_PALD, S_B13 = 32, S_N = 52 };
#define SB(s) (1ull << (s))
enum { MT_DUALSENSE, MT_DS4, MT_XINPUT, MT_GENERIQUE, MT_N };   /* une correspondance par type */

/* rapport d'entrée HID d'une DualSense (type MT_DUALSENSE) ou d'une DualShock 4 (MT_DS4) -> sources.
 * bt : manette en Bluetooth. Renvoie 1 (rapport complet), 2 (rapport simplifié du Bluetooth) ou 0 (rapport ignoré). */
int manettes_analyse(int type, int bt, const u8 *r, int n, u64 *src);
u16 manettes_vers_ps1(int type, u64 src);          /* sources -> boutons PS1 (bits de pad_buttons) */
int manettes_test(void);                           /* --test-manettes : analyseur, correspondance, .ini ; 0 si tout va */

typedef struct { u16 p1, p2; int p2_on; int menu, classic, etat; int keys[16], nkeys; } PadFrame;
void manettes_demarre(void (*note)(const char *));  /* fenêtre : fil de détection ; note() = bandeau à l'écran */
void manettes_lit(PadFrame *f, int menu_open);
int  manettes_menu_lines(MenuLine *out);
void manettes_menu_input(int line, int key);
int  manettes_capture(void);                       /* reconfiguration en cours (le menu ne bouge plus) */
void manettes_capture_stop(void);
int  manettes_ini(const char *l);
void manettes_ini_save(FILE *f);
#endif
