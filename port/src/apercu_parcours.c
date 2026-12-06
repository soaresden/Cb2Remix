/* Aperçu des parcours (prototype) : la photo du parcours des écrans COURSE (hub) et TOUR COMPETITION / ROUND
 * remplacée, à l'affichage seulement, par une vue du vrai parcours rendue par le portage (x4, neige, éclairage).
 *
 * Rien du jeu n'est stocké : la vue est calculée depuis le disque du joueur, en faisant tourner le jeu jusqu'au
 * parcours puis en déplaçant la caméra (gs_vue_hook, appelé par GsSetRefView2 quand il est posé : jamais en jeu
 * normal). L'interface de la course n'est pas dessinée dans l'image agrandie (gpu_sans_hud).
 *
 * Caméra : à partir de celle du jeu (matrice monde -> écran que GsSetRefView2 vient de calculer) : position C, cap psi.
 *  - vue relative (une seule pose) : à chaque image, C + décalage dans le repère horizontal du cap, cap + lacet, tangage ;
 *  - trajet (deux poses) : C et psi notés à la première image, puis la pose glisse de la première à la seconde. */
#include "psx.h"
#include "recomp.h"
#include "apercu_parcours.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

extern void (*gs_vue_hook)(u32 wsm, u32 pv);

typedef struct { double right, up, fwd, yaw, pitch; } Pose;
static struct { int on, f0, f1, trajet; Pose a, b; int pris; double C0[3], psi0; } vue;

static double lisse(double s) { if (s < 0) s = 0; if (s > 1) s = 1; return s * s * (3 - 2 * s); }

static void vue_hook(u32 wsm, u32 pv) {
    (void)pv;
    int f = (int)P->frames;
    if (f < vue.f0 || f > vue.f1) return;
    double R[3][3], T[3], n[3];
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) R[i][j] = (s16)LH(wsm + 2 * (3 * i + j)) / 4096.0;
        T[i] = (s32)LW(wsm + 20 + 4 * i);
        n[i] = sqrt(R[i][0] * R[i][0] + R[i][1] * R[i][1] + R[i][2] * R[i][2]);
        if (n[i] < 1e-6) return;
    }
    /* C = -R^-1 T (inverse par les cofacteurs) */
    double det = R[0][0] * (R[1][1] * R[2][2] - R[1][2] * R[2][1]) - R[0][1] * (R[1][0] * R[2][2] - R[1][2] * R[2][0]) + R[0][2] * (R[1][0] * R[2][1] - R[1][1] * R[2][0]);
    if (fabs(det) < 1e-9) return;
    double I[3][3];
    I[0][0] = (R[1][1] * R[2][2] - R[1][2] * R[2][1]) / det; I[0][1] = (R[0][2] * R[2][1] - R[0][1] * R[2][2]) / det; I[0][2] = (R[0][1] * R[1][2] - R[0][2] * R[1][1]) / det;
    I[1][0] = (R[1][2] * R[2][0] - R[1][0] * R[2][2]) / det; I[1][1] = (R[0][0] * R[2][2] - R[0][2] * R[2][0]) / det; I[1][2] = (R[0][2] * R[1][0] - R[0][0] * R[1][2]) / det;
    I[2][0] = (R[1][0] * R[2][1] - R[1][1] * R[2][0]) / det; I[2][1] = (R[0][1] * R[2][0] - R[0][0] * R[2][1]) / det; I[2][2] = (R[0][0] * R[1][1] - R[0][1] * R[1][0]) / det;
    double C[3];
    for (int i = 0; i < 3; i++) C[i] = -(I[i][0] * T[0] + I[i][1] * T[1] + I[i][2] * T[2]);
    double psi = atan2(R[2][0] / n[2], R[2][2] / n[2]);
    if (getenv("APC_LOG")) fprintf(stderr, "vue %d pv=%08x super=%08x C=(%.0f %.0f %.0f) cap=%.1f tangage=%.1f\n", f, pv, LW(pv + 28), C[0], C[1], C[2], psi * 180 / M_PI, asin(R[2][1] / n[2]) * 180 / M_PI);
    if (!LW(pv + 28)) {                             /* vue fixe (flèche jaune du guidage, posée devant l'écran) : envoyée
                                                     * derrière la caméra, plus rien n'est dessiné avec elle */
        if (gpu_sans_hud) SW(wsm + 28, (u32)(s32)-1000000);
        return;
    }
    Pose p = vue.a;
    if (vue.trajet) {
        if (!vue.pris) { memcpy(vue.C0, C, sizeof C); vue.psi0 = psi; vue.pris = 1; }
        memcpy(C, vue.C0, sizeof C); psi = vue.psi0;
        double s = lisse(vue.f1 > vue.f0 ? (double)(f - vue.f0) / (vue.f1 - vue.f0) : 0);
        p.right = vue.a.right + (vue.b.right - vue.a.right) * s; p.up = vue.a.up + (vue.b.up - vue.a.up) * s;
        p.fwd = vue.a.fwd + (vue.b.fwd - vue.a.fwd) * s; p.yaw = vue.a.yaw + (vue.b.yaw - vue.a.yaw) * s;
        p.pitch = vue.a.pitch + (vue.b.pitch - vue.a.pitch) * s;
    }
    double rx = cos(psi), rz = -sin(psi), fx = sin(psi), fz = cos(psi);   /* repère horizontal du cap (y vers le bas) */
    double pos[3] = { C[0] + p.right * rx + p.fwd * fx, C[1] - p.up, C[2] + p.right * rz + p.fwd * fz };
    double ps = psi + p.yaw * M_PI / 180, th = p.pitch * M_PI / 180;
    double F[3] = { sin(ps) * cos(th), sin(th), cos(ps) * cos(th) }, Rt[3] = { cos(ps), 0, -sin(ps) };
    double D[3] = { F[1] * Rt[2] - F[2] * Rt[1], F[2] * Rt[0] - F[0] * Rt[2], F[0] * Rt[1] - F[1] * Rt[0] };
    const double *rows[3] = { Rt, D, F };
    for (int i = 0; i < 3; i++) {
        double t = 0;
        for (int j = 0; j < 3; j++) {
            double v = rows[i][j] * n[i];
            int q = (int)lround(v * 4096); if (q > 32767) q = 32767; if (q < -32768) q = -32768;
            SH(wsm + 2 * (3 * i + j), (u16)q);
            t += v * pos[j];
        }
        SW(wsm + 20 + 4 * i, (u32)(s32)lround(-t));
    }
}

/* --vue-parcours F0-F1:droite,haut,avant,lacet,tangage[:droite,haut,avant,lacet,tangage] */
int apercu_parcours_vue(const char *arg) {
    Pose a = { 0 }, b = { 0 }; int f0, f1, k = 0;
    if (sscanf(arg, "%d-%d:%lf,%lf,%lf,%lf,%lf%n", &f0, &f1, &a.right, &a.up, &a.fwd, &a.yaw, &a.pitch, &k) < 7) return 0;
    vue.trajet = arg[k] == ':' && sscanf(arg + k + 1, "%lf,%lf,%lf,%lf,%lf", &b.right, &b.up, &b.fwd, &b.yaw, &b.pitch) == 5;
    vue.on = 1; vue.f0 = f0; vue.f1 = f1; vue.a = a; vue.b = b; vue.pris = 0;
    gs_vue_hook = vue_hook;
    return 1;
}

/* ------------------------------------------------------------------ cache de la vue (fichier à côté de l'exe)
 * « CB2APC1 » + u16 largeur, hauteur + u32 nombre d'images, puis les images en 15 bits (format de la mémoire vidéo).
 * Une image : la vue agrandie (x4) recadrée aux proportions de la photo du jeu (112 x 80 texels) et réduite à 4 points
 * par texel (moyenne des pixels couverts : plus fin qu'un rendu direct), tramée avant le passage en 15 bits. */
enum { APC_W = 112, APC_H = 80, APC_F = 4, OW = APC_W * APC_F, OH = APC_H * APC_F };
int apc_f0, apc_f1;
static FILE *apc_out; static u32 apc_nout;

int apercu_parcours_sortie(const char *arg) {
    int f0, f1, k = 0;
    if (sscanf(arg, "%d-%d:%n", &f0, &f1, &k) < 2 || !k) return 0;
    apc_out = fopen(arg + k, "wb"); if (!apc_out) return 0;
    fwrite("CB2APC1", 1, 8, apc_out);
    u16 wh[2] = { OW, OH }; u32 n = 0; fwrite(wh, 2, 2, apc_out); fwrite(&n, 4, 1, apc_out);
    apc_f0 = f0; apc_f1 = f1; apc_nout = 0;
    return 1;
}
void apercu_parcours_ajoute(const u32 *fb, int w, int h) {
    static const int bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    if (!apc_out || w < OW || h < OH) return;
    clock_t t0 = clock();
    int ch = w * APC_H / APC_W; if (ch > h) ch = h;
    int y0 = (h - ch) * 45 / 100;                  /* un peu plus de ciel que de premier plan */
    static u16 img[OW * OH];
    for (int j = 0; j < OH; j++) for (int i = 0; i < OW; i++) {
        int xa = i * w / OW, xb = (i + 1) * w / OW, ya = y0 + j * ch / OH, yb = y0 + (j + 1) * ch / OH;
        if (xb <= xa) xb = xa + 1; if (yb <= ya) yb = ya + 1;
        u32 r = 0, g = 0, b = 0, n = 0;
        for (int y = ya; y < yb; y++) for (int x = xa; x < xb; x++) { u32 c = fb[(size_t)y * w + x]; r += c >> 16 & 255; g += c >> 8 & 255; b += c & 255; n++; }
        int d = bayer[j & 3][i & 3] / 2;           /* 0..7 : un huitième de marche de 15 bits */
        int R = ((int)(r / n) + d) >> 3, G = ((int)(g / n) + d) >> 3, B = ((int)(b / n) + d) >> 3;
        if (R > 31) R = 31; if (G > 31) G = 31; if (B > 31) B = 31;
        img[j * OW + i] = (u16)(R | G << 5 | B << 10);
    }
    fwrite(img, 2, (size_t)OW * OH, apc_out); apc_nout++;
    if (getenv("APC_LOG")) fprintf(stderr, "aperçu : réduction %.1f ms\n", (clock() - t0) * 1000.0 / CLOCKS_PER_SEC);
}
void apercu_parcours_ferme(void) {
    if (!apc_out) return;
    fseek(apc_out, 12, SEEK_SET); fwrite(&apc_nout, 4, 1, apc_out); fclose(apc_out); apc_out = 0;
    fprintf(stderr, "aperçu du parcours : %u image(s)\n", apc_nout);
}

/* ------------------------------------------------------------------ affichage : la photo du jeu remplacée
 * La photo du parcours est reconnue à l'empreinte de ses couleurs (FNV-1a des texels décodés, comme les recettes de
 * textes) ; aucun pixel du jeu n'est gardé ici, seulement l'empreinte et le nom du parcours. Image composée à chaque
 * image de la vue : le cadre peint (texels verts) et le transparent restent ceux du jeu, la photo devient la vue, et
 * le titre est redessiné (police libre Liberation Sans, OFL, penchée et grossie), de la couleur du jeu, avec un
 * léger halo clair (la vue est plus chargée que la photo). */
typedef struct { u32 sum; const char *nom, *fichier; } ApcParcours;
static const ApcParcours APC_PARCOURS[] = {
    { 0x78887f0bu, "WHITE RESORT", "whiteresort" },   /* photo du disque européen (hub Free Style) */
};
int apc_actif;
static char apc_dir[260];
static struct { int charge, n; u16 *vue; u16 **img; u32 sum; } apc[sizeof APC_PARCOURS / sizeof *APC_PARCOURS];

void apercu_parcours_cache(const char *dir) { snprintf(apc_dir, sizeof apc_dir, "%s", dir); apc_actif = 1; }
int apercu_parcours_taille(int w, int h) { return apc_actif && w == APC_W && h == APC_H; }

static int apc_charge(int k) {
    if (apc[k].charge) return apc[k].n > 0;
    apc[k].charge = 1;
    char path[300]; snprintf(path, sizeof path, "%s/%s.apc", apc_dir, APC_PARCOURS[k].fichier);
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    char m[8]; u16 wh[2]; u32 n = 0;
    if (fread(m, 1, 8, f) != 8 || memcmp(m, "CB2APC1", 8) || fread(wh, 2, 2, f) != 2 || wh[0] != OW || wh[1] != OH || fread(&n, 4, 1, f) != 1 || !n || n > 2000) { fclose(f); return 0; }
    apc[k].vue = malloc((size_t)n * OW * OH * 2); apc[k].img = calloc(n, sizeof *apc[k].img);
    if (!apc[k].vue || !apc[k].img || fread(apc[k].vue, 2, (size_t)n * OW * OH, f) != (size_t)n * OW * OH) { fclose(f); free(apc[k].vue); free(apc[k].img); apc[k].vue = 0; apc[k].img = 0; return 0; }
    fclose(f); apc[k].n = (int)n;
    return 1;
}

#ifdef _WIN32
#include <windows.h>
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
static const unsigned char POLICE_TITRE[] = {   /* port/polices/LiberationSans-Regular.ttf (SIL Open Font License) */
#embed "../polices/LiberationSans-Regular.ttf"
};
#pragma clang diagnostic pop
/* couverture (0..255) du titre, W x H, texte étiré pour remplir la boîte (bx0, by0)-(bx1, by1) en hauteur de capitales */
static unsigned char *apc_titre(const char *txt, int W, int H, int bx0, int by0, int bx1, int by1) {
    static HANDLE mem; if (!mem) { DWORD n = 0; mem = AddFontMemResourceEx((void *)POLICE_TITRE, sizeof POLICE_TITRE, 0, &n); }
    unsigned char *cov = calloc((size_t)W * H, 1); if (!cov) return 0;
    HDC dc = CreateCompatibleDC(0);
    BITMAPINFO bi; memset(&bi, 0, sizeof bi); void *bits = 0;
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, 0, 0);
    if (!bm || !bits) { DeleteDC(dc); free(cov); return 0; }
    SelectObject(dc, bm);
    int capH = by1 - by0, em = capH * 1000 / 688;     /* capitales de Liberation Sans : 0,688 em */
    HFONT ft = CreateFontA(-em, 0, 0, 0, FW_NORMAL, TRUE, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, 0, ANTIALIASED_QUALITY, 0, "Liberation Sans");
    SelectObject(dc, ft);
    SIZE sz; GetTextExtentPoint32A(dc, txt, (int)strlen(txt), &sz);
    TEXTMETRICA tm; GetTextMetricsA(dc, &tm);
    int wid = tm.tmAveCharWidth * (bx1 - bx0) / (sz.cx > 0 ? sz.cx : 1);   /* largeur moyenne : texte à la largeur de la boîte */
    DeleteObject(ft);
    ft = CreateFontA(-em, wid, 0, 0, FW_NORMAL, TRUE, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, 0, ANTIALIASED_QUALITY, 0, "Liberation Sans");
    SelectObject(dc, ft); GetTextMetricsA(dc, &tm); GetTextExtentPoint32A(dc, txt, (int)strlen(txt), &sz);
    memset(bits, 0, (size_t)W * H * 4);
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255));
    int base = by1;                                    /* ligne de base = bas des capitales */
    TextOutA(dc, bx0 + ((bx1 - bx0) - sz.cx) / 2, base - tm.tmAscent, txt, (int)strlen(txt));
    GdiFlush();
    /* graisse : le dessin du jeu est un gras penché étroit ; Liberation Sans (droit, normal) est penché par Windows et
     * grossi ici d'un disque de rayon 1/20 d'em (max des couvertures voisines) */
    int G = em / 20; if (G < 1) G = 1;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        int m = 0;
        for (int j = -G; j <= G; j++) for (int i = -G; i <= G; i++) {
            int yy = y + j, xx = x + i;
            if (yy < 0 || xx < 0 || yy >= H || xx >= W || i * i + j * j > G * G + G) continue;
            int q = ((const u32 *)bits)[(size_t)yy * W + xx] >> 8 & 255; if (q > m) m = q;
        }
        cov[(size_t)y * W + x] = (unsigned char)m;
    }
    DeleteObject(ft); DeleteObject(bm); DeleteDC(dc);
    return cov;
}
#else
static unsigned char *apc_titre(const char *t, int W, int H, int a, int b, int c, int d) { (void)t; (void)W; (void)H; (void)a; (void)b; (void)c; (void)d; return 0; }
#endif

static u16 *apc_compose(int k, const u16 *tex, int fr) {
    static unsigned char *titre[sizeof APC_PARCOURS / sizeof *APC_PARCOURS];
    static u16 apc_encre[sizeof APC_PARCOURS / sizeof *APC_PARCOURS];   /* couleur des lettres : celle du jeu */
    u16 *o = malloc((size_t)OW * OH * 2); if (!o) return 0;
    const u16 *v = apc[k].vue + (size_t)fr * OW * OH;
    if (!titre[k]) {                                   /* boîte du titre : texels sombres et neutres du haut de la photo */
        int x0 = APC_W, y0 = APC_H, x1 = -1, y1 = -1;
        for (int y = 0; y < APC_H / 2; y++) for (int x = 0; x < APC_W; x++) {
            u16 t = tex[y * APC_W + x]; int r = t & 31, g = (t >> 5) & 31, b = (t >> 10) & 31;
            if (t && r < 8 && g < 8 && b < 9) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
        }
        int n = 0, sr = 0, sg = 0, sb = 0;
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            u16 t = tex[y * APC_W + x]; int r = t & 31, g = (t >> 5) & 31, bl = (t >> 10) & 31;
            if (t && r < 8 && g < 8 && bl < 9) { sr += r; sg += g; sb += bl; n++; }
        }
        if (n) apc_encre[k] = (u16)(sr / n | (sg / n) << 5 | (sb / n) << 10);
        if (x1 > x0 && y1 > y0) titre[k] = apc_titre(APC_PARCOURS[k].nom, OW, OH, x0 * APC_F, y0 * APC_F, (x1 + 1) * APC_F, (y1 + 1) * APC_F);
    }
    static unsigned char *halo[sizeof APC_PARCOURS / sizeof *APC_PARCOURS];   /* titre grossi (rayon 3) : calculé une fois */
    if (titre[k] && !halo[k] && (halo[k] = calloc((size_t)OW * OH, 1)))
        for (int y = 0; y < OH; y++) for (int x = 0; x < OW; x++) {
            int h = 0;
            for (int j = -3; j <= 3; j++) for (int i = -3; i <= 3; i++) {
                int yy = y + j, xx = x + i;
                if (yy >= 0 && xx >= 0 && yy < OH && xx < OW && i * i + j * j <= 10) { int q = titre[k][yy * OW + xx]; if (q > h) h = q; }
            }
            halo[k][y * OW + x] = (unsigned char)h;
        }
    const unsigned char *tc = halo[k] ? titre[k] : 0, *hc = halo[k];
    for (int y = 0; y < OH; y++) for (int x = 0; x < OW; x++) {
        u16 t = tex[(y / APC_F) * APC_W + x / APC_F]; int r = t & 31, g = (t >> 5) & 31, b = (t >> 10) & 31;
        u16 c;
        if (!t) c = 0;                                                     /* transparent du jeu */
        else if (g > r + 3 && g > b + 3) c = t;                            /* cadre peint (vert) */
        else c = v[y * OW + x];
        if (c && tc) {                                                     /* titre : halo clair, puis lettres noires */
            int a = tc[y * OW + x], h = hc[y * OW + x];
            int R = c & 31, G = (c >> 5) & 31, B = (c >> 10) & 31, hl = h * 120 / 255, e = apc_encre[k];
            R += (31 - R) * hl / 255; G += (31 - G) * hl / 255; B += (31 - B) * hl / 255;
            R += ((e & 31) - R) * a / 255; G += (((e >> 5) & 31) - G) * a / 255; B += (((e >> 10) & 31) - B) * a / 255;
            c = (u16)(R | G << 5 | B << 10);
        }
        o[y * OW + x] = c ? c : (t ? 0x8000 : 0);
    }
    return o;
}

/* gpu.c (hd_prepass) : texels décodés d'un élément de 112 x 80 ; renvoie l'image à 4 points par texel, ou 0 */
const u16 *apercu_parcours_image(const u16 *tex, int w, int h, int *F) {
    if (!apercu_parcours_taille(w, h)) return 0;
    u32 s = 2166136261u;
    for (int i = 0; i < w * h; i++) s = (s ^ tex[i]) * 16777619u;
    static u32 vu; if (getenv("APC_LOG") && s != vu) { vu = s; fprintf(stderr, "aperçu : élément %dx%d empreinte %08x\n", w, h, s); }
    int k = -1;
    for (int i = 0; i < (int)(sizeof APC_PARCOURS / sizeof *APC_PARCOURS); i++)
        if (APC_PARCOURS[i].sum == s || (getenv("APC_FORCE") && i == 0)) { k = i; break; }
    if (k < 0 || !apc_charge(k)) return 0;
    int n = apc[k].n, per = n > 1 ? 2 * n - 2 : 1, q = (int)((P->frames / 2) % (u32)per), fr = q < n ? q : per - q;   /* aller-retour */
    if (apc[k].sum != s) { for (int i = 0; i < n; i++) { free(apc[k].img[i]); apc[k].img[i] = 0; } apc[k].sum = s; }
    if (!apc[k].img[fr]) {
        clock_t t0 = clock();
        apc[k].img[fr] = apc_compose(k, tex, fr);
        if (getenv("APC_LOG")) fprintf(stderr, "aperçu : image %d composée en %.1f ms\n", fr, (clock() - t0) * 1000.0 / CLOCKS_PER_SEC);
    }
    *F = APC_F;
    return apc[k].img[fr];
}
