/* Effets de rendu dans l'image agrandie (x2 à x4) : neige poudreuse et éclairage plus réaliste.
 *
 * Rien ne change pour le jeu : la mémoire vidéo d'origine (que le jeu relit) n'est jamais touchée, seulement l'image
 * affichée. Pendant le dessin de l'image agrandie (gpu.c, sur plusieurs cœurs), chaque pixel opaque note dans un
 * tampon à part sa profondeur (1/z) et sa matière ; les pixels de neige y notent aussi leur ombrage (grain, relief) et
 * leurs paillettes, calculés à partir de la position exacte du point sur la surface. Puis, sur l'image 24 bits
 * affichée : couleur de la neige retouchée, occlusion ambiante et brume selon la distance.
 *
 * Neige : polygones reconnus à leurs texels (blancs à bleutés, peu saturés) et à leurs couleurs de sommets. Le bruit est
 * calculé dans les coordonnées du modèle (celles que le jeu donne au GTE) : il reste collé à la surface quand la
 * caméra bouge (pas de « nage »). Chaque sommet projeté par le GTE garde sa position dans l'espace de la caméra et
 * dans le modèle (gte.c) ; par triangle, on en déduit la normale dans le modèle et la position de la caméra dans le
 * modèle, donc la direction du regard en chaque point. Le soleil est fixe dans le monde (les morceaux du décor sont
 * dans le repère du monde, seulement déplacés) : relief et paillettes répondent à la lumière et au regard comme une
 * vraie surface. Grain et paillettes s'effacent quand ils deviennent plus fins qu'un pixel (pas de scintillement).
 *
 * Vitesse : l'ombrage de la neige est différé (le pixel ne note que le numéro de son triangle ; chaque cœur calcule à
 * la fin du lot ses seuls pixels restés visibles, le décor se recouvrant beaucoup) ; la retouche d'une image déjà
 * retouchée (le jeu dessine une image toutes les 2 VBlank) est reprise telle quelle.
 */
#include "fx.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdio.h>

int fx_snow, fx_light;
FxG *fx_cur;
static float fx_hp;                            /* distance de projection du GTE pour le lot (gpu_hproj : figée pendant un rendu à part) */
static float fx_step = 1;                      /* taille des blocs de pixels calculés ensemble (fx_resolve) */

/* mesure du temps (FX_PROF=1 : moyennes sur la sortie d'erreur) */
#ifdef _WIN32
#include <windows.h>
static double now_ms(void) { static LARGE_INTEGER f; LARGE_INTEGER t; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return (double)t.QuadPart * 1000.0 / (double)f.QuadPart; }
#else
static double now_ms(void) { return 0; }
#endif
static double cl_ms, cl_max, cl_tot; static u32 cl_f; static int cl_nf, cl_nb, cl_ns, cl_n0, cl_nc;   /* classement (fx_classify) */
static double pr_rs[64];                       /* neige différée, par tranche (somme des cœurs) */
static int prof = -1; static double pr_t0, pr_draw, pr_post, pr_res, ab_d, ab_p; static int pr_nd, pr_np, ab = -1;
static void prof_show(void) {
    if (pr_np >= 100) { pr_res = 0; for (int i = 0; i < 64; i++) { pr_res += pr_rs[i]; pr_rs[i] = 0; } fprintf(stderr, "fx : dessin %.2f ms (%d lots, dont neige différée %.2f ms tous cœurs), retouche %.2f ms (%d images)\n", pr_draw / pr_np, pr_nd, pr_res / pr_np, pr_post / pr_np, pr_np); pr_draw = pr_post = pr_res = 0; pr_nd = pr_np = 0; }
}

/* ------------------------------------------------------------------ réglages fins (FX_TUNE="nom=valeur,..." pour essayer) */
static struct { const char *n; float v; } T[] = {
    /* Grain et relief : une suite de tailles (x 3 de l'une à l'autre) dont ne paraissent que celles qui font, à
     * l'écran, entre 2^x et 27 x 2^x pixels (fondu en entrée et en sortie, la somme des parts reste la même) : de près
     * les petites, au loin les grandes, la neige a le même aspect à toutes les distances (avant : quatre tailles fixes,
     * effacées une à une en s'éloignant, la neige redevenait plate et blanche au loin et le détail « se construisait »
     * en approchant ; les grandes tailles, vues de près, faisaient des vagues grises : elles s'effacent avant) */
    { "gs", 7.0f },     /* grain : taille de référence (unités de la caméra) */
    { "ga", 0.025f },   /* grain : variation de blancheur */
    { "gx", 2.0f },     /* grain : log2 de la taille à l'écran (pixels) où une taille commence à paraître ; une seule à la fois */
    { "rh", 10.0f },    /* relief : taille de référence (unités de la caméra) */
    { "rp", 0.11f },    /* relief : pente (une taille pleine à la fois) : poudreuse, relief à peine visible */
    { "rm", 2.0f },     /* relief : étendue des tailles visibles (en facteurs 3) : de 2^rx à 3^rm x 2^rx pixels */
    { "rx", 2.0f },     /* relief : log2 de la taille à l'écran (pixels) où une taille commence à paraître */
    { "amb", 0.60f },   /* part de lumière ambiante (ciel) dans l'ombrage du relief */
    { "cs", 10.0f },    /* paillettes : taille de cellule */
    { "sd", 0.85f },    /* paillettes : part des cellules qui ont un cristal */
    { "st", 0.50f },    /* paillettes : inclinaison des facettes */
    { "sl", 0.985f },   /* paillettes : cosinus du lobe de reflet */
    { "si", 1.0f },     /* paillettes : intensité */
    { "exp", 1.0f },   /* exposition de la neige (compense l'ombrage moyen du relief : la teinte moyenne de chaque
                         * texture du jeu reste la même) */
    { "lx", -0.40f }, { "ly", -0.75f }, { "lz", 0.55f },   /* direction du soleil (vers le soleil), par rapport à la caméra */
    { "aor", 130.0f },  /* occlusion : rayon (unités de la caméra) */
    { "aok", 0.50f },   /* occlusion : force */
    { "aos", 0.35f },   /* occlusion : pente (hauteur au-dessus du plan / distance le long du plan) au-dessous de laquelle
                         * un occultant ne compte pas (pli du sol entre deux triangles ; un objet posé sur la neige compte) */
    { "fz0", 2500.0f }, /* brume : profondeur où elle commence */
    { "fzs", 9000.0f }, /* brume : distance caractéristique */
    { "fmx", 0.35f },   /* brume : part maximale */
    { "emin", 80.0f }, /* sol : plus grand côté d'un triangle (unités de la caméra) */
    { "sco", 0.30f },   /* échelle modèle -> caméra au-dessous de laquelle c'est un objet (rider : ~0,17) */
    { "wall", 0.50f },  /* paroi : composante verticale de la normale au-dessous de laquelle ce n'est plus un sol (60 degrés) */
    { "smn", 0.94f }, { "smx", 1.05f },   /* ombrage du relief borné : jamais de taches grises */
    { "nc", 0.30f },    /* neige : part gardée de l'écart des texels à leur niveau local (carrés gris de la texture) */
    { "nm", 28.0f },    /* neige : niveau d'une page sans texel de neige (sur 31) */
    { "lr", 6.0f },     /* éclairage du jeu sur la neige : rayon du lissage (pixels d'origine) */
    { "dbg", 0.0f },    /* 1 : neige repérée ; 2 : statistiques (à partir de l'image dbf) ; 10 : damier des coordonnées du bruit
                           (raccords entre morceaux) ; 11 : sol / paroi ; 13 : suivi des morceaux ; 14 : empreinte d'un pixel */
    { "dbf", 0.0f },
};
enum { GS, GA, GX, RH, RP, RM, RX, AMB, CS, SD, ST, SL, SI, EXPO, LX, LY, LZ, AOR, AOK, AOS, FZ0, FZS, FMX, EMIN, SCO, WALL, SMN, SMX, NC, NM, LR, DBG, DBF, NT };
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
/* ------------------------------------------------------------------ teinte de la neige
 * Les textures de neige du jeu ont deux échelles : un modelé lent (bosses, dégradés peints, raccords d'un carreau à
 * l'autre, parfois des carreaux en dégradé posés à côté de carreaux unis) et des carrés gris d'un ou deux texels, qui
 * font des taches une fois agrandis. Chaque texel garde nc (30 %) de son écart à son niveau local (moyenne des blocs de
 * 8 x 8 texels de la page, interpolée entre leurs centres, pris parmi les blocs que couvre le triangle) : la teinte de
 * chaque texel ne dépend que de lui et de ses voisins de la page. Ce qui est continu dans le jeu le reste, d'un triangle
 * à l'autre, et la neige garde la luminosité du jeu (rapprochée du blanc, elle était 5 à 45 % plus claire). (Avant : chaque triangle était ramené à la teinte moyenne de son seul rectangle d'UV, arrondie à 5 bits,
 * l'écart au quart pris en entiers l'effaçait presque : les triangles proches, découpés par le jeu, avaient chacun leur
 * gris plat, facettes du maillage.) Calcul en virgule flottante, couleur des sommets comprise ; la couleur est gardée
 * au 1/8 de pas de 5 bits (bits FX_FRAC, rendus par fx_post : ni paliers de 1/32 ni grain de tramage). */
#define NB FX_NB                                /* blocs par côté de page (256 texels) */
#define NTN FX_NTN
typedef struct { int pg_x, pg_y, depth, clut_x, clut_y; u32 sig, chk, used, vg; } NTab;
static NTab ntab[NTN];                         /* une table par texture (page + palette) ; jamais refaite sur place : une
                                                * texture qui change prend une autre case (les images en cours de dessin
                                                * ou à interpoler gardent la leur) */
float fx_nbase[FX_NTN][FX_NB * FX_NB][3];      /* par case et par bloc de 8 x 8 texels : niveau local de la texture */
float fx_nk = 0.3f;                            /* part gardée de l'écart des texels (nc) */
static int ntab_mru;
/* Écritures dans la mémoire vidéo d'origine (gpu.c : chargements, copies, remplissages, dessin) : date de la dernière
 * écriture par carreau de 64 x 64. L'empreinte d'une page (lecture de 32 000 mots) n'est refaite que si un carreau de la
 * page ou de sa palette a été écrit depuis la dernière vérification (avant : à chaque image et pour chaque texture, en
 * tout 1 à 2 ms par image dans le fil de l'émulation, qu'elle retardait). */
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
static u32 ntab_vg(const FxPoly *p) {
    int w = p->pg_depth == 0 ? 64 : p->pg_depth == 1 ? 128 : 256, nc = p->pg_depth == 0 ? 16 : p->pg_depth == 1 ? 256 : 0;
    u32 a = vtiles(p->pg_x, p->pg_y, w, 256), b = nc ? vtiles(p->clut_x, p->clut_y, nc, 1) : 0;
    fx_vread++;
    return a > b ? a : b;
}
static u32 ntab_sig(const FxPoly *p) {         /* empreinte de la page brute et de sa palette */
    cl_ns++;
    int w = p->pg_depth == 0 ? 64 : p->pg_depth == 1 ? 128 : 256, nc = p->pg_depth == 0 ? 16 : p->pg_depth == 1 ? 256 : 0;
    u32 h = 2166136261u, h2 = 0;
    for (int y = 0; y < 256; y += 2) {         /* (une ligne sur deux : une texture est chargée d'un bloc) */
        const u16 *row = gpu_vram + ((p->pg_y + y) & 511) * 1024;
        for (int x = 0; x < w; x++) h2 = h2 * 31u + row[(p->pg_x + x) & 1023];
        h = (h ^ h2) * 16777619u;
    }
    for (int i = 0; i < nc; i++) h = (h ^ tx16(p->clut_x + i, p->clut_y)) * 16777619u;
    return h ? h : 1;
}
static void ntab_build(int slot, const FxPoly *p) {
    tune(); fx_nk = P_(NC); cl_nb++;
    static float s[NB * NB][4];
    memset(s, 0, sizeof s);
    for (int v = 0; v < 256; v += 2) for (int u = 0; u < 256; u += 2) {   /* (un texel sur 4 : 16 par bloc, 4 fois moins cher) */
        u16 t = texel(p, u + (v >> 1 & 1), v); if (!t) continue;      /* transparent */
        int r = t & 31, g = (t >> 5) & 31, b = (t >> 10) & 31;
        int mn = r < g ? (r < b ? r : b) : (g < b ? g : b), mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
        if (mx - mn > 10) continue;                     /* couleurs d'une autre texture de la page */
        float *c = s[(v >> 3) * NB + (u >> 3)]; c[0] += r; c[1] += g; c[2] += b; c[3] += 1;
    }
    /* blocs vides (hors des textures de neige) : remplis par leurs voisins, pour l'interpolation au bord ; la moyenne de
     * la page (pm, plus bas) ne compte que les texels lus */
    float ps0 = 0, pn0 = 0;
    for (int k = 0; k < NB * NB; k++) { ps0 += 0.30f * s[k][0] + 0.59f * s[k][1] + 0.11f * s[k][2]; pn0 += s[k][3]; }
    for (int pass = 0; pass < 3; pass++) {
        static float d[NB * NB][4]; memcpy(d, s, sizeof s);
        for (int j = 0; j < NB; j++) for (int i = 0; i < NB; i++) {
            if (s[j * NB + i][3] > 0) continue;
            float a[4] = { 0, 0, 0, 0 };
            static const int N4[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
            for (int k = 0; k < 4; k++) {
                int x = i + N4[k][0], y = j + N4[k][1]; if (x < 0 || y < 0 || x >= NB || y >= NB) continue;
                const float *c = s[y * NB + x]; if (c[3] <= 0) continue;
                for (int q = 0; q < 3; q++) a[q] += c[q] / c[3];
                a[3] += 1;
            }
            if (a[3] > 0) { for (int q = 0; q < 3; q++) d[j * NB + i][q] = a[q] / a[3]; d[j * NB + i][3] = 1; }
        }
        memcpy(s, d, sizeof s);
    }
    /* texel t -> L + nc (t - L), L : niveau local (interpolé entre les blocs). Avant : L rapproché du blanc (nm), la
     * neige ressortait plus claire que dans le jeu (5 à 7 %, 45 % de nuit) et blanche dans les lieux sombres ; rapprochée
     * de la moyenne de la page, plus sombre (10 %, la roche de la page comptait). Le niveau local est celui du jeu. */
    float pm = pn0 > 0 ? ps0 / pn0 : P_(NM);
    for (int k = 0; k < NB * NB; k++) {
        float L[3]; for (int q = 0; q < 3; q++) L[q] = s[k][3] > 0 ? s[k][q] / s[k][3] : pm;
        for (int q = 0; q < 3; q++) fx_nbase[slot][k][q] = L[q];
    }
}
/* case de la texture du polygone (1..NTN), 0 : aucune de libre */
static int ntab_get(const FxPoly *p) {
    u32 now = P->frames;
    int f = -1;
    for (int n = 0; n < NTN; n++) {
        int i = (ntab_mru + n) % NTN; NTab *T = &ntab[i];
        if (T->sig && T->pg_x == p->pg_x && T->pg_y == p->pg_y && T->depth == p->pg_depth && T->clut_x == p->clut_x && T->clut_y == p->clut_y) { f = i; break; }
    }
    if (f >= 0) {
        NTab *T = &ntab[f];
        if (T->chk == now) { T->used = now; ntab_mru = f; return f + 1; }
        T->chk = now;
        u32 vg = ntab_vg(p);
        if (vg <= T->vg) { T->used = now; ntab_mru = f; return f + 1; }   /* rien d'écrit dans la page ni la palette */
        T->vg = vclock;
        u32 sg = ntab_sig(p);
        if (sg == T->sig) { T->used = now; ntab_mru = f; return f + 1; }
        T->sig = 0;                               /* texture changée : l'ancienne case n'est plus trouvée (mais reste lisible) */
        T->used = now;
    }
    /* nouvelle case : la plus anciennement servie, pas dans les dernières images (dessin ou interpolation en cours) */
    int b = -1; u32 bu = 0;
    for (int i = 0; i < NTN; i++) {
        u32 age = now - ntab[i].used;
        if (ntab[i].used && age < 8) continue;
        if (b < 0 || !ntab[i].used || age > bu) { b = i; bu = ntab[i].used ? age : 0xffffffffu; }
    }
    if (b < 0) {                                  /* toutes servies dans les 8 dernières images : la plus ancienne quand même
                                                   * (avant : pas de table, la neige restait celle d'origine, carrés nets) */
        cl_n0++;
        for (int i = 0; i < NTN; i++) { u32 age = now - ntab[i].used; if (b < 0 || age > bu) { b = i; bu = age; } }
    }
    NTab *T = &ntab[b];
    if (prof > 0 && getenv("FX_NTAB")) fprintf(stderr, "ntab %u : case %d page %d,%d prof %d clut %d,%d\n", now, b, p->pg_x, p->pg_y, p->pg_depth, p->clut_x, p->clut_y);
    T->pg_x = p->pg_x; T->pg_y = p->pg_y; T->depth = p->pg_depth; T->clut_x = p->clut_x; T->clut_y = p->clut_y;
    ntab_build(b, p);
    T->sig = ntab_sig(p); T->chk = now; T->used = now; T->vg = vclock; ntab_mru = b;
    return b + 1;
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
    u32 vg = ntab_vg(p);
    if (e->key == k && vg <= e->vg) {
        fx_snow_moy = e->snow ? (u16)(0x8000 | (fx_snow ? ntab_get(p) : 0)) : 0;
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
    /* texture de neige : 0x8000 | case de sa table (0x8000 seul : neige sans table, texture d'origine) */
    fx_snow_moy = snow ? (u16)(0x8000 | (fx_snow ? ntab_get(p) : 0)) : 0;
    return snow;
}
u16 fx_snow_moy;
static int fx_classify_(const FxPoly *p);
/* FX_PROF : temps du classement par image du jeu (fil de l'émulation : il la retarde), tables construites */
int fx_classify(const FxPoly *p) {
    if (prof < 0) prof = getenv("FX_PROF") != 0;
    if (prof <= 0) return fx_classify_(p);
    if (P->frames != cl_f) {
        if (cl_ms > cl_max) cl_max = cl_ms;
        cl_tot += cl_ms; cl_ms = 0; cl_f = P->frames;
        if (++cl_nf >= 200) { fprintf(stderr, "fx classement : %.3f ms par image du jeu, pire %.2f ms, %d tables construites, %d empreintes, %d polygones par image\n", cl_tot / cl_nf, cl_max, cl_nb, cl_ns, cl_nc / cl_nf); cl_nf = 0; cl_nc = 0; cl_tot = cl_max = 0; cl_nb = cl_ns = 0; }
    }
    cl_nc++; double t0 = now_ms(); int r = fx_classify_(p); cl_ms += now_ms() - t0; return r;
}
static int fx_classify_(const FxPoly *p) {
    fx_snow_moy = 0;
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
    free(g->w); free(g->info); free(g->sh); g->w = 0; g->info = 0; g->sh = 0; g->S = 0;
    size_t n = (size_t)1024 * S * 512 * S;
    g->w = calloc(n, sizeof *g->w); g->info = calloc(n, sizeof *g->info); g->sh = calloc(n, 1);
    if (!g->w || !g->info || !g->sh) { free(g->w); free(g->info); free(g->sh); g->w = 0; g->info = 0; g->sh = 0; return 0; }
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
static void perm_init(void), inv_init(void);
void fx_begin(const u16 *buf, int S) {
    fx_cur = 0; fx_hp = gpu_hproj();
    if (prof < 0) prof = getenv("FX_PROF") != 0;
    if (prof) pr_t0 = now_ms();
    if (!(fx_snow || fx_light || fx_speed) || S < 2) return;
    tune(); perm_init(); inv_init();
    fx_step = S >= 3 ? 1.5f : 1;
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
void fx_end(void) { fx_cur = 0; if (prof > 0) { double d = now_ms() - pr_t0; pr_draw += d; ab_d += d; pr_nd++; } }
void fx_clear_rect(const u16 *buf, int S, int x, int y, int w, int h) {
    FxG *g = g_for(buf);
    if (g) g->gen++;
    if (g && g->w && g->S == S) g_clear(g, x, y, w, h);
}

/* ------------------------------------------------------------------ bruit */
static inline u32 hsh(int i, int j, u32 s) {
    u32 h = (u32)i * 0x8da6b343u ^ (u32)j * 0xd8163841u ^ s * 0xcb1ab31fu;
    h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
    return h;
}
static inline float h01(u32 h) { return (float)(h >> 8) * (1.0f / 16777216.0f); }
/* versions rapides (floorf et log2f sont des appels de bibliothèque sans SSE4.1) */
static inline int ifloor(float x) { int i = (int)x; return i - (x < (float)i); }
static inline float flog2(float x) {           /* x > 0 ; écart < 0,005 */
    union { float f; u32 u; } v = { x };
    float m = (float)(v.u & 0x7fffff) * (1.0f / 8388608.0f);
    return (float)((int)((v.u >> 23) & 255) - 127) + m * (1.3466f - 0.3466f * m);
}
static inline float fexp2(float x) {           /* 2^x (x > -126) ; écart < 0,2 % */
    int i = ifloor(x); float f = x - (float)i;
    union { float f; u32 u; } v = { 1 + f * (0.6565f + 0.3435f * f) };
    v.u += (u32)i << 23; return v.f;
}
/* table de permutation (1024 cases) : hachage des coins du bruit, bien moins cher que hsh (période 1024 cases) */
static u16 PERM[1024]; static float PV[1024];
static void perm_init(void) {
    static int done; if (done) return; done = 1;
    for (int i = 0; i < 1024; i++) PERM[i] = (u16)i;
    u32 x = 0x9e3779b9u;
    for (int i = 1023; i > 0; i--) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; int j = (int)(x % (u32)(i + 1)); u16 t = PERM[i]; PERM[i] = PERM[j]; PERM[j] = t; }
    for (int i = 0; i < 1024; i++) PV[i] = h01(hsh(i, 7, 3));
}
/* bruit de valeurs lissé (0..1) et ses dérivées */
static inline float vnoise(float x, float y, u32 s, float *gx, float *gy) {
    int ix = ifloor(x) + (int)s * 97, iy = ifloor(y); float u = x - (float)(ix - (int)s * 97), v = y - (float)iy;
    int p0 = PERM[ix & 1023], p1 = PERM[(ix + 1) & 1023];
    float a = PV[PERM[(p0 + iy) & 1023]], b = PV[PERM[(p1 + iy) & 1023]], c = PV[PERM[(p0 + iy + 1) & 1023]], d = PV[PERM[(p1 + iy + 1) & 1023]];
    float su = u * u * (3 - 2 * u), sv = v * v * (3 - 2 * v), k = a - b - c + d;
    if (gx) { *gx = 6 * u * (1 - u) * ((b - a) + k * sv); *gy = 6 * v * (1 - v) * ((c - a) + k * su); }
    return a + (b - a) * su + (c - a) * sv + k * su * sv;
}
/* bruit de gradient (Perlin) et ses dérivées ; environ -0,7..0,7 */
static const float GD[16][2] = { { 1, 0 }, { .924f, .383f }, { .707f, .707f }, { .383f, .924f }, { 0, 1 }, { -.383f, .924f }, { -.707f, .707f }, { -.924f, .383f },
                                 { -1, 0 }, { -.924f, -.383f }, { -.707f, -.707f }, { -.383f, -.924f }, { 0, -1 }, { .383f, -.924f }, { .707f, -.707f }, { .924f, -.383f } };
static inline float pnoise(float x, float y, u32 s, float *gx, float *gy) {
    int ix = ifloor(x), iy = ifloor(y); float X = x - (float)ix, Y = y - (float)iy;
    ix += (int)s * 97;
    int p0 = PERM[ix & 1023], p1 = PERM[(ix + 1) & 1023];
    const float *g00 = GD[PERM[(p0 + iy) & 1023] & 15], *g10 = GD[PERM[(p1 + iy) & 1023] & 15], *g01 = GD[PERM[(p0 + iy + 1) & 1023] & 15], *g11 = GD[PERM[(p1 + iy + 1) & 1023] & 15];
    float a = g00[0] * X + g00[1] * Y, b = g10[0] * (X - 1) + g10[1] * Y, c = g01[0] * X + g01[1] * (Y - 1), d = g11[0] * (X - 1) + g11[1] * (Y - 1);
    float u = X * X * X * (X * (X * 6 - 15) + 10), v = Y * Y * Y * (Y * (Y * 6 - 15) + 10);
    float du = 30 * X * X * (X * (X - 2) + 1), dv = 30 * Y * Y * (Y * (Y - 2) + 1), k = a - b - c + d;
    *gx = g00[0] + (g10[0] - g00[0]) * u + (g01[0] - g00[0]) * v + (g00[0] - g10[0] - g01[0] + g11[0]) * u * v + du * ((b - a) + k * v);
    *gy = g00[1] + (g10[1] - g00[1]) * u + (g01[1] - g00[1]) * v + (g00[1] - g10[1] - g01[1] + g11[1]) * u * v + dv * ((c - a) + k * u);
    return a + (b - a) * u + (c - a) * v + k * u * v;
}
static inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
/* part visible d'un détail de taille c quand un pixel couvre fp : 1 au-dessus de 2 pixels, 0 au-dessous d'un */
static inline float vis(float c, float fp) { return clampf(c / fp - 1.0f, 0, 1); }

/* ------------------------------------------------------------------ triangles */
static inline void cross3(const double a[3], const double b[3], double o[3]) { o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0]; }
static inline double dot3(const double a[3], const double b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

/* vecteur de la caméra -> vecteur du modèle : x dV1 + y dV2 + z sc nv = r (règle de Cramer) */
typedef struct { double dV1[3], dV2[3], cs[3], dM1[3], dM2[3], nm[3], c23[3], c31[3], c12[3], det; } Frame;
static void to_model(const Frame *f, const double r[3], double o[3]) {
    double a = dot3(r, f->c23) / f->det, b = dot3(r, f->c31) / f->det, g = dot3(r, f->c12) / f->det;
    for (int c = 0; c < 3; c++) o[c] = a * f->dM1[c] + b * f->dM2[c] + g * f->nm[c];
}

/* passages caméra -> modèle (matrice 3 x 3, lignes) des derniers triangles cohérents de l'image du jeu en cours */
typedef struct { double L[9], sc; u32 tag; } FxMap;
static FxMap maps[8]; static int nmaps;
static inline void mapv(const double L[9], const double v[3], double o[3]) {
    for (int r = 0; r < 3; r++) o[r] = L[r * 3] * v[0] + L[r * 3 + 1] * v[1] + L[r * 3 + 2] * v[2];
}
/* Morceaux du décor. Le sol est fait de morceaux qui ont chacun leur origine (même orientation, échelle 1 ou 0,5) : le
 * bruit pris dans les coordonnées de chaque morceau changeait d'un coup à leurs raccords (coutures : grain, relief et
 * paillettes décalés d'un morceau à l'autre). Chaque triangle note la position de la caméra dans son morceau (pc, en
 * unités de la caméra) ; un point du morceau est à W - pc + sc m dans un repère commun, W étant la position de la
 * caméra dans ce repère : la même pour tous les morceaux d'une image. W est suivi d'une image à l'autre : un morceau
 * déjà vu à l'image précédente (même échelle, caméra déplacée de moins de PC_TOL) ne bouge pas dans le repère commun,
 * donc W avance comme la caméra dans ce morceau. Le bruit reste collé au décor et continu d'un morceau à l'autre. */
#define PC_TOL 600.0
typedef struct { double oc[3], sc; } FxPc;
static FxPc pcur[64], pprev[64]; static int npcur, npprev, pc_known; static u32 pc_tag = 0xffffffffu;
static double pc_W[3], pc_ring[64][3];         /* W courant ; W de chaque image notée (lu au dessin) */
static void piece_note(FxV *v0, const double oc[3], double sc, u32 tag) {
    if (tag != pc_tag) {                       /* nouvelle image du jeu */
        memcpy(pprev, pcur, sizeof *pcur * npcur); npprev = npcur; npcur = 0; pc_tag = tag; pc_known = 0;
        memcpy(pc_ring[tag & 63], pc_W, sizeof pc_W);
    }
    int f = -1;
    for (int i = 0; i < npcur; i++) {
        const FxPc *q = &pcur[i]; double dx = oc[0] - q->oc[0], dy = oc[1] - q->oc[1], dz = oc[2] - q->oc[2];
        if (fabs(sc - q->sc) < 1e-3 * sc && dx * dx + dy * dy + dz * dz < 4) { f = i; break; }
    }
    if (f < 0 && npcur < 64) {
        FxPc *q = &pcur[npcur++]; memcpy(q->oc, oc, sizeof q->oc); q->sc = sc;
        if (!pc_known) {                       /* le premier morceau déjà vu donne le déplacement de la caméra */
            int b = -1; double bd = PC_TOL * PC_TOL;
            for (int i = 0; i < npprev; i++) {
                const FxPc *r = &pprev[i]; if (fabs(sc - r->sc) >= 1e-3 * sc) continue;
                double dx = oc[0] - r->oc[0], dy = oc[1] - r->oc[1], dz = oc[2] - r->oc[2], d = dx * dx + dy * dy + dz * dz;
                if (d < bd) { bd = d; b = i; }
            }
            if (b >= 0) {
                for (int c = 0; c < 3; c++) pc_W[c] += oc[c] - pprev[b].oc[c];
                memcpy(pc_ring[tag & 63], pc_W, sizeof pc_W); pc_known = 1;
                if (P_(DBG) == 13) fprintf(stderr, "W %u : %.1f %.1f %.1f (camera %.1f)\n", tag, pc_W[0], pc_W[1], pc_W[2], sqrt(bd));
            }
        }
    }
    for (int c = 0; c < 3; c++) v0->pc[c] = (float)oc[c];
    v0->ps = (int)(tag & 63) + 1;
}
/* repère commun : décalage du triangle (fx_tri_begin) */
static int piece_off(const FxV *v0, float o[3]) {
    if (!v0->ps) return 0;
    const double *W = pc_ring[v0->ps - 1];
    for (int c = 0; c < 3; c++) o[c] = (float)(W[c] - v0->pc[c]);
    return 1;
}
void fx_fix(FxV *v0, FxV *v1, FxV *v2, u32 tag) {
    FxV *v[3] = { v0, v1, v2 };
    if (!(v0->ok && v1->ok && v2->ok)) return;
    double V[3][3], M[3][3];
    for (int k = 0; k < 3; k++) { V[k][0] = v[k]->vx; V[k][1] = v[k]->vy; V[k][2] = v[k]->vz; for (int c = 0; c < 3; c++) M[k][c] = v[k]->m[c]; }
    double a[3], b[3], am[3], bm[3], e3v[3], e3m[3], nv[3], nm[3];
    for (int c = 0; c < 3; c++) { a[c] = V[1][c] - V[0][c]; b[c] = V[2][c] - V[0][c]; am[c] = M[1][c] - M[0][c]; bm[c] = M[2][c] - M[0][c]; e3v[c] = b[c] - a[c]; e3m[c] = bm[c] - am[c]; }
    cross3(a, b, nv); cross3(am, bm, nm);
    double lv = sqrt(dot3(nv, nv)), lm = sqrt(dot3(nm, nm));
    int consistent = 0; double sc = 0;
    if (lv > 1e-6 && lm > 1e-6) {
        sc = sqrt(lv / lm);
        double r1 = sqrt(dot3(a, a) / (dot3(am, am) + 1e-9)), r2 = sqrt(dot3(b, b) / (dot3(bm, bm) + 1e-9)), r3 = sqrt(dot3(e3v, e3v) / (dot3(e3m, e3m) + 1e-9));
        consistent = fabs(r1 / sc - 1) <= 0.04 && fabs(r2 / sc - 1) <= 0.04 && fabs(r3 / sc - 1) <= 0.04;
    }
    if (consistent) {
        double emax = sqrt(fmax(dot3(a, a), fmax(dot3(b, b), dot3(e3v, e3v))));
        if (emax < P_(EMIN)) return;
        /* L : a -> am, b -> bm, nv -> sc nm (vue = sc R modèle, donc L = R^T / sc) */
        double c23[3], c31[3], c12[3]; cross3(b, nv, c23); cross3(nv, a, c31); cross3(a, b, c12);
        double det = dot3(a, c23); if (fabs(det) < 1e-9) return;
        FxMap m; m.tag = tag; m.sc = sc;
        for (int r = 0; r < 3; r++) for (int k = 0; k < 3; k++)
            m.L[r * 3 + k] = (am[r] * c23[k] + bm[r] * c31[k] + sc * nm[r] * c12[k]) / det;
        { double mv[3] = { -V[0][0], -V[0][1], -V[0][2] }, o[3], oc[3]; mapv(m.L, mv, o);
          for (int c = 0; c < 3; c++) oc[c] = sc * (M[0][c] + o[c]);
          piece_note(v0, oc, sc, tag); }
        for (int i = 0; i < nmaps; i++) if (maps[i].tag == tag) {      /* déjà connu (même morceau, même caméra) */
            double d = 0; for (int k = 0; k < 9; k++) d = fmax(d, fabs(maps[i].L[k] - m.L[k]));
            if (d < 0.01 / sc) { if (i) { FxMap t = maps[i]; memmove(maps + 1, maps, sizeof *maps * i); maps[0] = t; } return; }
        }
        memmove(maps + 1, maps, sizeof *maps * (nmaps < 8 ? nmaps : 7));
        maps[0] = m; if (nmaps < 8) nmaps++;
        return;
    }
    /* à cheval : un sommet de référence et au moins un autre dans le même repère (passage connu) ; le reste est refait */
    for (int i = 0; i < nmaps; i++) {
        if (maps[i].tag != tag) continue;
        for (int an = 0; an < 3; an++) {
            double pr[3][3]; int ok[3] = { 0, 0, 0 }, nok = 0;
            for (int j = 0; j < 3; j++) {
                if (j == an) continue;
                double d[3] = { V[j][0] - V[an][0], V[j][1] - V[an][1], V[j][2] - V[an][2] }, o[3];
                mapv(maps[i].L, d, o);
                double e = 0, l = sqrt(dot3(o, o));
                for (int c = 0; c < 3; c++) { pr[j][c] = M[an][c] + o[c]; e += (pr[j][c] - M[j][c]) * (pr[j][c] - M[j][c]); }
                if (sqrt(e) < 0.03 * l + 1.5) { ok[j] = 1; nok++; }
            }
            if (!nok) continue;
            for (int j = 0; j < 3; j++) if (j != an && !ok[j]) for (int c = 0; c < 3; c++) v[j]->m[c] = (float)pr[j][c];
            { double mv[3] = { -V[an][0], -V[an][1], -V[an][2] }, o[3], oc[3]; mapv(maps[i].L, mv, o);
              for (int c = 0; c < 3; c++) oc[c] = maps[i].sc * (M[an][c] + o[c]);
              piece_note(v0, oc, maps[i].sc, tag); }
            return;
        }
    }
}

void fx_tri_begin(FxTri *t, const float z[3], const FxV *v[3], int mat, const s64 w[3], const s64 A[3], const s64 B[3], double inv, int S) {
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
    if (P_(DBG) == 4 && mat != 1) t->info = FX_3D | FX_SNOW | 0x20;
    if (P_(DBG) == 6 && P->frames >= (u32)P_(DBF) && (z[0] > 12000 || z[1] > 12000 || z[2] > 12000) && v[0]->ok && v[1]->ok && v[2]->ok) {
        double e = 0; for (int i = 0; i < 3; i++) { int j = (i + 1) % 3; double dx = v[i]->vx - v[j]->vx, dy = v[i]->vy - v[j]->vy, dz = v[i]->vz - v[j]->vz; e = fmax(e, sqrt(dx * dx + dy * dy + dz * dz)); }
        fprintf(stderr, "loin mat=%d z=%.0f %.0f %.0f emax=%.0f V0=(%.0f %.0f) M0=(%.0f %.0f %.0f)\n", mat, z[0], z[1], z[2], e, v[0]->vx, v[0]->vy, v[0]->m[0], v[0]->m[1], v[0]->m[2]);
    }
    /* échelle modèle -> caméra : le rider et ce qu'il porte (planche blanche, gerbes) sont à ~0,17, le décor à 0,5..1 */
    int obj = 0;
    if (v[0]->ok && v[1]->ok && v[2]->ok) {
        double a[3] = { v[1]->vx - v[0]->vx, v[1]->vy - v[0]->vy, v[1]->vz - v[0]->vz }, b[3] = { v[2]->vx - v[0]->vx, v[2]->vy - v[0]->vy, v[2]->vz - v[0]->vz };
        double am[3], bm[3], nv[3], nm[3];
        for (int c = 0; c < 3; c++) { am[c] = v[1]->m[c] - v[0]->m[c]; bm[c] = v[2]->m[c] - v[0]->m[c]; }
        cross3(a, b, nv); cross3(am, bm, nm);
        double lv = dot3(nv, nv), lm = dot3(nm, nm);
        if (lm > 1e-9 && lv < lm * P_(SCO) * P_(SCO) * P_(SCO) * P_(SCO)) { obj = 1; t->info |= FX_OBJ; }
    }
    if (mat != 1 || !fx_snow) return;
    /* neige sans relief possible (pas un sol, sommets de morceaux différents, objet du rider) : couleur de la neige
     * seulement, ombrage neutre, pour ne pas ressortir plus clair que la neige voisine */
    t->info = FX_3D | FX_SNOW | (obj ? FX_OBJ : 0) | (P_(DBG) == 11 ? 50 : 128);
    if (!(v[0]->ok && v[1]->ok && v[2]->ok) || fx_hp < 1 || obj) return;
    /* positions dans la caméra (V) et dans le modèle (M) */
    double V[3][3], M[3][3]; Frame f;
    for (int k = 0; k < 3; k++) { V[k][0] = v[k]->vx; V[k][1] = v[k]->vy; V[k][2] = v[k]->vz; for (int c = 0; c < 3; c++) M[k][c] = v[k]->m[c]; }
    double nv[3], e3v[3], e3m[3];
    for (int c = 0; c < 3; c++) { f.dV1[c] = V[1][c] - V[0][c]; f.dV2[c] = V[2][c] - V[0][c]; f.dM1[c] = M[1][c] - M[0][c]; f.dM2[c] = M[2][c] - M[0][c]; e3v[c] = f.dV2[c] - f.dV1[c]; e3m[c] = f.dM2[c] - f.dM1[c]; }
    cross3(f.dV1, f.dV2, nv); cross3(f.dM1, f.dM2, f.nm);
    double lv = sqrt(dot3(nv, nv)), lm = sqrt(dot3(f.nm, f.nm));
    if (lv < 1e-6 || lm < 1e-6) return;
    double sc = sqrt(lv / lm);                    /* échelle modèle -> caméra */
    /* les deux repères doivent se correspondre (même forme à l'échelle près) : sinon un sommet vient d'ailleurs (sol
     * redécoupé par le processeur dans l'espace de la caméra, mauvais candidat parmi les sommets d'un même pixel) */
    double r1 = sqrt(dot3(f.dV1, f.dV1) / (dot3(f.dM1, f.dM1) + 1e-9)), r2 = sqrt(dot3(f.dV2, f.dV2) / (dot3(f.dM2, f.dM2) + 1e-9)), r3 = sqrt(dot3(e3v, e3v) / (dot3(e3m, e3m) + 1e-9));
    if (fabs(r1 / sc - 1) > 0.04 || fabs(r2 / sc - 1) > 0.04 || fabs(r3 / sc - 1) > 0.04) {
        if (P_(DBG) == 3) t->info = FX_3D | FX_SNOW | 0x10;
        if (P_(DBG) == 2 && P->frames >= (u32)P_(DBF)) fprintf(stderr, "%u incoherent : r=%.3f %.3f %.3f sc=%.3f V0=(%.0f %.0f %.0f) V1=(%.0f %.0f %.0f) V2=(%.0f %.0f %.0f) M0=(%.0f %.0f %.0f) M1=(%.0f %.0f %.0f) M2=(%.0f %.0f %.0f)\n",
            P->frames, r1, r2, r3, sc, V[0][0], V[0][1], V[0][2], V[1][0], V[1][1], V[1][2], V[2][0], V[2][1], V[2][2], M[0][0], M[0][1], M[0][2], M[1][0], M[1][1], M[1][2], M[2][0], M[2][1], M[2][2]);
        return;
    }
    /* une surface du décor : grande (pas le casque blanc du rider) ; sols, pentes et parois enneigées (le ciel est
     * écarté plus haut) */
    double emax = sqrt(fmax(dot3(f.dV1, f.dV1), fmax(dot3(f.dV2, f.dV2), dot3(e3v, e3v))));
    if (dot3(nv, V[0]) > 0) for (int c = 0; c < 3; c++) { nv[c] = -nv[c]; f.nm[c] = -f.nm[c]; }   /* normale vers la caméra */
    for (int c = 0; c < 3; c++) { nv[c] /= lv; f.nm[c] /= lm; }
    if (emax < P_(EMIN)) {
        if (P_(DBG) == 3) t->info = FX_3D | FX_SNOW | 0x30;
        if (P_(DBG) == 2 && P->frames >= (u32)P_(DBF)) fprintf(stderr, "%u exclu : nv=(%.2f %.2f %.2f) emax=%.0f sc=%.3f z=%.0f %.0f %.0f\n", P->frames, nv[0], nv[1], nv[2], emax, sc, z[0], z[1], z[2]);
        return;
    }
    /* paroi (plus raide que 60 degrés : la verticale du monde est l'axe y du modèle du décor) : roche grise prise pour de
     * la neige à ses texels (canyons) ; ni relief ni paillettes, et pas la couleur de la neige */
    if (fabs(f.nm[1]) < P_(WALL)) { t->info = P_(DBG) == 11 ? FX_3D | FX_SNOW | 15 : FX_3D; return; }
    for (int c = 0; c < 3; c++) f.cs[c] = sc * nv[c];
    cross3(f.dV2, f.cs, f.c23); cross3(f.cs, f.dV1, f.c31); cross3(f.dV1, f.dV2, f.c12);
    f.det = dot3(f.dV1, f.c23);
    if (fabs(f.det) < 1e-9) return;
    /* caméra (origine de son espace) et soleil (fixé par rapport à la caméra), dans le modèle */
    double r[3] = { -V[0][0], -V[0][1], -V[0][2] }, o[3];
    to_model(&f, r, o);
    /* Relief, paillettes et taille d'un pixel sur la surface sont calculés autour de la verticale (côté caméra), la même
     * pour tous les triangles : avec la normale de chaque triangle, l'ombrage du relief, le fondu des détails (taille
     * d'un pixel vu en biais) et les paillettes changeaient d'un coup d'un triangle à l'autre (traits le long des
     * arêtes du sol). L'ombrage propre de chaque triangle reste celui du jeu (couleurs des sommets). */
    for (int c = 0; c < 3; c++) { t->c[c] = (float)(M[0][c] + o[c]); t->n[c] = c == 1 ? (f.nm[1] < 0 ? -1.0f : 1.0f) : 0.0f; }
    double lw[3] = { P_(LX), P_(LY), P_(LZ) };
    to_model(&f, lw, o);
    double lo = sqrt(dot3(o, o)); if (lo < 1e-9) return;
    for (int c = 0; c < 3; c++) t->L[c] = (float)(o[c] / lo);
    /* plan du bruit : le plan horizontal du modèle (x, z) pour tous (les parois sont écartées plus haut) : avant, le plan
     * le plus proche de chaque triangle, qui pouvait changer d'un triangle à l'autre sur une pente (couture) */
    for (int k = 0; k < 3; k++) {
        double a0 = M[0][k] * q[0], a1 = M[1][k] * q[1], a2 = M[2][k] * q[2];
        t->m0[k] = (w[0] * a0 + w[1] * a1 + w[2] * a2) * inv;
        t->mx[k] = (A[0] * a0 + A[1] * a1 + A[2] * a2) * inv;
        t->my[k] = (B[0] * a0 + B[1] * a1 + B[2] * a2) * inv;
    }
    t->k = (float)sc;
    if (!piece_off(v[0], t->o)) t->o[0] = t->o[1] = t->o[2] = 0;
    t->fpk = (float)(1.0 / (fx_hp * S));
    t->mode = 2;
    if (P_(DBG) == 2) {
        static int nd; if (P->frames >= (u32)P_(DBF) && nd++ % 37 == 0 && nd < 3000) fprintf(stderr, "%u neige : n=(%.2f %.2f %.2f) nv=(%.2f %.2f %.2f) L=(%.2f %.2f %.2f) M0=(%.0f %.0f %.0f) emax=%.0f sc=%.3f z=%.0f\n",
            P->frames, f.nm[0], f.nm[1], f.nm[2], nv[0], nv[1], nv[2], t->L[0], t->L[1], t->L[2], M[0][0], M[0][1], M[0][2], emax, sc, z[0]);
    }
}

/* ombrage et paillettes d'un pixel de neige ; q = 1/z au pixel. Tailles en unités de la caméra. */
enum { NO = 10 };                               /* tailles : référence x 3^(k - 3), k = 0..9 */
static float ihs[NO], igs[NO], lhs0, lgs0;     /* 1 / tailles du relief et du grain ; log2 de la plus petite */
static float RC[NO], RSN[NO];                  /* rotation de chaque taille (les motifs ne s'alignent pas) */
#define L3 1.5849625f                          /* log2(3) */
static void inv_init(void) {
    for (int o = 0; o < NO; o++) {
        float m = powf(3.0f, (float)(o - 3));
        ihs[o] = 1 / (P_(RH) * m); igs[o] = 1 / (P_(GS) * m);
        RC[o] = cosf(o * 2.3999632f); RSN[o] = sinf(o * 2.3999632f);
    }
    lhs0 = log2f(P_(RH)) - 3 * L3; lgs0 = log2f(P_(GS)) - 3 * L3;
}
/* cv^0,75 : un pixel vu en biais couvre plus de surface (1/cv dans un sens) ; un peu moins pour garder du détail */
static inline float anis(float cv) { return sqrtf(cv * sqrtf(cv)); }
/* ce qui ne dépend que du regard (direction de l'œil, taille d'un pixel sur la surface, demi-vecteur du reflet) : varie
 * lentement, calculé une fois par bloc de 4 pixels d'une ligne (au centre du bloc) */
typedef struct { float Hh[3], fpe, lf, lfp; } FxView;
static void snow_view(const FxTri *t, double q, double dx, double dy, FxView *o) {
    double iz = 1.0 / q;
    float V[3];
    for (int k = 0; k < 3; k++) V[k] = t->c[k] - (float)((t->m0[k] + t->mx[k] * dx + t->my[k] * dy) * iz);
    float dl = sqrtf(V[0] * V[0] + V[1] * V[1] + V[2] * V[2]); if (dl < 1e-3f) dl = 1e-3f;
    { float il = 1 / dl; V[0] *= il; V[1] *= il; V[2] *= il; }
    const float *n = t->n, *L = t->L;
    (void)n;
    /* taille d'un pixel (ou d'un bloc) sur la surface, allongée en biais : tirée des dérivées à l'écran des coordonnées
     * du bruit (plan x, z du triangle, exactes) ; petit côté^0,25 x grand côté^0,75 (un peu moins que le grand côté : on
     * garde du détail en biais). Avant : de la position de la caméra estimée pour chaque triangle, qui variait d'un
     * triangle à l'autre ; vue en biais, la taille faisait des sauts (fondu du détail différent de part et d'autre
     * des arêtes). */
    {
        double a0 = (t->m0[0] + t->mx[0] * dx + t->my[0] * dy) * iz, b0 = (t->m0[2] + t->mx[2] * dx + t->my[2] * dy) * iz;
        double ax = (t->mx[0] - a0 * t->qx) * iz, bx = (t->mx[2] - b0 * t->qx) * iz, ay = (t->my[0] - a0 * t->qy) * iz, by = (t->my[2] - b0 * t->qy) * iz;
        float lx = (float)(ax * ax + bx * bx), ly = (float)(ay * ay + by * by), l1 = lx > ly ? lx : ly, l0 = lx > ly ? ly : lx;
        /* (en log2 : l0^(1/8) l1^(3/8) k fx_step, sans racines) */
        float lf = (flog2(l0 > 1e-12f ? l0 : 1e-12f) + 3 * flog2(l1 > 1e-12f ? l1 : 1e-12f)) * 0.125f + flog2(t->k * fx_step);
        o->lfp = lf > -13.3f ? lf : -13.3f; o->fpe = fexp2(o->lfp);
    }
    float H[3] = { L[0] + V[0], L[1] + V[1], L[2] + V[2] };
    float il = 1 / sqrtf(H[0] * H[0] + H[1] * H[1] + H[2] * H[2]);
    for (int k = 0; k < 3; k++) o->Hh[k] = H[k] * il;
    o->lf = fmaxf(o->lfp + flog2(3.0f / P_(CS)), 0);
}
static u32 snow_px(const FxTri *t, const FxView *w, double q, double dx, double dy);
u32 fx_snow_px(const FxTri *t, double q, int dx, int dy) {
    FxView w; snow_view(t, q, dx, dy, &w);
    return snow_px(t, &w, q, dx, dy);
}
static u32 snow_px(const FxTri *t, const FxView *w, double q, double dx, double dy) {
    if (P_(DBG) == 11) return FX_3D | FX_SNOW | 128;
    if (P_(DBG) == 1) return FX_3D | FX_SNOW | 0xff00 | 40;
    double iz = 1.0 / q;                         /* (en double : m/z est grand devant sa variation d'un pixel) */
    float a = (float)((t->m0[0] + t->mx[0] * dx + t->my[0] * dy) * iz * t->k + t->o[0]);   /* (repère commun aux morceaux) */
    float b = (float)((t->m0[2] + t->mx[2] * dx + t->my[2] * dy) * iz * t->k + t->o[2]);
    const float *n = t->n, *L = t->L;
    float fpe = w->fpe;
    if (P_(DBG) == 14) { int v = 64 + (int)(16 * w->lfp); return FX_3D | FX_SNOW | (u32)(v < 0 ? 0 : v > 255 ? 255 : v); }
    if (P_(DBG) == 10) return FX_3D | FX_SNOW | (((ifloor(a * (1 / 40.0f)) + ifloor(b * (1 / 40.0f))) & 1) ? 100u : 150u);
    /* relief : surface de hauteur faite des tailles de bruit (chacune tournée) qui font à l'écran entre 2^rx et
     * 3^rm x 2^rx pixels : fondu sur un facteur 3 à chaque bout (en log), rm - 1 tailles pleines en tout à toute distance ;
     * sa pente incline la normale, éclairée par le soleil et par le ciel */
    float gx = 0, gy = 0;
    {
        float x0 = lhs0 - w->lfp - P_(RX);              /* (log2 de la taille à l'écran de la plus petite) - rx */
        int k0 = -ifloor(x0 * (1 / L3)); if (k0 < 0) k0 = 0;   /* (plafond ; ceilf est un appel de bibliothèque) */
        int rm = (int)P_(RM);
        for (int o = k0; o < k0 + rm && o < NO; o++) {
            float x = x0 + o * L3, wo = x < L3 ? x * (1 / L3) : x > (rm - 1) * L3 ? rm - x * (1 / L3) : 1;
            if (wo <= 0) continue;
            float ra = (a * RC[o] - b * RSN[o]) * ihs[o], rb = (a * RSN[o] + b * RC[o]) * ihs[o], hx, hy;
            pnoise(ra + 17.3f * o, rb - 5.1f * o, 21 + o, &hx, &hy);
            float k = wo * P_(RP) * 1.6f;
            gx += k * (hx * RC[o] + hy * RSN[o]); gy += k * (-hx * RSN[o] + hy * RC[o]);
        }
    }
    /* (normale du relief autour de la verticale n = (0, ±1, 0) : axes du plan x et z) */
    float nn[3] = { -gx, n[1], -gy };
    { float il = 1 / sqrtf(nn[0] * nn[0] + nn[1] * nn[1] + nn[2] * nn[2]); nn[0] *= il; nn[1] *= il; nn[2] *= il; }
    float l0 = n[1] * L[1], l1 = nn[0] * L[0] + nn[1] * L[1] + nn[2] * L[2];
    if (l0 < 0) l0 = 0; if (l1 < 0) l1 = 0;
    float am = P_(AMB), shade = (am + (1 - am) * l1) / (am + (1 - am) * l0);
    /* grain : blancheur qui varie un peu d'un grain à l'autre ; une taille pleine à la fois (2^gx à 9 x 2^gx pixels) */
    {
        float x0 = lgs0 - w->lfp - P_(GX);
        int k0 = -ifloor(x0 * (1 / L3)); if (k0 < 0) k0 = 0;   /* (plafond ; ceilf est un appel de bibliothèque) */
        float gr = 0;
        for (int o = k0; o < k0 + 2 && o < NO; o++) {
            float x = x0 + o * L3, wo = x < L3 ? x * (1 / L3) : 2 - x * (1 / L3);
            if (wo <= 0) continue;
            gr += wo * (vnoise(a * igs[o] + 31.7f * o, b * igs[o], 11 + o, 0, 0) - 0.5f);
        }
        shade *= 1 + P_(GA) * 2 * gr;
    }
    shade = clampf(shade, P_(SMN), P_(SMX));
    /* paillettes : un cristal par cellule (au hasard), qui brille quand sa facette renvoie le soleil vers l'œil ;
     * cellules plus grandes au loin (au moins 3 pixels), deux tailles mélangées */
    const float *Hh = w->Hh;
    float spark = 0, c0 = P_(CS), sl = P_(SL), st = P_(ST), sd = P_(SD);
    float lf = w->lf; int lv0 = (int)lf; float fr = lf - lv0;
    for (int lv = 0; lv < 2; lv++) {
        float wl = lv ? fr : 1 - fr; if (wl <= 0.001f) continue;
        int Lv = lv0 + lv; float c = c0 * (float)(1 << Lv);
        float ic = 1 / c; int ci = ifloor(a * ic), cj = ifloor(b * ic); float fa = (float)ci, fb = (float)cj;
        u32 h = hsh(ci, cj, 101 + (u32)Lv * 7919u);
        if (h01(h) > sd) continue;
        u32 h2 = hsh(ci, cj, 202 + (u32)Lv * 7919u), h3 = hsh(ci, cj, 303 + (u32)Lv * 7919u);
        float px = (fa + 0.2f + 0.6f * h01(h2)) * c, py = (fb + 0.2f + 0.6f * h01(h3)) * c;
        float r = fmaxf(0.75f * fpe, 0.05f * c), d2 = ((a - px) * (a - px) + (b - py) * (b - py)) / (r * r);
        if (d2 >= 4) continue;                  /* jusqu'à 2 rayons : halo (la lumière du cristal bave un peu autour) */
        float sx = (h01(h2 * 2654435761u + 1) * 2 - 1) * st, sy = (h01(h3 * 2246822519u + 7) * 2 - 1) * st;
        float fn[3] = { nn[0] + sx, nn[1], nn[2] + sy };
        float l = sqrtf(fn[0] * fn[0] + fn[1] * fn[1] + fn[2] * fn[2]);
        float g = (fn[0] * Hh[0] + fn[1] * Hh[1] + fn[2] * Hh[2]) / l;
        if (g <= sl) continue;
        float lobe = (g - sl) / (1 - sl); lobe = lobe * lobe * (3 - 2 * lobe);
        float spot = d2 < 1 ? 1.3f * (1 - d2) * (1 - d2) + 0.3f : 0.3f * (4 - d2) * (4 - d2) * (1 / 9.0f);
        spark += wl * spot * lobe * (0.45f + 0.55f * h01(h * 747796405u));
    }
    spark *= P_(SI);
    int si = (int)(shade * 128 + 0.5f); si = si < 0 ? 0 : si > 255 ? 255 : si;
    int sp = (int)(spark * 255 + 0.5f); sp = sp > 255 ? 255 : sp;
    return FX_3D | FX_SNOW | (u32)sp << 8 | (u32)si;
}

/* ------------------------------------------------------------------ neige différée */
#define ARN 16384
static FxTri *ar[FX_TR]; static int dn[FX_TR], an[FX_TR], bx0[FX_TR], by0[FX_TR], bx1[FX_TR], by1[FX_TR];   /* par tranche (gpu_rows) */
void fx_defer(FxTri *f, int t, int X1, int Y1, int X2, int Y2) {
    if (f->mode != 2 || t < 0 || t >= FX_TR) return;
    if (dn[t] >= an[t] && an[t] < ARN) {          /* place agrandie au besoin (jusqu'à ARN) */
        int nc = an[t] ? an[t] * 2 : 1024; FxTri *na = realloc(ar[t], nc * sizeof(FxTri));
        if (na) { ar[t] = na; an[t] = nc; }
    }
    if (!ar[t] || dn[t] >= an[t]) return;        /* plein : calcul immédiat */
    int k = dn[t]++;
    f->X1 = X1; f->Y1 = Y1; ar[t][k] = *f;
    f->mode = 1; f->info = FX_3D | FX_SNOW | FX_DEF | (u32)k;
    if (k == 0) { bx0[t] = X1; by0[t] = Y1; bx1[t] = X2; by1[t] = Y2; }
    else { if (X1 < bx0[t]) bx0[t] = X1; if (Y1 < by0[t]) by0[t] = Y1; if (X2 > bx1[t]) bx1[t] = X2; if (Y2 > by1[t]) by1[t] = Y2; }
}
void fx_resolve(int t, int N) {
    if (t < 0 || t >= FX_TR || !dn[t]) return;
    double pt0 = prof > 0 ? now_ms() : 0;
    FxG *G = fx_cur; size_t st = (size_t)1024 * G->S; const FxTri *a = ar[t];
    /* en x3 / x4, un calcul par bloc de 2 x 1 / 2 x 2 pixels agrandis (au centre du bloc, avec le triangle du pixel) :
     * les détails plus fins que 2 blocs sont effacés (fx_step), le bloc ne se voit pas */
    int sx = G->S >= 3 ? 2 : 1, sy = G->S >= 4 ? 2 : 1;
    static u32 ck[FX_TR][4096], cv[FX_TR][4096]; static int cy[FX_TR][4096];
    if (bx1[t] >= (int)st || bx1[t] / sx >= 4096) return;
    for (int i = bx0[t] / sx; i <= bx1[t] / sx; i++) cy[t][i] = -1;
    int oy0, oy1; gpu_rows(t, N, &oy0, &oy1);   /* lignes de la tranche */
    for (int Y = by0[t] > oy0 ? by0[t] : oy0; Y <= by1[t] && Y < oy1; Y++) {
        u32 *in = G->info + (size_t)Y * st; const float *w = G->w + (size_t)Y * st;
        u32 vk = 0; int bk = -1; FxView vw;       /* regard du bloc de 4 pixels en cours */
        int by = Y / sy; double cyy = by * sy + (sy - 1) * 0.5;
        for (int X = bx0[t]; X <= bx1[t]; X++) {
            u32 v = in[X];
            if ((v & (FX_DEF | FX_SNOW)) != (FX_DEF | FX_SNOW)) continue;
            u32 fr = v & FX_FRAC; v &= ~FX_FRAC;   /* (fraction de la couleur : propre au pixel, gardée) */
            int bx = X / sx;
            if (cy[t][bx] == by && ck[t][bx] == v) { in[X] = cv[t][bx] | fr; continue; }
            const FxTri *f = &a[v & 0x3fff];
            double cx = bx * sx + (sx - 1) * 0.5 - f->X1, ccy = cyy - f->Y1, qc = f->q0 + f->qx * cx + f->qy * ccy;
            if (!(qc > 0.5 * w[X])) { cx = X - f->X1; ccy = Y - f->Y1; qc = w[X]; }
            if (v != vk || X >> 2 != bk) {
                vk = v; bk = X >> 2;
                double vx = (X & ~3) + 1.5 - f->X1, qv = f->q0 + f->qx * vx + f->qy * ccy;
                if (qv > 0.5 * qc) snow_view(f, qv, vx, ccy, &vw); else snow_view(f, qc, cx, ccy, &vw);
            }
            u32 r = snow_px(f, &vw, qc, cx, ccy);
            in[X] = r | fr; ck[t][bx] = v; cv[t][bx] = r; cy[t][bx] = by;
        }
    }
    dn[t] = 0;
    if (pt0 > 0) pr_rs[t] += now_ms() - pt0;
}

/* ------------------------------------------------------------------ image affichée */
static struct { u32 *fb; const FxG *g; int S, X, Y, W, H; int a, gw, gh; float *ao, *aq; size_t *row; int wrap, st; int *col; float *ls, *lt, *lq, lsi; u8 *lu; int lr, lw, lh; } pp;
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

/* Éclairage du jeu sur la neige lissé : le jeu éclaire ses polygones face par face (couleurs des sommets), la neige
 * se couvrait de facettes claires et sombres aux bords nets, agrandies 4 fois. La luminance de ces couleurs (sh, notée
 * au dessin) est relevée une fois par pixel d'origine, moyennée sur un carré de 2 x lr pixels d'origine (deux passes :
 * pente douce), seulement entre pixels de neige d'une même surface (une coupure de profondeur ou un autre matériau
 * arrête la moyenne), puis chaque pixel de neige prend l'éclairage moyen (lu en bilinéaire) à la place du sien
 * (texture, relief et grain gardés). Plus de facettes, même teinte. */
static inline int lbreak(float q0, float q1) { return fabsf(q1 - q0) > 0.15f * (q1 > q0 ? q1 : q0); }
static void lbox(const float *in, float *out, const float *q, int n, int stride, int R) {   /* une ligne (ou colonne) */
    static __thread double P[4097];
    int s0 = 0;
    while (s0 < n) {
        if (in[(size_t)s0 * stride] <= 0) { out[(size_t)s0 * stride] = in[(size_t)s0 * stride]; s0++; continue; }
        int e = s0 + 1;
        while (e < n && in[(size_t)e * stride] > 0 && !lbreak(q[(size_t)(e - 1) * stride], q[(size_t)e * stride])) e++;
        P[0] = 0; for (int i = s0; i < e; i++) P[i - s0 + 1] = P[i - s0] + in[(size_t)i * stride];
        for (int i = s0; i < e; i++) {
            int a = i - R < s0 ? s0 : i - R, b = i + R + 1 > e ? e : i + R + 1;
            out[(size_t)i * stride] = (float)((P[b - s0] - P[a - s0]) / (b - a));
        }
        s0 = e;
    }
}
static void lg_part(int t, int N) {                 /* relevé : un pixel (le centre) par carré de S x S pixels agrandis,
                                                     * sh et profondeur s'il est de neige (0 sinon) */
    int S = pp.S;
    for (int cj = t; cj < pp.lh; cj += N) {
        int j = cj * S + S / 2; if (j >= pp.H) j = pp.H - 1;
        for (int ci = 0; ci < pp.lw; ci++) {
            int i = ci * S + S / 2; if (i >= pp.W) i = pp.W - 1;
            size_t k = gidx(i, j), o = (size_t)cj * pp.lw + ci; u8 h = pp.g->sh[k];
            int ok = (pp.g->info[k] & FX_SNOW) && h;
            pp.ls[o] = ok ? h : 0; pp.lq[o] = ok ? pp.g->w[k] : 0;
        }
        /* deux passes horizontales sur la ligne (pente douce), résultat dans ls */
        float *ls = pp.ls + (size_t)cj * pp.lw, *lt = pp.lt + (size_t)cj * pp.lw; const float *lq = pp.lq + (size_t)cj * pp.lw;
        lbox(ls, lt, lq, pp.lw, 1, pp.lr); lbox(lt, ls, lq, pp.lw, 1, pp.lr);
    }
}
/* passe verticale par bandes de LB colonnes voisines, lignes dans l'ordre de la mémoire (une colonne à la fois, à pas
 * de W, coûtait plus que tout le reste de la retouche) : sommes cumulées par colonne, début et fin du segment courant */
enum { LB = 16 };
static void lv_band(const float *src, float *dst, int c0, int nc) {
    static __thread double *P; static __thread int *Sg, cap;
    int H = pp.lh, W = pp.lw, R = pp.lr;
    if (cap < H) { free(P); free(Sg); P = malloc(sizeof *P * (size_t)(H + 1) * LB); Sg = malloc(sizeof *Sg * (size_t)H * LB * 2); cap = P && Sg ? H : 0; if (!cap) return; }
    int *ss = Sg, *se = Sg + (size_t)H * LB;
    for (int c = 0; c < nc; c++) P[c] = 0;
    for (int j = 0; j < H; j++) {
        const float *in = src + (size_t)j * W + c0, *q = pp.lq + (size_t)j * W + c0, *qp = q - W, *ip = in - W;
        double *Pj = P + (size_t)j * LB, *Pn = Pj + LB; int *s = ss + (size_t)j * LB;
        for (int c = 0; c < nc; c++) {
            float v = in[c];
            int cont = v > 0 && j > 0 && ip[c] > 0 && !lbreak(qp[c], q[c]);
            s[c] = cont ? s[c - LB] : j; Pn[c] = Pj[c] + (v > 0 ? v : 0);
        }
    }
    for (int j = H - 1; j >= 0; j--) {
        int *e = se + (size_t)j * LB;
        for (int c = 0; c < nc; c++) e[c] = j + 1 < H && ss[(size_t)(j + 1) * LB + c] != j + 1 ? e[c + LB] : j + 1;
    }
    for (int j = 0; j < H; j++) {
        const float *in = src + (size_t)j * W + c0; float *out = dst + (size_t)j * W + c0;
        const int *s = ss + (size_t)j * LB, *e = se + (size_t)j * LB;
        for (int c = 0; c < nc; c++) {
            if (in[c] <= 0) { out[c] = in[c]; continue; }
            int a = j - R < s[c] ? s[c] : j - R, b = j + R + 1 > e[c] ? e[c] : j + R + 1;
            out[c] = (float)((P[(size_t)b * LB + c] - P[(size_t)a * LB + c]) / (b - a));
        }
    }
}
static void lv_part(int t, int N) {                 /* deux passes verticales par bande, résultat dans ls */
    for (int c0 = t * LB; c0 < pp.lw; c0 += N * LB) { int nc = pp.lw - c0 < LB ? pp.lw - c0 : LB; lv_band(pp.ls, pp.lt, c0, nc); lv_band(pp.lt, pp.ls, c0, nc); }
}
static void lu_part(int t, int N) {                 /* carrés dont les 4 coins (x, y) .. (x + 1, y + 1) sont de neige d'une
                                                     * même surface : lecture directe (color_part) */
    int lw = pp.lw, lh = pp.lh;
    for (int y = t; y < lh; y += N) for (int x = 0; x < lw; x++) {
        size_t o = (size_t)y * lw + x; int u = 0;
        if (x < lw - 1 && y < lh - 1) {
            const float *a = pp.ls + o, *qa = pp.lq + o;
            u = a[0] > 0 && a[1] > 0 && a[lw] > 0 && a[lw + 1] > 0 && !lbreak(qa[0], qa[1]) && !lbreak(qa[0], qa[lw]) && !lbreak(qa[0], qa[lw + 1]);
        }
        pp.lu[o] = (u8)u;
    }
}

/* brume fmx (1 - exp(-(z - fz0) / fzs)) : table sur 0..8 fzs (expf est trop lent pour chaque pixel) */
static float fogt[257];
static void fog_init(void) { for (int i = 0; i <= 256; i++) fogt[i] = P_(FMX) * (1 - expf(-i / 32.0f)); }
static float blurbuf[16][4096];
static void color_part(int t, int N) {
    double sk[4] = { 0, 0, 0, 0 };
    float fz0 = P_(FZ0), fzi = 32 / P_(FZS), aok = P_(AOK);
    int a = fx_light ? pp.a : 1, gh = (pp.H + a - 1) / a; float *ab = blurbuf[t < 16 ? t : 15];
    for (int gy = t; gy < gh; gy += N) {     /* lignes groupées par ligne de la grille de l'occlusion */
    if (fx_light) blur_row(gy, ab);
    for (int j = gy * a; j < gy * a + a && j < pp.H; j++) {
        u32 *o = pp.fb + (size_t)j * pp.W;
        for (int i = 0; i < pp.W; i++) {
            size_t k = gidx(i, j);
            u32 inf = pp.g->info[k]; float q = pp.g->w[k];
            if (P_(DBG) == 7) {               /* profondeur : gris (proche clair), rouge = aucune */
                int v = q > 0 ? (int)(255 - 40 * log2f(1 / q / 500 + 1)) : 0; v = v < 0 ? 0 : v > 255 ? 255 : v;
                pp.fb[(size_t)j * pp.W + i] = q > 0 ? (u32)v * 0x010101u : 0xc00000u; continue;
            }
            if (P_(DBG) == 8 && fx_light) {     /* occlusion seule */
                int v = (int)(255 * (1 - ab[pp.col[i]]));
                pp.fb[(size_t)j * pp.W + i] = (u32)v * 0x010101u; continue;
            }
            if (!(inf & FX_3D)) {                     /* ciel, fond, interface : moyenne pour la brume */
                if (fx_light && j > pp.H / 5 && j < pp.H / 2 && !(i & 3) && !(j & 3) && (!inf || inf == FX_SKY) && q == 0) { u32 c = o[i]; sk[0] += c >> 16 & 255; sk[1] += c >> 8 & 255; sk[2] += c & 255; sk[3]++; }
                continue;
            }
            u32 c = o[i];
            float r = (float)((c >> 16 & 255) + (inf >> FX_FRAC_SH & 7)), g = (float)((c >> 8 & 255) + (inf >> (FX_FRAC_SH + 3) & 7)),
                  b = (float)((c & 255) + (inf >> (FX_FRAC_SH + 6) & 7));
            int snow = (inf & FX_SNOW) != 0;
            if (snow && fx_snow) {
                float f = (inf & 255) / 128.0f, sp = ((inf >> 8) & 255) / 255.0f;
                if (pp.lr) {                          /* éclairage du jeu lissé */
                    /* (plan lissé à la résolution d'origine, lu en bilinéaire parmi les carrés de neige de la même
                     * surface que le pixel) */
                    u8 s0 = pp.g->sh[k];
                    float fxl = (i + 0.5f) * pp.lsi - 0.5f, fyl = (j + 0.5f) * pp.lsi - 0.5f, wq = pp.g->w[k], sl = 0, sw = 0;
                    int x0 = ifloor(fxl), y0 = ifloor(fyl); float ax = fxl - x0, ay = fyl - y0;
                    size_t o0 = (size_t)y0 * pp.lw + x0;
                    if (x0 >= 0 && y0 >= 0 && x0 < pp.lw - 1 && y0 < pp.lh - 1 && pp.lu[o0] && !lbreak(pp.lq[o0], wq)) {
                        /* (cas courant : 4 carrés de neige d'une même surface) */
                        const float *l0 = pp.ls + o0, *l1 = l0 + pp.lw;
                        float top = l0[0] + (l0[1] - l0[0]) * ax, bot = l1[0] + (l1[1] - l1[0]) * ax;
                        sl = top + (bot - top) * ay; sw = 1;
                    } else for (int d = 0; d < 4; d++) {
                        int x = x0 + (d & 1), y = y0 + (d >> 1);
                        x = x < 0 ? 0 : x >= pp.lw ? pp.lw - 1 : x; y = y < 0 ? 0 : y >= pp.lh ? pp.lh - 1 : y;
                        size_t o2 = (size_t)y * pp.lw + x; float v = pp.ls[o2];
                        if (v > 0 && !lbreak(pp.lq[o2], wq)) { float wt = (d & 1 ? ax : 1 - ax) * (d >> 1 ? ay : 1 - ay) + 1e-4f; sl += wt * v; sw += wt; }
                    }
                    if (s0 && sw > 0) { float m = sl / (sw * s0); m = m < 0.5f ? 0.5f : m > 2 ? 2 : m; r *= m; g *= m; b *= m; }
                }
                if (P_(DBG) == 5) r = g = b = 150;
                float lum = (0.30f * r + 0.59f * g + 0.11f * b) / 255.0f, ex = P_(EXPO);
                r *= ex; g *= ex; b *= ex;
                /* ombrage du relief, relatif à la couleur du jeu (neige blanche, bleue, grise : sa teinte moyenne reste) ;
                 * un creux tire un peu vers le bleu (la neige à l'ombre est éclairée par le ciel) */
                if (f < 1) { float d = 1 - f; r *= 1 - 1.06f * d; g *= 1 - 1.01f * d; b *= 1 - 0.90f * d; }
                else { float d = f - 1; r *= 1 + d; g *= 1 + d; b *= 1 + 0.96f * d; }
                if (sp > 0) { float e = sp * 255 * clampf(lum * 1.4f - 0.2f, 0.15f, 1); r += e; g += e; b += e * 1.02f; }
            }
            if (fx_light) {
                float x = inf & FX_OBJ ? 1 : 1 - aok * ab[pp.col[i]];
                if (x < 1) { float d = 1 - x; r *= 1 - 1.1f * d; g *= 1 - d; b *= 1 - (snow ? 0.7f : 0.85f) * d; }
                if (q > 0) {
                    float z = 1 / q, f = 0;
                    if (z > fz0) { float x = (z - fz0) * fzi; if (x >= 256) f = fogt[256]; else { int k = (int)x; f = fogt[k] + (fogt[k + 1] - fogt[k]) * (x - k); } }
                    r += (fogc[0] - r) * f; g += (fogc[1] - g) * f; b += (fogc[2] - b) * f;
                }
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
    /* FX_PROF=2 : neige coupée une image sur deux (par séries de 8) et temps de chaque image sur la sortie d'erreur
     * (« fxab neige dessin retouche ») : comparaison avec / sans dans la même charge de la machine */
    if (prof > 0 && ab < 0) { const char *e = getenv("FX_PROF"); ab = e && atoi(e) == 2 ? fx_snow : 0; }
    if (ab > 0) { static int n; fprintf(stderr, "fxab %d %.3f %.3f\n", fx_snow, ab_d, ab_p); ab_d = ab_p = 0; fx_snow = (++n >> 3) & 1; }
    if (!(fx_snow || fx_light) || S < 2) return;
    double t0 = prof > 0 ? now_ms() : 0;
    const FxG *g = g_for(buf);
    if (!g || !g->w || g->S != S || (g == &gh && gpu_interp)) return;
    tune();
    /* même image qu'au dernier appel (le jeu dessine une image toutes les 2 VBlank) : résultat gardé ; pas pour les
     * images interpolées, toutes différentes (la copie coûterait pour rien) */
    int keep = g != &gi;
    static struct { const FxG *g; u32 gen; int S, X, Y, W, H, snow, light, ok; u32 *out; size_t cap; u32 smp[4096]; } ca;
    u32 smp[4096]; size_t npx = (size_t)W * H, ns = npx < 4096 ? npx : 4096;
    if (keep) for (size_t k = 0; k < ns; k++) smp[k] = fb[k * (npx / ns) + (k * 7919u) % (npx / ns)];   /* (images interpolées : pas gardées, pas d'échantillon : 4096 lectures dispersées) */
    if (keep && ca.ok && ca.g == g && ca.gen == g->gen && ca.S == S && ca.X == X && ca.Y == Y && ca.W == W && ca.H == H &&
        ca.snow == fx_snow && ca.light == fx_light && !memcmp(ca.smp, smp, ns * 4)) {
        memcpy(fb, ca.out, npx * 4);
        if (prof > 0) { pr_post += now_ms() - t0; ab_p += now_ms() - t0; }
        return;
    }
    ca.ok = 0;
    pp.fb = fb; pp.g = g; pp.S = S; pp.X = X; pp.Y = Y; pp.W = W; pp.H = H; fx_hp = gpu_hproj();
    static size_t rows[512 * 4];
    if (H > 512 * 4) return;
    pp.st = 1024 * S; pp.wrap = X + W > pp.st; pp.row = rows;
    for (int j = 0; j < H; j++) rows[j] = (size_t)((Y + j) % (512 * S)) * pp.st;
    if (fx_light) {
        pp.a = S >= 4 ? 4 : S >= 3 ? 2 : 1; pp.gw = (W + pp.a - 1) / pp.a; pp.gh = (H + pp.a - 1) / pp.a;
        static float *ab; static size_t an;
        size_t need = (size_t)pp.gw * pp.gh * 2;
        if (need > an) { free(ab); ab = malloc(need * sizeof *ab); an = ab ? need : 0; if (!ab) return; }
        pp.ao = ab; pp.aq = ab + (size_t)pp.gw * pp.gh;
        static int col[4096]; if (W > 4096 || pp.gw > 4096) return;
        for (int i = 0; i < W; i++) col[i] = i / pp.a;
        pp.col = col;
        ao_init(); gpu_parallel(ao_part);
    }
    pp.lr = 0;
    if (fx_snow && P_(LR) > 0) {                  /* éclairage du jeu sur la neige lissé (à la résolution d'origine) */
        int lw = (W + S - 1) / S, lh = (H + S - 1) / S;
        static float *lb; static size_t ln; size_t need = (size_t)lw * lh * 3;
        if (need > ln) { free(lb); lb = malloc(need * sizeof *lb); ln = lb ? need : 0; }
        if (lb) {
            pp.lw = lw; pp.lh = lh; pp.lsi = 1.0f / S;
            pp.ls = lb; pp.lt = lb + (size_t)lw * lh; pp.lq = lb + (size_t)lw * lh * 2; pp.lr = (int)(P_(LR) + 0.5f);
            static u8 *lub; static size_t lun;
            if ((size_t)lw * lh > lun) { free(lub); lub = malloc((size_t)lw * lh); lun = lub ? (size_t)lw * lh : 0; }
            pp.lu = lub;
            if (lub) { gpu_parallel(lg_part); gpu_parallel(lv_part); gpu_parallel(lu_part); }   /* (relevé et lissage horizontal, vertical, coins) */
            else pp.lr = 0;
        }
    }
    memset(skysum, 0, sizeof skysum);
    fog_init();
    gpu_parallel(color_part);
    if (keep && npx > ca.cap) { free(ca.out); ca.out = malloc(npx * 4); ca.cap = ca.out ? npx : 0; }
    if (keep && ca.out) {
        memcpy(ca.out, fb, npx * 4); memcpy(ca.smp, smp, ns * 4);
        ca.g = g; ca.gen = g->gen; ca.S = S; ca.X = X; ca.Y = Y; ca.W = W; ca.H = H; ca.snow = fx_snow; ca.light = fx_light; ca.ok = 1;
    }
    if (fx_light) {
        double s[4] = { 0, 0, 0, 0 }; for (int t = 0; t < 16; t++) for (int c = 0; c < 4; c++) s[c] += skysum[t][c];
        if (s[3] > 50) for (int c = 0; c < 3; c++) { float m = (float)(s[c] / s[3]); m = m + (255 - m) * 0.25f; fogc[c] += (m - fogc[c]) * 0.1f; }
    }
    if (prof > 0) { pr_post += now_ms() - t0; ab_p += now_ms() - t0; }
}
