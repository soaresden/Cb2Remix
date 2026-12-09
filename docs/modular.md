# Remix modulaire : un interrupteur par mod, et un code de configuration

`remix/modular.py` découpe le Remix (v23) en 11 mods indépendants. Le site (onglet Patchs), `make_remix.py --config` et le
patcheur Batocera utilisent le même paquet (`remix/cb2remix_mods.json.gz`, 31 Ko) et donnent **le même fichier, à l'octet
près**.

| id | Mod | Ce que ça touche |
|---|---|---|
| `unlock` | Tout débloqué | INIT (valeurs de départ), MAIN_SEL 0x80063EA8 (riders sélectionnables avec une ancienne sauvegarde) |
| `special` | Planches SPECIAL partout | MAIN_SEL 0x8005B0C4 + lectures de 0x80057442 |
| `hardmirror` | Hard + Mirror | exe 0x8004F878–0x8004F89F, MODE_SEL (dont 0x800647DC : 3e ligne de la télé), étiquette « H+M L1+R1+X » dans `TITLE/MODE_SEL.FBD` ; v112 : mode écrit sur l'écran BOARDER (MAIN_SEL 0x800627B8, code 0x80079020–0x800790B8 et 0x8007A044–0x8007A074, `remix/hmlabel.py`) ; v128 : déblocage à la fin du HARD (ENDING 0x8005D32C–0x8005D37C, bit 4 de 0x80057446, `remix/hmorder.py`) ; v130 : hub juste avec Boss en noir (`remix/hmhub.py`) |
| `riders` | Boss, Gray et Snowman en championnat (Snowman avec ses animations et son squelette, v29 : remix/snowtod.py ; voix de Gray et Snowman en Boarder Cross, v32 : remix/voices.py ; le vrai Boss de l'ordinateur, v116 : remix/bosscpu.py ; Gray et Snowman sur le podium de fin, v129 : remix/endpodium.py ; Jicchi, Nick et Kelly en Compétition avec `crew`, v131) | caves de l'exe, MAIN_SEL, SBC1/SBC2 (dont 0x800613CC et 0x80072FBC, v116), EFCT_SBC (plaques), LOCTBL, paquets de modèles, voix de Boss (fin du film d'intro coupée) |
| `outfits` | Tenues cachées de Cindy et Irin | MAIN_SEL (grandit : déplacé à la fin de SBCMOVE.STR, coupée), exe |
| `max` | Stats MAX | MAIN_SEL + écrans de course |
| `air` | Figures en l'air | overlays de course |
| `ramming` | Chocs en Boarder Cross | exe 0x80028BF4–0x80028D3C, SBC2 |
| `bam` | Big Air Master | TM |
| `lift` | *Retiré en v25 (le joueur préfère la célébration et le replay d'origine) ; gardé dans les codes.* | (FREE 0x8005D5A4 — voir `freestyle_lift.md`) |
| `progress` | Progression dans le jeu (SELECT sur l'écran des modes) | fin de MODE_SEL (82 secteurs : déplacé à la fin de STAFFE.STR, coupé), crochet 0x800643B4, début du tas de MODE_SEL (exe 0x800100B4) — voir `progression.md` |
| `skipq` | Compétition sans qualifications | exe 0x800291CC–0x8002934B, SBC1 0x8005B058 (docs/competition.md) |

Écran titre : « REMIX » à côté du « 2 » (`remix/title.py`, dans `ETC/CB2T1E.FBD` et `CB2T2E.FBD`) dès qu'un mod est choisi
(`brand`, ajouté automatiquement ; avec `riders` les deux fichiers sont déplacés et leurs copies le portent déjà).

`max` et `air` partagent la lecture de la manette (`input`, ajoutée automatiquement). Sans `air`, les sauts du code
partagé vers la partie « contrôle en l'air » retournent directement au jeu (`input_noair`).

## Vérifications

- tous les mods = build de référence (v22 : 806 secteurs identiques) ; aucun mod = disque d'origine ;
- moteur JS (`disc.js` `applyMods`) = moteur Python sur plusieurs combinaisons ;
- émulateur (Beetle PSX) : chaque mod seul et « tous sauf un » (18 images) démarrent, passent les menus et jouent une
  manche de compétition ;
- « 100 % à gagner » (tout sauf `unlock` et `special`) : 4 riders seulement sur une nouvelle partie (0x80057440 = 0xF),
  miroir et hard verrouillés, R1 : MAX présent (rider), ligne MAX sur l'écran BOARD.

## Le paquet

Opérations par mod, relatives au disque d'origine : mots de 32 bits (`w`, avec la valeur d'origine vérifiée), octets
(`bs` : copiés depuis le fichier d'origine ou nouveaux), ajout à la fin d'un fichier (`append`), entrées de répertoire
(`rec`), secteurs entiers (`sec`, copies depuis le disque + octets nouveaux), image 4 bits recomposée à partir de
rectangles de l'image d'origine (`px4`), portraits décodés d'une vidéo du disque du joueur (`face`, mod `crew`).
Aucune donnée du jeu n'y est stockée : ce qui vient du jeu est copié depuis le disque du joueur.

Régénération (après un changement du Remix) : `make_remix.py --release` (écrit aussi `build/patches.js` avec
`window.REMIX_MODS`), ou :

```
python3 remix/modular.py PAL.chd "Remix v16.chd" PAL_fs remix/cb2remix.delta.gz remix/cb2remix_mods.json.gz
```

## Code de configuration

`CB2-XXXX-XXXX` : 1 octet de version, 2 octets de mods (bit i = i-ème mod du tableau ci-dessus), 1 octet d'options
(bit 0 : musiques US ; bits 1-3 réservés : intro, 60 Hz), jusqu’à 8 octets de tenues du Prêt-à-porter (bit i = entrée i de
`skins/index.json` du site), octets nuls de fin retirés, puis 1 octet de contrôle (crc32 & 255), en base32 Crockford.
Exemples : `CB2-07ZG-FX0` = Remix complet, `CB2-07Y0-EDR` = 100 % à gagner (avec la page de progression et l'arrivée express), `CB2-040B-W` =
aucun mod. Les codes d'avant la v18 (sans le bit `progress`) restent valables.

Le code est écrit dans le disque construit (descripteur de volume, secteur 16, octet 900, zone inutilisée par le jeu) :
le site et le patcheur reconnaissent un jeu déjà patché et affichent son code.

```
python3 make_remix.py original.chd --config CB2-07Y0-6BG      # (les tenues : avec le site)
python3 CB2_Remix_Patcher.pygame source.chd dest.chd --code CB2-07Y0-6BG [--us usa.chd]
```

Sur Batocera, le patcheur ouvre un écran d'interrupteurs (croix haut/bas, A = cocher, START = construire) et part du
code de `cb2remix_code.txt` (à côté du .pygame) s'il existe ; il y enregistre le dernier code utilisé.

## Intro

Les films d'intro européen (`OPMOVIEE.STR`) et américain (`OPMOVIEA.STR`) ont exactement la même taille : c'est le
même film ré-encodé. Le choix de l'intro n'apporte donc rien ; le champ est réservé dans le code (pour « sans intro »
plus tard : le film est lancé par INIT, table de 4 chemins à 0x8005F700).

## Télé du menu : Hard + Mirror (v17)

Sur l'écran de sélection de mode, la télé affiche des aides en images (texture page (704,256) de `TITLE/MODE_SEL.FBD`,
80×24 pixels) : « HARD L1+X » (si le Hard est débloqué), « MIRROR R1+X » (si le Mirror l'est) et une troisième,
« GHOST L2+X », que le jeu n'affiche jamais (`func_80064798`, case 2 : toujours éteinte). La v17 :
- redessine cette 3e image en « H+M L1+R1+X » avec les lettres des deux autres (recette `remix.HM_LABEL`, appliquée au
  fichier du joueur : aucun pixel du jeu n'est stocké) ;
- l'affiche sur Competition comme la ligne HARD (0x800647DC : `j 0x80064820` → `j 0x800647E4`), donc seulement quand le
  Hard est débloqué : en « 100 % à gagner », le Hard + Mirror se débloque avec le Hard. (v128 : seulement après un HARD
  fini sur le podium, bit 4 de 0x80057446, `remix/hmorder.py`.)

## Planche MAX (dans le mod `max`, v23, ligne MAX en v24)

Écran BOARD : une ligne **MAX** sous SPECIAL (sous TYPE-3 tant que la SPECIAL du style est verrouillée). Bas sur la
dernière ligne la choisit (le jeu, lui, ne bouge pas), Haut la quitte (Haut est retiré de la manette tant que MAX est
choisie, puis jusqu'à ce qu'il soit relâché, pour que le curseur du jeu reste en place). « MAX » est le début du
graphisme MAXSPEED de l'écran, recadré, orange quand la ligne est choisie ; le libellé du type n'est plus surligné
(le test « planche d'origine » de la boucle des libellés répond oui) ; les barres passent à 10/10/10.
Écran DESIGN : avec MAX, Gauche / Droite parcourent les **21 motifs** du jeu (0-17 : les 6 de chaque style, 18-20 : les
SPECIAL) au lieu des 6 du style, le carrousel montre les voisins dans toute la liste, « MAX : 21 DESIGNS » en bas.
Le numéro de motif est global dans le jeu : une course charge le motif n de BOARD.DAT quelle que soit la planche
(vérifié dans l'émulateur), voir docs/boards.md.

Course : la table des planches (10 octets par planche : vitesse max, réactivité, stabilité × 3 variantes selon le mode ;
0x800988B0 dans FREE, une copie dans chacun des 9 modes de course) reçoit, à l'entrée du mode de course (exe
0x8001228C, appel du point d'entrée de l'overlay), à la ligne de la planche du joueur (0x8005740A), les meilleures
valeurs du jeu : 165/157/196, 100/110/80, 80/88/80. Code dans `func_8002815C` et `func_8001B774` (fonctions mortes de
l'exe), voir remix/boardmax.py. Un concurrent de l'ordinateur qui aurait la même planche en profite aussi.

## Jicchi, Nick et Kelly jouables (`crew`, v26)

Code et données : `remix/crew.py` ; ses opérations sont calculées par `generate()` directement (hors build de
référence et hors delta). Les trois riders sont des **alias** : le jeu garde un numéro de rider normal (BASE : Jicchi
→ Yaggi, Nick → Jin, Kelly → Cindy, pour les animations, voix, etc.) et une variable ALIAS (1 à 3) dit qu'il s'agit
en fait de Jicchi / Nick / Kelly. Modes autorisés (0x80057420) : 2 Free Style, 3 VS, 5 Big Air, 7 Halfpipe,
8 Board Park (pas 0/1 Compétition ; pas 6 Big Air Master, réservé à Yaggi : y choisir Kelly chargeait à l'infini, v56).

| Partie | Accroche |
|---|---|
| liste de l'écran BOARDER | appels de `func_80063E7C` : JICCHI NICK KELLY après IRIN ; curseur alias ACUR (écran BOARDER) copié depuis ALIAS à l'ouverture (`cinit`, 0x80060218) et vers ALIAS à la validation (`ccom`, 0x800605A8) |
| portrait / nom | `func_80063324` / `func_800637A4` appelées normalement, puis la primitive (v0 − 0x28) est dirigée vers les nouvelles images |
| barres de stats | lignes de D_8007B328 : `sll v0, v0, 2` → STATS (affichage seulement) |
| fichiers en course | `func_8001D1B8` (modèle +0x10, texture +0x24) et `func_8001D694` (Halfpipe… : texture +0x20) : `jal func_80013BD0` → nouveaux fichiers |
| paramètres de course | `sll v0, R, 4` avant le pointeur de paramètres des overlays à un joueur (FREE, TM, HP, BP, OMT, COMB) → les paramètres du rider de l'ordinateur (table de SBC2, places 4 à 6) |

- Code dans des fonctions jamais appelées de l'exe (aucun `jal`, aucun pointeur, aucun saut dedans, vérifié dans tous
  les fichiers) ; données à 0x8001FBC4.
- Nouveaux fichiers (modèle et texture des trois riders, `remix/cpurider.py`) : à la fin du film d'intro, juste avant
  les secteurs du mod `riders` (le film est raccourci de 167 secteurs, avec les modèles du menu). Table de fichiers dans l'exe (MSF + taille),
  numéro de fichier = (entrée − 0x800583E8) / 8 (négatif). Secteurs : copies depuis PLAYER0.DAT / ENEMY1 / ENEMY2 ;
  seuls les octets recalculés du modèle (palette, page, u) sont écrits.
- Portraits : fiches profil de la vidéo `MOVIE/SBCMOVE.STR` (images 318, 344, 330), décodées par le patcheur
  (`mdec_decode`, MDEC version 2, entiers seulement : `disc.js` donne les mêmes octets), détourées, réduites à 64×64
  (affichées en 64×80), 94 couleurs + un contour sombre (fond blanc ou noir
  rempli depuis les bords, halo de compression rongé sur 2 pixels, points isolés retirés). Écrites dans `TITLE/MAIN_SEL.FBD`, zone que les écrans du menu n'utilisent pas
  (VRAM x 832..1023, y 320..383) : visages à x 832 / 864 / 896, palettes en x 928 lignes 320..322, noms (dessinés
  par le Remix, 48×32, 4 bits, palette des noms du jeu en 768,464) à x 960 / 972 / 984, y 352.
- Modèle 3D du menu : celui de la fin du jeu (ENDING/S_CHR/ED_CHR41/51/61.DAT : TMD de 16 parties = les 13 du menu,
  mains à part, planche en plus ; texture dans ENDING/ENDING.FBD, Jicchi x 512 palette 485, Nick 576/486, Kelly
  640/487). L'opération `crewmenu` du patcheur en fait un modèle de menu (mains jointes aux avant-bras, planche
  retirée, 3040 plus bas, texture placée dans la colonne du rider de base), déjà « mappé » pour 0x801C2000, avec sa
  texture (64x256, 8 bits) et sa palette : un fichier par rider (64 004 octets) à la fin du film d'intro.
  Dans le menu, 0x801C1E00..0x801EDD00 est libre (copie de MAIN_SEL.FBD déjà envoyée en VRAM). Les deux appels de
  `func_80064A08` (modèle du rider de l'écran BOARDER) passent par `mdl` : pour un alias, le fichier est demandé à
  la file de lecture du jeu (`func_80013C94` = mode données, `func_80013BD0` vers 0x801C2000), suivie chaque image
  (`func_80013CE0`, depuis l'habillage du portrait) ; une fois là (mot de fin), la colonne et la palette du rider de
  base sont sauvées (StoreImage 0x80029BE0, vers 0x801D2000), celles de l'alias envoyées (LoadImage 0x80029B7C) et le
  modèle est construit avec le pointeur de l'alias à la place de celui de la table 0x8007C4E8 ; en revenant à un
  autre rider, la sauvegarde est remise. L'écran WEAR n'envoie pas ses textures tant qu'un alias est affiché.
- Récompense des 100 % : `acomp` reprend la formule de la page de progression (0x80057440 bits 4..6, 0x80057442
  bits 0..2, 0x80057448/4A/4C = 0x3ff, 0x80057444 et 0x80057446 non nuls, 0x8005743C et 0x8005743E ≥ 10) ; `aval`
  et `amode` passent par elle, donc tant que le jeu n'est pas fini les trois alias restent gris dans la rangée de
  têtes et le curseur les saute. Avec `unlock` (mot 0x2403007F en 0x80063EA8), ils sont disponibles d'office.
  L'annonce (CONGRATULATIONS) est faite par le mod `news`.
- Voix : celles du rider de base, jouées plus graves ou plus aiguës (v55 : voir plus bas, la voix SPU du rider ; ce
  qui suit décrit l'ancien crochet, retiré). La fonction de son de l'exe `func_80015D18`
  (a0 hauteur, a1 voix SPU, a2 échantillon, a3 volume) passe par `vp` : en course (overlay 8), pour la voix 20
  (0x100000) à la hauteur normale 0x5CE, avec un alias pour ce rider de base dans un mode permis, la hauteur devient
  celle de l'alias (Jicchi −1,5, Nick −4, Kelly +3 demi-tons : 1363, 1179, 1767). Pas `aval` ici : son test du mod
  `unlock` lit MAIN_SEL, absent en course. Vérifié dans l'émulateur (appel forcé : 0x5CE avec Jin, 0x49B avec Nick).
- Classements (`remix/crewrank.py`) : les records gardent le numéro de l'alias (7, 8, 9) et les écrans RANKING montrent
  sa tête. La fonction de record de FREE (0x80089F34), HP (0x80089754) et OMT (0x80087450) copie le rider reçu dans un
  registre à son début : ce « addu sX, aY, zero » saute vers `rr`, qui met 6 + ALIAS quand l'alias est choisi pour ce
  rider de base dans un mode permis. Le dessin d'un record (même code dans FREE, HP, BP, OMT, MODE_SEL ×3, MAIN_SEL ×3) :
  icône 16 × 16 par une table de 7 mots (u, v, palette, sur la pile en sp + 0x38) et page de texture par une autre
  (sp + 0x58, 0x17 = VRAM (448, 256), pleine) ; pour 7..9, `ia` donne le mot d'une table à nous et `tb` la page 7
  (VRAM (448, 0), vide sur ces écrans) où les trois têtes (12 × 16) et leurs palettes (480, 0..2) sont envoyées par
  LoadImage à chaque dessin ; dans MAIN_SEL, les têtes de la rangée BOARDER déjà en VRAM (960, 324), page 0x1F. Le test
  « rider < 5 » (pas d'étiquette de planche pour Boss, Gray, Snowman) passe par `bc`, qui compte les alias comme 0..2.
  Les têtes viennent de TITLE/MAIN_SEL.FBD (opération `icons`), copiées dans chaque overlay par la nouvelle opération
  `fcopy` (octets d'un fichier tel qu'il est déjà modifié). Vérifié : record de half-pipe battu avec Kelly (octet 9,
  sa tête au classement), records forcés à 7/8/9 au classement d'avant course (MAIN_SEL) et de fin de half-pipe.
- 2 joueurs (mode 3, Free Style à deux, overlay VS) : l'écran BOARDER est le même qu'à un joueur, ouvert pour le
  joueur 1 puis pour le joueur 2 (manette 2) ; `func_80060200(a0, a1 = joueur)`, le joueur reste dans s6 jusqu'à la
  validation. ALIAS2 (0x8001FC98) est l'alias du joueur 2 : `cinit` prend le rider 0x80057412 et ALIAS2 quand a1 ≠ 0,
  `ccom` range ACUR dans ALIAS2 quand s6 ≠ 0. Hub à deux : noms du joueur 2 en 0x8005FFF0 / 0x80060080 (`nwH2`),
  changement rapide du joueur 2 en 0x8005FD48 (`navH2`). Course : `LoadRaceRiders` charge en VS le modèle VS/1P du
  joueur 1 (0x8001D3AC, case +0x10), le modèle VS/2P du joueur 2 (0x8001D3E8, +0x14) et sa texture (0x8001D644, +0x28) ;
  `ld` reconnaît la case et prend pour le joueur 2 une copie de modèle à lui (`remix/vs2p.py` : les fichiers VS/2P sont
  ceux de VS/1P avec chaque palette 7 lignes plus bas et u + 128, sauf les polygones de la page 8 à v < 64 : v + 64 ;
  vérifié identique sur les 5 modèles VS et 3 modèles FR du jeu), trois fichiers de plus à la fin du film d'intro
  (ENT3, IDX3). Stats : `vs_initRacers` (VS 0x80064DFC, rider dans s2, numéro du coureur en sp + 0x408 : 0 = joueur 1,
  1 = joueur 2) passe par `rpv`.
- Place dans l'exe : les blocs de code sont répartis dans les fonctions mortes ; `place()` refuse désormais une branche
  conditionnelle vers une autre zone (son décalage 16 bits serait tronqué : c'était le cas de `mdl`, `strip`, `nav`,
  qui ne marchaient que parce que leurs morceaux tombaient côte à côte). 25 petites fonctions mortes de plus (1 280
  octets), vérifiées contre tous les sauts, branches et pointeurs de tous les fichiers.
- Vérifié dans l'émulateur (2 manettes) : joueur 1 Jicchi, joueur 2 Nick (écran BOARDER « 2P », portraits, modèles
  3D du menu, hub « 1P JICCHI / 2P NICK »), course à deux avec les bons modèles et textures, et les paramètres de course
  de chacun (pointeur +0x54 des coureurs) ; Free Style à un joueur inchangé.
- Limites : animations et nom en course sont ceux du rider de base.
- Versus, vérifié dans le code (v28) : la seule « voix » d'une course est le grognement de collision du rider (canal
  0x100000 à 0x5CE, échantillons 0xD / 0xE de la banque de voix : FREE `func_80074768`, SBC2 `func_800746F4`) ; dans
  VS, un seul appel (`func_80073BF0`, collision entre les deux riders, un seul échantillon, sans joueur) : pas de voix
  propre au joueur 2 à transposer (`vp` applique celle de l'alias du joueur 1). Le relais `func_8007E62C` (VS) /
  `func_8007F134` (FREE) n'est appelé par personne. L'écran RESULTS du VS n'a ni noms ni têtes (« 1P / 2P » et scores).
- Vérifié : émulateur (verrouillé / 100 % / `unlock` sans progression), Free Style, Big Air, Halfpipe, Board Park ; crew seul et avec tous les mods) ; JS = Python ;
  patcheur Batocera = build Python.
- Costume Editor du site (6 décembre 2026, sans changement du paquet) : Jicchi, Nick et Kelly ont leur 3e rangée
  d'icônes (portraits faits par l'op `face`), 2 tenues chacun (« rider » `jicchi` / `nick` / `kelly`, « slot »
  `JICCHI0` / `JICCHI1`…). Leur modèle et leurs textures sont calculés comme ici (`CB2.crewModel` : le modèle CPU de
  PLAYER0.DAT ramené à la page 9 comme `cpurider.model` ; textures : `crewTex` avec les paramètres des ops `crewtex`
  du paquet, la 1re sans recoloriage), ou lus sur un disque du Remix qui a crew. La tenue peinte remplace le fichier
  ajouté par crew (adresses lues dans l'exe : ENT, ENTO, `CB2Id.crewLoc`) après les mods ; sans crew, le site refuse
  (`crewNeed`). Seulement en course : le modèle des menus (écrans BOARDER / WEAR, fait depuis ENDING.FBD) garde la
  sienne. Portage : même chose dans `port/src/custom.c` (branche `main`). Test : `tools/dev/test_crewskin.js`
  (modèle et textures = ceux du Remix, tenues écrites, `--disc` pour l'émulateur, `--dump` = `--perso-dump` du
  portage). Vérifié dans l'émulateur : Jicchi tenue 1 et Nick tenue 2 peintes, en Free Style.

## Vue arrière (`rear`, v26)

Code : `remix/rear.py` (opérations calculées par `generate()`). Les courses règlent leur caméra à chaque image par
`GsSetView2` (libgs, exe 0x80030984), qui écrit GsWSMATRIX (0x80058E20) ; la vue est relative au rider (l'origine
du monde est le rider). Rond maintenu (0x8004FBF0, bit 0x20) dans un overlay de course (mot 0 de l'overlay = 8, sauf
ENDING) : à la fin de `GsSetView2`, GsWSMATRIX et sa copie de travail (0x80059220) tournent de 180° autour de l'axe
vertical de la caméra passant par le rider (lignes X et Z opposées, v33) : la caméra passe devant le rider et regarde
derrière lui avec le même angle par rapport à la pente. La caméra de course suit la pente (0 à 5° sur le plat,
jusqu'à ~34° dans les descentes) ; la v26 tournait autour de la verticale du monde (colonnes opposées) : dans les
grandes descentes, la caméra devant le rider regardait encore vers le bas et ne montrait que la neige. Vérifié sur la
piste de la manche 2 (descentes, plat, porte de checkpoint visible derrière). Code dans deux fonctions mortes de l'exe
(0x800280B8, 0x8002E7D0).
Limite : le jeu ne dessine que la piste devant le rider, des trous blancs peuvent apparaître au loin derrière.
`GsSetRefView2` (0x8002F830) n'est pas la caméra de course : il est appelé des dizaines de fois par image pour
d'autres rendus.
- Rangée de têtes (v26) : en bas de l'écran BOARDER, 10 têtes 16x16 dans l'ordre de la liste (YAGGI JIN CINDY IRIN
  JICCHI NICK KELLY BOSS GRAY SNOWMAN), celle du curseur plus grande, celles des riders non disponibles en gris
  (bits de 0x80057440, ou tous si le mot du mod `unlock` est là ; Jicchi/Nick/Kelly selon le mode), en 2 rangées de 5
  sous le titre BOARDER. Têtes faites par
  le patcheur à partir des portraits du menu (opération `icons`, 4 bits, VRAM x 960 y 324, palettes x 928 lignes
  340..343) ; dix POLY_FT4 écrits par `strip` et chaînés juste après le nom tagué (le menu dessine avec l'origine au
  centre de l'écran : +160, +120).

## Annonces de déblocage (`news`, v26)

Code et données : `remix/news.py`.

- La boucle principale de l'exe (0x80012260…) charge chaque overlay puis appelle `func_8001B668`, l'entrée de
  l'overlay, `func_8001B718`. Ces deux appels deviennent `npre` / `npost` (exe, fonctions mortes 0x8001E630 et
  suivante, état sur 32 octets : VALID, MASK, CNT, SNAP) :
  - `npost` : en quittant un menu (mot 0 de l'overlay : 5 = MODE_SEL, 6 = MAIN_SEL), SNAP = les mots de progression
    0x8005743C..0x8005744F (ceux de la carte mémoire), VALID = 1 ;
  - `npre` : en entrant dans un menu, ce qui est apparu depuis SNAP (bits passés de 0 à 1) s'ajoute à MASK :
    0x7440 bits 4..6 (Boss, Gray, Snowman), 0x7442 bits 0..2 (planches SPECIAL), 0x7444 / 0x7446 (Mirror, Hard),
    0x743C / 0x743E en hausse (pistes), 0x7448 / 4A / 4C (trophées).
  Ce qui se passe pendant les courses (overlays 8) est donc annoncé ; une carte mémoire chargée dans un menu ne
  l'est pas (SNAP est pris en quittant le menu). Au démarrage, VALID = 0 : rien jusqu'à la première sortie de menu.
- Affichage : le hub de MAIN_SEL (BOARDER / COURSE / BOARD / OPTIONS / START), où l'on revient par SELECT après une
  course (EXIT passe par le titre et MODE_SEL : l'annonce attend le hub). Son appel par image de `func_8005BFD0`
  (0x8005B280) devient `nhub` (fonctions mortes de MAIN_SEL : 0x8007586C, 0x80079F3C, 0x80075118 ; table et textes
  en 0x80077E2C et 0x80078F54). Une ligne par élément, texte du jeu (`func_8005E784`), couleur des lettres qui pulse
  de l'or au blanc (32 images), cadre sombre (TILE) placé comme dans `crew` (la dernière lettre est déplacée),
  pendant 210 images du hub (7 s), puis MASK = 0. Si la progression atteint 100 % (`ncomp`, formule de
  `remix/progress.py`) : CONGRATULATIONS, puis JICCHI NICK KELLY UNLOCKED si `crew` est là (sa table BASE en
  0x8001FBD4), sinon GAME COMPLETED.
- Vérifié : émulateur (Snowman + trophée simulés pendant une course puis SELECT ; tout à 100 % : 11 lignes ;
  premier passage au hub sans annonce) ; JS = Python.

## Notes du half-pipe en direct (`hplive`, v26)

Code : `remix/hplive.py` (HP.BIN seulement).

- Le score du half-pipe vient d'accumulateurs du run (D_8009AC48..D_8009AC6B) changés en cinq notes de 0 à 100 dixièmes
  par `func_8006A81C` (total, pour le classement et le test de Gray ≥ 37,6) et `func_8006A5C4` (panneau de fin) :
  figures = AC5C / 20, amplitude = AC62 / 8, rotation = (min(AC5E, 7000) + AC60) / 95, réception = min(AC48 × 10, 100) −
  AC64, mérite technique = min(somme / 4, 100) − 3 (AC68 + AC69 + AC6A + AC6B), chacune bornée à 0..100.
- Le panneau dessine une ligne par `func_80086E50` (OT, prim, ligne, note, x, y) et le total par `func_800871B8`
  (OT, prim, total, x + 16, y) ; entrée d'OT = *(*(D_8009BE4C) + 4) + 0xC, primitives en D_80058E0C, page de texture
  du panneau (4 bits, x 320, y 0) posée par un DR_MODE chaîné en dernier.
- La boucle principale du run (`func_8005BFF0`) appelle `func_800757EC` à chaque image (0x8005C2FC) : l'appel passe par
  `hpj` (fonction morte `func_8006AFFC`), qui calcule les cinq notes comme le jeu (sans réécrire AC5E), dessine les
  lignes en haut à droite (x 112, y 28, tous les 12 px), le total, un cadre sombre semi-transparent (TILE 0x62, mode
  de mélange du panneau) et le DR_MODE.
- Vérifié dans l'émulateur : le total monte pendant le run (0 → 1,0 → 2,1 → 3,3 → 5,0 → 6,2) et les cinq notes de la
  fin du run sont celles de l'écran de fin (0,4 / 1,4 / 4,4 / 0,0 / 0,0 ; 6,2).

## Options dans le jeu (`options`, v26)

v37 : le panneau (R1 maintenu) devient un écran REMIX, dans le style de l'écran OPTIONS du jeu : entrée « REMIX » sous
le panneau OPTIONS de l'écran des modes (Bas depuis OPTIONS = curseur 5 du jeu, 0x80070B2C ; Haut pour revenir ; X
ouvre), fond noir, titre en haut à gauche, trois onglets RACE / RIDERS / GAME (Gauche / Droite), Haut / Bas, X bascule,
Triangle ou Rond revient. L'entrée de la manette : la routine de MODE_SEL `func_8005CCE4` (appelée en 0x8005CB94) passe
par `pw`, qui garde les mots de la manette (0x800832BA..C5) et les vide tant que REMIX a la main (le menu du jeu ne
bouge pas). `pw` n'agit que si l'écran des modes est dessiné (compteur `alive` remis à 2 par `opt` à chaque image) :
l'écran OPTIONS du jeu n'est pas touché. MODE_SEL grandit d'un secteur (84, toggles.SCREEN : données et code de
l'écran ; son tas commence 0x800 plus loin).

Code : `remix/options.py` (MODE_SEL + six fonctions mortes de l'exe réservées) ; tests dans `rear.py`, `hplive.py`,
`news.py`.

- Les interrupteurs sont des bits de 0x80057438 (bit à 1 = coupé) : 1 vue arrière, 2 notes du half-pipe en direct,
  4 annonces de déblocage, 8 figures en l'air (`air`), 16 chocs en Boarder Cross (`ramming`), 32 écran large (à 1 =
  actif : coupé par défaut), 64 ligne du radar (`radar`), 128 classement (`radar`), puis les autres mods (section
  suivante) et UNLOCK EVERYTHING (bit 18 depuis la v36 ; 17 = FALLS AS A NUMBER) : le mot 0x80057438 entier. Cet octet fait partie
  du bloc 0x80057434..0x8005744D copié dans la sauvegarde mais n'est jamais lu par le jeu (docs/progression.md) : le
  réglage suit la carte mémoire. À 0, tout est actif comme avant.
- `rear`, `hplive`, `news` lisent leur bit. `air` et `ramming` sont coupés là où leur code vit, dans l'exe (toujours
  en mémoire) : à chaque image de l'écran de choix du mode, `oap` donne aux mots de PATCH leur valeur « actif » ou
  « coupé » (air : les branches de md 0x8004FA44, ax 0x8004FAC8, rm 0x8004FB28 rendues inconditionnelles ; ramming :
  l'entrée de `kc` 0x80028BF4 devient un saut vers la réponse de collision du jeu), seulement si le mot vaut déjà l'une
  des deux valeurs (mod absent : rien n'est touché), puis FlushCache.
- Écran large : l'échelle X de la matrice 0x80059288 (identité recopiée par l'init libgs `func_8002DE88`, puis
  seulement lue par les fonctions de vue) passe de 0x1000 à 0xC00 : le jeu calcule lui-même un champ 16:9, à afficher
  étiré en 16:9 (sans le « widescreen hack » de l'émulateur). Valeur reprise du code DuckStation de PeterDelta pour ce
  disque (SCES-00992 : A7059288 10000C00, github.com/PeterDelta/PCSX2). Vérifié : course de Free Style en 16:9.
- UNLOCK EVERYTHING (dernière ligne, bit 256 = fait, affiché ON) : une action, pas un interrupteur. Premier R2 : mot
  `conf` à 1, trois lignes d'avertissement sous le panneau (`owr`) ; second R2 (`ounl`, dans l'exe) : le bloc de
  progression reçoit les valeurs d'une partie à 100 % (0x743C/0x743E = 10, 0x7440 |= 0x7F, 0x7442 |= 7,
  0x7444/0x7446 = 1, 0x7448/0x744A/0x744C = 0x3FF), bit 256 mis, `conf` remis à 0. Bouger le curseur annule
  l'avertissement. La sauvegarde garde le tout (pas de retour arrière). Sert à essayer tous les modes et toutes les
  options d'un coup ; débloque aussi Jicchi, Nick et Kelly (porte 100 % de `crew`).
- Tampon de primitives du panneau : 0x801F8000 + 0x2000 par image (0x801F0000..0x801FF000 n'est pas touché sur cet
  écran). À 0x800 il débordait sur celui de l'autre image (3 images sur 60) ; à 0x1000, l'avertissement (0xB9C
  octets sans lui, plus de 0x1000 avec) figeait le jeu.
- Écran de choix du mode : l'appel de `func_80028BDC` en 0x800643E4 (fonction de la télé, chaque image) passe par
  `opt`. R1 maintenu : panneau REMIX OPTIONS (texte du jeu `func_80012CA0`, cadre sombre) ; L1 descend le curseur
  (ligne dorée), R2 bascule la ligne.
- Vérifié dans l'émulateur : curseur et bascules ; mots de l'exe changés et remis (air, ramming) ; course de Free
  Style avec air et ramming coupés ; notes du half-pipe absentes avec le bit 2 ; vue arrière normale avec le bit 1 ;
  annonce non lancée avec le bit 4. Pas encore vérifié : l'octet relu après un vrai enregistrement puis chargement de
  la carte.

## Tous les mods réglables dans le jeu (`options` + `remix/toggles.py`, v28)

- Le panneau REMIX OPTIONS a 18 lignes (10 visibles, la liste défile avec le curseur) ; ligne i = bit i du mot
  0x80057438 (32 bits : 0x80057438..0x8005743B sont sauvegardés et jamais lus par le jeu). Bits 0..7 : vue arrière,
  notes du half-pipe, annonces, figures en l'air, chocs, 16:9, ligne du radar, classement ; 8..16 : `special`,
  `hardmirror`, `riders`, `outfits`, `max`, `bam`, `progress`, `skipq`, `crew` ; 17 : FALLS AS A NUMBER (v36) ; 18 : UNLOCK EVERYTHING (fait).
- Les « sites » de chaque mod (`remix/toggle_sites.py`, 232 mots) : les mots du jeu qu'il change et que le jeu atteint
  (instructions remplacées, données), pas son code dans des fonctions mortes (que plus rien n'atteint une fois les
  sites remis). Trouvés une fois depuis le désassemblage (fonction morte = aucun appel, saut ni pointeur dans aucun
  fichier ; plus les zones que les mods déclarent). Exclus : les débuts de tas de MAIN_SEL / MODE_SEL (0x8001003C,
  0x800100B8, 0x800100B4 : ces fichiers ont grandi) et l'appel de l'overlay 0x8001228C (déjà pris par `max`, chaîné).
- La table (groupe par mod et par fichier : bit, sorte, nombre, adresse et mot témoins ; entrées : index du mot,
  mot d'origine, et pour l'exe le mot modifié) et la routine `tap` sont à la fin de MODE_SEL, qui grandit d'un
  secteur de plus (`padto` à 83 secteurs d'abord : même adresse avec ou sans la page de progression ; son tas commence
  ensuite, mot 0x800100B4 écrit tel quel). À chaque image de l'écran des modes, `tins` (code des options) copie le
  bloc en 0x801F2000 (RAM libre dans toutes les scènes : vérifié avec un motif à travers les menus, le Free Style, le
  2 joueurs, le half-pipe et la Compétition ; la page de progression dessine donc maintenant en 0x801F4000 / 6000) et
  remplace, dans l'exe en mémoire seulement, l'appel de l'overlay de la boucle principale (0x8001228C) par `jal tap`,
  après avoir gardé l'appel qui y était (celui du jeu, ou celui de `max`) en 0x801F3FFC.
- `tap`, à chaque scène avant l'overlay : groupe d'un overlay, mod coupé, et l'overlay qui vient d'être chargé a
  encore le mot modifié au premier site (il arrive modifié du disque) → mots d'origine remis ; groupe de l'exe, si le
  mod est sur le disque (un mot de son propre code est là) → chaque site reçoit son mot modifié ou d'origine selon
  l'interrupteur ; puis FlushCache et l'appel gardé (ou l'overlay directement si `max` est coupé). Un mod coupé prend
  donc effet en quittant l'écran des modes.
- Restent en place même coupés (sans effet sur le jeu) : les fichiers ajoutés (modèles, voix, textures), les
  couleurs et plaques de nom échangées Boss / Jicchi de `riders` dans ENEMY1 / EFCT_SBC, l'indice de la télé de
  `hardmirror`, le code des mods dans les fonctions mortes.
- Vérifié dans l'émulateur : défilement ; MAX coupé (MAIN_SEL : les 33 mots d'origine, plus de « R1 : MAX ») ;
  SPECIAL, riders et Jicchi/Nick/Kelly coupés (mots de l'exe et de MAIN_SEL d'origine, écran BOARDER du jeu, course
  du Free Style) ; remis (mots modifiés) ; page de progression.

## Classement et radar de course (`radar`, v27)

Code : `remix/radar.py` (SBC2.BIN, deux fonctions mortes : code dans `func_8007D614`, données dans `func_8007BEB8`).

- Boules des chutes (v35) : la rangée de boules du bas à gauche (sprites 8 × 8 du modèle n° 8 de D_8009ABE0, dessinés
  par `func_80078E58`, appelée en 0x8006D12C avec x -0x98, y 0x68) passait sous la ligne. Avec la ligne active,
  `rfall` (dans `func_8007BEB8`, après les données) leur donne y -0x7C : en haut à gauche, à la place de la barre
  d'origine, au-dessus de TIME. Ligne coupée : à leur place d'origine. Trouvé en neutralisant une à une, en mémoire,
  les fonctions qui utilisent ces modèles.
- Les boules comptent le champ rider + 0xCDE (`func_8006D0C0` le passe en a3) : une grosse boule par dizaine, une
  petite par unité. v36 : option FALLS AS A NUMBER (bit 17 des options ; UNLOCK EVERYTHING passe au bit 18) : une seule
  boule et « x13 » dans la police du HUD de SBC2 (`func_8008AFC8`). `rfall` garde HI et LO (le `mult` de l'appelant est
  en cours pendant l'appel : `mfhi` / `mthi`, `mflo` / `mtlo`).

- La barre de progression du Boarder Cross de la Compétition (en haut à gauche, S … F) est dessinée par
  `func_8006D2A4` de SBC2 (appelée en 0x8005F56C avec le tableau des coureurs D_8009146C, 8 × 0x1288 octets) :
  bande translucide (TILE 0x62, x -0x90, y -0x78, 0x70 × 0xD, rectangle en sp + 0x18), puis par coureur un carré 4×4
  à x = -0x90 + (0x70 - 4) × `func_8007E4B0`(piste, coureur + 0) / 255, y = -0x78 + 1 + place, couleur de la table
  D_8008DD88 (rouge, vert, bleu, jaune, magenta, cyan, blanc, noir) selon la place (coureur + 3), chaque carré dans
  sa propre entrée de l'ordering table (3, 4, …, les plus basses dessinées en dernier), celui du joueur clignotant
  (sp + 0x70) ; enfin la bande et les lettres S et F. Coureur + 0x58 = place dans la course (1 à 8).
- Places de l'effectif de la Compétition : YAGGI JIN CINDY IRIN JICCHI NICK KELLY BOSS ; le joueur a la place
  `g_rider` (Boss, Gray ou Snowman joueur remplacent Jicchi, Nick ou Kelly).
- Crochet : 0x8006D410 (« addu s3, zero, zero », début de la boucle) → `rad`. Option coupée (bit 64 de 0x80057438) :
  retour à la boucle d'origine. Sinon : la bande devient une longue ligne sombre en bas de l'écran (x -0x8C, y 112,
  0x110 × 6 ; la place et la vitesse finissent en y 108, l'écran en 123 ; S et F suivent ses bouts ; son gris vient de
  sp + 0x7C, mot libre du cadre de pile, lu en 0x8006D58C à la place du 0xFF d'origine, 0xFF option coupée), les dix
  têtes de la rangée du menu BOARDER (YAGGI JIN CINDY IRIN JICCHI NICK KELLY BOSS GRAY SNOWMAN, faites par les
  opérations `face` et `icons` du mod crew dans TITLE/MAIN_SEL.FBD, recopiées ici par `fcopy` ; le mod les répète
  pour marcher seul) envoyées à chaque image par LoadImage en VRAM (768, 472) (4 bits) et leurs palettes en
  (768.., 490) : zone vide pendant la course, vérifiée sur les 8 pistes de la Compétition. Par coureur : SPRT 16×16
  (ordinateur : tête de sa place ; joueur : tête de `g_rider`, ou de l'alias du mod crew s'il est choisi pour ce
  mode, même test que la voix) posé sur la ligne en y 107, le joueur entouré d'un contour jaune qui clignote comme le carré d'origine, et un DR_TPAGE
  de la page des têtes en tête de chaque entrée (le texte du HUD, S et F compris, change la page dans les mêmes
  entrées). Retour en 0x8006D540 avec s2 (primitives) et s6 (entrée suivante) comme la boucle les laisse.
- Classement (bit 128 coupé), dessiné par `rank` avant la ligne, dans l'entrée 3 de l'ordering table comme le texte
  du HUD : trois rangées (la place devant le joueur, la sienne, celle derrière ; 1er à 3e quand il mène, 6e à 8e quand
  il est dernier ; place = coureur + 0x58) en x 76, y -24, 18 pixels d'écart : la place (« 1ST »…, texte de SBC2
  `func_8008AFC8` avec la police D_8009BBC0, couleur par `func_8008B354` : or, argent, bronze, blanc, qui scintille avec
  VSync(-1)), la tête (contour jaune pour le joueur) et l'écart avec le joueur en secondes (« -1.2 » devant, « +0.8 » derrière,
  rien sur sa rangée, « -- » sans mesure), sur
  un cadre sombre translucide (TILE 0x62 précédé d'une page en mode moitié-moitié). Le texte prend ses primitives à
  D_80058E0C, que la fonction de la barre garde dans s2 et réécrit à la fin : `rtext` les synchronise autour de
  l'appel (sans ça, les deux se recouvraient et le jeu se figeait). Mots libres du cadre de pile pendant `rad` : 0x24,
  0x2C, 0x5C, 0x64, 0x6C, 0x74 (0x7C : gris de la ligne). Ligne coupée (bit 64) : retour à la boucle d'origine avec
  ses registres (s1 = primitive + 0xA, a2 = 0xFF000000, s7 = 0xFFFFFF) ; les deux coupés : rien n'est changé.
- Écarts, chronométrés par portes : coureur + 0 est le segment de la piste (un peu moins d'une seconde chacun) ;
  `rgate` note pour chaque coureur le compteur de VSync (16 bits) à son entrée dans chaque segment, dans un anneau de
  32 mots ((segment + 1) << 16 | compte) par coureur, dans deux fonctions mortes de SBC2 utilisées comme RAM
  (0x8006C488 : coureurs 0 à 3, 0x80074F48 : 4 à 7), vidées quand le panneau n'a pas été dessiné depuis 30 images
  (nouvelle course, recommencer). Devant : (entrée du joueur dans son segment) - (entrée de l'autre dans ce segment) ;
  derrière : (entrée de l'autre dans son segment) - (entrée du joueur dans ce segment) ; en 1/50 s, affiché en
  dixièmes. Précis à l'image, mis à jour à chaque porte, comme les temps intermédiaires d'une vraie course.
- Première version en haut à gauche (barre plus haute, deux rangées) : têtes trop serrées sur 112 pixels ; la ligne du
  bas en fait 272.
- Vérifié dans l'émulateur : têtes et contour en course, option coupée (barre et carrés d'origine en haut), alias
  (tête de Jicchi pour le joueur), zone de VRAM vide sur les 8 pistes. COMB.BIN a une barre du même genre à 2 coureurs
  (`func_8006C884`), pas modifiée.

## Boost de figures (`radar`, v43 : `remix/boost.py`)

À la SSX / Speed Freaks, dans le Boarder Cross de la Compétition. Ligne SSX STYLE BOOST de l'onglet RACE de l'écran
REMIX (bit 19 des options, actif par défaut ; le tableau des onglets passe à 16 octets par onglet, RACE en a 9).

- **Jauge** (0..480) : en l'air (rider + 0x3E ≠ 0), +1 par image de jeu (25 / s), +2 tant qu'une figure joue
  (mouvement + 0x6C4 ≠ 47, le saut simple), +1 tant qu'une touche de figure est tenue (L1 L2 R1 Triangle Rond Carré) ;
  ces points restent « en attente » (en blanc translucide dans la barre) et ne comptent qu'à une réception propre
  (10 images sans chute, + 0x740), avec 25 de bonus après 15 images en l'air ; une chute les perd. Exemple mesuré :
  un saut avec grab de 17 images = 41 + 25.
- **R2 au sol** (jauge > 0, pas de chute) : la vitesse du rider (+ 0x48F0, trois mots, environ 400 × son déplacement par
  image) augmente de 1/32 à chaque image tant que le déplacement reste sous 310 (vitesse de pointe normale ~ 230) :
  une vraie accélération, que la caméra suit (v43..v47 ajoutaient la moitié du déplacement à la position après la
  physique : la caméra le montrait par à-coups). Jauge − 4 par image (une jauge pleine = 120 images, 4,8 s).
  Mesuré (v48) : +35 % de distance sur 120 images, montée de 220 à ~315 par image en une seconde, compteur 123 km/h.
- **Barre** sous les temps (x −140, y −54, 80 × 6, entrée 4 de la table d'ordre) : bord clair, fond noir, jauge à la
  couleur du rider (table par `g_rider`), traits aux quarts ; pleine, elle clignote en blanc ; elle flashe à chaque gain.
- **Traînée** (entrée 12, avant le HUD) : les 8 dernières positions projetées par la vue (GsWSMATRIX 0x80058E20,
  translation 0x80058E34 : le rider est l'origine du monde, mêmes unités que la position ; sx = x · H / z, H = caméra
  + 0xA) ; un ruban translucide (moitié-moitié, DR_TPAGE) qui s'affine en s'éloignant du rider, un cœur plus clair,
  coupé à z = 60. Avec la caméra de poursuite, il part de la planche vers le bas de l'écran (la trace est entre le
  rider et la caméra) ; en vue arrière il s'étire derrière. Plus 10 traits de vitesse (POLY_F3) qui partent du rider.
- Une avance de plus de 4000 en une image (nouvelle course, recommencer) remet tout à zéro.

Où : le code (3,4 Ko) tourne en RAM statique (0x801F3100, au-dessus de l'aide de snowtod ; ses variables en 0x801F3F40,
sous B_PTR). SBC1 l'installe à chaque démarrage (l'appel de func_8001BFD4 en 0x8005AEC0 passe par `bins`, rangé
avec l'image dans quatre fonctions mortes de SBC1 : func_8007E4D8, func_80073F20, func_8005EF1C, func_8006FAD8) :
la 1re épreuve passe toujours avant le Boarder Cross. SBC2 : l'appel de la fonction des chutes (0x8005F33C, une fois
par image, après la physique) passe par `btr` (fin de la fonction morte de données du radar) : `bmain` si l'image
est là (mot MAGIC), sinon la fonction d'origine ; `bmain` garde a0..a3 et finit par elle.

v45 : l'entrée REMIX sous le panneau OPTIONS et le titre de l'écran REMIX sont le REMIX de l'écran titre (`title.word` :
Noto Sans Black Italic, dégradé doré, contour, penché), en petit (taille 16 → 60 × 25), calculé à la construction en
16 couleurs, envoyé chaque image dans la VRAM libre de l'écran des modes (x 448, y 0 ; palette en y 64) et dessiné en
SPRT avec son DR_TPAGE (`dlogo`) ; atténué quand le curseur est ailleurs, il pulse quand le curseur est dessus.

v46 : dans l'écran REMIX, « TRIANGLE BACK » devient un triangle dessiné (deux POLY_F3 : contour vert façon bouton PlayStation, `dtri`, la police du menu n'a pas ce signe) suivi de BACK, et REAR VIEW (CIRCLE) devient REAR VIEW (O).

v47 : l'aide de l'écran REMIX montre des flèches gauche / droite dessinées (deux POLY_F3 de plus dans `dtri`) à la place de « L R » : les onglets se changent avec la croix.

v49 : **MAX pendant la pose** (`remix/maxanim.py`) : après le choix de la tenue, le rider prend la pose et dit sa
réplique ; ces images dessinent les barres avec deux autres copies de la boucle (MAIN_SEL 0x80061300, 0x80061910 :
`lh a0, 0(a1)` → `maxv`) et quatre lectures fixes (0x800644B4, 0x8006450C, 0x8006484C, 0x800648A4 : `addu v0, s2, v0`
→ `maxw`, qui fait aussi la lecture ; le `lh v1, 0(v0)` suivant devient un nop, car le mot d'après, `addiu v0, zero, 1`,
passait avant la routine). Les barres restaient à la valeur du rider. **Boost** : couleur du blouson (Yaggi rose,
Jin orange, Cindy rouge, Irin bleu clair, Boss or, Gray argent, Snowman rouge).

## RETRY en Compétition (v50, `radar` : `remix/boost.py`)

Ligne RETRY ROUND (3 PER CUP) de l'onglet RACE (bit 20, active par défaut). Dans le jeu, RETRY sur l'écran GAME OVER
d'un Boarder Cross remet tout le championnat à zéro (manche = -1, effectif réinitialisé, retour au panneau de départ).
Ici : au premier passage de la boucle de course de chaque Boarder Cross (`bsnap`, avant `bmain`), l'état du
championnat (0x80057458..0x800579A3 : manche, épreuve, …, l'effectif 8 × 0xA8) est copié en 0x801F2AB0 (RAM libre dans
toutes les scènes, vérifié) ; à la sortie de SBC2 (`sbc2_entry` 0x8005B084, code de sortie → `rtr` → `rrest`), si la
manche vaut -1 (RETRY choisi) en Compétition, option active, copie prise et moins de 3 essais utilisés (0x801F3FEC) :
l'état est remis, mode 0 et épreuve 0, et la sortie prend le chemin d'une manche gagnée (0x8005B1A0 :
`func_8005B220`, `func_8001C748(ctx, 1)`) : la manche recommence à son écran « 1st STAGE » (SELECT la passe avec
`skipq`). Le compteur d'essais est remis à 0 au début de SBC1 sur une nouvelle coupe (manche 0, épreuve 0, sauf
après un RETRY : SNAPR = 2). Vérifié dans l'émulateur : échec, RETRY → round 1 rejoué (Big Air puis Boarder Cross),
essais 1/3. (Relancer seulement le Boarder Cross par `func_8001C748(ctx, 2)` laissait l'écran « 2nd STAGE » sans ses
images.)

## Ligne MAX dans le style des planches (v50, `remix/maxlabel.py`)

Les libellés TYPE-1…SPECIAL sont des images 4 bits 64 × 16 (VRAM 320..383 × 496..511 de MAIN_SEL.FBD, palette
0x71FC), dessinées en POLY_FT4 64 × 22 (0x7F7F7F choisi, 0x323232 sinon). Un « MAX » dans ce style (lettres blanches,
ombre orange à gauche, contour sombre, Noto Sans Black Italic) est calculé à la construction avec les indices de cette
palette, écrit dans MAIN_SEL.FBD en VRAM (1000, 360) (place libre), et `msp` saute à `mspl`, qui chaîne le même
POLY_FT4 que le jeu (table d'ordre *(a0 + 0x14 × D_8005AE7C + 4) + 0x34, comme func_8005CC78).

v51 : **couleur du boost selon la tenue portée** : `bcol` lit `g_rider` (0x80057408) et `g_jacket` (0x8005740C) et
prend la couleur dominante de cette veste dans une table rider × veste (6) relevée dans l'émulateur sur l'écran
BOARDWEAR (tenues cachées de Cindy et Irin : vestes 3..5, l'écolière d'Irin en bleu ; vestes sombres en gris acier pour
que la traînée se voie), rangée dans SBC2 après `rtr` (0x8007C760 : index d'octets, 0x8007C7B0 : palette).
**Sauvegarde après chaque round** : l'écran de résultats du Boarder Cross n'ajoutait la ligne SAVE (sauvegarde de la
coupe en cours, reprise par LOAD dans le menu Compétition, `func_8008601C`) qu'après les rounds 3 et 6 (SBC2
0x8008262C `beq v1, 2` / `5`) : un `b` la propose après chaque round. **Écran REMIX** : le X de l'aide est dessiné en
bleu (deux barres de deux POLY_F3, table `crx` après `tri`).

v52 : **STOP dans la pause du Big Air Master** (`remix/bamstop.py`, mod `bam`) : la session dure 60 s (TM compte ses
images dans D_8009B954, 25 par seconde, -1 pendant l'essai d'entraînement ; fin à 0x5DC). Le menu de pause
(Continue / Restart / Exit, choix écrit dans D_8009B950 via `bx`, exe 0x8002934C) : « Exit » devient « Stop » ; pendant
la session, `bx` met le compteur à 0x5DC et revient sur le chemin de Continue (0x8005CCE8 : la pause se ferme) : le jeu
termine la session lui-même comme à la fin du temps (YOUR GRADE IS…, puis le classement TRICK MASTER). Pendant
l'entraînement, il quitte comme avant. Vérifié dans l'émulateur. (Jusqu'à la v51, Exit rendait le code de fin 5.)

v53 : **Big Air Master, note en direct et NEXT sans nom** (`remix/bamlive.py`, mod `bam`). La note de fin
(func_8007461C) vaut g = min(max(niveau − 1, 0) / 2, 10), niveau = D_8009CF10 (numéro de la figure à faire) ; Gray se
débloque à g = 10 (func_800893C4 : 10 − g = 0), donc à partir de la 21e figure. Sous TIME / COOL / UNCOOL : « GRADE g/10 »
et « GRAY IN n » (figures restantes) ou « GRAY OK! », pour savoir quand Stop suffit pour Gray. La colonne NEXT (`tl`)
appelle la boîte de figure par `nxw`, qui lève un drapeau ; l'appel de la ligne du nom (0x80075908, func_8006A820)
passe par `nnm`, qui la saute pendant ce temps : la figure suivante ne montre que ses touches. Les deux lignes sont
écrites avec la police du jeu (0x8008FFF4) dans l'emplacement de table d'ordre suivant celui de `tl` (qui décale tout ce
qui est lié dans le sien). Code dans la fonction morte func_8007EDA4 de TM. Vérifié dans l'émulateur.

v54 : **Big Air Master** : la note est dessinée comme sur l'écran de fin (le sprite du nom de la note, table
D_80093A18 de 11 entrées de 10 octets, routine func_800133B0, taille normale) en haut à droite, avec « GRAY IN n » /
« GRAY OK! » dessous ; NEXT garde son libellé et les touches. **Musique du menu** : charger le modèle de Jicchi, Nick ou
Kelly passe le lecteur en mode données (func_80013C94), ce qui arrêtait la musique CD de l'écran BOARDER pour de bon
(mesuré dans l'émulateur : volume 6500 → 0) ; `mpoll` la relance à la fin du chargement comme l'entrée de MAIN_SEL
(func_800171B4(3, 2)) : le volume reste à ~6700. Pour la place : `crew` reçoit deux fonctions mortes de l'exe que le mod
options gardait sans s'en servir (0x8001829C, 0x80031180), et `place` de crew essaie toutes les répartitions.

v55 : **voix de Jicchi, Nick et Kelly** : jusqu'à la v54, `vp` changeait la hauteur de la voix 20 de la fonction son de
l'exe (0x80015D18) : c'est la voix des bruits et de la foule (échantillon 0x21…), pas celle du rider. La voix du rider
est jouée par chaque overlay de course sur sa propre voix SPU (0x400000), avec une hauteur rangée dans son bloc de voix
au début de la course (`addiu v0, zero, 0x5CE` puis `sw` : FREE 0x8007EBA4, TM 0x8007E420, HP 0x8007DCE8, BP 0x8007C700,
OMT 0x8007CD70, COMB 0x8007E51C). Ces mots deviennent `jal apitch`, qui rend la hauteur de l'alias quand il est le rider
choisi dans un mode permis (sinon 0x5CE) ; le crochet de 0x80015D18 est retiré (la foule retrouve sa hauteur). Vérifié
dans l'émulateur : Nick en Free Style 1179, Kelly en half-pipe 1767. (Faux : c'était le bruit du vent, voix 22 ;
remplacé en v99.)

v56 : **Big Air Master réservé à Yaggi** : ce mode n'a pas d'écran de choix du rider (le jeu y met Yaggi). Le mode 6
était dans `MODES` de `crew` : si Jicchi, Nick ou Kelly restait choisi d'un autre mode, le chargement du Big Air Master
prenait les fichiers de l'alias et ne finissait jamais (Kelly). Le bit 6 est retiré ; vérifié dans l'émulateur (ALIAS
forcé à Kelly, la session démarre avec Yaggi).

v57 : **Boss en tenue noire** (`remix/bossout.py`, mod `crew`). La tenue « squelette » noire du Boss de l'ordinateur
est déjà sur le disque en texture de joueur : FR/FBD3/BOSS1.FBD (fichier 0xD9), que le jeu ne prenait que pour le
joueur 2 quand les deux joueurs choisissent Boss en VS (texture = 0xD8 + joueur).
- Écran WEAR : MAIN_SEL ne l'ouvrait que pour les riders 0..3 (`slti v0, v0, 4` en 0x80060508, 0x800616F4, 0x80062310 :
  5 maintenant). Pour Boss, une seule rangée comme les ensembles du jeu : `ensd` (0x80061DE8) prend le chemin du
  libellé d'ensemble, `ensu` (0x80062198) ignore haut / bas, `ensr` (0x80061FFC, 0x800620CC) bascule la tenue 0 / 1
  dans les curseurs veste et pantalon ; validée comme g_jacket.
- Aperçu : func_800640AC (envoi des textures du WEAR, tables des riders 0..3 seulement) est sauté pour Boss (`ensp`) ;
  la tenue va dans BOUT (0x8001FCA8) et le modèle est reconstruit par `mdl` de crew, qui appelle désormais `bossk` au
  lieu de `aval` : modèle de menu 4 quand Boss porte la tenue noire. Ce modèle est fait par le patcheur comme ceux des
  alias, depuis le modèle de fin de Boss (ENDING/S_CHR/ED_CHR71.DAT, texture ENDING.FBD x 704, y 256, palette 484),
  mis dans la colonne VRAM du Boss du menu (x 640, y 256, palette 484). Sa tête est tournée d'un demi-tour (option
  `flip` de crewmenu) et ses cheveux retirés (option `drop` : 60 primitives texturées dans un carré blanc, u 96..127,
  v 0..31, que la fin du jeu remplit elle-même ; le Boss du joueur est chauve). `bossk` demande aussi le modèle à
  l'avance quand Boss est sous le curseur (le menu montre l'autre en attendant). Tables de crew à 4 modèles (DATA2) ;
  PENDING / DUMMY passés dans DATA (0x8001FCA0).
- Courses : les chargements de texture du rider du joueur (crochets ld24 / ld20 de crew en 0x8001D55C, 0x8001D644,
  0x8001D938) passent par `bt…` : le fichier 0xD8 / 0xD9 de Boss est xoré avec la tenue du joueur (le joueur 2 en VS
  garde l'autre si les deux prennent Boss). Compétition (mod `riders`, `tex`) : les riders 4..6 prennent
  0xD0 + 2 × rider + (3 veste + pantalon) / 4 & 1 ; avant, une veste / un pantalon laissés par un autre rider leur
  donnaient un autre fichier (Boss après Yaggi veste 2 / pantalon 2 prenait SNOW0).
- Place : code avec les routines de crew (`place`), plus deux fonctions PsyQ jamais appelées (0x80028F94..0x80029014,
  0x8002F5E0..0x8002F644 : aucune référence à aucune adresse de leur corps). Écarté : 0x80025820 (gestionnaire
  d'exceptions, recopié au démarrage) et 0x8001FA98 (entrée au milieu, 0x8001FAAC, 9 appels). La fin de l'exe à partir de
  0x800505B8 est effacée au démarrage (BSS) : rien à y mettre.
- Couleur du boost : gris acier pour la tenue noire.
- Vérifié dans l'émulateur : WEAR (bascule, aperçu, validation), Free Style (BOSS0 / BOSS1 selon la tenue), Compétition
  (Big Air en noir), Jicchi en Free Style inchangé.

v58 : **tenue inédite de Cindy** (`remix/cgrider.py`, mod `crew`). `ENDING/S_CHR/ED_CHRCG.DAT` est un modèle de la fin
que le jeu ne charge jamais (aucun chemin dans la table des fichiers) : c'est Cindy (elle lit l'emplacement de texture
de Cindy dans la fin, x 384 de ENDING.FBD, palettes 480 / 481 : visage, cheveux, veste rouge, pantalon beige, chaussures
rouges tombent juste), plus fine, à talons, queue de cheval, sans planche (15 pièces).
- Menu : 7e tenue de Cindy sur l'écran WEAR (rangée des vestes, 0..6 ; 3..5 : ses tenues cachées du mod `outfits`), dans
  les modes où la course la charge (Free Style, Big Air, Halfpipe, Board Park ; pas en Compétition ni en VS). Modèle de
  menu 5 de crew : `crewmenu` gagne `pal2` (pièces sur la 2e ligne de palette : hanches, jambes, comme le modèle de fin
  de Cindy) et `copy` (le carré u 96..127, v 0..31, blanc dans ENDING.FBD — la fin le remplit — reçoit des cheveux :
  sa frange). Les chunks de menu ont leurs palettes en 0x7600 (2 lignes) ; la sauvegarde de la colonne du rider de base
  passe à MENU_SAVE + 0x404 ; rectangles VRAM courts (COLXY, CLUTYH) et construits par `rcol` / `rclut`.
  `bossk` rend 5 pour Cindy quand BOUT = 6 ; `ensr` fait défiler sa rangée de vestes ; `ensp` montre ce modèle pour la
  tenue 6 et remet celui de Cindy pour les autres. Validée, la tenue devient veste 3 + tenue cachée (mod `outfits`).
- Course : `ldg` (crochet `ld` de crew) charge ses deux fichiers à la place de ceux de Cindy (rider 2, tenue cachée,
  veste 3) ; entrées de fichiers en 0x8001C1A0 (copie morte de la boucle de func_8001C748).
  - Modèle (`cg_pmd`, fait par le patcheur) : les 12 objets de FR/1P/FRFM1.PMD. Ses 15 pièces sont mises dans la pose de
    course de Cindy : pour chaque pièce, la transformation qui envoie la pièce de fin de Cindy (ED_CHR21) sur son objet
    de course (−90° autour de y, échelle 0,59, puis centre / axe principal / longueur) — 15 petites matrices entières
    calculées à la génération (`cgrider.params`). Ses pieds vont avec la planche (objet 3, bottes de Cindy retirées),
    ses semelles noires (18 triangles plats) sont laissées de côté.
  - Taille : le jeu garde le modèle du joueur dans un tampon à la taille du plus gros (Irin, 41 664 octets) ; le modèle
    de fin donnait 80 Ko (blocage à l'écran de chargement : vérifié à 61 et 57 Ko, passe à 40 Ko). Simplification par
    fusions d'arêtes (erreur quadrique, sommets existants, bords des pièces gardés, pas de triangle retourné ; liste de
    paires de sommets dans le paquet, `cgrider.decimation`), puis triangles réunis en quads (type 0x13, deux triangles
    qui partagent une arête et ses UV : le GPU dessine les mêmes) : 35 600 octets.
  - Texture (`cg_fbd`) : ses UV lisent la texture 8 bits de la fin (128 × 256) ; la course veut 4 bits : pièces qui
    partagent des texels regroupées, 16 couleurs par groupe (médiane, entiers seulement), une palette par groupe
    (lignes 493 / 494).
  - Le tout en entiers : disc.js fait les mêmes octets (vérifié).
- Vérifié dans l'émulateur : WEAR (7 tenues en Free Style, 6 en Compétition), Free Style et Halfpipe avec elle, Jicchi
  et Boss en noir inchangés. Non testé : VS, Big Air, Board Park.

v59 : **tenue inédite de Cindy retirée** (`bossout.CG_ON = False`). En course, le modèle converti était trop maigre et
couvert de traînées sombres sur les jambes : pas présentable. La 7e tenue n'est plus proposée (WEAR : 6 tenues), le
menu ne précharge plus son modèle, ses fichiers de course ne sont plus construits. Le code (cgrider.py, cg_* de
modular.py et disc.js, ldg, modèle de menu 5) reste, inactif, pour une reprise.

v60 : **lettres R-E-M-I-X du Board Park** (`remix/bpletters.py`, mod `crew`), à la manière des lettres S-K-A-T-E de Tony
Hawk's : Jicchi, Nick et Kelly ne se gagnent plus avec les 100 % mais en ramassant en une descente les cinq lettres qui
flottent dans le Board Park.
- BP.BIN : la boucle principale appelle à chaque image une fonction vide (func_80074344, 0x8005C31C, comme celle de HP
  qu'utilise hplive) : l'appel passe par `rlx` (fonctions mortes 0x8006EA48..0x8006EE54, `rproj` 0x8006AB74, `rq`
  0x800943B8 ; images en 0x8008ECAC / 0x80093FDC / 0x80070A64 ; tables et variables 0x8007CF1C).
- Rider : D_8009FE24[0], position + 0x2C / 0x30 / 0x34 (32 bits, un rider fait ~265 de haut, y vers le bas), caméra
  + 0x6D8 (H = + 0xA = 150). Projection comme la traînée du boost : (GsWSMATRIX 0x80058E20 (lettre − rider)) >> 12 +
  translation 0x80058E34, écran = x H / z, y H / z (vérifié : le rider tombe sur ses pieds).
- Lettres placées sur une descente enregistrée dans l'émulateur : sur la neige au début, en haut du 1er saut, sur la
  neige, en haut du 2e saut, dans le bowl de la fin (150 au-dessus de la position enregistrée). Prise à moins de 450 sur
  les trois axes (un son) ; dessinées jusqu'à 14 000 (POLY_FT4, demi-taille 220 H / z), images dans la police du logo
  REMIX (remix/fonts, pas un fichier du jeu), 24 × 22, 4 bits, envoyées en VRAM libre (x 384, y 0 ; palette 448, 192).
- Rangée REMIX en haut à gauche (prises en clair, les autres sombres) ; une nouvelle descente (la position saute) remet
  à zéro ; les cinq : bit 31 du mot sauvegardé 0x80057438 (les interrupteurs du mod options utilisent 0..20), la rangée
  clignote, et le MASK du mod news reçoit 0x10000 : bandeau JICCHI NICK KELLY UNLOCKED au retour au menu.
- `acomp` de crew lit ce bit (ou le mot du mod unlock) au lieu de la formule des 100 % ; news : les 100 % donnent
  CONGRATULATIONS + GAME COMPLETED seulement ; UNLOCK EVERYTHING (options) pose aussi le bit 31.
- Vérifié dans l'émulateur : les cinq prises dans l'ordre, bit posé, bandeau au hub, Jicchi choisissable ; sans les
  lettres (progression à 100 %), les trois restent gris ; RESTART remet les lettres à zéro.

v61 : **lettres R-E-M-I-X refaites** (`remix/bpletters.py`).
- Parcours décodé (DATA/CRS/CRS_BS.DAT, partie 1 « CJ ») : 234 sections de 0x38 octets (position monde x, y, z comme
  les riders ; liens ; deux listes d'index ; objets TMD 1-based de la partie 0 : piste, décor, objets, terrain ; sommets
  relatifs à la section). La hauteur du rider = celle des triangles piste + terrain (vérifié sur une descente
  enregistrée, à l'unité près). Objets repérés : portes de slalom (sections 12..28), glissière métallique (52, 53),
  tronc (130..137, voie gauche de l'îlot d'arbres), demi-tube en bois (142..150, voie droite), parking avec deux
  semi-remorques, bus et taxis (186..201). Les camions, troncs et rails sont des murs pour le jeu (on les longe).
- Lettres : R derrière la porte de la section 21, E / M en haut des deux grands sauts, I juste après le bout du tronc,
  X sur le toit du premier camion (prise en le longeant : rayon 900 en x / z, 2300 en y). Rayons par lettre (table de
  16 octets : x, y, z, rayon x / z, rayon y).
- Les lettres tournent (demi-largeur = demi-taille × cos, 32 pas, phase par lettre ; largeur négative = image miroir).
- Écran d'objectifs 300 images au départ de chaque descente et quand les cinq sont prises : GRAB THE LETTERS R E M I X /
  TO UNLOCK JICCHI NICK KELLY / STATUS: LOCKED (rouge) ou UNLOCKED (vert), avec la routine de texte de BP
  (func_80086F14 : OT, prims, chaîne, x, y en pile ; SPRT 8 × 12 de la police ASCII en VRAM x 320, y 256, palette
  992, 460), sprites recolorés, puis un DR_MODE (0xE1000415) lié en dernier. Code `rov` en 0x800931BC, `rli`
  (LoadImage) avec `rproj` en 0x8006AA7C ; tables 0x8007CED4..0x8007D084 (trois fonctions mortes de suite).
- Sons (mesurés en différence de deux descentes identiques dans l'émulateur) : 0x13 à chaque lettre (court, aigu),
  0x12 pour les cinq ; 0x11, 0x15, 0x16 ne s'entendent pas.
- Écran REMIX, onglet RIDERS : interrupteur 21 PARK ICONS JICCHI NICK KELLY (bit posé = lettres absentes). Place : le bloc
  `di1` coupé en deux, les tables tri / crx / lclut déplacées au début de DATA.
- Vérifié : les cinq prises (lettres posées sur la trajectoire du pilote automatique), bit 31, UNLOCKED en vert,
  rangée allumée ; positions réelles calculées sur la géométrie du parcours.

v62 : lettres revues après retour du joueur : on **monte sur les camions** (rampe à l'arrière de la remorque) et on
**glisse sur les rails / troncs** (L1 / R1 une fois dessus). Dans l'émulateur : un rider passé par la rampe roule sur
le toit (y 154390..154520 à z −296800..−298100, la neige 156155 dessous) — X y est maintenant posé (rayon 450 partout)
et ramassé en test (code v61 injecté dans un état du parking). E passe sur la glissière métallique près de son bout
(dessus 47483 à z −96400, rayon y 500 : la neige est 660 plus bas), I sur le tronc près de son bout (dessus 126933 à
z −246100, rayon y 400) : on ne les prend qu'en glissant dessus. M reste en haut du 2e grand saut, R derrière la porte.
(Monter sur un rail n'a pas pu être automatisé : le pilote le longe.)

v63 : **écran REMIX par mode de jeu** (`remix/options.py`) : six onglets COMP, FREE, AIR, PIPE, PARK, GAME au lieu de
RACE / RIDERS / GAME ; chaque onglet de mode liste les options qui jouent dans ce mode (vue arrière, contrôle aérien
dans plusieurs : c'est le même bit, partagé), GAME les réglages de tout le jeu. Les réglages restent dans le mot
sauvegardé 0x80057438 (un seul mot libre dans la sauvegarde : pas de valeurs séparées par mode).
- Place : MODE_SEL passe à 85 secteurs (`toggles.SCREEN` = 0x1000 octets, le tas du menu démarre 0x800 plus loin ;
  vérifié : Board Park et une course Free Style démarrent) ; pointeurs des lignes en demi-mots.

v64 : **réglages par mode** : VUE ARRIÈRE et CONTRÔLE AÉRIEN, les seules options présentes dans plusieurs modes, ont
un bit par mode dans les bits libres du mot sauvegardé (REAR VIEW : COMP 22, FREE 23, AIR 24, PIPE 25, PARK 26 ; AIR
CONTROL : COMP 3, FREE 27, AIR 28, PIPE 29, PARK 30) ; le reste est global (onglet GAME, ou option d'un seul mode).
`pmd` (appelé par `opt` à chaque image de l'écran des modes, avant `oap`) lit le curseur (0x80070B2C : 0 COMP, 1 BIG
AIR, 2 HALFPIPE, 3 FREE STYLE, 4 BOARD PARK ; table `pmt`) : la vue arrière du mode sous le curseur va dans le bit 0
(lu par le mod rear en course), son contrôle aérien dans le bit 3 de `fx` (l'octet des drapeaux que lit `oap` pour
les mots de l'exe). Vérifié : FREE coupé → bit 0 posé et mot 0x8004FA44 à sa valeur « off » curseur sur FREE,
valeurs « on » sur les autres modes ; onglets FREE OFF / OFF, les autres ON.
Site : la page Progression lit le mot 0x80057438 (déblocage des lettres, bit 31, et les réglages de l'écran REMIX
par onglet). Sauvegarde de coupe après chaque round : déjà en place depuis la v51 (`boost.SAVE_SITE`).

v65 : **Jicchi / Nick / Kelly : un seul réglage**, dans l'onglet PARK : JICCHI NICK KELLY PARK ICONS (bit 16 : les
riders et les lettres du Board Park ensemble ; `bpletters.OPT_BIT` passe de 21 à 16). **Entrée PROGRESS** sur l'écran
des modes, sous le logo REMIX (police du menu) : Bas depuis REMIX la choisit (si le mod progress est là : son hook
0x800643B4 n'est plus `jal func_8002E228`, et son interrupteur 14 est actif), X affiche la page de progression (`pw`
met SELECT dans les mots de manette du jeu tant que `pg` vaut 1), Triangle / Rond / X la ferme. Vérifié.

v66 : **boost SSX en Free Style** (`remix/boost.py`, `free_ops`) : FREE.BIN a la même boucle de course que SBC2 (son
appel de func_8006D274 en 0x8005EFAC, s0 = le rider) et les champs du rider décalés de 8 octets à partir de ~0x4800
(vitesse en + 0x48E8). L'entrée de FREE (appel de func_8001BFD4 en 0x8005AED0) copie sa propre image du boost
(`image(FREE_P)` : sans l'instantané / RETRY de la coupe) à BASE, depuis 10 fonctions mortes de FREE (les mêmes que
BP) ; `bft` (0x80093A44) range s0 dans FREE_SLOT (0x801F3FFC) et saute à bmain ; tables de vestes après bft.
Interrupteur propre : bit 21 (SSX STYLE BOOST, onglet FREE ; le bit des PARK ICONS jusqu'à la v64). Vérifié : jauge
pleine, 120 images avec R2 → 30 % de distance en plus (140 km/h contre 103), jauge 480 → 377, traînée affichée ;
Boarder Cross identique mot pour mot.

v67 : **PROGRESS en logo vert** (même police et même style que le logo REMIX, `title.word(colors=, outline=)`,
`options.logo('PROGRESS', 10, …)`, VRAM libre du menu x 384, y 0, palette 384, 64 ; dim, ou pulsant quand choisi) ;
**SELECT n'ouvre plus la page** : `pw` retire le bit SELECT des mots de manette du jeu à chaque image, l'entrée PROGRESS
le remet tant que la page est ouverte (ligne 14 : PROGRESS PAGE (MENU)). **Onglets** : noms espacés régulièrement
entre le bord gauche des lignes et la colonne ON / OFF (table `tabx`) ; COMP réordonné (la course : vue arrière, boost,
figures en l'air, classement, radar, chutes, chocs « KNOCK RIDERS DOWN » ; puis la coupe : RETRY, qualifications,
Hard + Mirror, Boss / Gray / Snowman).

v70 : **sortie du Free Style réparée** : depuis la v66, quitter une course de Free Style bloquait le chargement (tous
les riders) : le boost rangeait le pointeur du rider en 0x801F3FFC = `toggles.NEXTA` (l'appel d'origine que le bloc
des interrupteurs rappelle au chargement de l'overlay suivant) ; il est maintenant en 0x801F3FF8. Vérifié : Exit avec
Kelly → retour au titre. **Couleur du boost** : la table suit la veste enregistrée (l'écran WEAR les montre dans
l'ordre 0, 2, 1 : vestes 1 et 2 inversées jusqu'ici, la veste camouflage de Jin donnait du jaune) et les alias
(Jicchi, Nick, Kelly : `crew.ALIASV`) ont leurs couleurs (Kelly : bleu glacier). **Boost plus franc** : vitesse + 1/8
par image (avant 1/32) jusqu'au plafond 340 (avant 310) : 103 → 169 km/h en une seconde. **Barre du Free Style**
sous les points de TOTAL TRICK (elle était cachée derrière l'étiquette). **Lettres du Board Park** : M à la
séparation des pistes devant le premier sapin de l'îlot, I sur le toit du camion, X juste avant le saut final
(section 222) sur la droite.

v71 : **boost absent du replay** : bmain sort quand le mot d'état de la boucle de course vaut 6 (replay ; 2 en course) —
FREE 0x8009E230, SBC2 0x8009144C (même code dans les deux : `sw` juste avant `jal func_80015D18(0x5CE, …)`). Les
directions des traits de vitesse quittent l'image à BASE (pleine) pour l'overlay (SBC2 après JPAL, FREE après les
tables de vestes). **Chutes en chiffres en Free Style** (`radar.free_fall_ops`) : même `rfall` sur l'appel des billes
de FREE (0x8006D2C8), routines de texte du HUD de FREE trouvées par leur code (0x800942E4 / 0x80094670, police
D_800A3FB8), code coupé en quatre petites fonctions mortes ; la ligne FALLS AS A NUMBER (bit 17) est aussi dans
l'onglet FREE. Vérifié : une bille + « x3 » ; replay sans barre.

v72 : **musique du menu qui ne redémarre plus sur Jicchi / Nick / Kelly** : la lecture de leur modèle 3D sur le CD
coupait la musique (CD audio), relancée depuis le début (`MUSIC(3, 2)`, v54). Maintenant `mreq` appelle la pause des
courses du jeu (func_800173F0 : position courante gardée en D_800509CC, CdlGetlocP) avant la lecture, et `mpoll`
remet le mode « report » (CdControl(CdlSetmode, 4)) puis la reprise du jeu (func_800174F8 : CdlPlay depuis la
position). Mesuré : plus de redémarrage (le niveau ne repart pas sur l'intro) ; il reste un silence d'environ 0,3 s
pendant la lecture.

v73 : **Big Air Master** : « GRAY IN n » / « GRAY OK! » (bamlive) passe en haut à gauche sous UNCOOL (x -150, y -56) :
en haut à droite, sous le nom de la note, il était coupé par les combos. Notes du Big Air Master relevées : le
compteur D_8009B954 vaut -1 pendant l'essai (PRACTICE) et passe à 0 au « GO!! » de la session (func_8005BBDC, appelée
en 0x800749D8 quand le niveau D_8009CF10 vaut 0) ; Pause → Restart pendant l'essai le relance. STOP (bamstop) en
session : TIME passe à 1'00"040, YOUR GRADE IS…, puis le classement TRICK MASTER avec 1'00"040 (vérifié, niveau 114
→ GRAY).

v74 : « GRAY IN n » du Big Air Master revient en haut à droite sous le nom de la note, 16 pixels plus haut (y -76)
qu'en v53..v72 (il mordait sur les noms de figures) ; EXIT sous SAVE après une manche gagnée (voir competition.md).

v75 : **STOP du Big Air Master réparé pour les longues sessions** : la session ne dure pas 60 s fixes. D_80094288 est
la limite en millisecondes (60000 au départ), rallongée par les figures réussies (func_8005F960, appelée chaque image
avec le temps écoulé D_8009B954 × 40) ; le gros compteur en haut au milieu = (limite − écoulé) / 1000, et la session
finit quand il atteint 0. Jusqu'à la v74, STOP mettait l'écoulé à 60 s : après une longue session (limite de 25 min),
la limite restait au-dessus, le jeu continuait comme après Continue et le compteur affichait 999. Maintenant STOP met
la limite à 0 : la session finit tout de suite, avec le vrai temps (TIME n'est plus forcé à 1'00"). Vérifié : limite
900000 ms (compteur 894), STOP → compteur 0, « YOUR GRADE IS… », TIME 0'07"640.

v76 : **boost à 2 joueurs** (Free Style 2P, VS.BIN ; `boost.vs_ops`). La fonction du HUD de chaque joueur
(func_8005F354, s0 = son rider, appelée pour chacun à chaque image) appelle func_8006C150 en 0x8005F464 : l'appel
passe par `bvt`, qui reconnaît le joueur (rider == D_800A3668[1] : joueur 2) et remplit VS_CUR (0x801F3E80 : rider,
mots de travail VARS / VARS2, mot de manette 0x800A2810 / 0x800A2812 (relevés dans l'émulateur), rider / veste
0x80057408 / 0x80057412, alias crew.ALIASV / ALIAS2), puis bmain (image `image(VS_P)` copiée à l'entrée de VS depuis
quatre fonctions mortes de VS). Barre sous les points de chaque moitié d'écran ; mot d'état de la course de VS
0x8009DABC (replay) ; même interrupteur que le Free Style (bit 21). Vérifié : jauges pleines, R2 du joueur 1 seul →
+41 % de distance pour lui seul, jauge 480 → 377 ; idem pour le joueur 2.

v78 : **2e tenue pour Jicchi, Nick et Kelly** (mod crew ; `crew.RECOLOR`, `modular.recolor`, `modular.crew_tex`).
Ils n'avaient qu'une tenue ; la 2e est la même recolorée : jaune de Jicchi → vert, bleu de Nick → rouge, bleu ciel de
Kelly → violet (peau, cheveux, visage et planche gardés). Une règle = des tests linéaires sur la couleur 15 bits
(a r + b g + c b + t > 0, tous vrais) puis une matrice (canal = ligne · (r, g, b) >> 4) ; le noir (transparent) reste.
- Écran WEAR : les crochets « ensemble » du Boss (bossout.ensd / ensu / ensr / ensp) passent par `ensa`, qui rend 4
  pour le Boss ou l'alias (crew.ACUR) de Jicchi / Nick / Kelly ; gauche / droite basculent la veste et le pantalon 0 / 1.
  ensp écrit BOUT = 0x10 + (veste & 1) (le Boss garde 0 / 1 : bossk ne voit la tenue noire que pour BOUT = 1).
  Avant, la flèche droite chargeait les vestes du rider de base sur le modèle de l'alias (textures mélangées).
- Aperçu : le fichier du modèle de menu (crewmenu) porte la palette recolorée à 0xFA10 (M_CLUT2, M_SIZE 0xFC10) ;
  mshow envoie M_CLUT ou M_CLUT2 et note k + 8 dans MENU_SAVE pour la 2e tenue (munsh et wup effacent le bit 3).
- Courses : trois fichiers de texture de plus (['crewtex', ...] : la texture du rider CPU comme cpurider.texture, palettes
  0..31 sauf 22 et 23, celles de la planche, recolorées), aux entrées ENTO = ENTG (0x8001C1A0 : celles de la tenue de fin
  de Cindy, coupée depuis la v59 ; son chemin ldg est désactivé avec elle). Le chargeur ld / ldq prend ENTO + alias − 1
  quand la veste est impaire (t9 = veste & 1, posé par les crochets bt du Boss, ceux des chargements de texture),
  joueur 2 compris (veste 0x80057416).
- Boost : lignes 10..12 de JACKETS = [base, 2e tenue] × 3 (vert, rouge ; Kelly en « peri », plus de place pour une couleur).
- asm.py vérifie maintenant que les immédiats tiennent sur 16 bits : un `addiu a1, a1, -0x8410` passait tronqué.
Vérifié : WEAR des trois (bascule bleu ↔ violet, jaune ↔ vert, bleu ↔ rouge), Free Style (Kelly violette, Jicchi vert,
barres de boost assorties), 2 joueurs (Kelly tenue 1 + Nick tenue 2 rouge), Boss (tatoué ↔ noir) et Cindy (ses tenues
cachées) inchangés.

v79 : **tenues cachées de Cindy / Irin : plus de plantage au chargement** (mods outfits + options). L'aperçu des tenues
cachées sur l'écran WEAR (wearprev) copiait les TIM du menu à 0x801F2000 / 0x801F7000, là où le mod options garde le
bloc des interrupteurs (toggles : copié à 0x801F2000 sur l'écran des modes, `tap` appelé à chaque changement de scène).
Après un aperçu de tenue cachée, la scène suivante sautait dans l'image : exception « instruction réservée » (CAUSE 0x28,
EPC 0x801F202C, relevés dans l'état de l'émulateur), BIOS en boucle, écran « Now Loading » figé — dans tous les modes,
avec n'importe quelle tenue cachée vue en aperçu. Les copies vont maintenant à 0x801DB000 / 0x801E0000 (après MENU_SAVE
de crew ; 0x801DA800..0x801E8000 vérifié intact dans les menus avec un motif). Vérifié : Irin en tenue cachée en Board
Park et en Free Style, Cindy en tenue cachée en Free Style.

v80 : **lettre M du Board Park avant la séparation des pistes** (-146750, z -216400 : milieu de la piste unique, sections
125 / 126, 3000 avant la fourche de la section 127 vers 128 / 140 ; sol 121483 calculé sur les triangles piste + terrain).
En v70..v79 elle était devant le premier sapin de l'îlot, impossible à attraper. **Écran BOARD : Bas ne saute plus
de TYPE-2 / TYPE-3 à MAX** : maxb tourne dans la boucle des libellés, après que le jeu a déjà bougé son curseur pour ce
même appui ; il voyait donc le curseur déjà sur la dernière ligne et prenait MAX tout de suite (TYPE-3, ou SPECIAL,
sauté). Maintenant MAX n'est pris que si le curseur était déjà sur la dernière ligne à l'image d'avant (PREVCUR
0x801E7FF0, écrit par maxb à chaque image, dans ses 10 nop ; `boardmax.fix_down`). Vérifié : Bas TYPE-1 → 2 → 3 →
SPECIAL → MAX, Haut remonte. Half-pipe avec tenue cachée (Irin), 2e tenue (Kelly) et veste de Jin : chargent (v79).

v82 : **Big Air Master : plus de stats MAX du rider, et JUMP AT MAX** (Big Air Master = TM.BIN ; OMT.BIN est le Big
Air Contest, qui a un écran BOARDER et garde le MAX : la v81 l'avait retiré là par erreur). Le drapeau MAX (R1 sur l'écran BOARDER, 0x8002957C) est global :
choisi dans un autre mode, il passait au Big Air Master, qui n'a pas d'écran BOARDER. Le crochet `maxc_s0` de TM.BIN
(0x80063C38) est retiré (aussi de toggle_sites). À sa place `bamjump` (mod bam, `remix/bamjump.py`) : le premier mot de
la ligne de paramètres du rider (16 octets par rider, D_80094300 dans TM, la même table que les autres overlays) est la
**puissance du saut** : 4096 Yaggi, 3072 Jin / Cindy / Snowman, 3584 Irin, 5120 Boss / Gray, exactement les barres JUMP
de l'écran BOARDER. Mesuré dans l'émulateur : 8192 au lieu de 4096 → 105 images en l'air au lieu de 58 ; les autres
champs (0x4, 0x8, 0xA, 0xC, 0xE) ne changent pas le saut. `jmx` (dans le code mort func_8007EDA4 de TM, après bamlive)
écrit 8192 dans la ligne quand le bit 0 des réglages est à 0 : nouvelle ligne REMIX « BIG AIR MASTER JUMP AT MAX »
(onglet AIR, active au départ). 5120 (le meilleur du jeu) donnait trop peu d'air en plus (56 / 30 / 32 images contre
62 / 50 / 42). Le bit 0 était une copie de travail de la vue arrière du mode (écrite par `pmd`) : elle va dans l'octet
0x8005744E (remis à 0 au démarrage, hors sauvegarde, jamais lu par le jeu), que `rear` lit. **Message 16:9** : en
activant WIDESCREEN 16:9 sur l'écran REMIX, trois lignes sous la liste (conf = 2, le même emplacement que
l'avertissement d'UNLOCK EVERYTHING) : SET YOUR EMULATOR TO 16:9 / FOR THIS GAME. ON A REAL TV, / SET THE TV TO 16:9
(WIDE). Vérifié : onglet AIR, message, ligne de Yaggi à 8192 (4096 réglage coupé), vue arrière en Free Style.

v83 : **signature sur l'écran titre** (nouveau mod `sign`, coché par défaut, bit 18 du code de configuration) :
« Mod by soaresden - 11-2026 » sous le copyright (y 229, centré, Liberation Sans 10 px gris clair, chaque pixel mélangé
au noir puis ramené à la couleur la plus proche de la palette de l'image ; `title.sign`). Comme le mot REMIX, il est
calculé au moment de construire le paquet, sans aucun pixel du jeu. Deux jeux d'opérations (`remix/titlesign.py`) :
`sign` ('bs' sur CB2T1E / CB2T2E à leur place, après ceux de BRAND) et `sign_r` (les secteurs entiers des copies
déplacées par `riders`, qui portent déjà le mot : copies du disque du joueur + les nouveaux pixels) ; apply() (Python et
JS) prend `sign_r` à la place de `sign` quand `riders` est coché. Vérifié dans l'émulateur avec et sans `riders`.

v84 : **signature réglable dans le jeu, plus sur le site**. `sign` n'est plus une case du patcheur (gardé dans IDS comme
retiré, les anciens codes restent valides) : la signature est dessinée avec n'importe quel mod (comme le mot REMIX ;
`sign` ou `sign_r` selon `riders`). Nouvelle ligne de l'écran REMIX, onglet GAME : SIGNATURE ON TITLE SCREEN (active au
départ). Aucun bit libre dans 0x80057438 : la ligne 32 est le bit 15 du masque des riders 0x80057440 (sauvegardé,
remis à 0 par une nouvelle partie ; le jeu et les mods ne testent que ses bits 0..9), à 1 = coupé ; l'affichage et la
bascule de l'écran REMIX le traitent à part (di4 / po6). L'écran titre est affiché par MODE_SEL à partir de copies des
images en mémoire (emplacements de scène 0x801FFFA4 / 0x801FFFA8, renvoyées en VRAM chaque fois que le titre revient,
relevé dans l'émulateur) : à chaque image de l'écran des modes, `sgn` en retire les 9 lignes de la signature (128
pixels, remplacées par le fond) quand le réglage est coupé, après les avoir copiées à 0x801E4000 (marque 0x801E7FE0), et
les remet quand il est réactivé. Au démarrage le titre vient avant le chargement de la sauvegarde : il est toujours
signé. MODE_SEL grandit d'un secteur (86, `toggles.SCREEN` 0x1800 ; voices.RESERVE = 96). Vérifié : réglage coupé puis
Triangle → titre sans signature ; réactivé → signature revenue.

v85 : **fin de la Compétition avec Boss, Gray ou Snowman** (mod `riders`, `remix/endvoice.py`). L'annonce du champion
(ENDING) joue dans la banque VOENDING (jeu de sons 42, 16 kHz) le son n° g_rider (0..3 : Yaggi, Jin, Cindy, Irin) puis
le n° g_rider + 7 (7..10 : leurs célébrations « yaaah », « yoshaa », « what did you expect », « yahoo » ; 4..6 =
« first / second / third », identifiés à l'oreille par le joueur). Boss, Gray, Snowman (4..6) tombaient sur « first /
second / third » puis sur des sons inexistants. Maintenant VOENDING reçoit 4 sons de plus, copiés du disque du joueur :
le « great » du commentateur (SBC2ND0 n° 12) et un cri de chacun (Big Air : Boss n° 38 « yeah », Gray n° 33, Snowman
n° 33), joués à 6 kHz (hauteur 0x22D de leurs banques ; les vitesses des banques sont lues dans la table 0x80047C0C).
Le dernier mot de la table de positions de VOENDING (dans l'exe) devient la nouvelle taille (envoyée au SPU) ; `endn` /
`endc` (fonctions mortes func_80061544 et, pour les données, func_80062664 d'ENDING) jouent « great » à la place du
nom et le cri à la place de la célébration, en échangeant le temps de l'appel la table D_800592E0 et la hauteur
D_80058300 de la banque. Sans cadre de pile : la pile de la fin descend jusqu'aux données de Snowman (TOD à
0x801F4000) ; 32 octets de plus faisaient planter le podium avec Snowman (relevé dans l'émulateur). Le fichier agrandi
va avant le TOD de Snowman à la fin du générique (raccourci d'environ 0,2 s de plus). Vérifié : avec Boss, Gray,
Snowman et Yaggi, les deux appels (nom, célébration) passent par la routine, sans plantage, table et hauteur rendues ;
« great » entendu dans l'enregistrement à la place du nom. Jicchi, Nick et Kelly ne sont pas jouables en Compétition.

v86 : **compteur de vitesse dans toutes les épreuves, en km/h ou mph** (nouveau mod `speedo`, `remix/speedo.py`, bit 19
du code de configuration). Chaque overlay de course a la routine riderSpeed (par rider, à chaque image) : d = distance
horizontale parcourue en une image du jeu (positions +0x84/+0x8C et +0xDC/+0xE4), gardée en +0x1E0 ; quand son
argument `show` n'est pas nul elle dessine aussi km/h = d·90000/170500·100/110 (~0,48 d) avec NUM (3 chiffres rouges)
et le sprite 0 du HUD (UNIT, « km/h »). draw_shadows(a0 = état, a1 = show) ne le passe qu'au joueur, en course et hors
caméra 3 ; les boucles de course passent -1 en Boarder Cross (SBC2), Free Style (FREE) et course à deux (VS), 0
ailleurs (SBC1, BP, HP, OMT, TM), alors que le sprite est chargé partout. Trois crochets par overlay, code dans une
fonction morte vérifiée (début de la cave : la chaîne "MPH") :
S = draw_shadows+0x10 (`move s5, a1` → `j sps`, le `sw s1, 28(sp)` reste en délai) : s5 = -1 si l'interrupteur est
mis (pas dans VS, toujours affiché) ; N = riderSpeed+0xE8 (`jal NUM` → `jal spn`) : en mph a1 = (d·19542)>>16 (km/h du
jeu / 1,609) ; U = riderSpeed+0xF8 (`jal UNIT` → `jal spu`) : en mph le texte « MPH » avec la routine de texte du HUD
PRINT(entrée, police, chaîne, x, y+4, 0), coloré en vert (40, 190, 90) par FONT_COLOR = PRINT+0x38C (identique dans
tous les overlays, vérifié), remis à 128 ensuite. Le corps de riderSpeed est vérifié identique d'un overlay à l'autre
(jal et immédiats des addiu masqués). Interrupteurs : bits du masque des riders 0x80057440 (sauvegardé) : bit 14 à 1 =
compteur comme le jeu d'origine (ligne 33 SPEEDOMETER), bit 13 à 1 = mph (ligne 34 SPEED IN MPH, affichage inversé :
MPH_SHOWN) ; l'écran REMIX bascule le bit 47 - ligne pour les lignes ≥ 32. L'image du jeu dure 1/25 s : le km/h du jeu
vaut environ 1,4 fois la vitesse réelle ; le mod garde la formule du jeu (celle que les joueurs voient déjà en Boarder
Cross). Vérifié dans l'émulateur : km/h, mph et coupé dans SBC1, FREE, BP, HP, OMT ; course de half-pipe réelle depuis
le disque patché (« 63 MPH », « 101 km/h ») ; lignes et bits de l'écran REMIX. JS = Python avec `speedo`.

v87 : **deux vues de caméra de plus** (nouveau mod `camview`, `remix/camview.py`, bit 20 du code de configuration).
Triangle (le bouton de caméra du jeu) fait défiler NORMALE → BASSE → LOINTAINE → subjective → NORMALE, dans toutes les
épreuves à un joueur (SBC1, SBC2, FREE, BP, HP, OMT, TM ; pas la course à deux VS). La caméra du rider (+0x6D8) : mode
(+0), distance de projection (+10), hauteur au sol (+0x84), hauteur en l'air (+0x86), recul (+0x14) ; la caméra qui
suit fait aller sa hauteur courante (+0x11C) de 5 par image vers -[+0x84] au sol, de 10 vers -[+0x86] en l'air. Mode 0
du jeu : 150, 350, 200, 512 ; BASSE : 120, 60, 512 ; LOINTAINE : 450, 300, 700 (essayés en RAM dans BP, FREE, HP, OMT).
next_camera (0 → 1 → 0, appelé par le bouton ou par les changements du jeu : chute ou freinage en subjective) et
set_camera_mode sont à la même place relative dans les 7 overlays (set = next + 0x6C, épilogue = set + 0x284 ; têtes et
épilogues vérifiés). Crochets, code dans la fonction morte de `speedo.py` après le code du compteur (cave + 0xF0, la
place juste suffisante dans SBC1) : C = next_camera+0 → `j ncm` (le `lw a1, 0x6D8(a0)` passe en délai) : en mode 0, si
Triangle vient d'être appuyé (pad +0x80, précédent +0xD8, mot des boutons de caméra de l'overlay, comme le jeu) et la
vue est NORMALE ou BASSE, la vue avance et la caméra reste en mode 0 (pas de transition) ; sinon la vue revient à
NORMALE et next_camera continue comme dans le jeu. M = épilogue de set_camera_mode (`lw ra` / `lw s0` → `j scm` / nop,
s0 = caméra) : en mode 0 avec BASSE ou LOINTAINE, ses hauteurs (et son recul) remplacent ceux du mode, et la hauteur
courante passe tout de suite à la nouvelle (sinon 2,6 s pour monter). La vue est gardée dans le dernier mot de la
fonction morte 0x8002E7D0 de l'exe (0x8002E860, son `nop` : 0 au démarrage ; rear.py s'arrête à 0x8002E834) : elle
reste d'une course à l'autre. Mots des boutons : SBC1 0x8008E9E4, SBC2 0x800913CC, FREE 0x8009E1FC, BP 0x8009DA08,
HP 0x80099838, OMT 0x80099D34, TM 0x8009B91C (0x10 = Triangle partout). Vérifié : cycle complet en RAM dans BP, FREE,
HP, OMT, et au Half-pipe depuis le disque patché avec tous les mods ; le jeu d'origine refuse lui aussi Triangle au
compte à rebours, en l'air et au Big Air de la Compétition. JS = Python avec `camview`.

v88 : **choix du rider rapide** et **planches en liste 2D** (deux nouveaux mods, bits 21 et 22 du code de
configuration ; cochés par défaut comme les autres, après `camview` dans l'ordre d'application).
- `ridersel` (`remix/ridersel.py`) : écran BOARDER (MAIN_SEL, sel_drawBoarderStats 0x80061020) sans glissement (le
  rider change dès la 1re image : 0x80061540 `li v0, 4` → 1, 0x800615C0 `li v1, 10` → 1, 0x80061558 `sw zero`), barres
  de stats pleines en une image (+ 0x400 au lieu de + 8 en 0x800612DC, 0x80061494, 0x800618EC), plus de présentation
  (appels de func_80064300 en 0x80061700 et 0x8006231C → nop ; sa place, jusqu'à 0x800643D4 où crew change un mot,
  reçoit le code). Haut / Bas (avec crew) : la lecture des appuis 0x80061628 devient `jal rpad`, qui injecte Gauche /
  Droite jusqu'à 5 cases (même colonne, autre rangée de la grille 2 x 5), en sautant les riders verrouillés ; état
  dans sp + 0x44 du cadre (0x5250 << 16 | ...), remis à 0 à la fin.
- `boardlist` (`remix/boardlist.py`) : écran BOARD (func_8006A998) : 0x8006AB74 `jal func_8006B2D0` (carrousel) →
  `jal blist`, 0x8006AB88 `jal func_8006CED4` (DESIGN) → `addiu v0, zero, 1`. Une liste verticale (motif à plat en
  POLY_FT4 depuis l'image déjà en VRAM + nom du style et du type) : Haut / Bas la planche, Gauche / Droite le motif,
  X valide, Triangle / Rond annulent. Planches SPECIAL selon le bit du style de 0x80057442 ou le mot du mod special
  (0x3405FFFF en 0x8006C5C8, lu en mémoire pour suivre l'écran REMIX), planche perso (modes 2, 5, 7, 8), mode 7 limité
  au style de la planche, 2 joueurs. Code dans les deux fonctions mortes, entre les mots que changent max et special.
  Limite : pas de ligne MAX (le drapeau du mod max est dans son code, pas à une adresse fixe).
Paquet : reconstruit sous Windows, seules les ops de `ridersel` et `boardlist` (et la liste des mods) en sont reprises ;
le reste est le paquet v87 à l'identique (crew, max, sign, sign_r redonnent quelques pixels d'écart sous Windows,
options identique). JS = Python avec les deux mods (tous les mods, chacun seul, ensemble, avec crew + max + special
+ options). Vérifié dans l'émulateur avec la configuration par défaut du site : rider changé tout de suite, retour au
menu sans présentation, liste des planches (motif changé, SPECIAL choisie : planche 3, motif 18), course Free Style
lancée. `batocera/mkpygame.py` écrit maintenant le `.pygame` en fins de ligne LF même sous Windows.

v89 : **vraies touches PlayStation** (nouveau mod `touches`,
`remix/touches.py`, bit 23 du code de configuration). Les petits boutons Triangle, Croix, Carré, Rond du jeu (cellules
4 bits de 16 × 16 : disque de 15 px + une rangée et une colonne vides ; une palette de 16 couleurs par bouton) sont
redessinés par le code : bouton sombre (contour, haut plus clair, petit reflet), symbole anticrénelé par
suréchantillonnage 8 × 8 sur 7 niveaux de la palette, Croix bleue, Carré rose, Triangle vert, Rond rouge ; index 15
transparent. Seulement des ops `bs` avec les octets dessinés (aucune donnée du jeu) ; chaque cellule et chaque palette
d'origine est vérifiée par crc32 au moment de générer le paquet. Où : MODE_SEL.FBD (764, 256..304 ; palettes
848..896, 459 ; la palette du Triangle y est une palette de feu, jamais affichée : remplacée aussi), MAIN_SEL.FBD (564,
448..496 ; 896..944, 466), ENDING.FBD (484..496, 352 ; 864..912, 462), EDIT.FBD (332 / 336, 160 ; 848 / 864, 460),
EFCT_BP/FR/HP/SBC/TM.FBD (444, 384 / 400 ; 992 / 976, 469, dans le bloc de palettes de l'en-tête) et EFCT_BP (328 /
332, 112 ; 928 / 944, 467). Plus la Croix des bulles de la télé (HARD L1+X, MIRROR R1+X, GHOST L1+R1+X ; page 704,256,
boutons en u 139 / 137 / 135, v 98 / 125 / 151) : palette 800,459 partagée avec les lettres, donc gris de la bulle
(index 1..5) et Croix bleue dans les entrées 9..11 (l'ancienne Croix cyan, rien d'autre ne s'en sert) et 13..15
(libres) ; la 1re colonne (contour) est gardée pour n'écrire que des octets entiers. `touches` passe AVANT
`hardmirror` (ordre de `apply` et de `disc.js`) : l'étiquette H+M recopie la Croix de la bulle HARD, déjà redessinée.
Vérifié dans l'émulateur : bulles de la télé avec unlock (± hardmirror), cellules et palettes neuves en VRAM à l'écran
des modes, au choix du rider, dans l'éditeur de planche et en course (Free Style) ; seuls les octets prévus changent
avec tous les mods (les autres écarts sont l'étiquette H+M) ; JS = Python avec `touches`.

v90 : **`touches` sur l'écran titre** : « Press X Button or Start Button » montre la
Croix bleue et un bouton START. La ligne est dessinée par
la fonction du titre de MODE_SEL (func_80068740, 28 mots, seul appel `jal` en 0x8005B1C4 avec `addiu a0, sp, 0x18` :
vérifié ; compteur de clignotement 0x80072238, 20 images allumée / 21 éteinte) avec la routine de texte du menu
(func_80067880 : police 8 × 12 de MODE_SEL.FBD, page 512,0, v 0x30 + 12 × rangée, 16 caractères par rangée depuis
' ' ; une seule palette 992,460, une rampe de gris). Croix : le « X » de la chaîne (0x80070604, seule référence
TITLE_FN + 0x54 ; les copies des overlays de course, pause et démo, ne bougent pas) devient une espace, et la fonction,
réécrite dans ses propres 28 mots (même clignotement), appelle aussi la routine des boutons du menu (func_80067B44,
celle des questions de la carte mémoire : masque 0x40 = la Croix redessinée par `touches`, 764,272 / palette 864,459,
chargée avec MODE_SEL.FBD à l'écran titre) en x 0x54, y 0xAE, sur la place du X. Le contexte (a0) est recalculé après
l'appel du texte (`addiu a0, sp, 0x38`) pour libérer un mot : le `lw ra` de la fin doit être suivi d'une instruction
avant `jr ra` (créneau de chargement du R3000 ; sinon `jr` part sur l'ancien `ra` et le GPU se bloque à la 2e image
dessinée, vu dans l'émulateur). START : les cinq caractères '{', '|', '}', '~' et 0x7F de la police (aucune chaîne de
MODE_SEL ni des mods ne s'en sert ; 0x7F est une case vide), rangée 5, colonnes 11..15 (VRAM 534..543, 0x6C..0x77),
sont redessinés en un bouton START de 40 × 12 (pilule sombre au contour clair, mot START en lettres 5 × 7, dans les
gris de la palette de la police, index 15 transparent ; suréchantillonnage 8 × 8) et « Start » dans la chaîne pointe
sur eux. Ops : `w` dans MODE_SEL.BIN (mots changés de la fonction, mots de la chaîne ; la fonction d'origine, son
appel et la chaîne sont vérifiés, crc32 0xE2317D96 pour la fonction) et 12 `bs` dans MODE_SEL.FBD (les rangées de la
police ; crc32 0x452D7BAC des cinq cases d'origine, palette vérifiée : des gris, index 15 = 0). Aucune donnée du jeu,
aucun nouveau type d'op. Vérifié dans l'émulateur, `touches` seul et tous les mods : clignotement intact, X et START
entrent toujours dans le menu ; aucune op d'un autre mod sur ces mots (les écarts d'`inter` dans MODE_SEL.FBD et
STAFFE.STR viennent du déplacement de ces fichiers par les autres mods) ; JS = Python.

v91 : **`touches` : bouton START partout où le jeu demande START** (et la Croix dans la démo). Inventaire : toutes les
chaînes de l'exe et des overlays (« Press X Button or Start Button » : MODE_SEL, titre fait en v90, et les 9 overlays de
course, la démo ; « Hit any Button. » de MODE_SEL / MAIN_SEL et le sprite « Push Any Button » de MODE_SEL.FBD ne
demandent aucun bouton précis : gardés), toutes les images des menus et des courses (MODE_SEL, MAIN_SEL, ENDING, EDIT,
CB2T1E/2E, ENEMY, EFCT_*) et en jouant (Compétition, Big Air Contest, démo). Deux sortes :
- **PRESS START rose** (sprite 80 × 16, 4 bits, palette 864,465) : écran de l'épreuve de la Compétition (« TOUR
  COMPETITION / ROUND n / 1st STAGE … », écran de chargement `func_80014450` de l'exe, appelé seulement pour l'overlay 7
  ; enregistrement 0x800101B0 : page 320,0, u 0x80 v 0x98, dessiné en 0xE0, 0x40, luminosité qui pulse de 0x40 à 0x81 ;
  case dans EFCT_S1.FBD en 352,152, la palette vient d'EFCT_SBC chargé avec lui) et résultats d'épreuve (« 1st STAGE
  RESULT » ; enregistrements SBC1 0x8008C072, SBC2 0x8008E684, OMT 0x80093A4A, COMB 0x80099CA2 : page 384,256, u 0x58 v
  0xA0 ; case dans EFCT_BP/FR/HP/SBC/TM en 406,416). La CLUT 0x7476 n'est employée dans les effets que par ces
  enregistrements (cherché dans tous les fichiers ; ceux de MAIN_SEL se servent de la palette de MAIN_SEL.FBD) : elle
  devient une rampe de gris (15 niveaux, index 15 transparent comme avant) et les deux cases un grand bouton START de 64 ×
  16 (pilule sombre comme celle du titre, à la hauteur du texte remplacé, lettres grasses 8 × 10 à traits de 2 px,
  `big_pill_rgb`), au milieu de la case de 80 × 16 : même place, même pulsation, aucun code changé. La 40 × 12 du titre
  reste là où le texte d'origine est en petite police.
- **Démo** (« DEMO PLAY ») : « Press X Button or Start Button » est écrit par la routine de texte des overlays de course
  (`func_80094378` de FREE, police du créneau 0x800A3FC4 = 1 : 8 × 12, 16 caractères par rangée depuis ' ', VRAM 320,256
  des effets, palette 992,460 ; c'est la police de MODE_SEL, mêmes cases, même crc 0x452D7BAC ; teintée en bleu par la
  démo, 0x40 0x40 0x80). '{' '|' '}' '~' 0x7F deviennent la pilule START 40 × 12 du titre (`pill_cells`) et « ␣X␣ »
  devient '@' '^' '`' (flèches et accent circonflexe, aucune chaîne des courses ne s'en sert : vérifié), redessinés en
  un bouton Croix de 12 × 12 centré sur le X, dans les gris de la police (la teinte de la démo le rend bleu). La chaîne
  garde sa longueur : même centrage, même clignotement. (Le créneau 0, police 8 × 8 en 320,336, n'est pas celui de la
  démo : première tentative sur lui, vue sans effet dans l'émulateur.)
Ops : `bs` dans EFCT_S1 et les cinq EFCT (cases, palette 864,465), `w` sur la chaîne des neuf overlays ; chaque case,
palette et chaîne d'origine est vérifiée (crc32) ; aucune donnée du jeu, aucun nouveau type d'op. Vérifié dans
l'émulateur, `touches` seul et tous les mods (avec `skipq`, la ligne jaune « SELECT TO SKIP TO RACE » reste sous le
bouton) : écran de l'épreuve, résultats, démo ; avec tous les mods, toutes les ops de `touches` sont présentes dans le
disque produit (sauf la bulle GHOST remplacée par H+M, comme en v89) ; JS = Python. Pas fait : la version américaine
(`touches` n'y est pas porté).

v92 : **Boss en tenue noire : tête remise dans le bon sens, sans les lunettes cyan** (mod `crew`, `crew.BOSS_MENU`). Sur
les écrans BOARDER et WEAR, le Boss noir avait « les yeux chelous » : en tournant, deux verres cyan cerclés de blanc
dépassaient de chaque côté de la tête. Le modèle de fin ED_CHR71 porte, en plus du visage (lunettes rouges peintes,
nez, bouche : faces en +z), une seconde paire de lunettes, 6 triangles à part (212..217 de la tête, texture u 64..95,
v 112..143 d'ENDING.FBD : monture blanche, verres cyan), plantée à l'arrière du crâne (z −176..−359). La v57 avait en
plus tourné la tête d'un demi-tour (`flip`) : à tort. Le modèle de fin regarde vers +z comme les modèles du menu
(plastron du squelette, u 0..47 : sternum et clavicules, sur les faces en +z ; dos, u 48..95 : colonne, en −z ; bras
croisés de l'animation du menu du même côté, comme Jicchi / Nick / Kelly) : le visage se retrouvait au-dessus du dos
et les lunettes cyan devant, au-dessus des bras croisés. Maintenant : plus de `flip` pour Boss (l'option reste dans le
moteur) et les triangles 212..217 rejoignent les cheveux dans `drop`. Visage aux lunettes rouges devant (comme son
portrait), sangle peinte derrière. Aucun code du jeu changé, aucun nouveau type d'op, moteurs inchangés ; dans le
paquet, seuls les paramètres de l'op `crewmenu` d'ED_CHR71 changent (vérifié : `crew.ops()` régénéré = paquet, aux
lettres rendues par police près). Vérifié dans Beetle PSX (tous les mods) : WEAR, la tête suit le corps sous tous les
angles (face avec les bras croisés, profil, dos), plus de verres cyan ; BOARDER après validation de la tenue, idem ;
Boss tatoué inchangé (modèle du jeu). Les courses ne sont pas concernées (BOSS1.FBD, modèle de course du jeu).

v93 : **Boss en tenue noire : la tête du Boss tatoué du menu** (mod `crew`, `crew.BOSS_MENU`, `modular.head_merge`). Sur
BOARDER et WEAR, le Boss noir gardait « double lunette » et une tête « pas propre » à x4 : la tête du modèle de fin
ED_CHR71 est un autre maillage (138 sommets, 218 triangles, contre 79 / 148 pour la tête du menu) qui reprend la même
zone de visage de la texture (u 0..63, v 48..111) avec ses propres coordonnées : la bande des lunettes peintes
(verres jaune-vert, monture rouge, branche noire, v 48..55) est reprise par plusieurs groupes de facettes (visage,
tempes, arrière du crâne), d'où deux paires un peu décalées ; crâne et nuque, eux, venaient de la texture de fin
(autre palette), plus grossiers et tachés.
Maintenant le Boss noir est **le modèle de menu du Boss du jeu** (TITLE/CHR.DAT, entrée 38 : 13 parties, celui du Boss
tatoué, même animation, chauve, une seule paire de lunettes peinte sur le visage) avec la texture de son modèle de fin
(ENDING.FBD x 704, y 256 : même disposition que la texture du menu, combinaison squelette noire sur le corps), sauf
les texels de la tête (u 0..63 v 48..111 et u 96..127 v 32..47, vérifié : aucun texel du corps dedans, aucun de la tête
dehors) repris de la texture du menu (MAIN_SEL.FBD x 640, y 256, palette 768,484). Une seule palette de 256 pour la
colonne : `head_merge` garde les indices utilisés hors de la tête (138), donne à une couleur de la tête déjà présente
son indice, et aux autres (132) les 118 indices libres ; les 14 en trop, les plus proches d'une couleur du corps (écart
d'une unité sur un canal 5 bits), prennent cette couleur. Tête identique au Boss tatoué à 95,5 % des texels, le reste
à une unité près ; texture du corps identique à la v92 au texel près
(le corps prend le maillage du menu, à la même disposition).
Moteurs : l'op `crewmenu` prend deux paramètres de plus, `entry` (entrée de l'archive où lire le TMD, 0 par défaut) et
`head` ([fichier, x, y, x palette, y palette, rectangles]) ; même code dans `modular.py` et `disc.js` (JS = Python
vérifié). Aucun code du jeu changé, aucun nouveau type d'op ; dans le paquet, seule l'op `crewmenu` du Boss change
(paramètre `drop` de la v92 retiré) ; sur le disque, seuls ses 21 secteurs changent.
Vérifié dans Beetle PSX (tous les mods) et dans le portage à x4 : WEAR (dos, face, profil), BOARDER après validation de
la tenue, Big Air de la Compétition en noir (modèle de course BOSS1 : images du portage identiques à la v92) ; Boss
tatoué identique à la v92 (images du portage identiques).

v94 : **Choix du rider : Haut / Bas en un seul pas, plus de modèle de base pendant la lecture d'un alias** (mod `ridersel`). Retours du propriétaire : « Haut et bas, ça fait un
saut de 5 » et « on voit Cindy à la sélection de Kelly ».
- Cause 1 : depuis la v88, `rpad` injectait Gauche / Droite cinq fois (une image sur deux) : cinq sons de curseur, cinq
  riders montrés (portrait, nom, modèle) avant d'arriver. Correction : sur Haut / Bas, `rpad` (0x80061628) note la case
  de départ et le sens dans sp + 0x44 et rend au jeu un seul appui ; le pas du jeu passe par `rstep` (0x80061568
  `sll a1, s4, 16` → `jal rstep`), qui appelle `navB` de crew (adresse lue dans le `jal` de 0x80061570) autant de fois
  qu'il faut sans rien dessiner, puis revient après le `jal navB` du jeu (0x80061578) : un son, un modèle préparé, rider
  de la même colonne dès la 1re image. Mêmes règles qu'avant pour les riders verrouillés.
- Cause 2 : le modèle de menu d'un alias (Jicchi, Nick, Kelly, Boss en noir) est lu sur le CD dans l'unique tampon
  MENU_BUF (0x801C2000, 63 Ko : pas de place pour les trois) ; pendant la lecture (~11 images), `mdl` de crew montrait
  le modèle de base (Cindy pour Kelly, Jin pour Nick, Yaggi pour Jicchi). Correction : le modèle 3D de l'écran
  (0x800627F8 `jal func_80064BC4` de sel_drawBoarderInfo) passe par `rdraw`, qui ne le dessine pas tant que
  crew.PENDING est non nul ; portrait, nom et barres sont déjà ceux du rider choisi, le modèle apparaît dès qu'il est lu
  (tout de suite si l'alias est déjà dans le tampon) ; X est ignoré pendant la lecture (WEAR montrerait le modèle de
  base). Limite : un seul tampon, donc quelques images sans modèle au premier passage sur un alias.
- Code : `rpad` + `rcase` dans 0x80064300..0x800643D4, `rstep` + `rnav` + `rdraw` dans 0x80064514..0x8006476C (début
  de la présentation func_80064300, morte avec ce mod ; mots de crew et de max évités). Sans crew : Haut / Bas ne font
  rien, `rstep` et `rdraw` se comportent comme le jeu.
- Vérifié dans le portage (`--shot` à chaque image) : 22 passages (Jicchi, Nick, Kelly par la gauche, la droite, le haut
  et le bas, aller et retour) : aucune image ne montre un autre rider que celui du portrait ; sons de curseur comptés
  (key on du SPU, `--trace`) : Haut / Bas 5 → 1, Gauche / Droite 1 ; sans crew, Haut / Bas sans effet ; X pendant la
  lecture ignoré, accepté ensuite. JS = Python. Paquet : seules les ops de `ridersel` régénérées.
- Vu en même temps, pas changé : « BOARDWEAR » (le graffiti WEAR posé sur BOARDER) est l'écran d'origine (mêmes
  images avec le disque non modifié) ; le portrait qui se déplace entre BOARDER et WEAR vient du 16:9 recomposé du
  portage (`port/src/large.c` : le groupe du portrait, collé au bord, suit le nouveau bord ; sur WEAR, « PANTS » le
  relie au titre et le groupe large reste au centre), pas du Remix (rien dans la PS1 ni sur Batocera).

v95 : **planches en groupes** (mod `boardlist` refait, même bit 22 ;
`remix/boardlist.py`). Le propriétaire n'aimait pas la liste 2D de la v88 (texte, une petite planche, plus de stats).
L'écran BOARD reprend la mise en page et les routines du carrousel d'origine (func_8006B2D0, désassemblé) : bannière
du style et ses flèches (func_80070450 en 0x68, 0x40 ; func_8005C490 en 0x50 / 0xE0, 0x44, pas en mode 7),
étiquettes TYPE-n du jeu (func_8007021C, x 0x80, y 0x72 + 22 n ; 10 = choisie, 11 = non), ORIGINAL pour la planche
perso (func_80070704, y 0x5C) et « MAX » (msp du mod max, 0x8001B790) sous la dernière ligne. **Un groupe par style** :
Gauche / Droite (comme le jeu, son 2), en gardant le genre de la ligne (SPECIAL absente : TYPE-3 ; perso absente :
TYPE-1). **Toutes les planches dessinées** à gauche de leur étiquette, avec leur image du jeu déjà en VRAM (BOARD.DAT,
128 x 64 en 8 bits ; POLY_FT4 80 x 20, la choisie 100 x 25 en pleine lumière, les autres à 0x48). **Stats** de la
planche choisie avec les routines et les tables du jeu (remplies par le jeu à l'exécution) : étiquettes MAXSPEED /
RESPONSE / STABILITY (func_8005CC78, ids D_8007D048, places D_8007D098 = 220, 112 / 158 / 204) et barres en
dégradé (func_8005C6F4, couleurs D_8007D0A4) de 9 x valeur (D_8007D050 + style x 24 + type x 6 + 2 n), pleines tout
de suite comme les barres de `ridersel` ; MAX : 10 partout. **Deux faces** : lignes 0..31 de l'image = dessus,
32..63 = dessous ; toutes les 2 s (VSync(-1) 0x8003BE30 ; 100 VBlank, 120 si GPUSTAT bit 20 = 0) toutes les planches
se retournent : la hauteur se referme et se rouvre sur l'autre face en 8 VBlank, et « TOP » / « BOTTOM » s'écrit
sous les planches (police 1 surlignée). Choix retenu plutôt qu'une planche qui tourne en 3D : sans GTE ni matrice ni
modèle, une seule POLY_FT4 par planche, lisible sur une télé, et les deux faces de toutes les planches à la fois.
L1 / R1 : motif (6 du style pour TYPE-1..3, communs comme sur l'écran DESIGN ; 21 pour MAX comme le mod max ; son 3),
indication « L1 R1 : DESIGN ». Haut / Bas : son 1 ; X : son 4 ; Triangle / Rond : son 5.
**Ligne MAX** (absente en v88) : si le mod max est en place et actif (0x8006B68C n'est pas revenu à `jal
func_8005CC78`, l'écran REMIX le remet en coupant max), joueur 1 seulement ; son drapeau FLAGB est lu dans le code de
max (2e mot de ovh 0x80028160 = `lw t0, FLAGB(at)`, at = 0x80030000 ; 0x80028320 dans le paquet actuel). X écrit
FLAGB = 1 sur MAX, 0 ailleurs ; planche MAX = SPECIAL du style si permise, sinon TYPE-3 (comme la ligne MAX d'origine).
Code : 695 mots dans les deux fonctions mortes, posés automatiquement dans les 29 trous entre les 37 mots qu'écrivent
max et special (`boardlist.place` : un `j` + `nop` relie deux morceaux, jamais entre un saut et son créneau) ; données
(3 chaînes) à 0x8006E65C. Mémoire : rien d'autre que le cadre de pile de blist (0xA8 octets).
Vérifié dans le portage (`natif/cb2native.exe`) et dans Beetle PSX (`tools/dev/lr.py` avec `emu/mednafen_psx_libretro.dll`,
le .chd directement) : trois groupes, dessus / dessous en alternance (100 images), retournement, stats à chaque
Haut / Bas, MAX (FLAGB = 1, planche 3, motif choisi par R1), planche perso (ORIGINAL, poke de 0x80057452 / 54 ; image du
slot 23 non vérifiée faute de vraie planche perso sur la carte), mode 7 (un seul style, pas de flèches), sans max ni
special avec SPECIAL verrouillées (TYPE-1..3 seulement). JS = Python (paquet : seules les ops de `boardlist` et la
liste des mods reprises du paquet reconstruit sous Windows ; VERSION inchangée).

v96 : **Noms des figures en course** (mod `tricknames`, `remix/tricknames.py`). Dans la démo, le jeu écrit sous le rider
le nom de chaque figure (« 360 Melancholy », « Fakie to BackFlip Indy Grab »…) ; le mod le fait pour le joueur.
Mécanisme : chaque overlay de course a nameOf(enregistrement de 52 octets, tampon, partie) et
drawTrickName(ot, enregistrement, &compteur, on, 100) (deux lignes en fondu pendant 100 images ; compteur à -1 = rien,
mis à 0 quand un saut est noté). La routine du HUD de chaque rider (FREE func_8005EEB0) n'appelle le dessin que si un
halfword de l'overlay, NAMES, est non nul (FREE 0x8005EFC4 : lui / lh 0x800A2CB8 / beq). NAMES est posé par la
préparation de la course (FREE func_800630EC, 0x80063150) : -1 pour la démo (son argument a2, aussi le replay d'après
course), sinon -(halfword 0x8005744E != 0), un drapeau de débogage ; une touche de débogage (func_8005C1C8) inverse
NAMES quand R2 est pressé si 0x8005744E est non nul.
Le mod (ops `w` seulement, mots d'origine vérifiés, aucun code nouveau) : dans l'init, les six mots qui lisent
0x8005744E lisent l'interrupteur (lui v0, 0x8005 / lhu v0, 0x7440(v0) / nop / andi v0, 0x1000 / nop / sltiu v0, 1 ;
le j / subu du jeu suivent) ; dans la touche, le beq v0, zero devient b (R2, le boost, n'inverse plus les noms).
Sites (INIT, TOUCHE) : SBC1 0x80062C94 / 0x8005C5C8, FREE 0x80063158 / 0x8005C804, HP 0x800629D8 / 0x8005C5C4,
COMB 0x8006383C / 0x8005C724 ; 20 ops. Pas le Big Air : le Master (TM) a sa case de figure, le Contest (OMT, même code
que FREE) écrit le nom de chaque saut dans son panneau de classement. Pas SBC2, BP ni VS (course à deux, écran
partagé) : nameOf et drawTrickName y existent mais ne sont jamais appelés (le Remix réutilise leur place pour le radar
dans SBC2 et crewrank dans BP).
Interrupteur : bit 12 de 0x80057440 (bit à 1 = coupé ; une nouvelle partie y met 15 : noms allumés par défaut),
ligne 35 de l'écran REMIX (TRICK NAMES, onglet GAME). Code de configuration : `tricknames` est le bit 24 des mods,
d'où une **version 3** du code (4 octets de mods) en Python (`encode_config` / `decode_config`) et en JS (`seed.js`) ;
les versions 1 et 2 restent lues. Effet de bord corrigé : 0x8005744E n'est pas « jamais lu » (note de la v81) : il
porte REAR_RT (vue arrière coupée), donc sans ce mod un mode à REAR VIEW coupée montrait déjà les noms, et R2 les
basculait. Avec le mod, c'est l'interrupteur qui décide, dans tous les modes.
Vérifié dans le portage : « Indy Grab » en Free Style, « BackSide Indy Grab » au Half-pipe, sous le rider (le
compteur de vitesse et les notes ne sont pas touchés) ; interrupteur coupé : rien ; drapeau de débogage + R2 : le nom
reste. Beetle PSX : démo du disque Remix inchangée (« 360 Melancholy »). JS = Python vérifié.

v97 : **Musique de l'écran BOARDER sur Jicchi / Nick / Kelly** (mod `crew`, et une touche de `ridersel`). Retour du
propriétaire : « la musique saccade puis redémarre depuis le début » en passant sur un alias.
- Mesuré avant (disque v96 du propriétaire, Beetle PSX, audio corrélé avec la piste 3 du disque) : chaque alias croisé
  lisait son modèle de menu sur le CD : musique coupée 1 à 1,5 s (pause v72, lecture, reprise), reprise **au bon
  endroit** dans Beetle comme dans le portage (pas de redémarrage reproduit ici). Trois défauts trouvés : (1) passer
  Jicchi → Nick → Kelly coupait la musique à chaque alias croisé, même sans s'y arrêter ; (2) le chargeur du jeu
  remplace puis efface le rappel CD de la musique (CdReadyCallback 0x80050188 : 0x800175A8 → 0x80014110 → 0) : après
  le premier alias, la fin de la piste n'était plus rebouclée (le CD enchaînait sur la piste 4) ; (3) le rappel de la
  musique restait branché pendant la pause : ses propres CdControl (Nop, GetlocP) en pleine interruption, et sa
  position de secours = **début de la piste** si GetlocP échoue (0x800175A8, branche état 6) : seul chemin du code
  qui fait repartir la musique du début, selon le minutage de l'émulateur ou de la console (Batocera :
  pcsx_rearmed, non testé ici) ; (4) sortir de l'écran pendant la lecture laissait le hub sans musique.
- Correction : `mreq` ne lit plus tout de suite : PENDING = alias | WAIT << 8 (WAIT = 6 pas de `mpoll`, environ
  0,25 s : l'écran tourne à 25 images/s), `mpoll` décompte et lance la lecture (`mstart`) si le curseur est resté sur
  l'alias ; `mcan` oublie la demande si le curseur part (rider ordinaire ou modèle déjà dans le tampon). Pendant une
  lecture en cours (musique déjà en pause), une nouvelle demande part tout de suite, comme avant. `mstart` débranche
  le rappel de la musique (CdReadyCallback(0)) avant la pause du jeu (func_800173F0) ; `mpoll` le rebranche
  (0x800175A8) après la reprise (func_800174F8). `ridersel` : Rond et Triangle ignorés tant que PENDING est non nul,
  comme X (masque 0xff8f au lieu de 0xffbf dans `rpad`). Code : routines `mreq`, `mstart`, `mcan`, `mpoll` / `mpq`
  replacées par `place` dans les fonctions mortes de l'exe (512 octets libres après) ; le tableau de l'écran REMIX
  (`options`) est régénéré (il recopie les mots d'accroche de crew).
- Vérifié dans Beetle PSX (disque de test complet, même liste de mods que le code CB2-0FZF-QZR1-HG) : traverser toute
  la rangée (9 x Droite puis 9 x Gauche, une pression toutes les 8 images) : **aucune** coupure, piste continue
  7,7 → 12,7 s ; s'arrêter sur Nick : une coupure de ~1,2 s, reprise à 8,59 s pour 8,5 s à la pause ; fin de piste
  forcée après une lecture : la piste 3 repart à 0 (avant : piste 4) ; Rond / Triangle pendant la lecture ignorés,
  X ensuite → WEAR. Portage (`natif/cb2native.exe`, même disque) : 9 x Droite sans aucune commande CD, Bas sur un
  alias : une lecture, coupure ~0,2 s, piste continue. JS = Python (paquet : ops `w` de crew, options et ridersel
  reprises du paquet reconstruit sous Windows, lettres de crew gardées ; VERSION inchangée).

v98 : **Corrections de la recette du 6 décembre** (`recette/remix.md`, rapports des testeurs).
- **Écran REMIX, avertissements** (`options`) : les notes d'UNLOCK EVERYTHING et de WIDESCREEN 16:9 s'écrivaient sans
  fond à y 64..100, sur les trois dernières lignes de l'onglet GAME (11 lignes depuis TRICK NAMES). Elles sont
  maintenant dans un panneau noir à bord doré (`dwn`, deux TILE ; `NOTE_BOX` = x -142, y 27, 284 x 56) posé sur les
  lignes 6 à 9 de l'onglet, liées avant la liste dans la table d'ordre (donc dessinées par-dessus) : la ligne du curseur
  reste visible (16:9 = ligne 5, UNLOCK = ligne 10). X encore sur UNLOCK débloque toujours (vérifié : 0x80057438 = 0x80040000).
- **LIVE HALF PIPE MARKS** (`options`) : le « - » de la police du menu est dessiné en haut de la case ; la ligne s'écrit
  sans tiret.
- **SIGNATURE ON TITLE SCREEN** (`options`, `sgn`) : `sgn` testait un seul pixel (x 93 de la ligne 229), calculé avec la
  police telle que rendue là où `options` était construit ; la signature du paquet (rendue ailleurs) commence en x 96 :
  `sgn` voyait « pas de signature » et ne l'enlevait jamais. Maintenant il regarde une boîte (`SIGN_BOX` : x 64..255,
  y 226..241 ; noire dans l'image du jeu) : signée = un pixel diffère du pixel à gauche de sa ligne ; coupée : la boîte
  est sauvée (2 x 3 Ko à 0x801E4000) puis vidée ; rallumée : restaurée. `options.check_sign_box` vérifie à la
  construction que les ops `sign` du paquet tombent dans la boîte et que la boîte d'origine est unie. Vérifié dans
  Beetle PSX : OFF → titre sans signature (0 pixel clair), ON → signature revenue.
- **skipq : START RANK** : l'écran « 2nd STAGE » lit `0x80057460` (place de la qualification, voir
  `docs/competition.md`), que seule une qualification jouée écrit ; `skq` y met maintenant 3 : « START RANK 4th », comme
  la place de départ (vérifié : 4TH au départ). Ops de `skq` régénérées par `skipq.skip_ops` (avant : celles du paquet v25).
- **Télé de l'écran des modes** (ops de `hardmirror`, calculées par `touches.tv_hint_ops`) : « MIRRORR1+ » (l'image
  du jeu n'a qu'un pixel entre MIRROR et R1) : « R1+ » et son bouton décalés de 3 pixels ; « H+M L1+R1+X » (v17 :
  rectangles des bulles HARD / MIRROR copiés depuis u 0x50 + 2, 75 pixels de large, bord gauche caché par le coin
  arrondi de la télé, le M avec le I de MIRROR, le R sans sa jambe gauche) refait lettre par lettre : l'encre de chaque
  lettre (gris 0, 4..8 dans ses colonnes) et son contour, posées à un contour d'écart comme dans les mots du jeu, en
  suivant la pente des bulles, depuis u 0x50 + 6 jusqu'à 0x50 + 75. Toujours des `px4` (rangées de pixels copiées de
  l'image du joueur, aucune donnée du jeu), appliqués après `touches` (sa Croix bleue est recopiée). `remix.HM_LABEL`
  (ancien générateur) n'est plus celui du paquet.
- **Modèle de Jicchi / Nick / Kelly** (`crew`, `mstart`) : mesuré dans Beetle PSX (Bas sur Nick, images à 50 Hz) :
  demande à l'image 5, fin de l'attente anti-traversée (WAIT = 6 pas, 10 images) à 15, lecture demandée à 22, premier
  secteur à 45, 32 secteurs lus à 56, modèle visible à 60 ; musique coupée 1,27 s. Le délai vient surtout du CD de
  l'émulateur : ~23 images entre la commande de lecture et le premier secteur (19 si le modèle était au bout de la
  piste de données, près de la musique : le déplacer ne vaudrait pas le risque), puis 2x (3 secteurs par image).
  Gagné : `mstart` met le mode données (CdlSetmode) **avant** la pause de la musique (avant : après, et l'acquittement
  de Setmode attendait la fin de la pause, 5 images) : lecture demandée à 17, modèle visible à 56, musique coupée
  1,19 s et reprise au même endroit (corrélation avec un enregistrement sans alias : la reprise correspond à 0,37 s, le
  point de coupure). WAIT gardé à 6 : à 5, des appuis toutes les 10 images sur la rangée lanceraient des lectures.
  Traversée (Bas puis 9 x Droite, 9 x Gauche, un appui toutes les 8 images) : aucune autre coupure.
- Paquet : ops de `hardmirror`, `skipq`, `options` et les 2 mots changés de `crew` repris de la reconstruction sous
  Windows (lettres de `crew`, `max`, `sign` gardées) ; `options` recalculé sur ce paquet. JS = Python vérifié.
  Captures avant / après : `recette/remix/0N_*_v98.png`.

v99 : **Voix de Jicchi, Nick et Kelly, pour de bon** (`crew`). Les crochets `apitch` de la v55 changeaient la hauteur
de la voix 22 des overlays de course : le bruit du vent, pas le rider (les alias gardaient la voix de leur rider de
base). Les cris du rider (`free_say` et les autres → `cmdq_add_bank1(0x10000, n)`) partent sur la voix SPU 16 par la file
de sons de l'exe (`cmdq_process`, 0x80016B78), à la hauteur commune du jeu de sons `SFX_PITCH` (0x80058300 ; 0x22D =
6 kHz). Son `lui v1, 0x8006` / `lhu v1, -0x7D00(v1)` (`VOICE_AT` = 0x80016CF8) devient `jal vp16` / `nop` : `vp16` rend
`SFX_PITCH`, multipliée par le facteur 4.12 de `VPITCH` (DATA + 0xAC : Jicchi 3756, Nick 3251, Kelly 4871, soit -1,5,
-4 et +3 demi-tons) seulement pour la voix 16 seule, quand l'alias est le rider choisi (`BASEV[alias]` = g_rider) dans
un mode permis (`MODESV`). Les crochets des 6 overlays sont retirés (le vent retrouve sa hauteur).
- Mesuré dans le portage (journal SPU temporaire, riders choisis à l'écran BOARDER) : voix 16 à 0x1FE (Jicchi), 0x1BA
  (Nick), 0x296 (Kelly), 0x22D pour Yaggi, Jin, Cindy ; bruitages (0x5CE), commentateur, vent, voix 21 et 23 inchangés.
- **Table des interrupteurs** (`options` : `toggles.ops(pkg)`) recalculée après le déplacement des routines de `crew` :
  avec l'ancienne, l'écran REMIX réécrivait à chaque scène de mauvais `jal` à 0x8001D55C / 0x8001D644 / 0x8001D938
  (Jin et Nick : plantage au chargement d'une course, lecture à l'adresse 5 depuis 0x800204EC ; Jicchi et Kelly : veste
  d'une autre couleur en course). **À refaire après chaque changement des ops `w` d'un mod de `toggles.BITS`.**
- Constaté : en course, Jicchi a la planche de sa propre texture (lignes 192..255), quelle que soit la planche choisie
  à l'écran BOARD.
- Paquet : ops de `crew` reprises de la reconstruction sous Windows (ops `b`, lettres, gardées du paquet), début de
  `options` (padto, bloc des interrupteurs, mot du tas) recalculé, le reste de `options` gardé.

v100 : **Planches en mosaïque** (mod `boardlist`, même bit 22). Retour du propriétaire sur la v95 (« je t'ai dit d'avoir
une mosaïque plutôt ») : l'écran BOARD montre toutes les planches en même temps, une colonne par style (FREE STYLE,
ALL-AROUND, ALPINE ; x 8 + 64 × style), une ligne par genre (y 98 + 20 × genre : planche perso, TYPE-1..3, SPECIAL,
MAX ; une case n'existe que si la planche est permise, `mkrows` par colonne). Cases de 56 × 14, la survolée 66 × 18 et
pleine lumière (0x808080 ; les autres 0x404040). En haut à droite : la bannière du style survolé (func_80070450) et
l'étiquette du jeu de la planche (TYPE-n / SPECIAL, planche perso, MAX de msp) au-dessus de ses stats. Gauche / Droite
change de colonne en gardant le genre (`findk`), Haut / Bas parcourt la colonne ; Half-pipe (mode 7) : une seule
colonne. Le motif (L1 / R1) est commun aux trois TYPE d'un style, comme dans le jeu : leurs trois cases ont la même
image.
- Boucle des colonnes (`col` / `coln`, colonne courante à COL = 0x64(sp), style survolé gardé à CUR = 0x60(sp)) autour
  de la boucle des lignes ; ROWS est refait pour le style survolé avant l'étiquette et les stats.
- Piège : `lbu t7, ROWS(t0)` suivi d'un `sll` sur t7 (délai de chargement du R3000) : seule la 1re case avait le bon y,
  les autres prenaient l'ancien t7 (une adresse de primitive). `nop` ajouté. Et un état sauvegardé pris dans le hub
  garde l'overlay du menu (0x8006B2D0) déjà chargé : refaire l'état après chaque changement du code.
- Vérifié dans le portage : Free Style (déplacements dans les 4 sens, MAX, SPECIAL, X valide : le hub montre ALL / SP),
  Half-pipe (une colonne). Non vérifié : la case de la planche perso (carte sans planche perso).

v101 : **Numéro de version sur l'écran titre** (demandé par le propriétaire, pour savoir quel Remix tourne). « v101 »
en petit (Liberation Sans 8, gris 130), aligné à droite à x 312, y 242 de l'image du titre (CB2T1E/CB2T2E.FBD), dessiné
avec la signature (`title.sign`, ops `sign` / `sign_r`, appliqués avec n'importe quel mod) depuis `remix/VERSION` au
moment du paquet. Hors de `options.SIGN_BOX` : il reste quand l'interrupteur SIGNATURE ON TITLE SCREEN est coupé.
- **À chaque nouvelle version : refaire les ops `sign` et `sign_r`** après avoir monté `remix/VERSION`
  (`titlesign.ops(disc, pkg)` ; `build_package.py` le fait, et sous Windows ne reprendre que ces deux-là en plus des
  mods modifiés). Le champ `version` du paquet reste 26.

v102 : **Pas de barre de boost dans la démo** (`radar` / `boost`, demande du propriétaire). Le mot d'état de la boucle de
course (`P['phase']`, déjà lu depuis la v71 pour le replay = 6) vaut 8 pendant la démo (mesuré dans FREE, 0x8009E230 ;
2 en course) : `bmain` sort aussi sur 8 (ni barre, ni traînée, ni boost). Même test dans les images SBC2 et VS (leur
démo, s'il y en a, n'a pas été vue). Paquet : seules les ops `w` des images de `boost` (SBC1, SBC2, FREE, VS) changent
(2 mots de plus par image). Vérifié dans le portage : démo sans barre, course Free Style avec la barre.

v103 : **Musique continue sur Jicchi / Nick / Kelly** (`crew`, demande du propriétaire : « y'a quand même une coupure
musicale brève à la sélection de J N ou K, faut que ce soit fluide »). Depuis la v97, le modèle d'un alias était lu sur
le CD quand le curseur restait sur lui : la lecture de données arrêtait la musique CD-DA un instant. Les modèles 1..3
(Jicchi, Nick, Kelly) sont maintenant gardés **en RAM son** : plus aucune lecture du CD à la sélection.
- Modèles compressés (LZSS) : l'op `crewmenu` prend un paramètre `lz` {size, span, magic} (`modular.lzss` / `lz_blob`,
  les mêmes `d.lzss` / `d.lzBlob` dans `disc.js`). Format : octet de drapeaux lu bit 0 d'abord (1 = littéral), copie =
  u16 `(distance - 1) << 4 | (longueur - 3)`, distance 1..4096, longueur 3..18 ; compression gloutonne. Le bloc = les
  données, des zéros, puis le mot `'CRWZ' + k` (0x5A575243 + k) en dernier ; tailles arrondies à 64 (30 976, 30 656,
  31 616, 31 552, 33 280 octets au lieu de 64 Ko), écrites comme tailles des entrées ENT2 (emplacements du disque
  inchangés). Décodage en place : le bloc finit à MENU_BUF + 0x10000, le modèle sort à MENU_BUF ; `lz_blob` vérifie que
  la sortie ne rattrape jamais les données pas encore lues.
- `mpre` (crochet à 0x8005AF5C de MAIN_SEL, à la place de son `jal` MUSIC, une fois ses banques de sons en RAM son) :
  un bloc du tas (malloc, rendu aussitôt), les 3 blocs lus l'un après l'autre (file du CD, QPOLL jusqu'au mot de fin),
  chacun envoyé en RAM son (SpuSetTransferStartAddr + SpuWritePartly) à 0x68000 + (k - 1) × 0x8000 (libre de 0x62800 à
  0x7FFF0), puis MUSIC comme avant.
- Sélection (`mstart`, k ≤ 3) : `mspu` relit le bloc par DMA (RAM son -> RAM, `_spu_t` adresse / sens / départ,
  SpuIsTransferCompleted), vérifie son mot de fin et le décode (`mdec` / `lzd`) : rien en attente, la musique continue,
  `mpoll` montre le modèle tout de suite (`mpsh`, comme `mpq` après une lecture du CD). Sinon (Boss en noir, 2e tenue de
  Cindy, ou bloc absent) : lecture du CD comme avant, mais d'un bloc deux fois plus petit (coupure plus courte).
- Pièges : (1) `lw ra` suivi de `jr ra` (délai de chargement du R3000) dans `mspu` : retour à l'ancien `ra` dès que
  `mspu` appelait une fonction, plantage dans Beetle PSX et le portage ; `nop` ajouté. (2) SpuIsTransferCompleted(1)
  rend la main au premier événement « DMA finie » : le jeu en laisse un en attente, chaque attente finissait donc un
  transfert trop tôt (dans `mpre`, le mot de fin du bloc suivant effacé dans les données du précédent : 4 octets faux
  dans Jicchi ; dans `mspu`, le mot de fin pas encore arrivé, repli sur le CD). `mpre` (une fois) et `mspu` le prennent
  d'abord avec SpuIsTransferCompleted(0), le drapeau « fini » remis à 0.
- Place : 9 petites zones mortes de plus (vérifiées sans appel ni pointeur), `mpoll` coupé en deux blocs, `place()`
  mémorise les échecs (placement en ~30 s). Table des interrupteurs d'`options` recalculée.
- Vérifié dans Beetle PSX depuis le démarrage : BOARDER, tous les riders (J / N / K depuis la RAM son, aucun silence dans
  l'enregistrement ; Boss en noir depuis le CD : 1,1 s), WEAR (2e tenue de Nick), retour au hub puis BOARDER de nouveau,
  Free Style 2P (joueur 1). Portage : tous les riders, aucune coupure sur J / N / K (Boss en noir : 0,15 s). JS = Python.
  Non vérifié : le joueur 2 qui choisit un alias en 2P.

v104 : **La barre de boost baisse quand on chute** (`radar` / `boost`, demande du propriétaire : « quand on se viande,
faudrait que la barre de boost tombe un peu »). Une chute du rider se lit dans sa structure : d'abord le vacillement
(+0x740 compte de -30 environ jusqu'à 0, une image de jeu à la fois), puis la chute elle-même (+0x738 = 1, environ
40 images de jeu, ~1,5 s, le rider glisse au sol), puis +0x738 revient à 0 quand il est relevé. `bmain` retire `DRAIN`
(3) à la jauge à chaque image où +0x738 n'est pas nul : une chute coûte ~105 sur 480 (environ un cinquième de la barre
), la barre descend à l'écran pendant la chute ; une chute plus longue coûte un peu plus. Place : l'image SBC2
était pleine (4 mots de trop) ; la baisse tient en 7 instructions et 3 créneaux de retard du début de `bmain` sont
remplis (instruction suivante, sans effet quand le saut va à `bout`). Paquet : seules les ops `w` des images de
`boost` (SBC1, SBC2, FREE, VS) changent. Vérifié dans le portage (Free Style) : chute forcée (+0x740 = 2), jauge 480 →
375 ; chute naturelle contre un mur, jauge 73 → 0 ; jauge inchangée hors des chutes.

v105 : **Planches en tableau** (mod `boardlist`, même bit 22). Retour du propriétaire sur la mosaïque de la v100 (« c'est
pas clair là […] je verrais bien un tableau », colonnes FreeStyle / All Around / Alpine, lignes type 1, type 2, type 3,
Special, Max ; « ensuite on choisit le design, et là tu fais une mosaïque de planches qui tournent »). L'écran BOARD a
maintenant deux étapes :
- **Tableau** style × type : en-têtes FREESTYLE / ALL AROUND / ALPINE (police 1, centres x 112 + 82 × style, y 67),
  étiquettes du jeu à gauche (x 6 : func_8007021C TYPE-n / SPECIAL, func_80070704 ORIGINAL en 1re ligne si la planche
  perso existe, msp du mod max pour MAX ; « choisie » sur la ligne du curseur), lignes à y 79 + 21 × rang. Chaque case
  montre ses trois stats en petites barres empilées (MAXSPEED cyan, RESPONSE vert, STABILITY rouge ; TILE de 3 px,
  7 px par point sur un fond sombre de 70 px ; pleine couleur dans la case du curseur, moitié ailleurs) ; cadre jaune
  (4 TILE) autour de la case du curseur ; SPECIAL verrouillée = « LOCKED ». En haut, la bannière du style
  (func_80070450) et l'étiquette du genre de la case ; en bas, ses stats en grand avec les routines du jeu
  (func_8005CC78 + func_8005C6F4, x 18 + 100 n, y 215). Haut / Bas, Gauche / Droite comme en v100 (genre gardé, Half-pipe
  sur une colonne) ; X ouvre le design (son 4), Triangle / Rond annule (son 5). Le motif n'est plus choisi par L1 / R1.
- **Design** : mosaïque de tous les motifs de la case (TYPE-1..3 : les 6 du style, 2 × 3 en 128 × 32 ; MAX : les 21,
  3 × 7 en 88 × 22 ; SPECIAL et planche perso : le motif seul en 192 × 48), qui **tournent sur leur longueur** : une
  POLY_FT4 par planche, demi-hauteur × cos (table COS de 33 octets, 64 cos(2πk/128), un tour en 128 VBlank, décalé de
  6 VBlank d'une planche à l'autre) ; demi-hauteur négative = face du dessous (lignes 32..63 de l'image), à l'envers,
  par les sommets eux-mêmes. Le curseur part du motif actuel, la planche du curseur est plus grande (+12 × +4) et pleine
  lumière (0x808080, les autres 0x404040). Flèches en boucle (Haut / Bas d'une ligne, Gauche / Droite d'une planche,
  son 3), X valide planche et motif (mêmes règles qu'avant, drapeau MAX compris), Triangle / Rond revient au tableau.
- Code : 1 125 mots (étape PH = 0x68(sp), cadre de pile 0xB0), feuilles `tile`, `quad`, `link` (chaîne une primitive en
  tête de l'entrée 10 de l'OT, longueur << 24 dans t8), `cosv`, `glab` (étiquette du jeu d'un genre, ra gardé dans le
  cadre) ; données 124 octets (4 chaînes, COS, 3 mises en page). Toujours dans les deux fonctions mortes, entre les mots
  de max et special.
- Pièges : diviser une couleur de TILE par 2 avec son code (0x60 → 0x30 = POLY_F3) cassait tout l'écran : couleur
  divisée seule, code ajouté après. Le paramètre « surligné » de la police 1 ne change rien de visible, et un trait
  sous l'en-tête passe sous le bas des lettres : la colonne du curseur est montrée par le cadre et la bannière.
- Banc d'essai rapide : état Beetle pris dans le hub *avant* d'ouvrir BOARD (le code de blist n'a jamais tourné, rien
  dans le cache d'instructions), puis ops de `boardlist` écrites en RAM (`lr.ram_write`) : quelques secondes par essai.
- Vérifié dans Beetle PSX sur le .chd v105 fait par le patcheur PC (configuration par défaut), depuis le démarrage :
  « v105 » sur l'écran titre ; tableau, déplacements dans les 4 sens (bouclages), mosaïques à 6 et 21 motifs, retour,
  validation TYPE (ALPINE TYPE-2 motif 15 : hub « ALP t-2 »), MAX (planche 3 ou 7 + motif, hub « SP »), SPECIAL (3 / 18),
  annulation (rien changé), puis course Free Style lancée. Par écriture en RAM : planche perso (ligne ORIGINAL dans la
  seule colonne de son style), SPECIAL verrouillées (LOCKED), sans le mod max (pas de ligne MAX), Half-pipe (une
  colonne). Non vérifié : la texture d'une vraie planche perso (carte sans planche perso), le 2 joueurs.

v106 : **Boost : gain selon la figure, moins pour une figure répétée, et un son au départ** (`radar` / `boost`, demandes
du propriétaire : « placer un shuffle c'est plus compliqué, ça devrait donner plus. faut que ce soit comme tony hawks !
et pas abuser de tjs la même figure » ; « un petit son de boost aussi quand on l'active »).
- Le jeu note chaque saut à la réception dans une fiche du rider (+2132 en FREE et VS, +2140 en SBC2 ; 52 octets) :
  +4 points de la figure (table TRICK_POINTS, 50 à 150 : L1 seul 50, deux touches 80-100, trois touches 125-150),
  +5 la figure enchaînée (1,5 fois ses points), +10 / +12 points des rotations (avant / de côté), +28 le rang k de la
  figure dans la table du rider (-1 : aucune). La fiche reste lisible après la réception (vérifié : 10 images plus
  tard, au moment où `bmain` crédite la jauge).
- Gain à la réception = images en l'air (+1 par image, comme avant ; les +2 « figure en cours » et +1 « touche
  tenue » de la v43 sont retirés) + BONUS (25, saut de 15 images ou plus) + points des deux figures + un quart des
  points de rotation. Rien de la fiche après une chute (+0x738 non nul).
- Répétition : HISTW (0x801F3FF4, mot libre ; partagé entre les deux joueurs en VS) garde les 4 dernières figures
  (k + 1, un octet chacune, la plus récente en bas) ; les points des figures sont divisés par deux pour chaque
  présence de la même figure parmi les 4 dernières. Remis à 0 au départ d'une course (`breset`).
- Son : quand R2 lance un boost qui ne tournait pas (BFR à 0 : aucun boost depuis TRAILF images), `bmain` appelle la
  file des sons du jeu, cmdq_add(3, rider + 18719 / 18727 en SBC2) : le bruit de la planche au départ d'un saut.
- Place : l'image commence maintenant à 0x801F30B0, juste après l'aide de `snowtod` (0x801F3000..0x801F30B0, vérifié
  par une assertion) au lieu de 0x801F3100 (+20 mots) ; `fill_slots` remplit les créneaux de retard d'un `nop` avec
  l'instruction d'avant quand c'est sans effet (pas de chargement, de saut, de mult / div ni d'accès HI / LO ; pas
  d'étiquette entre les deux ; le saut ne lit pas ce qu'elle écrit, ni le chargement juste avant) : 16 mots de moins
  en SBC2. La boucle d'effacement de l'installeur prend un mot de moins (les grottes de SBC1 manquaient d'un mot).
  SBC2 : 927 mots sur 932 ; FREE 860, VS 863 (sur 884).
- Vérifié dans le portage (Free Style) : saut sans figure +41, L1 +91, L1 déjà fait une fois +66, deux fois +53,
  autres figures dans l'historique +91 ; le son du boost part au premier appui sur R2 (enregistrement avec et sans R2
  comparés). Pas vérifié en Boarder Cross ni à deux joueurs (les offsets de SBC2 et VS ont été lus dans leur code :
  `addiu x, sN, 2140` / `lbu x, 18727(sN)` en SBC2, 2132 / 18719 en VS comme FREE).

v107 : **Mod `nosect` : chrono sans secteurs** (26e mod, bit 25 du code de configuration ; demande du propriétaire :
« un mod où on enlève les sect 1 2 et 3 … c'est trop arcade … on met juste le chrono de base »). En course, le tableau
de bord garde TIME, TOTAL TRICK et le RECORD (TOTAL, TRICK), sans les trois lignes de secteurs ni le record du secteur.
- Le jeu (FREE, lisible dans port/src/game) : le panneau de la course (free_hud_draw_panel 0x80076DDC, genre 0)
  ajoute les sprites 9 (TIME), 5, 6, 7 (SECT1..3, 24 × 8 en x -152, y -87 / -78 / -69) et 10 (TOTAL TRICK), chacun
  par deux `jal` (sprite, DR_MODE) ; la boucle des 3 secteurs de free_drawRaceHud (0x8006CF34) écrit le temps d'un
  secteur passé (`jal` HUD_TIME_SMALL) ou le chrono vide (`jal` HUD_DRAW_TEXT) ; le RECORD (free_hud_draw_kind
  0x80077074) recopie le sprite 5 / 6 / 7 en (60, -90), et free_hud_records (0x80078ED0) écrit le temps du secteur en
  y + 9.
- Le mod : ces `jal` deviennent `nop` (ops `w`, mot d'origine vérifié ; les deux fonctions d'ajout de chaque overlay
  sont contrôlées par leur alternance) : 11 mots dans FREE, SBC1 (1re épreuve de la Compétition), VS, 13 dans COMB
  (la boucle y est deux fois). Les créneaux de retard (arguments, y du libellé) restent sans effet. Aucun autre mod
  n'écrit ces mots.
- Ajouté comme les autres : `remix/nosect.py`, FEATURES / IDS / ordre (`modular.py`, `disc.js`, `seed.js`), textes
  FR / EN (`i18n.js`), `build_package.py`, et dans les jeux de test JS = Python (`jsmods.js`, `pymd5.py`).
- Vérifié dans le portage (Free Style, disque v107) : TIME seul à gauche, RECORD avec TOTAL et TRICK, la barre de
  boost toujours là. Pas vu en 1re épreuve de Compétition ni à deux joueurs (mêmes fonctions, adresses retrouvées
  par motif).

v108 : nos planches à la place de celles du jeu, plus d'éditeur de planches dans le jeu. Demande du propriétaire :
remplacer l'édition du jeu d'origine par l'outil du site ; choix A : une planche se pose sur l'une des 21 places du jeu (style
+ design 1..6, ou la SPECIAL du style) et sert à tous les types de ce style et au MAX.
- BOARD.DAT (/DATA/CHR, identique EU / US, 227 980 octets) : en-tête « TIM* », mot 1 = offset du 1er TIM en mots (43),
  puis les offsets des suivants (en mots) ; 42 TIM. 0-2 : petits 4 bpp (pas des planches). 3-23 : les 21 designs (8 bpp
  128 × 64, CLUT 256 en (768, 491 + k), image en (768 + 64 (k % 4), 64 (k / 4)), k = place : 0-5 FREESTYLE, 6-11 ALL
  AROUND, 12-17 ALPINE, 18-20 SPECIAL). 24-41 : 9 paires de faces 4 bpp 128 × 32 (CLUT 16 en (864, 502) dessus /
  (880, 502) dessous, image (480, 192) / (480, 224)) qui recopient les designs 1-3 de chaque style (paire = style × 3 +
  design). Le contour d'une planche est sa couleur 0x0000 (transparente).
- Les menus ne lisent pas BOARD.DAT : /TITLE/MAIN_SEL.FBD (720 916 octets) est l'image brute de leur VRAM (en-tête
  « FB », rectangle de CLUT vide, image 320, 0, 704 × 512 mots) et contient déjà les 21 designs et leurs CLUT aux mêmes
  places (sauf la SPECIAL ALL AROUND, différente de celle de BOARD.DAT). D'où un premier essai raté : course changée,
  menus d'origine.
- Site (`board.js`) : `placeBoards(dat, [{ slot, rgba }])` réécrit le design (et la paire 4 bpp pour un design 1-3) en
  gardant les texels transparents de la place d'origine ; palette exacte si elle tient (255 couleurs, 15 pour une face),
  sinon médiane + k-moyennes (`quant`) ; noir écrit 0x0400. `placeMenu(fbd, dat, slots)` recopie image et CLUT dans
  MAIN_SEL.FBD. Aller-retour des 21 designs d'origine : pixels identiques. Ni op ni Python : comme les tenues de
  l'atelier, c'est le site qui l'écrit au patch (`placeLaid` d'app.js, aussi pour le Remix US après `applyDelta`).
- Éditeur de planches du site : onglet « Éditeur » avec les 32 modèles de base de BOARD EDIT, lus dans
  /EDIT/DESIGN.FBD (en-tête « FB », 32 CLUT de 256 couleurs en (768, 471), image 8 bpp 512 × 512 = 4 × 8 modèles
  128 × 64, modèle k avec la CLUT k ; pas de contour). Étape « Terminé » : la carte « Dans le jeu (Remix) » ouvre la
  grille des 21 places (clic = poser, ↺ = remettre l'originale) ; les planches posées sont gardées dans le navigateur
  (localStorage `cb2placed`, PNG). La carte « Pour la PlayStation » (carte mémoire) disparaît.
- Portage : export PC avec tEXt `cb2slot` (0..20) dans le PNG de customboards/ ; le portage refait placeBoards /
  placeMenu en C et sert les deux fichiers (sans cb2slot : ancien chemin de la carte mémoire).
- Jeu, mod `boardlist` (session à part, branche sans-bdedit) :
- Écran OPTIONS (MODE_SEL, `func_80064C10`) : grille de deux colonnes, curseur 0 VOLUME, 1 BOARD EDIT, 2 RANKING,
  3 YOUR NAME, 4 AUTO SAVE ; X saute par la table 0x800702C0 (case 1 : l'écran renvoie 2, la boucle de MODE_SEL
  sort alors par `func_8001C6F4`, son seul appel, vraisemblablement le lancement de BDEDIT). L'étiquette n'est plus dessinée : 0x80064EA8 `jal func_80065878` (son seul appel, dans
  `func_80064E5C`, aussi utilisé par l'écran YOUR NAME) -> `nop`. Le curseur (`func_8006617C`, seul appel 0x80064D3C)
  est réécrit à sa place (~50 mots + table de 32 octets en fin de fonction) : mêmes sons et mêmes bits (X -> | 0x8000,
  Triangle / Rond -> | 0x4000), flèches par une table : Droite depuis VOLUME ou RANKING -> YOUR NAME, Gauche depuis
  YOUR NAME -> RANKING, Haut / Bas depuis YOUR NAME -> VOLUME / AUTO SAVE, la colonne de gauche boucle comme avant.
  Cases 1 et 5 de la table de X -> 0x80064C54 (rien). Pas de trou : YOUR NAME reste en face de RANKING (il sert au
  classement), le haut de la colonne de droite est vide comme le bas.
- Tableau BOARD (`blist`, MAIN_SEL) : CST = CTY = -1 dès l'entrée, plus de lecture de 0x80057452 / 0x80057454 ; la
  ligne ORIGINAL et le motif 23 ne sont plus jamais proposés.
- Motif 23 en course : impossible. 0x80057452 est mis à -1 par INIT et seul BDEDIT l'écrivait (recherche des `sh`
  vers 0x7452 dans tous les programmes) ; il n'est pas dans la sauvegarde (0x80057434..0x8005744D) ; MAIN_SEL ne
  charge le modèle 23 que s'il vaut autre chose que -1. Les autres écritures du motif 0x80057410 : le carrousel
  de MAIN_SEL (mort avec boardlist ; type + 18 ou motif du style, jamais 23), INIT et MODE_SEL (0), et une copie
  depuis un tampon dans l'exe (0x800198A8, sans doute l'échange du câble de liaison ; pas étudiée plus loin).
- Vérifié dans Beetle (tous les mods) : OPTIONS sans BOARD EDIT, navigation (12 appuis), VOLUME et YOUR NAME
  s'ouvrent et se referment, Triangle revient à l'écran des modes ; tableau BOARD en Free Style avec une planche
  perso simulée (0x80057452 = 1, 0x80057454 = 2 écrits avant d'ouvrir BOARD) : la v107 montre ORIGINAL dans
  ALL AROUND, la nouvelle version non (Haut depuis TYPE-1 boucle sur MAX) ; planche ALPINE TYPE-3 motif 13 choisie,
  course White Resort lancée.
- Vérifié dans Beetle (tous les mods, disque v108 + BOARD.DAT / MAIN_SEL.FBD réécrits par `placeBoards` /
  `placeMenu`) : « v108 » sur l'écran titre, planche posée dans le hub, dans la mosaïque FREESTYLE, ALL AROUND design 2
  et SPECIAL ALPINE, en course (White Resort) ; tableau sans ligne ORIGINAL. Site : grille, modèles de l'éditeur,
  patch EU et US (secteurs vérifiés avant l'assemblage), cb2slot écrit et relu. Non vérifié : les faces 4 bpp en jeu
  (on ne sait pas encore où le jeu s'en sert), le mode 2 joueurs.

v109 : **écran BOARD retouché**
(mod `boardlist`, même bit 22). Retours du propriétaire sur la v108 : « je préfère les mettre debout », « quand on
choisit une board, toutes nos perso devraient apparaître, et celle du mode board perso aussi », « type 1 2 3 Max c'est
pas la bonne police […] c'est laid l'harmonie », « en MAX […] on s'en fout des 3 colonnes ; ça devrait être le choix en
bas au milieu où c'est marqué Max ».
- Étiquettes des lignes en police 1 (func_8005E784), comme les en-têtes FREESTYLE / ALL AROUND / ALPINE, au lieu des
  images orange du jeu (func_8007021C) : « TYPE 1 », « TYPE 2 », « TYPE 3 », « SPECIAL », x 14, centrées sur la ligne
  (haut des lettres à y - 8 en coordonnées de TILE : y = centre + 3). Couleur de la police : 1 (blanc 127) pour la ligne
  et la colonne du curseur, 0 (gris 76) sinon (le paramètre « surligné » est en fait la couleur : 0 gris, 1 blanc,
  2 sombre, 3..8 teintes, voir main_sel_draw_text). Pas de tiret : dans cette police « - » est un trait en haut, et
  « _ » (trait du milieu) n'a pas de recette hd2d dans le portage, qui le recompose après le chiffre. L'étiquette du
  jeu reste en haut à droite, à côté de la bannière. Lignes à 19 px (21 avant).
- Ligne MAX : une seule case, au milieu du tableau (x de la colonne du milieu, ou de la seule colonne en Half-pipe),
  marquée « MAX » (police 1), cadre gris (TILE 0x606060) quand le curseur n'y est pas, jaune quand il y est. Le style de
  la planche MAX est celui de la colonne d'où l'on vient (bannière) ; Gauche / Droite le changent. Plus d'étiquette MAX
  à gauche.
- Design : la mosaïque propose les 21 places de BOARD.DAT à toutes les cases (TYPE 1..3, SPECIAL, MAX) : une planche
  perso posée (site ou portage, cb2slot) se choisit donc avec n'importe quel style et type. Planches **debout** (image
  tournée d'un quart de tour, spatule en haut) : 3 lignes (styles) × 7 colonnes (designs 1..6, puis la SPECIAL du
  style, 8 px plus loin), 14 × 54 px, et la planche du curseur en grand à droite (44 × 176) ; elles tournent sur leur
  longueur (largeur × cos). Haut / Bas changent de ligne, Gauche / Droite de colonne, en boucle (routine `rc` :
  place -> ligne, colonne). X écrit le motif choisi quel que soit le genre.
- Secret de Bear in the Forest (jeu d'origine, Free Style : frôler 5 sapins précis joue un son et met 0xFFFF dans
  0x80057438 / 0x8005743A ; FREE les recopie au départ dans 0x8005744E / 0x80057450, qui ouvrent Rond + R2 (noms des
  figures) et Rond + L2 (panneau des points TOTAL…LENGTH)) : il écrasait les 32 interrupteurs du Remix, et une carte du
  Remix ouvrait ces panneaux sans le secret. Correctif `bear` (remix/bearsecret.py, appliqué avec n'importe quel mod,
  comme `brand`) : le secret pose le bit 11 de 0x80057440 et FREE recopie ce bit ; REAR_RT passe de 0x8005744E à
  0x80057456 (non sauvegardé, libre) : les REAR VIEW de l'écran REMIX n'avaient plus d'effet en course depuis la v81.
- Code : 1 130 mots (1 111 avant), données 112 octets (les 3 mises en page sont parties, 5 chaînes de plus).
- La planche du mode board perso (BOARD EDIT, gardée sur la carte mémoire, motif 23 : le jeu en garde la palette et
  l'image à 0x801F1E00 / 0x801F2000, là où le Remix copie le bloc des interrupteurs) passe par une des 21 places
  (choix du propriétaire : « Oui, sur une place ») : le portage la pose au démarrage (planche_carte_place=, design 6
  de son style par défaut) et l'éditeur de planches du site la lit sur une carte (.mcd .mcr .gme .vmp .mcs…, bouton
  « Planche de ma carte mémoire », rien d'envoyé) pour l'exporter avec sa place (board.js Board.cardFrom).
- `touches` : le compteur de rotation des courses (« %4d », demi-tours x 180 pendant une vrille) montrait le bout
  du bouton START redessiné dans la case 0x7F (un demi-disque sombre après le nombre, vu par le propriétaire en Free
  Style) : le 0x7F devient une espace dans les 9 overlays de course (un mot chacun).
- Vérifié dans le portage (cb2native, tous les mods sauf unlock, Free Style) : tableau (HD 16:9 et 1x), MAX au milieu
  (cadre gris puis jaune), mosaïque debout, retour par Triangle, validation ALL AROUND MAX motif 19 (hub « ALL SP »,
  planche SPECIAL ALL AROUND) et ALPINE TYPE 2 motif 14 (hub « ALP t-2 »). Non vérifié : Half-pipe, 2 joueurs, Beetle.

v110 : **son du boost, sapins du secret en bleu, gommette CUSTOM, peau des costumes**
- `radar` (boost) : le propriétaire, « trouve un autre son pour le boost, on dirait qu'on saute » (le son 3 est le
  « pop » de la planche au départ d'un saut). Page d'écoute des sons de la banque 0 jouables en course, choix à
  l'oreille : le son 18 (la montée « power-up » des menus du Free Style) « en l'accélérant », x2. La file de sons
  (cmdq_add, 0x800168EC) joue toujours la banque 0 à 1486 (16 kHz) ; une entrée de genre 1 joue sur la voix 15 à la
  hauteur de son +6, et rien d'autre dans le jeu n'utilise ce genre ni cette voix. `bfix` (exe, 13 mots à 0x80028124,
  fin de la grotte de `rear`, résidente dans toutes les scènes) est appelée juste après cmdq_add : si le son est entré
  (v0 = 0), l'entrée qui vient d'être ajoutée passe au genre 1, hauteur 2 x 1486. L'image du boost gagne un appel
  (a1 chargé dans le délai du jal, cmdq_add ne le lit que plus loin) ; un nop de délai de chargement rempli dans
  `bhist` pour tenir dans les grottes de SBC1 (au mot près).
- `bear` (sapins) : le propriétaire ne trouvait pas les 5 sapins du secret de Bear in the Forest (« les dessiner
  spécifiquement en BLEU ? »). Les sapins sont dans le décor des segments du parcours (12 polygones texturés sans
  lumière par sapin, deux plans croisés) ; les 5 qui portent les lignes d'attribut 55 (255, 256, 257, 258, 351) sont
  teintés bleu (mot couleur 0x808080 -> 0xFF5030, GsSortObject4J les dessine modulés) à chaque image, juste avant le
  tri du décor (crochet du jal draw_scenery de FREE, 0x8005DB9C ; code dans la fonction morte FREE 0x80074F70), sur la
  piste 2 hors démo, tant que le secret n'est pas débloqué (bit 11 de 0x80057440) et que la ligne n'est pas dans la
  liste du rider pour cette descente : chaque sapin redevient normal dès qu'il est passé. Type et couleur des polygones
  vérifiés avant chaque écriture. Le sapin de la ligne 255 est à l'autre bout de la ligne (le sommet 11 est le rocher
  au panneau « ours ») : passer entre le panneau et le sapin.
- `boardlist` (gommette) : le propriétaire, « une petite gommette jaune avec écrit Custom en style NEW, tu sais, les
  prix ». Une planche posée (site : board.js repaint ; portage : custom.c repaint, planche de la carte comprise) garde
  253 couleurs ; les couleurs 254 et 255 de sa palette portent la signature « CUST » (0x5543, 0x5453 ; aucune des 21
  palettes d'origine ne l'a : leur couleur 255 vaut 0x0421, PAL, US et Remix). À l'entrée de la mosaïque, blist relit
  ces deux mots dans la mémoire vidéo (StoreImage 1022..1023 x 491..511, DrawSync) et dessine une étoile jaune
  « CUSTOM » (dessinée par le code : lettres 3x5 et 5x7, étoile suréchantillonnée ; 36x16 et 56x26 en 4 bits, chargées
  en 640,448, zone gardée et rendue à la sortie) en bas de chaque place perso (-6°) et de la grande planche du curseur
  (-8°). Code 1 295 mots (1 130 avant). Les disques déjà patchés avec des planches posées sans signature n'ont pas de
  gommette : les refaire depuis le site.
- Site (éditeur de costumes) : avec keepSkin, la tête du modèle de course (visage, cheveux, cou, casque : la partie au
  sommet le plus haut) n'est plus recolorée, et la peau claire est gardée même très saturée (règle s <= 0,8 ou l >= 0,8) : le Camouflage d'Irin
  lui faisait un visage et des cheveux verts (cb2.js headMap, app.js recolor ; même règle dans le portage).
- Vérifié : JS = Python (jsmods / pymd5) ; boost dans le portage et Beetle PSX (Boarder Cross et Free Style : entrée de
  genre 1, son 18, hauteur 2972 dans la file ; son 18 x2 retrouvé dans l'audio, corrélation 0,96 à 0,998) ; premier
  sapin bleu dans Beetle, les 5 dans le portage ; gommette
  dans le portage (cb2slot, planche de la carte, x4 16:9 et 4:3) et Beetle PSX, sans planche perso écran inchangé.
  Non vérifié : Remix US (ni `bear` ni `boardlist` n'y sont portés), 2 joueurs.

v111 : **coupes lisibles sur l'écran COURSE, secret de l'ours expliqué, code des 10 pistes, corrections de l'audit**
- Le propriétaire : « c'est une erreur du jeu d'origine, il faut pouvoir voir le texte ». Sur l'écran COURSE (panneau
  BEST à droite), la petite coupe dorée d'un record détenu (bits de 0x80057448 / 0x8005744A / 0x8005744C) était
  dessinée en x 200..215, sur les 7 premiers pixels de TIME, TRICK et TOTAL (leur encre commence en x 209) : erreur du
  jeu d'origine (PAL et US). Correctif `cups` (remix/cups.py, appliqué avec n'importe quel mod, comme `brand` et
  `bear`, sans ligne sur le site) : main_sel_record_mark (MAIN_SEL 0x800694B4, une POLY_FT4 16 x 16) dessine la coupe
  en x 190..205 (2 mots : 0x800695A0 `addiu a2, zero, 40` -> 30, 0x800695EC `addiu v1, zero, 56` -> 46), mêmes
  lignes : 3 pixels libres avant les mots, 3 au moins après la flèche des parcours (son encre va jusqu'à x 187 sur
  toutes ses images). Le modèle 3D qui tourne passe derrière la coupe (DIVE INTO THE CAVE : rochers jusqu'à x 194).
- Vérifié : paquet complet appliqué au PAL d'origine (tous les mods : seul le secteur de MAIN_SEL déplacé change ; un
  seul mod : la coupe suit) ; portage x1 et x4, 4:3 et 16:9 recomposé (seules les coupes bougent) ; Beetle PSX.
  Non porté : Remix US (même fonction, MAIN_SEL.BIN 0xE700 : 0x80069268 / 0x800692B4).
- `options` : le code manette « 10 pistes du Free Style » du jeu (sur l'écran des modes, depuis FREE STYLE : Bas, Bas,
  Bas, Droite, Bas, Bas, puis valider en tenant une gâchette ; dans le Remix, gâchette tenue tout du long, voir plus bas ; mode_sel_code1 0x8005CE20, suite des lignes 3 1 2 4 5 0 3
  en 0x800701DC) ne marchait plus dans le Remix : Bas sur OPTIONS ouvre l'entrée REMIX et efface la manette du jeu
  (`pw`), donc le pas 5 -> 0 n'avait jamais lieu (trouvé par la chasse aux secrets du 7 décembre). `pw` laisse
  désormais ce Bas au jeu quand une gâchette est tenue (L1 L2 R1 R2, comme pour valider le code) et que les 5
  premières lignes du code sont notées (0x80071A90 = 5, lignes 3 1 2 4 5 en 0x80071A94) : ces 5 lignes sont aussi le
  chemin naturel vers OPTIONS (Bas depuis COMPETITION), d'où la gâchette. Sinon Bas ouvre toujours l'entrée REMIX
  (15 mots de plus). Le code dans le Remix : **gâchette tenue, Bas, Bas, Bas, Droite, Bas, Bas, Croix**.
  Vérifié dans le portage : avec L1 tenu, 0x8005743C passe de 1 à 10 ; sans gâchette, rien ; FREE STYLE -> Bas Bas Bas
  Droite (OPTIONS) -> Bas -> Croix ouvre l'écran REMIX.
- Audit de la mémoire du Remix (7 décembre, statique, exe et 14 overlays) : rien de grave ; deux corrections.
  - Kit à la carte : la copie de la manette 0x8004FBF0 (crochet `input`) n'était ajoutée qu'avec `max` ou `air`, or
    `rear` (Rond), `skipq` (SELECT), `radar` (boost, R2) la lisent aussi : choisis sans `max` ni `air`, leurs touches ne
    réagissaient jamais. `input` est désormais ajouté avec l'un de ces cinq mods (modular.py PAD_USERS, disc.js).
    Vérifié : `rear` seul, Rond tenu, 0x8004FBF0 = 0x20 (0 avant) ; idem `skipq`, `radar`, `max`. Remix complet inchangé.
  - Vieille sauvegarde du secret de l'ours (jeu d'origine ou Remix d'avant v109) : le jeu y avait mis 0xFFFF dans les deux
    moitiés de 0x80057438, que le Remix lisait comme 32 interrupteurs coupés. `opt` (écran des modes, chaque image)
    remet le mot à 0 (valeurs par défaut, comme INIT) et pose le bit 11 de 0x80057440 (le secret, à sa place du
    Remix) ; 8 mots. Vérifié (poke 0xFFFFFFFF) : mot à 0, masque 0x7F -> 0x87F ; un autre mot n'est pas touché.
  - Reste noté pour plus tard (rapport d'audit) : la pile de la fin (ENDING, veste != 0) recouvre la fin du TOD de
    Snowman, sans effet (rechargé) ; la cause du plantage du podium avec 32 octets de plus (endvoice) reste inconnue.
    Les têtes de crewrank en VRAM (448,0) ne sont pas une zone vide d'ENEMY1, sans effet (modes solos).
- Le secret de l'ours se dit en course et sur la page PROGRESS :
  - Le propriétaire : « c'est surtout cryptique parce que le jeu ne dit pas que tu l'as débloqué, et on ne nous dit
    jamais "fais cette combinaison de touches" ».
  - `bear` (remix/bearsecret.py) : après les sapins, `msg` suit le compteur de lignes du coureur (+2124). Tant que le
    secret est verrouillé, une nouvelle ligne affiche « SECRET TREE n/5 » (bleu, police de course, ligne 9 centrée,
    75 images = 3 s). À la 5e : « SECRET UNLOCKED! » (or) puis « (Rond)+L2 : TRICK POINTS » et, si `tricknames` n'a pas
    pris R2 (mot 0x8005C804 encore `beq`), « (Rond)+R2 : TRICK NAMES » (90 images = 3,6 s). Le Rond est celui des effets
    de course (VRAM 444,384, palette 992,469, redessiné par touches). Les drapeaux A/B (0x8005744E / 0x80057450) sont
    posés tout de suite : les touches marchent dès cette course. Le code va dans la fonction morte 0x80074DC0..0x80074F70
    (106 mots sur 108, vérifiée : aucun appel, saut, branche ou pointeur dans FREE patché par tout le paquet ni dans l'exe).
    La caverne des sapins va maintenant jusqu'à 0x800751A4.
  - `progress` (remix/progress.py) : nouvelle ligne BEAR FOREST : « -- FREE STYLE 5 TREES », ou « OK (Rond)+L2 TRICK
    POINTS » une fois débloqué (bit 11 de 0x80057440). Elle ne compte pas dans le pourcentage. Le Rond remplace les
    caractères '[' ']' de la police du menu (MODE_SEL.FBD, 2 cellules 8x12 vérifiées par CRC, non utilisées par les
    textes). Bloc compacté : 1 397 octets, il finit en 0x8008383D, avant la caverne d'options (0x80083844).
    R2 n'est pas cité dans le menu, qui ne sait pas si `tricknames` est installé.
  - Vérifié : paquet complet appliqué au PAL. Changements limités à 0x80074DC0..0x800751A4 (FREE), au bloc de progress
    et aux 2 cellules de police. Portage x1/x4 et Beetle PSX ; lignes simulées dans la liste du coureur.
    Non vérifié : vraie descente jusqu'au 5e sapin, US (non porté), 2 joueurs.

v112 : **le mode écrit sur l'écran BOARDER, et le son de la manip Hard + Mirror** (`hardmirror`, `remix/hmlabel.py`)
- Le propriétaire : « j'aimerais bien un texte qui indique à l'écran des boarders si on est en hard, mirror ou Hard
  Mirror ». Le mode en cours est dans G_HARD 0x8005742C et G_MIRROR 0x8005742E (s16 de l'exe, remis à 0 à l'entrée de
  MODE_SEL en 0x8005B094 / 0x8005B09C, posés à la validation de Competition ; 0x80057444 / 0x80057446 ne sont que les
  déblocages). sel_drawBoarderInfo (MAIN_SEL 0x800625E4, la fiche du rider, appelée seulement par l'écran BOARDER) :
  0x800627B8 `move a0, s4` devient `jal hmtx`, qui écrit « HARD » (teinte 3 du jeu, rouge) puis « MIRROR » (teinte 5,
  bleu) avec main_sel_draw_text (police 1 du menu, 8 x 12, comme « R1 : MAX »), une ligne chacun, en haut entre le
  titre BOARDER et le portrait, au-dessus du rider (x 142 / 134, y 22 et 36) ; rien en mode normal. Code : 38 mots à la
  fin de la fonction morte 0x80078F54..0x800790B8 (news.MS_STR s'arrête à 0x80079020) et 7 mots + les deux textes à la
  fin de 0x80079F3C..0x8007A074 (news.MS_CODE2 s'arrête à 0x8007A044) ; aucune autre op ne touche ces mots. Site de
  l'interrupteur `hardmirror` de l'écran REMIX (toggle_sites) : coupé, plus d'étiquette.
- Le son : « y'a aussi le son qui change en hard mirror ». Dans le jeu, valider Competition avec L1 (Hard) ou R1 (Mirror)
  joue un cri tiré au hasard, `rand() % 2 + 15` : son 15 ou 16 de la banque 1, SEL_VO.VB dans les menus (jeu de sons 3,
  17 sons à 16 kHz) ; le crochet `hm` (L1 + R1 + X) repart dans le même tirage. Les trois manips font donc le même son
  (Beetle PSX, même état de départ : 15 ou 16 selon l'image de l'appui, le même pour HARD, MIRROR et HARD MIRROR ;
  corrélation 0,93 à 0,97 ; pas de bip de validation). Ce n'est pas un défaut : rien ne change par défaut.
  `hmlabel.HM_SOUND` (None = le tirage du jeu) choisit un son fixe de SEL_VO pour HARD MIRROR seulement : `hm` en
  10 mots (le 10e mot de sa cave était libre) saute en 0x8005B878 (`jal bank1_play` du jeu) avec a0 = 0x20000,
  v0 = n - 15, s1 = 1. Vérifié avec HM_SOUND = 1 : HARD garde son cri, HARD MIRROR joue le son 1, sans bip.
  Page d'écoute envoyée au propriétaire (17 candidats : tous les sons de SEL_VO) ; à lui de choisir.
- `options.check_sign_box` ignore le numéro de version (v101, hors de la boîte exprès) : la vérification échouait.
- Paquet : ops de `hardmirror`, `options` (table des interrupteurs : un groupe MAIN_SEL de plus), `sign`, `sign_r`
  reprises de la reconstruction sous Windows ; `crew` et `max` gardés (lettres). JS = Python vérifié.
- Vérifié dans Beetle PSX, tous les mods et `unlock,hardmirror` seuls : écran BOARDER en normal, HARD, MIRROR, HARD
  MIRROR (et après Droite) ; interrupteur coupé (bit 9 de 0x80057438) : plus d'étiquette. Captures :
  `recette/remix/07_boarder_*_v112.png`. Non porté : Remix US (seul `hm` y est, inchangé), 2 joueurs non regardés.

v113 : **« Show me what you got! » sur la manip Hard + Mirror** (`hardmirror`, `remix/hmlabel.py`)
- Le propriétaire, après la page d'écoute de v112 : « j'aurais voulu le "Show me what you got !" ». `HM_SOUND = 7` : le
  son 7 de SEL_VO (1,45 s), une voix du menu que le jeu ne joue jamais. Identifié sans l'écouter : 4 à 5 syllabes
  et une fricative « sh » au début : le meilleur candidat des 17 ; à faire confirmer à l'oreille (page envoyée).
- L1 + R1 + X joue toujours le son 7 ; L1 + X (HARD) et R1 + X (MIRROR) gardent le cri au hasard du jeu (15 ou 16).
- Paquet : seules les ops de `hardmirror` reprises de la reconstruction sous Windows (`crew` et `max` gardés). JS = Python.
- Vérifié dans Beetle PSX (`unlock,hardmirror`) : HARD MIRROR joue le son 7 en entier (corrélation 0,98), sans bip ;
  étiquette HARD MIRROR sur l'écran BOARDER.

v114 : **le vrai « Show me what you got! » sur la manip Hard + Mirror** (`hardmirror`, `remix/hmlabel.py`)
- v113 jouait le son 7 de SEL_VO : le propriétaire y entend « Snowboarding Combine », et la phrase n'est dans aucun des 16
  autres sons de SEL_VO. Retrouvée par la clé des sous-titres du portage (`port/src/soustitres.c`, phrase 110, clé
  0x067ED709 = CRC32 des blocs ADPCM) : son 0 de `SOUND/CS/TM.VB` (jeu de sons 43, 5 440 octets, joué à 6 kHz, 1,6 s).
- `HM_SOUND = ('set', 43, 0)` : ce son est copié du disque du joueur à la place du son 3 de SEL_VO (jamais joué par le
  jeu, 9 904 octets ; le fichier garde sa taille) par 4 ops `sec` (secteurs 23..26 du fichier, segments copiés du disque
  uniquement). `hm` (10 mots) garde SFX_PITCH (0x80058300, lue par bank1_play au départ du son) dans s1 et saute dans
  `hmv` (8 mots à 0x80028CCC, dans les 14 mots libres 0x80028CCC..0x80028D03 entre le code de `ramming` et la cave de
  `crew`) : hauteur 0x22D, bank1_play(0x20000, 3), hauteur remise, s1 = 1, retour en 0x8005B880.
- Numéro de version de l'écran titre : v113 montrait encore « v112 » (ops `sign` / `sign_r` pas refaites) ; refaites.
- Vérifié dans Beetle PSX : `unlock,hardmirror` et tous les mods : HARD MIRROR joue la voix de TM.VB (corrélation 0,97 à
  6 kHz, 0,08 à 16 kHz), HARD garde le cri du jeu (16, 0,92) ; SFX_PITCH = 0x5CE avant, juste après et sur l'écran
  BOARDER ; étiquette HARD MIRROR. Paquet : `hardmirror`, `sign`, `sign_r` repris de la reconstruction sous Windows.

v115 : **HARD / MIRROR après un LOAD : l'étiquette aussi sur l'écran de la tenue** (`hardmirror`, `remix/hmlabel.py`)
- Le propriétaire : « j'ai fait charger la partie, et ça m'a pas sauvegardé le mode hard et miroir ». Le mode n'était
  pas perdu : le SAVE de la Compétition (SBC2 0x8008601C → 0x80086140) écrit HARD (0x8005742C) et MIRROR (0x8005742E)
  aux octets +0x10 / +0x12 du bloc de Compétition, et le LOAD (exe 0x800197EC) les remet, avec 10 manches en HARD.
  Vérifié dans Beetle PSX avec des copies de carte : sauvegarde HARD MIRROR, puis EXIT → titre → LOAD, ou remise à zéro
  de la console, ou démarrage à froid : HARD 1, MIRROR 1, 10 manches, manche reprise. Ce code est celui du jeu
  d'origine (le Remix n'y touche pas).
  Détail du fichier : `docs/progression.md`.
- Ce qui manquait : après un LOAD on reprend en manche 2 ou plus, et BOARDER ouvre l'écran de la tenue (WEAR), qui
  n'avait pas d'étiquette (différence de pixels nulle entre une partie HARD MIRROR et une normale). Rien ne montrait le
  mode avant la course.
- Correctif : `sel_drawBoarderCard` (MAIN_SEL 0x80062A60, `move a2, zero` juste après le site de v112) devient
  `jal hmtw` ; `hmtw` (0x80077F40) dessine HARD, MIRROR ou HARD MIRROR en bas à gauche (x 106, y 222, entre la poubelle
  et le rider) avec le même code que l'écran BOARDER (`hmtx`, qui prend maintenant x et y dans la pile), puis rend
  a2 = 0. Placement : `hmtx` à 0x80079020, suite dans DATA 0x8007A044..0x8007A06C (11 mots), chaînes et `hmtw` dans
  TAIL 0x80077F30..0x80077F50 (fin d'une fonction morte après la table de `news` et le code de `crewrank`) : 57 mots
  en tout. La cave MAIN_SEL de `crewrank` est bornée à 0x80077F30 (son code finit à 0x80077F2C ; ops de `crew`
  inchangées). Interrupteur `hardmirror` de l'écran REMIX : le site 0x80062A60 est ajouté à `toggle_sites` (coupé, mot
  d'origine 0x00003021).
- Le format de la sauvegarde ne change pas : une ancienne sauvegarde (v114 ou jeu d'origine) se charge avec l'étiquette.
  Rien n'est écrit sur la carte par le Remix pour ce correctif (place laissée aux sauvegardes multiples à venir).
- Paquet : `hardmirror` (76 → 85 ops), `options` (mots de la table des interrupteurs, 2322 → 2323 ops), `sign`, `sign_r`
  repris de la reconstruction sous Windows ; `crew` et `max` gardés. JS = Python vérifié (tous les mods : 1 786 secteurs,
  md5 3642841eb6cc7d39efda59cf5a632fdf).
- Vérifié dans Beetle PSX (tous les mods) : parcours complet NEW HARD MIRROR → course gagnée → SAVE → EXIT → remise à
  zéro → LOAD : HARD 1, MIRROR 1, 10 manches, étiquette HARD MIRROR sur l'écran de la tenue. Sauvegardes normale, HARD
  seul, MIRROR seul (SAVE « Save successful ») rechargées : {0, 0, 9}, {1, 0, 10}, {0, 1, 9}, étiquettes aucune / HARD /
  MIRROR. Course de la manche 2 après LOAD, différence moyenne de pixels avec la partie normale : HARD 0,2 à 0,3 (même
  piste), MIRROR 12,6 / 22,7, HARD MIRROR 12,8 / 23,0, MIRROR contre HARD MIRROR 0,2 à 0,3 (piste bien en miroir). Écran
  BOARDER de la manche 1 inchangé dans les quatre modes ; interrupteur coupé : mots d'origine aux deux sites ;
  `unlock,hardmirror` seuls : étiquette présente ; écran titre « v115 ». Non regardé : Batocera (pcsx_rearmed), 2
  joueurs, Remix US.

v115 : **Retry dans la pause de la Compétition** (`retry`, `remix/retry.py`)
- Demande du propriétaire : « dans le jeu de base y'a pas de retry pour recommencer la course, juste Retire. J'aimerais
  ajouter un Retry mais limité à 3 durant la compétition. »
- En Compétition, le menu de pause gagne une ligne « Retry (n) » (n = essais restants), en 3e ligne, police et couleurs
  du menu : 1re épreuve (SBC1) Continue / Retry (n) / Exit, Boarder Cross (SBC2) Continue / Retry (n) / Retire / Exit.
  Sans essai restant (ou interrupteur coupé), la ligne disparaît : menu d'origine. Free Style, Big Air, Half Pipe,
  Board Park et deux joueurs ont d'autres overlays : inchangés.
- Le mécanisme du jeu : la boucle d'épreuve (SBC1 func_80062804, SBC2 func_800645C0) refait initRace(piste, état) puis
  la course tant que l'état n'est pas une fin ; l'état 2 est celui du 2e essai de la 1re épreuve. Retry rend 2 sans rien
  enregistrer : rider au départ, chrono et compte à rebours remis, adversaires à leurs écarts de départ (effectif
  0x80057464), même manche.
  - SBC1 : la ligne 3 du menu (table de sauts 0x8008AAD8) donnait déjà le code de sortie 1 (0x8008EA54), traduit en 2
    puis enregistré par sbc1_record_run (0x8005FBB4) ; `rres` remplace ce `jal` (0x8005D494) : code 1 -> 2 sans
    enregistrer.
  - SBC2 : Retire passe en ligne 4 (0x8005B95C : `sw` en +16 au lieu de +12 ; mots 5 et 6 de la table 0x8008D414
    échangés) ; la ligne 3 mène à `rsel` (code de sortie 1, jamais utilisé par SBC2 : 3 = Exit, 6/7 = Retire) ; `rres`
    sur l'appel de l'écran de résultats (func_80061914, 0x8005DA3C) rend 2 pour le code 1.
  - `rmenu` sur l'appel du menu (SBC1 0x8005CB34, SBC2 0x8005D0D0) écrit la ligne 3 (pointeur en menu + 12 : SBC1
    0x800911B8, SBC2 0x8009BD80) si mode 0x80057420 = 0 (SBC1) / 1 (SBC2), interrupteur actif et compteur < 3, avec le
    chiffre 3 - compteur ; sinon la laisse nulle.
  - Grottes : fonctions mortes vérifiées (aucun appel, saut, pointeur, ni mot d'un autre mod) : SBC1 0x80073D70..0x80073E03,
    SBC2 0x80077CE4..0x80077D8B (code puis texte « Retry (3) »).
- Compteur (essais utilisés) : mot 0x80028CF8 de l'exe (toujours en mémoire), mis à 0 par le patch, augmenté par `rres`
  au moment de la relance. `rnew` (exe 0x80028CEC, 3 mots ; MODE_SEL 0x8005B70C, le `jal func_800298B8` commun aux
  sorties de l'écran des modes) le remet à 0 : chaque Compétition, NEW comme LOAD, commence avec 3. Les 4 mots
  0x80028CEC..0x80028CFB suivent `hmv` (v114) dans les 14 mots libres ; 0x80028CFC..0x80028D03 restent libres.
  Pas dans la sauvegarde (écrite champ par champ par SBC2 func_80086140 : code de sauvegarde, travaillé en parallèle) :
  un LOAD redonne 3 Retry. Le RETRY ROUND du GAME OVER (`radar`, v50) garde son propre compteur (0x801F3FEC).
- Interrupteur : écran REMIX, onglet COMP, PAUSE RETRY (3 PER CUP) après RETRY ROUND : ligne 37 = bit 10 de 0x80057440
  (1 = coupé ; libre : le jeu et les mods n'y testent que les bits 0..9 et 11..15). L'onglet COMP passe à 12 lignes :
  pas des lignes 13 au lieu de 14 pour un onglet de 12 lignes (la 12e touchait l'aide), les autres onglets inchangés.
- Configuration : `retry` à la fin de modular.IDS (bit 26 du code, = seed.js), ordre d'application après `nosect`
  (disc.js), textes FR/EN (i18n.js), ensembles de jsmods.js / pymd5.py.
- Limites : à la 1re épreuve, les adversaires refont leur essai (le tableau 1stTRY repasse) et leurs notes peuvent
  changer : elles dépendent du rand() du BIOS et du temps (remettre la graine 0xA0009010 à l'appel d'initRace ne
  redonnait que la 1re note ; essayé, retiré). Avec `skipq`, SELECT tenu en choisissant Retry à la 1re épreuve passe
  l'épreuve (le `sk2` de skipq change le 2 rendu en 1). Remix US non porté.
- Paquet : ops de `retry` et `options` de la reconstruction sous Windows (`options` refait sous Windows depuis le code
  de v114 = le paquet de v114 à l'octet près) ; `crew` et `max` gardés. JS = Python vérifié (3 ensembles avec `retry`).
- Vérifié dans Beetle PSX, tous les mods : nouvelle Compétition (compteur 0) ; Big Air : Retry (3) -> tableau 1stTRY
  puis descente, Retry (2) ; Continue reprend la descente ; Exit -> retour au MODE_SEL (titre). Compteur gardé d'une épreuve à l'autre : 2 Retry au Big Air, puis Retry (1)
  au Boarder Cross de la même manche. Boarder Cross : Retry (3), (2), (1),
  chaque départ identique (chrono à 0, compte à rebours, 4e/8 à 0 km/h, voisins à ±0.0), puis menu sans Retry ;
  Retire (ligne 4, avec ou sans Retry) -> GAME OVER ; Exit -> retour au MODE_SEL (titre). Le compteur reste à 3 sur l'écran des modes
  et revient à 0 au départ de la nouvelle Compétition. PAUSE RETRY coupé : menu Continue / Exit, et le bit reste après
  NEW. Free Style (Continue / Restart / Select) et Big Air (overlay OMT) inchangés. Captures :
  `captures/retry/*.png` (hors dépôt).

v116 : **le vrai Boss de l'ordinateur en Compétition** (`riders`, `remix/bosscpu.py` ; tête du radar : `radar`)
- Le propriétaire : le CPU Boss doit revenir (look, plaque, niveau) quand le joueur n'est pas Boss ; quand il l'est,
  l'adversaire prend une autre identité, à un niveau normal, sans doublon.
- Avant (v26..v114), échange fixe, quel que soit le rider du joueur :
  - 8 ops `bs` sur ENEMY1.FBD (textures des CPU de SBC2) échangeaient les lignes de palette 8/9 et 14/15 (VRAM
    768, 501/502 et 507/508). Or 501/502 est la palette du Boss et 507/508 celle de Kelly (Jicchi : 503/504). En
    jouant Yaggi, le Boss et Kelly de l'ordinateur avaient des couleurs fausses (atlas VRAM). En jouant Boss, le
    joueur pose sa palette en 493 + 2 x 4 = 501 : le CPU 7 était un clone du joueur.
  - plaques de nom (10 octets par rider : u, v, largeur) : entrées 4 et 7 échangées dans SBC1 0x8008C118, SBC2
    0x8008E888, OMT et COMB. Ces ops étaient classées dans `air` par le générateur, pas dans `riders`.
  - Résultat en jouant Yaggi (Beetle PSX, v114) : le CPU 7, le vrai Boss, s'appelait JICCHI et le CPU 4 s'appelait
    BOSS (Boarder Cross : « JICCHI » 2'45"196 4e, « BOSS » 2'53"639 ; Big Air : « JICCHI » 880, « BOSS » 360).
  - Le niveau ne changeait pas : en jouant Boss, le « Jicchi » de l'ordinateur gardait la force du Boss (Boarder
    Cross 2'45"185, 4e ; Big Air 880, 1er).
- Niveau d'un CPU : il est lu par place, le numéro du rider (YAGGI 0 .. BOSS 7). Le joueur prend la place g_rider :
  Boss 4, Gray 5, Snowman 6.
  - SBC2, sbc2_initRacers :
    - TBL_SPEED 0x8008D80C : s32, images par segment, plus petit = plus rapide.
    - TBL_LEVEL 0x8008DA8C : s16.
    - START_SLOTS 0x8008F1F8 : 16 octets de réglages de la planche. Boss 5120 / 5120, Jicchi 2560 / 3072.
    - Fiches mesurées : Boss 24 images par segment, vitesse 141 600 ; Jicchi 27, 158 400.
  - SBC1, sbc1_opponent_run (a1 = n) :
    - note de base OPP_BASE_A / B [jeu][piste][n] ;
    - chance de rater OPP_MISS_CHANCE [jeu][n] ;
    - plafond du nombre de figures : 0 et 7 : 4 ; 3 et 6 : 3 ; les autres : 2.
- Maintenant le choix se fait en course, selon g_rider (0x80057408).
  - Joueur Boss : le CPU 7 devient Jicchi : modèle, palette 503/504, plaque, tête du radar, niveau, et modèle de la fin.
    La place 4 de Jicchi est celle du joueur, donc pas de doublon.
  - Sinon le CPU 7 est le vrai Boss : modèle et palette noire d'ENEMY1, plaque BOSS, tête BOSS, force du Boss.
  - Gray et Snowman prennent les places de Nick et de Kelly : pas de doublon, le CPU 7 reste le Boss.
  - Les alias Jicchi / Nick / Kelly du joueur ne vont pas en Compétition (crew.MODES).
- Code (sites dans `toggle_sites`, coupés avec `riders` sur l'écran REMIX) :
  - SBC2, fonction morte 0x80072FBC..0x80073120 (60 mots sur 89 ; aucun appel, saut, branche ni pointeur dans SBC2,
    d'origine ou patché par tout le paquet, ni dans l'exe ; jamais exécutée dans les blocs notés du portage) :
    - `eff` : 0x80065B74 `sll a3, s5, 1` devient `jal eff`. Pour le CPU 7 avec le joueur Boss, la place lue est 4,
      ailleurs s5. Elle sert à TBL_LEVEL (a3), à TBL_SPEED (0x80065BB8 `sll v1, t1, 2`) et à START_SLOTS
      (0x80065BDC `move v1, t2`, t2 = 0x80090000 + 16 (place - s5)). v0 garde 16 s5 : le crochet `maxc` de `max`
      le compare à 16 g_rider, et l'adversaire n'a donc jamais les stats MAX.
    - `sl2` remplace `sl` (exe 0x8004F940, 11 mots rendus au jeu) en 0x800666EC (modèle de chaque place). Avec le
      joueur Boss, les places 4 et 7 sont échangées (a2 ^ 0x34) : le joueur prend le modèle du Boss avec sa palette,
      le CPU 7 le modèle de Jicchi.
    - `bp2` : 0x800847AC `j gc` devient `j bp2`. Avec le joueur Boss, les entrées 4 (BOSS) et 7 (JICCHI) de la copie
      des plaques sur la pile sont réécrites, puis on passe à `gc` (Gray / Snowman).
    - `endsw` : 0x8005B0B8 `jal 0x8001C490` (modèles de la fin, liste du podium 0x8009BBEC) devient `jal endsw`. Avec
      le joueur Boss, 4 et 7 sont échangés dans la liste : le joueur prend ED_CHR41 (Boss) au lieu de ED_CHR51
      (Jicchi), le CPU 7 prend ED_CHR51.
  - SBC1, fonction morte 0x800613CC..0x8006146C (25 mots sur 40, mêmes vérifications) :
    - `c1` : 0x80069300 `move s4, a1` devient `j c1`. Avec le joueur Boss, n = 7 devient 4 : note, chance de rater et
      plafond de Jicchi. La boucle « note unique » saute alors la place 4 au lieu de la 7 : un saut raté du CPU 7
      peut valoir 1 au lieu de 0, ce que le jeu fait déjà entre deux CPU.
    - `bp1` : comme `bp2` (0x800832DC).
  - `radar` : `rhid` (8 mots, la cave finit en 0x8007DF48 sur 0x8007DF54). Le CPU dont la place vaut la tête du
    joueur (7 avec Boss) prend la tête g_rider (JICCHI). Sert à la ligne et au panneau du classement.
  - Retirés du paquet : les 8 ops ENEMY1 (`riders`), l'ancien `sl` de l'exe, et l'échange des plaques de SBC1 /
    SBC2 (`air`). OMT et COMB gardent l'échange fixe : pas d'adversaire, seul le joueur Boss (place 4) y a une
    plaque.
  - Merge dans `build_package.py` et `generate()` (`bosscpu.merge`, `air_merge`, idempotents).
- Vérifié :
  - Simulation des 6 routines pour g_rider 0..9 et toutes les places : `endsw`, `sl2`, `eff`, `c1`, `bp1`, `bp2`.
  - Beetle PSX, tous les mods, même manche (Boarder Cross 1, abandon par la pause pour avoir tous les temps) :
    - Yaggi : CPU 7 avec le modèle noir, la tête BOSS au classement, 24 images par segment, vitesse 141 600.
      Résultats : BOSS 2'45"187 et JICCHI 2'53"603, les mêmes temps qu'en v114 (2'45"196 / 2'53"639, autre graine)
      mais les bons noms. Big Air : BOSS 943 (1er), JICCHI 512.
    - Boss : le CPU 7 a le modèle et la palette de Jicchi, la tête JICCHI au panneau, 27 / 158 400 (les valeurs de
      Jicchi). Résultats : JICCHI 3'01"200, 6e ; en v114, 2'45"185, 4e. Temps net sans l'écart de départ (22,2 s) :
      2'39"0, contre 2'39"9 pour le Jicchi de la course de Yaggi. Big Air : JICCHI 343 (7e), contre 880 (1er) en v114.
      Un seul BOSS et un seul JICCHI dans chaque tableau.
  - Paquet : ops de `riders`, `air`, `options` (table des interrupteurs) et `radar` refaites ; `crew`, `max`,
    `sign`, `sign_r` gardés. JS = Python.
- Non vérifié :
  - la fin (podium) en jeu : `endsw` vérifié en simulation seulement (v129 : vérifié dans le portage, Boss en noir sur la
    1re marche) ;
  - la ligne du radar : les têtes y restent groupées, la tête JICCHI n'est vue qu'au panneau ;
  - Gray et Snowman en course (rien ne change pour eux : le CPU 7 reste le Boss) ;
  - le Remix US : `riders` en Compétition n'y est pas porté.
- Déjà là, pas touché : avec Boss, Gray ou Snowman, le modèle principal de la fin est le fichier 0 (table
  0x80010C94 : 0 pour les riders 4 à 6). La planche du CPU Jicchi garde la palette de la ligne 504, qui n'est pas
  réécrite puisque la place 4 est celle du joueur.

v117 : **plusieurs sauvegardes de Compétition** (`saves`, `remix/saves.py`)
- Demande du propriétaire : « on devrait pouvoir faire plusieurs sauvegardes non ? personnage / points / type de
  compétition ». Décisions : dans le Remix (patch du disque : Batocera et PC), 4 cases, choix de la case au LOAD
  comme au SAVE, vraies sauvegardes PS1, les anciennes sauvegardes (jeu d'origine, Remix ≤ v116) = case 1, un
  interrupteur sur l'écran REMIX (coupé = le jeu d'origine), le choix dans la police et le style des menus, à la
  manette seulement (Haut / Bas, Croix = OK, Rond = annuler).
- Fichier : toujours `BESCES-00992SAVE0`, 1 bloc. Case 1 = le bloc du jeu (0xBB4, offset 0x210, somme 0x218). Cases
  2..4 dans la partie que le jeu relit et réécrit telle quelle : fichier 0xC78 + 0xC8·(k - 2) = [u32 somme (exe
  0x80018320, celle du jeu)][bloc de 0xC4 octets, le même format] ; la dernière finit en 0xED0. Case vide : taille
  ≠ 0xC4. Le jeu d'origine ne voit que la case 1 ; ses SAVE gardent les autres (lecture-modification-écriture du
  fichier entier, vérifié).
- Résumé d'une case : rider (+6), HARD (+0x10), MIRROR (+0x12), manche (+4, « Round n/10 » en HARD, n/9 sinon),
  points = somme, sur les 10 manches, de la table du jeu 0x80010CD4 {9,7,5,4,3,2,1,0} pour les places du rider
  (+0x24 + 0x14·rider). Lecture : `card` (comme le LOAD du jeu 0x8001961C : 0x80017A04 / 0x80017C9C / 0x80017E34,
  open / seek 0x200 / read 0xD00 / close, 0x80017B38), tampon de 0xD00 octets sur la pile.
- MODE_SEL (dialogue de carte func_80067E28, état 0x8007222C = 5 : LOAD) :
  - action de l'état 5 (table 0x800705B8 + 4·12 : 0x800684BC) -> `ld_act` : le résumé ; pas de fichier, aucune
    case pleine, erreur de carte : le LOAD du jeu et ses messages. Sinon le choix (curseur sur la 1re case pleine) ;
    Croix sur la case 1 : le LOAD du jeu ; sur la case k > 1 : en-tête (0x80019724) puis 0x800197EC(case - 0x18,
    bloc) et la suite du jeu (0x800684C4) ; Rond : 0x80068628.
  - dessin de l'état 5 (table 0x80070568 + 4·12 : 0x80068070) -> `ld_draw` : `chs` (titre, 4 cases, aide, case du
    curseur et bande semi-transparentes) dans un tampon de primitives à part 0x801F8800 + 0x2000·tampon d'image,
    entrée 1 de l'OT comme le dialogue ; puis le compteur 0x80072234 et l'aiguillage du jeu (0x80068664 /
    0x8006834C).
  - code et données (2788 octets) : MODE_SEL passe à 88 secteurs (`padto` 0x2C000), code en 0x80085EA8..0x80086EA8,
    le tas de MODE_SEL (mot de l'exe 0x800100B4) part en 0x80086EA8 (mod appliqué après `options`).
- SBC2 (menu de manche func_80082854, état 11 « Now saving... ») :
  - 0x8008340C (`beqz v0, 0x8008345C`) -> `j sv_in` : résumé, puis le choix (curseur : la case du même rider et du
    même type, sinon la 1re vide, sinon la 1) ; Croix sur une case vide ou sans fichier : sauvegarde (0x8008345C) ;
    case pleine : « Overwrite Ok? » du jeu (état 13, revient avec 0x800913C0 = 0) ; Rond : retour au menu
    (0x80083534), SAVE reste proposé. Carte absente / non formatée : chemin et messages du jeu.
  - dessin de l'état 11 (table 0x8008E850 + 4·11 : 0x80083B00) -> `sv_draw` (classement assombri puis `chs`, tampon
    de primitives du jeu).
  - 0x80086090 (`jal 0x80086140`, remplissage du bloc) -> `jal sv_fill` : case 1 = le jeu ; case k > 1 : le bloc
    rempli par la fonction du jeu à sa place et sa somme devant ; la case 1 reste comme sur la carte, et si ce n'était
    pas une vraie sauvegarde, l'offset 0x210 passe à 0 (« No data! » pour le jeu d'origine).
  - code et données (3072 octets) dans des fonctions mortes de SBC2 (aucun appel, saut, branche ni pointeur) :
    0x8006C688..0x8006C880, 0x80075148..0x800752A8, 0x80086218..0x8008655C, 0x8007F020..0x8007F368,
    0x80081B68..0x80081D14, 0x8008AC24..0x8008ADBC. **Les 512 premiers octets de 0x8006C488 et de 0x80074F48 sont
    les anneaux de `radar` (RAM écrite pendant la course)** : la 1re version y mettait du code, effacé en course
    (plantage « reserved instruction » au SAVE).
- Interrupteur : écran REMIX, onglet COMP, MULTIPLE SAVES (4 SLOTS) après PAUSE RETRY : ligne 48 = bit 15 de
  0x80057442 (1 = coupé ; l'INIT du Remix y met 0xFF, le jeu n'y lit que les bits 0..2 ; sauvé avec la progression).
  `options` : lignes ≥ 48 = bit 63 - L de 0x80057442 ; l'onglet COMP passe à 13 lignes, pas de 12 (14 / 13 / 12
  selon le nombre de lignes). Coupé : LOAD et SAVE du jeu d'origine (case 1), les autres cases restent sur la carte.
- Assembleur : `saves.hazards` refuse une instruction qui lit le registre chargé juste avant (délai de chargement du
  R3000). La 1re version de `chs` finissait par `lw ra` / `jr ra` : le processeur sautait avec l'ancien ra (la fin de
  `chs`), refaisait l'épilogue et rendait la pile décalée de 0x40 (plantage au 1er affichage du choix dans Beetle
  PSX ; pcsx_rearmed, sans ce délai, ne l'aurait pas montré). `options` passe aussi la vérification.
- Placement : blocs du plus grand au plus petit, chacun dans la grotte la plus juste.
- Configuration : `saves` à la fin de modular.IDS (bit 27 du code, = seed.js), appliqué après `options` (disc.js),
  textes FR/EN (i18n.js), page Progression (progress.js : ligne 48), ensembles de jsmods.js / pymd5.py.
- Paquet : ops de `saves` (nouvelles) et `options` de la reconstruction sous Windows (logos REMIX / PROGRESS
  identiques à l'octet à ceux du paquet de v116, `options` de v116 refait ici = celui du paquet) ; `crew`, `max`,
  `sign`, `sign_r` et les autres gardés du paquet de v116 (comparaison op par op). JS = Python (3 ensembles avec
  `saves`). `remix/VERSION` pas monté (numéro donné à la fusion).
- Vérifié dans Beetle PSX (copies de cartes) :
  - LOAD, carte v116 (une Compétition HARD MIRROR, Yaggi, après la manche 1) : le choix montre la case 1
    « YAGGI / Round 2/10 / HARD MIRROR / 9 Pts » et 3 EMPTY ; Croix -> chargée (rider 0, HARD, MIRROR, manche 1).
  - SAVE au menu de manche : case 2 (vide) -> sauvée sans question ; case 3 avec un autre rider et un autre type
    (Cindy, MIRROR : « Round 2/9 », 4 Pts) ; case 1 pleine -> « Overwrite Ok? » du jeu -> écrasée (Jin HARD) ; les
    autres cases gardées à chaque fois. Rond : retour au menu, carte inchangée, SAVE encore là. Fichier absent : choix
    tout EMPTY, case 3 -> fichier créé avec la case 1 vide (offset 0).
  - LOAD de chaque case (1 Jin HARD, 2 Yaggi HARD MIRROR, 3 Cindy MIRROR) : les bonnes valeurs, puis l'écran
    BOARDER du jeu avec le bon rider : la progression continue.
  - Interrupteur coupé : LOAD -> la case 1 directement ; SAVE -> le chemin du jeu (« Overwrite Ok? ») dans la case 1,
    cases 2 et 3 gardées. Écran REMIX : la ligne, ON / OFF, le bit 15 de 0x80057442 suit.
  - Pas de carte / « No data! » au LOAD : messages du jeu.
- Non vérifié : pcsx_rearmed (Batocera) : pas de cœur ici ; rien de connu contre (pas de code auto-modifié, mêmes
  appels de carte que le jeu, aucun délai de chargement lu). Remix US : non porté (adresses PAL).

v118 : **les vraies touches dans l'aide du choix des sauvegardes** (`saves`, `remix/saves.py`)
- Le propriétaire (v117) : « dans le loading des sauvegardes du coup t'as pas mis les icônes des touches, t'as écrit X
  et O ». L'aide « X Ok    O Cancel » (texte) devient [Croix] Ok   [Rond] Cancel, au LOAD (MODE_SEL) comme au SAVE
  (SBC2).
- Les touches sont les signes des questions de carte de chaque écran, dessinés comme SBC2 dessine ceux de son
  « Overwrite Ok? » : sprite 16 × 16 par la fonction de l'exe 0x800129C0 (a0 OT, a1 primitive, a2 x, a3 y,
  [sp + 0x10] fiche u, v, largeur, hauteur, palette ; [sp + 0x14] lumière 0x80), puis la page de texture par
  0x80012BDC (DR_TPAGE, ajouté après les sprites : dessiné avant eux), avant la bande dans l'OT.
  - MODE_SEL (cases de func 0x80067B44) : page 704,256 ; Croix u 240 v 16, palette 864,459 ; Rond u 240 v 48,
    palette 896,459.
  - SBC2 (fiches 0x8008E71C) : page 384,256 ; Croix u 240 v 144, palette 0x757D ; Rond u 240 v 128, palette 0x757E.
  - `ops()` vérifie ces valeurs dans le code et les fiches du jeu.
- `touches` actif : ces cases sont ses vraies touches (Croix bleue, Rond rouge). `touches` coupé : les signes
  d'origine du jeu, les mêmes que dans ses propres questions de carte (« Overwrite Ok? », « No data! ») : pas de
  texte de repli à gérer, le choix reste cohérent avec le dialogue du jeu. Aucun autre « X » / « O » écrit en texte
  dans le choix.
- Place : MODE_SEL 2948 octets (sur 0x1000), SBC2 3232 (sur 3368).
- Paquet : seules les ops de `saves` reprises de la reconstruction sous Windows (`sign`, `sign_r`, `options` y sont
  identiques au paquet de v117 ; `crew`, `max` et les autres gardés). JS = Python. `remix/VERSION` pas monté.
- Vérifié dans Beetle PSX (copies de cartes), tous les mods puis tous sans `touches` : LOAD (choix, chargement de la
  case 2 puis de la case 3 : bonnes valeurs) et SAVE (choix, case 1 pleine -> « Overwrite Ok? » -> écrasée, cases 2
  et 3 gardées) ; touches en couleur avec `touches`, signes gris du jeu sans.

v119 : **le mode HARD / MIRROR / HARD MIRROR en grand sur le hub de la Compétition** (`hardmirror`,
`remix/hmhub.py`)
- Le propriétaire : « une fois avoir fait la combinaison de touches, on arrive sur l'écran, c'est là qu'il faut écrire
  le mode ! […] miroir en Turquoise stylé ; Hard en mode Orange stylé, et Mirror Hard en Turquoise et Orange en feu »,
  puis « tu le mets à la place de options tout en haut à droite ».
- L'écran : après la manip (Competition NEW) et la vidéo de présentation, le hub (BOARDER, COURSE, BOARD, START,
  musique). Le panneau OPTIONS en haut à droite (case 1) n'existe que sur le hub de Free Style / Big Air / Half Pipe ;
  en Compétition le coin est vide (le grillage). L'étiquette prend la place de ce panneau (centre x 261, haut de
  l'écran) ; en mode normal rien ne change (le coin reste vide, comme le jeu). Même hub entre les manches (GEAR
  SELECT) et après un LOAD.
- Graphismes dessinés au patch (police libre Noto Sans Black Italic, aucun pixel du jeu) : HARD orange, MIRROR
  turquoise avec reflet renversé, dégradé chromé, contour, ombre, liseré ; HARD MIRROR : les deux mots, flammes
  orange derrière HARD et turquoise derrière MIRROR, animées (2 images toutes les 8 images, 4 palettes toutes les 4).
  Mêmes mots en petit (128 × 16) sur les écrans BOARDER et de la tenue, à la place des lignes de texte de
  v112 / v115 (mêmes sites 0x800627B8 / 0x80062A60, mêmes places).
- Code : options_sign (0x800726A0, 270 mots) réécrite à l'identique en 107 mots ; le reste reçoit la routine des
  sprites (hmhub depuis le hub, hmtx / hmtw depuis les deux écrans : POLY_FT4 texture brute à l'entrée +0x7FE8 de la
  table d'ordre). Site de l'interrupteur du hub : 0x80072AD0 (`jr ra` -> `j hmhub`). Listes de sprites dans les zones
  libérées de hmlabel (0x80079020.., 0x80077F30..) ; hmlabel ne garde que le son de la manip.
- Mémoire vidéo (MAIN_SEL.FBD, coins vides jamais réécrits par MAIN_SEL : hub, tous les riders, tenues cachées
  comprises, toutes les planches) : grands mots x 656..687 y 448..511, flammes x 688..703 y 368..447, petits mots
  x 928..959 y 352..383, palettes x 928..991 y 344..346. Les octets visés sont vérifiés nuls au patch.
- Interrupteur `hardmirror` coupé : les trois sites reprennent leurs mots d'origine ; hub, BOARDER et tenue
  identiques au mode normal (capture comparée pixel à pixel).
- Vérifié dans Beetle PSX (copies de cartes) : les 4 modes sur le hub juste après la manip, BOARDER et tenue ; hub
  après une vraie manche (GEAR SELECT) ; hub après LOAD des 4 modes (case 1) ; hub de Free Style identique image par
  image à celui de v118 (compteurs du panneau compris, écran des options). Paquet : seules `hardmirror` et le bloc des
  interrupteurs de `options` repris de la reconstruction sous Windows (`sign`, `sign_r` identiques ; `crew`, `max`
  gardés). `remix/VERSION` pas monté. Non vérifié : Batocera (pcsx_rearmed), 2 joueurs, Remix US.

v120 : **les Retry utilisés gardés dans la sauvegarde de la Compétition** (`retry`, `remix/retry.py` ;
`saves`, `remix/saves.py`)
- Le propriétaire (v119) : « quand on load, on retrouve les 3 retry, ahah ça sert à rien du coup, faut conserver hein
  les retry utilisés ».
- Pourquoi un LOAD redonnait 3 : le LOAD (action de l'état 5 du dialogue de carte de MODE_SEL) passe AVANT la sortie
  de l'écran des modes (0x8005B70C), où `rnew` remettait le compteur (exe 0x80028CF8) à 0 à chaque sortie.
- NEW : le compteur revient à 0 seulement pour une nouvelle Compétition. MODE_SEL 0x8005B6E0..0x8005B708 (le choix de
  l'écran suivant : mode 0x80057420 = 0 et manche 0x80057458 = 0 -> état 3, la 1re épreuve) réécrit à l'identique
  avec `sw zero` au compteur sur ce seul chemin (7 mots changés). Un LOAD (manche >= 1 -> état 6, le hub) le garde ;
  les autres modes ne le touchent plus (il ne sert qu'en Compétition, qu'on n'atteint que par NEW ou LOAD). `rnew`
  (exe 0x80028CEC..0x80028CF7) retiré : mots d'origine (fonction morte).
- Fichier de la carte (8 Ko, voir docs/progression.md) : un octet par case en 0xED0 + case - 1, juste après la case 4
  de `saves`, dans la place libre gardée par les écritures du jeu (lecture-réécriture du fichier entier) :
  (0xA0 | utilisés) xor l'octet bas de la somme du bloc de la case (case 1 : 0x218 ; cases 2..4 : le mot devant le
  bloc). Lecture : (octet xor somme) - 0xA0 = 0..3, sinon 0 utilisé (3 Retry) : un fichier v119 (octets à 0) ou un
  bloc réécrit sans le mod (autre somme) se lit 0. Le bloc de 0xC4 octets du jeu n'est pas touché.
- SAVE (SBC2, sauvegarde 0x8008601C) :
  - case 1 (jeu d'origine, `saves` absent, MULTIPLE SAVES coupé, ou case 1 choisie) : `retry` met `rsv` sur
    l'appel de la somme du bloc (0x8008609C, `jal 0x80018320` ; s0 = le bloc en 0xBB4) : la somme, puis l'octet de la
    case 1 (s0 + 0x31C). Grotte SBC2 de `retry` : 0x80077CE4..0x80077DBB.
  - cases 2..4 : `sv_fill` de `saves` écrit l'octet de sa case (compteur lu au mot de `retry` ; sans `retry`, ce mot
    est l'instruction d'origine, pas 0..3 : octet « 0 utilisé ») puis revient en ra + 12 (0x800860A4) : la somme du
    bloc de la case 1 n'est pas recalculée (bloc inchangé ; v0 = sa somme déjà en 0x218, que le jeu remet dans
    l'en-tête), donc `rsv` ne voit que les SAVE de la case 1. `ops()` vérifie les 7 mots de ce retour.
- LOAD :
  - case 1 : le LOAD du jeu (exe 0x8001961C, appelé seulement par MODE_SEL 0x800684BC, donc aussi par `saves` pour la
    case 1 et quand il est coupé) réécrit par `retry` en 66 mots (les mêmes) : mêmes appels et mêmes codes de retour,
    lecture de 0xD00 octets (fichier 0x200..0xEFF, cadre 0xD40 au lieu de 0xAC0) au lieu de 0xA80, puis après le bloc
    (0x800197EC) le compteur posé d'après l'octet de la case 1 (0 sans donnée valable). Octets d'origine vérifiés (md5).
  - cases 2..4 : `card(k)` de `saves` (qui lit déjà 0x200..0xEFF) pose le compteur après le bloc, seulement si le mot
    du compteur vaut 0..3 (`retry` présent).
- Indépendance : `retry` seul = case 1 (SAVE et LOAD du jeu) ; `saves` seul = l'octet écrit « 0 utilisé », rien de
  lu ; les deux coupés = le jeu d'origine. `saves` importe les constantes de `retry` (adresse du compteur, octet) à la
  construction seulement. `retry.check` / `saves.check` : aucun mot écrit par les deux.
- Textes FR/EN de `retry` (modular.FEATURES, i18n.js) : « les essais utilisés sont gardés dans la sauvegarde ».
- Paquet : seules les ops de `retry` et `saves` (et les textes) reprises de la reconstruction sous Windows (`options`,
  `sign`, `sign_r` identiques au paquet de v119 ; `crew`, `max` et les autres gardés). JS = Python (les 3 ensembles de
  jsmods.js / pymd5.py). `remix/VERSION` pas monté.
- Vérifié dans Beetle PSX (copies de cartes), tous les mods : Boarder Cross de la manche 1 avec 2 vrais Retry (pause :
  Retry (1)), gagné, SAVE en case 2 (octet = 2 utilisés, case 1 et sa somme inchangées) ; LOAD de la case 2 (compteur
  mis à 3 avant) -> 2, et à la 1re épreuve de la manche 2 la pause montre Retry (1) ; case 1 sauvée avec 0 utilisé ->
  LOAD -> Retry (3) ; case 1 sauvée avec 1 -> 1 ; case 4 avec 1 -> 1 ; cases d'une carte v119 (sans octet, cases 1 et
  3) -> 0, Retry (3) ; MULTIPLE SAVES coupé : SAVE du jeu (« Overwrite Ok? ») en case 1 avec 2 puis LOAD du jeu -> 2,
  Retry (1) ; NEW (compteur à 2 avant) -> 0, la Compétition part normalement à la manche 1 ; un LOAD ne le remet pas à
  0 (sortie vers le hub). Sans `saves` (retry seul) : SAVE / LOAD du jeu, case 1 -> 2 gardés ; NEW -> 0. Sans `retry`
  (saves seul) : SAVE en case 2 (octet « 0 utilisé »), LOAD des cases 1 et 2 justes, mot 0x80028CF8 d'origine.
  Non vérifié : Batocera (pcsx_rearmed), Remix US.

v121 : **les sapins du secret de l'ours bleus puis vert fluo, trois modes, et le secret expliqué avant la
descente** (`bear`, `remix/bearsecret.py` ; ligne de l'écran REMIX : `options`)
- Le propriétaire : « je voudrais que les sapins soient bleus pour débloquer, mais quand on a débloqué le secret, tu
  les mets en vert constant au cas où on voudrait refaire […] Faudrait expliquer ça quelque part aussi, juste avant la
  course 3 par exemple ; un petit overlay à valider qui explique (en anglais donc) », puis pour le réglage : « Tree in
  Blue then in green validated (tu sais le vert fluo qui casse les yeux) ; Tree always Blue ; Tree Normal (normal
  game) ».
- Trois modes dans le champ de 2 bits 0x80057442 >> 13 (bits 13..14 ; 0 dans une nouvelle partie, l'INIT du Remix
  écrit 0xFF ; le bit 15 est celui de `saves`) : 0 BLUE+GREEN (défaut) : bleus tant que le secret n'est pas débloqué,
  un sapin coupé pendant la descente passe aussitôt au vert fluo (0x14FF30 : r 0x30, g 0xFF, b 0x14), les 5 en vert
  fluo une fois le secret débloqué (bit 11 de 0x80057440) ; 1 ALWAYS BLUE ; 2 NORMAL : couleurs, messages « SECRET
  TREE n/5 » et explication du jeu d'origine (rien). Un polygone n'est réécrit que si son code est FT4 / FT3 et sa
  couleur l'une des trois (NORMAL, BLUE, GREEN). Même cave qu'en v110 (0x80074F70..), table des couleurs après la
  table des sapins.
- Écran REMIX, onglet FREE : ligne 49 SECRET TREES (après AIR CONTROL), valeur à droite (BLUE+GREEN vert, ALWAYS BLUE
  turquoise, NORMAL gris) ; X passe à la valeur suivante (Gauche / Droite restent pour les onglets). Page Progression
  du site : la même ligne. Le portage natif écrit les mêmes bits depuis son menu F1 (branche `sapins-port`).
- L'explication : en Free Style sur Bear in the Forest, dès que la course accepte la pause (le GO), un appui START est
  ajouté à la manette (crochet `padh` à 0x8005C50C, l'appel de free_pads_read de la boucle de course) : la pause du
  jeu s'ouvre, le curseur gardé sur Continue (`ovm` à 0x8005CDB8, l'appel du menu de pause), et un panneau dans le
  style des courses (police 8 × 12 du HUD, Rond et Croix des effets de course, fond bleu nuit, liseré doré, entrée 1
  de la table d'ordre, devant le HUD et le menu) l'explique, en anglais, selon l'état : verrouillé « BEAR SECRET / Cut
  through the 5 blue fir trees / in one run to unlock the secret. / Then in Free Style, hold / (Rond)+L2 : trick
  marks / (Rond)+R2 : trick names / Unlocked, the trees turn green. (ou stay blue.) / (Croix) OK » ; débloqué « BEAR
  SECRET UNLOCKED! / The 5 secret trees are green: (ou stay blue:) / cut them again, just for fun. / In Free Style,
  hold / … / (Croix) OK ». La ligne R2 n'est écrite que si la touche Rond + R2 du jeu est là (pas avec
  `tricknames`, qui prend R2). Pendant le panneau, seules START et les 4 touches passent (ni Haut / Bas, ni
  SELECT) ; la Croix (Continue) ou START le ferme et la course repart. Code dans la fonction morte 0x8008BF5C..,
  données dans 0x8005F530.. (FREE.BIN).
- Fréquence (décidée) : une fois par allumage pour chaque état du secret (verrouillé, puis débloqué) : bits 0 / 1 de
  l'octet 0x80057457 (libre, à zéro au démarrage, pas sauvegardé) ; jamais en mode NORMAL, ni dans la démo ou un
  replay, ni au Restart de la pause (FREE.BIN pas rechargé : l'état reste « fini »).
- Vérifié dans Beetle PSX (tous les mods) : panneau verrouillé (avec et sans la ligne R2), débloqué, variantes bleues ;
  validation par la Croix, Haut et SELECT sans effet pendant le panneau, la course repart ; pas de second affichage
  quand le bit est posé ; rien en mode NORMAL ni sur Sunset Downhill ; les 3 modes à l'écran (bleu, vert fluo, normal,
  sapin coupé vert) ; la ligne SECRET TREES et ses 3 valeurs (0x80057442 = 0x00FF, 0x20FF, 0x40FF, 0x00FF).
  JS = Python identiques. Paquet : seules `bear` et `options` reprises de la reconstruction sous Windows (`sign`,
  `sign_r` identiques ; `crew`, `max` gardés). `remix/VERSION` pas monté. Non vérifié : le secret réussi en pilotant
  (poke du bit 11 et de la liste des lignes du rider), le rechargement d'une carte (le bit 11 est dans le bloc
  sauvegardé depuis v109), Batocera (pcsx_rearmed), 2 joueurs, Remix US.

v122 : **Jicchi, Nick et Kelly courent avec la planche choisie** (`crew`, `remix/cpurider.py` ; correctif `crewboard`)
- Trouvé en tournant la bande-annonce v6 : la planche « CB 2 Remix » posée sur les 21 places était sous Yaggi, Jin,
  Cindy, Irin et Boss en course, mais Jicchi gardait une planche beige, Nick une bleue et Kelly une rose ; le hub
  montrait pourtant la planche choisie. Pareil avec n'importe quelle planche du jeu.
- Cause : leur modèle de course est celui de l'ordinateur (`cpurider.model`, PLAYER0.DAT), dont la planche est peinte
  dans la texture du rider : deux faces 4 bpp de 128 × 32 (v 192..223 dessus, palette 22 = 864,494 ; v 224..255
  dessous, palette 23 = 880,494). Toute course envoie la planche choisie en mémoire vidéo (image 8 bpp 128 × 64 en
  512,0, lignes 0-31 dessus, 32-63 dessous, palette 768,495 ; joueur 2 : 512,64 et 768,502), là où pointent les
  polygones de planche des modèles du joueur (FR/1P FRM1.PMD…, objet 3) ; ceux du crew n'y pointaient jamais.
- Correctif : dans `cpurider.model`, après le déplacement des pages et palettes, chaque polygone de page 9, palette
  864,494 ou 880,494, dont tous les v sont ≥ 192, est tourné vers la planche choisie : texpage `(tp & ~0x19f) | 0x88`
  (page 8 en 8 bpp, transparence gardée), palette `495 << 6 | 48`, `v -= 192`, u inchangé (mêmes coordonnées que le
  modèle de Yaggi, polygone par polygone). Jicchi : 15 polygones (dont les 3 petits triangles des côtés des
  fixations, sur la face du dessous), Nick et Kelly : 12, dans les deux copies de chaque paquet. La copie du joueur 2
  suit seule (`vs2p.to_p2` : page 8 et v < 64 -> v + 64, palettes 7 lignes plus bas -> 502 ; vérifié : palette
  768,502, v 64..127, u ≤ 127). Les palettes 22 et 23 de la texture (`crew.TEX_SKIP`) ne sont plus lues par la planche.
- Paquet : seules les 12 ops `sec` des modèles de course du crew (3 modèles du joueur 1, 3 copies du joueur 2)
  reprises de la reconstruction sous Windows ; les 51 ops `b` des étiquettes de noms du crew (police) et `max`
  gardées de v121 ; `sign`, `sign_r` identiques. JS = Python identiques. `remix/VERSION` pas monté.
- Vérifié dans Beetle PSX (tous les mods, planche FREE t-1 du jeu en 1 joueur, FREE t-3 en 2 joueurs) : avant, la
  planche de l'ordinateur sous Jicchi, Nick, Kelly ; après, la planche choisie, comme sous Yaggi ; écran partagé
  Jicchi (joueur 1) / Kelly (joueur 2) : les deux. Portage (qui faisait déjà ce correctif sur un Remix v121 quand des
  planches perso sont posées) : sur le disque corrigé, il ne réécrit plus rien, et ses images de course sont
  identiques au pixel près à celles du disque non corrigé (Jicchi, Nick, Kelly, planche perso sur les 21 places).
  Non vérifié : Batocera (pcsx_rearmed), Remix US, Big Air / Half-pipe / Board Park dans Beetle (vérifiés dans le
  portage).

v132 : **Jicchi, Nick et Kelly en Compétition sans limites : sauvegarde, 2e tenue au Boarder Cross, podium**
(`riders` avec `crew` : `remix/bosscpu.py`, `remix/crew.py`, `remix/saves.py` ; lecture de la sauvegarde dans le
correctif `bear`, avec n'importe quel mod)
- Demande (le propriétaire, par la session principale : « je veux que ce soit nickel ») : lever les trois limites de
  la v131. Détail du mécanisme dans l'en-tête v132 de `remix/bosscpu.py`.
- Sauvegarde : le bloc de 0xC4 octets est plein ; le rider (+6) prend l'alias dans son octet haut (rider | k << 8).
  Remplissage SBC2 0x80086140 (28 mots réécrits, toutes les cases du mod `saves`) ; lecture exe 0x800197EC (26 mots :
  g_rider = octet bas, ALIASV = octet haut), mise dans le correctif `bear` pour que tout Remix v132 relise une telle
  sauvegarde sans planter. `saves` : la case affiche JICCHI, NICK ou KELLY (noms 7..9) et le curseur suit l'alias.
  Une sauvegarde d'alias lue par le jeu d'origine ou un Remix plus ancien donnerait un rider 256 + base : à éviter.
- 2e tenue au Boarder Cross (`rcl`, 0x80064E20 de sbc2_loadRaceData) : alias et veste impaire → StoreImage des deux
  lignes de palettes du modèle simple de sa place (503 + 2k, 504 + 2k), chaque couleur passée par la règle de
  `crew.RECOLOR[k]` (même calcul que modular.recolor ; palettes 22 et 23 sautées), LoadImage. Deux fonctions mortes
  de SBC2 de plus (0x8007921C.., 0x800865B8.. avec les règles à la fin).
- Le rider de base garde sa tenue : au Boarder Cross, le chargeur de crew (`ldct`, nouveau test `ldc9`) prend pour le
  CPU de base le fichier 0xB4 + 9·rider (sa tenue 1) au lieu de la tenue choisie par le joueur ; sur le podium, ENDING
  0x8005B9DC `jal jk` : s4 = 0 au lieu de g_jacket quand un alias est actif (le jeu tournait les images de tenue de la
  colonne de g_rider g_jacket fois). Piège de lecture : sur le disque, le fichier 0xB4 s'appelle FRM1_11.FBD (et 0xB8
  FRM1_00) : les noms ne suivent pas l'ordre tenue / pantalon, la comparaison VRAM « FRM1_11 » était donc juste.
- Paquet : `bear`, `riders`, `saves`, `options` et le code de `crew` reconstruits sous Windows ; les ops `b` des
  étiquettes de police de crew (MAIN_SEL.FBD), `max` et `hardmirror` gardées de v131 ; `sign` / `sign_r` refaits (v132).
- Vérifié dans Beetle PSX (tous les mods, carte mémoire de test vierge) : Jicchi tenue 2 (vert) en 1re épreuve et au
  Boarder Cross, CPU Yaggi dans sa propre tenue ; manche 1 finie (points demandés mis à 0 pour un test sans pilote),
  SAVE en case 1 (« Save Successful »), EXIT, puis g_rider = 3 et alias = 0 posés en RAM, LOAD : la case affiche
  JICCHI Round 2/9, g_rider = 0 et alias = 1 reviennent, hub BOARDER JICCHI, écran WEAR en vert, Big Air de la manche
  2 avec Jicchi en vert ; dernière manche forcée jusqu'au podium : Jicchi 1er (modèle de fin), Yaggi 2e, puis
  résultats, CONGRATULATIONS et générique. Nick (tenue 2, rouge) et Kelly (tenue 2, violet) : dernière manche forcée,
  Boarder Cross avec la bonne couleur, NICK / KELLY dans les résultats et le classement, podium Nick 1er puis Kelly 1re
  avec leur modèle (Cindy, CPU de base, 3e avec sa propre tenue). JS = Python identiques ; écran titre « v132 ».
- Non vérifiés : Batocera (pcsx_rearmed), Remix US, une vraie course gagnée à la manette avant la sauvegarde (le test
  a mis à 0 les points demandés de la manche 1 ; le SAVE et le LOAD sont ceux du jeu).

v131 : **Jicchi, Nick et Kelly jouables en Compétition** (`crew` + `riders` : `remix/crew.py`, `remix/bosscpu.py`,
`remix/endvoice.py`)
- Le propriétaire : « pourquoi Jicchi, Nick et l'autre ne sont pas utilisables en compétition ? ». `crew.MODES` ne les
  ouvrait qu'en Free Style, Big Air, Half-pipe et Board Park : la Compétition charge le joueur ailleurs, et un alias
  garde g_rider = son rider de base (Yaggi, Jin, Cindy) : le joueur Jicchi aurait été à la place 0 avec, en face, le
  CPU de la place 4… Jicchi.
- Ce que fait le jeu : func_8001CCE0 (appelée par func_8001C7B8 pour les modes 0 et 1 ; ctx en s2, épreuve en s3 :
  0 / 1 = 1re épreuve, 2 = Boarder Cross) charge le modèle FR/1P (0x8001D07C, 1re épreuve), la texture FRMx_yz.FBD
  (0x8001D14C), au Boarder Cross le « bundle » PLAYERn.DAT (n = g_rider : le modèle détaillé du joueur à sa place,
  les modèles simples des autres, qui lisent leur zone d'ENEMY1.FBD) ; SBC2 donne à chaque place le modèle n° place + 1
  du bundle (0x800666EC). Places : YAGGI JIN CINDY IRIN JICCHI NICK KELLY BOSS.
- Principe (celui du joueur Boss de v116, généralisé) : alias k (1..3) de base b = k - 1, le joueur est à la place b,
  le CPU de la place q = b + 4 devient le rider de base ; les places b et q échangent leurs rôles.
  - `crew` : MODES + modes 0 et 1 (Compétition), seulement si `riders` est actif (mot 0x8001D078 patché, routine `arc`
    appelée par `aval` / `amode`) ; func_8001CCE0 : 0x8001D07C (modèle) et 0x8001D14C (texture, 1re épreuve
    seulement) vont au chargeur `ld` de crew (`ldcm` / `ldct` ; t9 = g_jacket & 1 pour la 2e tenue). Au Boarder Cross
    la texture de base reste (c'est celle du CPU de base, voir `sl2`). Deux sites de plus dans `toggle_sites`
    (bloc des interrupteurs : 5 mots de plus, fin 0x801F29AC). Nouvelle cave : le milieu inutilisé de la fonction
    morte de `skipq` (0x800292A0..0x80029320 ; vérifié par un assert sur skipq.SK / SK_END).
  - `riders` (bosscpu) : `ali` (t1 = q, ou 0 : crochet de crew posé et ALIASV = g_rider + 1) ; SBC2 : `sl2` (modèles
    du bundle b <-> q : le joueur a le modèle simple de l'alias, le CPU q le modèle détaillé du rider de base avec sa
    texture), `eff` (réglages : le CPU q prend ceux de b, le joueur ceux de q, comme `rpg` en Free Style), `bp2`
    (plaques du Boarder Cross), `endsw` (b <-> q dans la liste du podium : le joueur monte avec ED_CHR51 / 61 / 71) ;
    SBC1 : `c1` (niveau du CPU q = celui de b), `bp1` (plaques des résultats). Trois caves de plus (fonctions mortes
    vérifiées) : SBC2 0x800610E0..0x80061214 et 0x80063168..0x80063208, SBC1 0x80068D64..0x80068E78.
  - Fin (`endvoice`) : avec un alias, l'annonceur dit « great » (comme pour Boss, Gray, Snowman) au lieu du nom du
    rider de base, puis la célébration du rider de base (crew donne déjà aux alias la voix de leur base en course).
    Test `ena` après les données de la 2e fonction morte d'ENDING (0x8006268C ; la 1re est pleine).
- Piège trouvé en jeu : l'échange des plaques lisait `lhu v1` puis écrivait `sh v1` juste après : délai de chargement
  du R3000 (l'ancienne valeur de v1 est écrite). Plaque du joueur illisible (« RECORD RANK ») ; ordre corrigé.
- Vérifié dans Beetle PSX, tous les mods, Jicchi (tenue 1) : écran BOARDER de la Compétition avec les 10 riders ;
  1re épreuve : modèle et veste jaune de Jicchi pendant la descente et le saut, résultats JICCHI pour le joueur et
  YAGGI (3e) pour le CPU 4 ; Boarder Cross : Jicchi au départ à côté du CPU Yaggi (modèle détaillé, tee-shirt rose),
  radar (tête de Jicchi encadrée, Yaggi en 2e), résultats et classement des points ; dernière manche forcée (manche
  8, places des 8 manches précédentes posées) : podium Jicchi 1er (son modèle de fin), Yaggi 2e, Kelly 3e, résultats,
  CONGRATULATIONS, générique sans plantage ; « great » joué à la place du nom (adresse de retour 0x8005C658 gardée
  par `exp`). Nick et Kelly : modèle et plaque en 1re épreuve.
- Limites (levées en v132) : l'alias n'est pas dans la sauvegarde de la Compétition (bloc de 0xC4 octets plein) : après un LOAD, on
  continue avec le rider de base (ou avec l'alias choisi plus tôt dans la session, si sa base est le rider
  sauvegardé). Au Boarder Cross la 2e tenue de l'alias n'est pas montrée (modèle simple, couleurs d'ENEMY1). Sur le
  podium, le CPU du rider de base porte la tenue g_jacket du joueur (palettes de fin choisies par g_rider). Non
  vérifiés : Batocera, Remix US, écoute du « great » (même son que pour Boss, v85).

v130 : **HARD / MIRROR / HARD MIRROR sur le hub de la Compétition aussi avec Boss en noir** (`hardmirror`,
`remix/hmhub.py` § 5)
- Le propriétaire : partie en HARD avec Boss (costume perso « Arctique » du portage), hub sans HARD en haut à droite
  (capture : Boss, White Resort, bandeau JICCHI NICK KELLY UNLOCKED). Reproduit avec sa carte (copie) : choisir Boss,
  puis sa 2e tenue sur l'écran WEAR (Boss en noir ; « Arctique » habille cette tenue), revenir au hub : plus de mode
  affiché. Même chose sans le portage ni costume perso, en HARD, MIRROR et HARD MIRROR ; Boss en tenue 1 : affiché.
- Cause : les grands mots et les flammes de hmhub (v119) sont dans la colonne de texture de Boss (MAIN_SEL.FBD x 640..703,
  y 256..511). Pour montrer Boss en noir, `crew.mshow` remplace toute la colonne par sa texture (l'originale gardée à
  MENU_SAVE + 0x404) ; le hub ne la remettait pas. Pas d'autre place libre de 32 x 64 + 16 x 80 demi-mots dans
  MAIN_SEL.FBD (le Remix a pris x 832..1023, y 320..383).
- Correctif : sur le hub (appel x = 205 de hmhub), si MENU_SAVE = MENU_SHOWN + 4 ou + 12 (Boss en noir montré) et si
  le 5e mot de `crew.munsh` est bien là (crew peut être coupé), `crew.munsh` remet la colonne d'origine et REDO = 1
  (mot après les listes du hub, dans les données de MAIN_SEL : 0 à chaque chargement). Le jeu ne refait pas le modèle
  en revenant sur BOARDER (c'est `crew.mdl` qui le montre, au changement de rider) : hmtx (chaque image de l'écran
  BOARDER), si REDO, le remet à 0 et appelle `crew.mshow(4)`. 42 mots de plus dans options_sign réécrite (3 libres),
  adresses de munsh / mshow prises dans `crew.LABELS` (vérifiées contre les ops `crew` du paquet).
- Vérifié dans le portage (disque de test des 25 mods du propriétaire, sa carte en copie, costume « Arctique ») : HARD,
  MIRROR, HARD MIRROR sur le hub après Boss en noir, Boss en noir / « Arctique » de nouveau sur BOARDER et WEAR puis le
  hub encore juste, course de la manche 1 avec Boss « Arctique » ; disque sans crew (hardmirror, touches, options) :
  hub en HARD normal. Paquet : seuls `hardmirror` (556 ops), `sign`, `sign_r` changent ; JS = Python identiques.
  Non vérifié : Batocera.

v129 : **Gray et Snowman sur le podium de fin de la Compétition, avec leur propre modèle** (`riders`,
`remix/endpodium.py`, op calculée `endmdl`)
- Le propriétaire : « j'ai gagné avec Gray et c'est pas Gray ! ». Sur le podium (overlay ENDING), la 1re marche montrait
  le modèle bleu de Nick.
- Cause : SBC2 appelle func_8001C490 (exe, 0x8005B0B8) avec la liste du podium (0x8009BBEC, s16[3] : un numéro de
  place par marche). Le fichier de chaque marche vient de la table 0x80010C94 (rangées 1..3, une colonne par place) :
  places 0..3 les humains (M_CHR), 4 Jicchi (ED_CHR51..53), 5 Nick (ED_CHR61..63), 6 Kelly (ED_CHR71..73), 7 Boss en
  noir (ED_CHR41..43). Gray est à la place 5, Snowman à la place 6 : le jeu n'a pas de modèle de fin pour eux. (Le rider
  noir et blanc que l'on voit parfois est le Boss de l'ordinateur, place 7 depuis la v116 : c'est voulu.)
- Correctif : six archives de fin fabriquées par le patcheur depuis le disque du joueur (op `endmdl`,
  `modular.end_podium` = `disc.js` `d.endPodium`) : l'archive CHR de Nick (Gray) ou de Kelly (Snowman) de la même
  marche, dont le TMD (16 parties : trophée, tête, buste, hanches, bras, avant-bras, mains, cuisses, tibias, pieds)
  garde le trophée et les animations (TOD), et reçoit la géométrie de course (GRAY.PMD, SNOW.PMD) :
  - Gray : ses 12 objets sont ceux des humains ; pour chaque partie, la transformation qui pose l'objet d'un humain
    (FRM1.PMD) sur la partie de Nick (demi-tour : le visage de course regarde vers -x, celui de la fin vers +z ; échelle
    du corps ; pour les membres, axe et longueur) est appliquée à l'objet de Gray. Les bottes (objet 3, palette 0x7BB1)
    vont aux pieds selon leur côté ; la soucoupe n'est pas reprise ; les mains restent dans les avant-bras ;
  - Snowman (boules, rubans, bras en bâtons, petite planche, sans articulations) : d'un bloc sur les hanches de Kelly,
    même échelle, le bas sur le sol ; il suit la marche et la montée sur le podium ;
  - triangles éclairés lissés (TMD 0x34), normales calculées (en flottants dans les deux moteurs, mêmes octets) ;
    archives plus petites que celles de Nick / Kelly (37 776 octets au lieu de 53 032 pour la 1re marche de Gray).
- Textures : la tenue 0 (la seule en Compétition) de GRAY0.FBD / SNOW0.FBD copiée (`fcopy`) dans ENDING.FBD, zone
  x 384..447, y 256..511 (jamais lue pendant toute la fin : relevé sur 29 images du podium et du générique), Gray en
  x 384, Snowman en x 416 (page 0x16) ; palettes en x 768, lignes 492/493 et 494/495 (libres).
- Disque : les 6 archives juste avant la voix de fin (`endvoice`) à la fin du générique STAFFE.STR, raccourci de 103
  secteurs (le générique boucle comme avant). Entrées de fichier (MSF + taille) dans deux fonctions
  mortes de l'exe, 0x8003C178 (Gray) et 0x8001ED20 (Snowman), retirées de `crew.CAVES` ; numéros de fichier
  (adresse - 0x800583E8) / 8, négatifs mais dans un s16 (func_80013BD0 lit FILE_TABLE + 8 × n).
- SBC2 : 0x8005B0B8 `jal endsw` (bosscpu) -> `jal endg` (0x80077E60, fin de la fonction morte de retry ;
  `retry.SITES` s'arrête maintenant à 0x80077E60, son code finit à 0x80077DB8) : colonnes 5 et 6 des rangées 1..3 de la
  table (dans l'exe : réécrite à chaque fin) = Gray / Snowman si c'est le joueur, sinon Nick / Kelly ; puis `j endsw`
  (le joueur Boss garde son modèle).
- Paquet : `riders` = v128 + 42 ops (6 `endmdl`, 2 `fcopy`, 12 mots de l'exe, 21 mots de SBC2, le `rec` de STAFFE),
  2 retirées (l'ancien `rec` de STAFFE, l'op `w` de bosscpu sur 0x8005B0B8) ; `sign` / `sign_r` (v129) ; `crew` et `max` gardés.
  `build_package.py` rejoue `endpodium.merge` après `graybx`. JS = Python (même empreinte que le disque testé).
- Vérifié dans le portage (disque v129 avec les mods du propriétaire, fin de Boarder Cross, manche 9 forcée ; liste du
  podium forcée en échangeant les points des places) : Gray 1er, 2e, 3e ; Snowman 1er, 2e ; Boss 1er (en noir) ;
  8 images consécutives du podium sans clignotement ; générique jusqu'à 38 000 images sans plantage. Non vérifié :
  Batocera ; Snowman en 3e marche (même code que la 2e) ; les skins perso du site ne s'appliquent pas au podium.

v128 : **l'ordre des déblocages de la Compétition : le HARD MIRROR seulement après le HARD** (`hardmirror`,
`remix/hmorder.py`)
- Le propriétaire : « je viens de finir le Mirror, ça m'a débloqué le Hard, et je n'aurais pas dû avoir le Mirror + Hard ;
  ce sera seulement à la fin du Hard que j'aurai le Mirror Hard ». Depuis la v17, la manip L1 + R1 + X et la bulle
  « H+M L1+R1+X » de la télé suivaient le déblocage du Hard (0x80057446) : finir le Mirror ouvrait les deux.
- Ordre voulu et obtenu : Compétition sur le podium -> MIRROR ; MIRROR sur le podium -> HARD (seulement) ; HARD sur le
  podium -> HARD MIRROR. Finir le HARD MIRROR ne débloque rien de plus (comme avant ; Boss / Snowman inchangés).
- Le drapeau : bit 2 (valeur 4) de 0x80057446 (le jeu n'y écrit que 0 / 1 et ne le teste que contre 0 ; sauvegardé avec la
  progression, jamais effacé par le jeu). ENDING : la branche « podium, pas en Mirror » de func_8005D208
  (0x8005D32C..0x8005D37C, 21 mots) réécrite à la même place, sans cadre de pile, avec en plus « mode HARD en cours
  (0x8005742C) -> 0x80057446 |= 4 ». Pas de message à l'écran (le jeu n'a d'images que pour MIRROR / HARD / Snowman) :
  la bulle H+M apparaît sur la télé et la page PROGRESS passe à OK.
- MODE_SEL : délai de `j hm` (0x8005B820, `nop`) -> `lhu v1, 0x7446(at)` ; `hm` (remix/hmlabel.py) pose le Mirror
  seulement si R1 est tenu et le bit levé ; la hauteur des bruitages est lue au début de `hmv` (2 mots de plus, jusqu'à
  0x80028CF0, avant le compteur de retry). Télé (func_80064798) : 0x800647F8 / 0x800647FC -> `j 0x80064820` /
  `srlv t2, t2, a2` (bulle 0 HARD : t2 >> 0, bulle 2 H+M : t2 >> 2). Sans le bit, L1 + R1 + X lance un HARD.
- Tout débloquer : `unlock` (INIT 0x8005B268 : v1 = 5 pour 0x80057446) et UNLOCK EVERYTHING de l'écran REMIX
  (options.UNLOCK : 5) ouvrent aussi le HARD MIRROR. Page PROGRESS : ligne HARD+MIRROR sur le bit 4, aide
  « HARD COMP. PODIUM » (2 espaces : le bloc garde ses 1 397 octets). Site : onglet Progression (st.hard & 4), textes.
- Sauvegardes : une partie HARD MIRROR déjà sauvegardée se recharge en HARD MIRROR (le bloc de Compétition garde
  0x8005742C / 0x8005742E) ; le bit, une fois levé, reste. Une carte qui avait le Hard avant la v128 n'a aucune trace
  d'un HARD fini (le jeu ne l'écrit nulle part) : le H+M s'y rouvre en finissant le HARD sur le podium.
- Paquet : `hardmirror` (+26 ops : MODE_SEL 3, ENDING 21, `hm` / `hmv` refaits), `unlock` (+1), `progress` (bloc de la
  page), `options` (1 mot), `sign` / `sign_r` ; `build_package.py` rejoue `hmorder.merge` après `hmhub` et refait le bloc de
  `progress`. Reconstruction complète sous Windows : mêmes ops pour ces mods (seuls `max` / `crew`, police, diffèrent, non
  repris). JS = Python.
- Vérifié dans le portage (disque v128, mods du propriétaire, état de fin de Boarder Cross, manche 9 forcée) : fin HARD
  (podium) -> 0x80057446 = 5 ; fin MIRROR avec Hard non débloqué -> 1 ; fin HARD MIRROR -> 1 (rien de plus) ; fin normale
  -> rien ; fin normale sur carte neuve -> Mirror = 1, pistes 10 / 3. Écran des modes : avec 1, télé HARD + MIRROR et
  L1 + R1 + X = HARD seul (cri du Hard) ; avec 5, la 3e bulle H+M et HARD + MIRROR, voix « Show me what you got! »
  identique à la v127 (corrélation 1,0). Page PROGRESS : HARD+MIRROR -- puis OK. Non vérifié : Batocera.

v127 : **cris de Gray et Snowman en figures au Boarder Cross** (`riders` : `remix/cris.py`, site SBC2, appliqué par
  `voices.merge`)
- Le propriétaire : « Gray fait toujours aucun bruit pendant les figures » au Boarder Cross (après v124, qui ne corrigeait
  que la 1re épreuve, SBC1). SBC2 a les mêmes fonctions des voix (play_voice 0x8006AF74, say 0x8006AFB8) ; avec
  `riders`, Gray et Snowman y ont leur propre banque (remix/voices.py : leurs deux cris en 34 et 35, le reste des
  silences). Même correctif que SBC1 : n 39..43 -> 34, sinon 35 (25 mots, `cris.ops(disc, 'SBC2')`, ajoutés aux ops de
  `riders` par `voices.merge`).
- Paquet : `riders` = v126 + 25 ops `w` de SBC2 (0x8006AF78..0x8006AFDC), rien d'autre ; chaîne de build_package rejouée
  (voices -> endvoice -> bosscpu -> bossout -> graybx : l'enregistrement de STAFFE.STR reste celui d'endvoice) ;
  `sign` / `sign_r` refaits. Vérifié en jeu par la session des cris : v125 16 fois la clé silencieuse 45F19751, avec le
  correctif 8 x 3A2D8DB9 et 8 x A00BA874 ; dans Beetle (disque complet v127) : Boarder Cross avec Gray, soucoupe propre
  sur 4 images consécutives, JS = Python. Non vérifié : à l'oreille, Batocera.

v126 : **soucoupe de Gray propre en Boarder Cross** (`riders`, `remix/graybx.py`)
- Le propriétaire : « pourquoi ma planche soucoupe est devenue moche » (portage, pause en course). Pas une régression de
  v125 : v124 donne les mêmes images au pixel près, dans Beetle comme dans le portage, avec ou sans costume ni planche
  perso, et un disque unlock + special + riders + skipq aussi. Seulement en Boarder Cross (2e épreuve) : Big Air et
  Free Style étaient justes.
- Cause : en Boarder Cross, le joueur Gray a le modèle de Free Style (GRAY.PMD) dont la texture est rangée dans la zone de
  la place 6 d'ENEMY1 (page 7 gauche, x 448..479, palettes 507 / 508, `remix.bundles`). Après ENEMY1,
  sbc2_upload_rider_tex (0x80066A38) envoie la planche (y 192) et la tenue (y 224) de chaque adversaire en
  x = 384 + 32 (place - 4) avec leurs palettes en (864 / 880, 494 + 2 c), c = place + 1 pour les places 4..6 : pour la
  place 6, x 448 et ligne 508, soit les lignes 192..255 de la texture de Gray et ses palettes 864 / 880. Les 48
  polygones de sa soucoupe (v >= 192) y lisaient la planche et la tenue de l'adversaire 6. Snowman n'utilise pas ces
  lignes (v <= 191). Et l'adversaire de la place 6 a le modèle de la place 5 (page 6, palettes 506), dont la zone n'était
  jamais remplie (c'est celle du joueur) : sa planche aussi était fausse.
- Correctif : joueur Gray (g_rider 5) -> l'adversaire de la place 6 est envoyé à l'emplacement de la place 5 (x 416,
  palettes 506). SBC2 0x80066A90 `addiu s7, zero, 0x20` -> `jal gx` (11 mots, fin de la fonction morte 0x80072FBC
  utilisée par `bosscpu`, 0x800730F0..0x8007311C). Ops ajoutées à `riders` par `graybx.merge` (build_package).
- Vérifié dans Beetle (Compétition, Gray, Boarder Cross de White Resort) : soucoupe grise à bandes jaunes, comme
  l'icône du hub, sur 4 images consécutives (disque complet et disque minimal) ; VRAM : ligne 508 = palette grise de
  Gray, planche de l'adversaire 6 en x 416 / ligne 506 ; écran titre « v126 ». Portage : même soucoupe propre (costume
  et planche perso du propriétaire). Paquet : `riders` = v125 + 12 ops (`graybx`), `sign` / `sign_r` refaits ; le reste
  est celui de v125. Non vérifié : Batocera, Remix US.

v125 : **planche MAX pour Gray et Snowman** (`boardlist` + `max`, `remix/boardlist.py`, `boardmax.fix_gray`)
- Le propriétaire : « c'est possible pour gray et snowman qu'on leur propose aussi une planche max ? ». Le jeu ne leur
  ouvre pas l'écran BOARD : leur planche est fixe (hub MAIN_SEL 0x8005B448 `slti v0, v0, 5` : rider 5 ou 6 -> son 6 de
  refus) et, en course, les places 5 et 6 prennent les lignes 12 et 13 de la table des planches (117/110/125, 100/110/80,
  80/80/80 et 165/157/196, 95/95/70, 48/52/40), quel que soit 0x8005740A. Le crochet de course du mod max (`ovh`)
  écrivait la ligne MAX à la ligne de 0x8005740A : rien ne changeait pour eux.
- Hub : 0x8005B440 (`lh v0, 0x7408(at)`, le rider du joueur du hub) -> `jal hubok` : v0 = 0 (laissé passer) pour
  Gray / Snowman du joueur 1 quand la ligne MAX existe (mod max en place et actif : mêmes tests que blist), sinon le
  rider (refus comme avant, aussi au joueur 2 et sans le mod max).
- Écran BOARD en « mode Gray » (pile K = adresse de leurs stats) : une colonne au milieu, sans bannière de style, leur
  nom (GRAY / SNOWMAN) à la place des en-têtes, deux cases : leur planche sur la ligne SPECIAL (le hub l'appelle « SP »)
  avec ses stats et la case MAX ; Haut / Bas, X valide sans mosaïque : seul le drapeau FLAGB change (1 sur MAX, 0 sur
  leur planche), planche et motif restent ceux du joueur. Leurs stats 0..10 (MAXSPEED, RESPONSE, STABILITY) : Gray
  3 / 10 / 10, Snowman 10 / 8 / 4, estimées en plaçant leurs lignes 12 / 13 parmi les 12 planches du jeu.
- Course : `ovh` + 0x14 (`addiu t1, at, TBL`) -> `j tramp` ; tramp (13 mots dans les mots libres après les données
  d'ovh, 0x8002835C, func_8002815C morte) met la ligne 12 / 13 quand 0x80057408 vaut 5 / 6, puis revient.
- Vérifié dans Beetle (Free Style, 1 joueur) : Gray et Snowman ouvrent l'écran BOARD (4 images consécutives stables :
  leur case, puis MAX après Bas) ; X sur MAX -> FLAGB = 1, 0x8005740A / 0x80057410 inchangés ; X sur leur planche ->
  FLAGB = 0. En course : ligne 12 = valeurs MAX et vitesse max de Gray 94 749 -> 133 621 ; Snowman : ligne 13 = MAX,
  accélération 21 -> 22 ; ligne 0 intacte. Boss : écran normal, MAX sur sa ligne 3, lignes 12 / 13 intactes. Mod max
  coupé (mot d'origine remis en 0x8006B68C) : Gray reste refusé. Paquet : `boardlist`, `sign`, `sign_r` repris de la
  reconstruction sous Windows ; `max` = celui de v124 + `fix_gray` (14 mots) ; `crew` gardé. Non vérifié : Batocera,
  Compétition et autres modes (mêmes lignes 12 / 13 dans FREE, HP, BP, OMT : free_b.c, hp_a.c, bp_a.c, omt_a.c).

v124 : **cris de Gray et Snowman en Compétition** (correctif `cris`, avec n'importe quel mod, comme `typo` ; pas de ligne
  sur le site)
- Le propriétaire : « gray fait aucun son en l'air quand je fais des figures en championnat (alors qu'en freestyle si) ».
  Bug du jeu d'origine. Chaque overlay de course fait dire au rider ses cris par say(n, jeu de voix) sur la voix 16. Les
  banques de Gray (jeu de voix 5) et Snowman (6) n'ont que deux cris là où les autres riders ont une douzaine de sons
  (le reste : des silences de 48 octets) ; FREE, BP, HP, OMT, TM et COMB renvoient donc tout cri vers l'un des deux
  (FREE 0x8006AE40 : 29..33 -> 26, sinon 27). La fonction de la 1re épreuve (SBC1, Big Air de la Compétition,
  0x800692C8) n'a pas ce test : Gray et Snowman y jouaient les silences 35..45 de SBC1ST5 / SBC1ST6 (jeux de sons 33
  et 34, cris en 33 et 34). SBC2 a la même fonction, mais le mod `riders` leur y donne une banque à eux (`voices.py`).
- Code (SBC1.BIN, mots seulement) : play_voice (0x80069284, voix 17, renvoie -1) réécrite en 10 mots au lieu de 17 ;
  ses 7 mots libérés servent à say, qui garde son adresse (tous ses appels passent le jeu de voix en a1) : jeu 5 ou 6
  -> n 37..41 (cris des figures) devient 33, tout autre cri 34, comme FREE. 25 mots changés.
- Vérifié dans le portage, qui exécute alors le code du disque (même saut, mêmes touches, Gray mis par --poke) : v123,
  les trois sons de la voix 16 en l'air ont la clé du silence (45F19751, son 35 de SBC1ST5) ; v124, son 33 au départ
  du saut (3A2D8DB9, 2 960 octets) puis son 34 pendant les figures (A00BA874, 4 496 octets). Yaggi et le commentateur
  (voix 17) : mêmes sons qu'avant.

v123 : **panneau des notes du Half-pipe plus petit** (`hplive`) et **« STANDARD MANOEUVRES »** (correctif `typo`)
- Le propriétaire : « le panneau dans half pipe, je trouve qu'il prends trop de place ». Choix : compact, 5 notes.
  Avant (v26-v122) : les lignes du panneau de fin du jeu (func_80086E50 / func_800871B8), 210 × 92 pixels avec les
  unités PTS et un grand total. Maintenant : 112 × 84 pixels en haut à droite (x 204..316, y 24..108), six lignes
  de 13 pixels : STANDARD, AMPLITUDE, LANDING, ROTATION, TECHNICAL (les deux longs intitulés coupés à leur premier
  mot : u 88 w 58, u 64 w 68 de la planche du panneau), TOTAL, puis la note en petits chiffres 8 × 12 « D,U »
  (centaines si non nulles), sans PTS. Le total est la somme des cinq notes, comme l'écran de fin.
- Code (HP.BIN, même fonction morte func_8006AFFC, 244 mots sur 249) : la boucle des 6 lignes lit un tableau de mots
  (v << 8 | u, w) placé après le code ; `spr` remplit un SPRT (palette 768,466, blanc 128 comme sprt_add du jeu, qui
  n'est pas appelable) ; `lnk` le chaîne dans l'entrée de la table d'ordre ; `ten` dessine les chiffres par
  hp_digit_sprt (0x800874A4) dans une boucle. Fond TILE demi-transparent et mode de dessin (page 320,0) inchangés.
- Le propriétaire : « y'a une typo c'est MANOEUVRES non ? ». Oui : faute de la planche d'origine
  (/DATA/EFFECT/EFCT_HP.FBD, 4 bpp, 384 octets par ligne, intitulé en u 88..224, v 48..60 = décalage 0x6240).
  Correctif `typo` (`remix/typo.py`, avec n'importe quel mod comme `bear` / `cups`, ajouté aux deux moteurs) : une
  op `px4` qui échange les pixels du E (colonnes 84-88 depuis u 88) et du O (90-95) : O en 84, E en 91, même
  largeur, le U ne bouge pas ; les colonnes vides autour des deux lettres sont vérifiées au paquetage.
- Portage (main) : recettes hd2d des deux intitulés coupés et de l'intitulé corrigé ; l'intitulé du disque d'origine
  est redessiné « MANOEUVRES » lui aussi.
- Vérifié : portage et Beetle (notes forcées 5,0 / 5,0 / 8,0 / 3,1 / 5,2 = 26,3, mêmes valeurs sur l'écran de fin,
  4 images de suite), panneau de fin corrigé dans Beetle et dans le portage (rendu redessiné). Paquet : `hplive`,
  `typo`, `sign`, `sign_r` repris de la reconstruction sous Windows, `crew` et `max` gardés. Non vérifié : Batocera
  (pcsx_rearmed), Remix US.
