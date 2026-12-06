# Compétition : manches, qualifications et départ en handicap

Chaque manche du Tour Competition = « 1st STAGE » (épreuve de figures de qualification, overlay **SBC1**, mode
`0x80057420` = 0) puis « 2nd STAGE » Boarder Cross (overlay **SBC2**, mode 1). `0x80057458` = manche (piste),
`0x8005745C` = numéro de l'épreuve dans la manche (0 puis 1), `0x8005741C` = piste de l'épreuve en cours.

## Effectif (8 × 0xA8 octets à 0x80057464, indexé par rider, joueur = `g_rider` 0x80057408)

| Champ | Contenu |
|---|---|
| +0x00 | rider de l'ordinateur / figure (selon l'épreuve) |
| +0x02, +0x04 | points des 2 essais de la qualification (-1 = pas encore joué) |
| +0x06… | noms des figures (« <Miss> »…) |
| +0x8E (h) | **écart de départ** du Boarder Cross, en 1/100 s (meilleur = 0, dernier ≈ 22 s) |
| +0x90 (w) | le même × 10 |
| +0x94… | places des Boarder Cross des manches (-1 = pas couru) |

Le Boarder Cross part **en handicap** : chaque rider s'élance avec son écart. SBC1 écrit les écarts d'après le
classement de la qualification (manche 1 : 0, 4,00, 7,91, 11,53, 13,73, 15,79, 18,22, 22,22 s). Mettre l'écart du
joueur à 10 s le fait partir 4e (vérifié dans l'émulateur). Le « START RANK » de l'écran de la manche ne vient pas
de ces écarts : c'est `0x80057460` (place du joueur à la qualification, 0 = 1er ; 7 au début d'une Compétition), écrit
par le jeu à la fin d'une qualification jouée et recopié par l'exe (0x8001CC1C : `lw 8(s4)`, s4 = 0x80057458) dans le
bloc de l'écran de chargement 0x800583D0 (+0 manche, +4 épreuve, +0x10 START RANK, +0x14 CLEAR RANK, -1 = absent),
lu par `func_80014450` (v98 ; vérifié dans Beetle PSX : qualification jouée avec 999 points → 0 → « 1st »).

## Fin d'une épreuve dans SBC1

`sbc1_entry` lance l'épreuve par `jal func_80062804` (0x8005B058 : écran de la manche, épreuve, résultats → code de
sortie), puis selon le mode (table 0x8008AA4C) : mode 0 → mode 1, nettoyage, `func_8001C748(ctx, 2)` qui met en
file les fichiers de l'épreuve suivante et rend la transition. Les « scènes » passées à `func_80014360` par la boucle
principale sont des transitions (7 = écran de chargement…), pas des numéros d'overlay : l'overlay et ses fichiers
sont dans la file du contexte (`sp+0x10` de `main`, lue par `func_80012448` en tête de boucle).

## Mod `skipq` (v25)

Au choix sur l'écran « 1st STAGE » : START = qualifications jouées ; SELECT maintenu + START = passées.
À 0x8005B058, en mode 0 et SELECT tenu (manette 0x8004FBF0, bit 0x100) seulement : écarts écrits directement (joueur 4e = 11,50 s ; les 7 autres écarts aux riders
de l'ordinateur, décalés à chaque manche), essais à 0, `0x8005745C` + 1, `0x8005741C` = piste de la manche, puis
« retour » du code 3 : la fin d'épreuve normale de SBC1 enchaîne sur le Boarder Cross. v98 : `0x80057460` = 3 aussi
(START RANK 4th, comme la place de départ ; avant : 8th, la valeur du début de Compétition). L'écran « 1st STAGE » reste
affiché (c'est là que se fait le choix ; le retirer bloque le chargement de l'épreuve). Code dans `func_800291CC` (fonction morte de l'exe), voir remix/skipq.py.
Échecs instructifs : forcer l'overlay depuis la boucle principale charge les fichiers de la mauvaise épreuve (la file
est lue avant le chargement de la scène) ou bloque le chargement.


## SELECT seul sur l'écran « 1st STAGE » (v26)

L'écran « 1st STAGE … PRESS START » est l'écran de chargement du jeu (`func_80014450` de l'exe, appelé par la boucle
principale avant l'entrée de l'overlay) : il attend START ou CROIX (masque 0x840 sur les nouveaux appuis, en 0x80014984
et 0x800149B4). Le mod `skipq` ajoute SELECT (0x940) : SELECT seul quitte l'écran, et il est encore enfoncé (copie de la
manette 0x8004FBF0) quand l'étape commence, donc les qualifications sont passées. Vérifié dans l'émulateur : SELECT →
« 2nd STAGE BOARDER CROSS » (mode 1, compteur d'étapes + 1) ; START → qualifications jouées.

## Texte « SELECT TO SKIP TO RACE » (v68)

Sous PRESS START de l'écran « 1st STAGE » (Compétition, mode 0, épreuve 0 de la manche), une ligne jaune. L'écran
(`func_80014450`) vide sa table d'ordre de 2 entrées à chaque image (ClearOTag en 0x800149D8) puis lie tous ses
sprites dans l'entrée 0 : le dernier lié est dessiné en premier. `sktx` (fonction morte `func_80013940` de l'exe,
retirée des caves de crew qui ne l'utilisait pas) appelle ClearOTag puis lie la ligne en premier (dessinée en dernier,
par-dessus les images), avec la routine de texte du jeu (`func_80012CA0`, structure de police de l'écran en sp +
0x2228, palette 0x733E), dans un tampon de primitives privé (0x801F6000, deux moitiés). Vérifié : visible au-dessus
de l'image de la piste, rien au démarrage, SELECT passe toujours au Boarder Cross.

## Sauter le 2e essai (v69)

La boucle de l'épreuve de SBC1 (`func_80062804`) joue chaque essai avec `func_8005BFB8` (le saut puis ses résultats ;
appelée en 0x800629E4 et 0x80062AF0), qui rend 2 après le 1er essai (on enchaîne le 2e) et 1 après le 2e (épreuve
finie) — relevé dans l'émulateur par un journal posé sur ces appels. `sk2` (fonction morte `func_80071BD4` de SBC1)
change ce 2 en 1 si SELECT est tenu à ce moment (copie de manette 0x8004FBF0, rafraîchie par le système à chaque
image ; Compétition, mode 0) : sur les résultats du 1er essai, START avec SELECT tenu (≈ une demi-seconde) termine
l'épreuve, le 2e essai reste « non joué » (-1) et le Boarder Cross se charge. SELECT seul ne quitte pas cet écran
(son test de START n'a pas été trouvé : les tests 0x800 de `func_8005BFB8` changés en 0x900 n'y font rien).
Vérifié : SELECT + START → mode 1, 2e essai à -1 ; START seul → 2e essai joué ; SELECT sur « 1st STAGE » → toujours
le Boarder Cross directement.

## EXIT après une manche gagnée (v74)

Le menu de fin de manche (NEXT ROUND / GEAR SELECT / SAVE) est dessiné par `func_80085AFC` de SBC2 à partir d'une
table de sprites (10 octets : uv, largeur, hauteur, CLUT, tpage ; copiée de D_8008E9A8), y = 0x60 + 0x18 × i ; le
contexte du menu (sp + 0x130 de `func_800824C0`, passé à `func_80082854`) a le mode en + 0, le drapeau SAVE en + 0x34
(2 ou 3 lignes), le curseur en + 0x38 et le résultat en + 0x3C (0 NEXT ROUND, 1 GEAR SELECT, 3 RETRY, -1 EXIT). Le
menu du GAME OVER (`func_80085804`, RETRY / EXIT) rend -1 pour EXIT. Le Remix (boost.py `exit_ops`) dessine en 4e ligne
le sprite EXIT du GAME OVER (`exd`, sur la sortie de la boucle des lignes, 0x80085D3C), laisse le curseur descendre
d'une ligne de plus (0x80083310 : drapeau + 2) et, X sur EXIT (`exs`, sur le chemin « pas SAVE » 0x80083390), rend -1 :
retour au titre, comme le EXIT du GAME OVER. Vérifié dans l'émulateur (manche gagnée : CPU à 60 s de handicap).

v77 : après un SAVE, le jeu remet le drapeau SAVE (+ 0x34) à 0 et la ligne SAVE disparaît : EXIT devient la 3e ligne.
`exd` dessine EXIT en ligne 2 + drapeau, `exs` reconnaît EXIT à « curseur == drapeau + 2 », et le test du X sur SAVE
(0x80083354 « curseur == 2 ») passe par `exv`, qui ne le prend que si le drapeau est levé. Vérifié : manche gagnée →
SAVE (« Save successful ») → EXIT → titre → Compétition LOAD → la coupe reprend à la manche 2 (Sunset Downhill).
