# Galerie communautaire : le format « calque » (`.cb2calque.png`)

Les joueurs partagent leurs tenues (Costume Editor) et leurs planches (Board Editor) par un formulaire d'issue GitHub.
Une Action vérifie le fichier et ouvre une pull request vers `remix` ; la création n'est publiée qu'après la fusion par
le propriétaire. Règle des données du jeu : **un calque ne contient que ce que le joueur a peint, jamais un pixel de la
texture d'origine**. Chez chaque joueur, l'éditeur recompose : texture d'origine lue sur **son** disque + calque.

| Où | Quoi |
|---|---|
| `main` : `.github/ISSUE_TEMPLATE/creation.yml` | formulaire « Partager une création / Share a creation » (FR + EN) |
| `main` : `.github/workflows/creation.yml` | l'Action (issue ouverte / modifiée / étiquetée `creation`, ou lancée à la main) |
| `main` : `.github/galerie/creation.py` | validation, ré-encodage, vignette, branche + pull request, commentaire (Python seul) |
| `main` : `.github/galerie/test_creation.py` | tests (fichiers synthétiques, simulation complète de l'Action) |
| `remix` : `site/remix/galerie.js` | module des éditeurs : export, recomposition, partage, lecture de la galerie |
| `remix` : `site/remix/galerie/` | la galerie publiée : `index.json` + `<type>/<id>/` |
| `remix` : `tools/dev/test_galerie.js` | tests de `galerie.js` (Node 18+) |

## Le fichier `.cb2calque.png` (version 1)

- **PNG RVBA 8 bits**, non entrelacé, aux dimensions de la texture du jeu :
  - tenue : **128 × 256** (même repère que la texture FBD de l'emplacement : celui de l'éditeur, `CB2.TW × CB2.TH`) ;
  - planche : **128 × 64** (lignes 0-31 = dessus, 32-63 = dessous, nez à gauche : celui de `Board.W × Board.H`).
- **Alpha 0 ou 255, rien d'autre** : 255 = texel peint par le joueur (sa couleur), 0 = non peint (la texture de base
  reste ; RVB mis à 0). La transparence partielle est refusée (la texture du jeu est en 4 / 8 bits à palette).
- Métadonnées dans un bloc **`tEXt`** de mot-clé `cb2calque` : JSON en ASCII (caractères non ASCII échappés `\uXXXX`) :

```json
{"format":"cb2calque","version":1,"type":"tenue","rider":"yaggi","slot":"FRM1_00","partie":"haut",
 "base":"original:FRM1_00","name":"Père Noël","author":"Pseudo","licence":"CC-BY-4.0"}
{"format":"cb2calque","version":1,"type":"planche","style":1,"boardType":2,
 "base":"original:7","name":"Flammes","author":"Pseudo","licence":"CC-BY-4.0"}
```

| Champ | Valeurs |
|---|---|
| `type` | `tenue` ou `planche` |
| `rider` (tenue) | `yaggi jin cindy irin boss gray snow` (ids de `CB2.RIDERS`) |
| `slot` (tenue) | l'emplacement de l'éditeur : `FRM1_00`…`FRM1_22`, `FRM2_*`, `FRFM1_*` / `FRFM2_*` (+ `_S0..S2` cachées), `BOSS0/1`, `GRAY0/1`, `SNOW0/1` |
| `partie` (tenue) | `haut` (veste), `bas` (pantalon), `tout` : description pour la galerie (le calque couvre ce qu'il couvre) |
| `style`, `boardType` (planche) | 0-2 (Free Style, All-Around, Alpine) et 0-2 (Type-1 à 3), comme la sauvegarde de planche |
| `base` | `vierge` : peint sur le fond neutre (mannequin sans disque, planche blanche) ; `original:<id>` : peint par-dessus la texture du jeu `<id>` (tenue : un emplacement du même rider ; planche : n° 0-20 du motif dans `/DATA/CHR/BOARD.DAT`, dans l'ordre de `Board.originals()` : 0-17 = style × 6 + n, 18-20 = SPECIAL) |
| `name`, `author` | 2-40 et 2-30 caractères : lettres, chiffres, espaces, `- . ' ’ ! , & +` ; pas de lien |
| `licence` | `CC-BY-4.0` (Creative Commons Attribution 4.0 : réutilisation libre en citant le pseudo) |

Un champ inconnu est ignoré ; une `version` plus grande que celle du lecteur est refusée.

### Export (dans l'éditeur) : différence pixel à pixel

`calque = Galerie.exporterCalque(modifiée, originale)` : un texel n'est gardé que s'il est opaque dans la texture
modifiée **et** différent de l'originale. Un texel repeint de sa couleur d'origine n'apporte rien et serait un pixel du
jeu : il part. Une image importée qui recopie toute la texture (modèle « Template » repeint ailleurs) est ainsi réduite
à ce qui a vraiment changé. Sans disque (mannequin), la surcouche de l'éditeur est déjà un calque :
`Galerie.exporterCalque(surcouche, null)` la normalise (alpha ≥ 128 → 255, sinon 0).

### Recomposition (chez le joueur)

`texture = Galerie.recomposer(base, calque)` : chaque texel d'alpha 255 remplace celui de la base. La base est choisie par
`Galerie.baseDe(meta, avecDisque)` :

- planche `vierge` → `Galerie.fondNeutre('planche')` (blanc 245) ; planche `original:<n>` → `Board.originals(BOARD.DAT)[n].rgba`
  lu sur le disque du joueur (sans disque : fond neutre) ;
- tenue `original:<slot>` → texture de `<slot>` lue sur le disque (`CB2.toRGBA(CB2.readFBD(...), pm)`) ;
- tenue `vierge` → texture de son `slot` lue sur le disque (les texels non peints gardent la tenue du jeu, comme un
  `.cb2skin.json` aujourd'hui) ; sans disque : `Galerie.fondNeutre('tenue')` (gris du mannequin).

La texture recomposée passe ensuite par le chemin habituel de l'éditeur (palettes 4 bits, écriture FBD / sauvegarde de
planche) : le calque ne change rien à l'écriture sur le disque.

## La galerie publiée (`site/remix/galerie/`)

```
galerie/index.json                 {"version": 1, "items": [ une création par ligne, triées par date ]}
galerie/tenue/<id>/calque.png      le calque, RÉ-ENCODÉ par l'Action (seuls IHDR, tEXt cb2calque, IDAT, IEND)
galerie/tenue/<id>/vignette.png    280 × 272 : mannequin neutre de face + la feuille de texture
galerie/tenue/<id>/meta.json       métadonnées + id, issue, date, couverture, sha256 du calque
galerie/planche/<id>/...           vignette 272 × 104 : les deux faces sur une silhouette de planche vierge
```

`<id>` = nom simplifié + numéro de l'issue (`pere-noel-42`). Entrée de l'index :
`{id, type, dir, name, author, base, licence, issue, date, rider, slot, partie | style, boardType}`.
Les vignettes sont dessinées par l'Action, sans aucune donnée du jeu : le mannequin est celui de l'éditeur (mêmes
zones `MAN_AREAS`, même géométrie) et la planche une silhouette dessinée ; là où la base est l'original, la feuille de
texture montre un damier (la texture viendra du disque du joueur).

## Vérifications faites par l'Action (refus commenté sur l'issue, en français et en anglais)

Case de licence cochée ; un seul fichier joint, hébergé par GitHub (`github.com/user-attachments/…`), 256 Ko au plus ;
PNG valide (sommes de contrôle, blocs critiques connus, décompression bornée), 8 bits, non entrelacé, dimensions exactes ;
alpha 0 / 255 ; au moins 8 texels peints ; métadonnées cohérentes avec le formulaire (type, rider) ; emplacement connu
du rider ; base valide ; nom et auteur propres. Si GitHub retirait le bloc `tEXt`, les champs « Code technique » et
« Base » du formulaire (préremplis par l'éditeur) suffisent. Avertissement dans la pull request (pas de refus) si un
calque sur base originale couvre plus de 90 % de la texture : vérifier à l'œil qu'il ne recopie pas le jeu.

Le propriétaire fusionne (publié) ou ferme (refusé), puis ferme l'issue. Modifier l'issue relance la vérification et
met à jour la même branche `galerie/creation-<n>` et la même pull request (utile aussi après un conflit sur
`index.json` : la branche est refaite depuis le `remix` du moment). Relance manuelle : Actions → Galerie → Run
workflow → numéro de l'issue.

## Branchement dans les éditeurs (à faire)

`<script src="galerie.js"></script>` puis un bouton « Partager ma création / Share my creation » :

```js
// tenue (app.js) : texture affichée = S.cur.orig + S.cur.over
const calque = S.cur.blank ? Galerie.exporterCalque(S.cur.over, null) : Galerie.exporterCalque(composite(), S.cur.orig);
await Galerie.partager(calque, { type: 'tenue', rider: S.cur.r.id, slot: S.cur.s.id, partie,   // 'haut' | 'bas' | 'tout'
  base: S.cur.blank ? 'vierge' : 'original:' + S.cur.s.id, name, author });
// planche : img (128 × 64), base = l'original chargé (index dans origs) ou une planche blanche
await Galerie.partager(Galerie.exporterCalque(img, baseOrig ? baseOrig.rgba : Galerie.fondNeutre('planche')),
  { type: 'planche', style: +$('#bStyle').value, boardType: +$('#bType').value, base: baseOrig ? 'original:' + origs.indexOf(baseOrig) : 'vierge', name, author });
```

`Galerie.partager` télécharge `<nom>.cb2calque.png` et ouvre `Galerie.urlFormulaire(meta)` :
`https://github.com/soaresden/Cb2Remix/issues/new?template=creation.yml&title=…&nom=…&auteur=…&code=…&base=…&type=…&rider=…&partie=…`
(le joueur glisse le fichier dans le champ « Fichier du calque » et coche la case). `Galerie.preparer` fait la même chose
sans rien télécharger ni ouvrir (octets, nom, URL). Lecture : `Galerie.chargerIndex('galerie/', { type: 'tenue', rider })`
→ liste avec `vignette`, `calque`, `metaUrl` ; `Galerie.chargerCalque(item)` → `{ rgba, meta }`, à recomposer avec
`Galerie.recomposer(base, rgba)` ; pour l'éditeur de tenues, `S.cur.over.set(Galerie.enSurcouche(rgba))` suffit.
