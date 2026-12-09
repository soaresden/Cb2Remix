# Progression et 100 %

## La sauvegarde

Fichier de carte mémoire `BESCES-00992SAVE0` (USA : `BASCUS-94358SAVE0`), un bloc de 8 Ko écrit par `func_800189EC`
(exe) : en-tête de carte (« SC », titre, icône) sur 0x200 octets, puis à 0x21C la taille (0x998) et les données remplies
par `func_80018EB4`. Les 26 premiers octets de données (à 0x220) sont une copie de 0x80057434–0x8005744D :

| Adresse (PAL) | Contenu |
|---|---|
| 0x80057438 / 743A | secret de Bear in the Forest (0xFFFF dans les deux, voir plus bas) ; dans le Remix : les 32 interrupteurs de l'écran REMIX (`remix/options.py`), le secret passe au bit 11 de 0x80057440 |
| 0x8005743C | pistes ouvertes au Free Style (3 au départ, 10 après un podium en Compétition) |
| 0x8005743E | pistes ouvertes au Free Style en Mirror (3 après ce podium, 10 après un podium en Compétition Mirror) |
| 0x80057440 | riders : 0x0F au départ ; 0x10 Boss, 0x20 Gray, 0x40 Snowman (Remix : bit 11 secret de l'ours, bits 12..15 interrupteurs) |
| 0x80057442 | planches SPECIAL (bits 0, 1, 2) |
| 0x80057444 | mode Mirror débloqué |
| 0x80057446 | mode Hard débloqué (Remix v128 : + 4 = Hard + Mirror débloqué) |
| 0x80057448 / 744A / 744C | trophées du Free Style : 10 bits chacun (bit = piste), dans l'ordre temps / figures / total |

Suivent les records (0x800582F8…, 10 × 0xC0 octets de classements par piste, etc.).

### Le fichier en détail (PAL, relu pour la v115)

Un seul fichier, `bu00:BESCES-00992SAVE0` (1 bloc), pour la progression **et** la partie de Compétition en cours. Le
nom est écrit trois fois : exe 0x800102E8 (écriture de la progression), exe 0x80010514 (LOAD), SBC2 0x8008EA6C
(SAVE de la Compétition). Signature « CB2ASAVE » : exe 0x80010300 / 0x80010508 / 0x8001052C. Titre de carte fixe
(SJIS « COOL BOARDERS 2 System Data », exe 0x8001030C), palette 0x80010350, icône 0x80010370.

| Décalage dans le fichier | Contenu |
|---|---|
| 0x000..0x1FF | en-tête de carte (« SC », titre, icône) |
| 0x200 | « CB2ASAVE » |
| 0x208 | somme de contrôle des 16 octets à 0x20C |
| 0x20C | décalage de la progression depuis 0x200 (0x1C ; 0 = absente) |
| 0x210 | décalage de la Compétition depuis 0x200 (0x9B4 ; 0 = absente) |
| 0x214 / 0x218 | sommes de la progression (0x998 octets) / de la Compétition (0xC4 octets) |
| 0x21C..0xBB3 | progression : taille 0x998, copie de 0x80057434..0x8005744D, records |
| 0xBB4..0xC77 | Compétition en cours (bloc de 0xC4 octets, ci-dessous ; case 1 du mod `saves`) |
| 0xC78..0xED0 | Remix, mod `saves` : cases 2..4 de Compétition, 0xC78 + 0xC8·(k - 2) = [u32 somme][bloc de 0xC4 octets] (taille ≠ 0xC4 : vide) |
| 0xED0..0xED3 | Remix, mod `retry` (vNN) : Retry utilisés de la case k en 0xED0 + k - 1 = (0xA0 \| n) xor l'octet bas de la somme du bloc de la case (autre valeur : 0 utilisé) |
| 0xED4..0x1FFF | inutilisé (relu et réécrit tel quel) |

Somme de contrôle : exe 0x80018320(ptr, len), rotation + ou exclusif, graine 0x6B383658. Toute écriture est une
lecture-modification-écriture du fichier entier (exe 0x80018B5C), donc la progression et la Compétition se gardent
l'une l'autre. Entrées/sorties : open 0x8003CC1C, seek 0x8003CC2C, read 0x8003CC3C, write 0x8003CC4C, close 0x8003CC5C.

Bloc de Compétition (rempli par SBC2 0x80086140(a0 = bloc, a1 = 0x80057458), relu par exe 0x800197EC) :

| Décalage | Contenu |
|---|---|
| +0x00 | taille 0xC4 (u32) |
| +0x04 | manche à reprendre (manche courante 0x80057458 + 1) |
| +0x06 | rider (0x80057408) ; Remix v132 (mod `riders` avec `crew`) : octet haut = alias de crew k (1 Jicchi, 2 Nick, 3 Kelly ; 0 = aucun), écrit par SBC2 0x80086158, relu au LOAD par l'exe 0x80019844 dans ALIASV 0x8001FBC4 ; +0x08 0x8005740A ; +0x0A tenue 0x8005740C ; +0x0C 0x8005740E ; +0x0E 0x80057410 |
| +0x10 / +0x12 | **HARD** (0x8005742C) / **MIRROR** (0x8005742E) |
| +0x14 + 2·i | équipe : rider i (0x80057464 + 0xA8·i), i = 0..7 |
| +0x24 + 0x14·i | places du rider i, 10 manches (équipe +0x94 = 0x800574F8 + 0xA8·i) |

Le bloc est plein (aucun octet libre). Au LOAD, exe 0x800197EC vérifie taille et somme, remet tout en place et
recalcule le nombre de manches 0x80057432 (10 en HARD, 9 sinon) : **le jeu d'origine garde donc HARD et MIRROR**
(vérifié dans Beetle PSX, v115).

Appels : SAVE du menu de manche, SBC2 0x80083460 → 0x8008601C (nom, 0x80018B5C, 0x80086140, sommes, écriture) ;
progression, exe 0x800189EC (rempli par 0x80018EB4), appelé par 0x80018430 (sauvegarde automatique 0x80018460),
0x800185CC, MODE_SEL 0x800683F4 et ENDING 0x8005D520 ; LOAD, MODE_SEL 0x800684BC → exe 0x8001961C → 0x80019724
(en-tête, progression ; appelé en 0x800196A4) → 0x800197EC (Compétition). Autres appels de carte de MODE_SEL :
0x80068478 → 0x80017F20 (aussi MAIN_SEL 0x80074628, SBC2 0x800833CC), 0x80068518 → 0x80018414. Machine d'états de
l'écran carte de MODE_SEL : variable 0x8007222C, code vers 0x800683A0..0x80068660.

## Conditions (lues dans le code)

- **Mirror** et pistes : podium (top 3) en Compétition (`ENDING` `func_8005D208`) ;
- **Hard** et les 10 pistes : podium en Compétition Mirror ;
- **Hard + Mirror** (ajouté par le Remix, L1 + R1 + ✕) : depuis la v128, podium en Compétition **Hard** (ENDING
  réécrit par `remix/hmorder.py` : bit 2, valeur 4, de 0x80057446) ; avant, disponible dès que le Hard l'était. Gagner
  en Hard + Mirror ne débloque rien de plus. (Ce document disait que 0x80057438 et 0x8005743A n'étaient jamais lus par le jeu : c'est faux,
  ce sont les drapeaux du secret de Bear in the Forest, ci-dessous, lus et écrits par pointeur, 0x800A3DAC + 4 / + 6
  dans FREE.BIN.) ;
- **Boss** : 1re place en Compétition Mirror ;
- **Snowman** : 1re place en Compétition après avoir débloqué le Hard, **ou** les 30 trophées du Free Style (FREE) ;
- **Gray** : half-pipe ≥ 376 (37,6 points, HP `sltiu s2, 0x178`), **ou** toutes les figures du Big Air Master (TM) ;
- **planches SPECIAL** : records du Free Style (compteurs de trophées, conditions exactes à confirmer) ;
- les tenues cachées de Cindy et Irin ne sont pas sauvegardées (code manette dans le jeu d'origine ; toujours là avec le
  mod `outfits`).

## Le secret de Bear in the Forest (« le bruit de l'ours »)

En **Free Style** sur Bear in the Forest (piste 2), cinq lignes de déclenchement d'attribut 55 partent chacune du tronc
d'un sapin (lignes 255, 256, 257, 258 et 351, vers 10 %, 48 %, 61 %, 87 % et 99 % de la piste). Couper les cinq dans une
même descente, dans n'importe quel ordre (FREE `0x80072230`, liste au rider +2114, compte +2124, remis à 0 à chaque
départ) : le jeu met 0xFFFF dans 0x80057438 et 0x8005743A (pointeur 0x800A3DAC = 0x80057434, + 4 et + 6), lève le
drapeau de sauvegarde automatique 0x80048054 et joue la voix n° 26 de la banque du Free Style (`FR1P<n>A/B` ; le son
26 change avec la banque, sans doute selon le rider). Chaque ligne coupée joue aussi le bruitage n° 32 de la piste.

Effet : quand une course du Free Style est préparée (FREE `0x80062CE8`, en venant du menu ; pas au Restart du menu
de pause, vérifié dans le portage), 0x8005743A est copié dans 0x8005744E
(drapeau A) et 0x80057438 dans 0x80057450 (drapeau B). Les autres overlays de course (SBC1, SBC2, BP, HP, OMT, TM, VS,
COMB) **mettent ces deux drapeaux à 0** : le secret ne sert qu'en Free Style. En course, Rond tenu :
- **Rond + L2** (drapeau B) : tableau des notes de la dernière figure, critère par critère, à gauche (TOTAL, SPEED,
  FAKIE, BACKSIDE, TRICK1, TRICK2, HOLD, LANDING, SPIN, FLIP, 3D, LENGTH) ;
- **Rond + R2** (drapeau A) : nom de la figure sous le rider (affiché d'office au départ avec le drapeau A).

Le Remix range ses interrupteurs dans 0x80057438 : depuis la v109, le correctif `bear` (`remix/bearsecret.py`, appliqué
avec n'importe quel mod) fait écrire le secret au bit 11 de 0x80057440 (sauvegardé, remis à 0 par une nouvelle
partie) et fait copier ce bit dans les deux drapeaux à la préparation de la course ; avant, une carte du Remix ouvrait Rond + L2 / Rond +
R2 en Free Style sans le secret, et le secret coupait les 32 options d'un coup.

Les guides en ligne (GameFAQs, SuperCheats, Neoseeker… lus via des résumés de recherche) donnent les mêmes
conditions, avec des seuils de half-pipe variables (37,5 à 38) ; le code dit 37,6.

## Page Progression du site

Onglet « Progression » : ouvre la carte mémoire (.srm de pcsx_rearmed sur Batocera, .mcr, .mcd, .mc, .gme, .vmp, .mcs,
.psv), coche ce qui est gagné et donne le pourcentage (38 objectifs : 3 riders, Mirror, Hard, 3 planches, 30 trophées).
À valider avec une vraie sauvegarde de joueur (l'ordre temps / figures / total des trophées surtout).

## Page dans le jeu (mod `progress`, Remix v20)

Sur l'écran de sélection de mode, **maintenir SELECT** affiche un panneau en 3 colonnes (nom, état, ce qu'il faut
faire), en anglais comme le reste du jeu :

| Ligne | État | Aide affichée |
|---|---|---|
| PROGRESS | xx % | |
| BOSS | OK / -- | 1ST IN MIRROR COMP. |
| GRAY | OK / -- | HALFPIPE 37.6/MASTER |
| SNOWMAN | OK / -- | 1ST HARD/30 TROPHIES |
| MIRROR | OK / -- | COMPETITION PODIUM |
| HARD | OK / -- | MIRROR COMP. PODIUM |
| HARD+MIRROR | OK / -- | HARD COMP. PODIUM (v128 ; avant : L1+R1+X (WITH HARD)) |
| COURSES | n/10 | COMPETITION PODIUM |
| MIRROR CRS | n/10 | MIRROR COMP. PODIUM |
| SPECIAL | n/3 | FREE STYLE RECORDS |
| TROPHIES | n/30 | BEAT EACH RECORD |

Pistes : `0x8005743C` = nombre de pistes ouvertes au Free Style (3 au départ, 10 après un podium en Compétition),
`0x8005743E` = en Mirror (3 après ce podium, 10 après un podium en Compétition Mirror). Le pourcentage compte 40
objectifs (Hard + Mirror affiché mais pas compté), comme l'onglet Progression du site.

Comment c'est fait (`remix/progress.py`) :
- le code et les textes (1,4 Ko) sont ajoutés à la fin de `MODE_SEL.BIN`, qui passe à 82 secteurs : le fichier va
  dans les derniers secteurs du film du générique `STAFFE.STR` (coupé de 0,5 s), comme MAIN_SEL pour les tenues ;
  sa taille ne doit pas tomber pile sur un multiple de 2048 (le chargeur lit alors un secteur de trop et le jeu plante) ;
- le tas de MODE_SEL commençait juste après le fichier (table des débuts de tas des overlays dans l'exe,
  0x800100B0 + 4 × index) : l'entrée de MODE_SEL passe de 0x800832C8 à 0x80083EA8 ;
- crochet : la fonction de la télé (`func_80064200`) appelle `func_8002E228` (numéro du tampon d'affichage) à
  0x800643B4 ; l'appel passe par la routine, qui rend le même résultat ;
- texte : routine du jeu `func_80012CA0` (police du menu 8×12 en VRAM (512,48), descripteur 0x80070648), primitives
  dans un tampon à part de 2 × 8 Ko à 0x801F2000 / 0x801F4000 (au-dessus du tas, qui s'arrête à 0x801F1E00), insérées
  en tête de l'OT (entrée 0, devant tout), fond = un TILE bleu nuit ; coordonnées centrées sur l'écran.
