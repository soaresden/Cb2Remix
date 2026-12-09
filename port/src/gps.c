/* GPS du parcours (portage natif) : une petite carte du tracé à gauche de l'image pendant les courses (Free Style,
 * Boarder Cross de la Compétition), pour voir venir les virages. Demande du propriétaire (7 décembre 2026) : « comme un
 * gps », « indiquer les shortcut aussi ».
 *
 * Tout est lu dans la RAM du jeu (et dans un fichier du disque du joueur), rien n'est écrit dans le jeu (même --hash) :
 *
 * - Segments de la piste (SEGS, pointeur ; même disposition dans SBC1, SBC2 et FREE, voir src/game/sbc1_b.c) : 56
 *   octets chacun, +0/+4/+8 origine x/y/z (s32), +12/+14/+16 s16 segments voisins (-1 : aucun ; précédents et
 *   suivants mêlés), +20 u16 nombre de bords, +24 leur liste, +32 sous-découpage du sol (+8 : modèle TMD : +0 sommets
 *   SVECTOR relatifs à l'origine, +16 primitives, +20 nombre ; triangles décodés comme sbc1_seg_subdiv, sbc1_e.c).
 *   L'en-tête du fichier est 8 octets avant : +4 = nombre de segments. Les triangles du sol de chaque segment, vus de
 *   dessus, dessinent la vraie forme de la piste (là où le rider peut glisser).
 * - Riders (RIDERS, pointeurs ; le 1er = le joueur) : +44/+52 position x/z, +60 s16 segment. Boarder Cross : fiches
 *   des 8 concurrents (SBC2_FICHES, 4744 octets : +0 s16 segment, +3 u8 numéro, +96/+98 s16 images par segment et
 *   images passées) ; seuls 3 sont des riders (le joueur et les deux plus proches), les autres avancent de segment en
 *   segment (sbc2_b.c) : placés entre le milieu de leur segment et celui du suivant.
 * - Rails (RAILS = SEGS - 0x14 de la table des sommets de collision, voir src/game/sbc1_g1.c) : 0..2 listes de points
 *   de 20 octets (+0 segment, +4 x, +12 z) : les tuyaux et rails où l'on glisse.
 * - Trajectoires des riders de l'ordinateur : fichiers DATA/CHR/AI/<piste>.NPC (n° 301 + piste dans la table des fichiers de
 *   l'exe 0x800583E8 : MSF en BCD + taille), 144 octets par segment, 8 couloirs, +96 s16 segment suivant de chaque
 *   couloir (src/game/sbc2_e.c). Lus sur le disque du joueur à chaque nouvelle piste (le Free Style ne les charge pas).
 *
 * Raccourcis : la piste a des embranchements (voisins vers deux suites de segments) ; une suite de segments où aucun
 * rider de l'ordinateur ne passe, et par où l'arrivée est plus près (plus court chemin d'un centre de segment à
 * l'autre, au moins 1,5 % de moins) que par le chemin des riders de l'ordinateur, est un raccourci : dessinée en orange,
 * avec une icône (tuyau s'il y a un rail dessus ou juste avant, sinon rampe de saut). Relevé le 7 décembre 2026
 * (disque européen, journal « GPS : piste N, raccourci ... ») :
 *   - Freezing Point (piste 6) : segments 87-96, la corde intérieure de la grande boucle 76-86, prise depuis 74/75 et
 *     rejointe en 96/97 ; aucun couloir de AS2.NPC n'y passe (tous 86 -> 97) ; 5,1 % plus court ; parcouru en entier
 *     par --gps-pilote 2 sans rien de spécial (vrai deuxième chemin) ;
 *   - Pipeline Canyon (piste 5) : segments 62-71, tout droit au lieu du virage 72-82 ; le rail 0 (segments 57 à 64) est
 *     le tuyau à prendre en slide pour y monter (sans lui, le rider bute en 62 et retombe en 72) ; 3,0 % ;
 *   - Snow Ruins (piste 8) : segments 83-128 (voisins de 82 et de 129, rejoint en 189), en hauteur ; 10,8 % ;
 *     pas atteint par le pilote d'essai (il faut sans doute sauter) ;
 *   - Dive into the Cave (piste 9) : segments 137-141 depuis 104, rail 0 (102-104) juste avant ; 2,5 %.
 *   White Resort (piste 0) : la poche 44 est plus longue (pas un raccourci). Les autres pistes n'ont pas
 *   d'embranchement.
 *
 * Dessin : par-dessus l'image affichée (après neige, éclairage, sensation de vitesse), dans un cadre sombre à gauche
 * sous les temps SECT : la piste à venir (5 à 6 s), vue de dessus (x du jeu à droite, z en haut : vérifié en tenant
 * Droite, le rider part vers la droite de la carte), le haut tourné vers la suite du parcours (point de la piste ~9000
 * unités plus loin, lissé) ; sol clair à contour sombre net (couverture 4 x 4 ou 2 x 2 points par pixel, contour par
 * élargissement), raccourcis en orange ; le joueur : sa tête (portrait du menu, visages.c) dans un rond jaune et une
 * pointe dans le sens de son déplacement ; adversaires du Boarder Cross : leurs têtes (comme le radar du Remix), ou la
 * couleur de leur carré sur la barre S ... F quand le disque n'a pas leur portrait. Image 16:9 de course (compressée en
 * largeur, étirée par la fenêtre) : dessin compressé d'autant.
 * Corrigé le 8 décembre 2026 (« le tracé il suit pas ») : (1) le sol d'un segment déborde derrière les barrières dans
 * les virages : seul le sol entre les bords est dessiné (clip_to_walls) ; (2) en MIRROR le jeu retourne la piste après
 * l'avoir chargée : le cache est refait quand l'empreinte de la piste change (track_sig) ; (3) la flèche du joueur
 * tournait à l'envers de son écart avec la carte. Vérifié : le joueur est sur le sol dessiné à chaque image (GPS_TRACE,
 * White Resort normal et MIRROR, Freezing Point, Boarder Cross).
 * Corrigé le 9 décembre 2026 (Compétition HARD MIRROR, Freezing Point : ruban cassé, têtes hors du ruban) : (4) un
 * triangle qui enjambe une barrière est coupé au bord exact au lieu d'être gardé ou jeté entier (pont du segment 125 :
 * il n'en restait qu'un mince filet) ; les lignes en travers de la piste (types 1, 18, 19) ne sont plus des murs ;
 * (5) la route dessinée s'arrête où elle sort du cadre (une épingle qui ressortait puis revenait faisait un morceau
 * détaché) ; (6) les adversaires hors de vue suivent le chemin des couloirs de l'ordinateur (et non la ligne droite
 * entre les milieux des segments) ; une tête hors de la route dessinée (et loin du joueur) n'est pas montrée.
 * Mesuré (GPS_TRACE, Freezing Point HARD MIRROR, 7 150 images) : têtes du cadre sur le ruban 93 % -> 99 %.
 * Ajouté le 9 décembre 2026 : carte dézoomée (700 unités par pixel au lieu de 500, ~47 000 devant), et les 5 sapins
 * du secret de Bear in the Forest (find_trees : bleus à faire, verts une fois passés ; Free Style et Boarder Cross).
 * Réglage : onglet JEU du menu F1 (« GPS du parcours », activé par
 * défaut, gps_parcours= dans cb2native.ini), touche F4. Adresses européennes seulement (comme la jauge des figures). */
#include "psx.h"
#include "menu.h"
#include "journal.h"
#include "visages.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifdef _WIN32
#include <windows.h>
static SRWLOCK gps_lock = SRWLOCK_INIT;
#define LOCK_W() AcquireSRWLockExclusive(&gps_lock)
#define UNLOCK_W() ReleaseSRWLockExclusive(&gps_lock)
#define LOCK_R() AcquireSRWLockShared(&gps_lock)
#define UNLOCK_R() ReleaseSRWLockShared(&gps_lock)
#else
#define LOCK_W()
#define UNLOCK_W()
#define LOCK_R()
#define UNLOCK_R()
#endif

static u32 r32(u32 a) { return *(u32 *)(P->ram + (a & 0x1ffffc)); }
static s32 s32r(u32 a) { return (s32)r32(a); }
static u16 r16(u32 a) { return *(u16 *)(P->ram + (a & 0x1ffffe)); }
static s16 s16r(u32 a) { return (s16)r16(a); }
static u8 r8(u32 a) { return P->ram[a & 0x1fffff]; }
static int ptr_ok(u32 p) { return p >= 0x80010000u && p < 0x80200000u; }

/* ------------------------------------------------------------------ adresses des overlays (européens) */
typedef struct { u32 segs, riders; int nriders; u32 verts; } GpsOvl;
/* index : OVL_SBC2 = 1, OVL_FREE = 2 (main.c) ; SBC1 (1re épreuve de la Compétition : figures) n'a pas de GPS */
static const GpsOvl OVL[3] = {
    { 0, 0, 0, 0 },
    { 0x8009B988, 0x8009B9A8, 3, 0x8009AA50 },     /* SBC2 : Boarder Cross de la Compétition */
    { 0x800A3D78, 0x800A3DA0, 2, 0x800A2E10 },     /* FREE : Free Style */
};
#define SBC2_FICHES  0x8009146Cu
#define FICHE_SIZE   4744u
#define R_FICHE      18728u                       /* rider SBC2 : fiche du concurrent qu'il représente */
#define G_TRACK      0x8005741Cu                  /* s16 : piste de l'épreuve en cours */
#define G_RIDER      0x80057408u                  /* s16 : rider du joueur */
static const u32 OVL_MIRROR[3] = { 0, 0x8008F2E4u, 0x800987B8u };   /* s32 : -1 si la piste est en miroir (sbc2_b.c, free_b.c) */
#define FILE_TABLE   0x800583E8u                  /* table des fichiers de l'exe (8 octets : MSF BCD, taille) */
#define NPC_FILE0    301                          /* DATA/CHR/AI/AS3.NPC (piste 0) … AS5.NPC (piste 9) */


/* ------------------------------------------------------------------ piste en cache (refaite à chaque nouvelle piste) */
#define MAXSEG 512
typedef struct { s16 x0, z0, x1, z1, x2, z2; u8 in; } Tri;   /* relatif à l'origine du segment, vu de dessus ; in : entre les bords */
typedef struct {
    s32 ox, oz;                     /* origine */
    float cx, cz;                   /* milieu du sol (centre de la boîte des triangles) */
    s16 nb[3];
    int tri0, ntri;                 /* triangles du sol */
    int xt0, nxt;                   /* morceaux de triangles coupés par un bord (côté piste), après les autres */
    u8 cpu, cut;                    /* passage des riders de l'ordinateur ; 1 : raccourci */
    s16 fw[6]; u8 nfw;              /* suivants (sens de la course) */
    s16 bw[6]; u8 nbw;              /* précédents */
    float dfe;                      /* distance jusqu'à l'arrivée (plus court chemin) */
    float lx, lz; u8 lane;          /* milieu des 8 couloirs des riders de l'ordinateur (lane : lu) */
} Seg;
static struct {
    int ok, ovl, track, n;
    u32 segs, sig;
    Seg s[MAXSEG];
    Tri *tri; int ntri, cap;
    struct { int n; float x[64], z[64]; s16 seg0, seg1; } rail[2]; int nrail;
    int icons; struct { float x, z; u8 kind; } icon[16];   /* kind 0 : saut, 1 : tuyau */
    int ntree; struct { float x, z; u16 face; } tree[8];   /* sapins du secret (Bear in the Forest) : pied, bord 55 */
} T;

/* t-ième triangle du segment g : les siens, puis les morceaux coupés au bord */
#define TRI_AT(g, t) ((t) < (g)->ntri ? (g)->tri0 + (t) : (g)->xt0 + (t) - (g)->ntri)

static float fdist(float ax, float az, float bx, float bz) { float dx = ax - bx, dz = az - bz; return sqrtf(dx * dx + dz * dz); }

/* triangles d'un modèle TMD (même table que sbc1_seg_subdiv) */
static const struct { u8 code, i0, i1, i2, size; } TMD_TRIS[] = {
    { 32, 10, 12, 14, 16 }, { 33,  8, 10, 12, 16 }, { 36, 18, 20, 22, 24 }, { 37, 20, 22, 24, 28 },
    { 40, 10, 12, 14, 20 }, { 41,  8, 10, 12, 16 }, { 44, 22, 24, 26, 32 }, { 45, 24, 26, 28, 32 },
    { 48, 10, 14, 18, 20 }, { 49, 16, 18, 20, 24 }, { 52, 18, 22, 26, 28 }, { 53, 28, 30, 32, 36 },
    { 56, 10, 14, 18, 24 }, { 57, 20, 22, 24, 28 }, { 60, 18, 22, 26, 36 }, { 61, 36, 38, 40, 44 },
};
static void add_tri(s16 a, s16 b, s16 c, s16 d, s16 e, s16 f) {
    if (T.ntri >= T.cap) {
        int nc = T.cap ? T.cap * 2 : 8192; Tri *nt = realloc(T.tri, sizeof(Tri) * (size_t)nc);
        if (!nt) return; T.tri = nt; T.cap = nc;
    }
    Tri *t = &T.tri[T.ntri++]; t->x0 = a; t->z0 = b; t->x1 = c; t->z1 = d; t->x2 = e; t->z2 = f; t->in = 1;
}
static void seg_mesh(int k, u32 s) {
    Seg *g = &T.s[k];
    g->tri0 = T.ntri; g->ntri = 0;
    u32 table = r32(s + 32);
    float mnx = 0, mxx = 0, mnz = 0, mxz = 0; int any = 0;
    if (ptr_ok(table)) {
        u32 obj = r32(table + 8);
        if (ptr_ok(obj)) {
            u32 verts = r32(obj), p = r32(obj + 16), n = r32(obj + 20);
            if (ptr_ok(verts) && ptr_ok(p) && n < 4096)
                for (u32 i = 0; i < n; i++) {
                    u8 code = r8(p + 3); size_t k2;
                    for (k2 = 0; k2 < sizeof TMD_TRIS / sizeof *TMD_TRIS; k2++) if (TMD_TRIS[k2].code == code) break;
                    if (k2 == sizeof TMD_TRIS / sizeof *TMD_TRIS) break;   /* autre primitive : la suite n'est pas lue (comme le jeu) */
                    u32 va = verts + 8u * r16(p + TMD_TRIS[k2].i0), vb = verts + 8u * r16(p + TMD_TRIS[k2].i1), vc = verts + 8u * r16(p + TMD_TRIS[k2].i2);
                    s16 ax = s16r(va), az = s16r(va + 4), bx = s16r(vb), bz = s16r(vb + 4), cx = s16r(vc), cz = s16r(vc + 4);
                    add_tri(ax, az, bx, bz, cx, cz); g->ntri++;
                    s16 xs[3] = { ax, bx, cx }, zs[3] = { az, bz, cz };
                    for (int j = 0; j < 3; j++) {
                        if (!any) { mnx = mxx = xs[j]; mnz = mxz = zs[j]; any = 1; }
                        if (xs[j] < mnx) mnx = xs[j]; if (xs[j] > mxx) mxx = xs[j];
                        if (zs[j] < mnz) mnz = zs[j]; if (zs[j] > mxz) mxz = zs[j];
                    }
                    p += TMD_TRIS[k2].size;
                }
        }
    }
    g->cx = (float)g->ox + (any ? (mnx + mxx) / 2 : 0);
    g->cz = (float)g->oz + (any ? (mnz + mxz) / 2 : 0);
}

/* trajectoires des riders de l'ordinateur (fichier .NPC du disque) : segments où ils passent, passages a -> b */
static u8 *npc_next;                               /* n x 8 : s16 segment suivant de chaque couloir */
static s32 *npc_pts;                               /* n x 8 x (x, z) : point de chaque couloir (+0 x[8], +32 z[8]) */
static int npc_read(int track, int n) {
    free(npc_next); npc_next = 0; free(npc_pts); npc_pts = 0;
    if (track < 0 || track > 9) return 0;
    u32 e = FILE_TABLE + 8u * (u32)(NPC_FILE0 + track), w = r32(e), size = r32(e + 4);
    if (size != (u32)n * 144u) return 0;
    const u8 *b = (const u8 *)&w;
    int ub[3]; for (int i = 0; i < 3; i++) ub[i] = (b[i] >> 4) * 10 + (b[i] & 15);
    int lba = (ub[0] * 60 + ub[1]) * 75 + ub[2] - 150;
    u8 *buf = malloc(size + 2048); if (!buf) return 0;
    for (u32 o = 0; o < size; o += 2048) if (!cd_read_sector_user((u32)lba + o / 2048, buf + o)) { free(buf); return 0; }
    npc_next = malloc((size_t)n * 16); if (!npc_next) { free(buf); return 0; }
    for (int k = 0; k < n; k++) memcpy(npc_next + 16 * k, buf + 144 * k + 96, 16);
    npc_pts = malloc((size_t)n * 64);
    if (npc_pts)
        for (int k = 0; k < n; k++) for (int l = 0; l < 8; l++) {
            const u8 *x = buf + 144 * k + 4 * l, *z = buf + 144 * k + 32 + 4 * l;
            npc_pts[(8 * k + l) * 2] = (s32)(x[0] | x[1] << 8 | x[2] << 16 | (u32)x[3] << 24);
            npc_pts[(8 * k + l) * 2 + 1] = (s32)(z[0] | z[1] << 8 | z[2] << 16 | (u32)z[3] << 24);
        }
    free(buf);
    return 1;
}
static int npc_nx(int k, int l) { return (s16)(npc_next[16 * k + 2 * l] | npc_next[16 * k + 2 * l + 1] << 8); }

static int has_edge(const s16 *l, int n, int v) { for (int i = 0; i < n; i++) if (l[i] == v) return 1; return 0; }
static void add_fw(int a, int b) {
    Seg *A = &T.s[a], *B = &T.s[b];
    if (a == b || has_edge(A->fw, A->nfw, b)) return;
    if (A->nfw < 6) A->fw[A->nfw++] = (s16)b;
    if (B->nbw < 6 && !has_edge(B->bw, B->nbw, a)) B->bw[B->nbw++] = (s16)a;
}
/* plus court chemin jusqu'à l'arrivée (dernier segment) par les liens vers l'avant ; only : seulement ces segments */
static void dist_to_end(float *d, const u8 *only) {
    int n = T.n; static u8 done[MAXSEG];
    for (int k = 0; k < n; k++) { d[k] = 1e30f; done[k] = 0; }
    if (only && !only[n - 1]) return;
    d[n - 1] = 0;
    for (;;) {
        int b = -1; for (int k = 0; k < n; k++) if (!done[k] && d[k] < 1e29f && (b < 0 || d[k] < d[b])) b = k;
        if (b < 0) break;
        done[b] = 1;
        for (int i = 0; i < T.s[b].nbw; i++) {
            int a = T.s[b].bw[i]; if (only && !only[a]) continue;
            float nd = d[b] + fdist(T.s[a].cx, T.s[a].cz, T.s[b].cx, T.s[b].cz);
            if (nd < d[a]) d[a] = nd;
        }
    }
}

/* Le sol d'un segment déborde souvent de la piste : dans les virages, de grands triangles continuent derrière les
 * barrières (White Resort, segments 21-27 : le sol fait 12 000 à 14 000 de large, la piste entre les barrières 6 000).
 * Seul compte le sol qu'on atteint depuis les trajectoires des riders de l'ordinateur sans franchir un bord (mur).
 * Chaque triangle est découpé en morceaux convexes par les droites des bords qui y entrent ; on passe d'un morceau à
 * l'autre (même triangle ou triangle voisin) par un côté qu'aucun bord ne ferme. Les grands triangles qui enjambent
 * une barrière (pont de Freezing Point, segment 125 : rambardes à 1 300 l'une de l'autre dans des triangles de 5 800)
 * sont ainsi coupés au bord exact. Bords : liste +24 du segment (+20 : nombre) de numéros de faces (table COL_FACES,
 * 6 octets : sommets a, b, type), sommets en COL_VERTS (8 octets : x, z). */
typedef struct { float ax, az, bx, bz; } Wall;
typedef struct { s32 k[4]; int tri, side; } Edge;
static int edge_cmp(const void *a, const void *b) {
    const Edge *x = a, *y = b;
    for (int i = 0; i < 4; i++) if (x->k[i] != y->k[i]) return x->k[i] < y->k[i] ? -1 : 1;
    return 0;
}
static float tri_c[3][2];
static void tri_world(int i, int k) {
    const Tri *q = &T.tri[i]; const Seg *g = &T.s[k];
    tri_c[0][0] = (float)(g->ox + q->x0); tri_c[0][1] = (float)(g->oz + q->z0);
    tri_c[1][0] = (float)(g->ox + q->x1); tri_c[1][1] = (float)(g->oz + q->z1);
    tri_c[2][0] = (float)(g->ox + q->x2); tri_c[2][1] = (float)(g->oz + q->z2);
}
static int pt_in_tri(float x, float z) {
    int pos = 0, neg = 0;
    for (int i = 0; i < 3; i++) {
        int m = (i + 1) % 3;
        float c = (tri_c[m][0] - tri_c[i][0]) * (z - tri_c[i][1]) - (tri_c[m][1] - tri_c[i][1]) * (x - tri_c[i][0]);
        if (c > 0) pos++; else if (c < 0) neg++;
    }
    return !pos || !neg;
}
/* Bords qui arrêtent : les barrières (types 9 et 17 : le long de la piste, jamais franchis par les couloirs des riders
 * de l'ordinateur). Les autres types ne sont pas des murs : 1 (lignes en travers de la piste), 18 / 19 (bouts des
 * ponts, en travers, dans les deux sens), 3 (petits bouts que les couloirs traversent parfois), 57 / 58 (points). */
static int wall_blocks(int type) { return type != 1 && type != 3 && type != 18 && type != 19 && type != 57 && type != 58; }
typedef struct { int seg; Tri t; } XTri;
static int xtri_cmp(const void *a, const void *b) { return ((const XTri *)a)->seg - ((const XTri *)b)->seg; }
/* morceau convexe d'un triangle, découpé par les droites des bords qui le traversent */
#define CELLV 16
typedef struct { float x[CELLV], z[CELLV]; int n, tri; } Cell;
static int seg_hits_tri(const Wall *w) {                 /* le bord w entre-t-il dans le triangle tri_c ? */
    if (pt_in_tri(w->ax, w->az) || pt_in_tri(w->bx, w->bz)) return 1;
    for (int e = 0; e < 3; e++) {
        float px = tri_c[e][0], pz = tri_c[e][1], qx = tri_c[(e + 1) % 3][0], qz = tri_c[(e + 1) % 3][1];
        float d1 = (qx - px) * (w->az - pz) - (qz - pz) * (w->ax - px), d2 = (qx - px) * (w->bz - pz) - (qz - pz) * (w->bx - px);
        float d3 = (w->bx - w->ax) * (pz - w->az) - (w->bz - w->az) * (px - w->ax), d4 = (w->bx - w->ax) * (qz - w->az) - (w->bz - w->az) * (qx - w->ax);
        if (((d1 > 0) != (d2 > 0)) && ((d3 > 0) != (d4 > 0))) return 1;
    }
    return 0;
}
/* coupe c par la droite de w : a = côté positif, b = côté négatif ; 0 si la droite ne traverse pas c */
static int cell_split(const Cell *c, const Wall *w, Cell *a, Cell *b) {
    float dx = w->bx - w->ax, dz = w->bz - w->az, l = sqrtf(dx * dx + dz * dz); if (l < 1) return 0;
    float s[CELLV]; int pos = 0, neg = 0;
    for (int i = 0; i < c->n; i++) { s[i] = ((c->x[i] - w->ax) * dz - (c->z[i] - w->az) * dx) / l; if (s[i] > 1) pos++; if (s[i] < -1) neg++; }
    if (!pos || !neg) return 0;
    a->n = b->n = 0; a->tri = b->tri = c->tri;
    for (int i = 0; i < c->n; i++) {
        int j = (i + 1) % c->n;
        if (s[i] >= 0 && a->n < CELLV) { a->x[a->n] = c->x[i]; a->z[a->n++] = c->z[i]; }
        if (s[i] <= 0 && b->n < CELLV) { b->x[b->n] = c->x[i]; b->z[b->n++] = c->z[i]; }
        if ((s[i] > 0 && s[j] < 0) || (s[i] < 0 && s[j] > 0)) {
            float t = s[i] / (s[i] - s[j]), x = c->x[i] + (c->x[j] - c->x[i]) * t, z = c->z[i] + (c->z[j] - c->z[i]) * t;
            if (a->n < CELLV) { a->x[a->n] = x; a->z[a->n++] = z; }
            if (b->n < CELLV) { b->x[b->n] = x; b->z[b->n++] = z; }
        }
    }
    return a->n >= 3 && b->n >= 3;
}
static int cell_has(const Cell *c, float x, float z) {
    int pos = 0, neg = 0;
    for (int i = 0; i < c->n; i++) {
        int m = (i + 1) % c->n; float k = (c->x[m] - c->x[i]) * (z - c->z[i]) - (c->z[m] - c->z[i]) * (x - c->x[i]);
        if (k > 0) pos++; else if (k < 0) neg++;
    }
    return !pos || !neg;
}
/* c et d se touchent-ils par un côté qu'aucun bord ne ferme ? (côtés sur une même droite, à 2 unités près) */
static int cell_open(const Cell *c, const Cell *d, const Wall *W, const int *wl, int nwl) {
    for (int e = 0; e < c->n; e++) {
        float ax = c->x[e], az = c->z[e], bx = c->x[(e + 1) % c->n], bz = c->z[(e + 1) % c->n];
        float ux = bx - ax, uz = bz - az, l = sqrtf(ux * ux + uz * uz); if (l < 2) continue;
        ux /= l; uz /= l;
        for (int f = 0; f < d->n; f++) {
            float cx = d->x[f], cz = d->z[f], ex = d->x[(f + 1) % d->n], ez = d->z[(f + 1) % d->n];
            if (fabsf((cx - ax) * uz - (cz - az) * ux) > 2 || fabsf((ex - ax) * uz - (ez - az) * ux) > 2) continue;
            float t0 = (cx - ax) * ux + (cz - az) * uz, t1 = (ex - ax) * ux + (ez - az) * uz;
            float lo = fmaxf(fminf(t0, t1), 0), hi = fminf(fmaxf(t0, t1), l);
            if (hi - lo < 2) continue;
            /* le côté commun [lo, hi] : ouvert si un de ses points n'est sous aucun bord (bord couché à 120 près) */
            for (int sN = 0; sN < 8; sN++) {
                float t = lo + (hi - lo) * ((float)sN + 0.5f) / 8, px = ax + ux * t, pz = az + uz * t; int cov = 0;
                for (int m = 0; m < nwl && !cov; m++) {
                    const Wall *w = &W[wl[m]];
                    float wx = w->bx - w->ax, wz = w->bz - w->az, wlen = sqrtf(wx * wx + wz * wz); if (wlen < 1) continue;
                    wx /= wlen; wz /= wlen;
                    if (fabsf(wx * uz - wz * ux) > 0.2f) continue;                                   /* pas parallèle */
                    if (fabsf((px - w->ax) * wz - (pz - w->az) * wx) > 120) continue;                 /* trop loin */
                    float tw = (px - w->ax) * wx + (pz - w->az) * wz;
                    cov = tw >= -1 && tw <= wlen + 1;
                }
                if (!cov) return 1;
            }
        }
    }
    return 0;
}
static void clip_to_walls(int ovl, u32 segs, int npc) {
    int n = T.n, N = T.ntri;
    for (int i = 0; i < N; i++) T.tri[i].in = 1;
    if (!npc || !npc_pts || N <= 0) return;
    /* bords qui arrêtent, par segment */
    static int w0[MAXSEG + 1];
    u32 vtab = r32(OVL[ovl].verts), ftab = r32(OVL[ovl].verts + 4);
    if (!ptr_ok(vtab) || !ptr_ok(ftab)) return;
    int nw = 0;
    for (int k = 0; k < n; k++) { u32 s = segs + 56u * (u32)k; nw += ptr_ok(r32(s + 24)) ? r16(s + 20) : 0; }
    Wall *W = malloc(sizeof(Wall) * (size_t)(nw + 1)); int *segof = malloc(sizeof(int) * (size_t)N);
    Edge *E = malloc(sizeof(Edge) * (size_t)N * 3); int *nbr = malloc(sizeof(int) * (size_t)N * 3);
    int *c0 = malloc(sizeof(int) * (size_t)(N + 1));
    int ccap = N * 2 + 64, nc = 0; Cell *C = malloc(sizeof(Cell) * (size_t)ccap);
    if (!W || !segof || !E || !nbr || !c0 || !C) { free(W); free(segof); free(E); free(nbr); free(c0); free(C); return; }
    nw = 0;
    for (int k = 0; k < n; k++) {
        u32 s = segs + 56u * (u32)k, wl = r32(s + 24); int c = ptr_ok(wl) ? r16(s + 20) : 0;
        w0[k] = nw;
        for (int i = 0; i < c; i++) {
            u32 f = ftab + 6u * r16(wl + 2u * (u32)i), a = vtab + 8u * r16(f), b = vtab + 8u * r16(f + 2);
            if (!wall_blocks(r16(f + 4))) continue;
            Wall *w = &W[nw]; w->ax = (float)s32r(a); w->az = (float)s32r(a + 4); w->bx = (float)s32r(b); w->bz = (float)s32r(b + 4);
            if (fabsf(w->bx - w->ax) + fabsf(w->bz - w->az) >= 1) nw++;
        }
    }
    w0[n] = nw;
    /* côtés communs des triangles (mêmes coordonnées dans le monde) */
    for (int k = 0; k < n; k++) for (int t = 0; t < T.s[k].ntri; t++) segof[T.s[k].tri0 + t] = k;
    for (int i = 0; i < N; i++) {
        tri_world(i, segof[i]);
        for (int e = 0; e < 3; e++) {
            s32 ax = (s32)tri_c[e][0], az = (s32)tri_c[e][1], bx = (s32)tri_c[(e + 1) % 3][0], bz = (s32)tri_c[(e + 1) % 3][1];
            Edge *d = &E[3 * i + e]; int sw = ax > bx || (ax == bx && az > bz);
            d->k[0] = sw ? bx : ax; d->k[1] = sw ? bz : az; d->k[2] = sw ? ax : bx; d->k[3] = sw ? az : bz; d->tri = i; d->side = e;
            nbr[3 * i + e] = -1;
        }
    }
    qsort(E, (size_t)N * 3, sizeof(Edge), edge_cmp);
    for (int i = 0; i + 1 < N * 3; i++)
        if (!edge_cmp(&E[i], &E[i + 1])) { nbr[3 * E[i].tri + E[i].side] = E[i + 1].tri; nbr[3 * E[i + 1].tri + E[i + 1].side] = E[i].tri; }
    /* bords proches d'un triangle : tous ceux dont la boîte touche la sienne (à 200 près), quel que soit leur segment
     * (un grand triangle d'un segment est souvent traversé par les bords des segments d'à côté) */
    int *tw0 = malloc(sizeof(int) * (size_t)(N + 1)), twn = 0, twcap = N * 8 + 64; int *tw = malloc(sizeof(int) * (size_t)twcap);
    for (int i = 0; i < N && tw0 && tw; i++) {
        tw0[i] = twn; tri_world(i, segof[i]);
        float x0 = fminf(fminf(tri_c[0][0], tri_c[1][0]), tri_c[2][0]) - 200, x1 = fmaxf(fmaxf(tri_c[0][0], tri_c[1][0]), tri_c[2][0]) + 200;
        float z0 = fminf(fminf(tri_c[0][1], tri_c[1][1]), tri_c[2][1]) - 200, z1 = fmaxf(fmaxf(tri_c[0][1], tri_c[1][1]), tri_c[2][1]) + 200;
        for (int w = 0; w < nw; w++) {
            if (fmaxf(W[w].ax, W[w].bx) < x0 || fminf(W[w].ax, W[w].bx) > x1 || fmaxf(W[w].az, W[w].bz) < z0 || fminf(W[w].az, W[w].bz) > z1) continue;
            if (twn >= twcap) { int *nt = realloc(tw, sizeof(int) * (size_t)(twcap *= 2)); if (!nt) break; tw = nt; }
            tw[twn++] = w;
        }
    }
    if (!tw0 || !tw) { free(tw0); free(tw); free(W); free(segof); free(E); free(nbr); free(c0); free(C); return; }
    tw0[N] = twn;
    #define NEAR_WALLS(i, list, cnt) do { for (int w_ = tw0[i]; w_ < tw0[(i) + 1] && cnt < 160; w_++) { \
            int dup_ = 0; for (int b_ = 0; b_ < cnt; b_++) if (list[b_] == tw[w_]) { dup_ = 1; break; } if (!dup_) list[cnt++] = tw[w_]; } } while (0)
    /* chaque triangle découpé en morceaux convexes par les droites des bords qui y entrent */
    for (int i = 0; i < N; i++) {
        c0[i] = nc;
        tri_world(i, segof[i]);
        if (nc + 1 >= ccap) { ccap *= 2; Cell *nC = realloc(C, sizeof(Cell) * (size_t)ccap); if (!nC) break; C = nC; }
        Cell *c = &C[nc++]; c->n = 3; c->tri = i;
        for (int v = 0; v < 3; v++) { c->x[v] = tri_c[v][0]; c->z[v] = tri_c[v][1]; }
        int wl[160], nwl = 0; NEAR_WALLS(i, wl, nwl);
        for (int m = 0; m < nwl; m++) {
            tri_world(i, segof[i]);
            if (!seg_hits_tri(&W[wl[m]])) continue;
            for (int q = c0[i], end = nc; q < end && nc - c0[i] < 48; q++) {
                Cell a, b;
                if (!cell_split(&C[q], &W[wl[m]], &a, &b)) continue;
                if (nc + 1 >= ccap) { ccap *= 2; Cell *nC = realloc(C, sizeof(Cell) * (size_t)ccap); if (!nC) break; C = nC; }
                C[q] = a; C[nc++] = b;
            }
        }
    }
    c0[N] = nc;
    /* départs : morceaux sous les points des 8 couloirs de chaque segment (x opposés si le jeu a retourné la piste : le
     * sens qui tombe le plus souvent sur le sol) */
    int hits[2] = { 0, 0 };
    for (int sg = 0; sg < 2; sg++)
        for (int k = 0; k < n; k++) for (int l = 0; l < 8; l += 3) {
            float x = (float)npc_pts[(8 * k + l) * 2] * (sg ? -1.f : 1.f), z = (float)npc_pts[(8 * k + l) * 2 + 1];
            for (int t = 0; t < T.s[k].ntri; t++) { tri_world(T.s[k].tri0 + t, k); if (pt_in_tri(x, z)) { hits[sg]++; break; } }
        }
    float sgn = hits[1] > hits[0] ? -1.f : 1.f;
    u8 *in = calloc((size_t)nc, 1); int *q = malloc(sizeof(int) * (size_t)nc), nq = 0;
    if (!in || !q) { free(in); free(q); free(W); free(segof); free(E); free(nbr); free(c0); free(C); return; }
    for (int k = 0; k < n; k++) for (int l = 0; l < 8; l++) {
        float x = (float)npc_pts[(8 * k + l) * 2] * sgn, z = (float)npc_pts[(8 * k + l) * 2 + 1];
        for (int t = 0; t < T.s[k].ntri; t++) {
            int i = T.s[k].tri0 + t, hit = 0;
            for (int c = c0[i]; c < c0[i + 1]; c++) if (cell_has(&C[c], x, z)) { if (!in[c]) { in[c] = 1; q[nq++] = c; } hit = 1; break; }
            if (hit) break;
        }
    }
    /* remplissage : d'un morceau à un morceau d'un triangle voisin, par un côté qu'aucun bord ne ferme. Jamais d'un
     * morceau à l'autre du même triangle : la droite d'un bord qui y finit le prolonge (sinon le sol fuirait par le bout
     * des barrières, Freezing Point segments 76-85 : la pente derrière la barrière est rattachée au bout de celle-ci) */
    for (int qi = 0; qi < nq; qi++) {
        int c = q[qi], i = C[c].tri;
        int wl[160], nwl = 0; NEAR_WALLS(i, wl, nwl);
        int tris[4] = { i, nbr[3 * i], nbr[3 * i + 1], nbr[3 * i + 2] };
        for (int a = 1; a < 4; a++) {
            int j = tris[a]; if (j < 0) continue;
            for (int d = c0[j]; d < c0[j + 1]; d++) {
                if (in[d] || d == c) continue;
                if (j != i) { int wl2[160], nwl2 = 0; NEAR_WALLS(j, wl2, nwl2); for (int m = 0; m < nwl2 && nwl < 160; m++) { int dup = 0; for (int b = 0; b < nwl; b++) if (wl[b] == wl2[m]) { dup = 1; break; } if (!dup) wl[nwl++] = wl2[m]; } }
                if (cell_open(&C[c], &C[d], W, wl, nwl)) { in[d] = 1; q[nq++] = d; }
            }
        }
    }
    #undef NEAR_WALLS
    /* résultat : triangle entier gardé, ou ses morceaux gardés (en éventail), ajoutés après les triangles */
    XTri *xt = malloc(sizeof(XTri) * (size_t)(nc * (CELLV - 2) + 1)); int nxt = 0, kept = 0;
    u8 *segany = calloc((size_t)n, 1);
    for (int i = 0; i < N; i++) for (int c = c0[i]; c < c0[i + 1]; c++) if (in[c]) segany[segof[i]] = 1;
    for (int i = 0; i < N; i++) {
        int k = segof[i]; const Seg *g = &T.s[k];
        if (!segany || !segany[k]) { T.tri[i].in = 1; kept++; continue; }    /* segment sans départ : tout gardé */
        if (c0[i + 1] - c0[i] == 1) { T.tri[i].in = in[c0[i]]; kept += in[c0[i]]; continue; }
        T.tri[i].in = 0;
        for (int c = c0[i]; c < c0[i + 1] && xt; c++) {
            if (!in[c]) continue;
            for (int f = 1; f + 1 < C[c].n; f++) {
                XTri *x = &xt[nxt++]; x->seg = k;
                x->t.x0 = (s16)lrintf(C[c].x[0] - (float)g->ox); x->t.z0 = (s16)lrintf(C[c].z[0] - (float)g->oz);
                x->t.x1 = (s16)lrintf(C[c].x[f] - (float)g->ox); x->t.z1 = (s16)lrintf(C[c].z[f] - (float)g->oz);
                x->t.x2 = (s16)lrintf(C[c].x[f + 1] - (float)g->ox); x->t.z2 = (s16)lrintf(C[c].z[f + 1] - (float)g->oz); x->t.in = 1;
            }
        }
    }
    if (xt && nxt) {
        qsort(xt, (size_t)nxt, sizeof(XTri), xtri_cmp);
        for (int a = 0; a < nxt; ) {
            int k = xt[a].seg, b = a; Seg *g = &T.s[k];
            g->xt0 = T.ntri;
            for (; b < nxt && xt[b].seg == k; b++) { const Tri *t = &xt[b].t; add_tri(t->x0, t->z0, t->x1, t->z1, t->x2, t->z2); }
            g->nxt = T.ntri - g->xt0; a = b;
        }
    }
    /* points des couloirs (milieu des 8), dans le sens où le jeu a mis la piste : position des riders hors de vue */
    for (int k = 0; k < n; k++) {
        float sx = 0, sz = 0; for (int l = 0; l < 8; l++) { sx += (float)npc_pts[(8 * k + l) * 2] * sgn; sz += (float)npc_pts[(8 * k + l) * 2 + 1]; }
        T.s[k].lx = sx / 8; T.s[k].lz = sz / 8; T.s[k].lane = 1;
    }
    journal("GPS : piste %d, %d bords ; sol gardé entre les bords : %d triangles entiers sur %d et %d morceaux (%d cellules, couloirs%s)",
            T.track, nw, kept, N, nxt, nc, sgn < 0 ? " retournés : miroir" : "");
    free(segany); free(xt); free(in); free(q); free(tw0); free(tw);
    free(W); free(segof); free(E); free(nbr); free(c0); free(C);
}
/* milieu du sol gardé de chaque segment (boîte des triangles) */
static void seg_centres(void) {
    for (int k = 0; k < T.n; k++) {
        Seg *g = &T.s[k]; float mnx = 0, mxx = 0, mnz = 0, mxz = 0; int any = 0;
        for (int t = 0; t < g->ntri + g->nxt; t++) {
            const Tri *q = &T.tri[TRI_AT(g, t)]; if (!q->in) continue;
            s16 xs[3] = { q->x0, q->x1, q->x2 }, zs[3] = { q->z0, q->z1, q->z2 };
            for (int j = 0; j < 3; j++) {
                if (!any) { mnx = mxx = xs[j]; mnz = mxz = zs[j]; any = 1; }
                if (xs[j] < mnx) mnx = xs[j]; if (xs[j] > mxx) mxx = xs[j];
                if (zs[j] < mnz) mnz = zs[j]; if (zs[j] > mxz) mxz = zs[j];
            }
        }
        if (any) { g->cx = (float)g->ox + (mnx + mxx) / 2; g->cz = (float)g->oz + (mnz + mxz) / 2; }
    }
}

/* Sapins du secret de Bear in the Forest (piste 2 ; le propriétaire, le 2026-12-09 : « indiquer les arbres à faire
 * dans la course 3 aussi sur cette map ») : chaque sapin a un bord de type 55 qui part de son tronc ; le jeu compte ces
 * bords par descente (src/game/free_c.c zone_sound : Free Style, et la même chose dans la Compétition, sans débloquer).
 * Le pied du sapin : le bout du bord 55 qui touche un bord 57 (le tronc, remix/bearsecret.py), sinon son 2e bout. */
static void find_trees(int ovl, u32 segs) {
    T.ntree = 0;
    if (T.track != 2) return;
    u32 vtab = r32(OVL[ovl].verts), ftab = r32(OVL[ovl].verts + 4);
    if (!ptr_ok(vtab) || !ptr_ok(ftab)) return;
    static u16 tv[1024]; int ntv = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; k < 2 * T.n; k++) {          /* bords qui arrêtent (+24, +20) et bords spéciaux (+28, +22) */
            u32 s = segs + 56u * (u32)(k >> 1), wl = r32(s + 24 + 4 * (k & 1)); int c = ptr_ok(wl) ? r16(s + 20 + 2 * (k & 1)) : 0;
            for (int i = 0; i < c; i++) {
                u16 fi = r16(wl + 2u * (u32)i); u32 f = ftab + 6u * fi; int ty = r16(f + 4);
                if (pass == 0) { if (ty == 57 && ntv < 1022) { tv[ntv++] = r16(f); tv[ntv++] = r16(f + 2); } continue; }
                if (ty != 55) continue;
                int dup = 0; for (int t = 0; t < T.ntree; t++) dup |= T.tree[t].face == fi;
                if (dup || T.ntree >= 8) continue;
                u16 va = r16(f), vb = r16(f + 2); int onA = 0;
                for (int t = 0; t < ntv; t++) onA |= tv[t] == va;
                u32 p = vtab + 8u * (onA ? va : vb);
                T.tree[T.ntree].x = (float)s32r(p); T.tree[T.ntree].z = (float)s32r(p + 4); T.tree[T.ntree].face = fi; T.ntree++;
            }
        }
    for (int t = 0; t < T.ntree; t++) journal("GPS : piste 2, sapin %d (bord %u) en %.0f %.0f", t, T.tree[t].face, T.tree[t].x, T.tree[t].z);
}

/* Les mêmes sapins colorés dans le niveau (le propriétaire, le 2026-12-09 : « tu as coloré les arbres dans le GPS mais
 * pas dans le niveau ! »). Le Remix les colore lui-même en Free Style (remix/bearsecret.py, crochet de FREE.BIN) ; le
 * Boarder Cross de la Compétition (SBC2) et un disque sans ce mod ne le font pas : l'exe fait ici la même chose, à
 * chaque VBlank, avec les couleurs de la carte. Chaque sapin = 12 polygones sans éclairage (FT4 0x2D, couleur en +20,
 * 32 octets ; FT3 0x25, couleur en +16, 28 octets) de la couche +36 d'un segment du décor (GsDOBJ2 -> +8 objet TMD
 * -> +16 primitives), dessinés modulés par leur mot de couleur (0x808080 neutre) : la couleur écrite teint l'arbre
 * d'origine comme l'arbre redessiné (arbres.c). Rien n'est touché si un des 12 polygones n'est pas celui attendu
 * (code, couleur neutre ou l'une des nôtres) ; pas dans la démo de Free Style (sous-mode 8). Seuls ces mots de
 * couleur changent dans la RAM, et seulement sur cette piste dans ces deux épreuves. */
#define SAP_NORMAL 0x808080u
#define SAP_BLUE   0xFF5030u                   /* r 0x30, g 0x50, b 0xFF (carte : 0x3050FF) */
#define SAP_GREEN  0x14FF30u                   /* r 0x30, g 0xFF, b 0x14 (carte : 0x30FF14) */
static const struct { u16 line, seg, off; } SAPINS[5] = {   /* bord 55, segment du décor, 1er polygone (remix/bearsecret.py) */
    { 255, 14, 192 }, { 256, 64, 1184 }, { 257, 82, 128 }, { 258, 117, 896 }, { 351, 133, 184 },
};
void sapins_niveau(int ovl) {
    if (cb2_version != CB2_EUROPE || (ovl != 1 && ovl != 2) || s16r(G_TRACK) != 2) return;
    if (ovl == 2 && (sapins_mod_free() || s32r(0x8009E230u) == 8)) return;   /* FREE : le mod du Remix le fait ; démo */
    u32 segs = r32(OVL[ovl].segs), r0 = r32(OVL[ovl].riders);
    if (!ptr_ok(segs) || !ptr_ok(r0) || !ptr_ok(r32(segs + 32))) return;
    int n = (int)r32(segs - 4); if (n < 2 || n > MAXSEG) return;
    int mode = sapins_gps_mode(), done = sapins_secret_ok();
    u32 sl = r0 + (ovl == 1 ? 2122u : 2114u);     /* bords 55 passés dans cette descente (s16[5]) puis leur nombre */
    int ns = s16r(sl + 10); if (ns < 0 || ns > 5) ns = 0;
    static u8 dit[5];
    for (int t = 0; t < 5; t++) {
        int crossed = 0; for (int i = 0; i < ns; i++) crossed |= r16(sl + 2u * (u32)i) == SAPINS[t].line;
        u32 col = mode == 2 ? SAP_NORMAL : mode == 1 ? SAP_BLUE : done || crossed ? SAP_GREEN : SAP_BLUE;
        if (SAPINS[t].seg >= n) continue;
        u32 ob = r32(segs + 56u * SAPINS[t].seg + 36); if (!ptr_ok(ob)) continue;
        u32 tmd = r32(ob + 8); if (!ptr_ok(tmd)) continue;
        u32 pr = r32(tmd + 16); if (!ptr_ok(pr)) continue;
        u32 at[12], a = pr + SAPINS[t].off; int ok = 1;
        for (int k = 0; k < 12 && ok; k++) {
            int code = r8(a + 3); u32 c;
            if (code == 0x2D) { at[k] = a + 20; a += 32; } else if (code == 0x25) { at[k] = a + 16; a += 28; } else { ok = 0; break; }
            c = r32(at[k]) & 0xFFFFFFu;
            ok = (r32(at[k]) >> 24) == 0 && (c == SAP_NORMAL || c == SAP_BLUE || c == SAP_GREEN);
        }
        if (!ok) { if (!(dit[t] & 2)) journal("sapins : piste 2, sapin du bord %u pas reconnu (épreuve %s)", SAPINS[t].line, ovl == 1 ? "Boarder Cross" : "Free Style"); dit[t] |= 2; continue; }
        if (r32(at[0]) == col) continue;
        for (int k = 0; k < 12; k++) *(u32 *)(P->ram + (at[k] & 0x1ffffc)) = col;
        if (!(dit[t] & 1)) journal("sapins : piste 2, sapin du bord %u coloré dans le niveau (%s)", SAPINS[t].line, ovl == 1 ? "Boarder Cross" : "Free Style");
        dit[t] |= 1;
    }
}

static void build(int ovl, u32 segs) {
    memset(&T.s, 0, sizeof T.s); T.ntri = 0; T.nrail = 0; T.icons = 0; T.ok = 0;
    int n = (int)r32(segs - 4);
    if (n < 2 || n > MAXSEG) return;
    T.n = n; T.ovl = ovl; T.segs = segs; T.track = s16r(G_TRACK);
    for (int k = 0; k < n; k++) {
        u32 s = segs + 56u * (u32)k; Seg *g = &T.s[k];
        g->ox = s32r(s); g->oz = s32r(s + 8);
        for (int j = 0; j < 3; j++) { int v = s16r(s + 12 + 2 * j); g->nb[j] = (s16)(v >= 0 && v < n ? v : -1); }
        seg_mesh(k, s);
    }
    /* sens de la course : passages des riders de l'ordinateur (aller-retour entre deux segments : ignorés, couloirs
     * inutilisés de Dive into the Cave), sinon du plus petit numéro au plus grand */
    int npc = npc_read(T.track, n);
    clip_to_walls(ovl, segs, npc);
    seg_centres();
    static u8 cpu_ab[MAXSEG][MAXSEG / 8];
    memset(cpu_ab, 0, sizeof cpu_ab);
    if (npc) {
        for (int l = 0; l < 8; l++) {
            int k = 0, guard = 0;
            while (k >= 0 && k < n && guard++ < 4 * n) {
                T.s[k].cpu = 1;
                int v = npc_nx(k, l);
                if (v < 0 || v >= n || v == k) break;
                cpu_ab[k][v >> 3] |= (u8)(1 << (v & 7));
                if (cpu_ab[v][k >> 3] >> (k & 7) & 1) break;          /* aller-retour : couloir bouclé */
                k = v;
            }
        }
    }
#define AB(a, b) (cpu_ab[a][(b) >> 3] >> ((b) & 7) & 1)
    for (int a = 0; a < n; a++)
        for (int b = 0; b < n; b++) if (AB(a, b) && !AB(b, a)) add_fw(a, b);
    for (int a = 0; a < n; a++)
        for (int j = 0; j < 3; j++) {
            int b = T.s[a].nb[j]; if (b < 0) continue;
            if (b > a && !(npc && AB(b, a) && !AB(a, b))) add_fw(a, b);
        }
#undef AB
    /* raccourcis : composantes sans riders de l'ordinateur par où l'arrivée est plus près */
    static float dall[MAXSEG], dcpu[MAXSEG]; static u8 only[MAXSEG];
    dist_to_end(dall, 0);
    for (int k = 0; k < n; k++) { T.s[k].dfe = dall[k]; only[k] = T.s[k].cpu; }
    if (npc) {
        dist_to_end(dcpu, only);
        for (int f = 0; f < n; f++) {
            if (!T.s[f].cpu) continue;
            for (int i = 0; i < T.s[f].nfw; i++) {
                int v = T.s[f].fw[i]; if (T.s[v].cpu || T.s[v].cut) continue;
                float via = fdist(T.s[f].cx, T.s[f].cz, T.s[v].cx, T.s[v].cz) + dall[v];
                if (!(dcpu[f] < 1e29f && via < dcpu[f] * 0.985f)) {
                    journal("GPS : piste %d, chemin sans riders de l'ordinateur depuis le segment %d (par %d) : %.0f contre %.0f, pas un raccourci",
                            T.track, f, v, via, dcpu[f]);
                    continue;
                }
                /* la suite de segments sans riders de l'ordinateur à partir de v */
                int st[MAXSEG], ns = 0, first = v, last = v; st[ns++] = v; T.s[v].cut = 1;
                while (ns) {
                    int a = st[--ns]; if (a > last) last = a; if (a < first) first = a;
                    for (int j = 0; j < T.s[a].nfw; j++) { int b = T.s[a].fw[j]; if (!T.s[b].cpu && !T.s[b].cut) { T.s[b].cut = 1; st[ns++] = b; } }
                }
                journal("GPS : piste %d, raccourci depuis le segment %d : segments %d à %d, arrivée à %.0f au lieu de %.0f (%.1f %% de moins)",
                        T.track, f, first, last, via, dcpu[f], 100.0 * (1.0 - via / dcpu[f]));
                if (T.icons < 16) { T.icon[T.icons].x = T.s[v].cx; T.icon[T.icons].z = T.s[v].cz; T.icon[T.icons].kind = 0; T.icons++; }
            }
        }
    }
    /* rails (tuyaux, barres où l'on glisse) */
    u32 nl = r32(OVL[ovl].verts - 0x14);
    for (u32 l = 0; l < nl && l < 2; l++) {
        u32 list = r32(OVL[ovl].verts - 0x10 + 4 * l); int cnt = s32r(OVL[ovl].verts - 0x08 + 4 * l);
        if (!ptr_ok(list) || cnt < 2 || cnt > 64) continue;
        int i = T.nrail++;
        T.rail[i].n = cnt;
        for (int p = 0; p < cnt; p++) { T.rail[i].x[p] = (float)s32r(list + 20u * p + 4); T.rail[i].z[p] = (float)s32r(list + 20u * p + 12); }
        T.rail[i].seg0 = (s16)s32r(list); T.rail[i].seg1 = (s16)s32r(list + 20u * (cnt - 1));
        int s0 = T.rail[i].seg0;
        int on_cut = s0 >= 0 && s0 < n && (T.s[s0].cut || (T.s[s0].nfw && T.s[T.s[s0].fw[0]].cut));
        for (int c = 0; c < T.icons; c++)            /* l'icône du raccourci devient un tuyau s'il y a un rail dessus */
            if (on_cut || fdist(T.icon[c].x, T.icon[c].z, T.rail[i].x[0], T.rail[i].z[0]) < 12000) T.icon[c].kind = 1;
        journal("GPS : piste %d, rail %d : %d points, segments %d à %d", T.track, i, cnt, T.rail[i].seg0, T.rail[i].seg1);
    }
    journal("GPS : piste %d (%s) : %d segments, %d triangles du sol, trajectoires des riders de l'ordinateur %s",
            T.track, ovl == 1 ? "Boarder Cross" : "Free Style", n, T.ntri, npc ? "lues" : "absentes");
    {   /* essais : GPS_DUMP=fichier : triangles du sol et bords (murs) de chaque segment, en coordonnées du monde */
        const char *dp = getenv("GPS_DUMP"); FILE *df = dp ? fopen(dp, "w") : 0;
        if (df) {
            u32 vtab = r32(OVL[ovl].verts), ftab = r32(OVL[ovl].verts + 4);
            for (int k = 0; k < n; k++) {
                const Seg *g = &T.s[k];
                fprintf(df, "S %d %d %d %.0f %.0f %d %d %d %d %d fw", k, g->ox, g->oz, g->cx, g->cz, g->cpu, g->cut, g->nb[0], g->nb[1], g->nb[2]);
                for (int i = 0; i < g->nfw; i++) fprintf(df, " %d", g->fw[i]);
                fprintf(df, " bw"); for (int i = 0; i < g->nbw; i++) fprintf(df, " %d", g->bw[i]);
                fputc('\n', df);
                if (npc_pts) for (int l = 0; l < 8; l++) fprintf(df, "L %d %d %d %d\n", k, l, npc_pts[(8 * k + l) * 2], npc_pts[(8 * k + l) * 2 + 1]);
                for (int t = 0; t < g->ntri + g->nxt; t++) { const Tri *q = &T.tri[TRI_AT(g, t)];
                    fprintf(df, "T %d %d %d %d %d %d %d %d\n", k, g->ox + q->x0, g->oz + q->z0, g->ox + q->x1, g->oz + q->z1, g->ox + q->x2, g->oz + q->z2, q->in); }
                u32 s = segs + 56u * (u32)k, wl = r32(s + 24); int nw = r16(s + 20);
                for (int w = 0; w < nw && ptr_ok(wl) && ptr_ok(vtab) && ptr_ok(ftab); w++) {
                    u32 f = ftab + 6u * r16(wl + 2u * (u32)w); u32 a = vtab + 8u * r16(f), b = vtab + 8u * r16(f + 2);
                    fprintf(df, "W %d %d %d %d %d %d\n", k, s32r(a), s32r(a + 4), s32r(b), s32r(b + 4), r16(f + 4));
                }
            }
            fclose(df);
        }
    }
    find_trees(ovl, segs);
    T.ok = 1;
}

/* ------------------------------------------------------------------ état de l'image (relevé à chaque VBlank) */
typedef struct { float x, z; u8 col; s8 head; u32 rgb; s16 seg; } Dot;   /* head : tête (visages.c, ordre de la bande BOARDER), -1 : aucune */
typedef struct {
    int on;
    float px, pz, head, motion;     /* joueur : position, cap de la carte, cap du déplacement (radians ; 0 : vers -z) */
    int seg;
    int nvis; s16 vis[MAXSEG];      /* segments à dessiner */
    int ndot; Dot dot[8];
    int wide, mirror;
    s8 phead;                       /* tête du joueur */
    u8 tree[8];                     /* sapins du secret : 0 caché, 1 bleu (à faire), 2 vert (fait) */
} View;
static View V[2]; static volatile int vcur;
static float hang, mang; static int hvalid, mvalid;   /* cap du déplacement, cap de la carte (radians) */
static float histx[16], histz[16]; static int hn;

/* empreinte de la piste en RAM : origines des segments et 1er sommet de leur sol. Le jeu retourne la piste après
 * l'avoir chargée quand elle est en miroir (Mirror : x opposés, 0x8005742E) : le cache est alors refait. */
static u32 track_sig(u32 segs) {
    int n = (int)r32(segs - 4); if (n < 2 || n > MAXSEG) return 0;
    u32 h = 2166136261u;
    for (int k = 0; k < n; k++) {
        u32 s = segs + 56u * (u32)k, t = r32(s + 32), o = ptr_ok(t) ? r32(t + 8) : 0, v = ptr_ok(o) ? r32(o) : 0;
        h = (h ^ r32(s)) * 16777619u; h = (h ^ r32(s + 8)) * 16777619u;
        if (ptr_ok(v)) h = (h ^ r32(v)) * 16777619u;
    }
    return h;
}

static s8 cpu_head(int slot, int gr, int phead) {
    if (slot == phead && slot != gr) return (s8)gr;      /* le rider de l'ordinateur qui a la tête du joueur prend sa place */
    if (slot == gr) return (s8)phead;
    return (s8)slot;
}

/* couleur d'un concurrent du Boarder Cross sur la barre S ... F du jeu (SBC2 : 8 x { r, v, b, - }, sbc2_d.c) */
static u32 slot_rgb(int slot) { u32 a = 0x8008DD88u + 4u * (u32)(slot & 7); return (u32)r8(a) << 16 | (u32)r8(a + 1) << 8 | r8(a + 2); }

/* (x, z) est-il sur un triangle du sol du segment seg ou d'un segment voisin ? (essais : GPS_TRACE) */
static int ground_in(int k, float x, float z) {
    const Seg *g = &T.s[k]; float lx = x - (float)g->ox, lz = z - (float)g->oz;
    for (int t = 0; t < g->ntri + g->nxt; t++) {
        const Tri *q = &T.tri[TRI_AT(g, t)]; if (!q->in) continue;
        float X[3] = { q->x0, q->x1, q->x2 }, Z[3] = { q->z0, q->z1, q->z2 }; int pos = 0, neg = 0;
        for (int i = 0; i < 3; i++) {
            int m = (i + 1) % 3; float c = (X[m] - X[i]) * (lz - Z[i]) - (Z[m] - Z[i]) * (lx - X[i]);
            if (c > 0) pos++; else if (c < 0) neg++;
        }
        if (!pos || !neg) return 1;
    }
    return 0;
}
static int ground_at(int seg, float x, float z) {
    if (ground_in(seg, x, z)) return 1;
    const Seg *g = &T.s[seg];
    for (int i = 0; i < 3; i++) if (g->nb[i] >= 0 && ground_in(g->nb[i], x, z)) return 1;
    for (int i = 0; i < g->nfw; i++) if (ground_in(g->fw[i], x, z)) return 1;
    for (int i = 0; i < g->nbw; i++) if (ground_in(g->bw[i], x, z)) return 1;
    return 0;
}

extern int gps_pilote;           /* --gps-pilote (essais) : la position est suivie même GPS caché */
static int gps_large;
void gps_tick(int ovl, int wide) {
    gps_large = wide;
    View *v = &V[vcur ^ 1];
    v->on = 0;
    if ((!cfg.gps && !gps_pilote) || cb2_version != CB2_EUROPE || (ovl != 1 && ovl != 2)) { V[vcur].on = 0; hvalid = mvalid = 0; hn = 0; return; }
    const GpsOvl *o = &OVL[ovl];
    u32 segs = r32(o->segs), r0 = r32(o->riders);
    if (!ptr_ok(segs) || !ptr_ok(r0)) { V[vcur].on = 0; return; }
    if (!ptr_ok(r32(segs + 32))) { V[vcur].on = 0; return; }    /* sol pas encore relogé (chargement de la piste) */
    /* Boarder Cross : plus de GPS une fois le joueur arrivé (fiche +102 = ordre d'arrivée, < 0 tant qu'il court) ; il
     * restait sur le tableau des résultats (le propriétaire, le 2026-12-09 : « toujours le gps dans le menu ? ») */
    if (ovl == 1 && !gps_pilote) {
        u32 me = r32(r0 + R_FICHE);
        if (me >= SBC2_FICHES && me < SBC2_FICHES + 8 * FICHE_SIZE && s16r(me + 102) >= 0) { V[vcur].on = 0; hvalid = mvalid = 0; hn = 0; return; }
    }
    u32 sig = track_sig(segs);
    if (!T.ok || T.segs != segs || T.ovl != ovl || T.track != s16r(G_TRACK) || T.n != (int)r32(segs - 4) || T.sig != sig) {
        LOCK_W(); build(ovl, segs); T.sig = sig; UNLOCK_W();
        hvalid = mvalid = 0; hn = 0;
        if (!T.ok) { V[vcur].on = 0; return; }
    }
    int seg = s16r(r0 + 60);
    if (seg < 0 || seg >= T.n) { V[vcur].on = 0; return; }
    float px = (float)s32r(r0 + 44), pz = (float)s32r(r0 + 52);
    /* cap : direction du déplacement (sur les dernières positions), lissée ; au départ : la piste */
    if (!hn || px != histx[(hn - 1) & 15] || pz != histz[(hn - 1) & 15]) { histx[hn & 15] = px; histz[hn & 15] = pz; hn++; }
    float tx = 0, tz = 0; int have = 0;
    if (hn > 1) {
        int back = hn > 8 ? 8 : hn - 1;
        float dx = px - histx[(hn - 1 - back) & 15], dz = pz - histz[(hn - 1 - back) & 15];
        if (dx * dx + dz * dz > 300.f * 300.f) { tx = dx; tz = dz; have = 1; }
        if (dx * dx + dz * dz > 40000.f * 40000.f) { hn = 0; hvalid = mvalid = 0; have = 0; }   /* téléporté (nouvelle descente) */
    }
    if (!have && !hvalid) {                         /* à l'arrêt : sens de la piste */
        const Seg *g = &T.s[seg]; int nx = g->nfw ? g->fw[0] : -1;
        if (nx >= 0) { tx = T.s[nx].cx - g->cx; tz = T.s[nx].cz - g->cz; have = 1; }
    }
    if (have) {
        float a = atan2f(tx, -tz);
        if (!hvalid) { hang = a; hvalid = 1; }
        else { float d = a - hang; while (d > 3.14159265f) d -= 6.2831853f; while (d < -3.14159265f) d += 6.2831853f; hang += d * 0.3f; }
    }
    /* carte : le haut = devant, c'est-à-dire vers un point de la piste à ~9000 unités (centres des segments suivants,
     * par le chemin des riders de l'ordinateur ou le raccourci où l'on est) ; lissé, la carte tourne doucement */
    {
        int k = seg; float tx2 = 0, tz2 = 0; int ok = 0;
        for (int d = 0; d < 12; d++) {
            const Seg *g = &T.s[k]; int nx = -1;
            for (int i = 0; i < g->nfw; i++) { int b = g->fw[i]; if (nx < 0 || (T.s[seg].cut ? T.s[b].cut && !T.s[nx].cut : T.s[b].cpu && !T.s[nx].cpu)) nx = b; }
            if (nx < 0) break;
            k = nx; tx2 = T.s[k].cx - px; tz2 = T.s[k].cz - pz; ok = 1;
            if (tx2 * tx2 + tz2 * tz2 > 9000.f * 9000.f) break;
        }
        if (ok && tx2 * tx2 + tz2 * tz2 > 1500.f * 1500.f) {
            float a = atan2f(tx2, -tz2);
            if (!mvalid) { mang = a; mvalid = 1; }
            else { float d = a - mang; while (d > 3.14159265f) d -= 6.2831853f; while (d < -3.14159265f) d += 6.2831853f; mang += d * 0.06f; }
        } else if (!mvalid && hvalid) { mang = hang; mvalid = 1; }
    }
    if (!mvalid) { V[vcur].on = 0; return; }
    v->px = px; v->pz = pz; v->head = mang; v->motion = hvalid ? hang : mang; v->seg = seg; v->wide = wide;
    /* segments à dessiner : vers l'avant (toutes les branches) jusqu'à AHEAD, vers l'arrière jusqu'à BEHIND */
    enum { AHEAD = 100000, BEHIND = 16000 };
    static float dd[MAXSEG]; static u8 seen[MAXSEG]; int q[MAXSEG], nq = 0;
    memset(seen, 0, (size_t)T.n);
    v->nvis = 0;
    /* la route s'arrête où elle sort du cadre (milieu du segment hors du cadre, marge comprise) : un virage en épingle
     * qui ressort puis revient dans le cadre ne fait pas de morceau détaché. Cadre : ~47 000 devant, ~12 000 derrière,
     * ~36 000 de côté (16:9 compris) ; voir gps_post. */
    float fsx = sinf(mang), fsz = -cosf(mang);
    #define IN_FRAME(k) (fabsf((T.s[k].cx - px) * fsz - (T.s[k].cz - pz) * fsx) < 40000.f && \
                         ((T.s[k].cx - px) * fsx + (T.s[k].cz - pz) * fsz) < 50000.f && \
                         ((T.s[k].cx - px) * fsx + (T.s[k].cz - pz) * fsz) > -15000.f)
    q[nq++] = seg; seen[seg] = 1; dd[seg] = 0;
    for (int qi = 0; qi < nq; qi++) {
        int a = q[qi]; v->vis[v->nvis++] = (s16)a;
        if (a != seg && !IN_FRAME(a)) continue;
        for (int i = 0; i < T.s[a].nfw; i++) {
            int b = T.s[a].fw[i]; if (seen[b]) continue;
            float d = dd[a] + fdist(T.s[a].cx, T.s[a].cz, T.s[b].cx, T.s[b].cz);
            if (d > AHEAD) continue;
            seen[b] = 1; dd[b] = d; q[nq++] = b;
        }
    }
    nq = 0; q[nq++] = seg;
    for (int qi = 0; qi < nq; qi++) {
        int a = q[qi];
        if (a != seg && !IN_FRAME(a)) continue;
        for (int i = 0; i < T.s[a].nbw; i++) {
            int b = T.s[a].bw[i]; if (seen[b]) continue;
            float d = (a == seg ? 0 : dd[a]) + fdist(T.s[a].cx, T.s[a].cz, T.s[b].cx, T.s[b].cz);
            if (d > BEHIND) continue;
            seen[b] = 1; dd[b] = d; q[nq++] = b; v->vis[v->nvis++] = (s16)b;
        }
    }
    /* têtes (comme le radar du Remix, remix/radar.py rhid) : bande BOARDER YAGGI JIN CINDY IRIN JICCHI NICK KELLY BOSS
     * GRAY SNOWMAN ; joueur : g_rider (0..3, puis Boss Gray Snowman = 4..6 -> 7..9) ; riders de l'ordinateur du Boarder
     * Cross : leur place dans la liste des concurrents (fiche + 3, 0..7 = la bande), le joueur ayant celle de g_rider */
    int gr = s16r(G_RIDER);
    v->phead = (s8)(gr >= 0 && gr < 4 ? gr : gr >= 4 && gr < 7 ? gr + 3 : -1);
    v->mirror = s32r(OVL_MIRROR[ovl]) == -1;
    /* adversaires */
    v->ndot = 0;
    if (ovl == 1) {
        u32 me = r32(r0 + R_FICHE);
        int shown[8] = { 0 };
        for (int i = 1; i < o->nriders; i++) {        /* riders affichés : vraie position */
            u32 r = r32(o->riders + 4 * i); if (!ptr_ok(r)) continue;
            u32 f = r32(r + R_FICHE); if (!ptr_ok(f) || f == me) continue;
            int id = (int)((f - SBC2_FICHES) / FICHE_SIZE); if (id < 0 || id > 7 || shown[id]) continue;
            shown[id] = 1;
            Dot *d = &v->dot[v->ndot++]; d->x = (float)s32r(r + 44); d->z = (float)s32r(r + 52); d->col = r8(f + 3) & 7;
            { int rs = s16r(r + 60); d->seg = (s16)(rs >= 0 && rs < T.n ? rs : -1); }
            d->head = cpu_head(d->col, gr, v->phead); d->rgb = slot_rgb(d->col);
        }
        for (int id = 0; id < 8 && v->ndot < 8; id++) {   /* les autres : entre deux milieux de segment */
            u32 f = SBC2_FICHES + FICHE_SIZE * (u32)id;
            if (shown[id] || f == me) continue;
            int s = s16r(f); if (s < 0 || s >= T.n) continue;
            const Seg *g = &T.s[s]; int nx = -1;
            for (int i = 0; i < g->nfw; i++) if (T.s[g->fw[i]].cpu) { nx = g->fw[i]; break; }
            float t = 0; int per = s16r(f + 96), in = s16r(f + 98);
            if (per > 0 && in > 0) t = (float)in / (float)per; if (t > 1) t = 1;
            Dot *d = &v->dot[v->ndot++];
            if (g->lane && (nx < 0 || T.s[nx].lane)) {     /* sur le chemin des riders de l'ordinateur (dans la piste) */
                d->x = g->lx + (nx >= 0 ? (T.s[nx].lx - g->lx) * t : 0); d->z = g->lz + (nx >= 0 ? (T.s[nx].lz - g->lz) * t : 0);
            } else { d->x = g->cx + (nx >= 0 ? (T.s[nx].cx - g->cx) * t : 0); d->z = g->cz + (nx >= 0 ? (T.s[nx].cz - g->cz) * t : 0); }
            d->seg = (s16)(t > 0.5f && nx >= 0 ? nx : s);
            d->col = r8(f + 3) & 7; d->head = cpu_head(d->col, gr, v->phead); d->rgb = slot_rgb(d->col);
        }
    } else {
        for (int i = 1; i < o->nriders; i++) {
            u32 r = r32(o->riders + 4 * i); if (!ptr_ok(r) || r == r0) continue;
            float x = (float)s32r(r + 44), z = (float)s32r(r + 52); int s = s16r(r + 60);
            if (s < 0 || s >= T.n || (fabsf(x - px) < 50 && fabsf(z - pz) < 50)) continue;   /* Free Style : copie du joueur */
            Dot *d = &v->dot[v->ndot++]; d->x = x; d->z = z; d->col = (u8)i; d->head = -1; d->rgb = 0x4C8CFF; d->seg = (s16)s;
        }
    }
    /* adversaires : seulement sur la route dessinée (ou tout près du joueur, en l'air ou tombés) ; une tête sur un bout
     * de piste que la route n'atteint pas dans le cadre (après une épingle) flotterait dans le vide */
    static int t_npr, t_onr, t_hid; t_npr = t_onr = t_hid = 0;
    {
        int nd = 0;
        for (int d = 0; d < v->ndot; d++) {
            float ex = v->dot[d].x - px, ez = v->dot[d].z - pz, e2 = ex * ex + ez * ez; int on = 0;
            for (int i = 0; i < v->nvis && !on; i++) on = ground_in(v->vis[i], v->dot[d].x, v->dot[d].z);
            if (e2 < 15000.f * 15000.f) { t_npr++; t_onr += on; }
            if (!on && e2 > 4000.f * 4000.f) { t_hid++; continue; }
            v->dot[nd++] = v->dot[d];
        }
        v->ndot = nd;
    }
    /* sapins du secret : à faire (bleus) ou passés dans cette descente / secret débloqué (verts), comme les sapins du
     * Remix ; mode SECRET TREES du Remix : toujours bleus, ou rien (NORMAL) */
    {
        int mode = sapins_gps_mode();
        u32 sl = r0 + (ovl == 1 ? 2122u : 2114u);   /* rider : bords 55 passés (s16[5]) puis leur nombre (R_SEEN + 26) */
        int ns = s16r(sl + 10); if (ns < 0 || ns > 5) ns = 0;
        int done = sapins_secret_ok();
        for (int t = 0; t < T.ntree; t++) {
            int crossed = 0; for (int i = 0; i < ns; i++) crossed |= r16(sl + 2u * (u32)i) == T.tree[t].face;
            v->tree[t] = (u8)(mode == 2 ? 0 : mode == 1 ? 1 : done || crossed ? 2 : 1);
            static u8 was[8];
            if (crossed && !(was[t] & 1)) journal("GPS : sapin %d passé (%d sur 5 dans cette descente)", t, ns);
            was[t] = (u8)crossed;
        }
    }
    #undef IN_FRAME
    v->on = 1;
    vcur ^= 1;
    {   /* essais : GPS_TRACE=fichier, une ligne par VBlank (image, segment, position, cap) */
        static FILE *tf; static int topen; const char *tp;
        if (!topen) { topen = 1; tp = getenv("GPS_TRACE"); if (tp) tf = fopen(tp, "w"); }
        if (tf) {
            /* sol sous le joueur, et largeur de sol à sa droite / à sa gauche (selon son déplacement), pour vérifier la
             * carte contre l'image : « droite 800 » = le bord droit de la piste à 800 unités */
            float cr = cosf(hang), sr = sinf(hang), rx = -cr, rz = -sr; int dr = 0, dg = 0;
            while (dr < 20000 && ground_at(seg, px + rx * (float)(dr + 100), pz + rz * (float)(dr + 100))) dr += 100;
            while (dg < 20000 && ground_at(seg, px - rx * (float)(dg + 100), pz - rz * (float)(dg + 100))) dg += 100;
            fprintf(tf, "%u seg %d x %.0f z %.0f cap %.3f carte %.3f cut %d sol %d droite %d gauche %d rider %d tete %d adv %d %d proches %d surruban %d cachees %d\n",
                    P->frames, seg, px, pz, hang, mang, T.s[seg].cut, ground_at(seg, px, pz), dr, dg, s16r(G_RIDER), v->phead,
                    v->ndot > 0 ? v->dot[0].head : -9, v->ndot > 1 ? v->dot[1].head : -9, t_npr, t_onr, t_hid);
            fflush(tf);
        }
    }
}

/* ------------------------------------------------------------------ dessin dans l'image affichée */
static inline u32 blend(u32 d, u32 c, float a) {
    if (a <= 0) return d; if (a >= 1) return c;
    int r = (int)((d >> 16 & 255) + ((int)(c >> 16 & 255) - (int)(d >> 16 & 255)) * a);
    int g = (int)((d >> 8 & 255) + ((int)(c >> 8 & 255) - (int)(d >> 8 & 255)) * a);
    int b = (int)((d & 255) + ((int)(c & 255) - (int)(d & 255)) * a);
    return (u32)r << 16 | (u32)g << 8 | (u32)b;
}
/* couverture de la piste : n x n points par pixel (n = 4 jusqu'en x2, 2 au-delà) ; cv : sol, cc : raccourcis */
static u8 *cv, *cc; static float *fa, *fb2; static int covw, covh, covn;
static void raster_tri(float x0, float y0, float x1, float y1, float x2, float y2, int cut) {
    float mnx = fminf(x0, fminf(x1, x2)), mxx = fmaxf(x0, fmaxf(x1, x2)), mny = fminf(y0, fminf(y1, y2)), mxy = fmaxf(y0, fmaxf(y1, y2));
    int i0 = (int)floorf(mnx), i1 = (int)ceilf(mxx), j0 = (int)floorf(mny), j1 = (int)ceilf(mxy);
    if (i0 < 0) i0 = 0; if (j0 < 0) j0 = 0; if (i1 > covw - 1) i1 = covw - 1; if (j1 > covh - 1) j1 = covh - 1;
    if (i0 > i1 || j0 > j1) return;
    float area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
    if (fabsf(area) < 1e-6f) return;
    float sg = area > 0 ? 1.f : -1.f, inv = 1.f / (float)covn; int nn = covn * covn;
    u8 *buf = cut ? cc : cv;
    for (int j = j0; j <= j1; j++)
        for (int i = i0; i <= i1; i++) {
            int cnt = 0;
            for (int sy = 0; sy < covn; sy++) {
                float y = (float)j + ((float)sy + 0.5f) * inv;
                for (int sx = 0; sx < covn; sx++) {
                    float x = (float)i + ((float)sx + 0.5f) * inv;
                    if (((x1 - x0) * (y - y0) - (y1 - y0) * (x - x0)) * sg >= 0 && ((x2 - x1) * (y - y1) - (y2 - y1) * (x - x1)) * sg >= 0
                        && ((x0 - x2) * (y - y2) - (y0 - y2) * (x - x2)) * sg >= 0) cnt++;
                }
            }
            if (cnt) { int k = j * covw + i, t = buf[k] + cnt; buf[k] = (u8)(t > nn ? nn : t); }
        }
}

/* disque anticrénelé (cx, cy), rayons rx, ry ; anneau si r_in > 0 (rayon intérieur, relatif comme rx) */
static void put_disc(u32 *fb, int W, int H, float cx, float cy, float rx, float ry, u32 col, float alpha, int bx0, int by0, int bx1, int by1) {
    int i0 = (int)floorf(cx - rx - 1), i1 = (int)ceilf(cx + rx + 1), j0 = (int)floorf(cy - ry - 1), j1 = (int)ceilf(cy + ry + 1);
    if (i0 < bx0) i0 = bx0; if (j0 < by0) j0 = by0; if (i1 > bx1 - 1) i1 = bx1 - 1; if (j1 > by1 - 1) j1 = by1 - 1;
    if (i1 >= W) i1 = W - 1; if (j1 >= H) j1 = H - 1;
    for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
        float dx = ((float)i + 0.5f - cx) / rx, dy = ((float)j + 0.5f - cy) / ry;
        float d = (sqrtf(dx * dx + dy * dy) - 1.f) * (rx < ry ? rx : ry);
        float a = 0.5f - d; if (a <= 0) continue; if (a > 1) a = 1;
        fb[j * W + i] = blend(fb[j * W + i], col, a * alpha);
    }
}
/* polygone convexe anticrénelé (4 x 4 échantillons) */
static void put_poly(u32 *fb, int W, int H, const float *px, const float *py, int n, u32 col, float alpha, int bx0, int by0, int bx1, int by1) {
    float mnx = 1e9f, mxx = -1e9f, mny = 1e9f, mxy = -1e9f;
    for (int k = 0; k < n; k++) { mnx = fminf(mnx, px[k]); mxx = fmaxf(mxx, px[k]); mny = fminf(mny, py[k]); mxy = fmaxf(mxy, py[k]); }
    int i0 = (int)floorf(mnx), i1 = (int)ceilf(mxx), j0 = (int)floorf(mny), j1 = (int)ceilf(mxy);
    if (i0 < bx0) i0 = bx0; if (j0 < by0) j0 = by0; if (i1 > bx1 - 1) i1 = bx1 - 1; if (j1 > by1 - 1) j1 = by1 - 1;
    if (i1 >= W) i1 = W - 1; if (j1 >= H) j1 = H - 1;
    float area = 0; for (int k = 0; k < n; k++) { int m = (k + 1) % n; area += px[k] * py[m] - px[m] * py[k]; }
    float sg = area > 0 ? 1.f : -1.f;
    for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
        int c = 0;
        for (int s = 0; s < 16; s++) {
            float x = (float)i + ((s & 3) + 0.5f) / 4, y = (float)j + ((s >> 2) + 0.5f) / 4; int in = 1;
            for (int k = 0; k < n && in; k++) { int m = (k + 1) % n; if (((px[m] - px[k]) * (y - py[k]) - (py[m] - py[k]) * (x - px[k])) * sg < 0) in = 0; }
            c += in;
        }
        if (c) fb[j * W + i] = blend(fb[j * W + i], col, alpha * (float)c / 16);
    }
}
/* trait épais anticrénelé de (ax, ay) à (bx, by) */
static void put_line(u32 *fb, int W, int H, float ax, float ay, float bx, float by, float w, u32 col, float alpha, int bx0, int by0, int bx1, int by1) {
    float dx = bx - ax, dy = by - ay, l = sqrtf(dx * dx + dy * dy); if (l < 1e-3f) return;
    float nx = -dy / l * w / 2, ny = dx / l * w / 2;
    float px[4] = { ax + nx, bx + nx, bx - nx, ax - nx }, py[4] = { ay + ny, by + ny, by - ny, ay - ny };
    put_poly(fb, W, H, px, py, 4, col, alpha, bx0, by0, bx1, by1);
}

/* tête d'un rider dans un rond : fond sombre, portrait 64 x 64 du menu (visages.c) réduit (3 x 3 points par pixel),
 * liseré ; sans portrait : rond de couleur. R : rayon (pixels de l'image, en hauteur ; en largeur x xs) */
static void put_head(u32 *fb, int W, int H, float cx, float cy, float R, float xs, int head, u32 fill, u32 ring, float rw,
                     int bx0, int by0, int bx1, int by1) {
    const u16 *pt = visages_portrait(head);
    put_disc(fb, W, H, cx, cy, R * xs, R, ring, 1.f, bx0, by0, bx1, by1);                 /* liseré */
    float ri = R - rw;
    put_disc(fb, W, H, cx, cy, ri * xs, ri, pt ? 0x1A2233 : fill, 1.f, bx0, by0, bx1, by1);
    if (!pt) return;
    int i0 = (int)floorf(cx - ri * xs), i1 = (int)ceilf(cx + ri * xs), j0 = (int)floorf(cy - ri), j1 = (int)ceilf(cy + ri);
    if (i0 < bx0) i0 = bx0; if (j0 < by0) j0 = by0; if (i1 > bx1 - 1) i1 = bx1 - 1; if (j1 > by1 - 1) j1 = by1 - 1;
    if (i1 >= W) i1 = W - 1; if (j1 >= H) j1 = H - 1;
    const float zoom = 0.84f, oy = -0.04f;          /* le visage remplit le rond (portrait un peu recadré, vers le haut) */
    for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
        int n = 0, in = 0; float r = 0, g = 0, b = 0;
        for (int s = 0; s < 9; s++) {
            float x = ((float)i + ((s % 3) + 0.5f) / 3 - cx) / xs, y = (float)j + ((s / 3) + 0.5f) / 3 - cy;
            if (x * x + y * y > ri * ri) continue;
            in++;
            int tx = (int)((x / (ri * zoom) * 0.5f + 0.5f) * 64), ty = (int)((y / (ri * zoom) * 0.5f + 0.5f + oy) * 64);
            if (tx < 0 || ty < 0 || tx > 63 || ty > 63) continue;
            u16 c = pt[ty * 64 + tx]; if (!c) continue;
            r += (float)((c & 31) << 3); g += (float)((c >> 5 & 31) << 3); b += (float)((c >> 10 & 31) << 3); n++;
        }
        if (!n) continue;
        u32 col = (u32)(r / n) << 16 | (u32)(g / n) << 8 | (u32)(b / n);
        fb[j * W + i] = blend(fb[j * W + i], col, (float)n / 9.f * (in ? 1.f : 0.f));
    }
}

extern int gpu_sans_hud;
/* fb : image affichée (W x H), S : échelle de la résolution interne */
void gps_post(u32 *fb, int W, int H, int S) {
    if (!cfg.gps || gpu_sans_hud || S < 1) return;
    View *v = &V[vcur];
    if (!v->on) return;
    LOCK_R();
    if (!T.ok) { UNLOCK_R(); return; }
    float u = (float)S;                              /* pixels de l'image par pixel d'origine */
    float xs = v->wide ? 0.75f : 1.f;                /* course 16:9 : image compressée en largeur */
    /* cadre (coordonnées d'origine, 4:3) : à gauche, sous TIME / SECT1-3 et TOTAL TRICK, au-dessus de la place */
    float fx0 = 6, fy0 = 99, fw = 78, fh = 84;
    int bx0 = (int)(fx0 * u * xs), by0 = (int)(fy0 * u), bx1 = (int)((fx0 + fw) * u * xs), by1 = (int)((fy0 + fh) * u);
    if (bx1 > W) bx1 = W; if (by1 > H) by1 = H;
    int pw = bx1 - bx0, ph = by1 - by0; if (pw < 8 || ph < 8) { UNLOCK_R(); return; }
    /* fond : sombre, coins arrondis, liseré clair fin */
    float rad = 6 * u, bw = u < 2 ? 1.f : 0.75f * u;
    for (int j = by0; j < by1; j++) for (int i = bx0; i < bx1; i++) {
        float x = ((float)i + 0.5f - (float)bx0) / xs, y = (float)j + 0.5f - (float)by0, ww = (float)pw / xs, hh = (float)ph;
        float qx = fmaxf(fmaxf(rad - x, x - (ww - rad)), 0), qy = fmaxf(fmaxf(rad - y, y - (hh - rad)), 0);
        float d = sqrtf(qx * qx + qy * qy) - rad;      /* distance au bord (négative dedans) */
        float a = 0.5f - d; if (a <= 0) continue; if (a > 1) a = 1;
        float e = -d - bw; float in = e <= -0.5f ? 0 : e >= 0.5f ? 1 : e + 0.5f;   /* 0 : liseré, 1 : dedans */
        u32 *p = &fb[j * W + i];
        *p = blend(*p, 0x0B111C, a * 0.72f);
        if (in < 1) *p = blend(*p, 0xC8D4EA, a * (1 - in) * 0.85f);
    }
    /* carte : joueur aux 4/5 de la hauteur, au milieu ; le haut = la suite du parcours (le propriétaire, le 2026-12-09 :
     * « dézoomer un peu, on ne voit pas assez vers l'avant » : 700 au lieu de 500, joueur à 0,80 au lieu de 0,74) */
    float cx = (float)bx0 + (float)pw / 2, cy = (float)by0 + (float)ph * 0.80f;
    float upm = 700.f / u;                          /* unités du jeu par pixel de l'image (8 à 9 s de course devant) */
    float ch = cosf(v->head), sh = sinf(v->head);
    /* vu de dessus (y du jeu vers le bas) : x à droite, z vers le haut ; avant f = (sin h, -cos h), droite r = (-cos h, -sin h) */
#define MAPX(wx, wz) (cx - (((wx) - v->px) * ch + ((wz) - v->pz) * sh) / upm * xs)
#define MAPY(wx, wz) (cy - (((wx) - v->px) * sh - ((wz) - v->pz) * ch) / upm)
    int n = S <= 2 ? 4 : 2;
    if (covw != pw || covh != ph) {
        free(cv); free(cc); free(fa); free(fb2);
        cv = calloc((size_t)pw * ph, 1); cc = calloc((size_t)pw * ph, 1); fa = malloc(sizeof(float) * pw * ph); fb2 = malloc(sizeof(float) * pw * ph);
        covw = cv && cc && fa && fb2 ? pw : 0; covh = covw ? ph : 0;
    }
    if (!covw) { UNLOCK_R(); return; }
    covn = n;
    memset(cv, 0, (size_t)pw * ph); memset(cc, 0, (size_t)pw * ph);
    for (int k = 0; k < v->nvis; k++) {
        const Seg *g = &T.s[v->vis[k]];
        for (int t = 0; t < g->ntri + g->nxt; t++) {
            const Tri *tr = &T.tri[TRI_AT(g, t)]; if (!tr->in) continue;
            float ax = (float)g->ox + tr->x0, az = (float)g->oz + tr->z0, bx = (float)g->ox + tr->x1, bz = (float)g->oz + tr->z1;
            float qx = (float)g->ox + tr->x2, qz = (float)g->oz + tr->z2;
            raster_tri(MAPX(ax, az) - bx0, MAPY(ax, az) - by0, MAPX(bx, bz) - bx0, MAPY(bx, bz) - by0, MAPX(qx, qz) - bx0, MAPY(qx, qz) - by0, g->cut);
        }
    }
    /* piste : remplissage clair net, contour sombre (couverture élargie de ~1,3 pixel d'origine) ; raccourcis en
     * orange ; fondu en haut du cadre et dans les coins (hors du cadre arrondi) */
    float nn = (float)(n * n);
    for (int k = 0; k < pw * ph; k++) { float c = (float)(cv[k] + cc[k]) / nn; fa[k] = c > 1 ? 1 : c; }
    int rr = (int)(1.3f * u + 0.5f); if (rr < 1) rr = 1;
    for (int j = 0; j < ph; j++) for (int i = 0; i < pw; i++) {          /* élargi en largeur (rayon rr * xs) */
        int r2 = (int)((float)rr * xs + 0.5f); if (r2 < 1) r2 = 1;
        float m = 0; for (int d = -r2; d <= r2; d++) { int x = i + d; if (x >= 0 && x < pw && fa[j * pw + x] > m) m = fa[j * pw + x]; }
        fb2[j * pw + i] = m;
    }
    for (int j = 0; j < ph; j++) for (int i = 0; i < pw; i++) {
        float m = 0; for (int d = -rr; d <= rr; d++) { int y = j + d; if (y >= 0 && y < ph && fb2[y * pw + i] > m) m = fb2[y * pw + i]; }
        float f = fa[j * pw + i];
        if (m <= 0) continue;
        float fade = (float)j / ((float)ph * 0.20f); if (fade > 1) fade = 1;
        float ins = 1.f;                                  /* reste dans le cadre arrondi, en retrait du liseré */
        { float x = ((float)i + 0.5f) / xs, y = (float)j + 0.5f, ww = (float)pw / xs, hh = (float)ph, rd2 = rad - 1.5f * u;
          float qx = fmaxf(fmaxf(rad - x, x - (ww - rad)), 0), qy = fmaxf(fmaxf(rad - y, y - (hh - rad)), 0);
          float d = sqrtf(qx * qx + qy * qy) - rad + 1.5f * u; (void)rd2; ins = 0.5f - d; if (ins <= 0) continue; if (ins > 1) ins = 1; }
        u32 *p = &fb[(by0 + j) * W + bx0 + i];
        *p = blend(*p, 0x0E1420, m * 0.92f * fade * ins);
        if (f > 0) {
            int k = j * pw + i; u32 col = cc[k] > cv[k] ? 0xFF9824 : 0xF2F5FA;
            *p = blend(*p, col, f * 0.96f * fade * ins);
        }
    }
    /* rails : traits orange foncé */
    for (int r = 0; r < T.nrail; r++)
        for (int p = 0; p + 1 < T.rail[r].n; p++) {
            float ax = MAPX(T.rail[r].x[p], T.rail[r].z[p]), ay = MAPY(T.rail[r].x[p], T.rail[r].z[p]);
            float bx = MAPX(T.rail[r].x[p + 1], T.rail[r].z[p + 1]), by = MAPY(T.rail[r].x[p + 1], T.rail[r].z[p + 1]);
            put_line(fb, W, H, ax, ay, bx, by, 1.4f * u, 0xC24000, 0.95f, bx0, by0 + (int)(ph * 0.1f), bx1, by1);
        }
    /* icônes des raccourcis (saut : tremplin ; tuyau : anneau) */
    for (int c = 0; c < T.icons; c++) {
        float x = MAPX(T.icon[c].x, T.icon[c].z), y = MAPY(T.icon[c].x, T.icon[c].z), s = 4.5f * u;
        if (x < bx0 + s * xs || x > bx1 - s * xs || y < by0 + s + ph * 0.1f || y > by1 - s) continue;
        put_disc(fb, W, H, x, y, s * xs, s, 0x0E1420, 0.95f, bx0, by0, bx1, by1);
        put_disc(fb, W, H, x, y, (s - 1.f * u) * xs, s - 1.f * u, 0xFF9824, 1.f, bx0, by0, bx1, by1);
        if (T.icon[c].kind == 1) {
            put_disc(fb, W, H, x, y, (s - 2.1f * u) * xs, s - 2.1f * u, 0x0E1420, 1.f, bx0, by0, bx1, by1);
            put_disc(fb, W, H, x, y, (s - 3.0f * u) * xs, s - 3.0f * u, 0xFF9824, 1.f, bx0, by0, bx1, by1);
        } else {
            float tx[3] = { x - 2.2f * u * xs, x + 2.2f * u * xs, x + 2.2f * u * xs }, ty[3] = { y + 1.7f * u, y + 1.7f * u, y - 1.9f * u };
            put_poly(fb, W, H, tx, ty, 3, 0x0E1420, 1.f, bx0, by0, bx1, by1);
        }
    }
    /* sapins du secret : un sapin bleu (à faire) ou vert fluo (fait), cerné de sombre */
    for (int t = 0; t < T.ntree; t++) {
        if (!v->tree[t]) continue;
        float x = MAPX(T.tree[t].x, T.tree[t].z), y = MAPY(T.tree[t].x, T.tree[t].z), s = 5.62f * u;
        if (x < bx0 + s * xs || x > bx1 - s * xs || y < by0 + s + ph * 0.1f || y > by1 - s) continue;
        u32 col = v->tree[t] == 2 ? 0x30FF14 : 0x3050FF;
        float o = 1.38f * u;
        float ox[3] = { x, x + (4.5f * u + o) * xs, x - (4.5f * u + o) * xs }, oy[3] = { y - 6.25f * u - o, y + 3.25f * u + o * 0.6f, y + 3.25f * u + o * 0.6f };
        put_poly(fb, W, H, ox, oy, 3, 0x0E1420, 0.95f, bx0, by0, bx1, by1);
        float rx[4] = { x - (1.25f * u + o) * xs, x + (1.25f * u + o) * xs, x + (1.25f * u + o) * xs, x - (1.25f * u + o) * xs }, ry[4] = { y + 2.5f * u, y + 2.5f * u, y + 5.75f * u + o, y + 5.75f * u + o };
        put_poly(fb, W, H, rx, ry, 4, 0x0E1420, 0.95f, bx0, by0, bx1, by1);
        float px[3] = { x, x + 4.5f * u * xs, x - 4.5f * u * xs }, py[3] = { y - 6.25f * u, y + 3.25f * u, y + 3.25f * u };
        put_poly(fb, W, H, px, py, 3, col, 1.f, bx0, by0, bx1, by1);
        float qx[4] = { x - 1.25f * u * xs, x + 1.25f * u * xs, x + 1.25f * u * xs, x - 1.25f * u * xs }, qy[4] = { y + 3.25f * u, y + 3.25f * u, y + 5.75f * u, y + 5.75f * u };
        put_poly(fb, W, H, qx, qy, 4, 0x8A5A2E, 1.f, bx0, by0, bx1, by1);
    }
    /* adversaires : leur tête (Boarder Cross), sinon un rond de couleur */
    for (int d = 0; d < v->ndot; d++) {
        float x = MAPX(v->dot[d].x, v->dot[d].z), y = MAPY(v->dot[d].x, v->dot[d].z), R = 6.f * u, m = R + 2.f * u;
        if (x < bx0 + m * xs || x > bx1 - m * xs || y < by0 + m + ph * 0.08f || y > by1 - m) continue;   /* entière dans le cadre */
        put_head(fb, W, H, x, y, R, xs, v->dot[d].head, v->dot[d].rgb, 0x0E1420, 1.0f * u, bx0, by0, bx1, by1);
    }
    /* joueur : sa tête dans un rond jaune, une pointe dans le sens où il va (écart avec le haut de la carte) */
    {
        float R = 7.5f * u, rel = v->motion - v->head, dxr = -sinf(rel), dyr = -cosf(rel);   /* vers l'écran : x = -sin, y = -cos */
        float tip = R + 4.2f * u, base = R - 1.0f * u, hw = 3.6f * u, nxr = -dyr, nyr = dxr;
        float ox[3] = { cx + dxr * (tip + 1.1f * u) * xs, cx + (dxr * base + nxr * (hw + 1.2f * u)) * xs, cx + (dxr * base - nxr * (hw + 1.2f * u)) * xs };
        float oy[3] = { cy + dyr * (tip + 1.1f * u), cy + dyr * base + nyr * (hw + 1.2f * u), cy + dyr * base - nyr * (hw + 1.2f * u) };
        put_poly(fb, W, H, ox, oy, 3, 0x0E1420, 0.95f, bx0, by0, bx1, by1);
        float px[3] = { cx + dxr * tip * xs, cx + (dxr * base + nxr * hw) * xs, cx + (dxr * base - nxr * hw) * xs };
        float py[3] = { cy + dyr * tip, cy + dyr * base + nyr * hw, cy + dyr * base - nyr * hw };
        put_poly(fb, W, H, px, py, 3, 0xFFD23A, 1.f, bx0, by0, bx1, by1);
        put_disc(fb, W, H, cx, cy, (R + 1.0f * u) * xs, R + 1.0f * u, 0x0E1420, 0.95f, bx0, by0, bx1, by1);
        put_head(fb, W, H, cx, cy, R, xs, v->phead, 0xFFD23A, 0xFFD23A, 1.5f * u, bx0, by0, bx1, by1);
    }
#undef MAPX
#undef MAPY
    UNLOCK_R();
}

/* ------------------------------------------------------------------ essais : conduite automatique (--gps-pilote N)
 * Pour les captures du GPS (et vérifier qu'un raccourci se prend vraiment) : à chaque VBlank, Gauche ou Droite vers le
 * milieu du sol d'un segment 2 plus loin sur la piste (N = 1 : chemin des riders de l'ordinateur, 2 : raccourcis).
 * Seulement des boutons de manette, comme --press ; jamais en jeu normal. */
int gps_pilote;
static int pil_target(int seg, int depth) {
    for (int d = 0; d < depth; d++) {
        const Seg *g = &T.s[seg]; int nx = -1;
        for (int i = 0; i < g->nfw; i++) {
            int b = g->fw[i];
            if (nx < 0) nx = b;
            if (gps_pilote == 2 ? T.s[b].cut && !T.s[nx].cut : T.s[b].cpu && !T.s[nx].cpu) nx = b;
        }
        if (nx < 0) break;
        seg = nx;
    }
    return seg;
}
u16 gps_pilote_pad(void) {
    View *v = &V[vcur];
    if (!gps_pilote || !v->on || !T.ok || !hvalid) return 0;
    int t = pil_target(v->seg, 2);
    float dx = T.s[t].cx - v->px, dz = T.s[t].cz - v->pz;
    float ch = cosf(v->motion), sh = sinf(v->motion);
    float right = -dx * ch - dz * sh, ahead = dx * sh - dz * ch;
    float a = atan2f(right, ahead);
    if (a > 0.08f) return 1 << 5;                  /* droite */
    if (a < -0.08f) return 1 << 7;                 /* gauche */
    return 0;
}
