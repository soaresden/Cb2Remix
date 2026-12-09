/* Menu intégré (F1, ou L3+R3 à la manette) : interrupteurs du Remix en direct et réglages de l'affichage et du son.
 * Les interrupteurs sont ceux de l'écran REMIX du jeu (remix/options.py, v85) : bits du mot 0x80057438 (bit à 1 =
 * coupé, sauf les lignes INV), ligne 32 = bit 15 de 0x80057440. Comme l'écran du jeu (`oap`), les mots du jeu liés à
 * KNOCK RIDERS DOWN et WIDESCREEN 16:9 sont réécrits tout de suite ; les autres mods suivent à la scène suivante
 * (`tap` du Remix à chaque chargement d'overlay). */
#include "menu.h"
#include "journal.h"
#include "ciel.h"
#include "costumes.h"
#include "large.h"
#include "custom.h"
#include "manettes.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

Settings cfg = { 0, 0, 0, 10, 0, 1, 1, 1, 1, 0, 1, 0, 0, 0, 0, 0, 0, 1, 0, 1, .gps = 1, .assistant = 1 };
int menu_open, menu_tab, menu_cursor, menu_action;
char cfg_music_path[700];
static int remix;

#define FLAGS 0x57438
#define SIGNW 0x57440
#define INV ((1u << 5) | (1u << 18))

static const char *LINES[33] = {
    "BIG AIR MASTER JUMP AT MAX", "LIVE HALF-PIPE MARKS", "NOTICE WITH UNLOCK SCREEN", "AIR CONTROL", "KNOCK RIDERS DOWN",
    "WIDESCREEN 16:9", "RACE RADAR LINE", "RACE RANKING", "SPECIAL BOARDS ALWAYS", "NEW HARD+MIRROR CUP",
    "BOSS GRAY SNOWMAN IN COMP", "HIDDEN OUTFITS FOR GIRLS", "CAN MAX RIDERS AND BOARD", "BIG AIR MASTER KEYS SHOWN",
    "PROGRESS PAGE (MENU)", "SKIP QUALIFYING (SELECT)", "JICCHI NICK KELLY PARK ICONS", "FALLS AS A NUMBER",
    "UNLOCK EVERYTHING", "SSX STYLE BOOST", "RETRY ROUND (3 PER CUP)", "SSX STYLE BOOST", "REAR VIEW (O)", "REAR VIEW (O)",
    "REAR VIEW (O)", "REAR VIEW (O)", "REAR VIEW (O)", "AIR CONTROL", "AIR CONTROL", "AIR CONTROL", "AIR CONTROL", "-",
    "SIGNATURE ON TITLE SCREEN" };
/* onglets de l'écran REMIX (UNLOCK EVERYTHING, irréversible, reste dans le jeu) */
static const struct { const char *name; int n; int bits[12]; } TABS[] = {
    { "COMP", 11, { 22, 19, 3, 7, 6, 17, 4, 20, 15, 9, 10 } },
    { "FREE", 4, { 23, 21, 17, 27 } },
    { "AIR", 4, { 13, 0, 24, 28 } },
    { "PIPE", 3, { 1, 25, 29 } },
    { "PARK", 3, { 16, 26, 30 } },
    { "GAME", 7, { 11, 12, 8, 14, 2, 5, 32 } } };
#define NREMIX 6
/* mots du jeu réécrits tout de suite (adresse, mot si ON, mot si OFF, bit) */
static const struct { u32 a, on, off; int bit; } PATCH[] = {
    { 0x80028BF4, 0x27BDFFE0, 0x0801CDC5 /* j 0x80073714 (réponse au choc, overlay SBC2) */, 4 },
    { 0x80028BF8, 0xAFBF001C, 0x00000000, 4 },
    { 0x80059288, 0x00001000, 0x00000C00, 5 } };

static u32 rd32(u32 a) { return *(u32 *)(P->ram + (a & 0x1ffffc)); }
static void wr32(u32 a, u32 v) { *(u32 *)(P->ram + (a & 0x1ffffc)) = v; }

int remix_bit_on(int bit) {
    if (bit == 32) return !(*(u16 *)(P->ram + SIGNW) & 0x8000);
    int set = (rd32(0x80000000 | FLAGS) >> bit) & 1;
    return (INV >> bit & 1) ? set : !set;
}
int remix_widescreen(void) { return remix && remix_bit_on(5); }
/* WIDESCREEN 16:9 du Remix allumé : la matrice élargie (X x 0,75, mot 0x80059288 du mod options) est remise à chaque
 * VBlank si le jeu l'a remise à l'identité. Le mod ne l'écrit qu'aux changements de scène passés par son crochet : la
 * démo lancée depuis l'écran titre tournait avec l'identité (image 4:3 du jeu montrée étirée en 16:9). */
void remix_wide_tick(void) {
    if (remix_widescreen() && rd32(PATCH[2].a) == PATCH[2].on) wr32(PATCH[2].a, PATCH[2].off);
}

/* L'entrée REMIX du menu des modes (mod options du Remix : sous OPTIONS, Bas puis X) fait double emploi avec ce menu :
 * cachée par défaut. Son code (remix/options.py) revient en mémoire avec l'overlay MODE_SEL : à chaque VBlank, ses
 * deux instructions sont retrouvées dans les zones où le Remix met son code (motifs uniques) et neutralisées :
 * « alive = 2 » devient « alive = 0 » (la routine des touches laisse alors tout au jeu : plus d'entrée, plus d'écran)
 * et le dessin de l'étiquette REMIX (jal dlogo) devient le saut vers la sortie (j out) qui le suit. Rien sur le disque. */
void remix_hide_tick(void) {
    if (!remix || cfg.remix_menu) return;
    static const u32 Z[][2] = { { 0x800654A8, 0x8006562C }, { 0x8006F680, 0x8006F71C }, { 0x8006F7C4, 0x8006F83C },   /* MODE_SEL */
                                { 0x8003BD98, 0x8003BE10 }, { 0x80040AA4, 0x80040B0C }, { 0x8003EAC4, 0x8003EB30 },   /* exe */
                                { 0x800123C8, 0x80012448 }, { 0x80083844, 0x80083C00 }, { 0x8005C8B0, 0x8005C968 },
                                { 0x800846A8, 0x80085EA8 } };                                                         /* secteurs 84.. de MODE_SEL */
    for (size_t z = 0; z < sizeof Z / sizeof *Z; z++)
        for (u32 a = Z[z][0]; a + 28 <= Z[z][1]; a += 4) {
            u32 w = rd32(a);
            if (w == 0x24080002 && (rd32(a + 4) >> 16) == 0x3C01 && (rd32(a + 8) >> 16) == 0xAC28) wr32(a, 0x24080000);   /* addiu t0, zero, 2 ; lui at ; sw t0, alive(at) */
            else if (w == 0x240C004C && rd32(a + 4) == 0x240D004C && (rd32(a + 8) >> 26) == 3 && (rd32(a + 24) >> 26) == 2)
                wr32(a + 8, rd32(a + 24));                                                                              /* addiu t4/t5, zero, 76 ; jal dlogo ... j out */
        }
}

static void apply_patches(void) {
    u32 fx = rd32(0x80000000 | FLAGS);
    for (size_t i = 0; i < sizeof PATCH / sizeof *PATCH; i++) {
        u32 want = (fx >> PATCH[i].bit & 1) ? PATCH[i].off : PATCH[i].on, cur = rd32(PATCH[i].a);
        if (cur != want && (cur == PATCH[i].on || cur == PATCH[i].off)) wr32(PATCH[i].a, want);
    }
    /* le processeur relit la mémoire à chaque instruction : pas de cache à vider ici */
}

static void remix_toggle(int bit) {
    if (bit == 32) { *(u16 *)(P->ram + SIGNW) ^= 0x8000; return; }
    wr32(0x80000000 | FLAGS, rd32(0x80000000 | FLAGS) ^ (1u << bit));
    if (bit == 4 || bit == 5) apply_patches();
}

void menu_init(int has_remix) { remix = has_remix; menu_tab = remix ? 0 : NREMIX; }

/* Onglets du portage, rangés par thème (6 décembre 2026) : ÉCRAN (fenêtre, format, résolution, fluidité), GRAPHISMES
 * (ce qui est redessiné ou ajouté, en x2 à x4), SON, JEU, PERSO, MANETTES. Chaque ligne est une option (O_*) ; les 20
 * premières gardent le numéro de leur ancienne ligne de l'onglet AFFICHAGE : c'est la clé de l'aperçu « sans / avec »
 * (apercu.c, apercu_maj). Les clés du .ini ne changent pas. */
enum { O_FULL, O_ASPECT, O_SMOOTH, O_RES, O_SUBPIX, O_PERSP, O_HD2D, O_HDTEX, O_CIEL, O_ARBRES, O_SNOW, O_LIGHT, O_INTERP,
       O_SCALE, O_SPEED, O_LARGE, O_TISSUS, O_SOUSTITRES, O_FPS, O_APERCU,
       O_UNUSED1, O_VOLUME, O_MUSIC, O_UNUSED2, O_SKIP, O_JAUGE, O_SAVE, O_LOAD, O_REMIXMENU,
       O_REG_TITLE, O_REG_PANELS, O_REG_LOADMUS, O_REG_USMUS, O_GPS, O_SAPINS, O_ASSIST };
enum { T_ECRAN = NREMIX, T_GRAPH, T_SON, T_JEU, T_PERSO, T_MANETTES, T_N };
static const signed char ONGLET[4][12] = {
    { O_FULL, O_SCALE, O_ASPECT, O_LARGE, O_RES, O_SMOOTH, O_INTERP, O_FPS, O_SUBPIX, O_PERSP, -1 },
    { O_HD2D, O_HDTEX, O_CIEL, O_ARBRES, O_TISSUS, O_SNOW, O_LIGHT, O_SPEED, -1 },
    { O_VOLUME, O_MUSIC, O_REG_LOADMUS, O_REG_USMUS, O_SOUSTITRES, -1 },
    { O_SKIP, O_JAUGE, O_GPS, O_ASSIST, O_APERCU, O_SAPINS, O_REG_TITLE, O_REG_PANELS, O_REMIXMENU, O_SAVE, O_LOAD, -1 } };

int menu_ntabs(void) { return T_N; }
int menu_tab_manettes(void) { return T_MANETTES; }   /* manettes branchées, touches (manettes.c) */
int menu_tab_perso(void) { return T_PERSO; }         /* tenues perso (custom.c) ; plus de lignes des planches perso */
int menu_tab_jeu(void) { return T_JEU; }
int menu_tab_apercu(void) { return menu_tab == T_ECRAN || menu_tab == T_GRAPH; }   /* aperçu « sans / avec » (apercu.c) */
const char *menu_tab_name(int t) {
    if (t < NREMIX) return TABS[t].name;
    static const char *N[] = { "ÉCRAN", "GRAPHISMES", "SON", "JEU", "PERSO", "MANETTES" };
    return t < T_N ? N[t - NREMIX] : "?";
}
static int tab_ok(int t) { return t >= NREMIX || remix; }

/* Une ligne d'option = une entrée de OPTS : libellé, réglage, valeurs dans l'ordre montré (côte à côte dans le menu),
 * celle du jeu d'origine (en blanc ; les autres dans la police et la couleur du Remix). Ajouter une option : une entrée
 * ici, son O_* dans ONGLET, sa clé dans settings_load / settings_save. Les clés et les valeurs du .ini ne changent pas :
 * map donne la valeur gardée de chaque indice quand elle n'est pas l'indice lui-même. */
#define NEUTRE (-1)    /* orig : réglage du PC (fenêtre, volume) : toutes les valeurs en blanc */
#define NOUV 1         /* ligne absente du jeu d'origine : libellé dans le style du Remix */
#define FIXE 2         /* l'image n'est pas à refaire après un changement (son, jeu) */
#define JAUGE 4        /* n crans 0..n-1 en barre ; vals[0] : format de la valeur (n en %) ; Gauche / Droite bornés */
typedef struct {
    signed char id;                  /* O_* */
    const char *label;
    int *var;
    signed char orig;                /* indice de la valeur du jeu d'origine, ou NEUTRE */
    unsigned char fl;
    const char *vals[MENU_NV];       /* NULL : fin */
    signed char map[MENU_NV];        /* valeur gardée de chaque indice (tout à 0 : l'indice) */
    void (*after)(void);             /* appelé après un changement */
    signed char n;                   /* JAUGE : nombre de crans */
} Opt;
static void music_apply(void) { version_music_apply(); }
/* Sapins du secret de Bear in the Forest (Remix, remix/bearsecret.py, branche sapins) : le mode est le champ de 2 bits
 * 0x80057442 >> 13 de la sauvegarde du jeu (ligne SECRET TREES de l'écran REMIX, onglet FREE) : 0 bleus puis vert fluo
 * une fois le secret débloqué, 1 toujours bleus, 2 normaux (le jeu). La ligne n'existe que si le FREE.BIN du disque
 * porte le mod (crochet de la lecture de la manette, FREE 0x8005C50C, devenu un autre jal). La valeur est relue dans
 * la RAM à chaque affichage et n'y est écrite qu'à un changement (rien dans le .ini : elle suit la sauvegarde). */
u8 *custom_disc_file(const char *path, u32 *size);    /* custom.c : fichier du disque (sans les secteurs préparés) */
#define SAPINS_W 0x57442
static int sapins_mode;
static int sapins_present(void) {
    static int ok = -1;
    if (ok < 0) {
        u32 n = 0; u8 *f = remix ? custom_disc_file("/FREE.BIN", &n) : 0;
        u32 w = 0, at = 0x8005C50C - 0x8005AEA8;
        if (f && n >= at + 4) memcpy(&w, f + at, 4);
        ok = w >> 26 == 3 && w != 0x0C01D97D;      /* jal, plus jal free_pads_read */
        free(f);
    }
    return ok;
}
/* GPS (gps.c) : sapins du secret sur la carte : mode du Remix (0 bleus puis verts, 1 bleus, 2 rien) ; disque sans le
 * mod : 0. Secret débloqué : bit 11 de 0x80057440 avec le Remix (remix/bearsecret.py), sinon le jeu (0xFFFF en 0x80057438). */
int sapins_mod_free(void) { return remix && sapins_present(); }
int sapins_gps_mode(void) { if (!remix || !sapins_present()) return 0; int v = *(u16 *)(P->ram + SAPINS_W) >> 13 & 3; return v > 2 ? 2 : v; }
int sapins_secret_ok(void) {
    if (remix) return *(u16 *)(P->ram + 0x57440) >> 11 & 1;
    return *(u16 *)(P->ram + 0x57438) == 0xFFFF && *(u16 *)(P->ram + 0x5743A) == 0xFFFF;
}
static void sapins_sync(void) { int v = *(u16 *)(P->ram + SAPINS_W) >> 13 & 3; sapins_mode = v > 2 ? 2 : v; }
static void sapins_apply(void) {
    u16 *w = (u16 *)(P->ram + SAPINS_W);
    *w = (u16)((*w & ~0x6000) | (sapins_mode & 3) << 13);
}
static const Opt OPTS[] = {
    /* ÉCRAN */
    { O_FULL, "Plein écran", &cfg.fullscreen, NEUTRE, 0, { "non", "oui" } },
    { O_SCALE, "Taille de la fenêtre (hauteur)", &cfg.scale, NEUTRE, 0, { "480p", "720p", "960p", "1200p" } },
    { O_ASPECT, "Format de l'image", &cfg.aspect, 0, 0, { "4:3", "16:9", "auto (Remix)" }, { 1, 2, 0 } },
    { O_LARGE, "Écrans 2D en 16:9 (menus)", &large_on, 0, 0, { "bandes noires", "recomposés" } },
    { O_RES, "Résolution interne", &cfg.res, 0, 0, { "x1", "x2", "x3", "x4" } },
    { O_SMOOTH, "Lissage de l'image", &cfg.smooth, NEUTRE, 0, { "net (pixels)", "doux" } },
    { O_INTERP, "Images par seconde", &cfg.interp, 0, 0, { "d'origine", "fluides" } },
    { O_FPS, "Compteur d'images (F3)", &cfg.fps, 0, NOUV, { "caché", "affiché" } },
    { O_SUBPIX, "Précision des sommets", &cfg.subpix, 0, 0, { "d'origine", "fine" } },
    { O_PERSP, "Perspective des textures", &cfg.persp, 0, 0, { "d'origine", "corrigée" } },
    /* GRAPHISMES */
    { O_HD2D, "Textes et logos", &cfg.hd2d, 0, 0, { "pixels d'origine", "redessinés" } },
    { O_HDTEX, "Textures", &cfg.hdtex, 0, 0, { "d'origine", "lissées (essai)" } },
    { O_CIEL, "Fonds (ciel, montagnes)", &ciel_cfg, 0, 0, { "d'origine", "réalistes" } },
    { O_ARBRES, "Arbres", &cfg.arbres, 0, 0, { "d'origine", "redessinés" } },
    { O_TISSUS, "Tissus des costumes", &cfg.tissus, 0, 0, { "d'origine", "HD (mailles)" } },
    { O_SNOW, "Neige du sol", &cfg.snow, 0, 0, { "texture d'origine", "redessinée" } },
    { O_LIGHT, "Éclairage", &cfg.light, 0, 0, { "d'origine", "réaliste (brume)" } },
    { O_SPEED, "Poudre et flocons (vitesse)", &cfg.speed, 0, NOUV, { "non", "oui" } },
    /* SON */
    { O_VOLUME, "Volume", &cfg.volume, NEUTRE, JAUGE | FIXE, { "%d %%" }, { 0 }, 0, 11 },
    { O_MUSIC, "Musiques", &cfg.music, 0, FIXE, { "de ce disque", "de l'autre version" }, { 0 }, music_apply },   /* 2e : opt_line */
    { O_SOUSTITRES, "Sous-titres du commentateur", &cfg.soustitres, 0, NOUV, { "non", "oui (anglais)" } },
    /* JEU */
    { O_SKIP, "Passer l'intro (prochain lancement)", &cfg.skip_intro, 0, NOUV | FIXE, { "non", "oui" } },
    { O_JAUGE, "Jauge de charge des figures", &cfg.jauge, 0, NOUV | FIXE, { "non", "oui" } },
    { O_GPS, "GPS du parcours (F4)", &cfg.gps, 0, NOUV | FIXE, { "non", "oui" } },
    { O_ASSIST, "Assistant du Half-pipe (pause)", &cfg.assistant, 0, NOUV | FIXE, { "non", "oui" } },
    /* aperçu des parcours : cfg.apercu 0 = image du parcours, 2 = photo d'origine (1, l'ancien « survol animé »,
     * abandonné le 6 décembre 2026 à la demande du propriétaire, est relu comme 0) */
    { O_APERCU, "Aperçu des parcours (COURSE, ROUND)", &cfg.apercu, 0, 0, { "photo d'origine", "image du parcours" }, { 2, 0 } },
    { O_REMIXMENU, "Entrée REMIX du menu du jeu", &cfg.remix_menu, 0, NOUV | FIXE, { "visible", "cachée (ce menu)" }, { 1, 0 } },
    { O_SAPINS, "Sapins du secret (Bear in the Forest)", &sapins_mode, 2, NOUV | FIXE,
      { "Tree in Blue then in green validated", "Tree always Blue", "Tree Normal (normal game)" }, { 0 }, sapins_apply },
};
#define NOPTS ((int)(sizeof OPTS / sizeof *OPTS))
static const Opt *opt_find(int o) { for (int i = 0; i < NOPTS; i++) if (OPTS[i].id == o) return &OPTS[i]; return 0; }
static int opt_nv(const Opt *p) { if (p->fl & JAUGE) return p->n; int n = 0; while (n < MENU_NV && p->vals[n]) n++; return n; }
static int opt_val(const Opt *p, int i) { return p->map[0] || p->map[1] ? p->map[i] : i; }
static int opt_idx(const Opt *p) {               /* indice de la valeur en cours (0 si elle n'est pas dans la liste) */
    int n = opt_nv(p);
    for (int i = 0; i < n; i++) if (opt_val(p, i) == *p->var) return i;
    return 0;
}

/* la ligne existe-t-elle ici (disque, Remix) ? */
static int opt_ok(int o) {
    MenuLine r[8]; int nr = regions_menu_lines(r);   /* 0 (autre disque), 3 (européen) ou 4 (américain) */
    switch (o) {
    case O_MUSIC: return cb2_version != CB2_AUTRE;
    case O_REMIXMENU: return remix;
    case O_SAPINS: return remix && sapins_present();
    case O_REG_TITLE: case O_REG_PANELS: case O_REG_LOADMUS: case O_REG_USMUS: return o - O_REG_TITLE < nr;
    default: return 1;
    }
}
/* options de l'onglet en cours, dans l'ordre des lignes */
static int tab_opts(int *o) {
    int n = 0;
    if (menu_tab < T_ECRAN || menu_tab > T_JEU) return 0;
    sapins_sync();
    for (const signed char *p = ONGLET[menu_tab - T_ECRAN]; *p >= 0; p++) if (opt_ok(*p)) o[n++] = *p;
    return n;
}
int menu_option(void) { int o[16], n = tab_opts(o); return menu_cursor < n ? o[menu_cursor] : -1; }

void menu_valeurs(MenuLine *l, int nv, int cur, int orig, const char *const *v) {
    l->nv = (signed char)(nv > 127 ? 127 : nv); l->cur = (signed char)cur; l->orig = (signed char)orig;
    for (int i = 0; i < nv && i < MENU_NV; i++) {
        size_t k = (size_t)snprintf(l->v[i], sizeof l->v[i], "%s", v[i]);
        if (k >= sizeof l->v[i]) {                 /* coupé : sur un caractère entier (UTF-8) */
            k = sizeof l->v[i] - 1; while (k && (v[i][k] & 0xC0) == 0x80) k--;   /* 1er octet coupé : suite d'un caractère ? */
            l->v[i][k] = 0;
        }
    }
    if (cur >= 0 && cur < nv) snprintf(l->value, sizeof l->value, "%s", v[cur]);
}

static void opt_line(int o, MenuLine *l) {
    const Opt *p = opt_find(o);
    if (p) {
        snprintf(l->label, sizeof l->label, "%s", p->label);
        l->nouveau = (p->fl & NOUV) != 0;
        if (p->fl & JAUGE) {                       /* crans en barre, valeur à côté */
            l->jauge = 1; l->nv = p->n; l->cur = (signed char)*p->var; l->orig = p->orig;
            snprintf(l->value, sizeof l->value, p->vals[0], p->n > 1 ? *p->var * 100 / (p->n - 1) : *p->var);
            return;
        }
        const char *v[MENU_NV]; int n = opt_nv(p);
        for (int i = 0; i < n; i++) v[i] = p->vals[i];
        if (o == O_MUSIC) v[1] = version_music_autre();
        menu_valeurs(l, n, opt_idx(p), p->orig, v);
        return;
    }
    switch (o) {
    case O_SAVE: snprintf(l->label, sizeof l->label, "Sauvegarde rapide (Entrée : maintenant)"); snprintf(l->value, sizeof l->value, "F5"); l->nouveau = 1; break;
    case O_LOAD: snprintf(l->label, sizeof l->label, "La recharger (Entrée : maintenant)"); snprintf(l->value, sizeof l->value, "Maj+F5, F9"); l->nouveau = 1; break;
    default: {                                     /* contenus de l'autre version (regions.c) */
        MenuLine r[8]; memset(r, 0, sizeof r);
        int nr = regions_menu_lines(r), i = o - O_REG_TITLE;
        if (i >= 0 && i < nr) *l = r[i];
    } }
}

int menu_lines(MenuLine *out) {
    int n = 0;
    memset(out, 0, sizeof *out * MENU_NL);         /* nv, nouveau... à 0 pour les lignes sans liste (PERSO, MANETTES) */
    if (menu_tab < NREMIX) {                       /* interrupteurs du Remix : lignes absentes du jeu, OFF = jeu d'origine */
        static const char *const OO[2] = { "OFF", "ON" };
        for (int i = 0; i < TABS[menu_tab].n; i++) {
            int b = TABS[menu_tab].bits[i];
            snprintf(out[n].label, sizeof out[n].label, "%s", LINES[b]);
            out[n].nouveau = 1; menu_valeurs(&out[n], 2, remix_bit_on(b), 0, OO);
            n++;
        }
    } else if (menu_tab == T_PERSO) n = custom_menu_lines(out);          /* tenues perso (custom.c) */
    else if (menu_tab == T_MANETTES) n = manettes_menu_lines(out);       /* manettes branchées, touches (manettes.c) */
    else { int o[16], no = tab_opts(o); for (int i = 0; i < no; i++) opt_line(o[i], &out[n++]); }
    return n;
}

/* change l'option o (d : -1 Gauche, +1 Droite ou Entrée : valeur voisine, on fait le tour sauf pour une jauge) ; 1 si
 * l'image doit être refaite */
static int opt_change(int o, int d, int k) {
    const Opt *p = opt_find(o);
    if (p) {
        int n = opt_nv(p), i;
        if (n < 1) return 0;
        if (p->fl & JAUGE) { i = *p->var + d; if (i < 0) i = 0; if (i > n - 1) i = n - 1; *p->var = i; }
        else { i = (opt_idx(p) + n + d) % n; *p->var = opt_val(p, i); }
        if (p->after) p->after();
        return !(p->fl & FIXE);
    }
    switch (o) {
    case O_SAVE: case O_LOAD: if (k == MK_OK) { menu_action = o == O_SAVE ? 1 : 2; menu_open = 0; settings_save(); } return 0;
    case O_REG_TITLE: case O_REG_PANELS: case O_REG_LOADMUS: case O_REG_USMUS: regions_menu_toggle(o - O_REG_TITLE); return 0;
    default: return 0;
    }
}

int menu_input(int k) {           /* renvoie 1 si un réglage d'affichage a changé */
    MenuLine tmp[MENU_NL]; int n = menu_lines(tmp), changed = 0;
    if (manettes_capture()) {                     /* reconfiguration des touches : Échap l'arrête, le reste attend */
        if (k == MK_BACK) manettes_capture_stop();
        return 0;
    }
    switch (k) {
    case MK_UP: if (n) menu_cursor = (menu_cursor + n - 1) % n; break;
    case MK_DOWN: if (n) menu_cursor = (menu_cursor + 1) % n; break;
    case MK_TAB_PREV: do menu_tab = (menu_tab + menu_ntabs() - 1) % menu_ntabs(); while (!tab_ok(menu_tab)); menu_cursor = 0; break;
    case MK_TAB_NEXT: do menu_tab = (menu_tab + 1) % menu_ntabs(); while (!tab_ok(menu_tab)); menu_cursor = 0; break;
    case MK_BACK: menu_open = 0; settings_save(); break;
    case MK_LEFT: case MK_RIGHT: case MK_OK: {
        int d = k == MK_LEFT ? -1 : 1;
        if (menu_tab < NREMIX) { if (menu_cursor < TABS[menu_tab].n) remix_toggle(TABS[menu_tab].bits[menu_cursor]); }
        else if (menu_tab == T_PERSO) custom_menu_input(menu_cursor, d);
        else if (menu_tab == T_MANETTES) manettes_menu_input(menu_cursor, k);
        else { int o = menu_option(); if (o >= 0) changed = opt_change(o, d, k); }
        break;
    }
    }
    return changed;
}

/* ------------------------------------------------------------------ réglages : cb2native.ini à côté de l'exe */
static char ini_path[700];
void settings_load(const char *dir) {
    snprintf(ini_path, sizeof ini_path, "%scb2native.ini", dir);
    FILE *f = fopen(ini_path, "r"); if (!f) return;
    char l[800];
    while (fgets(l, sizeof l, f)) {
        int v; char k[64];
        if (custom_ini(l)) continue;
        if (manettes_ini(l)) continue;
        if (!strncmp(l, "musiques_de=", 12)) { snprintf(cfg_music_path, sizeof cfg_music_path, "%s", l + 12); cfg_music_path[strcspn(cfg_music_path, "\r\n")] = 0; continue; }
        if (sscanf(l, "%63[^=]=%d", k, &v) != 2) continue;
        if (regions_ini(k, v)) continue;
        if (!strcmp(k, "plein_ecran")) cfg.fullscreen = !!v;
        else if (!strcmp(k, "format")) cfg.aspect = v >= 0 && v < 3 ? v : 0;
        else if (!strcmp(k, "lissage")) cfg.smooth = !!v;
        else if (!strcmp(k, "volume")) cfg.volume = v >= 0 && v <= 10 ? v : 10;
        else if (!strcmp(k, "taille")) cfg.scale = v >= 0 && v < 4 ? v : 0;
        else if (!strcmp(k, "sous_pixel")) cfg.subpix = !!v;
        else if (!strcmp(k, "perspective")) cfg.persp = !!v;
        else if (!strcmp(k, "interpolation")) cfg.interp = !!v;
        else if (!strcmp(k, "textures_hd")) cfg.hdtex = !!v;
        else if (!strcmp(k, "textes_redessines")) cfg.hd2d = !!v;
        else if (!strcmp(k, "musiques_autre_version")) cfg.music = !!v;
        else if (!strcmp(k, "neige_poudreuse")) cfg.snow = !!v;
        else if (!strcmp(k, "eclairage_realiste")) cfg.light = !!v;
        else if (!strcmp(k, "sensation_vitesse")) cfg.speed = !!v;
        else if (!strcmp(k, "resolution")) cfg.res = v >= 1 && v <= 4 ? v - 1 : 1;
        else if (!strcmp(k, "passer_intro")) cfg.skip_intro = !!v;
        else if (!strcmp(k, "jauge_figures")) cfg.jauge = !!v;
        else if (!strcmp(k, "gps_parcours")) cfg.gps = !!v;
        else if (!strcmp(k, "assistant_half_pipe")) cfg.assistant = !!v;
        else if (!strcmp(k, "fonds_realistes")) ciel_cfg = !!v;
        else if (!strcmp(k, "entree_remix_jeu")) cfg.remix_menu = !!v;
        /* qualite_auto, musique_menus_continue : supprimées (demande du propriétaire, 6 décembre 2026 : la musique des
         * écrans des riders est corrigée autrement) ; les clés des anciens fichiers sont ignorées */
        else if (!strcmp(k, "arbres")) cfg.arbres = !!v;
        else if (!strcmp(k, "ecrans_2d_16_9")) large_on = !!v;
        else if (!strcmp(k, "tissus_hd")) cfg.tissus = !!v;
        else if (!strcmp(k, "sous_titres_commentateur")) cfg.soustitres = !!v;
        else if (!strcmp(k, "compteur_fps")) cfg.fps = !!v;
        else if (!strcmp(k, "apercu_parcours")) cfg.apercu = v == 2 ? 2 : 0;   /* 1 (survol animé, abandonné) : image */
        else if (!strcmp(k, "journal")) journal_off = !v;
    }
    fclose(f);
}
void settings_save(void) {
    if (!ini_path[0]) return;
    FILE *f = fopen(ini_path, "w"); if (!f) return;
    fprintf(f, "plein_ecran=%d\nformat=%d\nlissage=%d\nvolume=%d\ntaille=%d\nresolution=%d\nsous_pixel=%d\nperspective=%d\ninterpolation=%d\ntextures_hd=%d\ntextes_redessines=%d\npasser_intro=%d\njauge_figures=%d\n", cfg.fullscreen, cfg.aspect, cfg.smooth, cfg.volume, cfg.scale, cfg.res + 1, cfg.subpix, cfg.persp, cfg.interp, cfg.hdtex, cfg.hd2d, cfg.skip_intro, cfg.jauge);
    fprintf(f, "musiques_autre_version=%d\nmusiques_de=%s\n", cfg.music, cfg_music_path);
    fprintf(f, "fonds_realistes=%d\n", ciel_cfg);
    fprintf(f, "ecrans_2d_16_9=%d\n", large_on);
    fprintf(f, "neige_poudreuse=%d\neclairage_realiste=%d\n", cfg.snow, cfg.light);
    fprintf(f, "entree_remix_jeu=%d\n", cfg.remix_menu);
    fprintf(f, "arbres=%d\n", cfg.arbres);
    fprintf(f, "sensation_vitesse=%d\n", cfg.speed);
    fprintf(f, "tissus_hd=%d\n", cfg.tissus);
    fprintf(f, "sous_titres_commentateur=%d\n", cfg.soustitres);
    fprintf(f, "compteur_fps=%d\njournal=%d\n", cfg.fps, !journal_off);
    fprintf(f, "gps_parcours=%d\n", cfg.gps);
    fprintf(f, "assistant_half_pipe=%d\n", cfg.assistant);
    fprintf(f, "apercu_parcours=%d%c", cfg.apercu, 10);   /* 0 image du parcours, 2 photo d'origine */
    regions_ini_save(f);
    custom_ini_save(f);
    manettes_ini_save(f);
    fclose(f);
}
