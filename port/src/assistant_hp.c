/* Assistant du Half-pipe (menu F1, onglet JEU, ligne « Assistant du Half-pipe (pause) » ; actif par défaut ; .ini :
 * assistant_half_pipe=0/1). Pendant la pause du Half-pipe (START), un panneau en bas de l'image explique les cinq notes
 * des juges avec leurs valeurs du moment, ce qui manque pour 37,6 (le total qui débloque Gray) et conseille le prochain
 * saut. Rien ne change dans le jeu (empreinte --hash identique) : le panneau lit la mémoire, dessiné à la taille de la
 * fenêtre comme les sous-titres (soustitres.c).
 *
 * Notation du jeu (HP.BIN, voir game/hp_b.c) :
 *  - un saut n'est noté que s'il franchit en l'air un tronçon du bord de la paroi (faces de collision de type 51) pas
 *    encore franchi (hp_zone_jump_entry : drapeau rider +2352) ; à la réception la fiche du saut (HP_SCORE_A) s'ajoute
 *    alors à la fiche du passage (HP_SCORE_B) et HP_RUN compte un saut noté de plus ;
 *  - fiche (s16) : +0 points des sauts sans vrille (figures, bonus de tenue, hauteur), +2 points des sauts avec vrille
 *    (vrilles 360 = 100, 540 = 200..., figures), +4 saltos (x 400) et vrille + salto, +6 hauteur (0..25 par saut, 25
 *    à 99 % de la hauteur de référence, + un petit bonus), +8 pénalités de réception ; octets +12..+15 : même sorte de
 *    saut que le précédent (sans vrille, vrille, salto, vrille + salto) ;
 *  - la même figure que le saut précédent ne compte que pour 80 % ; une 2e figure dans le même saut vaut x 1,5 ;
 *  - notes en dixièmes (calcul de 0x8006A5C4) : STANDARD = +0 / 20, AMPLITUDE = +6 / 8, ROTATION = (min(+2, 7000)
 *    + +4) / 95, RÉCEPTION = 10 par saut noté moins +8, TECHNIQUE = moyenne des quatre autres moins 3 par répétition ;
 *    chacune plafonnée à 100 (10,0).
 * Les noms des figures, leurs points et les touches sont lus dans le jeu (rien n'est recopié ici). */
#include "psx.h"
#include "menu.h"
#include <windows.h>
#include <string.h>
#include <stdio.h>

#define OVL_HP_       4                 /* main.c, race_ovl : HP.BIN */
#define SOUND_MUTE    0x80047C08u       /* u16 (exe) : non nul pendant la pause */
#define HP_RIDERS     0x8009BC58u       /* u32[] : riders (le 1er : joueur) */
#define HP_KEYMAP     0x80099830u       /* u16[16] : boutons des commandes */
#define HP_RUN        0x8009AC48u       /* s16 : sauts notés */
#define HP_SCORE_B    0x8009AC5Cu       /* fiche du passage */
#define TRICK_POINTS  0x80093D80u       /* s32[13] : points des figures */
#define TRICK_NAMES   0x80093F48u       /* char *[13] : noms des figures */
#define GRAY          376               /* total (dixièmes) qui débloque Gray */

/* commandes des 13 figures (hp_a.c, COMBOS : indices dans HP_KEYMAP) */
static const signed char CMD[13][3] = {
    { 13, -1, -1 }, { 13, 14, -1 }, { 0, 11, -1 }, { 0, 12, -1 }, { 1, 11, -1 }, { 1, 12, -1 }, { 1, 14, -1 },
    { 0, 11, 14 }, { 0, 12, 14 }, { 1, 11, 13 }, { 1, 11, 14 }, { 0, 0, 11 }, { 1, 1, 12 } };

static volatile int ah_ovl = -1;
void assistant_hp_tick(int ovl) { ah_ovl = ovl; }

static const u8 *ram(u32 a) { return P->ram + (a & 0x1FFFFF); }
static int s16_(u32 a) { return *(const short *)ram(a & ~1u); }
static u32 u32_(u32 a) { return *(const u32 *)ram(a & ~3u); }
static int u8_(u32 a) { return *ram(a); }
static int mn(int a, int b) { return a < b ? a : b; }
static int mx(int a, int b) { return a > b ? a : b; }

static const wchar_t *bouton(u16 m) {
    static const struct { u16 m; const wchar_t *n; } B[] = {
        { 0x1000, L"\x2191" }, { 0x4000, L"\x2193" }, { 0x8000, L"\x2190" }, { 0x2000, L"\x2192" },
        { 0x10, L"\x25B3" }, { 0x20, L"\x25CB" }, { 0x40, L"\x2715" }, { 0x80, L"\x25A1" },
        { 0x4, L"L1" }, { 0x8, L"R1" }, { 0x1, L"L2" }, { 0x2, L"R2" } };
    for (unsigned i = 0; i < sizeof B / sizeof *B; i++) if (B[i].m == m) return B[i].n;
    return L"?";
}
/* nom de la figure i (lu dans HP.BIN) */
static void nom_figure(int i, wchar_t *w, int n) {
    u32 p = u32_(TRICK_NAMES + 4 * (u32)i);
    char s[32]; int k = 0;
    if (p >= 0x80090000u && p < 0x800A0000u) while (k < 31 && *ram(p + (u32)k) >= 32 && *ram(p + (u32)k) < 127) { s[k] = (char)*ram(p + (u32)k); k++; }
    s[k] = 0;
    if (!k) snprintf(s, sizeof s, "figure %d", i + 1);
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
}
static void touches_figure(int i, wchar_t *w, int n) {
    w[0] = 0;
    for (int j = 0; j < 3 && CMD[i][j] >= 0; j++) {
        if (j) wcsncat(w, L" ", (size_t)n - wcslen(w) - 1);
        wcsncat(w, bouton((u16)s16_(HP_KEYMAP + 2 * (u32)CMD[i][j])), (size_t)n - wcslen(w) - 1);
    }
}

/* les deux figures qui rapportent le plus, autres que la figure last (et que celle d'avant, pour la 2e) */
static void meilleures(int last, int *a, int *b) {
    *a = *b = -1;
    for (int i = 0; i < 13; i++) {
        if (i == last) continue;
        int p = (int)u32_(TRICK_POINTS + 4 * (u32)i);
        if (*a < 0 || p > (int)u32_(TRICK_POINTS + 4 * (u32)*a)) { *b = *a; *a = i; }
        else if (*b < 0 || p > (int)u32_(TRICK_POINTS + 4 * (u32)*b)) *b = i;
    }
}

int assistant_hp_actif(void) { return cfg.assistant && ah_ovl == OVL_HP_ && *(const u16 *)ram(SOUND_MUTE) != 0; }

/* main.c, render : panneau en bas de l'image (dx, dy, dw, dh) */
void assistant_hp_dessine(HDC dc, int dx, int dy, int dw, int dh) {
    if (!assistant_hp_actif()) return;
    /* notes du jeu */
    int B0 = s16_(HP_SCORE_B), B2 = s16_(HP_SCORE_B + 2), B4 = s16_(HP_SCORE_B + 4), B6 = s16_(HP_SCORE_B + 6);
    int B8 = s16_(HP_SCORE_B + 8), rep = u8_(HP_SCORE_B + 12) + u8_(HP_SCORE_B + 13) + u8_(HP_SCORE_B + 14) + u8_(HP_SCORE_B + 15);
    int run = s16_(HP_RUN);
    int std = mn(B0 / 20, 100), amp = mn(B6 / 8, 100), rot = mn((mn(B2, 7000) + B4) / 95, 100);
    int land = mx(mn(run * 10, 100) - B8, 0);
    int tech = mx(mn((std + amp + rot + land) / 4, 100) - 3 * rep, 0);
    int total = std + amp + land + rot + tech;
    /* dernier saut du joueur : fiche n - 1 (rider +2292, +2350) */
    u32 r = u32_(HP_RIDERS);
    int last = -1, sorte = 0;                     /* sorte : 0 aucun saut, 1 sans vrille, 2 avec vrille ou salto */
    if (r >= 0x80000000u && r < 0x80200000u) {
        int n = s16_(r + 2350);
        u32 h = u32_(r + 2292);
        if (n > 0 && h >= 0x80000000u && h < 0x80200000u) {
            u32 rec = h + 52u * (u32)(n - 1);
            int t = s16_(rec + 28);
            if (t >= 0 && t < 13) last = t;
            if (run > 0) sorte = s16_(rec + 10) || s16_(rec + 12) ? 2 : 1;
        }
    }

    /* textes */
    wchar_t L[12][200]; int nl = 0; COLORREF C[12];
    const COLORREF BLANC = RGB(235, 235, 235), JAUNE = RGB(255, 236, 120), VERT = RGB(120, 235, 140), ORANGE = RGB(255, 170, 70);
#define NOTE(v) (v) / 10, (v) % 10
#define COUL(v) ((v) >= 75 ? VERT : ORANGE)
    if (total >= GRAY) swprintf(L[nl], 200, L"Total %d.%d : 37.6 atteint, Gray sera d\xE9" L"bloqu\xE9 \xE0 l'arriv\xE9" L"e", NOTE(total));
    else swprintf(L[nl], 200, L"Total %d.%d \x2014 il manque %d.%d pour 37.6 (Gray) : 7.5 par note environ", NOTE(total), NOTE(GRAY - total));
    C[nl++] = JAUNE;
    swprintf(L[nl], 200, L"STANDARD %d.%d : sauts sans vrille, points des figures / 20", NOTE(std)); C[nl++] = COUL(std);
    swprintf(L[nl], 200, L"AMPLITUDE %d.%d : hauteur des sauts not\xE9s (25 au plus haut) / 8", NOTE(amp)); C[nl++] = COUL(amp);
    swprintf(L[nl], 200, L"R\xC9" L"CEPTION %d.%d : +1.0 par saut not\xE9 (%d), -%d.%d de r\xE9" L"ceptions de travers", NOTE(land), run, NOTE(B8)); C[nl++] = COUL(land);
    swprintf(L[nl], 200, L"ROTATION %d.%d : sauts avec vrille (360 = 100, 540 = 200...) / 95", NOTE(rot)); C[nl++] = COUL(rot);
    swprintf(L[nl], 200, L"TECHNIQUE %d.%d : moyenne des 4 autres, -0.3 par saut r\xE9" L"p\xE9" L"t\xE9 (%d)", NOTE(tech), rep); C[nl++] = COUL(tech);
    swprintf(L[nl], 200, L"Seul compte un saut au-dessus du bord de la paroi, \xE0 un endroit nouveau."); C[nl++] = BLANC;
    /* conseil */
    int a, b; meilleures(last, &a, &b);
    wchar_t na[40], nb[40], ka[24], kb[24]; nom_figure(a, na, 40); nom_figure(b, nb, 40); touches_figure(a, ka, 24); touches_figure(b, kb, 24);
    int vrille = sorte == 1 || (sorte == 0 && rot < std);
    if (vrille && rot >= 100) vrille = 0;
    if (!vrille && std >= 100 && rot < 100) vrille = 1;
    if (vrille)
        swprintf(L[nl], 200, L"PROCHAIN SAUT : AVEC vrille, tiens \x2192 ou \x2190 en sautant (360 au moins)");
    else
        swprintf(L[nl], 200, L"PROCHAIN SAUT : SANS vrille, une grosse figure tenue jusqu'en bas");
    C[nl++] = JAUNE;
    swprintf(L[nl], 200, L"%ls (%ls) puis %ls (%ls) : la 2e figure vaut x 1.5", na, ka, nb, kb);
    C[nl++] = JAUNE;
    swprintf(L[nl], 200, L"Change de figure \xE0 chaque saut (sinon 80 %%), re\xE7" L"ois-toi bien droit."); C[nl++] = BLANC;
#undef NOTE
#undef COUL

    /* dessin */
    static HFONT font; static int font_h; static HDC noir; static HBITMAP noir_bm;
    int fh = dh / 32; if (fh < 11) fh = 11;
    if (!font || font_h != fh) {
        if (font) DeleteObject(font);
        font = CreateFontW(-fh, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        font_h = fh;
    }
    if (!noir) {
        BITMAPINFO bi; memset(&bi, 0, sizeof bi); void *bits = 0;
        bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = 1; bi.bmiHeader.biHeight = 1;
        bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
        noir = CreateCompatibleDC(dc); noir_bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, 0, 0);
        if (bits) *(u32 *)bits = 0;
        SelectObject(noir, noir_bm);
    }
    HGDIOBJ old = SelectObject(dc, font);
    int lh = fh * 6 / 5, gap = fh / 3;
    int bw = dw - dw / 20, bh = nl * lh + 3 * gap;
    int bx = dx + (dw - bw) / 2, by = dy + dh - bh - dh / 40;
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 190, 0 };
    GdiAlphaBlend(dc, bx, by, bw, bh, noir, 0, 0, 1, 1, bf);
    SetBkMode(dc, TRANSPARENT);
    int y = by + gap, o = fh / 16 > 1 ? fh / 16 : 1;
    for (int i = 0; i < nl; i++) {
        if (i == 1 || i == 7) y += gap / 2;
        RECT s = { bx + fh / 2 + o, y + o, bx + bw - fh / 2 + o, y + lh + o };
        SetTextColor(dc, RGB(0, 0, 0));
        DrawTextW(dc, L[i], -1, &s, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        RECT t = { bx + fh / 2, y, bx + bw - fh / 2, y + lh };
        SetTextColor(dc, C[i]);
        DrawTextW(dc, L[i], -1, &t, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        y += lh;
    }
    SelectObject(dc, old);
}
