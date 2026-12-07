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
 * Dessin : par-dessus l'image affichée (après neige, éclairage, sensation de vitesse), dans un cadre semi-transparent
 * à gauche sous les temps SECT : la piste à venir (quelques secondes), le haut tourné vers la suite du parcours
 * (point de la piste ~9000 unités plus loin, lissé), le joueur en flèche tournée selon sa direction, les adversaires
 * en points de couleur. Image 16:9 de course (compressée en largeur, étirée par la fenêtre) : dessin compressé
 * d'autant. Réglage : onglet JEU du menu F1 (« GPS du parcours », activé par
 * défaut, gps_parcours= dans cb2native.ini), touche F4. Adresses européennes seulement (comme la jauge des figures). */
#include "psx.h"
#include "menu.h"
#include "journal.h"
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
#define FILE_TABLE   0x800583E8u                  /* table des fichiers de l'exe (8 octets : MSF BCD, taille) */
#define NPC_FILE0    301                          /* DATA/CHR/AI/AS3.NPC (piste 0) … AS5.NPC (piste 9) */


/* ------------------------------------------------------------------ piste en cache (refaite à chaque nouvelle piste) */
#define MAXSEG 512
typedef struct { s16 x0, z0, x1, z1, x2, z2; } Tri;     /* relatif à l'origine du segment, vu de dessus */
typedef struct {
    s32 ox, oz;                     /* origine */
    float cx, cz;                   /* milieu du sol (centre de la boîte des triangles) */
    s16 nb[3];
    int tri0, ntri;                 /* triangles du sol */
    u8 cpu, cut;                    /* passage des riders de l'ordinateur ; 1 : raccourci */
    s16 fw[6]; u8 nfw;              /* suivants (sens de la course) */
    s16 bw[6]; u8 nbw;              /* précédents */
    float dfe;                      /* distance jusqu'à l'arrivée (plus court chemin) */
} Seg;
static struct {
    int ok, ovl, track, n;
    u32 segs;
    Seg s[MAXSEG];
    Tri *tri; int ntri, cap;
    struct { int n; float x[64], z[64]; s16 seg0, seg1; } rail[2]; int nrail;
    int icons; struct { float x, z; u8 kind; } icon[16];   /* kind 0 : saut, 1 : tuyau */
} T;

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
    Tri *t = &T.tri[T.ntri++]; t->x0 = a; t->z0 = b; t->x1 = c; t->z1 = d; t->x2 = e; t->z2 = f;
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
static int npc_read(int track, int n) {
    free(npc_next); npc_next = 0;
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
    T.ok = 1;
}

/* ------------------------------------------------------------------ état de l'image (relevé à chaque VBlank) */
typedef struct { float x, z; u8 col; } Dot;
typedef struct {
    int on;
    float px, pz, head, motion;     /* joueur : position, cap de la carte, cap du déplacement (radians ; 0 : vers -z) */
    int seg;
    int nvis; s16 vis[MAXSEG];      /* segments à dessiner */
    int ndot; Dot dot[8];
    int wide;
} View;
static View V[2]; static volatile int vcur;
static float hang, mang; static int hvalid, mvalid;   /* cap du déplacement, cap de la carte (radians) */
static float histx[16], histz[16]; static int hn;

static int gps_large;
void gps_tick(int ovl, int wide) {
    gps_large = wide;
    View *v = &V[vcur ^ 1];
    v->on = 0;
    if (!cfg.gps || cb2_version != CB2_EUROPE || (ovl != 1 && ovl != 2)) { V[vcur].on = 0; hvalid = mvalid = 0; hn = 0; return; }
    const GpsOvl *o = &OVL[ovl];
    u32 segs = r32(o->segs), r0 = r32(o->riders);
    if (!ptr_ok(segs) || !ptr_ok(r0)) { V[vcur].on = 0; return; }
    if (!ptr_ok(r32(segs + 32))) { V[vcur].on = 0; return; }    /* sol pas encore relogé (chargement de la piste) */
    if (!T.ok || T.segs != segs || T.ovl != ovl || T.track != s16r(G_TRACK) || T.n != (int)r32(segs - 4)) {
        LOCK_W(); build(ovl, segs); UNLOCK_W();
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
    enum { AHEAD = 70000, BEHIND = 16000 };
    static float dd[MAXSEG]; static u8 seen[MAXSEG]; int q[MAXSEG], nq = 0;
    memset(seen, 0, (size_t)T.n);
    v->nvis = 0;
    q[nq++] = seg; seen[seg] = 1; dd[seg] = 0;
    for (int qi = 0; qi < nq; qi++) {
        int a = q[qi]; v->vis[v->nvis++] = (s16)a;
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
        for (int i = 0; i < T.s[a].nbw; i++) {
            int b = T.s[a].bw[i]; if (seen[b]) continue;
            float d = (a == seg ? 0 : dd[a]) + fdist(T.s[a].cx, T.s[a].cz, T.s[b].cx, T.s[b].cz);
            if (d > BEHIND) continue;
            seen[b] = 1; dd[b] = d; q[nq++] = b; v->vis[v->nvis++] = (s16)b;
        }
    }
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
            d->x = g->cx + (nx >= 0 ? (T.s[nx].cx - g->cx) * t : 0); d->z = g->cz + (nx >= 0 ? (T.s[nx].cz - g->cz) * t : 0);
            d->col = r8(f + 3) & 7;
        }
    } else {
        for (int i = 1; i < o->nriders; i++) {
            u32 r = r32(o->riders + 4 * i); if (!ptr_ok(r) || r == r0) continue;
            float x = (float)s32r(r + 44), z = (float)s32r(r + 52); int s = s16r(r + 60);
            if (s < 0 || s >= T.n || (fabsf(x - px) < 50 && fabsf(z - pz) < 50)) continue;   /* Free Style : copie du joueur */
            Dot *d = &v->dot[v->ndot++]; d->x = x; d->z = z; d->col = (u8)i;
        }
    }
    v->on = 1;
    vcur ^= 1;
    {   /* essais : GPS_TRACE=fichier, une ligne par VBlank (image, segment, position, cap) */
        static FILE *tf; static int topen; const char *tp;
        if (!topen) { topen = 1; tp = getenv("GPS_TRACE"); if (tp) tf = fopen(tp, "w"); }
        if (tf) { fprintf(tf, "%u seg %d x %.0f z %.0f cap %.3f cut %d\n", P->frames, seg, px, pz, hang, T.s[seg].cut); fflush(tf); }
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
/* coverage : 2 x 2 points par pixel ; cov[i] : bits 0-3 piste, 4-7 raccourci */
static u8 *cov; static int covw, covh;
static void raster_tri(float x0, float y0, float x1, float y1, float x2, float y2, int cut) {
    /* points d'échantillonnage : (i + 0.25 / 0.75, j + 0.25 / 0.75) */
    float mnx = fminf(x0, fminf(x1, x2)), mxx = fmaxf(x0, fmaxf(x1, x2)), mny = fminf(y0, fminf(y1, y2)), mxy = fmaxf(y0, fmaxf(y1, y2));
    int i0 = (int)floorf(mnx), i1 = (int)ceilf(mxx), j0 = (int)floorf(mny), j1 = (int)ceilf(mxy);
    if (i0 < 0) i0 = 0; if (j0 < 0) j0 = 0; if (i1 > covw - 1) i1 = covw - 1; if (j1 > covh - 1) j1 = covh - 1;
    if (i0 > i1 || j0 > j1) return;
    float area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
    if (fabsf(area) < 1e-6f) return;
    float sg = area > 0 ? 1.f : -1.f;
    for (int j = j0; j <= j1; j++)
        for (int i = i0; i <= i1; i++) {
            u8 bits = 0;
            for (int s = 0; s < 4; s++) {
                float x = (float)i + ((s & 1) ? 0.75f : 0.25f), y = (float)j + ((s & 2) ? 0.75f : 0.25f);
                float e0 = ((x1 - x0) * (y - y0) - (y1 - y0) * (x - x0)) * sg;
                float e1 = ((x2 - x1) * (y - y1) - (y2 - y1) * (x - x1)) * sg;
                float e2 = ((x0 - x2) * (y - y2) - (y0 - y2) * (x - x2)) * sg;
                if (e0 >= 0 && e1 >= 0 && e2 >= 0) bits |= (u8)(1 << s);
            }
            if (bits) cov[j * covw + i] |= cut ? (u8)(bits << 4) : bits;
        }
}
static int popc4(int b) { return (b & 1) + (b >> 1 & 1) + (b >> 2 & 1) + (b >> 3 & 1); }

/* forme pleine anticrénelée : disque (cx, cy, r) */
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
    float fx0 = 6, fy0 = 99, fw = 76, fh = 84;
    int bx0 = (int)(fx0 * u * xs), by0 = (int)(fy0 * u), bx1 = (int)((fx0 + fw) * u * xs), by1 = (int)((fy0 + fh) * u);
    if (bx1 > W) bx1 = W; if (by1 > H) by1 = H;
    int pw = bx1 - bx0, ph = by1 - by0; if (pw < 8 || ph < 8) { UNLOCK_R(); return; }
    /* fond : sombre, semi-transparent, coins arrondis, liseré */
    float rad = 5 * u;
    for (int j = by0; j < by1; j++) for (int i = bx0; i < bx1; i++) {
        float x = ((float)i + 0.5f - (float)bx0) / xs, y = (float)j + 0.5f - (float)by0, ww = (float)pw / xs, hh = (float)ph;
        float qx = fmaxf(fmaxf(rad - x, x - (ww - rad)), 0), qy = fmaxf(fmaxf(rad - y, y - (hh - rad)), 0);
        float d = sqrtf(qx * qx + qy * qy) - rad;      /* distance au bord (négative dedans) */
        float a = 0.5f - d; if (a <= 0) continue; if (a > 1) a = 1;
        float edge = -d < 1.2f * u ? 1 : 0;
        fb[j * W + i] = blend(fb[j * W + i], edge ? 0xB8C4DC : 0x0A0E18, a * (edge ? 0.55f : 0.42f));
    }
    /* carte : joueur en bas au milieu, le haut = devant */
    float cx = (float)bx0 + (float)pw / 2, cy = (float)by0 + (float)ph * 0.80f;
    float upm = 620.f / u;                          /* unités du jeu par pixel de l'image */
    float ch = cosf(v->head), sh = sinf(v->head);
    /* vu de dessus (y du jeu vers le bas) : x à droite, z vers le haut ; avant f = (sin h, -cos h), droite r = (-cos h, -sin h) */
#define MAPX(wx, wz) (cx - (((wx) - v->px) * ch + ((wz) - v->pz) * sh) / upm * xs)
#define MAPY(wx, wz) (cy - (((wx) - v->px) * sh - ((wz) - v->pz) * ch) / upm)
    if (covw != pw || covh != ph) { free(cov); cov = malloc((size_t)pw * ph); covw = cov ? pw : 0; covh = cov ? ph : 0; }
    if (!cov) { UNLOCK_R(); return; }
    memset(cov, 0, (size_t)pw * ph);
    for (int k = 0; k < v->nvis; k++) {
        const Seg *g = &T.s[v->vis[k]];
        for (int t = 0; t < g->ntri; t++) {
            const Tri *tr = &T.tri[g->tri0 + t];
            float ax = (float)g->ox + tr->x0, az = (float)g->oz + tr->z0, bx = (float)g->ox + tr->x1, bz = (float)g->oz + tr->z1;
            float qx = (float)g->ox + tr->x2, qz = (float)g->oz + tr->z2;
            raster_tri(MAPX(ax, az) - bx0, MAPY(ax, az) - by0, MAPX(bx, bz) - bx0, MAPY(bx, bz) - by0, MAPX(qx, qz) - bx0, MAPY(qx, qz) - by0, g->cut);
        }
    }
    /* piste : remplissage clair, bord plus sombre (pixel couvert dont un voisin à e pixels ne l'est pas) ; raccourcis
     * en orange ; fondu en haut du cadre */
    int e = (int)(u * 0.9f); if (e < 1) e = 1;
    for (int j = 0; j < ph; j++) {
        float fade = (float)j / (ph * 0.22f); if (fade > 1) fade = 1;
        for (int i = 0; i < pw; i++) {
            int c = cov[j * covw + i]; if (!c) continue;
            int n1 = popc4(c & 15), n2 = popc4(c >> 4), nn = n1 > n2 ? n1 : n2; if (n1 + n2 > 4) nn = 4; else nn = n1 + n2 > nn ? n1 + n2 : nn;
            int edge = 0;
            static const int DX[4] = { 1, -1, 0, 0 }, DY[4] = { 0, 0, 1, -1 };
            for (int d = 0; d < 4 && !edge; d++) { int x = i + DX[d] * e, y = j + DY[d] * e; if (x < 0 || y < 0 || x >= pw || y >= ph || !cov[y * covw + x]) edge = 1; }
            u32 col = n2 > 0 ? (edge ? 0xB04A00 : 0xFF9A20) : (edge ? 0x46597A : 0xE6EEF8);
            u32 *p = &fb[(by0 + j) * W + bx0 + i];
            *p = blend(*p, col, (edge ? 0.95f : 0.80f) * (float)nn / 4 * fade);
        }
    }
    /* rails : traits orange foncé */
    for (int r = 0; r < T.nrail; r++)
        for (int p = 0; p + 1 < T.rail[r].n; p++) {
            float ax = MAPX(T.rail[r].x[p], T.rail[r].z[p]), ay = MAPY(T.rail[r].x[p], T.rail[r].z[p]);
            float bx = MAPX(T.rail[r].x[p + 1], T.rail[r].z[p + 1]), by = MAPY(T.rail[r].x[p + 1], T.rail[r].z[p + 1]);
            put_line(fb, W, H, ax, ay, bx, by, 1.6f * u, 0xD24800, 0.95f, bx0, by0, bx1, by1);
        }
    /* icônes des raccourcis (saut : petit tremplin et flèche ; tuyau : anneau) */
    for (int c = 0; c < T.icons; c++) {
        float x = MAPX(T.icon[c].x, T.icon[c].z), y = MAPY(T.icon[c].x, T.icon[c].z), s = 4.2f * u;
        if (x < bx0 + s || x > bx1 - s || y < by0 + s || y > by1 - s) continue;
        put_disc(fb, W, H, x, y, s * xs, s, 0x101010, 0.85f, bx0, by0, bx1, by1);
        put_disc(fb, W, H, x, y, (s - 0.8f * u) * xs, s - 0.8f * u, 0xFF9A20, 1.f, bx0, by0, bx1, by1);
        if (T.icon[c].kind == 1) {                   /* tuyau : anneau sombre */
            put_disc(fb, W, H, x, y, (s - 1.9f * u) * xs, s - 1.9f * u, 0x101010, 1.f, bx0, by0, bx1, by1);
            put_disc(fb, W, H, x, y, (s - 2.8f * u) * xs, s - 2.8f * u, 0xFF9A20, 1.f, bx0, by0, bx1, by1);
        } else {                                     /* saut : tremplin (triangle) */
            float tx[3] = { x - 2.3f * u * xs, x + 2.3f * u * xs, x + 2.3f * u * xs }, ty[3] = { y + 1.8f * u, y + 1.8f * u, y - 1.8f * u };
            put_poly(fb, W, H, tx, ty, 3, 0x101010, 1.f, bx0, by0, bx1, by1);
        }
    }
    /* adversaires */
    static const u32 DCOL[8] = { 0xFF4040, 0x40D060, 0x4C8CFF, 0x30E0E0, 0xE050E0, 0xF0E040, 0xFF8CB0, 0xB0FF60 };
    for (int d = 0; d < v->ndot; d++) {
        float x = MAPX(v->dot[d].x, v->dot[d].z), y = MAPY(v->dot[d].x, v->dot[d].z), s = 2.6f * u;
        if (x < bx0 + s || x > bx1 - s || y < by0 + s || y > by1 - s) continue;
        put_disc(fb, W, H, x, y, s * xs, s, 0x000000, 0.9f, bx0, by0, bx1, by1);
        put_disc(fb, W, H, x, y, (s - 0.8f * u) * xs, s - 0.8f * u, DCOL[v->dot[d].col & 7], 1.f, bx0, by0, bx1, by1);
    }
    /* joueur : flèche vers le haut */
    {
        float s = 4.6f * u, o = 0.9f * u, rel = v->motion - v->head, rc = cosf(rel), rs = sinf(rel);
        /* flèche tournée de l'écart entre le déplacement du joueur et la carte (coordonnées locales : y vers le bas) */
        float lx0[4] = { 0, 0.78f * s, 0, -0.78f * s }, ly0[4] = { -s, 0.72f * s, 0.32f * s, 0.72f * s };
        float lx1[4] = { 0, 0.78f * s + o * 1.3f, 0, -0.78f * s - o * 1.3f }, ly1[4] = { -s - o * 1.6f, 0.72f * s + o, 0.32f * s + o * 0.9f, 0.72f * s + o };
        float ax[4], ay[4], oxs[4], oys[4];
        for (int k = 0; k < 4; k++) {
            ax[k] = cx + (lx0[k] * rc - ly0[k] * rs) * xs; ay[k] = cy + lx0[k] * rs + ly0[k] * rc;
            oxs[k] = cx + (lx1[k] * rc - ly1[k] * rs) * xs; oys[k] = cy + lx1[k] * rs + ly1[k] * rc;
        }
        float lx[3] = { oxs[0], oxs[1], oxs[2] }, ly[3] = { oys[0], oys[1], oys[2] }, rx_[3] = { oxs[0], oxs[2], oxs[3] }, ry_[3] = { oys[0], oys[2], oys[3] };
        put_poly(fb, W, H, lx, ly, 3, 0x000000, 0.9f, bx0, by0, bx1, by1);
        put_poly(fb, W, H, rx_, ry_, 3, 0x000000, 0.9f, bx0, by0, bx1, by1);
        float l2x[3] = { ax[0], ax[1], ax[2] }, l2y[3] = { ay[0], ay[1], ay[2] }, r2x[3] = { ax[0], ax[2], ax[3] }, r2y[3] = { ay[0], ay[2], ay[3] };
        put_poly(fb, W, H, l2x, l2y, 3, 0xFFE040, 1.f, bx0, by0, bx1, by1);
        put_poly(fb, W, H, r2x, r2y, 3, 0xFFC010, 1.f, bx0, by0, bx1, by1);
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
