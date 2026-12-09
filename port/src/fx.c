/* Effets de rendu dans l'image agrandie (x2 à x4) : neige du sol reconnue et éclairage plus réaliste.
 *
 * Rien ne change pour le jeu : la mémoire vidéo d'origine (que le jeu relit) n'est jamais touchée, seulement l'image
 * affichée.
 *
 * Neige : polygones reconnus à leurs texels (blancs à bleutés, peu saturés) et à leurs couleurs de sommets
 * (fx_classify) ; leur texture est redessinée plus fine par neige.c (gpu.c l'applique avec les coordonnées de texture
 * du jeu). Avant (jusqu'au 9 décembre 2026) : un grain et un relief procéduraux calculés pour chaque pixel dans le
 * repère du décor, plus un lissage de l'éclairage du jeu ; refaits une dizaine de fois (raccords, facettes, neige trop
 * blanche, « on dirait de l'eau » en mouvement, stries de marbre la nuit) et chers (24,7 ms contre 14,5 en x4) :
 * remplacés par la texture redessinée (branche neige, commit 5ede2a8, pour mémoire).
 *
 * Éclairage : pendant le dessin de l'image agrandie (gpu.c, sur plusieurs cœurs), chaque pixel opaque note dans un
 * tampon à part sa profondeur (1/z) et sa matière ; puis, sur l'image 24 bits affichée : occlusion ambiante et brume
 * selon la distance. La retouche d'une image déjà retouchée (le jeu dessine une image toutes les 2 VBlank) est reprise
 * telle quelle.
 */
#include "fx.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdio.h>

int fx_snow, fx_light;
FxG *fx_cur;
static float fx_hp;                            /* distance de projection du GTE pour le lot (gpu_hproj : figée pendant un rendu à part) */

/* mesure du temps (FX_PROF=1 : moyennes sur la sortie d'erreur) */
#ifdef _WIN32
#include <windows.h>
static double now_ms(void) { static LARGE_INTEGER f; LARGE_INTEGER t; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return (double)t.QuadPart * 1000.0 / (double)f.QuadPart; }
#else
static double now_ms(void) { return 0; }
#endif
static double cl_ms, cl_max, cl_tot; static u32 cl_f; static int cl_nf, cl_ns, cl_nc;   /* classement (fx_classify) */
static int prof = -1; static double pr_t0, pr_draw, pr_post; static int pr_nd, pr_np;
static void prof_show(void) {
    if (pr_np >= 100) { fprintf(stderr, "fx : dessin %.2f ms (%d lots), retouche %.2f ms (%d images)\n", pr_draw / pr_np, pr_nd, pr_post / pr_np, pr_np); pr_draw = pr_post = 0; pr_nd = pr_np = 0; }
}

/* ------------------------------------------------------------------ réglages fins (FX_TUNE="nom=valeur,..." pour essayer) */
static struct { const char *n; float v; } T[] = {
    { "aor", 130.0f },  /* occlusion : rayon (unités de la caméra) */
    { "aok", 0.50f },   /* occlusion : force */
    { "aos", 0.35f },   /* occlusion : pente (hauteur au-dessus du plan / distance le long du plan) au-dessous de laquelle
                         * un occultant ne compte pas (pli du sol entre deux triangles ; un objet posé sur la neige compte) */
    { "fz0", 2500.0f }, /* brume : profondeur où elle commence */
    { "fzs", 9000.0f }, /* brume : distance caractéristique */
    { "fmx", 0.35f },   /* brume : part maximale */
    { "sco", 0.30f },   /* échelle modèle -> caméra au-dessous de laquelle c'est un objet (rider : ~0,17) */
    { "dbg", 0.0f },    /* 7 : profondeur ; 8 : occlusion seule */
};
enum { AOR, AOK, AOS, FZ0, FZS, FMX, SCO, DBG, NT };

static int tuned;
static void tune(void) {
    if (tuned) return; tuned = 1;
    const char *e = getenv("FX_TUNE"); if (!e) return;
    char buf[512]; snprintf(buf, sizeof buf, "%s", e);
    for (char *t = strtok(buf, ","); t; t = strtok(0, ",")) {
        char *q = strchr(t, '='); if (!q) continue; *q = 0;
        for (int i = 0; i < NT; i++) if (!strcmp(T[i].n, t)) T[i].v = (float)atof(q + 1);
    }
}
#define P_(i) (T[i].v)

/* ------------------------------------------------------------------ classement : neige ou pas */
static u16 tx16(int x, int y) { return gpu_vram[(y & 511) * 1024 + (x & 1023)]; }
static u16 texel(const FxPoly *p, int u, int v) {
    u &= 255; v &= 255;
    switch (p->pg_depth) {
    case 0: { u16 w = tx16(p->pg_x + (u >> 2), p->pg_y + v); return tx16(p->clut_x + ((w >> ((u & 3) * 4)) & 15), p->clut_y); }
    case 1: { u16 w = tx16(p->pg_x + (u >> 1), p->pg_y + v); return tx16(p->clut_x + ((w >> ((u & 1) * 8)) & 255), p->clut_y); }
    default: return tx16(p->pg_x + u, p->pg_y + v);
    }
}
/* Écritures dans la mémoire vidéo d'origine (gpu.c : chargements, copies, remplissages, dessin) : date de la dernière
 * écriture par carreau de 64 x 64. Le classement d'une texture n'est revérifié que si un carreau de sa page ou de sa
 * palette a été écrit depuis. */
static u32 vgen[8 * 16], vclock = 1;
u32 fx_vread = 1;                              /* change à chaque lecture des dates (gpu.c : dessin noté de nouveau) */
void fx_vram_dirty(int x, int y, int w, int h) {
    if (w <= 0 || h <= 0) return;
    if (w > 1024) w = 1024; if (h > 512) h = 512;
    u32 c = ++vclock;
    int tx0 = (x & 1023) >> 6, nx = ((x & 63) + w + 63) >> 6, ty0 = (y & 511) >> 6, ny = ((y & 63) + h + 63) >> 6;
    if (nx > 16) nx = 16; if (ny > 8) ny = 8;
    for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) vgen[((ty0 + j) & 7) * 16 + ((tx0 + i) & 15)] = c;
}
static u32 vtiles(int x, int y, int w, int h) {  /* date la plus récente des carreaux du rectangle */
    u32 m = 0;
    int tx0 = (x & 1023) >> 6, nx = ((x & 63) + w + 63) >> 6, ty0 = (y & 511) >> 6, ny = ((y & 63) + h + 63) >> 6;
    if (nx > 16) nx = 16; if (ny > 8) ny = 8;
    for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) { u32 g = vgen[((ty0 + j) & 7) * 16 + ((tx0 + i) & 15)]; if (g > m) m = g; }
    return m;
}
static u32 page_vg(const FxPoly *p) {
    int w = p->pg_depth == 0 ? 64 : p->pg_depth == 1 ? 128 : 256, nc = p->pg_depth == 0 ? 16 : p->pg_depth == 1 ? 256 : 0;
    u32 a = vtiles(p->pg_x, p->pg_y, w, 256), b = nc ? vtiles(p->clut_x, p->clut_y, nc, 1) : 0;
    fx_vread++;
    return a > b ? a : b;
}
/* cache par texture (page, palette, rectangle d'UV) ; refait si les texels échantillonnés changent (vérifiés seulement
 * si un carreau de la page ou de la palette a été écrit depuis). Avec 4096 cases, les ~1 100 polygones d'une image se
 * chassaient l'un l'autre et les statistiques (jusqu'à 1 024 texels) étaient refaites : ~1,5 ms par image du jeu sur le
 * fil de l'émulation, pointes à 15-90 ms ; 65 536 cases et les dates des carreaux : ~0,3 ms, pire < 1 ms. */
typedef struct { u32 key, sum, vg; int snow; } CEnt;
#define CN 65536
static CEnt cache[CN];
static int tex_snow(const FxPoly *p, int u0, int v0, int u1, int v1) {
    u32 k = (u32)p->pg_x * 73856093u ^ (u32)p->pg_y * 19349663u ^ (u32)p->pg_depth * 83492791u ^ (u32)p->clut_x * 2654435761u
          ^ (u32)p->clut_y * 40503u ^ ((u32)u0 | (u32)v0 << 8 | (u32)u1 << 16 | (u32)v1 << 24) * 2246822519u;
    if (!k) k = 1;
    CEnt *e = &cache[(k * 2654435761u) >> 16];
    u32 vg = page_vg(p);
    if (e->key == k && vg <= e->vg) {
        return e->snow;
    }
    u32 sum = 2166136261u;
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) sum = (sum ^ texel(p, u0 + (u1 - u0) * i / 3, v0 + (v1 - v0) * j / 3)) * 16777619u;
    int snow;
    if (e->key == k && e->sum == sum) snow = e->snow;
    else {
        /* statistiques des texels (au plus 32 x 32 échantillons) */
        int n = 0, nsnow = 0, ncol = 0, ndark = 0;
        int su = (u1 - u0) / 32 + 1, sv = (v1 - v0) / 32 + 1;
        for (int v = v0; v <= v1; v += sv) for (int u = u0; u <= u1; u += su) {
            u16 t = texel(p, u, v); if (!t) continue;
            int r = t & 31, g = (t >> 5) & 31, b = (t >> 10) & 31;
            int mn = r < g ? (r < b ? r : b) : (g < b ? g : b), mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
            n++;
            if (mn >= 15 && mx - mn <= 8 && b >= r - 2) nsnow++;
            if (mx - mn > 10 || r > b + 3) ncol++;
            if (mx < 12) ndark++;
        }
        snow = n >= 4 && nsnow * 100 >= n * 85 && ncol * 100 <= n * 4 && ndark * 100 <= n * 5;
        e->key = k; e->sum = sum; e->snow = snow;
    }
    e->vg = vclock;
    return snow;
}
static int fx_classify_(const FxPoly *p);
/* FX_PROF : temps du classement par image du jeu (fil de l'émulation : il la retarde) */
int fx_classify(const FxPoly *p) {
    if (prof < 0) prof = getenv("FX_PROF") != 0;
    if (prof <= 0) return fx_classify_(p);
    if (P->frames != cl_f) {
        if (cl_ms > cl_max) cl_max = cl_ms;
        cl_tot += cl_ms; cl_ms = 0; cl_f = P->frames;
        if (++cl_nf >= 200) { fprintf(stderr, "fx classement : %.3f ms par image du jeu, pire %.2f ms, %d empreintes, %d polygones par image\n", cl_tot / cl_nf, cl_max, cl_ns, cl_nc / cl_nf); cl_nf = 0; cl_nc = 0; cl_tot = cl_max = 0; cl_ns = 0; }
    }
    cl_nc++; double t0 = now_ms(); int r = fx_classify_(p); cl_ms += now_ms() - t0; return r;
}
static int fx_classify_(const FxPoly *p) {
    if (!p->has3d || p->semi) return 0;
    for (int i = 0; i < 3; i++) {             /* couleurs des sommets : neutres ou bleutées */
        int r = p->r[i], g = p->g[i], b = p->b[i];
        int mn = r < g ? (r < b ? r : b) : (g < b ? g : b), mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
        if (p->textured && !p->raw) { if (mx - mn > 40 || b < r - 25 || mx < 30) return 0; }
        else if (!p->textured) { if (mn < 150 || mx - mn > 45 || b < r - 10) return 0; }
    }
    if (!p->textured) return 1;
    if (p->tw) return 0;
    int u0 = p->u[0], u1 = p->u[0], v0 = p->v[0], v1 = p->v[0];
    for (int i = 1; i < 3; i++) { if (p->u[i] < u0) u0 = p->u[i]; if (p->u[i] > u1) u1 = p->u[i]; if (p->v[i] < v0) v0 = p->v[i]; if (p->v[i] > v1) v1 = p->v[i]; }
    return tex_snow(p, u0, v0, u1, v1);
}
/* ------------------------------------------------------------------ tampons d'informations */
static FxG gh, gi;                             /* image agrandie, image interpolée */
static FxG *g_for(const u16 *buf) { return !buf ? 0 : buf == gpu_hvram ? &gh : buf == gpu_ivram ? &gi : 0; }
static int g_alloc(FxG *g, int S) {
    if (g->w && g->S == S) return 1;
    free(g->w); free(g->info); g->w = 0; g->info = 0; g->S = 0;
    size_t n = (size_t)1024 * S * 512 * S;
    g->w = calloc(n, sizeof *g->w); g->info = calloc(n, sizeof *g->info);
    if (!g->w || !g->info) { free(g->w); free(g->info); g->w = 0; g->info = 0; return 0; }
    g->S = S;
    return 1;
}
static void g_clear(FxG *g, int x, int y, int w, int h) {   /* rectangle en pixels d'origine (replié sur la mémoire vidéo) */
    if (!g->w) return;
    int S = g->S; size_t st = (size_t)1024 * S;
    for (int j = 0; j < h * S; j++) {
        size_t row = (size_t)((y * S + j) % (512 * S)) * st;
        for (int i = 0; i < w * S; i++) { size_t k = row + (x * S + i) % st; g->w[k] = 0; g->info[k] = 0; }
    }
}
static FxG *clr_g; static int clr_y, clr_h, clr_x, clr_w;
static void clear_part(int t, int N) {
    int S = clr_g->S; size_t st = (size_t)1024 * S;
    for (int j = t; j < clr_h * S; j += N) {
        size_t row = (size_t)((clr_y * S + j) % (512 * S)) * st;
        if (clr_x * S + clr_w * S <= (int)st) { memset(clr_g->w + row + clr_x * S, 0, (size_t)clr_w * S * 4); memset(clr_g->info + row + clr_x * S, 0, (size_t)clr_w * S * 4); }
        else for (int i = 0; i < clr_w * S; i++) { size_t k = row + (clr_x * S + i) % st; clr_g->w[k] = 0; clr_g->info[k] = 0; }
    }
}
void fx_begin(const u16 *buf, int S) {
    fx_cur = 0; fx_hp = gpu_hproj();
    if (prof < 0) prof = getenv("FX_PROF") != 0;
    if (prof) pr_t0 = now_ms();
    if (!(fx_light || fx_speed) || S < 2) return;   /* (la neige reconnue n'y sert qu'à l'éclairage) */
    tune();
    FxG *g = g_for(buf);
    if (g) g->gen++;
    if (!g || (g == &gh && gpu_interp)) return;   /* images fluides : seule l'image interpolée est affichée */
    if (!g_alloc(g, S)) return;
    if (g == &gi) {                               /* l'image interpolée est entièrement refaite : on repart de zéro */
        int x, y, w, h, d24; gpu_display_rect(&x, &y, &w, &h, &d24);
        if (w > 0) { if (h > 512) h = 512; clr_g = g; clr_x = x; clr_y = y; clr_w = w; clr_h = h; gpu_parallel(clear_part); }
    }
    fx_cur = g;
}
const FxG *fx_info(const u16 *buf, int S) {
    const FxG *g = g_for(buf);
    return g && g->w && g->S == S && !(g == &gh && gpu_interp) ? g : 0;
}
void fx_end(void) { fx_cur = 0; if (prof > 0) { double d = now_ms() - pr_t0; pr_draw += d; pr_nd++; } }
void fx_clear_rect(const u16 *buf, int S, int x, int y, int w, int h) {
    FxG *g = g_for(buf);
    if (g) g->gen++;
    if (g && g->w && g->S == S) g_clear(g, x, y, w, h);
}
static inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }

/* ------------------------------------------------------------------ triangles */
static inline void cross3(const double a[3], const double b[3], double o[3]) { o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0]; }
static inline double dot3(const double a[3], const double b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
void fx_tri_begin(FxTri *t, const float z[3], const FxV *v[3], int mat, const s64 w[3], const s64 A[3], const s64 B[3], double inv) {
    t->mode = 0; t->info = 0;
    if (!(z[0] > 0 && z[1] > 0 && z[2] > 0)) return;
    double q[3] = { 1.0 / z[0], 1.0 / z[1], 1.0 / z[2] };
    t->q0 = (w[0] * q[0] + w[1] * q[1] + w[2] * q[2]) * inv;
    t->qx = (A[0] * q[0] + A[1] * q[1] + A[2] * q[2]) * inv;
    t->qy = (B[0] * q[0] + B[1] * q[1] + B[2] * q[2]) * inv;
    t->mode = 1; t->info = FX_3D;
    if (v[0]->ok && v[1]->ok && v[2]->ok) {
        /* ciel : dôme centré sur la caméra (sommets à la même distance, grand angle), dessiné avant le décor à une
         * profondeur quelconque : compté comme l'infini (ni brume ni occlusion) */
        double d[3], e = 0;
        for (int i = 0; i < 3; i++) {
            int j = (i + 1) % 3; double dx = v[i]->vx - v[j]->vx, dy = v[i]->vy - v[j]->vy, dz = v[i]->vz - v[j]->vz;
            e = fmax(e, dx * dx + dy * dy + dz * dz);
            d[i] = sqrt((double)v[i]->vx * v[i]->vx + (double)v[i]->vy * v[i]->vy + (double)v[i]->vz * v[i]->vz);
        }
        double dmn = fmin(d[0], fmin(d[1], d[2])), dmx = fmax(d[0], fmax(d[1], d[2]));
            if (dmx < dmn * 1.03 && e > dmn * dmn * 0.04) { t->mode = 3; t->info = FX_SKY; return; }
        /* dôme du ciel vu d'ailleurs que son centre (replay du Big Air : caméra sous le rider) : sommets à la même distance
         * de l'origine de leur modèle (sphère de rayon 4096), triangle tangent à la sphère ; vu de l'intérieur, ses plis
         * faisaient des losanges sombres (occlusion) */
        double mr[3], em = 0;
        for (int i = 0; i < 3; i++) {
            int j = (i + 1) % 3; double dx = v[i]->m[0] - v[j]->m[0], dy = v[i]->m[1] - v[j]->m[1], dz = v[i]->m[2] - v[j]->m[2];
            em = fmax(em, dx * dx + dy * dy + dz * dz);
            mr[i] = sqrt((double)v[i]->m[0] * v[i]->m[0] + (double)v[i]->m[1] * v[i]->m[1] + (double)v[i]->m[2] * v[i]->m[2]);
        }
        double mmn = fmin(mr[0], fmin(mr[1], mr[2])), mmx = fmax(mr[0], fmax(mr[1], mr[2]));
        if (mmn > 1000 && mmx < mmn * 1.01 && em > mmn * mmn * 0.01) {
            double a[3], b[3], nm[3];
            for (int c = 0; c < 3; c++) { a[c] = v[1]->m[c] - v[0]->m[c]; b[c] = v[2]->m[c] - v[0]->m[c]; }
            cross3(a, b, nm);
            double ln = sqrt(dot3(nm, nm)), cm[3] = { v[0]->m[0], v[0]->m[1], v[0]->m[2] };
            if (ln > 1e-9 && fabs(dot3(nm, cm)) > 0.95 * ln * mr[0]) { t->mode = 3; t->info = FX_SKY; return; }
        }
    }
    /* échelle modèle -> caméra : le rider et ce qu'il porte (planche blanche, gerbes) sont à ~0,17, le décor à 0,5..1 */
    if (v[0]->ok && v[1]->ok && v[2]->ok) {
        double a[3] = { v[1]->vx - v[0]->vx, v[1]->vy - v[0]->vy, v[1]->vz - v[0]->vz }, b[3] = { v[2]->vx - v[0]->vx, v[2]->vy - v[0]->vy, v[2]->vz - v[0]->vz };
        double am[3], bm[3], nv[3], nm[3];
        for (int c = 0; c < 3; c++) { am[c] = v[1]->m[c] - v[0]->m[c]; bm[c] = v[2]->m[c] - v[0]->m[c]; }
        cross3(a, b, nv); cross3(am, bm, nm);
        double lv = dot3(nv, nv), lm = dot3(nm, nm);
        if (lm > 1e-9 && lv < lm * P_(SCO) * P_(SCO) * P_(SCO) * P_(SCO)) t->info |= FX_OBJ;
    }
    /* neige reconnue : seulement notée (l'occlusion la teinte un peu de bleu) ; sa texture est redessinée par neige.c */
    if (mat == 1 && fx_snow) t->info |= FX_SNOW;
}

/* ------------------------------------------------------------------ image affichée */
static struct { u32 *fb; const FxG *g; int S, X, Y, W, H; int a, gw, gh; float *ao, *aq; size_t *row; int wrap, st; int *col; } pp;
static float fogc[3] = { 200, 212, 228 };      /* couleur de la brume : moyenne du ciel (suivie lentement) */
static double skysum[16][4];

static inline size_t gidx(int i, int j) {        /* pixel (i, j) de l'image -> indice dans le tampon */
    return pp.row[j] + (size_t)(pp.wrap ? (pp.X + i) % pp.st : pp.X + i);
}
static inline float wat(int i, int j) {
    if (i < 0) i = 0; if (j < 0) j = 0; if (i >= pp.W) i = pp.W - 1; if (j >= pp.H) j = pp.H - 1;
    return pp.g->w[gidx(i, j)];
}

/* occlusion ambiante sur une grille (un point tous les a pixels) : échantillons autour du point, comparés au plan de
 * la surface (1/z varie linéairement à l'écran sur un plan : un sol plat ne s'ombre pas lui-même) */
enum { NS = 8 };
static float aodir[16][NS][3];                 /* échantillons (spirale) pour chaque rotation : direction, rayon relatif */
static void ao_init(void) {
    static int done; if (done) return; done = 1;
    for (int b = 0; b < 16; b++) for (int k = 0; k < NS; k++) {
        float ang = k * 2.3999632f + b * (6.2831853f / 16), rr = sqrtf((k + 0.5f) / NS);
        aodir[b][k][0] = cosf(ang) * rr; aodir[b][k][1] = sinf(ang) * rr; aodir[b][k][2] = rr;
    }
}
static void ao_part(int t, int N) {
    int a = pp.a; float Rv = P_(AOR), H = fx_hp > 1 ? fx_hp : 300, aos = P_(AOS);
    static const int bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    for (int gy = t; gy < pp.gh; gy += N) for (int gx = 0; gx < pp.gw; gx++) {
        int i = gx * a + a / 2, j = gy * a + a / 2;
        float q = wat(i, j), occ = 0;
        if (q > 0) {
            float ql = wat(i - a, j), qr = wat(i + a, j), qu = wat(i, j - a), qd = wat(i, j + a), dqx = 0, dqy = 0;
            if (ql > 0 && qr > 0) dqx = fabsf(q - ql) < fabsf(qr - q) ? q - ql : qr - q; else if (ql > 0) dqx = q - ql; else if (qr > 0) dqx = qr - q;
            if (qu > 0 && qd > 0) dqy = fabsf(q - qu) < fabsf(qd - q) ? q - qu : qd - q; else if (qu > 0) dqy = q - qu; else if (qd > 0) dqy = qd - q;
            dqx /= a; dqy /= a;
            float r = Rv * H * pp.S * q; r = clampf(r, 2.0f * a, 40.0f * pp.S);
            const float (*dr)[3] = aodir[bayer[(gx & 3) + (gy & 3) * 4]];
            float z = 1 / q;
            /* le point, le plan de la surface (pentes de 1/z) et les échantillons en 3D, dans la caméra (centre de
             * l'image pour axe) : la pente se mesure sur la surface ; à l'écran, un sol vu de biais est raccourci et un
             * simple pli entre deux triangles du sol comptait comme un occultant (traits sombres le long des arêtes) */
            float fo = H * pp.S, cxp = pp.W * 0.5f, cyp = pp.H * 0.5f, ifo = 1 / fo;
            float P0[3] = { (i - cxp) * z * ifo, (j - cyp) * z * ifo, z }, nn[3];
            {
                float qx1 = q + dqx * a, qy1 = q + dqy * a;
                float zx = qx1 > 0 ? 1 / qx1 : z, zy = qy1 > 0 ? 1 / qy1 : z;
                float Tx[3] = { (i + a - cxp) * zx * ifo - P0[0], (j - cyp) * zx * ifo - P0[1], zx - z };
                float Ty[3] = { (i - cxp) * zy * ifo - P0[0], (j + a - cyp) * zy * ifo - P0[1], zy - z };
                nn[0] = Tx[1] * Ty[2] - Tx[2] * Ty[1]; nn[1] = Tx[2] * Ty[0] - Tx[0] * Ty[2]; nn[2] = Tx[0] * Ty[1] - Tx[1] * Ty[0];
                float ln = sqrtf(nn[0] * nn[0] + nn[1] * nn[1] + nn[2] * nn[2]);
                if (ln < 1e-12f) { nn[0] = nn[1] = 0; nn[2] = -1; ln = 1; }
                if (nn[0] * P0[0] + nn[1] * P0[1] + nn[2] * P0[2] > 0) ln = -ln;   /* vers la caméra */
                nn[0] /= ln; nn[1] /= ln; nn[2] /= ln;
            }
            for (int k = 0; k < NS; k++) {
                int ox = (int)(dr[k][0] * r), oy = (int)(dr[k][1] * r);
                float qs = wat(i + ox, j + oy);
                if (qs <= 0) continue;
                float pred = q + dqx * ox + dqy * oy;
                if (qs <= pred * 1.002f) continue;
                /* hauteur de l'occultant au-dessus du plan, rapportée à sa distance le long du plan (pente) : un pli
                 * doux du terrain ne compte pas, un objet posé sur la neige oui */
                float zs = 1 / qs, v[3] = { (i + ox - cxp) * zs * ifo - P0[0], (j + oy - cyp) * zs * ifo - P0[1], zs - z };
                float h = v[0] * nn[0] + v[1] * nn[1] + v[2] * nn[2];
                if (h <= 0) continue;
                float d2 = v[0] * v[0] + v[1] * v[1] + v[2] * v[2] - h * h;
                float wr = clampf(2 - h / Rv, 0, 1);
                occ += wr * clampf((h / sqrtf(d2 > 0 ? d2 + 1 : 1) - aos) * 1.6f, 0, 1);
            }
            occ /= NS;
        }
        pp.ao[gy * pp.gw + gx] = occ; pp.aq[gy * pp.gw + gx] = q;
    }
}
/* flou 4 x 4 d'une ligne de la grille (efface le motif des rotations), qui ne mélange pas des profondeurs différentes */
static void blur_row(int gy, float *out) {
    for (int gx = 0; gx < pp.gw; gx++) {
        float qc = pp.aq[gy * pp.gw + gx], s = 0, n = 0;
        for (int dy = -1; dy <= 2; dy++) {
            int y = gy + dy; if (y < 0 || y >= pp.gh) continue;
            const float *ar = pp.ao + (size_t)y * pp.gw, *qr = pp.aq + (size_t)y * pp.gw;
            for (int dx = -1; dx <= 2; dx++) {
                int x = gx + dx; if (x < 0 || x >= pp.gw) continue;
                if (fabsf(qr[x] - qc) > 0.08f * qc) continue;
                s += ar[x]; n++;
            }
        }
        out[gx] = n ? s / n : 0;
    }
}
/* brume fmx (1 - exp(-(z - fz0) / fzs)) : table sur 0..8 fzs (expf est trop lent pour chaque pixel) */
static float fogt[257];
static void fog_init(void) { for (int i = 0; i <= 256; i++) fogt[i] = P_(FMX) * (1 - expf(-i / 32.0f)); }
static float blurbuf[16][4096];
static void color_part(int t, int N) {
    double sk[4] = { 0, 0, 0, 0 };
    float fz0 = P_(FZ0), fzi = 32 / P_(FZS), aok = P_(AOK);
    int a = pp.a, gh = (pp.H + a - 1) / a; float *ab = blurbuf[t < 16 ? t : 15];
    for (int gy = t; gy < gh; gy += N) {     /* lignes groupées par ligne de la grille de l'occlusion */
    blur_row(gy, ab);
    for (int j = gy * a; j < gy * a + a && j < pp.H; j++) {
        u32 *o = pp.fb + (size_t)j * pp.W;
        for (int i = 0; i < pp.W; i++) {
            size_t k = gidx(i, j);
            u32 inf = pp.g->info[k]; float q = pp.g->w[k];
            if (P_(DBG) == 7) {               /* profondeur : gris (proche clair), rouge = aucune */
                int v = q > 0 ? (int)(255 - 40 * log2f(1 / q / 500 + 1)) : 0; v = v < 0 ? 0 : v > 255 ? 255 : v;
                pp.fb[(size_t)j * pp.W + i] = q > 0 ? (u32)v * 0x010101u : 0xc00000u; continue;
            }
            if (P_(DBG) == 8) {               /* occlusion seule */
                int v = (int)(255 * (1 - ab[pp.col[i]]));
                pp.fb[(size_t)j * pp.W + i] = (u32)v * 0x010101u; continue;
            }
            if (!(inf & FX_3D)) {                     /* ciel, fond, interface : moyenne pour la brume */
                if (j > pp.H / 5 && j < pp.H / 2 && !(i & 3) && !(j & 3) && (!inf || inf == FX_SKY) && q == 0) { u32 c = o[i]; sk[0] += c >> 16 & 255; sk[1] += c >> 8 & 255; sk[2] += c & 255; sk[3]++; }
                continue;
            }
            u32 c = o[i];
            float r = (float)(c >> 16 & 255), g = (float)(c >> 8 & 255), b = (float)(c & 255);
            int snow = (inf & FX_SNOW) != 0;
            float x = inf & FX_OBJ ? 1 : 1 - aok * ab[pp.col[i]];
            if (x < 1) { float d = 1 - x; r *= 1 - 1.1f * d; g *= 1 - d; b *= 1 - (snow ? 0.7f : 0.85f) * d; }
            if (q > 0) {
                float z = 1 / q, f = 0;
                if (z > fz0) { float x = (z - fz0) * fzi; if (x >= 256) f = fogt[256]; else { int k = (int)x; f = fogt[k] + (fogt[k + 1] - fogt[k]) * (x - k); } }
                r += (fogc[0] - r) * f; g += (fogc[1] - g) * f; b += (fogc[2] - b) * f;
            }
            int R = (int)(r + 0.5f), Gc = (int)(g + 0.5f), Bc = (int)(b + 0.5f);
            R = R < 0 ? 0 : R > 255 ? 255 : R; Gc = Gc < 0 ? 0 : Gc > 255 ? 255 : Gc; Bc = Bc < 0 ? 0 : Bc > 255 ? 255 : Bc;
            o[i] = (u32)R << 16 | (u32)Gc << 8 | (u32)Bc;
        }
    }
    }
    for (int c = 0; c < 4; c++) skysum[t][c] = sk[c];
}
void fx_post(u32 *fb, const u16 *buf, int S, int X, int Y, int W, int H) {
    if (prof > 0) { pr_np++; prof_show(); }
    if (!fx_light || S < 2) return;              /* (la neige redessinée est déjà dans l'image : rien à retoucher) */
    double t0 = prof > 0 ? now_ms() : 0;
    const FxG *g = g_for(buf);
    if (!g || !g->w || g->S != S || (g == &gh && gpu_interp)) return;
    tune();
    /* même image qu'au dernier appel (le jeu dessine une image toutes les 2 VBlank) : résultat gardé ; pas pour les
     * images interpolées, toutes différentes (la copie coûterait pour rien) */
    int keep = g != &gi;
    static struct { const FxG *g; u32 gen; int S, X, Y, W, H, ok; u32 *out; size_t cap; u32 smp[4096]; } ca;
    u32 smp[4096]; size_t npx = (size_t)W * H, ns = npx < 4096 ? npx : 4096;
    if (keep) for (size_t k = 0; k < ns; k++) smp[k] = fb[k * (npx / ns) + (k * 7919u) % (npx / ns)];   /* (images interpolées : pas gardées, pas d'échantillon : 4096 lectures dispersées) */
    if (keep && ca.ok && ca.g == g && ca.gen == g->gen && ca.S == S && ca.X == X && ca.Y == Y && ca.W == W && ca.H == H &&
        !memcmp(ca.smp, smp, ns * 4)) {
        memcpy(fb, ca.out, npx * 4);
        if (prof > 0) pr_post += now_ms() - t0;
        return;
    }
    ca.ok = 0;
    pp.fb = fb; pp.g = g; pp.S = S; pp.X = X; pp.Y = Y; pp.W = W; pp.H = H; fx_hp = gpu_hproj();
    static size_t rows[512 * 4];
    if (H > 512 * 4) return;
    pp.st = 1024 * S; pp.wrap = X + W > pp.st; pp.row = rows;
    for (int j = 0; j < H; j++) rows[j] = (size_t)((Y + j) % (512 * S)) * pp.st;
    pp.a = S >= 4 ? 4 : S >= 3 ? 2 : 1; pp.gw = (W + pp.a - 1) / pp.a; pp.gh = (H + pp.a - 1) / pp.a;
    static float *ab; static size_t an;
    size_t need = (size_t)pp.gw * pp.gh * 2;
    if (need > an) { free(ab); ab = malloc(need * sizeof *ab); an = ab ? need : 0; if (!ab) return; }
    pp.ao = ab; pp.aq = ab + (size_t)pp.gw * pp.gh;
    static int col[4096]; if (W > 4096 || pp.gw > 4096) return;
    for (int i = 0; i < W; i++) col[i] = i / pp.a;
    pp.col = col;
    ao_init(); gpu_parallel(ao_part);
    memset(skysum, 0, sizeof skysum);
    fog_init();
    gpu_parallel(color_part);
    if (keep && npx > ca.cap) { free(ca.out); ca.out = malloc(npx * 4); ca.cap = ca.out ? npx : 0; }
    if (keep && ca.out) {
        memcpy(ca.out, fb, npx * 4); memcpy(ca.smp, smp, ns * 4);
        ca.g = g; ca.gen = g->gen; ca.S = S; ca.X = X; ca.Y = Y; ca.W = W; ca.H = H; ca.ok = 1;
    }
    double s4[4] = { 0, 0, 0, 0 }; for (int t = 0; t < 16; t++) for (int c = 0; c < 4; c++) s4[c] += skysum[t][c];
    if (s4[3] > 50) for (int c = 0; c < 3; c++) { float m = (float)(s4[c] / s4[3]); m = m + (255 - m) * 0.25f; fogc[c] += (m - fogc[c]) * 0.1f; }
    if (prof > 0) pr_post += now_ms() - t0;
}
