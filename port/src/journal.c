/* Journal général du portage : voir journal.h. Rien n'y dépend du jeu en cours (le portage marche sans lui) ; aucune
 * écriture dans la mémoire du jeu (--hash identique avec ou sans). */
#include "journal.h"
#include "psx.h"
#include "menu.h"
#include <stdarg.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
static CRITICAL_SECTION cs; static int cs_ok;
static void lock(void) { if (!cs_ok) { InitializeCriticalSection(&cs); cs_ok = 1; } EnterCriticalSection(&cs); }
static void unlock(void) { LeaveCriticalSection(&cs); }
static double now_ms(void) { static LARGE_INTEGER f; LARGE_INTEGER t; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return (double)t.QuadPart * 1000.0 / (double)f.QuadPart; }
#else
static void lock(void) {} static void unlock(void) {}
static double now_ms(void) { return (double)clock() * 1000.0 / CLOCKS_PER_SEC; }
#endif

#define J_MAX (5L << 20)                       /* 5 Mo : au-delà, une dernière ligne et plus rien */
int journal_off;
static FILE *jf; static long jn; static int jcut; static double j_t0, j_flush;
static char j_opts[400];

/* ------------------------------------------------------------------ fichier */
static void decale(const char *path) {         /* x.log -> x.1.log -> x.2.log */
    char b[3][720]; const char *dot = strrchr(path, '.'); size_t n = dot ? (size_t)(dot - path) : strlen(path);
    snprintf(b[0], sizeof b[0], "%s", path);
    for (int i = 1; i < 3; i++) snprintf(b[i], sizeof b[i], "%.*s.%d%s", (int)n, path, i, dot ? dot : ".log");
    remove(b[2]); rename(b[1], b[2]); rename(b[0], b[1]);
}
void journal_ouvre(const char *path) {
    if (journal_off || !path || jf) return;
    decale(path);
    jf = fopen(path, "w"); if (!jf) return;
    setvbuf(jf, 0, _IOFBF, 1 << 16);
    j_t0 = j_flush = now_ms(); jn = 0; jcut = 0;
    time_t t = time(0); char ts[64]; strftime(ts, sizeof ts, "%Y-%m-%d %H:%M:%S", localtime(&t));
    jn += fprintf(jf, "=== cb2native : journal du %s ===\n", ts);
}
FILE *journal_fichier(void) { return jf; }
void journal_vide(void) { lock(); if (jf) fflush(jf); j_flush = now_ms(); unlock(); }
static void jv(const char *fmt, va_list ap) {
    if (!jf || jcut) return;
    double t = now_ms();
    char line[1200]; int k = snprintf(line, sizeof line, "[%8.2f s | image %6u] ", (t - j_t0) / 1000, P ? P->frames : 0);
    vsnprintf(line + k, sizeof line - k, fmt, ap);
    lock();
    if (jn > J_MAX) { fprintf(jf, "%s\n... journal coupé à 5 Mo\n", line); jcut = 1; fflush(jf); unlock(); return; }
    jn += fprintf(jf, "%s\n", line);
    if (t - j_flush > 1000) { fflush(jf); j_flush = t; }
    unlock();
}
void journal(const char *fmt, ...) { va_list ap; va_start(ap, fmt); jv(fmt, ap); va_end(ap); }
void journal_fichier_texte(const char *titre, const char *path) {
    if (!jf) return;
    FILE *f = fopen(path, "r");
    if (!f) { journal("%s : %s absent", titre, path); return; }
    journal("%s (%s) :", titre, path);
    char l[800]; int n = 0;
    lock();
    while (fgets(l, sizeof l, f) && n++ < 200) { l[strcspn(l, "\r\n")] = 0; if (l[0]) jn += fprintf(jf, "    %s\n", l); }
    unlock();
    fclose(f);
}

/* ------------------------------------------------------------------ écran (overlay chargé) et mode de jeu
 * Les fichiers .BIN de la racine du disque sont listés une fois (32 premiers octets de chacun) ; l'écran est celui dont
 * le début est à l'adresse des overlays. Comparé seulement quand ces 32 octets changent. */
typedef struct { char nom[16]; u8 sig[32]; } Ovl;
static Ovl ov[96]; static int nov = -1; static u8 cur_sig[32]; static char ecran[16] = "?";
static void liste(void) {
    nov = 0;
    u8 pvd[2048]; if (!cd_read_sector_user(16, pvd) || memcmp(pvd + 1, "CD001", 5)) return;
    u32 dl = pvd[158] | pvd[159] << 8 | pvd[160] << 16 | (u32)pvd[161] << 24, ds = pvd[166] | pvd[167] << 8 | pvd[168] << 16 | (u32)pvd[169] << 24;
    for (u32 s = 0; s < (ds + 2047) / 2048 && s < 8; s++) {
        u8 b[2048]; if (!cd_read_sector_user(dl + s, b)) return;
        for (u32 o = 0; o < 2048 && b[o] && nov < 96; o += b[o]) {
            int len = b[o + 32]; const char *n = (const char *)b + o + 33;
            if (len < 5 || len > 15) continue;
            char nm[16]; memcpy(nm, n, len); nm[len] = 0; char *sc = strchr(nm, ';'); if (sc) *sc = 0;
            size_t l = strlen(nm); if (l < 5 || strcmp(nm + l - 4, ".BIN")) continue;
            u32 lba = b[o + 2] | b[o + 3] << 8 | b[o + 4] << 16 | (u32)b[o + 5] << 24; u8 d[2048];
            if (!cd_read_sector_user(lba, d)) continue;
            snprintf(ov[nov].nom, sizeof ov[nov].nom, "%s", nm); memcpy(ov[nov].sig, d, 32); nov++;
        }
    }
}
const char *journal_ecran(void) { return ecran; }
void journal_vblank(void) {
    if (!jf || !P) return;
    static u32 last_f; if (P->frames - last_f < 5) return;   /* 10 fois par seconde suffit */
    last_f = P->frames;
    const u8 *m = P->ram + (cb2_ovl & 0x1fffff);
    if (memcmp(m, cur_sig, 32)) {
        memcpy(cur_sig, m, 32);
        if (nov < 0) liste();
        const char *n = "?"; for (int i = 0; i < nov; i++) if (!memcmp(ov[i].sig, m, 32)) { n = ov[i].nom; break; }
        if (strcmp(n, ecran)) { snprintf(ecran, sizeof ecran, "%s", n); if (strcmp(n, "?")) journal("écran : %s", ecran); }
    }
    if (cb2_version == CB2_EUROPE) {           /* mode de jeu (adresse européenne) */
        static int mode = -1; int v = P->ram[0x57420];
        if (v != mode) { if (mode >= 0) journal("mode de jeu : %d -> %d", mode, v); mode = v; }
    }
    if (now_ms() - j_flush > 1000) journal_vide();
}

/* ------------------------------------------------------------------ images affichées : compteur et lags */
#define NT 256
static double ti[NT]; static float du[NT]; static int nt;   /* instants et durées des dernières images */
static double j_last; static u32 jg_f[64]; static double jg_t[64]; static int ng;
static long n_img, n_lag; static double t_first;
static int lag_sec; static double lag_t;
/* régularité, après les 3 premières secondes (chargement) : écarts entre deux images affichées, plus de 20 ms (un
 * rafraîchissement manqué à 60 Hz), le pire, la moyenne */
static long r_n, r_late; static double r_sum, r_max;
void journal_options(const char *txt) { lock(); snprintf(j_opts, sizeof j_opts, "%s", txt); unlock(); }
void journal_image(double t, int pause) {
    if (!t_first) t_first = t;
    if (pause || !j_last) { j_last = pause ? 0 : t; return; }
    float d = (float)(t - j_last); j_last = t;
    ti[nt % NT] = t; du[nt % NT] = d; nt++; n_img++;
    if (t - t_first > 3000) { r_n++; r_sum += d; if (d > r_max) r_max = d; if (d > 20.0f) r_late++; }
    jg_f[ng % 64] = gpu_flips; jg_t[ng % 64] = t; ng++;
    if (d > 33.0f) {
        n_lag++;
        if (t - lag_t > 1000) { if (lag_sec > 5) journal("lag : %d autres images lentes dans la seconde", lag_sec - 5); lag_sec = 0; lag_t = t; }
        if (++lag_sec <= 5) { char o[400]; lock(); snprintf(o, sizeof o, "%s", j_opts); unlock(); journal("lag : image de %.0f ms (écran %s ; %s)", d, ecran, o); }
    }
}
JournalFps journal_fps(void) {
    JournalFps r = { 0, 0, 0, 0 };
    if (nt < 4) return r;
    double t = ti[(nt - 1) % NT]; int a = 0; float pire = 0;
    for (int i = nt - 1; i >= 0 && i > nt - NT; i--) {
        double ti_ = ti[i % NT];
        if (t - ti_ <= 500) a++;
        if (t - ti_ <= 1000 && du[i % NT] > pire) pire = du[i % NT];
        if (t - ti_ > 1000) break;
    }
    r.fps = a > 1 ? (float)(a * 1000.0 / 500.0) : 0; r.pire_ms = pire;
    /* images du jeu : changements de l'image affichée par le jeu sur la dernière seconde */
    int k = ng - 1, j = k; while (j > 0 && j > ng - 64 && t - jg_t[(j - 1) % 64] <= 1000) j--;
    if (k > j && jg_t[k % 64] > jg_t[j % 64]) r.jeu_fps = (float)((jg_f[k % 64] - jg_f[j % 64]) * 1000.0 / (jg_t[k % 64] - jg_t[j % 64]));
    r.ok = 1;
    return r;
}
void journal_ferme(void) {
    if (!jf) return;
    double t = now_ms(), s = (t - j_t0) / 1000, sv = t_first ? (t - t_first) / 1000 : 0;
    journal("fin : %.0f s, %u VBlank, %ld images affichées (%.1f par seconde en moyenne), %ld lags (> 33 ms)", s, P ? P->frames : 0, n_img, sv > 0 ? n_img / sv : 0.0, n_lag);
    if (r_n) journal("régularité (après 3 s) : %ld images, écart moyen %.2f ms, pire %.1f ms, %ld écarts de plus de 20 ms (%.1f par 10 s)",
                     r_n, r_sum / r_n, r_max, r_late, r_sum > 0 ? r_late * 10000.0 / r_sum : 0.0);
    lock(); fclose(jf); jf = 0; unlock();
}

/* ------------------------------------------------------------------ chien de garde (voir journal.h)
 * La boucle principale (fenêtre : main.c, win_vblank) appelle journal_progres à chaque tour ; un fil à part regarde
 * toutes les 250 ms si le compteur a bougé. Gel = plus de 3 s sans un tour : une ligne « GEL » (étape du fil principal,
 * dernier événement, état de la fenêtre et du jeu), redite toutes les 10 s, puis « reprise » quand ça repart. Ce fil
 * ne prend que le verrou du journal (tenu le temps d'un fprintf) : il écrit même si le fil principal est bloqué. */
static volatile long j_prog;
static const char *volatile j_etape = "démarrage";
static char j_evt[2][240]; static double j_evt_t[2]; static volatile long j_evt_i = -1;
static void (*j_etat)(char *, size_t);
void journal_progres(void) { j_prog++; }
void journal_etape(const char *e) { j_etape = e; }
void journal_evenement(const char *fmt, ...) {
    int i = j_evt_i < 0 ? 0 : !j_evt_i;           /* deux places : le chien lit l'une pendant qu'on écrit l'autre */
    va_list ap; va_start(ap, fmt); vsnprintf(j_evt[i], sizeof j_evt[i], fmt, ap); va_end(ap);
    j_evt_t[i] = now_ms(); j_evt_i = i;
}
#ifdef _WIN32
static DWORD WINAPI chien(LPVOID arg) {
    (void)arg;
    long vu = j_prog; double t_vu = now_ms(), dit = 0;
    for (;;) {
        Sleep(250);
        double t = now_ms(); long p = j_prog;
        if (p != vu) {
            if (dit) { journal("chien de garde : la boucle principale repart après %.1f s", (t - t_vu) / 1000); journal_vide(); }
            vu = p; t_vu = t; dit = 0;
        } else if (t - t_vu > 3000 && (!dit || t - dit >= 10000)) {
            char e[700] = "", ev[300] = "aucun"; long i = j_evt_i;
            if (i >= 0) snprintf(ev, sizeof ev, "%s, il y a %.1f s", j_evt[i], (t - j_evt_t[i]) / 1000);
            if (j_etat) j_etat(e, sizeof e);
            journal("GEL : la boucle principale ne progresse plus depuis %.1f s (étape : %s ; dernier événement : %s) ; %s",
                    (t - t_vu) / 1000, j_etape ? j_etape : "?", ev, e);
            journal_vide(); dit = t;
        }
        if (jf && t - j_flush > 1000) journal_vide();
    }
    return 0;
}
void journal_chien(void (*etat)(char *, size_t)) {
    static int on; if (on || !jf) return;
    j_etat = etat; lock(); unlock();               /* verrou créé ici, pas par deux fils à la fois */
    HANDLE h = CreateThread(0, 0, chien, 0, 0, 0);
    if (h) { CloseHandle(h); on = 1; }
}
#else
void journal_chien(void (*etat)(char *, size_t)) { (void)etat; }
#endif
