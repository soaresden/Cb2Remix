/* Sous-titres du commentateur (menu F1, onglet SON, ligne « Sous-titres du commentateur » ; désactivés par
 * défaut ; .ini : sous_titres_commentateur=1 ; test : --sous-titres).
 *
 * Le commentateur parle toujours sur la voix 17 du SPU : les overlays passent par cmdq_add_bank1(0x20000, n)
 * (0x80016AB0, main_h.c ; free_play_voice 0x8006ADFC, sbc1_play_voice 0x80069284, sbc2/hp_play_voice…) ou par la
 * file sndq_add (0x80016768) que sndq_update (0x800167D4) vide sur la voix 17 ; les menus par bank1_play(0x20000, n).
 * Le son est alors le n-ième de la banque 1 (jeu de sons de la table 0x80047C0C chargé pour l'épreuve : FR1P*, FRNET*,
 * SBC1ST*, SBC2ND*, HP*, TM, SBCRANK, VOENDING, SEL_VO…). Plutôt que de suivre quel jeu de sons est chargé, la phrase
 * est retrouvée au départ de la voix 17 (key_on de spu.c) par une clé calculée sur le son lui-même, dans la mémoire du
 * SPU : CRC32 des blocs ADPCM (octet 0 et octets 2..15 de chaque bloc de 16 ; l'octet 1, les drapeaux, est ignoré)
 * jusqu'au bloc marqué fin (drapeau 1), 512 blocs au plus. Un même son repris dans plusieurs banques (y compris celles
 * que le Remix recompose) a donc la même clé ; un son inconnu n'affiche rien.
 *
 * La table est une RECETTE, pas une donnée du jeu : des clés (entiers) et des phrases transcrites (Whisper, puis
 * relues). Le numéro est celui de la page de correction (bav_travail/voix_commentateur.html) ; tools/soustitres.py
 * reporte ici les textes de voix_commentateur.json (bouton « Exporter » de la page).
 *
 * Affichage (fil de présentation, main.c render) : la phrase en bas de l'image pendant 2,5 s, sur un fond noir
 * semi-transparent, dans la police libre du HUD (Changa One, port/polices, OFL) intégrée à l'exe ; dessinée à la
 * taille de la fenêtre, donc nette en x1 comme en x4. Rien ne change dans le jeu (empreinte --hash identique). */
#include "psx.h"
#include "menu.h"
#include "journal.h"
#include <windows.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct { u32 cle; short n; const char *texte; } Phrase;

/* -- table (tools/soustitres.py remplace les textes par numéro) -- */
static const Phrase PHRASES[] = {
/* TABLE */
    { 0x73134F5E, 0, "Time to tear it up! We're pulling for you!" },
    { 0x9EB5B5A1, 0, "Time to tear it up! We're pulling for you!" },
    { 0xA0265532, 1, "Ready!" },
    { 0xA1603AB1, 1, "Ready!" },
    { 0xF7B17A19, 1, "Ready!" },
    { 0xBAEC466A, 2, "Go!" },
    { 0xC6442D79, 2, "Go!" },
    { 0xF0D9A5CF, 2, "Go!" },
    { 0xCFA6831A, 3, "Get in! Don't force it, feel it! It's time to shred!" },
    { 0x6760A480, 4, "There's a cliff up ahead! Let's see you catch some air!" },
    { 0x858DDD36, 4, "There's a cliff up ahead! Let's see you catch some air!" },
    { 0x6F7BBEEE, 5, "Good, but how about it? Can you shred better than that?" },
    { 0x84F675BE, 5, "Good, but how about it? Can you shred better than that?" },
    { 0x22B80B93, 6, "Great! You're in great form today! Something good could happen!" },
    { 0x75BC3AD7, 6, "Great! You're in great form today! Something good could happen!" },
    { 0x4F1634C8, 7, "Excellent! Wow! You're even better than I thought!" },
    { 0x4E1A3694, 8, "Unbelievable! You're the only one who can do that trick!" },
    { 0x56F53DAD, 8, "Unbelievable! You're the only one who can do that trick!" },
    { 0xB4187434, 9, "Fantastic! I've never seen such an awesome border!" },
    { 0xDEDF9FB3, 10, "Boo hoo, I wanna lose it!" },
    { 0xE5E61700, 10, "Boo hoo, I wanna lose it!" },
    { 0x62CC73B1, 11, "The next curve is a sharp one" },
    { 0xA68376BA, 11, "The next curve is a sharp one" },
    { 0x2F8CA7BA, 12, "Wow, you're good!" },
    { 0x8D1A527C, 12, "Wow, you're good!" },
    { 0x4A59228B, 13, "A checkpoint is coming up, you better hurry!" },
    { 0xBB713DB8, 13, "A checkpoint is coming up, you better hurry!" },
    { 0xD554AA5B, 13, "A checkpoint is coming up, you better hurry!" },
    { 0x48C5BDDA, 14, "Ha ha ha ha, I see you look terrible!" },
    { 0x0702B7D7, 15, "You almost face the white, but your waist sounded to go out like that!" },
    { 0xF871E8FE, 15, "You almost face the white, but your waist sounded to go out like that!" },
    { 0x0974FF59, 16, "Wake up! You got to lay off the late night!" },
    { 0x69EC427C, 16, "Wake up! You got to lay off the late night!" },
    { 0x0E2878C6, 17, "Time is running out! Hurry!" },
    { 0xCE6C3E9A, 17, "Time is running out! Hurry!" },
    { 0x758738CF, 18, "There's the finish line! Don't ruin it now!" },
    { 0xE4ED077F, 18, "There's the finish line! Don't ruin it now!" },
    { 0x4B62BF50, 19, "Finish!" },
    { 0x7FAEB3D5, 19, "Finish!" },
    { 0x67EC2884, 20, "Is that the best you can do? Get serious and start again!" },
    { 0x9EB715A1, 21, "Good boy next time get even better score. We want to see you break some records" },
    { 0x27833D12, 22, "That was impressive! You are so cool!" },
    { 0x03A06621, 23, "Good, a place!" },
    { 0xA5E3E120, 24, "Uncool!" },
    { 0xE7A7F364, 24, "Uncool!" },
    { 0xED448217, 24, "Uncool!" },
    { 0x3AFD3F45, 25, "Hey hey!" },
    { 0x90BCADB6, 25, "Hey hey!" },
    { 0xD1A71E4F, 25, "Hey hey!" },
    { 0x0051412F, 26, "We're all waiting to see your intense run!" },
    { 0x2C96222B, 26, "We're all waiting to see your intense run!" },
    { 0x6256FB17, 27, "Come on, is that all you got? Even though I helped you get pumped up?" },
    { 0x078EC41B, 28, "Get in! Don't force it! Feel it! It's showtime!" },
    { 0x2ED1365C, 28, "Get in! Don't force it! Feel it! It's showtime!" },
    { 0x5C2F5CE1, 29, "You win!" },
    { 0xE56361DA, 29, "You win!" },
    { 0x9D48D731, 30, "Draw!" },
    { 0xFB60A924, 30, "Draw!" },
    { 0x33C1C691, 31, "You lose!" },
    { 0x9D3E5045, 31, "You lose!" },
    { 0x79C4E817, 32, "Watch out behind you!" },
    { 0xC83CC724, 32, "Watch out behind you!" },
    { 0x30A85713, 33, "Pass him up!" },
    { 0xB6DA2686, 33, "Pass him up!" },
    { 0x4245AC61, 34, "Excellent! Wow! You're even better than I thought!" },
    { 0x28905761, 35, "Fantastic! I've never seen such an awesome boarder!" },
    { 0xDAF6BD94, 36, "Ha ha ha ha, i see you scarable!" },
    { 0x818B2654, 37, "Pass him up!" },
    { 0x95B150D1, 38, "That was a cool trick!" },
    { 0x53A99308, 39, "That was a perfect jump!" },
    { 0x46FCEC65, 40, "That was punk!" },
    { 0x8D5739D9, 41, "If that's your idea, Strand, you need some schooling!" },
    { 0x998D1198, 42, "You rank first!" },
    { 0xFC7682DB, 43, "You rank second!" },
    { 0xDFC16C3D, 44, "You rank third!" },
    { 0xDA353D60, 45, "You rank fourth!" },
    { 0xCE4EB0BF, 46, "You rank fifth!" },
    { 0xDAFEF8D7, 47, "You rank sixth!" },
    { 0xA1DC0F09, 48, "You rank seventh!" },
    { 0x896393A1, 49, "You rank eighth!" },
    { 0xB2E2E540, 50, "Keep it up and you'll win the next round too!" },
    { 0xCEEA7BF1, 51, "You're just one second back!" },
    { 0x64AC91D3, 52, "You're just two seconds back!" },
    { 0x049FB676, 53, "You're just three seconds back!" },
    { 0xFC934C09, 54, "You're just four seconds back!" },
    { 0x3943B00F, 55, "You're just five seconds back!" },
    { 0xD5344BDC, 56, "Hey guy, you're at the bottom of the pile!" },
    { 0x97726C40, 57, "Let's go to the second stage!" },
    { 0x1325144C, 58, "competition!" },
    { 0xFDCD2641, 59, "Round 1" },
    { 0x14FBD4A5, 60, "Round 2" },
    { 0xB29C9B1C, 61, "Round 3" },
    { 0x6908F88B, 62, "Round 4" },
    { 0xBFFBE23D, 63, "Round 5" },
    { 0xF8535CD5, 64, "Round 6" },
    { 0x9EF0CA22, 65, "Round 7" },
    { 0xEFD58A05, 66, "Round 8" },
    { 0x7BF77D58, 67, "Round 9" },
    { 0xA1F9E8F5, 68, "Final round!" },
    { 0x873C142C, 69, "First stage, one leg jump!" },
    { 0x093BD2A2, 70, "Second stage, extreme across" },
    { 0x3FECD478, 71, "The next curve is a sharp one" },
    { 0x3F135A50, 72, "Ha ha ha ha, you are scarrable!" },
    { 0x4C1A8DA5, 73, "Wake up! You got to lay off the late night!" },
    { 0xCAC032A3, 74, "There's the finish line! Don't ruin it now" },
    { 0xDACA4848, 75, "Good!" },
    { 0x5066B279, 76, "Great!" },
    { 0xD9F268AE, 77, "This next race features the freshest of the fresh riders around!" },
    { 0xF75CBB84, 78, "Who will smoke the competition?" },
    { 0xDB8C1CA4, 79, "The race is half through! These riders are burning up the course!" },
    { 0x6609BC0F, 80, "Go for it! No time left!" },
    { 0x839303E1, 81, "This is the final race get all you got!" },
    { 0x6C426F97, 82, "Don't let it break your face!" },
    { 0xCCDF4186, 83, "Keep getting scared, go for it!" },
    { 0xB21B8B3D, 84, "Don't just stare at his rear, pass him!" },
    { 0xDF28767F, 85, "Do be a wimp!" },
    { 0xDE2FA6F5, 86, "What are you doing?" },
    { 0x40A6BDF1, 87, "Go! Go! Go!" },
    { 0x231818C8, 88, "Time extended! Wow!" },
    { 0x7082E5B6, 89, "This race in the bag!" },
    { 0xBB298257, 90, "You smoked the competition!" },
    { 0xED81B0AE, 91, "It's too early to go to sleep!" },
    { 0x09D53160, 92, "Hey, where's your fighting spirit?" },
    { 0xE6CF90F9, 93, "Uncool!" },
    { 0x6209322F, 94, "Too bad, that's it!" },
    { 0xC1990FD2, 95, "That was a great run!" },
    { 0x13DB9392, 96, "Oh! Time to retire!" },
    { 0xCC220755, 97, "Pumped, Not enough points!" },
    { 0xD69DC23D, 98, "Show yourself next round!" },
    { 0x52AB4F81, 99, "Go on to the next round!" },
    { 0x5A09700D, 100, "These sessions are getting silly fresh! The next round is gonna smoke!" },
    { 0x133FDF5B, 101, "The next round is gonna be the fastest! Don't pass it up!" },
    { 0xCC06F7B5, 102, "Don't go out like that! Get the snow again!" },
    { 0xD4AFF4AA, 103, "Yaggi!" },
    { 0x48331BF8, 104, "Jin!" },
    { 0x3B002828, 105, "Cindy!" },
    { 0xE1DD3EDB, 106, "Irin!" },
    { 0xBCDA20AB, 107, "First!" },
    { 0xCD7F609E, 108, "Second!" },
    { 0x1CE1BDBB, 109, "Third!" },
    { 0x067ED709, 110, "Show me what you got!" },
    { 0x363C0D1B, 111, "Cool!" },
    { 0x2C8AAC12, 112, "Time is almost up!" },
    { 0x651901C7, 113, "Time's up!" },
    { 0x11644A4A, 114, "You're Grade..." },
    { 0x957DD20F, 115, "Come on! Try again!" },
    { 0x10B1F431, 116, "It's showtime!" },
    { 0x3D795386, 117, "Yaggi!" },
    { 0xBF7287C5, 118, "Go!" },
    { 0x2F240863, 119, "Get pumped up! Drop in and get fidgety fast!" },
    { 0xFAFF0E1A, 120, "Come on!" },
    { 0xA1E6C6FD, 121, "Go get em!" },
    { 0x53641A6D, 122, "Trace this" },
    { 0xA67BB4A9, 123, "Indy" },
    { 0x9873C524, 124, "Melancholy" },
    { 0xBDA81407, 125, "Method" },
    { 0x051E863C, 126, "Mute" },
    { 0x4FD432C7, 127, "Nosegrab" },
    { 0x4BCD20DC, 128, "Lien Air" },
    { 0x4115B8E2, 129, "Shifty" },
    { 0xF7B9D42F, 130, "Shuffle" },
    { 0x4602ECC8, 131, "Fail fist" },
    { 0xB8C7B1C9, 132, "Stiffie" },
    { 0xDDD86491, 133, "Tailgrab" },
    { 0x5BB647B1, 134, "Tweak" },
    { 0xA48CFD51, 135, "180" },
    { 0x9D5CC9C8, 136, "360" },
    { 0x84FE11BE, 137, "540" },
    { 0x539B0817, 138, "720" },
    { 0x5AD79BED, 139, "900" },
    { 0x279D0096, 140, "1080" },
    { 0x12EBB501, 141, "1260" },
    { 0x235DB4D1, 142, "4T Party" },
    { 0x20D1BBB3, 143, "You over there!" },
    { 0x22485A17, 144, "Wow" },
    { 0xDE23B9C3, 145, "Ally Mac" },
    { 0x946213EA, 146, "Hallelujah!" },
    { 0xC6A48ABE, 147, "Trippler!" },
    { 0x957A577F, 148, "Flip!" },
    { 0x28ADE960, 149, "McTwist!" },
    { 0xA118C6BE, 150, "Good!" },
    { 0xBC791840, 151, "Great!" },
    { 0x76E0E5E3, 152, "Unbelievable!" },
    { 0x7D7FD712, 153, "Marvelous!" },
    { 0xF19A6206, 154, "Fat air! Woohoo!" },
    { 0xDBB2526D, 155, "Fantastic!" },
    { 0x59C862C4, 156, "Finish!" },
    { 0x3932E4C7, 157, "Wow! Great! Here's the replay!" },
    { 0x86046EAA, 158, "Good job, but this time try harder!" },
    { 0x37BE40BA, 159, "Tiou!" },
    { 0x9A41EA72, 160, "Cooool Boarders!" },
    { 0xBDBA68B8, 161, "Here we go!" },
    { 0xA268347F, 162, "It's showtime!" },
    { 0xBB160028, 163, "Board park!" },
    { 0x56AD2F73, 164, "Free ride!" },
    { 0xBBA3C91E, 165, "Half pipe!" },
    { 0xDD437745, 166, "One make jump!" },
    { 0xA6714DDB, 167, "Snowboarding combined!" },
    { 0, 0, 0 } };

/* police du HUD intégrée (port/polices/ChangaOne-Italic.ttf, SIL Open Font License, voir ChangaOne-OFL.txt) */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
static const unsigned char POLICE[] = {
#embed "../polices/ChangaOne-Italic.ttf"
};
#pragma clang diagnostic pop

extern int hw_hz;
static const char *volatile st_txt;          /* phrase en cours (écrite par le fil du jeu, lue par le présentateur) */
static volatile u32 st_f0;                    /* VBlank de son départ */

static u32 cle_son(const u8 *ram, u32 addr) {
    u32 c = 0xFFFFFFFFu;
    for (int n = 0; n < 512; n++) {
        const u8 *b = ram + ((addr + 16u * (u32)n) & 0x7FFF0u);
        for (int i = 0; i < 16; i++) {
            if (i == 1) continue;
            c ^= b[i];
            for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
        }
        if (b[1] & 1) break;
    }
    return ~c;
}

/* spu.c, key_on : départ d'une voix */
void soustitres_key_on(int voix, const u8 *ram, u32 addr) {
    static int log = -1; if (log < 0) { const char *e = getenv("CB2_SOUSTITRES_LOG"); log = e ? atoi(e) : 0; }   /* test : clés des sons (2 : toutes les voix) */
    if (log >= 2 && voix != 17) fprintf(stderr, "voix %d : image %u, clé %08X\n", voix, P->frames, cle_son(ram, addr));
    if (voix != 17 || !cfg.soustitres) return;
    u32 k = cle_son(ram, addr);
    if (log) fprintf(stderr, "voix 17 : image %u, clé %08X\n", P->frames, k);
    for (const Phrase *p = PHRASES; p->texte; p++)
        if (p->cle == k) { if (p->texte[0]) { st_txt = p->texte; st_f0 = P->frames; } return; }
    /* phrase sans sous-titre : notée une fois par son dans cb2native.log (à transcrire, avec l'écran du moment) */
    static u32 vus[64]; static int nv;
    for (int i = 0; i < nv; i++) if (vus[i] == k) return;
    if (nv < 64) vus[nv++] = k;
    journal("sous-titres : phrase du commentateur inconnue (clé %08X, %s)", k, journal_ecran());
}

/* main.c, render : dessine la phrase en cours dans l'image (dx, dy, dw, dh de la fenêtre) */
void soustitres_dessine(HDC dc, int dx, int dy, int dw, int dh) {
    static HANDLE mem; static HFONT font; static int font_h; static HDC noir; static HBITMAP noir_bm;
    const char *t = st_txt;
    if (!t || !cfg.soustitres) return;
    if (P->frames - st_f0 >= (u32)(hw_hz * 5 / 2)) { st_txt = 0; return; }
    if (!mem) { DWORD n = 0; mem = AddFontMemResourceEx((void *)POLICE, sizeof POLICE, 0, &n); }
    int fh = dh / 20; if (fh < 12) fh = 12;
    if (!font || font_h != fh) {
        if (font) DeleteObject(font);
        font = CreateFontW(-fh, 0, 0, 0, FW_NORMAL, TRUE, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, 0, ANTIALIASED_QUALITY, 0, L"Changa One");
        font_h = fh;
    }
    if (!noir) {                                  /* 1 x 1 pixel noir, étiré sous le texte avec GdiAlphaBlend */
        BITMAPINFO bi; memset(&bi, 0, sizeof bi); void *bits = 0;
        bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = 1; bi.bmiHeader.biHeight = 1;
        bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
        noir = CreateCompatibleDC(dc); noir_bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, 0, 0);
        if (bits) *(u32 *)bits = 0;
        SelectObject(noir, noir_bm);
    }
    wchar_t w[512]; int n = MultiByteToWideChar(CP_UTF8, 0, t, -1, w, 512); if (n <= 1) return;
    HGDIOBJ old = SelectObject(dc, font);
    RECT r = { 0, 0, dw * 80 / 100, 0 };
    DrawTextW(dc, w, -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_CENTER | DT_NOPREFIX);
    int px = fh / 2, py = fh / 6, bw = r.right + 2 * px, bh = r.bottom + 2 * py;
    int bx = dx + (dw - bw) / 2, by = dy + dh - dh / 14 - bh;
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 150, 0 };
    GdiAlphaBlend(dc, bx, by, bw, bh, noir, 0, 0, 1, 1, bf);
    SetBkMode(dc, TRANSPARENT);
    int o = fh / 14 > 1 ? fh / 14 : 1;
    RECT s = { bx + px + o, by + py + o, bx + bw - px + o, by + bh - py + o };
    SetTextColor(dc, RGB(0, 0, 0));
    DrawTextW(dc, w, -1, &s, DT_WORDBREAK | DT_CENTER | DT_NOPREFIX);
    RECT a = { bx + px, by + py, bx + bw - px, by + bh - py };
    SetTextColor(dc, RGB(255, 236, 120));
    DrawTextW(dc, w, -1, &a, DT_WORDBREAK | DT_CENTER | DT_NOPREFIX);
    SelectObject(dc, old);
}
