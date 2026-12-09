/* Neige du sol redessinée : chaque texture de neige reconnue (fx_classify, gpu.c) est redessinée 16 fois plus fine,
 * comme les textes du jeu (hd2d). Tout est calculé à l'exécution depuis les texels de la mémoire vidéo (disque du
 * joueur) : seuls ce code et ses paramètres sont dans le dépôt.
 *
 * Synthèse guidée par l'original, par blocs de 32 x 32 texels d'une page (et une palette) :
 *  - fond : les texels d'origine mêlés en douceur (4 voisins, poids lissés) à une position déformée par un bruit doux
 *    (~0,55 texel) : les carrés des texels disparaissent, la répartition clair / sombre de la texture reste ;
 *  - bosses et creux de neige soufflée (sastrugi) : un relief en crêtes allongées dans le sens d'un vent fixe, ombré
 *    par une lumière fixe venue de côté (pente vers la lumière), cuit dans la texture : rien ne bouge avec la caméra ;
 *    les creux un peu bleutés ;
 *  - grain de poudreuse : bruit en petits amas et point par point ;
 *  - cristaux : de rares points fins tirés vers le blanc, sur les faces éclairées, fixes sur la texture ;
 *  - teinte gardée : relief et grain de moyenne nulle, couleurs arrondies avec un tramage collé à la texture (les
 *    nuances entre deux crans de 1/31 sont permises) ;
 *  - seuls les texels de neige (gris ou blancs, à peine bleutés, pas trop sombres) sont redessinés : un texel de roche
 *    (brun, très sombre) reste tel quel ; le fond ne mêle jamais un texel trop différent (pas de neige qui déborde sur
 *    la roche ni l'inverse), ni un texel hors de la texture du point (zone lim : rectangles UV des polygones qui la
 *    lisent, gpu.c ; entre deux textures d'une page, des bandes lues avec une autre palette).
 * Trois forces (NEIGE_TUNE="force=1|2|3", léger / moyen / fort ; fort par défaut, choisi par le propriétaire) règlent ensemble la déformation,
 * le relief, le grain et les cristaux. Le bruit est pris dans les coordonnées de la page (texels et points fins) :
 * continu d'un bloc à l'autre, sans dépendre de l'endroit où il est vu. Les niveaux 1 à 4 (8, 4, 2 et 1 point(s) par
 * texel) sont les moyennes 2 x 2 du niveau d'au-dessus (mipmap) : au loin, grain et relief se fondent en la couleur
 * moyenne, rien ne scintille.
 *
 * Application (gpu.c, neige_tex) : avec les coordonnées de texture du polygone (u, v), donc collée au sol ; niveau
 * choisi selon la taille d'un texel à l'écran (un point fin d'au moins ~1,4 pixel), deux niveaux voisins mêlés point
 * par point (choix tiré au hasard sur la case du plus grossier : collé à la texture) ; dès qu'un point vaudrait un
 * texel, le texel d'origine. Couleur des sommets (éclairage du jeu, Gouraud), tramage et transparence : comme pour le
 * texel d'origine (shade_t). */
#include "neige.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* réglages (NEIGE_TUNE="nom=valeur,..." pour essayer) ; force 1, 2, 3 : léger, moyen, fort (les autres valeurs
 * négatives prennent celles de la force) */
static struct { const char *n; float v; } T[] = {
    { "force", 3 },     /* 1 léger, 2 moyen, 3 fort (choisi par le propriétaire) */
    { "wa", -1 },       /* déformation des contours : amplitude (texels) */
    { "ks", -1 },       /* bosses et creux de neige soufflée (sastrugi) : ombrage cuit, part de luminosité */
    { "kg", -1 },       /* grain de poudreuse : part de luminosité (±) */
    { "pc", -1 },       /* cristaux : part des points fins */
    { "kc", -1 },       /* cristaux : éclat (0 : rien, 1 : blanc pur) */
    { "lb", 0.5f },     /* choix du niveau : log2 de la taille minimale d'un point à l'écran (0,5 : ~1,4 pixel) */
};
enum { FORCE, WA, KS, KG, PC, KC, LB, NT };
static const float FORCES[3][5] = {                  /* wa, ks, kg, pc, kc */
    { 0.45f, 0.08f, 0.07f, 0.004f, 0.6f },           /* léger */
    { 0.55f, 0.16f, 0.10f, 0.006f, 0.85f },          /* moyen */
    { 0.65f, 0.24f, 0.13f, 0.010f, 1.0f },           /* fort */
};
static float NP[5];                                   /* réglages retenus (wa, ks, kg, pc, kc) */
float neige_lb = 0.5f;
u8 neige_seuil[64 * 64];
static u32 hsh(int i, int j, u32 s);
void neige_init(void) {                             /* (fil principal, avant les blocs : gpu.c) */
    static int done; if (done) return;
    const char *e = getenv("NEIGE_TUNE");
    if (e) {
        char buf[256]; snprintf(buf, sizeof buf, "%s", e);
        for (char *t = strtok(buf, ","); t; t = strtok(0, ",")) {
            char *q = strchr(t, '='); if (!q) continue; *q = 0;
            for (int i = 0; i < NT; i++) if (!strcmp(T[i].n, t)) T[i].v = (float)atof(q + 1);
        }
    }
    neige_lb = T[LB].v;
    int f = (int)T[FORCE].v; f = f < 1 ? 1 : f > 3 ? 3 : f;
    for (int k = 0; k < 5; k++) NP[k] = T[WA + k].v >= 0 ? T[WA + k].v : FORCES[f - 1][k];
    for (int i = 0; i < 64 * 64; i++) neige_seuil[i] = (u8)(hsh(i & 63, i >> 6, 11) >> 24);
    done = 1;
}

static u32 hsh(int i, int j, u32 s) {
    u32 h = (u32)i * 0x8da6b343u ^ (u32)j * 0xd8163841u ^ s * 0xcb1ab31fu;
    h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
    return h;
}
static inline float h01(u32 h) { return (float)(h >> 8) * (1.0f / 16777216.0f); }
static inline int ifloor(float x) { int i = (int)x; return i - (x < (float)i); }
/* texel de neige : gris ou blanc (à peine bleuté), pas trop sombre ; 0 = transparent */
static inline int neige_ok(u16 t) {
    if (!(t & 0x7fff)) return 0;
    int r = t & 31, g = (t >> 5) & 31, b = (t >> 10) & 31;
    int mn = r < g ? (r < b ? r : b) : (g < b ? g : b), mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    return mx >= 10 && mx - mn <= 3 && b >= r - 1;
}
static inline int proche(u16 a, u16 b) {
    int dr = (a & 31) - (b & 31), dg = ((a >> 5) & 31) - ((b >> 5) & 31), db = ((a >> 10) & 31) - ((b >> 10) & 31);
    return dr >= -8 && dr <= 8 && dg >= -8 && dg <= 8 && db >= -8 && db <= 8;
}

/* Tout le bruit est périodique sur la zone du texel (rectangle UV des polygones qui lisent la texture) : le jeu
 * répète ses textures d'un polygone au suivant (u 128 -> 253 puis de nouveau 128 : période 125) ; un bruit qui ne
 * suivrait pas cette période ferait une couture droite à chaque reprise. Z : origine et période de la zone (texels). */
typedef struct { float u0, v0, pu, pv; } Z;
static inline Z zone(const u8 *l) {
    Z z;
    if (l[1] - l[0] >= 8) { z.u0 = l[0]; z.pu = (float)(l[1] - l[0]); } else { z.u0 = 0; z.pu = 256; }   /* hors zone : la page */
    if (l[3] - l[2] >= 8) { z.v0 = l[2]; z.pv = (float)(l[3] - l[2]); } else { z.v0 = 0; z.pv = 256; }
    return z;
}
static inline int wrapi(int i, int n) { i %= n; return i < 0 ? i + n : i; }
/* bruit de valeurs lissé périodique (réseau nx x ny), -1..1 */
static inline float vnp(float x, float y, int nx, int ny, u32 s) {
    int ix = ifloor(x), iy = ifloor(y); float fx = x - (float)ix, fy = y - (float)iy;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    int x0 = wrapi(ix, nx), x1 = x0 + 1 == nx ? 0 : x0 + 1, y0 = wrapi(iy, ny), y1 = y0 + 1 == ny ? 0 : y0 + 1;
    float a = h01(hsh(x0, y0, s)), b = h01(hsh(x1, y0, s)), c = h01(hsh(x0, y1, s)), d = h01(hsh(x1, y1, s));
    return (a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy) * 2 - 1;
}
/* même bruit, fréquences fu, fv par texel arrondies pour tomber juste sur la période de la zone */
static inline float pn(float u, float v, const Z *z, float fu, float fv, u32 s) {
    int nx = (int)(z->pu * fu + 0.5f), ny = (int)(z->pv * fv + 0.5f); nx = nx < 1 ? 1 : nx; ny = ny < 1 ? 1 : ny;
    return vnp((u - z->u0) * (float)nx / z->pu, (v - z->v0) * (float)ny / z->pv, nx, ny, s);
}
/* sastrugi : relief de neige soufflée, crêtes allongées le long de u, ondulées (coordonnées elles-mêmes déformées) */
#define LUM_X (-0.3420201f)                          /* lumière fixe, venue de côté (en travers des crêtes) */
#define LUM_Y 0.9396926f
static inline float relief(float u, float v, const Z *z) {
    float a = u + 1.2f * pn(u, v, z, 0.25f, 0.25f, 23), b = v + 0.5f * pn(u, v, z, 0.25f, 0.25f, 24);
    return pn(a, b, z, 0.4f, 1.3f, 21) + 0.5f * pn(a, b, z, 0.8f, 2.6f, 22);
}

void neige_bloc(const u16 *src, const u8 *lim, int u0, int v0, u16 *dst) {
    const int F = NEIGE_F, W = NEIGE_B * F, M = NEIGE_M, SW = NEIGE_SRC;
    const float iF = 1.0f / F, wa = NP[0], wb = NP[0] * 0.5f, ks = NP[1], kg = NP[2], pc = NP[3], kc = NP[4];
    /* ombrage des sastrugi sur une grille d'un quart de texel (bord d'une case), interpolé ensuite */
    enum { GS = 4, GW = NEIGE_B * GS + 2 };
    static __thread float sh[GW * GW], wu[GW * GW], wv[GW * GW];   /* ombrage ; déformation du fond (texels) */
    for (int gy = 0; gy < GW; gy++) for (int gx = 0; gx < GW; gx++) {
        float u = (float)u0 + (gx - 0.5f) / GS, v = (float)v0 + (gy - 0.5f) / GS, e = 0.125f;
        int cu = ifloor(u) - u0, cv = ifloor(v) - v0;
        cu = cu < 0 ? 0 : cu > NEIGE_B - 1 ? NEIGE_B - 1 : cu; cv = cv < 0 ? 0 : cv > NEIGE_B - 1 ? NEIGE_B - 1 : cv;
        Z z = zone(&lim[(cv * NEIGE_B + cu) * 4]);
        float s = (relief(u + e * LUM_X, v + e * LUM_Y, &z) - relief(u - e * LUM_X, v - e * LUM_Y, &z)) / (2 * e) * 0.5f;   /* pente vers la lumière, ~ -1..1 */
        sh[gy * GW + gx] = s < -1.5f ? -1.5f : s > 1.5f ? 1.5f : s;
        wu[gy * GW + gx] = wa * pn(u, v, &z, 0.75f, 0.75f, 1) + wb * pn(u, v, &z, 1.7f, 1.7f, 3);
        wv[gy * GW + gx] = wa * pn(u, v, &z, 0.75f, 0.75f, 2) + wb * pn(u, v, &z, 1.7f, 1.7f, 4);
    }
    float *fb = malloc(sizeof(float) * 3 * (size_t)W * W * 4 / 3 + 64);   /* niveaux en flottants (r, g, b ; r < 0 : transparent) */
    u16 *fl = malloc(sizeof(u16) * (size_t)W * W);   /* bit 0x8000 du texel d'origine */
    if (!fb || !fl) { free(fb); free(fl); memset(dst, 0, sizeof(u16) * NEIGE_PX); return; }
    for (int y = 0; y < W; y++) {
        float v = (float)v0 + (y + 0.5f) * iF;
        int cv = y / F;
        for (int x = 0; x < W; x++) {
            int cu = x / F;
            float *o = &fb[3 * ((size_t)y * W + x)];
            u16 c = src[(cv + M) * SW + cu + M];
            fl[y * W + x] = c & 0x8000;
            if (!(c & 0x7fff)) { o[0] = -1; o[1] = o[2] = 0; continue; }
            if (!neige_ok(c)) { o[0] = (float)(c & 31); o[1] = (float)((c >> 5) & 31); o[2] = (float)((c >> 10) & 31); continue; }
            float u = (float)u0 + (x + 0.5f) * iF;
            /* fond : texels voisins mêlés en douceur à une position déformée (plus de carrés), dans la texture du texel */
            const u8 *l = &lim[(cv * NEIGE_B + cu) * 4];
            Z z = zone(l);
            /* grilles d'un quart de texel (ombrage, déformation), interpolées */
            float gx = (x + 0.5f) * (float)GS * iF + 0.5f, gy = (y + 0.5f) * (float)GS * iF + 0.5f;
            int ix = (int)gx, iy = (int)gy; float ax = gx - (float)ix, ay = gy - (float)iy;
            int q = iy * GW + ix; float w00 = (1 - ax) * (1 - ay), w10 = ax * (1 - ay), w01 = (1 - ax) * ay, w11 = ax * ay;
            float s = sh[q] * w00 + sh[q + 1] * w10 + sh[q + GW] * w01 + sh[q + GW + 1] * w11;
            float uw = u - 0.5f + wu[q] * w00 + wu[q + 1] * w10 + wu[q + GW] * w01 + wu[q + GW + 1] * w11;
            float vw = v - 0.5f + wv[q] * w00 + wv[q + 1] * w10 + wv[q + GW] * w01 + wv[q + GW + 1] * w11;
            int tu = ifloor(uw), tv = ifloor(vw); float fx = uw - (float)tu, fy = vw - (float)tv;
            fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
            float rgb[3] = { 0, 0, 0 };
            for (int k = 0; k < 4; k++) {
                int su = tu + (k & 1), sv = tv + (k >> 1);
                su = su < l[0] ? l[0] : su > l[1] ? l[1] : su; sv = sv < l[2] ? l[2] : sv > l[3] ? l[3] : sv;
                su += M - u0; sv += M - v0;
                su = su < 0 ? 0 : su > SW - 1 ? SW - 1 : su; sv = sv < 0 ? 0 : sv > SW - 1 ? SW - 1 : sv;
                u16 s = src[sv * SW + su];
                if (!neige_ok(s) || !proche(c, s)) s = c;
                float w = ((k & 1) ? fx : 1 - fx) * ((k >> 1) ? fy : 1 - fy);
                rgb[0] += w * (float)(s & 31); rgb[1] += w * (float)((s >> 5) & 31); rgb[2] += w * (float)((s >> 10) & 31);
            }
            /* sastrugi (grille interpolée), grain de poudreuse, cristaux (un point fin, fixes sur la texture) */
            /* points fins comptés depuis l'origine de la zone, repris à chaque période */
            int PU = (int)z.pu * F, PV = (int)z.pv * F;
            int X = wrapi(u0 * F + x - (int)z.u0 * F, PU), Y = wrapi(v0 * F + y - (int)z.v0 * F, PV);
            float g = 0.8f * pn(u, v, &z, 0.55f * F, 0.55f * F, 7) + 0.5f * (h01(hsh(X, Y, 9)) * 2 - 1);
            g *= 1.4f; g = g < -1.3f ? -1.3f : g > 1.3f ? 1.3f : g;
            float d = ks * s + kg * g;
            float m = 1 + d, mb = 1 + d * (d < 0 ? 0.8f : 1);   /* creux un peu bleutés */
            o[0] = rgb[0] * m; o[1] = rgb[1] * m; o[2] = rgb[2] * mb;
            if (h01(hsh(X, Y, 13)) < pc && s > -0.2f)      /* cristal : vers le blanc (assez rare pour ne pas changer la teinte) */
                for (int k = 0; k < 3; k++) o[k] += kc * (31 - o[k]);
        }
    }
    /* mipmaps : moyenne des points opaques de chaque carré de 2 x 2 */
    size_t off[NEIGE_L + 1]; off[0] = 0;
    for (int l = 1; l <= NEIGE_L; l++) {
        off[l] = off[l - 1] + (size_t)(W >> (l - 1)) * (W >> (l - 1));
        const float *a = fb + 3 * off[l - 1]; float *dd = fb + 3 * off[l];
        int wa2 = W >> (l - 1), wd = W >> l;
        for (int y = 0; y < wd; y++) for (int x = 0; x < wd; x++) {
            const float *k4[4] = { a + 3 * ((size_t)(2 * y) * wa2 + 2 * x), a + 3 * ((size_t)(2 * y) * wa2 + 2 * x + 1),
                                   a + 3 * ((size_t)(2 * y + 1) * wa2 + 2 * x), a + 3 * ((size_t)(2 * y + 1) * wa2 + 2 * x + 1) };
            float sr = 0, sg = 0, sb = 0; int n = 0;
            for (int i = 0; i < 4; i++) if (k4[i][0] >= 0) { sr += k4[i][0]; sg += k4[i][1]; sb += k4[i][2]; n++; }
            float *o = dd + 3 * ((size_t)y * wd + x);
            if (!n) { o[0] = -1; o[1] = o[2] = 0; } else { o[0] = sr / n; o[1] = sg / n; o[2] = sb / n; }
        }
    }
    /* couleurs 15 bits : arrondi tramé (hasard collé à la texture : la moyenne est gardée), rangées par carreaux */
    for (int l = 0; l <= NEIGE_L; l++) {
        const float *a = fb + 3 * off[l]; u16 *d = dst + neige_off[l]; int w = W >> l, sc = 1 << l;
        for (int y = 0; y < w; y++) for (int x = 0; x < w; x++) {
            const float *o = a + 3 * ((size_t)y * w + x);
            u16 fg = fl[(size_t)(y * sc) * W + x * sc], val;
            if (o[0] < 0) val = fg;
            else {
                int X = (u0 * F >> l) + x, Y = (v0 * F >> l) + y, ch[3];
                for (int k = 0; k < 3; k++) {
                    int q = (int)(o[k] + h01(hsh(X, Y, 30 + l * 3 + k)));
                    ch[k] = q < 0 ? 0 : q > 31 ? 31 : q;
                }
                val = (u16)(ch[0] | ch[1] << 5 | ch[2] << 10);
                if (!val) val = 0x0421;
                val |= fg;
            }
            d[neige_idx(x, y, w)] = val;
        }
    }
    free(fb); free(fl);
}
