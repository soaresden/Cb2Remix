/* Textes redessinés : rendu des recettes (contours quadratiques, règle non nulle, 4 x 4 échantillons par point),
 * remplissage ligne par ligne et ombre, à F points par texel. Une image par recette, faite au premier besoin. */
#include "hd2d.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct { float x0, y0, x1, y1; } Edge;

static void add_seg(Edge **e, int *n, int *cap, float x0, float y0, float x1, float y1) {
    if (y0 == y1) return;
    if (*n == *cap) { *cap = *cap ? *cap * 2 : 1024; *e = realloc(*e, sizeof **e * *cap); }
    (*e)[(*n)++] = (Edge){ x0, y0, x1, y1 };
}

/* contours -> segments (en points de l'image, échelle F) */
static int edges(const Hd2dRecette *r, float F, Edge **out) {
    Edge *e = 0; int n = 0, cap = 0; const short *p = r->pts;
    for (int c = 0; c < r->ncont; c++) {
        int m = r->cnt[c];
        float X[1024], Y[1024]; int on[1024];
        if (m > 1024) { p += 2 * m; continue; }
        for (int i = 0; i < m; i++) { X[i] = (p[2 * i] >> 1) * F / 32.0f; Y[i] = p[2 * i + 1] * F / 32.0f; on[i] = p[2 * i] & 1; }
        p += 2 * m;
        int k0 = -1; for (int i = 0; i < m; i++) if (on[i]) { k0 = i; break; }
        float sx, sy;
        if (k0 < 0) { sx = (X[0] + X[1]) / 2; sy = (Y[0] + Y[1]) / 2; k0 = 0; }   /* rare : aucun point sur la courbe */
        else { sx = X[k0]; sy = Y[k0]; }
        float cx = sx, cy = sy, qx = 0, qy = 0; int hasq = 0;
        for (int s = 1; s <= m; s++) {
            int i = (k0 + s) % m;
            float px = X[i], py = Y[i];
            if (s == m) { px = sx; py = sy; }
            if (on[i] || s == m) {
                if (!hasq) add_seg(&e, &n, &cap, cx, cy, px, py);
                else { float lx = cx, ly = cy; for (int t = 1; t <= 8; t++) { float u = t / 8.0f, a = (1 - u) * (1 - u), b = 2 * (1 - u) * u, d = u * u, nx = a * cx + b * qx + d * px, ny = a * cy + b * qy + d * py; add_seg(&e, &n, &cap, lx, ly, nx, ny); lx = nx; ly = ny; } }
                cx = px; cy = py; hasq = 0;
            } else {
                if (hasq) {   /* deux points hors courbe : point sur la courbe implicite au milieu */
                    float mx = (qx + px) / 2, my = (qy + py) / 2, lx = cx, ly = cy;
                    for (int t = 1; t <= 8; t++) { float u = t / 8.0f, a = (1 - u) * (1 - u), b = 2 * (1 - u) * u, d = u * u, nx = a * cx + b * qx + d * mx, ny = a * cy + b * qy + d * my; add_seg(&e, &n, &cap, lx, ly, nx, ny); lx = nx; ly = ny; }
                    cx = mx; cy = my;
                }
                qx = px; qy = py; hasq = 1;
            }
        }
    }
    *out = e; return n;
}

static int fcmp(const void *a, const void *b) { float x = ((const float *)a)[0], y = ((const float *)b)[0]; return x < y ? -1 : x > y; }

/* couverture (0..16) de chaque point, image W x H */
static void cover(const Edge *e, int n, int W, int H, unsigned char *cov) {
    enum { SS = 4 };
    memset(cov, 0, (size_t)W * H);
    float *xs = malloc(sizeof(float) * 2 * (n + 1));
    for (int sy = 0; sy < H * SS; sy++) {
        float y = (sy + 0.5f) / SS; int k = 0;
        for (int i = 0; i < n; i++) {
            const Edge *g = &e[i];
            int up = g->y0 <= y && g->y1 > y, dn = g->y1 <= y && g->y0 > y;
            if (!up && !dn) continue;
            xs[2 * k] = g->x0 + (y - g->y0) / (g->y1 - g->y0) * (g->x1 - g->x0); xs[2 * k + 1] = up ? 1.0f : -1.0f; k++;
        }
        qsort(xs, k, 2 * sizeof(float), fcmp);
        int wn = 0;
        for (int j = 0; j + 1 < k; j++) {
            wn += (int)xs[2 * j + 1];
            if (!wn) continue;
            int l = (int)ceilf(xs[2 * j] * SS - 0.5f), r = (int)ceilf(xs[2 * j + 2] * SS - 0.5f);
            if (l < 0) l = 0; if (r > W * SS) r = W * SS;
            for (int x = l; x < r; x++) cov[(size_t)(sy / SS) * W + x / SS]++;
        }
    }
    free(xs);
}

static unsigned short mix(unsigned short a, unsigned short b, int t /* 0..16 : part de b */) {
    int r = ((a & 31) * (16 - t) + (b & 31) * t + 8) >> 4, g = (((a >> 5) & 31) * (16 - t) + ((b >> 5) & 31) * t + 8) >> 4,
        bl = (((a >> 10) & 31) * (16 - t) + ((b >> 10) & 31) * t + 8) >> 4;
    unsigned short c = (unsigned short)(r | g << 5 | bl << 10 | ((t >= 8 ? b : a) & 0x8000));
    return c ? c : 0x8000;
}

/* couleur de remplissage au point y : dégradé continu entre les centres des lignes de texels (le jeu montre des bandes
 * d'un texel ; redessiné, le dégradé est lisse). Une ligne sans couleur (0) prend celle de sa voisine. */
static unsigned short row_at(const Hd2dRecette *r, int y, int F) {
    float t = (y + 0.5f) / F - 0.5f; int a = (int)floorf(t), b = a + 1, k = (int)((t - a) * 16 + 0.5f);
    if (a < 0) a = 0; if (b >= r->h) b = r->h - 1; if (a >= r->h) a = r->h - 1;
    unsigned short ca = r->rows[a], cb = r->rows[b];
    if (!ca) return cb; if (!cb) return ca;
    return mix(ca, cb, k);
}

static unsigned short **imgs; static int *img_f;

int hd2d_partiels(const int **out) {
    static int *part, npart = -1;
    if (npart < 0) {
        npart = 0; part = malloc(sizeof(int) * (hd2d_nrecettes + 1));
        if (part) for (int i = 0; i < hd2d_nrecettes; i++) { const Hd2dRecette *r = &hd2d_recettes[i]; if (r->ew != r->w || r->eh != r->h || r->ox || r->oy) part[npart++] = i; }
    }
    *out = part; return part ? npart : 0;
}

int hd2d_find(unsigned sum, int w, int h) {
    for (int i = 0; i < hd2d_nrecettes; i++) if (hd2d_recettes[i].sum == sum && hd2d_recettes[i].w == w && hd2d_recettes[i].h == h) return i;
    return -1;
}

/* une recette (un calque) -> image W F x H F, 0 = transparent */
static unsigned short *render(const Hd2dRecette *r, int F) {
    int W = r->w * F, H = r->h * F;
    Edge *e; int n = edges(r, (float)F, &e);
    unsigned char *cov = malloc((size_t)W * H);
    unsigned short *o = malloc((size_t)W * H * 2);
    if (!cov || !o) { free(cov); free(o); free(e); return 0; }
    cover(e, n, W, H, cov); free(e);
    if (r->wgt) {   /* graisse : le remplissage grossi ou aminci d'un disque, puis bords adoucis (moyenne 3 x 3) */
        int G = (abs(r->wgt) * F + 8) / 16;
        unsigned char *m = malloc((size_t)W * H), *m2 = malloc((size_t)W * H);
        if (m && m2 && G > 0) {
            int grow = r->wgt > 0;
            for (size_t k = 0; k < (size_t)W * H; k++) m[k] = (cov[k] >= 8) == grow;   /* grossir l'un = amincir l'autre */
            memcpy(m2, m, (size_t)W * H);
            for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
                if (!m[(size_t)y * W + x]) continue;
                for (int j = -G; j <= G; j++) for (int k = -G; k <= G; k++) {
                    if (j * j + k * k > G * G + G) continue;
                    int yy = y + j, xx = x + k;
                    if (yy >= 0 && xx >= 0 && yy < H && xx < W) m2[(size_t)yy * W + xx] = 1;
                }
            }
            for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
                int a = 0;
                for (int j = -1; j <= 1; j++) for (int k = -1; k <= 1; k++) {
                    int yy = y + j < 0 ? 0 : y + j >= H ? H - 1 : y + j, xx = x + k < 0 ? 0 : x + k >= W ? W - 1 : x + k;
                    a += m2[(size_t)yy * W + xx] == grow;
                }
                cov[(size_t)y * W + x] = (unsigned char)((a * 16 + 4) / 9);
            }
        }
        free(m); free(m2);
    }
    /* contour : remplissage grossi d'un disque de rayon orad ; ombre : remplissage + contour, décalés */
    int dx = r->sdx * F, dy = r->sdy * F, R = (r->orad * F + 8) / 16;
    unsigned char *dk = calloc((size_t)W * H, 1);
    if (!dk) { free(cov); free(o); return 0; }
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        if (cov[(size_t)y * W + x] < 8) continue;
        for (int j = -R; j <= R; j++) for (int k = -R; k <= R; k++) {
            if (j * j + k * k > R * R + R) continue;
            int yy = y + j, xx = x + k;
            if (yy < 0 || xx < 0 || yy >= H || xx >= W) continue;
            dk[(size_t)yy * W + xx] = 1;
        }
    }
    /* trous des lettres (boucles du 8, du 6, du A : vides que le remplissage entoure, sans passage vers le bord de
     * l'image) : le contour n'y entre que de la moitié de son épaisseur ; l'anneau sombre reste, le centre reste
     * transparent comme dans le jeu (sinon un petit trou se bouche en noir) */
    if (R >= 2) {
        unsigned char *out = malloc((size_t)W * H); int *st = malloc(sizeof(int) * (size_t)W * H);
        if (out && st) {
            int sp = 0;
            memset(out, 0, (size_t)W * H);
            for (int y = 0; y < H; y++) for (int x = 0; x < W; x++)
                if ((y == 0 || x == 0 || y == H - 1 || x == W - 1) && cov[(size_t)y * W + x] < 8 && !out[(size_t)y * W + x]) { out[(size_t)y * W + x] = 1; st[sp++] = y * W + x; }
            while (sp) {                                  /* dehors : vide relié au bord */
                int k = st[--sp], y = k / W, x = k % W;
                int nb[4] = { y > 0 ? k - W : -1, y < H - 1 ? k + W : -1, x > 0 ? k - 1 : -1, x < W - 1 ? k + 1 : -1 };
                for (int q = 0; q < 4; q++) if (nb[q] >= 0 && !out[nb[q]] && cov[nb[q]] < 8) { out[nb[q]] = 1; st[sp++] = nb[q]; }
            }
            int R2 = (R + 1) / 2;
            for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
                size_t k = (size_t)y * W + x;
                if (out[k] || cov[k] >= 8 || !dk[k]) continue;
                int near = 0;                                 /* trou : contour seulement près du remplissage */
                for (int j = -R2; j <= R2 && !near; j++) for (int i = -R2; i <= R2; i++) {
                    if (j * j + i * i > R2 * R2 + R2) continue;
                    int yy = y + j, xx = x + i;
                    if (yy >= 0 && xx >= 0 && yy < H && xx < W && cov[(size_t)yy * W + xx] >= 8) { near = 1; break; }
                }
                if (!near) dk[k] = 0;
            }
        }
        free(out); free(st);
    }
    if (dx || dy) for (int y = H - 1; y >= 0; y--) for (int x = W - 1; x >= 0; x--) {
        int sx = x - dx, sy = y - dy;
        if (sx >= 0 && sy >= 0 && sx < W && sy < H && (dk[(size_t)sy * W + sx] & 1)) dk[(size_t)y * W + x] |= 2;
    }
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        int fc = cov[(size_t)y * W + x];
        unsigned short fill = row_at(r, y, F), c = 0;
        if (dk[(size_t)y * W + x]) c = mix(r->shadow, fill, fc);
        else if (fc >= 8) c = fill;
        o[(size_t)y * W + x] = c;
    }
    free(dk);
    free(cov);
    return o;
}

/* Les recettes qui suivent avec la même empreinte sont des calques de la même image (morceaux de couleurs différentes :
 * « /8 », « km/h »), posés dans l'ordre par-dessus. */
static const unsigned short *vg_image(int F);
const unsigned short *hd2d_image(int i, int F) {
    if (i == hd2d_nrecettes) return vg_image(F);   /* numéro de version (recette virtuelle) */
    if (i < 0 || i >= hd2d_nrecettes) return 0;
    if (!imgs) { imgs = calloc(hd2d_nrecettes, sizeof *imgs); img_f = calloc(hd2d_nrecettes, sizeof *img_f); if (!imgs || !img_f) return 0; }
    if (imgs[i] && img_f[i] == F) return imgs[i];
    const Hd2dRecette *r = &hd2d_recettes[i];
    unsigned short *o = render(r, F);
    if (!o) return 0;
    size_t N = (size_t)r->w * F * r->h * F;
    for (int j = i + 1; j < hd2d_nrecettes && hd2d_recettes[j].sum == r->sum && hd2d_recettes[j].w == r->w && hd2d_recettes[j].h == r->h; j++) {
        unsigned short *q = render(&hd2d_recettes[j], F);
        if (!q) break;
        for (size_t k = 0; k < N; k++) if (q[k]) o[k] = q[k];
        free(q);
    }
    free(imgs[i]); imgs[i] = o; img_f[i] = F;
    return o;
}

/* Glyphes de la petite police à chasse fixe (hd2d_chasse, cases 8 x 12) et de la police système (hd2d_chasse8, cases
 * 8 x 8), recomposés par gpu.c : bords gauche et droit de l'encre visible (remplissage, contour et ombre compris), en
 * texels de la case. Rend 1 si la recette est un glyphe de la liste demandée (2 : trait plat, encre d'au plus 1,5 texel
 * de haut : - _). */
static int chasse_encre(int i, int liste, float *l, float *r) {
    static signed char *ok, *plat; static float *el, *er;   /* ok : 1 petite police, 2 police système, -1 aucune */
    if (i < 0 || i >= hd2d_nrecettes) return 0;
    if (!ok) {
        ok = calloc(hd2d_nrecettes, 1); plat = calloc(hd2d_nrecettes, 1); el = calloc(hd2d_nrecettes, sizeof *el); er = calloc(hd2d_nrecettes, sizeof *er);
        if (!ok || !plat || !el || !er) { free(ok); free(plat); free(el); free(er); ok = 0; return 0; }
        for (int k = 0; k < hd2d_nrecettes; k++) {
            const Hd2dRecette *R = &hd2d_recettes[k]; int quoi = -1;
            for (int c = 0; c < hd2d_nchasse && quoi < 0; c++) if (hd2d_chasse[c] == R->sum && R->w == 8 && R->h == 12) quoi = 1;
            for (int c = 0; c < hd2d_nchasse8 && quoi < 0; c++) if (hd2d_chasse8[c] == R->sum && R->w == 8 && R->h == 8) quoi = 2;
            if (quoi < 0) { ok[k] = -1; continue; }
            int np = 0; for (int q = 0; q < R->ncont; q++) np += R->cnt[q];
            float mn = 1e9f, mx = -1e9f, ymn = 1e9f, ymx = -1e9f;
            for (int q = 0; q < np; q++) {
                float x = (R->pts[2 * q] >> 1) / 32.0f, y = R->pts[2 * q + 1] / 32.0f;
                if (x < mn) mn = x; if (x > mx) mx = x; if (y < ymn) ymn = y; if (y > ymx) ymx = y;
            }
            if (np == 0) { ok[k] = -1; continue; }
            el[k] = mn - R->orad / 16.0f; er[k] = mx + R->orad / 16.0f + R->sdx; ok[k] = (signed char)quoi; plat[k] = ymx - ymn <= 1.5f;
        }
    }
    if (ok[i] != liste) return 0;
    if (l) *l = el[i]; if (r) *r = er[i];
    return liste == 2 && plat[i] ? 2 : 1;
}
int hd2d_chasse_encre(int i, float *l, float *r) { return chasse_encre(i, 1, l, r); }
int hd2d_chasse8_encre(int i, float *l, float *r) { return chasse_encre(i, 2, l, r); }

/* ---- numéro de version du Remix (écran titre) : « v » + chiffres lus dans les texels, redessinés en vectoriel.
 * title.py rend le texte avec Pillow (Liberation Sans, 8 points : chasse de 4 texels pour « v » et les chiffres), garde
 * les texels d'alpha >= 40 et les ramène au gris de la palette le plus proche (fond noir, transparent). La lecture
 * refait ce rendu avec les modèles des glyphes (hd2d_vg_alpha) : pour chaque nombre de chiffres et chaque calage (à un
 * texel près), chaque case prend le chiffre dont l'encre colle le mieux, puis le rendu entier est comparé aux texels.
 * Quelques texels d'écart sont admis (Pillow / FreeType d'une autre machine). */
static int vg_gris(unsigned short t, int *l) {
    int r = t & 31, g = (t >> 5) & 31, b = (t >> 10) & 31, mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    *l = r + g + b; return mx - mn <= 3;
}
/* rendu attendu (alpha 0..255) des glyphes gl[0..n) posés à la plume px, ligne du haut ty, dans a (w x h) */
static void vg_rendu(const int *gl, int n, int px, int ty, int w, int h, int *a) {
    memset(a, 0, sizeof(int) * w * h);
    for (int k = 0; k < n; k++) for (int j = 0; j < HD2D_VG_MH; j++) for (int i = 0; i < HD2D_VG_MW; i++) {
        int x = px + k * hd2d_vg_pas + i, y = ty + j, v = hd2d_vg_alpha[gl[k]][j][i];
        if (v && x >= 0 && y >= 0 && x < w && y < h) { int s = a[y * w + x] + v; a[y * w + x] = s > 255 ? 255 : s; }
    }
}
/* écart du rendu aux texels sur les colonnes [c0, c1) : texels d'encre différents (x 64) + écart des intensités */
static int vg_ecart(const int *a, const int *ob, int w, int h, int c0, int c1) {
    int e = 0;
    if (c0 < 0) c0 = 0; if (c1 > w) c1 = w;
    for (int y = 0; y < h; y++) for (int x = c0; x < c1; x++) {
        int k = y * w + x, ia = a[k] >= 40, io = ob[k] > 0;
        e += (ia != io) * 64 + abs((ia ? a[k] : 0) - ob[k]) / 16;
    }
    return e;
}
int hd2d_version_lit(const unsigned short *t, int w, int h, Hd2dVersion *v) {
    enum { NMAX = 4 };
    int x0 = w, y0 = h, x1 = -1, y1 = -1, lmax = 0, nink = 0;
    if (w <= 0 || h <= 0 || w * h > 4096) return 0;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        unsigned short c = t[y * w + x]; int l;
        if (!c) continue;
        if (!vg_gris(c, &l)) return 0;                    /* autre chose que du gris sur noir : pas le numéro */
        if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y;
        if (l > lmax) lmax = l; nink++;
    }
    if (x1 < 0 || y1 - y0 > HD2D_VG_MH - 1 || y1 - y0 < 4 || x1 - x0 + 1 > (NMAX + 1) * hd2d_vg_pas + 2 || x1 - x0 + 1 < 2 * hd2d_vg_pas) return 0;
    /* intensité observée ramenée à l'alpha : le texel le plus clair vaut l'alpha le plus fort des modèles (225) */
    static int ob[4096], a[4096];
    for (int k = 0; k < w * h; k++) { int l; vg_gris(t[k], &l); ob[k] = t[k] ? l * 225 / (lmax ? lmax : 1) : 0; }
    int best = 1 << 30, bgl[NMAX + 1] = { 0 }, bn = 0, bpx = 0, bty = 0;
    for (int n = 1; n <= NMAX; n++) for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++) {
        int px = x0 + dx, ty = y0 - 2 + dy, gl[NMAX + 1];
        if (abs(x1 + 1 - (px + n * hd2d_vg_pas + 4)) > 2) continue;   /* le dernier chiffre finit à la plume + 4 */
        gl[0] = 0;                                        /* « v » */
        for (int k = 1; k <= n; k++) {
            int bd = 1 << 30, bc = 1;
            int c0 = px + k * hd2d_vg_pas, c1 = k == n ? w : c0 + hd2d_vg_pas;   /* la colonne commune avec la case suivante est jugée avec elle */
            for (int d = 1; d < HD2D_VG_N; d++) {
                gl[k] = d; vg_rendu(gl, k + 1, px, ty, w, h, a);
                int e = vg_ecart(a, ob, w, h, c0, c1);
                if (e < bd) { bd = e; bc = d; }
            }
            gl[k] = bc;
        }
        vg_rendu(gl, n + 1, px, ty, w, h, a);
        int e = vg_ecart(a, ob, w, h, 0, w);
        if (e < best) { best = e; bn = n; bpx = px; bty = ty; memcpy(bgl, gl, sizeof gl); }
    }
    if (!bn) return 0;
    vg_rendu(bgl, bn + 1, bpx, bty, w, h, a);
    int diff = 0;
    for (int k = 0; k < w * h; k++) diff += (a[k] >= 40) != (ob[k] > 0);
    if (diff > 2 + nink / 10) return 0;                  /* trop loin du rendu de la police : pas le numéro */
    /* gris plein (alpha 255) : moindres carrés canal par canal sur les texels d'encre (texel = gris x alpha / 255) */
    double sr = 0, sg = 0, sb = 0, saa = 0;
    for (int k = 0; k < w * h; k++) if (t[k] && a[k] >= 40) {
        double al = a[k] / 255.0; sr += (t[k] & 31) * al; sg += ((t[k] >> 5) & 31) * al; sb += ((t[k] >> 10) & 31) * al; saa += al * al;
    }
    if (saa <= 0) return 0;
    int r = (int)(sr / saa + 0.5), g = (int)(sg / saa + 0.5), bl = (int)(sb / saa + 0.5);
    if (r > 31) r = 31; if (g > 31) g = 31; if (bl > 31) bl = 31;
    memset(v, 0, sizeof *v);
    for (int k = 0; k <= bn; k++) v->txt[k] = hd2d_vg[bgl[k]].ch;
    v->px = bpx; v->ty = bty; v->x0 = x0; v->y0 = y0; v->x1 = x1; v->y1 = y1; v->err = diff;
    v->fill = (unsigned short)(r | g << 5 | bl << 10); if (!v->fill) v->fill = 0x8000;
    return 1;
}

/* recette virtuelle du numéro (une seule : un écran titre à la fois) ; ses points sont refaits à chaque nouveau numéro */
static Hd2dRecette vg_rec; static short vg_pts[2 * 2048]; static unsigned short vg_cnt[64], vg_rows[16];
static int vg_gen;                                        /* change à chaque nouvelle recette : image à refaire */
int hd2d_version_recette(const Hd2dVersion *v, int zx, int zy, int ew, int eh) {
    /* contours de la police à 8 texels le cadratin (8 points de Pillow), avances de la police (sans arrondi), plume du
     * « v » et ligne de base du rendu reconnu : même taille et même place que le texte d'origine, à 1/32 de texel près */
    float s = 8.0f / hd2d_vg_upem, pen = 0;
    int bx = zx + v->px - 2, by = zy + v->ty, np = 0, nc = 0;
    int W = (v->x1 - v->px) + 6, H = HD2D_VG_MH + 2;
    if (bx < 0) bx = 0; if (by < 0) by = 0; if (bx + W > ew) W = ew - bx; if (by + H > eh) H = eh - by;
    if (W <= 0 || H <= 0 || H > 16) return -1;
    float ox = zx + v->px - bx, base = zy + v->ty + hd2d_vg_asc - by;   /* plume et ligne de base dans la zone */
    for (const char *c = v->txt; *c; c++) {
        const Hd2dVGlyphe *g = 0;
        for (int k = 0; k < HD2D_VG_N; k++) if (hd2d_vg[k].ch == *c) g = &hd2d_vg[k];
        if (!g) return -1;
        const short *p = &hd2d_vg_pts[2 * g->pt0];
        for (int q = 0; q < g->nc; q++) {
            int m = hd2d_vg_cnt[g->c0 + q];
            if (nc >= 64 || np + m > 2048) return -1;
            vg_cnt[nc++] = (unsigned short)m;
            for (int i = 0; i < m; i++, p += 2) {
                float x = ox + pen + (p[0] >> 1) * s, y = base - p[1] * s;
                vg_pts[2 * np] = (short)((int)lroundf(x * 32) * 2 + (p[0] & 1)); vg_pts[2 * np + 1] = (short)lroundf(y * 32); np++;
            }
        }
        pen += g->adv * s;
    }
    /* même numéro au même endroit (élément relu) : la recette et son image restent */
    static char txt[8]; static int key[6];
    int k2[6] = { bx, by, W, H, ew, eh };
    if (vg_rec.w && !strcmp(txt, v->txt) && !memcmp(key, k2, sizeof k2) && vg_rows[0] == v->fill) return hd2d_nrecettes;
    memcpy(txt, v->txt, sizeof txt); memcpy(key, k2, sizeof k2);
    for (int j = 0; j < H; j++) vg_rows[j] = v->fill;
    vg_rec = (Hd2dRecette){ 0, (short)W, (short)H, vg_pts, vg_cnt, (short)nc, vg_rows, 0x8000, 0, 0, 0, 0, (short)ew, (short)eh, (short)bx, (short)by };
    vg_gen++;
    return hd2d_nrecettes;
}
const Hd2dRecette *hd2d_recette(int i) { return i == hd2d_nrecettes ? &vg_rec : &hd2d_recettes[i]; }
static const unsigned short *vg_image(int F) {
    static unsigned short *im; static int f, gen;
    if (im && f == F && gen == vg_gen) return im;
    if (!vg_rec.w) return 0;
    free(im); im = render(&vg_rec, F); f = F; gen = vg_gen;
    return im;
}
