/* Manettes : détection automatique et branchement à chaud, sans pilote ni programme en plus (Steam, DS4Windows).
 *
 * - XInput (manettes Xbox et compatibles) : xinput1_4.dll ou xinput9_1_0.dll, chargée à l'exécution, 4 places.
 * - DualSense (054C:0CE6, Edge 054C:0DF2) et DualShock 4 (054C:05C4, 09CC, adaptateur sans fil 0BA0) : HID brut
 *   (hid.dll et setupapi.dll chargées à l'exécution), en USB et en Bluetooth. Formats des rapports d'entrée (d'après la
 *   documentation publique : pilote hid-playstation de Linux, pilotes HIDAPI de SDL) :
 *     DualSense USB, rapport 0x01 ; Bluetooth, rapport 0x31 (un octet de plus avant les données) :
 *       +0 stick G X, +1 stick G Y, +2 stick D X, +3 stick D Y, +4 L2, +5 R2 (0..255), +6 compteur,
 *       +7 croix dir. (4 bits bas : 0 haut, 1 haut-droite, ... 7 haut-gauche, 8 rien) + Carré 0x10, Croix 0x20,
 *          Rond 0x40, Triangle 0x80 ; +8 L1 0x01, R1 0x02, (L2 0x04, R2 0x08), Créer 0x10, Options 0x20, L3 0x40,
 *          R3 0x80 ; +9 PS 0x01, pavé 0x02, micro 0x04, Edge : Fn gauche 0x10, Fn droite 0x20, palettes 0x40, 0x80.
 *     DualSense en Bluetooth avant toute demande de rapport de fonction : rapport simplifié 0x01, comme la DS4.
 *     DualShock 4, rapport 0x01 (USB, et Bluetooth au départ) ; Bluetooth complet, rapport 0x11 (deux octets de plus) :
 *       +0..+3 sticks, +4..+6 boutons (même disposition que ci-dessus), +7 L2, +8 R2.
 *   Les sticks : 128 au repos, 0 en haut / à gauche. Seuils : moitié de la course pour les sticks, 100 sur 255 pour
 *   L2 et R2 (comme XInput ici avant).
 * - Toute autre manette ou tout autre joystick : winmm (joyGetPosEx), boutons 1 à 12 = Croix, Rond, Carré, Triangle,
 *   L1, R1, L2, R2, Select, Start, L3, R3 ; axes X/Y = stick gauche, Z/R = stick droit, chapeau = croix directionnelle.
 *   Les manettes déjà vues autrement (XInput : « IG_ » dans le chemin HID ; PlayStation) n'y sont pas reprises.
 *
 * Chaque manette donne des « sources » (S_SUD, S_L1, S_HAUT, S_SGH...), communes à tous les types ; la correspondance
 * sources -> boutons PS1 est gardée par type de manette (onglet MANETTES du menu, touches_<type>= dans cb2native.ini).
 * La 1re manette branchée sert au joueur 1, la 2e au joueur 2 (port 2 de la console, sio.c). Combinaisons du portage,
 * sur toutes les manettes : L3+R3 = menu ; R3 seul = graphismes d'origine / nouveaux ; R3+L1 / R3+R1 = sauvegarde
 * rapide / la recharger. Un fil à part refait la liste toutes les 2 secondes (le jeu ne s'arrête pas). */
#include "manettes.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { P_SELECT = 0, P_START = 3, P_UP = 4, P_RIGHT = 5, P_DOWN = 6, P_LEFT = 7, P_L2 = 8, P_R2 = 9, P_L1 = 10, P_R1 = 11,
       P_TRI = 12, P_CIR = 13, P_CRO = 14, P_SQU = 15 };
#define NPS1 14
static const struct { int bit; const char *ini, *nom; } PS1[NPS1] = {
    { P_CRO, "CROSS", "Croix" }, { P_CIR, "CIRCLE", "Rond" }, { P_SQU, "SQUARE", "Carré" }, { P_TRI, "TRIANGLE", "Triangle" },
    { P_L1, "L1", "L1" }, { P_R1, "R1", "R1" }, { P_L2, "L2", "L2" }, { P_R2, "R2", "R2" },
    { P_START, "START", "Start" }, { P_SELECT, "SELECT", "Select" },
    { P_UP, "UP", "Haut" }, { P_DOWN, "DOWN", "Bas" }, { P_LEFT, "LEFT", "Gauche" }, { P_RIGHT, "RIGHT", "Droite" } };

static const char *const SRC_INI[31] = {
    "SUD", "EST", "OUEST", "NORD", "L1", "R1", "L2", "R2", "SELECT", "START", "L3", "R3", "HOME", "PAVE", "MICRO",
    "HAUT", "BAS", "GAUCHE", "DROITE", "SG_HAUT", "SG_BAS", "SG_GAUCHE", "SG_DROITE", "SD_HAUT", "SD_BAS", "SD_GAUCHE",
    "SD_DROITE", "FN_G", "FN_D", "PALETTE_G", "PALETTE_D" };
static const char *const DIRS[12] = { "Croix dir. haut", "Croix dir. bas", "Croix dir. gauche", "Croix dir. droite",
    "Stick G haut", "Stick G bas", "Stick G gauche", "Stick G droite", "Stick D haut", "Stick D bas", "Stick D gauche", "Stick D droite" };
static const char *const TYPE_INI[MT_N] = { "dualsense", "dualshock4", "xinput", "generique" };
static const char *const TYPE_NOM[MT_N] = { "DualSense", "DualShock 4", "Xbox (XInput)", "autre manette" };
static const int GEN12[12] = { S_SUD, S_EST, S_OUEST, S_NORD, S_L1, S_R1, S_L2, S_R2, S_SELECT, S_START, S_L3, S_R3 };

static const char *src_nom(int type, int s, char *buf, int n) {
    static const char *const PS[15] = { "Croix", "Rond", "Carré", "Triangle", "L1", "R1", "L2", "R2", "Créer", "Options",
                                        "L3", "R3", "PS", "Pavé tactile", "Micro" };
    static const char *const XB[15] = { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "Back", "Start", "L3", "R3", "Guide", "-", "-" };
    static const char *const EXT[4] = { "Fn gauche", "Fn droite", "Palette gauche", "Palette droite" };
    if (s >= S_B13) { snprintf(buf, n, "Bouton %d", s - S_B13 + 13); return buf; }
    if (s >= S_HAUT && s <= S_SDD) {
        if (type == MT_GENERIQUE && s <= S_DROITE) { static const char *const C[4] = { "Chapeau haut", "Chapeau bas", "Chapeau gauche", "Chapeau droite" }; return C[s - S_HAUT]; }
        return DIRS[s - S_HAUT];
    }
    if (s >= S_FNG && s <= S_PALD) return EXT[s - S_FNG];
    if (type == MT_GENERIQUE) {
        for (int k = 0; k < 12; k++) if (GEN12[k] == s) { snprintf(buf, n, "Bouton %d", k + 1); return buf; }
        return "-";
    }
    if (type == MT_XINPUT) return XB[s];
    if (type == MT_DS4 && s == S_SELECT) return "Share";
    return PS[s];
}

/* ------------------------------------------------------------------ analyse des rapports HID (fonction pure) */
#define SEUIL_GACHETTE 100
static u64 stick(int x, int y, int s_haut) {             /* s_haut, puis bas, gauche, droite */
    u64 r = 0;
    if (y < 64) r |= SB(s_haut); if (y > 192) r |= SB(s_haut + 1);
    if (x < 64) r |= SB(s_haut + 2); if (x > 192) r |= SB(s_haut + 3);
    return r;
}
static u64 chapeau(int h) {                              /* 0 haut, 1 haut-droite, ... 7 haut-gauche ; 8 et plus : rien */
    static const u8 H[8] = { 1, 9, 8, 10, 2, 6, 4, 5 };   /* 1 haut, 2 bas, 4 gauche, 8 droite */
    int v = h < 8 ? H[h] : 0;
    return (v & 1 ? SB(S_HAUT) : 0) | (v & 2 ? SB(S_BAS) : 0) | (v & 4 ? SB(S_GAUCHE) : 0) | (v & 8 ? SB(S_DROITE) : 0);
}
static u64 commun(int lx, int ly, int rx, int ry, int l2, int r2, const u8 *b) {
    u64 r = chapeau(b[0] & 15) | stick(lx, ly, S_SGH) | stick(rx, ry, S_SDH);
    if (b[0] & 0x10) r |= SB(S_OUEST); if (b[0] & 0x20) r |= SB(S_SUD);
    if (b[0] & 0x40) r |= SB(S_EST); if (b[0] & 0x80) r |= SB(S_NORD);
    if (b[1] & 0x01) r |= SB(S_L1); if (b[1] & 0x02) r |= SB(S_R1);   /* 0x04 / 0x08 : L2 / R2 tout ou rien (seuil ci-dessous) */
    if (b[1] & 0x10) r |= SB(S_SELECT); if (b[1] & 0x20) r |= SB(S_START);
    if (b[1] & 0x40) r |= SB(S_L3); if (b[1] & 0x80) r |= SB(S_R3);
    if (b[2] & 0x01) r |= SB(S_HOME); if (b[2] & 0x02) r |= SB(S_PAVE);
    if (l2 > SEUIL_GACHETTE) r |= SB(S_L2); if (r2 > SEUIL_GACHETTE) r |= SB(S_R2);
    return r;
}
int manettes_analyse(int type, int bt, const u8 *r, int n, u64 *src) {
    if (n < 10) return 0;
    if (type == MT_DUALSENSE) {
        int o = r[0] == 0x31 ? 2 : r[0] == 0x01 && !bt ? 1 : 0;
        if (o && n >= o + 11) {
            const u8 *d = r + o;
            u64 s = commun(d[0], d[1], d[2], d[3], d[4], d[5], d + 7);
            if (d[9] & 0x04) s |= SB(S_MICRO);
            if (d[9] & 0x10) s |= SB(S_FNG); if (d[9] & 0x20) s |= SB(S_FND);
            if (d[9] & 0x40) s |= SB(S_PALG); if (d[9] & 0x80) s |= SB(S_PALD);
            *src = s; return 1;
        }
        if (r[0] == 0x01 && bt) { const u8 *d = r + 1; *src = commun(d[0], d[1], d[2], d[3], d[7], d[8], d + 4); return 2; }
        return 0;
    }
    if (type == MT_DS4) {
        int o = r[0] == 0x01 ? 1 : r[0] == 0x11 ? 3 : 0;
        if (!o || n < o + 9) return 0;
        const u8 *d = r + o;
        *src = commun(d[0], d[1], d[2], d[3], d[7], d[8], d + 4);
        return r[0] == 0x01 && bt ? 2 : 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ correspondance sources -> boutons PS1 */
static u64 maps[MT_N][16];
static int maps_ok, j2_on = 1, sel_type;
static void map_defaut(u64 *m) {
    memset(m, 0, 16 * sizeof *m);
    m[P_SELECT] = SB(S_SELECT); m[P_START] = SB(S_START);
    m[P_UP] = SB(S_HAUT) | SB(S_SGH); m[P_DOWN] = SB(S_BAS) | SB(S_SGB);
    m[P_LEFT] = SB(S_GAUCHE) | SB(S_SGG); m[P_RIGHT] = SB(S_DROITE) | SB(S_SGD);
    m[P_L1] = SB(S_L1); m[P_R1] = SB(S_R1); m[P_L2] = SB(S_L2); m[P_R2] = SB(S_R2);
    m[P_TRI] = SB(S_NORD); m[P_CIR] = SB(S_EST); m[P_CRO] = SB(S_SUD); m[P_SQU] = SB(S_OUEST);
}
static void maps_init(void) { if (!maps_ok) { for (int t = 0; t < MT_N; t++) map_defaut(maps[t]); maps_ok = 1; } }
u16 manettes_vers_ps1(int type, u64 src) {
    maps_init();
    u16 r = 0;
    for (int b = 0; b < 16; b++) if (maps[type][b] & src) r |= (u16)(1 << b);
    return r;
}

/* reconfiguration : pour chaque bouton PS1, la première source nouvellement appuyée sur la manette choisie */
static int cap_on, cap_type, cap_step, cap_seul, cap_dev;
static u64 cap_prev;
static int cap_feed(u64 src) {                          /* 1 : fini */
    u64 nouv = src & ~cap_prev; cap_prev = src;
    if (!cap_on || !nouv) return 0;
    int s = 0; while (!(nouv >> s & 1)) s++;
    int b = PS1[cap_step].bit; u64 m = SB(s);
    if (b == P_UP || b == P_DOWN || b == P_LEFT || b == P_RIGHT) {   /* croix directionnelle et stick gauche vont ensemble */
        if (s >= S_HAUT && s <= S_DROITE) m |= SB(s - S_HAUT + S_SGH);
        else if (s >= S_SGH && s <= S_SGD) m |= SB(s - S_SGH + S_HAUT);
    }
    for (int o = 0; o < 16; o++) maps[cap_type][o] &= ~m;           /* une touche = un seul bouton PS1 */
    maps[cap_type][b] = m;
    if (cap_seul || ++cap_step >= NPS1) { cap_on = 0; return 1; }
    return 0;
}
static void cap_start(int type, int step, int seul, int devi, u64 cur) {
    maps_init(); cap_on = 1; cap_type = type; cap_step = step; cap_seul = seul; cap_dev = devi; cap_prev = cur;
}
int manettes_capture(void) { return cap_on; }
void manettes_capture_stop(void) { cap_on = 0; }

/* ------------------------------------------------------------------ cb2native.ini */
static int src_tok(const char *t, int n) {
    for (int s = 0; s < 31; s++) if ((int)strlen(SRC_INI[s]) == n && !strncmp(t, SRC_INI[s], n)) return s;
    if (n >= 2 && t[0] == 'B') { int k = atoi(t + 1); if (k >= 13 && k <= 32) return S_B13 + k - 13; }
    return -1;
}
static void ini_touches(int type, const char *v) {     /* CROSS=SUD;CIRCLE=EST;UP=HAUT+SG_HAUT;... */
    maps_init();
    while (*v && *v != '\r' && *v != '\n') {
        const char *e = v; while (*e && *e != ';' && *e != '\r' && *e != '\n') e++;
        const char *eq = memchr(v, '=', (size_t)(e - v));
        if (eq) {
            for (int i = 0; i < NPS1; i++) {
                if ((int)strlen(PS1[i].ini) != eq - v || strncmp(v, PS1[i].ini, (size_t)(eq - v))) continue;
                u64 m = 0; const char *p = eq + 1;
                while (p < e) { const char *q = p; while (q < e && *q != '+') q++; int s = src_tok(p, (int)(q - p)); if (s >= 0) m |= SB(s); p = q + 1; }
                maps[type][PS1[i].bit] = m;
            }
        }
        v = *e == ';' ? e + 1 : e;
    }
}
int manettes_ini(const char *l) {
    if (!strncmp(l, "manette_joueur2=", 16)) { j2_on = atoi(l + 16) != 0; return 1; }
    if (strncmp(l, "touches_", 8)) return 0;
    for (int t = 0; t < MT_N; t++) {
        size_t n = strlen(TYPE_INI[t]);
        if (!strncmp(l + 8, TYPE_INI[t], n) && l[8 + n] == '=') { ini_touches(t, l + 9 + n); return 1; }
    }
    return 0;
}
static void ini_ligne(FILE *f, int t) {
    maps_init();
    fprintf(f, "touches_%s=", TYPE_INI[t]);
    for (int i = 0; i < NPS1; i++) {
        u64 m = maps[t][PS1[i].bit]; int first = 1;
        fprintf(f, "%s%s=", i ? ";" : "", PS1[i].ini);
        for (int s = 0; s < S_N; s++) if (m >> s & 1) {
            if (s < 31) fprintf(f, "%s%s", first ? "" : "+", SRC_INI[s]); else fprintf(f, "%sB%d", first ? "" : "+", s - S_B13 + 13);
            first = 0;
        }
        if (first) fprintf(f, "-");
    }
    fprintf(f, "\n");
}
void manettes_ini_save(FILE *f) {
    fprintf(f, "manette_joueur2=%d\n", j2_on);
    for (int t = 0; t < MT_N; t++) ini_ligne(f, t);
}

/* ------------------------------------------------------------------ manettes branchées (Windows) */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <xinput.h>
#include <mmsystem.h>
#include <setupapi.h>
#include <hidsdi.h>

enum { K_HID, K_XI, K_MM };
typedef struct { int kind, type, bt, idx; char id[300], nom[96]; } Trouve;
typedef struct {
    int on, kind, type, bt, idx; u32 seq; char id[300], nom[96];
    HANDLE h, ev; OVERLAPPED ov; u8 buf[1024]; DWORD rlen; int pending;
    JOYCAPSA caps;
    u64 src, prev; int r3_seul;
    u32 nrap; int der_id, der_len;                       /* rapports HID reçus (--test-manettes) */
} Dev;
#define NDEV 8
static Dev dev[NDEV];
static u32 seq_n;
static CRITICAL_SECTION cs; static int started; static volatile LONG tr_gen; static LONG vu_gen;
static Trouve tr[16]; static int ntr;
static void (*note_fn)(const char *);

typedef DWORD (WINAPI *XGetFn)(DWORD, XINPUT_STATE *);
static XGetFn xget;
static void (WINAPI *hGuid)(GUID *);
static BOOLEAN (WINAPI *hProd)(HANDLE, PVOID, ULONG);
static BOOLEAN (WINAPI *hPrep)(HANDLE, PHIDP_PREPARSED_DATA *);
static BOOLEAN (WINAPI *hFree)(PHIDP_PREPARSED_DATA);
static NTSTATUS (WINAPI *hCaps)(PHIDP_PREPARSED_DATA, PHIDP_CAPS);
static BOOLEAN (WINAPI *hNbuf)(HANDLE, ULONG);
static HDEVINFO (WINAPI *sClass)(const GUID *, PCSTR, HWND, DWORD);
static BOOL (WINAPI *sEnum)(HDEVINFO, PSP_DEVINFO_DATA, const GUID *, DWORD, PSP_DEVICE_INTERFACE_DATA);
static BOOL (WINAPI *sDetail)(HDEVINFO, PSP_DEVICE_INTERFACE_DATA, PSP_DEVICE_INTERFACE_DETAIL_DATA_A, DWORD, PDWORD, PSP_DEVINFO_DATA);
static BOOL (WINAPI *sDestroy)(HDEVINFO);
static MMRESULT (WINAPI *jChanged)(DWORD);
#define LOADF(m, v, n) (*(FARPROC *)&(v) = m ? GetProcAddress(m, n) : 0)

static void charge_dll(void) {
    static int fait; if (fait) return; fait = 1;
    HMODULE xi = LoadLibraryA("xinput1_4.dll"); if (!xi) xi = LoadLibraryA("xinput9_1_0.dll");
    LOADF(xi, xget, "XInputGetState");
    HMODULE h = LoadLibraryA("hid.dll"), s = LoadLibraryA("setupapi.dll"), w = GetModuleHandleA("winmm.dll");
    LOADF(h, hGuid, "HidD_GetHidGuid"); LOADF(h, hProd, "HidD_GetProductString"); LOADF(h, hPrep, "HidD_GetPreparsedData");
    LOADF(h, hFree, "HidD_FreePreparsedData"); LOADF(h, hCaps, "HidP_GetCaps"); LOADF(h, hNbuf, "HidD_SetNumInputBuffers");
    LOADF(s, sClass, "SetupDiGetClassDevsA"); LOADF(s, sEnum, "SetupDiEnumDeviceInterfaces");
    LOADF(s, sDetail, "SetupDiGetDeviceInterfaceDetailA"); LOADF(s, sDestroy, "SetupDiDestroyDeviceInfoList");
    LOADF(w, jChanged, "joyConfigChanged");
}

static int hex4(const char *p) { int v = 0; for (int i = 0; i < 4; i++) { int c = p[i], d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; if (d < 0) return -1; v = v * 16 + d; } return v; }
static int vidpid(const char *low, int *vid, int *pid) {   /* USB : vid_054c&pid_0ce6 ; Bluetooth : _vid&0002054c_pid&0ce6 */
    const char *v = strstr(low, "vid_"), *p = strstr(low, "pid_");
    if (v && p) { *vid = hex4(v + 4); *pid = hex4(p + 4); }
    else if ((v = strstr(low, "vid&")) && (p = strstr(low, "pid&"))) { *vid = hex4(v + 8); *pid = hex4(p + 4); }
    else return 0;
    return *vid >= 0 && *pid >= 0;
}
static int ps_type(int vid, int pid) {
    if (vid != 0x054c) return -1;
    if (pid == 0x0ce6 || pid == 0x0df2) return MT_DUALSENSE;
    if (pid == 0x05c4 || pid == 0x09cc || pid == 0x0ba0) return MT_DS4;
    return -1;
}
static void utf8(const wchar_t *w, char *o, int n) { if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, o, n, 0, 0)) o[0] = 0; }

/* liste des manettes présentes (fil de détection) */
static int scan(Trouve *out) {
    int n = 0, nig = 0, nh = 0; u32 ig[32]; struct { u32 vp; char path[300]; } hp[48];
    static u32 empreinte_hid; u32 emp = 0;
    if (hGuid && sClass && sEnum && sDetail && sDestroy) {
        GUID g; hGuid(&g);
        HDEVINFO di = sClass(&g, 0, 0, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
        if (di != INVALID_HANDLE_VALUE) {
            for (DWORD i = 0; i < 256; i++) {
                SP_DEVICE_INTERFACE_DATA d; d.cbSize = sizeof d;
                if (!sEnum(di, 0, &g, i, &d)) break;
                union { SP_DEVICE_INTERFACE_DETAIL_DATA_A dd; char b[1024]; } u; u.dd.cbSize = sizeof u.dd;
                if (!sDetail(di, &d, &u.dd, sizeof u, 0, 0)) continue;
                const char *path = u.dd.DevicePath; char low[300]; int k = 0;
                for (; path[k] && k < 299; k++) low[k] = (char)(path[k] >= 'A' && path[k] <= 'Z' ? path[k] + 32 : path[k]);
                low[k] = 0; if (path[k]) continue;
                for (int c = 0; low[c]; c++) emp = emp * 31 + (u8)low[c];
                int vid, pid; if (!vidpid(low, &vid, &pid)) continue;
                u32 vp = (u32)vid << 16 | (u32)pid;
                if (strstr(low, "&ig_") && nig < 32) ig[nig++] = vp;
                int t = ps_type(vid, pid);
                if (t >= 0 && n < 12) {
                    Trouve *o = &out[n++]; memset(o, 0, sizeof *o);
                    o->kind = K_HID; o->type = t; o->bt = strstr(low, "00001124-0000-1000-8000-00805f9b34fb") != 0;
                    snprintf(o->id, sizeof o->id, "%s", path);
                    snprintf(o->nom, sizeof o->nom, "%s", pid == 0x0df2 ? "DualSense Edge" : t == MT_DUALSENSE ? "DualSense" : pid == 0x0ba0 ? "DualShock 4 (adaptateur sans fil)" : "DualShock 4");
                } else if (nh < 48) { hp[nh].vp = vp; snprintf(hp[nh].path, sizeof hp[nh].path, "%s", path); nh++; }
            }
            sDestroy(di);
        }
    }
    if (xget) for (int s = 0; s < 4 && n < 14; s++) {
        XINPUT_STATE st; if (xget((DWORD)s, &st) != ERROR_SUCCESS) continue;
        Trouve *o = &out[n++]; memset(o, 0, sizeof *o);
        o->kind = K_XI; o->type = MT_XINPUT; o->idx = s;
        snprintf(o->id, sizeof o->id, "xi:%d", s); snprintf(o->nom, sizeof o->nom, "Manette Xbox (XInput %d)", s + 1);
    }
    if (emp != empreinte_hid && jChanged) jChanged(0);     /* nouvelle liste HID : winmm relit la sienne */
    empreinte_hid = emp;
    UINT nd = joyGetNumDevs(); if (nd > 16) nd = 16;
    for (UINT id = 0; id < nd && n < 16; id++) {
        JOYCAPSA c; if (joyGetDevCapsA(id, &c, sizeof c) != JOYERR_NOERROR) continue;
        JOYINFOEX j; memset(&j, 0, sizeof j); j.dwSize = sizeof j; j.dwFlags = JOY_RETURNALL;
        if (joyGetPosEx(id, &j) != JOYERR_NOERROR) continue;
        u32 vp = (u32)c.wMid << 16 | c.wPid; int dup = ps_type(c.wMid, c.wPid) >= 0;
        for (int k = 0; k < nig; k++) if (ig[k] == vp) dup = 1;
        if (dup) continue;
        Trouve *o = &out[n++]; memset(o, 0, sizeof *o);
        o->kind = K_MM; o->type = MT_GENERIQUE; o->idx = (int)id;
        snprintf(o->id, sizeof o->id, "mm:%u:%08x", id, vp);
        snprintf(o->nom, sizeof o->nom, "%s", c.szPname[0] ? c.szPname : "Manette");
        for (int k = 0; k < nh && hProd; k++) if (hp[k].vp == vp) {     /* le nom du produit, plus parlant */
            HANDLE h = CreateFileA(hp[k].path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
            if (h == INVALID_HANDLE_VALUE) continue;
            wchar_t w[64]; memset(w, 0, sizeof w);
            if (hProd(h, w, sizeof w - 2) && w[0]) utf8(w, o->nom, sizeof o->nom);
            CloseHandle(h); break;
        }
    }
    return n;
}
static DWORD WINAPI fil_detection(LPVOID a) {
    (void)a;
    for (;;) {
        Trouve t[16]; int n = scan(t);
        EnterCriticalSection(&cs); memcpy(tr, t, sizeof t); ntr = n; InterlockedIncrement(&tr_gen); LeaveCriticalSection(&cs);
        Sleep(2000);
    }
    return 0;
}

static void ferme(Dev *d) {
    if (d->kind == K_HID && d->h) {
        if (d->pending) { DWORD got; CancelIo(d->h); GetOverlappedResult(d->h, &d->ov, &got, TRUE); }
        CloseHandle(d->h); if (d->ev) CloseHandle(d->ev);
    }
    if (cap_on && d == &dev[cap_dev]) cap_on = 0;
    memset(d, 0, sizeof *d);
}
static int ouvre(Dev *d, const Trouve *t) {
    memset(d, 0, sizeof *d);
    d->kind = t->kind; d->type = t->type; d->bt = t->bt; d->idx = t->idx;
    snprintf(d->id, sizeof d->id, "%s", t->id);
    if (t->kind == K_HID) {
        HANDLE h = CreateFileA(t->id, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0);
        if (h == INVALID_HANDLE_VALUE) h = CreateFileA(t->id, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0);
        if (h == INVALID_HANDLE_VALUE) return 0;
        PHIDP_PREPARSED_DATA pp; HIDP_CAPS c; memset(&c, 0, sizeof c);
        if (hPrep && hCaps && hFree && hPrep(h, &pp)) { hCaps(pp, &c); hFree(pp); }
        d->rlen = c.InputReportByteLength;
        if (d->rlen < 10 || d->rlen > sizeof d->buf) { CloseHandle(h); return 0; }
        if (d->rlen > 64) d->bt = 1;                           /* USB : rapports de 64 octets ; Bluetooth : 78 (DualSense), 547 (DS4) */
        if (hNbuf) hNbuf(h, 16);
        d->h = h; d->ev = CreateEventA(0, TRUE, FALSE, 0); d->ov.hEvent = d->ev;
    } else if (t->kind == K_MM) {
        if (joyGetDevCapsA((UINT)t->idx, &d->caps, sizeof d->caps) != JOYERR_NOERROR) return 0;
    }
    snprintf(d->nom, sizeof d->nom, "%s%s", t->nom, t->kind != K_HID ? "" : d->bt ? " (Bluetooth)" : " (USB)");
    d->on = 1; d->seq = ++seq_n;
    return 1;
}

static int lit_hid(Dev *d) {
    u64 acc = 0; int vu = 0;
    for (int k = 0; k < 64; k++) {
        DWORD got = 0; u64 s;
        if (!d->pending) {
            ResetEvent(d->ev);
            if (ReadFile(d->h, d->buf, d->rlen, &got, &d->ov)) { d->nrap++; d->der_id = d->buf[0]; d->der_len = (int)got; if (manettes_analyse(d->type, d->bt, d->buf, (int)got, &s)) { acc |= s; vu = 1; } continue; }
            if (GetLastError() != ERROR_IO_PENDING) return 0;
            d->pending = 1;
        }
        if (!GetOverlappedResult(d->h, &d->ov, &got, FALSE)) { if (GetLastError() == ERROR_IO_INCOMPLETE) break; d->pending = 0; return 0; }
        d->pending = 0; d->nrap++; d->der_id = d->buf[0]; d->der_len = (int)got;
        if (manettes_analyse(d->type, d->bt, d->buf, (int)got, &s)) { acc |= s; vu = 1; }   /* boutons de tous les rapports : un appui bref n'est pas perdu */
    }
    if (vu) d->src = acc;
    return 1;
}
static int lit_xi(Dev *d) {
    XINPUT_STATE st; if (!xget || xget((DWORD)d->idx, &st) != ERROR_SUCCESS) return 0;
    const XINPUT_GAMEPAD *g = &st.Gamepad; WORD b = g->wButtons; u64 r = 0;
    static const struct { WORD x; int s; } T[] = {
        { XINPUT_GAMEPAD_A, S_SUD }, { XINPUT_GAMEPAD_B, S_EST }, { XINPUT_GAMEPAD_X, S_OUEST }, { XINPUT_GAMEPAD_Y, S_NORD },
        { XINPUT_GAMEPAD_LEFT_SHOULDER, S_L1 }, { XINPUT_GAMEPAD_RIGHT_SHOULDER, S_R1 }, { XINPUT_GAMEPAD_BACK, S_SELECT },
        { XINPUT_GAMEPAD_START, S_START }, { XINPUT_GAMEPAD_LEFT_THUMB, S_L3 }, { XINPUT_GAMEPAD_RIGHT_THUMB, S_R3 },
        { XINPUT_GAMEPAD_DPAD_UP, S_HAUT }, { XINPUT_GAMEPAD_DPAD_DOWN, S_BAS }, { XINPUT_GAMEPAD_DPAD_LEFT, S_GAUCHE },
        { XINPUT_GAMEPAD_DPAD_RIGHT, S_DROITE } };
    for (size_t i = 0; i < sizeof T / sizeof *T; i++) if (b & T[i].x) r |= SB(T[i].s);
    if (g->bLeftTrigger > SEUIL_GACHETTE) r |= SB(S_L2); if (g->bRightTrigger > SEUIL_GACHETTE) r |= SB(S_R2);
    if (g->sThumbLY > 16000) r |= SB(S_SGH); if (g->sThumbLY < -16000) r |= SB(S_SGB);
    if (g->sThumbLX < -16000) r |= SB(S_SGG); if (g->sThumbLX > 16000) r |= SB(S_SGD);
    if (g->sThumbRY > 16000) r |= SB(S_SDH); if (g->sThumbRY < -16000) r |= SB(S_SDB);
    if (g->sThumbRX < -16000) r |= SB(S_SDG); if (g->sThumbRX > 16000) r |= SB(S_SDD);
    d->src = r; return 1;
}
static int axe(DWORD v, UINT lo, UINT hi) {             /* -1, 0, 1 : moitié de la course */
    if (hi <= lo) return 0;
    double t = ((double)v - lo) * 2.0 / (hi - lo) - 1;
    return t < -0.5 ? -1 : t > 0.5 ? 1 : 0;
}
static int lit_mm(Dev *d) {
    JOYINFOEX j; memset(&j, 0, sizeof j); j.dwSize = sizeof j; j.dwFlags = JOY_RETURNALL;
    if (joyGetPosEx((UINT)d->idx, &j) != JOYERR_NOERROR) return 0;
    const JOYCAPSA *c = &d->caps; u64 r = 0; int a;
    a = axe(j.dwXpos, c->wXmin, c->wXmax); if (a < 0) r |= SB(S_SGG); if (a > 0) r |= SB(S_SGD);
    a = axe(j.dwYpos, c->wYmin, c->wYmax); if (a < 0) r |= SB(S_SGH); if (a > 0) r |= SB(S_SGB);
    if ((c->wCaps & JOYCAPS_HASZ) && (c->wCaps & JOYCAPS_HASR)) {
        a = axe(j.dwZpos, c->wZmin, c->wZmax); if (a < 0) r |= SB(S_SDG); if (a > 0) r |= SB(S_SDD);
        a = axe(j.dwRpos, c->wRmin, c->wRmax); if (a < 0) r |= SB(S_SDH); if (a > 0) r |= SB(S_SDB);
    }
    if ((c->wCaps & JOYCAPS_HASPOV) && (j.dwPOV & 0xffff) != 0xffff) {
        DWORD p = j.dwPOV;
        if (p >= 31500 || p <= 4500) r |= SB(S_HAUT); if (p >= 4500 && p <= 13500) r |= SB(S_DROITE);
        if (p >= 13500 && p <= 22500) r |= SB(S_BAS); if (p >= 22500 && p <= 31500) r |= SB(S_GAUCHE);
    }
    for (int k = 0; k < 32; k++) if (j.dwButtons >> k & 1) r |= SB(k < 12 ? GEN12[k] : S_B13 + k - 12);
    d->src = r; return 1;
}

static int ordre(Dev **o) {                             /* manettes branchées, dans l'ordre de branchement */
    int n = 0;
    for (int i = 0; i < NDEV; i++) if (dev[i].on) { int k = n++; while (k > 0 && o[k - 1]->seq > dev[i].seq) { o[k] = o[k - 1]; k--; } o[k] = &dev[i]; }
    return n;
}
static void annonce(char *msg, size_t n, const char *quoi, const char *nom) {
    size_t l = strlen(msg);
    snprintf(msg + l, n - l, "%s%s : %s", l ? "    " : "", quoi, nom);
    fprintf(stderr, "%s : %s\n", quoi, nom);
}
static void synchro(void) {
    if (!started || tr_gen == vu_gen) return;
    Trouve t[16]; int n;
    EnterCriticalSection(&cs); memcpy(t, tr, sizeof t); n = ntr; LONG g = tr_gen; LeaveCriticalSection(&cs);
    int premier = vu_gen == 0; vu_gen = g;
    char msg[200] = ""; int change = 0;
    for (int i = 0; i < NDEV; i++) if (dev[i].on) {
        int la = 0; for (int k = 0; k < n; k++) if (!strcmp(t[k].id, dev[i].id)) la = 1;
        if (!la) { annonce(msg, sizeof msg, "Manette débranchée", dev[i].nom); ferme(&dev[i]); change = 1; }
    }
    for (int k = 0; k < n; k++) {
        int la = 0, libre = -1;
        for (int i = 0; i < NDEV; i++) { if (dev[i].on && !strcmp(t[k].id, dev[i].id)) la = 1; if (!dev[i].on && libre < 0) libre = i; }
        if (la || libre < 0) continue;
        if (ouvre(&dev[libre], &t[k])) { annonce(msg, sizeof msg, premier ? "Manette détectée" : "Manette branchée", dev[libre].nom); change = 1; }
    }
    if (premier && !change) fprintf(stderr, "manettes : aucune détectée (clavier)\n");
    if (change) { Dev *o[NDEV]; if (ordre(o)) sel_type = o[0]->type; }
    if (msg[0] && note_fn) note_fn(msg);
}

void manettes_demarre(void (*note)(const char *)) {
    if (started) return;
    note_fn = note; maps_init(); charge_dll();
    InitializeCriticalSection(&cs); started = 1;
    CreateThread(0, 0, fil_detection, 0, 0, 0);
}

void manettes_lit(PadFrame *f, int menu_open) {
    memset(f, 0, sizeof *f);
    if (!started) return;
    synchro();
    char msg[200] = "";
    for (int i = 0; i < NDEV; i++) if (dev[i].on) {
        Dev *d = &dev[i];
        int ok = d->kind == K_HID ? lit_hid(d) : d->kind == K_XI ? lit_xi(d) : lit_mm(d);
        if (!ok) { annonce(msg, sizeof msg, "Manette débranchée", d->nom); ferme(d); }
    }
    if (msg[0] && note_fn) note_fn(msg);
    Dev *o[NDEV]; int n = ordre(o);
    for (int i = 0; i < n; i++) {
        Dev *d = o[i]; u64 b = d->src, press = b & ~d->prev; d->prev = b;
        if (cap_on) {                                     /* reconfiguration : seule la manette choisie compte */
            if (d == &dev[cap_dev] && cap_feed(b)) { settings_save(); if (note_fn) note_fn("Touches de la manette enregistrées"); }
            if (cap_on) menu_cursor = 5 + cap_step;
            continue;
        }
        const u64 L3 = SB(S_L3), R3 = SB(S_R3), L1 = SB(S_L1), R1 = SB(S_R1);
        if (press & R3) d->r3_seul = 1;
        if (b & L3) d->r3_seul = 0;
        /* stick droit enfoncé (sans L3) + L1 : sauvegarde rapide ; + R1 : la recharger. L1 et R1 ne vont alors pas au jeu */
        if ((b & R3) && !(b & L3)) {
            if (!menu_open && (press & L1)) { f->etat = 1; d->r3_seul = 0; }
            if (!menu_open && (press & R1)) { f->etat = 2; d->r3_seul = 0; }
            if (b & (L1 | R1)) d->r3_seul = 0;
            b &= ~(L1 | R1);
        }
        if (!(b & R3) && d->r3_seul) { d->r3_seul = 0; if (!menu_open) f->classic = 1; }
        if ((b & (L3 | R3)) == (L3 | R3) && (press & (L3 | R3))) { f->menu = 1; continue; }
        if (menu_open) {
            static const struct { u64 m; int k; } NAV[] = {
                { SB(S_HAUT) | SB(S_SGH), MK_UP }, { SB(S_BAS) | SB(S_SGB), MK_DOWN }, { SB(S_GAUCHE) | SB(S_SGG), MK_LEFT },
                { SB(S_DROITE) | SB(S_SGD), MK_RIGHT }, { SB(S_SUD), MK_OK }, { SB(S_EST) | SB(S_START), MK_BACK },
                { SB(S_L1), MK_TAB_PREV }, { SB(S_R1), MK_TAB_NEXT } };
            for (size_t k = 0; k < sizeof NAV / sizeof *NAV; k++) if ((press & NAV[k].m) && f->nkeys < 16) f->keys[f->nkeys++] = NAV[k].k;
            continue;
        }
        u16 ps = manettes_vers_ps1(d->type, b);
        if (i == 0) f->p1 |= ps; else if (i == 1 && j2_on) f->p2 |= ps;
    }
    f->p2_on = j2_on && n >= 2;
}

static Dev *dev_rang(int r) { Dev *o[NDEV]; int n = ordre(o); return r < n ? o[r] : 0; }
static int dev_du_type(int t) { Dev *o[NDEV]; int n = ordre(o); for (int i = 0; i < n; i++) if (o[i]->type == t) return (int)(o[i] - dev); return -1; }
static u64 dev_src(int i) { return dev[i].src; }
#else
static u64 dev_src(int i) { (void)i; return 0; }
typedef struct { char nom[96]; int type; } Dev;
static Dev *dev_rang(int r) { (void)r; return 0; }
static int dev_du_type(int t) { (void)t; return -1; }
void manettes_demarre(void (*note)(const char *)) { (void)note; maps_init(); }
void manettes_lit(PadFrame *f, int menu_open) { (void)menu_open; memset(f, 0, sizeof *f); }
#endif

/* ------------------------------------------------------------------ onglet MANETTES du menu */
int manettes_menu_lines(MenuLine *out) {
    maps_init();
    int n = 0; Dev *a = dev_rang(0), *b = dev_rang(1); int ok = dev_du_type(sel_type) >= 0;
    snprintf(out[n].label, 64, "Joueur 1"); snprintf(out[n++].value, 40, "%s", a ? a->nom : "clavier (aucune manette)");
    /* menu F1 : valeurs côte à côte (réglages du PC : toutes en blanc) */
    snprintf(out[n].label, 64, "Joueur 2 (2e manette branchée)");
    { const char *v[2] = { "coupé (ignorée)", b ? b->nom : "actif (aucune)" }; menu_valeurs(&out[n++], 2, j2_on, -1, v); }
    snprintf(out[n].label, 64, "Touches du type de manette");
    { char t[40]; const char *v[MT_N]; for (int i = 0; i < MT_N; i++) v[i] = TYPE_NOM[i];
      if (!ok) { snprintf(t, sizeof t, "%s (non branchée)", TYPE_NOM[sel_type]); v[sel_type] = t; }
      menu_valeurs(&out[n++], MT_N, sel_type, -1, v); }
    snprintf(out[n].label, 64, "Reconfigurer toutes les touches");
    snprintf(out[n++].value, 40, "%s", cap_on && !cap_seul ? "en cours (Échap : annuler)" : ok ? "Entrée" : "branchez-la d'abord");
    snprintf(out[n].label, 64, "Rétablir les touches par défaut"); snprintf(out[n++].value, 40, "Entrée");
    for (int i = 0; i < NPS1; i++) {
        snprintf(out[n].label, 64, "    %s", PS1[i].nom);
        if (cap_on && cap_step == i) { snprintf(out[n++].value, 40, "appuyez sur une touche…"); continue; }
        u64 m = maps[sel_type][PS1[i].bit]; char v[40] = "", t[24]; int first = 1;
        for (int s = 0; s < S_N; s++) if (m >> s & 1) {
            size_t l = strlen(v); snprintf(v + l, sizeof v - l, "%s%s", first ? "" : " / ", src_nom(sel_type, s, t, sizeof t)); first = 0;
        }
        snprintf(out[n++].value, 40, "%s", first ? "aucune" : v);
    }
    return n;
}
void manettes_menu_input(int line, int key) {
    maps_init();
    int d = key == MK_LEFT ? -1 : 1, di = dev_du_type(sel_type);
    if (line == 1) j2_on ^= 1;
    else if (line == 2) sel_type = (sel_type + MT_N + d) % MT_N;
    else if (key != MK_OK) return;
    else if (line == 3 && di >= 0) { cap_start(sel_type, 0, 0, di, dev_src(di)); menu_cursor = 5; }
    else if (line >= 5 && line < 5 + NPS1 && di >= 0) cap_start(sel_type, line - 5, 1, di, dev_src(di));
    else if (line == 4) { map_defaut(maps[sel_type]); settings_save(); }
}

/* ------------------------------------------------------------------ --test-manettes */
static int test_ko;
static void verifie(const char *quoi, int rc, int rc_att, u64 s, u64 att) {
    int ok = rc == rc_att && (!rc || s == att);
    if (!ok) test_ko++;
    printf("  %-44s %s", quoi, ok ? "ok" : "ÉCHEC");
    if (!ok) printf("  (rendu %d %016llx, attendu %d %016llx)", rc, (unsigned long long)s, rc_att, (unsigned long long)att);
    printf("\n");
}
int manettes_test(void) {
    u8 r[600]; u64 s; int rc;
    maps_init(); test_ko = 0;
    printf("Analyse des rapports HID (rapports construits à la main) :\n");
    /* DualSense USB 0x01 (64 octets) : stick G en haut, stick D à droite, L2 à 200, R2 à 50, croix dir. à droite,
     * Croix, Options, R1, PS */
    memset(r, 0, 64); r[0] = 0x01; r[1] = 128; r[2] = 0; r[3] = 255; r[4] = 128; r[5] = 200; r[6] = 50; r[7] = 9;
    r[8] = 0x20 | 2; r[9] = 0x20 | 0x02; r[10] = 0x01;
    u64 att = SB(S_SGH) | SB(S_SDD) | SB(S_L2) | SB(S_DROITE) | SB(S_SUD) | SB(S_START) | SB(S_R1) | SB(S_HOME);
    s = 0; rc = manettes_analyse(MT_DUALSENSE, 0, r, 64, &s); verifie("DualSense USB (0x01)", rc, 1, s, att);
    /* même état en Bluetooth : rapport 0x31, un octet de plus (compteur et étiquette) avant les données */
    memset(r, 0, 78); r[0] = 0x31; r[1] = 0x10; r[2] = 128; r[3] = 0; r[4] = 255; r[5] = 128; r[6] = 200; r[7] = 50; r[8] = 9;
    r[9] = 0x20 | 2; r[10] = 0x20 | 0x02; r[11] = 0x01;
    s = 0; rc = manettes_analyse(MT_DUALSENSE, 1, r, 78, &s); verifie("DualSense Bluetooth (0x31)", rc, 1, s, att);
    /* Bluetooth, rapport simplifié 0x01 (lu sur 78 octets, complété de zéros) : Carré, Triangle, L1, Créer, L3,
     * croix dir. en bas à gauche, R2 à fond */
    memset(r, 0, 78); r[0] = 0x01; r[1] = r[2] = r[3] = r[4] = 128; r[5] = 0x10 | 0x80 | 5; r[6] = 0x01 | 0x10 | 0x40; r[7] = 0x02; r[9] = 255;
    att = SB(S_OUEST) | SB(S_NORD) | SB(S_BAS) | SB(S_GAUCHE) | SB(S_L1) | SB(S_SELECT) | SB(S_L3) | SB(S_PAVE) | SB(S_R2);
    s = 0; rc = manettes_analyse(MT_DUALSENSE, 1, r, 78, &s); verifie("DualSense Bluetooth simplifié (0x01)", rc, 2, s, att);
    /* DualSense Edge USB : Fn gauche et palette droite, micro, croix dir. au repos (8), Rond, R3 */
    memset(r, 0, 64); r[0] = 0x01; r[1] = r[2] = r[3] = r[4] = 128; r[8] = 0x40 | 8; r[9] = 0x80; r[10] = 0x04 | 0x10 | 0x80;
    att = SB(S_EST) | SB(S_R3) | SB(S_MICRO) | SB(S_FNG) | SB(S_PALD);
    s = 0; rc = manettes_analyse(MT_DUALSENSE, 0, r, 64, &s); verifie("DualSense Edge USB (Fn, palettes)", rc, 1, s, att);
    /* DualShock 4 USB 0x01 : sticks au repos, croix dir. en haut, Croix + Triangle, R1, Share, L2 à 255 */
    memset(r, 0, 64); r[0] = 0x01; r[1] = r[2] = r[3] = r[4] = 128; r[5] = 0x20 | 0x80 | 0; r[6] = 0x02 | 0x10 | 0x04; r[8] = 255; r[9] = 0;
    att = SB(S_HAUT) | SB(S_SUD) | SB(S_NORD) | SB(S_R1) | SB(S_SELECT) | SB(S_L2);
    s = 0; rc = manettes_analyse(MT_DS4, 0, r, 64, &s); verifie("DualShock 4 USB (0x01)", rc, 1, s, att);
    /* même état en Bluetooth, rapport complet 0x11 : deux octets de plus avant les données */
    memset(r, 0, 547); r[0] = 0x11; r[1] = 0xc0; r[3] = r[4] = r[5] = r[6] = 128; r[7] = 0x20 | 0x80 | 0; r[8] = 0x02 | 0x10 | 0x04; r[10] = 255;
    s = 0; rc = manettes_analyse(MT_DS4, 1, r, 547, &s); verifie("DualShock 4 Bluetooth (0x11)", rc, 1, s, att);
    /* DualShock 4 Bluetooth simplifié 0x01 : stick G en bas à gauche, croix dir. au repos, Options, PS */
    memset(r, 0, 547); r[0] = 0x01; r[1] = 10; r[2] = 250; r[3] = r[4] = 128; r[5] = 8; r[6] = 0x20; r[7] = 0x01;
    att = SB(S_SGB) | SB(S_SGG) | SB(S_START) | SB(S_HOME);
    s = 0; rc = manettes_analyse(MT_DS4, 1, r, 547, &s); verifie("DualShock 4 Bluetooth simplifié (0x01)", rc, 2, s, att);
    /* rapports à ignorer : autre numéro, trop court, DualSense 0x01 trop court */
    memset(r, 0, 64); r[0] = 0x05; s = 0; rc = manettes_analyse(MT_DUALSENSE, 0, r, 64, &s); verifie("rapport 0x05 ignoré", rc, 0, s, 0);
    r[0] = 0x01; rc = manettes_analyse(MT_DS4, 0, r, 6, &s); verifie("rapport trop court ignoré", rc, 0, s, 0);
    r[0] = 0x31; rc = manettes_analyse(MT_DUALSENSE, 1, r, 12, &s); verifie("DualSense 0x31 tronqué ignoré", rc, 0, s, 0);
    /* seuils : L2 à 100 (pas assez), stick à 64 (pas assez) et à 63 */
    memset(r, 0, 64); r[0] = 0x01; r[1] = 64; r[2] = 63; r[3] = r[4] = 128; r[5] = 100; r[8] = 8;
    s = 0; rc = manettes_analyse(MT_DUALSENSE, 0, r, 64, &s); verifie("seuils (stick, gâchette)", rc, 1, s, SB(S_SGH));

    printf("Correspondance par défaut vers les boutons PS1 :\n");
    struct { u64 s; u16 b; const char *n; } C[] = {
        { SB(S_SUD), 1 << P_CRO, "Croix -> CROSS" }, { SB(S_EST), 1 << P_CIR, "Rond -> CIRCLE" },
        { SB(S_OUEST), 1 << P_SQU, "Carré -> SQUARE" }, { SB(S_NORD), 1 << P_TRI, "Triangle -> TRIANGLE" },
        { SB(S_START), 1 << P_START, "Options -> START" }, { SB(S_SELECT), 1 << P_SELECT, "Créer/Share -> SELECT" },
        { SB(S_L1) | SB(S_R1) | SB(S_L2) | SB(S_R2), (1 << P_L1) | (1 << P_R1) | (1 << P_L2) | (1 << P_R2), "L1 R1 L2 R2" },
        { SB(S_HAUT) | SB(S_SGD), (1 << P_UP) | (1 << P_RIGHT), "croix dir. haut + stick G droite" },
        { SB(S_L3) | SB(S_R3) | SB(S_HOME) | SB(S_PAVE), 0, "L3 R3 PS pavé : rien au jeu" } };
    for (size_t i = 0; i < sizeof C / sizeof *C; i++) {
        u16 b = manettes_vers_ps1(MT_DUALSENSE, C[i].s); int ok = b == C[i].b; if (!ok) test_ko++;
        printf("  %-44s %s\n", C[i].n, ok ? "ok" : "ÉCHEC");
    }

    printf("Reconfiguration et cb2native.ini :\n");
    cap_start(MT_DS4, 0, 0, 0, SB(S_SUD));                /* Croix encore tenue au départ : ignorée */
    cap_feed(SB(S_SUD)); cap_feed(0); cap_feed(SB(S_EST));     /* Croix du jeu <- Rond */
    static const int SEQ[13] = { S_SUD, S_OUEST, S_NORD, S_L1, S_R1, S_L2, S_R2, S_START, S_SELECT, S_HAUT, S_SGB, S_GAUCHE, S_DROITE };
    for (int i = 0; i < 13; i++) { cap_feed(0); cap_feed(SB(SEQ[i])); }
    int ok = !cap_on && manettes_vers_ps1(MT_DS4, SB(S_EST)) == 1 << P_CRO && manettes_vers_ps1(MT_DS4, SB(S_SUD)) == 1 << P_CIR
          && manettes_vers_ps1(MT_DS4, SB(S_BAS)) == 1 << P_DOWN && manettes_vers_ps1(MT_DS4, SB(S_SGH)) == 1 << P_UP;
    if (!ok) test_ko++;
    printf("  %-44s %s\n", "reconfiguration complète (Croix <-> Rond)", ok ? "ok" : "ÉCHEC");
    cap_start(MT_DS4, 2, 1, 0, 0); cap_feed(SB(S_B13 + 2));    /* un seul bouton : Carré <- bouton 15 */
    ok = !cap_on && manettes_vers_ps1(MT_DS4, SB(S_B13 + 2)) == 1 << P_SQU && manettes_vers_ps1(MT_DS4, SB(S_OUEST)) == 0;
    if (!ok) test_ko++;
    printf("  %-44s %s\n", "un seul bouton (Carré <- bouton 15)", ok ? "ok" : "ÉCHEC");
    u64 avant[16]; memcpy(avant, maps[MT_DS4], sizeof avant);
    char ligne[800]; FILE *tf = tmpfile(); ok = tf != 0;
    if (tf) { ini_ligne(tf, MT_DS4); rewind(tf); if (!fgets(ligne, sizeof ligne, tf)) ligne[0] = 0; fclose(tf); }
    map_defaut(maps[MT_DS4]);
    ok = ok && manettes_ini(ligne) && !memcmp(avant, maps[MT_DS4], sizeof avant);
    if (!ok) test_ko++;
    printf("  %-44s %s\n", "aller-retour dans le .ini", ok ? "ok" : "ÉCHEC");
    printf("    %s", ligne);
    map_defaut(maps[MT_DS4]);
    printf("%s : %d échec(s)\n", test_ko ? "ÉCHEC" : "Tout est bon", test_ko);

#ifdef _WIN32
    printf("\nManettes branchées sur ce PC :\n");
    charge_dll();
    Trouve t[16]; int n = scan(t);
    if (!n) printf("  aucune\n");
    for (int i = 0; i < n; i++) {
        Dev *d = &dev[i]; int o = i < NDEV && ouvre(d, &t[i]);
        printf("  %d. %s  [%s]%s\n", i + 1, o ? d->nom : t[i].nom, TYPE_NOM[t[i].type], o ? "" : "  (ouverture impossible)");
    }
    if (n) {
        printf("Appuyez sur des boutons (10 secondes) :\n");
        u64 last[NDEV]; memset(last, 0xff, sizeof last);
        for (int k = 0; k < 500; k++) {
            for (int i = 0; i < NDEV; i++) if (dev[i].on) {
                Dev *d = &dev[i];
                if (!(d->kind == K_HID ? lit_hid(d) : d->kind == K_XI ? lit_xi(d) : lit_mm(d))) { printf("  %s : débranchée\n", d->nom); ferme(d); continue; }
                if (d->src == last[i]) continue;
                last[i] = d->src; printf("  %s :", d->nom); char tb[24];
                for (int s2 = 0; s2 < S_N; s2++) if (d->src >> s2 & 1) printf(" %s", src_nom(d->type, s2, tb, sizeof tb));
                printf("  -> PS1 %04x\n", manettes_vers_ps1(d->type, d->src)); fflush(stdout);
            }
            Sleep(20);
        }
        for (int i = 0; i < NDEV; i++) if (dev[i].on) {
            if (dev[i].kind == K_HID) printf("  %s : %u rapports reçus (dernier : n° 0x%02x, %d octets)\n", dev[i].nom, dev[i].nrap, dev[i].der_id, dev[i].der_len);
            if (dev[i].kind == K_HID) { printf("    début du dernier rapport :"); for (int k = 0; k < 14; k++) printf(" %02x", dev[i].buf[k]); printf("\n"); }
            ferme(&dev[i]);
        }
    }
#endif
    return test_ko;
}
