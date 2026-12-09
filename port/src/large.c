/* Écrans 2D recomposés en 16:9 : écran titre, menus, chargements, résultats.
 *
 * Hors des courses, le jeu dessine de vrais écrans 4:3 ; en 16:9, le portage les montrait avec des bandes noires.
 * Ici l'image affichée est refaite à la largeur de l'écran, à l'affichage seulement : le jeu ne voit rien, et rien
 * du jeu n'est stocké (tout est relu dans la mémoire vidéo du joueur au moment de l'image).
 *  - La dernière image du jeu est reprise sous forme de liste de primitives (gpu.c l'enregistre pour les images
 *    interpolées), avec la mémoire vidéo du moment ; elle est redessinée par le même rasteriseur (textes redessinés et
 *    textures HD compris) dans un tampon à part, plus large, puis convertie pour l'affichage. Une primitive d'origine
 *    ne dessine jamais dans les marges : elle reste coupée à la zone 4:3 (le jeu y dessine parfois des restes
 *    invisibles) ; seules les extensions calculées ici y dessinent.
 *  - Le fond est prolongé sur les côtés :
 *      . un motif répété (mur en carreaux : la même texture posée en grille sur toute la largeur) est répété plus loin,
 *        dans sa grille ;
 *      . un aplat ou un dégradé sans texture qui touche un bord est étendu jusqu'au nouveau bord (ses sommets du bord
 *        sont poussés : sa couleur du bord continue) ;
 *      . ce qui reste (image de paysage, bande de neige, image posée directement en mémoire vidéo) est prolongé par
 *        synthèse de texture par pavés (« image quilting ») : la marge est remplie de pavés copiés tels quels dans la
 *        bande de l'image proche du bord, aux mêmes hauteurs, chacun choisi pour raccorder avec ce qui est déjà posé
 *        (bord réel, pavés voisins), la couture entre deux pavés suivant le chemin de moindre différence. Le grain, le
 *        contraste et les couleurs sont ceux de l'original ; jamais un étirement, un flou ni un miroir.
 *  - Les éléments posés sur le fond (titres, cadres, listes, personnage 3D) sont regroupés par proximité ; un groupe
 *    qui occupe presque toute la largeur (tableau, bandeau) est dessiné avec le fond mais sans entrer dans la
 *    synthèse des marges. Selon large_ecart : les groupes collés à un bord suivent le nouveau bord (1, défaut : un décor
 *    contre le mur reste contre le mur), ou tout s'écarte du centre proportionnellement (2), ou rien ne bouge (0).
 *  - Les vidéos (24 bits) restent en 4:3 ; une image sans primitives (écran de chargement posé en mémoire vidéo) est
 *    seulement prolongée sur les côtés.
 * Coût : une image par changement d'image du jeu (l'image gardée est réutilisée tant que le jeu n'en montre pas une
 * autre) ; rendu sur tous les cœurs (gpu.c), synthèse des marges (par bandes) et conversion aussi. Le fond de base
 * prolongé (carreaux ajoutés, marges synthétisées : la partie chère) est gardé avec l'empreinte de ce qui le produit
 * (primitives du fond de base, mémoire vidéo hors des deux images du jeu) et repris tel quel tant qu'elle ne change
 * pas : dans un menu, seuls les éléments (TV animée, personnage qui tourne, curseur, textes qui clignotent) sont
 * redessinés à chaque image. */
#include "large.h"
#include "gpu_prim.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

int large_on = 1, large_ecart = 1;   /* réglage : écrans 2D recomposés en 16:9 (défaut), sinon bandes noires */

#define SENT 0x7c1f                   /* pixel pas encore dessiné (magenta pur : rarissime dans le jeu, et seulement
                                       * remplacé par la synthèse ou par son voisin) */
#define KB 40                         /* largeur (pixels d'origine) de la bande de l'image, au bord, où sont pris les pavés */
#define QB 16                         /* côté d'un pavé (pixels d'origine) */
#define QR 4                          /* un pavé est pris à au plus QR lignes de la hauteur où il est posé */

static u16 *wb; static int wb_S;                     /* tampon de rendu : (1024 x 512) x S² comme gpu_hvram */
static u16 *wbg; static u64 bg_hash; static int bg_rows, bg_cols;   /* fond de base + marges de l'image précédente, et leur empreinte */
static Prim *wk; static int wk_cap;                  /* copie de travail des primitives (plus les carreaux ajoutés) */
static int *cls, *uf, *grp; static u64 *tk; static u8 *ext; static int meta_cap;
static u32 c15[32768];
static u32 c_flips = ~0u; static int c_key, c_valid; static const u32 *c_fb;   /* image gardée : quelle image du jeu, quels réglages, quel tampon */
static int cost10; static double ph[6];           /* mise au point : temps par phase */

void large_invalidate(void) { c_valid = 0; }
int  large_cost_ms10(void) { return cost10; }

static double now_ms(void) {
#ifdef _WIN32
    static LARGE_INTEGER f; LARGE_INTEGER t; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1000.0 / f.QuadPart;
#else
    return 0;
#endif
}

/* ------------------------------------------------------------------ empreintes */
static u64 fnv(const void *p, size_t n, u64 h) {    /* empreinte d'un bloc d'octets (FNV-1a sur 64 bits, 8 octets à la fois) */
    const u8 *b = p; size_t i = 0;
    for (; i + 8 <= n; i += 8) { u64 x; memcpy(&x, b + i, 8); h = (h ^ x) * 0x100000001b3ull; }
    for (; i < n; i++) h = (h ^ b[i]) * 0x100000001b3ull;
    return h;
}
/* empreinte de ce qui fait l'image d'une primitive (pas les champs posés par le rendu : hd, rep, ciel, identités) */
static u64 prim_hash(const Prim *p, u64 h) {
    if (p->kind == 2) { int f[] = { 2, p->v[0].x, p->v[0].y, p->w, p->h, p->col }; return fnv(f, sizeof f, h); }   /* remplissage : rien d'autre ne compte */
    /* w, h, flipx, flipy, col : seulement pour un rectangle. Un triangle ne les remplit pas (gpu.c : restes de la pile,
     * qui changeaient d'une image du jeu à l'autre selon le tampon de dessin : le fond de base était refait à chaque
     * image, marges comprises, dans les menus dessinés en triangles comme le hub) */
    int r = p->kind == 1;
    int a[] = { p->kind, p->gouraud, p->textured, p->raw, p->semi, p->dth, r ? p->w : 0, r ? p->h : 0, r ? p->flipx : 0, r ? p->flipy : 0, r ? p->col : 0 };
    h = fnv(a, sizeof a, h); h = fnv(&p->st, sizeof p->st, h);
    for (int i = 0; i < (p->kind == 0 ? 3 : 1); i++) { int b[] = { p->v[i].x, p->v[i].y, p->v[i].r, p->v[i].g, p->v[i].b, p->v[i].u, p->v[i].v, p->v[i].fx, p->v[i].fy }; h = fnv(b, sizeof b, h); }
    return h;                                        /* rectangle, remplissage : un seul sommet (les autres ne servent pas) */
}
/* empreinte de la mémoire vidéo là où les primitives données lisent leurs textures (rectangle de texels de chacune,
 * en mots de la mémoire vidéo selon la profondeur) et leurs palettes : le reste (images du jeu, textures des éléments
 * animés, même dans la même page) ne change pas le fond de base. Rectangles dédoublonnés (les carreaux partagent). */
static u64 vram_hash(const u16 *vr, const Prim *l, int n, u64 hs) {
    int rc[256][4], nr = 0;
    for (int i = 0; i < n; i++) {
        const Prim *p = &l[i]; const RState *s = &p->st; if (!p->textured || p->kind > 1) continue;
        int u0, v0, u1, v1;
        if (p->kind == 0) { u0 = u1 = p->v[0].u; v0 = v1 = p->v[0].v; for (int k = 1; k < 3; k++) { if (p->v[k].u < u0) u0 = p->v[k].u; if (p->v[k].u > u1) u1 = p->v[k].u; if (p->v[k].v < v0) v0 = p->v[k].v; if (p->v[k].v > v1) v1 = p->v[k].v; } }
        else { u0 = p->v[0].u; v0 = p->v[0].v; u1 = u0 + (p->flipx ? -1 : 1) * (p->w - 1); v1 = v0 + (p->flipy ? -1 : 1) * (p->h - 1); if (u1 < u0) { int t = u0; u0 = u1; u1 = t; } if (v1 < v0) { int t = v0; v0 = v1; v1 = t; } }
        if (s->twmx || s->twmy) { u0 = 0; u1 = 255; v0 = 0; v1 = 255; }   /* fenêtre de texture : toute la page */
        if (u0 < 0) u0 = 0; if (v0 < 0) v0 = 0; if (u1 > 255) u1 = 255; if (v1 > 255) v1 = 255;
        int sh = s->pg_depth == 0 ? 2 : s->pg_depth == 1 ? 1 : 0;
        int r[2][4] = { { s->pg_x + (u0 >> sh), s->pg_y + v0, s->pg_x + (u1 >> sh), s->pg_y + v1 }, { s->clut_x, s->clut_y, s->clut_x + (s->pg_depth == 0 ? 15 : 255), s->clut_y } };
        for (int k = 0; k < (s->pg_depth < 2 ? 2 : 1); k++) {
            int d = 0; for (int j = 0; j < nr && !d; j++) d = !memcmp(rc[j], r[k], sizeof r[k]);
            if (!d && nr < 256) memcpy(rc[nr++], r[k], sizeof r[k]);
        }
    }
    static int dbg2 = -1, nd; if (dbg2 < 0) dbg2 = getenv("LARGE_DEBUG") && atoi(getenv("LARGE_DEBUG")) >= 2;
    for (int j = 0; j < nr; j++) {
        u64 hj = 0xcbf29ce484222325ull;                /* empreinte propre à ce rectangle (comparable d'une image à l'autre) */
        for (int y = rc[j][1]; y <= rc[j][3]; y++) {
            int x0 = rc[j][0], x1 = rc[j][2]; if (x1 > 1023) x1 = 1023; if (x0 > x1) continue;
            hj = fnv(vr + (size_t)(y & 511) * 1024 + x0, (size_t)(x1 - x0 + 1) * 2, hj);
        }
        hs = fnv(&hj, 8, hs);
        if (dbg2 && nd < 3 * 64) { nd++; fprintf(stderr, "  rect %d : (%d,%d)-(%d,%d) h=%llx\n", j, rc[j][0], rc[j][1], rc[j][2], rc[j][3], (unsigned long long)hj); }
    }
    return hs ^ (u64)nr << 56;
}
static inline u32 hsh(u32 x, u32 y) { u32 h = x * 0x8da6b343u ^ y * 0xd8163841u; h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15; return h; }

/* ------------------------------------------------------------------ synthèse des marges par pavés (image quilting)
 * Tout se passe dans wb, à l'échelle S. Pour choisir les pavés, une image réduite à l'échelle 1 (lo : couleur moyenne
 * du bloc S x S de chaque pixel d'origine) suffit ; la pose et les coutures se font à l'échelle S, pixel par pixel.
 * own : ce qu'est chaque pixel d'origine de l'image large : 0 réel ou déjà posé par le rendu (jamais réécrit),
 * 1 synthétisé (une couture peut le remplacer), 255 vide (SENT). */
static u8 *lo, *lo0, *own; static size_t lo_cap; static int lo_W, lo_H, lo_S, q_M, q_w, q_KB = KB;   /* q_KB : largeur de la bande source ; lo0 : vraies couleurs (lo passe en résidu) */
static inline void rgb8(u16 c, int *o) { o[0] = (c & 31) << 3; o[1] = ((c >> 5) & 31) << 3; o[2] = ((c >> 10) & 31) << 3; }

/* Base lente et résidu. Sur un dégradé ou un reflet (sol des écrans de sélection), répéter des pavés montre des marches
 * de luminosité et les mêmes taches claires. On sépare donc l'image en une base lente (moyenne locale, fenêtre
 * (2 LR + 1)² à l'échelle 1, calculée sur la bande source) et un résidu (le grain) : la synthèse ne travaille que sur le
 * résidu, décalé de 16 pour tenir dans 5 bits ; dans la marge, la base est celle des LR + 1 colonnes au ras du bord
 * (prolongée telle quelle sur toute la largeur), et les pavés posés y ajoutent leur résidu. Les pixels réels sont
 * sauvegardés (bak) et remis tels quels à la fin. */
#define LR 5
static u8 *lbase, *own0; static int *ibase; static u16 *bak; static size_t lbase_cap, ibase_cap, bak_cap;   /* lbase : [côté][y][0..KBw] x 3, dx = KBw pour la marge */
static u8 ryv[2][512];                            /* rayon vertical de la fenêtre par ligne et côté : LR, ou 1 sur les zones striées (sol réfléchissant) */

static void slow_base(int side, int KBw) {
    int M = q_M, w = q_w, W = lo_W, h = lo_H, x0 = side ? M + w - KBw : M, cw = KBw + 1;
    int *I = ibase;                                   /* image intégrale (KBw + 1) x (h + 1) x 4 : sommes r, g, b, nombre */
    memset(I, 0, sizeof(int) * cw * 4);
    for (int y = 0; y < h; y++) {
        int acc[4] = { 0, 0, 0, 0 }; int *row = I + (size_t)(y + 1) * cw * 4; const int *up = I + (size_t)y * cw * 4;
        row[0] = row[1] = row[2] = row[3] = 0;
        for (int dx = 0; dx < KBw; dx++) {
            size_t k = (size_t)y * W + x0 + dx;
            if (own[k] != 255) { acc[0] += lo[k * 3]; acc[1] += lo[k * 3 + 1]; acc[2] += lo[k * 3 + 2]; acc[3]++; }
            for (int c = 0; c < 4; c++) row[(dx + 1) * 4 + c] = up[(dx + 1) * 4 + c] + acc[c];
        }
    }
    for (int y = 0; y < h; y++) {
        int ry = ryv[side][y & 511], ya = y - ry < 0 ? 0 : y - ry, yb = y + ry + 1 > h ? h : y + ry + 1;
        for (int dx = 0; dx <= KBw; dx++) {
            int xa, xb;                               /* colonnes [xa, xb) de la bande */
            if (dx == KBw) { xa = side ? KBw - LR - 1 : 0; xb = side ? KBw : LR + 1; }   /* marge : fenêtre au ras du bord */
            else { xa = dx - LR; xb = dx + LR + 1; }
            if (xa < 0) xa = 0; if (xb > KBw) xb = KBw;
            u8 *o = lbase + (((size_t)side * h + y) * (KB + 1) + dx) * 3;
            const int *A = I + (size_t)yb * cw * 4, *B = I + (size_t)ya * cw * 4;
            int n = A[xb * 4 + 3] - A[xa * 4 + 3] - B[xb * 4 + 3] + B[xa * 4 + 3];
            if (n <= 0) { o[0] = o[1] = o[2] = 0; continue; }
            for (int c = 0; c < 3; c++) o[c] = (u8)((A[xb * 4 + c] - A[xa * 4 + c] - B[xb * 4 + c] + B[xa * 4 + c]) / n);
        }
    }
}

/* dir -1 : bande et marge d'un côté passées en résidu (sauvegarde dans bak) ; +1 : retour (réels depuis bak) */
static void shift_cols(int side, int KBw, int dir) {
    int S = lo_S, st = 1024 * S, M = q_M, w = q_w, Wd = lo_W, h = lo_H;
    int xa = side ? M + w - KBw : 0, xb = side ? Wd : M + KBw;
    size_t bwd = (size_t)(M + KBw) * S;
    for (int y = 0; y < h; y++) for (int x = xa; x < xb; x++) {
        int dx = side ? (x >= M + w ? KBw : x - (M + w - KBw)) : (x < M ? KBw : x - M);
        const u8 *L = lbase + (((size_t)side * h + y) * (KB + 1) + dx) * 3;
        int d0 = dir * ((L[0] >> 3) - 16), d1 = dir * ((L[1] >> 3) - 16), d2 = dir * ((L[2] >> 3) - 16);
        int real = dir > 0 && own0[(size_t)y * Wd + x] == 0;
        for (int j = 0; j < S; j++) {
            u16 *p = wb + (size_t)(y * S + j) * st + (size_t)x * S, *bk = bak + ((size_t)side * h * S + (size_t)y * S + j) * bwd + ((size_t)x - xa) * S;
            for (int i = 0; i < S; i++) {
                u16 c = p[i];
                if (dir < 0) bk[i] = c;
                if (real && (bk[i] & 0x7fff) != SENT) { p[i] = bk[i]; continue; }   /* (un sous-pixel vide d'une cellule réelle a été comblé : base ajoutée) */
                if ((c & 0x7fff) == SENT) continue;
                int r = (c & 31) + d0, g = ((c >> 5) & 31) + d1, b = ((c >> 10) & 31) + d2;
                r = r < 0 ? 0 : r > 31 ? 31 : r; g = g < 0 ? 0 : g > 31 ? 31 : g; b = b < 0 ? 0 : b > 31 ? 31 : b;
                u16 v = (u16)((c & 0x8000) | r | g << 5 | b << 10);
                if ((v & 0x7fff) == SENT) v ^= 0x20;   /* jamais le marqueur de vide */
                p[i] = v;
            }
        }
    }
}

static void lo_cell(int x, int y) {                  /* recalcule lo / own du pixel d'origine (x, y) depuis wb */
    int S = lo_S, st = 1024 * S, r = 0, g = 0, b = 0, n = 0;
    for (int j = 0; j < S; j++) { const u16 *row = wb + (size_t)(y * S + j) * st + (size_t)x * S; for (int i = 0; i < S; i++) { u16 c = row[i] & 0x7fff; if (c == SENT) continue; r += c & 31; g += (c >> 5) & 31; b += (c >> 10) & 31; n++; } }
    u8 *o = lo + ((size_t)y * lo_W + x) * 3; size_t k = (size_t)y * lo_W + x;
    if (!n) { o[0] = o[1] = o[2] = 0; own[k] = 255; return; }
    o[0] = (u8)(r * 8 / n); o[1] = (u8)(g * 8 / n); o[2] = (u8)(b * 8 / n);
    if (own[k] == 255) own[k] = 0;
}

/* lignes trop basses pour des pavés : le pixel du bord répété (rare : filets de quelques lignes) */
static void flat_rows(int side, int ya, int yb) {
    int S = lo_S, st = 1024 * S, M = q_M, w = q_w;
    for (int Y = ya * S; Y < yb * S; Y++) {
        u16 *row = wb + (size_t)Y * st; u16 c = SENT;   /* le premier pixel dessiné de l'image (la colonne du bord peut être à refaire) */
        for (int k = 0; k < 4 * S && (c & 0x7fff) == SENT; k++) c = row[side ? (M + w) * S - 1 - k : M * S + k];
        if ((c & 0x7fff) == SENT) c = 0;
        if (side) { for (int X = (M + w) * S; X < lo_W * S; X++) if ((row[X] & 0x7fff) == SENT) row[X] = c; }
        else for (int X = 0; X < M * S; X++) if ((row[X] & 0x7fff) == SENT) row[X] = c;
    }
    for (int y = ya; y < yb; y++) for (int x = side ? M + w : 0; x < (side ? lo_W : M); x++) { lo_cell(x, y); if (own[(size_t)y * lo_W + x] == 0) own[(size_t)y * lo_W + x] = 1; }
}

/* couture de moindre différence dans un recouvrement : diff[j * nx + i] (j le long du chemin, nx travers) ; seam[j] */
static void seam_cut(const int *diff, int nj, int nx, int *seam, int *E) {
    for (int i = 0; i < nx; i++) E[i] = diff[i];
    for (int j = 1; j < nj; j++) for (int i = 0; i < nx; i++) {
        int m = E[(j - 1) * nx + i];
        if (i > 0 && E[(j - 1) * nx + i - 1] < m) m = E[(j - 1) * nx + i - 1];
        if (i + 1 < nx && E[(j - 1) * nx + i + 1] < m) m = E[(j - 1) * nx + i + 1];
        E[j * nx + i] = diff[j * nx + i] + m;
    }
    int best = 0; for (int i = 1; i < nx; i++) if (E[(nj - 1) * nx + i] < E[(nj - 1) * nx + best]) best = i;
    seam[nj - 1] = best;
    for (int j = nj - 1; j > 0; j--) {
        int i = seam[j], m = i;
        if (i > 0 && E[(j - 1) * nx + i - 1] < E[(j - 1) * nx + m]) m = i - 1;
        if (i + 1 < nx && E[(j - 1) * nx + i + 1] < E[(j - 1) * nx + m]) m = i + 1;
        seam[j - 1] = m;
    }
}

/* un pavé : choix dans la bande source, pose avec coutures. side 0 : marge gauche (le pavé est posé de la droite vers
 * la gauche, son recouvrement connu est à droite) ; 1 : marge droite. (tx0, ty0) coin du pavé posé (pixels d'origine
 * de l'image large, tx0 peut déborder du tampon), bw x bh sa taille, o le recouvrement ; sx0.. la bande source. */
static int quilt_block(int side, int tx0, int ty0, int bw, int bh, int o, int sxa, int sxb, int syl, int syh, int qr, int top_known, int seed, int *tmp, int *used, int nused, const int *twr, int twya, int twyb, int othr, int mthr) {
    int S = lo_S, W = lo_W, st = 1024 * S, M = q_M, w = q_w;
    /* 1. choix : différence quadratique moyenne sur les pixels connus du pavé cible (échelle 1), plus une préférence
     *    pour les pavés proches du bord et de la même hauteur ; au hasard parmi les presque meilleurs (pas de répétition).
     *    Un pavé source doit tenir dans la largeur utile de chacune de ses lignes (twr : colonnes depuis le bord dont la
     *    base reste celle du bord ; un objet collé au bord de l'écran en est exclu) : contrainte dure sur les zones
     *    striées (ryv 1, sol réfléchissant), simple pénalité ailleurs (une bande sombre au ras du bord d'un mur ne doit
     *    pas envoyer chercher les pavés loin de leur hauteur) ; faute de candidat à qr lignes de hauteur, on cherche à
     *    3 qr puis à 9 qr sans cette contrainte */
    int nbest = 0, cap = (sxb - sxa + 1) * (2 * 9 * qr + 1); if (cap < 1 || sxb < sxa) return -1;
    int *cand = tmp; double *cost = (double *)(tmp + cap * 2); double cmin = 1e30; int sya = syl, syb = syh;
    for (int att = 0; att < 3 && nbest == 0; att++) {
    int q = att == 0 ? qr : att == 1 ? 3 * qr : 9 * qr;
    sya = ty0 - q > syl ? ty0 - q : syl; syb = ty0 + q < syh ? ty0 + q : syh; if (syb < sya) syb = sya;
    for (int sy = sya; sy <= syb; sy++) for (int sx = sxa; sx <= sxb; sx += 2) {   /* une colonne sur deux : assez de choix, deux fois moins cher */
        int nsoft = 0;
        if (att < 2 && twr) {
            int dist = side ? M + w - sx : sx + bw - M, ok = 1;   /* (far est un mot réservé de windows.h) */
            for (int j = 0; j < bh && ok; j++) { int y = sy + j; if (y >= twya && y < twyb && twr[y - twya] < dist) { if (ryv[side][y & 511] == 1) ok = 0; else nsoft++; } }
            if (!ok) continue;
        }
        double s2 = 0, pen = 1.5 * (side ? sxb - sx : sx - sxa) + 2.0 * abs(sy - ty0) + 300.0 * nsoft / bh; int n = 0;
        for (int k = 0; k < nused; k++) if (abs(used[k] - sx) < 4) pen += used[k] == sx ? 100 : 50;   /* déjà pris dans la rangée : variété */
        /* typicité : un pavé qui s'écarte de la couleur du bord (base de la marge : objet, reflet isolé) ne se répète pas ;
         * un pavé qui contient un pixel « objet » (bien plus loin de la base lente de sa colonne, ou de la base de la marge,
         * que ne l'est le fond au ras du bord : ™, lettre, morceau de logo) n'est jamais pris */
        { double dv = 0; int nd = 0, KBf = q_KB < q_w ? q_KB : q_w, obj = 0, bx0 = side ? M + w - KBf : M;
          for (int j = 0; j < bh && !obj; j++) {
              const u8 *L = lbase + ((size_t)side * lo_H + (sy + j)) * (KB + 1) * 3, *m = L + KBf * 3; const u8 *p = lo0 + ((size_t)(sy + j) * lo_W + sx) * 3;
              const u8 *ow = own0 + (size_t)(sy + j) * lo_W + sx;
              for (int i = 0; i < bw; i++, p += 3) {
                  int d0 = p[0] - m[0], d1 = p[1] - m[1], d2 = p[2] - m[2]; dv += d0 * d0 + d1 * d1 + d2 * d2; nd++;
                  if (ow[i] == 255) continue;
                  const u8 *b = L + (sx + i - bx0) * 3;
                  if (abs(d0) + abs(d1) + abs(d2) > mthr || abs(p[0] - b[0]) + abs(p[1] - b[1]) + abs(p[2] - b[2]) > othr) { obj = 1; break; }
              } }
          if (obj) continue;
          pen += 0.1 * (nd ? dv / nd : 0); }
        double lim = (cmin * 1.15 + 1 - pen) * bw * bh;
        if (lim < 0) { cand[nbest * 2] = sx; cand[nbest * 2 + 1] = sy; cost[nbest++] = 1e30; continue; }   /* la préférence seule le disqualifie */
        for (int j = 0; j < bh && s2 <= lim; j++) {                    /* abandon dès que la différence dépasse les meilleurs */
            int ty = ty0 + j; if (ty < 0 || ty >= lo_H) continue;
            for (int i = 0; i < bw; i++) {
                int tx = tx0 + i; if (tx < 0 || tx >= W) continue;
                size_t kt = (size_t)ty * W + tx, ks = (size_t)(sy + j) * W + sx + i;
                if (own[kt] == 255 || own[ks] == 255) continue;
                int d0 = lo[kt * 3] - lo[ks * 3], d1 = lo[kt * 3 + 1] - lo[ks * 3 + 1], d2 = lo[kt * 3 + 2] - lo[ks * 3 + 2];
                s2 += d0 * d0 + d1 * d1 + d2 * d2; n++;
            }
        }
        double c = s2 > lim ? 1e30 : (n ? s2 / n : 0) + pen;
        cand[nbest * 2] = sx; cand[nbest * 2 + 1] = sy; cost[nbest] = c; nbest++;
        if (c < cmin) cmin = c;
    }
    }
    if (!nbest) return -1;
    int nok = 0; for (int k = 0; k < nbest; k++) if (cost[k] <= cmin * 1.15 + 1) nok++;
    int pick = (int)(hsh((u32)seed, (u32)(tx0 * 977 + ty0)) % (u32)nok), sx = 0, sy = 0;
    for (int k = 0; k < nbest; k++) if (cost[k] <= cmin * 1.15 + 1 && pick-- == 0) { sx = cand[k * 2]; sy = cand[k * 2 + 1]; break; }
    /* 2. coutures (échelle S) : à travers le recouvrement latéral (colonnes connues du côté de l'image) et le
     *    recouvrement du haut, chemin de moindre différence entre ce qui est là et le pavé ; les pixels réels (own 0)
     *    ne sont jamais remplacés */
    int BW = bw * S, BH = bh * S, O = o * S;
    int *diff = tmp, *E = tmp + BW * BH, *seamv = E + BW * BH, *seamh = seamv + BH;   /* tmp : assez grand (voir l'appelant) */
    int lat = 0;                                      /* recouvrement latéral : colonnes [lx0, lx0 + O) du pavé */
    int lx0 = side ? 0 : BW - O;
    if (o > 0) {
        int kn = 1;                                   /* connu et synthétisé (couture possible) ? sinon pas de pose là */
        for (int j = 0; j < bh && kn; j++) { int ty = ty0 + j; if (ty < 0 || ty >= lo_H) continue; for (int i = 0; i < o; i++) { int tx = tx0 + lx0 / S + i; if (tx < 0 || tx >= W || own[(size_t)ty * W + tx] != 1) { kn = 0; break; } } }
        lat = kn;
    }
    if (lat) {
        for (int J = 0; J < BH; J++) for (int I = 0; I < O; I++) {
            int TY = ty0 * S + J, TX = (tx0 * S + lx0 + I);
            int a[3], b[3]; rgb8(wb[(size_t)TY * st + TX], a); rgb8(wb[(size_t)(sy * S + J) * st + sx * S + lx0 + I], b);
            diff[J * O + I] = (a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]);
        }
        seam_cut(diff, BH, O, seamv, E);
    }
    int topc = 0;                                     /* recouvrement du haut : lignes [0, O) du pavé */
    if (top_known && o > 0) {
        int kn = 1;
        for (int i = 0; i < bw && kn; i++) { int tx = tx0 + i; if (tx < 0 || tx >= W) continue; for (int j = 0; j < o; j++) { int ty = ty0 + j; if (ty < 0 || ty >= lo_H || own[(size_t)ty * W + tx] != 1) { kn = 0; break; } } }
        topc = kn;
        if (topc) {
            for (int I = 0; I < BW; I++) for (int J = 0; J < O; J++) {
                int TY = ty0 * S + J, TX = tx0 * S + I;
                if (TX < 0 || TX >= W * S) { diff[I * O + J] = 0; continue; }
                int a[3], b[3]; rgb8(wb[(size_t)TY * st + TX], a); rgb8(wb[(size_t)(sy * S + J) * st + sx * S + I], b);
                diff[I * O + J] = (a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]);
            }
            seam_cut(diff, BW, O, seamh, E);
        }
    }
    /* 3. pose */
    for (int J = 0; J < BH; J++) {
        int TY = ty0 * S + J; if (TY < 0 || TY >= lo_H * S) continue;
        u16 *trow = wb + (size_t)TY * st; const u16 *srow = wb + (size_t)(sy * S + J) * st + sx * S;
        for (int I = 0; I < BW; I++) {
            int TX = tx0 * S + I; if (TX < 0 || TX >= W * S) continue;
            u8 ow = own[(size_t)(TY / S) * W + TX / S];
            if (ow == 0) continue;                                        /* réel : jamais touché */
            if (ow == 1) {                                                /* déjà synthétisé : seulement du bon côté des coutures */
                int keep = 0;
                if (lat && I >= lx0 && I < lx0 + O) { int i = I - lx0; if (side ? i <= seamv[J] : i >= seamv[J]) keep = 1; }
                if (topc && J < O && J <= seamh[I]) keep = 1;
                if (!lat && I >= lx0 && I < lx0 + O && o > 0) keep = 1;  /* recouvrement non couturable : on ne repasse pas dessus */
                if (keep) continue;
            }
            u16 c = srow[I]; if ((c & 0x7fff) == SENT) continue;
            trow[TX] = c;
        }
    }
    for (int j = 0; j < bh; j++) { int ty = ty0 + j; if (ty < 0 || ty >= lo_H) continue; for (int i = 0; i < bw; i++) { int tx = tx0 + i; if (tx < 0 || tx >= W) continue; size_t k = (size_t)ty * W + tx; if (own[k] == 0) continue; lo_cell(tx, ty); if (own[k] != 255) own[k] = 1; } }
    return sx;
}

/* une bande de lignes [ya, yb) dont la marge d'un côté est vide : remplie de pavés, de l'image vers l'extérieur */
static void quilt_run(int side, int ya, int yb, int *tmp) {
    int M = q_M, w = q_w, W = lo_W, Hs = yb - ya;
    int b = Hs < QB ? Hs : QB, o = b / 2 < 2 ? 2 : b / 2;   /* grand recouvrement : raccords mieux choisis, coutures cachées */
    if (b < 6) { flat_rows(side, ya, yb); return; }
    int KBw = q_KB < w ? q_KB : w;
    if (b > KBw) { b = KBw; o = b / 2 < 2 ? 2 : b / 2; }
    if (b < 6) { flat_rows(side, ya, yb); return; }
    /* largeur utile de la bande par ligne : colonnes depuis le bord tant que la base lente reste celle du bord (un objet
     * collé au bord de l'écran dans le même sprite que le sol en est exclu ; la texture, lissée dans la base, ne compte
     * pas ; seuil relatif à la clarté, les écrans assombris compris), moins 2 px de garde */
    int twr[512], twyb = yb - ya > 512 ? ya + 512 : yb;
    for (int y = ya; y < twyb; y++) {
        const u8 *L = lbase + ((size_t)side * lo_H + y) * (KB + 1) * 3, *m = L + KBw * 3; int tw = 0, bad = 0, thr = (m[0] + m[1] + m[2]) * 45 / 100;
        if (thr < 30) thr = 30;
        for (int k = 0; k < KBw; k++) {
            const u8 *p = L + (side ? KBw - 1 - k : k) * 3;
            int d = abs(p[0] - m[0]) + abs(p[1] - m[1]) + abs(p[2] - m[2]);
            if (d > thr) { if (++bad >= 2) break; } else { bad = 0; tw = k + 1; }
        }
        twr[y - ya] = tw >= KBw ? KBw : tw - 2;
    }
    /* bande source de la bande de lignes : pas plus loin du bord que la largeur utile du quart de ses lignes le moins
     * large (un objet peint dans l'image près du bord, radio, échafaudage, poubelle, n'est pas recopié en morceaux) */
    int KBr = KBw;
    { int hist[KB + 1], nl = twyb - ya, c = 0, k = 0; memset(hist, 0, sizeof hist);
      for (int y = ya; y < twyb; y++) { int t = twr[y - ya]; hist[t < 0 ? 0 : t > KB ? KB : t]++; }
      while (k < KB && (c += hist[k]) < nl / 4 + 1) k++;
      KBr = k < 12 ? 12 : k > KBw ? KBw : k;
      static int dbgq = -1; if (dbgq < 0) dbgq = getenv("LARGE_DEBUG") && atoi(getenv("LARGE_DEBUG")) >= 3;
      if (dbgq) fprintf(stderr, "quilt side%d %d..%d KBw=%d KBr=%d\n", side, ya, yb, KBw, KBr);
      /* trait vertical fin dans la bande (pied du chevalet OPTIONS de l'écran des modes, à 24 px du bord) : trop fin pour
       * la base lissée ci-dessus ; une colonne où, sur au moins 8 lignes de suite (un point du mur en fait 5), le pixel est bien plus sombre que la
       * médiane de sa ligne dans la bande borne la bande source (ses morceaux étaient recopiés en traits dans la marge) */
      { int run[KB + 1]; memset(run, 0, sizeof run); int lim = KBr;
        for (int y = ya; y < twyb && lim > 12; y++) {
            int lum[KB], nk = 0, hs[KB], med;
            for (int k = 0; k < KBr; k++) { int x = side ? M + w - 1 - k : M + k; size_t i = (size_t)y * W + x; lum[k] = own0[i] == 255 ? -1 : lo0[i * 3] * 3 + lo0[i * 3 + 1] * 6 + lo0[i * 3 + 2]; if (lum[k] >= 0) hs[nk++] = lum[k]; }
            if (nk < 8) { memset(run, 0, sizeof run); continue; }
            for (int i = 1; i < nk; i++) for (int j = i; j > 0 && hs[j] < hs[j - 1]; j--) { int t = hs[j]; hs[j] = hs[j - 1]; hs[j - 1] = t; }
            med = hs[nk / 2];
            for (int k = 2; k < KBr; k++) { int dark = lum[k] >= 0 && lum[k] * 10 < med * 7 && med - lum[k] > 120; run[k] = dark ? run[k] + 1 : 0; if (run[k] >= 8 && k - 2 < lim) lim = k - 2; }
        }
        if (lim < 12) lim = 12;
        if (dbgq && lim < KBr) fprintf(stderr, "quilt side%d %d..%d trait vertical : KBr %d -> %d\n", side, ya, yb, KBr, lim);
        KBr = lim; }
      if (b > KBr) { b = KBr; o = b / 2 < 2 ? 2 : b / 2; } }
    int s = b - o, bx0 = side ? M + w - KBw : M;
    /* seuils des pixels « objet » : d'après le fond au ras du bord (LR + 1 colonnes), écart à la base lente de sa colonne
     * et à la base de la marge (98e centile, doublé : le grain d'un sol ou d'un mur reste admis) */
    int othr, mthr;
    { int hl[766], hm[766]; memset(hl, 0, sizeof hl); memset(hm, 0, sizeof hm); int nn = 0;
      for (int y = ya; y < twyb; y++) {
          const u8 *L = lbase + ((size_t)side * lo_H + y) * (KB + 1) * 3, *m = L + KBw * 3;
          for (int k = 0; k <= LR && k < KBw; k++) {
              int dx = side ? KBw - 1 - k : k; size_t i = (size_t)y * W + bx0 + dx; if (own0[i] == 255) continue;
              const u8 *p = lo0 + i * 3, *bl = L + dx * 3;
              hl[abs(p[0] - bl[0]) + abs(p[1] - bl[1]) + abs(p[2] - bl[2])]++; hm[abs(p[0] - m[0]) + abs(p[1] - m[1]) + abs(p[2] - m[2])]++; nn++;
          } }
      int pl = 0, pm = 0, c = 0, lim = nn - nn / 50; for (pl = 0; pl < 765 && (c += hl[pl]) < lim; pl++) ; for (c = 0, pm = 0; pm < 765 && (c += hm[pm]) < lim; pm++) ;
      /* seulement sur un fond lisse (aplat, dégradé) : sur un fond à grain ou à motifs (mur boulonné, neige), les taches
       * du motif ne se distinguent pas d'un objet, la typicité suffit */
      if (pl <= 24) { othr = 2 * pl + 48; mthr = 2 * pm + 96; } else othr = mthr = 1 << 20; }
    int ncol = (M + s - 1) / s, nrow = Hs <= b ? 1 : (Hs - b + s - 1) / s + 1;
    for (int r = 0; r < nrow; r++) {
        int ty = ya + r * s; if (ty + b > yb) ty = yb - b;
        int up = r == 0 && ya >= o ? o : 0;          /* première rangée : le pavé englobe o lignes connues au-dessus (raccord) */
        int ty0 = ty - up, bh = b + up;
        int sya = ya - up, syb = yb - bh; if (syb < sya) syb = sya;   /* lignes sources possibles : dans la bande à prolonger */
        if (sya < 0) sya = 0; if (syb + bh > lo_H) syb = lo_H - bh; if (syb < sya) syb = sya;
        int used[64], nused = 0;
        for (int c = 0; c < ncol; c++) {
            int tx0 = side ? M + w - o + c * s : M + o - c * s - b;
            int sx = quilt_block(side, tx0, ty0, b, bh, o, side ? bx0 + KBw - KBr : bx0, side ? bx0 + KBw - b : bx0 + KBr - b, sya, syb, QR, r > 0 || up > 0, side * 7919 + r * 131 + c, tmp, used, nused, twr, ya, twyb, othr, mthr);
            if (sx >= 0 && nused < 64) used[nused++] = sx;
        }
    }
    (void)W;
}

/* bord uni : sur la ligne y, les UB colonnes de l'image au ras du bord sont d'une seule couleur exacte, pixel
 * par pixel à l'échelle S (noir de l'écran titre, aplat ; pas un mur ou une neige à grain) ; la marge prend alors cette
 * couleur telle quelle, sans pavés (rien d'autre à prolonger : un pavé pris plus loin dans la bande y recopierait un
 * objet, le ™ du logo par exemple). Calculé sur les vraies couleurs, avant le passage en résidu. */
#define UB 12
static u16 fcol[2][512]; static u8 fok[2][512];
static int edge_flat(int side, int y, u16 *col) {
    int S = lo_S, st = 1024 * S, M = q_M, w = q_w, W = lo_W, n = 0, s[3] = { 0, 0, 0 }, mn[3] = { 31, 31, 31 }, mx[3] = { 0, 0, 0 };
    for (int k = 0; k < UB && k < w; k++) {
        int x = side ? M + w - 1 - k : M + k; if (own0[(size_t)y * W + x] == 255) continue;
        for (int j = 0; j < S; j++) for (int i = 0; i < S; i++) {
            u16 c = wb[(size_t)(y * S + j) * st + (size_t)x * S + i] & 0x7fff; if (c == SENT) continue;
            int v[3] = { c & 31, (c >> 5) & 31, (c >> 10) & 31 }; n++;
            for (int q = 0; q < 3; q++) { s[q] += v[q]; if (v[q] < mn[q]) mn[q] = v[q]; if (v[q] > mx[q]) mx[q] = v[q]; }
        }
    }
    if (n < (UB - 1) * S * S) return 0;
    for (int q = 0; q < 3; q++) if (mx[q] != mn[q]) return 0;
    u16 v = (u16)((s[0] + n / 2) / n | ((s[1] + n / 2) / n) << 5 | ((s[2] + n / 2) / n) << 10);
    *col = v == SENT ? v ^ 0x20 : v;
    return 1;
}
static int fnear(u16 a, u16 b) { for (int q = 0; q < 15; q += 5) if (abs((int)((a >> q) & 31) - (int)((b >> q) & 31)) > 1) return 0; return 1; }
#define FLATMIN 4                                     /* au moins 4 lignes unies de suite (une ligne isolée d'un sol strié reste en pavés) */
static struct { int side, ya, yb; } flats[512]; static int nflats;

/* toutes les bandes vides des deux marges, en parallèle (bandes indépendantes) */
static struct { int side, ya, yb; } runs[256]; static int nruns;
static void quilt_part(int t, int N) {
    size_t need = (size_t)(QB + QB / 2) * (QB + QB / 2) * lo_S * lo_S * 2 + 2 * (QB + QB) * lo_S + 8 + (size_t)(KB + 1) * (18 * QR + 1) * 4;
    int *tmp = malloc(need * sizeof(int)); if (!tmp) return;
    for (int k = t; k < nruns; k += N) quilt_run(runs[k].side, runs[k].ya, runs[k].yb, tmp);
    free(tmp);
}
static void synth_margins(int S, int M, int w, int h, int Wd, int kb) {
    lo_S = S; lo_W = Wd; lo_H = h; q_M = M; q_w = w; q_KB = kb;
    size_t n = (size_t)Wd * h;
    if (n > lo_cap) { free(lo); free(lo0); free(own); free(own0); lo = malloc(n * 3); lo0 = malloc(n * 3); own = malloc(n); own0 = malloc(n); lo_cap = lo && lo0 && own && own0 ? n : 0; if (!lo_cap) return; }
    { size_t lb = (size_t)2 * h * (KB + 1) * 3, ib = (size_t)(KB + 1) * (h + 1) * 4, bb = (size_t)2 * h * S * (M + KB) * S;
      if (lb > lbase_cap) { free(lbase); lbase = malloc(lb); lbase_cap = lbase ? lb : 0; if (!lbase_cap) return; }
      if (ib > ibase_cap) { free(ibase); ibase = malloc(ib * sizeof(int)); ibase_cap = ibase ? ib : 0; if (!ibase_cap) return; }
      if (bb > bak_cap) { free(bak); bak = malloc(bb * 2); bak_cap = bak ? bb : 0; if (!bak_cap) return; } }
    /* agrandi (x2, x3), le rendu d'un sprite ou d'un triangle collé au bord ne couvre pas toujours le premier sous-pixel
     * de la colonne du bord : il y reste le remplissage de l'écran (noir), invisible en 4:3 au bord de l'image, mais filet
     * vertical au milieu de l'écran large. Sur chaque ligne de pixels d'origine où les sous-pixels extérieurs de la
     * colonne du bord tranchent tous avec l'intérieur de la cellule (lui-même dans la suite de la colonne voisine), ils
     * en prennent la couleur */
    if (S > 1) for (int side = 0; side < 2; side++) for (int y = 0; y < h; y++) {
        int Xc = side ? (M + w - 1) * S : M * S, din = side ? 0 : S - 1, dnx = side ? -1 : S;   /* sous-pixel intérieur, puis voisin */
        int bad = 1;
        for (int j = 0; j < S && bad; j++) {
            const u16 *row = wb + (size_t)(y * S + j) * 1024 * S;
            u16 ci = row[Xc + din] & 0x7fff, cn = row[Xc + dnx] & 0x7fff;
            if (ci == SENT || cn == SENT) { bad = 0; break; }
            int li[3], ln[3]; rgb8(ci, li); rgb8(cn, ln);
            if (abs(li[0] - ln[0]) + abs(li[1] - ln[1]) + abs(li[2] - ln[2]) > 60) { bad = 0; break; }
            int any = 0;
            for (int i = 0; i < S; i++) {
                int X = Xc + i; if (X == Xc + din) continue;
                int lo3[3]; u16 c = row[X] & 0x7fff; if (c == SENT) continue; rgb8(c, lo3);
                if (abs(lo3[0] - li[0]) + abs(lo3[1] - li[1]) + abs(lo3[2] - li[2]) > 60) any = 1;
            }
            bad = any;
        }
        if (!bad) continue;
        for (int j = 0; j < S; j++) {
            u16 *row = wb + (size_t)(y * S + j) * 1024 * S; u16 ci = row[Xc + din]; int li[3]; rgb8(ci & 0x7fff, li);
            for (int i = 0; i < S; i++) { int lo3[3]; u16 c = row[Xc + i] & 0x7fff; if (c == SENT) continue; rgb8(c, lo3); if (abs(lo3[0] - li[0]) + abs(lo3[1] - li[1]) + abs(lo3[2] - li[2]) > 60) row[Xc + i] = ci; }
        }
    }
    memset(own, 255, n);
    for (int y = 0; y < h; y++) for (int x = 0; x < Wd; x++) lo_cell(x, y);
    int KBw = kb < w ? kb : w;
    nruns = 0; nflats = 0;
    int st = 1024 * S;
    /* sur une ligne à prolonger, la colonne de l'image collée au bord est parfois le texel de bordure du sprite coupé
     * (filet noir invisible sur un téléviseur) : si elle tranche avec les deux colonnes suivantes, elle est refaite aussi */
    for (int side = 0; side < 2; side++) {
        int X = side ? (M + w) * S : M * S - 1, x0 = side ? M + w - 1 : M, d = side ? -1 : 1, y = 0;
        while (y < h) {                                /* bande à prolonger [ya, yb) : décision à la majorité de ses lignes */
            while (y < h && (wb[(size_t)(y * S) * st + X] & 0x7fff) != SENT) y++;
            int ya = y, nt = 0, nv = 0; while (y < h && (wb[(size_t)(y * S) * st + X] & 0x7fff) == SENT) y++;
            for (int yy = ya; yy < y; yy++) {
                size_t k0 = (size_t)yy * Wd + x0, k1 = k0 + d, k2 = k1 + d;
                if (own[k0] == 255 || own[k1] == 255 || own[k2] == 255) continue;
                int l0 = lo[k0 * 3] * 3 + lo[k0 * 3 + 1] * 6 + lo[k0 * 3 + 2], l1 = lo[k1 * 3] * 3 + lo[k1 * 3 + 1] * 6 + lo[k1 * 3 + 2], l2 = lo[k2 * 3] * 3 + lo[k2 * 3 + 1] * 6 + lo[k2 * 3 + 2];
                nv++; nt += abs(l0 - l1) > 30 * 10 && abs(l1 - l2) < 15 * 10;
            }
            if (nv && nt * 3 >= nv) for (int yy = ya; yy < y; yy++) {
                for (int j = 0; j < S; j++) for (int i = 0; i < S; i++) wb[(size_t)(yy * S + j) * st + (size_t)x0 * S + i] = SENT;
                own[(size_t)yy * Wd + x0] = 255;
            }
        }
    }
    /* zones striées (variation verticale bien plus forte que l'horizontale : sol réfléchissant, perspective) : la base y
     * suit chaque ligne de près (rayon vertical 1) pour que les stries se prolongent ; ailleurs rayon LR */
    memset(ryv, LR, sizeof ryv);
    for (int side = 0; side < 2; side++) {
        int X = side ? (M + w) * S : M * S - 1, x0 = side ? M + w - KBw : M, y = 0;
        while (y < h) {
            while (y < h && (wb[(size_t)(y * S) * st + X] & 0x7fff) != SENT) y++;
            int ya = y; while (y < h && (wb[(size_t)(y * S) * st + X] & 0x7fff) == SENT) y++;
            if (y - ya < 6) continue;
            long dh = 0, dv = 0; int nh = 0, nv = 0;
            for (int yy = ya; yy < y; yy++) for (int x = x0; x < x0 + KBw; x++) {
                size_t k = (size_t)yy * Wd + x; if (own[k] == 255) continue;
                int l = lo[k * 3] * 3 + lo[k * 3 + 1] * 6 + lo[k * 3 + 2];
                if (x + 1 < x0 + KBw && own[k + 1] != 255) { dh += abs(l - (lo[k * 3 + 3] * 3 + lo[k * 3 + 4] * 6 + lo[k * 3 + 5])); nh++; }
                if (yy + 1 < y && own[k + Wd] != 255) { size_t q = k + Wd; dv += abs(l - (lo[q * 3] * 3 + lo[q * 3 + 1] * 6 + lo[q * 3 + 2])); nv++; }
            }
            if (nh && nv && dv * nh > (long)(1.6 * dh * nv) + 20L * nv * nh) for (int yy = ya; yy < y && yy < 512; yy++) ryv[side][yy] = 1;
        }
    }
    /* base lente, puis bandes et marges passées en résidu (lo refait sur ces colonnes) */
    memcpy(own0, own, n); memcpy(lo0, lo, n * 3);
    for (int side = 0; side < 2; side++) for (int y = 0; y < h && y < 512; y++) fok[side][y] = (u8)edge_flat(side, y, &fcol[side][y]);
    for (int side = 0; side < 2; side++) { slow_base(side, KBw); shift_cols(side, KBw, -1); }
    for (int y = 0; y < h; y++) { for (int x = 0; x < M + KBw; x++) lo_cell(x, y); for (int x = M + w - KBw; x < Wd; x++) lo_cell(x, y); }
    for (int side = 0; side < 2; side++) {
        int X = side ? (M + w) * S : M * S - 1, y = 0;
        while (y < h) {
            while (y < h && (wb[(size_t)(y * S) * st + X] & 0x7fff) != SENT) y++;
            int ya = y; while (y < h && (wb[(size_t)(y * S) * st + X] & 0x7fff) == SENT) y++;
            /* suites de lignes à bord uni : la bande entière est faite en pavés comme d'habitude (mêmes raccords), puis ces
             * lignes sont repeintes de la couleur du bord (plus bas) */
            for (int yy = ya; yy < y; ) {
                if (yy >= 512 || !fok[side][yy]) { yy++; continue; }
                int fa = yy++; while (yy < y && yy < 512 && fok[side][yy] && fnear(fcol[side][yy], fcol[side][yy - 1])) yy++;   /* un dégradé lent passe, un grain non */
                if (yy - fa < FLATMIN && !(fa == ya && yy == y)) continue;
                if (nflats < 512) { flats[nflats].side = side; flats[nflats].ya = fa; flats[nflats].yb = yy; nflats++; }
            }
            if (y > ya && nruns < 256) { runs[nruns].side = side; runs[nruns].ya = ya; runs[nruns].yb = y; nruns++; }
        }
    }
    if (nruns) gpu_parallel(quilt_part);
    /* filet de sécurité : un pixel de marge resté vide prend son voisin du côté de l'image (noir si la ligne est vide) ;
     * de même, dans la colonne de l'image au ras du bord, un sous-pixel vide (texel de bordure à refaire, ou sous-pixel
     * que le rendu agrandi ne couvre pas au bord d'un sprite, en x3) : sinon le noir de la vraie image y reviendrait,
     * filet vertical au milieu de l'écran large */
    for (int Y = 0; Y < h * S; Y++) {
        u16 *row = wb + (size_t)Y * st;
        for (int side = 0; side < 2; side++) {
            int x0 = side ? M + w - 1 : M;
            if (side) { for (int X = x0 * S; X < (x0 + 1) * S; X++) if ((row[X] & 0x7fff) == SENT) row[X] = row[X - 1]; }
            else for (int X = (x0 + 1) * S - 1; X >= x0 * S; X--) if ((row[X] & 0x7fff) == SENT) row[X] = row[X + 1];
        }
        for (int X = M * S - 1; X >= 0; X--) if ((row[X] & 0x7fff) == SENT) row[X] = X + 1 < M * S ? row[X + 1] : (row[M * S] & 0x7fff) == SENT ? 0 : row[M * S];
        for (int X = (M + w) * S; X < Wd * S; X++) if ((row[X] & 0x7fff) == SENT) row[X] = X > (M + w) * S ? row[X - 1] : (row[X - 1] & 0x7fff) == SENT ? 0 : row[X - 1];
    }
    for (int side = 0; side < 2; side++) shift_cols(side, KBw, 1);   /* base remise, pixels réels intacts */
    /* lignes à bord uni : la marge (et la colonne du bord refaite, s'il y en a une) prend la couleur du bord */
    for (int f = 0; f < nflats; f++) {
        int side = flats[f].side, x0 = side ? M + w - 1 : M;
        for (int y = flats[f].ya; y < flats[f].yb; y++) {
            u16 c = fcol[side][y & 511];
            int xa = side ? M + w : 0, xb = side ? Wd : M;
            if (own0[(size_t)y * Wd + x0] == 255) { if (side) xa = x0; else xb = x0 + 1; }
            for (int Y = y * S; Y < (y + 1) * S; Y++) { u16 *row = wb + (size_t)Y * st; for (int X = xa * S; X < xb * S; X++) row[X] = c; }
        }
    }
}

/* fond noir (écrans de chargement « Now Loading… » : photo, nom de la figure et dessin du rider sur du noir ; écran titre,
 * résultats) : la marge de ce côté reste noire. Synthétisée, elle était faite des pavés de la bande du bord, et ce qui la
 * traverse (bras du rider, ruban violet de METHOD, au bord droit) y était recopié en traînée jusqu'au bord de l'écran.
 * Noir : 70 % au moins de la bande de UB colonnes au ras du bord, à moins de 4 sur 31 par composante, mesuré sur ce qui
 * est déjà dans wb (l'image entière sans primitives ; le fond de base avec : les éléments posés dessus ne comptent pas,
 * ils ne vont pas dans la marge). Les pixels encore vides (SENT) de la bande ne comptent pas ; il en faut au moins la
 * moitié de dessinés. Seuls les pixels vides de la marge sont mis au noir : carreaux répétés, aplats prolongés restent. */
static void black_margins(int S, int M, int w, int h, int Wd) {
    int st = 1024 * S;
    for (int side = 0; side < 2; side++) {
        long tot = 0, noir = 0, all = 0;
        for (int y = 0; y < h; y++) for (int x = 0; x < UB && x < w; x++) {
            u16 c = wb[(size_t)(y * S + S / 2) * st + (M + (side ? w - 1 - x : x)) * S + S / 2] & 0x7fff;
            all++; if (c == SENT) continue;
            tot++; noir += (c & 31) < 4 && (c >> 5 & 31) < 4 && (c >> 10 & 31) < 4;
        }
        if (!tot || tot * 2 < all || noir * 10 < tot * 7) continue;
        for (int Y = 0; Y < h * S; Y++) { u16 *row = wb + (size_t)Y * st; int x0 = side ? (M + w) * S : 0, x1 = side ? Wd * S : M * S; for (int X = x0; X < x1; X++) if ((row[X] & 0x7fff) == SENT) row[X] = 0; }
    }
}

/* ------------------------------------------------------------------ primitives : boîtes, déplacements */
typedef struct { int x0, y0, x1, y1; } Box;          /* pixels, x1 / y1 exclus */
static Box pbox(const Prim *p) {
    Box b;
    if (p->kind == 0) { b.x0 = p->minx; b.x1 = p->maxx; b.y0 = p->miny; b.y1 = p->maxy; }
    else { b.x0 = p->v[0].x; b.y0 = p->v[0].y; b.x1 = b.x0 + p->w; b.y1 = b.y0 + p->h; }
    if (b.x1 < b.x0 + 1) b.x1 = b.x0 + 1; if (b.y1 < b.y0 + 1) b.y1 = b.y0 + 1;
    return b;
}
/* éclat de la transition de l'écran des modes : triangle en couleurs directes (morceau d'une copie de l'écran) dont un
 * sommet n'est pas un coin de sa boîte (pas la moitié d'un rectangle) ; jamais une image du fond */
static int shard(const Prim *p) {
    if (p->kind != 0 || !p->textured || p->st.pg_depth != 2) return 0;
    for (int k = 0; k < 3; k++) if ((p->v[k].x != p->minx && p->v[k].x != p->maxx) || (p->v[k].y != p->miny && p->v[k].y != p->maxy)) return 1;
    return 0;
}
static void clipclamp(Prim *p) {               /* la zone de dessin reste dans le tampon (jamais avant le début d'une ligne) */
    if (p->st.cx1 < 0) p->st.cx1 = 0; if (p->st.cy1 < 0) p->st.cy1 = 0; if (p->st.cx2 > 1023) p->st.cx2 = 1023; if (p->st.cy2 > 511) p->st.cy2 = 511;
}
static void shift(Prim *p, int dx, int dy) {
    for (int k = 0; k < (p->kind == 0 ? 3 : 1); k++) { p->v[k].x += dx; p->v[k].y += dy; p->v[k].fx += dx * FP; p->v[k].fy += dy * FP; }
    p->minx += dx; p->maxx += dx; p->miny += dy; p->maxy += dy;
    p->st.cx1 += dx; p->st.cx2 += dx; p->st.cy1 += dy; p->st.cy2 += dy;
}
static u64 tile_key(const Prim *p, Box b) {          /* même texture, même taille : un carreau du même motif */
    if (!p->textured || p->kind > 1) return 0;
    int u0, v0, u1, v1;
    if (p->kind == 0) { u0 = u1 = p->v[0].u; v0 = v1 = p->v[0].v; for (int k = 1; k < 3; k++) { if (p->v[k].u < u0) u0 = p->v[k].u; if (p->v[k].u > u1) u1 = p->v[k].u; if (p->v[k].v < v0) v0 = p->v[k].v; if (p->v[k].v > v1) v1 = p->v[k].v; } }
    else { u0 = p->v[0].u; v0 = p->v[0].v; u1 = u0 + (p->flipx ? -1 : 1) * (p->w - 1); v1 = v0 + (p->flipy ? -1 : 1) * (p->h - 1); }
    u64 h = 1469598103934665603ull;
    int f[] = { p->st.pg_x, p->st.pg_y, p->st.pg_depth, p->st.clut_x, p->st.clut_y, u0, v0, u1, v1, b.x1 - b.x0, b.y1 - b.y0, p->raw, p->semi, p->v[0].r, p->v[0].g, p->v[0].b, p->kind };
    for (size_t i = 0; i < sizeof f / sizeof *f; i++) h = (h ^ (u32)f[i]) * 1099511628211ull;
    return h | 1;
}
static int uf_find(int i) { while (uf[i] != i) { uf[i] = uf[uf[i]]; i = uf[i]; } return i; }
static void uf_join(int a, int b) { a = uf_find(a); b = uf_find(b); if (a != b) uf[a] = b; }

enum { C_FG, C_BG, C_DROP, C_MID };   /* élément ; fond de base (produit les marges) ; invisible ; fond sans effet sur les marges */

/* ------------------------------------------------------------------ l'image, à partir des primitives */
/* mémoire des déplacements d'une image à l'autre : clé d'un élément (sorte, texture, palette, coordonnées de texture,
 * boîte : pas la couleur, qui suit les fondus) -> déplacement */
typedef struct { u64 k; int d; } Mem;
static Mem *mem; static int n_mem, mem_cap;
static u64 mem_key(const Prim *p) {
    Box b = pbox(p);
    int v[12] = { p->kind, p->textured, p->semi, b.x0, b.y0, b.x1, b.y1, p->st.pg_x, p->st.pg_y, p->st.clut_x | p->st.clut_y << 16, p->v[0].u | p->v[0].v << 8, p->st.pg_depth };
    return fnv(v, sizeof v, 0xcbf29ce484222325ull);
}
static int mem_cmp(const void *a, const void *b) { u64 x = ((const Mem *)a)->k, y = ((const Mem *)b)->k; return x < y ? -1 : x > y; }

/* texel (u, v) d'une primitive dans la mémoire vidéo de l'image : couleur 15 bits + bit STP, 0 = transparent */
static u16 lg_texel(const u16 *vr, const RState *s, int u, int v) {
    u &= 255; v &= 255;
    int y = (s->pg_y + v) & 511;
    if (s->pg_depth == 0) { u16 wd = vr[y * 1024 + ((s->pg_x + (u >> 2)) & 1023)]; return vr[(s->clut_y & 511) * 1024 + ((s->clut_x + ((wd >> ((u & 3) * 4)) & 15)) & 1023)]; }
    if (s->pg_depth == 1) { u16 wd = vr[y * 1024 + ((s->pg_x + (u >> 1)) & 1023)]; return vr[(s->clut_y & 511) * 1024 + ((s->clut_x + ((wd >> ((u & 1) * 8)) & 255)) & 1023)]; }
    return vr[y * 1024 + ((s->pg_x + u) & 1023)];
}
/* image du fond coupée par un bord (côté side) : lignes [y0, y1) de l'écran où elle est opaque dans la colonne du bord
 * (op[y - y0]). 0 si sa forme ne s'y prête pas (alors toutes ses lignes comptent) */
static int edge_opaque(const Prim *p, int ox, int oy, int side, int w, int y0, int y1, const u16 *vr, u8 *op) {
    float px = side ? w - 0.5f : 0.5f;
    if (p->kind == 1) {
        int dx = (int)px - (p->v[0].x - ox);
        for (int y = y0; y < y1; y++) { int dy = y - (p->v[0].y - oy); op[y - y0] = lg_texel(vr, &p->st, p->v[0].u + (p->flipx ? -dx : dx), p->v[0].v + (p->flipy ? -dy : dy)) != 0; }
        return 1;
    }
    float X[3], Y[3];
    for (int k = 0; k < 3; k++) { X[k] = (float)(p->v[k].x - ox); Y[k] = (float)(p->v[k].y - oy); }
    float det = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
    if (fabsf(det) < 1) return 0;
    for (int y = y0; y < y1; y++) {
        float py = y + 0.5f, l1 = ((px - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (py - Y[0])) / det, l2 = ((X[1] - X[0]) * (py - Y[0]) - (px - X[0]) * (Y[1] - Y[0])) / det, l0 = 1 - l1 - l2;
        if (l0 < -0.02f || l1 < -0.02f || l2 < -0.02f) { op[y - y0] = 0; continue; }   /* hors de ce triangle (l'autre moitié du quadrilatère) */
        float u = l0 * p->v[0].u + l1 * p->v[1].u + l2 * p->v[2].u, v = l0 * p->v[0].v + l1 * p->v[1].v + l2 * p->v[2].v;
        op[y - y0] = lg_texel(vr, &p->st, (int)floorf(u), (int)floorf(v)) != 0;
    }
    return 1;
}
typedef struct { int side, y0, y1; } Cut;
/* lignes où la marge continue l'image : celles où elle est opaque au bord (trous de 2 lignes bouchés) ; au-dessus de la
 * neige de l'écran des modes, l'image est transparente et c'est le mur en carreaux qui continue */
static int add_cuts(Cut *cut, int ncut, const Prim *p, int ox, int oy, int side, int w, int h, int y0, int y1, const u16 *vr) {
    if (y0 < 0) y0 = 0; if (y1 > h) y1 = h;
    if (y1 <= y0) return ncut;
    static u8 op[1024];
    if (y1 - y0 > 1024 || !edge_opaque(p, ox, oy, side, w, y0, y1, vr, op)) { if (ncut < 64) { cut[ncut].side = side; cut[ncut].y0 = y0; cut[ncut].y1 = y1; ncut++; } return ncut; }
    for (int y = y0 + 1; y + 1 < y1; y++) if (!op[y - y0] && op[y - 1 - y0] && (op[y + 1 - y0] || (y + 2 < y1 && op[y + 2 - y0]))) op[y - y0] = 1;
    for (int y = y0; y < y1 && ncut < 64;) {
        if (!op[y - y0]) { y++; continue; }
        int a = y; while (y < y1 && op[y - y0]) y++;
        cut[ncut].side = side; cut[ncut].y0 = a; cut[ncut].y1 = y; ncut++;
    }
    return ncut;
}
static int wide_prims(const Prim *rp, int n, int ox, int oy, int w, int h, int M, int S, const u16 *vr) {
    int Wd = w + 2 * M;
    if (meta_cap < n) { free(cls); free(uf); free(grp); free(tk); free(ext); ext = malloc((size_t)n); cls = malloc(sizeof *cls * n); uf = malloc(sizeof *uf * n); grp = malloc(sizeof *grp * n); tk = malloc(sizeof *tk * n); meta_cap = n; }
    if (!cls || !uf || !grp || !tk || !ext) { meta_cap = 0; return 0; }
    Box *bx = malloc(sizeof *bx * n); if (!bx) return 0;
    /* boîtes en pixels d'écran ; clés de carreau ; hors de l'écran 4:3 = invisible dans le jeu : jamais montré */
    for (int i = 0; i < n; i++) {
        bx[i] = pbox(&rp[i]); bx[i].x0 -= ox; bx[i].x1 -= ox; bx[i].y0 -= oy; bx[i].y1 -= oy; tk[i] = tile_key(&rp[i], bx[i]); cls[i] = C_FG; uf[i] = i; grp[i] = -1; ext[i] = 0;
        if (bx[i].x1 <= 0 || bx[i].x0 >= w || bx[i].y1 <= 0 || bx[i].y0 >= h) cls[i] = C_DROP;
    }
    /* 1. familles de carreaux : même clé, au moins 4 primitives (2 quadrilatères), en grille, sur au moins la moitié
     *    de la largeur, touchant un bord : fond à répéter */
    int ng = 0;
    for (int i = 0; i < n; i++) {
        if (!tk[i] || grp[i] >= 0 || cls[i] == C_DROP) continue;
        int bw = bx[i].x1 - bx[i].x0, bh = bx[i].y1 - bx[i].y0, cnt = 0, minx = bx[i].x0, maxx = bx[i].x0, miny = bx[i].y0, maxy = bx[i].y0, grid = 1, ndx = 1;
        if (bw < 8 || bh < 8) continue;
        for (int j = i; j < n; j++) if (tk[j] == tk[i] && cls[j] != C_DROP) {
            cnt++; int dx = bx[j].x0 - bx[i].x0, dy = bx[j].y0 - bx[i].y0;
            if (dx % bw || dy % bh) grid = 0;
            if (bx[j].x0 < minx) minx = bx[j].x0; if (bx[j].x0 > maxx) maxx = bx[j].x0; if (bx[j].y0 < miny) miny = bx[j].y0; if (bx[j].y0 > maxy) maxy = bx[j].y0;
        }
        if (maxx > minx) ndx = 2;
        int wide = maxx + bw - minx >= w / 2, edge = minx <= 1 || maxx + bw >= w - 1;
        if (cnt < 4 || ndx < 2 || !grid || !wide || !edge) continue;
        for (int j = i; j < n; j++) if (tk[j] == tk[i] && cls[j] != C_DROP) { grp[j] = ng; cls[j] = C_BG; }
        ng++;
    }
    /* 2. aplats et dégradés sans texture touchant un bord (fondu, bandeau de couleur) : étendus ; remplissages : fond */
    for (int i = 0; i < n; i++) {
        const Prim *p = &rp[i];
        if (cls[i] == C_DROP) continue;
        if (p->kind == 2) { cls[i] = C_BG; continue; }
        if (p->textured || p->kind > 1) continue;
        int bw = bx[i].x1 - bx[i].x0, bh = bx[i].y1 - bx[i].y0, l = bx[i].x0 <= 1, r = bx[i].x1 >= w - 1;
        /* étroit (moins d'un dixième de la largeur) : un élément, pas un bandeau ni un fondu. Les flèches bleues du
         * classement (RANKING, triangles en dégradé qui vont et viennent devant TIME) touchaient le bord gauche sur
         * certains parcours (Pipeline Canyon) : leurs sommets poussés y faisaient une traînée bleue jusqu'au bord. */
        if (bw < w / 10 || bh < 4) continue;
        /* presque pleine largeur sans toucher les deux bords : bandeau mince semi-transparent à quelques pixels des bords (« Now
         * loading! ») -> traverse l'écran large, à son rang ; panneau haut posé de travers sur un seul bord (PROGRESS du
         * Remix, de -8 à 312) -> ni prolongé ni fond : dessiné à son rang, sa partie hors de l'écran 4:3 montrée */
        if (bw >= w * 9 / 10 && !(l && r)) {
            if (p->semi && bh <= h / 4 && bx[i].x0 <= 12 && bx[i].x1 >= w - 12) { ext[i] = 3; cls[i] = C_MID; continue; }
            if (l || r) { cls[i] = C_MID; continue; }
        }
        ext[i] = (u8)(l | r << 1);
        /* semi-transparent (fondu au noir par-dessus l'image, voile) : à son rang, pas dans le fond de base dessiné avant
         * tout (après RETIRE, le voile noir plein écran passait sous l'image figée de la course, restée en pleine lumière) */
        if (l || r) cls[i] = p->semi ? C_MID : C_BG;
    }
    /* 2b. coin du décor : la première image posée sur le mur en carreaux (juste après lui, avant tout autre élément),
     *     telle quelle (texel pour texel), dans un coin haut de l'écran, fait partie du fond : prolongée dans la marge,
     *     pas déplacée. Le ciel et le grillage en haut à droite des écrans du hub, de la fiche COURSE et du RANKING
     *     (128 x 64, deux triangles) suivaient le nouveau bord droit (groupe collé au bord) et quittaient le reste de
     *     l'écran, centré : « la partie haute à droite est collée à droite en 16:9 » (le propriétaire, 7 décembre 2026). */
    /* 2c. éléments posés sur ce coin : dessinés après lui, et dont la partie visible est presque entièrement (90 %) dans
     *     sa boîte : l'étiquette HARD / MIRROR / HARD MIRROR du Remix (hmhub.py, au-dessus du grillage, collée au bord
     *     droit, flammes animées) ; le panneau OPTIONS du hub de Free Style. Ils forment leurs propres groupes (jamais
     *     reliés aux autres éléments) : sinon l'étiquette entrait dans le groupe pleine largeur du hub (son bas touche le
     *     panneau BOARD), en devenait un membre collé au bord, donc du fond de base : ses flammes étaient recopiées dans
     *     toute la marge droite (« traînée ») et, animées, changeaient l'empreinte du fond à chaque image (marges
     *     refaites à chaque image : 32 i/s). Un groupe posé qui touche un bord le suit, comme un décor contre le mur. */
    u8 *pose = calloc((size_t)n, 1);
    if (!pose) { free(bx); return 0; }
    {
        int f = -1; for (int i = 0; i < n; i++) if (cls[i] == C_FG) { f = i; break; }
        int nc = 0, ci[4];
        if (f > 0 && cls[f - 1] == C_BG && grp[f - 1] >= 0)
            for (int i = f; i < n && cls[i] == C_FG && rp[i].textured && rp[i].kind <= 1 && rp[i].st.pg_x == rp[f].st.pg_x && rp[i].st.pg_y == rp[f].st.pg_y
                            && rp[i].st.clut_x == rp[f].st.clut_x && rp[i].st.clut_y == rp[f].st.clut_y; i++) {
                int l = bx[i].x0 <= 1, r = bx[i].x1 >= w - 1, bw = bx[i].x1 - bx[i].x0, bh = bx[i].y1 - bx[i].y0;
                if (bx[i].y0 > 1 || l == r || bw < 64 || bh < 32) continue;
                int u0 = 255, u1 = 0;
                if (rp[i].kind == 1) { u0 = 0; u1 = rp[i].w - 1; }
                else for (int k = 0; k < 3; k++) { int u = rp[i].v[k].u; if (u < u0) u0 = u; if (u > u1) u1 = u; }
                int uw = u1 - u0 + 1;
                if (uw > 0 && bw * 10 <= uw * 11 && bw * 11 >= uw * 10) { cls[i] = C_BG; if (nc < 4) ci[nc++] = i; }
            }
        for (int c = 0; c < nc; c++) {
            Box k = bx[ci[c]];
            for (int i = ci[c] + 1; i < n; i++) {
                if (cls[i] != C_FG || shard(&rp[i])) continue;
                int x0 = bx[i].x0 < 0 ? 0 : bx[i].x0, x1 = bx[i].x1 > w ? w : bx[i].x1, y0 = bx[i].y0 < 0 ? 0 : bx[i].y0, y1 = bx[i].y1 > h ? h : bx[i].y1;
                if (x1 <= x0 || y1 <= y0) continue;
                int a0 = x0 > k.x0 ? x0 : k.x0, a1 = x1 < k.x1 ? x1 : k.x1, b0 = y0 > k.y0 ? y0 : k.y0, b1 = y1 < k.y1 ? y1 : k.y1;
                long in = a1 > a0 && b1 > b0 ? (long)(a1 - a0) * (b1 - b0) : 0;
                if (in * 10 >= (long)(x1 - x0) * (y1 - y0) * 9) pose[i] = 1;
            }
        }
    }
    /* lignes horizontales (le GPU les trace en points 1 x 1, à la suite) d'au moins la moitié de la largeur : le point
     * au bord est prolongé dans la marge (ligne rouge du classement des résultats) */
    for (int i = 0; i < n;) {
        #define PX1(k) (rp[k].kind == 1 && !rp[k].textured && rp[k].w == 1 && rp[k].h == 1)
        if (!PX1(i)) { i++; continue; }
        int j = i + 1, s = 0;
        while (j < n && PX1(j) && bx[j].y0 == bx[i].y0) { int dx = bx[j].x0 - bx[j - 1].x0; if ((dx != 1 && dx != -1) || (s && dx != s)) break; s = dx; j++; }
        #undef PX1
        if (j - i >= w / 2) for (int k = i; k < j; k++) if (cls[k] != C_DROP) { if (bx[k].x0 <= 0) ext[k] |= 1; if (bx[k].x1 >= w) ext[k] |= 2; }
        i = j;
    }
    /* 3. primitives cachées : dessinées avant un fond opaque qui les recouvre entièrement (restes d'une transition,
     *    carreaux sous d'autres carreaux) ; le jeu ne les montre pas, elles ne doivent pas réapparaître une fois le fond
     *    dessiné à part. Masque de ce que le fond recouvre, parcouru de la dernière primitive à la première. */
    {
        u8 *mask = calloc((size_t)w * h, 1);
        if (mask) {
            for (int i = n - 1; i >= 0; i--) {
                int x0 = bx[i].x0 < 0 ? 0 : bx[i].x0, x1 = bx[i].x1 > w ? w : bx[i].x1, y0 = bx[i].y0 < 0 ? 0 : bx[i].y0, y1 = bx[i].y1 > h ? h : bx[i].y1;
                if (x0 >= x1 || y0 >= y1) continue;
                if (cls[i] == C_BG) { if (!rp[i].semi && rp[i].kind != 2) for (int y = y0; y < y1; y++) memset(mask + (size_t)y * w + x0, 1, (size_t)(x1 - x0)); }
                else if (cls[i] == C_FG) {
                    int hid = 1;
                    for (int y = y0; y < y1 && hid; y++) for (int x = x0; x < x1; x++) if (!mask[(size_t)y * w + x]) { hid = 0; break; }
                    if (hid) cls[i] = C_DROP;
                }
            }
            free(mask);
        }
    }
    /* 4. le reste : groupes par proximité (boîtes à 1 pixel près) ; un groupe presque pleine largeur fait partie du
     *    fond : ses membres qui touchent un bord sont du fond de base (prolongés), les autres (TV, panneaux, titres,
     *    personnage) sont dessinés après les marges et n'y entrent pas */
    int nf = 0; for (int i = 0; i < n; i++) nf += cls[i] == C_FG;
    /* deux passes : d'abord les grands éléments entre eux, puis les petits (texte, curseur, flèche, polygones d'un
     * personnage), qui se rattachent à un groupe mais ne relient jamais deux groupes de grands éléments : un libellé
     * qui apparaît entre le titre et le portrait collé au bord (« PANTS » de l'écran WEAR) ne doit pas en faire un groupe
     * pleine largeur, sinon le portrait quitte le bord d'une image à l'autre */
    u8 *big = malloc((size_t)n * 2), *gbig = big + n;   /* big : l'élément ; gbig[racine] : le groupe en contient un */
    if (nf <= 3000 && big) {
        for (int i = 0; i < n; i++) gbig[i] = big[i] = (u8)((bx[i].x1 - bx[i].x0) * (bx[i].y1 - bx[i].y0) >= 32 * 32);
        for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < n; i++) if (cls[i] == C_FG) for (int j = i + 1; j < n; j++) if (cls[j] == C_FG && (pass ? !big[i] || !big[j] : big[i] && big[j])) {
            if (pose[i] != pose[j]) continue;           /* posé sur le coin du décor : groupe à part (2c) */
            int ri = uf_find(i), rj = uf_find(j); if (ri == rj) continue;
            if (!(bx[i].x0 <= bx[j].x1 + 1 && bx[j].x0 <= bx[i].x1 + 1 && bx[i].y0 <= bx[j].y1 + 1 && bx[j].y0 <= bx[i].y1 + 1)) continue;
            /* deux grands éléments seulement posés l'un sur l'autre (bord à bord en hauteur) : reliés s'ils sont deux
             * morceaux d'une même image (même page de texture, même palette), pas l'étiquette du groupe de l'écran BOARD
             * posée juste sous l'immeuble du fond (côte à côte, les morceaux d'un sol restent reliés) */
            if (!pass && (bx[i].y1 <= bx[j].y0 || bx[j].y1 <= bx[i].y0)
                && (rp[i].st.pg_x != rp[j].st.pg_x || rp[i].st.pg_y != rp[j].st.pg_y || rp[i].st.clut_x != rp[j].st.clut_x || rp[i].st.clut_y != rp[j].st.clut_y)) continue;
            if (pass && gbig[ri] && gbig[rj]) continue;
            u8 bb = gbig[ri] | gbig[rj]; uf_join(i, j); gbig[uf_find(i)] = bb;
        }
    }
    free(pose);
    Box *cb = malloc(sizeof *cb * n); int *cd = malloc(sizeof *cd * n);
    if (!cb || !cd || !big) { free(bx); free(cb); free(cd); free(big); return 0; }
    /* le groupe suit un bord si l'un de ses grands éléments le touche : une petite flèche qui glisse depuis le bord (▶
     * du classement) n'emmène pas le tableau avec elle, et reste elle-même à sa place, à côté de son libellé */
    u8 *eL = gbig, *eR = big;                         /* (réutilisés : par racine, après la mise en groupes) */
    { u8 *bg2 = malloc(n); if (!bg2) { free(bx); free(cb); free(cd); free(big); return 0; }
      for (int i = 0; i < n; i++) bg2[i] = (u8)((bx[i].x1 - bx[i].x0) * (bx[i].y1 - bx[i].y0) >= 32 * 32);
      memset(eL, 0, n); memset(eR, 0, n);
      for (int i = 0; i < n; i++) if (cls[i] == C_FG && bg2[i]) { int r = uf_find(i); if (bx[i].x0 <= 1) eL[r] = 1; if (bx[i].x1 >= w - 1) eR[r] = 1; }
      free(bg2); }
    for (int i = 0; i < n; i++) { cb[i].x0 = 1 << 29; cb[i].y0 = 1 << 29; cb[i].x1 = -(1 << 29); cb[i].y1 = -(1 << 29); cd[i] = 0; }
    for (int i = 0; i < n; i++) if (cls[i] == C_FG) { int r = uf_find(i); Box *c = &cb[r];
        if (bx[i].x0 < c->x0) c->x0 = bx[i].x0; if (bx[i].x1 > c->x1) c->x1 = bx[i].x1; if (bx[i].y0 < c->y0) c->y0 = bx[i].y0; if (bx[i].y1 > c->y1) c->y1 = bx[i].y1; }
    for (int i = 0; i < n; i++) if (cls[i] == C_FG && uf_find(i) == i) {
        Box *c = &cb[i]; int cw = c->x1 - c->x0;
        if (cw >= w * 9 / 10) { cd[i] = 1 << 30; continue; }                     /* pleine largeur : fond */
        int left = c->x0 <= 1 && eL[i], right = c->x1 >= w - 1 && eR[i], d = 0;
        if (large_ecart == 1) d = left && !right ? -M : right && !left ? M : 0;
        else if (large_ecart == 2) {
            double a = c->x1 < w / 2 ? c->x0 : c->x0 > w / 2 ? c->x1 : (c->x0 + c->x1) / 2.0;
            d = (int)floor((a - w / 2.0) * (2.0 * M / w) + 0.5);
        }
        cd[i] = d;
    }
    free(big);
    /* groupe pleine largeur : ses grands membres qui touchent un bord sont du fond (prolongé) ; un petit (flèche,
     * curseur) jamais : la marge serait faite de ses morceaux */
    for (int i = 0; i < n; i++) if (cls[i] == C_FG && cd[uf_find(i)] == 1 << 30) cls[i] = (bx[i].x0 <= 1 || bx[i].x1 >= w - 1) && (bx[i].x1 - bx[i].x0) * (bx[i].y1 - bx[i].y0) >= 32 * 32 && !shard(&rp[i]) ? C_BG : C_MID;
    /* ... sauf un élément posé PAR-DESSUS le fond déjà dessiné (la moitié de sa boîte sur des morceaux de fond dessinés
     * avant lui) et qui ne va pas d'un bord à l'autre : le panneau BOARD PARK de l'écran des modes, agrandi quand
     * il est choisi, touche le bord gauche ; pris pour du fond, la marge était faite de ses morceaux (traînée de lettres
     * et bande orange jusqu'au bord). Il est dessiné à son rang, sa partie hors de l'écran 4:3 montrée telle quelle. */
    for (int i = 0; i < n; i++) {
        if (cls[i] != C_BG || grp[i] >= 0 || rp[i].kind > 1 || !rp[i].textured) continue;
        if (bx[i].x0 <= 1 && bx[i].x1 >= w - 1) continue;   /* sol, ciel : d'un bord à l'autre */
        int x0 = bx[i].x0 < 0 ? 0 : bx[i].x0, x1 = bx[i].x1 > w ? w : bx[i].x1, y0 = bx[i].y0 < 0 ? 0 : bx[i].y0, y1 = bx[i].y1 > h ? h : bx[i].y1;
        if (x1 <= x0 || y1 <= y0) continue;
        long dessous = 0;                                 /* surface couverte par du fond dessiné avant (boîtes, recouvrements comptés une fois au plus par ligne de carreaux) */
        for (int j = 0; j < i; j++) {
            if (cls[j] != C_BG || rp[j].kind > 1) continue;
            int a0 = bx[j].x0 > x0 ? bx[j].x0 : x0, a1 = bx[j].x1 < x1 ? bx[j].x1 : x1, b0 = bx[j].y0 > y0 ? bx[j].y0 : y0, b1 = bx[j].y1 < y1 ? bx[j].y1 : y1;
            if (a1 > a0 && b1 > b0) dessous += (long)(a1 - a0) * (b1 - b0);
        }
        if (dessous * 2 < (long)(x1 - x0) * (y1 - y0)) continue;
        /* et un élément agrandi ou réduit (sa texture n'est pas posée texel pour texel : panneau qui grossit quand il est
         * choisi), pas un morceau d'image du fond posé tel quel au bas des carreaux (le sol de l'écran des modes, 1:1,
         * recouvre leur dernière rangée et a lui aussi beaucoup de texels transparents : son bord de neige) */
        int u0 = 255, u1 = 0;
        if (rp[i].kind == 1) { u0 = 0; u1 = rp[i].w - 1; }
        else for (int k = 0; k < 3; k++) { int u = rp[i].v[k].u; if (u < u0) u0 = u; if (u > u1) u1 = u; }
        int uw = u1 - u0 + 1, bw = bx[i].x1 - bx[i].x0;
        if (uw > 0 && (bw * 10 > uw * 12 || bw * 12 < uw * 10)) cls[i] = C_MID;
    }
    /* déplacement par élément, avec mémoire : un élément déplacé à l'image précédente (même texture, même place) garde son
     * déplacement tant qu'il reste là, même si un élément de passage le relie à d'autres (lettres du rideau de
     * transition entre BOARDER et WEAR, libellé qui apparaît) en un groupe pleine largeur : le portrait collé au bord ne
     * fait pas d'aller-retour. (Un groupe ordinaire décide seul : une erreur passagère ne se fige pas.) */
    static int mem_M = -1, mem_e = -1; if (M != mem_M || large_ecart != mem_e) { n_mem = 0; mem_M = M; mem_e = large_ecart; }
    int *de = malloc(sizeof *de * n);
    if (!de) { free(bx); free(cb); free(cd); return 0; }
    for (int i = 0; i < n; i++) {
        de[i] = cls[i] == C_FG ? cd[uf_find(i)] : 0;
        if (cls[i] == C_DROP || grp[i] >= 0 || rp[i].kind == 2 || !n_mem) continue;
        if (cls[i] != C_BG && cls[i] != C_MID) continue;   /* seulement contre un groupe pleine largeur de passage */
        u64 k = mem_key(&rp[i]); int a = 0, b = n_mem;
        while (a < b) { int m = (a + b) / 2; if (mem[m].k < k) a = m + 1; else b = m; }
        if (a < n_mem && mem[a].k == k && mem[a].d != de[i]) { de[i] = mem[a].d; cls[i] = C_FG; }
    }
    {   int nm2 = 0;                                   /* mémoire pour l'image suivante : les éléments déplacés */
        for (int i = 0; i < n; i++) if (cls[i] == C_FG && de[i] != 0) nm2++;
        if (nm2 > mem_cap) { free(mem); mem = malloc(sizeof *mem * nm2); mem_cap = mem ? nm2 : 0; }
        n_mem = 0;
        if (mem) for (int i = 0; i < n; i++) if (cls[i] == C_FG && de[i] != 0) { mem[n_mem].k = mem_key(&rp[i]); mem[n_mem].d = de[i]; n_mem++; }
        qsort(mem, (size_t)n_mem, sizeof *mem, mem_cmp); }
    static int dbg = -1; if (dbg < 0) dbg = getenv("LARGE_DEBUG") != 0;
    if (dbg) {                                         /* mise au point : classes et déplacements */
        static int once, dn = -1; if (dn < 0) dn = getenv("LARGE_DEBUG_N") ? atoi(getenv("LARGE_DEBUG_N")) : 0; if (dn > 99999) fprintf(stderr, "appel %d n=%d\n", once, n); if (once == dn) fprintf(stderr, "ecran %d,%d %dx%d\n", ox, oy, w, h); if (once++ == dn) for (int i = 0; i < n; i++) fprintf(stderr, "%3d k%d tex%d semi%d box=(%d,%d)-(%d,%d) cls=%d grp=%d d=%d pg=%d,%d clut=%d,%d uv=%d,%d rot=%d dep=%d\n", i, rp[i].kind, rp[i].textured, rp[i].semi, bx[i].x0, bx[i].y0, bx[i].x1, bx[i].y1, cls[i], grp[i], de[i], rp[i].st.pg_x, rp[i].st.pg_y, rp[i].st.clut_x, rp[i].st.clut_y, rp[i].v[0].u, rp[i].v[0].v, shard(&rp[i]), rp[i].st.pg_depth);
    }
    /* 5. copie de travail : coordonnées du tampon (écran x -> M + x, y -> y), déplacements, zone de dessin coupée à
     *    l'écran 4:3 (sauf les extensions) ; carreaux ajoutés juste après leur original. Deux listes : fond de base
     *    wk[0..nb), puis, dans l'ordre du jeu, le fond sans effet sur les marges et les éléments wk[nb..nb+nm+nfg).
     *    Le fond de base est dessiné avant tout le reste : un élément que le jeu dessine AVANT un morceau de ce fond, qui
     *    le cache en partie (lettres qui défilent derrière le mur et le sol de l'écran des modes), ressortirait. Ce
     *    morceau de fond est donc redessiné une seconde fois, à sa place dans l'ordre du jeu, coupé à l'écran 4:3
     *    (sauf si un élément déplacé vers un bord, dessiné avant lui, se retrouve dessous) */
    int need = 2 * n + 16;
    u8 *re = calloc((size_t)n, 1);
    if (re && n <= 4000) for (int j = 0; j < n; j++) {
        if (cls[j] != C_BG || rp[j].semi || rp[j].kind > 1) continue;
        int x0 = bx[j].x0 < 0 ? 0 : bx[j].x0, x1 = bx[j].x1 > w ? w : bx[j].x1, y0 = bx[j].y0 < 0 ? 0 : bx[j].y0, y1 = bx[j].y1 > h ? h : bx[j].y1, hit = 0, bad = 0;
        if (x0 >= x1 || y0 >= y1) continue;
        for (int i = 0; i < j && !bad; i++) {
            if (cls[i] != C_MID && cls[i] != C_FG) continue;
            int d = cls[i] == C_FG ? de[i] : 0;
            if (bx[i].x0 + d < x1 && bx[i].x1 + d > x0 && bx[i].y0 < y1 && bx[i].y1 > y0) { if (d) bad = 1; else hit = 1; }
        }
        re[j] = (u8)(hit && !bad);
    }
    for (int i = 0; i < n; i++) if (grp[i] >= 0) need += 2 * (M / (bx[i].x1 - bx[i].x0) + 2);
    if (wk_cap < need) { free(wk); wk = malloc(sizeof *wk * need); wk_cap = wk ? need : 0; if (!wk) { free(bx); free(cb); free(cd); free(de); free(re); return 0; } }
    int nb = 0, nm = 0, nfg = 0;
    /* images du fond (pas des carreaux) coupées par un bord de l'écran : sur leurs lignes, la marge de ce côté continue
     * l'image plutôt que les carreaux qu'elle recouvre (porte sombre en haut à droite du garage, sol de neige) */
    Cut cut[64]; int ncut = 0;
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < n; i++) {
        if (pass == 1 && cls[i] == C_BG && re && re[i]) {   /* morceau de fond redessiné à son rang */
            Prim q = rp[i]; shift(&q, M - ox, -oy);
            if (q.st.cx1 < M) q.st.cx1 = M; if (q.st.cx2 > M + w - 1) q.st.cx2 = M + w - 1;
            if (q.st.cy1 < 0) q.st.cy1 = 0; if (q.st.cy2 > h - 1) q.st.cy2 = h - 1;
            clipclamp(&q); wk[nb + nm++ + nfg] = q; continue;
        }
        if (pass == 0 ? cls[i] != C_BG : cls[i] != C_MID && cls[i] != C_FG) continue;
        Prim q = rp[i];
        int d = cls[i] == C_FG ? de[i] : 0;
        shift(&q, M - ox + d, -oy);
        /* zone de dessin : l'écran 4:3 (déplacé de d pour un élément déplacé), sauf une primitive qui chevauche
         * l'ancien bord de plus d'un pixel : sa partie cachée (le reste d'un sprite coupé par l'écran) est montrée */
        int crossl = bx[i].x0 < -1 && bx[i].x1 > 1, crossr = bx[i].x1 > w + 1 && bx[i].x0 < w - 1;
        if (!crossl && q.st.cx1 < M + d) q.st.cx1 = M + d; if (!crossr && q.st.cx2 > M + w - 1 + d) q.st.cx2 = M + w - 1 + d;
        if (crossl) q.st.cx1 = 0; if (crossr) q.st.cx2 = Wd - 1;
        if (q.st.cy1 < 0) q.st.cy1 = 0; if (q.st.cy2 > h - 1) q.st.cy2 = h - 1;
        if (ext[i] && !d && q.kind == 0 && !q.textured && grp[i] < 0) {   /* aplat / dégradé : sommets du bord poussés */
            int l = ext[i] & 1, r = ext[i] & 2, xl = M + (bx[i].x0 > 0 ? bx[i].x0 : 0) + 1, xr = M + (bx[i].x1 < w ? bx[i].x1 : w) - 2;
            for (int k = 0; k < 3; k++) {
                if (l && q.v[k].x <= xl) { q.v[k].x = 0; q.v[k].fx = 0; }
                if (r && q.v[k].x >= xr) { q.v[k].x = Wd; q.v[k].fx = Wd * FP; }
            }
            if (!gpu_tri_setup(&q)) continue;
            if (l) q.st.cx1 = 0; if (r) q.st.cx2 = Wd - 1;
        } else if (ext[i] && !d && q.kind == 1 && !q.textured) {
            int l = ext[i] & 1, r = ext[i] & 2;
            if (l) { q.w += q.v[0].x; q.v[0].x = 0; q.v[0].fx = 0; q.st.cx1 = 0; }
            if (r) { q.w = Wd - q.v[0].x; q.st.cx2 = Wd - 1; }
        } else if (cls[i] == C_BG && q.kind == 2) {                       /* remplissage : ramené à l'écran (le jeu efface tantôt l'une,
                                                                           * tantôt l'autre de ses deux images : même dessin, même empreinte) */
            int x0 = q.v[0].x < M ? M : q.v[0].x, y0 = q.v[0].y < 0 ? 0 : q.v[0].y, x1 = q.v[0].x + q.w > M + w ? M + w : q.v[0].x + q.w, y1 = q.v[0].y + q.h > h ? h : q.v[0].y + q.h;
            if (x1 <= x0 || y1 <= y0) continue;
            q.v[0].x = x0; q.v[0].y = y0; q.v[0].fx = x0 * FP; q.v[0].fy = y0 * FP; q.w = x1 - x0; q.h = y1 - y0; q.st.cx1 = 0; q.st.cx2 = Wd - 1;
            q.minx = x0; q.maxx = x1; q.miny = y0; q.maxy = y1;
        }
        clipclamp(&q);
        if (pass == 0) wk[nb++] = q; else if (cls[i] == C_MID) wk[nb + nm++ + nfg] = q; else wk[nb + nm + nfg++] = q;
        if (cls[i] == C_BG && q.textured && !q.semi && q.kind <= 1 && grp[i] < 0 && ncut < 64) {
            if (bx[i].x0 <= 1 && !crossl) ncut = add_cuts(cut, ncut, &rp[i], ox, oy, 0, w, h, bx[i].y0, bx[i].y1, vr);
            if (bx[i].x1 >= w - 1 && !crossr) ncut = add_cuts(cut, ncut, &rp[i], ox, oy, 1, w, h, bx[i].y0, bx[i].y1, vr);
        }
        if (grp[i] >= 0) {                             /* carreau : répété vers le bord qu'il touche s'il est le dernier de sa ligne */
            int bw = bx[i].x1 - bx[i].x0, hasl = 0, hasr = 0;
            for (int j = 0; j < n; j++) if (j != i && grp[j] == grp[i] && bx[j].y0 == bx[i].y0) { if (bx[j].x0 == bx[i].x0 - bw) hasl = 1; if (bx[j].x0 == bx[i].x0 + bw) hasr = 1; }
            for (int k = 1; !hasl && bx[i].x0 - k * bw + bw > -M && nb < need; k++) { Prim c = q; shift(&c, -k * bw, 0); c.st.cx1 = 0; c.st.cx2 = Wd - 1; clipclamp(&c); wk[nb++] = c; }
            for (int k = 1; !hasr && bx[i].x0 + k * bw < w + M && nb < need; k++) { Prim c = q; shift(&c, k * bw, 0); c.st.cx1 = 0; c.st.cx2 = Wd - 1; clipclamp(&c); wk[nb++] = c; }
        }
    }
    free(bx); free(cb); free(cd); free(de); free(re);
    /* 6. rendu : fond de base, marges (carreaux déjà posés, le reste synthétisé), puis le fond sans effet sur les marges
     * et les éléments. Le fond de base prolongé est la partie chère et ne change presque jamais d'une image à l'autre
     * dans un menu : il est gardé avec l'empreinte de ce qui le produit et repris tel quel tant qu'elle tient */
    int st = 1024 * S; double t0 = now_ms();
    u64 hh = 0xcbf29ce484222325ull ^ (u64)nb << 32 ^ (u64)ncut << 48 ^ (u64)(S | M << 4 | w << 14 | h << 24);
    for (int i = 0; i < nb; i++) hh = prim_hash(&wk[i], hh);
    u64 hp = hh;
    hh = fnv(cut, sizeof *cut * ncut, hh); u64 hc = hh; hh = vram_hash(vr, wk, nb, hh);
    { static int dbg2 = -1, nfr; if (dbg2 < 0) dbg2 = getenv("LARGE_DEBUG") && atoi(getenv("LARGE_DEBUG")) >= 2;
      if (dbg2 && nfr++ < 3) { fprintf(stderr, "== image %d : nb=%d nm=%d nfg=%d ncut=%d hp=%llx hc=%llx hv=%llx (n=%d)\n", nfr, nb, nm, nfg, ncut, (unsigned long long)hp, (unsigned long long)hc, (unsigned long long)hh, n);
        for (int i = 0; i < nb; i++) { const Prim *q = &wk[i]; fprintf(stderr, "  b%3d k%d tex%d semi%d x=%d..%d y=%d..%d pg=%d,%d clut=%d,%d uv=%d,%d col=%d,%d,%d clip=%d..%d h=%llx\n", i, q->kind, q->textured, q->semi, q->minx, q->maxx, q->miny, q->maxy, q->st.pg_x, q->st.pg_y, q->st.clut_x, q->st.clut_y, q->v[0].u, q->v[0].v, q->v[0].r, q->v[0].g, q->v[0].b, q->st.cx1, q->st.cx2, (unsigned long long)prim_hash(q, 0)); }
        for (int c = 0; c < ncut; c++) fprintf(stderr, "  cut side%d %d..%d\n", cut[c].side, cut[c].y0, cut[c].y1); } }
    ph[5] += now_ms() - t0; t0 = now_ms();
    size_t rowb = (size_t)Wd * S * 2;
    if (!wbg || bg_rows != h * S || bg_cols != Wd * S || hh != bg_hash) {
        for (int Y = 0; Y < h * S; Y++) { u16 *row = wb + (size_t)Y * st; for (int X = 0; X < Wd * S; X++) row[X] = SENT; }
        ph[0] += now_ms() - t0; t0 = now_ms();
        gpu_render_into(wk, nb, wb, vr);
        ph[1] += now_ms() - t0; t0 = now_ms();
        for (int c = 0; c < ncut; c++) {
            int y0 = cut[c].y0 < 0 ? 0 : cut[c].y0, y1 = cut[c].y1 > h ? h : cut[c].y1, x0 = cut[c].side ? (M + w) * S : 0, x1 = cut[c].side ? Wd * S : M * S;
            for (int Y = y0 * S; Y < y1 * S; Y++) { u16 *row = wb + (size_t)Y * st; for (int X = x0; X < x1; X++) row[X] = SENT; }
        }
        black_margins(S, M, w, h, Wd);   /* fond noir : marge noire (écran de chargement redessiné par le jeu) */
        synth_margins(S, M, w, h, Wd, KB);
        if (!wbg || bg_rows * (size_t)bg_cols < (size_t)h * S * Wd * S) { free(wbg); wbg = malloc((size_t)h * S * rowb); }
        if (wbg) { for (int Y = 0; Y < h * S; Y++) memcpy(wbg + (size_t)Y * Wd * S, wb + (size_t)Y * st, rowb); bg_hash = hh; }
        bg_rows = wbg ? h * S : 0; bg_cols = Wd * S;
        ph[2] += now_ms() - t0; t0 = now_ms();
    } else {
        for (int Y = 0; Y < h * S; Y++) memcpy(wb + (size_t)Y * st, wbg + (size_t)Y * Wd * S, rowb);   /* fond repris */
        ph[0] += now_ms() - t0; t0 = now_ms();
    }
    gpu_render_into(wk + nb, nm + nfg, wb, vr);
    ph[3] += now_ms() - t0;
    return 1;
}

/* ------------------------------------------------------------------ l'image, à partir des pixels seulement */
static void wide_pixels(const u16 *src, int Ssrc, int ox, int oy, int w, int h, int M, int S) {
    int st = 1024 * S, Wd = w + 2 * M; bg_hash = 0; bg_rows = 0;   /* le fond gardé ne vaut plus */
    for (int Y = 0; Y < h * S; Y++) {
        u16 *row = wb + (size_t)Y * st;
        for (int X = 0; X < M * S; X++) row[X] = SENT;
        for (int X = (M + w) * S; X < Wd * S; X++) row[X] = SENT;
        const u16 *s = src + (size_t)((oy * Ssrc + Y * Ssrc / S) % (512 * Ssrc)) * (1024 * Ssrc);
        for (int X = 0; X < w * S; X++) row[M * S + X] = s[(ox * Ssrc + X * Ssrc / S) % (1024 * Ssrc)];
    }
    black_margins(S, M, w, h, Wd);       /* fond noir : marges noires (même règle qu'avec les primitives) */
    synth_margins(S, M, w, h, Wd, 12);   /* sans primitives on ignore ce qui est fond ou élément : bande étroite, au ras du bord */
}

static u32 *cv_fb; static const u16 *cv_src; static int cv_Ssrc, cv_ox, cv_oy, cv_w, cv_h, cv_M, cv_S;
static void convert_part(int t, int N) {
    int S = cv_S, M = cv_M, w = cv_w, Wd = w + 2 * M, Ssrc = cv_Ssrc, st = 1024 * S;
    for (int Y = t; Y < cv_h * S; Y += N) {
        const u16 *row = wb + (size_t)Y * st; u32 *o = cv_fb + (size_t)Y * Wd * S;
        const u16 *s = cv_src + (size_t)((cv_oy * Ssrc + Y * Ssrc / S) % (512 * Ssrc)) * (1024 * Ssrc);
        for (int X = 0; X < Wd * S; X++) {
            u16 c = row[X] & 0x7fff;
            if (c == SENT && X >= M * S && X < (M + w) * S) c = s[(cv_ox * Ssrc + (X - M * S) * Ssrc / S) % (1024 * Ssrc)] & 0x7fff;
            o[X] = c15[c];
        }
    }
}

int large_grab(u32 *fb, int *fbw, int *fbh, size_t fb_max) {
    int ox, oy, w, h, is24; gpu_display_rect(&ox, &oy, &w, &h, &is24);
    if (w <= 0 || is24) return 0;
    const u16 *garde = 0;                          /* juste après F9 : image agrandie de l'essai (gpu.c, gpu_garde) */
    if (gpu_hvram) { int gx, gy; if (gpu_garde(&garde, &gx, &gy, w, h)) { ox = gx; oy = gy; } else garde = 0; }
    if (h > 576) h = 576;
    int S = gpu_scale, M = (int)((h * 16.0 / 9 - w) / 2 + 0.5);
    if (M < 8 || S < 1 || S > 4) return 0;
    int Wd = w + 2 * M;
    if ((size_t)Wd * S * h * S > fb_max || Wd * S > 1024 * S) return 0;
    int key = (int)((u32)(S | large_ecart << 3 | gpu_hd2d << 5 | gpu_hdtex << 6) * 2654435761u ^ (u32)w * 40503u ^ (u32)h * 2246822519u ^ (u32)M * 3266489917u);
    if (c_valid && c_fb == fb && c_flips == gpu_flips && c_key == key && *fbw == Wd * S && *fbh == h * S) return 1;   /* fb l'a déjà */
    double t0 = now_ms();
    if (!wb || wb_S != S) { free(wb); wb = malloc((size_t)1024 * S * 512 * S * 2); wb_S = wb ? S : 0; if (!wb) return 0; }
    if (!c15[0x7fff]) for (u32 c = 0; c < 32768; c++) c15[c] = (c & 31) << 19 | ((c >> 5) & 31) << 11 | ((c >> 10) & 31) << 3;
    const Prim *rp; int n, dx, dy; const u16 *vr;
    int prims = gpu_last_rec(&rp, &n, &vr, &dx, &dy) && dx == ox && dy == oy && n <= 16384 && wide_prims(rp, n, ox, oy, w, h, M, S, vr);
    const u16 *src = garde ? garde : gpu_hvram ? gpu_hvram : gpu_vram; int Ssrc = gpu_hvram ? S : 1;
    if (prims) {
        /* les primitives redessinées doivent redonner l'image du jeu au centre : carrés de 8 x 8 pixels d'origine noirs
         * d'un côté et clairs de l'autre, contre l'image du jeu en x1 (toujours à jour, même en mode fluide ; textes et
         * textures redessinés, éclairage n'y changent presque rien) */
        int nd = 0, ns = 0;
        for (int by = 0; by + 8 <= h; by += 8) for (int bx = 0; bx + 8 <= w; bx += 8) {
            int sa[3] = { 0, 0, 0 }, sb[3] = { 0, 0, 0 }, k = 0;
            for (int y = by; y < by + 8; y++) for (int x = bx; x < bx + 8; x++) {
                u16 a = wb[(size_t)(y * S + S / 2) * 1024 * S + (M + x) * S + S / 2] & 0x7fff;
                if (a == SENT) continue;
                u16 b = gpu_vram[(size_t)((oy + y) % 512) * 1024 + (ox + x) % 1024] & 0x7fff;
                sa[0] += a & 31; sa[1] += a >> 5 & 31; sa[2] += a >> 10; sb[0] += b & 31; sb[1] += b >> 5 & 31; sb[2] += b >> 10; k++;
            }
            if (k < 32) continue;
            ns++;
            int la = sa[0] + sa[1] + sa[2], lb = sb[0] + sb[1] + sb[2];   /* noir d'un côté, clair de l'autre */
            if ((lb <= 2 * k && la >= 12 * k) || (la <= 2 * k && lb >= 12 * k)) nd++;
        }
        static int dbgm = -1; if (dbgm < 0) dbgm = getenv("LARGE_DEBUG") && atoi(getenv("LARGE_DEBUG")) >= 2;
        if (dbgm) fprintf(stderr, "large : écart centre %d/%d\n", nd, ns);
        /* sinon le jeu a écrit dans l'image sans primitive (début de la transition « éclats » de l'écran des modes) :
         * l'image du jeu telle quelle entre deux marges noires, comme en 4:3 */
        if (nd * 10 > ns) {
            for (int Y = 0; Y < h * S; Y++) { u16 *row = wb + (size_t)Y * 1024 * S;
                for (int X = 0; X < Wd * S; X++) row[X] = X < M * S || X >= (M + w) * S ? 0 : SENT; }
            bg_hash = 0; bg_rows = 0; prims = 0; gpu_hv_refresh(); src = garde ? garde : gpu_hvram ? gpu_hvram : gpu_vram;
        }
    }
    else {
        /* image sans primitives (écran de chargement posé en mémoire vidéo) : en mode fluide, l'image agrandie n'est plus
         * dessinée à chaque image du jeu (gpu.c, rec_flip : périmée) ; elle est refaite d'abord depuis la mémoire vidéo
         * d'origine, comme grab le fait en 4:3. Sinon le « Now Loading » de la démo lancée depuis l'écran titre restait
         * noir en 16:9 x2..x4 (la musique partait, l'image non). */
        gpu_hv_refresh(); src = garde ? garde : gpu_hvram ? gpu_hvram : gpu_vram;
        wide_pixels(src, Ssrc, ox, oy, w, h, M, S);
    }
    /* conversion (sur tous les cœurs) ; un pixel du centre jamais dessiné (trou) prend celui de la vraie image */
    double t1 = now_ms();
    cv_fb = fb; cv_src = src; cv_Ssrc = Ssrc; cv_ox = ox; cv_oy = oy; cv_w = w; cv_h = h; cv_M = M; cv_S = S;
    gpu_parallel(convert_part);
    ph[4] += now_ms() - t1;
    *fbw = Wd * S; *fbh = h * S;
    c_valid = prims; c_flips = gpu_flips; c_key = key; c_fb = fb;
    cost10 = (int)((now_ms() - t0) * 10 + 0.5);
    static int dbg = -1, nc; static double tc; if (dbg < 0) dbg = getenv("LARGE_DEBUG") != 0;
    if (dbg && (tc += cost10 / 10.0, ++nc % 100 == 0)) fprintf(stderr, "large : %d images recomposées, %.2f ms en moyenne (x%d, %d x %d) ; par phase : vide %.2f fond %.2f marges %.2f éléments %.2f conversion %.2f (empreinte %.2f)\n", nc, tc / nc, S, Wd, h, ph[0] / nc, ph[1] / nc, ph[2] / nc, ph[3] / nc, ph[4] / nc, ph[5] / nc);
    return 1;
}
