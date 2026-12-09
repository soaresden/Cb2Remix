/* Tenues et planches perso : deux dossiers à côté de l'exe, lus au lancement.
 *
 * customcostumes/, fichiers .cb2skin.json : les tenues du Prêt-à-porter du site du Remix (site/remix de la branche remix : app.js,
 * cb2.js, menu.js ; mêmes fichiers que « Enregistrer la tenue » et skins/xxx.cb2skin.json). Une tenue vise un rider et une
 * de ses tenues (« rider » : yaggi jin cindy irin boss gray snow, « slot » : FRM1_11, FRFM1_S0, BOSS1… ; et sur un disque du
 * Remix avec le mod crew : jicchi nick kelly, « slot » JICCHI0 / JICCHI1… : leurs fichiers ajoutés par le Remix, le modèle de
 * course et les textures des 2 tenues, adresses lues dans l'exe, crew.py ENT / ENTO, comme CB2Id.crewLoc du site) :
 *   - version 1 : « png » = image 128 x 256 (data:image/png;base64) des texels peints sur la texture de course ;
 *   - version 2 : « recipe » = recoloriage de la texture du joueur (op hue / duo / mono / tri, keepSkin, keepWhite).
 * Le site écrit alors, sur le disque : le fichier de la tenue (DATA/CHR/FR/FBDn/xxx.FBD : chaque sous-palette de 16
 * couleurs touchée est requantifiée), pour Gray et Snowman (couleur 1) sur un disque du Remix sa texture de Compétition
 * (fichiers ajoutés par le Remix, adresses lues dans l'exe à 0x8004F900), et pour les 4 riders de base les textures du
 * modèle de l'écran WEAR / BOARDER (TITLE/CHR.DAT : TIM 8 bits de la veste et du pantalon, couleurs transportées de
 * surface à surface). Ici, le même calcul, porté de JavaScript en C opération par opération (mêmes arrondis : Math.round,
 * Uint8ClampedArray, Math.hypot de V8, tris stables), donne les mêmes octets ; ils sont servis à la place de ceux du
 * disque quand le jeu lit ces secteurs (cdrom.c, read_next). Le .chd n'est jamais modifié. Vérifié contre le moteur
 * du site (node, même ordre que « Créer le jeu modifié » : tenues dans l'ordre alphabétique des fichiers).
 *
 * customboards/ : planches « Original board » (fichier BESCES-00992BOARD1 de la carte mémoire, BASCUS-94358BOARD1 sur
 * le disque américain ; format : site/remix/board.js) :
 *   - *.png 128 x 64 (*.cb2board.png ; « Exporter PNG » de l'éditeur du site) : lignes 0-31 = dessus, 32-63 = dessous ;
 *     morceaux tEXt facultatifs cb2name (nom), cb2style (Free Style / All-Around / Alpine), cb2type (Type-1..3) ;
 *     encodée comme Board.encode (32 couleurs, médiane + k-moyennes), en-tête de sauvegarde pris dans l'exe du disque ;
 *   - carte mémoire de 128 Ko (.mcd .srm .mcr .mc, celle qu'enregistre l'éditeur du site) qui contient une planche ;
 *   - fichier de sauvegarde brut de 16 Ko (« ORGBOARD » à 0x200).
 * La planche choisie (une à la fois : planche_perso= du .ini, sinon la première par ordre alphabétique ; plus de choix
 * dans le menu F1 depuis le 6 décembre 2026) est présentée au jeu comme la planche de la carte : la carte
 * vue par le jeu est celle du joueur avec ce fichier écrit dedans (Board.writeFile), en mémoire seulement (sio.c) ; les
 * secteurs qui en diffèrent ne sont jamais recopiés dans le fichier .mcd du joueur. Dans le jeu, comme avec une carte
 * écrite par le site : OPTIONS > BOARD EDIT, puis l'outil Load de l'éditeur (BDEDIT) lit la planche de la carte ; elle
 * devient la planche du joueur (CUSTOM sur l'écran BOARD, voir remix/boardlist.py). Le jeu ne lit la carte qu'à ces
 * moments-là (au démarrage : répertoire et SAVE0).
 *
 * Un costume ne s'impose plus (6 décembre 2026) : chaque rider a son costume choisi (costume_<rider>= du .ini, gardé d'une
 * session à l'autre). Disque européen : celui de Yaggi, Jin, Cindy, Irin (et sur le Remix de Boss, Jicchi, Nick, Kelly)
 * se choisit sur l'écran WEAR, après les tenues du jeu ; les autres (Gray, Snowman, tenues cachées, disque américain)
 * dans l'onglet PERSO du menu F1, et sont alors imposés. Voir custom_tick, plus bas.
 *
 * Planche posée : un PNG avec le tEXt cb2slot (place 0..20) remplace un des 21 designs du jeu dans BOARD.DAT et
 * MAIN_SEL.FBD (board.js placeBoards / placeMenu, voir plus bas) ; sans carte mémoire, toutes actives.
 *
 * Planche de la carte posée (6 décembre 2026, demande du propriétaire : « Oui, sur une place ») : la planche du mode
 * board perso (celle de BOARD EDIT, gardée sur la carte : fichier BESCES-00992BOARD1 / BASCUS-94358BOARD1, 2 blocs =
 * 16 Ko : 0x000 en-tête de sauvegarde (« SC », icône, titre) ; 0x200 « ORGBOARD » ; 0x208 style * 4 + type (u16) ;
 * 0x20C somme de contrôle (u32, bchecksum des 0x2200 octets suivants) ; 0x210 palette de 256 couleurs 15 bits ; 0x410
 * image 8 bpp 128 x 64, lignes 0-31 dessus, 32-63 dessous, spatule à gauche ; le jeu les copie en course à 0x801F1E00 /
 * 0x801F2000, motif 23, là où le Remix met ses interrupteurs, et BOARD EDIT est retiré du Remix depuis la v108) est
 * aussi posée sur une des 21 places, comme un PNG cb2slot, pour qu'on la retrouve au choix de la planche. C'est la
 * planche que le jeu voit sur la carte : celle de planche_perso= (customboards/), sinon celle de la carte du joueur.
 * Place : planche_carte_place= du .ini : « auto » (défaut : design 6 de son style, ou le premier design libre en
 * descendant 5..1 puis la SPECIAL du style, si un PNG cb2slot a déjà pris la place), « special » (la SPECIAL de son
 * style d'abord), 0..20 (cette place ; un PNG cb2slot sur la même place passe avant), « non » (pas posée). Une planche
 * identique déjà posée par un PNG cb2slot (celle que l'éditeur du site a exportée de la carte) ne l'est pas deux fois.
 *
 * Dossiers vides ou absents : rien n'est préparé, le jeu lit exactement le disque et la carte (même --hash). */
#pragma clang fp contract(off)
#include "custom.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include <stdarg.h>
#ifdef _WIN32
#include <windows.h>
#include <wchar.h>
#endif

int cd_read_sector_user(u32 lba, u8 *out);
int chd_inflate(const u8 *src, size_t n, u8 *out, size_t on);
u8 *card_player(void);                       /* sio.c : carte du joueur (0 : pas de carte) */
void card_view(const u8 *view);              /* sio.c : carte vue par le jeu (0 : celle du joueur) */
int gpu_charge(int x, int y, int w, int h, const u16 *px);   /* gpu.c : image chargée en mémoire vidéo (LoadImage) */

#define TW 128
#define TH 256
#define BW 128
#define BH 64
#define BSIZE 0x4000
#define NPLACES 21                                  /* places des planches de BOARD.DAT */

/* ------------------------------------------------------------------ messages */
static char *jr; static size_t jr_n, jr_cap;
static void say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void say(const char *fmt, ...) {
    char b[600]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    fprintf(stderr, "%s\n", b);
    size_t l = strlen(b) + 1;
    if (jr_n + l + 1 > jr_cap) { jr_cap = (jr_n + l + 1) * 2; jr = realloc(jr, jr_cap); }
    memcpy(jr + jr_n, b, l - 1); jr_n += l - 1; jr[jr_n++] = '\n'; jr[jr_n] = 0;
}
void custom_journal(FILE *f) { if (f && jr_n) { fwrite(jr, 1, jr_n, f); fflush(f); } }

/* ------------------------------------------------------------------ nombres comme en JavaScript */
static double js_round(double x) { double r = ceil(x); if (r - 0.5 > x) r -= 1.0; return r; }      /* Math.round */
static u8 clamp8(double v) {                                                                        /* Uint8ClampedArray */
    if (!(v > 0)) return 0;
    if (v >= 255) return 255;
    double f = floor(v), d = v - f;
    if (d > 0.5) return (u8)(f + 1); if (d < 0.5) return (u8)f;
    return ((long)f & 1) ? (u8)(f + 1) : (u8)f;
}
static double js_min(double a, double b) { if (a != a || b != b) return NAN; if (a == 0 && b == 0) return signbit(a) || signbit(b) ? -0.0 : 0.0; return a < b ? a : b; }
static double js_max(double a, double b) { if (a != a || b != b) return NAN; if (a == 0 && b == 0) return signbit(a) && signbit(b) ? -0.0 : 0.0; return a > b ? a : b; }
static double v8_hypot(double a, double b) {                       /* Math.hypot de V8 : normalisé, somme de Kahan */
    double x[2] = { fabs(a), fabs(b) }, mx = 0;
    for (int i = 0; i < 2; i++) if (x[i] > mx) mx = x[i];
    if (mx == 0) return 0;
    double sum = 0, comp = 0;
    for (int i = 0; i < 2; i++) { double n = x[i] / mx, s = n * n - comp, pre = sum + s; comp = (pre - sum) - s; sum = pre; }
    return sqrt(sum) * mx;
}
static u32 le32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
static u32 le16(const u8 *p) { return p[0] | p[1] << 8; }
static int s16v(const u8 *p) { return (s16)(p[0] | p[1] << 8); }

/* ------------------------------------------------------------------ disque : fichiers, secteurs servis */
typedef struct { u32 lba; u8 d[2048]; } Sec;
static Sec *subs; static int nsubs;                     /* servis au jeu (triés) */
static Sec *bsec; static int nb, bcap;                  /* en préparation */

static Sec *bfind(u32 lba) { for (int i = 0; i < nb; i++) if (bsec[i].lba == lba) return &bsec[i]; return 0; }
static void user_read(u32 lba, u8 *out) { Sec *s = bfind(lba); if (s) memcpy(out, s->d, 2048); else if (!cd_read_sector_user(lba, out)) memset(out, 0, 2048); }
static void put_file(u32 lba, const u8 *b, u32 n) {    /* putFile du site : la fin du dernier secteur reste celle du disque */
    for (u32 k = 0; k < (n + 2047) / 2048; k++) {
        u8 u[2048]; user_read(lba + k, u);
        u32 m = n - k * 2048 < 2048 ? n - k * 2048 : 2048; memcpy(u, b + (size_t)k * 2048, m);
        Sec *s = bfind(lba + k);
        if (!s) { if (nb == bcap) { bcap = bcap ? bcap * 2 : 256; bsec = realloc(bsec, bcap * sizeof *bsec); } s = &bsec[nb++]; s->lba = lba + k; }
        memcpy(s->d, u, 2048);
    }
}
static int cu_find(const char *path, u32 *lba, u32 *size) {   /* « /DATA/CHR/FR/1P/FRM1.PMD » -> premier secteur, taille */
    u8 b[2048];
    if (!cd_read_sector_user(16, b) || memcmp(b + 1, "CD001", 5)) return 0;
    u32 dl = le32(b + 156 + 2), ds = le32(b + 156 + 10);
    while (*path == '/') path++;
    while (*path) {
        const char *e = strchr(path, '/'); size_t nl = e ? (size_t)(e - path) : strlen(path);
        int found = 0;
        for (u32 s = 0; s < (ds + 2047) / 2048 && !found; s++) {
            if (!cd_read_sector_user(dl + s, b)) return 0;
            for (u32 o = 0; o + 33 < 2048 && b[o]; o += b[o]) {
                u8 len = b[o + 32]; const char *n = (const char *)b + o + 33;
                if (len < nl || o + 33 + len > 2048 || (len > nl && n[nl] != ';')) continue;
                size_t k = 0; while (k < nl && toupper((unsigned char)n[k]) == toupper((unsigned char)path[k])) k++;
                if (k < nl) continue;
                dl = le32(b + o + 2); ds = le32(b + o + 10); found = 1; break;
            }
        }
        if (!found) return 0;
        path += nl; while (*path == '/') path++;
    }
    *lba = dl; *size = ds; return 1;
}
static u8 *disc_file(const char *path, u32 *size, u32 *lba) {   /* fichier du disque (sans les secteurs préparés) */
    u32 l, s; if (!cu_find(path, &l, &s) || !s || s > 8u << 20) return 0;
    u8 *d = malloc(((size_t)s + 2047) / 2048 * 2048); if (!d) return 0;
    for (u32 k = 0; k < (s + 2047) / 2048; k++) if (!cd_read_sector_user(l + k, d + (size_t)k * 2048)) { free(d); return 0; }
    *size = s; if (lba) *lba = l; return d;
}
u8 *custom_disc_file(const char *path, u32 *size) { return disc_file(path, size, 0); }   /* visages.c : portraits du menu */

/* ------------------------------------------------------------------ riders et tenues (cb2.js : RIDERS) */
enum { COMBO, HIDDEN, COLOR };
typedef struct { char id[12]; int kind, a, b; char file[48]; int enemy; } Slot;   /* enemy : 0, 1 = eg (Gray), 2 = es (Snowman) */
typedef struct { const char *id, *name, *model; int nslots; Slot slots[12]; int crew; } Rider;   /* crew : 1..3 = Jicchi Nick Kelly */
#define NRIDERS 10
static Rider RIDERS[NRIDERS];
/* fichiers du mod crew (Remix) : [rider][0 modèle, 1 tenue 1, 2 tenue 2] ; crew_ok : disque du Remix avec crew */
static int crew_ok; static u32 crew_lba[3][3], crew_size[3][3];
static void riders_init(void) {
    static int done; if (done) return; done = 1;
    static const char *ORD[4][9] = { { "11", "10", "12", "01", "00", "02", "21", "20", "22" }, { "00", "01", "02", "10", "11", "12", "20", "21", "22" },
                                     { "00", "01", "02", "10", "11", "12", "20", "21", "22" }, { "20", "21", "22", "10", "11", "12", "00", "01", "02" } };
    static const char *PRE[4] = { "FRM1", "FRM2", "FRFM1", "FRFM2" }, *DIR[4] = { "FBD", "FBD", "FBD2", "FBD2" };
    static const char *ID[7] = { "yaggi", "jin", "cindy", "irin", "boss", "gray", "snow" }, *NM[7] = { "Yaggi", "Jin", "Cindy", "Irin", "Boss", "Gray", "Snowman" };
    static const char *MD[7] = { "FRM1", "FRM2", "FRFM1", "FRFM2", "BOSS", "GRAY", "SNOW" };
    static char models[7][48];
    for (int r = 0; r < 7; r++) {
        Rider *R = &RIDERS[r]; R->id = ID[r]; R->name = NM[r];
        snprintf(models[r], 48, "/DATA/CHR/FR/1P/%s.PMD", MD[r]); R->model = models[r];
        if (r < 4) {
            for (int k = 0; k < 9; k++) { Slot *s = &R->slots[R->nslots++]; snprintf(s->id, 12, "%s_%s", PRE[r], ORD[r][k]); s->kind = COMBO; s->a = k / 3 + 1; s->b = k % 3 + 1;
                                          snprintf(s->file, 48, "/DATA/CHR/FR/%s/%s.FBD", DIR[r], s->id); }
            if (r >= 2) for (int k = 0; k < 3; k++) { Slot *s = &R->slots[R->nslots++]; snprintf(s->id, 12, "%s_S%d", PRE[r], k); s->kind = HIDDEN; s->a = k + 1; s->b = k + 4;
                                                      snprintf(s->file, 48, "/DATA/CHR/FR/FBD3/%s.FBD", s->id); }
        } else for (int k = 0; k < 2; k++) { Slot *s = &R->slots[R->nslots++]; snprintf(s->id, 12, "%s%d", MD[r], k); s->kind = COLOR; s->a = k + 1;
                                             snprintf(s->file, 48, "/DATA/CHR/FR/FBD3/%s.FBD", s->id); s->enemy = k == 0 && r >= 5 ? r - 4 : 0; }
    }
    static const char *CID[3] = { "jicchi", "nick", "kelly" }, *CNM[3] = { "Jicchi", "Nick", "Kelly" }, *CUP[3] = { "JICCHI", "NICK", "KELLY" };
    static char cmod[3][12];
    for (int k = 0; k < 3; k++) {                         /* cb2.js : CREW (2 couleurs, comme Boss) */
        Rider *R = &RIDERS[7 + k]; R->id = CID[k]; R->name = CNM[k]; R->crew = k + 1; snprintf(cmod[k], 12, "crew:%d", k); R->model = cmod[k];
        for (int o = 0; o < 2; o++) { Slot *s = &R->slots[R->nslots++]; snprintf(s->id, 12, "%s%d", CUP[k], o); s->kind = COLOR; s->a = o + 1;
                                      snprintf(s->file, 48, "(Remix, mod crew : %s, tenue %d)", CNM[k], o + 1); }
    }
}
static u8 *lba_file(u32 l, u32 s) {                       /* fichier du disque par son premier secteur (sans les secteurs préparés) */
    if (!s || s > 8u << 20) return 0;
    u8 *d = malloc(((size_t)s + 2047) / 2048 * 2048); if (!d) return 0;
    for (u32 k = 0; k < (s + 2047) / 2048; k++) if (!cd_read_sector_user(l + k, d + (size_t)k * 2048)) { free(d); return 0; }
    return d;
}
static void slot_label(int r, int s, char *out, size_t n) {
    const Slot *S = &RIDERS[r].slots[s];
    if (S->kind == COMBO) snprintf(out, n, "%s, veste %d pantalon %d", RIDERS[r].name, S->a, S->b);
    else if (S->kind == HIDDEN) snprintf(out, n, "%s, tenue cachée %d", RIDERS[r].name, S->a);
    else snprintf(out, n, "%s, couleur %d", RIDERS[r].name, S->a);
}

/* ------------------------------------------------------------------ modèle de course (PMD) et texture (FBD) */
typedef struct { int nv, tex, obj; int v[4][3]; int uv[4][2]; u32 clut, tp; } Prim;
/* head : texels de la tête (partie la plus haute du modèle : visage, cheveux, cou, casque), gardés par keepSkin */
typedef struct { char path[48]; Prim *p; int n; s8 pm[TW * TH]; u8 head[TW * TH]; } Model;
static Model *models[NRIDERS]; static int nmodels;

static int read_pmd(const u8 *d, u32 len, Prim **out, int *nout) {
    if (len < 16 || le32(d) != 0x42) return 0;
    u32 nobj = le32(d + 12), o = 16; int cap = 256, n = 0; Prim *P = malloc(cap * sizeof *P);
    for (u32 k = 0; k < nobj; k++) {
        if (o + 4 > len) goto bad;
        u32 cnt = le32(d + o);
        for (u32 i = 0; i < cnt; i++) {
            if (o + 8 + 4 * i > len) goto bad;
            u32 p = le32(d + o + 4 + 4 * i); if (p + 4 > len) goto bad;
            u32 h = le32(d + p), np = h & 0xffff, q = p + 4;
            for (u32 j = 0; j < np; j++) {
                if (q + 8 > len) goto bad;
                int cmd = d[q + 7], quad = !!(cmd & 8), gour = !!(cmd & 0x10), tex = !!(cmd & 4), nv = quad ? 4 : 3;
                int nw = nv * (1 + tex + gour) + (gour ? 0 : 1), idx = 0;
                if (q + 4 * (1 + nw) * 2 + 8 * nv > len) goto bad;
                if (n == cap) { cap *= 2; P = realloc(P, cap * sizeof *P); }
                Prim *t = &P[n++]; memset(t, 0, sizeof *t); t->nv = nv; t->tex = tex; t->obj = (int)k;
                for (int v = 0; v < nv; v++) {
                    if (gour || v == 0) idx++;
                    idx++;
                    if (tex) { u32 w = le32(d + q + 4 + 4 * idx); idx++; t->uv[v][0] = w & 0xff; t->uv[v][1] = (w >> 8) & 0xff; if (v == 0) t->clut = w >> 16; if (v == 1) t->tp = w >> 16; }
                }
                q += 4 * (1 + nw) * 2;
                for (int v = 0; v < nv; v++) { t->v[v][0] = s16v(d + q); t->v[v][1] = s16v(d + q + 2); t->v[v][2] = s16v(d + q + 4); q += 8; }
            }
        }
        o += 4 + 4 * cnt;
    }
    *out = P; *nout = n; return 1;
bad: free(P); return 0;
}
/* rasterUV : centre dans le triangle ou à 0,6 texel d'un bord ; pm (première palette posée), ou mask (mis à 1) */
static void raster_uv(const int tr[3][2], s8 *pm, int pal, u8 *mask) {
    int x0 = tr[0][0], x1 = tr[0][0], y0 = tr[0][1], y1 = tr[0][1];
    for (int i = 1; i < 3; i++) { if (tr[i][0] < x0) x0 = tr[i][0]; if (tr[i][0] > x1) x1 = tr[i][0]; if (tr[i][1] < y0) y0 = tr[i][1]; if (tr[i][1] > y1) y1 = tr[i][1]; }
    x0--; x1++; y0--; y1++;
    double area = (double)(tr[1][0] - tr[0][0]) * (tr[2][1] - tr[0][1]) - (double)(tr[1][1] - tr[0][1]) * (tr[2][0] - tr[0][0]);
    double sg = area >= 0 ? 1 : -1, L[3];
    for (int e = 0; e < 3; e++) { const int *a = tr[e], *b = tr[(e + 1) % 3]; double l = v8_hypot(b[0] - a[0], b[1] - a[1]); L[e] = l ? l : 1; }
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        double px = x + 0.5, py = y + 0.5; int ok = 1;
        for (int e = 0; e < 3 && ok; e++) {
            const int *a = tr[e], *b = tr[(e + 1) % 3];
            double d = sg * ((b[0] - a[0]) * (py - a[1]) - (b[1] - a[1]) * (px - a[0])) / L[e];
            if (d < -0.6) ok = 0;
        }
        if (!ok || x < 0 || x >= TW || y < 0 || y >= TH) continue;
        if (mask) mask[y * TW + x] = 1; else if (pm[y * TW + x] < 0) pm[y * TW + x] = (s8)pal;
    }
}
static Model *get_model(const char *path) {
    for (int i = 0; i < nmodels; i++) if (!strcmp(models[i]->path, path)) return models[i];
    u32 n; u8 *d;
    if (!strncmp(path, "crew:", 5)) { int k = path[5] - '0'; if (!crew_ok || k < 0 || k > 2) return 0; n = crew_size[k][0]; d = lba_file(crew_lba[k][0], n); }
    else d = disc_file(path, &n, 0);
    if (!d) return 0;
    Model *m = calloc(1, sizeof *m); snprintf(m->path, sizeof m->path, "%s", path);
    int ok = read_pmd(d, n, &m->p, &m->n); free(d);
    if (!ok) { free(m); return 0; }
    memset(m->pm, -1, sizeof m->pm);
    for (int i = 0; i < m->n; i++) {                          /* palMap */
        const Prim *t = &m->p[i];
        if (!t->tex || (t->tp & 0xf) != 9) continue;
        int cx = (int)(t->clut & 0x3f) * 16 - 768, cy = (int)(t->clut >> 6) - 493;
        if (cy < 0 || cy > 1 || cx < 0 || cx > 255) continue;
        int pal = cy * 16 + (cx >> 4);
        int tr[3][2] = { { t->uv[0][0], t->uv[0][1] }, { t->uv[1][0], t->uv[1][1] }, { t->uv[2][0], t->uv[2][1] } };
        raster_uv(tr, m->pm, pal, 0);
        if (t->nv == 4) { int t2[3][2] = { { t->uv[1][0], t->uv[1][1] }, { t->uv[3][0], t->uv[3][1] }, { t->uv[2][0], t->uv[2][1] } }; raster_uv(t2, m->pm, pal, 0); }
    }
    /* tête (cb2.js headMap) : la partie du sommet le plus haut (y vers le bas), ses triangles texturés */
    int hobj = -1, hy = 0;
    for (int i = 0; i < m->n; i++) { const Prim *t = &m->p[i]; if (!t->tex || (t->tp & 0xf) != 9) continue;
                                     for (int v = 0; v < t->nv; v++) if (hobj < 0 || t->v[v][1] < hy) { hobj = t->obj; hy = t->v[v][1]; } }
    for (int i = 0; i < m->n; i++) {
        const Prim *t = &m->p[i];
        if (!t->tex || (t->tp & 0xf) != 9 || t->obj != hobj) continue;
        int tr[3][2] = { { t->uv[0][0], t->uv[0][1] }, { t->uv[1][0], t->uv[1][1] }, { t->uv[2][0], t->uv[2][1] } };
        raster_uv(tr, 0, 0, m->head);
        if (t->nv == 4) { int t2[3][2] = { { t->uv[1][0], t->uv[1][1] }, { t->uv[3][0], t->uv[3][1] }, { t->uv[2][0], t->uv[2][1] } }; raster_uv(t2, 0, 0, m->head); }
    }
    if (nmodels < NRIDERS) models[nmodels++] = m;
    return m;
}
static void c2rgb(u32 c, u8 *o) { u32 r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31; o[0] = (u8)(r << 3 | r >> 2); o[1] = (u8)(g << 3 | g >> 2); o[2] = (u8)(b << 3 | b >> 2); }

/* ------------------------------------------------------------------ médiane + k-moyennes (cb2.js medianCut, board.js quant) */
typedef struct { int s, n; } Box;
/* px : n couleurs ; renvoie le nombre de couleurs (cols : ncol au plus) ; n > 0 */
static int quant(const u8 (*px)[3], int n, int ncol, int iters, int (*cols)[3]) {
    int *idx = malloc(n * sizeof(int)), *tmp = malloc(n * sizeof(int)); Box *bx = malloc(ncol * sizeof(Box)); int nbx = 1;
    for (int i = 0; i < n; i++) idx[i] = i;
    bx[0].s = 0; bx[0].n = n;
    while (nbx < ncol) {
        int bi = -1, bc = 0; double br = 0;
        for (int i = 0; i < nbx; i++) {
            if (bx[i].n < 2) continue;
            for (int c = 0; c < 3; c++) {
                int lo = 255, hi = 0;
                for (int k = 0; k < bx[i].n; k++) { int v = px[idx[bx[i].s + k]][c]; if (v < lo) lo = v; if (v > hi) hi = v; }
                double s = (hi - lo) * sqrt((double)bx[i].n);
                if (s > br) { br = s; bi = i; bc = c; }
            }
        }
        if (bi < 0 || br == 0) break;
        int s0 = bx[bi].s, m = bx[bi].n; int cnt[257] = { 0 };          /* tri stable (par comptage) sur la composante bc */
        for (int k = 0; k < m; k++) cnt[px[idx[s0 + k]][bc] + 1]++;
        for (int v = 0; v < 256; v++) cnt[v + 1] += cnt[v];
        for (int k = 0; k < m; k++) tmp[cnt[px[idx[s0 + k]][bc]]++] = idx[s0 + k];
        memcpy(idx + s0, tmp, m * sizeof(int));
        memmove(bx + bi + 2, bx + bi + 1, (nbx - bi - 1) * sizeof(Box));
        bx[bi].n = m >> 1; bx[bi + 1].s = s0 + (m >> 1); bx[bi + 1].n = m - (m >> 1); nbx++;
    }
    for (int b = 0; b < nbx; b++) for (int c = 0; c < 3; c++) {
        double s = 0; for (int k = 0; k < bx[b].n; k++) s += px[idx[bx[b].s + k]][c];
        cols[b][c] = (int)js_round(s / bx[b].n);
    }
    long long (*acc)[4] = malloc(nbx * sizeof *acc);
    for (int it = 0; it < iters; it++) {
        memset(acc, 0, nbx * sizeof *acc);
        for (int i = 0; i < n; i++) {
            int bk = 0, bd = 1000000000;
            for (int k = 0; k < nbx; k++) { int dr = cols[k][0] - px[i][0], dg = cols[k][1] - px[i][1], db = cols[k][2] - px[i][2], d = dr * dr + dg * dg + db * db; if (d < bd) { bd = d; bk = k; } }
            acc[bk][0] += px[i][0]; acc[bk][1] += px[i][1]; acc[bk][2] += px[i][2]; acc[bk][3]++;
        }
        for (int k = 0; k < nbx; k++) if (acc[k][3]) for (int c = 0; c < 3; c++) cols[k][c] = (int)js_round((double)acc[k][c] / (double)acc[k][3]);
    }
    free(acc); free(idx); free(tmp); free(bx);
    return nbx;
}
static int nearest_w(const int (*cols)[3], int nc, int r, int g, int b) {   /* distance pondérée 3, 4, 2 */
    int best = 0; double bd = 1e9;
    for (int k = 0; k < nc; k++) { double dr = cols[k][0] - r, dg = cols[k][1] - g, db = cols[k][2] - b, d = dr * dr * 3 + dg * dg * 4 + db * db * 2; if (d < bd) { bd = d; best = k; } }
    return best;
}

/* ------------------------------------------------------------------ état d'une tenue (getSlot du site) */
typedef struct {
    int r, s; Model *m; u8 *raw; u32 size, lba;
    u16 clut[512]; u8 pix[TW * TH];
    u8 orig[TW * TH * 4], over[TW * TH * 4];
} SlotSt;
static SlotSt *slot_get(SlotSt **tab, int r, int s) {
    int k = r * 12 + s; if (tab[k]) return tab[k];
    Model *m = get_model(RIDERS[r].model); if (!m) return 0;
    u32 n, lba; u8 *d;
    if (RIDERS[r].crew) { int k = RIDERS[r].crew - 1; n = crew_size[k][1 + s]; lba = crew_lba[k][1 + s]; d = crew_ok ? lba_file(lba, n) : 0; }
    else d = disc_file(RIDERS[r].slots[s].file, &n, &lba);
    if (!d || n < 20 + 1024 + TW * TH / 2) { free(d); return 0; }
    SlotSt *st = calloc(1, sizeof *st); st->r = r; st->s = s; st->m = m; st->raw = d; st->size = n; st->lba = lba;
    for (int i = 0; i < 512; i++) st->clut[i] = (u16)le16(d + 20 + 2 * i);
    for (int y = 0; y < TH; y++) for (int x = 0; x < TW; x += 2) { u8 b = d[1044 + y * 64 + (x >> 1)]; st->pix[y * TW + x] = b & 15; st->pix[y * TW + x + 1] = b >> 4; }
    for (int i = 0; i < TW * TH; i++) {                       /* toRGBA */
        int p = m->pm[i] < 0 ? 0 : m->pm[i]; u32 c = st->clut[p * 16 + st->pix[i]];
        c2rgb(c, st->orig + i * 4); st->orig[i * 4 + 3] = m->pm[i] < 0 ? 0 : (c == 0 ? 0 : 255);
    }
    return tab[k] = st;
}
/* costume peint (png, 128 x 256) dans st->over. Bords des morceaux (portage, pas le site : --perso-dump reste identique à
 * son fichier) : le jeu montre une demi-texel de plus que la vue 3D du site au bord de chaque morceau ; les texels du
 * bord que le pinceau n'a pas couverts y apparaissent (traits blancs aux coutures du Père Noël, sur 1 ou 2 texels, là
 * où la veste du jeu est blanche). Ceux-là, à 2 texels au plus du bord, prennent la couleur peinte voisine du même
 * morceau ; l'intérieur peint ou non reste tel quel. */
static void png_over(SlotSt *st, const u8 *png) {
    memcpy(st->over, png, TW * TH * 4);
    if (custom_tout) return;
    const s8 *pm = st->m->pm; static u8 bord[TW * TH], nw[TW * TH * 4];
    for (int y = 0; y < TH; y++) for (int x = 0; x < TW; x++) {
        int i = y * TW + x, b = 0; if (pm[i] < 0) { bord[i] = 0; continue; }
        for (int dy = -2; dy <= 2 && !b; dy++) for (int dx = -2; dx <= 2; dx++) {
            int xx = x + dx, yy = y + dy;
            if (xx < 0 || xx >= TW || yy < 0 || yy >= TH || pm[yy * TW + xx] != pm[i]) { b = 1; break; }
        }
        bord[i] = (u8)b;
    }
    for (int pass = 0; pass < 2; pass++) {
        memcpy(nw, st->over, sizeof nw);
        for (int y = 0; y < TH; y++) for (int x = 0; x < TW; x++) {
            int i = y * TW + x; if (!bord[i] || st->over[i * 4 + 3]) continue;
            static const int D[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } };
            for (int k = 0; k < 8; k++) {
                int xx = x + D[k][0], yy = y + D[k][1], j = yy * TW + xx;
                if (xx < 0 || xx >= TW || yy < 0 || yy >= TH || pm[j] != pm[i] || !st->over[j * 4 + 3]) continue;
                memcpy(nw + i * 4, st->over + j * 4, 4); break;
            }
        }
        memcpy(st->over, nw, sizeof nw);
    }
}
static void composite(const SlotSt *st, u8 *out) {
    memcpy(out, st->orig, TW * TH * 4);
    for (int i = 0; i < TW * TH; i++) if (st->over[i * 4 + 3] && st->m->pm[i] >= 0) { memcpy(out + i * 4, st->over + i * 4, 3); out[i * 4 + 3] = 255; }
}
/* fromRGBA + writeFBD : le fichier de la tenue avec l'image appliquée (n octets, comme celui du disque) */
static u8 *slot_bytes(const SlotSt *st) {
    u8 *rgba = malloc(TW * TH * 4); composite(st, rgba);
    u16 clut[512]; u8 pix[TW * TH]; memcpy(clut, st->clut, sizeof clut); memcpy(pix, st->pix, sizeof pix);
    const s8 *pm = st->m->pm;
    int *list = malloc(TW * TH * sizeof(int)); u8 (*op)[3] = malloc(TW * TH * 3); int *opi = malloc(TW * TH * sizeof(int)); u8 chg[32] = { 0 };
    for (int pal = 0; pal < 32; pal++) {
        int nl = 0, ch = 0;
        for (int i = 0; i < TW * TH; i++) if (pm[i] == pal) { list[nl++] = i; if (st->over[i * 4 + 3]) ch = 1; }
        if (!nl || !ch) continue;
        int no = 0, ntr = 0;
        for (int k = 0; k < nl; k++) { int i = list[k]; if (rgba[i * 4 + 3] >= 128) { memcpy(op[no], rgba + i * 4, 3); opi[no++] = i; } else ntr++; }
        int cols[16][3], nc;
        if (!no) { nc = 1; cols[0][0] = cols[0][1] = cols[0][2] = 128; } else nc = quant((const u8 (*)[3])op, no, 16 - (ntr ? 1 : 0), 3, cols);
        u16 p16[16] = { 0 }; int k0 = ntr ? 1 : 0;
        for (int k = 0; k < nc; k++) { int v = (cols[k][0] >> 3) | ((cols[k][1] >> 3) << 5) | ((cols[k][2] >> 3) << 10); if (!v) v = 0x0421; p16[k0 + k] = (u16)v; }
        for (int k = 0; k < 16; k++) clut[pal * 16 + k] = p16[k];
        for (int k = 0; k < nl; k++) if (rgba[list[k] * 4 + 3] < 128) pix[list[k]] = 0;
        for (int k = 0; k < no; k++) pix[opi[k]] = (u8)(k0 + nearest_w((const int (*)[3])cols, nc, op[k][0], op[k][1], op[k][2]));
        chg[pal] = 1;
    }
    /* Bords des morceaux (portage, pas le site : --perso-dump reste identique à son fichier) : les texels qu'aucun
     * triangle n'utilise gardent l'indice du jeu, mais la palette du morceau voisin a été refaite ; les textures HD et le
     * lissage les lisent au bord du morceau (points blancs ou de couleur le long des coutures). Ils prennent l'indice du
     * texel voisin du morceau, sur 2 texels. */
    if (!custom_tout) for (int pass = 0; pass < 2; pass++) {
        static s8 own[TW * TH]; static u8 np[TW * TH]; memcpy(np, pix, sizeof np);
        if (!pass) for (int i = 0; i < TW * TH; i++) own[i] = pm[i] >= 0 && chg[pm[i]] ? pm[i] : -1;
        s8 nown[TW * TH]; memcpy(nown, own, sizeof nown);
        for (int y = 0; y < TH; y++) for (int x = 0; x < TW; x++) {
            int i = y * TW + x; if (pm[i] >= 0 || own[i] >= 0) continue;
            static const int D[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } };
            for (int k = 0; k < 8; k++) {
                int xx = x + D[k][0], yy = y + D[k][1], j = yy * TW + xx;
                if (xx < 0 || xx >= TW || yy < 0 || yy >= TH || own[j] < 0) continue;
                np[i] = pix[j]; nown[i] = own[j]; break;
            }
        }
        memcpy(pix, np, sizeof np); memcpy(own, nown, sizeof nown);
    }
    free(list); free(op); free(opi); free(rgba);
    u8 *d = malloc(st->size); memcpy(d, st->raw, st->size);
    for (int i = 0; i < 512; i++) { d[20 + 2 * i] = clut[i] & 0xff; d[21 + 2 * i] = clut[i] >> 8; }
    for (int y = 0; y < TH; y++) for (int x = 0; x < TW; x += 2) d[1044 + y * 64 + (x >> 1)] = (u8)(pix[y * TW + x] | (pix[y * TW + x + 1] << 4));
    return d;
}

/* ------------------------------------------------------------------ recettes (app.js recolor) */
typedef struct { int op; int a[3], b[3], c[3]; double deg, sat, light, contrast; int keep, keepWhite; } Recipe;   /* op : 1 hue 2 duo 3 mono 4 tri */
static void hsl(double r, double g, double b, double *H, double *S, double *L) {
    r /= 255; g /= 255; b /= 255;
    double mx = js_max(js_max(r, g), b), mn = js_min(js_min(r, g), b), l = (mx + mn) / 2, h = 0, s = 0;
    if (mx != mn) { double d = mx - mn; s = l > 0.5 ? d / (2 - mx - mn) : d / (mx + mn); h = mx == r ? (g - b) / d + (g < b ? 6 : 0) : mx == g ? (b - r) / d + 2 : (r - g) / d + 4; h *= 60; }
    *H = h; *S = s; *L = l;
}
static double hsl_f(double n, double h, double s, double l) {
    double k = fmod(n + h / 30, 12), a = s * js_min(l, 1 - l);
    return js_round(255 * (l - a * js_max(-1, js_min(js_min(k - 3, 9 - k), 1))));
}
static void mix(const int *p, const int *q, double t, double *o) { for (int i = 0; i < 3; i++) o[i] = js_round(p[i] + (q[i] - p[i]) * t); }
/* une couleur (r, g, b) par la recette : 1 et c si elle change (aussi pour l'aperçu par la palette, custom_tick).
 * Peau (keepSkin) : teinte 5..45, saturation TSL 0,18..0,8, ou au-delà si la couleur est claire (l >= 0,8 : la peau
 * claire, (255, 222, 189) du visage d'Irin, a une saturation TSL de 1 ; avant le 6 décembre 2026 elle était recolorée) */
static int recolor_px(double r, double g, double b, const Recipe *R, double *c) {
    double h, s, l;
    hsl(r, g, b, &h, &s, &l);
    if (R->keep && h >= 5 && h <= 45 && s >= 0.18 && (s <= 0.8 || l >= 0.8) && l >= 0.3 && l <= 0.88) return 0;
    if (R->keepWhite && s < 0.2 && l > 0.62) return 0;
    if (R->op == 1) {
        double H = fmod(h + R->deg + 360, 360), S = js_min(1, s * R->sat), L = js_max(0, js_min(1, l + R->light));
        c[0] = hsl_f(0, H, S, L); c[1] = hsl_f(8, H, S, L); c[2] = hsl_f(4, H, S, L);
    } else if (R->op == 3) { double v = js_max(0, js_min(1, (l - 0.5) * R->contrast + 0.5)); c[0] = c[1] = c[2] = js_round(v * 255); }
    else if (R->op == 2) mix(R->a, R->b, l, c);
    else if (R->op == 4) { if (l < 0.5) mix(R->a, R->b, l * 2, c); else mix(R->b, R->c, (l - 0.5) * 2, c); }
    else return 0;
    if (fabs(c[0] - r) + fabs(c[1] - g) + fabs(c[2] - b) < 6) return 0;
    return 1;
}
/* la recette sur la texture de course de la tenue st (dans st->over) ; keepSkin : la tête du modèle (visage, cheveux, cou,
 * casque) n'est pas touchée non plus, sauf Snowman (sa tête est de la neige : keepWhite) */
static void recolor(SlotSt *st, const Recipe *R) {
    const u8 *orig = st->orig, *head = R->keep && strcmp(RIDERS[st->r].id, "snow") ? st->m->head : 0; u8 *over = st->over;
    for (int i = 0; i < TW * TH * 4; i += 4) {
        double c[3];
        if (orig[i + 3] == 0 || (head && head[i >> 2]) || !recolor_px(orig[i], orig[i + 1], orig[i + 2], R, c)) continue;
        over[i] = clamp8(c[0]); over[i + 1] = clamp8(c[1]); over[i + 2] = clamp8(c[2]); over[i + 3] = 255;
    }
}

/* ------------------------------------------------------------------ écran WEAR / BOARDER : TITLE/CHR.DAT (menu.js) */
/* pose du menu des 13 parties du modèle (matrice monde relevée dans le menu du jeu) : r00..r22 (x 4096), tx, ty, tz */
static const short POSE[4][13][12] = {
    { { -1022, -521, 3924, -188, 4058, 489, -3954, -59, -1038, 128, -982, 9281 },
      { 3059, 0, 2717, 0, 4096, 0, -2718, 0, 3059, 66, -993, 9343 },
      { 3059, 0, 2717, 0, 4096, 0, -2718, 0, 3059, 66, -994, 9344 },
      { 2948, 296, 2819, -225, 4084, -195, -2828, -14, 2957, 44, -976, 9351 },
      { 2948, 1061, 2627, -225, 3870, -1314, -2828, 801, 2845, -121, -955, 9177 },
      { 969, -2987, 2614, -475, 2587, 3132, -3943, -1047, 266, 252, -823, 9344 },
      { 1654, 2424, 2841, -359, 3200, -2522, -3720, 772, 1509, -830, -1069, 9003 },
      { 2995, 615, 2717, -824, 4011, 0, -2662, -547, 3059, -120, -900, 9533 },
      { 2176, 615, 3406, -795, 4011, -217, -3370, -547, 2252, -61, -906, 9560 },
      { 2195, 541, 3406, -660, 4034, -217, -3386, -434, 2252, -14, -931, 9486 },
      { 3059, -15, 2717, 19, 4096, 0, -2718, 12, 3059, 65, -973, 9329 },
      { 3392, -15, 2285, 18, 4096, -3, -2287, 12, 3393, 70, -973, 9352 },
      { 3392, -15, 2285, 18, 4096, -3, -2287, 12, 3393, 70, -973, 9352 } },
    { { -3372, 123, 2313, 317, 4070, 244, -2298, 381, -3361, 46, -993, 9127 },
      { -3038, 401, 2712, 68, 4058, -526, -2742, -345, -3016, 36, -1004, 9181 },
      { -3264, 581, 2398, 0, 3979, -965, -2470, -769, -3171, -12, -993, 9282 },
      { -3723, 125, 1688, 293, 4065, 343, -1670, 434, -3706, 107, -1012, 9006 },
      { -3723, 471, 1625, 293, 4046, -507, -1670, -343, -3715, 32, -1027, 9168 },
      { -3246, -123, 2487, 297, 4036, 584, -2475, 645, -3189, 76, -973, 9087 },
      { -2847, -226, 2929, -108, 4080, 207, -2937, 68, -2841, 146, -1029, 9171 },
      { -3472, -618, 2072, -530, 4043, 317, -2100, 1, -3510, 397, -950, 8994 },
      { -3739, -606, 1541, -517, 4042, 336, -1577, 114, -3771, 397, -951, 8902 },
      { -3757, -480, 1541, -381, 4056, 336, -1573, 167, -3771, 315, -969, 8866 },
      { -3030, 98, 2747, 319, 4073, 206, -2733, 366, -3021, 150, -966, 8918 },
      { -3006, 69, 2776, 390, 4058, 321, -2751, 499, -2984, 165, -954, 8852 },
      { -3006, 69, 2776, 390, 4058, 321, -2751, 499, -2984, 165, -955, 8850 } },
    { { -1292, -39, -3884, 165, 4087, -95, 3876, -190, -1291, 26, -963, 9152 },
      { -1269, -247, -3884, -499, 4061, -95, 3857, 441, -1291, 41, -963, 9110 },
      { -1388, 166, -3848, 489, 4066, 0, 3818, -460, -1398, -50, -965, 9315 },
      { -1084, 668, -3889, -142, 4021, 730, 3941, 325, -1047, -72, -973, 9120 },
      { -1084, 578, -3904, -142, 4036, 637, 3941, 300, -1055, -55, -977, 9124 },
      { -682, 2145, -3415, 1146, 3420, 1921, 3862, -639, -1177, -173, -771, 9227 },
      { 603, -3184, -2494, -327, 2471, -3236, 4027, 669, 111, 1020, -793, 9000 },
      { -1365, -322, -3847, -601, 4049, -126, 3811, 522, -1398, 96, -935, 9024 },
      { -1365, 44, -3860, -601, 4042, 259, 3811, 652, -1342, -84, -928, 8960 },
      { -1365, 44, -3860, -601, 4042, 259, 3811, 652, -1342, -86, -929, 8959 },
      { -1385, 180, -3848, 12, 4091, 188, 3851, 51, -1385, -61, -972, 9172 },
      { -1385, 68, -3852, 12, 4094, 69, 3851, 10, -1386, -8, -974, 9192 },
      { -1385, 91, -3852, 12, 4093, 93, 3851, 18, -1386, -23, -974, 9187 } },
    { { 3972, -760, -619, 754, 4016, -63, 611, -54, 4042, -18, -848, 9240 },
      { 4040, 248, -608, -282, 4076, -189, 589, 226, 4040, -84, -856, 9222 },
      { 4045, -16, -632, 145, 4005, 836, 611, -848, 3956, -24, -846, 9465 },
      { 4039, -448, -475, 604, 3633, 1764, 222, -1813, 3655, -7, -845, 9464 },
      { 3749, -1373, 878, 872, 3557, 1800, -1377, -1464, 3555, 219, -856, 9552 },
      { 3875, 1162, -609, -713, 3445, 2077, 1097, -1865, 3465, -192, -789, 9469 },
      { 2510, 2082, -2463, -1073, 3475, 1853, 3032, -500, 2683, -529, -833, 9372 },
      { 4031, -353, -625, 252, 4035, -651, 668, 602, 3992, 83, -866, 9037 },
      { 4080, -335, 35, 335, 4064, -362, -11, 362, 4074, 77, -881, 9185 },
      { 4080, -337, -3, 335, 4078, 87, -11, -89, 4087, 78, -892, 9483 },
      { 4046, 202, -590, -121, 4054, 564, 609, -540, 4011, -91, -862, 9400 },
      { 3754, 146, -1623, -69, 4087, 213, 1624, -170, 3750, -79, -878, 9263 },
      { 3754, 200, -1617, -69, 4076, 350, 1624, -297, 3741, -115, -871, 9345 } }
};
typedef struct { u32 o; int x, y, w, h; } Blk;
typedef struct { Blk clut, img; } Tim;
typedef struct { int x0, nup, nlo; Tim up[8], lo[8]; u32 tmd; int ok; } MRider;
static int menu_scan(const u8 *chr, u32 len, MRider *R) {
    int nbk = 0, cap = 64; Blk *bk = malloc(cap * sizeof *bk);
    for (u32 o = 0; o + 12 < len; o += 2) {
        u32 L = le32(chr + o); int x = (int)le16(chr + o + 4), y = (int)le16(chr + o + 6), w = (int)le16(chr + o + 8), h = (int)le16(chr + o + 10);
        if (w && h && L == 12 + (u32)w * h * 2 && x < 1024 && y < 512 && L > 200) { if (nbk == cap) { cap *= 2; bk = realloc(bk, cap * sizeof *bk); } bk[nbk++] = (Blk){ o, x, y, w, h }; o += L - 2; }
    }
    int nt = 0; Tim *tims = malloc((nbk + 1) * sizeof *tims);
    for (int i = 0; i + 1 < nbk; i++) if (bk[i].w == 256 && bk[i].h == 1 && bk[i + 1].w == 64) { tims[nt].clut = bk[i]; tims[nt++].img = bk[i + 1]; i++; }
    int ok = 1;
    for (int r = 0; r < 4; r++) {
        MRider *M = &R[r]; memset(M, 0, sizeof *M); M->x0 = 512 + 64 * r;
        const Tim *last = 0;
        for (int k = 0; k < nt; k++) if (tims[k].img.x == M->x0) {
            last = &tims[k];
            if (tims[k].img.y == 0 && M->nup < 8) M->up[M->nup++] = tims[k];
            if (tims[k].img.y == 144 && M->nlo < 8) M->lo[M->nlo++] = tims[k];
        }
        if (!last) { ok = 0; break; }
        u32 after = last->img.o + 12 + 64 * 2 * (u32)last->img.h; M->tmd = 0; int found = 0;
        for (u32 o = after; o + 12 <= len; o += 4) if (le32(chr + o) == 0x41 && le32(chr + o + 8) == 13) { M->tmd = o; found = 1; break; }
        M->ok = found && M->nup >= 3 && M->nlo >= 3 && M->up[0].img.h == 144 && M->lo[0].img.h == 112;
    }
    free(bk); free(tims);
    return ok;
}
typedef struct { int k, nidx; int uv[4][2]; int idx[4]; u32 tp; } TPrim;
typedef struct { int nv, np; double (*v)[3]; TPrim *p; } TObj;
static int read_tmd(const u8 *d, u32 len, u32 base, TObj *objs) {    /* 13 objets */
    if (base + 12 > len || le32(d + base + 8) != 13) return 0;
    for (int k = 0; k < 13; k++) {
        u32 o = base + 12 + 28 * k; if (o + 28 > len) return 0;
        u32 vt = le32(d + o), nv = le32(d + o + 4), pt = le32(d + o + 16), np = le32(d + o + 20);
        if (nv > 4096 || np > 8192 || base + 12 + vt + 8 * nv > len) return 0;
        TObj *ob = &objs[k]; ob->nv = (int)nv; ob->v = malloc((nv + 1) * sizeof *ob->v); ob->p = malloc((np + 1) * sizeof *ob->p); ob->np = 0;
        for (u32 i = 0; i < nv; i++) for (int c = 0; c < 3; c++) ob->v[i][c] = s16v(d + base + 12 + vt + 8 * i + 2 * c);
        u32 q = base + 12 + pt;
        for (u32 i = 0; i < np; i++) {
            if (q + 4 > len) return 0;
            int ilen = d[q + 1], mode = d[q + 3]; u32 b = q + 4;
            int tex = mode & 4, quad = mode & 8, gour = mode & 0x10, nvp = quad ? 4 : 3;
            if (tex && (mode & 0xe0) == 0x20) {
                if (b + 4 * nvp + 16 > len) return 0;
                TPrim *t = &ob->p[ob->np++]; t->k = k; t->nidx = nvp;
                for (int v = 0; v < nvp; v++) { t->uv[v][0] = d[b + 4 * v]; t->uv[v][1] = d[b + 4 * v + 1]; }
                t->tp = le16(d + b + 6); u32 p = b + 4 * nvp;
                if (gour) for (int v = 0; v < nvp; v++) { t->idx[v] = (int)le16(d + p + 2); p += 4; }
                else { t->idx[0] = (int)le16(d + p + 2); for (int v = 1; v < nvp; v++) t->idx[v] = (int)le16(d + p + 4 + 2 * (v - 1)); }
            }
            q += 4 + ilen * 4;
        }
    }
    return 1;
}
static void closest(const double *p, const double *a, const double *b, const double *c, double *w) {   /* Ericson */
    double ab[3], ac[3], ap[3], bp[3], cp[3];
    for (int i = 0; i < 3; i++) { ab[i] = b[i] - a[i]; ac[i] = c[i] - a[i]; ap[i] = p[i] - a[i]; }
#define DOT(x, y) (x[0] * y[0] + x[1] * y[1] + x[2] * y[2])
    double d1 = DOT(ab, ap), d2 = DOT(ac, ap);
    if (d1 <= 0 && d2 <= 0) { w[0] = 1; w[1] = 0; w[2] = 0; return; }
    for (int i = 0; i < 3; i++) bp[i] = p[i] - b[i];
    double d3 = DOT(ab, bp), d4 = DOT(ac, bp);
    if (d3 >= 0 && d4 <= d3) { w[0] = 0; w[1] = 1; w[2] = 0; return; }
    double vc = d1 * d4 - d3 * d2; if (vc <= 0 && d1 >= 0 && d3 <= 0) { double v = d1 / (d1 - d3); w[0] = 1 - v; w[1] = v; w[2] = 0; return; }
    for (int i = 0; i < 3; i++) cp[i] = p[i] - c[i];
    double d5 = DOT(ab, cp), d6 = DOT(ac, cp);
    if (d6 >= 0 && d5 <= d6) { w[0] = 0; w[1] = 0; w[2] = 1; return; }
    double vb = d5 * d2 - d1 * d6; if (vb <= 0 && d2 >= 0 && d6 <= 0) { double ww = d2 / (d2 - d6); w[0] = 1 - ww; w[1] = 0; w[2] = ww; return; }
    double va = d3 * d6 - d5 * d4; if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) { double ww = (d4 - d3) / ((d4 - d3) + (d5 - d6)); w[0] = 0; w[1] = 1 - ww; w[2] = ww; return; }
#undef DOT
    double den = 1 / (va + vb + vc), v = vb * den, ww = vc * den; w[0] = 1 - v - ww; w[1] = v; w[2] = ww;
}
typedef struct { double p[3][3]; double uv[3][2]; int obj; } RTri;
static void ext(const double (*pts)[3], int n, double *lo, double *hi) {
    for (int i = 0; i < 3; i++) { lo[i] = 1e9; hi[i] = -1e9; }
    for (int k = 0; k < n; k++) for (int i = 0; i < 3; i++) { lo[i] = js_min(lo[i], pts[k][i]); hi[i] = js_max(hi[i], pts[k][i]); }
}
static double mean(const double (*pts)[3], int n, int i) { double s = 0; for (int k = 0; k < n; k++) s += pts[k][i]; return s / n; }
/* buildMap : pour chaque texel du menu (TIM du haut 128 x 144 puis du bas 128 x 112), le texel de course, -1 : aucun */
static int *build_map(const u8 *chr, u32 len, const MRider *R, int r, const Model *mdl) {
    TObj objs[13]; memset(objs, 0, sizeof objs);
    int *map = 0; double (*V[13])[3]; memset(V, 0, sizeof V);
    RTri *tris = 0; int ntri = 0;
    if (!read_tmd(chr, len, R->tmd, objs)) goto out;
    {   /* posed */
        int ref = 0; for (int k = 0; k < 13; k++) if (objs[k].nv > objs[ref].nv) ref = k;
        double R0[9], t0[3]; for (int i = 0; i < 9; i++) R0[i] = POSE[r][ref][i] / 4096.0; for (int i = 0; i < 3; i++) t0[i] = POSE[r][ref][9 + i];
        for (int k = 0; k < 13; k++) {
            double Rk[9], t[3]; for (int i = 0; i < 9; i++) Rk[i] = POSE[r][k][i] / 4096.0; for (int i = 0; i < 3; i++) t[i] = POSE[r][k][9 + i];
            V[k] = malloc((objs[k].nv + 1) * sizeof *V[k]);
            for (int j = 0; j < objs[k].nv; j++) {
                const double *v = objs[k].v[j]; double w[3], a[3];
                w[0] = Rk[0] * v[0] + Rk[1] * v[1] + Rk[2] * v[2]; w[1] = Rk[3] * v[0] + Rk[4] * v[1] + Rk[5] * v[2]; w[2] = Rk[6] * v[0] + Rk[7] * v[1] + Rk[8] * v[2];
                for (int i = 0; i < 3; i++) a[i] = w[i] + t[i] - t0[i];
                V[k][j][0] = R0[0] * a[0] + R0[3] * a[1] + R0[6] * a[2]; V[k][j][1] = R0[1] * a[0] + R0[4] * a[1] + R0[7] * a[2]; V[k][j][2] = R0[2] * a[0] + R0[5] * a[1] + R0[8] * a[2];
            }
        }
    }
    /* raceParts : modèle de course tourné face à la caméra */
    tris = malloc((size_t)mdl->n * 2 * sizeof *tris + 1);
    for (int i = 0; i < mdl->n; i++) {
        const Prim *t = &mdl->p[i]; if (!t->tex || (t->tp & 0xf) != 9) continue;
        static const int TI[2][3] = { { 0, 1, 2 }, { 1, 3, 2 } };
        for (int q = 0; q < (t->nv == 4 ? 2 : 1); q++) {
            RTri *T = &tris[ntri++]; T->obj = t->obj;
            for (int c = 0; c < 3; c++) { const int *v = t->v[TI[q][c]]; T->p[c][0] = v[2]; T->p[c][1] = v[1]; T->p[c][2] = -(double)v[0];
                                          T->uv[c][0] = t->uv[TI[q][c]][0]; T->uv[c][1] = t->uv[TI[q][c]][1]; }
        }
    }
    if (!ntri) goto out;
    {
        int nall = 0; for (int k = 0; k < 13; k++) nall += objs[k].nv;
        double (*allM)[3] = malloc((nall + 1) * sizeof *allM), (*allP)[3] = malloc((size_t)ntri * 3 * sizeof *allP);
        int q = 0; for (int k = 0; k < 13; k++) for (int j = 0; j < objs[k].nv; j++) memcpy(allM[q++], V[k][j], sizeof *allM);
        for (int i = 0; i < ntri; i++) for (int c = 0; c < 3; c++) memcpy(allP[i * 3 + c], tris[i].p[c], sizeof *allP);
        double mlo[3], mhi[3], plo[3], phi[3]; ext((const double (*)[3])allM, nall, mlo, mhi); ext((const double (*)[3])allP, ntri * 3, plo, phi);
        double s = (mhi[1] - mlo[1]) / (phi[1] - plo[1]);
        double cm[3] = { mean((const double (*)[3])allM, nall, 0), mhi[1], mean((const double (*)[3])allM, nall, 2) };
        double cpp[3] = { mean((const double (*)[3])allP, ntri * 3, 0), phi[1], mean((const double (*)[3])allP, ntri * 3, 2) };
        free(allM); free(allP);
        /* parties de course (ordre d'apparition) -> triangles ramenés au modèle du menu, centre */
        int ids[64], nid = 0;
        for (int i = 0; i < ntri; i++) { int f = 0; for (int k = 0; k < nid; k++) if (ids[k] == tris[i].obj) f = 1; if (!f && nid < 64) ids[nid++] = tris[i].obj; }
        RTri *pt = malloc((size_t)ntri * sizeof *pt); int pstart[65], pn[64], np2 = 0; double pc[64][3];
        for (int k = 0; k < nid; k++) {
            pstart[k] = np2; pn[k] = 0;
            for (int i = 0; i < ntri; i++) if (tris[i].obj == ids[k]) {
                RTri *T = &pt[np2++]; *T = tris[i];
                for (int c = 0; c < 3; c++) for (int j = 0; j < 3; j++) T->p[c][j] = (tris[i].p[c][j] - cpp[j]) * s + cm[j];
                pn[k]++;
            }
            for (int j = 0; j < 3; j++) { double a = 0; for (int i = 0; i < pn[k]; i++) for (int c = 0; c < 3; c++) a += pt[pstart[k] + i].p[c][j]; pc[k][j] = a / (pn[k] * 3); }
        }
        map = malloc(128 * 256 * sizeof(int)); for (int i = 0; i < 128 * 256; i++) map[i] = -1;
        for (int k = 0; k < 13; k++) {
            const TObj *o = &objs[k]; double c[3];
            for (int j = 0; j < 3; j++) c[j] = o->nv ? mean((const double (*)[3])V[k], o->nv, j) : NAN;
            int best = -1; double bd = 1e18;
            for (int i = 0; i < nid; i++) { double dx = c[0] - pc[i][0], dy = c[1] - pc[i][1], dz = c[2] - pc[i][2], dd = dx * dx + dy * dy + dz * dz; if (dd < bd) { bd = dd; best = i; } }
            if (best < 0) continue;   /* (le site s'arrêterait sur une erreur : partie vide) */
            const RTri *T = pt + pstart[best]; int nT = pn[best];
            double a0[3], a1[3], b0[3], b1[3]; ext((const double (*)[3])V[k], o->nv, a0, a1);
            { double (*tp)[3] = malloc((size_t)nT * 3 * sizeof *tp); for (int i = 0; i < nT; i++) for (int cc = 0; cc < 3; cc++) memcpy(tp[i * 3 + cc], T[i].p[cc], sizeof *tp);
              ext((const double (*)[3])tp, nT * 3, b0, b1); free(tp); }
            for (int pi = 0; pi < o->np; pi++) {
                const TPrim *pr = &o->p[pi];
                int tpx = (int)(pr->tp & 0xf) * 64, tpy = (int)((pr->tp >> 4) & 1) * 256;
                static const int TR[2][3] = { { 0, 1, 2 }, { 1, 3, 2 } };
                for (int q2 = 0; q2 < (pr->nidx == 4 ? 2 : 1); q2++) {
                    int i0 = TR[q2][0], i1 = TR[q2][1], i2 = TR[q2][2];
                    if (pr->idx[i0] >= o->nv || pr->idx[i1] >= o->nv || pr->idx[i2] >= o->nv) continue;
                    const int *U0 = pr->uv[i0], *U1 = pr->uv[i1], *U2 = pr->uv[i2];
                    const double *X0 = V[k][pr->idx[i0]], *X1 = V[k][pr->idx[i1]], *X2 = V[k][pr->idx[i2]];
                    double A0 = U1[0] - U0[0], A1 = U2[0] - U0[0], A2 = U1[1] - U0[1], A3 = U2[1] - U0[1], det = A0 * A3 - A1 * A2;
                    if (fabs(det) < 1e-6) continue;
                    int ux0 = U0[0], ux1 = U0[0], uy0 = U0[1], uy1 = U0[1];
                    const int *UU[3] = { U0, U1, U2 };
                    for (int j = 1; j < 3; j++) { if (UU[j][0] < ux0) ux0 = UU[j][0]; if (UU[j][0] > ux1) ux1 = UU[j][0]; if (UU[j][1] < uy0) uy0 = UU[j][1]; if (UU[j][1] > uy1) uy1 = UU[j][1]; }
                    for (int ty = uy0; ty <= uy1; ty++) for (int tx = ux0; tx <= ux1; tx++) {
                        double px = tx + 0.5 - U0[0], py = ty + 0.5 - U0[1];
                        double l1 = (A3 * px - A1 * py) / det, l2 = (-A2 * px + A0 * py) / det, l0 = 1 - l1 - l2;
                        if (l0 < -0.05 || l1 < -0.05 || l2 < -0.05) continue;
                        int gx = (tpx - R->x0) * 2 + tx, gy = tpy + ty; if (gx < 0 || gx >= 128 || gy < 0 || gy >= 256) continue;
                        if (map[gy * 128 + gx] >= 0) continue;
                        double p[3];
                        for (int j = 0; j < 3; j++) { double v = l0 * X0[j] + l1 * X1[j] + l2 * X2[j]; p[j] = a1[j] - a0[j] > 1 ? (v - a0[j]) / (a1[j] - a0[j]) * (b1[j] - b0[j]) + b0[j] : v; }
                        int have = 0; double bb0 = 0, bb1 = 0, bdist = 1e18;
                        for (int ti = 0; ti < nT; ti++) {
                            const RTri *t = &T[ti]; double w[3], qq[3];
                            closest(p, t->p[0], t->p[1], t->p[2], w);
                            for (int j = 0; j < 3; j++) qq[j] = w[0] * t->p[0][j] + w[1] * t->p[1][j] + w[2] * t->p[2][j];
                            double e0 = qq[0] - p[0], e1 = qq[1] - p[1], e2 = qq[2] - p[2], dd = e0 * e0 + e1 * e1 + e2 * e2;
                            if (dd < bdist) { bdist = dd; have = 1; bb0 = w[0] * t->uv[0][0] + w[1] * t->uv[1][0] + w[2] * t->uv[2][0]; bb1 = w[0] * t->uv[0][1] + w[1] * t->uv[1][1] + w[2] * t->uv[2][1]; }
                        }
                        if (have) map[gy * 128 + gx] = (int)(js_min(255, floor(bb1)) * 128 + js_min(127, floor(bb0)));
                    }
                }
            }
        }
        free(pt);
    }
out:
    for (int k = 0; k < 13; k++) { free(objs[k].v); free(objs[k].p); free(V[k]); }
    free(tris);
    return map;
}
static void tim_rgba(const u8 *chr, const Tim *t, u8 *out) {
    int n = t->img.w * 2 * t->img.h; const u8 *o = chr + t->img.o + 12;
    for (int i = 0; i < n; i++) { u32 c = le16(chr + t->clut.o + 12 + 2 * o[i]); out[i * 4] = (u8)((c & 31) << 3); out[i * 4 + 1] = (u8)(((c >> 5) & 31) << 3); out[i * 4 + 2] = (u8)(((c >> 10) & 31) << 3); out[i * 4 + 3] = c == 0 ? 0 : 255; }
}
static void write_tim(u8 *chr, const Tim *t, const u8 *rgba) {   /* writeTIM : 256 couleurs (0x0000 gardé pour la transparence) */
    int n = t->img.w * 2 * t->img.h, no = 0, ntr = 0;
    u8 (*px)[3] = malloc((size_t)n * 3 + 3); int *pi = malloc((size_t)n * sizeof(int) + 4);
    for (int i = 0; i < n; i++) { if (rgba[i * 4 + 3] < 128) ntr++; else { memcpy(px[no], rgba + i * 4, 3); pi[no++] = i; } }
    int cols[256][3], nc, k0 = ntr ? 1 : 0;
    u32 co = t->clut.o + 12; if (k0) { chr[co] = 0; chr[co + 1] = 0; }
    if (no) nc = quant((const u8 (*)[3])px, no, ntr ? 255 : 256, 4, cols);
    else { nc = 0; chr[co + 2 * k0] = 0x21; chr[co + 2 * k0 + 1] = 0x04; }   /* Board.quant([]) : une couleur NaN -> 0x0421 */
    for (int k = 0; k < nc; k++) { int v = (cols[k][0] >> 3) | ((cols[k][1] >> 3) << 5) | ((cols[k][2] >> 3) << 10); if (!v) v = 0x0421; chr[co + 2 * (k + k0)] = v & 255; chr[co + 2 * (k + k0) + 1] = (u8)(v >> 8); }
    u32 io = t->img.o + 12;
    for (int i = 0; i < n; i++) if (rgba[i * 4 + 3] < 128) chr[io + i] = 0;
    int *cache = malloc(sizeof(int) << 18); memset(cache, 0xff, sizeof(int) << 18);
    for (int k = 0; k < no; k++) {
        int key = (px[k][0] >> 2) << 12 | (px[k][1] >> 2) << 6 | (px[k][2] >> 2), b = cache[key];
        if (b < 0) { b = nearest_w((const int (*)[3])cols, nc, px[k][0], px[k][1], px[k][2]); cache[key] = b; }
        chr[io + pi[k]] = (u8)(b + k0);
    }
    free(cache); free(px); free(pi);
}
static void menu_apply(const int *map, u8 *up, u8 *lo, const u8 *over, const u8 *orig) {   /* MenuSkin.apply (en place) */
    for (int g = 0; g < 128 * 256; g++) {
        int ri = map[g]; if (ri < 0 || !over[ri * 4 + 3]) continue;
        u8 *dst = g < 128 * 144 ? up : lo; int di = (g < 128 * 144 ? g : g - 128 * 144) * 4;
        if (!dst[di + 3]) continue;
        double Lm = 0.3 * dst[di] + 0.59 * dst[di + 1] + 0.11 * dst[di + 2] + 8, Lr = 0.3 * orig[ri * 4] + 0.59 * orig[ri * 4 + 1] + 0.11 * orig[ri * 4 + 2] + 8;
        double k = js_max(0.7, js_min(1.35, Lm / Lr));
        dst[di] = clamp8(over[ri * 4] * k); dst[di + 1] = clamp8(over[ri * 4 + 1] * k); dst[di + 2] = clamp8(over[ri * 4 + 2] * k);
    }
}

/* ------------------------------------------------------------------ PNG (8 bits, non entrelacé ; comme skins/cb2skins.js) */
typedef struct { int w, h; u8 *rgba; char name[96], style[48], type[48], slot[48]; } Png;
static void latin1_utf8(const u8 *s, size_t n, char *o, size_t on) {
    size_t k = 0; for (size_t i = 0; i < n && k + 3 < on; i++) { if (s[i] < 0x80) o[k++] = (char)s[i]; else { o[k++] = (char)(0xc0 | s[i] >> 6); o[k++] = (char)(0x80 | (s[i] & 0x3f)); } } o[k] = 0;
}
static const char *png_decode(const u8 *b, size_t n, Png *P) {
    memset(P, 0, sizeof *P);
    if (n < 8 || memcmp(b, "\x89PNG", 4)) return "pas une image PNG";
    size_t o = 8; int depth = 0, ct = -1, il = 0; const u8 *pal = 0, *trns = 0; u32 npal = 0, ntrns = 0;
    u8 *idat = 0; size_t ni = 0;
    while (o + 12 <= n) {
        u32 len = (u32)b[o] << 24 | b[o + 1] << 16 | b[o + 2] << 8 | b[o + 3]; const u8 *ty = b + o + 4, *d = b + o + 8;
        if (o + 12 + (size_t)len > n) break;
        if (!memcmp(ty, "IHDR", 4) && len >= 13) { P->w = (int)((u32)d[0] << 24 | d[1] << 16 | d[2] << 8 | d[3]); P->h = (int)((u32)d[4] << 24 | d[5] << 16 | d[6] << 8 | d[7]); depth = d[8]; ct = d[9]; il = d[12]; }
        else if (!memcmp(ty, "PLTE", 4)) { pal = d; npal = len / 3; }
        else if (!memcmp(ty, "tRNS", 4)) { trns = d; ntrns = len; }
        else if (!memcmp(ty, "IDAT", 4)) { idat = realloc(idat, ni + len + 1); memcpy(idat + ni, d, len); ni += len; }
        else if (!memcmp(ty, "tEXt", 4) || !memcmp(ty, "iTXt", 4)) {
            size_t kl = strnlen((const char *)d, len); if (kl >= len) goto next;
            const u8 *v = d + kl + 1; size_t vl = len - kl - 1; int utf = ty[0] == 'i';
            if (utf) { if (vl < 2 || v[0]) goto next; v += 2; vl -= 2; for (int z = 0; z < 2; z++) { size_t l = strnlen((const char *)v, vl); if (l >= vl) goto next; v += l + 1; vl -= l + 1; } }
            char *dst = !strncmp((const char *)d, "cb2name", kl) && kl == 7 ? P->name : !strncmp((const char *)d, "cb2style", kl) && kl == 8 ? P->style
                      : !strncmp((const char *)d, "cb2type", kl) && kl == 7 ? P->type : !strncmp((const char *)d, "cb2slot", kl) && kl == 7 ? P->slot : 0;
            size_t cap = dst == P->name ? sizeof P->name : sizeof P->style;
            if (dst) { if (utf) { size_t l = vl < cap - 1 ? vl : cap - 1; memcpy(dst, v, l); dst[l] = 0; } else latin1_utf8(v, vl, dst, cap); }
        }
        else if (!memcmp(ty, "IEND", 4)) break;
    next:
        o += 12 + len;
    }
    static const int BPP[7] = { 1, 0, 3, 1, 2, 0, 4 };
    if (depth != 8 || il || ct < 0 || ct > 6 || !BPP[ct]) { free(idat); return "PNG non géré (8 bits non entrelacé seulement)"; }
    if (P->w <= 0 || P->h <= 0 || P->w > 4096 || P->h > 4096 || ni < 6) { free(idat); return "PNG illisible"; }
    if (ct == 3 && !pal) { free(idat); return "PNG sans palette"; }
    int bpp = BPP[ct]; size_t stride = (size_t)P->w * bpp, rn = (stride + 1) * P->h;
    u8 *raw = malloc(rn), *px = malloc(stride * P->h);
    if ((size_t)chd_inflate(idat + 2, ni - 2, raw, rn) != rn) { free(idat); free(raw); free(px); return "PNG : données compressées illisibles"; }
    free(idat);
    for (int y = 0; y < P->h; y++) {
        int f = raw[y * (stride + 1)]; const u8 *line = raw + y * (stride + 1) + 1; u8 *cur = px + y * stride; const u8 *prev = y ? cur - stride : 0;
        for (size_t i = 0; i < stride; i++) {
            int a = i >= (size_t)bpp ? cur[i - bpp] : 0, bb = prev ? prev[i] : 0, c = i >= (size_t)bpp && prev ? prev[i - bpp] : 0, v = line[i];
            if (f == 1) v += a; else if (f == 2) v += bb; else if (f == 3) v += (a + bb) >> 1;
            else if (f == 4) { int p = a + bb - c, pa = abs(p - a), pb = abs(p - bb), pc = abs(p - c); v += pa <= pb && pa <= pc ? a : pb <= pc ? bb : c; }
            cur[i] = (u8)v;
        }
    }
    free(raw);
    P->rgba = malloc((size_t)P->w * P->h * 4);
    for (int i = 0; i < P->w * P->h; i++) {
        u8 r, g, bl, al = 255;
        if (ct == 0) r = g = bl = px[i]; else if (ct == 4) { r = g = bl = px[i * 2]; al = px[i * 2 + 1]; }
        else if (ct == 2) { r = px[i * 3]; g = px[i * 3 + 1]; bl = px[i * 3 + 2]; }
        else if (ct == 6) { r = px[i * 4]; g = px[i * 4 + 1]; bl = px[i * 4 + 2]; al = px[i * 4 + 3]; }
        else { u32 k = px[i]; if (k < npal) { r = pal[k * 3]; g = pal[k * 3 + 1]; bl = pal[k * 3 + 2]; } else r = g = bl = 0; al = trns && k < ntrns ? trns[k] : 255; }
        u8 *q = P->rgba + i * 4; q[0] = r; q[1] = g; q[2] = bl; q[3] = al;
    }
    free(px);
    return 0;
}
static int b64v(int c) { return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' || c == '-' ? 62 : c == '/' || c == '_' ? 63 : -1; }
static u8 *b64dec(const char *s, size_t *n) {
    size_t l = strlen(s); u8 *o = malloc(l * 3 / 4 + 4); u32 acc = 0; int bits = 0; size_t k = 0;
    for (size_t i = 0; i < l; i++) { int v = b64v((unsigned char)s[i]); if (v < 0) { if (s[i] == '=') break; continue; } acc = acc << 6 | (u32)v; bits += 6; if (bits >= 8) { bits -= 8; o[k++] = (u8)(acc >> bits); } }
    *n = k; return o;
}

/* ------------------------------------------------------------------ JSON (ce qu'il faut pour un .cb2skin.json) */
typedef struct Js { int t; double num; char *str; int n; char **keys; struct Js *kids; } Js;   /* t : 0 null 1 faux 2 vrai 3 nombre 4 texte 5 liste 6 objet */
static const char *jp; static int jerr;
static void jws(void) { while (*jp == ' ' || *jp == '\t' || *jp == '\n' || *jp == '\r') jp++; }
static void js_utf8(u32 c, char **o) {
    if (c < 0x80) *(*o)++ = (char)c; else if (c < 0x800) { *(*o)++ = (char)(0xc0 | c >> 6); *(*o)++ = (char)(0x80 | (c & 0x3f)); }
    else if (c < 0x10000) { *(*o)++ = (char)(0xe0 | c >> 12); *(*o)++ = (char)(0x80 | ((c >> 6) & 0x3f)); *(*o)++ = (char)(0x80 | (c & 0x3f)); }
    else { *(*o)++ = (char)(0xf0 | c >> 18); *(*o)++ = (char)(0x80 | ((c >> 12) & 0x3f)); *(*o)++ = (char)(0x80 | ((c >> 6) & 0x3f)); *(*o)++ = (char)(0x80 | (c & 0x3f)); }
}
static char *jstr(void) {
    if (*jp != '"') { jerr = 1; return 0; }
    const char *s = ++jp; while (*jp && *jp != '"') { if (*jp == '\\' && jp[1]) jp++; jp++; }
    if (!*jp) { jerr = 1; return 0; }
    char *o = malloc((size_t)(jp - s) * 2 + 1), *w = o;
    for (const char *p = s; p < jp; p++) {
        if (*p != '\\') { *w++ = *p; continue; }
        p++;
        switch (*p) {
        case 'n': *w++ = '\n'; break; case 't': *w++ = '\t'; break; case 'r': *w++ = '\r'; break; case 'b': *w++ = '\b'; break; case 'f': *w++ = '\f'; break;
        case 'u': { u32 c = 0; for (int i = 1; i <= 4 && p[i]; i++) c = c << 4 | (u32)(isdigit((unsigned char)p[i]) ? p[i] - '0' : (tolower((unsigned char)p[i]) - 'a' + 10) & 15); p += 4;
                    if (c >= 0xd800 && c < 0xdc00 && p[1] == '\\' && p[2] == 'u') { u32 d = 0; for (int i = 3; i <= 6 && p[i]; i++) d = d << 4 | (u32)(isdigit((unsigned char)p[i]) ? p[i] - '0' : (tolower((unsigned char)p[i]) - 'a' + 10) & 15);
                                                                                    if (d >= 0xdc00 && d < 0xe000) { c = 0x10000 + ((c - 0xd800) << 10) + (d - 0xdc00); p += 6; } }
                    js_utf8(c, &w); break; }
        default: *w++ = *p;
        }
    }
    *w = 0; jp++; return o;
}
static void jval(Js *v, int depth) {
    memset(v, 0, sizeof *v); jws();
    if (depth > 16) { jerr = 1; return; }
    if (*jp == '{' || *jp == '[') {
        int obj = *jp++ == '{'; v->t = obj ? 6 : 5; jws();
        if (*jp == (obj ? '}' : ']')) { jp++; return; }
        for (;;) {
            jws(); char *k = 0;
            if (obj) { k = jstr(); if (jerr) return; jws(); if (*jp != ':') { jerr = 1; free(k); return; } jp++; }
            v->kids = realloc(v->kids, (v->n + 1) * sizeof(Js)); v->keys = realloc(v->keys, (v->n + 1) * sizeof(char *));
            v->keys[v->n] = k; jval(&v->kids[v->n], depth + 1); v->n++; if (jerr) return;
            jws(); if (*jp == ',') { jp++; continue; }
            if (*jp == (obj ? '}' : ']')) { jp++; return; }
            jerr = 1; return;
        }
    }
    if (*jp == '"') { v->t = 4; v->str = jstr(); return; }
    if (!strncmp(jp, "true", 4)) { v->t = 2; jp += 4; return; }
    if (!strncmp(jp, "false", 5)) { v->t = 1; jp += 5; return; }
    if (!strncmp(jp, "null", 4)) { v->t = 0; jp += 4; return; }
    char *e; v->num = strtod(jp, &e); if (e == jp) { jerr = 1; return; } v->t = 3; jp = e;
}
static void jfree(Js *v) { for (int i = 0; i < v->n; i++) { jfree(&v->kids[i]); free(v->keys[i]); } free(v->kids); free(v->keys); free(v->str); }
static const Js *jget(const Js *o, const char *k) { if (!o || o->t != 6) return 0; for (int i = 0; i < o->n; i++) if (!strcmp(o->keys[i], k)) return &o->kids[i]; return 0; }
static const char *jtxt(const Js *o, const char *k) { const Js *v = jget(o, k); return v && v->t == 4 ? v->str : 0; }
static int jtruthy(const Js *v) { return v && (v->t == 2 || (v->t == 3 && v->num != 0 && v->num == v->num) || (v->t == 4 && v->str[0]) || v->t >= 5); }

/* ------------------------------------------------------------------ fichiers des dossiers */
#define MAXF 64
typedef struct { char file[200]; char name[96]; int r, s, on; Recipe rc; int is_recipe; u8 *over; } Costume;
static Costume cos_[MAXF]; static int ncos, cos_err;
typedef struct { char file[200]; char name[96]; u8 *data; int style, type, slot; u8 rgba[BW * BH * 4]; } BoardF;   /* slot : -1 = carte */
static BoardF brd[MAXF]; static int nbrd, brd_err, brd_sel = -1;     /* brd_sel : -1 aucune */
static BoardF pla[MAXF]; static int npla;                            /* posées sur une place (cb2slot) */
static char ini_board[200]; static int ini_board_set;            /* planche_perso= du .ini */
enum { CP_AUTO = -2, CP_SPECIAL = -3, CP_NON = -1 };
static int ini_cplace = CP_AUTO, ini_cplace_set;                 /* planche_carte_place= : auto, special, non, 0..20 */
static int choice[NRIDERS];                                       /* costume choisi de chaque rider (-1 : tenue du jeu) */
static char ini_ch_id[NRIDERS][12], ini_ch_file[NRIDERS][200]; static int nini_ch, ini_old_off;   /* costume_<rider>= ; tenue_coupee= (ancien) */
int custom_tout;                                                  /* tests (--perso-dump) : toutes les tenues imposées, comme le site */
static int ready;
static char board_name_eu[] = "BESCES-00992BOARD1", board_name_us[] = "BASCUS-94358BOARD1";
static const char *board_name; static u8 *board_header;          /* en-tête de sauvegarde (0x200 octets, de l'exe) */
static u8 *chr0; static u32 chr_len, chr_lba; static MRider mrid[4]; static int menu_ok;
static int *mmap_[4];
static int loc_ok; static u32 loc_lba[4], loc_size[4];           /* gray snow eg es */
/* écran WEAR (custom_tick) : wear_ok = MAIN_SEL.BIN du disque européen (jeu d'origine ou Remix), adresses ci-dessous ;
 * boss_wear : Remix, Boss y a sa ligne (bossout.py) */
static int wear_ok, boss_wear, nwear;
static int wsel = -1;                            /* costume perso de l'écran WEAR, ou du rider validé, servi (-1 : aucun) */
static u8 wbad[MAXF];                            /* tenue de l'écran WEAR inutilisable (fichier du jeu illisible) */
/* le costume du rider r se choisit sur l'écran WEAR : Yaggi, Jin, Cindy, Irin ; Remix : Boss, Jicchi, Nick, Kelly */
static int wear_rider(int r) { return !custom_tout && wear_ok && (r < 4 || (r == 4 && boss_wear) || (RIDERS[r].crew && crew_ok)); }
/* la tenue de la place (r, s) se choisit sur l'écran WEAR (veste + pantalon des 4 premiers, pas les tenues cachées) */
static int in_wear(int r, int s) { return wear_rider(r) && (r >= 4 || RIDERS[r].slots[s].kind == COMBO); }

static int hexcol(const char *s, int *o) {
    if (!s || s[0] != '#' || strlen(s) < 7) return 0;
    for (int i = 0; i < 3; i++) { char b[3] = { s[1 + 2 * i], s[2 + 2 * i], 0 }; char *e; long v = strtol(b, &e, 16); if (*e) return 0; o[i] = (int)v; }
    return 1;
}
static void set_name(char *dst, size_t n, const char *src) {     /* coupé sur un caractère entier (UTF-8) */
    size_t l = strlen(src); if (l >= n) { l = n - 1; while (l && ((unsigned char)src[l] & 0xc0) == 0x80) l--; }
    memcpy(dst, src, l); dst[l] = 0;
}
static void base_name(const char *file, char *o, size_t n) {
    char t[200]; snprintf(t, sizeof t, "%s", file);
    char *p = strstr(t, ".cb2skin.json"); if (!p) p = strstr(t, ".cb2board.png"); if (!p) p = strrchr(t, '.'); if (p) *p = 0;
    set_name(o, n, t);
}
static const char *load_costume(const u8 *b, size_t n, Costume *c) {
    char *s = malloc(n + 1); memcpy(s, b, n); s[n] = 0;
    Js root; jp = s; jerr = 0; if (n >= 3 && !memcmp(s, "\xef\xbb\xbf", 3)) jp += 3;
    jval(&root, 0); free(s);
    const char *err = 0;
    if (jerr || root.t != 6) { err = "JSON illisible"; goto out; }
    const char *f = jtxt(&root, "format"), *rid = jtxt(&root, "rider"), *sid = jtxt(&root, "slot"), *nm = jtxt(&root, "name");
    if (!f || strcmp(f, "cb2skin")) { err = "ce n'est pas une tenue Cool Boarders 2 (\"format\": \"cb2skin\")"; goto out; }
    c->r = c->s = -1;
    for (int r = 0; r < NRIDERS; r++) if (rid && !strcmp(RIDERS[r].id, rid)) for (int k = 0; k < RIDERS[r].nslots; k++) if (sid && !strcmp(RIDERS[r].slots[k].id, sid)) { c->r = r; c->s = k; }
    if (c->r < 0) { err = "tenue inconnue (rider / slot)"; goto out; }
    if (nm && nm[0]) set_name(c->name, sizeof c->name, nm);
    const Js *R = jget(&root, "recipe");
    if (R && R->t == 6) {
        const char *op = jtxt(R, "op"); Recipe *rc = &c->rc; memset(rc, 0, sizeof *rc); c->is_recipe = 1;
        rc->op = !op ? 0 : !strcmp(op, "hue") ? 1 : !strcmp(op, "duo") ? 2 : !strcmp(op, "mono") ? 3 : !strcmp(op, "tri") ? 4 : 0;
        if (!rc->op) { err = "recette inconnue (op : hue, duo, mono, tri)"; goto out; }
        const Js *v;
        v = jget(R, "deg"); rc->deg = v && v->t == 3 && v->num ? v->num : 0;
        v = jget(R, "sat"); rc->sat = v && v->t != 0 ? (v->t == 3 ? v->num : v->t == 2 ? 1 : v->t == 1 ? 0 : NAN) : 1;
        v = jget(R, "light"); rc->light = v && v->t == 3 && v->num ? v->num : 0;
        v = jget(R, "contrast"); rc->contrast = v && v->t == 3 && v->num ? v->num : 1.2;
        v = jget(R, "keepSkin"); rc->keep = !(v && v->t == 1);
        rc->keepWhite = jtruthy(jget(R, "keepWhite"));
        if ((rc->op == 2 || rc->op == 4) && (!hexcol(jtxt(R, "a"), rc->a) || !hexcol(jtxt(R, "b"), rc->b))) { err = "recette : couleurs a / b attendues (#rrggbb)"; goto out; }
        if (rc->op == 4 && !hexcol(jtxt(R, "c"), rc->c)) { err = "recette : couleur c attendue (#rrggbb)"; goto out; }
    } else {
        const char *png = jtxt(&root, "png"), *comma = png ? strchr(png, ',') : 0;
        if (!comma) { err = "ni image (\"png\") ni recette (\"recipe\")"; goto out; }
        size_t pn; u8 *pb = b64dec(comma + 1, &pn); Png P; const char *e = png_decode(pb, pn, &P); free(pb);
        if (e) { err = e; goto out; }
        if (P.w != TW || P.h != TH) { free(P.rgba); err = "image de tenue de taille inattendue (128 x 256 attendu)"; goto out; }
        c->over = P.rgba;
    }
out:
    jfree(&root);
    return err;
}

/* ---- planches (board.js) */
static u32 bchecksum(const u8 *b, int n) { u32 t = 0x6b383658; for (int i = 0; i < n; i++) { u32 x = b[i]; t ^= (x << (i & 31)) | (x << ((32 - i) & 31)); } return t; }
static void frame_fix(u8 *c, int i) { u8 x = 0; for (int k = 0; k < 127; k++) x ^= c[i * 128 + k]; c[i * 128 + 127] = x; }
static int card_find(const u8 *c, const char *name) {
    for (int i = 1; i < 16; i++) { if (c[i * 128] != 0x51) continue; char s[21] = { 0 }; for (int k = 0; k < 20 && c[i * 128 + 10 + k]; k++) s[k] = (char)c[i * 128 + 10 + k]; if (!strcmp(s, name)) return i; }
    return -1;
}
static int card_chain(const u8 *c, int first, int *out) {
    int n = 0, i = first, k = 0;
    while (i > 0 && i < 16 && k++ < 16) { out[n++] = i; u32 nx = c[i * 128 + 8] | c[i * 128 + 9] << 8; if (nx == 0xffff) break; i = (int)nx + 1; }
    return n;
}
static int card_write(u8 *c, const char *name, const u8 *data, int len) {   /* Board.writeFile (len : multiple de 8192) */
    int nbk = len / 8192, ch[16], old = card_find(c, name);
    if (old > 0) { int n = card_chain(c, old, ch); for (int k = 0; k < n; k++) { int o = ch[k] * 128; memset(c + o, 0, 128); c[o] = 0xa0; c[o + 8] = c[o + 9] = 0xff; frame_fix(c, ch[k]); } }
    int fr[16], nf = 0; for (int i = 1; i < 16 && nf < nbk; i++) if (c[i * 128] >= 0xa0 && c[i * 128] <= 0xa3) fr[nf++] = i;
    if (nf < nbk) return 0;
    for (int k = 0; k < nbk; k++) {
        int b = fr[k], o = b * 128; memset(c + o, 0, 128);
        c[o] = k == 0 ? 0x51 : k == nbk - 1 ? 0x53 : 0x52;
        if (k == 0) { c[o + 4] = len & 0xff; c[o + 5] = (len >> 8) & 0xff; c[o + 6] = (u8)(len >> 16); for (int j = 0; name[j]; j++) c[o + 10 + j] = (u8)name[j]; }
        int nx = k == nbk - 1 ? 0xffff : fr[k + 1] - 1; c[o + 8] = nx & 0xff; c[o + 9] = (u8)(nx >> 8); frame_fix(c, b);
        memcpy(c + b * 8192, data + k * 8192, 8192);
    }
    return 1;
}
static void board_preview(BoardF *B) {                                   /* Board.decode */
    const u8 *d = B->data + 0x200;
    B->style = (d[8] | d[9] << 8) >> 2; B->type = (d[8] | d[9] << 8) & 3;
    for (int i = 0; i < BW * BH; i++) { u32 c = le16(d + 0x10 + 2 * d[0x210 + i]); c2rgb(c, B->rgba + i * 4); B->rgba[i * 4 + 3] = 255; }
}
static void cover(const Png *P, u8 *out) {                               /* cb2skins.js cover : 128 x 64, centré, fond blanc */
    double s = js_max((double)BW / P->w, (double)BH / P->h), ox = (P->w - BW / s) / 2, oy = (P->h - BH / s) / 2;
#define AT(x, y, c) P->rgba[((int)js_min(P->h - 1, js_max(0, y)) * P->w + (int)js_min(P->w - 1, js_max(0, x))) * 4 + c]
    for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) {
        double fx = ox + (x + 0.5) / s - 0.5, fy = oy + (y + 0.5) / s - 0.5, x0 = floor(fx), y0 = floor(fy), dx = fx - x0, dy = fy - y0, px[4];
        for (int c = 0; c < 4; c++) px[c] = AT(x0, y0, c) * (1 - dx) * (1 - dy) + AT(x0 + 1, y0, c) * dx * (1 - dy) + AT(x0, y0 + 1, c) * (1 - dx) * dy + AT(x0 + 1, y0 + 1, c) * dx * dy;
        double al = px[3] / 255; for (int c = 0; c < 3; c++) out[(y * BW + x) * 4 + c] = clamp8(px[c] * al + 255 * (1 - al)); out[(y * BW + x) * 4 + 3] = 255;
    }
#undef AT
}
static void board_encode(const u8 *rgba, int style, int type, u8 *f) {   /* Board.encode */
    memset(f, 0, BSIZE); memcpy(f, board_header, 0x200); u8 *d = f + 0x200;
    u8 (*px)[3] = malloc(BW * BH * 3); for (int i = 0; i < BW * BH; i++) memcpy(px[i], rgba + i * 4, 3);
    int keys[33], nu = 0, cols[32][3], nc;
    for (int i = 0; i < BW * BH && nu <= 32; i++) {
        int k = ((px[i][0] >> 3) << 10) | ((px[i][1] >> 3) << 5) | (px[i][2] >> 3), f2 = 0;
        for (int j = 0; j < nu; j++) if (keys[j] == k) f2 = 1;
        if (!f2) { keys[nu] = k; if (nu < 32) for (int c = 0; c < 3; c++) cols[nu][c] = px[i][c]; nu++; }
    }
    nc = nu <= 32 ? nu : quant((const u8 (*)[3])px, BW * BH, 32, 4, cols);
    memcpy(d, "ORGBOARD", 8); d[8] = (u8)(style * 4 + type);
    for (int k = 0; k < nc; k++) { int v = 0x8000 | (cols[k][0] >> 3) | ((cols[k][1] >> 3) << 5) | ((cols[k][2] >> 3) << 10); d[0x10 + 2 * k] = v & 0xff; d[0x11 + 2 * k] = (u8)(v >> 8); }
    for (int k = nc; k < 256; k++) { d[0x10 + 2 * k] = 0; d[0x11 + 2 * k] = 0x80; }
    for (int i = 0; i < BW * BH; i++) d[0x210 + i] = (u8)nearest_w((const int (*)[3])cols, nc, px[i][0], px[i][1], px[i][2]);
    u32 ck = bchecksum(d + 0x10, 0x2200); d[12] = ck & 0xff; d[13] = (ck >> 8) & 0xff; d[14] = (ck >> 16) & 0xff; d[15] = (u8)(ck >> 24);
    free(px);
}
static int parse_style(const char *s) {
    if (!s || !s[0]) return 0;
    char t[48]; int k = 0; for (const char *p = s; *p && k < 47; p++) if (isalnum((unsigned char)*p)) t[k++] = (char)tolower((unsigned char)*p); t[k] = 0;
    if (!strcmp(t, "freestyle") || !strcmp(t, "0")) return 0;
    if (!strcmp(t, "allaround") || !strcmp(t, "1")) return 1;
    if (!strcmp(t, "alpine") || !strcmp(t, "2")) return 2;
    return -1;
}
static int parse_type(const char *s) {                           /* Type-1..Type-3 (ou 1..3) -> 0..2 */
    if (!s || !s[0] || !strcmp(s, "0")) return 0;
    const char *p = s + strlen(s) - 1;
    return *p >= '1' && *p <= '3' && (p == s || !isdigit((unsigned char)p[-1])) ? *p - '1' : -1;
}
static const char *load_board(const char *file, const u8 *b, size_t n, BoardF *B) {
    const char *ext = strrchr(file, '.');
    char lext[8] = { 0 }; if (ext) for (int i = 0; i < 7 && ext[i + 1]; i++) lext[i] = (char)tolower((unsigned char)ext[i + 1]);
    B->data = malloc(BSIZE);
    B->slot = -1;
    if (!strcmp(lext, "png")) {
        Png P; const char *e = png_decode(b, n, &P); if (e) return e;
        if (P.slot[0]) {                                         /* cb2slot : posée sur une des 21 places de BOARD.DAT */
            char *end; long v = strtol(P.slot, &end, 10); while (isspace((unsigned char)*end)) end++;
            if (end == P.slot || *end || v < 0 || v >= NPLACES) { free(P.rgba); return "cb2slot inconnu (place 0 à 20)"; }
            if (P.w == BW && P.h == BH) memcpy(B->rgba, P.rgba, BW * BH * 4); else cover(&P, B->rgba);
            for (int i = 0; i < BW * BH; i++) B->rgba[i * 4 + 3] = 255;
            B->slot = (int)v; if (P.name[0]) set_name(B->name, sizeof B->name, P.name);
            free(P.rgba); return 0;
        }
        if (!board_header) { free(P.rgba); return "en-tête de sauvegarde introuvable dans l'exécutable du disque"; }
        int st = parse_style(P.style), ty = parse_type(P.type);
        if (st < 0) { free(P.rgba); return "cb2style inconnu (Free Style, All-Around ou Alpine)"; }
        if (ty < 0) { free(P.rgba); return "cb2type inconnu (Type-1, Type-2 ou Type-3)"; }
        u8 *img = malloc(BW * BH * 4);
        if (P.w == BW && P.h == BH) memcpy(img, P.rgba, BW * BH * 4); else cover(&P, img);
        board_encode(img, st, ty, B->data); free(img); free(P.rgba);
        if (P.name[0]) set_name(B->name, sizeof B->name, P.name);
    } else if (n == 131072) {
        if (b[0] != 'M' || b[1] != 'C') return "carte mémoire illisible";
        int f = card_find(b, board_name); if (f < 0) f = card_find(b, board_name == board_name_eu ? board_name_us : board_name_eu);
        if (f < 0) return "pas de planche (BOARD1) sur cette carte mémoire";
        int ch[16], nc = card_chain(b, f, ch); if (nc < 2) return "planche de la carte incomplète";
        for (int k = 0; k < 2; k++) memcpy(B->data + k * 8192, b + ch[k] * 8192, 8192);
    } else if (n == BSIZE) memcpy(B->data, b, BSIZE);
    else return "format inconnu (PNG 128 x 64, carte mémoire de 128 Ko ou sauvegarde de 16 Ko)";
    if (memcmp(B->data + 0x200, "ORGBOARD", 8)) return "planche illisible (pas de ORGBOARD)";
    board_preview(B);
    return 0;
}

/* ------------------------------------------------------------------ planches posées sur les places (board.js placeBoards / placeMenu)
 * Une planche dont le PNG porte cb2slot (0..20 : style * 6 + design, 18-20 : SPECIAL de chaque style) remplace le design
 * de cette place : dans /DATA/CHR/BOARD.DAT (courses : 42 TIM, les 21 designs 8 bpp 128 x 64 puis 9 paires de faces 4 bpp
 * 128 x 32 qui copient les designs 1-3 de chaque style) et dans /TITLE/MAIN_SEL.FBD (image de la VRAM des menus, qui
 * contient les mêmes designs aux mêmes places). Le contour reste celui d'origine (texels de couleur 0x0000 transparents),
 * le noir s'écrit 0x0400 ; couleurs exactes si elles tiennent (253, ou 15 pour une face), sinon médiane + k-moyennes.
 * Palette de 256 couleurs d'un design : ses couleurs 254 et 255 (jamais lues par un texel) portent la signature « CUST »
 * (0x5543, 0x5453 ; aucune palette d'origine ne l'a), copiée avec elle dans MAIN_SEL.FBD : l'écran BOARD du Remix
 * (remix/boardlist.py, v110) la lit en mémoire vidéo et colle sa gommette jaune CUSTOM sur ces places (board.js aussi). */
#define PLACE_SIG 0x54535543u                       /* « CUST » : couleurs 254-255 de la palette d'une planche posée */
typedef struct { int bpp, cn, cx, cy, x, y, w, h; u32 cat, at; } TimB;
static int tims_b(const u8 *d, u32 n, TimB *out, int max) {
    int k = 0; if (n < 8) return 0;
    u32 o = le32(d + 4) * 4;
    while (k < max && o + 20 <= n && le32(d + o) == 0x10) {
        u32 fl = le32(d + o + 4), p = o + 8; TimB *t = &out[k]; memset(t, 0, sizeof *t);
        if (fl & 8) { u32 cl = le32(d + p); t->cat = p + 12; t->cn = (int)(le16(d + p + 8) * le16(d + p + 10)); t->cx = (int)le16(d + p + 4); t->cy = (int)le16(d + p + 6);
                      if (t->cat + (u32)t->cn * 2 > n || cl < 12) return k; p += cl; }
        if (p + 12 > n) return k;
        u32 il = le32(d + p); t->bpp = fl & 7 ? 8 : 4; t->at = p + 12; t->x = (int)le16(d + p + 4); t->y = (int)le16(d + p + 6);
        t->w = (int)le16(d + p + 8) * (fl & 7 ? 2 : 4); t->h = (int)le16(d + p + 10);
        if (il < 12 || t->at + (u32)t->w * t->h * t->bpp / 8 > n) return k;
        o = p + il; k++;
    }
    return k;
}
static int c15(const int *c) { int v = (c[0] >> 3) | ((c[1] >> 3) << 5) | ((c[2] >> 3) << 10); return v ? v : 0x0400; }
static void repaint(u8 *d, const TimB *t, const u8 *rgba, int y0) {     /* board.js repaint (+ indexed) */
    int sig = t->cn == 256, n = t->cn - (sig ? 3 : 1), np = 0, (*cols)[3] = malloc(256 * sizeof *cols), nc = 0;
    int *where = malloc((size_t)t->w * t->h * sizeof(int)), *idx = malloc((size_t)t->w * t->h * sizeof(int));
    u8 (*px)[3] = malloc((size_t)t->w * t->h * 3);
    for (int y = 0; y < t->h; y++) for (int x = 0; x < t->w; x++) {
        int a = t->bpp == 8 ? d[t->at + y * t->w + x] : (d[t->at + ((y * t->w + x) >> 1)] >> ((x & 1) * 4)) & 15;
        if (!le16(d + t->cat + a * 2)) continue;
        const u8 *q = rgba + ((y0 + y) * BW + x) * 4; where[np] = y * t->w + x; px[np][0] = q[0]; px[np][1] = q[1]; px[np][2] = q[2]; np++;
    }
    int keys[257], nu = 0;
    for (int i = 0; i < np && nu <= n; i++) {
        int c[3] = { px[i][0], px[i][1], px[i][2] }, k = c15(c), f = 0;
        for (int j = 0; j < nu && !f; j++) f = keys[j] == k;
        if (!f) { if (nu < n) for (int z = 0; z < 3; z++) cols[nu][z] = c[z]; keys[nu++] = k; }
    }
    nc = nu <= n ? nu : quant((const u8 (*)[3])px, np, n, 4, cols);
    for (int k = 0; k < nc; k++) for (int z = 0; z < 3; z++) cols[k][z] = cols[k][z] < 0 ? 0 : cols[k][z] > 255 ? 255 : cols[k][z];
    for (int i = 0; i < np; i++) idx[i] = nearest_w((const int (*)[3])cols, nc, px[i][0], px[i][1], px[i][2]);
    for (int k = 0; k <= n; k++) { int v = k == 0 ? 0 : k - 1 < nc ? c15(cols[k - 1]) : 0x0400; d[t->cat + k * 2] = (u8)v; d[t->cat + k * 2 + 1] = (u8)(v >> 8); }
    if (sig) for (int z = 0; z < 4; z++) d[t->cat + 508 + z] = (u8)(PLACE_SIG >> (8 * z));   /* couleurs 254-255 : « CUST » */
    if (t->bpp == 8) { memset(d + t->at, 0, (size_t)t->w * t->h); for (int j = 0; j < np; j++) d[t->at + where[j]] = (u8)(idx[j] + 1); }
    else { memset(d + t->at, 0, (size_t)t->w * t->h / 2); for (int j = 0; j < np; j++) { int x = where[j] % t->w; d[t->at + (where[j] >> 1)] |= (u8)((idx[j] + 1) << ((x & 1) * 4)); } }
    free(cols); free(where); free(idx); free(px);
}
static int designs(const u8 *d, u32 n, TimB *D, TimB *L) {                 /* les 21 designs et les 18 faces ; 0 : fichier inattendu */
    TimB T[64]; int nt = tims_b(d, n, T, 64), nd = 0, nl = 0; TimB Lall[64];
    for (int i = 0; i < nt; i++) {
        if (T[i].bpp == 8 && T[i].w == BW && T[i].h == BH && T[i].cn == 256) { if (nd < NPLACES) D[nd] = T[i]; nd++; }
        if (T[i].bpp == 4 && T[i].w == BW && T[i].h == BH / 2 && T[i].cn == 16) Lall[nl++] = T[i];
    }
    if (nd != NPLACES || nl < 18) return 0;
    if (L) memcpy(L, Lall + nl - 18, 18 * sizeof *L);
    return 1;
}
static u8 *place_dat, *place_fbd; static u32 place_dat_n, place_dat_lba, place_fbd_n, place_fbd_lba;
static void places_prepare(void) {                                       /* placeBoards puis placeMenu, une fois */
    static const char *ST[3] = { "FREESTYLE", "ALL AROUND", "ALPINE" };
    int last[NPLACES]; for (int k = 0; k < NPLACES; k++) last[k] = -1;
    for (int i = 0; i < npla; i++) {                                     /* même place : la dernière (ordre des fichiers) */
        if (last[pla[i].slot] >= 0) say("planche perso %s : place %d déjà prise par %s, remplacée", pla[i].file, pla[i].slot, pla[last[pla[i].slot]].file);
        last[pla[i].slot] = i;
    }
    u8 *dat = disc_file("/DATA/CHR/BOARD.DAT", &place_dat_n, &place_dat_lba); TimB D[NPLACES], L[18];
    if (!dat || !designs(dat, place_dat_n, D, L)) { say("planches perso : DATA/CHR/BOARD.DAT illisible ou inattendu, planches posées ignorées"); free(dat); return; }
    int slots[NPLACES], ns = 0;
    for (int k = 0; k < NPLACES; k++) {
        if (last[k] < 0) continue;
        const u8 *rgba = pla[last[k]].rgba; slots[ns++] = k;
        repaint(dat, &D[k], rgba, 0);
        if (k < 18 && k % 6 < 3) { int q = k / 6 * 3 + k % 6; repaint(dat, &L[2 * q], rgba, 0); repaint(dat, &L[2 * q + 1], rgba, BH / 2); }
        if (k < 18) say("planche perso %s -> %s %d", pla[last[k]].file, ST[k / 6], k % 6 + 1); else say("planche perso %s -> SPECIAL %s", pla[last[k]].file, ST[k - 18]);
    }
    place_dat = dat;
    u8 *f = disc_file("/TITLE/MAIN_SEL.FBD", &place_fbd_n, &place_fbd_lba);
    if (!f || place_fbd_n < 20 || f[0] != 'F' || f[1] != 'B') { say("planches perso : TITLE/MAIN_SEL.FBD illisible, menus non modifiés"); free(f); return; }
    u32 ix = le16(f + 12), iy = le16(f + 14), iw = le16(f + 16), ih = le16(f + 18), img0 = 20 + le16(f + 8) * le16(f + 10) * 2;
    for (int j = 0; j < ns; j++) {
        const TimB *t = &D[slots[j]];
        const u32 rx[2] = { (u32)t->x, (u32)t->cx }, ry[2] = { (u32)t->y, (u32)t->cy }, rw[2] = { BW / 2, 256 }, rh[2] = { BH, 1 }, src[2] = { t->at, t->cat };
        for (int z = 0; z < 2; z++) {
            if (rx[z] < ix || ry[z] < iy || rx[z] + rw[z] > ix + iw || ry[z] + rh[z] > iy + ih) continue;
            for (u32 r = 0; r < rh[z]; r++) { u32 o = img0 + ((ry[z] - iy + r) * iw + rx[z] - ix) * 2; if (o + rw[z] * 2 <= place_fbd_n) memcpy(f + o, dat + src[z] + r * rw[z] * 2, rw[z] * 2); }
        }
    }
    place_fbd = f;
}

/* ------------------------------------------------------------------ adresses du Remix (exe du disque européen)
 * remixLoc (0x8004F900 : textures de Compétition de Gray / Snowman et leurs copies) et CB2Id.crewLoc du site : ENT
 * (0x8001FC40, modèle et tenue 1 de Jicchi, Nick, Kelly) et ENTO (0x8001C1A0, tenue 2), MSF + taille ; ENT3
 * (0x8001FC78, crew.py DATA + 0xB4) : la copie du modèle pour le joueur 2 (vs2p.to_p2), même taille que le modèle. */
static u32 crew2_lba[3], crew2_size[3]; static int crew2_ok;
static void remix_locate(const char *exe) {
    static int done; if (done) return; done = 1;
    u32 n; u8 *x = disc_file(exe, &n, 0);
    if (x && !strcmp(exe, "/SCES_009.92") && n > 0x40100 + 32) {
        u32 o = 0x800 + 0x8004f900 - 0x80010000;
        for (int k = 0; k < 4; k++) { const u8 *p = x + o + k * 8; int bcd0 = (p[0] >> 4) * 10 + (p[0] & 15), bcd1 = (p[1] >> 4) * 10 + (p[1] & 15), bcd2 = (p[2] >> 4) * 10 + (p[2] & 15);
                                      loc_lba[k] = (u32)((bcd0 * 60 + bcd1) * 75 + bcd2 - 150); loc_size[k] = p[4] | p[5] << 8 | p[6] << 16; }
        loc_ok = loc_size[2] != 0;
        static const u32 at[3][3] = { { 0x8001FC40, 0x8001FC48, 0x8001C1A0 }, { 0x8001FC50, 0x8001FC58, 0x8001C1A8 }, { 0x8001FC60, 0x8001FC68, 0x8001C1B0 } };
        crew_ok = 1;
        for (int k = 0; k < 3; k++) for (int j = 0; j < 3; j++) {
            const u8 *p = x + at[k][j] - 0x8000F800; int b0 = (p[0] >> 4) * 10 + (p[0] & 15), b1 = (p[1] >> 4) * 10 + (p[1] & 15), b2 = (p[2] >> 4) * 10 + (p[2] & 15);
            crew_lba[k][j] = (u32)((b0 * 60 + b1) * 75 + b2 - 150); crew_size[k][j] = le32(p + 4);
            if (j ? crew_size[k][j] != 20 + 1024 + TW * TH / 2 : (crew_size[k][j] == 0 || crew_size[k][j] >= 0x40000) || (s32)crew_lba[k][j] <= 0) crew_ok = 0;
        }
        crew2_ok = crew_ok;
        for (int k = 0; k < 3; k++) {
            const u8 *p = x + 0x8001FC78 + 8 * k - 0x8000F800; int b0 = (p[0] >> 4) * 10 + (p[0] & 15), b1 = (p[1] >> 4) * 10 + (p[1] & 15), b2 = (p[2] >> 4) * 10 + (p[2] & 15);
            crew2_lba[k] = (u32)((b0 * 60 + b1) * 75 + b2 - 150); crew2_size[k] = le32(p + 4);
            if (crew2_size[k] != crew_size[k][0] || (s32)crew2_lba[k] <= 0) crew2_ok = 0;
        }
    }
    free(x);
}

/* ------------------------------------------------------------------ planche des riders du mod crew (Remix)
 * Jicchi, Nick et Kelly courent avec le modèle de l'ordinateur (PLAYER0.DAT, cpurider.model : pages et palettes
 * déplacées vers celles du joueur, page 9, palettes 493 / 494) : leur planche y est dessinée avec la texture du rider,
 * deux faces 4 bpp de 128 x 32 (v 192..223 dessus, palette 22 = 864,494 ; v 224..255 dessous, palette 23 = 880,494),
 * et non avec la planche choisie, que la course envoie en mémoire vidéo pour tous les riders : image 8 bpp 128 x 64 en
 * 512,0 (lignes 0-31 dessus, 32-63 dessous, même disposition, spatule à gauche), palette 768,495 ; joueur 2 : 512,64
 * et 768,502 (bp_load_race_data). Les modèles du joueur (FR/1P/FRM1.PMD…, objet 3) y pointent déjà ; ceux du crew,
 * jamais : la planche choisie (perso ou du jeu) n'apparaissait pas en course, seulement sur le hub. Ici, quand des
 * planches perso sont posées, les polygones de la planche du crew sont tournés vers la planche choisie : page 8 en
 * 8 bpp (texpage 0x88, transparence gardée), palette 768,495, v - 192 (u inchangé : mêmes coordonnées que le modèle de
 * Yaggi, vérifié polygone par polygone). Copie du joueur 2 (vs2p.to_p2 : palettes + 7 lignes, u + 128) : palette
 * 768,502, u - 128, v - 192 + 64. Les deux copies de chaque paquet (double tampon) sont réécrites. Un modèle déjà
 * tourné (Remix corrigé) n'a plus de polygone de ce genre : rien n'est servi. */
static int crew_board_fix(u8 *d, u32 len, int p2) {
    if (len < 16 || le32(d) != 0x42) return 0;
    const u32 row = p2 ? 501 : 494, brow = p2 ? 502 : 495, du = p2 ? 128 : 0, dv = p2 ? 192 - 64 : 192;
    u32 nobj = le32(d + 12), o = 16; int n = 0;
    for (u32 k = 0; k < nobj; k++) {
        if (o + 4 > len) return 0;
        u32 cnt = le32(d + o);
        for (u32 i = 0; i < cnt; i++) {
            if (o + 8 + 4 * i > len) return 0;
            u32 p = le32(d + o + 4 + 4 * i); if (p + 4 > len) return 0;
            u32 np = le32(d + p) & 0xffff, q = p + 4;
            for (u32 j = 0; j < np; j++) {
                if (q + 8 > len) return 0;
                int cmd = d[q + 7], quad = !!(cmd & 8), gour = !!(cmd & 0x10), tex = !!(cmd & 4), nv = quad ? 4 : 3;
                int nw = nv * (1 + tex + gour) + (gour ? 0 : 1), idx = 0; u32 uvo[4] = { 0 };
                u32 one = 4 * (1 + (u32)nw);
                if (q + one * 2 + 8 * (u32)nv > len) return 0;
                for (int v = 0; v < nv; v++) { if (gour || v == 0) idx++; idx++; if (tex) uvo[v] = q + 4 + 4 * (u32)idx++; }
                if (tex) {
                    u32 clut = le32(d + uvo[0]) >> 16, tp = le32(d + uvo[1]) >> 16, cx = (clut & 63) * 16;
                    int ok = (tp & 0x19f) == 9 && clut >> 6 == row && (cx == 864 || cx == 880);
                    for (int v = 0; v < nv && ok; v++) { u32 w = le32(d + uvo[v]); ok = ((w >> 8) & 0xff) >= 192 && (w & 0xff) >= du; }
                    if (ok) {
                        for (u32 c = 0; c < 2; c++) for (int v = 0; v < nv; v++) {
                            u8 *w = d + uvo[v] + c * one;
                            w[0] = (u8)(w[0] - du); w[1] = (u8)(w[1] - dv);
                            if (v == 0) { u32 nc = brow << 6 | 768 >> 4; w[2] = (u8)nc; w[3] = (u8)(nc >> 8); }
                            if (v == 1) { u32 nt = (tp & ~0x19fu) | 0x88; w[2] = (u8)nt; w[3] = (u8)(nt >> 8); }
                        }
                        n++;
                    }
                }
                q += one * 2 + 8 * (u32)nv;
            }
        }
        o += 4 + 4 * cnt;
    }
    return n;
}
static void crew_boards(void) {
    if (!crew_ok) return;
    static const char *NM[3] = { "Jicchi", "Nick", "Kelly" };
    for (int k = 0; k < 3; k++) for (int p2 = 0; p2 < 2; p2++) {
        if (p2 && !crew2_ok) continue;
        u32 l = p2 ? crew2_lba[k] : crew_lba[k][0], s = p2 ? crew2_size[k] : crew_size[k][0];
        u8 *m = lba_file(l, s); if (!m) continue;
        int n = crew_board_fix(m, s, p2);
        if (n > 0) { put_file(l, m, s); say("planches perso : %s (%s) court avec la planche choisie (%d polygones de sa planche tournés)", NM[k], p2 ? "joueur 2" : "joueur 1", n); }
        free(m);
    }
}

/* ------------------------------------------------------------------ préparation */
static Sec *sbase; static int nsbase;              /* préparés par build() : tenues imposées, CHR.DAT, planches posées */
static void wear_merge(void);
static void build(void) {
    nb = 0;
    SlotSt *tab[NRIDERS * 12]; memset(tab, 0, sizeof tab);
    SlotSt *order[NRIDERS * 12]; int no = 0;
    for (int i = 0; i < ncos; i++) {
        /* imposées : toutes en test (custom_tout, comme le site) ; sinon le costume choisi d'un rider sans écran WEAR */
        Costume *c = &cos_[i]; if (custom_tout ? !c->on : choice[c->r] != i || in_wear(c->r, c->s)) continue;
        if (RIDERS[c->r].crew && !crew_ok) { say("tenue perso %s : %s n'existe que dans un Remix avec le mod « Jicchi, Nick et Kelly jouables » (crew) : ignorée", c->file, RIDERS[c->r].name); c->on = 0; continue; }
        SlotSt *st = slot_get(tab, c->r, c->s);
        if (!st) { say("tenue perso %s : fichier du jeu illisible (%s)", c->file, RIDERS[c->r].slots[c->s].file); c->on = 0; continue; }
        if (c->is_recipe) recolor(st, &c->rc); else png_over(st, c->over);
        int f = 0; for (int k = 0; k < no; k++) if (order[k] == st) f = 1;
        if (!f) order[no++] = st;
    }
    for (int k = 0; k < no; k++) {
        SlotSt *st = order[k]; u8 *bytes = slot_bytes(st);
        u32 lba = st->lba; int e = RIDERS[st->r].slots[st->s].enemy;
        if (!custom_tout && st->s == 1 && RIDERS[st->r].slots[1].kind == COLOR && !RIDERS[st->r].crew) {
            /* Boss, Gray, Snowman : la tenue 2 n'est que celle du joueur 2 quand les deux prennent ce rider ; le costume
             * choisi est servi à la place de la tenue 1, celle du joueur 1 (même taille) */
            u32 l0, n0; if (cu_find(RIDERS[st->r].slots[0].file, &l0, &n0) && n0 == st->size) { lba = l0; e = RIDERS[st->r].slots[0].enemy; }
        }
        put_file(lba, bytes, st->size);
        if (e && loc_ok) {                               /* texture de Compétition de Gray / Snowman (Remix) */
            u32 el = loc_lba[1 + e], es = loc_size[1 + e];
            if (es >= 20 + 256 * 32 + 255 * 384 + 64 && es < 4u << 20) {
                u32 ns = (es + 2047) / 2048; u8 *raw = malloc((size_t)ns * 2048);
                for (u32 j = 0; j < ns; j++) user_read(el + j, raw + j * 2048);
                memcpy(raw + 20 + 14 * 512, bytes + 20, 1024);
                for (int y = 0; y < 256; y++) memcpy(raw + 20 + 256 * 32 + y * 384, bytes + 1044 + y * 64, 64);
                put_file(el, raw, es); free(raw);
            }
        }
        free(bytes);
    }
    if (menu_ok) {
        u8 *chr = malloc(chr_len); memcpy(chr, chr0, chr_len); int touched = 0;
        for (int r = 0; r < 4; r++) {
            SlotSt *mine[16]; int nm = 0;
            for (int k = 0; k < no; k++) if (order[k]->r == r && RIDERS[r].slots[order[k]->s].kind == COMBO && nm < 16) mine[nm++] = order[k];
            if (!nm || !mrid[r].ok) continue;
            if (!mmap_[r]) mmap_[r] = build_map(chr0, chr_len, &mrid[r], r, mine[0]->m);
            if (!mmap_[r]) continue;
            u8 *up = malloc(128 * 144 * 4), *lo = malloc(128 * 112 * 4);
            for (int pass = 0; pass < 2; pass++) {       /* vestes (j), puis pantalons (p), dans l'ordre d'apparition */
                int seen[3] = { 0 };
                for (int a = 0; a < nm; a++) {
                    const Slot *S0 = &RIDERS[r].slots[mine[a]->s]; int v = (pass ? S0->b : S0->a) - 1;
                    if (v < 0 || v > 2 || seen[v]) continue; seen[v] = 1;
                    const Tim *T = pass ? &mrid[r].lo[v] : &mrid[r].up[v];
                    tim_rgba(chr0, pass ? &mrid[r].up[0] : T, up); tim_rgba(chr0, pass ? T : &mrid[r].lo[0], lo);
                    for (int q = 0; q < nm; q++) { const Slot *S = &RIDERS[r].slots[mine[q]->s]; if ((pass ? S->b : S->a) - 1 == v) menu_apply(mmap_[r], up, lo, mine[q]->over, mine[q]->orig); }
                    write_tim(chr, T, pass ? lo : up);
                }
            }
            free(up); free(lo); touched = 1;
        }
        if (touched) put_file(chr_lba, chr, chr_len);
        free(chr);
    }
    for (int k = 0; k < NRIDERS * 12; k++) if (tab[k]) { free(tab[k]->raw); free(tab[k]); }
    if (place_dat) put_file(place_dat_lba, place_dat, place_dat_n);         /* planches posées (cb2slot) */
    if (place_fbd) put_file(place_fbd_lba, place_fbd, place_fbd_n);
    if (place_dat && !custom_tout) crew_boards();                       /* Jicchi, Nick, Kelly : la planche choisie */
    free(sbase); sbase = nb ? malloc((size_t)nb * sizeof *sbase) : 0; if (nb) memcpy(sbase, bsec, (size_t)nb * sizeof *sbase); nsbase = nb;
    wear_merge();                                       /* + la tenue choisie sur l'écran WEAR, tri, échange */
}
void custom_sector(u32 lba, u8 *raw) {
    if (!nsubs || lba < 150) return;
    u32 l = lba - 150; int a = 0, b = nsubs - 1;
    while (a <= b) { int m = (a + b) / 2; if (subs[m].lba == l) { memcpy(raw + 24, subs[m].d, 2048); return; } if (subs[m].lba < l) a = m + 1; else b = m - 1; }
}

/* ------------------------------------------------------------------ écran WEAR : les tenues perso en plus de celles du jeu
 * Un costume perso ne s'impose plus : chaque rider a son costume choisi (choice[], costume_<rider>= dans cb2native.ini,
 * gardé d'une session à l'autre ; -1 : la tenue du jeu).
 * Disque européen (jeu d'origine ou Remix), riders qui ont un écran WEAR (Yaggi, Jin, Cindy, Irin ; sur le Remix aussi
 * Boss, et Jicchi, Nick, Kelly avec le mod crew) : le costume se choisit sur l'écran WEAR, la ligne JACKET le propose
 * après la dernière tenue du jeu (gauche / droite font le tour : tenues du jeu, costumes du rider dans l'ordre des
 * fichiers, puis la 1re tenue du jeu). Le code du jeu n'est pas touché : à chaque VBlank, quand l'overlay MAIN_SEL est en
 * mémoire, custom_tick lit l'écran du joueur 1 (rider montré W_CHAR, et pour un alias du Remix CREW_ACUR ; veste
 * W_JACKET, pantalon W_PANTS ; écran WEAR ouvert : W_OPEN) et la manette :
 *   - Yaggi, Jin, Cindy, Irin (veste + pantalon, tenues 0..2 du jeu, Cindy et Irin 3..5 sur le Remix) : un pas de
 *     gauche / droite qui fait passer le jeu de sa dernière tenue à la première (ou l'inverse) donne le 1er (ou le
 *     dernier) costume ; le choix de l'écran est mis à la veste et au pantalon qu'il habille. Depuis un costume : le
 *     suivant / le précédent, ou la tenue 0 du jeu (posée ici), ou la dernière : on pose la tenue 0 et on rejoue
 *     l'appui (custom_pad) pour que le jeu y aille lui-même et dessine son aperçu (Remix : tenues 3..5 de Cindy et Irin,
 *     dont l'aperçu est fait par le code du Remix). Aperçu exact : les images TIM de cette veste et de ce pantalon
 *     (TITLE/CHR.DAT en mémoire, W_TIM_UP / W_TIM_LO) prennent les couleurs du costume (calcul du site, menu.js) et sont
 *     remises d'origine ensuite ; l'image montrée est rechargée en mémoire vidéo comme le fait le jeu (func_800640AC) ;
 *   - Boss, Jicchi, Nick, Kelly (Remix : une ligne, 2 tenues que gauche / droite échangent ; bossout.py, crew.py) : ordre
 *     tenue 1, tenue 2, costumes, tenue 1. Le jeu change de tenue à chaque appui : quand la tenue qu'habille le costume
 *     (« slot » BOSS0 / BOSS1, JICCHI0 / JICCHI1…) n'est pas celle où le jeu est arrivé, l'appui est rejoué
 *     (custom_pad) : le jeu charge lui-même le bon modèle (Boss en noir : modèle du Remix). Aperçu : la palette du
 *     modèle du menu en mémoire vidéo (ligne PAL_ROW du rider, x 768, 256 couleurs) passe par la recette du costume
 *     (même calcul que recolor, couleur par couleur), ou pour un costume peint par le transport des couleurs de sa
 *     texture de course (pal_entry) ; approché (le modèle du menu n'a pas la texture de course), remis à la sortie ;
 *   - validation (Croix ou START sur l'écran WEAR, puis l'écran se ferme) : le choix devient celui du rider (choice[],
 *     enregistré dans le .ini) ; à la prochaine ouverture de l'écran WEAR de ce rider, il est déjà choisi ;
 *   - course : le fichier de course du costume est servi à la place de celui de sa tenue (wear_merge) quand le choix
 *     validé du jeu (rider, veste, pantalon ; alias du Remix) est la tenue qu'il habille.
 * Gray, Snowman (pas d'écran WEAR), tenues cachées, Boss hors du Remix, disque américain : le costume choisi dans
 * l'onglet PERSO du menu F1 est imposé (build : son fichier ; Gray / Snowman / Boss : celui de la tenue 1, que porte
 * le joueur 1, s'il a la même taille) ; Gray et Snowman l'ont aussi en aperçu (palette) sur l'écran BOARDER.
 * Joueur 1 seulement. */
#define MS_OVL     0x8005AEA8u   /* adresse de chargement des overlays */
#define WEAR_SIG1  0x800602A4u   /* addiu s5, s5, 0xB314 (MAIN_SEL : copie des choix à l'ouverture de l'écran BOARDER) */
#define WEAR_SIG2  0x80061A00u   /* sh zero, 0xB314(at) (MAIN_SEL : veste remise à 0 pour un autre rider) */
#define BOSS_LT    0x80060508u   /* Remix (bossout) : slti v0, v0, 5 (écran WEAR des riders 0..4) au lieu de 4 */
#define W_OPEN     0x8007B2ECu   /* s16 : tour du modèle, -4100 écran WEAR ouvert (0 ou 4100 : écran BOARDER) */
#define W_CHAR     0x8007B310u   /* s16 : rider montré, joueur 1 */
#define W_JACKET   0x8007B314u   /* s16 : veste choisie sur l'écran, joueur 1 (Boss, alias : la tenue 0 / 1) */
#define W_PANTS    0x8007B316u   /* s16 : pantalon */
#define W_TIM_UP   0x8007C488u   /* u32[4][3] : image TIM de chaque veste (haut du modèle), CHR.DAT en mémoire */
#define W_TIM_LO   0x8007C4B8u   /* u32[4][3] : image TIM de chaque pantalon (bas) */
#define G_RIDER    0x80057408u
#define G_JACKET   0x8005740Cu
#define G_PANTS    0x8005740Eu
#define G_MODE     0x80057420u
#define G_HIDDEN   0x8005742Au   /* s16 : tenues cachées de Cindy et Irin débloquées */
#define CREW_ALIAS 0x8001FBC4u   /* Remix, mod crew : alias validé du joueur 1 (crew.ALIASV, 1..3 ; 0 : aucun) */
#define CREW_ACUR  0x8001FBC8u   /* Remix, mod crew : alias montré sur l'écran BOARDER (0 : aucun) */
#define PB_START   0x0008u       /* boutons de la manette (pad_buttons) */
#define PB_RIGHT   0x0020u
#define PB_LEFT    0x0080u
#define PB_CROSS   0x4000u
/* ligne de la palette (x 768) du modèle du menu de chaque rider (relevée : Boss 484, Gray 485, Snowman 474 ; alias dans
 * la colonne de leur rider de base, crew.MENU_CLUT_Y) ; -1 : aperçu exact par les images TIM (Yaggi..Irin) */
static const int PAL_ROW[NRIDERS] = { -1, -1, -1, -1, 484, 485, 474, 476, 478, 480 };
static int wact, wR, wj, wp, wopen, wlr, wlr_n, wagain, wtick, wx = -2, wx_R, wx_t;
static int wpend = -1, wpend_dir, wpend_t, wpend_k;   /* Boss, alias : tenue du jeu attendue (appui rejoué jusqu'à 3 fois) */
static u16 wpad;
static u8 *wprev[MAXF][2];                       /* aperçu : palette (512 octets) puis pixels de la veste / du pantalon */
static u8 wpatch[4][2][3], wpv_bad[4];           /* image TIM en mémoire changée par nous ; rider sans aperçu */
static u8 *wrace[MAXF]; static u32 wrace_lba[MAXF], wrace_n[MAXF];   /* fichier de course de chaque tenue, une fois */
static u8 *wram(u32 a) { return P->ram + (a & 0x1fffff); }
static int wr16s(u32 a) { return *(s16 *)wram(a); }
static void ww16(u32 a, int v) { *(u16 *)wram(a) = (u16)v; }
/* tenue habillée par le costume i : veste et pantalon (0..2) ; Boss, alias : la tenue 0 / 1 dans les deux */
static void wear_target(int i, int *tj, int *tp) {
    const Slot *S = &RIDERS[cos_[i].r].slots[cos_[i].s];
    if (S->kind == COLOR) { *tj = *tp = S->a - 1; } else { *tj = S->a - 1; *tp = S->b - 1; }
}
static int ens(int r) { return r >= 4; }         /* une ligne de 2 tenues (Boss, Jicchi, Nick, Kelly) */
static int wear_is(int i, int r, int j, int p) {
    int tj, tp; if (i < 0 || cos_[i].r != r) return 0;
    wear_target(i, &tj, &tp); return ens(r) ? tj == j : tj == j && tp == p;
}
static int wear_list(int R, int *L) {            /* costumes du rider R sur l'écran WEAR, dans l'ordre des fichiers */
    /* tenues cachées débloquées : le jeu met le pantalon de Cindy et d'Irin sur leur veste (main_sel_rider_panel) */
    int same = R < 4 && wr16s(G_HIDDEN) && *(u32 *)wram(G_MODE) && (R == 2 || R == 3), n = 0;
    for (int i = 0; i < ncos; i++) {
        if (cos_[i].r != R || !in_wear(R, cos_[i].s) || wbad[i]) continue;
        int tj, tp; wear_target(i, &tj, &tp); if (same && tj != tp) continue;
        L[n++] = i;
    }
    return n;
}
/* rider validé du joueur 1 (alias du Remix : 7..9) */
static int vrider(void) {
    int g = wr16s(G_RIDER);
    if (crew_ok) { u32 a = *(u32 *)wram(CREW_ALIAS); if (a >= 1 && a <= 3 && g == (int)a - 1) return 6 + (int)a; }
    return g >= 0 && g < NRIDERS ? g : -1;
}
/* costume choisi du rider R s'il habille la tenue (j, p) */
static int pick(int R, int j, int p) {
    int c = R >= 0 && R < NRIDERS ? choice[R] : -1;
    return c >= 0 && in_wear(R, cos_[c].s) && !wbad[c] && wear_is(c, R, j, p) ? c : -1;
}
static void build(void);
static void choose(int R, int c, const char *why) {      /* nouveau choix du rider R, enregistré dans le .ini */
    if (R < 0 || R >= NRIDERS || choice[R] == c) return;
    int o = choice[R], reb = (o >= 0 && !in_wear(R, cos_[o].s)) || (c >= 0 && !in_wear(R, cos_[c].s));   /* imposé : à refaire */
    choice[R] = c; say("%s : %s -> %s", why, RIDERS[R].name, c >= 0 ? cos_[c].name : "tenue du jeu");
    if (reb && ready) build();
    settings_save();
}
/* fichier de course de la tenue i (fromRGBA + writeFBD, comme build), calculé une fois */
static int wear_race(int i) {
    if (wrace[i]) return 1;
    if (wbad[i]) return 0;
    const Costume *c = &cos_[i];
    SlotSt *tab[NRIDERS * 12]; memset(tab, 0, sizeof tab); SlotSt *st = slot_get(tab, c->r, c->s);
    if (!st) { say("tenue perso %s : fichier du jeu illisible (%s)", c->file, RIDERS[c->r].slots[c->s].file); wbad[i] = 1; return 0; }
    if (c->is_recipe) recolor(st, &c->rc); else png_over(st, c->over);
    wrace[i] = slot_bytes(st); wrace_lba[i] = st->lba; wrace_n[i] = st->size;
    free(st->raw); free(st);
    return 1;
}
/* secteurs servis : ceux de build(), puis le fichier de course du costume de l'écran WEAR (wsel) ; tri par secteur,
 * puis échange (le jeu attend : appelé entre deux images) */
static void wear_merge(void) {
    nb = 0;
    if (nsbase > bcap) { bcap = nsbase + 64; bsec = realloc(bsec, bcap * sizeof *bsec); }
    if (nsbase) memcpy(bsec, sbase, (size_t)nsbase * sizeof *bsec);
    nb = nsbase;
    if (wsel >= 0 && wear_race(wsel)) put_file(wrace_lba[wsel], wrace[wsel], wrace_n[wsel]);
    for (int i = 1; i < nb; i++) { Sec t = bsec[i]; int j = i - 1; while (j >= 0 && bsec[j].lba > t.lba) { bsec[j + 1] = bsec[j]; j--; } bsec[j + 1] = t; }
    Sec *old = subs; Sec *nw = nb ? malloc((size_t)nb * sizeof *nw) : 0; if (nb) memcpy(nw, bsec, (size_t)nb * sizeof *nw);
    subs = nw; nsubs = nb; free(old);
}
/* aperçu de la tenue i (Yaggi..Irin) : la veste et le pantalon de l'écran WEAR, comme build() pour TITLE/CHR.DAT */
static int wear_preview(int i) {
    if (wprev[i][0]) return 1;
    if (wbad[i]) return 0;
    const Costume *c = &cos_[i]; int r = c->r; const Slot *S = &RIDERS[r].slots[c->s];
    if (r > 3 || !menu_ok || !mrid[r].ok) return 0;
    SlotSt *tab[NRIDERS * 12]; memset(tab, 0, sizeof tab); SlotSt *st = slot_get(tab, r, c->s);
    if (!st) { wbad[i] = 1; return 0; }
    if (c->is_recipe) recolor(st, &c->rc); else png_over(st, c->over);
    if (!mmap_[r]) mmap_[r] = build_map(chr0, chr_len, &mrid[r], r, st->m);
    if (mmap_[r]) {
        u8 *up = malloc(128 * 144 * 4), *lo = malloc(128 * 112 * 4), *chr = malloc(chr_len); memcpy(chr, chr0, chr_len);
        for (int half = 0; half < 2; half++) {        /* veste (avec le pantalon 0), puis pantalon (avec la veste 0) */
            int v = (half ? S->b : S->a) - 1; const Tim *T = half ? &mrid[r].lo[v] : &mrid[r].up[v];
            tim_rgba(chr0, half ? &mrid[r].up[0] : T, up); tim_rgba(chr0, half ? T : &mrid[r].lo[0], lo);
            menu_apply(mmap_[r], up, lo, st->over, st->orig);
            write_tim(chr, T, half ? lo : up);
            u32 np = (u32)T->img.w * 2 * T->img.h; u8 *b = malloc(512 + np);
            memcpy(b, chr + T->clut.o + 12, 512); memcpy(b + 512, chr + T->img.o + 12, np); wprev[i][half] = b;
        }
        free(up); free(lo); free(chr);
    }
    free(st->raw); free(st);
    if (!wprev[i][0]) { wbad[i] = 1; return 0; }
    return 1;
}
/* image TIM k de la table tab (W_TIM_UP / W_TIM_LO) du rider r en mémoire, si c'est bien celle de CHR.DAT (T) */
static u8 *wear_tim(u32 tab, int r, int k, const Tim *T) {
    u32 a = *(u32 *)wram(tab + 12 * (u32)r + 4 * (u32)k), np = (u32)T->img.w * 2 * T->img.h;
    if (a < 0x80010000u || a + 8 + 524 + 12 + np > 0x80200000u) return 0;
    u8 *t = wram(a);
    if (le32(t) != 0x10 || le32(t + 4) != 9 || le32(t + 8) != 524 || le32(t + 532) != 12 + np) return 0;
    if ((int)le16(t + 12) != T->clut.x || (int)le16(t + 14) != T->clut.y || (int)le16(t + 16) != 256 || (int)le16(t + 18) != 1) return 0;
    if ((int)le16(t + 536) != T->img.x || (int)le16(t + 538) != T->img.y || (int)le16(t + 540) != T->img.w || (int)le16(t + 542) != T->img.h) return 0;
    return t;
}
/* écran WEAR du rider ch (0..3), veste j, pantalon p : rechargé en mémoire vidéo depuis les images en mémoire */
static void wear_upload(int ch, int j, int p) {
    if (ch < 0 || ch > 3 || j < 0 || j > 2 || p < 0 || p > 2) return;   /* tenues cachées (Remix : outfits / wearprev) : pas les nôtres */
    u8 *u = wear_tim(W_TIM_UP, ch, j, &mrid[ch].up[j]), *l = wear_tim(W_TIM_LO, ch, p, &mrid[ch].lo[p]);
    if (!u || !l) return;
    const Tim *TU = &mrid[ch].up[j], *TL = &mrid[ch].lo[p];
    gpu_charge(TU->clut.x, TU->clut.y, 256, 1, (const u16 *)(u + 20));
    gpu_charge(TU->img.x, TU->img.y, TU->img.w, TU->img.h, (const u16 *)(u + 544));
    gpu_charge(TL->clut.x, TL->clut.y, 256, 1, (const u16 *)(l + 20));
    int w = TL->img.w, h = TL->img.h; u16 *b = malloc((size_t)w * h * 2); memcpy(b, l + 544, (size_t)w * h * 2);
    /* func_800640AC : les blocs 48 x 32 en y 160, 192, 224 (lignes 16, 48, 80 de l'image) tournent « veste » fois,
     * sauf pour la tenue cachée de Cindy et Irin hors du mode 0 */
    int rot = wr16s(G_HIDDEN) && *(u32 *)wram(G_MODE) && (ch == 2 || ch == 3) ? 0 : j;
    if (h == 112 && w >= 48)
        for (int n = 0; n < rot; n++) for (int y = 0; y < 32; y++) {
            u16 t[48]; u16 *r0 = b + (16 + y) * w, *r1 = b + (48 + y) * w, *r2 = b + (80 + y) * w;
            memcpy(t, r0, 96); memcpy(r0, r1, 96); memcpy(r1, r2, 96); memcpy(r2, t, 96);
        }
    gpu_charge(TL->img.x, TL->img.y, w, h, b); free(b);
}
/* images TIM de l'écran en mémoire : celles du costume choisi (Yaggi..Irin), les autres comme CHR.DAT ; rechargée en
 * mémoire vidéo si l'image montrée (ch, j, p) a changé ou si force (ch = -1 : rien n'est rechargé) */
static void wear_sync(int ch, int j, int p, int force) {
    if (!menu_ok) return;
    int cr = -1, tj = -1, tp = -1;
    if (wsel >= 0 && cos_[wsel].r < 4 && wear_preview(wsel)) { cr = cos_[wsel].r; wear_target(wsel, &tj, &tp); }
    for (int r = 0; r < 4; r++) {
        if (!mrid[r].ok || wpv_bad[r]) continue;
        u8 *t[2][3]; int ok = 1, shown = 0;
        for (int half = 0; half < 2; half++) for (int k = 0; k < 3; k++)
            if (!(t[half][k] = wear_tim(half ? W_TIM_LO : W_TIM_UP, r, k, half ? &mrid[r].lo[k] : &mrid[r].up[k]))) ok = 0;
        if (!ok) continue;                            /* CHR.DAT pas (encore) en mémoire */
        if (r == cr) {                                /* avant d'y toucher : les images en mémoire sont celles de CHR.DAT */
            int same = 1;
            for (int half = 0; half < 2; half++) for (int k = 0; k < 3; k++) {
                const Tim *T = half ? &mrid[r].lo[k] : &mrid[r].up[k]; const u8 *q = t[half][k];
                if (!wpatch[r][half][k] && (memcmp(q + 20, chr0 + T->clut.o + 12, 512) || memcmp(q + 544, chr0 + T->img.o + 12, (u32)T->img.w * 2 * T->img.h))) same = 0;
            }
            if (!same) { wpv_bad[r] = 1; say("tenues perso : images de l'écran WEAR de %s inattendues en mémoire, pas d'aperçu", RIDERS[r].name); continue; }
        }
        for (int half = 0; half < 2; half++) for (int k = 0; k < 3; k++) {
            const Tim *T = half ? &mrid[r].lo[k] : &mrid[r].up[k]; u32 np = (u32)T->img.w * 2 * T->img.h;
            u8 *rc = t[half][k] + 20, *rp = t[half][k] + 544;
            int mine = r == cr && k == (half ? tp : tj);
            const u8 *wc = mine ? wprev[wsel][half] : chr0 + T->clut.o + 12, *wp_ = mine ? wprev[wsel][half] + 512 : chr0 + T->img.o + 12;
            if (!mine && !wpatch[r][half][k]) continue;
            if (memcmp(rc, wc, 512) || memcmp(rp, wp_, np)) {
                memcpy(rc, wc, 512); memcpy(rp, wp_, np);
                if (r == ch && k == (half ? p : j)) shown = 1;
            }
            wpatch[r][half][k] = (u8)mine;
        }
        if (r == ch && (shown || force) && !wpv_bad[r]) wear_upload(ch, j, p);
    }
}
static void wear_set_screen(int j, int p) { ww16(W_JACKET, j); ww16(W_PANTS, p); }   /* choix de l'écran (joueur 1) */

/* ---- aperçu par la palette (Boss, Gray, Snowman, Jicchi, Nick, Kelly) */
typedef struct { int n; int (*k)[3]; double (*v)[3]; int *nc, *ns; } PalX;   /* couleurs de la texture de course : avant, après (moyenne), changés, gardés */
static PalX *palx[MAXF];
static PalX *pal_x(int i) {                     /* costume i : les couleurs de sa texture de course, avant / après */
    if (palx[i]) return palx[i]->n ? palx[i] : 0;
    PalX *X = calloc(1, sizeof *X); palx[i] = X;
    const Costume *c = &cos_[i]; if (!c->is_recipe && !c->over) return 0;
    SlotSt *tab[NRIDERS * 12]; memset(tab, 0, sizeof tab); SlotSt *st = slot_get(tab, c->r, c->s);
    if (!st) return 0;
    if (c->is_recipe) recolor(st, &c->rc); else png_over(st, c->over);
    int *at = malloc(32768 * sizeof(int)); for (int k = 0; k < 32768; k++) at[k] = -1;
    X->k = malloc(4096 * sizeof *X->k); X->v = calloc(4096, sizeof *X->v); X->nc = calloc(4096, sizeof(int)); X->ns = calloc(4096, sizeof(int));
    for (int t = 0; t < TW * TH; t++) {
        const u8 *o = st->orig + t * 4, *w = st->over + t * 4;
        if (!o[3] || st->m->pm[t] < 0) continue;
        int key = (o[0] >> 3) | (o[1] >> 3) << 5 | (o[2] >> 3) << 10, q = at[key];
        if (q < 0) { if (X->n >= 4096) continue; q = at[key] = X->n++; X->k[q][0] = o[0]; X->k[q][1] = o[1]; X->k[q][2] = o[2]; }
        if (w[3] && (w[0] != o[0] || w[1] != o[1] || w[2] != o[2])) { X->nc[q]++; for (int z = 0; z < 3; z++) X->v[q][z] += w[z]; }
        else X->ns[q]++;
    }
    free(at); free(st->raw); free(st);
    return X->n ? X : 0;
}
static u16 pal_entry(int i, u16 e) {            /* une couleur de la palette du menu habillée par le costume i */
    if (!(e & 0x7fff)) return e;                 /* transparente */
    u8 o[3]; c2rgb(e & 0x7fff, o); double c[3];
    const Costume *cs = &cos_[i]; const PalX *X = pal_x(i);
    int b = 0; double bd = 1e18;                 /* la couleur la plus proche de la texture de course */
    if (X) for (int q = 0; q < X->n; q++) { double dr = X->k[q][0] - o[0], dg = X->k[q][1] - o[1], db = X->k[q][2] - o[2], d = dr * dr * 3 + dg * dg * 4 + db * db * 2; if (d < bd) { bd = d; b = q; } }
    if (cs->is_recipe) {                          /* recette : gardée si elle l'est surtout en course (tête, peau), sinon recolorée */
        if ((X && X->nc[b] <= X->ns[b]) || !recolor_px(o[0], o[1], o[2], &cs->rc, c)) return e;
    } else {
        if (!X || X->nc[b] <= X->ns[b]) return e;
        double Lm = 0.3 * o[0] + 0.59 * o[1] + 0.11 * o[2] + 8, Lr = 0.3 * X->k[b][0] + 0.59 * X->k[b][1] + 0.11 * X->k[b][2] + 8;
        double k = js_max(0.7, js_min(1.35, Lm / Lr));
        for (int z = 0; z < 3; z++) c[z] = X->v[b][z] / X->nc[b] * k;
    }
    int v = (clamp8(c[0]) >> 3) | (clamp8(c[1]) >> 3) << 5 | (clamp8(c[2]) >> 3) << 10; if (!v) v = 0x0400;
    return (u16)(v | (e & 0x8000));
}
static int prow_y = -1, prow_c = -1; static u16 prow_orig[256], prow_mine[256];
/* Le Remix (crew : mshow) garde en mémoire une copie de la mémoire vidéo du modèle montré quand il passe à un autre
 * (Boss en noir, alias : MENU_SAVE 0x801D2000) et la remet en revenant : si notre palette y était, elle reviendrait. Pendant
 * 3 s après que notre palette a quitté la mémoire vidéo, ses copies dans la zone du Remix (0x801C2000..0x801E8000) sont
 * remises d'origine. */
static int pfix_n; static u16 pfix_mine[256], pfix_orig[256];
static void pal_fix_saved(void) {
    if (pfix_n <= 0) return;
    pfix_n--;
    for (u32 a = 0x801C2000u; a + 512 <= 0x801E8000u; a += 2) {
        u16 *q = (u16 *)wram(a);
        if (q[0] == pfix_mine[0] && q[1] == pfix_mine[1] && !memcmp(q, pfix_mine, 512)) memcpy(q, pfix_orig, 512);
    }
}
static void pal_forget(void) { if (prow_y >= 0) { memcpy(pfix_mine, prow_mine, 512); memcpy(pfix_orig, prow_orig, 512); pfix_n = 150; } prow_y = -1; }
/* palette du modèle du menu (ligne y, x 768) habillée par le costume c (y < 0 : aucun) ; refaite quand le jeu la recharge,
 * remise d'origine quand le costume n'est plus montré */
static void pal_tick(int y, int c) {
    if (!gpu_vram) return;
    pal_fix_saved();
    if (prow_y >= 0 && (prow_y != y || prow_c != c)) {
        const u16 *v = gpu_vram + prow_y * 1024 + 768;
        if (memcmp(v, prow_mine, 512) || gpu_charge(768, prow_y, 256, 1, prow_orig)) pal_forget();
        else return;                             /* commande du jeu en cours : à l'image suivante */
    }
    if (y < 0 || c < 0) return;
    const u16 *v = gpu_vram + y * 1024 + 768;
    if (prow_y == y && !memcmp(v, prow_mine, 512)) return;
    if (prow_y >= 0) pal_forget();                /* rechargée par le jeu (autre modèle) */
    u16 o[256], m[256]; memcpy(o, v, 512);
    for (int k = 0; k < 256; k++) m[k] = pal_entry(c, o[k]);
    if (gpu_charge(768, y, 256, 1, m)) { memcpy(prow_orig, o, 512); memcpy(prow_mine, m, 512); prow_y = y; prow_c = c; }
}

/* ---- appui rejoué : le jeu change lui-même de tenue (et charge son aperçu) ; gauche / droite de la manette du joueur
 * cachés pendant ce temps, puis tant qu'ils restent tenus (pas de 2e appui) */
static int inj_n; static u16 inj_dir, inj_mask;
u16 custom_pad(u16 b) {
    if (inj_n > 0) { b &= (u16)~(PB_LEFT | PB_RIGHT); if (inj_n > 4 && inj_n <= 8) b |= inj_dir; return b; }
    return (u16)(b & ~inj_mask);
}
static void inject(int dir) { inj_dir = dir > 0 ? PB_RIGHT : PB_LEFT; inj_n = 12; }
static void want_outfit(int j, int dir) { wpend = j; wpend_dir = dir; wpend_k = 0; wpend_t = -100; }   /* Boss, alias */

void custom_tick(void) {
    if (custom_tout || !ncos || !wear_ok) return;
    wtick++;
    if (inj_n > 0) { if (--inj_n == 0) { inj_mask = pad_buttons & (PB_LEFT | PB_RIGHT); wlr = 0; } }
    else inj_mask &= pad_buttons;
    if (*(u32 *)wram(WEAR_SIG1) != 0x26B5B314u || *(u32 *)wram(WEAR_SIG2) != 0xA420B314u) {
        /* hors des écrans de choix : le costume du rider validé, s'il habille la tenue validée */
        wact = 0; prow_y = -1; pfix_n = 0; wx = -2;
        if (nwear) {
            int R = vrider(), want = R >= 0 ? pick(R, wr16s(G_JACKET), wr16s(G_PANTS)) : -1;
            if (want != wsel) { wsel = want; wear_merge(); if (want >= 0) say("course : costume perso « %s » (%s)", cos_[want].name, cos_[want].file); }
        }
        return;
    }
    int lr = pad_buttons & PB_RIGHT ? 1 : pad_buttons & PB_LEFT ? -1 : 0;   /* droite / gauche (gardé 6 VBlank) */
    if (lr) { wlr = lr; wlr_n = 0; } else if (wlr && ++wlr_n > 6) wlr = 0;
    u16 pad = pad_buttons, edge = (u16)(pad & ~wpad); wpad = pad;
    int ch = wr16s(W_CHAR), j = wr16s(W_JACKET), p = wr16s(W_PANTS), acur = crew_ok ? (int)*(u32 *)wram(CREW_ACUR) : 0;
    int R = acur >= 1 && acur <= 3 ? 6 + acur : ch, open = wr16s(W_OPEN) <= -4000;
    if (R < 0 || R >= NRIDERS || j < 0 || j > 7 || p < 0 || p > 7) { wact = 0; return; }
    int was = wsel, force = 0;
    if (!wact) { wact = 1; wsel = pick(R, j, p); force = 1; wx = -2; wopen = open; }
    else {
        /* validation : Croix ou START sur l'écran WEAR ouvert, puis il se ferme (Rond : il se ferme sans) */
        if (open && (edge & (PB_CROSS | PB_START))) { wx = wsel; wx_R = R; wx_t = wtick; }
        /* (une tenue du jeu validée ne retire pas un costume imposé du rider : tenue cachée choisie dans le menu) */
        if (wopen && !open && wx > -2 && wtick - wx_t < 60 && wear_rider(wx_R) && (wx >= 0 || (choice[wx_R] >= 0 && in_wear(wx_R, cos_[choice[wx_R]].s))))
            choose(wx_R, wx, "écran WEAR");
        if (!open) wx = -2;
        /* écran WEAR fermé (validé ou Rond) : l'aperçu redevient le costume choisi du rider, s'il habille la tenue */
        if (wopen && !open) { wsel = pick(R, j, p); force = 1; }
        if (inj_n > 0) { }                        /* changement fait par l'appui rejoué */
        else if (R != wR) wsel = pick(R, j, p);   /* autre rider (écran BOARDER) */
        else if (open && !wopen) {                /* écran WEAR ouvert : le costume choisi du rider, d'emblée */
            int c = choice[R], L[MAXF], n = wear_list(R, L), ok = 0;
            for (int x = 0; x < n; x++) if (L[x] == c) ok = 1;
            if (ok && wsel != c) {
                int tj, tp; wear_target(c, &tj, &tp); wsel = c;
                if (R < 4) { wear_set_screen(tj, tp); force = 1; } else if (j != tj) want_outfit(tj, 1);
            }
        } else if (j != wj || p != wp) {
            int L[MAXF], n = wear_list(R, L), k = -1;
            for (int x = 0; x < n; x++) if (L[x] == wsel) k = x;
            if (!open || !wlr) wsel = pick(R, j, p);                /* autre pantalon, Rond, copie des choix… */
            else if (ens(R)) {                    /* Boss, alias : tenue 1, tenue 2, costumes, tenue 1 */
                int dir = wlr, want = -1, wj2;
                if (k >= 0) { k += dir; if (k >= 0 && k < n) want = L[k]; wj2 = k >= n ? 0 : 1; }
                else if (dir > 0) { if (wj == 1 && n) want = L[0]; wj2 = wj == 0 ? 1 : 0; }
                else { if (wj == 0 && n) want = L[n - 1]; wj2 = wj == 1 ? 0 : 1; }
                if (want >= 0) { int tp; wear_target(want, &wj2, &tp); }
                wsel = want;
                if (j != wj2) want_outfit(wj2, dir);
            } else if (j != wj && p == wp) {      /* Yaggi..Irin, pas de la ligne JACKET */
                /* sens du pas dans les tenues du jeu (+1 / -1, d'une tenue à la voisine ou de la dernière à la 1re) */
                int d = j - wj, s = d == 1 || d == -1 ? d : d > 0 ? -1 : 1;
                if (k >= 0) {                     /* depuis un costume : le voisin, ou une tenue du jeu */
                    k += s;
                    if (k >= n) { wsel = -1; wear_set_screen(0, p); }
                    else if (k < 0) { wsel = -1; wear_set_screen(0, p); inject(wlr); }   /* la dernière : le jeu y va lui-même */
                    else { int tj, tp; wsel = L[k]; wear_target(wsel, &tj, &tp); wear_set_screen(tj, tp); }
                    force = 1;
                } else if (n && ((s > 0 && j < wj) || (s < 0 && j > wj))) {   /* le jeu repasse de sa dernière tenue à la 1re */
                    int tj, tp; wsel = L[s > 0 ? 0 : n - 1]; wear_target(wsel, &tj, &tp); wear_set_screen(tj, tp); force = 1;
                } else wsel = -1;
            } else wsel = pick(R, j, p);
        }
    }
    /* Boss, alias : la tenue du jeu que porte le costume choisi ; l'appui est rejoué (le jeu ne le prend pas pendant
     * l'ouverture de l'écran), jusqu'à 3 fois */
    if (wpend >= 0) {
        if (!open || R != wR || !ens(R) || wr16s(W_JACKET) == wpend || wpend_k >= 3) wpend = -1;
        else if (!inj_n && wtick - wpend_t > 16) { inject(wpend_dir); wpend_t = wtick; wpend_k++; }
    }
    wR = R; wj = wr16s(W_JACKET); wp = wr16s(W_PANTS); wopen = open;
    if (wsel != was) {
        wear_merge();
        if (wsel >= 0) say("écran WEAR : costume perso « %s » (%s)", cos_[wsel].name, cos_[wsel].file);
    }
    /* rechargée aussi aux 4 VBlank suivants : le VBlank peut tomber entre le changement de tenue par le jeu et son propre
     * chargement des images (alors fait après le nôtre) */
    if (force || wsel != was) wagain = 4;
    wear_sync(R < 4 ? ch : -1, wj, wp, wagain > 0);
    if (wagain > 0) wagain--;
    int pc = -1;                                  /* aperçu par la palette */
    if (PAL_ROW[R] >= 0) { if (wsel >= 0 && cos_[wsel].r == R) pc = wsel; else if (!wear_rider(R) && choice[R] >= 0) pc = choice[R]; }
    pal_tick(pc >= 0 ? PAL_ROW[R] : -1, pc);
}

static void board_apply(void) {
    u8 *real = card_player();
    if (brd_sel < 0 || !real) { card_view(0); return; }
    u8 *v = malloc(131072); memcpy(v, real, 131072);
    if (!card_write(v, board_name, brd[brd_sel].data, BSIZE)) { say("planche perso %s : carte mémoire pleine (2 blocs libres nécessaires)", brd[brd_sel].file); card_view(0); }
    else card_view(v);
    free(v);
}
/* planche de la carte (mode board perso) posée sur une place : ajoutée en tête de pla[] (un PNG cb2slot de la même place
 * passe donc avant), avant places_prepare */
static void card_place(void) {
    static const char *ST[3] = { "FREESTYLE", "ALL AROUND", "ALPINE" };
    if (ini_cplace == CP_NON || npla >= MAXF) return;
    BoardF B; memset(&B, 0, sizeof B);
    if (brd_sel >= 0) {                                          /* customboards/ : la planche présentée comme celle de la carte */
        B = brd[brd_sel]; B.data = 0;
        char t[200]; snprintf(t, sizeof t, "%s (planche de la carte)", brd[brd_sel].file); set_name(B.file, sizeof B.file, t);
    } else {
        const u8 *c = card_player(); if (!c) return;
        const char *nm = board_name; int f = card_find(c, nm);
        if (f < 0) { nm = board_name == board_name_eu ? board_name_us : board_name_eu; f = card_find(c, nm); }   /* celle de l'autre version */
        if (f < 0) return;                                       /* pas de planche du mode board perso sur la carte */
        int ch[16], nc = card_chain(c, f, ch);
        if (nc < 2) { say("planche de la carte : fichier incomplet (%d bloc), pas posée", nc); return; }
        static u8 data[BSIZE]; for (int k = 0; k < 2; k++) memcpy(data + k * 8192, c + ch[k] * 8192, 8192);
        const u8 *d = data + 0x200;
        if (memcmp(d, "ORGBOARD", 8)) { say("planche de la carte : illisible (pas de ORGBOARD), pas posée"); return; }
        if (bchecksum(d + 0x10, 0x2200) != le32(d + 12)) { say("planche de la carte : somme de contrôle fausse (le jeu la refuserait aussi), pas posée"); return; }
        B.data = data; board_preview(&B); B.data = 0;
        snprintf(B.file, sizeof B.file, "carte mémoire (%s)", nm);
        snprintf(B.name, sizeof B.name, "planche de la carte");
    }
    for (int i = 0; i < npla; i++) if (!memcmp(pla[i].rgba, B.rgba, sizeof B.rgba)) {   /* déjà là (PNG exporté par le site) */
        say("planche de la carte : déjà posée par %s (place %d)", pla[i].file, pla[i].slot); return; }
    int st = B.style >= 0 && B.style < 3 ? B.style : 0, taken[NPLACES] = { 0 };
    for (int i = 0; i < npla; i++) taken[pla[i].slot] = 1;
    int slot = -1;
    if (ini_cplace >= 0) {
        if (taken[ini_cplace]) { say("planche de la carte : place %d déjà prise par un PNG cb2slot, pas posée", ini_cplace); return; }
        slot = ini_cplace;
    } else {                                                     /* auto : design 6..1 puis SPECIAL ; special : SPECIAL d'abord */
        int cand[7], n = 0;
        if (ini_cplace == CP_SPECIAL) cand[n++] = 18 + st;
        for (int k = 5; k >= 0; k--) cand[n++] = st * 6 + k;
        if (ini_cplace != CP_SPECIAL) cand[n++] = 18 + st;
        for (int k = 0; k < n && slot < 0; k++) if (!taken[cand[k]]) slot = cand[k];
        if (slot < 0) { say("planche de la carte : toutes les places de son style sont prises par des PNG cb2slot, pas posée"); return; }
    }
    B.slot = slot;
    memmove(pla + 1, pla, (size_t)npla * sizeof *pla); pla[0] = B; npla++;
    if (slot < 18) say("planche de la carte %s -> place %d, %s %d (planche_carte_place= du .ini)", B.file, slot, ST[slot / 6], slot % 6 + 1);
    else say("planche de la carte %s -> place %d, SPECIAL %s (planche_carte_place= du .ini)", B.file, slot, ST[slot - 18]);
}

/* ------------------------------------------------------------------ dossiers */
typedef struct { char name[200]; u8 *data; size_t n; } FileB;
static int cmp_file(const void *a, const void *b) {
    const char *x = ((const FileB *)a)->name, *y = ((const FileB *)b)->name;
    for (;; x++, y++) { int cx = tolower((unsigned char)*x), cy = tolower((unsigned char)*y); if (cx != cy || !cx) return cx - cy; }
}
static int list_dir(const char *dir, const char *sub, FileB *out, int max) {
#ifdef _WIN32
    char d8[800]; snprintf(d8, sizeof d8, "%s%s\\*", dir, sub);
    wchar_t w[800]; if (!MultiByteToWideChar(CP_ACP, 0, d8, -1, w, 800)) return -1;
    WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(w, &fd); if (h == INVALID_HANDLE_VALUE) return -1;
    int n = 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (n >= max) { say("%s : plus de %d fichiers, les suivants sont ignorés", sub, max); break; }
        wchar_t full[1100]; size_t l = wcslen(w) - 1; wmemcpy(full, w, l); wcscpy(full + l, fd.cFileName);
        FILE *f = _wfopen(full, L"rb"); if (!f) continue;
        fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
        if (sz < 0 || sz > (16 << 20)) { fclose(f); continue; }
        out[n].data = malloc((size_t)sz + 1); out[n].n = fread(out[n].data, 1, (size_t)sz, f); fclose(f);
        WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, out[n].name, sizeof out[n].name, 0, 0);
        n++;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    qsort(out, n, sizeof *out, cmp_file);
    return n;
#else
    (void)dir; (void)sub; (void)out; (void)max; return -1;
#endif
}
static int ends_with(const char *s, const char *e) { size_t a = strlen(s), b = strlen(e); if (a < b) return 0; for (size_t i = 0; i < b; i++) if (tolower((unsigned char)s[a - b + i]) != tolower((unsigned char)e[i])) return 0; return 1; }

void custom_init(const char *dir) {
    if (!dir) return;
    riders_init();
    char d[700]; snprintf(d, sizeof d, "%s", dir);
    size_t l = strlen(d); if (l && d[l - 1] != '/' && d[l - 1] != '\\' && l + 1 < sizeof d) { d[l] = '\\'; d[l + 1] = 0; }
    FileB *F = calloc(MAXF, sizeof *F);
    int nc = list_dir(d, "customcostumes", F, MAXF);
    /* exe du disque : en-tête des planches, nom du fichier de la planche, adresses du Remix */
    char exe[32] = "/SCES_009.92"; { u32 n; u8 *cnf = disc_file("/SYSTEM.CNF", &n, 0);
        if (cnf) { char t[600]; size_t m = n < 599 ? n : 599; memcpy(t, cnf, m); t[m] = 0; free(cnf);
                   char *p = strstr(t, "cdrom:"); if (p) { p += 6; while (*p == '\\' || *p == '/') p++; int k = 1; exe[0] = '/'; while (*p && *p != ';' && !isspace((unsigned char)*p) && k < 30) exe[k++] = *p++; exe[k] = 0; } } }
    board_name = !strcmp(exe, "/SCUS_943.58") ? board_name_us : board_name_eu;
    if (nc > 0) {
        for (int i = 0; i < nc && ncos < MAXF; i++) {
            if (ends_with(F[i].name, ".txt")) continue;
            if (!ends_with(F[i].name, ".json")) { say("tenue perso %s : ignorée (fichier .cb2skin.json attendu)", F[i].name); continue; }
            Costume *c = &cos_[ncos]; memset(c, 0, sizeof *c); set_name(c->file, sizeof c->file, F[i].name);
            const char *e = load_costume(F[i].data, F[i].n, c);
            if (e) { say("tenue perso %s : %s", F[i].name, e); cos_err++; free(c->over); continue; }
            if (!c->name[0]) base_name(F[i].name, c->name, sizeof c->name);
            c->on = 1;
            char lab[96]; slot_label(c->r, c->s, lab, sizeof lab);
            say("tenue perso %s : « %s » -> %s", F[i].name, c->name, lab);
            ncos++;
        }
        for (int i = 0; i < nc; i++) free(F[i].data);
    }
    if (ncos) {
        remix_locate(exe);
        chr0 = disc_file("/TITLE/CHR.DAT", &chr_len, &chr_lba);
        menu_ok = chr0 && menu_scan(chr0, chr_len, mrid);
        if (!menu_ok) say("tenues perso : TITLE/CHR.DAT illisible, écran WEAR non modifié");
        if (!strcmp(exe, "/SCES_009.92")) {           /* écran WEAR (custom_tick) : MAIN_SEL.BIN attendu */
            u32 mn; u8 *ms = disc_file("/MAIN_SEL.BIN", &mn, 0);
            wear_ok = ms && mn >= WEAR_SIG2 + 4 - MS_OVL && le32(ms + (WEAR_SIG1 - MS_OVL)) == 0x26B5B314u && le32(ms + (WEAR_SIG2 - MS_OVL)) == 0xA420B314u;
            boss_wear = wear_ok && le32(ms + (BOSS_LT - MS_OVL)) == 0x28420005u;
            free(ms);
        }
        for (int r = 0; r < NRIDERS; r++) choice[r] = -1;
        for (int k = 0; k < nini_ch && !custom_tout; k++) {       /* costume_<rider>= du .ini */
            int r = -1; for (int q = 0; q < NRIDERS; q++) if (!strcmp(RIDERS[q].id, ini_ch_id[k])) r = q;
            int c = -1; for (int i = 0; i < ncos && r >= 0; i++) if (cos_[i].r == r && !strcmp(cos_[i].file, ini_ch_file[k])) c = i;
            if (c >= 0) choice[r] = c;
            else say("costume_%s=%s (cb2native.ini) : %s, tenue du jeu", ini_ch_id[k], ini_ch_file[k], r < 0 ? "rider inconnu" : "pas dans customcostumes");
        }
        if (ini_old_off) say("tenue_coupee= (cb2native.ini, %d ligne%s) : n'est plus utilisé, un costume ne s'impose plus (costume_<rider>=)", ini_old_off, ini_old_off > 1 ? "s" : "");
        int nr = 0, nch = 0;
        for (int i = 0; i < ncos; i++) if (in_wear(cos_[i].r, cos_[i].s)) nwear++;
        for (int r = 0; r < NRIDERS; r++) { int f = 0; for (int i = 0; i < ncos; i++) if (cos_[i].r == r) f = 1; nr += f; if (choice[r] >= 0) { nch++; say("costume choisi : %s -> « %s » (%s)", RIDERS[r].name, cos_[choice[r]].name, in_wear(r, cos_[choice[r]].s) ? "écran WEAR" : "imposé"); } }
        if (custom_tout) say("tenues perso : test, toutes imposées comme le site");
        else say("tenues perso : %d rider%s, %d costume%s sur l'écran WEAR (gauche / droite après la dernière tenue du jeu)%s, %d choisi%s",
                 nr, nr > 1 ? "s" : "", nwear, nwear > 1 ? "s" : "", boss_wear ? " (Remix : Boss aussi)" : "", nch, nch > 1 ? "s" : "");
    }
    memset(F, 0, MAXF * sizeof *F);
    int nbf = list_dir(d, "customboards", F, MAXF);
    if (nbf > 0) {
        u32 n; u8 *x = disc_file(exe, &n, 0);
        if (x && n >= 0x12ac + 128) { board_header = calloc(1, 0x200); u8 *h = board_header; h[0] = 0x53; h[1] = 0x43; h[2] = 0x11; h[3] = 0x02;
                                      memcpy(h + 4, x + 0x1248, 64); memcpy(h + 0x60, x + 0x128c, 32); memcpy(h + 0x80, x + 0x12ac, 128);
                                      if (h[4] != 0x82) { free(board_header); board_header = 0; } }
        free(x);
        for (int i = 0; i < nbf && nbrd < MAXF; i++) {
            BoardF *B = &brd[nbrd]; memset(B, 0, sizeof *B); set_name(B->file, sizeof B->file, F[i].name);
            if (!strcmp(F[i].name, "LISEZMOI.txt") || ends_with(F[i].name, ".txt")) continue;
            const char *e = load_board(F[i].name, F[i].data, F[i].n, B);
            if (e) { say("planche perso %s : %s", F[i].name, e); brd_err++; free(B->data); continue; }
            if (!B->name[0]) base_name(F[i].name, B->name, sizeof B->name);
            if (B->slot >= 0) { free(B->data); B->data = 0; if (npla < MAXF) pla[npla++] = *B; continue; }
            static const char *ST[3] = { "Free Style", "All-Around", "Alpine" };
            say("planche perso %s : « %s » (%s, Type-%d)", F[i].name, B->name, B->style < 3 ? ST[B->style] : "?", B->type + 1);
            nbrd++;
        }
        for (int i = 0; i < nbf; i++) free(F[i].data);
        brd_sel = nbrd ? 0 : -1;
        if (ini_board_set) { brd_sel = -1; for (int i = 0; i < nbrd; i++) if (!strcmp(brd[i].file, ini_board)) brd_sel = i; if (!ini_board[0] || brd_sel < 0) brd_sel = ini_board[0] && nbrd ? 0 : -1; }
        if (nbrd && !card_player()) say("planches perso : pas de carte mémoire (en test : --card fichier.mcd)");
        if (nbrd) board_apply();
    }
    free(F);
    card_place();                                       /* planche de la carte (mode board perso) sur une place */
    if (npla) { remix_locate(exe); places_prepare(); }
    if (ncos || place_dat) build();
    if (ncos || nbrd || npla || cos_err || brd_err) say("perso : %d tenue(s), %d planche(s) chargée(s), %d posée(s) ; %d fichier(s) en erreur", ncos, nbrd, npla, cos_err + brd_err);
    ready = 1;
}

/* ------------------------------------------------------------------ menu, réglages
 * Onglet PERSO : une ligne par rider qui a des costumes, Gauche / Droite (ou Entrée) choisit son costume parmi « tenue du
 * jeu » et les siens (dans l'ordre des fichiers) ; gardé dans cb2native.ini (costume_<rider>=). Riders avec un écran
 * WEAR (disque européen) : le même choix, proposé d'emblée à la prochaine ouverture de l'écran WEAR (qui le change
 * aussi) ; les autres : imposé à la scène suivante. Les planches perso n'ont plus de ligne depuis le 6 décembre 2026
 * (demande du propriétaire) : chargées au lancement, posées (cb2slot) sur leur place, sinon la planche de la carte est
 * celle de planche_perso= du .ini, ou la première par ordre alphabétique (journal : ce qui est chargé, erreurs). */
static int mrow[MENU_NL];                          /* rider de chaque ligne de l'onglet (-1 : en-tête) */
static const int MORDER[NRIDERS] = { 0, 1, 2, 3, 7, 8, 9, 4, 5, 6 };
int custom_menu_lines(MenuLine *out) {
    int n = 0;
    snprintf(out[n].label, 64, "Costumes perso (Gauche / Droite : choisir)"); snprintf(out[n].value, 40, "%d chargé%s%s", ncos, ncos > 1 ? "s" : "", cos_err ? ", erreurs : journal" : ""); out[n].nouveau = 1; mrow[n++] = -1;
    for (int q = 0; q < NRIDERS && n < MENU_NL; q++) {
        int r = MORDER[q], cnt = 0; for (int i = 0; i < ncos; i++) if (cos_[i].r == r) cnt++;
        if (!cnt) continue;
        char t[160]; snprintf(t, sizeof t, "  %s (%d costume%s%s)", RIDERS[r].name, cnt, cnt > 1 ? "s" : "", wear_rider(r) ? ", aussi sur l'écran WEAR" : ""); set_name(out[n].label, 64, t);
        if (choice[r] >= 0) set_name(out[n].value, 40, cos_[choice[r]].name); else snprintf(out[n].value, 40, "tenue du jeu");
        {   /* menu F1 : « tenue du jeu » (jeu d'origine, en blanc) puis ses costumes, dans l'ordre de custom_menu_input */
            const char *v[MAXF + 1]; int nv = 0, cur = 0; v[nv++] = "tenue du jeu";
            for (int i = 0; i < ncos; i++) if (cos_[i].r == r) { if (choice[r] == i) cur = nv; v[nv++] = cos_[i].name; }
            char keep[40]; snprintf(keep, sizeof keep, "%s", out[n].value);
            menu_valeurs(&out[n], nv, cur, 0, v);
            snprintf(out[n].value, 40, "%s", keep);   /* nom passé par set_name (caractères affichables) */
        }
        mrow[n++] = r;
    }
    return n;
}
int custom_menu_input(int line, int d) {
    if (line < 0 || line >= MENU_NL || !ready) return 0;
    int r = mrow[line]; if (r < 0 || r >= NRIDERS) return 0;
    int L[MAXF + 1], n = 0, k = 0; L[n++] = -1;
    for (int i = 0; i < ncos; i++) if (cos_[i].r == r) { if (choice[r] == i) k = n; L[n++] = i; }
    if (n < 2) return 0;
    k = (k + (d < 0 ? n - 1 : 1)) % n;
    choose(r, L[k], "onglet PERSO");
    return 0;
}
int custom_ini(const char *l) {
    if (!strncmp(l, "planche_perso=", 14)) { set_name(ini_board, sizeof ini_board, l + 14); ini_board[strcspn(ini_board, "\r\n")] = 0; ini_board_set = 1; return 1; }
    if (!strncmp(l, "planche_carte_place=", 20)) {
        const char *s = l + 20; while (*s == ' ' || *s == '\t') s++;
        char v[32]; set_name(v, sizeof v, s); v[strcspn(v, " \t\r\n")] = 0; for (char *p = v; *p; p++) *p = (char)tolower((unsigned char)*p);
        char *e; long n = strtol(v, &e, 10);
        ini_cplace = !strcmp(v, "non") || !strcmp(v, "no") || !strcmp(v, "off") ? CP_NON : !strcmp(v, "special") ? CP_SPECIAL
                   : e != v && !*e && n >= 0 && n < NPLACES ? (int)n : CP_AUTO;
        if (ini_cplace == CP_AUTO && strcmp(v, "auto")) say("planche_carte_place=%s : inconnu (auto, special, 0 à 20 ou non), auto", v);
        ini_cplace_set = 1; return 1;
    }
    if (!strncmp(l, "costume_", 8)) {             /* costume_<rider>=<fichier> : le costume choisi du rider */
        const char *eq = strchr(l, '='); if (!eq) return 0;
        size_t il = (size_t)(eq - l - 8); if (!il || il >= sizeof ini_ch_id[0]) return 1;
        int k = 0; while (k < nini_ch && (strlen(ini_ch_id[k]) != il || strncmp(ini_ch_id[k], l + 8, il))) k++;
        if (k == NRIDERS) return 1;
        memcpy(ini_ch_id[k], l + 8, il); ini_ch_id[k][il] = 0;
        set_name(ini_ch_file[k], sizeof ini_ch_file[k], eq + 1); ini_ch_file[k][strcspn(ini_ch_file[k], "\r\n")] = 0;
        if (k == nini_ch) nini_ch++;
        return 1;
    }
    if (!strncmp(l, "tenue_coupee=", 13)) { ini_old_off++; return 1; }   /* avant le 6 décembre 2026 : tenue imposée coupée ; ignorée */
    return 0;
}
void custom_ini_save(FILE *f) {
    if (ready && nbrd) fprintf(f, "planche_perso=%s\n", brd_sel >= 0 ? brd[brd_sel].file : "");
    else if (ini_board_set) fprintf(f, "planche_perso=%s\n", ini_board);
    if (ini_cplace_set) { if (ini_cplace >= 0) fprintf(f, "planche_carte_place=%d\n", ini_cplace); else fprintf(f, "planche_carte_place=%s\n", ini_cplace == CP_NON ? "non" : ini_cplace == CP_SPECIAL ? "special" : "auto"); }
    if (ready && ncos) { for (int r = 0; r < NRIDERS; r++) if (choice[r] >= 0) fprintf(f, "costume_%s=%s\n", RIDERS[r].id, cos_[choice[r]].file); }
    else for (int k = 0; k < nini_ch; k++) if (ini_ch_file[k][0]) fprintf(f, "costume_%s=%s\n", ini_ch_id[k], ini_ch_file[k]);
}
int custom_dump(const char *path) {
    FILE *f = fopen(path, "wb"); if (!f) return 0;
    for (int i = 0; i < nsubs; i++) { u8 h[4] = { (u8)subs[i].lba, (u8)(subs[i].lba >> 8), (u8)(subs[i].lba >> 16), (u8)(subs[i].lba >> 24) }; fwrite(h, 1, 4, f); fwrite(subs[i].d, 1, 2048, f); }
    fclose(f);
    for (int k = -1; k < nbrd && card_player(); k++) {              /* path.mcd : planche choisie ; path.K.mcd : planche K */
        int b = k < 0 ? brd_sel : k; if (b < 0) continue;
        u8 *v = malloc(131072); memcpy(v, card_player(), 131072);
        char p[800]; if (k < 0) snprintf(p, sizeof p, "%s.mcd", path); else snprintf(p, sizeof p, "%s.%d.mcd", path, k);
        if (card_write(v, board_name, brd[b].data, BSIZE)) { f = fopen(p, "wb"); if (f) { fwrite(v, 1, 131072, f); fclose(f); } }
        free(v);
    }
    return 1;
}

#ifdef _WIN32
static void blit(HDC dc, const u8 *rgba, int w, int h, int x, int y, int dw, int dh) {
    u32 *px = malloc((size_t)w * h * 4);
    for (int i = 0; i < w * h; i++) { const u8 *p = rgba + i * 4; u32 a = p[3]; u32 r = (p[0] * a + 32 * (255 - a)) / 255, g = (p[1] * a + 36 * (255 - a)) / 255, b = (p[2] * a + 60 * (255 - a)) / 255; px[i] = r << 16 | g << 8 | b; }
    BITMAPINFO bi; memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    SetStretchBltMode(dc, COLORONCOLOR);
    StretchDIBits(dc, x, y, dw, dh, 0, 0, w, h, px, &bi, DIB_RGB_COLORS, SRCCOPY);
    free(px);
}
static void caption(HDC dc, int x, int y, const char *u8) {
    wchar_t w[200]; int n = MultiByteToWideChar(CP_UTF8, 0, u8, -1, w, 200); if (n > 0) TextOutW(dc, x, y, w, n - 1);
}
void custom_dessine(HDC dc, int x0, int y0, int x1, int y1, int line) {
    int W = x1 - x0, H = y1 - y0; if (W < 40 || H < 40) return;
    SetTextColor(dc, RGB(200, 205, 220));
    TEXTMETRICW tm; GetTextMetricsW(dc, &tm); int th = tm.tmHeight + 4;
    int r = line >= 0 && line < MENU_NL ? mrow[line] : -1, ci = r >= 0 ? choice[r] : -1;
    if (r >= 0 && ci < 0) caption(dc, x0, y0, "Tenue du jeu");
    if (ci >= 0) {                                                             /* costume choisi : sa texture de course (128 x 256) */
        const Costume *c = &cos_[ci];
        int s = (H - th) / TH; if (s * TW > W) s = W / TW; if (s < 1) s = 1;
        static u8 img[TW * TH * 4]; static int img_ci = -1, img_ok;            /* calculée une fois par ligne choisie */
        if (img_ci != ci) {
            img_ci = ci; img_ok = 0;
            SlotSt *tab[NRIDERS * 12]; memset(tab, 0, sizeof tab); SlotSt *st = slot_get(tab, c->r, c->s);
            if (st) { if (c->is_recipe) recolor(st, &c->rc); else png_over(st, c->over); composite(st, img); img_ok = 1; free(st->raw); free(st); }
        }
        if (img_ok) blit(dc, img, TW, TH, x0 + (W - TW * s) / 2, y0 + th, TW * s, TH * s);
        caption(dc, x0, y0, in_wear(c->r, c->s) ? "Proposé d'emblée sur l'écran WEAR" : "Imposé dès la scène suivante");
    }
}
#endif
