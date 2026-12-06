/* Aperçu des parcours : la photo d'un parcours ou d'une épreuve (écrans COURSE du hub, TOUR COMPETITION / ROUND)
 * remplacée, à l'affichage seulement, par une vue du vrai parcours rendue par le portage (x4, neige, éclairage).
 *
 * Rien du jeu n'est stocké dans le dépôt : la vue est calculée depuis le disque du joueur, la première fois qu'une
 * photo s'affiche, par un processus enfant (cb2native.exe --fabrique-apercu, sans fenêtre, priorité basse) qui fait
 * tourner le jeu depuis le BIOS jusqu'à la course (touches et parcours choisis par un petit script, européen ou
 * américain), déplace la caméra et écrit l'image dans apercus\ à côté de l'exe. Pendant ce temps la photo d'origine
 * reste affichée ; le menu n'attend jamais. Le journal (cb2native.log) note chaque fabrication.
 *
 * Caméra : posée au retour de GsSetRefView2 (adresse propre à chaque disque : le processus enfant fait tourner le code
 * du jeu sans les fonctions lisibles, l'adresse du processeur suffit), à partir de celle du jeu : position C, cap psi.
 *  - vue relative (une seule pose) : à chaque image, C + décalage dans le repère horizontal du cap, cap + lacet, tangage ;
 *  - trajet (deux poses, essais --vue-parcours seulement) : C et psi notés à la première image, la pose glisse de a
 *    à b. Le « survol animé » qui s'en servait (menu F1) est abandonné depuis le 6 décembre 2026 (demande du
 *    propriétaire : l'image du parcours seulement) ; ses fichiers xxx_survol.apc sont effacés du cache.
 * L'interface de la course n'est pas dessinée dans l'image agrandie (gpu_sans_hud). */
#include "psx.h"
#include "recomp.h"
#include "apercu_parcours.h"
#include "menu.h"
#include "journal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

typedef struct { double right, up, fwd, yaw, pitch; } Pose;
static struct { int on, f0, f1, trajet, des; Pose a, b; int pris; double C0[3], psi0; } vue;

static double lisse(double s) { if (s < 0) s = 0; if (s > 1) s = 1; return s * s * (3 - 2 * s); }

/* fabrication : vues de course comptées (une par image du jeu) */
static int fab_vues; static u32 fab_flip = ~0u;

static void vue_hook(u32 wsm, u32 pv) {
    int f = (int)P->frames;
    double R[3][3], T[3], n[3];
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) R[i][j] = (s16)LH(wsm + 2 * (3 * i + j)) / 4096.0;
        T[i] = (s32)LW(wsm + 20 + 4 * i);
        n[i] = sqrt(R[i][0] * R[i][0] + R[i][1] * R[i][1] + R[i][2] * R[i][2]);
        if (n[i] < 1e-6) return;
    }
    if (!LW(pv + 28)) {                             /* vue fixe (flèche jaune du guidage, posée devant l'écran) : envoyée
                                                     * derrière la caméra, plus rien n'est dessiné avec elle */
        if (gpu_sans_hud && vue.on && f >= vue.f0 && f <= vue.f1) SW(wsm + 28, (u32)(s32)-1000000);
        return;
    }
    { extern u32 gpu_flips; if (gpu_flips != fab_flip) { fab_flip = gpu_flips; fab_vues++; } }
    if (!vue.on || f < vue.f0 || f > vue.f1 || vue.des) return;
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
    if (getenv("APC_LOG")) fprintf(stderr, "vue %d (%d) C=(%.0f %.0f %.0f) cap=%.1f tangage=%.1f\n", f, fab_vues, C[0], C[1], C[2], psi * 180 / M_PI, asin(R[2][1] / n[2]) * 180 / M_PI);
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

/* Point d'accroche : retour de GsSetRefView2 ou GsSetRefView2L (la course), vu par l'adresse du processeur entre deux
 * blocs de code. La matrice monde -> écran (GsWSMATRIX) vient d'être calculée et copiée dans GsWSMATRIX_ORG : on la
 * change, puis on recopie. Adresses du disque américain : même code, 0xD0 plus bas (vérifié mot à mot), variables
 * 0x340 plus bas (tools/port_usa.py). */
int apc_pc_on;
static u32 pc_fn, pc_fnl, pc_wsm, pc_org, pc_ret, pc_sp, pc_pv; static int pc_wait;
static void apc_adresses(void) {
    if (cb2_version == CB2_USA) { pc_fn = 0x8002F760; pc_fnl = 0x800308B4; pc_wsm = 0x80058EE0; pc_org = 0x80058AE0; }
    else { pc_fn = 0x8002F830; pc_fnl = 0x80030984; pc_wsm = 0x80059220; pc_org = 0x80058E20; }   /* européen (et Remix) */
}
void apercu_parcours_pc(void) {
    Cpu *c = &P->cpu;
    if (c->pc == pc_fn || c->pc == pc_fnl) { pc_ret = c->r[31]; pc_sp = c->r[29]; pc_pv = c->r[4]; pc_wait = 1; }
    else if (pc_wait && c->pc == pc_ret && c->r[29] == pc_sp) {
        pc_wait = 0;
        vue_hook(pc_wsm, pc_pv);
        for (int i = 0; i < 32; i += 4) SW(pc_org + i, LW(pc_wsm + i));
    }
}

/* --vue-parcours F0-F1:droite,haut,avant,lacet,tangage[:droite,haut,avant,lacet,tangage] (essais) */
int apercu_parcours_vue(const char *arg) {
    Pose a = { 0 }, b = { 0 }; int f0, f1, k = 0;
    if (sscanf(arg, "%d-%d:%lf,%lf,%lf,%lf,%lf%n", &f0, &f1, &a.right, &a.up, &a.fwd, &a.yaw, &a.pitch, &k) < 7) return 0;
    vue.trajet = arg[k] == ':' && sscanf(arg + k + 1, "%lf,%lf,%lf,%lf,%lf", &b.right, &b.up, &b.fwd, &b.yaw, &b.pitch) == 5;
    vue.on = 1; vue.f0 = f0; vue.f1 = f1; vue.a = a; vue.b = b; vue.pris = 0;
    { extern int game_on; game_on = 0; }           /* code du jeu (blocs) : l'accroche voit l'adresse de GsSetRefView2 */
    apc_adresses(); apc_pc_on = 1;
    return 1;
}

/* ------------------------------------------------------------------ recettes : vues et photos
 * Une vue par parcours ou épreuve (fichier du cache) : comment y aller depuis le BIOS (mode de l'écran des modes :
 * 1 Free Style, 2 Big Air, 3 Half Pipe, 4 Board Park ; parcours posé à l'écran COURSE), à quelle image de la course
 * (vues de course comptées depuis la première) prendre la vue, et la pose de la caméra. Une photo (empreinte des
 * texels décodés, FNV-1a, comme les recettes de textes) renvoie à une vue et donne son titre : lignes et boîtes (texels
 * de la photo, hauteur des capitales). Aucun pixel du jeu ici. */
typedef struct { const char *fichier; signed char mode, parcours; short t, t_us; Pose a; } ApcVue;
static const ApcVue APC_VUES[] = {
    /* fichier            mode parcours  t (Europe, États-Unis : le rider ne suit pas le même chemin en NTSC)
     *                                         pose (droite, haut, avant, lacet, tangage)
     * Les 15 vues fabriquées et regardées le 6 décembre 2026 (disque Remix v107 européen, une image chacune ; ICE FANG
     * et TITAN'S TOE ajoutées ce jour-là, t américain non vérifié) ; DIVE INTO THE CAVE reste sombre à toute image de
     * la course (grotte : essayé 200, 500, 800, 1000, 1300). */
    { "whiteresort",      1,  0, 1680, 1790, { 0, 300, 350, 40, 4 } },
    { "sunsetdownhill",   1,  1,  900, 1180, { 0, 300, 350, 0, 4  } },
    { "bearintheforest",  1,  2, 1500, 1740, { 0, 200, 150, 10, 8 } },
    { "railroadtrip",     1,  3,  450,  540, { 0, 300, 350, 0, 4  } },
    { "takeiteasy",       1,  4,  750,  920, { 0, 300, 350, 0, 4  } },
    { "pipelinecanyon",   1,  5, 1050, 1300, { 0, 300, 350, 0, 4  } },
    { "freezingpoint",    1,  6,  640,  780, { 0, 300, 350, 0, 4  } },   /* Europe : 600 trop sombre (ciel noir) */
    { "windingriver",     1,  7, 1500, 1500, { 0, 200, 150, 0, 8  } },
    { "snowruins",        1,  8, 1500,  660, { 0, 200, 150, 0, 8  } },
    { "diveintothecave",  1,  9, 1300, 1600, { 0, 150, 300, 0, 6  } },
    { "stadiumkicker",    2, -1,  200,  200, { 0, 300, 350, 0, 4  } },
    { "icefang",          2, 11,  200,  200, { 0, 300, 350, 0, 4  } },   /* 2e et 3e tremplins du Big Air (parcours 11, */
    { "titanstoe",        2, 12,  200,  200, { 0, 300, 350, 0, 4  } },   /* 12 ; 1re épreuve de certaines manches) */
    { "halfpipe",         3, -1,  400,  400, { 0, 300, 350, 0, 4  } },
    { "boardpark",        4, -1, 1100, 1380, { 0, 300, 350, 0, 4  } },
};
enum { APC_NV = sizeof APC_VUES / sizeof *APC_VUES };
typedef struct { u32 sum; signed char vue; const char *ligne[2]; unsigned char boite[2][4]; } ApcPhoto;
static const ApcPhoto APC_PHOTOS[] = {
    /* empreinte    vue  titre (une ou deux lignes)          boîtes (x0, y0, x1, y1 en texels, capitales) */
    { 0x78887f0bu, 0, { "WHITE RESORT" },                  { { 17, 16, 85, 24 } } },
    { 0xe3927648u, 1, { "SUNSET DOWNHILL" },               { { 18, 16, 95, 23 } } },
    { 0x32047d69u, 2, { "BEAR", "IN THE FOREST" },         { { 17, 14, 39, 20 }, { 22, 21, 85, 27 } } },
    { 0xfe7e5986u, 3, { "RAILROAD", "TRIP" },              { { 19, 12, 64, 20 }, { 57, 20, 74, 26 } } },
    { 0xd15595cfu, 4, { "TAKE IT EASY" },                  { { 14, 55, 79, 63 } } },
    { 0xfca3cd4bu, 5, { "PIPELINE CANYON" },               { { 15, 11, 89, 18 } } },
    { 0x874f655du, 6, { "FREEZING POINT" },                { { 20, 56, 97, 63 } } },
    { 0xe5e75fd7u, 7, { "WINDING RIVER" },                 { { 18, 56, 91, 63 } } },
    { 0x55088d68u, 8, { "SNOW RUINS" },                    { { 33, 55, 92, 62 } } },
    { 0x3c6e3d5au, 9, { "DIVE INTO", "THE CAVE" },         { { 12, 57, 62, 65 }, { 40, 67, 84, 74 } } },
    { 0xc88e404du, 10, { "STADIUM", "KICKER" },            { { 30, 12, 66, 19 }, { 58, 20, 87, 27 } } },   /* hub */
    { 0xf320022cu, 10, { "STADIUM", "KICKER" },            { { 30, 12, 66, 19 }, { 58, 20, 87, 27 } } },   /* ROUND */
    { 0x3d7db18bu, 11, { "ICE FANG" },                     { { 17, 14, 60, 21 } } },                       /* écran COURSE du Big Air */
    { 0x87cb6f5eu, 11, { "ICE FANG" },                     { { 17, 14, 60, 21 } } },                       /* ROUND */
    { 0xfbf018efu, 12, { "TITAN'S TOE" },                  { { 22, 58, 78, 66 } } },                       /* écran COURSE du Big Air */
    { 0xf6191a24u, 12, { "TITAN'S TOE" },                  { { 22, 58, 78, 66 } } },                       /* ROUND */
    { 0xde1ae033u, 13, { "HALF PIPE" },                    { { 15, 15, 64, 22 } } },
    { 0x4d536ef0u, 14, { "BOARD PARK" },                   { { 30, 59, 92, 66 } } },
    /* photos ROUND de la 2e épreuve (Boarder Cross) de la Compétition, relevées le 6 décembre 2026 (disque Remix v107
     * européen, manche posée à 0x80057458) : mêmes cadrages que celles du hub. BEAR IN THE FOREST, PIPELINE CANYON et
     * DIVE INTO THE CAVE n'étaient pas reconnues par apc_devine (titre en lettres trop claires), ICE FANG et TITAN'S
     * TOE (1re épreuve) n'avaient pas de vue : photo d'origine gardée pour ces manches. */
    { 0x8c7163efu, 0, { "WHITE RESORT" },                  { { 17, 16, 85, 24 } } },
    { 0x085849d0u, 1, { "SUNSET DOWNHILL" },               { { 18, 16, 95, 23 } } },
    { 0xb25f3fc2u, 2, { "BEAR", "IN THE FOREST" },         { { 17, 14, 39, 20 }, { 22, 21, 85, 27 } } },
    { 0x9d27e7d2u, 3, { "RAILROAD", "TRIP" },              { { 19, 12, 64, 20 }, { 57, 20, 74, 26 } } },
    { 0xf1949e09u, 4, { "TAKE IT EASY" },                  { { 14, 55, 79, 63 } } },
    { 0x6697eb3cu, 5, { "PIPELINE CANYON" },               { { 15, 11, 89, 18 } } },
    { 0x60a6f720u, 6, { "FREEZING POINT" },                { { 20, 56, 97, 63 } } },
    { 0xe5fe6982u, 7, { "WINDING RIVER" },                 { { 18, 56, 91, 63 } } },
    { 0x4acb6e60u, 8, { "SNOW RUINS" },                    { { 33, 55, 92, 62 } } },
    { 0xc3785847u, 9, { "DIVE INTO", "THE CAVE" },         { { 12, 57, 62, 65 }, { 40, 67, 84, 74 } } },
};
enum { APC_NP = sizeof APC_PHOTOS / sizeof *APC_PHOTOS };

/* ------------------------------------------------------------------ cache de la vue (fichier dans apercus\)
 * « CB2APC2 » (style affiche ; « CB2APC1 » : vue brute d'avant, refaite) + u16 largeur, hauteur + u32 nombre d'images, puis les images en 15 bits (format de la mémoire vidéo).
 * Une image : la vue agrandie (x4) recadrée aux proportions de la photo du jeu (112 x 80 texels) et réduite à 4 points
 * par texel (moyenne des pixels couverts : plus fin qu'un rendu direct), tramée avant le passage en 15 bits.
 * Écrit sous un nom provisoire puis renommé : le jeu ne lit jamais un fichier à moitié écrit. */
enum { APC_W = 112, APC_H = 80, APC_F = 4, OW = APC_W * APC_F, OH = APC_H * APC_F };
int apc_f0, apc_f1;
static FILE *apc_out; static u32 apc_nout; static char apc_out_path[600];

static int apc_ouvre(const char *path) {
    snprintf(apc_out_path, sizeof apc_out_path, "%s", path);
    char tmp[620]; snprintf(tmp, sizeof tmp, "%s.tmp", path);
    apc_out = fopen(tmp, "wb"); if (!apc_out) return 0;
    fwrite("CB2APC2", 1, 8, apc_out);
    u16 wh[2] = { OW, OH }; u32 n = 0; fwrite(wh, 2, 2, apc_out); fwrite(&n, 4, 1, apc_out);
    apc_nout = 0;
    return 1;
}
int apercu_parcours_sortie(const char *arg) {       /* essais : --apercu-sortie F0-F1:fichier */
    int f0, f1, k = 0;
    if (sscanf(arg, "%d-%d:%n", &f0, &f1, &k) < 2 || !k || !apc_ouvre(arg + k)) return 0;
    apc_f0 = f0; apc_f1 = f1;
    return 1;
}
/* Style « affiche de station » (choisi par le propriétaire le 6 décembre 2026) : la vue lissée sans toucher aux
 * contours (filtre bilatéral, 3 passes de rayon 3), couleurs un peu plus franches (saturation x 1,35), puis la
 * luminosité ramenée à 6 paliers en gardant la teinte (aplats en bandes, comme une affiche peinte), et un grain fixe
 * léger (le même à chaque image d'une vue de plusieurs images, essais : pas de scintillement). Calculé une fois, à la fabrication ; le titre du
 * parcours est posé ensuite par-dessus, à l'affichage (apc_compose). */
static float lum3(const float *c) { return 0.299f * c[0] + 0.587f * c[1] + 0.114f * c[2]; }
static void apc_affiche(float *im) {
    static float tmp[OW * OH * 3], wr[1024], ws[7][7]; static int init;
    if (!init) {
        init = 1;
        for (int i = 0; i < 1024; i++) wr[i] = expf(-(float)(i * 16) / (2 * 28.f * 28.f));
        for (int j = -3; j <= 3; j++) for (int i = -3; i <= 3; i++) ws[j + 3][i + 3] = expf(-(float)(i * i + j * j) / (2 * 2.f * 2.f));
    }
    for (int pass = 0; pass < 3; pass++) {
        memcpy(tmp, im, sizeof tmp);
        for (int y = 0; y < OH; y++) for (int x = 0; x < OW; x++) {
            const float *c = &tmp[(y * OW + x) * 3]; float a[3] = { 0, 0, 0 }, wt = 0;
            for (int j = -3; j <= 3; j++) {
                int yy = y + j < 0 ? 0 : y + j >= OH ? OH - 1 : y + j;
                for (int i = -3; i <= 3; i++) {
                    int xx = x + i < 0 ? 0 : x + i >= OW ? OW - 1 : x + i;
                    const float *q = &tmp[(yy * OW + xx) * 3];
                    float dr = q[0] - c[0], dg = q[1] - c[1], db = q[2] - c[2];
                    int d = (int)(dr * dr + dg * dg + db * db) >> 4;
                    if (d >= 1024) continue;
                    float k = ws[j + 3][i + 3] * wr[d];
                    a[0] += q[0] * k; a[1] += q[1] * k; a[2] += q[2] * k; wt += k;
                }
            }
            float *o = &im[(y * OW + x) * 3]; o[0] = a[0] / wt; o[1] = a[1] / wt; o[2] = a[2] / wt;
        }
    }
    for (int y = 0; y < OH; y++) for (int x = 0; x < OW; x++) {
        float *c = &im[(y * OW + x) * 3], g = lum3(c);
        for (int k = 0; k < 3; k++) { c[k] = g + (c[k] - g) * 1.35f; if (c[k] < 0) c[k] = 0; if (c[k] > 255) c[k] = 255; }
        float L = lum3(c) + 1e-3f, q = (floorf(L / 255.f * 6) + 0.5f) / 6 * 255.f;
        u32 hs = (u32)(x * 73856093u ^ y * 19349663u); hs ^= hs >> 13; hs *= 0x5bd1e995u; hs ^= hs >> 15;
        float gr = (float)(hs & 255) / 255.f * 10.f - 5.f;
        for (int k = 0; k < 3; k++) { c[k] = c[k] / L * q + gr; if (c[k] < 0) c[k] = 0; if (c[k] > 255) c[k] = 255; }
    }
}
void apercu_parcours_ajoute(const u32 *fb, int w, int h) {
    static const int bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    if (!apc_out || w < OW || h < OH) return;
    int ch = w * APC_H / APC_W; if (ch > h) ch = h;
    int y0 = (h - ch) * 45 / 100;                  /* un peu plus de ciel que de premier plan */
    static u16 img[OW * OH]; static float fl[OW * OH * 3];
    for (int j = 0; j < OH; j++) for (int i = 0; i < OW; i++) {
        int xa = i * w / OW, xb = (i + 1) * w / OW, ya = y0 + j * ch / OH, yb = y0 + (j + 1) * ch / OH;
        if (xb <= xa) xb = xa + 1; if (yb <= ya) yb = ya + 1;
        u32 r = 0, g = 0, b = 0, n = 0;
        for (int y = ya; y < yb; y++) for (int x = xa; x < xb; x++) { u32 c = fb[(size_t)y * w + x]; r += c >> 16 & 255; g += c >> 8 & 255; b += c & 255; n++; }
        float *o = &fl[(j * OW + i) * 3]; o[0] = (float)r / n; o[1] = (float)g / n; o[2] = (float)b / n;
    }
    apc_affiche(fl);
    for (int j = 0; j < OH; j++) for (int i = 0; i < OW; i++) {
        const float *c = &fl[(j * OW + i) * 3];
        int d = bayer[j & 3][i & 3] / 2;           /* 0..7 : un huitième de marche de 15 bits */
        int R = ((int)c[0] + d) >> 3, G = ((int)c[1] + d) >> 3, B = ((int)c[2] + d) >> 3;
        if (R > 31) R = 31; if (G > 31) G = 31; if (B > 31) B = 31;
        img[j * OW + i] = (u16)(R | G << 5 | B << 10);
    }
    fwrite(img, 2, (size_t)OW * OH, apc_out); apc_nout++;
}
int apercu_parcours_ferme(void) {
    if (!apc_out) return 0;
    fseek(apc_out, 12, SEEK_SET); fwrite(&apc_nout, 4, 1, apc_out);
    int ok = !ferror(apc_out); fclose(apc_out); apc_out = 0;
    char tmp[620]; snprintf(tmp, sizeof tmp, "%s.tmp", apc_out_path);
#ifdef _WIN32
    ok = ok && apc_nout && MoveFileExA(tmp, apc_out_path, MOVEFILE_REPLACE_EXISTING);
#else
    ok = ok && apc_nout && !rename(tmp, apc_out_path);
#endif
    if (!ok) remove(tmp);
    fprintf(stderr, "aperçu du parcours : %u image(s) %s %s\n", apc_nout, ok ? "écrites dans" : "perdues pour", apc_out_path);
    return ok;
}

/* ------------------------------------------------------------------ fabrication (processus enfant)
 * cb2native.exe --fabrique-apercu fichier --apercu-cache dossier disque : depuis le BIOS, touches du script
 * (européen ou américain : écrans plus lents en NTSC), parcours posé à l'écran COURSE, puis course. En x1 jusqu'à
 * quelques images de la vue (rapide), puis x4 avec neige, éclairage, arbres et fonds réalistes : une image. */
static struct { int on, v, etat, pas; char dir[400]; Pose a; int t; } fab;
typedef struct { short start1, start2, down0, poke, hub; } ApcScript;
static const ApcScript SCRIPT_EU = { 2200, 2400, 2550, 3420, 3600 }, SCRIPT_US = { 2200, 2500, 2650, 3900, 4000 };

int apercu_fab_debut(const char *arg, int *frames) {
    char nom[64]; snprintf(nom, sizeof nom, "%s", arg);
    char *c = strchr(nom, ':'); if (c) *c = 0;          /* « :survol » d'avant : ignoré (image seule) */
    fab.v = -1;
    for (int i = 0; i < APC_NV; i++) if (!strcmp(APC_VUES[i].fichier, nom)) fab.v = i;
    if (fab.v < 0) { fprintf(stderr, "--fabrique-apercu : vue inconnue %s\n", nom); return 0; }
    if (cb2_version == CB2_AUTRE) { fprintf(stderr, "--fabrique-apercu : disque inconnu\n"); return 0; }
    fab.a = APC_VUES[fab.v].a; fab.t = cb2_version == CB2_USA ? APC_VUES[fab.v].t_us : APC_VUES[fab.v].t;
    {   /* essais : APC_VUE="t:droite,haut,avant,lacet,tangage" remplace la vue ; APC_PAS=n : une image toutes les n vues */
        const char *e = getenv("APC_VUE"); Pose p; int t;
        if (e && sscanf(e, "%d:%lf,%lf,%lf,%lf,%lf", &t, &p.right, &p.up, &p.fwd, &p.yaw, &p.pitch) == 6) { fab.t = t; fab.a = p; }
        e = getenv("APC_PAS"); fab.pas = e ? atoi(e) : 0;
    }
    { extern int game_on; game_on = 0; }
    apc_adresses(); apc_pc_on = 1;
    vue.on = 1; vue.f0 = 0; vue.f1 = 1 << 30; vue.a = fab.a; vue.trajet = 0; vue.des = 1;
    fab.on = 1; fab.etat = 0;
    *frames = 30000;                                    /* au plus (échec sinon) */
    return 1;
}
const char *apercu_fab_dir(void) { return fab.dir; }
void apercu_fab_dossier(const char *dir) { snprintf(fab.dir, sizeof fab.dir, "%s", dir); }

u16 apercu_fab_pad(int f) {
    enum { START = 0x0008, UP = 0x0010, DOWN = 0x0040, CROSS = 0x4000 };
    if (!fab.on) return 0;
    const ApcScript *s = cb2_version == CB2_USA ? &SCRIPT_US : &SCRIPT_EU;
    int m = APC_VUES[fab.v].mode, in = 0;
    #define T(x) (f >= (x) && f < (x) + 6)
    if (T(s->start1) || T(s->start2)) return START;
    for (int i = 0; i < m; i++) if (T(s->down0 + 50 * i)) return DOWN;
    if (T(s->down0 + 200) || (m != 4 && T(s->down0 + 400))) return CROSS;
    if (T(s->hub) || T(s->hub + 100)) return DOWN;
    if (T(s->hub + 200)) return CROSS;
    #undef T
    (void)in;
    return 0;
}

/* une fois par VBlank ; renvoie 1 : passer en x4 maintenant, 2 : fini, 3 : image d'essai à garder, -1 : échec */
int apercu_fab_vblank(int f, int en_course) {
    if (!fab.on) return 0;
    const ApcScript *s = cb2_version == CB2_USA ? &SCRIPT_US : &SCRIPT_EU;
    const ApcVue *v = &APC_VUES[fab.v];
    if (f == s->poke && v->parcours >= 0) SH(cb2_version == CB2_USA ? 0x800570DCu : 0x8005741Cu, (u16)v->parcours);
    switch (fab.etat) {
    case 0:                                             /* vers la course */
        if (!en_course) fab_vues = 0;
        else if (fab_vues > 0) { fab.etat = 1; fprintf(stderr, "aperçu : course à l'image %d\n", f); }
        if (fab.etat == 0 && f > s->hub + 3000) { fprintf(stderr, "aperçu : pas de course à l'image %d\n", f); return -1; }
        return 0;
    case 1:                                             /* course : la vue arrive */
        if (fab.pas > 0) {                              /* essais : image toutes les « pas » vues, caméra posée */
            static int vu; vue.des = 0;
            if (fab_vues % fab.pas == 0 && fab_vues != vu) { vu = fab_vues; if (fab_vues >= fab.t) return 2; return 3; }
            return 0;
        }
        if (fab_vues >= fab.t - 12) {
            vue.des = 0; fab.etat = 2;
            return 1;
        }
        if (f > s->hub + 30000) return -1;
        return 0;
    case 2:
        if (fab_vues < fab.t) return 0;
        {
            char p[600]; snprintf(p, sizeof p, "%s/%s.apc", fab.dir, v->fichier);
            if (!apc_ouvre(p)) { fprintf(stderr, "aperçu : %s impossible à écrire\n", p); return -1; }
        }
        apc_f0 = apc_f1 = f; fab.etat = 4;              /* une image : la vue de cette image du jeu */
        return 0;
    case 4:
        if (f < apc_f1) return 0;
        return 2;                                       /* main.c ferme le fichier à apc_f1 */
    }
    return 0;
}
void apercu_fab_png(char *buf, int n) { snprintf(buf, (size_t)n, "%s/%s_%04d.png", fab.dir, APC_VUES[fab.v].fichier, fab_vues); }

/* ------------------------------------------------------------------ affichage : la photo du jeu remplacée
 * Image composée à chaque image de la vue : le cadre peint (texels verts) et le transparent restent ceux du jeu, la
 * photo devient la vue, et le titre est redessiné (police libre Liberation Sans, OFL, penchée et grossie), de la
 * couleur du jeu (moyenne des texels sombres de la boîte), avec un léger halo clair (la vue est plus chargée que la
 * photo). */
int apc_actif, apc_mode = 1;                    /* 1 : image du parcours, 0 : photo d'origine (2, survol animé : abandonné) */
static char apc_dir[400];
static struct { int charge, n, echec; u16 *vue; u16 **img; u32 sum; } apc[APC_NV];
static volatile int apc_veut = -1;              /* vue d'une photo affichée sans sa vue (fil de rendu) : fabriquée d'abord */

static void apc_oublie(int k) {
    for (int i = 0; i < apc[k].n; i++) free(apc[k].img[i]);
    free(apc[k].img); free(apc[k].vue);
    memset(&apc[k], 0, sizeof apc[k]);
}
void apercu_parcours_cache(const char *dir) { snprintf(apc_dir, sizeof apc_dir, "%s", dir); apc_actif = apc_mode != 0; }
void apercu_parcours_mode(int m) {
    if (m) m = 1;                               /* 2 (survol animé) : l'image du parcours */
    if (m == apc_mode) return;
    apc_mode = m; apc_actif = apc_dir[0] && m != 0;
    for (int k = 0; k < APC_NV; k++) { int e = apc[k].echec; apc_oublie(k); apc[k].echec = e; }
}
int apercu_parcours_taille(int w, int h) { return apc_actif && w == APC_W && h == APC_H; }

static int apc_charge(int k) {
    if (apc[k].charge) return apc[k].n > 0;
    char path[600]; snprintf(path, sizeof path, "%s/%s.apc", apc_dir, APC_VUES[k].fichier);
    FILE *f = fopen(path, "rb"); if (!f) return 0;      /* pas encore là : on réessaiera (fabrication en cours) */
    apc[k].charge = 1;
    char m[8] = { 0 }; u16 wh[2]; u32 n = 0;
    if (fread(m, 1, 8, f) != 8 || memcmp(m, "CB2APC2", 8) || fread(wh, 2, 2, f) != 2 || wh[0] != OW || wh[1] != OH || fread(&n, 4, 1, f) != 1 || !n || n > 2000) {
        fclose(f);
        if (!memcmp(m, "CB2APC1", 8)) { remove(path); apc[k].charge = 0; journal("aperçu des parcours : %s d'avant le style affiche, refait", path); }   /* vue sans le style : refaite */
        return 0;
    }
    n = 1;                                              /* image fixe : la première (plus de survol animé) */
    apc[k].vue = malloc((size_t)n * OW * OH * 2); apc[k].img = calloc(n, sizeof *apc[k].img);
    if (!apc[k].vue || !apc[k].img || fread(apc[k].vue, 2, (size_t)n * OW * OH, f) != (size_t)n * OW * OH) { fclose(f); free(apc[k].vue); free(apc[k].img); apc[k].vue = 0; apc[k].img = 0; return 0; }
    fclose(f); apc[k].n = (int)n;
    return 1;
}

/* fabrication en arrière-plan : processus enfants (jusqu'à 3 à la fois selon le processeur), suivis par le fil
 * principal seulement (apercu_parcours_tick) ; le fil de rendu ne fait que demander une vue (apc_veut) */
static char apc_disque[700], apc_bios[800];
static int apc_suite, apc_nsurvol;
void apercu_parcours_init(const char *exe_dir, const char *disque, const char *bios) {
    snprintf(apc_disque, sizeof apc_disque, "%s", disque); snprintf(apc_bios, sizeof apc_bios, "%s", bios);
    char d[400]; snprintf(d, sizeof d, "%sapercus", exe_dir);
    if (!apc_dir[0]) apercu_parcours_cache(d);
    apercu_parcours_mode(cfg.apercu == 2 ? 0 : 1);   /* réglage du .ini dès le lancement (main.c le suit ensuite) */
    /* survols d'avant (32 Mo chacun) : plus lus, effacés (noté au journal au premier tick : il n'est pas encore ouvert) */
    for (int k = 0; k < APC_NV; k++) { char p[600]; snprintf(p, sizeof p, "%s/%s_survol.apc", apc_dir, APC_VUES[k].fichier); if (!remove(p)) apc_nsurvol++; }
    apc_suite = 1;                                    /* toutes les vues dès le lancement, sans attendre une photo */
}
#ifdef _WIN32
enum { APC_NPROC = 3 };
static HANDLE apc_proc[APC_NPROC]; static int apc_proc_k[APC_NPROC]; static DWORD apc_proc_t0[APC_NPROC];
static int apc_nproc(void) {                          /* processus en même temps : 1 (moins de 8 fils), 2, 3 (12 et plus) */
    SYSTEM_INFO si; GetSystemInfo(&si);
    return si.dwNumberOfProcessors >= 12 ? 3 : si.dwNumberOfProcessors >= 8 ? 2 : 1;
}
static int apc_en_cours(int k) { for (int i = 0; i < APC_NPROC; i++) if (apc_proc[i] && apc_proc_k[i] == k) return 1; return 0; }
static int apc_occupes(void) { int n = 0; for (int i = 0; i < APC_NPROC; i++) n += apc_proc[i] != 0; return n; }
static void apc_suivi(void) {
    for (int i = 0; i < APC_NPROC; i++) {
        if (!apc_proc[i] || WaitForSingleObject(apc_proc[i], 0) != WAIT_OBJECT_0) continue;
        DWORD code = 1; GetExitCodeProcess(apc_proc[i], &code); CloseHandle(apc_proc[i]); apc_proc[i] = 0;
        int k = apc_proc_k[i]; double s = (GetTickCount() - apc_proc_t0[i]) / 1000.0;
        if (code == 0) journal("aperçu des parcours : %s fabriqué en %.0f s", APC_VUES[k].fichier, s);
        else { journal("aperçu des parcours : échec de la fabrication de %s (code %lu, %.0f s) ; photo d'origine gardée", APC_VUES[k].fichier, (unsigned long)code, s); apc[k].echec = 1; }
    }
}
static void apc_lance(int k) {
    if (apc[k].echec || !apc_disque[0] || apc_en_cours(k)) return;
    int i = 0; while (i < APC_NPROC && apc_proc[i]) i++;
    if (i >= APC_NPROC) return;
    char exe[MAX_PATH]; if (!GetModuleFileNameA(0, exe, sizeof exe)) return;
    CreateDirectoryA(apc_dir, 0);
    char cmd[2600];
    snprintf(cmd, sizeof cmd, "\"%s\" --bios \"%s\" --fabrique-apercu %s --apercu-cache \"%s\" \"%s\"", exe, apc_bios,
             APC_VUES[k].fichier, apc_dir, apc_disque);
    STARTUPINFOA si; PROCESS_INFORMATION pi; memset(&si, 0, sizeof si); si.cb = sizeof si; memset(&pi, 0, sizeof pi);
    if (!CreateProcessA(0, cmd, 0, 0, FALSE, CREATE_NO_WINDOW | IDLE_PRIORITY_CLASS, 0, 0, &si, &pi)) {   /* au ralenti : le jeu d'abord */
        journal("aperçu des parcours : processus de fabrication impossible à lancer (erreur %lu)", (unsigned long)GetLastError());
        apc[k].echec = 1; return;
    }
    CloseHandle(pi.hThread);
    apc_proc[i] = pi.hProcess; apc_proc_k[i] = k; apc_proc_t0[i] = GetTickCount();
    journal("aperçu des parcours : fabrication de %s (processus %lu, %s)", APC_VUES[k].fichier, (unsigned long)pi.dwProcessId, apc_dir);
}
static int apc_pret(int k) {                          /* vue au bon format dans le cache (sinon : ancienne, effacée) */
    char path[600]; snprintf(path, sizeof path, "%s/%s.apc", apc_dir, APC_VUES[k].fichier);
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    char m[8] = { 0 }; size_t r = fread(m, 1, 8, f); fclose(f);
    if (r == 8 && !memcmp(m, "CB2APC2", 8)) return 1;
    remove(path); return 0;                           /* ancien format : refaite */
}
/* Toutes les vues : dès le lancement (et dès qu'une photo sans sa vue s'affiche), les vues qui manquent sont fabriquées
 * en fond, plusieurs à la fois, jamais lancées pendant une course (le jeu d'abord) ; la vue de la photo affichée passe
 * devant. Avant (une à la fois, après la première photo vue), une partie des parcours gardait la photo d'origine
 * pendant de longues minutes (journal du propriétaire, 6 décembre 2026 : DIVE INTO THE CAVE, STADIUM KICKER,
 * HALF PIPE et BOARD PARK pas encore faits après 9 minutes). */
void apercu_parcours_tick(int en_course) {
    static unsigned t;
    if (++t % 50) return;
    if (apc_nsurvol) { journal("aperçu des parcours : %d survol(s) animé(s) d'avant effacé(s) (l'image du parcours seule reste)", apc_nsurvol); apc_nsurvol = 0; }
    apc_suivi();
    int veut = apc_veut;
    if (veut >= 0) { apc_veut = -1; apc_suite = 1; }
    if (!apc_suite || !apc_actif || en_course) return;
    int max = apc_nproc();
    if (veut >= 0 && veut < APC_NV && apc_occupes() < max && !apc_pret(veut)) apc_lance(veut);
    int reste = 0;
    for (int k = 0; k < APC_NV; k++) {
        if (apc[k].echec || apc_pret(k)) continue;
        reste = 1;
        if (!apc_en_cours(k) && apc_occupes() < max) apc_lance(k);
    }
    if (!reste && !apc_occupes()) { apc_suite = 0; journal("aperçu des parcours : toutes les vues sont prêtes"); }
}
#else
void apercu_parcours_tick(int en_course) { (void)en_course; }
#endif

#ifdef _WIN32
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
static const unsigned char POLICE_TITRE[] = {   /* port/polices/LiberationSans-Regular.ttf (SIL Open Font License) */
#embed "../polices/LiberationSans-Regular.ttf"
};
#pragma clang diagnostic pop
/* couverture (0..255) d'une ligne de titre, ajoutée (max) à cov (W x H) : texte étiré pour remplir la boîte
 * (bx0, by0)-(bx1, by1) en hauteur de capitales */
static void apc_titre(unsigned char *cov, const char *txt, int W, int H, int bx0, int by0, int bx1, int by1) {
    static HANDLE mem; if (!mem) { DWORD n = 0; mem = AddFontMemResourceEx((void *)POLICE_TITRE, sizeof POLICE_TITRE, 0, &n); }
    HDC dc = CreateCompatibleDC(0);
    BITMAPINFO bi; memset(&bi, 0, sizeof bi); void *bits = 0;
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, 0, 0);
    if (!bm || !bits) { DeleteDC(dc); return; }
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
    TextOutA(dc, bx0 + ((bx1 - bx0) - sz.cx) / 2, by1 - tm.tmAscent, txt, (int)strlen(txt));   /* ligne de base = bas des capitales */
    GdiFlush();
    /* graisse : le dessin du jeu est un gras penché étroit ; Liberation Sans (droit, normal) est penché par Windows et
     * grossi ici d'un disque de rayon 1/40 d'em (max des couvertures voisines) */
    int G = em / 40; if (G < 1) G = 1;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        int m = 0;
        for (int j = -G; j <= G; j++) for (int i = -G; i <= G; i++) {
            int yy = y + j, xx = x + i;
            if (yy < 0 || xx < 0 || yy >= H || xx >= W || i * i + j * j > G * G + G) continue;
            int q = ((const u32 *)bits)[(size_t)yy * W + xx] >> 8 & 255; if (q > m) m = q;
        }
        if (m > cov[(size_t)y * W + x]) cov[(size_t)y * W + x] = (unsigned char)m;
    }
    DeleteObject(ft); DeleteObject(bm); DeleteDC(dc);
}
#else
static void apc_titre(unsigned char *c, const char *t, int W, int H, int a, int b, int d, int e) { (void)c; (void)t; (void)W; (void)H; (void)a; (void)b; (void)d; (void)e; }
#endif

/* titre d'une photo : couverture des lettres, halo, couleur (calculés une fois) */
/* photo inconnue (écran ROUND de la Compétition : photo entière, sans cadre, titre ailleurs) : parcours lu dans le jeu
 * (0x8005741C : 0..9 descentes, 10..12 tremplins du Big Air ; 14 Half Pipe et 15 Board Park n'y passent pas), titre cherché dans les texels (bandes de texels sombres et neutres, autant
 * que de lignes au titre du hub) ; sinon la photo d'origine reste */
/* Seules les photos reconnues sont gardées (64 places, la plus ancienne remplacée ensuite). Avant le 6 décembre 2026,
 * chaque élément de 112 x 80 non reconnu prenait aussi une des 16 places, pour toujours : les images de transition
 * des écrans (une trentaine dans le journal du propriétaire, en moins de 15 s) les remplissaient, et plus aucune photo
 * ROUND des manches suivantes n'était reconnue (photo d'origine gardée). Un élément non reconnu est réessayé. */
enum { APC_NAUTO = 64 };
static ApcPhoto apc_auto[APC_NAUTO]; static int apc_nauto, apc_rempl;
static const ApcPhoto *photo(int p) { return p < APC_NP ? &APC_PHOTOS[p] : &apc_auto[p - APC_NP]; }
static struct { unsigned char *titre, *halo; u16 encre; } apc_t[APC_NP + APC_NAUTO];
static int apc_devine(const u16 *tex, u32 s) {
    for (int i = 0; i < apc_nauto; i++) if (apc_auto[i].sum == s) return APC_NP + i;
    ApcPhoto t, *a = &t; memset(a, 0, sizeof *a); a->sum = s; a->vue = -1;
    int c = (s16)LH(cb2_version == CB2_USA ? 0x800570DCu : 0x8005741Cu);
    const ApcPhoto *ref = 0;
    for (int i = 0; i < APC_NP && !ref; i++) if (APC_PHOTOS[i].vue == c) ref = &APC_PHOTOS[i];
    if (c < 0 || c > 12 || !ref) return -1;
    int nl = ref->ligne[1] ? 2 : 1, rows[APC_H], nb = 0, b[16][5];
    int hist[96] = { 0 }, tot = 0, med = 0;
    for (int i = 0; i < APC_W * APC_H; i++) if (tex[i]) { hist[(tex[i] & 31) + (tex[i] >> 5 & 31) + (tex[i] >> 10 & 31)]++; tot++; }
    for (int i = 0, c2 = 0; i < 96; i++) { c2 += hist[i]; if (c2 * 2 >= tot) { med = i; break; } }
    /* lettres : plus sombres que 55 % de la médiane, et grises */
    #define SOMBRE(t) ((t) && (((t) & 31) + ((t) >> 5 & 31) + ((t) >> 10 & 31)) * 100 < med * 55 && abs(((t) & 31) - ((t) >> 5 & 31)) <= 3 && abs(((t) >> 5 & 31) - ((t) >> 10 & 31)) <= 4)
    for (int y = 0; y < APC_H; y++) { rows[y] = 0; for (int x = 0; x < APC_W; x++) if (SOMBRE(tex[y * APC_W + x])) rows[y]++; }
    for (int y = 0; y < APC_H && nb < 16;) {
        if (rows[y] < 6) { y++; continue; }
        int y0 = y, tot = 0, x0 = APC_W, x1 = -1;
        while (y < APC_H && rows[y] >= 6) {
            for (int x = 0; x < APC_W; x++) if (SOMBRE(tex[y * APC_W + x])) { if (x < x0) x0 = x; if (x > x1) x1 = x; }
            tot += rows[y]; y++;
        }
        if (y - y0 >= 4 && y - y0 <= 14 && x1 - x0 >= 12) { b[nb][0] = x0; b[nb][1] = y0; b[nb][2] = x1 + 1; b[nb][3] = y; b[nb][4] = tot; nb++; }
    }
    #undef SOMBRE
    if (nb < nl) return -1;
    int pick[2] = { -1, -1 };
    for (int l = 0; l < nl; l++) for (int i = 0; i < nb; i++) if (i != pick[0] && (pick[l] < 0 || b[i][4] > b[pick[l]][4])) pick[l] = i;
    if (nl == 2 && b[pick[0]][1] > b[pick[1]][1]) { int t = pick[0]; pick[0] = pick[1]; pick[1] = t; }
    for (int l = 0; l < nl; l++) { a->ligne[l] = ref->ligne[l]; for (int j = 0; j < 4; j++) a->boite[l][j] = (unsigned char)b[pick[l]][j]; }
    a->vue = (signed char)c;
    int i = apc_nauto < APC_NAUTO ? apc_nauto++ : apc_rempl++ % APC_NAUTO;
    if (apc_t[APC_NP + i].titre) { free(apc_t[APC_NP + i].titre); free(apc_t[APC_NP + i].halo); memset(&apc_t[APC_NP + i], 0, sizeof apc_t[0]); }
    for (int k = 0; k < APC_NV; k++) if (apc[k].sum == apc_auto[i].sum && apc[k].img) { for (int j = 0; j < apc[k].n; j++) { free(apc[k].img[j]); apc[k].img[j] = 0; } apc[k].sum = 0; }   /* composée avec l'ancien titre */
    apc_auto[i] = t;
    journal("aperçu des parcours : photo %08x reconnue par le parcours en cours (%s), titre en (%d, %d)-(%d, %d)", s, APC_VUES[c].fichier, a->boite[0][0], a->boite[0][1], a->boite[0][2], a->boite[0][3]);
    return APC_NP + i;
}
static void apc_titre_prepare(int p, const u16 *tex) {
    const ApcPhoto *ph = photo(p);
    unsigned char *cov = calloc((size_t)OW * OH, 1), *halo = calloc((size_t)OW * OH, 1);
    if (!cov || !halo) { free(cov); free(halo); return; }
    int sr = 0, sg = 0, sb = 0, n = 0;
    for (int l = 0; l < 2 && ph->ligne[l]; l++) {
        const unsigned char *b = ph->boite[l];
        apc_titre(cov, ph->ligne[l], OW, OH, b[0] * APC_F, b[1] * APC_F, b[2] * APC_F, b[3] * APC_F);
        /* encre : texels sombres et neutres de la boîte (sous le seuil entre le plus sombre et la médiane) */
        int hist[96] = { 0 }, tot = 0;
        for (int y = b[1]; y < b[3]; y++) for (int x = b[0]; x < b[2]; x++) { u16 t = tex[y * APC_W + x]; if (t) { hist[(t & 31) + (t >> 5 & 31) + (t >> 10 & 31)]++; tot++; } }
        int lo = 0, med = 0, c = 0;
        for (int i = 0; i < 96; i++) { c += hist[i]; if (!lo && c * 100 >= tot * 3) lo = i; if (c * 2 >= tot) { med = i; break; } }
        int seuil = lo + (med - lo) * 45 / 100;
        for (int y = b[1]; y < b[3]; y++) for (int x = b[0]; x < b[2]; x++) {
            u16 t = tex[y * APC_W + x]; int r = t & 31, g = t >> 5 & 31, bl = t >> 10 & 31;
            if (t && r + g + bl <= seuil && abs(r - g) <= 3 && abs(g - bl) <= 4) { sr += r; sg += g; sb += bl; n++; }
        }
    }
    apc_t[p].encre = n ? (u16)(sr / n | (sg / n) << 5 | (sb / n) << 10) : (u16)(10 | 10 << 5 | 10 << 10);
    for (int y = 0; y < OH; y++) for (int x = 0; x < OW; x++) {      /* halo : titre grossi (rayon 3) */
        int h = 0;
        for (int j = -3; j <= 3; j++) for (int i = -3; i <= 3; i++) {
            int yy = y + j, xx = x + i;
            if (yy >= 0 && xx >= 0 && yy < OH && xx < OW && i * i + j * j <= 10) { int q = cov[yy * OW + xx]; if (q > h) h = q; }
        }
        halo[y * OW + x] = (unsigned char)h;
    }
    apc_t[p].titre = cov; apc_t[p].halo = halo;
}

static u16 *apc_compose(int k, int p, const u16 *tex, int fr) {
    u16 *o = malloc((size_t)OW * OH * 2); if (!o) return 0;
    const u16 *v = apc[k].vue + (size_t)fr * OW * OH;
    if (!apc_t[p].titre) apc_titre_prepare(p, tex);
    const unsigned char *tc = apc_t[p].titre, *hc = apc_t[p].halo; int e = apc_t[p].encre;
    for (int y = 0; y < OH; y++) for (int x = 0; x < OW; x++) {
        u16 t = tex[(y / APC_F) * APC_W + x / APC_F]; int r = t & 31, g = (t >> 5) & 31, b = (t >> 10) & 31;
        u16 c;
        if (!t) { o[y * OW + x] = 0; continue; }                           /* transparent du jeu */
        else if (g > r + 3 && g > b + 3) c = t;                            /* cadre peint (vert) */
        else c = v[y * OW + x];
        if (tc) {                                                          /* titre : halo clair (plus fort sur une vue
                                                                            * sombre : nuit, grotte), puis lettres ; aussi
                                                                            * sur le noir pur de la vue (0 : ciel de nuit,
                                                                            * fond de grotte), sinon les lettres s'y
                                                                            * trouent (fin de FREEZING POINT en Europe) */
            int a = tc[y * OW + x], h = hc[y * OW + x];
            int R = c & 31, G = (c >> 5) & 31, B = (c >> 10) & 31, L = (R + G + B) / 3;
            int hl = h * (L < 20 ? 120 + (20 - L) * 7 : 120) / 255;
            R += (31 - R) * hl / 255; G += (31 - G) * hl / 255; B += (31 - B) * hl / 255;
            R += ((e & 31) - R) * a / 255; G += (((e >> 5) & 31) - G) * a / 255; B += (((e >> 10) & 31) - B) * a / 255;
            c = (u16)(R | G << 5 | B << 10);
        }
        o[y * OW + x] = c ? c : (t ? 0x8000 : 0);
    }
    return o;
}

/* gpu.c (hd_prepass) : texels décodés d'un élément de 112 x 80 ; renvoie l'image à 4 points par texel, ou 0 (photo
 * d'origine : vue pas encore fabriquée, photo inconnue, ou réglage « photo d'origine ») */
const u16 *apercu_parcours_image(const u16 *tex, int w, int h, int *F) {
    if (!apercu_parcours_taille(w, h)) return 0;
    u32 s = 2166136261u;
    for (int i = 0; i < w * h; i++) s = (s ^ tex[i]) * 16777619u;
    int p = -1;
    for (int i = 0; i < APC_NP; i++) if (APC_PHOTOS[i].sum == s) { p = i; break; }
    static u32 vu;
    if (s != vu) {
        vu = s;
        if (getenv("APC_LOG")) fprintf(stderr, "aperçu : élément %dx%d empreinte %08x (image %u, parcours %d, manche %d, épreuve %d)\n", w, h, s, P->frames,
                                     (s16)LH(0x8005741C - (cb2_version == CB2_USA) * 0x340), (s16)LH(0x80057458 - (cb2_version == CB2_USA) * 0x340), (s16)LH(0x8005745C - (cb2_version == CB2_USA) * 0x340));
        static u32 dejavu[64]; static int nd;   /* une ligne du journal par élément inconnu (transitions des écrans) */
        int vu2 = 0; for (int i = 0; i < nd; i++) vu2 |= dejavu[i] == s;
        if (p < 0 && apc_devine(tex, s) < 0 && !vu2) { journal("aperçu des parcours : photo inconnue (empreinte %08x), gardée telle quelle", s); if (nd < 64) dejavu[nd++] = s; }
    }
    if (p < 0) p = apc_devine(tex, s);
    if (p < 0) return 0;
    int k = photo(p)->vue;
    if (!apc_charge(k)) { if (!apc[k].charge) apc_veut = k; return 0; }   /* pas encore faite : demandée en premier (tick) */
    int n = apc[k].n, fr = 0;                           /* image fixe */
    if (apc[k].sum != s) { for (int i = 0; i < n; i++) { free(apc[k].img[i]); apc[k].img[i] = 0; } apc[k].sum = s; }
    if (!apc[k].img[fr]) apc[k].img[fr] = apc_compose(k, p, tex, fr);
    *F = APC_F;
    return apc[k].img[fr];
}
