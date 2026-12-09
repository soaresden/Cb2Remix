/* GPU : file de commandes GP0/GP1 et rendu logiciel.
 * Deux mémoires vidéo : celle d'origine (1024 x 512, 16 bits), exacte, que le jeu relit (textures, palettes, copies
 * vers le processeur), et une copie agrandie gpu_scale fois (x2 à x4), qui sert seulement à l'affichage. Chaque
 * primitive est dessinée dans les deux ; les textures et palettes sont toujours lues dans celle d'origine. */
#include "psx.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include "hd2d.h"
#include "apercu_parcours.h"
#include "arbres.h"
#include "ciel.h"
#include "fx.h"
#include "neige.h"
#include "costumes.h"
#include "vitesse.h"
#include "visages.h"

static u16 vram_buf[1024 * 512];
u16 *gpu_vram = vram_buf;
u16 *gpu_hvram;                   /* NULL en x1 */
int gpu_scale = 1;

static u32 stat_;                 /* bits de GPUSTAT gardés */
static int tex_x, tex_y, tex_depth, semi_mode, dither, draw_display, tex_disable, flip_x, flip_y;
static u32 tw_mask_x, tw_mask_y, tw_off_x, tw_off_y;
static int da_x1, da_y1, da_x2, da_y2, off_x, off_y;
static int set_mask, check_mask;
static int disp_x, disp_y, h1, h2, v1, v2, disp_mode, disp_off, dma_dir, irq;

static u32 cmd[16]; static int ncmd, need;
static int poly_line;             /* polyligne en cours */
/* transferts mémoire vidéo */
static int load_active, load_x, load_y, load_w, load_h, load_i;
static int store_active, store_x, store_y, store_w, store_h, store_i;
static u32 read_latch;

/* textures du rendu agrandi : la mémoire vidéo, ou la copie gardée avec une image enregistrée. Le dessin d'origine
 * (émulation) lit toujours vram_buf : le rendu peut se faire dans un autre fil pendant que l'émulation avance (main.c) */
static const u16 *tex_src = vram_buf;
/* Fil de rendu (main.c : image fluide dessinée pendant l'émulation du VBlank suivant) : ce que le rendu voit de
 * l'émulation (image affichée, VBlank, images enregistrées) est figé au lancement ; gpu_attente, posé par main.c, attend
 * la fin du rendu en cours avant tout ce qui toucherait à ce qu'il lit (autre rendu, échelle, sauvegarde rapide). */
static _Thread_local GpuFige fz;
void (*gpu_attente)(void);
static void sync_rendu(void) { if (gpu_attente) gpu_attente(); }
#define VR(x, y) vram_buf[((y) & 511) * 1024 + ((x) & 1023)]
#define TX(x, y) tex_src[((y) & 511) * 1024 + ((x) & 1023)]
/* coin haut-gauche du bloc S x S du pixel d'origine (x, y) dans la mémoire agrandie */
#define HSTRIDE (1024 * gpu_scale)
#define HP(x, y) (gpu_hvram + (size_t)(((y) & 511) * gpu_scale) * HSTRIDE + ((x) & 1023) * gpu_scale)

void gpu_flush(void);
static void threads_start(void);
void gpu_set_scale(int s) {
    sync_rendu();
    gpu_flush();
    if (s < 1) s = 1; if (s > 4) s = 4;
    if (s == gpu_scale && (s == 1) == (gpu_hvram == NULL)) return;
    free(gpu_hvram); gpu_hvram = NULL; gpu_scale = s;
    if (s == 1) return;
    gpu_hvram = malloc((size_t)1024 * s * 512 * s * 2);
    if (!gpu_hvram) { gpu_scale = 1; return; }
    threads_start();
    for (int y = 0; y < 512; y++)                 /* reprend l'image actuelle, agrandie */
        for (int x = 0; x < 1024; x++) {
            u16 c = vram_buf[y * 1024 + x], *p = HP(x, y);
            for (int j = 0; j < s; j++) for (int i = 0; i < s; i++) p[j * HSTRIDE + i] = c;
        }
}

void gpu_reset(void) {
    fx_vram_dirty(0, 0, 1024, 512);
    gpu_flush();
    memset(vram_buf, 0, sizeof vram_buf);
    if (gpu_hvram) memset(gpu_hvram, 0, (size_t)1024 * gpu_scale * 512 * gpu_scale * 2);
    stat_ = 0x14802000; tex_x = tex_y = tex_depth = semi_mode = dither = draw_display = tex_disable = 0;
    tw_mask_x = tw_mask_y = tw_off_x = tw_off_y = 0; da_x1 = da_y1 = 0; da_x2 = da_y2 = 0; off_x = off_y = 0;
    set_mask = check_mask = 0; disp_x = disp_y = 0; h1 = 0x200; h2 = 0xc00; v1 = 0x10; v2 = 0x100; disp_mode = 0; disp_off = 1;
    dma_dir = 0; irq = 0; ncmd = need = 0; poly_line = 0; load_active = store_active = 0;
}

static void texpage(u32 v) {
    tex_x = (v & 15) * 64; tex_y = ((v >> 4) & 1) * 256; semi_mode = (v >> 5) & 3; tex_depth = (v >> 7) & 3;
}

u32 gpu_stat(void) {
    u32 s = (u32)(tex_x / 64) | ((u32)(tex_y / 256) << 4) | ((u32)semi_mode << 5) | ((u32)tex_depth << 7) | ((u32)dither << 9)
          | ((u32)draw_display << 10) | ((u32)set_mask << 11) | ((u32)check_mask << 12) | ((u32)tex_disable << 15);
    s |= (u32)((disp_mode >> 6) & 1) << 16 | (u32)(disp_mode & 3) << 17 | (u32)((disp_mode >> 2) & 1) << 19 | (u32)((disp_mode >> 3) & 1) << 20
       | (u32)((disp_mode >> 4) & 1) << 21 | (u32)((disp_mode >> 5) & 1) << 22 | (u32)disp_off << 23 | (u32)irq << 24;
    s |= 0x1c000000u;                                   /* prêt à recevoir commandes, envoyer la mémoire, recevoir DMA */
    s |= (u32)dma_dir << 29;
    if (dma_dir == 1 || dma_dir == 2) s |= 1u << 25; else if (dma_dir == 3) s |= 1u << 25;
    int odd = (disp_mode & 0x20) ? (P->frames & 1) : (P->line & 1);
    if (P->line < hw_vbl_line) s |= (u32)odd << 31;
    if ((disp_mode & 0x20) && (P->frames & 1)) s |= 1u << 13;
    return s;
}

#include "gpu_prim.h"

static int pg_x, pg_y, pg_depth, clut_x, clut_y;   /* page et palette de la primitive en cours */

static void rstate(RState *s) {
    s->pg_x = pg_x; s->pg_y = pg_y; s->pg_depth = pg_depth; s->clut_x = clut_x; s->clut_y = clut_y;
    s->twmx = (int)tw_mask_x * 8; s->twox = (int)(tw_off_x & tw_mask_x) * 8;
    s->twmy = (int)tw_mask_y * 8; s->twoy = (int)(tw_off_y & tw_mask_y) * 8;
    s->semi_mode = semi_mode; s->set_mask = set_mask; s->check_mask = check_mask; s->ombre = 0;
    s->cx1 = da_x1; s->cy1 = da_y1; s->cx2 = da_x2 > 1023 ? 1023 : da_x2; s->cy2 = da_y2 > 511 ? 511 : da_y2;
}

/* ------------------------------------------------------------------ dessin d'un pixel */
static inline void plot(const RState *s, u16 *d, u16 c, int semi) {
    if (s->check_mask && (*d & 0x8000)) return;
    if (semi) {
        int br = *d & 31, bg = (*d >> 5) & 31, bb = (*d >> 10) & 31;
        int fr = c & 31, fg = (c >> 5) & 31, fb = (c >> 10) & 31, r, g, b;
        switch (s->semi_mode) {
        case 0: r = (br + fr) >> 1; g = (bg + fg) >> 1; b = (bb + fb) >> 1; break;
        case 1: r = br + fr; g = bg + fg; b = bb + fb; break;
        case 2:
            if (s->ombre) {   /* ombre du rider : B - F x B / 26 (neige : comme le jeu ; sol sombre : en proportion) */
                r = br - (fr * br + 13) / 26; g = bg - (fg * bg + 13) / 26; b = bb - (fb * bb + 13) / 26;
            } else { r = br - fr; g = bg - fg; b = bb - fb; }
            break;
        default: r = br + (fr >> 2); g = bg + (fg >> 2); b = bb + (fb >> 2); break;
        }
        r = r < 0 ? 0 : r > 31 ? 31 : r; g = g < 0 ? 0 : g > 31 ? 31 : g; b = b < 0 ? 0 : b > 31 ? 31 : b;
        c = (u16)(r | (g << 5) | (b << 10) | (c & 0x8000));
    }
    *d = c | (s->set_mask ? 0x8000 : 0);
}

static const int dith[4][4] = { { -4, 0, -3, 1 }, { 2, -2, 3, -1 }, { -3, 1, -4, 0 }, { 3, -1, 2, -2 } };
/* mélange de deux couleurs 15 bits (part q de b), tramé à la résolution de la cible : pas de marches dans les fondus */
static inline u16 spray_mix(u16 a, u16 b, float q, int X, int Y) {
    float d = (dith[Y & 3][X & 3] + 0.5f) * (1 / 8.0f) + 0.5f;
    int ar = a & 31, ag = (a >> 5) & 31, ab = (a >> 10) & 31;
    int r = ar + (int)(((b & 31) - ar) * q + d), g = ag + (int)((((b >> 5) & 31) - ag) * q + d), bl = ab + (int)((((b >> 10) & 31) - ab) * q + d);
    r = r < 0 ? 0 : r > 31 ? 31 : r; g = g < 0 ? 0 : g > 31 ? 31 : g; bl = bl < 0 ? 0 : bl > 31 ? 31 : bl;
    return (u16)(r | g << 5 | bl << 10 | (b & 0x8000));
}

/* texel (0 = transparent), lu dans tex_src (vram_buf pour le dessin d'origine, voir tex_src plus haut) */
static inline u16 texel(const u16 *tex_src, const RState *s, int u, int v) {
    u = (u & 255 & ~s->twmx) | s->twox; v = (v & 255 & ~s->twmy) | s->twoy;
    switch (s->pg_depth) {
    case 0: { u16 w = TX(s->pg_x + (u >> 2), s->pg_y + v); int i = (w >> ((u & 3) * 4)) & 15; return TX(s->clut_x + i, s->clut_y); }
    case 1: { u16 w = TX(s->pg_x + (u >> 1), s->pg_y + v); int i = (w >> ((u & 1) * 8)) & 255; return TX(s->clut_x + i, s->clut_y); }
    default: return TX(s->pg_x + u, s->pg_y + v);
    }
}

/* couleur d'un point ; (dx, dy) = coordonnées d'origine pour le tramage ; t = texel. Renvoie 0 si le texel est transparent. */
static inline int shade_t(const RState *s, int dx, int dy, int r, int g, int b, u16 t, int textured, int raw, int semi, int dth, u16 *out, int *osemi) {
    if (textured) {
        if (!t) return 0;
        u16 c;
        if (raw) c = t;
        else {
            int tr, tg, tb;
            if (dth) {
                int d = dith[dy & 3][dx & 3];
                tr = ((t & 31) * 8 * r / 128 + d) >> 3; tg = (((t >> 5) & 31) * 8 * g / 128 + d) >> 3; tb = (((t >> 10) & 31) * 8 * b / 128 + d) >> 3;
                if (tr < 0) tr = 0; if (tg < 0) tg = 0; if (tb < 0) tb = 0;
            } else { tr = (t & 31) * r >> 7; tg = ((t >> 5) & 31) * g >> 7; tb = ((t >> 10) & 31) * b >> 7; }
            c = (u16)((tr > 31 ? 31 : tr) | ((tg > 31 ? 31 : tg) << 5) | ((tb > 31 ? 31 : tb) << 10));
        }
        *out = c | (t & 0x8000); *osemi = semi && (t & 0x8000);
        return 1;
    }
    if (dth) { int d = dith[dy & 3][dx & 3]; r += d; g += d; b += d; }
    r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
    *out = (u16)((r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)); *osemi = semi;
    return 1;
}
static inline int shade(const u16 *tsrc, const RState *s, int dx, int dy, int r, int g, int b, int u, int v, int textured, int raw, int semi, int dth, u16 *out, int *osemi) {
    return shade_t(s, dx, dy, r, g, b, textured ? texel(tsrc, s, u, v) : 0, textured, raw, semi, dth, out, osemi);
}

/* ------------------------------------------------------------------ primitives (triangles et rectangles) */
int gpu_subpixel = 1, gpu_perspective = 1;
u32 gpu_flips;                    /* changements de l'image affichée (images réellement dessinées par le jeu) */


/* ------------------------------------------------------------------ textures HD (contours « vectorisés »)
 * Dans la mémoire agrandie (x2 à x4), les textures sont lues dans une version HF fois plus fine, calculée ici depuis
 * la mémoire vidéo d'origine (rien n'est stocké : tout vient du disque du joueur ; le jeu, lui, voit toujours la
 * mémoire d'origine). Calcul par tuiles de HT x HT texels (une page de texture, une palette). Pour chaque point fin,
 * les 3 x 3 texels voisins sont groupés par couleurs proches (le transparent à part) ; le groupe qui pèse le plus
 * (poids gaussiens selon la distance au point) l'emporte, et la couleur est mélangée (bilinéaire) entre les texels de
 * ce groupe seulement. Les contours entre couleurs différentes deviennent des courbes nettes, comme une image
 * vectorisée (lettres, chiffres, logos, silhouettes), et les dégradés deviennent lisses. Une tuile est refaite quand
 * ses texels ou sa palette changent (empreinte vérifiée à chaque lot). */
int gpu_hdtex = 0;
#define HT 32
#define HF 4
#define HW (HT * HF)
#define HD_MAX 3072
#define HD_SLOTS 8192
#ifndef HD_NEAR
#define HD_NEAR 5                         /* couleurs proches : écart de 5 au plus (sur 31) sur chaque composante */
#endif
#ifndef HD_S2
#define HD_S2 0.72f                       /* 2 sigma² des poids gaussiens (écart type 0,6 texel) */
#endif
typedef struct { u32 key, used; u64 sum; u16 *px; } HTile;
typedef struct { u32 key; u16 *px; } HJob;
/* cache de tuiles (adressage ouvert sur les clés) : tuiles lissées (hd_c) et neige redessinée (nd_c, neige.c) */
typedef struct { HTile *t; int n, max; int *slot; int nslot; } HCache;
static HTile hd_t[HD_MAX];
static int hd_slot[HD_SLOTS];             /* indice + 1 dans hd_t, 0 : vide */
static HCache hd_c = { hd_t, 0, HD_MAX, hd_slot, HD_SLOTS };
/* Neige redessinée : blocs de 32 x 32 texels, 16 points fins par texel et mipmaps (683 Ko chacun ; 160 blocs = 10
 * textures de 128 x 128 texels au plus, 109 Mo) */
#define ND_MAX 160
#define ND_SLOTS 512
static HTile nd_t[ND_MAX]; static int nd_slot[ND_SLOTS];
static HCache nd_c = { nd_t, 0, ND_MAX, nd_slot, ND_SLOTS };
static HJob nd_bq[ND_MAX]; static int nd_nb;
static u32 hd_pass;
static u16 **hd_ptr; static int hd_np, hd_cap;
static HJob hd_bq[HD_MAX]; static int hd_nb;
static float hd_g[HF][3], hd_o[HF];       /* poids gaussiens des voisins -1, 0, 1 ; décalage du point dans le texel */

static inline int hd_tex(const Prim *p, double fu, double fv, u16 *t) {
    int U = (int)(fu + 1024.0) - 1024, V = (int)(fv + 1024.0) - 1024;
    if (p->nrep) {
        int rf = p->rf, su = (int)((fu - U) * rf), sv = (int)((fv - V) * rf);
        if (su > rf - 1) su = rf - 1; if (sv > rf - 1) sv = rf - 1;
        for (int k = 0; k < p->nrep; k++) {
            unsigned x = (unsigned)((U & 255) - p->ru0[k]), y = (unsigned)((V & 255) - p->rv0[k]);
            if (x >= (unsigned)p->rw[k] || y >= (unsigned)p->rh[k]) continue;
            *t = p->rep[k][((size_t)y * rf + sv) * p->rw[k] * rf + x * rf + su];
            if (*t || !p->rbg[k]) return 1;
            *t = p->rbg[k][(size_t)y * p->rw[k] + x];              /* entre les lettres d'une recette partielle : le fond */
            return 1;                                                /* (0 : rien dessous, l'image y est transparente) */
        }
        if (!p->rpart) return 0;                                     /* hors des recettes entières : rien */
    }
    int su = (int)((fu - U) * HF), sv = (int)((fv - V) * HF);
    if (su > HF - 1) su = HF - 1; if (sv > HF - 1) sv = HF - 1;
    if (!p->hd) return 0;
    U &= 255; V &= 255;
    unsigned tx = (unsigned)((U >> 5) - p->htu0), ty = (unsigned)((V >> 5) - p->htv0);
    if (tx >= (unsigned)p->hntu || ty >= (unsigned)p->hntv) return 0;
    const u16 *px = hd_ptr[p->hd - 1 + ty * p->hntu + tx];
    if (!px) return 0;
    *t = px[((V & (HT - 1)) * HF + sv) * HW + (U & (HT - 1)) * HF + su];
    return 1;
}

static void hd_key(u32 k, int *tu, int *tv, int *px, int *py, int *dp, int *cx, int *cy) {
    *tu = k & 7; *tv = (k >> 3) & 7; *px = ((k >> 6) & 15) * 64; *py = ((k >> 10) & 1) * 256; *dp = (k >> 11) & 3;
    *cx = ((k >> 13) & 63) * 16; *cy = (k >> 19) & 511;
}
static inline u16 hd_texel(int px, int py, int dp, int cx, int cy, int u, int v) {
    u = u < 0 ? 0 : u > 255 ? 255 : u; v = v < 0 ? 0 : v > 255 ? 255 : v;
    switch (dp) {
    case 0: { u16 w = TX(px + (u >> 2), py + v); return TX(cx + ((w >> ((u & 3) * 4)) & 15), cy); }
    case 1: { u16 w = TX(px + (u >> 1), py + v); return TX(cx + ((w >> ((u & 1) * 8)) & 255), cy); }
    default: return TX(px + u, py + v);
    }
}
static inline int hd_near(u16 a, u16 b) {
    if (a == b) return 1;
    if (!a || !b || ((a ^ b) & 0x8000)) return 0;
    int dr = (a & 31) - (b & 31), dg = ((a >> 5) & 31) - ((b >> 5) & 31), db = ((a >> 10) & 31) - ((b >> 10) & 31);
    return abs(dr) <= HD_NEAR && abs(dg) <= HD_NEAR && abs(db) <= HD_NEAR;
}

/* Image « photo » (portrait d'un rider, peau, mur du menu) : plus de HD_PHOTO couleurs distinctes dans la palette
 * (8 bits) ou dans la tuile (15 bits). Les contours vectorisés y étalent les visages en taches (le groupe de couleurs
 * le plus lourd l'emporte sur chaque point) : ces tuiles gardent leurs texels tels quels, comme sans l'option. Les
 * textures à 16 couleurs (4 bits : lettres, logos, tenues des riders en course) sont toujours vectorisées. */
#ifndef HD_PHOTO
#define HD_PHOTO 64
#endif
static int hd_photo(int dp, int cx, int cy, u16 src[HT + 2][HT + 2]) {
    if (dp == 0) return 0;
    u32 seen[32768 / 32]; memset(seen, 0, sizeof seen);
    int n = 0;
    if (dp == 1) { for (int i = 0; i < 256; i++) { u16 c = TX(cx + i, cy) & 0x7fff; if (c && !(seen[c >> 5] & (1u << (c & 31)))) { seen[c >> 5] |= 1u << (c & 31); n++; } } }
    else for (int y = 0; y < HT + 2; y++) for (int x = 0; x < HT + 2; x++) { u16 c = src[y][x] & 0x7fff; if (c && !(seen[c >> 5] & (1u << (c & 31)))) { seen[c >> 5] |= 1u << (c & 31); n++; } }
    return n > HD_PHOTO;
}

static void hd_build(const HJob *j) {
    int tu, tv, px, py, dp, cx, cy; hd_key(j->key, &tu, &tv, &px, &py, &dp, &cx, &cy);
    static __thread u16 src[HT + 2][HT + 2];
    for (int y = 0; y < HT + 2; y++) for (int x = 0; x < HT + 2; x++) src[y][x] = hd_texel(px, py, dp, cx, cy, tu * HT + x - 1, tv * HT + y - 1);
    if (hd_photo(dp, cx, cy, src)) {         /* texels d'origine, chacun en bloc HF x HF */
        for (int ty = 0; ty < HT; ty++) for (int tx = 0; tx < HT; tx++) {
            u16 c = src[ty + 1][tx + 1], *o = j->px + (size_t)ty * HF * HW + tx * HF;
            for (int b = 0; b < HF; b++) for (int a = 0; a < HF; a++) o[b * HW + a] = c;
        }
        return;
    }
    for (int ty = 0; ty < HT; ty++) for (int tx = 0; tx < HT; tx++) {
        u16 c[9]; int cl[9], rep[9], nc = 0;
        for (int k = 0; k < 9; k++) {
            c[k] = src[ty + k / 3][tx + k % 3];
            int g = 0; while (g < nc && !hd_near(c[k], c[rep[g]])) g++;
            if (g == nc) rep[nc++] = k;
            cl[k] = g;
        }
        u16 *o = j->px + (size_t)ty * HF * HW + tx * HF;
        if (nc == 1 && !c[4]) { for (int b = 0; b < HF; b++) memset(o + b * HW, 0, HF * 2); continue; }
        for (int b = 0; b < HF; b++) for (int a = 0; a < HF; a++) {
            float tot[9] = { 0 };
            for (int k = 0; k < 9; k++) tot[cl[k]] += hd_g[b][k / 3] * hd_g[a][k % 3];
            int win = cl[4]; for (int g = 0; g < nc; g++) if (tot[g] > tot[win] + 1e-6f) win = g;
            u16 out;
            if (!c[rep[win]]) out = 0;
            else {
                /* bilinéaire entre les 4 texels les plus proches, ceux du groupe gagnant seulement */
                float ax = fabsf(hd_o[a]), ay = fabsf(hd_o[b]); int nx = hd_o[a] < 0 ? 0 : 2, ny = hd_o[b] < 0 ? 0 : 6;
                int kk[4] = { 4, 3 + nx, ny + 1, ny + nx }; float ww[4] = { (1 - ax) * (1 - ay), ax * (1 - ay), (1 - ax) * ay, ax * ay };
                float sr = 0, sg = 0, sb = 0, sw = 0; int best = -1; float bw = -1;
                for (int i = 0; i < 4; i++) if (cl[kk[i]] == win) {
                    u16 t = c[kk[i]]; sr += ww[i] * (t & 31); sg += ww[i] * ((t >> 5) & 31); sb += ww[i] * ((t >> 10) & 31); sw += ww[i];
                    if (ww[i] > bw) { bw = ww[i]; best = kk[i]; }
                }
                if (sw < 1e-4f) {
                    for (int k = 0; k < 9; k++) if (cl[k] == win) { float w = hd_g[b][k / 3] * hd_g[a][k % 3]; if (w > bw) { bw = w; best = k; } }
                    out = c[best];
                } else {
                    int r = (int)(sr / sw + 0.5f), g = (int)(sg / sw + 0.5f), bl = (int)(sb / sw + 0.5f);
                    out = (u16)(r | g << 5 | bl << 10 | (c[best] & 0x8000));
                    if (!out) out = c[best];
                }
            }
            o[b * HW + a] = out;
        }
    }
}

/* empreinte des texels (bord de m texels compris) et de la palette d'une tuile */
static u64 hd_sum(u32 k, int m) {
    int tu, tv, px, py, dp, cx, cy; hd_key(k, &tu, &tv, &px, &py, &dp, &cx, &cy);
    int u0 = tu * HT - m, u1 = tu * HT + HT - 1 + m, v0 = tv * HT - m, v1 = tv * HT + HT - 1 + m;
    if (u0 < 0) u0 = 0; if (v0 < 0) v0 = 0; if (u1 > 255) u1 = 255; if (v1 > 255) v1 = 255;
    int sh = dp == 0 ? 2 : dp == 1 ? 1 : 0;
    u64 h = 1469598103934665603ull;
    for (int v = v0; v <= v1; v++) for (int x = u0 >> sh; x <= u1 >> sh; x++) h = (h ^ TX(px + x, py + v)) * 1099511628211ull;
    if (dp < 2) for (int i = 0; i < (dp ? 256 : 16); i++) h = (h ^ TX(cx + i, cy)) * 1099511628211ull;
    return h;
}

static inline u32 hd_hash(const HCache *c, u32 k) { return ((k * 2654435761u) >> 12) % (u32)c->nslot; }
static void hd_reslot(HCache *c) {
    memset(c->slot, 0, sizeof *c->slot * c->nslot);
    for (int i = 0; i < c->n; i++) { u32 h = hd_hash(c, c->t[i].key); while (c->slot[h]) h = (h + 1) % (u32)c->nslot; c->slot[h] = i + 1; }
}
static HTile *hd_get(HCache *c, u32 k) {
    for (u32 h = hd_hash(c, k);; h = (h + 1) % (u32)c->nslot) { int i = c->slot[h]; if (!i) return 0; if (c->t[i - 1].key == k) return &c->t[i - 1]; }
}
static HTile *hd_add(HCache *c, u32 k) {
    if (c->n == c->max) {                 /* plein : on oublie les tuiles pas utilisées dans ce lot */
        int m = 0;
        for (int i = 0; i < c->n; i++) if (c->t[i].used == hd_pass) c->t[m++] = c->t[i]; else free(c->t[i].px);
        c->n = m; hd_reslot(c);
        if (c->n == c->max) return 0;
    }
    HTile *e = &c->t[c->n++]; e->key = k; e->px = 0; e->used = 0;
    u32 h = hd_hash(c, k); while (c->slot[h]) h = (h + 1) % (u32)c->nslot; c->slot[h] = c->n;
    return e;
}
/* tuile (tu, tv) de la texture de s dans le cache c : refaite (file q) si ses texels (bord de m texels compris) ou sa
 * palette ont changé */
static u16 *hd_tile_c(HCache *c, HJob *q, int *nq, size_t npx, int m, u64 salt, const RState *s, int tu, int tv) {
    int cx = s->pg_depth >= 2 ? 0 : s->clut_x, cy = s->pg_depth >= 2 ? 0 : s->clut_y;
    u32 k = 0x80000000u | (u32)tu | (u32)tv << 3 | (u32)(s->pg_x >> 6) << 6 | (u32)(s->pg_y >> 8) << 10 | (u32)(s->pg_depth & 3) << 11
          | (u32)((cx >> 4) & 63) << 13 | (u32)(cy & 511) << 19;
    HTile *e = hd_get(c, k);
    if (e && e->used == hd_pass) return e->px;
    u64 sum = hd_sum(k, m) ^ salt;
    if (!e) { if (!(e = hd_add(c, k))) return 0; e->sum = ~sum; }
    e->used = hd_pass;
    if (e->sum != sum || !e->px) {
        if (!e->px && !(e->px = malloc(npx * 2))) return 0;
        e->sum = sum; q[*nq].key = k; q[*nq].px = e->px; (*nq)++;
    }
    return e->px;
}
static u16 *hd_tile(const RState *s, int tu, int tv) { return hd_tile_c(&hd_c, hd_bq, &hd_nb, (size_t)HW * HW, 1, 0, s, tu, tv); }
/* Zones des textures de neige : rectangles UV des polygones qui les lisent (par page et palette), réunis quand ils se
 * touchent (les quarts d'une texture partagent leurs bords). La déformation des contours (neige.c) reste dans la zone
 * de son texel : jamais un texel d'une texture voisine de la page (bandes de 2 texels entre deux textures, lues avec
 * une autre palette : taches sombres le long des bords des polygones). */
#define NZ_MAX 128
static struct { u32 pk; int u0, u1, v0, v1; } nz[NZ_MAX]; static int nz_n, nz_last; static u32 nz_ver;
static inline u32 nz_pk(int px, int py, int cx, int cy) { return (u32)(px >> 6) | (u32)(py >> 8) << 4 | (u32)((cx >> 4) & 63) << 5 | (u32)(cy & 511) << 11; }
static void nz_add(u32 pk, int u0, int u1, int v0, int v1) {
    int l = nz_last;                                 /* (le plus souvent : la zone du polygone précédent) */
    if (l < nz_n && nz[l].pk == pk && u0 >= nz[l].u0 && u1 <= nz[l].u1 && v0 >= nz[l].v0 && v1 <= nz[l].v1) return;
    for (int i = 0; i < nz_n; i++) {
        if (nz[i].pk != pk || u0 > nz[i].u1 || u1 < nz[i].u0 || v0 > nz[i].v1 || v1 < nz[i].v0) continue;
        if (u0 >= nz[i].u0 && u1 <= nz[i].u1 && v0 >= nz[i].v0 && v1 <= nz[i].v1) { nz_last = i; return; }   /* déjà dedans */
        if (nz[i].u0 < u0) u0 = nz[i].u0; if (nz[i].u1 > u1) u1 = nz[i].u1; if (nz[i].v0 < v0) v0 = nz[i].v0; if (nz[i].v1 > v1) v1 = nz[i].v1;
        nz[i] = nz[--nz_n]; i = -1;                  /* réunis : on recommence avec le rectangle agrandi */
    }
    if (nz_n == NZ_MAX) nz_n = 0;                    /* (plein : on repart de zéro, les blocs seront refaits) */
    nz[nz_n].pk = pk; nz[nz_n].u0 = u0; nz[nz_n].u1 = u1; nz[nz_n].v0 = v0; nz[nz_n].v1 = v1; nz_last = nz_n++; nz_ver++;
}
static int nz_off;                                   /* aperçu du menu sans neige (RR_NOSNOW) : pas de rattrapage par zone */
static int nz_dans(u32 pk, int u0, int u1, int v0, int v1) {   /* rectangle dans une zone de neige déjà vue ? */
    if (nz_off) return 0;
    for (int i = 0; i < nz_n; i++) if (nz[i].pk == pk && u0 >= nz[i].u0 && u1 <= nz[i].u1 && v0 >= nz[i].v0 && v1 <= nz[i].v1) return 1;
    return 0;
}
static u64 nz_sum(u32 pk) {                         /* empreinte des zones d'une page et palette (bloc refait si elles changent) */
    u64 h = 0;
    for (int i = 0; i < nz_n; i++) if (nz[i].pk == pk) h += ((u64)nz[i].u0 | (u64)nz[i].u1 << 8 | (u64)nz[i].v0 << 16 | (u64)nz[i].v1 << 24) * 0x9e3779b97f4a7c15ull;
    return h;
}
/* bloc de neige redessinée (neige.c) : texels du bloc et de sa marge, lus dans tex_src, et zone de chaque texel */
static void nd_build(const HJob *j) {
    int tu, tv, px, py, dp, cx, cy; hd_key(j->key, &tu, &tv, &px, &py, &dp, &cx, &cy);
    static __thread u16 src[NEIGE_SRC * NEIGE_SRC]; static __thread u8 lim[NEIGE_B * NEIGE_B * 4];
    for (int y = 0; y < NEIGE_SRC; y++) for (int x = 0; x < NEIGE_SRC; x++)
        src[y * NEIGE_SRC + x] = hd_texel(px, py, dp, cx, cy, tu * HT + x - NEIGE_M, tv * HT + y - NEIGE_M);
    u32 pk = nz_pk(px, py, cx, cy);
    for (int y = 0; y < NEIGE_B; y++) for (int x = 0; x < NEIGE_B; x++) {
        int U = tu * HT + x, V = tv * HT + y; u8 *l = &lim[(y * NEIGE_B + x) * 4];
        l[0] = l[1] = (u8)U; l[2] = l[3] = (u8)V;    /* hors de toute zone : pas de déformation */
        for (int i = 0; i < nz_n; i++)
            if (nz[i].pk == pk && U >= nz[i].u0 && U <= nz[i].u1 && V >= nz[i].v0 && V <= nz[i].v1) { l[0] = (u8)nz[i].u0; l[1] = (u8)nz[i].u1; l[2] = (u8)nz[i].v0; l[3] = (u8)nz[i].v1; break; }
    }
    neige_bloc(src, lim, tu * HT, tv * HT, j->px);
}
static void nd_build_part(int t, int N) { for (int i = t; i < nd_nb; i += N) nd_build(&nd_bq[i]); }

/* ---- éléments redessinés : reconnus à l'empreinte de leurs couleurs (cache par endroit de la mémoire vidéo) */
int gpu_hd2d = 1;
typedef struct { u32 key[3]; u32 used; u64 raw; int n, rec[REP_MAX]; u16 *bg[REP_MAX]; short dv; } RepE;   /* dv : bande d'un élément (texels au-dessus d'elle) */
#define REP_N 2048
static RepE rep_c[REP_N];
static inline int rep_near(u16 a, u16 b) {
    int dr = (a & 31) - (b & 31), dg = ((a >> 5) & 31) - ((b >> 5) & 31), db = ((a >> 10) & 31) - ((b >> 10) & 31);
    return abs(dr) <= 5 && abs(dg) <= 5 && abs(db) <= 5;
}
static inline int rep_lum(u16 t) { int r = t & 31, g = (t >> 5) & 31, b = (t >> 10) & 31; return r > g ? (r > b ? r : b) : (g > b ? g : b); }
static inline int rep_gris(u16 t) {                          /* gris : canaux à 2 près */
    int r = t & 31, g = (t >> 5) & 31, b = (t >> 10) & 31, lo = r < g ? (r < b ? r : b) : (g < b ? g : b);
    return rep_lum(t) - lo <= 2;
}
/* fond d'une zone de recette partielle : les texels du texte d'origine (couleurs du remplissage ou de l'ombre de la
 * recette, et leur frange d'un texel) sont remplacés par le texel de fond le plus proche sur la même ligne (sinon la même
 * colonne). Le texte vectoriel se pose ensuite dessus sans que les lettres d'origine ne paraissent au travers. */
static u16 *rep_fond(const RState *s, int cx, int cy, int u0, int v0, const Hd2dRecette *r) {
    int w = r->w, h = r->h; size_t N = (size_t)w * h;
    u16 *bg = malloc(N * 2), *src = malloc(N * 2); unsigned char *m = calloc(N, 1), *m2 = calloc(N, 1);
    if (!bg || !src || !m || !m2) { free(bg); free(src); free(m); free(m2); return 0; }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        int ex = r->ox + x, ey = r->oy + y; u16 t = 0;
        if (ex >= 0 && ey >= 0 && ex < r->ew && ey < r->eh) t = hd_texel(s->pg_x, s->pg_y, s->pg_depth, cx, cy, (u0 + ex) & 255, (v0 + ey) & 255);
        src[y * w + x] = t;
        if (!t) continue;
        int txt = rep_near(t, r->shadow);
        for (int j = 0; j < h && !txt; j++) if (r->rows[j] && rep_near(t, r->rows[j])) txt = 1;
        m[y * w + x] = (unsigned char)txt;
    }
    /* texte gris sur fond noir (ligne © du titre, « Now Loading ») : les gris de lissage entre le fond et les lettres sont
     * aussi du texte ; sinon ils resteraient en fantôme sous le texte vectoriel */
    {
        int gris = rep_gris(r->shadow), nb = 0, lum = 0;
        for (int j = 0; j < h && gris; j++) if (r->rows[j] && !rep_gris(r->rows[j])) gris = 0;
        for (size_t k = 0; k < N && gris; k++) if (!m[k]) { nb++; lum += src[k] ? rep_lum(src[k]) : 0; }   /* transparent = noir */
        if (gris && nb && lum <= 4 * nb)
            for (size_t k = 0; k < N; k++) if (src[k] && !m[k] && rep_gris(src[k]) && rep_lum(src[k]) > 4) m[k] = 1;
    }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        int a = 0;
        for (int j = -1; j <= 1 && !a; j++) for (int i = -1; i <= 1; i++) { int yy = y + j, xx = x + i; if (yy >= 0 && xx >= 0 && yy < h && xx < w && m[yy * w + xx]) { a = 1; break; } }
        m2[y * w + x] = (unsigned char)(a && src[y * w + x]);
    }
    for (int y = 0; y < h; y++) {
        /* couleur dominante du fond de la ligne (médiane par canal des texels hors texte) : départage gauche / droite */
        int rr[32] = { 0 }, gg[32] = { 0 }, bb[32] = { 0 }, nb = 0; u16 med = 0;
        for (int x = 0; x < w; x++) if (!m2[y * w + x] && src[y * w + x]) { u16 t = src[y * w + x]; rr[t & 31]++; gg[(t >> 5) & 31]++; bb[(t >> 10) & 31]++; nb++; }
        if (nb) { int c[3] = { 0, 0, 0 }, *hs[3] = { rr, gg, bb }; for (int k = 0; k < 3; k++) { int a = 0; while (a < 31 && (c[k] += hs[k][a]) * 2 < nb) a++; c[k] = a; } med = (u16)(c[0] | c[1] << 5 | c[2] << 10); }
        for (int x = 0; x < w; x++) {
            u16 t = src[y * w + x];
            if (m2[y * w + x]) {
                int xl = x - 1, xr = x + 1;
                while (xl >= 0 && (m2[y * w + xl] || !src[y * w + xl])) xl--;
                while (xr < w && (m2[y * w + xr] || !src[y * w + xr])) xr++;
                if (xl < 0 && xr >= w) {
                    int best = -1, bd = 1 << 30;
                    for (int yy = 0; yy < h; yy++) if (!m2[yy * w + x] && src[yy * w + x] && abs(yy - y) < bd) { bd = abs(yy - y); best = yy * w + x; }
                    t = best >= 0 ? src[best] : 0;
                } else if (xl < 0) t = src[y * w + xr];
                else if (xr >= w) t = src[y * w + xl];
                else {
                    u16 a = src[y * w + xl], b = src[y * w + xr];
                    int da = abs((a & 31) - (med & 31)) + abs(((a >> 5) & 31) - ((med >> 5) & 31)) + abs(((a >> 10) & 31) - ((med >> 10) & 31));
                    int db = abs((b & 31) - (med & 31)) + abs(((b >> 5) & 31) - ((med >> 5) & 31)) + abs(((b >> 10) & 31) - ((med >> 10) & 31));
                    t = da < db || (da == db && x - xl <= xr - x) ? a : b;
                }
            }
            bg[y * w + x] = t;
        }
    }
    free(src); free(m); free(m2);
    return bg;
}
static u64 rep_raw(int px, int py, int dp, int cx, int cy, int u0, int v0, int w, int h) {
    int sh = dp == 0 ? 2 : dp == 1 ? 1 : 0;
    u64 hs = 1469598103934665603ull;
    for (int v = v0; v < v0 + h; v++) for (int x = u0 >> sh; x <= (u0 + w - 1) >> sh; x++) hs = (hs ^ TX(px + x, py + v)) * 1099511628211ull;
    if (dp < 2) for (int i = 0; i < (dp ? 256 : 16); i++) hs = (hs ^ TX(cx + i, cy)) * 1099511628211ull;
    return hs;
}
static RepE *rep_find(const RState *s, int u0, int v0, int w, int h) {
    int cx = s->pg_depth >= 2 ? 0 : s->clut_x, cy = s->pg_depth >= 2 ? 0 : s->clut_y;
    u32 k0 = (u32)s->pg_x | (u32)s->pg_y << 10 | (u32)(s->pg_depth & 3) << 20 | 1u << 31, k1 = (u32)cx | (u32)cy << 10, k2 = (u32)u0 | (u32)v0 << 8 | (u32)w << 16 | (u32)h << 24;
    /* mélange final : sans lui, les bits bas ne dépendaient que de u0 et des 3 bits bas de v0 (les glyphes d'une même
     * colonne de planche tombaient sur deux cases, les 16 essais s'épuisaient : lettres non redessinées) */
    u32 hh = (k0 * 2654435761u) ^ (k1 * 2246822519u) ^ (k2 * 3266489917u);
    hh ^= hh >> 16; hh *= 0x85ebca6bu; hh ^= hh >> 13; hh *= 0xc2b2ae35u; hh ^= hh >> 16; hh %= REP_N;
    RepE *e = 0;
    for (int j = 0; j < 16; j++) {
        RepE *q = &rep_c[(hh + j) % REP_N];
        if (q->key[0] == k0 && q->key[1] == k1 && q->key[2] == k2) { e = q; break; }
        if (!q->key[0] || q->used + 64 < hd_pass) { if (!e) e = q; if (!q->key[0]) break; }
    }
    if (!e) return 0;
    if (e->key[0] == k0 && e->key[1] == k1 && e->key[2] == k2 && e->used == hd_pass) return e;
    u64 raw = rep_raw(s->pg_x, s->pg_y, s->pg_depth, cx, cy, u0, v0, w, h);
    if (!(e->key[0] == k0 && e->key[1] == k1 && e->key[2] == k2 && e->raw == raw)) {
        for (int k = 0; k < e->n; k++) { free(e->bg[k]); e->bg[k] = 0; }
        u32 f = 2166136261u;
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) f = (f ^ hd_texel(s->pg_x, s->pg_y, s->pg_depth, cx, cy, (u0 + i) & 255, (v0 + j) & 255)) * 16777619u;
        e->key[0] = k0; e->key[1] = k1; e->key[2] = k2; e->raw = raw; e->n = 0; e->dv = 0;
        int r = hd2d_find(f, w, h); u32 fw = f;
        if (r >= 0) { e->rec[0] = r; e->n = 1; }
        else {                                    /* recettes partielles : zones de cet élément (même taille) */
            const int *part; int np = hd2d_partiels(&part);
            for (int q = 0; q < np && e->n < REP_MAX; q++) {
                const Hd2dRecette *R = &hd2d_recettes[part[q]];
                if (R->ew != w || R->eh != h) continue;
                int x0 = R->ox < 0 ? 0 : R->ox, y0 = R->oy < 0 ? 0 : R->oy, x1 = R->ox + R->w > w ? w : R->ox + R->w, y1 = R->oy + R->h > h ? h : R->oy + R->h;
                if (x1 <= x0 || y1 <= y0) continue;
                int same = -1;                    /* même zone qu'une recette déjà essayée : empreinte connue */
                for (int p2 = 0; p2 < q; p2++) { const Hd2dRecette *P = &hd2d_recettes[part[p2]]; if (P->ew == w && P->eh == h && P->ox == R->ox && P->oy == R->oy && P->w == R->w && P->h == R->h) { same = p2; break; } }
                static u32 fz[4096];
                if (same >= 0) f = fz[same];
                else {
                    f = 2166136261u;
                    for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) f = (f ^ hd_texel(s->pg_x, s->pg_y, s->pg_depth, cx, cy, (u0 + i) & 255, (v0 + j) & 255)) * 16777619u;
                }
                if (q < 4096) fz[q] = f;
                if (R->sum != f) continue;
                e->rec[e->n] = part[q]; e->bg[e->n] = rep_fond(s, cx, cy, u0, v0, R); e->n++;
            }
            /* numéro de version du Remix (« v109 » en bas à droite de l'écran titre, moitié droite 160 x 256 en 8 bits) :
             * lu dans les texels et redessiné (hd2d.c), quelle que soit la version ; zone x 96..159, y 232..255 */
            if (w == 160 && h == 256 && s->pg_depth == 1 && e->n < REP_MAX) {
                enum { ZX = 96, ZY = 232, ZW = 64, ZH = 24 };
                static u16 z[ZW * ZH]; Hd2dVersion vv;
                for (int j = 0; j < ZH; j++) for (int i = 0; i < ZW; i++) z[j * ZW + i] = hd_texel(s->pg_x, s->pg_y, s->pg_depth, cx, cy, (u0 + ZX + i) & 255, (v0 + ZY + j) & 255);
                int r2 = hd2d_version_lit(z, ZW, ZH, &vv) ? hd2d_version_recette(&vv, ZX, ZY, w, h) : -1;
                if (r2 >= 0) { e->rec[e->n] = r2; e->bg[e->n] = rep_fond(s, cx, cy, u0, v0, hd2d_recette(r2)); e->n++; }
            }
        }
        /* bande d'un élément entier (TIME EXTEND ondule : le jeu le dessine en bandes de 8 lignes décalées) : même
         * largeur, recette entière plus haute dont la zone, remontée de dv texels, a la bonne empreinte ; la recette est
         * posée à sa place dans la page (ses texels sont lus là où la bande les prend) */
        if (!e->n && w >= 32 && h >= 4) {
            for (int q = 0; q < hd2d_nrecettes && !e->n; q++) {
                const Hd2dRecette *R = &hd2d_recettes[q];
                if (R->ox || R->oy || R->ew != R->w || R->eh != R->h || R->w != w || R->h <= h || R->h > 64) continue;
                for (int dv = 0; dv <= R->h - h && dv <= v0 && !e->n; dv++) {
                    u32 g = 2166136261u;
                    for (int j = 0; j < R->h; j++) for (int i = 0; i < w; i++) g = (g ^ hd_texel(s->pg_x, s->pg_y, s->pg_depth, cx, cy, (u0 + i) & 255, (v0 - dv + j) & 255)) * 16777619u;
                    if (g == R->sum) { e->rec[0] = q; e->n = 1; e->dv = (short)dv; }
                }
            }
        }
        /* test : CB2_HD2D_LOG=1, éléments 2D sans recette (page, profondeur, palette, case, empreinte), une fois chacun */
        static int lg = -1; if (lg < 0) lg = getenv("CB2_HD2D_LOG") != 0;
        if (lg && !e->n && w >= 8 && h >= 8)
            fprintf(stderr, "hd2d inconnu : image %u page %d,%d prof %d palette %d,%d case %d,%d %dx%d empreinte %08x\n", P->frames,
                    s->pg_x, s->pg_y, s->pg_depth, cx, cy, u0, v0, w, h, fw);
    }
    e->used = hd_pass;
    return e;
}

/* ---- arbres redessinés (arbres.c) : triangles du décor 3D dont le rectangle de texture est dans celui d'une texture
 * d'arbre reconnue à l'empreinte de ses texels (le jeu dessine un arbre en un quadrilatère entier, ou en quarts et en
 * seizièmes quand il est proche : on cherche le rectangle de la recette, aligné sur ces fractions, qui contient celui
 * du triangle). Cache par rectangle de texture (négatifs compris, revérifiés de temps en temps). */
int gpu_arbres = 0;
typedef struct { u32 key[3]; u32 used, chk; u64 raw; short rec, ru0, rv0; } ArbE;
#define ARB_N 16384
static ArbE arb_c[ARB_N];
static struct { u32 k0, k1; short ou, ov, rec; } arb_pl[32]; static int arb_npl;   /* emplacements d'arbres déjà reconnus (page, palette, origine) */
static int arb_try(const RState *s, int cx, int cy, int rec, int ou, int ov) {
    const ArbreRecette *r = &arbres_recettes[rec];
    if (ou < 0 || ov < 0 || ou + r->w > 256 || ov + r->h > 256) return 0;
    /* tri rapide : coins du haut transparents (ciel), centre opaque */
    if (hd_texel(s->pg_x, s->pg_y, s->pg_depth, cx, cy, ou, ov) || hd_texel(s->pg_x, s->pg_y, s->pg_depth, cx, cy, ou + r->w - 1, ov)
        || !hd_texel(s->pg_x, s->pg_y, s->pg_depth, cx, cy, ou + r->w / 2, ov + r->h / 2)) return 0;
    u32 f = 2166136261u;
    for (int j = 0; j < r->h; j++) for (int i = 0; i < r->w; i++) f = (f ^ hd_texel(s->pg_x, s->pg_y, s->pg_depth, cx, cy, ou + i, ov + j)) * 16777619u;
    return f == r->sum;
}
static int arb_find(const RState *s, int u0, int v0, int u1, int v1, int *ru0, int *rv0) {
    int w = u1 - u0 + 1, h = v1 - v0 + 1;
    if (s->pg_depth != 0 || w < 14 || h < 14 || u1 > 255 || v1 > 255) return -1;   /* arbres : textures 4 bits, pas minuscules (un seizième au moins) */
    int cx = s->clut_x, cy = s->clut_y;
    u32 k0 = (u32)s->pg_x | (u32)s->pg_y << 10 | 1u << 31, k1 = (u32)cx | (u32)cy << 10, k2 = (u32)u0 | (u32)v0 << 8 | (u32)w << 16 | (u32)h << 24;
    u32 hh = ((k0 * 2654435761u) ^ (k1 * 2246822519u) ^ (k2 * 3266489917u)) % ARB_N;
    ArbE *e = 0;
    for (int j = 0; j < 16; j++) {
        ArbE *q = &arb_c[(hh + j) % ARB_N];
        if (q->key[0] == k0 && q->key[1] == k1 && q->key[2] == k2) { e = q; break; }
        if (!q->key[0] || q->used + 64 < hd_pass) { if (!e) e = q; if (!q->key[0]) break; }
    }
    if (!e) return -1;
    int same = e->key[0] == k0 && e->key[1] == k1 && e->key[2] == k2;
    if (same && e->used == hd_pass) { *ru0 = e->ru0; *rv0 = e->rv0; return e->rec; }
    /* un négatif n'est recherché à nouveau que tous les 64 lots (nouveau parcours chargé) ; un arbre reconnu est
     * revérifié à chaque lot sur l'empreinte brute de ses texels (pas chère : quelques rectangles) */
    if (same && e->rec < 0 && hd_pass - e->chk < 64) { e->used = hd_pass; return -1; }
    if (same && e->rec >= 0 && e->raw == rep_raw(s->pg_x, s->pg_y, s->pg_depth, cx, cy, u0, v0, w, h)) { e->used = hd_pass; *ru0 = e->ru0; *rv0 = e->rv0; return e->rec; }
    int rec = -1, ou = 0, ov = 0;
    /* d'abord les emplacements déjà reconnus (les morceaux d'un arbre proche, découpés n'importe comment) */
    for (int i = 0; i < arb_npl && rec < 0; i++) {
        const ArbreRecette *r = &arbres_recettes[arb_pl[i].rec];
        if (arb_pl[i].k0 == k0 && arb_pl[i].k1 == k1 && arb_pl[i].ou <= u0 && arb_pl[i].ov <= v0 && arb_pl[i].ou + r->w - 1 >= u1 && arb_pl[i].ov + r->h - 1 >= v1
            && arb_try(s, cx, cy, arb_pl[i].rec, arb_pl[i].ou, arb_pl[i].ov)) { rec = arb_pl[i].rec; ou = arb_pl[i].ou; ov = arb_pl[i].ov; }
    }
    /* sinon, pour un rectangle d'au moins un quart de recette (arbre entier ou quartiers d'un arbre proche) : le
     * rectangle de la recette aligné sur ces fractions qui le contient (les seizièmes passent par les emplacements) */
    for (int i = 0; i < arbres_nrecettes && rec < 0; i++) {
        const ArbreRecette *r = &arbres_recettes[i];
        if (w > r->w + 1 || h > r->h + 1 || w < r->w / 2 - 1 || h < r->h / 2 - 1) continue;
        int cu[4] = { u0, u0 - r->w / 2, u0 - r->w / 4, u1 - r->w + 1 }, cv[4] = { v0, v0 - r->h / 2, v0 - r->h / 4, v1 - r->h + 1 };
        for (int a = 0; a < 4 && rec < 0; a++) for (int b = 0; b < 4 && rec < 0; b++)
            for (int da = -1; da <= 1 && rec < 0; da++) for (int db = -1; db <= 1 && rec < 0; db++) {   /* quartiers décalés d'un texel */
                int tu = cu[a] + da, tv = cv[b] + db;
                if (tu > u0 || tv > v0 || tu + r->w - 1 < u1 || tv + r->h - 1 < v1) continue;
                if (arb_try(s, cx, cy, i, tu, tv)) { rec = i; ou = tu; ov = tv; }
            }
    }
    /* morceaux plus petits d'un arbre tout proche (seizièmes et moins, aux coordonnées de texture arrondies par le
     * découpage du jeu : 143..159 x 67..97 pour la case 144..159 x 64..95), vus avant tout arbre entier ou quart à cet
     * emplacement : origines alignées sur 16 texels (celles des textures d'arbres dans leur page) qui contiennent le
     * rectangle, au plus 4 x 8 essais par recette */
    for (int i = 0; i < arbres_nrecettes && rec < 0; i++) {
        const ArbreRecette *r = &arbres_recettes[i];
        if (w > r->w || h > r->h) continue;
        int a0 = u1 - r->w + 1, b0 = v1 - r->h + 1; if (a0 < 0) a0 = 0; if (b0 < 0) b0 = 0;
        for (int tv = (b0 + 15) & ~15; tv <= v0 && rec < 0; tv += 16)
            for (int tu = (a0 + 15) & ~15; tu <= u0 && rec < 0; tu += 16)
                if (arb_try(s, cx, cy, i, tu, tv)) { rec = i; ou = tu; ov = tv; }
    }
    e->key[0] = k0; e->key[1] = k1; e->key[2] = k2; e->rec = (short)rec; e->ru0 = (short)ou; e->rv0 = (short)ov;
    e->raw = rec >= 0 ? rep_raw(s->pg_x, s->pg_y, s->pg_depth, cx, cy, u0, v0, w, h) : 0;
    if (rec >= 0) {
        int i = 0; while (i < arb_npl && !(arb_pl[i].k0 == k0 && arb_pl[i].k1 == k1 && arb_pl[i].ou == ou && arb_pl[i].ov == ov)) i++;
        if (i == arb_npl) { if (arb_npl == 32) { memmove(arb_pl, arb_pl + 1, sizeof arb_pl - sizeof *arb_pl); arb_npl--; } arb_pl[arb_npl].k0 = k0; arb_pl[arb_npl].k1 = k1; arb_pl[arb_npl].ou = (short)ou; arb_pl[arb_npl].ov = (short)ov; arb_pl[arb_npl].rec = (short)rec; arb_npl++; }
    }
    e->used = hd_pass; e->chk = hd_pass;
    *ru0 = ou; *rv0 = ov;
    return rec;
}
/* l'image de l'arbre, à la finesse qui va à sa taille à l'écran (faite à la première rencontre depuis les texels) */
static const u16 *arb_image(const RState *s, int rec, int ru0, int rv0, int F) {
    if (!arbres_cached(rec, F)) {
        const ArbreRecette *r = &arbres_recettes[rec];
        u16 *tex = malloc((size_t)r->w * r->h * 2); if (!tex) return 0;
        for (int j = 0; j < r->h; j++) for (int i = 0; i < r->w; i++) tex[j * r->w + i] = hd_texel(s->pg_x, s->pg_y, s->pg_depth, s->clut_x, s->clut_y, ru0 + i, rv0 + j);
        const u16 *img = arbres_image(rec, F, tex); free(tex); return img;
    }
    return arbres_image(rec, F, 0);
}

/* Petite police (8 x 12, chasse fixe de 8 texels : noms des figures, menu de pause, <Miss>, menus gris du hub...) : le
 * jeu pose ses glyphes tous les 8 texels ; redessinés dans une police à chasse variable, les lettres étroites (i, l, f,
 * t, 1) laissaient des trous. Affichage seul (le jeu ne change pas) : chaque suite de glyphes d'une même ligne (pas de 8,
 * un ou deux blancs de 8 permis ; rectangles ou quadrilatères de deux triangles) est recomposée d'après l'encre de chaque
 * recette, contours qui se touchent, un blanc de 4 texels par espace. Le début de la ligne reste en place ; sa fin si un
 * élément la suit (« 181 Pts ») ; son milieu pour une ligne seule centrée sur la zone de dessin. Une ligne
 * chevauchée par un autre élément de même hauteur, ou entourée des deux côtés, n'est pas touchée ; les cases vides
 * (blancs dessinés) ne comptent pas, ni la poudre soulevée par la planche (sprite du jeu, voir spray_check) ni un
 * élément de moins de 8 texels de haut : un grain de poudre qui passait sur la ligne d'un nom de figure (posée sous le
 * rider) la laissait, le temps d'une image, à la chasse fixe du jeu (trous autour des lettres étroites : « Shi fty »)
 * ou la décalait (fin gardée, recomposition avec un « élément »), même quand cette poudre n'est pas dessinée (x2 à x4
 * avec la sensation de vitesse : remplacée par celle de vitesse.c).
 * Éléments posés dans une ligne (touches du Remix : « Press [Croix] Button or [START] Button » de l'écran titre et de la
 * démo) : un élément de moins de 64 x 16 texels centré sur la ligne (à 3 texels près : la Croix est posée 2 plus haut)
 * et à moins de 16 texels d'un mot fait partie de la ligne, qui est recomposée en entier : chaque mot d'après son encre,
 * chaque élément de sa largeur, un blanc de 4 texels entre deux morceaux (deux éléments collés restent collés), le tout
 * centré si la ligne l'était, sinon à partir de son début. Sauf un tableau (résultats de la Compétition : rang, nom,
 * planche, « 181 Pts »... à moins de 16 texels les uns des autres) : un élément rectangle collé à un mot ou posé
 * dessous (unité « Pts », plaque de la planche sous « T-2 ») laisse les colonnes du jeu en place.
 * Colonnes : un mot qui suit un blanc et part exactement là où part une ligne voisine (une ou deux lignes au-dessus ou
 * au-dessous) est un début de colonne posé par le jeu : la ligne y est coupée et ce mot ne bouge pas (PROGRESS du Remix :
 * « 10/10 COMPETITION PODIUM » sous « OK   L1+R1+X »).
 * Un écran fixe peut laisser plusieurs images dans le même lot (aucun transfert ne le vide : écran titre en 4:3 ou sans
 * écrans 2D en 16:9) : les glyphes posés au même endroit forment une seule case et bougent ensemble. */
typedef struct { int i, i2, rec, x, y; } Glyphe;
#define GL_MAX 8192   /* glyphes d'un lot (un écran fixe en empile des dizaines de copies : 27 par glyphe sur l'écran titre) */
#define PC_MAX 2048   /* morceaux d'une ligne (mots, éléments et leurs copies) */
static int gl_cmp2(const void *a, const void *b) {
    const Glyphe *p = a, *q = b;
    return p->y != q->y ? p->y - q->y : p->x != q->x ? p->x - q->x : p->i - q->i;
}
static void gl_bouge(Prim *p, int d) {
    if (p->kind == 1) { p->v[0].x += d; return; }
    for (int k = 0; k < 3; k++) { p->v[k].x += d; p->v[k].fx += d * FP; }
    p->minx += d; p->maxx += d;
}
static int gl_vide(const Prim *q) {                  /* case de police entièrement transparente (un blanc dessiné) */
    const RState *s = &q->st; int cx = s->pg_depth >= 2 ? 0 : s->clut_x, cy = s->pg_depth >= 2 ? 0 : s->clut_y;
    if (q->kind == 0) {                               /* triangle (moitié de quadrilatère) : rectangle de ses coordonnées */
        int u0 = q->v[0].u, u1 = u0, v0 = q->v[0].v, v1 = v0;
        for (int k = 1; k < 3; k++) { if (q->v[k].u < u0) u0 = q->v[k].u; if (q->v[k].u > u1) u1 = q->v[k].u; if (q->v[k].v < v0) v0 = q->v[k].v; if (q->v[k].v > v1) v1 = q->v[k].v; }
        for (int v = v0; v <= v1; v++) for (int u = u0; u <= u1; u++)
            if (hd_texel(s->pg_x, s->pg_y, s->pg_depth, cx, cy, u & 255, v & 255)) return 0;
        return 1;
    }
    if (q->kind != 1 || q->flipx || q->flipy) return 0;
    for (int j = 0; j < q->h; j++) for (int i = 0; i < q->w; i++)
        if (hd_texel(s->pg_x, s->pg_y, s->pg_depth, cx, cy, (q->v[0].u + i) & 255, (q->v[0].v + j) & 255)) return 0;
    return 1;
}
/* élément posé sur une ligne de texte (y : haut des cases de 12 texels) : la Croix, les cases du bouton START... ; x0..x1 :
 * ses colonnes opaques (la Croix de la démo est un rond de 12 au milieu de trois cases de 8) */
static int gl_objet(const Prim *q, int y, int *x0, int *x1) {
    if (!q->textured || q->kind > 1 || q->spray) return 0;   /* la poudre de la planche n'est pas une touche */
    if (q->kind == 0 && (q->v[0].z > 0 || q->v[1].z > 0 || q->v[2].z > 0)) return 0;
    int qx = q->kind ? q->v[0].x : q->minx, qy = q->kind ? q->v[0].y : q->miny, qw = q->kind ? q->w : q->maxx - q->minx, qh = q->kind ? q->h : q->maxy - q->miny;
    if (qw < 4 || qw > 64 || qh > 16 || abs(2 * qy + qh - (2 * y + 12)) > 6) return 0;
    *x0 = qx; *x1 = qx + qw;
    if (q->kind == 1 && !q->flipx && !q->flipy) {
        const RState *s = &q->st; int cx = s->pg_depth >= 2 ? 0 : s->clut_x, cy = s->pg_depth >= 2 ? 0 : s->clut_y, a = qw, b = -1;
        for (int i = 0; i < qw; i++) for (int j = 0; j < qh; j++)
            if (hd_texel(s->pg_x, s->pg_y, s->pg_depth, cx, cy, (q->v[0].u + i) & 255, (q->v[0].v + j) & 255)) { if (i < a) a = i; b = i; break; }
        if (b >= a) { *x0 = qx + a; *x1 = qx + b + 1; }
    }
    return 1;
}
/* ligne de texte (y : haut des cases de 12 texels, x0..x1) posée sur une barre de tableau : aplat sans texture de plus de
 * 100 texels de large et d'au plus 40 de haut qui la contient (lignes du classement COMP POINT RANKING) */
static void hd_boite(const Prim *q, int *x0, int *y0, int *x1, int *y1);
static int hd_3d(const Prim *q);
static int gl_sur_barre(const Prim *list, int n, int x0, int x1, int y) {
    for (int j = 0; j < n; j++) {
        const Prim *q = &list[j]; int a, b, d, e;
        if (q->kind > 1 || q->textured || hd_3d(q)) continue;
        hd_boite(q, &a, &b, &d, &e);
        if (d - a > 100 && e - b <= 40 && a <= x0 && d >= x1 && b <= y && e >= y + 12) return 1;
    }
    return 0;
}
/* places des cases c0..c1 - 1 d'un mot (nx : texels depuis la 1re case) : encres qui se touchent, 4 texels par blanc
 * (comme les lignes seules ci-dessous). Rend le bord droit de l'encre de la dernière case. */
static float gl_mot(const Glyphe *gl, const int *cg, int c0, int c1, int *nx) {
    float pos = 0, prev_r = 0;
    if (c1 - c0 > 256) c1 = c0 + 256;
    for (int c = c0; c < c1; c++) {
        float l, rr; hd2d_chasse_encre(gl[cg[c]].rec, &l, &rr);
        int blancs = c > c0 ? (gl[cg[c]].x - gl[cg[c - 1]].x) / 8 - 1 : 0;
        pos = c > c0 ? prev_r + 4.0f * blancs - l : 0; nx[c - c0] = (int)floorf(pos + 0.5f); prev_r = nx[c - c0] + rr;
    }
    return prev_r;
}
static void hd_chasse(Prim *list, int n, Glyphe *gl, int ngl) {
    struct { int a, b, x0, x1, y, mode; } run[256]; int nr = 0;   /* cases a à b - 1 ; mode : 0 intacte, 1 début gardé, 2 fin gardée */
    static int cg[GL_MAX + 1]; int nc = 0;                  /* premier glyphe de chaque case (glyphes au même endroit) */
    u8 *estgl = calloc((size_t)n + 1, 1); if (!estgl) return;   /* primitive qui est un glyphe de la liste */
    for (int k = 0; k < ngl; k++) { estgl[gl[k].i] = 1; if (gl[k].i2 >= 0) estgl[gl[k].i2] = 1; }
    qsort(gl, ngl, sizeof *gl, gl_cmp2);
    for (int k = 0; k < ngl; k++) if (!k || gl[k].x != gl[k - 1].x || gl[k].y != gl[k - 1].y) cg[nc++] = k;
    cg[nc] = ngl;
#define CX(c) gl[cg[c]].x
#define CY(c) gl[cg[c]].y
    for (int a = 0; a < nc && nr < 256;) {
        int b = a + 1;
        while (b < nc && CY(b) == CY(a)) {
            int dx = CX(b) - CX(b - 1);
            if (dx > 16 || dx % 8) break;             /* un blanc au plus : deux blancs séparent deux choix d'un menu */
            b++;
        }
        run[nr].a = a; run[nr].b = b; run[nr].x0 = CX(a); run[nr].x1 = CX(b - 1) + 8; run[nr].y = CY(a); nr++;
        a = b;
    }
    /* débuts de colonne : coupure devant un mot aligné sur le début d'une ligne voisine (lignes coupées comprises) */
    for (int r = 0; r < nr; r++)
        for (int c = run[r].a + 1; c < run[r].b; c++) {
            if (CX(c) - CX(c - 1) != 16) continue;
            int q = 0; while (q < nr && !(q != r && run[q].y != run[r].y && abs(run[q].y - run[r].y) <= 26 && run[q].x0 == CX(c))) q++;
            if (q == nr || nr == 256) continue;
            run[nr] = run[r]; run[nr].a = c; run[nr].x0 = CX(c); nr++;
            run[r].b = c; run[r].x1 = CX(c - 1) + 8;
            break;                                    /* la suite (run[nr - 1]) est examinée à son tour */
        }
    for (int r = 0; r < nr; r++) {
        int a = run[r].a, b = run[r].b, x0 = run[r].x0, x1 = run[r].x1, y = run[r].y, gauche = 0, droite = 0, dessus = 0, seul = b - a < 2;
        for (int j = 0; j < n && !dessus; j++) {
            const Prim *q = &list[j];
            if (!q->textured || q->kind > 1 || q->spray) continue;   /* poudre de la planche : passe sur les noms des figures */
            if (q->kind == 0 && (q->v[0].z > 0 || q->v[1].z > 0 || q->v[2].z > 0)) continue;   /* décor 3D (un triangle du parcours sous « Exit » du menu de pause) */
            int qx = q->kind ? q->v[0].x : q->minx, qy = q->kind ? q->v[0].y : q->miny, qw = q->kind ? q->w : q->maxx - q->minx, qh = q->kind ? q->h : q->maxy - q->miny;
            if (qy != y || qw < 4 || qh < 8 || qh > 16 || qx + qw <= x0 - 8 || qx >= x1 + 8) continue;
            int k = cg[a]; while (k < cg[b] && gl[k].i != j && gl[k].i2 != j) k++;
            if (k < cg[b] || gl_vide(q)) continue;
            if (qx >= x1) droite = 1; else if (qx + qw <= x0) gauche = 1; else dessus = 1;
        }
        /* un glyphe seul ne bouge que suivi d'un élément (chiffre d'un tableau devant « Pts » : « 0 Pts », comme « 181 Pts ») */
        run[r].mode = dessus || (gauche && droite) ? 0 : droite ? 2 : seul ? 0 : 1;
    }
    /* lignes avec des éléments posés (touches) : recomposées en entier, éléments compris */
    {
        static struct { int x0, x1, r, j; } pc[PC_MAX];  /* morceaux d'une ligne : mot (r >= 0) ou élément (j) */
        static u8 vu_y[1024]; memset(vu_y, 0, sizeof vu_y);
        for (int r0 = 0; r0 < nr; r0++) {
            int y = run[r0].y; if (y < -256 || y >= 768 || vu_y[y + 256]) continue; vu_y[y + 256] = 1;
            int np = 0;
            for (int r = 0; r < nr && np < PC_MAX; r++) if (run[r].y == y) { pc[np].x0 = run[r].x0; pc[np].x1 = run[r].x1; pc[np].r = r; pc[np].j = -1; np++; }
            for (int j = 0; j < n && np < PC_MAX; j++) { int x0, x1; if (!estgl[j] && gl_objet(&list[j], y, &x0, &x1) && !gl_vide(&list[j])) { pc[np].x0 = x0; pc[np].x1 = x1; pc[np].r = -1; pc[np].j = j; np++; } }
            for (int i = 1; i < np; i++) for (int k = i; k > 0 && (pc[k].x0 < pc[k - 1].x0 || (pc[k].x0 == pc[k - 1].x0 && pc[k].j < pc[k - 1].j)); k--) { __typeof__(pc[0]) t = pc[k]; pc[k] = pc[k - 1]; pc[k - 1] = t; }
            for (int a = 0; a < np;) {
                int b = a + 1, fin = pc[a].x1, mots = pc[a].r >= 0, objs = pc[a].r < 0;
                while (b < np && pc[b].x0 - fin <= 16) { if (pc[b].x1 > fin) fin = pc[b].x1; mots += pc[b].r >= 0; objs += pc[b].r < 0; b++; }
                if (!mots || !objs) { a = b; continue; }
                /* ligne d'un tableau posée sur sa barre (rang « 5 » puis le nom IRIN, dont l'encre commence 16 texels après la
                 * case du chiffre : pris pour une touche, le nom était recollé au chiffre) : les colonnes du jeu restent */
                if (gl_sur_barre(list, n, pc[a].x0, fin, y)) { a = b; continue; }
                /* ligne d'un tableau, pas une ligne avec des touches (résultats de la Compétition : rang, nom, planche,
                 * « 181 Pts », « --- Pts »... à moins de 16 texels les uns des autres) : un élément rectangle collé à un mot
                 * ou dessous (à moins de 2 texels : unité « Pts » posée juste après les points, plaque de la planche sous
                 * « T-2 ») ; les colonnes du jeu restent, chaque mot est placé plus bas (fin gardée devant « Pts ») */
                int colle = 0;
                for (int k = a; k < b && !colle; k++) for (int m = a; m < b && pc[k].r >= 0; m++)
                    if (pc[m].r < 0 && list[pc[m].j].kind == 1 && pc[m].x0 < pc[k].x1 + 2 && pc[m].x1 > pc[k].x0 - 2) { colle = 1; break; }
                if (colle) { a = b; continue; }
                /* positions nouvelles, relatives (texels) : mots d'après l'encre, éléments de leur largeur */
                static int nouv[PC_MAX]; int bout = 0, prem = 1; float cur = 0; int pobj = -1;
                for (int k = a; k < b; k++) {
                    if (pc[k].r >= 0) {
                        const int rr0 = pc[k].r; int ga = run[rr0].a; float l0, r_; hd2d_chasse_encre(gl[cg[ga]].rec, &l0, &r_);
                        float org = prem ? -l0 : cur + 4.0f - l0;   /* origine de la 1re case : encre à 4 texels du morceau d'avant */
                        nouv[k] = (int)floorf(org + 0.5f);
                        int nx[256]; cur = nouv[k] + gl_mot(gl, cg, ga, run[rr0].b, nx); pobj = -1;
                    } else {
                        nouv[k] = pobj >= 0 ? nouv[pobj] + (pc[k].x0 - pc[pobj].x0) : prem ? 0 : (int)ceilf(cur + 4.0f);
                        if (nouv[k] + pc[k].x1 - pc[k].x0 > cur) cur = (float)(nouv[k] + pc[k].x1 - pc[k].x0);
                        pobj = k;
                    }
                    prem = 0; if ((int)ceilf(cur) > bout) bout = (int)ceilf(cur);
                }
                /* l'encre va de 0 à bout : centrée si la ligne l'était, sinon le premier morceau garde sa place */
                int X0 = pc[a].x0, X1 = fin, base = X0 - nouv[a];
                const RState *s = pc[a].r >= 0 ? &list[gl[cg[run[pc[a].r].a]].i].st : &list[pc[a].j].st;
                int milieu = (s->cx1 + s->cx2 + 1) / 2;
                if (abs((X0 + X1) / 2 - milieu) <= 4) base = (X0 + X1) / 2 - bout / 2;
                for (int k = a; k < b; k++) {
                    if (pc[k].r < 0) { int d = base + nouv[k] - pc[k].x0; gl_bouge(&list[pc[k].j], d); continue; }
                    int rr0 = pc[k].r, ga = run[rr0].a, nx[256]; gl_mot(gl, cg, ga, run[rr0].b, nx);
                    for (int c = ga; c < run[rr0].b && c - ga < 256; c++) {
                        int d = base + nouv[k] + nx[c - ga] - CX(c);
                        for (int g = cg[c]; g < cg[c + 1]; g++) { gl_bouge(&list[gl[g].i], d); if (gl[g].i2 >= 0) gl_bouge(&list[gl[g].i2], d); }
                    }
                    run[rr0].mode = 0;   /* placé ici */
                }
                a = b;
            }
        }
    }
    for (int r = 0; r < nr; r++) {
        if (!run[r].mode) continue;
        int a = run[r].a, b = run[r].b, x0 = run[r].x0, x1 = run[r].x1;
        int nx[64], m = b - a < 64 ? b - a : 64; float pos = 0, prev_r = 0;
        for (int k = 0; k < m; k++) {
            float l, rr; hd2d_chasse_encre(gl[cg[a + k]].rec, &l, &rr);
            int blancs = k ? (CX(a + k) - CX(a + k - 1)) / 8 - 1 : 0;
            pos = k ? prev_r + 4.0f * blancs - l : 0;
            nx[k] = (int)floorf(pos + 0.5f); prev_r = nx[k] + rr;
        }
        int dec = 0;
        if (run[r].mode == 2) dec = (x1 - 2) - x0 - (int)ceilf(prev_r);        /* fin gardée : encre du dernier à 2 texels du suivant */
        else {
            const RState *s = &list[gl[cg[a]].i].st;
            int larg = (int)ceilf(prev_r), milieu = (s->cx1 + s->cx2 + 1) / 2, seule = 1;
            for (int q = 0; q < nr; q++) if (q != r && run[q].x0 == x0 && abs(run[q].y - run[r].y) <= 24) seule = 0;   /* colonne de lignes alignées à gauche */
            if (seule && abs((x0 + x1) / 2 - milieu) <= 4) dec = (x1 - x0 - larg) / 2;   /* ligne centrée : reste centrée */
        }
        for (int k = 0; k < m; k++) {
            int d = x0 + dec + nx[k] - CX(a + k);
            for (int g = cg[a + k]; g < cg[a + k + 1]; g++) { gl_bouge(&list[gl[g].i], d); if (gl[g].i2 >= 0) gl_bouge(&list[gl[g].i2], d); }
        }
    }
    free(estgl);
#undef CX
#undef CY
}

/* Police système (8 x 8, chasse fixe de 8 texels) des valeurs posées après une étiquette du HUD de course (bloc
 * RECORD du Free Style : « TOTAL 1'44"880 », « TRICK 2505pts » ; SECT1-3) : redessinés dans Archivo Black, ces glyphes
 * restaient posés tous les 8 texels, les étroits (1, t, s, ', ") au milieu de grands blancs (« 2 5 0 5 p t s »), loin
 * des autres nombres du HUD. Affichage seul (le jeu ne change pas), comme la petite police ci-dessus : une suite de
 * glyphes d'une même ligne (pas de 8, un blanc de 8 permis) qui suit une étiquette (élément de 8 à 12 texels de haut
 * et 16 de large au moins, sur la même ligne, fini 0 à 12 texels avant elle) est recomposée d'après l'encre de chaque
 * recette, contours qui se touchent (2 texels de plus autour d'un trait plat, - et _ : « -'--"--- » reste en tirets), 3
 * texels par blanc. Fin gardée quand des lignes voisines (26 texels au plus) finissent au même x sans toutes partir au
 * même x (valeurs alignées à droite par le jeu : TOTAL, SECT1 et TRICK du bloc RECORD), sinon début gardé (temps
 * SECT1-3 sous TIME, alignés à gauche). Une ligne touchée par un autre élément (hors étiquette) n'est pas recomposée ; menus,
 * tableaux et temps sans étiquette restent à la chasse du jeu. Après les colonnes du HUD (hd2d_colonnes). */
#define GL8_MAX 1024
#define CH_MEM 120                    /* appels (images rendues) pendant lesquels une ligne recomposée le reste */
static struct { int y, x0, x1, nb, vu; } ch_mem[32]; static int ch_nmem, ch_appel;
static void hd_chasse8(Prim *list, int n, Glyphe *gl, int ngl) {
    ch_appel++;
    struct { int a, b, x0, x1, y, ok; } run[128]; int nr = 0;
    static int cg[GL8_MAX + 1]; int nc = 0;
    u8 *estgl = calloc((size_t)n + 1, 1); if (!estgl) return;
    for (int k = 0; k < ngl; k++) estgl[gl[k].i] = 1;
    qsort(gl, ngl, sizeof *gl, gl_cmp2);
    for (int k = 0; k < ngl; k++) if (!k || gl[k].x != gl[k - 1].x || gl[k].y != gl[k - 1].y) cg[nc++] = k;
    cg[nc] = ngl;
#define CX(c) gl[cg[c]].x
#define CY(c) gl[cg[c]].y
    for (int a = 0; a < nc && nr < 128;) {
        int b = a + 1;
        while (b < nc && CY(b) == CY(a)) { int dx = CX(b) - CX(b - 1); if (dx > 16 || dx % 8) break; b++; }
        run[nr].a = a; run[nr].b = b; run[nr].x0 = CX(a); run[nr].x1 = CX(b - 1) + 8; run[nr].y = CY(a); run[nr].ok = 0; nr++;
        a = b;
    }
    for (int r = 0; r < nr; r++) {
        int x0 = run[r].x0, x1 = run[r].x1, y = run[r].y, etiq = 0, autre = 0;
        if (run[r].b - run[r].a < 2) continue;
        for (int j = 0; j < n && !autre; j++) {
            const Prim *q = &list[j];
            if (estgl[j] || !q->textured || q->kind > 1) continue;
            if (q->kind == 0 && (q->v[0].z > 0 || q->v[1].z > 0 || q->v[2].z > 0)) continue;   /* décor 3D */
            int qx = q->kind ? q->v[0].x : q->minx, qy = q->kind ? q->v[0].y : q->miny, qw = q->kind ? q->w : q->maxx - q->minx, qh = q->kind ? q->h : q->maxy - q->miny;
            if (qh > 16 || qy + qh <= y || qy >= y + 8 || qx + qw <= x0 - 16 || qx >= x1 + 8 || gl_vide(q)) continue;
            if (q->kind == 1 && qy == y && qh >= 8 && qh <= 12 && qw >= 16 && qx + qw >= x0 - 12 && qx + qw <= x0) etiq = 1;
            else autre = 1;
        }
        run[r].ok = etiq && !autre;
        /* mémoire : en pleine descente, de petits glyphes de passage (8 x 8 de la même police, quelques images) frôlent
         * parfois le bloc RECORD ; la ligne n'était alors pas recomposée pendant ces images et ses chiffres sautaient
         * d'une chasse à l'autre (« les scores en haut à droite ont la tremblote », le propriétaire, 7 décembre 2026).
         * Une ligne recomposée récemment (même place, même nombre de glyphes, étiquette toujours là) le reste malgré un
         * élément qui la touche, CH_MEM appels au plus depuis la dernière fois où elle était libre. */
        if (etiq && autre)
            for (int k = 0; k < ch_nmem; k++)
                if (ch_mem[k].y == y && ch_mem[k].x0 == x0 && ch_mem[k].x1 == x1 && ch_mem[k].nb == run[r].b - run[r].a && ch_appel - ch_mem[k].vu <= CH_MEM) { run[r].ok = 1; break; }
        if (etiq && !autre) {
            int k = 0; while (k < ch_nmem && !(ch_mem[k].y == y && ch_mem[k].x0 == x0 && ch_mem[k].x1 == x1 && ch_mem[k].nb == run[r].b - run[r].a)) k++;
            if (k == ch_nmem) { if (ch_nmem < 32) ch_nmem++; else { k = 0; for (int q = 1; q < 32; q++) if (ch_mem[q].vu < ch_mem[k].vu) k = q; } }
            ch_mem[k].y = y; ch_mem[k].x0 = x0; ch_mem[k].x1 = x1; ch_mem[k].nb = run[r].b - run[r].a; ch_mem[k].vu = ch_appel;
        }
    }
    for (int r = 0; r < nr; r++) {
        if (!run[r].ok) continue;
        int a = run[r].a, b = run[r].b, x0 = run[r].x0, x1 = run[r].x1, nx[64], m = b - a < 64 ? b - a : 64, fin = 0, autre_x0 = 0;
        for (int q = 0; q < nr; q++) {               /* lignes voisines finies au même x : alignées à droite si leurs débuts diffèrent */
            if (q == r || !run[q].ok || run[q].y == run[r].y || abs(run[q].y - run[r].y) > 26 || run[q].x1 != x1) continue;
            fin = 1; if (run[q].x0 != x0) autre_x0 = 1;
            for (int q2 = 0; q2 < nr; q2++)
                if (q2 != r && q2 != q && run[q2].ok && run[q2].x1 == x1 && run[q2].x0 != run[q].x0 && abs(run[q2].y - run[q].y) <= 26) autre_x0 = 1;
        }
        float prev_r = 0; int plat_av = 0;
        for (int k = 0; k < m; k++) {
            float l, rr; int plat = hd2d_chasse8_encre(gl[cg[a + k]].rec, &l, &rr) == 2;
            int blancs = k ? (CX(a + k) - CX(a + k - 1)) / 8 - 1 : 0;
            nx[k] = k ? (int)floorf(prev_r + 3.0f * blancs + (plat || plat_av ? 2.0f : 0.0f) - l + 0.5f) : 0; prev_r = nx[k] + rr; plat_av = plat;
        }
        int dec = fin && autre_x0 ? (CX(a + m - 1) - x0) - nx[m - 1] : 0;   /* fin gardée : le dernier glyphe ne bouge pas */
        for (int k = 0; k < m; k++) {
            int d = x0 + dec + nx[k] - CX(a + k);
            for (int g = cg[a + k]; g < cg[a + k + 1]; g++) gl_bouge(&list[gl[g].i], d);
        }
    }
    free(estgl);
#undef CX
#undef CY
}

/* Tableau « ÉTIQUETTE = valeur » en police système (détail des points de la dernière figure du Free Style, « TOTAL =
 * 169 », « BACKSIDE= 0 »... : printf « %s=%4d » du jeu, étiquettes de 8 cases, valeurs de 4 cases alignées à droite) :
 * redessinées dans Archivo Black, les lettres restaient posées tous les 8 texels (« L A N D I N G », « S P I N »).
 * Affichage seul : le séparateur (même glyphe, même x, sur 4 lignes successives au moins, des glyphes à sa gauche et à
 * sa droite sur chaque ligne) ne bouge pas ; l'étiquette (8 cases à sa gauche) garde son début, la valeur (5 cases à
 * sa droite) garde sa fin (chiffres alignés à droite comme le jeu) ; chaque mot est recomposé d'après l'encre des
 * recettes, contours qui se touchent, comme hd_chasse8. */
static void hd_tableau8(Prim *list, int n, Glyphe *gl, int ngl) {
    static int cg[GL8_MAX + 1], col[GL8_MAX]; int nc = 0;
    (void)n;
    qsort(gl, ngl, sizeof *gl, gl_cmp2);
    for (int k = 0; k < ngl; k++) if (!k || gl[k].x != gl[k - 1].x || gl[k].y != gl[k - 1].y) cg[nc++] = k;
    cg[nc] = ngl;
#define CX(c) gl[cg[c]].x
#define CY(c) gl[cg[c]].y
#define CR(c) gl[cg[c]].rec
    for (int c = 0; c < nc; c++) col[c] = 0;
    for (int c = 0; c < nc; c++) {                  /* séparateur candidat : glyphes à gauche (8 cases) et à droite (5 cases) */
        int g = 0, d = 0;
        for (int q = c - 1; q >= 0 && CY(q) == CY(c) && CX(q) >= CX(c) - 64; q--) g = 1;
        for (int q = c + 1; q < nc && CY(q) == CY(c) && CX(q) <= CX(c) + 40; q++) d = 1;
        col[c] = g && d;
    }
    for (int c = 0; c < nc; c++) {
        if (col[c] != 1) continue;
        /* colonne : même glyphe au même x sur les lignes suivantes (8 à 12 texels plus bas) */
        int memb[64], nm = 1; memb[0] = c;
        for (int q = c + 1; q < nc && nm < 64; q++) {
            int last = memb[nm - 1], dy = CY(q) - CY(last);
            if (dy > 12) break;
            if (dy >= 8 && CX(q) == CX(c) && CR(q) == CR(c) && col[q] == 1) memb[nm++] = q;
        }
        if (nm < 4) continue;
        for (int m = 0; m < nm; m++) col[memb[m]] = 2;   /* pris (une seule colonne par ligne) */
        for (int m = 0; m < nm; m++) {
            int s = memb[m], X = CX(s), a = s, b = s + 1;
            while (a > 0 && CY(a - 1) == CY(s) && CX(a - 1) >= X - 64) a--;
            while (b < nc && CY(b) == CY(s) && CX(b) <= X + 40) b++;
            for (int part = 0; part < 2; part++) {     /* 0 : étiquette (début gardé), 1 : valeur (fin gardée) */
                int c0 = part ? s + 1 : a, c1 = part ? b : s, nx[16], k0 = c1 - c0;
                if (k0 < 2 || k0 > 16) continue;
                float prev_r = 0; int plat_av = 0;
                for (int k = 0; k < k0; k++) {
                    float l, rr; int plat = hd2d_chasse8_encre(CR(c0 + k), &l, &rr) == 2;
                    int blancs = k ? (CX(c0 + k) - CX(c0 + k - 1)) / 8 - 1 : 0;
                    nx[k] = k ? (int)floorf(prev_r + 3.0f * blancs + (plat || plat_av ? 2.0f : 0.0f) - l + 0.5f) : 0; prev_r = nx[k] + rr; plat_av = plat;
                }
                int dec = part ? (CX(c1 - 1) - CX(c0)) - nx[k0 - 1] : 0;
                for (int k = 0; k < k0; k++) {
                    int d = CX(c0) + dec + nx[k] - CX(c0 + k);
                    for (int g = cg[c0 + k]; g < cg[c0 + k + 1]; g++) gl_bouge(&list[gl[g].i], d);
                }
            }
        }
    }
#undef CX
#undef CY
#undef CR
}

/* En-têtes à droite des tableaux (affichage seul, demande du propriétaire : « la partie à droite doit venir être alignée
 * avec la droite du tableau, c'est ça l'alignement et c'est pas un cas unique ») : le jeu pose la plaque ROUND n des
 * résultats de la Compétition au milieu de l'écran, le bouton START du 1st STAGE RESULT un peu à sa gauche, le nom du
 * parcours des écrans RANKING (records, fin du Big Air Contest...) centré ; chacun est poussé à droite, son bord droit
 * visible sur celui du tableau qui suit (bord d'un point compris : fin de la colonne POINT, TOTAL ou TIMELAG, des
 * pilules de planche du RANKING).
 * Tableau = les aplats sans texture de plus de 100 points de large (lignes) posés jusqu'à 200 points sous l'en-tête ;
 * son bord droit = le plus à droite de ces lignes et de leurs bords d'un point. En-têtes possibles, au-dessus de toutes
 * ces lignes (rien de ce qui est entre deux lignes ou dessus ne bouge), dans la moitié droite du tableau, seuls à
 * leur hauteur jusqu'au bord du tableau :
 *  - plaque : aplat sans texture de 40 à 160 x 12 à 32 qui porte un élément texturé ; tout ce qui tient dans son
 *    cadre (bords d'un point, mot, chiffre) bouge avec elle ; bord droit = son cadre ;
 *  - élément texturé seul (bouton START) : bord droit = sa dernière colonne opaque ;
 *  - ligne de la petite police (nom du parcours) : bord droit = l'encre de sa dernière lettre (après hd_chasse).
 * Les plaques de gauche (1st STAGE RESULT, CLEAR RANK, 1stTRY, RANKING...) partent déjà du bord gauche du tableau.
 * Lignes et en-têtes comparés dans une même zone de dessin : les résultats de la Compétition sont dessinés tour à tour
 * en haut et en bas de la mémoire vidéo, et un même lot peut porter les deux ; les lignes de l'autre zone, « au-dessus »
 * de la plaque, la faisaient refuser une image sur deux (ROUND n et START restés au milieu, demande du propriétaire :
 * « on avait pas dit qu'il fallait aligner ROUND 2 aussi »). */
static void hd_boite(const Prim *q, int *x0, int *y0, int *x1, int *y1) {
    if (q->kind == 1) { *x0 = q->v[0].x; *y0 = q->v[0].y; *x1 = *x0 + q->w; *y1 = *y0 + q->h; }
    else { *x0 = q->minx; *y0 = q->miny; *x1 = q->maxx; *y1 = q->maxy; }
}
static int hd_3d(const Prim *q) { return q->kind == 0 && (q->v[0].z > 0 || q->v[1].z > 0 || q->v[2].z > 0); }
#define ET_MAX 64
static void hd_entete(Prim *list, int n, const Glyphe *gl, int ngl) {
    struct { int x0, y0, x1, y1, za; } lg[ET_MAX]; int nl = 0;                      /* lignes des tableaux (za : zone de dessin) */
    struct { int x0, y0, x1, y1, sorte, j, g0, g1, za; float droite; } c[ET_MAX]; int nc = 0;   /* sorte : 0 plaque, 1 élément, 2 ligne de texte */
    for (int j = 0; j < n && nl < ET_MAX; j++) {
        const Prim *q = &list[j]; int a, b, d, e;
        if (q->kind > 1 || q->textured || hd_3d(q)) continue;
        hd_boite(q, &a, &b, &d, &e);
        if (d - a > 100 && e - b <= 40) { lg[nl].x0 = a; lg[nl].y0 = b; lg[nl].x1 = d; lg[nl].y1 = e; lg[nl].za = q->st.cy1; nl++; }
    }
    if (!nl) return;
    u8 *pris = calloc((size_t)n + 1, 1); if (!pris) return;                       /* glyphes (lignes de texte) */
    for (int k = 0; k < ngl; k++) { pris[gl[k].i] = 1; if (gl[k].i2 >= 0) pris[gl[k].i2] = 1; }
    for (int j = 0; j < n && nc < ET_MAX; j++) {                                  /* plaques */
        const Prim *q = &list[j]; int a, b, d, e, k, dej = 0;
        if (q->kind != 0 || q->textured || hd_3d(q)) continue;
        hd_boite(q, &a, &b, &d, &e);
        if (d - a < 40 || d - a > 160 || e - b < 12 || e - b > 32) continue;
        for (k = 0; k < nc && !dej; k++) dej = c[k].x0 == a && c[k].y0 == b && c[k].x1 == d && c[k].y1 == e;
        if (dej) continue;
        int porte = 0, droite = d;
        for (k = 0; k < n; k++) {
            const Prim *r = &list[k]; int ra, rb, rc, rd;
            if (r->kind > 1 || hd_3d(r)) continue;
            hd_boite(r, &ra, &rb, &rc, &rd);
            if (ra < a - 2 || rb < b - 2 || rc > d + 2 || rd > e + 2) continue;
            if (r->textured) porte = 1; else if (rc > droite) droite = rc;
        }
        if (!porte) continue;
        c[nc].x0 = a; c[nc].y0 = b; c[nc].x1 = d; c[nc].y1 = e; c[nc].sorte = 0; c[nc].j = j; c[nc].za = q->st.cy1; c[nc].droite = (float)droite; nc++;
    }
    int np = nc;
    for (int j = 0; j < n && nc < ET_MAX; j++) {                                  /* éléments texturés seuls */
        const Prim *q = &list[j]; int a, b, d, e, k, dans = 0;
        if (q->kind != 1 || !q->textured || pris[j] || q->flipx || q->flipy) continue;
        hd_boite(q, &a, &b, &d, &e);
        if (d - a < 16 || d - a > 128 || e - b < 8 || e - b > 32) continue;
        for (k = 0; k < np && !dans; k++) dans = a >= c[k].x0 - 2 && b >= c[k].y0 - 2 && d <= c[k].x1 + 2 && e <= c[k].y1 + 2;
        if (dans || gl_vide(q)) continue;
        const RState *s = &q->st; int cx = s->pg_depth >= 2 ? 0 : s->clut_x, cy = s->pg_depth >= 2 ? 0 : s->clut_y, der = -1;
        for (int i = 0; i < q->w; i++) for (int jj = 0; jj < q->h; jj++)
            if (hd_texel(s->pg_x, s->pg_y, s->pg_depth, cx, cy, (q->v[0].u + i) & 255, (q->v[0].v + jj) & 255)) { der = i; break; }
        c[nc].x0 = a; c[nc].y0 = b; c[nc].x1 = d; c[nc].y1 = e; c[nc].sorte = 1; c[nc].j = j; c[nc].za = q->st.cy1; c[nc].droite = (float)(a + der + 1); nc++;
    }
    for (int g = 0; g < ngl && nc < ET_MAX;) {                                    /* lignes de texte (gl : triés par y puis x) */
        int h = g + 1;
        while (h < ngl && gl[h].y == gl[g].y && gl[h].x - gl[h - 1].x <= 16) h++;
        const Prim *q0 = &list[gl[g].i]; int a = q0->kind == 1 ? q0->v[0].x : q0->minx, b = gl[g].y, d = a, e = b + 12, k, dans = 0; float dr = -1e9f;
        for (k = g; k < h; k++) {
            const Prim *q = &list[gl[k].i]; int x = q->kind == 1 ? q->v[0].x : q->minx; float l, r;
            if (x < a) a = x; if (x + 8 > d) d = x + 8;
            if (hd2d_chasse_encre(gl[k].rec, &l, &r) && x + r > dr) dr = x + r;
        }
        for (k = 0; k < np && !dans; k++) dans = a >= c[k].x0 - 2 && b >= c[k].y0 - 2 && d <= c[k].x1 + 2 && e <= c[k].y1 + 2;
        if (!dans && dr > -1e8f) { c[nc].x0 = a; c[nc].y0 = b; c[nc].x1 = d; c[nc].y1 = e; c[nc].sorte = 2; c[nc].j = -1; c[nc].g0 = g; c[nc].g1 = h; c[nc].za = q0->st.cy1; c[nc].droite = dr; nc++; }
        g = h;
    }
    for (int k = 0; k < nc; k++) {
        int tx0 = 1 << 30, tx1 = -1, ty0 = 1 << 30, ty1 = -1, ok = 1, nlg = 0;
        for (int l = 0; l < nl && ok; l++) {
            if (lg[l].za != c[k].za) continue;
            if (lg[l].x0 < c[k].x1 && lg[l].x1 > c[k].x0 && lg[l].y0 < c[k].y1 && lg[l].y1 > c[k].y0) ok = 0;   /* sur une ligne */
            else if (lg[l].x0 < c[k].x1 && lg[l].x1 > c[k].x0 && lg[l].y0 < c[k].y0) ok = 0;                     /* sous une ligne */
            else if (lg[l].y0 >= c[k].y1 - 1 && lg[l].y0 < c[k].y1 + 200) {
                if (lg[l].x0 < tx0) tx0 = lg[l].x0; if (lg[l].x1 > tx1) tx1 = lg[l].x1;
                if (lg[l].y0 < ty0) ty0 = lg[l].y0; if (lg[l].y1 > ty1) ty1 = lg[l].y1;
                nlg++;
            }
        }
        /* pas de tableau dessous (au moins trois lignes, la première à moins de 80 points : pas la barre du nom de la
         * figure sous le score du half-pipe), ou moitié gauche */
        if (!ok || nlg < 3 || ty0 > c[k].y1 + 80 || c[k].x0 + c[k].x1 <= tx0 + tx1) continue;
        int T = tx1, col[4] = { 0, 0, 0, 0 };
        for (int j = 0; j < n; j++) {                                             /* bords d'un point des lignes : colonnes */
            const Prim *q = &list[j]; int a, b, d, e;                             /* de points (pas la ligne rouge de CLEAR RANK) */
            if (q->kind > 1 || q->textured || hd_3d(q)) continue;
            hd_boite(q, &a, &b, &d, &e);
            if (a >= tx1 - 2 && a <= tx1 + 1 && d - a == 1 && b >= ty0 - 2 && e <= ty1 + 2) col[a - tx1 + 2] += e - b;
        }
        for (int i = 0; i < 4; i++) if (col[i] >= 8 && tx1 - 2 + i + 1 > T) T = tx1 - 2 + i + 1;
        for (int m = 0; m < nc && ok; m++) {                                      /* seul à sa hauteur jusqu'au bord du tableau */
            if (m == k || c[m].y0 >= c[k].y1 || c[m].y1 <= c[k].y0) continue;
            if (c[m].x0 >= c[k].x1 && c[m].x0 < T) ok = 0;
        }
        for (int j = 0; j < n && ok; j++) {                                       /* ni suivi jusqu'au bord, ni bout d'un groupe */
            const Prim *q = &list[j]; int a, b, d, e;                             /* collé à sa gauche (chiffres d'un score) */
            if (!q->textured || q->kind > 1 || hd_3d(q) || pris[j]) continue;
            hd_boite(q, &a, &b, &d, &e);
            if (e - b > 32 || d - a < 4 || b >= c[k].y1 || e <= c[k].y0) continue;
            if (a < c[k].x0 - 2 && d >= c[k].x0 - 6 && d <= c[k].x1 && !gl_vide(q)) { ok = 0; continue; }
            if (a < c[k].x1 || a >= T) continue;
            if (c[k].sorte == 0 && a >= c[k].x0 - 2 && b >= c[k].y0 - 2 && d <= c[k].x1 + 2 && e <= c[k].y1 + 2) continue;
            if (!gl_vide(q)) ok = 0;
        }
        int dx = (int)floorf(T - c[k].droite + 0.5f);
        if (!ok || dx <= 0 || dx > 200) continue;
        if (c[k].sorte == 0) {
            for (int j = 0; j < n; j++) {
                Prim *q = &list[j]; int a, b, d, e;
                if (q->kind > 1 || hd_3d(q)) continue;
                hd_boite(q, &a, &b, &d, &e);
                if (a >= c[k].x0 - 2 && b >= c[k].y0 - 2 && d <= c[k].x1 + 2 && e <= c[k].y1 + 2) gl_bouge(q, dx);
            }
        } else if (c[k].sorte == 1) gl_bouge(&list[c[k].j], dx);
        else for (int g = c[k].g0; g < c[k].g1; g++) { gl_bouge(&list[gl[g].i], dx); if (gl[g].i2 >= 0) gl_bouge(&list[gl[g].i2], dx); }
    }
    free(pris);
}

/* avant chaque lot : tuiles de chaque primitive texturée (calculées ou refaites si besoin) */
static void hd_prepass(Prim *list, int n) {
    if (!hd_g[0][1]) for (int a = 0; a < HF; a++) {
        hd_o[a] = (a + 0.5f) / HF - 0.5f;
        for (int d = -1; d <= 1; d++) hd_g[a][d + 1] = expf(-(d - hd_o[a]) * (d - hd_o[a]) / HD_S2);
    }
    hd_pass++; hd_np = 0; hd_nb = 0; nd_nb = 0;
    struct { int x, y, c; } anc[16]; int nanc = 0;   /* étiquettes ancres des colonnes du HUD (hd2d_colonnes) */
    static Glyphe gl[GL_MAX]; int ngl = 0;   /* glyphes de la petite police à chasse fixe (hd2d_chasse) */
    static Glyphe gl8[GL8_MAX]; int ngl8 = 0;   /* glyphes de la police système (hd2d_chasse8) */
    for (int i = 0; i < n; i++) {
        Prim *p = &list[i]; p->hd = 0; p->nhd = 0; p->nrep = 0; p->rpart = 0; p->tissu = 0;
        if (!p->textured || p->kind > 1) continue;
        const RState *s = &p->st;
        if (s->twmx || s->twmy) continue;
        int u0, u1, v0, v1;
        if (p->kind == 0) {
            u0 = u1 = p->v[0].u; v0 = v1 = p->v[0].v;
            for (int k = 1; k < 3; k++) { if (p->v[k].u < u0) u0 = p->v[k].u; if (p->v[k].u > u1) u1 = p->v[k].u; if (p->v[k].v < v0) v0 = p->v[k].v; if (p->v[k].v > v1) v1 = p->v[k].v; }
            if (p->v[0].z > 0 || p->v[1].z > 0 || p->v[2].z > 0) {   /* décor 3D : pas un élément 2D ; arbres redessinés */
                if (gpu_arbres && arbres_nrecettes) {
                    int ru0, rv0, r = arb_find(s, u0, v0, u1, v1, &ru0, &rv0);
                    if (r >= 0) {
                        int sw = p->maxx - p->minx, sh = p->maxy - p->miny, tw = u1 - u0 + 1, th = v1 - v0 + 1;
                        int ratio = ((sw > sh ? sw : sh) * gpu_scale * 2 + 1) / (tw > th ? tw : th);   /* points d'écran par texel, x2 */
                        int F = ratio >= 6 ? 4 : ratio >= 3 ? 2 : 1;
                        if ((p->rep[0] = arb_image(s, r, ru0, rv0, F))) { p->rbg[0] = 0; p->ru0[0] = (short)ru0; p->rv0[0] = (short)rv0; p->rw[0] = arbres_recettes[r].w; p->rh[0] = arbres_recettes[r].h; p->rf = F; p->nrep = 1; continue; }
                    }
                }
                goto tiles;
            }
        } else {
            u0 = p->flipx ? p->v[0].u - (p->w - 1) : p->v[0].u; u1 = u0 + p->w - 1;
            v0 = p->flipy ? p->v[0].v - (p->h - 1) : p->v[0].v; v1 = v0 + p->h - 1;
            if (u0 < 0 || v0 < 0 || u1 > 255 || v1 > 255) continue;
        }
        if (apc_actif) {                          /* aperçu des parcours : photo du parcours remplacée par la vue (apercu_parcours.c) */
            for (int d = 0; d < 2 && !p->nrep; d++) {   /* quadrilatère : coordonnées de texture jusqu'au bord, un texel de plus */
                int w = u1 - u0 + 1 - d, h = v1 - v0 + 1 - d, F;
                if (!apercu_parcours_taille(w, h)) continue;
                static u16 tex[256 * 256];
                for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) tex[j * w + i] = hd_texel(s->pg_x, s->pg_y, s->pg_depth, s->clut_x, s->clut_y, u0 + i, v0 + j);
                const u16 *im = apercu_parcours_image(tex, w, h, &F);
                if (im) { p->rep[0] = im; p->rbg[0] = 0; p->ru0[0] = (short)u0; p->rv0[0] = (short)v0; p->rw[0] = (short)w; p->rh[0] = (short)h; p->rf = F; p->nrep = 1; }
            }
            if (p->nrep) continue;
        }
        if (gpu_hd2d && s->pg_depth == 0 && u1 - u0 >= 15 && u1 - u0 <= 16 && v1 - v0 >= 15 && v1 - v0 <= 16) {
            /* têtes des riders (16 x 16, 4 bits) : le portrait du menu dont elles sont la réduction (visages.c) */
            const u16 *im = visages_image(tex_src, s->pg_x, s->pg_y, s->clut_x, s->clut_y, u0, v0, hd_pass);
            if (im) { p->rep[0] = im; p->rbg[0] = 0; p->ru0[0] = (short)u0; p->rv0[0] = (short)v0; p->rw[0] = 16; p->rh[0] = 16; p->rf = 4; p->nrep = 1; continue; }
        }
        if (gpu_hd2d && hd2d_nrecettes) {
            RepE *e = rep_find(s, u0, v0, u1 - u0 + 1, v1 - v0 + 1);
            /* quadrilatère (deux triangles) : ses coordonnées de texture vont jusqu'au bord de l'élément, un texel de plus
             * que lui (BOO!, UNCOOL!, GOOD!... qui grossissent en apparaissant : 49 x 17 pour une case de 48 x 16) */
            if (p->kind == 0 && (!e || !e->n) && u1 > u0 && v1 > v0) e = rep_find(s, u0, v0, u1 - u0, v1 - v0);
            /* quadrilatère dont le bord droit passe 255 : le jeu met U = 32 x place, et la 8e place de la fin de Compétition
             * (« YOU CAME IN 8th PLACE ») va de 224 à 256 = 0, toute la planche des places écrasée en rayures (déjà sur
             * PlayStation ; la planche n'a pas de « 8th »). Zone 224..255 : redessinée par sa recette (hd2d.py, 8th) */
            if (p->kind == 0 && (!e || !e->n) && u0 == 0 && u1 >= 128 && v1 > v0) {
                int ok = 1;
                for (int k = 0; k < 3; k++) if (p->v[k].u != 0 && p->v[k].u != u1) ok = 0;
                RepE *e2 = ok ? rep_find(s, u1, v0, 256 - u1, v1 - v0) : 0;
                if (e2 && e2->n) { for (int k = 0; k < 3; k++) if (p->v[k].u == 0) p->v[k].u = 256; e = e2; u0 = u1; }
            }
            for (int k = 0; e && k < e->n && p->nrep < REP_MAX; k++) {
                const Hd2dRecette *R = hd2d_recette(e->rec[k]); const u16 *im = hd2d_image(e->rec[k], HF);
                if (!im) continue;
                int q = p->nrep++; p->rep[q] = im; p->rbg[q] = e->bg[k]; p->ru0[q] = (short)(u0 + R->ox); p->rv0[q] = (short)(v0 + R->oy - e->dv); p->rw[q] = R->w; p->rh[q] = R->h; p->rf = HF;
                if (e->bg[k]) p->rpart = 1;
                if (k == 0 && e->n == 1 && ngl < GL_MAX && hd2d_chasse_encre(e->rec[0], 0, 0)) {
                    if (p->kind == 1 && !p->flipx) { gl[ngl].i = i; gl[ngl].i2 = -1; gl[ngl].rec = e->rec[0]; gl[ngl].x = p->v[0].x; gl[ngl].y = p->v[0].y; ngl++; }
                    else if (p->kind == 0 && p->maxx - p->minx == 8 && p->maxy - p->miny == 12) {   /* quadrilatère : ses deux triangles */
                        int g = ngl - 1;
                        if (g >= 0 && gl[g].i2 < 0 && list[gl[g].i].kind == 0 && gl[g].x == p->minx && gl[g].y == p->miny && gl[g].rec == e->rec[0]) gl[g].i2 = i;
                        else { gl[ngl].i = i; gl[ngl].i2 = -1; gl[ngl].rec = e->rec[0]; gl[ngl].x = p->minx; gl[ngl].y = p->miny; ngl++; }
                    }
                }
                if (k == 0 && e->n == 1 && ngl8 < GL8_MAX && p->kind == 1 && !p->flipx && !p->flipy && p->w == 8 && p->h == 8 && hd2d_chasse8_encre(e->rec[0], 0, 0)) {
                    gl8[ngl8].i = i; gl8[ngl8].i2 = -1; gl8[ngl8].rec = e->rec[0]; gl8[ngl8].x = p->v[0].x; gl8[ngl8].y = p->v[0].y; ngl8++;
                }
                if (p->kind == 1 && nanc < 16) for (int c = 0; c < hd2d_ncolonnes; c++)
                    if (hd2d_colonnes[c].sum == R->sum && hd2d_colonnes[c].w == R->w && hd2d_colonnes[c].h == R->h) { anc[nanc].x = p->v[0].x; anc[nanc].y = p->v[0].y; anc[nanc].c = c; nanc++; break; }
            }
            if (p->nrep && !p->rpart) continue;
        }
    tiles:
        /* neige du sol redessinée (neige.c) : blocs de 32 x 32 texels de la texture (16 couleurs), avec leurs mipmaps */
        /* (sol redécoupé par le jeu tout près de la caméra, sommets sans GTE, donc pas classé : même texture, mêmes UV
         * qu'une zone de neige déjà vue ; sinon il clignotait avec la texture d'origine au milieu de la neige redessinée) */
        if (fx_snow && p->kind == 0 && s->pg_depth == 0 && (p->mat || (!p->semi && !p->raw && nz_dans(nz_pk(s->pg_x, s->pg_y, s->clut_x, s->clut_y), u0, u1, v0, v1)))) {
            int tu0 = u0 >> 5, tu1 = u1 >> 5, tv0 = v0 >> 5, tv1 = v1 >> 5, nt = (tu1 - tu0 + 1) * (tv1 - tv0 + 1);
            if (hd_np + nt > hd_cap) {
                int nc = hd_cap ? hd_cap * 2 : 16384; while (nc < hd_np + nt) nc *= 2;
                u16 **np = realloc(hd_ptr, sizeof *np * nc); if (!np) continue;
                hd_ptr = np; hd_cap = nc;
            }
            u32 pk = nz_pk(s->pg_x, s->pg_y, s->clut_x, s->clut_y);
            nz_add(pk, u0, u1, v0, v1);
            /* mêmes blocs que le polygone de neige précédent (voisins sur le sol, même quart de texture) : mêmes pointeurs */
            static struct { u32 pass, pk, ver; int tu0, tv0, tu1, tv1, hd; } lk;
            p->nhd = 1; p->htu0 = tu0; p->htv0 = tv0; p->hntu = tu1 - tu0 + 1; p->hntv = tv1 - tv0 + 1;
            if (lk.pass == hd_pass && lk.pk == pk && lk.ver == nz_ver && lk.tu0 == tu0 && lk.tv0 == tv0 && lk.tu1 == tu1 && lk.tv1 == tv1) { p->hd = lk.hd; continue; }
            p->hd = hd_np + 1; u64 salt = nz_sum(pk);
            for (int tv = tv0; tv <= tv1; tv++) for (int tu = tu0; tu <= tu1; tu++) hd_ptr[hd_np++] = hd_tile_c(&nd_c, nd_bq, &nd_nb, NEIGE_PX, NEIGE_M, salt, s, tu, tv);
            lk.pass = hd_pass; lk.pk = pk; lk.ver = nz_ver; lk.tu0 = tu0; lk.tv0 = tv0; lk.tu1 = tu1; lk.tv1 = tv1; lk.hd = p->hd;
            continue;
        }
        /* tissus HD (costumes.c : vêtements des riders) : image HF fois plus fine de la zone de texture reconnue,
         * lue comme un élément redessiné (p->rep) ; sinon les tuiles lissées ci-dessous */
        if (p->kind == 0 && costumes_on && !p->nrep) {   /* pas sur un texte redessiné en partie (p->rep déjà pris) */
            int ru0, rv0, rw, rh, sw = p->maxx - p->minx, sh = p->maxy - p->miny, tw = u1 - u0 + 1, th = v1 - v0 + 1;
            int ratio = ((sw > sh ? sw : sh) * gpu_scale * 2 + 1) / (tw > th ? tw : th);   /* points d'écran par texel, x2 */
            int F = ratio >= 5 ? 4 : ratio >= 2 ? 2 : 0;   /* de loin : texture d'origine (pas de scintillement) */
            costumes_trace(tex_src, s->pg_x, s->pg_y, s->pg_depth, s->clut_x, s->clut_y, u0, v0, u1, v1);
            const u16 *im = F ? costumes_find(tex_src, s->pg_x, s->pg_y, s->pg_depth, s->clut_x, s->clut_y, u0, v0, u1, v1, F, &ru0, &rv0, &rw, &rh) : 0;
            if (im) { p->rep[0] = im; p->rbg[0] = 0; p->ru0[0] = (short)ru0; p->rv0[0] = (short)rv0; p->rw[0] = (short)rw; p->rh[0] = (short)rh; p->rf = F; p->nrep = 1; p->tissu = 1; continue; }
        }
        if (!gpu_hdtex || p->neige || p->mat) continue;   /* neige : pas de lissage (il en ferait des nuages gris flous) */
        int tu0 = u0 >> 5, tu1 = u1 >> 5, tv0 = v0 >> 5, tv1 = v1 >> 5, nt = (tu1 - tu0 + 1) * (tv1 - tv0 + 1);
        if (hd_np + nt > hd_cap) {
            int nc = hd_cap ? hd_cap * 2 : 16384; while (nc < hd_np + nt) nc *= 2;
            u16 **np = realloc(hd_ptr, sizeof *np * nc); if (!np) continue;
            hd_ptr = np; hd_cap = nc;
        }
        p->hd = hd_np + 1; p->htu0 = tu0; p->htv0 = tv0; p->hntu = tu1 - tu0 + 1; p->hntv = tv1 - tv0 + 1;
        for (int tv = tv0; tv <= tv1; tv++) for (int tu = tu0; tu <= tu1; tu++) hd_ptr[hd_np++] = hd_tile(s, tu, tv);
    }
    if (ngl) hd_chasse(list, n, gl, ngl);
    hd_entete(list, n, gl, ngl);   /* en-têtes à droite des tableaux, sur le bord droit du tableau */
    /* colonnes du HUD (affichage seul) : les cases de la ligne d'une étiquette ancre sont décalées (valeurs SECT1-3 au x de TIME) */
    for (int a = 0; a < nanc; a++) {
        const Hd2dColonne *c = &hd2d_colonnes[anc[a].c];
        for (int i = 0; i < n; i++) {
            Prim *p = &list[i];
            if (p->kind != 1 || !p->textured || p->w != c->cw || p->h != c->ch || p->v[0].y != anc[a].y) continue;
            int k = p->v[0].x - anc[a].x - c->dx;
            if (k < 0 || k % c->pas || k / c->pas >= c->n) continue;
            p->v[0].x += c->decal;
        }
    }
    if (ngl8) { hd_chasse8(list, n, gl8, ngl8);   /* valeurs des étiquettes du HUD (police système), colonnes posées */
                hd_tableau8(list, n, gl8, ngl8); }   /* tableau « ÉTIQUETTE = valeur » (détail des points du Free Style) */
}
static void hd_build_part(int t, int N) { for (int i = t; i < hd_nb; i += N) hd_build(&hd_bq[i]); }

/* Partage d'un lot entre les cœurs : la cible est coupée en N tranches de lignes contiguës (bords multiples de 8 : un
 * bloc de 8 lignes reste dans une tranche), prises une à une par le premier cœur libre (run_part) :
 * un cœur retardé par la machine (autres programmes) n'en retient pas d'autres, et une primitive n'est préparée que
 * dans les tranches qu'elle touche. La tranche t (sur N) va des lignes *y0 à *y1 - 1 ; la première et la dernière sont
 * ouvertes (rien n'échappe au partage, quelles que soient les primitives). Résultat identique au dessin sur un cœur. */
static int sl_lo, sl_hi;                  /* lignes de la cible touchées par le lot en cours (estimation, render_list) */
void gpu_rows(int t, int N, int *y0, int *y1) {
    if (N <= 1) { *y0 = -0x7fffffff; *y1 = 0x7fffffff; return; }
    int base = sl_lo & ~7; long long span = sl_hi > base ? sl_hi - base : 0;
    *y0 = t == 0 ? -0x7fffffff : base + (int)((span * t / N) & ~7LL);
    *y1 = t == N - 1 ? 0x7fffffff : base + (int)((span * (t + 1) / N) & ~7LL);
}
#define OWN(Y) ((Y) >= oy0 && (Y) < oy1)

static inline s64 fdiv(s64 a, s64 b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }   /* b > 0, arrondi vers le bas */
static inline s64 cdiv(s64 a, s64 b) { return -fdiv(-a, b); }

/* Triangle dans une cible à l'échelle S. Le pixel X de la cible est échantillonné au point (2X + 1 - S) / 2S en
 * coordonnées d'origine (en x1 : X) ; les sommets (en 1/FP de pixel) sont donc pris en unités 1/(2S FP). Pour chaque ligne, l'intervalle des
 * pixels intérieurs est calculé exactement sur les trois arêtes. Couleurs et UV : équations de plan. */
/* Lignes d'un triangle (tri_target), en versions spécialisées : GOUR (couleurs des sommets), TM (0 sans texture,
 * 1 affine, 2 perspective), HDF (textures fines, fond redessiné ou ciel), FXF (tampon des effets). Ces quatre choix
 * sont des constantes dans chaque version : les tests de chaque point disparaissent et les valeurs interpolées
 * restent dans des registres. Les calculs (double précision, mêmes opérations, même ordre) sont ceux de la boucle
 * d'origine (TRI_LENT) : image identique au bit près. */
typedef struct {
    u16 *buf; int stride, S; const Prim *p; const RState *s; const u16 *tsrc;
    int X1, X2, Y1, Y2, oy0, oy1, t;
    s64 A[3], B[3], w[3], w0[3], ex[3];
    double at[6][3];
    int ia_u, expand, clampuv;
    double umin, umax, vmin, vmax;
    int fr, fg, fb, raw, semi, dth, neige, mat, spray;
    FxG *G; double inv; int fxi;
    double rho2;                       /* neige, textures plaquées sans perspective : texels par pixel (au carré) */
    u16 *pend; int me, mode, chk, N;   /* ciel différé (sky_*) : 1 = pixels notés, 2 = calcul des pixels notés de ce triangle */
} TriCtx;
/* Ciel différé : le dôme du ciel (ciel_tex, brume comprise : le plus cher des textures) est dessiné en premier puis
 * presque tout recouvert par le décor (en moyenne 70 % de ses pixels, 97 % dans les gorges). Ses pixels sont donc
 * seulement notés (sky_pend : numéro du triangle) ; le tampon des effets, lui, est rempli tout de suite. Un pixel
 * noté que recouvre une écriture qui ne lit pas l'image (opaque, sans test du bit de masque) est oublié. Si une
 * écriture doit lire l'image (transparence, bit de masque, poudre), ou avant un rectangle, ou à la fin de la tranche,
 * les triangles du ciel sont repassés dans le même ordre (mêmes calculs, même ordre des opérations) et ne calculent
 * que leurs pixels encore notés : image identique au bit près. */
/* Point de la texture de neige redessinée (neige.c) aux UV (fu, fv) du polygone : niveau choisi selon rho2 (carré du
 * nombre de texels par pixel de la cible, le plus grand des deux sens), pour qu'un point fin fasse au moins ~1,4 pixel
 * (neige_lb) ; entre deux niveaux, choix point par point (seuil lu sur la case du niveau le plus grossier : collé à
 * la texture, sans mélange de couleurs) ; dès qu'un point vaudrait un texel, le texel d'origine (comme le jeu). */
static int neige_dbg = -1;
/* -1 : le texel d'origine (loin, ou hors des blocs) ; sinon le point redessiné (0 : transparent, comme l'original) */
static inline int neige_tex(const Prim *p, double fu, double fv, float rho2, int *ck, const u16 **cp) {
    if (neige_dbg) { if (neige_dbg < 0) { const char *e = getenv("NEIGE_DBG"); neige_dbg = e ? atoi(e) : 0; } if (neige_dbg == 1) return 0x7c1f; if (neige_dbg == 2) return -1; }
    union { float f; u32 i; } lg = { rho2 > 1e-12f ? rho2 : 1e-12f };
    float lod = (float)(int)(lg.i - 0x3f800000u) * (0.5f / 8388608) + NEIGE_L + neige_lb;   /* (log2 linéaire par morceaux) */
    if (lod >= NEIGE_L) return -1;                     /* un point par texel ou moins : le texel d'origine */
    int L = 0, t = 0;                                  /* t : part du niveau L + 1, sur 2^24 */
    if (lod > 0) { L = (int)lod; t = (int)((lod - (float)L) * 16777216.0f); }
    int iu = (int)(fu * 65536.0), iv = (int)(fv * 65536.0);   /* UV en 16.16 : point du niveau l = iu >> (16 - NEIGE_L + l) */
    unsigned bx = (unsigned)((iu >> 21) - p->htu0), by = (unsigned)((iv >> 21) - p->htv0);
    if (bx >= (unsigned)p->hntu || by >= (unsigned)p->hntv) return -1;
    int k = (int)(by * (unsigned)p->hntu + bx);
    if (k != *ck) { *ck = k; *cp = hd_ptr[p->hd - 1 + k]; }   /* bloc du pixel précédent, le plus souvent */
    const u16 *px = *cp;
    if (!px) return -1;
    /* niveau L ou L + 1 (NEIGE_L : texel d'origine), tiré au hasard sur la case du niveau L + 1 (collé à la texture :
     * seuil de la table neige_seuil, 64 x 64 cases), sans branchement : le tirage change d'un pixel à l'autre */
    const int sh = 16 - NEIGE_L + L;
    L += neige_seuil[((iv >> (sh + 1)) & 63) << 6 | ((iu >> (sh + 1)) & 63)] < (t >> 16);
    int Lc = L - (L >= NEIGE_L), w = (NEIGE_B * NEIGE_F) >> Lc, s2 = 16 - NEIGE_L + Lc;
    int x = (iu >> s2) & (w - 1), y = (iv >> s2) & (w - 1);
    u16 r = px[neige_off[Lc] + neige_idx(x, y, w)];
    if (neige_dbg == 3) { static const u16 lc[NEIGE_L] = { 0x001f, 0x03ff, 0x03e0, 0x7fe0 }; return L >= NEIGE_L ? -1 : lc[L]; }   /* niveaux en couleurs */
    return L >= NEIGE_L ? -1 : r;
}
static u16 *sky_pend; static size_t sky_cap; static int sky_on;
static int *sky_li[FX_TR], sky_n[FX_TR], sky_res[FX_TR], sky_lcap;
static void sky_resolve(int t, int N);
static const Prim *run_list; static int run_n; static u16 *run_buf;   /* (lot en cours, plus bas) */
static inline __attribute__((always_inline)) void tri_rows(TriCtx *c, FxTri *ft, const int GOUR, const int TM, const int HDF, const int FXF) {
    const int NA = (GOUR ? 3 : 0) + (TM == 2 ? 3 : TM == 1 ? 2 : 0), IA = GOUR ? 3 : 0;
    const Prim *p = c->p; const RState *s = c->s; const int S = c->S, X1 = c->X1, X2 = c->X2, oy0 = c->oy0, oy1 = c->oy1;
    const Vtx *p0 = &p->v[0], *p1 = &p->v[1], *p2 = &p->v[2];
    const s64 A0 = c->A[0], A1 = c->A[1], A2 = c->A[2];
    const s64 c0 = p->bias[0] + c->ex[0], c1 = p->bias[1] + c->ex[1], c2 = p->bias[2] + c->ex[2];
    s64 w0 = c->w[0], w1 = c->w[1], w2 = c->w[2];
    double a0[6], a1[6], a2[6];
    for (int k = 0; k < NA; k++) { a0[k] = c->at[k][0]; a1[k] = c->at[k][1]; a2[k] = c->at[k][2]; }
    const double umin = c->umin, umax = c->umax, vmin = c->vmin, vmax = c->vmax;
    const int fr = c->fr, fg = c->fg, fb = c->fb, raw = c->raw, semi = c->semi, dth = c->dth, expand = c->expand, clampuv = c->clampuv;
    const int neige = c->neige, mat = c->mat, spray = c->spray, ciel = p->ciel, stride = c->stride;
    FxG *G = FXF ? c->G : 0;
    int nck = -1; const u16 *ncp = 0;                  /* neige redessinée : dernier bloc lu */
    for (int Y = c->Y1; Y <= c->Y2 && Y < oy1; Y++) {
        if (Y >= oy0) {
            int xl = X1, xr = X2, empty = 0;
            #define EDGE_(we, ce, Ae) { s64 cc = we + ce; \
                if (Ae > 0) { s64 d = cdiv(-cc, Ae); if (X1 + d > xl) xl = (int)(X1 + d > X2 + 1 ? X2 + 1 : X1 + d); } \
                else if (Ae < 0) { s64 d = fdiv(cc, -Ae); if (X1 + d < xr) xr = (int)(X1 + d < X1 - 1 ? X1 - 1 : X1 + d); } \
                else if (cc < 0) empty = 1; }
            EDGE_(w0, c0, A0) EDGE_(w1, c1, A1) EDGE_(w2, c2, A2)
            #undef EDGE_
            if (!empty && xl <= xr) {
                double val[6], dx = xl - X1;
                for (int k = 0; k < NA; k++) val[k] = a0[k] + a1[k] * dx;
                u16 *d = c->buf + (size_t)Y * stride + xl;
                int ny = Y / S, nx = xl / S, sub = xl % S;
                for (int X = xl; X <= xr; X++, d++) {
                    if (c->mode) {
                        u16 *q = c->pend + (d - c->buf);
                        if (c->mode == 2) { if (*q != c->me) goto nxt; *q = 0; }   /* calcul : ses pixels encore notés seulement */
                        else {                                                       /* noté (opaque : écrit, sans transparence) */
                            *q = (u16)c->me;
                            if (FXF) {
                                if (!c->fxi) { const float zz[3] = { p0->z, p1->z, p2->z }; const FxV *fe[3] = { &p0->fe, &p1->fe, &p2->fe }; fx_tri_begin(ft, zz, fe, p->mat, c->w0, c->A, c->B, c->inv); c->fxi = 1; }
                                fx_px(G, ft, (size_t)Y * stride + X, X - X1, Y - c->Y1, 0);
                            }
                            goto nxt;
                        }
                    }
                    int r = fr, g = fg, b = fb, u = 0, v = 0, got = 0; u16 tx = 0; double fu = 0, fv = 0, iq0 = 0;
                    if (GOUR) {
                        r = (int)val[0]; g = (int)val[1]; b = (int)val[2];
                        if (expand) { r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b; }
                    }
                    if (TM == 2) {
                        double iq = 1.0 / val[IA]; fu = val[IA + 1] * iq + 0.0001; fv = val[IA + 2] * iq + 0.0001; iq0 = iq;
                        fu = fu < umin ? umin : fu > umax ? umax : fu; fv = fv < vmin ? vmin : fv > vmax ? vmax : fv;
                        u = (int)fu; v = (int)fv;
                        if (HDF) got = ciel ? ciel_tex(s->pg_x, fu, fv, X, Y, &tx) : hd_tex(p, fu, fv, &tx);
                    } else if (TM == 1) {
                        fu = val[IA]; fv = val[IA + 1];
                        if (clampuv) { fu = fu < umin ? umin : fu > umax ? umax : fu; fv = fv < vmin ? vmin : fv > vmax ? vmax : fv; }
                        u = (int)fu; v = (int)fv;
                        if (HDF) got = ciel ? ciel_tex(s->pg_x, fu, fv, X, Y, &tx) : hd_tex(p, fu, fv, &tx);
                    }
                    if (TM && neige) {                 /* neige redessinée (neige.c) : texels par pixel de la cible (dérivées des UV) */
                        float rho2;
                        if (TM == 2) {
                            float iq = (float)iq0, uf = (float)fu, vf = (float)fv;
                            float dux = ((float)a1[IA + 1] - uf * (float)a1[IA]) * iq, dvx = ((float)a1[IA + 2] - vf * (float)a1[IA]) * iq,
                                  duy = ((float)a2[IA + 1] - uf * (float)a2[IA]) * iq, dvy = ((float)a2[IA + 2] - vf * (float)a2[IA]) * iq;
                            float rx = dux * dux + dvx * dvx, ry = duy * duy + dvy * dvy; rho2 = rx > ry ? rx : ry;
                        } else rho2 = (float)c->rho2;
                        int nt = neige_tex(p, fu, fv, rho2, &nck, &ncp);
                        if (nt >= 0) { tx = (u16)nt; got = 1; }
                    }
                    if (TM && !got) tx = texel(c->tsrc, s, u, v);
                    u16 col; int sm, ok;
                    ok = shade_t(s, mat ? X : nx, mat ? Y : ny, r, g, b, tx, TM != 0, raw, semi, dth, &col, &sm);
                    if (ok) {
                        if (c->chk) {                    /* pixel du ciel noté dessous : oublié, ou calculé si on le lit */
                            u16 *q = c->pend + (d - c->buf);
                            if (*q) { if (sm || s->check_mask || spray) { sky_resolve(c->t, c->N); c->chk = 0; } else *q = 0; }
                        }
                        u16 old = *d;
                        plot(s, d, col, sm);
                        if (spray) {
                            float eu = (float)(val[IA] - 32) * (1 / 32.0f), ev = (float)(val[IA + 1] - 220) * (1 / 32.0f);
                            float q = 1 - (eu * eu + ev * ev); q = q < 0 ? 0 : q * q;
                            if (q < 1) { *d = spray_mix(old, *d, q, X, Y); }
                        }
                        if (FXF) {
                            if (!c->fxi) { const float zz[3] = { p0->z, p1->z, p2->z }; const FxV *fe[3] = { &p0->fe, &p1->fe, &p2->fe }; fx_tri_begin(ft, zz, fe, p->mat, c->w0, c->A, c->B, c->inv); c->fxi = 1; }
                            fx_px(G, ft, (size_t)Y * stride + X, X - X1, Y - c->Y1, sm);
                        }
                    }
                  nxt:
                    for (int k = 0; k < NA; k++) val[k] += a1[k];
                    if (++sub == S) { sub = 0; nx++; }
                }
            }
        }
        w0 += c->B[0]; w1 += c->B[1]; w2 += c->B[2];
        for (int k = 0; k < NA; k++) a0[k] += a2[k];
    }
}

static void tri_target(u16 *buf, int stride, int S, const Prim *p, int t, int N) {
    const RState *s = &p->st; const u16 *tsrc = buf == vram_buf ? vram_buf : tex_src;
    RState s1; if (s->ombre && S == 1) { s1 = *s; s1.ombre = 0; s = &s1; }   /* mémoire vidéo d'origine : soustraction du jeu */
    const Vtx *p0 = &p->v[0], *p1 = &p->v[1], *p2 = &p->v[2];
    int K = 2 * S, gouraud = p->gouraud, textured = p->textured, raw = p->raw, semi = p->semi, dth = p->dth && !(S > 1 && (gpu_hdtex || p->ciel || p->nrep));   /* tramage : grille visible une fois agrandi */
    s64 x0 = (s64)p0->fx * K, y0 = (s64)p0->fy * K, x1 = (s64)p1->fx * K, y1 = (s64)p1->fy * K, x2 = (s64)p2->fx * K, y2 = (s64)p2->fy * K;
    int X1 = p->minx * S - S, X2 = p->maxx * S + S, Y1 = p->miny * S - S, Y2 = p->maxy * S + S;
    int cx1 = s->cx1 * S, cy1 = s->cy1 * S, cx2 = s->cx2 * S + S - 1, cy2 = s->cy2 * S + S - 1;
    if (X1 < cx1) X1 = cx1; if (Y1 < cy1) Y1 = cy1; if (X2 > cx2) X2 = cx2; if (Y2 > cy2) Y2 = cy2;
    if (X1 > X2 || Y1 > Y2) return;
    int oy0, oy1; gpu_rows(t, N, &oy0, &oy1);
    if (Y2 < oy0 || Y1 >= oy1) return;                 /* pas dans cette tranche */
    if (p->spray && S > 1 && fx_speed) return;          /* poudre du jeu remplacée par celle de vitesse.c */
    /* w0 = arête p1->p2, w1 = p2->p0, w2 = p0->p1 ; w(px,py) = (bx-ax)(py-ay) - (by-ay)(px-ax) */
    s64 A[3] = { -(y2 - y1) * 2 * FP, -(y0 - y2) * 2 * FP, -(y1 - y0) * 2 * FP };   /* par pixel en X */
    s64 B[3] = { (x2 - x1) * 2 * FP, (x0 - x2) * 2 * FP, (x1 - x0) * 2 * FP };      /* par pixel en Y */
    s64 px = (2 * (s64)X1 + 1 - S) * FP, py = (2 * (s64)Y1 + 1 - S) * FP;
    s64 w[3] = { (x2 - x1) * (py - y1) - (y2 - y1) * (px - x1),
                 (x0 - x2) * (py - y2) - (y0 - y2) * (px - x2),
                 (x1 - x0) * (py - y0) - (y1 - y0) * (px - x0) };
    double inv = 1.0 / (double)(w[0] + w[1] + w[2]);   /* = aire (constante) */
    FxG *G = S > 1 ? fx_cur : 0; FxTri ft; int fxi = 0;   /* effets : tampon d'informations de la cible (fx.c), */
    const s64 w0[3] = { w[0], w[1], w[2] };              /* préparé au premier pixel de ce cœur */
    /* Sommets précis (x2..x4) : les parties d'un modèle (torse, bras…) sont projetées chacune avec sa matrice ; leurs
     * sommets communs, confondus une fois arrondis au pixel comme sur la console, diffèrent d'une fraction de pixel au
     * sous-pixel, et une fente laisse voir le fond entre deux triangles voisins (traits blancs sur les riders). Chaque
     * arête d'un triangle 3D opaque est donc poussée d'un demi-pixel de la cible : les fentes de moins d'un pixel de
     * la cible sont comblées, la silhouette grossit d'un demi-pixel de la cible au plus. En x1, rien ne change. */
    s64 ex[3] = { 0, 0, 0 };
    int expand = S > 1 && (gpu_subpixel || gpu_interp) && !semi && p0->z > 0 && p1->z > 0 && p2->z > 0;
    if (expand) {                                        /* distance à l'arête = w / |arête| ; un demi-pixel de la cible = FP unités */
        ex[0] = (s64)(FP * sqrt((double)(x2 - x1) * (x2 - x1) + (double)(y2 - y1) * (y2 - y1)));
        ex[1] = (s64)(FP * sqrt((double)(x0 - x2) * (x0 - x2) + (double)(y0 - y2) * (y0 - y2)));
        ex[2] = (s64)(FP * sqrt((double)(x1 - x0) * (x1 - x0) + (double)(y1 - y0) * (y1 - y0)));
    }
    double at[6][3]; int na = 0;
    if (gouraud) for (int k = 0; k < 3; k++) {
        double a0 = k == 0 ? p0->r : k == 1 ? p0->g : p0->b, a1 = k == 0 ? p1->r : k == 1 ? p1->g : p1->b, a2 = k == 0 ? p2->r : k == 1 ? p2->g : p2->b;
        at[na][0] = (w[0] * a0 + w[1] * a1 + w[2] * a2) * inv; at[na][1] = (A[0] * a0 + A[1] * a1 + A[2] * a2) * inv; at[na][2] = (B[0] * a0 + B[1] * a1 + B[2] * a2) * inv; na++;
    }
    int ia_u = na, persp = textured && p->persp;
    double umin = 0, umax = 0, vmin = 0, vmax = 0;
    if (persp) {
        /* perspective : on interpole 1/z, u/z et v/z (linéaires à l'écran), puis u = (u/z) / (1/z) à chaque pixel */
        double q[3] = { 1.0 / p0->z, 1.0 / p1->z, 1.0 / p2->z };
        for (int k = 0; k < 3; k++) {
            double a0 = q[0], a1 = q[1], a2 = q[2];
            if (k == 1) { a0 *= p0->u; a1 *= p1->u; a2 *= p2->u; } else if (k == 2) { a0 *= p0->v; a1 *= p1->v; a2 *= p2->v; }
            at[na][0] = (w[0] * a0 + w[1] * a1 + w[2] * a2) * inv; at[na][1] = (A[0] * a0 + A[1] * a1 + A[2] * a2) * inv; at[na][2] = (B[0] * a0 + B[1] * a1 + B[2] * a2) * inv; na++;
        }
        /* les UV restent dans ceux du triangle (pas de débord sur les textures voisines de la page) */
        umin = umax = p0->u; vmin = vmax = p0->v;
        for (int i = 1; i < 3; i++) { const Vtx *q2 = &p->v[i]; if (q2->u < umin) umin = q2->u; if (q2->u > umax) umax = q2->u; if (q2->v < vmin) vmin = q2->v; if (q2->v > vmax) vmax = q2->v; }
    } else if (textured) {
        for (int k = 0; k < 2; k++) {
            double a0 = k ? p0->v : p0->u, a1 = k ? p1->v : p1->u, a2 = k ? p2->v : p2->u;
            at[na][0] = (w[0] * a0 + w[1] * a1 + w[2] * a2) * inv + 0.0001; at[na][1] = (A[0] * a0 + A[1] * a1 + A[2] * a2) * inv; at[na][2] = (B[0] * a0 + B[1] * a1 + B[2] * a2) * inv; na++;
        }
        if (expand) {                                    /* les points ajoutés hors du triangle gardent ses UV */
            umin = umax = p0->u; vmin = vmax = p0->v;
            for (int i = 1; i < 3; i++) { const Vtx *q2 = &p->v[i]; if (q2->u < umin) umin = q2->u; if (q2->u > umax) umax = q2->u; if (q2->v < vmin) vmin = q2->v; if (q2->v > vmax) vmax = q2->v; }
        }
    }
    double rho2 = 0;
    int nck = -1; const u16 *ncp = 0;
    if (textured && S > 1 && p->nhd) {                  /* neige redessinée : UV gardés dans ceux du triangle, texels par pixel */
        if (!persp) {
            umin = umax = p0->u; vmin = vmax = p0->v;
            for (int i = 1; i < 3; i++) { const Vtx *q2 = &p->v[i]; if (q2->u < umin) umin = q2->u; if (q2->u > umax) umax = q2->u; if (q2->v < vmin) vmin = q2->v; if (q2->v > vmax) vmax = q2->v; }
            int iu = ia_u;
            double rx = at[iu][1] * at[iu][1] + at[iu + 1][1] * at[iu + 1][1], ry = at[iu][2] * at[iu][2] + at[iu + 1][2] * at[iu + 1][2];
            rho2 = rx > ry ? rx : ry;
        }
    }
    int fr = p0->r, fg = p0->g, fb = p0->b, hd = S > 1 && ((p->hd && !p->nhd) || p->nrep || p->ciel);
    if (hd) { umax += 0.999; vmax += 0.999; }
    int clampuv = textured && !persp && expand;
#ifndef TRI_LENT
    {   /* versions spécialisées de la boucle (tri_rows) : mêmes opérations dans le même ordre, image identique */
        TriCtx c = { buf, stride, S, p, s, tsrc, X1, X2, Y1, Y2, oy0, oy1, t, { A[0], A[1], A[2] }, { B[0], B[1], B[2] },
                     { w[0], w[1], w[2] }, { w0[0], w0[1], w0[2] }, { ex[0], ex[1], ex[2] }, {{0}}, ia_u, expand, clampuv,
                     umin, umax, vmin, vmax, fr, fg, fb, raw, semi, dth, S > 1 && p->nhd, p->mat, p->spray && S > 1,
                     G, inv, 0, rho2, sky_pend, 0, 0, 0, N };
        memcpy(c.at, at, sizeof at);
        if (sky_on && buf == run_buf && p >= run_list && p < run_list + run_n && t >= 0 && t < FX_TR) {
            c.me = (int)(p - run_list) + 1;
            if (sky_res[t]) { c.mode = 2; c.G = G = 0; }                       /* (sky_resolve : triangles de la liste) */
            else if (p->ciel && hd && textured && !semi && !s->check_mask && !c.spray) {
                c.mode = 1; sky_li[t][sky_n[t]++] = c.me;
            } else c.chk = sky_n[t] > 0;
        }
        int tm = persp ? 2 : textured ? 1 : 0, h = tm && hd, f = G != 0;
        #define TR_(g, m, hh, ff) tri_rows(&c, &ft, g, m, hh, ff)
        switch ((gouraud ? 1 : 0) | tm << 1 | h << 3 | f << 4) {
        case 0x00: TR_(0, 0, 0, 0); break; case 0x01: TR_(1, 0, 0, 0); break;
        case 0x02: TR_(0, 1, 0, 0); break; case 0x03: TR_(1, 1, 0, 0); break;
        case 0x04: TR_(0, 2, 0, 0); break; case 0x05: TR_(1, 2, 0, 0); break;
        case 0x0a: TR_(0, 1, 1, 0); break; case 0x0b: TR_(1, 1, 1, 0); break;
        case 0x0c: TR_(0, 2, 1, 0); break; case 0x0d: TR_(1, 2, 1, 0); break;
        case 0x10: TR_(0, 0, 0, 1); break; case 0x11: TR_(1, 0, 0, 1); break;
        case 0x12: TR_(0, 1, 0, 1); break; case 0x13: TR_(1, 1, 0, 1); break;
        case 0x14: TR_(0, 2, 0, 1); break; case 0x15: TR_(1, 2, 0, 1); break;
        case 0x1a: TR_(0, 1, 1, 1); break; case 0x1b: TR_(1, 1, 1, 1); break;
        case 0x1c: TR_(0, 2, 1, 1); break; case 0x1d: TR_(1, 2, 1, 1); break;
        }
        #undef TR_
        return;
    }
#endif
    for (int Y = Y1; Y <= Y2 && Y < oy1; Y++) {
        if (OWN(Y)) {
            int xl = X1, xr = X2, empty = 0;
            for (int e = 0; e < 3; e++) {
                s64 c = w[e] + p->bias[e] + ex[e];
                if (A[e] > 0) { s64 d = cdiv(-c, A[e]); if (X1 + d > xl) xl = (int)(X1 + d > X2 + 1 ? X2 + 1 : X1 + d); }
                else if (A[e] < 0) { s64 d = fdiv(c, -A[e]); if (X1 + d < xr) xr = (int)(X1 + d < X1 - 1 ? X1 - 1 : X1 + d); }
                else if (c < 0) empty = 1;
            }
            if (!empty && xl <= xr) {
                double val[6], dx = xl - X1;
                for (int k = 0; k < na; k++) val[k] = at[k][0] + at[k][1] * dx;
                u16 *d = buf + (size_t)Y * stride + xl;
                int ny = Y / S, nx = xl / S, sub = xl % S;
                for (int X = xl; X <= xr; X++, d++) {
                    int r = fr, g = fg, b = fb, u = 0, v = 0, got = 0; u16 tx = 0; double fu = 0, fv = 0;
                    if (gouraud) {
                        r = (int)val[0]; g = (int)val[1]; b = (int)val[2];
                        if (expand) { r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b; }   /* points hors du triangle */
                    }
                    if (persp) {
                        double iq = 1.0 / val[ia_u]; fu = val[ia_u + 1] * iq + 0.0001; fv = val[ia_u + 2] * iq + 0.0001;
                        fu = fu < umin ? umin : fu > umax ? umax : fu; fv = fv < vmin ? vmin : fv > vmax ? vmax : fv;
                        u = (int)fu; v = (int)fv;
                        if (hd) got = p->ciel ? ciel_tex(s->pg_x, fu, fv, X, Y, &tx) : hd_tex(p, fu, fv, &tx);
                    } else if (textured) {
                        fu = val[ia_u]; fv = val[ia_u + 1];
                        if (clampuv) { fu = fu < umin ? umin : fu > umax ? umax : fu; fv = fv < vmin ? vmin : fv > vmax ? vmax : fv; }
                        u = (int)fu; v = (int)fv;
                        if (hd) got = p->ciel ? ciel_tex(s->pg_x, fu, fv, X, Y, &tx) : hd_tex(p, fu, fv, &tx);
                    }
                    if (S > 1 && p->nhd) {   /* neige redessinée (neige.c) */
                        double r2 = rho2;
                        if (persp) {
                            double iq = 1.0 / val[ia_u], dux = (at[ia_u + 1][1] - fu * at[ia_u][1]) * iq, dvx = (at[ia_u + 2][1] - fv * at[ia_u][1]) * iq,
                                   duy = (at[ia_u + 1][2] - fu * at[ia_u][2]) * iq, dvy = (at[ia_u + 2][2] - fv * at[ia_u][2]) * iq;
                            double rx = dux * dux + dvx * dvx, ry = duy * duy + dvy * dvy; r2 = rx > ry ? rx : ry;
                        }
                        int nt = neige_tex(p, fu, fv, (float)r2, &nck, &ncp);
                        if (nt >= 0) { tx = (u16)nt; got = 1; }
                    }
                    if (textured && !got) tx = texel(tsrc, s, u, v);
                    u16 c; int sm, ok;
                    ok = shade_t(s, p->mat ? X : nx, p->mat ? Y : ny, r, g, b, tx, textured, raw, semi, dth, &c, &sm);
                    if (ok) {
                        u16 old = *d;
                        plot(s, d, c, sm);
                        if (p->spray && S > 1) {                 /* poudre du jeu : nuage aux bords doux (ellipse, tramé) */
                            float eu = (float)(val[ia_u] - 32) * (1 / 32.0f), ev = (float)(val[ia_u + 1] - 220) * (1 / 32.0f);
                            float q = 1 - (eu * eu + ev * ev); q = q < 0 ? 0 : q * q;
                            if (q < 1) { *d = spray_mix(old, *d, q, X, Y); }
                        }
                        if (G) {
                            if (!fxi) { const float zz[3] = { p0->z, p1->z, p2->z }; const FxV *fe[3] = { &p0->fe, &p1->fe, &p2->fe }; fx_tri_begin(&ft, zz, fe, p->mat, w0, A, B, inv); fxi = 1; }
                            fx_px(G, &ft, (size_t)Y * stride + X, X - X1, Y - Y1, sm);
                        }
                    }
                    for (int k = 0; k < na; k++) val[k] += at[k][1];
                    if (++sub == S) { sub = 0; nx++; }
                }
            }
        }
        for (int e = 0; e < 3; e++) w[e] += B[e];
        for (int k = 0; k < na; k++) at[k][0] += at[k][2];
    }
}

/* Rectangle (sprite) : chaque pixel d'origine devient un bloc S x S (même texel). */
static void rect_target(u16 *buf, int stride, int S, const Prim *p, int t, int N) {
    const RState *s = &p->st; const Vtx *o = &p->v[0]; FxG *G = S > 1 ? fx_cur : 0; const u16 *tsrc = buf == vram_buf ? vram_buf : tex_src;
    int nx1 = o->x, nx2 = o->x + p->w - 1, ny1 = o->y, ny2 = o->y + p->h - 1;
    if (nx1 < s->cx1) nx1 = s->cx1; if (nx2 > s->cx2) nx2 = s->cx2; if (ny1 < s->cy1) ny1 = s->cy1; if (ny2 > s->cy2) ny2 = s->cy2;
    if (nx1 > nx2 || ny1 > ny2) return;
    int oy0, oy1; gpu_rows(t, N, &oy0, &oy1);
    int ya = ny1 * S > oy0 ? ny1 * S : oy0, yb = (ny2 + 1) * S < oy1 ? (ny2 + 1) * S : oy1;   /* lignes de cette tranche */
    u16 *pend = sky_on && buf == run_buf && t >= 0 && t < FX_TR && sky_n[t] ? sky_pend : 0;   /* ciel différé (sky_resolve) */
    if (S > 1 && ((p->hd && !p->nhd) || p->nrep)) {     /* textures HD : chaque point de la cible lit la texture fine */
        for (int Y = ya; Y < yb; Y++) {
            int ny = Y / S, b = Y - ny * S, dy = ny - o->y, vv = p->flipy ? o->v - dy : o->v + dy;
            double fv = p->flipy ? vv + 1 - (b + 0.5) / S : vv + (b + 0.5) / S;
            u16 *d = buf + (size_t)Y * stride + nx1 * S;
            for (int nx = nx1; nx <= nx2; nx++) {
                int dx = nx - o->x, uu = p->flipx ? o->u - dx : o->u + dx;
                for (int a = 0; a < S; a++, d++) {
                    double fu = p->flipx ? uu + 1 - (a + 0.5) / S : uu + (a + 0.5) / S;
                    u16 tx, c; int sm;
                    if (!hd_tex(p, fu, fv, &tx)) tx = texel(tsrc, s, uu, vv);
                    if (shade_t(s, nx, ny, o->r, o->g, o->b, tx, 1, p->raw, p->semi, 0, &c, &sm)) {
                        if (pend && pend[d - buf]) { if (sm || s->check_mask) { sky_resolve(t, N); pend = 0; } else pend[d - buf] = 0; }
                        plot(s, d, c, sm); if (G && !sm) fx_clr(G, d - buf, 1);
                    }
                }
            }
        }
        return;
    }
    for (int Y = ya; Y < yb; Y++) {
        int ny = Y / S, dy = ny - o->y, vv = p->flipy ? o->v - dy : o->v + dy;
        u16 *d = buf + (size_t)Y * stride + nx1 * S;
        for (int nx = nx1; nx <= nx2; nx++, d += S) {
            int dx = nx - o->x, uu = p->flipx ? o->u - dx : o->u + dx;
            u16 c; int sm;
            if (!shade(tsrc, s, nx, ny, o->r, o->g, o->b, uu, vv, p->textured, p->raw, p->semi, p->dth, &c, &sm)) continue;
            if (pend) for (int i = 0; i < S; i++) if (pend[d + i - buf]) { if (sm || s->check_mask) { sky_resolve(t, N); pend = 0; break; } pend[d + i - buf] = 0; }
            for (int i = 0; i < S; i++) plot(s, d + i, c, sm);
            if (G && !sm) fx_clr(G, d - buf, S);
        }
    }
}

/* Remplissage (commande 02h) : ignore zone de dessin et masque ; coordonnées repliées sur la mémoire vidéo. */
static void fill_target(u16 *buf, int stride, int S, const Prim *p, int t, int N) {
    int x = p->v[0].x, y = p->v[0].y; u16 col = (u16)p->col; FxG *G = S > 1 ? fx_cur : 0;
    int oy0, oy1; gpu_rows(t, N, &oy0, &oy1);
    u16 *pend = sky_on && buf == run_buf && t >= 0 && t < FX_TR && sky_n[t] ? sky_pend : 0;   /* ciel différé : recouvert */
    for (int j = 0; j < p->h; j++) {
        int ny = (y + j) & 511;
        for (int b = 0; b < S; b++) {
            int Y = ny * S + b; if (!OWN(Y)) continue;
            u16 *row = buf + (size_t)Y * stride;
            for (int i = 0; i < p->w; i++) { int nx = (x + i) & 1023; for (int a = 0; a < S; a++) row[nx * S + a] = col; if (pend) for (int a = 0; a < S; a++) pend[(size_t)Y * stride + nx * S + a] = 0; if (G) fx_clr(G, (size_t)Y * stride + nx * S, S); }
        }
    }
}

static void sky_resolve(int t, int N) {
    int n = sky_n[t]; if (!n) return;
    sky_res[t] = 1;
    for (int i = 0; i < n; i++) tri_target(run_buf, HSTRIDE, gpu_scale, &run_list[sky_li[t][i] - 1], t, N);
    sky_res[t] = 0; sky_n[t] = 0;
}
static void draw_prim(u16 *buf, int stride, int S, const Prim *p, int t, int N) {
    switch (p->kind) {
    case 0: tri_target(buf, stride, S, p, t, N); break;
    case 1: rect_target(buf, stride, S, p, t, N); break;
    default: fill_target(buf, stride, S, p, t, N); break;
    }
}

/* ------------------------------------------------------------------ rendu d'une liste de primitives sur plusieurs cœurs */
static Prim *batch; static int nbatch, batch_cap;
static int hv_stale;                  /* image agrandie pas dessinée depuis la dernière image du jeu (voir rec_flip) */
static int nthreads = 1;
static const Prim *run_list; static int run_n; static u16 *run_buf;

static int rp_m; static volatile int rp_next;   /* tranches du lot (gpu_rows) ; prochaine à prendre */
static void run_part(int t, int N) {
    if (N <= 1) { for (int i = 0; i < run_n; i++) draw_prim(run_buf, HSTRIDE, gpu_scale, &run_list[i], 0, 1); sky_resolve(0, 1); return; }
    (void)t;
    for (int k; (k = __atomic_fetch_add(&rp_next, 1, __ATOMIC_RELAXED)) < rp_m; ) {
        for (int i = 0; i < run_n; i++) draw_prim(run_buf, HSTRIDE, gpu_scale, &run_list[i], k, rp_m);
        sky_resolve(k, rp_m);
    }
}
static void (*volatile job)(int t, int N) = run_part;

#ifdef _WIN32
#include <windows.h>
static HANDLE wk_go[16], wk_done[16];   /* au plus 15 cœurs : le principal + 14 aides */
static DWORD WINAPI worker(LPVOID arg) {
    int t = (int)(intptr_t)arg;
    for (;;) { WaitForSingleObject(wk_go[t], INFINITE); job(t, nthreads); SetEvent(wk_done[t]); }
    return 0;
}
static void threads_start(void) {
    static int started; if (started) return; started = 1;
    SYSTEM_INFO si; GetSystemInfo(&si);
    int n = (int)si.dwNumberOfProcessors - 1;           /* un cœur reste au processeur émulé */
    if (n > 15) n = 15; if (n < 1) n = 1;
    for (int i = 1; i < n; i++) {
        wk_go[i] = CreateEvent(0, FALSE, FALSE, 0); wk_done[i] = CreateEvent(0, FALSE, FALSE, 0);
        if (!CreateThread(0, 0, worker, (LPVOID)(intptr_t)i, 0, 0)) { n = i; break; }
    }
    nthreads = n;
}
#else
static void threads_start(void) {}
#endif

/* fait job sur tous les cœurs. Un seul fil à la fois : deux appels croisés (l'aperçu du menu calculé par le présentateur
 * pendant un grab du fil principal) se volaient les signaux des aides (événements à réarmement automatique) et
 * attendaient chacun pour toujours (gel du 6 décembre 2026) ; le verrou fait attendre le second. */
#ifdef _WIN32
static CRITICAL_SECTION run_cs; static INIT_ONCE run_once = INIT_ONCE_STATIC_INIT;
static BOOL CALLBACK run_cs_init(PINIT_ONCE o, PVOID p, PVOID *c) { (void)o; (void)p; (void)c; InitializeCriticalSection(&run_cs); return TRUE; }
#endif
static void run_job(void (*f)(int, int)) {
#ifdef _WIN32
    if (nthreads > 1) {
        InitOnceExecuteOnce(&run_once, run_cs_init, 0, 0);
        EnterCriticalSection(&run_cs);
        job = f;
        for (int i = 1; i < nthreads; i++) SetEvent(wk_go[i]);
        f(0, nthreads);
        WaitForMultipleObjects(nthreads - 1, wk_done + 1, TRUE, INFINITE);
        LeaveCriticalSection(&run_cs);
        return;
    }
#endif
    job = f;
    f(0, 1);
}

/* mesure (PERF=1, main.c) : ms cumulées par étape ; 0-1 image du jeu agrandie (textures HD, dessin), 2 interpolation :
 * préparation, 3 fond, 4-5 image interpolée (textures HD, dessin) */
double gpu_perf[8]; int gpu_perf_on;
#ifdef _WIN32
static double gp_now(void) { static LARGE_INTEGER f; LARGE_INTEGER t; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return (double)t.QuadPart * 1000.0 / (double)f.QuadPart; }
#else
static double gp_now(void) { return 0; }
#endif
/* Coutures entre deux morceaux du décor (paroi du White Resort) : le jeu pose côte à côte des morceaux dont les bords
 * se touchent en coordonnées entières (x1 : pas de trou), mais pas avec les positions exactes du GTE (sous-pixel) :
 * sommet d'un morceau au milieu de l'arête de l'autre (joint en T), ou bords parallèles décalés. L'écart va jusqu'à un
 * demi-pixel d'origine ; en x4 on voit le fond (ciel) à travers : fine couture claire, absente en x1 et sans le
 * sous-pixel. Avant le dessin agrandi, chaque sommet de contact est posé sur la droite de l'arête de l'autre morceau, un
 * 64e de pixel du côté de celui-ci ; comme les sommets des deux bords bougent ainsi l'un vers l'autre, les deux morceaux
 * se recouvrent d'un rien au lieu de laisser une fente. Sommet de contact : sommet 3D posé (en entiers, à 0,75 pixel,
 * bouts compris) sur l'arête d'un triangle 3D d'un autre morceau, à moins d'un pixel de sa droite en exact, de même
 * profondeur (5 %), son morceau étant de l'autre côté de l'arête (pas deux surfaces qui se recouvrent : rider, objets) ;
 * la plus proche si plusieurs. La décision ne dépend que de la position du sommet : la même dans tous ses triangles.
 * La mémoire vidéo d'origine n'est pas touchée (affichage seulement). */
static void hg_flip(void);
static int tri_setup(Prim *p);
#define JT_C 8                            /* cellules de 8 x 8 pixels d'origine */
#define JT_H (1 << 14)
static int jt_cnt[JT_H], *jt_ent, jt_cap, *jt_mk, jt_mkcap;   /* jt_mk : nouvelle position (x, y) de chaque sommet */
typedef struct { int fx, fy, nx, ny, ok; u32 gen; } JtPos;
static JtPos *jt_pos; static int jt_pcap; static u32 jt_gen;
typedef struct { JtPos *e; const Vtx *v; int s0, s1; } JtTodo;   /* positions à chercher (joints_t, jt_part) */
static JtTodo *jt_todo; static int jt_tcap, jt_tn; static const Prim *jt_list;
static void run_job(void (*f)(int, int));
static inline u32 jt_cell(int cx, int cy) { return ((u32)cx * 73856093u ^ (u32)cy * 19349663u) & (JT_H - 1); }
static inline int jt_3d(const Prim *p) { return p->kind == 0 && p->v[0].z > 0 && p->v[1].z > 0 && p->v[2].z > 0; }
static inline int jt_fdiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
static inline int jt_has(const Prim *q, const Vtx *v) {
    return (q->v[0].fx == v->fx && q->v[0].fy == v->fy) || (q->v[1].fx == v->fx && q->v[1].fy == v->fy) || (q->v[2].fx == v->fx && q->v[2].fy == v->fy);
}
/* 1 si le sommet v touche l'arête d'un autre morceau (cellule [s0, s1)) : *nx, *ny = sa nouvelle position */
static int jt_contact(const Prim *list, const Vtx *v, int s0, int s1, int *nx, int *ny) {
    double best = 1.0 * FP; int found = 0;
    int inc[32], ninc = 0;                    /* triangles qui ont ce sommet (leurs arêtes vers lui sont dans la cellule) */
    for (int s = s0; s < s1; s++) {
        int j = jt_ent[s] / 3; if (!jt_has(&list[j], v)) continue;
        int dup = 0; for (int u = 0; u < ninc; u++) dup |= inc[u] == j;
        if (!dup && ninc < 32) inc[ninc++] = j;
    }
    for (int s = s0; s < s1; s++) {
        int j = jt_ent[s] / 3, e = jt_ent[s] % 3;
        const Prim *q = &list[j];
        if (jt_has(q, v)) continue;
        const Vtx *a = &q->v[e], *b = &q->v[(e + 1) % 3], *c = &q->v[(e + 2) % 3];
        /* en entiers : sur l'arête (bouts compris), à 0,75 pixel */
        double ix = b->x - a->x, iy = b->y - a->y, il2 = ix * ix + iy * iy;
        if (il2 < 1) continue;
        double it = ((v->x - a->x) * ix + (v->y - a->y) * iy) / il2;
        if (it < 0 || it > 1) continue;
        double icr = ix * (v->y - a->y) - iy * (v->x - a->x);
        if (icr * icr > 0.5625 * il2) continue;
        /* en exact : à moins d'un pixel de la droite, pas plus d'un pixel au-delà des bouts */
        double ax = a->fx, ay = a->fy, ex = (double)b->fx - ax, ey = (double)b->fy - ay, l2 = ex * ex + ey * ey;
        if (l2 < (double)FP * FP) continue;
        double L = sqrt(l2), t = ((v->fx - ax) * ex + (v->fy - ay) * ey) / l2, m = FP / L;
        if (t < -m || t > 1 + m) continue;
        double d = (ex * (v->fy - ay) - ey * (v->fx - ax)) / L;
        if (fabs(d) >= best) continue;
        /* même profondeur (1/z interpolé le long de l'arête, comme à l'écran) */
        double tc = t < 0 ? 0 : t > 1 ? 1 : t, iz = (1 - tc) / a->z + tc / b->z, vz = 1.0 / v->z;
        if (fabs(vz - iz) > 0.05 * iz) continue;
        /* le morceau du sommet est de l'autre côté de l'arête que le triangle voisin */
        double sc = ex * ((double)c->fy - ay) - ey * ((double)c->fx - ax), sg = sc >= 0 ? 1 : -1;
        int loin = 0, chevauche = 0;
        for (int u = 0; u < ninc; u++) for (int w = 0; w < 3; w++) {
            const Vtx *W = &list[inc[u]].v[w];
            if (W->fx == v->fx && W->fy == v->fy) continue;
            double dw = sg * (ex * ((double)W->fy - ay) - ey * ((double)W->fx - ax)) / L;
            if (dw > 0.25 * FP) chevauche = 1; else if (dw < -0.5 * FP) loin = 1;
        }
        if (chevauche || !loin) continue;
        best = fabs(d); found = 1;
        *nx = (int)lround(ax + t * ex + sg * (-ey / L) * (FP / 64.0)); *ny = (int)lround(ay + t * ey + sg * (ex / L) * (FP / 64.0));
    }
    return found;
}
static volatile int jt_next;
static void jt_part(int t, int N) {
    if (N <= 1) { for (int j = 0; j < jt_tn; j++) { JtTodo *d = &jt_todo[j]; d->e->ok = jt_contact(jt_list, d->v, d->s0, d->s1, &d->e->nx, &d->e->ny); } return; }
    for (int j0; (j0 = __atomic_fetch_add(&jt_next, 64, __ATOMIC_RELAXED)) < jt_tn; )
        for (int j = j0; j < j0 + 64 && j < jt_tn; j++) { JtTodo *d = &jt_todo[j]; d->e->ok = jt_contact(jt_list, d->v, d->s0, d->s1, &d->e->nx, &d->e->ny); }
}
static void joints_t(Prim *list, int n) {
    static int coupe = -1; if (coupe < 0) coupe = getenv("CB2_SANS_JOINTS") != 0;   /* test : CB2_SANS_JOINTS=1 coupe la passe */
    if (coupe || gpu_scale < 2 || !(gpu_subpixel || gpu_interp) || n < 2) return;
    /* arêtes des triangles 3D, rangées par cellule (boîte de l'arête élargie d'un pixel) */
    memset(jt_cnt, 0, sizeof jt_cnt);
    long tot = 0;
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < n; i++) {
            const Prim *p = &list[i]; if (!jt_3d(p)) continue;
            for (int e = 0; e < 3; e++) {
                const Vtx *a = &p->v[e], *b = &p->v[(e + 1) % 3];
                int x0 = jt_fdiv((a->x < b->x ? a->x : b->x) - 1, JT_C), x1 = jt_fdiv((a->x > b->x ? a->x : b->x) + 1, JT_C);
                int y0 = jt_fdiv((a->y < b->y ? a->y : b->y) - 1, JT_C), y1 = jt_fdiv((a->y > b->y ? a->y : b->y) + 1, JT_C);
                if ((x1 - x0 + 1) * (y1 - y0 + 1) > 4096) continue;   /* arête immense (sol tout proche) : ignorée */
                for (int cy = y0; cy <= y1; cy++) for (int cx = x0; cx <= x1; cx++) {
                    u32 h = jt_cell(cx, cy);
                    if (!pass) { jt_cnt[h]++; tot++; } else jt_ent[--jt_cnt[h]] = i * 3 + e;
                }
            }
        }
        if (!pass) {
            if (!tot || tot > (1 << 22)) return;
            if (tot > jt_cap) { int *q = realloc(jt_ent, sizeof *q * tot); if (!q) return; jt_ent = q; jt_cap = (int)tot; }
            for (int h = 1; h < JT_H; h++) jt_cnt[h] += jt_cnt[h - 1];   /* fin de chaque cellule ; remplie à rebours */
        }
    }
    /* cellule h : [jt_cnt[h], h + 1 < JT_H ? jt_cnt[h + 1] : tot) */
    if (n * 3 > jt_mkcap) { int *q = realloc(jt_mk, sizeof *q * n * 6); if (!q) return; jt_mk = q; jt_mkcap = n * 3; }
    if (jt_pcap < n * 6) {
        int c = 1024; while (c < n * 6) c *= 2;
        JtPos *q = realloc(jt_pos, sizeof *q * c); if (!q) return;
        jt_pos = q; jt_pcap = c; memset(jt_pos, 0, sizeof *q * c); jt_gen = 0;
    }
    if (++jt_gen == 0) { memset(jt_pos, 0, sizeof *jt_pos * jt_pcap); jt_gen = 1; }
    if (n * 3 > jt_tcap) { JtTodo *q = realloc(jt_todo, sizeof *q * n * 3); if (!q) return; jt_todo = q; jt_tcap = n * 3; }
    jt_tn = 0;
    for (int i = 0; i < n; i++) {
        const Prim *p = &list[i];
        for (int k = 0; k < 3; k++) {
            int *o = &jt_mk[(i * 3 + k) * 2]; o[0] = INT32_MIN;
            if (!jt_3d(p)) continue;
            const Vtx *v = &p->v[k];
            /* même position, même réponse : calculée une fois (un sommet est dans 4 à 8 triangles) */
            u32 hp = ((u32)v->fx * 2654435761u ^ (u32)v->fy * 2246822519u) & (jt_pcap - 1);
            while (jt_pos[hp].gen == jt_gen && (jt_pos[hp].fx != v->fx || jt_pos[hp].fy != v->fy)) hp = (hp + 1) & (jt_pcap - 1);
            JtPos *e = &jt_pos[hp];
            if (e->gen != jt_gen) {
                u32 h = jt_cell(jt_fdiv(v->x, JT_C), jt_fdiv(v->y, JT_C));
                e->gen = jt_gen; e->fx = v->fx; e->fy = v->fy; e->ok = 0;
                JtTodo *d = &jt_todo[jt_tn++]; d->e = e; d->v = v; d->s0 = jt_cnt[h]; d->s1 = h + 1 < JT_H ? jt_cnt[h + 1] : (int)tot;
            }
            o[0] = INT32_MIN + 1; o[1] = (int)hp;     /* réponse après le calcul (jt_part) */
        }
    }
    /* les contacts (le plus long) : sur tous les cœurs, chaque position une fois ; mêmes calculs qu'en série */
    jt_list = list;
    jt_next = 0;
    if (jt_tn >= 256 && nthreads > 1) run_job(jt_part); else jt_part(0, 1);
    int any = 0;
    for (int i = 0; i < n * 3; i++) {
        int *o = &jt_mk[i * 2]; if (o[0] != INT32_MIN + 1) continue;
        const JtPos *e = &jt_pos[o[1]];
        if (e->ok) { o[0] = e->nx; o[1] = e->ny; any = 1; } else o[0] = INT32_MIN;
    }
    if (!any) return;
    for (int i = 0; i < n; i++) {
        Prim *p = &list[i];
        const int *o = &jt_mk[i * 6];
        if (o[0] == INT32_MIN && o[2] == INT32_MIN && o[4] == INT32_MIN) continue;
        Prim q = *p;
        for (int k = 0; k < 3; k++) if (o[k * 2] != INT32_MIN) { q.v[k].fx = o[k * 2]; q.v[k].fy = o[k * 2 + 1]; }
        /* le triangle garde son sens (tri_setup l'a mis en sens direct) : sinon (presque plat), tel quel */
        s64 area = (s64)(q.v[1].fx - q.v[0].fx) * (q.v[2].fy - q.v[0].fy) - (s64)(q.v[1].fy - q.v[0].fy) * (q.v[2].fx - q.v[0].fx);
        if (area <= 0) continue;
        if (tri_setup(&q)) *p = q;
    }
}

/* dessine la liste dans une mémoire à l'échelle gpu_scale (le processeur émulé attend : aucune course) */
static void render_list(Prim *list, int n, u16 *buf) {
    if (!n || !buf) return;
    sync_rendu();
    joints_t(list, n);
    double t0 = gpu_perf_on ? gp_now() : 0; int k = buf == gpu_hvram ? 0 : 4;
    if ((gpu_hdtex || gpu_hd2d || gpu_arbres || costumes_on || fx_snow) && gpu_scale > 1) { costumes_pass(); hd_prepass(list, n); if (hd_nb) run_job(hd_build_part); if (nd_nb) { neige_init(); run_job(nd_build_part); } if (costumes_pending()) run_job(costumes_build_part); }   /* costumes_* : tissus HD (costumes.c) ; nd_* : neige redessinée */
    else for (int i = 0; i < n; i++) { list[i].hd = 0; list[i].nhd = 0; list[i].nrep = 0; list[i].rpart = 0; list[i].tissu = 0; }
    if (gpu_perf_on) { double t1 = gp_now(); gpu_perf[k] += t1 - t0; t0 = t1; }
    /* fond des courses redessiné (ciel.c) : les quadrilatères du dôme qui lisent le panorama */
    int nc = 0;
    for (int i = 0; i < n; i++) { Prim *p = &list[i]; const RState *s = &p->st;
        p->ciel = gpu_scale > 1 && ciel_on && p->kind == 0 && p->textured && ciel_reconnait(s->pg_x, s->pg_y, s->pg_depth, s->clut_x, s->clut_y); nc += p->ciel; }
    if (nc && !ciel_prepare(tex_src)) { for (int i = 0; i < n; i++) list[i].ciel = 0; nc = 0; }
    sky_on = 0;
#ifndef TRI_LENT
    if (nc && gpu_scale > 1 && n < 65535) {      /* ciel différé (sky_pend) : un numéro par pixel de la cible, remis à 0 */
        size_t need = (size_t)HSTRIDE * 512 * gpu_scale;
        if (need != sky_cap) { free(sky_pend); sky_pend = calloc(need, sizeof *sky_pend); sky_cap = sky_pend ? need : 0; }
        if (n > sky_lcap) {
            int ok = 1;
            for (int t = 0; t < FX_TR; t++) { int *a = realloc(sky_li[t], (size_t)n * sizeof *a); if (a) sky_li[t] = a; else ok = 0; }
            if (ok) sky_lcap = n;
        }
        sky_on = sky_pend && n <= sky_lcap;
    }
#endif
    run_list = list; run_n = n; run_buf = buf;
    {   /* tranches (gpu_rows) : 4 par cœur, sur les lignes touchées par le lot */
        int S = gpu_scale, lo = 512 * S, hi = 0;
        for (int i = 0; i < n; i++) {
            const Prim *p = &list[i]; int a, b;
            if (p->kind == 0) { a = p->miny * S - S; b = p->maxy * S + S + 1; } else if (p->kind == 1) { a = p->v[0].y * S; b = (p->v[0].y + p->h) * S; } else { a = 0; b = 512 * S; }
            if (a < lo) lo = a; if (b > hi) hi = b;
        }
        sl_lo = lo < 0 ? 0 : lo; sl_hi = hi > 512 * S ? 512 * S : hi;
        rp_m = nthreads > 1 ? (nthreads * 4 < FX_TR ? nthreads * 4 : FX_TR) : 1; rp_next = 0;
    }
    fx_begin(buf, gpu_scale);
    run_job(run_part);
    fx_end();
    if (gpu_perf_on) gpu_perf[k + 1] += gp_now() - t0;
}
void gpu_parallel(void (*f)(int, int)) { threads_start(); run_job(f); }

/* dessine le lot en attente dans la mémoire agrandie */
void gpu_flush(void) {
    if (!nbatch) return;
    if (hv_stale) { nbatch = 0; return; }       /* image agrandie périmée : refaite entière par gpu_hv_refresh avant d'être lue */
    if (gpu_hvram) render_list(batch, nbatch, gpu_hvram);
    nbatch = 0;
}

/* ------------------------------------------------------------------ images enregistrées, pour l'interpolation
 * Chaque image du jeu (de l'apparition d'une image à la suivante) est gardée sous forme de liste de primitives, avec
 * l'identité de chaque sommet venu du GTE. L'affichage redessine la dernière image en faisant glisser chaque sommet
 * depuis sa position dans l'image précédente : alpha = 0 donne l'image précédente, 1 la dernière. */
int gpu_interp;                       /* 1 : enregistrer les images du jeu */
int gpu_sans_hud;                     /* aperçu des parcours (apercu_parcours.c) : pas d'interface dans l'image agrandie */
int gpu_record;                       /* 1 : les enregistrer aussi sans interpolation (aperçu « sans / avec » du menu, apercu.c) */
#define REC_ON (gpu_interp || gpu_record)
int gpu_interp_display;               /* 1 : l'affichage redessine les images (inutile de les dessiner deux fois) */
static void hv_rebuild_part(int t, int N) {   /* mémoire vidéo d'origine agrandie telle quelle, par bandes de lignes */
    int S = gpu_scale;
    for (int y = t; y < 512; y += N) {
        u16 *o = gpu_hvram + (size_t)y * S * HSTRIDE; const u16 *src = vram_buf + y * 1024;
        for (int x = 0; x < 1024; x++) { u16 c = src[x]; for (int i = 0; i < S; i++) o[x * S + i] = c; }
        for (int j = 1; j < S; j++) memcpy(o + (size_t)j * HSTRIDE, o, (size_t)HSTRIDE * 2);
    }
}
/* avant de lire l'image agrandie (affichage sans interpolation) : la refaire si elle est périmée */
void gpu_hv_refresh(void) {
    if (!hv_stale || !gpu_hvram) return;
    sync_rendu();
    hv_stale = 0; gpu_interp_display = 0;
    run_job(hv_rebuild_part);
    fx_clear_rect(gpu_hvram, gpu_scale, 0, 0, 1024, 512);
    gpu_flush();
}
typedef struct { u32 id, gen; int fx, fy; float z; } PosE;
#define PM_SIZE (1 << 15)
typedef struct {
    Prim *p; int n, cap;
    int ok;                           /* 0 : transferts dans la zone de dessin pendant l'image, pas d'interpolation */
    int dx, dy;                       /* coin de l'image affichée */
    u32 shown;                        /* VBlank où elle est devenue visible */
    PosE *pm; u32 gen;                /* position de chaque sommet identifié */
    u16 *vr;                          /* mémoire vidéo d'origine à l'apparition de l'image (fond et textures) */
} Rec;
static Rec recs[4];                   /* 4 : la dernière et la précédente peuvent être en cours de rendu (fz) pendant un changement d'image */
static int r_busy;                    /* images lues par le rendu en cours (bits) */
static int r_cur, r_last = -1, r_prev = -1;
/* sauvegarde rapide rechargée après un essai (main.c, etat_chauffe) : gpu_rec_garde garde la 2e image enregistrée
 * pendant l'essai (la 1re a été commencée avant la sauvegarde : primitives manquantes) comme image affichée ;
 * rec_skip : de même, la première image du jeu après le rechargement n'est pas enregistrée. rec_cnt : images depuis le
 * dernier chargement, rec_k2 : place de la 2e (intacte tant qu'il n'y en a pas eu plus de 3) */
int gpu_rec_garde; static int rec_skip, rec_cnt, rec_k2 = -1;
u16 *gpu_ivram; static int iv_scale;
static Prim *ilist; static int icap, ilist_n;
static int rr_mode; static u32 rr_tag, rr_n; static double ir_back;   /* aperçu du menu (gpu_rerender) ; glissement du dernier rendu */
static int rr_apply(Prim *q);

static void rec_add(const Prim *p) {
    Rec *r = &recs[r_cur];
    if (r->n == r->cap) {
        int nc = r->cap ? r->cap * 2 : 8192; Prim *np = realloc(r->p, sizeof *np * nc);
        if (!np) { r->ok = 0; return; }
        r->p = np; r->cap = nc;
    }
    r->p[r->n++] = *p;
}

static PosE *pm_find(Rec *r, u32 id) {
    if (!r->pm) return 0;
    for (u32 h = (id * 2654435761u) >> 17, j = 0; j < 64; j++, h = (h + 1) & (PM_SIZE - 1)) {
        PosE *e = &r->pm[h];
        if (e->gen != r->gen) return 0;
        if (e->id == id) return e;
    }
    return 0;
}
/* positions gardées relativement au coin de l'image (les deux images du double tampon sont à des endroits différents) */
static void pm_put(Rec *r, const Vtx *v) {
    for (u32 h = (v->id * 2654435761u) >> 17, j = 0; j < 64; j++, h = (h + 1) & (PM_SIZE - 1)) {
        PosE *e = &r->pm[h];
        if (e->gen != r->gen) { e->gen = r->gen; e->id = v->id; e->fx = v->fx - r->dx * FP; e->fy = v->fy - r->dy * FP; e->z = v->z; return; }
        if (e->id == v->id) return;
    }
}

/* nouvelle image visible (GP1(05) a changé) : l'image en cours d'enregistrement est complète */
static void rec_flip(int dx, int dy) {
    if (!REC_ON) return;
    Rec *r = &recs[r_cur];
    if (rec_skip) {
        rec_skip = 0; r->n = 0; r->ok = 1;
        if (gpu_interp_display && gpu_hvram) { hv_stale = 1; nbatch = 0; } else gpu_flush();
        return;
    }
    r->dx = dx; r->dy = dy; r->shown = P->frames;
    if (!r->pm) r->pm = calloc(PM_SIZE, sizeof *r->pm);
    /* l'image redessinée plus tard doit voir la mémoire vidéo de ce moment-là : le jeu peut charger d'autres textures
     * (ou une image entière, écran de chargement) avant le prochain affichage */
    if (!r->vr) r->vr = malloc(sizeof vram_buf);
    if (r->vr) memcpy(r->vr, vram_buf, sizeof vram_buf); else r->ok = 0;
    if (r->pm) {
        r->gen++;
        for (int i = 0; i < r->n; i++) if (r->p[i].kind == 0) for (int k = 0; k < 3; k++) if (r->p[i].v[k].id) pm_put(r, &r->p[i].v[k]);
    }
    /* L'image agrandie n'est dessinée que si l'affichage s'en sert : quand il redessine l'image enregistrée (mode fluide,
     * gpu_interp_display), la dessiner aussi doublait le travail (5 à 6 ms par VBlank en x4). Elle est alors marquée
     * périmée et le lot oublié ; si l'affichage y revient (interpolation impossible : transfert dans l'image affichée,
     * image sans primitives), gpu_hv_refresh la refait d'abord depuis la mémoire vidéo d'origine, agrandie telle quelle
     * (contenu exact du moment), puis les primitives en attente la raffinent. */
    if (gpu_interp_display && gpu_hvram) { hv_stale = 1; nbatch = 0; } else gpu_flush();
    r_prev = r_last; r_last = r_cur;
    if (++rec_cnt == 2) rec_k2 = r_last;
    for (int pass = 0; pass < 2; pass++) {
        int i = 0; while (i < 4 && (i == r_last || i == r_prev || (r_busy >> i & 1))) i++;
        if (i < 4) { r_cur = i; break; }
        sync_rendu();                     /* deux changements d'image pendant un même rendu : il faut qu'il finisse */
        r_busy = 0;
    }
    recs[r_cur].n = 0; recs[r_cur].ok = 1;
}

/* transfert qui touche la zone de dessin : l'image en cours ne pourra pas être redessinée telle quelle */
static void rec_vram_write(int x, int y, int w, int h) {
    if (!REC_ON) return;
    if (x <= da_x2 && x + w - 1 >= da_x1 && y <= da_y2 && y + h - 1 >= da_y1) recs[r_cur].ok = 0;
    /* transfert dans l'image affichée (écran de chargement posé tel quel) : la dernière image enregistrée n'est plus
     * ce qu'on voit, l'affichage reprend la vraie image */
    if (r_last >= 0) {
        int dx, dy, dw, dh, d24; gpu_display_rect(&dx, &dy, &dw, &dh, &d24);
        if (dw > 0 && x <= dx + dw - 1 && x + w - 1 >= dx && y <= dy + dh - 1 && y + h - 1 >= dy) recs[r_last].ok = 0;
    }
}

/* 1 si les deux dernières images permettent l'interpolation (*shown = VBlank d'apparition de la dernière,
 * *dt = écart avec la précédente), 2 si seule la dernière peut être redessinée telle quelle, 0 sinon */
int gpu_interp_info(u32 *shown, u32 *dt) {
    if (!gpu_interp || r_last < 0) return 0;
    Rec *L = &recs[r_last];
    if (!L->ok || !L->n || !L->pm || !L->vr) return 0;
    *shown = L->shown; *dt = 1;
    if (r_prev < 0 || !recs[r_prev].pm) return 2;
    u32 d = L->shown - recs[r_prev].shown;
    if (d < 1 || d > 4) return 2;
    *dt = d;
    return 1;
}

static int tri_setup(Prim *p);

/* Glissement de chaque position d'écran : deux sommets au même endroit dans l'image (bords communs de deux morceaux
 * du décor, projetés séparément, donc d'identités différentes) doivent glisser de la même façon, sinon une fente
 * s'ouvre entre les deux et on voit le fond à travers. */
#define DM_SIZE (1 << 16)
typedef struct { int fx, fy; u32 gen; double d[3]; } DispE;
static DispE *dmap; static u32 dgen;
static DispE *dm_slot(int fx, int fy, int add) {
    u32 h = ((u32)fx * 2654435761u ^ (u32)fy * 2246822519u) >> 16;
    for (int j = 0; j < 64; j++, h = (h + 1) & (DM_SIZE - 1)) {
        DispE *e = &dmap[h];
        if (e->gen != dgen) { if (!add) return 0; e->gen = dgen; e->fx = fx; e->fy = fy; return e; }
        if (e->fx == fx && e->fy == fy) return add ? 0 : e;
    }
    return 0;
}

/* fond de l'image interpolée : l'image d'origine du moment (L->vr), agrandie telle quelle, par bandes de lignes */
static struct { const Rec *L; int w, h, S; } bg;
static void bg_part(int t, int N) {
    const Rec *L = bg.L; int S = bg.S, st = 1024 * S, W = bg.w * S, X0 = (L->dx * S) % st;
    for (int ny = t; ny < bg.h; ny += N) {
        const u16 *src = L->vr + (size_t)((L->dy + ny) & 511) * 1024;
        u16 *o = gpu_ivram + (size_t)(((L->dy + ny) * S) % (512 * S)) * st;
        int X = X0;
        for (int k = 0; k < bg.w; k++) { u16 c = src[(L->dx + k) & 1023]; for (int a = 0; a < S; a++) { o[X] = c; if (++X == st) X = 0; } }
        for (int j = 1; j < S; j++) {               /* les S - 1 lignes suivantes : copie de la première (avec repli) */
            u16 *d = gpu_ivram + (size_t)(((L->dy + ny) * S + j) % (512 * S)) * st;
            if (X0 + W <= st) memcpy(d + X0, o + X0, (size_t)W * 2);
            else { memcpy(d + X0, o + X0, (size_t)(st - X0) * 2); memcpy(d, o, (size_t)(X0 + W - st) * 2); }
        }
    }
}
/* redessine la dernière image à l'instant alpha (0 : image précédente, 1 : dernière) dans gpu_ivram ;
 * *dx, *dy : coin de l'image affichée */
int gpu_interp_render(double alpha, int *dx, int *dy) {
    if (!fz.on) sync_rendu();
    int il = fz.on ? fz.rl : r_last, ip = fz.on ? fz.rp : r_prev;
    if (il < 0) return 0;
    double pt0 = gpu_perf_on ? gp_now() : 0;
    Rec *L = &recs[il], *Pv = ip >= 0 ? &recs[ip] : 0;
    int S = gpu_scale;
    if (!gpu_ivram || iv_scale != S) {
        free(gpu_ivram); gpu_ivram = calloc((size_t)1024 * S * 512 * S, 2); iv_scale = S;
        if (!gpu_ivram) return 0;
        threads_start();
    }
    if (icap < L->n) { Prim *np = realloc(ilist, sizeof *np * L->n); if (!np) return 0; ilist = np; icap = L->n; }
    if (alpha < 0) alpha = 0; if (alpha > 1) alpha = 1;
    /* changement de plan : la plupart des sommets sautent loin, on ne fait pas glisser */
    int matched = 0, nfar = 0, n3d = 0, ox = L->dx * FP, oy = L->dy * FP;
    if (Pv) for (int i = 0; i < L->n; i++) if (L->p[i].kind == 0) for (int k = 0; k < 3; k++) {
        const Vtx *v = &L->p[i].v[k]; PosE *e;
        if (v->id) n3d++;
        if (v->id && (e = pm_find(Pv, v->id))) { matched++; if (abs(v->fx - ox - e->fx) > 48 * FP || abs(v->fy - oy - e->fy) > 48 * FP) nfar++; }
    }
    /* pas de glissement (image telle quelle) au changement de plan, et quand trop de sommets 3D ne sont pas retrouvés
     * (virage brusque de la caméra, décor qui change) : le fond se tordait */
    double back = (matched && nfar * 10 < matched * 4 && matched * 10 >= n3d * 9) ? 1 - alpha : 0;   /* part du chemin à remonter */
    ir_back = back;
    /* glissement de chaque position d'écran retrouvée dans l'image précédente (le premier sommet trouvé fait foi) */
    if (!dmap) dmap = calloc(DM_SIZE, sizeof *dmap);
    if (!dmap) back = 0;
    if (back > 0) {
        if (++dgen == 0) { memset(dmap, 0, sizeof *dmap * DM_SIZE); dgen = 1; }
        for (int i = 0; i < L->n; i++) if (L->p[i].kind == 0) for (int k = 0; k < 3; k++) {
            const Vtx *v = &L->p[i].v[k]; PosE *e = v->id ? pm_find(Pv, v->id) : 0;
            if (!e || abs(v->fx - ox - e->fx) >= 256 * FP || abs(v->fy - oy - e->fy) >= 256 * FP) continue;
            DispE *m = dm_slot(v->fx, v->fy, 1);
            if (m) { m->d[0] = v->fx - ox - e->fx; m->d[1] = v->fy - oy - e->fy; m->d[2] = (v->z > 0 && e->z > 0) ? v->z - e->z : 0; }
        }
    }
    /* Champ de glissement lisse (grille GF x GF sur l'image) pour les sommets 3D pas retrouvés dans l'image précédente :
     * le jeu redécoupe le sol près de la caméra, et ces nouveaux sommets tombent au milieu d'arêtes de triangles voisins ;
     * glisser comme le champ (et non comme la moyenne de leur triangle) évite les fentes entre triangles. */
    enum { GF = 24 };
    static double gd[GF][GF][3]; static int gn[GF][GF];
    int fw, fh; { int a1, a2, a3; gpu_display_rect(&a1, &a2, &fw, &fh, &a3); if (fw <= 0) fw = 320; if (fh <= 0 || fh > 512) fh = 240; }
    int gok = 0;
    if (back > 0) {
        memset(gd, 0, sizeof gd); memset(gn, 0, sizeof gn);
        for (int i = 0; i < L->n; i++) if (L->p[i].kind == 0) for (int k = 0; k < 3; k++) {
            const Vtx *v = &L->p[i].v[k]; if (!v->id) continue;
            DispE *m = dm_slot(v->fx, v->fy, 0); if (!m) continue;
            int cx = (int)((double)(v->fx - ox) / FP * GF / fw), cy = (int)((double)(v->fy - oy) / FP * GF / fh);
            if (cx < 0 || cy < 0 || cx >= GF || cy >= GF) continue;
            gd[cy][cx][0] += m->d[0]; gd[cy][cx][1] += m->d[1]; gd[cy][cx][2] += m->d[2]; gn[cy][cx]++; gok = 1;
        }
        if (gok) {
            for (int y = 0; y < GF; y++) for (int x = 0; x < GF; x++) if (gn[y][x]) { for (int c = 0; c < 3; c++) gd[y][x][c] /= gn[y][x]; gn[y][x] = 1; }
            for (int pass = 0; pass < 2 * GF; pass++) {                /* cases vides : moyenne des voisines remplies */
                int left = 0;
                for (int y = 0; y < GF; y++) for (int x = 0; x < GF; x++) if (!gn[y][x]) {
                    double t[3] = { 0, 0, 0 }; int c = 0;
                    for (int j = -1; j <= 1; j++) for (int i2 = -1; i2 <= 1; i2++) {
                        int yy = y + j, xx = x + i2; if (yy < 0 || xx < 0 || yy >= GF || xx >= GF || gn[yy][xx] != 1) continue;
                        for (int k = 0; k < 3; k++) t[k] += gd[yy][xx][k]; c++;
                    }
                    if (c) { for (int k = 0; k < 3; k++) gd[y][x][k] = t[k] / c; gn[y][x] = 2; } else left = 1;
                }
                for (int y = 0; y < GF; y++) for (int x = 0; x < GF; x++) if (gn[y][x] == 2) gn[y][x] = 1;
                if (!left) break;
            }
        }
    }
    /* triangles sans sommet 3D reconnu (sol découpé tout près de la caméra par le processeur) : s'ils sont dessinés
     * avant le dernier triangle 3D, ils font partie du décor et suivent le champ ; après, c'est l'interface (fixe) */
    int last3d = -1;
    if (back > 0 && gok) for (int i = L->n - 1; i >= 0 && last3d < 0; i--)
        if (L->p[i].kind == 0 && (L->p[i].v[0].id || L->p[i].v[1].id || L->p[i].v[2].id)) last3d = i;
    int n = 0;
    for (int i = 0; i < L->n; i++) {
        Prim q = L->p[i];
        if (rr_mode && !rr_apply(&q)) continue;   /* aperçu du menu : réglage simulé sur la primitive */
        /* effacement de toute l'image : sauté quand on fait glisser, les trous laissés par le glissement (bords de
         * l'écran, sol tout près de la caméra) montrent alors l'image d'origine plutôt que la couleur d'effacement */
        if (q.kind == 2 && back > 0 && q.v[0].x <= L->dx && q.v[0].y <= L->dy && q.v[0].x + q.w >= L->dx + fw && q.v[0].y + q.h >= L->dy + fh) continue;
        if (q.kind == 0 && back > 0) {
            double d[3][3]; int ok[3], nok = 0; double sx = 0, sy = 0, sz = 0; int nz = 0;
            for (int k = 0; k < 3; k++) {
                const Vtx *v = &q.v[k]; DispE *m = dm_slot(v->fx, v->fy, 0);
                ok[k] = 0;
                if (m) {
                    d[k][0] = m->d[0]; d[k][1] = m->d[1]; d[k][2] = m->d[2];
                    ok[k] = 1; nok++; sx += d[k][0]; sy += d[k][1]; if (d[k][2] != 0) { sz += d[k][2]; nz++; }
                }
            }
            int nid = 0; for (int k = 0; k < 3; k++) if (q.v[k].id) nid++;
            int scene = i < last3d;
            if (nok || (gok && (nid || scene))) {
                for (int k = 0; k < 3; k++) {
                    if (!ok[k]) {   /* position pas retrouvée : champ lisse (sommet 3D) ou moyenne du triangle */
                        if (gok && (q.v[k].id || scene)) {
                            double gx = (double)(q.v[k].fx - ox) / FP * GF / fw - 0.5, gy = (double)(q.v[k].fy - oy) / FP * GF / fh - 0.5;
                            if (gx < 0) gx = 0; if (gy < 0) gy = 0; if (gx > GF - 1) gx = GF - 1; if (gy > GF - 1) gy = GF - 1;
                            int x0 = (int)gx, y0 = (int)gy, x1 = x0 + 1 < GF ? x0 + 1 : x0, y1 = y0 + 1 < GF ? y0 + 1 : y0;
                            double ax = gx - x0, ay = gy - y0;
                            for (int c = 0; c < 3; c++)
                                d[k][c] = (gd[y0][x0][c] * (1 - ax) + gd[y0][x1][c] * ax) * (1 - ay) + (gd[y1][x0][c] * (1 - ax) + gd[y1][x1][c] * ax) * ay;
                        } else if (nok) { d[k][0] = sx / nok; d[k][1] = sy / nok; d[k][2] = nz ? sz / nz : 0; }
                        else { d[k][0] = d[k][1] = d[k][2] = 0; }
                        DispE *m = dm_slot(q.v[k].fx, q.v[k].fy, 1); if (m) { m->d[0] = d[k][0]; m->d[1] = d[k][1]; m->d[2] = d[k][2]; }
                    }
                    Vtx *v = &q.v[k];
                    v->fx = (int)(v->fx - back * d[k][0] + 0.5); v->fy = (int)(v->fy - back * d[k][1] + 0.5);
                    if (v->z > 0) { float z = (float)(v->z - back * d[k][2]); v->z = z >= 1 ? z : v->z; }
                }
                if (!tri_setup(&q)) continue;
            }
        }
        ilist[n++] = q;
    }
    if (gpu_perf_on) { double t1 = gp_now(); gpu_perf[2] += t1 - pt0; pt0 = t1; }
    /* fond : l'image d'origine (taille réelle, agrandie) de ce moment-là, pour ce que les primitives ne recouvrent pas
     * (image posée directement en mémoire vidéo, écran de chargement) ; puis les primitives, textures de ce moment-là */
    {
        int x0, y0, w, h, is24; gpu_display_rect(&x0, &y0, &w, &h, &is24);
        if (h > 512) h = 512;
        bg.L = L; bg.w = w; bg.h = h; bg.S = S;
        run_job(bg_part);
    }
    if (gpu_perf_on) { gpu_perf[3] += gp_now() - pt0; gpu_perf[6] += n; }
    tex_src = L->vr;
    render_list(ilist, n, gpu_ivram);
    tex_src = vram_buf;
    ilist_n = n;
    *dx = L->dx; *dy = L->dy;
    return 1;
}

/* ---- recomposition 16:9 des écrans 2D (large.c) : la dernière image enregistrée telle quelle (pas de glissement), et
 * le rendu d'une liste de primitives (déjà déplacées par large.c) dans un tampon à part, avec la mémoire vidéo du
 * moment de l'image. L'image doit être entière (pas de transfert dans la zone de dessin pendant l'image). */
int gpu_last_rec(const Prim **p, int *n, const u16 **vr, int *dx, int *dy) {
    if (!gpu_interp || r_last < 0) return 0;
    Rec *L = &recs[r_last];
    if (!L->ok || !L->n || !L->vr) return 0;
    *p = L->p; *n = L->n; *vr = L->vr; *dx = L->dx; *dy = L->dy;
    return 1;
}
void gpu_render_into(Prim *list, int n, u16 *buf, const u16 *vr) {
    sync_rendu();
    threads_start();
    tex_src = vr;
    render_list(list, n, buf);
    tex_src = vram_buf;
}
int gpu_tri_setup(Prim *p) { return tri_setup(p); }


/* ------------------------------------------------------------------ aperçu « sans / avec » du menu (apercu.c)
 * La dernière image enregistrée est redessinée (alpha = 1 : telle quelle ; 0,5 : à mi-chemin de la précédente, comme
 * les images fluides) dans gpu_ivram, à l'échelle S, avec les
 * réglages globaux du moment (gpu_hdtex, gpu_hd2d, ciel_on, fx_snow, fx_light) ; mode simule ce qui est figé dans les
 * primitives au moment où le jeu les envoie : sommets (RR_SNAP / RR_PRECISE), perspective (RR_NOPERSP / RR_PERSP),
 * neige (RR_NOSNOW / RR_SNOW : classement refait). */
static int rr_apply(Prim *q) {
    if (q->kind != 0) return 1;
    if (rr_mode & (RR_SNAP | RR_PRECISE)) {
        for (int k = 0; k < 3; k++) { Vtx *v = &q->v[k]; if (rr_mode & RR_SNAP) { v->fx = v->x * FP; v->fy = v->y * FP; } else { v->fx = v->pfx; v->fy = v->pfy; } }
        if (!tri_setup(q)) return 0;
    }
    if (rr_mode & RR_NOPERSP) q->persp = 0;
    if (rr_mode & RR_PERSP) q->persp = q->textured && q->v[0].z > 0 && q->v[1].z > 0 && q->v[2].z > 0;
    if (rr_mode & RR_NOSNOW) q->mat = 0;
    if ((rr_mode & RR_SNOW) && !q->mat) {
        const RState *s = &q->st;
        FxPoly f = { q->textured, q->raw, q->semi, q->gouraud, s->pg_x, s->pg_y, s->pg_depth, s->clut_x, s->clut_y, s->twmx | s->twmy };
        f.has3d = 1;
        for (int i = 0; i < 3; i++) { const Vtx *v = &q->v[i]; f.u[i] = v->u; f.v[i] = v->v; f.r[i] = v->r; f.g[i] = v->g; f.b[i] = v->b; if (!(v->z > 0 && v->fe.ok)) f.has3d = 0; }
        q->mat = fx_classify(&f) && !ciel_reconnait(s->pg_x, s->pg_y, s->pg_depth, s->clut_x, s->clut_y);
        q->neige = q->mat;
    }
    return 1;
}
int gpu_rerender(int S, int mode, int what, double alpha, int *dx, int *dy, int box[4]) {
    sync_rendu();
    if (r_last < 0 || !recs[r_last].vr) return 0;
    if (S < 1) S = 1; if (S > 4) S = 4;
    int save_scale = gpu_scale; gpu_scale = S;
    rr_mode = mode; rr_tag = 0x40000000u + ++rr_n; nz_off = !!(mode & RR_NOSNOW);
    int ok = gpu_interp_render(alpha, dx, dy);
    rr_mode = 0; nz_off = 0; gpu_scale = save_scale;
    if (!ok) return 0;
    /* boîte (pixels d'origine, relatifs au coin de l'image) des primitives touchées par le réglage what */
    int x0 = 1 << 20, y0 = 1 << 20, x1 = -1, y1 = -1;
    for (int i = 0; what && i < ilist_n; i++) {
        const Prim *p = &ilist[i];
        int arb = p->nrep && p->kind == 0 && p->v[0].z > 0 && !p->tissu;   /* image redessinée posée sur le décor 3D : un arbre (arbres.c) */
        int hit = what == RR_WHAT_HDTEX ? (p->hd != 0 && !p->nhd) : what == RR_WHAT_HD2D ? (p->nrep && !arb && !p->tissu) : what == RR_WHAT_ARB ? arb : what == RR_WHAT_TISSU ? p->tissu : what == RR_WHAT_CIEL ? p->ciel
                : what == RR_WHAT_SNOW ? p->mat == 1 : what == RR_WHAT_3D ? (p->kind == 0 && p->v[0].z > 0) : 0;
        if (!hit) continue;
        int ax, ay, bx, by;
        if (p->kind == 0) { ax = p->minx; ay = p->miny; bx = p->maxx; by = p->maxy; } else { ax = p->v[0].x; ay = p->v[0].y; bx = ax + p->w; by = ay + p->h; }
        ax -= *dx; bx -= *dx; ay -= *dy; by -= *dy;
        if (what == RR_WHAT_HD2D) {               /* textes : le plus grand élément redessiné, pas la boîte de tous */
            if ((bx - ax) * (by - ay) > (x1 - x0) * (y1 - y0) || x1 < 0) { x0 = ax; y0 = ay; x1 = bx; y1 = by; }
            continue;
        }
        if (ax < x0) x0 = ax; if (ay < y0) y0 = ay; if (bx > x1) x1 = bx; if (by > y1) y1 = by;
    }
    if (box) { box[0] = x0; box[1] = y0; box[2] = x1; box[3] = y1; }
    return 1 | (x1 >= 0 ? 2 : 0) | (ir_back > 0 ? 4 : 0);
}

/* outil : liste des éléments 2D texturés de la dernière image (--dump-2d F:fichier) ; avec --dump-3d (gpu_d2on = 2),
 * les triangles du décor 3D aussi (kind 3 ; pour tools/arbres.py) */
typedef struct { int x, y, w, h, px, py, dp, cx, cy, u0, v0, u1, v1, kind, semi, raw, r, g, b; } D2;
#define D2_MAX 16384
static D2 d2[2][D2_MAX]; static int d2n[2], d2c; int gpu_d2on;
static void d2_add(const Prim *p) {
    if (d2n[d2c] >= D2_MAX) return;
    int d3 = p->kind == 0 && (p->v[0].z > 0 || p->v[1].z > 0 || p->v[2].z > 0);
    if (d3 && (gpu_d2on < 2 || !p->textured)) return;
    D2 *e = &d2[d2c][d2n[d2c]++]; const RState *s = &p->st;
    e->px = s->pg_x; e->py = s->pg_y; e->dp = s->pg_depth; e->cx = s->clut_x; e->cy = s->clut_y; e->kind = d3 ? 3 : p->kind; e->semi = p->semi; e->raw = p->raw;
    e->r = p->v[0].r; e->g = p->v[0].g; e->b = p->v[0].b;
    if (p->kind == 2) { e->px = -2; e->dp = 3; e->x = p->v[0].x; e->y = p->v[0].y; e->w = p->w; e->h = p->h; e->u0 = e->v0 = e->u1 = e->v1 = 0; e->r = p->col; return; }
    if (!p->textured) { e->px = -1; e->dp = 3; }   /* sans texture : notée aussi (inventaire des écrans), jamais reconnue par hd2d.py */
    if (p->kind == 1) { e->x = p->v[0].x; e->y = p->v[0].y; e->w = p->w; e->h = p->h; e->u0 = p->v[0].u; e->v0 = p->v[0].v; e->u1 = p->v[0].u + (p->flipx ? -1 : 1) * (p->w - 1); e->v1 = p->v[0].v + (p->flipy ? -1 : 1) * (p->h - 1); }
    else { e->x = p->minx; e->y = p->miny; e->w = p->maxx - p->minx; e->h = p->maxy - p->miny;
        e->u0 = e->u1 = p->v[0].u; e->v0 = e->v1 = p->v[0].v;
        for (int k = 1; k < 3; k++) { if (p->v[k].u < e->u0) e->u0 = p->v[k].u; if (p->v[k].u > e->u1) e->u1 = p->v[k].u; if (p->v[k].v < e->v0) e->v0 = p->v[k].v; if (p->v[k].v > e->v1) e->v1 = p->v[k].v; } }
}
void gpu_dump2d(const char *path) {
    FILE *f = fopen(path, "wb"); if (!f) return;
    int L = d2c ^ 1; fwrite(&d2n[L], 4, 1, f); fwrite(d2[L], sizeof(D2), d2n[L], f); fwrite(vram_buf, 2, 1024 * 512, f); fclose(f);
}

/* dessine tout de suite à l'origine, met en attente pour la mémoire agrandie, et enregistre pour l'interpolation */
static void submit(Prim *p) {
    if (gpu_d2on) d2_add(p);
    /* écriture dans la mémoire vidéo d'origine (fx_vram_dirty : tables de teinte de la neige) : zone de dessin, ou
     * rectangle rempli ; notée de nouveau seulement si fx.c a lu les dates depuis (ou si la zone change) */
    if (p->kind == 2) fx_vram_dirty(p->v[0].x, p->v[0].y, p->w, p->h);
    else {
        static u32 seen; static int k0 = -1, k1 = -1; int a = p->st.cx1 | p->st.cy1 << 16, b = p->st.cx2 | p->st.cy2 << 16;
        if (seen != fx_vread || a != k0 || b != k1) { fx_vram_dirty(p->st.cx1, p->st.cy1, p->st.cx2 - p->st.cx1 + 1, p->st.cy2 - p->st.cy1 + 1); seen = fx_vread; k0 = a; k1 = b; }
    }
    draw_prim(vram_buf, 1024, 1, p, 0, 1);
    if (REC_ON) {
        rec_add(p);
        /* dessin direct dans l'image affichée (écran de chargement dessiné sans changer d'image) : la dernière image
         * enregistrée n'est plus ce qu'on voit, l'affichage reprend la vraie image */
        if (r_last >= 0 && recs[r_last].ok) {
            int dx, dy, dw, dh, d24; gpu_display_rect(&dx, &dy, &dw, &dh, &d24);
            if (dw > 0 && da_x1 <= dx + dw - 1 && da_x2 >= dx && da_y1 <= dy + dh - 1 && da_y2 >= dy) recs[r_last].ok = 0;
        }
    }
    if (!gpu_hvram) return;
    if (gpu_sans_hud) {                       /* aperçu des parcours : l'interface (2D posée après la 3D) n'est pas agrandie */
        static u32 fl = ~0u; static int vu3d, zone = -1;   /* image suivante : changement d'image affichée ou de zone de dessin */
        if (fl != gpu_flips || zone != da_y1) { fl = gpu_flips; zone = da_y1; vu3d = 0; }
        if (p->kind == 0 && (p->v[0].z > 0 || p->v[1].z > 0 || p->v[2].z > 0)) vu3d = 1;
        else if (vu3d && p->kind != 2) return;
    }
    if (nbatch == batch_cap) {
        gpu_flush();
        if (!batch_cap) { batch_cap = 8192; batch = malloc(sizeof *batch * batch_cap); if (!batch) { batch_cap = 0; return; } }
    }
    batch[nbatch++] = *p;
}

static inline int clip_ok(int x, int y) { return x >= da_x1 && x <= da_x2 && y >= da_y1 && y <= da_y2; }

/* orientation, boîte et règle haut-gauche d'un triangle (sommets fx, fy) ; 0 si plat */
static int tri_setup(Prim *p) {
    Vtx *v0 = &p->v[0], *v1 = &p->v[1], *v2 = &p->v[2];
    s64 area = (s64)(v1->fx - v0->fx) * (v2->fy - v0->fy) - (s64)(v1->fy - v0->fy) * (v2->fx - v0->fx);
    if (area == 0) return 0;
    if (area < 0) { Vtx t = *v1; *v1 = *v2; *v2 = t; }
    int fx1 = v0->fx, fx2 = v0->fx, fy1 = v0->fy, fy2 = v0->fy;
    for (int i = 1; i < 3; i++) { const Vtx *q = &p->v[i]; if (q->fx < fx1) fx1 = q->fx; if (q->fx > fx2) fx2 = q->fx; if (q->fy < fy1) fy1 = q->fy; if (q->fy > fy2) fy2 = q->fy; }
    p->minx = fx1 >> 8; p->maxx = (fx2 + FP - 1) >> 8; p->miny = fy1 >> 8; p->maxy = (fy2 + FP - 1) >> 8;
    /* règle haut-gauche : les points sur les arêtes droites / basses sont exclus (pas de double tracé) */
    p->bias[0] = ((v2->fy < v1->fy) || (v2->fy == v1->fy && v2->fx > v1->fx)) ? 0 : -1;     /* arête v1->v2 */
    p->bias[1] = ((v0->fy < v2->fy) || (v0->fy == v2->fy && v0->fx > v2->fx)) ? 0 : -1;     /* arête v2->v0 */
    p->bias[2] = ((v1->fy < v0->fy) || (v1->fy == v0->fy && v1->fx > v0->fx)) ? 0 : -1;     /* arête v0->v1 */
    return 1;
}

/* Poudre soulevée par la planche : le jeu pose à plat, sous la planche, un quadrilatère semi-transparent texturé de 64 x 64
 * texels (page 384,256, texels 0..63 x 188..251), dont la texture va jusqu'aux bords : agrandi, c'est une boîte à bords
 * nets, et le jeu ne la dessine qu'une image sur deux ou trois. En x2..x4, ses bords sont adoucis (tri_target) ; avec la
 * sensation de vitesse, elle est cachée et sa teinte (neige blanche, terre brune) est donnée aux particules (vitesse.c).
 * Rien ne change dans la mémoire vidéo d'origine. */
static int spray_check(const Prim *p) {
    if (!p->textured || !p->semi || p->st.pg_x != 384 || p->st.pg_y != 256) return 0;
    int u0 = 255, u1 = 0, v0 = 255, v1 = 0;
    for (int i = 0; i < 3; i++) { const Vtx *q = &p->v[i]; if (q->z > 0) return 0; if (q->u < u0) u0 = q->u; if (q->u > u1) u1 = q->u; if (q->v < v0) v0 = q->v; if (q->v > v1) v1 = q->v; }
    if (u0 != 0 || u1 != 63 || v0 != 188 || v1 != 251) return 0;
    if (fx_speed) {                                  /* teinte moyenne de la texture (texels opaques), vue à l'écran */
        static int ck = -1; static float cr, cg, cb; int key = p->st.clut_x << 9 | p->st.clut_y;
        if (key != ck) {
            double r = 0, g = 0, b = 0; int n = 0;
            for (int v = 188; v <= 251; v += 3) for (int u = 0; u < 64; u += 3) {
                u16 t = texel(vram_buf, &p->st, u, v); if (!t) continue;
                r += t & 31; g += (t >> 5) & 31; b += (t >> 10) & 31; n++;
            }
            if (n) { cr = (float)(r / n * 8.25); cg = (float)(g / n * 8.25); cb = (float)(b / n * 8.25); ck = key; }
        }
        vit_spray(p->minx, p->miny, p->maxx, p->maxy, cr * p->v[0].r / 128, cg * p->v[0].g / 128, cb * p->v[0].b / 128);
    }
    return 1;
}
static void tri(Vtx v0, Vtx v1, Vtx v2, int gouraud, int textured, int raw, int semi) {
    /* le matériel rejette les triangles trop grands (sur les coordonnées entières) */
    int ix1 = v0.x, ix2 = v0.x, iy1 = v0.y, iy2 = v0.y;
    const Vtx *vs[3] = { &v0, &v1, &v2 };
    for (int i = 1; i < 3; i++) { if (vs[i]->x < ix1) ix1 = vs[i]->x; if (vs[i]->x > ix2) ix2 = vs[i]->x; if (vs[i]->y < iy1) iy1 = vs[i]->y; if (vs[i]->y > iy2) iy2 = vs[i]->y; }
    if (ix2 - ix1 >= 1024 || iy2 - iy1 >= 512) return;
    Prim p; p.kind = 0;
    p.v[0] = v0; p.v[1] = v1; p.v[2] = v2;
    if (!tri_setup(&p)) return;
    p.gouraud = gouraud; p.textured = textured; p.raw = raw; p.semi = semi;
    p.dth = dither && (gouraud || (textured && !raw));
    p.persp = textured && gpu_perspective && v0.z > 0 && v1.z > 0 && v2.z > 0;
    rstate(&p.st);
    p.mat = 0; p.neige = 0;
    p.spray = gpu_scale > 1 && spray_check(&p);
    /* Ombre du rider : quadrilatère soustractif texturé (page 384,256, texels 96..143 x 0..47, tache ronde). Le jeu
     * retire une quantité fixe : grise sur la neige, presque noire sur le sol d'un tunnel ou d'une grotte (« adoucis-la »,
     * le propriétaire, 7 décembre 2026). Dans l'image agrandie, elle assombrit en proportion de la clarté du sol. */
    p.st.ombre = gpu_scale > 1 && textured && semi && p.st.semi_mode == 2 && p.st.pg_x == 384 && p.st.pg_y == 256
                 && v0.u >= 96 && v0.u <= 143 && v1.u >= 96 && v1.u <= 143 && v2.u >= 96 && v2.u <= 143 && v0.v <= 47 && v1.v <= 47 && v2.v <= 47;
    if ((fx_snow || gpu_hdtex) && gpu_scale > 1) {    /* effets : la neige est reconnue à ses texels et ses couleurs */
        FxPoly f = { textured, raw, semi, gouraud, pg_x, pg_y, pg_depth, clut_x, clut_y, (int)(tw_mask_x | tw_mask_y) };
        f.has3d = 1;
        for (int i = 0; i < 3; i++) { const Vtx *q = &p.v[i]; f.u[i] = q->u; f.v[i] = q->v; f.r[i] = q->r; f.g[i] = q->g; f.b[i] = q->b; if (!(q->z > 0 && q->fe.ok)) f.has3d = 0; }
        int sn = fx_classify(&f) && !ciel_reconnait(pg_x, pg_y, pg_depth, clut_x, clut_y);   /* dôme du ciel : jamais de la neige (texels pâles :
                                                * ramenés à leur teinte moyenne, ses quadrilatères faisaient des pavés) */
        p.neige = sn;
        p.mat = fx_snow ? sn : 0;
    }
    submit(&p);
}

static inline int sx11(u32 v) { return ((s32)(v << 21)) >> 21; }
static void vtx_xy(Vtx *v, u32 w) { v->x = sx11(w) + off_x; v->y = sx11(w >> 16) + off_y; v->fx = v->pfx = v->x * FP; v->fy = v->pfy = v->y * FP; v->z = 0; v->id = 0; v->fe.ok = 0; }
/* sommet de polygone : position exacte, profondeur et identité s'il vient d'une projection du GTE */
static void vtx_poly(Vtx *v, u32 w) {
    vtx_xy(v, w);
    float x, y, z; u32 id;
    if ((gpu_subpixel || gpu_perspective || REC_ON) && gte_precise(w, &x, &y, &z, &id)) {
        v->pfx = (int)((x + off_x) * FP + (x + off_x >= 0 ? 0.5f : -0.5f));
        v->pfy = (int)((y + off_y) * FP + (y + off_y >= 0 ? 0.5f : -0.5f));
        if (gpu_subpixel || gpu_interp) { v->fx = v->pfx; v->fy = v->pfy; }
        v->z = z >= 1 ? z : 0;
        v->id = gpu_interp ? id : 0;
    }
}

/* Sommets du polygone : parmi les candidats de chaque pixel (plusieurs sommets projetés au même endroit), ceux dont la
 * profondeur s'accorde le mieux avec les autres sommets (écart en rapport de profondeurs) ; un polygone dont les
 * profondeurs restent incohérentes (rapport > 8) n'est pas corrigé en perspective. */
static void poly_pick(Vtx *v, const u32 *words, int n) {
    if (!(gpu_subpixel || gpu_perspective || REC_ON)) return;
    GteCand c[4][8]; int nc[4], best[4], any = 0;
    int avec = 0;
    for (int i = 0; i < n; i++) { nc[i] = gte_precise_all(words[i], c[i]); best[i] = 0; if (nc[i] > 1) any = 1; avec += nc[i] > 0; }
    /* moins de la moitié des sommets projetés par le GTE : polygone fait par le processeur (lettre d'un texte, case d'un
     * menu) dont un coin tombe par hasard sur le pixel d'un sommet 3D récent (le parcours qui tourne sur l'écran COURSE
     * passe sur son nom) ; ce coin seul déplacé d'une fraction de pixel déformait la case (9 x 13 au lieu de 8 x 12) et
     * la lettre n'était plus reconnue (nom recomposé en désordre) : positions d'origine */
    if (avec * 2 <= n) return;
    if (any) for (int pass = 0; pass < 2; pass++) for (int i = 0; i < n; i++) if (nc[i] > 1) {
        double ref = 0; int m = 0;                     /* profondeur moyenne (log) des autres sommets */
        for (int j = 0; j < n; j++) if (j != i && nc[j] && c[j][best[j]].z >= 1) { ref += log(c[j][best[j]].z); m++; }
        if (!m) continue;
        ref /= m; double bd = 1e30;
        for (int k = 0; k < nc[i]; k++) { if (c[i][k].z < 1) continue; double d = fabs(log(c[i][k].z) - ref); if (d < bd) { bd = d; best[i] = k; } }
    }
    for (int i = 0; i < n; i++) {
        if (!nc[i]) continue;
        const GteCand *e = &c[i][best[i]];
        v[i].pfx = (int)((e->x + off_x) * FP + (e->x + off_x >= 0 ? 0.5f : -0.5f));
        v[i].pfy = (int)((e->y + off_y) * FP + (e->y + off_y >= 0 ? 0.5f : -0.5f));
        if (gpu_subpixel || gpu_interp) { v[i].fx = v[i].pfx; v[i].fy = v[i].pfy; }
        v[i].z = e->z >= 1 ? e->z : 0;
        v[i].id = gpu_interp ? e->id : 0;
        v[i].fe.vx = e->vx; v[i].fe.vy = e->vy; v[i].fe.vz = e->z; v[i].fe.m[0] = e->m[0]; v[i].fe.m[1] = e->m[1]; v[i].fe.m[2] = e->m[2]; v[i].fe.ok = 1;
    }
    float zmin = 0, zmax = 0;
    for (int i = 0; i < n; i++) { if (v[i].z <= 0) { zmin = 0; break; } if (!i || v[i].z < zmin) zmin = v[i].z; if (v[i].z > zmax) zmax = v[i].z; }
    /* rapport > 8, ou > 2,5 quand un sommet avait plusieurs candidats (choix douteux) : placage d'origine */
    if (zmin > 0 && (zmax > zmin * 8 || (any && zmax > zmin * 2.5f))) for (int i = 0; i < n; i++) v[i].z = 0;
}

static void poly(void) {
    u32 c0 = cmd[0];
    int gour = (c0 >> 28) & 1, quad = (c0 >> 27) & 1, tex = (c0 >> 26) & 1, semi = (c0 >> 25) & 1, raw = (c0 >> 24) & 1;
    int n = quad ? 4 : 3;
    Vtx v[4]; int k = 1; u32 words[4];
    u32 col = c0;
    for (int i = 0; i < n; i++) {
        if (i > 0 && gour) col = cmd[k++];
        v[i].r = col & 0xff; v[i].g = (col >> 8) & 0xff; v[i].b = (col >> 16) & 0xff;
        words[i] = cmd[k]; vtx_xy(&v[i], cmd[k++]);
        if (tex) {
            u32 t = cmd[k++]; v[i].u = t & 0xff; v[i].v = (t >> 8) & 0xff;
            if (i == 0) { clut_x = ((t >> 16) & 0x3f) * 16; clut_y = (t >> 22) & 0x1ff; }
            if (i == 1) { u32 pgw = t >> 16; texpage(pgw); tex_disable = (pgw >> 11) & 1; }
        } else v[i].u = v[i].v = 0;
    }
    if (tex) { pg_x = tex_x; pg_y = tex_y; pg_depth = tex_depth; }
    if (tex && raw) { for (int i = 0; i < n; i++) v[i].r = v[i].g = v[i].b = 128; }
    poly_pick(v, words, n);
    /* perspective : tout le quadrilatère ou rien (sinon la texture casse le long de la diagonale) */
    for (int i = 0; i < n; i++) if (v[i].z <= 0) { for (int j = 0; j < n; j++) v[j].z = 0; break; }
    tri(v[0], v[1], v[2], gour, tex, raw, semi);
    if (quad) tri(v[1], v[2], v[3], gour, tex, raw, semi);
}

/* ligne : chaque point devient un rectangle 1 x 1 (même chemin que les sprites, ordre de dessin gardé) */
static void line_seg(Vtx a, Vtx b, int gour, int semi) {
    int dx = b.x - a.x, dy = b.y - a.y;
    if (abs(dx) >= 1024 || abs(dy) >= 512) return;
    Prim p; memset(&p, 0, sizeof p);
    p.kind = 1; p.w = p.h = 1; p.raw = 1; p.semi = semi; p.dth = dither && gour;
    rstate(&p.st);
    int n = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
    for (int i = 0; i <= n; i++) {
        int x = n ? a.x + dx * i / n : a.x, y = n ? a.y + dy * i / n : a.y;
        if (!clip_ok(x, y)) continue;
        int r = a.r, g = a.g, bl = a.b;
        if (gour && n) { r = a.r + (b.r - a.r) * i / n; g = a.g + (b.g - a.g) * i / n; bl = a.b + (b.b - a.b) * i / n; }
        p.v[0].x = x; p.v[0].y = y; p.v[0].r = r; p.v[0].g = g; p.v[0].b = bl;
        submit(&p);
    }
}

static void rect(void) {
    u32 c0 = cmd[0];
    int size = (c0 >> 27) & 3, tex = (c0 >> 26) & 1, semi = (c0 >> 25) & 1, raw = (c0 >> 24) & 1;
    Prim p; memset(&p, 0, sizeof p); p.kind = 1;
    int k = 1; vtx_xy(&p.v[0], cmd[k++]);
    p.v[0].u = p.v[0].v = 0;
    if (tex) { u32 t = cmd[k++]; p.v[0].u = t & 0xff; p.v[0].v = (t >> 8) & 0xff; clut_x = ((t >> 16) & 0x3f) * 16; clut_y = (t >> 22) & 0x1ff; pg_x = tex_x; pg_y = tex_y; pg_depth = tex_depth; }
    switch (size) { case 0: p.w = cmd[k] & 0x3ff; p.h = (cmd[k] >> 16) & 0x1ff; break; case 1: p.w = p.h = 1; break; case 2: p.w = p.h = 8; break; default: p.w = p.h = 16; break; }
    p.v[0].r = c0 & 0xff; p.v[0].g = (c0 >> 8) & 0xff; p.v[0].b = (c0 >> 16) & 0xff;
    if (raw) p.v[0].r = p.v[0].g = p.v[0].b = 128;
    p.textured = tex; p.raw = raw || !tex; p.semi = semi; p.gouraud = 0; p.dth = 0;
    p.flipx = flip_x; p.flipy = flip_y;
    rstate(&p.st);
    submit(&p);
}

static void fill(void) {
    u32 c = cmd[0];
    Prim p; memset(&p, 0, sizeof p); p.kind = 2;
    p.col = (u16)(((c & 0xff) >> 3) | (((c >> 8) & 0xff) >> 3 << 5) | (((c >> 16) & 0xff) >> 3 << 10));
    p.v[0].x = cmd[1] & 0x3f0; p.v[0].y = (cmd[1] >> 16) & 0x1ff; p.w = ((cmd[2] & 0x3ff) + 15) & ~15; p.h = (cmd[2] >> 16) & 0x1ff;
    submit(&p);
}

static void copy_vram(void) {
    int sx = cmd[1] & 0x3ff, sy = (cmd[1] >> 16) & 0x1ff, dx = cmd[2] & 0x3ff, dy = (cmd[2] >> 16) & 0x1ff;
    int w = ((cmd[3] - 1) & 0x3ff) + 1, h = (((cmd[3] >> 16) - 1) & 0x1ff) + 1;
    rec_vram_write(dx, dy, w, h); fx_vram_dirty(dx, dy, w, h);
    if (gpu_hvram) { gpu_flush(); fx_clear_rect(gpu_hvram, gpu_scale, dx, dy, w, h); }
    static u16 *tmp; static size_t tmp_n;
    int S = gpu_scale;
    size_t need_n = (size_t)w * h * (gpu_hvram ? S * S : 1);
    if (need_n > tmp_n) { free(tmp); tmp = malloc(need_n * 2); tmp_n = tmp ? need_n : 0; if (!tmp) return; }
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) tmp[j * w + i] = VR(sx + i, sy + j);
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        u16 *d = &VR(dx + i, dy + j);
        if (check_mask && (*d & 0x8000)) continue;
        *d = tmp[j * w + i] | (set_mask ? 0x8000 : 0);
    }
    if (gpu_hvram) {
        gpu_flush();
        int st = HSTRIDE, tw = w * S;
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
            const u16 *p = HP(sx + i, sy + j);
            for (int b = 0; b < S; b++) for (int a = 0; a < S; a++) tmp[(size_t)(j * S + b) * tw + i * S + a] = p[b * st + a];
        }
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
            u16 *p = HP(dx + i, dy + j);
            for (int b = 0; b < S; b++) for (int a = 0; a < S; a++) {
                u16 *d = p + b * st + a;
                if (check_mask && (*d & 0x8000)) continue;
                *d = tmp[(size_t)(j * S + b) * tw + i * S + a] | (set_mask ? 0x8000 : 0);
            }
        }
    }
}

static int cmd_len(u32 c) {
    u8 op = c >> 24;
    if (op >= 0x20 && op < 0x40) { int n = (op & 8) ? 4 : 3; int per = 1 + ((op & 4) ? 1 : 0) + ((op & 0x10) ? 1 : 0); return 1 + n * per - ((op & 0x10) ? 1 : 0); }
    if (op >= 0x40 && op < 0x60) { if (op & 8) return -1; return (op & 0x10) ? 4 : 3; }
    if (op >= 0x60 && op < 0x80) { int n = 2 + ((op & 4) ? 1 : 0) + (((op >> 3) & 3) == 0 ? 1 : 0); return n; }
    if (op >= 0x80 && op < 0xa0) return 4;
    if (op >= 0xa0 && op < 0xc0) return 3;
    if (op >= 0xc0 && op < 0xe0) return 3;
    if (op == 0x02) return 3;
    return 1;
}

static void exec(void) {
    u8 op = cmd[0] >> 24;
    if (op == 0x02) fill();
    else if (op == 0x1f) irq = 1;
    else if (op >= 0x20 && op < 0x40) poly();
    else if (op >= 0x40 && op < 0x60) { Vtx a, b; int gour = (op >> 4) & 1;
        a.r = cmd[0] & 0xff; a.g = (cmd[0] >> 8) & 0xff; a.b = (cmd[0] >> 16) & 0xff; vtx_xy(&a, cmd[1]);
        if (gour) { b.r = cmd[2] & 0xff; b.g = (cmd[2] >> 8) & 0xff; b.b = (cmd[2] >> 16) & 0xff; vtx_xy(&b, cmd[3]); } else { b = a; vtx_xy(&b, cmd[2]); }
        line_seg(a, b, gour, (op >> 1) & 1); }
    else if (op >= 0x60 && op < 0x80) rect();
    else if (op >= 0x80 && op < 0xa0) copy_vram();
    else if (op >= 0xa0 && op < 0xc0) {
        gpu_flush();
        load_x = cmd[1] & 0x3ff; load_y = (cmd[1] >> 16) & 0x1ff;
        load_w = ((cmd[2] - 1) & 0x3ff) + 1; load_h = (((cmd[2] >> 16) - 1) & 0x1ff) + 1; load_i = 0; load_active = 1;
        rec_vram_write(load_x, load_y, load_w, load_h); fx_vram_dirty(load_x, load_y, load_w, load_h);
        if (gpu_hvram) fx_clear_rect(gpu_hvram, gpu_scale, load_x, load_y, load_w, load_h);
    }
    else if (op >= 0xc0 && op < 0xe0) {
        store_x = cmd[1] & 0x3ff; store_y = (cmd[1] >> 16) & 0x1ff;
        store_w = ((cmd[2] - 1) & 0x3ff) + 1; store_h = (((cmd[2] >> 16) - 1) & 0x1ff) + 1; store_i = 0; store_active = 1;
    }
    else switch (op) {
    case 0xe1: texpage(cmd[0]); dither = (cmd[0] >> 9) & 1; draw_display = (cmd[0] >> 10) & 1; tex_disable = (cmd[0] >> 11) & 1; flip_x = (cmd[0] >> 12) & 1; flip_y = (cmd[0] >> 13) & 1; break;
    case 0xe2: tw_mask_x = cmd[0] & 31; tw_mask_y = (cmd[0] >> 5) & 31; tw_off_x = (cmd[0] >> 10) & 31; tw_off_y = (cmd[0] >> 15) & 31; break;
    case 0xe3: da_x1 = cmd[0] & 0x3ff; da_y1 = (cmd[0] >> 10) & 0x3ff; break;
    case 0xe4: da_x2 = cmd[0] & 0x3ff; da_y2 = (cmd[0] >> 10) & 0x3ff; break;
    case 0xe5: off_x = sx11(cmd[0]); off_y = sx11(cmd[0] >> 11); break;
    case 0xe6: set_mask = cmd[0] & 1; check_mask = (cmd[0] >> 1) & 1; break;
    default: break;
    }
}

/* image chargée en mémoire vidéo par le portage (custom.c : aperçu d'une tenue perso sur l'écran WEAR), comme un
 * LoadImage du jeu (commande A0 : copie agrandie, images enregistrées, caches) ; 0 si une commande du jeu est en cours
 * (rien n'est fait) */
int gpu_charge(int x, int y, int w, int h, const u16 *px) {
    if (load_active || store_active || ncmd || poly_line || w <= 0 || h <= 0) return 0;
    gpu_gp0(0xA0000000u); gpu_gp0((u32)y << 16 | (u32)x); gpu_gp0((u32)h << 16 | (u32)w);
    for (int i = 0; i < w * h; i += 2) gpu_gp0(px[i] | (i + 1 < w * h ? (u32)px[i + 1] << 16 : 0));
    return 1;
}

void gpu_gp0(u32 v) {
    if (load_active) {
        for (int h = 0; h < 2; h++) {
            int x = load_x + load_i % load_w, y = load_y + load_i / load_w;
            u16 *d = &VR(x, y), c = (u16)(v >> (h * 16)) | (set_mask ? 0x8000 : 0);
            if (!(check_mask && (*d & 0x8000))) *d = c;
            if (gpu_hvram) {
                int S = gpu_scale, st = HSTRIDE; u16 *p = HP(x, y);
                for (int b = 0; b < S; b++, p += st) for (int a = 0; a < S; a++) if (!(check_mask && (p[a] & 0x8000))) p[a] = c;
            }
            if (++load_i >= load_w * load_h) { load_active = 0; break; }
        }
        return;
    }
    if (poly_line) {
        if ((v & 0xf000f000) == 0x50005000 && ncmd >= 3) { poly_line = 0; ncmd = 0; return; }
        cmd[ncmd++] = v;
        int gour = (cmd[0] >> 28) & 1;
        int per = gour ? 2 : 1;
        if (ncmd >= 1 + 2 * per - (gour ? 1 : 0) && ((ncmd - 1 + (gour ? 1 : 0)) % per) == 0) {
            /* segment entre les deux derniers sommets */
            Vtx a, b; int semi = (cmd[0] >> 25) & 1;
            if (gour) {
                u32 ca = ncmd >= 5 ? cmd[ncmd - 4] : cmd[0], pa = cmd[ncmd - 3], cb = cmd[ncmd - 2], pb = cmd[ncmd - 1];
                a.r = ca & 0xff; a.g = (ca >> 8) & 0xff; a.b = (ca >> 16) & 0xff; vtx_xy(&a, pa);
                b.r = cb & 0xff; b.g = (cb >> 8) & 0xff; b.b = (cb >> 16) & 0xff; vtx_xy(&b, pb);
            } else {
                a.r = b.r = cmd[0] & 0xff; a.g = b.g = (cmd[0] >> 8) & 0xff; a.b = b.b = (cmd[0] >> 16) & 0xff;
                vtx_xy(&a, cmd[ncmd - 2]); vtx_xy(&b, cmd[ncmd - 1]);
            }
            line_seg(a, b, gour, semi);
            if (ncmd >= 14) { /* garde seulement le dernier sommet */
                if (gour) { cmd[1] = cmd[ncmd - 2]; cmd[2] = cmd[ncmd - 1]; cmd[0] = (cmd[0] & 0xff000000) | (cmd[1] & 0xffffff); ncmd = 3; cmd[1] = cmd[2]; ncmd = 2; }
                else { cmd[1] = cmd[ncmd - 1]; ncmd = 2; }
            }
        }
        return;
    }
    if (ncmd == 0) {
        need = cmd_len(v);
        if (need < 0) { poly_line = 1; cmd[0] = v; ncmd = 1; return; }
    }
    cmd[ncmd++] = v;
    if (ncmd >= need) { exec(); ncmd = 0; }
}

void gpu_gp1(u32 v) {
    switch (v >> 24) {
    case 0x00: {                  /* remise à zéro de l'état : la mémoire vidéo reste */
        u16 *hv = gpu_hvram; gpu_hvram = NULL;
        static u16 save[1024 * 512]; memcpy(save, vram_buf, sizeof save); gpu_reset(); memcpy(vram_buf, save, sizeof save);
        gpu_hvram = hv; break; }
    case 0x01: ncmd = 0; poly_line = 0; load_active = 0; break;
    case 0x02: irq = 0; break;
    case 0x03: disp_off = v & 1; break;
    case 0x04: dma_dir = v & 3; break;
    case 0x05: if ((v & 0x7fffe) != (u32)(disp_x | disp_y << 10)) { gpu_flips++; if (gpu_d2on) { d2c ^= 1; d2n[d2c] = 0; } rec_flip(v & 0x3fe, (v >> 10) & 0x1ff); disp_x = v & 0x3fe; disp_y = (v >> 10) & 0x1ff; hg_flip(); } disp_x = v & 0x3fe; disp_y = (v >> 10) & 0x1ff; break;
    case 0x06: h1 = v & 0xfff; h2 = (v >> 12) & 0xfff; break;
    case 0x07: v1 = v & 0x3ff; v2 = (v >> 10) & 0x3ff; break;
    case 0x08: disp_mode = v & 0x7f; break;
    case 0x10: switch (v & 7) {
        case 2: read_latch = tw_mask_x | (tw_mask_y << 5) | (tw_off_x << 10) | (tw_off_y << 15); break;
        case 3: read_latch = (u32)da_x1 | ((u32)da_y1 << 10); break;
        case 4: read_latch = (u32)da_x2 | ((u32)da_y2 << 10); break;
        case 5: read_latch = ((u32)off_x & 0x7ff) | (((u32)off_y & 0x7ff) << 11); break;
        case 7: read_latch = 2; break;
        } break;
    }
}

u32 gpu_read(void) {
    if (store_active) {
        u32 r = 0;
        for (int h = 0; h < 2; h++) {
            int x = store_x + store_i % store_w, y = store_y + store_i / store_w;
            r |= (u32)VR(x, y) << (h * 16);
            if (++store_i >= store_w * store_h) { store_active = 0; break; }
        }
        read_latch = r;
    }
    return read_latch;
}

void gpu_dma(u32 madr, u32 bcr, u32 chcr) {
    int mode = (chcr >> 9) & 3;
    if (mode == 2) {
        u32 a = madr & 0x1ffffc; int guard = 0;
        for (;;) {
            u32 hdr = *(u32 *)(P->ram + a);
            u32 n = hdr >> 24;
            for (u32 i = 1; i <= n; i++) gpu_gp0(*(u32 *)(P->ram + ((a + i * 4) & 0x1ffffc)));
            if ((hdr & 0x800000) || ++guard > 200000) break;
            a = hdr & 0x1ffffc;
        }
        return;
    }
    u32 n = (bcr & 0xffff) * ((bcr >> 16) ? (bcr >> 16) : 1);
    if (mode == 0) n = (bcr & 0xffff) ? (bcr & 0xffff) : 0x10000;
    if (chcr & 1) for (u32 i = 0; i < n; i++) gpu_gp0(*(u32 *)(P->ram + ((madr + i * 4) & 0x1ffffc)));
    else for (u32 i = 0; i < n; i++) dma_w32(madr + i * 4, gpu_read());
}

void gpu_draw_offset(int *x, int *y) { *x = off_x; *y = off_y; }   /* décalage du dessin (vitesse.c) */
void gpu_display_rect(int *x, int *y, int *w, int *h, int *is24) {
    if (fz.on) { *x = fz.x; *y = fz.y; *w = fz.w; *h = fz.h; *is24 = fz.is24; return; }   /* fil de rendu : image du lancement */
    static const int hres[4] = { 256, 320, 512, 640 };
    *w = (disp_mode & 0x40) ? 368 : hres[disp_mode & 3];
    int lines = v2 - v1; if (lines <= 0 || lines > 300) lines = 256;
    if (disp_mode & 0x20) lines *= 2;
    *h = lines; *x = disp_x; *y = disp_y; *is24 = (disp_mode >> 4) & 1;
    if (disp_off) *w = 0;
}

void gpu_vblank(void) {}

/* fil de rendu (main.c) : gpu_fige_prendre (fil de l'émulation, au lancement) note l'image affichée, le VBlank et les
 * images enregistrées que le rendu va lire (gardées jusqu'à gpu_fige_rendre) ; gpu_fige (fil de rendu) les lui fait voir */
void gpu_fige_prendre(GpuFige *f) {
    gpu_display_rect(&f->x, &f->y, &f->w, &f->h, &f->is24);
    f->frames = P ? P->frames : 0; f->hproj = gte_hproj; f->rl = r_last; f->rp = r_prev; f->on = 1;
    r_busy = (r_last >= 0 ? 1 << r_last : 0) | (r_prev >= 0 ? 1 << r_prev : 0);
}
void gpu_fige_rendre(void) { r_busy = 0; }
void gpu_fige(const GpuFige *f) { if (f) fz = *f; else fz.on = 0; }
u32 gpu_frames(void) { return fz.on ? fz.frames : P ? P->frames : 0; }
float gpu_hproj(void) { return fz.on ? fz.hproj : gte_hproj; }

/* Affichage sans images enregistrées (sans interpolation, captures --shot) juste après une sauvegarde rapide rechargée :
 * la copie agrandie est refaite depuis la mémoire vidéo d'origine (gpu_state), donc l'image affichée et la suivante (déjà
 * en partie dessinée avant la sauvegarde) sortaient en graphismes d'origine. Pendant l'essai de main.c (etat_chauffe,
 * gpu_garde_essai), au 2e changement d'image (la 1re image du jeu dessinée entièrement après le chargement, donc en HD),
 * la partie affichée de l'image agrandie est copiée (hg_flip) ; au rechargement, l'affichage la montre (gpu_garde)
 * jusqu'au même 2e changement d'image, où le jeu montre cette image-là : elle est tenue, jamais en avance sur la suite.
 * (Prise à la fin de l'essai, elle avait souvent une image de plus : en course, l'essai ne s'arrête qu'à la sortie de la
 * fonction lisible en cours, après un changement d'image de plus ; la suite revenait alors en arrière d'une image.)
 * Comme gpu_rec_garde avec l'interpolation. Affichage seulement : rien du jeu n'est touché. */
static u16 *hg_buf; static int hg_pret, hg_on, hg_essai, hg_x, hg_y, hg_w, hg_h, hg_S; static u32 hg_f0, hg_e0;
static void hg_copie(void) {
    if (!gpu_hvram) return;
    sync_rendu(); gpu_flush();
    if (hv_stale) return;                         /* mode fluide : l'image agrandie n'est pas dessinée (images enregistrées) */
    int x, y, w, h, is24; gpu_display_rect(&x, &y, &w, &h, &is24);
    if (w <= 0 || is24) return;
    if (h > 576) h = 576;
    int S = gpu_scale; size_t st = (size_t)1024 * S;
    if (!hg_buf || hg_S != S) { free(hg_buf); hg_buf = malloc(st * 512 * S * 2); hg_S = hg_buf ? S : 0; if (!hg_buf) return; }
    for (int j = 0; j < h * S; j++) { size_t r = (size_t)((y * S + j) % (512 * S)) * st; memcpy(hg_buf + r, gpu_hvram + r, st * 2); }
    hg_x = x; hg_y = y; hg_w = w; hg_h = h; hg_pret = 1;
}
/* changement d'image affichée (GP1(05), après la mise à jour du coin) : pendant l'essai, le 2e est celui qu'on garde */
static void hg_flip(void) { if (hg_essai && gpu_flips - hg_e0 == 2) { hg_essai = 0; hg_copie(); } }
/* début (1) et fin (0) de l'essai d'une sauvegarde rapide */
void gpu_garde_essai(int on) {
    if (on) { hg_pret = 0; hg_essai = 1; hg_e0 = gpu_flips; } else hg_essai = 0;
}
/* 1 : montrer l'image gardée (*buf, coin *x, *y, même format que gpu_hvram) au lieu de l'image affichée de taille w x h */
int gpu_garde(const u16 **buf, int *x, int *y, int w, int h) {
    if (!hg_on) return 0;
    if (gpu_flips - hg_f0 >= 2 || !gpu_hvram || hg_S != gpu_scale || w != hg_w || (h > 576 ? 576 : h) != hg_h) {
        hg_on = 0; free(hg_buf); hg_buf = 0; hg_S = 0; return 0;
    }
    *buf = hg_buf; *x = hg_x; *y = hg_y; return 1;
}

/* sauvegarde rapide (etat.c) : mémoire vidéo d'origine et registres du GPU. Au chargement, la copie agrandie est refaite
 * à partir de la mémoire vidéo (comme un changement de résolution) et les images enregistrées pour l'interpolation sont
 * oubliées (affichage seulement : le jeu redessine tout à l'image suivante). */
void gpu_state(StIo io, int load) {
    sync_rendu();
    gpu_flush();
    io(vram_buf, sizeof vram_buf); io(&stat_, sizeof stat_);
    if (load) fx_vram_dirty(0, 0, 1024, 512);
    int *iv[] = { &tex_x, &tex_y, &tex_depth, &semi_mode, &dither, &draw_display, &tex_disable, &flip_x, &flip_y, &da_x1, &da_y1,
                  &da_x2, &da_y2, &off_x, &off_y, &set_mask, &check_mask, &disp_x, &disp_y, &h1, &h2, &v1, &v2, &disp_mode,
                  &disp_off, &dma_dir, &irq, &ncmd, &need, &poly_line, &load_active, &load_x, &load_y, &load_w, &load_h, &load_i,
                  &store_active, &store_x, &store_y, &store_w, &store_h, &store_i, &pg_x, &pg_y, &pg_depth, &clut_x, &clut_y };
    for (size_t i = 0; i < sizeof iv / sizeof *iv; i++) io(iv[i], sizeof(int));
    io(&tw_mask_x, 4); io(&tw_mask_y, 4); io(&tw_off_x, 4); io(&tw_off_y, 4); io(cmd, sizeof cmd); io(&read_latch, 4);
    if (!load) return;
    if (ncmd < 0 || ncmd > 16) ncmd = need = 0;
    tex_src = vram_buf;
    if (gpu_hvram) { int s = gpu_scale; gpu_scale = 0; gpu_set_scale(s); }
    hg_on = hg_pret && gpu_hvram && hg_S == gpu_scale; hg_pret = 0; hg_f0 = gpu_flips;   /* image gardée de l'essai (gpu_garde) */
    rec_skip = 0;
    if (gpu_rec_garde && rec_k2 >= 0 && rec_cnt <= 3 && recs[rec_k2].n) {   /* 2e image de l'essai, montrée telle quelle */
        r_last = rec_k2; recs[r_last].shown = P->frames; r_prev = -1; rec_skip = 1;
        r_busy = 0; for (int i = 0; i < 4; i++) if (i != r_last) { r_cur = i; break; }
        recs[r_cur].n = 0; recs[r_cur].ok = 1;
    } else { r_last = r_prev = -1; for (int i = 0; i < 4; i++) recs[i].n = 0; }
    rec_cnt = 0; rec_k2 = -1;
}
