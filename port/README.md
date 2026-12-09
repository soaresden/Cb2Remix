# Cool Boarders 2 Remix natif (Windows)

Un exécutable Windows qui fait tourner Cool Boarders 2 (et le Remix) sans émulateur à installer, avec à terme un menu
intégré (interrupteurs du Remix en direct, résolution, 16:9, 60 images/s…), dans l'esprit des portages PC de jeux
décompilés.

**Aucune donnée du jeu ici** : l'exe lit le `.chd` (ou `.bin/.cue`, `.bin`, `.iso`, voir « Formats du disque ») et le
BIOS **du joueur** au lancement.

## État (5 décembre 2026)

La « machine » PS1 en C, et le code du jeu recompilé en C par-dessus.

- **code du jeu recompilé MIPS → C** (voir plus bas) ; processeur R3000A interprété pour ce qui n'est pas encore
  traduit ; GTE (calculs 3D) ;
- interruptions, DMA, timers, manettes (clavier ; XInput, DualSense, DualShock 4 et autres manettes détectées toutes
  seules, voir « Manettes » plus bas ; une 2e manette va au joueur 2, port 2 de la console) ;
- lecteur CD (lecture du `.chd` v5 directement : zlib, LZMA, FLAC ; ou `.bin/.cue` à un ou plusieurs `.bin`, `.bin`
  seul, `.iso`) ;
- GPU logiciel (polygones, textures, transparences, transferts), MDEC (vidéos) ;
- **rendu en haute résolution** x2, x3 ou x4 (réglage « Résolution interne ») : chaque primitive est dessinée deux fois,
  dans la mémoire vidéo d'origine (exacte, le jeu la relit : textures, palettes, copies) et dans une copie agrandie qui
  sert seulement à l'affichage. Arêtes des polygones et placage des textures deviennent fins ; les textures restent
  celles du jeu ; les sprites, transferts et films (24 bits) gardent leurs pixels d'origine, agrandis. La copie agrandie
  est dessinée par lots sur plusieurs cœurs (bandes de 8 lignes), sans changer l'image. Mesuré pendant une descente du
  Big Air (processeur 16 cœurs) : x1 220 images/s, x2 et x3 125, x4 85 à 100 (il en faut 50) ;
- **précision sous-pixel des sommets** (comme le PGXP des émulateurs ; réglage « Précision des sommets ») : à chaque
  projection du GTE (RTPS/RTPT), la position d'écran exacte, avant l'arrondi à l'entier, est gardée dans une table
  indexée par le mot SXY produit ; quand ce mot arrive au GPU comme sommet de polygone, le GPU reprend la position
  exacte (au 1/256 de pixel). Les polygones ne sautent plus d'un pixel à l'autre. Table de 32 768 cases de 8 places
  (une entrée sert 4 VBlank) ; plusieurs sommets peuvent tomber sur le même pixel (le centre de l'écran reçoit ceux du
  rider et des objets) : la table en garde plusieurs (un seul par profondeur, à 5 % près) et le GPU prend pour chaque
  sommet du polygone celui dont la profondeur s'accorde avec les autres sommets. Descente du Big Air : 99,8 % des sommets retrouvés, 92 % tombent exactement sur
  l'entier du matériel, les autres à 1 près ; pas de coût mesurable ;
- **perspective des textures** (réglage « Perspective des textures ») : la table garde aussi la profondeur de chaque
  sommet (SZ exact) ; le GPU interpole 1/z, u/z et v/z puis divise à chaque pixel, au lieu du placage affine de la
  console qui fait « gondoler » les textures des grands polygones proches (piste, banderoles). Un polygone n'est
  corrigé que si tous ses sommets ont une profondeur (quadrilatère entier, sinon la texture casserait le long de la
  diagonale) et si ses profondeurs restent cohérentes (rapport de 8 au plus, de 2,5 quand un sommet avait plusieurs
  candidats : sinon la montagne du fond du Big Air tourbillonnait) ; les UV restent dans ceux du polygone ;
- **neige du sol redessinée** et **éclairage réaliste** (réglages « Neige du sol » : texture d'origine | redessinée, clé
  `neige_poudreuse` ; « Éclairage » ; x2 à x4, coupés par défaut ; `--neige`, `--eclairage` en test) : effets de
  l'image agrandie seulement (mémoire vidéo d'origine et état du jeu intacts : `--hash` identique avec ou sans).
  *Neige* (`src/neige.c`) : les textures de neige reconnues à leurs texels (blancs, gris ou bleutés, peu saturés) et à
  leurs couleurs de sommets (`fx_classify`, fx.c ; 16 couleurs seulement, le ciel écarté) sont redessinées 16 fois plus
  fines, comme les textes du jeu : par blocs de 32 x 32 texels d'une page et d'une palette, calculés une fois depuis
  les texels de la mémoire vidéo (disque du joueur, rien de stocké ; bloc refait si ses texels changent) et gardés
  (160 blocs, 683 Ko chacun avec les mipmaps). Synthèse guidée par l'original : un fond fait des texels d'origine
  mêlés en douceur à une position légèrement déformée (bruit doux, ~0,55 texel : plus de carrés, même répartition
  clair / sombre), puis des bosses et creux de neige soufflée (sastrugi : crêtes allongées et ondulées, ombrées par une
  lumière fixe venue de côté, creux un peu bleutés), un grain de poudreuse (amas et points isolés) et de rares cristaux
  (un point fin tiré vers le blanc, sur les faces éclairées) ; nuances libres entre les crans de 1/31 (arrondi tramé
  collé à la texture), teinte moyenne gardée (relief et grain de moyenne nulle : luminosité moyenne à moins de 1 % près
  sur les cinq scènes de test). Trois forces, choisies par `NEIGE_TUNE="force=1|2|3"` (léger, moyen, fort par défaut ;
  écart-type de la luminosité du sol près du rider : 8,4 dans le jeu, ~15 en moyen). Seuls les texels de neige
  sont redessinés et le fond ne mêle jamais un texel trop différent (roche, terre : telles quelles) ni un texel
  d'une texture voisine de la page (zones : rectangles UV des polygones qui lisent la texture, réunis quand ils se
  touchent ; sinon taches sombres le long des bords, lues avec une autre palette). Le bruit est périodique sur la
  zone : le jeu répète ses textures d'un polygone au suivant (u 128 -> 253 puis 128 : période 125 ; v 0..126), un
  bruit qui ne suivrait pas cette période ferait une couture droite à chaque reprise ; chaque bord voit aussi les vrais
  texels voisins (marge de 2 texels lue autour du bloc) : aucune couture. Application (`neige_tex`, gpu.c) : aux
  coordonnées de texture (u, v) du polygone, donc collée au sol ; niveau de mipmap choisi selon la taille d'un texel à l'écran (point fin d'au moins ~1,4 pixel), deux niveaux
  voisins mêlés point par point (choix collé à la texture), le texel d'origine dès qu'un texel fait moins de ~1,4 pixel ;
  couleur des sommets (éclairage du jeu, Gouraud), tramage et transparence comme pour le texel d'origine. Rien ne
  bouge avec la caméra (ni éclairage dynamique ni reflet). `NEIGE_DBG=1` peint la neige redessinée en magenta (masques de mesure), `NEIGE_DBG=3` les niveaux en couleurs,
  `NEIGE_TUNE="force=..,wa=..,ks=..,kg=..,pc=..,kc=..,lb=.."` pour essayer les réglages. L'ancienne neige procédurale (relief, paillettes, calcul
  différé) est abandonnée (branche `neige`, commit 5ede2a8). Pendant le dessin, chaque pixel opaque note à part sa
  profondeur (1/z) et sa matière (éclairage, sensation de vitesse) ; la table du GTE garde aussi, par sommet, sa position
  dans l'espace de la caméra et dans le modèle.
  *Éclairage* : occlusion ambiante tirée de la profondeur (grille d'un point tous les 2 à 4 pixels, 8 échantillons
  en spirale comparés au plan de la surface, en 3D : un occultant compte selon sa hauteur au-dessus du plan rapportée à
  sa distance le long du plan, au-delà d'une pente de 0,35 (`aos`) ; un sol plat ou un pli doux entre deux triangles ne
  s'ombre pas lui-même, un objet posé dessus oui ; flou qui respecte les profondeurs), brume selon la distance, couleur
  suivie sur le ciel. Le dôme du ciel est écarté (ni occlusion ni brume) qu'il soit centré sur la caméra ou vu d'ailleurs
  (replay du Big Air : sommets sur une sphère autour de l'origine de leur modèle, triangle tangent). La retouche d'une image déjà
  retouchée (le jeu dessine une image toutes les 2 VBlank) est reprise telle quelle. Le rider et ce qu'il porte (planche
  blanche, gerbes) sont reconnus à leur échelle modèle -> caméra (~0,17 contre 0,5 à 1 pour le décor) : pas
  d'occlusion sur eux. Le sol redécoupé par le jeu tout près de la caméra (sommets sans GTE) n'est pas classé ;
  la neige redessinée le reconnaît à sa texture et ses UV, dans une zone de neige déjà vue (sinon des bandes de
  texture d'origine clignotaient sous le rider). Mémoire : 2 tampons de 64 Mo en x4.
  Coût de la neige redessinée en x4 (`--ibench`, White Resort en descente, `--eclairage --vitesse --arbres`, 4 passes
  alternées, processeur 16 cœurs partagé : médiane des médianes) : ~15,5 ms par image interpolée contre 13,9 sans,
  la même pour les trois forces ; l'ancienne neige procédurale : 24,2 ms. Mémoire : 683 Ko par bloc de 32 x 32
  texels (une texture de 128 x 128 texels : 16 blocs, 11 Mo), calculés une fois (~25 ms par bloc sur un cœur :
  ~30 ms par texture sur 15 cœurs, à sa première image). Limite : dans la grotte (parcours 9), quelques sols au pied
  des parois lisent la page du panorama du ciel (8 bits, palette 768,511) : ils restent au fond redessiné du ciel, à
  côté de la neige redessinée.
- **sensation de vitesse** (réglage du même nom, x2 à x4, coupé par défaut et en mode d'origine F2 ; `--vitesse` ;
  `src/vitesse.c`) : « je descends vite et je me prends de la neige dans la figure », peint sur l'image affichée
  seulement (`--hash` identique avec ou sans), en plus des particules du jeu. Rien ne dépend des adresses du jeu (même
  code pour les deux versions) : le mouvement de la caméra est tiré des matrices que le jeu donne au GTE (les morceaux
  du décor ont tous la même rotation ; d'une image à l'autre, l'origine d'un morceau fixe passe de t à R t - d : la
  médiane des écarts donne le déplacement d, donc la vitesse, la verticale, le virage, les sauts et les réceptions) ; le
  rider est l'objet à l'échelle ~0,17 le plus proche (son sommet le plus bas : la planche). Particules procédurales dans
  l'espace de la caméra : flocons immobiles dans le monde qui arrivent sur la caméra et la frôlent (plus nombreux et
  plus étirés avec la vitesse : traînée = trajet pendant l'obturateur, flou de mise au point pour ceux tout près) ;
  poudreuse soulevée par la planche (plus forte dans les virages, vers l'extérieur, et aux freinages ; ombrée : dessus
  éclairé, dessous bleuté ; née au ras de la planche, prise au point le plus bas du rider selon la normale du sol et non
  la verticale : dans une pente raide, le point le plus bas du monde est le nez de la planche, et la poudre sortait à
  hauteur de la taille ; vie 0,3 à 0,6 s), pilotée et teintée par la poudre du jeu (voir plus bas), bouffée en anneau à la réception d'un saut ; au plus 4 flocons collés sur l'objectif
  (étoile laiteuse qui fond en goutte floue au bord irrégulier, poussée vers le bord) ; léger flou radial depuis le
  point de fuite et vignettage selon la vitesse. La profondeur notée par fx.c cache les particules derrière le décor
  et laisse l'interface nette. Réglages fins pour les essais : `VIT_TUNE="nom=valeur,..."` (liste en tête de
  `vitesse.c`), `VIT_PROF=1` (temps par image) ou `2` (temps processeur sur un seul cœur). Coût mesuré en x4
  (1280 x 1020, processeur 16 fils, descente du Big Air) : 2 à 3,7 ms par image affichée (médiane 3,7), dont
  profondeur et copie 0,8, flou 1,2, traînées 1,4 (pointes dans les grosses gerbes), gouttes 0,4 ; tout est réparti
  sur les cœurs, une traînée ne parcourt que les pixels de sa capsule, le flou travaille par blocs de 2 x 2 pixels et
  prend ses échantillons dans une image moitié.
- **images fluides** (réglage « Images par seconde ») : en course, le jeu ne calcule et ne dessine qu'une image toutes
  les 2 VBlank (25 images/s, physique réglée « par image », donc impossible à accélérer). L'émulation garde sa cadence
  et l'affichage suit le rafraîchissement de l'écran (60 Hz ou plus, attente par `DwmFlush`) : chaque image du jeu est
  enregistrée (liste de primitives) et redessinée à l'instant voulu, chaque sommet glissant depuis sa position dans
  l'image précédente. Identité d'un sommet d'une image à l'autre : adresse d'où le jeu l'a chargé dans le GTE (`lwc2`),
  ses coordonnées dans le modèle et son rang parmi les sommets identiques (97 % retrouvés en course, déplacement moyen
  1,7 pixel) ; positions comparées par rapport au coin de chaque image (double tampon). Deux sommets au même endroit
  glissent de la même façon ; un sommet non retrouvé (le jeu redécoupe le sol près de la caméra) suit un champ de
  glissement lisse calculé sur toute l'image (grille 24 x 24), sinon des fentes s'ouvrent entre les triangles ;
  les triangles sans sommet reconnu dessinés avant le dernier triangle 3D (sol découpé par le jeu tout près de la
  caméra) suivent aussi ce champ, l'interface (dessinée après) reste fixe ; l'effacement de toute l'image est sauté quand
  on fait glisser : les trous laissés aux bords montrent l'image d'origine ;
  changement de plan (sommets qui sautent loin) : pas de glissement. L'image redessinée part de la mémoire vidéo du
  moment où l'image du jeu est apparue (fond et textures : le jeu peut charger d'autres textures avant le prochain
  affichage). Prix : une image du jeu de retard (40 ms). Les images qui contiennent des transferts vers la zone de
  dessin (films), et l'image affichée quand le jeu y dessine ou y transfère directement (écrans de chargement),
  s'affichent telles quelles. Hors course (menus à 50 images/s), l'image est identique à l'originale ;
- **affichage** (5 décembre 2026 ; mesures en fenêtre affichée, `PERF=1` sur la sortie d'erreur,
  `--client LxH` impose la taille de la zone d'affichage en test). Mesuré au départ d'une course x4, images fluides,
  neige, éclairage, textures lissées, zone 1536 x 864, machine chargée à 80-100 % par d'autres compilations : chaque
  image affichée coûtait 29 à 31 ms au fil principal (dessin x4 de l'image interpolée 15 ms, copie du fond 4 ms, fx 3 à
  4 ms, attente du rafraîchissement 4 ms, étirement + copie dans la fenêtre 2 ms) et chaque VBlank émulé 10,7 ms, dont
  5,7 ms d'image agrandie dessinée pour rien (le mode fluide redessine l'image enregistrée) : 23 à 30 images affichées/s.
  Correctifs : l'image agrandie n'est plus dessinée quand l'affichage interpolé la remplace (marquée périmée, refaite
  depuis la mémoire vidéo d'origine agrandie telle quelle si l'affichage y revient : chargements, films) ; fond de
  l'image interpolée copié par bandes sur tous les cœurs sans division par pixel ; conversion 15 → 32 bits en
  parallèle ; **présentation sur un fil à part** (deux images : étirement GDI, copie dans la fenêtre et `DwmFlush` ne
  retiennent plus le fil principal) ; pixels réels de l'écran (`SetProcessDPIAware` : plus d'agrandissement flou par
  Windows à 125 %). Même scène après : 18,7 ms de travail par image (dessin 14,8, fx 2,7, le reste < 1 ms), 5,6 ms
  par VBlank (image agrandie 0,1) ; images affichées : scène chargée 23-30 → 37/s, moyenne 35 → 54/s, légère 37 → 92/s ;
  le présentateur prend 7 ms par image en 1536 x 864 et 9 ms en 1920 x 1080 (étirement 2,5, copie 1,2, attente du
  rafraîchissement 5,4), sans retenir le fil principal. Mêmes scènes, mêmes effets : x3 49 / 66 / 117 images/s,
  x2 69 / 76 / 123. Le dessin logiciel x4
  (1 200 primitives, 1,3 million de pixels) reste le mur sur ce processeur chargé. Une **qualité automatique** (coupe d'effets quand l'image saccadait) a
  existé du 5 au 6 décembre 2026 ; supprimée à la demande du propriétaire (les mesures ci-dessous datent d'elle) ;
- **image fluide dessinée pendant l'émulation** (mode fluide, Windows) : l'image interpolée agrandie (et ses effets :
  neige, éclairage, vitesse, 16:9) est dessinée par un fil de rendu pendant que le fil principal émule les VBlank
  suivants, puis montrée au tour d'après (une image de retard, environ 16 ms). Le fil de rendu travaille sur un état
  figé au lancement (rectangle d'affichage, deux images enregistrées réservées parmi quatre, numéro d'image,
  projection du GTE, état de la sensation de vitesse) ; tout ce qui touche la VRAM agrandie depuis le fil principal
  attend d'abord la fin du dessin (`gpu_attente`). Le dessin agrandi est découpé en tranches de lignes contiguës
  (4 par cœur, prises à tour de rôle) au lieu de lignes entrelacées : mêmes pixels. Vérifié : `--hash` identique à la
  référence, et 30 vues sur 30 identiques au pixel près (titre, hub, Free Style 1 et 3, Board Park ; x4, tous les
  effets, 16:9) entre l'ancien dessin direct (`--ishot`) et le nouveau dessin en parallèle (`--pshot F:alpha:img`,
  lancé à l'image F, enregistré à F+1 pendant que l'émulation a continué). Mesures en fenêtre (x4, réglages du
  propriétaire, 16 cœurs chargés par d'autres programmes, environ 25 s de course, journal « régularité ») : sans qualité automatique,
  Free Style 1 passe de 33 à 44 images/s, Free Style 3 de 27 à 36, Board Park de 28 à 33 ; avec, la qualité
  automatique garde les images intermédiaires et la neige (coupe éclairage, x3, vitesse) et les écarts de plus de
  20 ms tombent de 56 % à 7 % des images (Board Park) et de 57 % à 6 % (Free Style 1) ; Free Style 3, la plus
  lourde, finit sans images intermédiaires ni neige dans les deux cas (52 % → 34 %) ;
- son : SPU (24 voix ADPCM, enveloppes ADSR), musique des pistes CD, audio XA des vidéos ;
- carte mémoire (`carte_memoire_1.mcd` à côté de l'exe ; une carte `.srm` / `.mcd` de Batocera s'y copie telle quelle) ;
- fenêtre Windows, cadence PAL 50 Hz (NTSC 60 Hz pour le disque américain), plein écran (Alt+Entrée ou F11), accéléré (Tab maintenu) ;
- **graphismes d'origine / nouveaux à la volée** (F2, ou clic du stick droit seul à la manette, comme les remasters) :
  d'origine = rendu x1, sommets et placage de la console, textes du jeu ; la cadence et le format ne changent pas ;
  un bandeau indique le mode pendant 2 secondes ;
- **menu intégré** (F1 ou Échap ; L3+R3 à la manette). Depuis le 8 décembre 2026, chaque ligne montre toutes ses
  valeurs côte à côte, la choisie encadrée (Haut / Bas : ligne, Gauche / Droite : valeur) : celle du jeu d'origine en
  blanc dans la police du menu, celles ajoutées par le Remix ou le portage en orange dans la police du Remix (Noto Sans
  Black Italic, `polices/`, OFL, intégrée à l'exe) ; libellé turquoise dans cette police pour une ligne absente du jeu
  d'origine (GPS, compteur...) ; réglages du PC (fenêtre, volume, manettes) tout en blanc ; volume en jauge ; une ligne
  trop longue pour la place est abrégée (valeur choisie et un carré par valeur). Une option du portage = une entrée de
  la table `OPTS` de `src/menu.c` (libellé, réglage, valeurs, indice de celle du jeu d'origine). Onglets : les interrupteurs de l'écran REMIX (onglets COMP FREE AIR PIPE
  PARK GAME, lus et écrits en direct dans la mémoire du jeu : 16:9 et chocs tout de suite, les autres à la scène
  suivante), puis les onglets du portage, rangés par thème (6 décembre 2026) : ÉCRAN (plein écran, taille de la
  fenêtre, format auto/4:3/16:9 — auto suit l'option 16:9 du Remix —, écrans 2D en 16:9, résolution interne, lissage,
  images fluides, compteur d'images, précision des sommets, perspective des textures),
  GRAPHISMES (textes et logos redessinés, textures lissées, fonds des courses, arbres, tissus des costumes, neige du
  sol, éclairage réaliste, poudre et flocons ; tous visibles en x2 à x4) — dans ces deux onglets, chaque ligne montre
  un aperçu « sans / avec » : l'image en cours du jeu redessinée hors écran avec l'option coupée puis mise, en détail
  agrandi pour les textures, les sommets ou la neige —, SON (volume, musiques, musique de
  chargement, sous-titres du commentateur), JEU (passer l'intro, jauge de charge des figures, aperçu des parcours,
  écran titre et panneaux de l'autre version, entrée REMIX du menu du jeu, sauvegarde rapide), PERSO et MANETTES ; la
  barre des onglets défile (◀ ▶) si elle ne tient pas. Les contenus de l'autre version sont décrits plus bas (l'autre version, plus bas). Réglages gardés dans `cb2native.ini`. La fenêtre prend le format de
  l'image (16:9 : même hauteur, plus large) ; en 16:9, les courses (3D calculée en 16:9 par le jeu) prennent toute la
  largeur, et les **écrans 2D sont recomposés à la largeur de l'écran** (`src/large.c` ; case « Écrans 2D en 16:9 »
  de l'onglet ÉCRAN, `ecrans_2d_16_9=` dans l'ini, `--no-large` ; pas en graphismes d'origine, F2) : la dernière
  image du jeu est reprise sous forme de primitives et redessinée plus large, le fond est prolongé (un mur en carreaux
  est répété dans sa grille, un aplat ou un dégradé sans texture est étendu, une image — sol de neige, porte, photo de
  l'écran titre américain — est continuée d'après ses bords : couleur et grain de chaque ligne, lissés entre lignes
  voisines, jamais étirée ni en miroir ; une ligne dont le bord est d'une seule couleur, comme le noir de l'écran titre,
  est prolongée de cette couleur, et sur un fond lisse aucun morceau d'objet — ™, lettre, flèche — n'est recopié) ; les
  éléments posés dessus restent où ils sont (un groupe collé à un bord par un de ses grands éléments suit le nouveau
  bord, et le garde d'une image à l'autre tant qu'il reste en place, même si un élément de passage le relie au reste).
  Un élément posé sur le coin du décor (ciel et grillage en haut à droite du hub) forme son propre groupe : l'étiquette
  HARD / MIRROR / HARD MIRROR du Remix, collée au bord droit, suit le nouveau bord, au lieu d'entrer dans le fond
  (ses flammes animées étaient recopiées dans toute la marge et la faisaient refaire à chaque image).
  Le fond prolongé est gardé d'une image à l'autre tant que son empreinte tient ; les champs propres aux rectangles,
  laissés au hasard dans un triangle, n'y entrent plus (8 décembre 2026 : le hub, dessiné en triangles, refaisait ses
  marges à chaque image ; x4, 16:9 : 20 à 34 images affichées/s avant, 80 à 120 après).
  Sur fond noir (écrans « Now Loading… » des figures, titre, résultats), une marge dont la bande du bord est noire à
  70 % reste noire, que l'image soit redessinée d'après ses primitives ou reprise en pixels (9 décembre 2026 : le
  ruban de METHOD, STALEFISH, INDY NOSEBONE, qui sort du bord droit, était recopié en traînée jusqu'au bord).
  Les vidéos et les images 24 bits posées telles quelles (écrans « Now Loading ») restent en 4:3 avec
  des bandes noires. Le jeu ne voit rien de tout cela et rien du jeu n'est stocké : le contenu vient de la mémoire
  vidéo du joueur au moment de l'image ;
- **sous-titres du commentateur** (onglet SON, désactivés par défaut ; `sous_titres_commentateur=1` dans l'ini,
  `--sous-titres` en test ; `src/soustitres.c`) : quand une voix part sur la voix 17 du SPU (celle du commentateur,
  `cmdq_add_bank1(0x20000, n)` et la file `sndq_add`), sa phrase s'affiche 2,5 s en bas de l'image, sur un fond
  semi-transparent, dans la police libre du HUD (Changa One, OFL, intégrée à l'exe par `#embed`), à la taille de la
  fenêtre (nette en x1 comme en x4). Le son est reconnu à une clé calculée sur lui-même dans la mémoire du SPU (CRC32
  de ses blocs ADPCM sans les drapeaux) : 198 clés pour 168 phrases distinctes de 45 jeux de sons (Free Style, Compétition,
  Half Pipe, épreuve TM, classement, podium, menus). La table (clé, numéro, phrase) est une recette : phrases
  transcrites par Whisper, à relire dans la page de correction, puis reportées par `tools/soustitres.py
  voix_commentateur.json`. Rien ne change dans le jeu (même `--hash`) ;
- **aperçu des parcours** (`src/apercu_parcours.c`, onglet JEU du menu F1 : « image du parcours » ou « photo
  d'origine » ; le « survol animé » est abandonné depuis le 6 décembre 2026, ses fichiers `*_survol.apc` sont effacés
  du cache ; les 15 vues — 10 descentes, les 3 tremplins du Big Air (Stadium Kicker, Ice Fang, Titan's Toe), Half Pipe, Board
  Park — sont fabriquées en fond dès le
  lancement, jusqu'à 3 processus à la fois selon le processeur, jamais lancées pendant une course ; une photo ROUND de
  la Compétition est reconnue par le parcours en cours, et un élément non reconnu est réessayé) : la photo
  du parcours des écrans COURSE (hub Free Style et Compétition) et TOUR COMPETITION / ROUND (élément de 112 x 80 texels,
  reconnu à l'empreinte de ses couleurs) est remplacée, à l'affichage x2..x4, par une vue du vrai parcours rendue par le
  portage (x4, neige, éclairage, arbres redessinés) : cadre peint vert et transparent du jeu gardés, titre redessiné
  (Liberation Sans, OFL, penchée et grossie, couleur du jeu, léger halo clair). Fabrication (tests) : `--vue-parcours
  F0-F1:droite,haut,avant,lacet,tangage[:pose 2]` déplace la caméra de la course (crochet `gs_vue_hook` de
  GsSetRefView2, nul en jeu ; pose relative à la caméra du jeu, ou trajet entre deux poses à partir de la position de
  l'image F0 : avec la pause, le monde est figé et la caméra survole), `--sans-hud` (interface et flèche de guidage
  pas dessinées dans l'image agrandie), `--apercu-sortie F0-F1:fichier.apc` (chaque image du jeu : recadrée en 7:5,
  réduite à 448 x 320 par moyenne, tramée en 15 bits) ; affichage : `--apercu-cache dossier` (`whiteresort.apc` :
  une image = vue fixe, plusieurs = boucle aller-retour). Le cache est calculé depuis le disque du joueur, jamais dans le
  dépôt. Mesuré : x4 + effets ≈ 60 ms par image du jeu, capture et réduction ≈ 120 ms par image gardée ; composition à
  l'affichage 1 à 3 ms par image de la vue (17 ms la première, avec le titre), gardée ensuite ;
- **manettes** (`src/manettes.c`, onglet MANETTES du menu) : détection automatique et branchement à chaud, sans Steam
  ni DS4Windows ni bibliothèque (seulement des DLL de Windows chargées à l'exécution : `xinput1_4`, `hid`, `setupapi`,
  et `winmm` déjà liée). Un fil à part refait la liste toutes les 2 s ; un bandeau dit « Manette détectée : DualSense
  (USB) » au lancement, « Manette branchée / débranchée » ensuite (et le journal aussi).
  - **XInput** (Xbox et compatibles), 4 places ;
  - **DualSense** (054C:0CE6, Edge 054C:0DF2) et **DualShock 4** (054C:05C4, 09CC, adaptateur sans fil 0BA0) en HID
    brut, USB et Bluetooth : rapport 0x01 en USB ; en Bluetooth, 0x31 (DualSense, un octet de plus) ou 0x11 (DS4,
    deux octets de plus), et le rapport simplifié 0x01 que les deux envoient en Bluetooth tant qu'on ne leur a rien
    demandé (formats d'après le pilote hid-playstation de Linux et SDL ; analyseur pur `manettes_analyse`). Le
    Bluetooth est reconnu au chemin HID (service 00001124) ou à la taille des rapports (plus de 64 octets) ;
  - **toute autre manette** ou joystick : winmm (`joyGetPosEx`), boutons 1 à 12 = Croix, Rond, Carré, Triangle, L1,
    R1, L2, R2, Select, Start, L3, R3, axes X/Y = stick gauche, Z/R = stick droit, chapeau = croix directionnelle ; les
    manettes déjà lues autrement (XInput : « IG_ » dans le chemin HID ; PlayStation) y sont écartées.

  Correspondance par défaut : Croix = CROSS, Rond = CIRCLE, Carré = SQUARE, Triangle = TRIANGLE, L1/R1, L2/R2
  (gâchettes au-delà de 100 sur 255), Options = START, Créer/Share = SELECT, croix directionnelle et stick gauche
  (au-delà de la moitié de la course) = directions. Sur toutes les manettes : L3+R3 = menu, R3 seul = graphismes
  d'origine / nouveaux, R3+L1 / R3+R1 = sauvegarde rapide / la recharger ; dans le menu : croix ou stick = choisir,
  Croix/A = changer, Rond/B ou Start = fermer, L1/R1 = onglet. La 1re manette branchée sert au joueur 1 (avec le
  clavier), la 2e au joueur 2 : le port 2 de la console n'a une manette que dans ce cas (sinon rien, comme avant ;
  ligne « Joueur 2 » pour l'ignorer, par exemple si DS4Windows montre aussi la même manette en XInput).
  Onglet MANETTES : manettes des joueurs 1 et 2, type de manette réglé (DualSense, DualShock 4, Xbox, autre ;
  celui du joueur 1 par défaut), « Reconfigurer toutes les touches » (pour chaque bouton PS1 tour à tour, appuyer
  sur la touche voulue de la manette ; Échap arrête), « Rétablir les touches par défaut », puis les 14 boutons PS1
  avec leurs touches (Entrée ou Croix sur l'un d'eux : ne changer que lui). Une touche ne sert qu'à un bouton ; pour
  une direction, la croix directionnelle et le stick gauche vont ensemble. Dans `cb2native.ini`, une ligne par type :
  `touches_dualsense=`, `touches_dualshock4=`, `touches_xinput=`, `touches_generique=`, au format
  `CROSS=SUD;CIRCLE=EST;...;UP=HAUT+SG_HAUT;...` (sources : SUD EST OUEST NORD = Croix/A, Rond/B, Carré/X,
  Triangle/Y ; L1 R1 L2 R2 SELECT START L3 R3 HOME PAVE MICRO ; HAUT BAS GAUCHE DROITE = croix directionnelle ;
  SG_… / SD_… = sticks ; FN_G FN_D PALETTE_G PALETTE_D = DualSense Edge ; B13 à B32 = boutons winmm ; `-` = aucune),
  et `manette_joueur2=1` (0 : 2e manette ignorée). Test : `cb2native.exe --test-manettes` vérifie l'analyseur sur
  des rapports construits à la main (USB et Bluetooth, DualSense et DS4), la correspondance, la reconfiguration et
  l'aller-retour dans l'ini, puis liste les manettes branchées et montre pendant 10 s les touches appuyées ;
- **sauvegarde rapide** (F5 ; la recharger : Maj+F5 ou F9 ; manette : stick droit enfoncé + LB / + RB ; ou l'onglet
  JEU du menu) : l'état complet de la machine émulée (processeur, GTE, RAM, scratchpad, interruptions, DMA,
  timers, mémoire vidéo et GPU, SPU et sa mémoire, lecteur CD avec l'audio XA en cours, MDEC, échange avec la manette)
  dans `cb2native_rapide.etat` à côté de l'exe (une place, 4 Mo ; `src/etat.c`). Chaque module décrit son état par une
  fonction `X_state(io)` qui sert à l'écriture comme à la lecture. Le fichier est écrit en entier puis renommé (jamais à
  moitié écrit) ; il porte les tailles des structures de l'exe et une empreinte du disque : celui d'un autre disque ou
  d'un autre exe est refusé, et un fichier abîmé ne change rien (l'état d'avant est remis). Pas dedans : la carte
  mémoire (recharger un état ne remet pas une ancienne carte à la place de celle du joueur), le BIOS et le disque, les
  caches d'affichage (images enregistrées, image agrandie ; seules les positions précises du GTE encore valables
  suivent, en fin de fichier, partie facultative). L'état se prend au premier moment où aucune fonction lisible n'est
  en cours (rien sur la pile du C), entre deux blocs, même au milieu d'une image : en course, le VBlank tombe toujours
  dans une fonction lisible (attente de la fin d'image), l'état est donc pris dès la fin de celle-ci ; si une fonction
  lisible tient plusieurs images (fin d'image des menus), les fonctions lisibles sont mises de côté au bout de 2 images
  (le code d'origine traduit fait le même calcul) jusqu'à ce que l'état soit pris ; pendant un chargement, à la fin de
  celui-ci (jusqu'à 2 s). Au chargement, la machine tourne à part jusqu'à la 2e image du jeu (essai sans son ni
  travail d'une image), puis l'état est rechargé en gardant l'image enregistrée pendant l'essai : la première image
  montrée a déjà ses graphismes redessinés et sa neige (une image du jeu d'avance, tenue jusqu'à ce que le jeu la
  redessine), au lieu de 3 à 4 VBlank en graphismes d'origine ; l'émulation repart exactement de l'état du fichier.
  Un bandeau confirme pendant 2 s. Vérifié : un état pris pendant le film d'ouverture, dans les menus, en sélection du rider ou en course
  puis rechargé redonne au bit près la même partie (`--hash`, 700 à 4 000 images) que la partie continue, en code
  traduit comme avec `--exec blocs` ; prendre un état ne change pas la partie (même `--hash` que sans, sauf quand les
  fonctions lisibles ont été mises de côté : écrans des menus seulement ; vérifié en course au Free Style, Half-pipe,
  Board Park, Big Air Contest et Big Air Master, 6 décembre 2026) ;
- **jauge de charge des figures** (onglet JEU, coupée par défaut, clé `jauge_figures`) : pendant l'élan d'un saut
  (rider accroupi, saut tenu), une petite croix en bas à gauche de l'image montre la rotation demandée : haut / bas =
  avant / arrière, droite / gauche = de côté ; graduation tous les 10 (un tour), branche pleine à 50 ; le centre est
  jaune pendant l'élan, la jauge reste 0,4 s après le départ du saut. Lue dans le bloc du rider du joueur (mêmes champs
  dans SBC1, SBC2, FREE, BP, OMT et TM, voir `air_jump_state` et `air_spin_keys` de `src/game/sbc1_g2.c`) : +26 état du
  saut (2 élan, 3 départ), +1860 rotation avant (+1 par image du jeu avec haut tenu, -1 avec bas, remise à 0 quand la
  direction est lâchée), +1864 rotation de côté (droite +, gauche -), +1876 images où le saut est tenu ; mêmes places
  que dans la version US. L'épreuve est reconnue au premier secteur de son overlay (SBC2, BP, HP, OMT, TM et VS ont les
  mêmes 32 premiers octets) ; riders de TM (Big Air Master) en 0x8009DD60. Vérifié au Big Air, au Board Park, au Big Air
  Contest et au Big Air Master (`--trace-jauge`). Dessinée par l'exe, rien n'est écrit dans le jeu ; pas
  au Half Pipe (le jeu n'y a pas cette charge) ;
- **GPS du parcours** (F4, ou onglet JEU, affiché par défaut, clé `gps_parcours`) : en course (Boarder Cross, Compétition,
  Free Style ; version européenne, MIRROR compris), un petit cadre à gauche sous les temps de secteur montre la piste
  des quelques secondes à venir, vue de dessus, le haut tourné vers la suite du parcours ; le joueur = sa tête dans un
  rond jaune avec une pointe dans le sens où il va, les adversaires du Boarder Cross = leurs têtes (portraits du menu,
  `visages.c` ; Jicchi, Nick, Kelly : disque du Remix, sinon leur couleur de la barre S ... F) ; en orange les
  raccourcis, avec un rond au départ (rampe : saut, anneau : rail / tuyau à prendre en slide) ; sur Bear in the Forest
  (Free Style et Compétition), les 5 sapins du secret : bleus à couper, vert fluo une fois passés dans la descente ou
  le secret débloqué (mode SECRET TREES du Remix suivi : toujours bleus, ou rien en NORMAL) ; les mêmes sapins sont
  colorés dans le niveau, arbres redessinés compris : le Remix le fait lui-même en Free Style, l'exe le fait dans le
  Boarder Cross de la Compétition et avec un disque sans ce mod (mot de couleur de leurs 12 polygones, comme
  `remix/bearsecret.py` ; seule écriture du GPS dans la RAM du jeu, sur cette piste seulement). Tout est recalculé à
  chaque course depuis la RAM et le disque (`src/gps.c`) : sol des segments gardé entre les barrières (le sol
  déborde derrière elles dans les virages et sous les ponts : chaque triangle est coupé au bord exact ; types de bords
  9 et 17, les autres sont des lignes que l'on franchit), rails, trajectoires des riders de l'ordinateur (`/DATA/CHR/AI/*.NPC`, 144
  octets par segment, 8 couloirs) ; cache refait quand le jeu retourne la piste (MIRROR). La route
  dessinée s'arrête où elle sort du cadre (pas de morceau détaché) ; les adversaires hors de vue suivent le chemin des
  couloirs de l'ordinateur, et une tête hors de la route dessinée (loin du joueur) n'est pas montrée. Un raccourci est une branche
  que l'ordinateur ne prend jamais et qui rejoint la piste plus près de l'arrivée. Dessiné par l'exe, rien n'est écrit
  dans le jeu (`--hash` inchangé). Essais : `--gps-pilote 1` (suit l'ordinateur) / `2` (prend les raccourcis) tient le
  stick tout seul, même GPS caché (bande-annonce) ; `GPS_TRACE=fichier` écrit à chaque image segment, position, caps, présence sur le sol dessiné et
  largeur de piste à droite / à gauche, adversaires du cadre, ceux sur le sol dessiné et les têtes cachées ; `GPS_DUMP=fichier` les
  segments, les couloirs, les triangles du sol et les bords ;
- **assistant du Half-pipe** (onglet JEU, affiché par défaut, clé `assistant_half_pipe`) : pendant la pause du Half Pipe
  (START), un panneau en bas de l'image donne les cinq notes des juges avec leur règle de calcul (STANDARD = points des
  sauts sans vrille / 20, AMPLITUDE = hauteur des sauts notés / 8, RÉCEPTION = +1,0 par saut noté moins les réceptions
  de travers, ROTATION = vrilles et saltos / 95, TECHNIQUE = moyenne des quatre autres moins 0,3 par saut de la même
  sorte que le précédent), ce qui manque pour 37,6 (Gray), et conseille le prochain saut : avec ou sans vrille (en
  alternant), les deux figures qui rapportent le plus autres que la dernière, avec leurs touches. Un saut n'est noté
  que s'il passe en l'air au-dessus d'un tronçon du bord de la paroi pas encore franchi (`hp_zone_jump_entry`). Noms,
  points et touches lus dans le jeu ; rien ne change dans le jeu (`--hash` inchangé ; `src/assistant_hp.c`) ;
- **passer l'intro** (onglet JEU, coupé par défaut, clé `passer_intro`, au lancement suivant) : démarrage direct à
  l'écran titre, sans l'écran d'avertissement (carte mémoire, copie), la présentation (« presents », logo UEP) ni le
  film d'ouverture. Les trois appels (INIT 0x8005AF54 et 0x8005BA0C, MODE_SEL 0x800687B0 film 0) sont reconnus quand le
  processeur entre dans la fonction (adresse de retour et mot `jal` de l'appelant, propre à l'overlay chargé) et
  rendent la main tout de suite ; la mémoire du jeu n'est pas retouchée et le reste du démarrage est le même (lecture de
  la carte mémoire, table des fichiers, réglages). Les fichiers que le jeu lit d'habitude pendant l'intro (environ
  6 s au rythme du lecteur) se lisent en accéléré (comme Tab) jusqu'à l'écran titre : 3 s environ après le lancement ;
- **poudre du jeu** (`src/gpu.c`, `spray_check`) : sous la planche, dans les virages et avec Carré, le jeu pose à plat un
  quadrilatère semi-transparent additif de 64 x 64 texels (page 384,256, texels 0..63 x 188..251, couleur 64) dont la
  texture va jusqu'aux bords, et ne le dessine qu'une image du jeu sur deux ou trois (une grande et une petite, ou
  rien) : agrandi, c'était le « rectangle blanc qui clignote » (en x1 aussi, c'est l'aspect d'origine). En x2..x4, ses
  bords sont adoucis (ellipse, fondu tramé à la résolution de la cible) ; avec la sensation de vitesse, il est caché et
  remplacé par les particules de `vitesse.c`, qui reprennent sa teinte (moyenne de sa texture : neige blanche, terre
  brune) et son rythme lissé sur un quart de seconde (débit régulier, plus de clignotement). La mémoire vidéo d'origine
  n'est pas touchée (`--hash` identique) ;
- **pas de lissage sur la neige** : « Textures lissées (essai) » (`textures_hd`) laisse les textures de neige
  reconnues (même classement que la neige redessinée, fait dès que l'un des réglages est actif) telles qu'à l'origine
  (ou redessinées, avec « Neige du sol ») : lissées, leurs carrés gris devenaient de grosses taches grises floues ;
- **parois** : la roche grise des canyons et des grottes n'est pas redessinée (texels hors de la neige : bruns, trop
  sombres ou trop colorés, ou polygones non reconnus comme neige) ; vérifié à Freezing Point de nuit, dans la grotte
  (parcours 9), au White Resort et au Big Air (`NEIGE_DBG=1`) ;
- **journal** `cb2native.log` à côté de l'exe (`src/journal.c` ; en cas de problème, l'envoyer) : on garde les 3
  dernières sessions (`cb2native.log`, `cb2native.1.log`, `cb2native.2.log`), coupé à 5 Mo, écrit par blocs et vidé
  chaque seconde ; chaque ligne porte le temps depuis le lancement et l'image du jeu. Au lancement : commit et date du
  build (`build.sh` passe `CB2_COMMIT`), disque (version, Remix et son code CB2-XXXX-XXXX lu au secteur 16), BIOS, carte
  mémoire, tous les réglages et le contenu de `cb2native.ini`, tenues et planches perso ; ensuite : écran (overlay
  chargé : `INIT.BIN`, `MODE_SEL.BIN`, `FREE.BIN`…) et mode de jeu quand ils changent, réglages changés dans le menu F1
  (ancienne → nouvelle valeur), manettes (`journal("manette : ...")`), sauvegardes rapides,
  **lags** (image affichée plus de 33 ms après la précédente, avec l'écran et les réglages actifs ; 5 lignes par
  seconde au plus), ouverture et fermeture du menu F1 (onglet, ligne, durée), et à la sortie un résumé (durée, images, FPS
  moyen, nombre de lags). **Chien de garde** (fil à part, `journal_chien`) : si la boucle principale ne fait plus un
  tour depuis plus de 3 s, une ligne « GEL » (étape du fil principal — émulation, messages de Windows, attente du
  présentateur, aperçu du menu… —, dernier événement reçu — touche, bouton de manette, touche du menu, taille de la
  fenêtre —, écran, image, pc, ra, fonction lisible, état du menu F1, présentateur occupé ou libre, taille de la
  fenêtre, rendu, réglage automatique), redite toutes les 10 s, puis « repart après » ; il vide aussi le journal chaque
  seconde (rien de perdu si le jeu est fermé de force). `journal=0` dans
  `cb2native.ini` le coupe ; en test, `--journal fichier` ;
- **compteur d'images** (F3, ou « Compteur d'images (FPS) » dans l'onglet ÉCRAN, coupé par défaut, clé
  `compteur_fps`) : en haut à droite de l'image, en texte de la fenêtre (net à toutes les tailles), les images
  affichées par seconde (sur 0,5 s), la pire image de la dernière seconde (ms) et les images du jeu par seconde (25 ou
  50 en PAL : une lenteur du jeu ou du rendu) ; vert à 59 et plus, jaune, orange sous 55, rouge sous 40. Avec
  `--fenetre-test`, la fenêtre entière est aussi enregistrée (`dossier/w_IMAGE.png`) ;
- cadence dans le journal : toutes les 5 s (images du
  jeu et affichées par seconde, pire écart, temps d'affichage, taille de la fenêtre), saccades de plus de 100 ms, et
  blocages (plus de 2 s sans image : adresse du processeur émulé, fonction lisible en cours), notés par une
  surveillance à part. Test en fenêtre : `--fenetre-test N:dossier:pas` (boutons de `--press` / `--hasard`, image
  affichée enregistrée toutes les « pas » images avec une ligne dans `dossier/info.txt`, sortie à l'image N) ; avec
  `--fenetre-menu F:ms:touches`, le menu F1 joué au clavier à partir de l'image F, une touche toutes les ms
  millisecondes (F ouvrir sur ÉCRAN, U D L R, O choisir, B fermer, Q E onglets, P plein écran, . attendre).
  Gel corrigé le 6 décembre 2026 : l'aperçu « sans / avec » de l'onglet AFFICHAGE (aujourd'hui ÉCRAN et GRAPHISMES) était calculé par le fil de
  présentation pendant que le fil principal redessinait l'image sous le menu ; les deux lançaient en même temps un
  travail sur l'équipe de cœurs de `gpu.c` (`run_job`, événements à réarmement automatique) et s'attendaient pour
  toujours, au premier changement de ligne. L'aperçu est maintenant calculé par le fil principal (`present`, le
  présentateur à l'arrêt) et `run_job` ne sert qu'un fil à la fois (verrou). Reproduit et vérifié avec
  `--loadstate` (Board Park en pause, disque américain) et `--fenetre-menu`. La liste du menu ne se resserre plus en
  dessous de la hauteur du texte : au-delà, elle défile autour de la ligne choisie (flèches ▲ ▼ en marge).

Vérifié : BIOS → logo UEP → film d'intro → écran titre du Remix → menus → descente du Big Air en Compétition.

Pas encore : réverbération et bruit du SPU.

## Version américaine (SCUS-94358) et musiques de l'autre version

L'exe reconnaît la version du disque à son exe de démarrage (ligne BOOT de `SYSTEM.CNF`, `src/version.c`) :

- **Europe** (`SCES_009.92`, Remix compris) : tout est comme avant (PAL 50 Hz, 314 lignes, VBlank à la ligne 288) ;
  même `--hash` qu'avant ces changements sur la descente du Big Air (5 700 images).
- **USA** (`SCUS_943.58`) : NTSC 60 Hz (263 lignes, VBlank à la ligne 240, fenêtre cadencée à 60 images/s), lecteur
  « SCEA » (démarrage complet par le BIOS avec `--logo`), BIOS américain cherché d'abord (`scph1001.bin`,
  `scph5501.bin`, `scph7001.bin`, `scph7501.bin`, `scph101.bin`, puis les PAL), overlays à 0x8005AB68 (bandes noires
  du 16:9). Les **fonctions lisibles** (`src/game`) sont coupées : elles sont écrites pour les adresses européennes
  (variables, appels ; leur contrôle de taille et de CRC empêche déjà qu'elles prennent la place du code américain, et
  aucune n'est appelée sur ce disque). Le **code recompilé** sert aux deux versions : un bloc n'est pris que si ses
  mots sont exactement ceux en mémoire, il suffit donc de noter aussi les blocs de la version américaine (en jouant, ils
  s'ajoutent à `cb2native_blocs.bin`) puis de refaire `recomp.sh` ; un même exe contient les blocs des deux versions.
  Le menu du Remix (onglets COMP…GAME, adresses européennes) n'est proposé que sur le disque européen ; le Remix
  américain (`docs/remix_usa.md`, branche `remix`) se joue avec ses propres écrans.
  Vérifié : film d'intro, écran titre, menus, Tour Competition, descente du Big Air (`--exec recomp` et `--exec blocs`
  donnent le même `--hash` ; 99,9995 % des blocs exécutés en C après la collecte), aussi le démarrage complet par le
  BIOS `scph1001.bin`, et en fenêtre : 60,0 images du jeu par seconde en menus et en course.
  Correspondance des adresses entre versions : `tools/port_usa.py` (utilisé par le Remix américain) ; ici pas besoin :
  le recompilateur travaille sur les mots du code, quelle que soit la version.

**Musiques de l'autre version** (onglet SON du menu, ligne « Musiques » ; `.ini` : `musiques_autre_version=1` et
`musiques_de=chemin` ; en test : `--musiques-de autre_disque.chd`) : pendant une partie sur un disque, les pistes CD de
l'autre version sont lues directement dans son `.chd` (ou `.bin/.cue`, `.bin` complet), sans rien copier. Sans chemin,
l'exe cherche l'autre version parmi les `.chd` / `.cue` / `.bin` au nom de Cool Boarders 2 du dossier du disque, puis de
celui de l'exe (une image sans pistes audio, `.iso` ou « (Track 01).bin » seul, est écartée). C'est aussi le moyen
d'avoir de la musique en jouant sur un `.iso`.

- Correspondance des pistes (appels de musique des deux versions, comme `cb2disc.compose_soundtrack`) : 2 à 12 mêmes
  numéros (menus 2 et 3, liste des courses 4 à 12), Europe 13..20 = USA 14..21 ; la piste 13 américaine (pas
  d'équivalent européen, jamais lancée par un numéro fixe) prend la 13 européenne.
- Le jeu lance une piste (Play) : le lecteur joue à la place la piste correspondante de l'autre disque, à la même
  proportion de la piste. Les durées diffèrent (menu 3 : 125 s aux USA, 203 s en Europe) : la position rendue au jeu
  (rapports, GetlocP, fin de piste) est celle de sa propre piste à la même proportion, pour qu'il voie la fin quand la
  musique de l'autre disque finit (boucle, piste suivante de la liste des courses).
- Niveau égalisé : gain = niveau efficace (RMS) de la piste du jeu / celui de la piste jouée (entre 1/4 et 2), mesuré
  sur les deux disques à la première lecture de la piste (4 secteurs de suite à une place tirée dans chacune de 128
  tranches : un pas régulier tombe toujours sur le même temps de la mesure et se trompe de 15 % ; 40 à 80 ms, une
  fois par piste). Les musiques de course américaines sont 1,5 à 3 fois plus fortes que les européennes : dans le jeu
  européen elles sont baissées d'autant, et les européennes montées (2 au plus) dans le jeu américain.
- Changement possible en pleine musique (reprise à la même place). Seules les positions de lecture que le jeu garde en
  mémoire changent : sur la descente du Big Air avec les musiques américaines, l'empreinte de l'image 5 700 (RAM,
  registres, cycles) est la même que sans.
- Vérifié par corrélation avec les pistes des disques : menu 2 de l'autre version retrouvé dans le son produit
  (0,96 à 0,97), boucle de la piste 3 (plus courte) relancée par le jeu à la fin de la musique américaine, changement
  à la volée retrouvé à la bonne position. À confirmer à l'oreille.

**Contenus de l'autre version** (onglets JEU et SON du menu, tout coupé par défaut ; code : `src/regions.c`, enquête :
`docs/pal_vs_usa.md`) : avec l'autre disque trouvé comme pour les musiques (même chemin, même recherche), trois
lignes au choix, « d'origine » ou « de la version US / PAL » :

- **Écran titre** (`ecran_titre_autre_version=1`) : `ETC/CB2T1x.FBD` et `CB2T2x.FBD` de l'autre disque ; l'image
  (320 × 240 aux USA, 320 × 256 en Europe) est mise à la hauteur de celle du jeu en doublant une ligne sur 15 ou en
  sautant une sur 16 (pas de lissage ; même hauteur à l'écran, proportions gardées).
- **Panneaux publicitaires** (`panneaux_autre_version=1`) : textures du half-pipe (`DATA/CRSFBD/HS.FBD`) et
  `TS.FBD` de l'autre disque ; sur le disque américain, palettes des deux panneaux du White Resort (`AS3.FBD`) prises
  du fichier européen (panneaux effacés). Sur le disque européen, pas de panneaux américains au White Resort : la
  version européenne les a retirés du modèle du parcours, qui n'est pas touché.
- **Musique de chargement** (`musique_chargement_autre_version=1`) : le son 8 des banques `SEL_SE.VB` et
  `SBC_SEL.VB` (boucle des chargements, jouée par le SPU et non par le CD) est remplacé, à l'écoute seulement, par
  celui de l'autre disque.
- **Musique pendant les chargements** (disque américain seulement, `musique_pendant_chargements=1`, **activée par
  défaut** ; `--musique-chargements 0|1` en test) : le jeu américain ne joue cette boucle qu'au départ des courses de
  Compétition ; le portage la fait jouer, comme le jeu européen, au départ de l'écran des modes (« Now Loading » avant
  l'écran du rider), au départ des courses des autres modes et au retour à l'écran des modes (son 8 de la banque
  chargée, par la fonction des bruitages du jeu, à l'appel qui prépare le chargement suivant, code vérifié).
  Coupée : jeu américain d'origine (même `--hash`) ; le disque européen et le Remix ne sont pas touchés.

Écran titre et panneaux : le lecteur CD émulé sert au jeu, à la place des secteurs de ces fichiers, ceux préparés au
lancement depuis l'autre disque (mêmes tailles) ; la musique : le SPU fait entendre l'autre son sur la voix qui joue
celui du jeu, sans changer son état. Changement pris en compte à la prochaine lecture du fichier (écran titre suivant,
course suivante). Options coupées : rien n'est préparé, même `--hash` qu'avant ; musique seule : même `--hash` aussi.

## Recompilation MIPS → C

Le code du jeu vient du disque du joueur : le C qui en sort est fabriqué sur sa machine (`build/gen/`, ignoré par git)
et l'exe qui le contient ne se distribue pas.

1. **Collecte** : pendant une partie, chaque bloc exécuté par l'interpréteur est noté avec ses mots de code tels qu'ils
   sont en mémoire (overlays et retouches du Remix compris), ainsi que les blocs qu'on atteint par ses branchements.
   En fenêtre : `cb2native_blocs.bin` à côté de l'exe, complété à chaque partie ; en test : `--collect fichier`.
2. **Traduction** : `CC=/chemin/clang ./recomp.sh cb2native_blocs.bin` écrit une fonction C par bloc (`build/gen/rc_*.c`,
   avec l'assembleur d'origine en commentaire) et recompile l'exe avec (une dizaine de secondes pour 13 000 blocs).
   Plusieurs versions d'un bloc à la même adresse (overlays, version américaine) sont numérotées depuis la première,
   même quand elles tombent sur deux fichiers (sinon la table renvoyait à un nom absent : erreur de compilation, vue
   avec les 46 705 blocs des deux versions).
3. **Exécution** : au début de chaque bloc, l'exe prend la fonction dont les mots d'origine sont exactement ceux en
   mémoire (plusieurs overlays partagent les mêmes adresses ; une retouche du Remix en direct change de version) ;
   sinon l'interpréteur fait le bloc, et le note pour la prochaine traduction.

Un bloc va jusqu'au premier saut ou branchement et son instruction de délai (64 instructions au plus) ; les
interruptions sont regardées entre deux blocs. Le C généré reproduit l'interpréteur par blocs à l'identique (chargements
retardés, cycles comptés avant chaque accès au matériel, exceptions) : `--exec blocs` et `--exec recomp` donnent la même
partie au bit près (`--hash` : empreinte de la RAM et des registres à chaque image). Vérifié sur 5 600 images (démarrage,
film, menus, descente du Big Air), aussi avec une retouche de code par le menu en pleine partie ; 99,9998 % des blocs
exécutés le sont en C. Vitesse sur cette partie : 12,7 s au lieu de 19 s avec l'interpréteur d'origine (en course, le
rendu graphique compte plus que le processeur). `--exec interp` garde l'ancien interpréteur instruction par
instruction.
À vérifier à l'oreille : l'audio des vidéos (XA) sort environ 1,45 fois plus fort que dans Beetle (même forme d'onde,
corrélation 0,995).

## Décompilation lisible

`src/game/*.c` : fonctions du jeu réécrites à la main en C lisible (noms, structures, commentaires en français ; guide
dans `src/game/LISEZMOI.md`). Une fonction lisible prend la place du code d'origine seulement si les octets en mémoire
sont exactement ceux qu'elle décrit (taille et CRC32) : une fonction retouchée par le Remix, ou un autre overlay chargé
à la même adresse, garde le code d'origine traduit. Aucune donnée du jeu dans ces fichiers (adresses, tailles, CRC et
constantes entières seulement).

État (4 décembre 2026) : **1 618 fonctions, 232 283 mots de code d'origine**, dont 1 046 écrites à la main et 572
copies d'une fonction d'un overlay de course dans un autre (`tools/copies.py`, même code aux adresses près) :
bibliothèques de Sony (libgpu, libgs, libgte, libcd, libspu, libetc, libcard, libc), exe du jeu (sons, CD-DA, file de
lecture du CD, tas, manettes, câble, textes, chargements), overlays INIT, MAIN_SEL (dont la carte mémoire et le
tableau des figures), MODE_SEL, et les courses SBC1, SBC2, FREE, BP, HP et OMT (caméra, physique, contrôle en l'air,
collisions, adversaires, tableau des résultats, décor et ciel…). Sur le chemin principal (du démarrage à une descente), environ 85 % du code exécuté passe
par une version lisible ; sur l'ensemble du code du jeu (tous les overlays, tous les modes), c'est bien moins (de
l'ordre d'un quart). Une fonction lisible peut durer plusieurs images (fin d'image avec VSync, écran qui
attend une touche) : à chaque VBlank pris pendant qu'elle tourne, l'exe fait son travail d'une image (affichage, son,
manette, cadence). Pas réécrites : les boucles qui attendent elles-mêmes la VSync, le lecteur ou la carte mémoire
(elles ne se vérifient pas d'un bloc), les entrées des overlays.

**Vérification** (`--verifier`, `verifier.sh`) : pour chaque appel vérifié (les 40 premiers de chaque fonction, puis
un sur 64), le code d'origine est exécuté d'un bloc depuis l'état d'entrée, accès au matériel notés ; puis, depuis le
même état, la version lisible, accès au matériel rejoués ; registres de sortie et registres préservés, GTE, RAM et
scratchpad doivent être identiques (sauf la pile morte et la zone où le BIOS sauve les registres). Passes suivantes
(`--verifier-seulement`) pour les fonctions appelées seulement pendant l'appel vérifié d'une autre ; « couvert » :
part du code d'origine exécutée pendant les appels vérifiés. `PARCOURS=tous ./verifier.sh` : descente du Big Air et
cinq parcours de 15 000 images aux boutons tirés au hasard (`--hasard F-G:graine` : menus, modes, descentes ; ils
passent par SBC1, SBC2, FREE, BP, HP et OMT), sur le disque du Remix et sur le disque d'origine. Un appel dont le code
d'origine dépasse 20 millions de blocs (attente) n'est pas vérifié ; après trois, la fonction ne l'est plus.
Chaque fonction compte un coût moyen d'instructions d'origine (cadence du jeu) : le calcul est le même, la cadence peut
glisser de quelques images (pendant les chargements) par rapport à `--sans-lisible`.

Outils : `python tools/fonctions.py FS dis ADRESSE [--ovl X]` (désassemblage avec labels, chaînes et adresses
calculées), `liste`, `tout` ; `--couverture liste résultat` (fonctions appelées avec leur code d'origine).

## Compiler

```sh
CC=/chemin/vers/clang ./build.sh        # llvm-mingw ; donne build/cb2native.exe
```

## Lancer

Mettre `scph5502.bin` (BIOS PAL ; pour la version américaine : `scph1001.bin` ou un autre BIOS américain) à côté de
`cb2native.exe`, puis glisser le `.chd` du Remix sur l'exe (ou le mettre
dans le même dossier ; sans argument l'exe prend un `.chd`, sinon un `.cue`, un `.bin`, un `.iso`, « Remix » d'abord).

### Kit pour les joueurs (zip d'une version GitHub)

`python tools/kit.py` (après `build.sh`) → `build/CoolBoarders2_PC_<commit>.zip` : `cb2native.exe`, `kit/RUNME.bat`,
`kit/RUNME.ps1`, `kit/LISEZMOI.txt` (FR/EN), `VERSION.txt` et les dossiers vides `customcostumes/` et `customboards/`
(chacun avec son `LISEZMOI.txt`), **sans aucune donnée du jeu** (le script refuse disques,
BIOS, images, sons). `RUNME.bat` appelle `RUNME.ps1` (Windows PowerShell 5.1, BOM ajouté par `kit.py`) : il trouve
le disque (argument glissé, dernier disque joué retenu dans `disque.txt`, disques du dossier en écartant BIOS et pistes
d'un `.cue`, Remix d'abord ; liste de choix s'il y en a plusieurs, sinon fenêtre « Ouvrir »), demande le BIOS s'il
manque (512 Ko, copié sous le nom attendu par l'exe), puis lance l'exe. `RUNME.ps1 -Essai` écrit ce qu'il ferait,
sans fenêtre ni lancement (tests).

### Tenues et planches perso (`src/custom.c`)

Deux dossiers à côté de l'exe, lus au lancement (onglet PERSO du menu F1 : le costume choisi de chaque rider, aperçu ;
les planches n'y sont plus depuis le 6 décembre 2026, demande du propriétaire ; les fichiers
lus et les erreurs vont dans `cb2native.log`) :

- `customcostumes/*.cb2skin.json` : les tenues du site du Remix (format des fichiers « Enregistrer la tenue » et de
  `skins/*.cb2skin.json` : v1 `png` 128 x 256, v2 `recipe`). Le calcul du site (`configuredSectors` de `app.js` :
  `fromRGBA` + `writeFBD`, texture de Compétition de Gray et Snowman sur un disque du Remix, textures de l'écran
  WEAR dans `TITLE/CHR.DAT`) est porté en C avec les arrondis de JavaScript ; les secteurs obtenus sont servis à la
  place de ceux du disque (`cdrom.c`), le `.chd` n'est jamais modifié.
  **Choix du costume** (6 décembre 2026, « jouer mes costumes sans galère ») : un costume ne s'impose plus ; chaque
  rider porte au plus un costume, le dernier choisi, gardé d'une session à l'autre (`costume_<rider>=fichier` dans
  `cb2native.ini`, `rider` = yaggi jin cindy irin jicchi nick kelly boss gray snow ; absent : tenue du jeu ; fichier
  disparu : tenue du jeu et une ligne dans le journal). `tenue_coupee=` n'est plus lu (signalé dans le journal).
  - Écran WEAR (disque européen et Remix) : Yaggi, Jin, Cindy, Irin, et sur le Remix Boss, Jicchi, Nick et Kelly.
    Gauche / droite après la dernière tenue du jeu fait défiler les costumes du rider, puis revient aux tenues du
    jeu ; le costume choisi est proposé d'emblée à l'ouverture de l'écran. Croix / START valide : la course charge
    ce costume (secteurs servis selon `G_JACKET` / `G_PANTS`). Valider une tenue du jeu enlève le costume.
    Aperçu : Yaggi..Irin exact (textures de `TITLE/CHR.DAT` envoyées en VRAM) ; Boss, Jicchi, Nick, Kelly
    approché (palette du modèle de l'écran recoloriée : recette exacte couleur par couleur, PNG peint par
    transport des couleurs), le jeu étant amené sur la bonne tenue de base par des appuis gauche / droite simulés
    (`custom_pad`, `sio.c`, manette 1 seulement ; une ligne pour ces riders : la tenue 1 ou 2).
  - Onglet PERSO du menu F1 (gauche / droite sur la ligne du rider) : Gray et Snowman (pas d'écran WEAR), Boss
    hors Remix, les tenues cachées (« slot » `_S0`..`_S2`), le disque américain ; le costume est alors imposé dès la
    scène suivante (un costume « couleur 2 » de Boss / Gray / Snowman est servi sur le fichier de la couleur 1, celle
    que le jeu charge) et l'aperçu de l'écran BOARDER suit (palette). Pour les riders à écran WEAR, l'onglet ne fait
    que présélectionner.
  Jicchi, Nick et Kelly (« rider » `jicchi` / `nick` / `kelly`, « slot » `JICCHI0`, `JICCHI1`…) : seulement sur un
  disque du Remix avec le mod crew ; leurs fichiers (modèle de course, textures des 2 tenues) sont ceux que le Remix a
  ajoutés, aux adresses écrites dans l'exe (`crew.py` ENT / ENTO, comme `CB2Id.crewLoc` du site). Vérifié : mêmes
  secteurs que le site (`tools/dev/test_crewskin.js --skins --dump` de la branche `remix` contre `--perso-dump`).
- `customboards/` : planche PNG 128 x 64 (`*.cb2board.png` ou l'« Exporter PNG » de l'éditeur du site ; tEXt
  facultatifs `cb2name`, `cb2style` = Free Style / All-Around / Alpine, `cb2type` = Type-1..3 ; autre taille :
  recadrée comme le site), carte mémoire du site (128 Ko) ou sauvegarde brute de 16 Ko. La première par ordre
  alphabétique (ou celle de `planche_perso=` dans `cb2native.ini`, gardée d'un lancement à l'autre ; vide : aucune) est écrite comme `Board.writeFile` dans une
  copie de la carte du joueur que voit le jeu (`sio.c`) : c'est la planche « Original » (`BESCES-00992BOARD1`,
  `BASCUS-94358BOARD1` sur le disque américain). Les secteurs qui diffèrent de la carte du joueur ne sont jamais
  écrits dans son `.mcd`. Dans le jeu : OPTIONS > BOARD EDIT, puis l'outil Load de l'éditeur.
  **Planche posée** : un PNG avec le tEXt `cb2slot` = place 0..20 (0-5 FREESTYLE 1-6, 6-11 ALL AROUND 1-6, 12-17
  ALPINE 1-6, 18-20 SPECIAL de chaque style) remplace ce design du jeu, comme le site du Remix (`board.js`
  `placeBoards` / `placeMenu`, branche `planches`) : `DATA/CHR/BOARD.DAT` (le design 8 bpp et, pour les designs 1-3,
  sa paire de faces 4 bpp ; contour d'origine gardé, couleurs exactes si elles tiennent, sinon médiane + k-moyennes)
  et `TITLE/MAIN_SEL.FBD` (image de la VRAM des menus) servis à la place du disque. Toutes les planches posées sont
  actives (même place : la dernière dans l'ordre des fichiers). Vérifié : 6 planches (palette exacte et quantifiée,
  faces, SPECIAL), 465 secteurs identiques à `board.js` (node), planche visible dans le hub et en course.
  **Planche de la carte posée** (6 décembre 2026) : la planche du mode board perso (celle que le jeu voit sur la
  carte : `planche_perso=` ci-dessus, sinon le fichier `BESCES-00992BOARD1` / `BASCUS-94358BOARD1` de la carte du
  joueur, dessinée dans BOARD EDIT ; 16 Ko : en-tête de sauvegarde 0x200, « ORGBOARD », style × 4 + type, somme de
  contrôle, palette 256 couleurs, image 8 bpp 128 × 64) est aussi posée sur une place, comme un PNG `cb2slot` : on la
  choisit sur l'écran BOARD même sans BOARD EDIT (retiré du Remix en v108). `planche_carte_place=` dans
  `cb2native.ini` : `auto` (défaut : le design 6 de son style, ou le design libre suivant en descendant puis la
  SPECIAL du style si des PNG `cb2slot` les ont pris), `special` (la SPECIAL de son style d'abord), `0`..`20` (cette
  place ; un PNG `cb2slot` sur la même place passe avant) ou `non` ; pas deux fois si un PNG `cb2slot` identique est déjà
  posé (l'éditeur du site exporte la planche d'une carte avec sa place). Une carte sans planche ne change rien (même
  `--hash`). Vérifié : 465 secteurs identiques à `board.js` (carte et `planche_perso=`), planche sur l'écran BOARD.
  **Jicchi, Nick et Kelly** (Remix, mod crew ; 9 décembre 2026) : leur modèle de course est celui de l'ordinateur
  (`cpurider.model`), dont la planche est peinte dans la texture du rider (deux faces 4 bpp 128 × 32, v 192..255,
  palettes 22 et 23) : la planche choisie, que la course envoie en mémoire vidéo pour tous (8 bpp en 512,0, palette
  768,495 ; joueur 2 : 512,64 et 768,502), ne s'y affichait jamais (hub : la planche choisie ; course : la leur). Quand
  des planches sont posées, leurs polygones de planche (modèle du joueur 1 et copie du joueur 2, ENT et ENT3 de
  `crew.py`) sont tournés vers la planche choisie, comme ceux des modèles FR/1P (`crew_boards`). Pas avec
  `--perso-dump` (comparaison au site, qui ne le fait pas encore). Gray et Snowman gardent leur planche : le jeu ne
  leur ouvre pas l'écran BOARD (planche « sp » fixe, d'une autre forme).

Dossiers vides ou absents : même `--hash` qu'avant. En test (`--headless`), les dossiers ne sont lus qu'avec
`--perso dossier/` ; `--perso-ini ligne` applique une ligne de `cb2native.ini` (`costume_gray=x.cb2skin.json`) ;
`--perso-dump f` impose toutes les tenues comme le site et écrit les secteurs servis (`[u32 lba][2048 octets]`,
triés) et la carte vue par le jeu (`f.mcd`, et `f.K.mcd` pour chaque planche) : comparés octet pour octet au moteur du site (node, `app.js` /
`board.js`) : 6 et 39 tenues sur le disque européen d'origine, 39 tenues sur un Remix complet (2 367 secteurs, 0 écart),
5 planches de formats différents.

### Formats du disque

Mêmes formats pour le disque européen (SCES-00992) et américain (SCUS-94358) ; `--toc disque` affiche le format, la
table des pistes et ce qui manque.

| Format | Lu | Ce qui manque |
|---|---|---|
| `.chd` (v5 : cdlz, cdzl, cdfl) | directement | rien |
| `.cue` + un `.bin` | `.cue` (`INDEX 00/01`, `PREGAP`) | rien |
| `.cue` + un `.bin` par piste (Redump : « (Track 01).bin »…) | idem, un fichier par ligne `FILE` | rien |
| `.bin` seul, disque complet | table des pistes refaite d'après les fichiers `/CDDA/BGMx.DA` du disque (début de chaque piste, prégap de 2 s) ; un `.cue` du dossier qui cite le `.bin` est pris s'il existe | rien |
| « (Track 01).bin » seul | idem | la musique (pistes CD absentes) |
| `.iso` (2 048 octets par secteur) | secteurs bruts refaits : synchro, en-tête, sous-en-têtes d'après le système de fichiers, EDC/ECC | la musique (19 / 20 pistes CD) et le son des trois films (XA) |
| `.cue` avec `MODE1/2048` (`.iso`) + `.wav` | `.iso` comme ci-dessus, `.wav` comme pistes audio (`FILE … WAVE`, aussi `MOTOROLA`) | le son des films |

Mesuré (5 600 images : démarrage, film d'intro, menus, film SBC, Tour Competition, descente) sur les deux versions :
les `.cue` à un ou plusieurs `.bin`, le `.bin` seul (complet ou piste 1 seule) et le `.iso` donnent **le même `--hash`**
(RAM et registres à chaque image) que le `.chd` ; même son au bit près pour le BIN/CUE à plusieurs fichiers ; aussi sur
15 000 images au hasard (`--hasard`), et pour le Remix écrit par les patcheurs dans chaque format (`.cue` à un ou
plusieurs `.bin`, `.cue` de la seule piste de données, `.iso`) contre le Remix `.chd`. Un `.cue` de la seule piste de
données reçoit les pistes audio d'après les `*.DA` (absentes, muettes), pour que le jeu voie la même table. Le `.iso`
se joue donc entièrement, films compris (le jeu lit les films en secteurs de 2 340 octets : sous-en-têtes et EDC/ECC
refaits identiques au disque). Ce qu'il perd, mesuré au son enregistré (`--wav`, niveau efficace) : film d'intro
4 413 → 0 (muet), film SBC 4 685 → 642 (seulement les bruitages), musique des menus 3 876 → 855, descente 4 591 →
2 159 (bruitages sans musique). Pourquoi : un `.iso` ne garde que les 2 048 octets de données de chaque secteur de la
piste 1 ; les musiques sont des pistes audio CD (absentes), et le son des films est en secteurs XA mode 2 forme 2
(2 324 octets dont l'`.iso` n'a que le début : pas décodés, muets plutôt que du bruit ; leurs données restent lisibles,
le Remix range des fichiers à la fin des films). Un bandeau le dit au lancement (10 s)
et le journal `cb2native.log` aussi ; pour la musique, mettre l'autre version du jeu à côté (onglet SON).

Touches : flèches, X = croix, C = rond, S = carré, D = triangle, Entrée = START, Retour arrière = SELECT,
Q/E = L1/R1, A/Z = L2/R2, Échap = quitter. Les manettes (Xbox, DualSense, DualShock 4, autres) sont reconnues toutes
seules, en USB comme en Bluetooth ; touches à changer dans l'onglet MANETTES du menu.
F1 ou Échap : menu (manette : L3+R3) ; F2 : graphismes d'origine / nouveaux (clic du stick droit seul) ; F3 : compteur
d'images ; F4 : GPS du parcours ; F5 : sauvegarde
rapide (stick droit enfoncé + LB) ; Maj+F5 ou F9 : la recharger (stick droit enfoncé + RB) ; Alt+Entrée ou F11 : plein
écran ; Tab maintenu : accéléré.

Tests sans fenêtre : `cb2native.exe --headless 3000 --press 2200-2206:START --shot 2300:titre.png --wav son.wav disque.chd`
(`--toc` : format et table des pistes du disque, puis sortie ; `--no-cd-audio` coupe la musique pour n'écouter que les voix du SPU, `--trace` journalise CD / SPU / carte,
`--card f.mcd` branche une carte, `--perso dossier/` lit ses tenues et planches perso, `--musiques-de autre.chd` joue les musiques de l'autre version, `--menu-key F:onglet:ligne` actionne une ligne du menu à l'image F,
`--menu-shot onglet img.png` capture le menu à la fin (`--menu-ligne N`, `--menu-taille 1920x1080`), `--scale N` rend en xN ; sans fenêtre, x1 par défaut ; `--no-subpixel` garde les sommets entiers, `--no-perspective` le placage affine, `--no-ciel` les fonds d'origine (pixels) ;
`--savestate F:etat` prend une sauvegarde rapide juste après l'image F, `--loadstate etat` part d'une sauvegarde
rapide et reprend à son image (`--hash` : même empreinte que la partie continue) ; `--passer-intro`, `--jauge`,
`--trace-jauge` (état du saut et charges du rider à chaque image), `--ecran F:img.png` capture la fenêtre entière,
jauge comprise ; en test en fenêtre, `--savestate F:etat` fait comme F5 à l'image F et `--loadstate etat` comme F9 à
l'image 2). `--record F-G:dossier[:LxH]` enregistre les images F à G (`video.rgb` rgb24 à 60 i/s sur une toile 1920 x 1080,
4:3 au milieu ou 16:9 plein cadre selon la scène, images intermédiaires avec `--interp`) et le mixage final du son
(`audio.wav`) ; `src/record.c`. La vidéo promo du site se monte d'une commande avec `tools/promo.py` (ffmpeg : séquences
scriptées, cartons, comparaison avant / après, logo final).

## Remerciements

Merci à CorrieDivitt pour les symboles et les notes de la version US (SCUS-94358) publiés avec son recompilateur
[Cool-Boarders-2-recomp](https://github.com/CorrieDivitt/Cool-Boarders-2-recomp) (licence PolyForm Noncommercial
1.0.0). Il nous a autorisés à reprendre son travail ; seuls des noms et des adresses en ont été repris (portés vers le
PAL, aucune ligne de son code), signalés par « nom : CorrieDivitt ». Correspondance et désaccords : [docs/symboles_us_corrie.md](../docs/symboles_us_corrie.md).
