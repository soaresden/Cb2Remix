/* Têtes des riders redessinées (en x2..x4, avec « Textes et logos redessinés »).
 *
 * Les têtes de 16 x 16 texels à 4 bits du Remix (bande BOARDER du choix du rider, ligne S ... F et panneau 3RD / 4TH /
 * 5TH du Boarder Cross, classements) sont des réductions des portraits 64 x 64 du menu (TITLE/MAIN_SEL.FBD, 8 bits) :
 * le patcheur (remix/modular.py icons_op) fait la moyenne de chaque carré de 4 x 4 texels (transparent s'il est
 * couvert à moins de la moitié) puis réduit à 15 couleurs. Lissées par les tuiles HD, elles devenaient des taches
 * d'aquarelle. Ici chaque tête est reconnue en comparant ses texels à la réduction de chaque portrait (en couleur, et
 * en gris pour les riders pas encore disponibles : luminance x 5/8 comme le patcheur) et remplacée par le portrait
 * lui-même : 64 x 64 texels, soit 4 fois plus fin, mêmes couleurs, même dessin. Rien n'est stocké : les portraits sont
 * lus sur le disque du joueur au lancement ; seuls leurs rectangles (paramètres de remix/crew.py) sont ici. Une icône
 * qui ne ressemble à aucun portrait (autre disque, autre élément 16 x 16) garde le chemin habituel. */
#include "visages.h"
#include <stdlib.h>
#include <string.h>

u8 *custom_disc_file(const char *path, u32 *size);    /* custom.c : fichier du disque (sans les secteurs préparés) */

#define NV 10                     /* ordre de la bande BOARDER : YAGGI JIN CINDY IRIN JICCHI NICK KELLY BOSS GRAY SNOWMAN */
#define SEUIL 64                  /* écart moyen accepté (canaux sur 0..248, somme des trois) */
static u16 hd[NV][2][64 * 64];    /* [rider][0 couleur, 1 gris] */
static int sig[NV][2][16 * 16][3], sig_a[NV][16 * 16], nv_ok[NV], ok;

static int lum58(int r, int g, int b) { return ((r * 77 + g * 150 + b * 29) >> 8) * 5 / 8; }   /* gris du patcheur */

void visages_init(void) {
    /* portraits : riders du jeu (tables de func_80063324, remix/crew.py FACE_TPX / FACE_U / FACE_V / FACE_CY ; le
     * patcheur saute leurs 4 premières lignes) et Jicchi / Nick / Kelly du mod crew (FACE_X 832, FACE_Y 320, palettes
     * en 928, 320 + k, 96 couleurs) */
    static const int TPX[7] = { 0x140, 0x140, 0x140, 0x140, 0x140, 0x140, 0x180 }, FU[7] = { 0, 0x40, 0x40, 0, 0x40, 0, 0 },
                     FV[7] = { 0x50, 0x50, 0xA0, 0xA0, 0, 0, 0xB0 }, FCY[7] = { 0x1C8, 0x1C9, 0x1CB, 0x1CA, 0x1CD, 0x1CC, 0x1CE };
    static const int ORD[NV] = { 0, 1, 2, 3, -1, -2, -3, 4, 5, 6 };
    ok = 0; memset(nv_ok, 0, sizeof nv_ok);
    u32 n; u8 *f = custom_disc_file("/TITLE/MAIN_SEL.FBD", &n);
    if (!f || n < 20 || f[0] != 'F' || f[1] != 'B') { free(f); return; }
    #define LE16(p) ((u32)(p)[0] | (u32)(p)[1] << 8)
    u32 ix = LE16(f + 12), iy = LE16(f + 14), iw = LE16(f + 16), ih = LE16(f + 18), img0 = 20 + LE16(f + 8) * LE16(f + 10) * 2;
    #define AT(x, y) (img0 + (((u32)(y) - iy) * iw + ((u32)(x) - ix)) * 2)
    #define DANS(x, y, w) ((u32)(x) >= ix && (u32)(y) >= iy && (u32)(x) + (w) <= ix + iw && (u32)(y) < iy + ih && AT(x, y) + (w) * 2 <= n)
    for (int k = 0; k < NV; k++) {
        int sx, sy, cx, cy, nc, r = ORD[k];
        if (r >= 0) { sx = TPX[r] + FU[r] / 2; sy = 256 + FV[r] + 4; cx = 0x300; cy = FCY[r]; nc = 256; }
        else { sx = 832 + 32 * (-r - 1); sy = 320; cx = 928; cy = 320 + (-r - 1); nc = 96; }
        if (!DANS(cx, cy, (u32)nc)) continue;
        int bon = 1, opaques = 0;
        for (int y = 0; y < 64 && bon; y++) {
            if (!DANS(sx, sy + y, 32u)) { bon = 0; break; }
            for (int x = 0; x < 64; x++) {
                int i = f[AT(sx, sy + y) + x];
                u16 c = i < nc ? (u16)LE16(f + AT(cx + i, cy)) : 0;
                u16 col = 0, gr = 0;
                if (c) {
                    int r5 = c & 31, g5 = (c >> 5) & 31, b5 = (c >> 10) & 31;
                    col = (c & 0x7fff) ? (u16)(c & 0x7fff) : 0x8000;     /* opaque, sans le bit de transparence */
                    gr = (u16)((lum58(r5 << 3, g5 << 3, b5 << 3) >> 3) * 0x421); if (!gr) gr = 0x8000;
                    opaques++;
                }
                hd[k][0][y * 64 + x] = col; hd[k][1][y * 64 + x] = gr;
            }
        }
        if (!bon || opaques < 64 * 64 / 8) continue;   /* pas de portrait là (disque sans le mod crew…) */
        /* réduction 16 x 16, comme le patcheur (avant sa réduction à 15 couleurs) */
        for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
            int s[3] = { 0, 0, 0 }, c = 0;
            for (int yy = 0; yy < 4; yy++) for (int xx = 0; xx < 4; xx++) {
                int i = f[AT(sx, sy + 4 * y + yy) + 4 * x + xx]; u16 v = i < nc ? (u16)LE16(f + AT(cx + i, cy)) : 0;
                if (!v) continue;
                s[0] += (v & 31) << 3; s[1] += ((v >> 5) & 31) << 3; s[2] += ((v >> 10) & 31) << 3; c++;
            }
            int q = y * 16 + x;
            sig_a[k][q] = c * 2 >= 16;
            if (!sig_a[k][q]) continue;
            for (int j = 0; j < 3; j++) sig[k][0][q][j] = s[j] / c;
            int l = lum58(sig[k][0][q][0], sig[k][0][q][1], sig[k][0][q][2]) & ~7;
            sig[k][1][q][0] = sig[k][1][q][1] = sig[k][1][q][2] = l;
        }
        nv_ok[k] = 1; ok = 1;
    }
    free(f);
}

/* écart moyen entre l'icône (couleurs 15 bits, 0 transparent) et la réduction du portrait k (gris ou non) */
static int ecart(const u16 *ic, int k, int g) {
    int d = 0, nb = 0, mis = 0;
    for (int q = 0; q < 256; q++) {
        int a = ic[q] != 0, b = sig_a[k][q];
        if (a != b) { mis++; continue; }
        if (!a) continue;
        u16 c = ic[q];
        d += abs(((c & 31) << 3) - sig[k][g][q][0]) + abs((((c >> 5) & 31) << 3) - sig[k][g][q][1]) + abs((((c >> 10) & 31) << 3) - sig[k][g][q][2]);
        nb++;
    }
    if (!nb) return 1 << 20;
    return d / nb + 100 * mis / 256;
}

typedef struct { u32 key[2], used; u64 raw; short res; } VisE;   /* res : -1 aucune, sinon 2 * rider + gris */
#define VC_N 256
static VisE vc[VC_N];

const u16 *visages_image(const u16 *vram, int px, int py, int cx, int cy, int u0, int v0, u32 pass) {
    if (!ok || u0 < 0 || v0 < 0 || u0 + 16 > 256 || v0 + 16 > 256) return 0;
    #define VT(x, y) vram[((y) & 511) * 1024 + ((x) & 1023)]
    u32 k0 = (u32)px | (u32)py << 10 | (u32)u0 << 20, k1 = (u32)cx | (u32)cy << 10 | (u32)v0 << 20;
    u32 h = (k0 * 2654435761u) ^ (k1 * 2246822519u); h ^= h >> 15; h %= VC_N;
    VisE *e = &vc[h];
    if (e->key[0] == k0 && e->key[1] == k1 && e->used == pass) return e->res < 0 ? 0 : hd[e->res >> 1][e->res & 1];
    u64 raw = 1469598103934665603ull;
    for (int y = 0; y < 16; y++) for (int x = 0; x < 4; x++) raw = (raw ^ VT(px + (u0 >> 2) + x, py + v0 + y)) * 1099511628211ull;
    for (int i = 0; i < 16; i++) raw = (raw ^ VT(cx + i, cy)) * 1099511628211ull;
    if (!(e->key[0] == k0 && e->key[1] == k1 && e->raw == raw && e->used)) {
        u16 ic[256];
        for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
            int uu = u0 + x; u16 w = VT(px + (uu >> 2), py + v0 + y);
            ic[y * 16 + x] = VT(cx + ((w >> ((uu & 3) * 4)) & 15), cy);
        }
        int best = -1, bd = SEUIL;
        for (int k = 0; k < NV; k++) if (nv_ok[k]) for (int g = 0; g < 2; g++) { int d = ecart(ic, k, g); if (d < bd) { bd = d; best = 2 * k + g; } }
        e->key[0] = k0; e->key[1] = k1; e->raw = raw; e->res = (short)best;
    }
    e->used = pass ? pass : 1;
    return e->res < 0 ? 0 : hd[e->res >> 1][e->res & 1];
}

/* portrait 64 x 64 du rider k (ordre de la bande BOARDER), en couleurs 15 bits (0 = transparent) ; 0 s'il manque
 * (Jicchi, Nick, Kelly : seulement sur un disque du Remix avec le mod crew) — GPS du parcours (gps.c) */
const u16 *visages_portrait(int k) { return k >= 0 && k < NV && nv_ok[k] ? hd[k][0] : 0; }
