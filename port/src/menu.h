#ifndef MENU_H
#define MENU_H
#include "psx.h"
#include <stdio.h>

typedef struct { int fullscreen, aspect, smooth, volume, scale, res, subpix, persp, interp, hdtex, hd2d, skip_intro, jauge, music, snow, light, remix_menu, arbres, speed, tissus, soustitres, fps, apercu, gps, assistant; } Settings;   /* aspect : 0 auto, 1 4:3, 2 16:9 ; scale 0..3 = fenêtre ; res 0..3 = rendu x1..x4 ; subpix : sommets précis ; persp : perspective des textures ; interp : images interpolées ; hdtex : textures lissées ; hd2d : textes redessinés ; skip_intro : démarrage à l'écran titre ; jauge : jauge de charge des figures ; music : musiques de l'autre version ; snow : neige du sol redessinée (neige.c) ; light : éclairage réaliste ; remix_menu : entrée REMIX du menu du jeu visible (0 : cachée, le menu F1 la remplace) ; arbres : arbres redessinés (arbres.c) ; speed : sensation de vitesse (neige dans la figure) ; tissus : tissus HD des costumes des riders (costumes.c) ; soustitres : phrases du commentateur en bas de l'écran (soustitres.c) ; fps : compteur d'images (F3, main.c) ; apercu : aperçu des parcours (apercu_parcours.c) 0 image du parcours, 2 photo d'origine (1, ancien survol animé : relu comme 0) ; gps : carte du tracé à venir en course (gps.c, F4) ; assistant : assistant du Half-pipe pendant la pause (assistant_hp.c) */
extern Settings cfg;
extern char cfg_music_path[700];      /* disque des musiques de l'autre version (musiques_de= dans le .ini) */
extern int menu_open, menu_tab, menu_cursor;
extern int menu_action;           /* demandé depuis le menu (onglet JEU) : 1 sauvegarde rapide, 2 la recharger */

/* Une ligne du menu F1. Sans liste (nv = 0) : value seule (information, touche, action). Avec liste (nv > 0) : toutes les
 * valeurs côte à côte (v[0..nv-1], textes gardés pour les MENU_NV premières), la choisie (cur) encadrée ; celle du jeu
 * d'origine (orig) en blanc dans la police du menu, les autres (ajoutées par le Remix ou le portage) dans la police et la
 * couleur du Remix ; orig = -1 : réglage du PC (fenêtre, volume, manettes), toutes en blanc. nouveau : ligne absente du
 * jeu d'origine (GPS, compteur...), libellé dans le style du Remix. jauge : les nv crans en barre (volume), value à côté.
 * value reste la valeur choisie en texte (journal). */
#define MENU_NV 8
typedef struct {
    char label[64]; char value[40];
    signed char nv, cur, orig;
    unsigned char nouveau, jauge;
    char v[MENU_NV][40];        /* 40 : « Tree in Blue then in green validated » (sapins du secret) */
} MenuLine;
#define MENU_NL 24           /* lignes au plus dans un onglet (ÉCRAN en a 11) */
void menu_valeurs(MenuLine *l, int nv, int cur, int orig, const char *const *v);   /* liste des valeurs ; value = v[cur] */
enum { MK_UP, MK_DOWN, MK_LEFT, MK_RIGHT, MK_OK, MK_BACK, MK_TAB_PREV, MK_TAB_NEXT };

void menu_init(int has_remix);
int  menu_ntabs(void);
int  menu_tab_manettes(void);      /* onglet MANETTES (manettes.c) */
int  menu_tab_perso(void);         /* onglet PERSO : tenues perso (custom.c) */
int  menu_tab_jeu(void);           /* onglet JEU (intro, jauge, sauvegarde rapide...) */
int  menu_tab_apercu(void);        /* 1 si l'onglet en cours montre l'aperçu « sans / avec » (ÉCRAN, GRAPHISMES) */
int  menu_option(void);            /* option de la ligne choisie (ÉCRAN... JEU) : clé de apercu_maj ; -1 sinon */
const char *menu_tab_name(int t);
int  menu_lines(MenuLine *out);
int  menu_input(int key);
int  remix_widescreen(void);
int  sapins_gps_mode(void);       /* GPS : sapins du secret (0 bleus puis verts, 1 bleus, 2 rien) */
int  sapins_secret_ok(void);      /* secret de Bear in the Forest débloqué */
int  sapins_mod_free(void);       /* FREE.BIN du disque colore lui-même les sapins (mod du Remix, remix/bearsecret.py) */
void remix_wide_tick(void);       /* à chaque VBlank : matrice 16:9 du Remix remise si l'option est allumée */
void remix_hide_tick(void);       /* à chaque VBlank : l'entrée REMIX du menu des modes cachée (si cfg.remix_menu == 0) */
void settings_load(const char *dir);
void settings_save(void);


/* version du disque (version.c) */
enum { CB2_EUROPE, CB2_USA, CB2_AUTRE };
extern int cb2_version; extern u32 cb2_ovl;
void version_detect(const char *disc);
const char *version_name(int v);
const char *const *version_bios(void);
int  version_music_apply(void);
void version_set_exe_dir(const char *dir);
const char *version_music_label(void);
const char *version_music_autre(void);   /* la valeur « musiques de l'autre version » du menu, que l'option soit allumée ou non */
int  version_other_open(void);

/* contenus de l'autre version : écran titre, panneaux, musique de chargement (regions.c, onglets SON et JEU) */
void regions_apply(void);
int  regions_menu_lines(MenuLine *out);
void regions_menu_toggle(int line);
int  regions_ini(const char *k, int v);
void regions_ini_save(FILE *f);

#endif
