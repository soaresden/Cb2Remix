# Symboles de la version US (CorrieDivitt) portés vers le PAL

CorrieDivitt a publié, dans son recompilateur de la version US (SCUS-94358,
[Cool-Boarders-2-recomp](https://github.com/CorrieDivitt/Cool-Boarders-2-recomp), licence PolyForm Noncommercial
1.0.0), un `symbols.toml` et des notes (`docs/ENGINE_NOTES.md`). Il nous a autorisés à reprendre son travail. Nous
n'en reprenons **que des noms et des adresses** : aucune ligne de son code. Chaque nom repris porte la marque
« nom : CorrieDivitt » dans `port/src/game/*.c` ou une ligne `// --- noms de CorrieDivitt` dans `config/symbols.*.txt`.

Le renommage ne change ni adresse, ni taille, ni logique : le test d'empreinte (3 600 images) donne le même hash
qu'avant.

## Méthode

Chaque adresse US a été cherchée dans le PAL : fonctions comparées mot à mot après normalisation (adresses absolues
et cibles d'appel retirées), puis appels comparés ; variables et morceaux de code repérés par les paires
d'adresses US/PAL vues aux mêmes endroits du code aligné.

- **92 symboles** cherchés : **74 identiques**, **18 probables**, **0 non trouvé**.
- Les « probables » sont surtout les fonctions de mise à jour du rider (une par overlay de course) : en PAL elles sont
  allongées de 18 mots pour le recalage à 50 Hz. S'y ajoutent `PadRead` (la version US lit aussi les manettes
  analogiques) et `InitPAD`/`StartPAD` (même code, appels vers des adresses différentes).
- Le tableau en fin de page reprend les 89 lignes de la table de travail (72 identiques, 17 probables) ; les trois
  symboles restants sont les noms de l'intervalle de VSync, détaillés ci-dessous.

## Intervalle de VSync

Chaque overlay de course a une fonction (`<ovl>_set_vsync_interval`, autrefois `<ovl>_set_setting`) qui pose le
nombre de VBlank par image de la course ; les valeurs négatives et 1 sont ignorées. Le jeu y met 2, soit 25 images/s
en PAL et 30 en NTSC. La boucle d'image (`<ovl>_end_frame`) appelle `VSync(<ovl>_vsync_interval)`.

| Overlay | Fonction PAL → US | Variable PAL → US |
|---|---|---|
| FREE | 0x8005BE04 → 0x8005BAC4 | 0x8009E23C → 0x8009DE64 |
| VS | 0x8005BDF0 → 0x8005BAB0 | 0x8009DAC8 → 0x8009D6C0 |
| HP | 0x8005BC2C → 0x8005B8EC | 0x80099870 → 0x80099490 |
| BP | 0x8005BC5C → 0x8005B91C | 0x8009DA44 → 0x8009D66C |
| TM | 0x8005BC24 → 0x8005B8E4 | 0x8009B958 → 0x8009B570 |
| OMT | 0x8005BC30 → 0x8005B8F0 | 0x80099D70 → 0x80099980 |
| SBC1 | 0x8005BBF4 → 0x8005B8B4 | 0x8008EA5C → 0x8008E66C |
| SBC2 | 0x8005BEB4 → 0x8005BB80 | 0x80091458 → 0x80091040 |
| COMB | 0x8005BD48 → 0x8005BA08 | 0x800A039C → 0x8009FFB4 |

## Bloc de progression

Décalage constant de 0x340 : US 0x800570F4–0x8005710D = PAL 0x80057434–0x8005744D (la partie sauvegardée, voir
[progression.md](progression.md)). Noms repris :

| PAL | Ancien nom | Nouveau nom (port) | Symbole (config) | Sens |
|---|---|---|---|---|
| 0x8005742C | `G_742C` | `G_HARD` | `g_hard` | mode Hard en cours |
| 0x80057432 | `G_7432` | `G_COMP_ROUNDS` | `g_compRounds` | manches de la Compétition : 9, 10 en Hard (probable) |
| 0x8005743C | `G_743C`, `ITEMS_N_A` | `G_FREE_COURSES` | `g_freeCourses` | pistes ouvertes au Free Style |
| 0x8005743E | `ITEMS_N_B` | `G_FREE_COURSES_MIRROR` | `g_freeCoursesMirror` | idem en Mirror |
| 0x80057440 | `G_7440` | `G_RIDERS_UNLOCKED` | `g_ridersUnlocked` | riders : bits 0–3 de départ, 4 Boss, 5 Gray, 6 Snowman |
| 0x80057444 | | `G_UNLOCK_MIRROR` | `g_unlockMirror` | Mirror débloqué |
| 0x80057446 | `G_UNLOCK_742C` | `G_UNLOCK_HARD` | `g_unlockHard` | Hard débloqué |
| 0x80057448 | | | `g_trophiesTime` | trophées du Free Style au temps (bit = piste) |
| 0x8005744A | `g_unlock_8005744A` | | `g_trophiesTricks` | trophées aux figures |
| 0x8005744C | `g_unlock_8005744C` | | `g_trophiesTotal` | trophées au total |
| 0x80057452 | `G_7452` | `G_EDIT_BOARD` | `g_editBoard` | planche de l'éditeur (modèle 23), -1 = aucune |
| 0x80057454 | `G_7454` | `G_EDIT_BOARD2` | `g_editBoard2` | 2e choix de l'éditeur, -1 = aucun |

Planches SPECIAL (0x80057442), posées dans FREE à 0x8008A4A0 : bit 0 ← 0x8005744A (figures), bit 1 ← 0x8005744C
(total), bit 2 ← 0x80057448 (temps). Cela confirme ses notes (bit 0 records de figures, bit 1 score total, bit 2
temps).

## Désaccords

Tous les noms en cause sont marqués « guessed » chez lui ; nous gardons les nôtres.

- Son `InputRead` (US 0x8001B64C) est notre `pads_aux_reset` (PAL 0x8001B718) : la fonction remet le second jeu de tampons des
  manettes dans son état de départ, elle ne lit rien.
- Son `DisplayInit512x240` (US 0x8002EE40) est `GsSetProjection` (PAL 0x8002EF10, libgs).
- Son `ModeTransition` (US 0x800142F0) est notre `cdq_finish` (PAL 0x80014360 : après Setmode et VSync(3), appelle
  l'écran de chargement).
- US 0x80057FB8 et 0x80057FC2, soit PAL 0x800582F8 (`VOL_CD`) et 0x80058302 (`PAD_REPEAT`) : il y voit la
  configuration des boutons ; ce serait plutôt, en US, le calibrage des manettes analogiques (hypothèse non vérifiée).
- `PadRead` : la version US lit les manettes analogiques (types 0x53 et 0x73), le PAL non (159 mots en US contre 83
  en PAL).

## Table de correspondance

« Accord » : `identique` = même code normalisé (ou même usage) ; `probable` = proche, voir la colonne « Preuve ».
Pour les variables, « Notre nom » donne le nom actuel du port (ou de `config/symbols.*.txt`).

| Genre | Module | US | PAL | Accord | Nom ou description (CorrieDivitt) | Notre nom | Preuve |
|---|---|---|---|---|---|---|---|
| func | main | 0x800120FC | 0x8001213C | identique | BootEntry : entrée de l'exe (SYSTEM.CNF) | `__start` | 47/47 mots, appels identiques (2), 100 % du code normalisé |
| func | main | 0x800121B8 | 0x800121F8 | identique | OverlayBootLoop : charge un module à la place des overlays et appelle son entrée | `main` | 53/53 mots, appels identiques (15), 100 % du code normalisé |
| func | main | 0x8001228C | 0x800122CC | probable | SystemInit : interruptions, carte mémoire, manettes |  | 59/63 mots, appels différents (16/16), 93 % du code normalisé |
| func | main | 0x80012770 | 0x800127C0 | probable | DisplayInit320x240 : affichage 320x240 des courses | `gs_set_resolution` | 62/66 mots, appels identiques (1), 94 % du code normalisé |
| func | main | 0x800142F0 | 0x80014360 | identique | ModeTransition : attend 3 VBlank puis aiguille sur un numéro de mode |  | 38/38 mots, appels identiques (5), 100 % du code normalisé |
| func | main | 0x8001787C | 0x800179B4 | identique | MemCardInit : InitCARD/StartCARD |  | 12/12 mots, appels identiques (3), 100 % du code normalisé |
| func | main | 0x80018CC0 | 0x80018EB4 | identique | SavePack : bloc de progression + configuration des boutons -> tampon de sauvegarde |  | 161/161 mots, appels identiques (0), 100 % du code normalisé |
| code | main | 0x80018898 | 0x80018A7C | identique | (appel de SavePack) |  | dans la fonction PAL 0x800189EC (+0x90) ; US 0x80018808 (+0x90) |
| func | main | 0x80019154 | 0x80019348 | identique | SaveUnpack : vérifie le tampon (taille 0x998, somme) et recopie la progression |  | 181/181 mots, appels identiques (1), 100 % du code normalisé |
| code | main | 0x80018FE8 | 0x800191DC | identique | (appel de SaveUnpack) |  | dans la fonction PAL 0x80019138 (+0xA4) ; US 0x80018F44 (+0xA4) |
| func | main | 0x8001B228 | 0x8001B424 | identique | InputInit : PadInit + bloc des manettes | `pads_init` | 62/62 mots, appels identiques (3), 100 % du code normalisé |
| func | main | 0x8001B320 | 0x8001B51C | probable | PadRead : (joueur, analogique) -> mot de 16 bits des boutons, 1 = appuyé | `ReadPads` | 159/83 mots, appels identiques (0), 54 % du code normalisé |
| func | main | 0x8001B64C | 0x8001B718 | identique | InputRead : lit les manettes | `pads_aux_reset` | 23/23 mots, appels identiques (0), 100 % du code normalisé |
| func | main | 0x8001F8AC | 0x8001F97C | identique | IntSqrt : racine carrée entière (compte des zéros du GTE) | `SquareRoot0` | 34/34 mots, appels identiques (0), 100 % du code normalisé |
| func | main | 0x8002EE40 | 0x8002EF10 | identique | DisplayInit512x240 : affichage 512x240 des menus | `GsSetProjection` | 8/8 mots, appels identiques (1), 100 % du code normalisé |
| func | main | 0x8003BD60 | 0x8003BE30 | identique | VSync : libetc VSync |  | 82/82 mots, appels identiques (2), 100 % du code normalisé |
| func | main | 0x8003CC78 | 0x8003CD68 | probable | PadInitWrapper : BIOS InitPAD (B0:12) | `InitPAD` | 35/35 mots, appels différents (6/6), 100 % du code normalisé |
| func | main | 0x8003CD04 | 0x8003CDF4 | probable | PadStartWrapper : BIOS StartPAD (B0:13) | `StartPAD` | 12/12 mots, appels différents (3/3), 100 % du code normalisé |
| data | main | 0x8004E2B8 | 0x8004E5F8 | identique | (pointeur GPUSTAT de VSync) |  | vu 3 fois dans le code aligné |
| data | main | 0x8004E2BC | 0x8004E5FC | identique | (pointeur compteur 1 de VSync) |  | vu 2 fois dans le code aligné |
| data | main | 0x800570E0 | 0x80057420 | identique | (mode de jeu) | `G_MODE` | vu 97 fois dans le code aligné |
| data | main | 0x800570E4 | 0x80057424 | identique | (début du bloc de progression) | `G_7424` | vu 8 fois dans le code aligné |
| data | main | 0x800570EA | 0x8005742A | identique | (tenues cachées) | `G_HIDDEN_OUTFIT` | vu 12 fois dans le code aligné |
| data | main | 0x800570EC | 0x8005742C | identique | (Hard en cours) | `G_HARD` | vu 9 fois dans le code aligné |
| data | main | 0x800570EE | 0x8005742E | identique | (Mirror en cours) | `G_MIRROR` | vu 15 fois dans le code aligné |
| data | main | 0x800570F2 | 0x80057432 | identique | (9, 10 en Hard) | `G_COMP_ROUNDS` | vu 9 fois dans le code aligné |
| data | main | 0x800570F4 | 0x80057434 | identique | (début de la partie sauvegardée) |  | vu 15 fois dans le code aligné |
| data | main | 0x800570FC | 0x8005743C | identique | (pistes Free Style) | `G_FREE_COURSES` | vu 8 fois dans le code aligné |
| data | main | 0x800570FE | 0x8005743E | identique | (pistes Free Style Mirror) | `G_FREE_COURSES_MIRROR` | vu 4 fois dans le code aligné |
| data | main | 0x80057100 | 0x80057440 | identique | (masque des riders) | `G_RIDERS_UNLOCKED` | vu 12 fois dans le code aligné |
| data | main | 0x80057102 | 0x80057442 | identique | (planches spéciales) | `BOARDS_UNLOCKED` | vu 33 fois dans le code aligné |
| data | main | 0x80057104 | 0x80057444 | identique | (Mirror disponible) | `G_UNLOCK_MIRROR` | vu 7 fois dans le code aligné |
| data | main | 0x80057106 | 0x80057446 | identique | (Hard disponible) | `G_UNLOCK_HARD` | vu 6 fois dans le code aligné |
| data | main | 0x80057108 | 0x80057448 | identique | (1res places au temps, par piste) | `g_trophiesTime` | vu 14 fois dans le code aligné |
| data | main | 0x8005710A | 0x8005744A | identique | (1res places, 2e table) | `g_trophiesTricks` | vu 14 fois dans le code aligné |
| data | main | 0x8005710C | 0x8005744C | identique | (1res places, 3e table) | `g_trophiesTotal` | vu 14 fois dans le code aligné |
| data | main | 0x80057112 | 0x80057452 | identique | (éditeur de planche, choix) | `G_EDIT_BOARD` | vu 8 fois dans le code aligné |
| data | main | 0x80057114 | 0x80057454 | identique | (éditeur de planche, choix 2) | `G_EDIT_BOARD2` | vu 3 fois dans le code aligné |
| data | main | 0x80057120 | 0x80057460 | identique | (place finale en Compétition) | `FINAL_PLACE` | vu 14 fois dans le code aligné |
| data | main | 0x80057664 | 0x800579A4 | identique | (tables des records) | `COURSE_RECORDS` | vu 11 fois dans le code aligné |
| data | main | 0x80057FB8 | 0x800582F8 | identique | (configuration des boutons, 1) | `VOL_CD` | vu 8 fois dans le code aligné |
| data | main | 0x80057FC2 | 0x80058302 | identique | (configuration des boutons, 2) | `PAD_REPEAT` | vu 4 fois dans le code aligné |
| data | main | 0x8005AB68 | 0x8005AEA8 | identique | (début des overlays) |  | vu 2 fois dans le code aligné |
| data | main | 0x8005AB6C | 0x8005AEAC | probable | (entrée des overlays) |  | déduit de 0x8005AB68 (+4 octets) |
| func | free | 0x8005D4BC | 0x8005D800 | identique | (boucle d'image) | `free_end_frame` | 114/114 mots, appels identiques (13), 100 % du code normalisé |
| func | vs | 0x8005D8BC | 0x8005DC14 | identique | (boucle d'image) |  | 162/162 mots, appels identiques (16), 100 % du code normalisé |
| func | hp | 0x8005D170 | 0x8005D4B4 | identique | (boucle d'image) | `hp_end_frame` | 114/114 mots, appels identiques (13), 100 % du code normalisé |
| func | bp | 0x8005D1AC | 0x8005D4F0 | identique | (boucle d'image) |  | 100/100 mots, appels identiques (12), 100 % du code normalisé |
| func | tm | 0x8005D28C | 0x8005D5D0 | identique | (boucle d'image) |  | 103/103 mots, appels identiques (13), 100 % du code normalisé |
| func | omt | 0x8005D1CC | 0x8005D510 | identique | (boucle d'image) | `omt_end_frame` | 114/114 mots, appels identiques (13), 100 % du code normalisé |
| func | sbc1 | 0x8005D1C4 | 0x8005D508 | identique | (boucle d'image) | `sbc1_end_frame` | 103/103 mots, appels identiques (13), 100 % du code normalisé |
| func | sbc2 | 0x8005D744 | 0x8005DA9C | identique | (boucle d'image) | `sbc2_end_frame` | 103/103 mots, appels identiques (13), 100 % du code normalisé |
| func | sbc2 | 0x8006CEA8 | 0x8006D2A4 | probable | (boucle d'image, 2e) | `sbc2_draw_progress_bar` | 287/287 mots, appels identiques (10), 98 % du code normalisé |
| func | comb | 0x8005D774 | 0x8005DAB8 | identique | (boucle d'image) |  | 103/103 mots, appels identiques (13), 100 % du code normalisé |
| code | ending | 0x8005CECC | 0x8005D208 | identique | (déblocages de fin de Compétition) |  | dans la fonction PAL 0x8005D208 (+0x0) ; US 0x8005CECC (+0x0) |
| code | hp | 0x80089538 | 0x8008991C | identique | (Gray au half-pipe, >= 376) |  | dans la fonction PAL 0x8008974C (+0x1D0) ; US 0x80089368 (+0x1D0) |
| code | tm | 0x80089108 | 0x800894EC | identique | (Gray au Big Air Master) |  | dans la fonction PAL 0x800893C4 (+0x128) ; US 0x80088FE0 (+0x128) |
| code | free | 0x8008A094 | 0x8008A46C | identique | (records du Free Style -> planches, Snowman) |  | dans la fonction PAL 0x80089F1C (+0x550) ; US 0x80089B44 (+0x550) |
| code | main_sel | 0x80063AE8 | 0x80063E7C | identique | (liste des riders d'après le masque) | `main_sel_next_rider` | dans la fonction PAL 0x80063E7C (+0x0) main_sel_next_rider ; US 0x80063AE8 (+0x0) |
| func | mode_sel | 0x8005CA78 | 0x8005CE20 | identique | (code manette : 10 pistes) | `mode_sel_code1` | 122/122 mots, appels identiques (0), 100 % du code normalisé |
| func | mode_sel | 0x8005CE90 | 0x8005D238 | identique | (code manette, par pointeur) | `mode_sel_code2` | 122/122 mots, appels identiques (0), 100 % du code normalisé |
| func | mode_sel | 0x8005CC60 | 0x8005D008 | identique | (code manette : tenues) | `mode_sel_button_code` | 140/140 mots, appels identiques (2), 100 % du code normalisé |
| func | mode_sel | 0x8005D078 | 0x8005D420 | identique | (code manette, 4e) | `mode_sel_square_code` | 33/33 mots, appels identiques (0), 100 % du code normalisé |
| data | free | 0x800A2B70 | 0x800A2F48 | identique | (boutons des deux manettes) | `PAD_BUTTONS` | vu 2 fois dans le code aligné |
| data | free | 0x8009DE1C | 0x8009E1F4 | identique | (table des 16 masques d'actions) | `FREE_KEYMAP` | vu 11 fois dans le code aligné |
| code | free | 0x80068960 | 0x80068D60 | probable | (départ du saut : élan >= 30) | `free_playerAirControl` | dans la fonction PAL 0x800671A8 (+0x1BB8) free_playerAirControl ; US 0x80066DF0 (+0x1B70) |
| code | free | 0x80067C7C | 0x80068034 | identique | (vitesse de vrille en l'air) | `free_playerAirControl` | dans la fonction PAL 0x800671A8 (+0xE8C) free_playerAirControl ; US 0x80066DF0 (+0xE8C) |
| code | free | 0x80067DC0 | 0x80068178 | identique | (vitesse de salto en l'air) | `free_playerAirControl` | dans la fonction PAL 0x800671A8 (+0xFD0) free_playerAirControl ; US 0x80066DF0 (+0xFD0) |
| data | free | 0x800A39C8 | 0x800A3DA0 | identique | (pointeurs des 2 riders) | `FREE_RIDERS` | vu 39 fois dans le code aligné |
| data | vs | 0x800A3260 | 0x800A3668 | identique | (pointeurs des 2 riders) |  | vu 42 fois dans le code aligné |
| data | hp | 0x8009B878 | 0x8009BC58 | identique | (pointeurs des 2 riders) | `HP_RIDERS` | vu 38 fois dans le code aligné |
| data | bp | 0x8009FA4C | 0x8009FE24 | identique | (pointeurs des 2 riders) | `BP_RIDERS` | vu 37 fois dans le code aligné |
| data | tm | 0x8009D978 | 0x8009DD60 | identique | (pointeurs des 2 riders) |  | vu 37 fois dans le code aligné |
| data | omt | 0x8009BD38 | 0x8009C128 | identique | (pointeurs des 2 riders) | `OMT_RIDERS` | vu 37 fois dans le code aligné |
| data | sbc1 | 0x80090A00 | 0x80090DF0 | identique | (pointeurs des 2 riders) | `SBC1_RIDERS` | vu 38 fois dans le code aligné |
| data | sbc2 | 0x8009B590 | 0x8009B9A8 | identique | (pointeurs des 2 riders) | `SBC2_RIDERS` | vu 41 fois dans le code aligné |
| data | comb | 0x800A5B10 | 0x800A5EF8 | identique | (pointeurs des 2 riders) |  | vu 40 fois dans le code aligné |
| func | free | 0x80066DF0 | 0x800671A8 | probable | (mise à jour du rider) | `free_playerAirControl` | 3512/3530 mots, appels identiques (54), 99 % du code normalisé |
| func | vs | 0x8006624C | 0x80066618 | probable | (mise à jour du rider) | `vs_playerAirControl` | 3472/3490 mots, appels identiques (53), 99 % du code normalisé |
| func | hp | 0x80065104 | 0x800654BC | probable | (mise à jour du rider) |  | 3569/3587 mots, appels identiques (58), 95 % du code normalisé |
| func | bp | 0x80064F38 | 0x800652F0 | probable | (mise à jour du rider) | `bp_playerAirControl` | 3499/3517 mots, appels identiques (53), 99 % du code normalisé |
| func | tm | 0x80064FCC | 0x80065384 | probable | (mise à jour du rider) | `tm_playerAirControl` | 3524/3542 mots, appels identiques (57), 99 % du code normalisé |
| func | omt | 0x80064FF8 | 0x800653B0 | probable | (mise à jour du rider) | `omt_playerAirControl` | 3492/3510 mots, appels identiques (54), 99 % du code normalisé |
| func | sbc1 | 0x80065290 | 0x80065648 | probable | (mise à jour du rider) | `sbc1_playerAirControl` | 3479/3497 mots, appels identiques (53), 99 % du code normalisé |
| func | sbc2 | 0x80066FB0 | 0x8006738C | probable | (mise à jour du rider) | `sbc2_playerAirControl` | 3485/3503 mots, appels identiques (53), 99 % du code normalisé |
| func | comb | 0x80065F5C | 0x80066314 | probable | (mise à jour du rider) | `comb_playerAirControl` | 3512/3530 mots, appels identiques (54), 99 % du code normalisé |
| data | hp | 0x8009A868 | 0x8009AC48 | identique | (score du half-pipe) | `HP_RUN` | vu 5 fois dans le code aligné |
| data | comb | 0x8009A868 | 0x8009AC4C | identique | (score du half-pipe) |  | vu 1 fois dans le code aligné |
| data | sbc2 | 0x8009103C | 0x80091454 | identique | (place en course) | `SBC2_RACE_FLAG54` | vu 17 fois dans le code aligné |
