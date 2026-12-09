/* Neige du sol redessinée : chaque texture de neige reconnue (fx_classify, gpu.c) est redessinée 16 fois plus fine,
 * comme les textes du jeu (hd2d) : même palette, mêmes couleurs, aucun lissage. Tout est calculé à l'exécution depuis
 * les texels de la mémoire vidéo (disque du joueur) : seuls ce code et ses paramètres sont dans le dépôt.
 *
 * Synthèse guidée par l'original, par blocs de 32 x 32 texels d'une page (et une palette) :
 *  - chaque point fin prend la couleur d'un texel d'origine : celui sous le point, déplacé par un petit champ de
 *    déformation (bruit doux de période ~1,3 texel et 0,6 texel, amplitude ~0,6 texel). Les carrés des texels
 *    deviennent des plaques de neige soufflée aux bords irréguliers, sans couleur nouvelle : la répartition clair /
 *    sombre et la teinte moyenne sont celles de la texture (la déformation, de moyenne nulle, ne fait que déplacer les
 *    limites) ;
 *  - un grain de poudreuse : une partie des points (~14 %) passe d'un cran (1/31) plus clair ou plus sombre, en petits
 *    amas de 2 à 3 points (creux et bosses) et en points isolés ; autant de clairs que de sombres, la moyenne ne change
 *    pas ;
 *  - seuls les texels de neige (gris ou blancs, à peine bleutés, pas trop sombres) sont redessinés : un texel de roche
 *    (brun, très sombre) reste tel quel ; la déformation ne prend jamais un texel trop différent (pas de neige qui
 *    déborde sur la roche ni l'inverse), ni un texel hors de la texture du point (zone lim : rectangles UV des
 *    polygones qui la lisent, gpu.c ; entre deux textures d'une page, des bandes lues avec une autre palette).
 * Le bruit est pris dans les coordonnées de la page (texels et points fins) : continu d'un bloc à l'autre, sans
 * dépendre de l'endroit où il est vu. Le jeu répète ses textures de façon irrégulière (période 125 ou 126 texels) :
 * pas de raccord périodique exact possible, mais chaque bord voit les vrais texels voisins et le grain est plus fin
 * qu'un tiers de texel, d'où aucune couture. Les niveaux 1 à 4 (8, 4, 2 et 1 point(s) par texel) sont les moyennes
 * 2 x 2 du niveau d'au-dessus (mipmap) : au loin, le grain se fond en la couleur de son texel, rien ne scintille.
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

/* réglages (NEIGE_TUNE="nom=valeur,..." pour essayer) */
static struct { const char *n; float v; } T[] = {
    { "wa", 0.6f },     /* déformation des contours : amplitude (texels) */
    { "wb", 0.5f },     /* part de la petite taille dans la déformation */
    { "wf", 0.75f },    /* déformation : fréquence de la grande taille (par texel ; la petite : 2,3 fois plus) */
    { "ga", 1.0f },     /* grain : poids du bruit en amas (2,5 points fins) */
    { "gw", 0.3f },     /* grain : poids du bruit point par point */
    { "gt", 0.7f },     /* grain : seuil (au-delà : un cran plus clair, en deçà de -gt : un cran plus sombre) */
    { "lb", 0.5f },     /* choix du niveau : log2 de la taille minimale d'un point à l'écran (0,5 : ~1,4 pixel) */
};
enum { WA, WB, WF, GA, GW, GT, LB, NT };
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
/* bruit de valeurs lissé, -1..1 (réseau de pas 1) */
static inline float vn(float x, float y, u32 s) {
    int ix = ifloor(x), iy = ifloor(y); float fx = x - (float)ix, fy = y - (float)iy;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    float a = h01(hsh(ix, iy, s)), b = h01(hsh(ix + 1, iy, s)), c = h01(hsh(ix, iy + 1, s)), d = h01(hsh(ix + 1, iy + 1, s));
    return (a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy) * 2 - 1;
}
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

void neige_bloc(const u16 *src, const u8 *lim, int u0, int v0, u16 *dst) {
    static __thread u16 out[NEIGE_PX];                   /* niveaux en lignes, rangés par carreaux à la fin */
    const int F = NEIGE_F, W = NEIGE_B * F, M = NEIGE_M, SW = NEIGE_SRC;
    const float iF = 1.0f / F, wa = T[WA].v, wb = T[WA].v * T[WB].v, wf = T[WF].v, wf2 = T[WF].v * 2.3f, ga = T[GA].v, gw = T[GW].v, gt = T[GT].v;
    u16 *o = out;
    for (int y = 0; y < W; y++) {
        float v = (float)v0 + (y + 0.5f) * iF;
        int cv = y / F;
        for (int x = 0; x < W; x++) {
            int cu = x / F;
            u16 c = src[(cv + M) * SW + cu + M];
            if (!neige_ok(c)) { o[y * W + x] = c; continue; }
            float u = (float)u0 + (x + 0.5f) * iF;
            float du = wa * vn(u * wf, v * wf, 1) + wb * vn(u * wf2, v * wf2, 3);
            float dv = wa * vn(u * wf, v * wf, 2) + wb * vn(u * wf2, v * wf2, 4);
            const u8 *l = &lim[(cv * NEIGE_B + cu) * 4];   /* reste dans la texture du texel */
            int su = ifloor(u + du), sv = ifloor(v + dv);
            su = su < l[0] ? l[0] : su > l[1] ? l[1] : su; sv = sv < l[2] ? l[2] : sv > l[3] ? l[3] : sv;
            su += M - u0; sv += M - v0;
            su = su < 0 ? 0 : su > SW - 1 ? SW - 1 : su; sv = sv < 0 ? 0 : sv > SW - 1 ? SW - 1 : sv;
            u16 s = src[sv * SW + su];
            if (!neige_ok(s) || !proche(c, s)) s = c;
            /* grain (coordonnées des points fins dans la page) */
            int X = u0 * F + x, Y = v0 * F + y;
            float g = ga * vn(X * 0.4f, Y * 0.4f, 7) + gw * (h01(hsh(X, Y, 9)) * 2 - 1);
            int st = g > gt ? 1 : g < -gt ? -1 : 0;
            int r = (s & 31) + st, gg = ((s >> 5) & 31) + st, b = ((s >> 10) & 31) + st;
            r = r < 0 ? 0 : r > 31 ? 31 : r; gg = gg < 0 ? 0 : gg > 31 ? 31 : gg; b = b < 0 ? 0 : b > 31 ? 31 : b;
            o[y * W + x] = (u16)((c & 0x8000) | r | gg << 5 | b << 10);
        }
    }
    /* mipmaps : moyenne des points opaques de chaque carré de 2 x 2 (en lignes ici, rangés par carreaux à la fin) */
    for (int l = 1; l <= NEIGE_L; l++) {
        const u16 *a = out + neige_off[l - 1]; u16 *d = out + neige_off[l];
        int wa2 = W >> (l - 1), wd = W >> l;
        for (int y = 0; y < wd; y++) for (int x = 0; x < wd; x++) {
            const u16 *q = a + (size_t)(2 * y) * wa2 + 2 * x;
            u16 k[4] = { q[0], q[1], q[wa2], q[wa2 + 1] };
            int sr = 0, sg = 0, sb = 0, n = 0;
            for (int i = 0; i < 4; i++) if (k[i] & 0x7fff) { sr += k[i] & 31; sg += (k[i] >> 5) & 31; sb += (k[i] >> 10) & 31; n++; }
            if (!n) { d[y * wd + x] = k[0]; continue; }
            int r = (sr * 2 + n) / (2 * n), g = (sg * 2 + n) / (2 * n), b = (sb * 2 + n) / (2 * n);
            u16 v = (u16)(r | g << 5 | b << 10);
            d[y * wd + x] = (u16)((k[0] & 0x8000) | (v ? v : 0x0421));
        }
    }
    for (int l = 0; l <= NEIGE_L; l++) {
        const u16 *a = out + neige_off[l]; u16 *d = dst + neige_off[l]; int w = W >> l;
        for (int y = 0; y < w; y++) for (int x = 0; x < w; x++) d[neige_idx(x, y, w)] = a[y * w + x];
    }
}
