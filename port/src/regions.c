/* Contenus de l'autre version (onglets JEU et SON du menu, tout coupé par défaut) : écran titre, panneaux publicitaires
 * et musique de chargement du disque européen (SCES-00992) dans le jeu américain (SCUS-94358), ou l'inverse. L'autre
 * disque est celui des musiques de l'autre version (version.c : chemin donné, sinon cherché à côté du disque ou de
 * l'exe) ; ses fichiers sont lus à l'exécution, rien n'est copié dans le dépôt. Enquête : docs/pal_vs_usa.md.
 *
 * Écran titre et panneaux : quand le jeu lit sur le CD un secteur d'un des fichiers ci-dessous, le lecteur
 * (cdrom.c, read_next) lui sert à la place le contenu préparé ici (même fichier, même taille, mêmes secteurs) :
 *   - écran titre : ETC/CB2T1E.FBD et CB2T2E.FBD (Europe, 320 x 256, image 8 bits en (864,0) de la mémoire vidéo,
 *     palette en (768,511)) / CB2T1A.FBD et CB2T2A.FBD (USA, 320 x 240) ; T2 = écran du mode câble. L'image de
 *     l'autre version est mise à la hauteur de celle du jeu ligne par ligne (une ligne sur 15 doublée de 240 à 256,
 *     une sur 16 sautée dans l'autre sens) : sur une télévision, 256 lignes PAL et 240 lignes NTSC prennent la même
 *     hauteur, les proportions restent celles de l'original ; pas de lissage, la palette est celle de l'image.
 *   - panneaux : DATA/CRSFBD/HS.FBD (half-pipe) et TS.FBD, textures 4 bits du parcours : les panneaux Butterfinger
 *     américains sont aux mêmes places que leurs remplaçants européens (logos spoon, « Bust a Trick! »), mêmes
 *     palettes : le fichier entier de l'autre version. Dans le half-pipe américain, 6 objets de plus (panneaux spoon
 *     et Butterfinger, textures (768..831, 384..447), palettes (928,449) et (944,449)) : dans le fichier européen ces
 *     textures et palettes sont vides (transparentes), ils disparaissent comme dans la version européenne.
 *     AS3.FBD (la ville) : la version européenne a enlevé les deux panneaux Butterfinger du modèle du parcours (et
 *     rangé autrement les textures libérées) ; sur le disque américain, leurs palettes (944,451) et (960,451) sont
 *     prises du fichier européen (vides : panneaux transparents) ; sur le disque européen, rien à faire (le modèle du
 *     parcours, qui porte aussi le jeu, n'est pas touché).
 * Musique de chargement : le son 8 (à 0x8490 du fichier) de deux banques, SOUND/ETC/SEL_SE.VB (menus) et
 * SOUND/ETC/SBC_SEL.VB (choix du parcours) ; les sons 0 à 7 sont les mêmes dans les deux versions. Il est joué sur la
 * voix 23 pendant les chargements : avant le menu principal (SEL_SE, Europe seulement) et avant une course (SBC_SEL).
 * Les sons n'ont pas la même longueur (SEL_SE : Europe 7,5 s en boucle, USA 4,5 s d'intro puis 6 s en boucle) : la
 * banque du jeu ne peut pas contenir l'autre. Quand la voix part au début d'un de ces sons (mêmes octets dans la
 * mémoire du SPU que ceux du disque du jeu), le SPU (spu.c) fait entendre le son de l'autre disque, décodé ici à la
 * même hauteur, avec l'enveloppe et le volume de la voix ; la voix elle-même continue comme d'habitude (état du
 * SPU inchangé) : même --hash avec ou sans cette option. Écran titre et panneaux changent les octets que le jeu lit
 * (donc --hash) seulement quand ils sont choisis ; tout coupé, rien n'est préparé ni servi. */
#include "psx.h"
#include "game.h"
#include "menu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

int cd_read_sector_user(u32 lba, u8 *out);        /* disque du jeu (cdrom.c), numéro ISO */
int cd_other_read_user(u32 lba, u8 *out);         /* autre disque (celui des musiques de l'autre version) */
int version_other_open(void);                     /* version.c : ouvre l'autre disque ; sa version, ou -1 */

int reg_title, reg_panels, reg_loadmus;           /* options (cb2native.ini) */
static int other_ver = -1;

/* ------------------------------------------------------------------ fichiers des deux disques */
static int rd(int other, u32 lba, u8 *b) { return other ? cd_other_read_user(lba, b) : cd_read_sector_user(lba, b); }
static u32 le32(const u8 *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((u32)p[3] << 24); }

/* chemin « /DATA/CRSFBD/HS.FBD » -> premier secteur et taille */
static int iso_path(int other, const char *path, u32 *lba, u32 *size) {
    u8 b[2048];
    if (!rd(other, 16, b) || memcmp(b + 1, "CD001", 5)) return 0;
    u32 dl = le32(b + 156 + 2), ds = le32(b + 156 + 10);
    while (*path == '/') path++;
    while (*path) {
        const char *e = strchr(path, '/'); size_t nl = e ? (size_t)(e - path) : strlen(path);
        int found = 0;
        for (u32 s = 0; s < (ds + 2047) / 2048 && !found; s++) {
            if (!rd(other, dl + s, b)) return 0;
            for (u32 o = 0; o + 33 < 2048 && b[o]; o += b[o]) {
                u8 len = b[o + 32]; const char *n = (const char *)b + o + 33;
                if (len < nl || o + 33 + len > 2048 || (len > nl && n[nl] != ';')) continue;
                size_t k = 0; while (k < nl && toupper((unsigned char)n[k]) == toupper((unsigned char)path[k])) k++;
                if (k < nl) continue;
                dl = le32(b + o + 2); ds = le32(b + o + 10); found = 1; break;
            }
        }
        if (!found) return 0;
        path += nl; while (*path == '/') path++;
    }
    *lba = dl; *size = ds;
    return 1;
}
/* fichier entier, en secteurs entiers (octets après la fin du fichier : ceux du disque) ; libérer avec free */
static u8 *read_file(int other, const char *path, u32 *lba, u32 *size) {
    u32 l, s; if (!iso_path(other, path, &l, &s) || !s || s > 4u << 20) return 0;
    u32 n = (s + 2047) / 2048; u8 *d = malloc((size_t)n * 2048); if (!d) return 0;
    for (u32 k = 0; k < n; k++) if (!rd(other, l + k, d + (size_t)k * 2048)) { free(d); return 0; }
    if (lba) *lba = l;
    *size = s; return d;
}

/* ------------------------------------------------------------------ secteurs servis à la place de ceux du disque */
typedef struct { u32 lba, n; u8 *data; } Sub;
static Sub subs[8]; static int nsubs;

void regions_sector(u32 lba, u8 *raw) {           /* lba absolu (00:02:00 = 150) ; raw : secteur de 2352 octets */
    if (!nsubs || lba < 150) return;
    u32 l = lba - 150;
    for (int i = 0; i < nsubs; i++)
        if (l >= subs[i].lba && l < subs[i].lba + subs[i].n) { memcpy(raw + 24, subs[i].data + (size_t)(l - subs[i].lba) * 2048, 2048); return; }
}

/* en-tête d'un FBD (20 octets) : « FB », 1, palette x y w h, image x y w h */
typedef struct { int cx, cy, cw, ch, ix, iy, iw, ih; u32 clut, img; } Fbd;
static int fbd(const u8 *d, u32 size, Fbd *f) {
    const u16 *h = (const u16 *)d;
    if (size < 20 || h[0] != 0x4246 || h[1] != 1) return 0;
    f->cx = h[2]; f->cy = h[3]; f->cw = h[4]; f->ch = h[5]; f->ix = h[6]; f->iy = h[7]; f->iw = h[8]; f->ih = h[9];
    f->clut = 20; f->img = 20 + (u32)f->cw * f->ch * 2;
    return f->img + (u32)f->iw * f->ih * 2 <= size;
}
/* place d'un mot de la mémoire vidéo (x, y) dans le fichier, 0 s'il n'y est pas */
static u32 fbd_at(const Fbd *f, int x, int y) {
    if (x >= f->cx && x < f->cx + f->cw && y >= f->cy && y < f->cy + f->ch) return f->clut + ((u32)(y - f->cy) * f->cw + (x - f->cx)) * 2;
    if (x >= f->ix && x < f->ix + f->iw && y >= f->iy && y < f->iy + f->ih) return f->img + ((u32)(y - f->iy) * f->iw + (x - f->ix)) * 2;
    return 0;
}

enum { WHOLE, RECTS, TITLE };
typedef struct { int x, y, w; } Row;             /* un bout de ligne (w mots) pris dans le fichier de l'autre version */

/* prépare le fichier path_own du disque du jeu à partir de path_other de l'autre disque */
static void prepare(const char *path_own, const char *path_other, int kind, const Row *rows, int nrows) {
    if (nsubs >= 8) return;
    u32 lo, so, sa; u8 *own = read_file(0, path_own, &lo, &so), *oth = read_file(1, path_other, 0, &sa);
    Fbd fo, fa; int ok = own && oth && fbd(own, so, &fo) && fbd(oth, sa, &fa);
    if (ok && kind == WHOLE) {
        ok = so == sa && !memcmp(own, oth, 20);
        if (ok) memcpy(own, oth, so);
    } else if (ok && kind == RECTS) {
        for (int r = 0; r < nrows && ok; r++) {
            u32 a = fbd_at(&fo, rows[r].x, rows[r].y), b = fbd_at(&fa, rows[r].x, rows[r].y);
            u32 a2 = fbd_at(&fo, rows[r].x + rows[r].w - 1, rows[r].y), b2 = fbd_at(&fa, rows[r].x + rows[r].w - 1, rows[r].y);
            ok = a && b && a2 == a + 2u * (rows[r].w - 1) && b2 == b + 2u * (rows[r].w - 1);
            if (ok) memcpy(own + a, oth + b, 2u * rows[r].w);
        }
    } else if (ok && kind == TITLE) {
        /* même palette, même largeur et même place ; hauteur du jeu, lignes de l'autre image au plus proche */
        ok = fo.cw == fa.cw && fo.ch == fa.ch && fo.iw == fa.iw && fo.ix == fa.ix && fo.iy == fa.iy && fa.ih > 0;
        if (ok) {
            memcpy(own + fo.clut, oth + fa.clut, (size_t)fo.cw * fo.ch * 2);
            for (int y = 0; y < fo.ih; y++)
                memcpy(own + fo.img + (size_t)y * fo.iw * 2, oth + fa.img + (size_t)(y * fa.ih / fo.ih) * fa.iw * 2, (size_t)fo.iw * 2);
        }
    }
    free(oth);
    if (!ok) { free(own); fprintf(stderr, "versions : %s pas préparé\n", path_own); return; }
    subs[nsubs].lba = lo; subs[nsubs].n = (so + 2047) / 2048; subs[nsubs].data = own; nsubs++;
}

/* ------------------------------------------------------------------ musique de chargement (voix du SPU) */
#define LOADMUS_OFF 0x8490u                       /* son 8 des banques SEL_SE.VB et SBC_SEL.VB */
#define HEAD 16384u                               /* octets comparés au départ de la voix */
static const char *const LOADMUS_BANK[2] = { "/SOUND/ETC/SEL_SE.VB", "/SOUND/ETC/SBC_SEL.VB" };
static struct { u8 *own, *mus; u32 own_len, mus_len; } T[2];   /* son du jeu (début), son de l'autre disque */
u32 regions_spu_alt;                              /* voix qui font entendre le son de l'autre disque */
static void lm_key_on(int v, const u8 *spu_ram, u32 addr, u32 pitch);   /* musique qui continue pendant les chargements (plus bas) */
extern int reg_usmus;
static struct { const u8 *mus; u32 len, pos, counter, rep; s16 dec[28], old, older, last; u8 flags; } A[24];
static const int fpos[5] = { 0, 60, 115, 98, 122 }, fneg[5] = { 0, 0, -52, -55, -60 };

static void alt_decode(int v) {
    const u8 *b = A[v].mus + A[v].pos;
    int shift = b[0] & 15, filt = (b[0] >> 4) & 7;
    if (shift > 12) shift = 9;
    if (filt > 4) filt = 4;
    A[v].flags = b[1];
    if (b[1] & 4) A[v].rep = A[v].pos;
    for (int i = 0; i < 28; i++) {
        int nib = (b[2 + i / 2] >> ((i & 1) * 4)) & 15;
        s32 s = ((s32)(s16)(nib << 12)) >> shift;
        s += (A[v].old * fpos[filt] + A[v].older * fneg[filt] + 32) >> 6;
        if (s > 32767) s = 32767; if (s < -32768) s = -32768;
        A[v].dec[i] = (s16)s; A[v].older = A[v].old; A[v].old = (s16)s;
    }
}
/* une voix part (spu.c, key_on) à l'adresse addr de la mémoire du SPU : si c'est le début d'un des deux sons de
 * chargement du jeu (mêmes octets), elle fera entendre celui de l'autre disque */
void regions_spu_key_on(int v, const u8 *spu_ram, u32 addr, u32 pitch) {
    regions_spu_alt &= ~(1u << v);
    lm_key_on(v, spu_ram, addr, pitch);
    if (!reg_loadmus) return;
    for (int k = 0; k < 2; k++) {
        if (!T[k].mus || addr + T[k].own_len > 512 * 1024 || memcmp(spu_ram + addr, T[k].own, T[k].own_len)) continue;
        memset(&A[v], 0, sizeof A[v]);
        A[v].mus = T[k].mus; A[v].len = T[k].mus_len;
        alt_decode(v);
        regions_spu_alt |= 1u << v;
        return;
    }
}
/* échantillon suivant de la voix v (avant l'enveloppe), comme spu_tick le fait pour la mémoire du SPU */
s32 regions_spu_sample(int v, u32 pitch) {
    u32 idx = A[v].counter >> 12, frac = A[v].counter & 0xfff;
    s32 s0 = idx ? A[v].dec[idx - 1] : A[v].last, s1 = A[v].dec[idx];
    s32 smp = s0 + (((s1 - s0) * (s32)frac) >> 12);
    if (pitch > 0x3fff) pitch = 0x3fff;
    A[v].counter += pitch;
    while ((A[v].counter >> 12) >= 28) {
        A[v].counter -= 28 << 12;
        A[v].last = A[v].dec[27];
        if (A[v].flags & 1) {
            if (!(A[v].flags & 2)) { regions_spu_alt &= ~(1u << v); break; }   /* fin sans boucle : silence */
            A[v].pos = A[v].rep;
        } else A[v].pos += 16;
        if (A[v].pos + 16 > A[v].len) { regions_spu_alt &= ~(1u << v); break; }
        alt_decode(v);
    }
    return smp;
}
/* ------------------------------------------------------------------ musique qui ne s'arrête pas pendant les chargements
 * « des fois j'ai la musique au chargement, des fois non » (le propriétaire, 7 décembre 2026). Le jeu lance le son 8
 * (SEL_SE.VB : menus, SBC_SEL.VB : avant une course) au début de certains chargements seulement, et il se coupe dès que
 * le jeu charge d'autres sons dans la mémoire du SPU : avant une course, environ 3 s de silence à la fin du chargement ;
 * d'autres chargements n'en ont pas du tout. Ici, seulement dans ce qu'on entend (l'état du SPU et la mémoire du jeu ne
 * changent pas : même --hash) : quand le jeu se tait pendant qu'il lit des données sur le CD, ce son reprend, là où le
 * jeu l'avait laissé s'il venait de le jouer (sinon au début), avec un fondu, et s'efface dès que le jeu fait de nouveau
 * entendre quelque chose ou que la lecture s'arrête. Son du disque du joueur, décodé au lancement (rien de stocké).
 * Option « Musique pendant les chargements » (reg_usmus, oui par défaut). Jamais avant le premier départ de ce son par
 * le jeu : pas de musique au lancement, jusqu'à l'écran titre. */
int cd_lit_donnees(void);
#define LM_HZ 44100
static struct { s16 *pcm; u32 n, loop, pitch; u8 head[64]; } LMS[2];   /* pitch : la dernière hauteur du jeu pour ce son */
static struct { u64 t, rd, loud, t0, pos; int k, on, recent, ever; float g; } LM;   /* pos : en 1/4096 d'échantillon */
static float lm_gain = 0.68f;                     /* niveau du son 8 dans le jeu (voix 23, volume 0xC0) : mesuré */
static void lm_prepare(void) {
    for (int k = 0; k < 2; k++) {
        free(LMS[k].pcm); memset(&LMS[k], 0, sizeof LMS[k]);
        u32 sz; u8 *f = read_file(0, LOADMUS_BANK[k], 0, &sz);
        if (!f || sz < LOADMUS_OFF + 4096) { free(f); continue; }
        u32 nb = (sz - LOADMUS_OFF) / 16, n = 0, loop = 0; int old = 0, older = 0;
        s16 *pcm = malloc((size_t)nb * 28 * sizeof *pcm);
        if (!pcm) { free(f); continue; }
        for (u32 b = 0; b < nb; b++) {
            const u8 *p = f + LOADMUS_OFF + b * 16;
            int shift = p[0] & 15, filt = (p[0] >> 4) & 7;
            if (shift > 12) shift = 9;
            if (filt > 4) filt = 4;
            if (p[1] & 4) loop = n;
            for (int i = 0; i < 28; i++) {
                int nib = (p[2 + i / 2] >> ((i & 1) * 4)) & 15;
                s32 s = ((s32)(s16)(nib << 12)) >> shift;
                s += (old * fpos[filt] + older * fneg[filt] + 32) >> 6;
                if (s > 32767) s = 32767; if (s < -32768) s = -32768;
                pcm[n++] = (s16)s; older = old; old = s;
            }
            if (p[1] & 1) break;                      /* fin du son (boucle vers loop) */
        }
        memcpy(LMS[k].head, f + LOADMUS_OFF, 64);
        free(f);
        if (n < LM_HZ) { free(pcm); continue; }
        LMS[k].pcm = pcm; LMS[k].n = n; LMS[k].loop = loop < n ? loop : 0; LMS[k].pitch = 0x1000;
    }
    { const char *e = getenv("CB2_LM_GAIN"); if (e) lm_gain = (float)atof(e); }
}
/* le jeu ne joue pas toujours ce son à la même hauteur : 0x1000 sur les écrans des modes et du rider, 0x0DC9 sur
 * l'écran TOUR COMPETITION (« le son s'accélère », 7 décembre 2026) : on garde celle du dernier départ */
static void lm_key_on(int v, const u8 *spu_ram, u32 addr, u32 pitch) {
    (void)v;
    for (int k = 0; k < 2; k++)
        if (LMS[k].pcm && addr + 64 <= 512 * 1024 && !memcmp(spu_ram + addr, LMS[k].head, 64)) { LM.k = k; LM.t0 = LM.t; LM.recent = 1; LM.ever = 1; if (pitch >= 0x400 && pitch <= 0x2000) LMS[k].pitch = pitch; return; }
}
void regions_loadmus_mix(s32 *L, s32 *R) {
    LM.t++;
    if (cd_lit_donnees()) LM.rd = LM.t;
    s32 a = (*L < 0 ? -*L : *L) + (*R < 0 ? -*R : *R);
    if (a > 120) LM.loud = LM.t;
    if (!reg_usmus || !LMS[LM.k].pcm) { LM.on = 0; return; }
    /* rien avant que le jeu ait joué ce son une première fois (après le lancement) : au démarrage, les lectures du
     * CD passent en accéléré (intro_ff, main.c) et le propriétaire ne veut pas de musique avant l'écran titre */
    if (!LM.ever) { LM.on = 0; return; }
    int lit = LM.t - LM.rd < LM_HZ * 4 / 10;     /* le CD lit (ou vient de lire) */
    u64 sil = LM.t - LM.loud;
    if (!LM.on) {
        int suite = LM.recent && LM.t - LM.t0 < (u64)LM_HZ * 60;   /* le jeu vient de jouer ce son : on le continue */
        if (lit && sil > (u64)(suite ? LM_HZ / 8 : LM_HZ * 6 / 10)) {
            const u32 n = LMS[LM.k].n, lp = LMS[LM.k].loop; u64 x = suite ? (LM.t - LM.t0) * LMS[LM.k].pitch >> 12 : 0;
            x = x < n ? x : lp + (x - n) % (n - lp ? n - lp : 1);
            LM.pos = x << 12;
            LM.on = 1; LM.g = 0;
        }
        return;
    }
    int fin = sil < LM_HZ / 100 || LM.t - LM.rd > (u64)LM_HZ * 3 / 2;   /* le jeu se fait entendre, ou le chargement est fini */
    if (fin) { LM.g -= 1.0f / (LM_HZ * 0.3f); if (LM.g <= 0) { LM.on = 0; LM.recent = 0; return; } }
    else if (LM.g < 1) { LM.g += 1.0f / (LM_HZ * 0.25f); if (LM.g > 1) LM.g = 1; }
    const s16 *p = LMS[LM.k].pcm; const u32 n = LMS[LM.k].n, i = (u32)(LM.pos >> 12), fr = (u32)(LM.pos & 4095);
    s32 a0 = p[i], a1 = p[i + 1 < n ? i + 1 : LMS[LM.k].loop];
    s32 s = (s32)((a0 + (((a1 - a0) * (s32)fr) >> 12)) * LM.g * lm_gain);
    LM.pos += LMS[LM.k].pitch;                  /* à la hauteur du jeu */
    if ((LM.pos >> 12) >= n) LM.pos -= (u64)(n - LMS[LM.k].loop) << 12;
    *L += s; *R += s;
}

static void prepare_loadmus(void) {
    for (int k = 0; k < 2; k++) {
        u32 so, sa; u8 *own = read_file(0, LOADMUS_BANK[k], 0, &so), *oth = read_file(1, LOADMUS_BANK[k], 0, &sa);
        /* les sons 0 à 7 de la banque sont les mêmes dans les deux versions : sinon ce n'est pas le fichier attendu */
        if (own && oth && so >= LOADMUS_OFF + 4096 && sa >= LOADMUS_OFF + 4096 && !memcmp(own, oth, LOADMUS_OFF)) {
            T[k].own_len = so - LOADMUS_OFF < HEAD ? (so - LOADMUS_OFF) & ~15u : HEAD;
            T[k].mus_len = (sa - LOADMUS_OFF) & ~15u;
            T[k].own = malloc(T[k].own_len); T[k].mus = malloc(T[k].mus_len);
            if (T[k].own && T[k].mus) { memcpy(T[k].own, own + LOADMUS_OFF, T[k].own_len); memcpy(T[k].mus, oth + LOADMUS_OFF, T[k].mus_len); }
            else { free(T[k].own); free(T[k].mus); T[k].own = T[k].mus = 0; }
        } else fprintf(stderr, "versions : musique de chargement de %s pas préparée\n", LOADMUS_BANK[k]);
        free(own); free(oth);
    }
}

/* ------------------------------------------------------------------ musique pendant les chargements (disque US)
 * Option « Musique pendant les chargements » (reg_usmus, activée par défaut, clé musique_pendant_chargements) : le jeu
 * européen joue le son 8 de la banque chargée (voix 23, hauteur 0x1000, volume 0xC0) à chaque départ des écrans des
 * modes (MODE_SEL) et du rider (MAIN_SEL) ; le jeu américain ne le fait qu'au départ d'une course quand le mode
 * (0x800570E0) vaut 0 (Compétition, banque SBC_SEL) : rien avant l'écran du rider (« Now Loading »), rien au départ
 * des courses des autres modes ni au retour à l'écran des modes. Ici, sur le disque américain seulement, quand le
 * code de ces écrans appelle la fonction qui prépare le chargement suivant à l'un de ces endroits (adresse de retour,
 * appel et 16 mots qui le précèdent vérifiés : le code est bien celui du disque américain), on fait d'abord jouer ce son
 * par la fonction des bruitages du jeu (0x80015C8C), comme le fait le jeu européen à ces endroits ; registres rendus
 * tels quels. Le son est celui du disque américain (SEL_SE : 4,5 s d'intro puis 6 s en boucle ; avec « Musique de
 * chargement de la version PAL », celui du disque européen). Disque européen et Remix : rien ne change. */
int reg_usmus = 1;
int regions_us_watch;                             /* lu par game_try (game.c) au début de chaque bloc */
#define US_MODE 0x800570E0u                       /* mode de jeu (Europe : 0x80057420) */
#define US_SFX  0x80015C8Cu                       /* bruitage n sur les voix données (Europe : 0x80015D18) */
/* adresse de retour (overlays du disque américain chargés à 0x8005AB68), fonction appelée, CRC32 des 64 octets avant le
 * retour, son joué seulement si le mode n'est pas 0 */
static const struct { u32 ra, fn, crc; int if_mode; } US_SITES[] = {
    /* MODE_SEL (Europe : 0x8005B5F0, 0x8005B628, 0x8005B6A8) */
    { 0x8005B298, 0x8001C208, 0xF5BF64B7, 0 }, { 0x8005B2BC, 0x8001C67C, 0x8079F43F, 0 },
    { 0x8005B344, 0x8001C67C, 0xA0B9BEBF, 0 }, { 0x8005B354, 0x8001C208, 0x2E0A8955, 0 },
    /* MAIN_SEL : mode 2 (Europe 0x8005B56C) ; retour aux modes si mode != 0 (0x8005B984) ; course, mode != 0 (0x8005B9C0) */
    { 0x8005B210, 0x8001C67C, 0x1DE148DF, 0 }, { 0x8005B60C, 0x8001C130, 0x024AAFB6, 1 },
    { 0x8005B678, 0x8001C67C, 0xFC7C9CC4, 0 }, { 0x8005B688, 0x8001C67C, 0x510FDEC7, 0 },
};
static u32 crc_ram(u32 a, u32 n) {
    u32 c = ~0u;
    for (u32 i = 0; i < n; i++) { c ^= LB(a + i); for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1; }
    return ~c;
}
void regions_us_call(u32 pc) {                    /* début d'un bloc en pc, dans 0x8001C000..0x8001CFFF */
    Cpu *c = &P->cpu; u32 ra = c->r[31];
    for (unsigned i = 0; i < sizeof US_SITES / sizeof *US_SITES; i++) {
        if (US_SITES[i].fn != pc || US_SITES[i].ra != ra) continue;
        if (LW(ra - 8) != (0x0C000000u | ((pc >> 2) & 0x03FFFFFFu)) || crc_ram(ra - 64, 64) != US_SITES[i].crc) return;
        if (US_SITES[i].if_mode && !LW(US_MODE)) return;
        u32 r[32], hi = c->hi, lo = c->lo, npc = c->next_pc; memcpy(r, c->r, sizeof r);
        if (P->trace) fprintf(stderr, "[versions %u] musique pendant le chargement (appel %08X depuis %08X)\n", P->frames, pc, ra - 8);
        game_call(US_SFX, 4, 0x1000, 0x800000, 8, 0xC0);
        memcpy(c->r, r, sizeof r); c->hi = hi; c->lo = lo; c->pc = pc; c->next_pc = npc;
        return;
    }
}

/* ------------------------------------------------------------------ préparation (au lancement, à chaque changement) */
void regions_apply(void) {
    regions_us_watch = reg_usmus && cb2_version == CB2_USA;
    if (cb2_version == CB2_EUROPE || cb2_version == CB2_USA) lm_prepare();
    for (int i = 0; i < nsubs; i++) free(subs[i].data);
    nsubs = 0; regions_spu_alt = 0; other_ver = -1;
    for (int k = 0; k < 2; k++) { free(T[k].own); free(T[k].mus); T[k].own = T[k].mus = 0; }
    if (!(reg_title || reg_panels || reg_loadmus) || (cb2_version != CB2_EUROPE && cb2_version != CB2_USA)) return;
    other_ver = version_other_open();
    if (other_ver < 0) return;
    int eu = cb2_version == CB2_EUROPE;
    if (reg_title) {
        prepare(eu ? "/ETC/CB2T1E.FBD" : "/ETC/CB2T1A.FBD", eu ? "/ETC/CB2T1A.FBD" : "/ETC/CB2T1E.FBD", TITLE, 0, 0);
        prepare(eu ? "/ETC/CB2T2E.FBD" : "/ETC/CB2T2A.FBD", eu ? "/ETC/CB2T2A.FBD" : "/ETC/CB2T2E.FBD", TITLE, 0, 0);
    }
    if (reg_panels) {
        prepare("/DATA/CRSFBD/HS.FBD", "/DATA/CRSFBD/HS.FBD", WHOLE, 0, 0);
        prepare("/DATA/CRSFBD/TS.FBD", "/DATA/CRSFBD/TS.FBD", WHOLE, 0, 0);
        static const Row as3[] = { { 944, 451, 16 }, { 960, 451, 16 } };   /* palettes des deux panneaux Butterfinger */
        if (!eu) prepare("/DATA/CRSFBD/AS3.FBD", "/DATA/CRSFBD/AS3.FBD", RECTS, as3, 2);
    }
    if (reg_loadmus) prepare_loadmus();
}

/* ------------------------------------------------------------------ menu (onglets JEU et SON) et réglages */
static const char *label(int on) {
    if (!on) return "d'origine";
    if (other_ver < 0) return "autre version introuvable";
    return other_ver == CB2_USA ? "de la version US" : "de la version PAL";
}
int regions_menu_lines(MenuLine *out) {
    if (cb2_version != CB2_EUROPE && cb2_version != CB2_USA) return 0;
    /* menu F1 : les deux valeurs côte à côte, celle du jeu d'origine (la 1re) en blanc */
    /* (l'autre disque n'est cherché qu'une fois une option allumée : « introuvable » seulement pour une option allumée) */
    const char *autre = cb2_version == CB2_EUROPE ? "de la version US" : "de la version PAL";
    const char *v[2] = { label(0), autre }, *w[2] = { label(0), label(1) };
    static const char *const US[2] = { "non (jeu d'origine)", "oui, sans trou" };
    snprintf(out[0].label, sizeof out[0].label, "Écran titre"); menu_valeurs(&out[0], 2, reg_title, 0, reg_title ? w : v);
    snprintf(out[1].label, sizeof out[1].label, "Panneaux publicitaires"); menu_valeurs(&out[1], 2, reg_panels, 0, reg_panels ? w : v);
    snprintf(out[2].label, sizeof out[2].label, "Musique de chargement"); menu_valeurs(&out[2], 2, reg_loadmus, 0, reg_loadmus ? w : v);
    snprintf(out[3].label, sizeof out[3].label, "Musique pendant les chargements"); menu_valeurs(&out[3], 2, reg_usmus, 0, US);
    out[3].nouveau = 1;                           /* ligne absente du jeu d'origine (libellé dans le style du Remix) */
    return 4;
}
void regions_menu_toggle(int line) {
    if (line == 0) reg_title ^= 1; else if (line == 1) reg_panels ^= 1; else if (line == 2) reg_loadmus ^= 1;
    else if (line == 3) reg_usmus ^= 1; else return;
    regions_apply();
}
int regions_ini(const char *k, int v) {           /* 1 si la clé est d'ici */
    if (!strcmp(k, "ecran_titre_autre_version")) reg_title = !!v;
    else if (!strcmp(k, "panneaux_autre_version")) reg_panels = !!v;
    else if (!strcmp(k, "musique_chargement_autre_version")) reg_loadmus = !!v;
    else if (!strcmp(k, "musique_pendant_chargements")) reg_usmus = !!v;
    else return 0;
    return 1;
}
void regions_ini_save(FILE *f) {
    fprintf(f, "ecran_titre_autre_version=%d\npanneaux_autre_version=%d\nmusique_chargement_autre_version=%d\nmusique_pendant_chargements=%d\n", reg_title, reg_panels, reg_loadmus, reg_usmus);
}
