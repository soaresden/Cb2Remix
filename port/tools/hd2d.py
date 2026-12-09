# Textes redessinés (exe natif) : recettes des éléments 2D du jeu refaits en vectoriel.
#
# Chaque élément (titre de l'écran des modes, bandeau…) est reconnu par l'exe à son empreinte (couleurs décodées de
# ses texels, calculées sur le disque du joueur) et redessiné à la résolution de l'écran : contours d'une police libre
# (port/polices/, OFL), couleur de remplissage ligne par ligne (les bandes et dégradés du jeu), ombre / contour.
# Ce script mesure tout cela sur les éléments d'origine et écrit port/src/hd2d_recettes.c (contours des lettres déjà
# placés, en 1/32 de texel ; couleurs ; empreintes) : aucune image du jeu, seulement des nombres.
#
# Familles : les textes d'une même écriture du jeu (les chiffres d'un même compteur, les étiquettes d'un même menu, les
# places 1st..8TH…) partagent une famille ; après la mesure, les paramètres de la famille sont unifiés (police, graisse,
# rayon du contour, ombre : médiane ; couleurs de remplissage : médiane ligne par ligne des membres de même taille et de
# même teinte) et un rapport liste les écarts corrigés. Sans cela, chaque glyphe mesuré à part a sa propre épaisseur et
# son propre blanc, et un « 33 » ressort dans « 0'33"000 ».
#
# Entrée : des vidages de l'exe (éléments 2D + mémoire vidéo), faits depuis le disque du joueur, par exemple :
#   cb2native.exe --headless 2800 --press ... --dump-2d 2700:modes.bin disque.chd
# Usage : python hd2d.py DOSSIER_DES_VIDAGES [AUTRES_DOSSIERS...] (tous les .bin des dossiers sont parcourus ; disque
#   d'origine et Remix : les glyphes que le Remix redessine ont d'autres empreintes)
#   HD2D_CACHE=fichier.pkl : cache des mesures (hors dépôt), pour ne pas recommencer l'ajustement à chaque fois.
#   HD2D_SAUF=fam1,fam2 / HD2D_SEULEMENT=fam : familles exclues / seules gardées (pour avancer par étapes).
import sys, os, struct, math, pickle, tempfile
import numpy as np
from ttf import Font

NL = chr(10)
ICI = os.path.dirname(os.path.abspath(__file__))
POL = os.path.join(ICI, '..', 'polices')
FONTS = {'changa': 'ChangaOne-Italic.ttf', 'marker': 'PermanentMarker-Regular.ttf', 'tinos': 'Tinos-Bold.ttf', 'anton': 'Anton-Regular.ttf',
         'caveat': 'CaveatBrush-Regular.ttf', 'archivo': 'ArchivoBlack-Regular.ttf', 'noto': 'NotoSans-BlackItalic.ttf',
         'liberation': 'LiberationSans-Regular.ttf',
         'knewave': 'Knewave-Regular.ttf', 'bangers': 'Bangers-Regular.ttf', 'luckiest': 'LuckiestGuy-Regular.ttf',
         'comicrelief': 'ComicRelief.ttf', 'kalam': 'Kalam-Bold.ttf', 'passion': 'PassionOne-Bold.ttf',
         'londrina': 'LondrinaSolid-Black.ttf'}
SEUIL = 0.45                                    # recouvrement (IoU) minimal du remplissage : en dessous, rejeté
# seuils propres à un glyphe (famille, texte) : le L de la petite police a le pied en biais (aucune police libre ne le
# dessine ainsi) et le 7 une barre ondulée ; ils restaient en pixels (liste des planches : SPECIAL, FREE STYLE, ALPINE)
SEUILS = {('chargement/fleche', None): 0.34,   # flèches au bord des photos (bouts de photo dans la zone) : vérifiées à
           # l'œil sur les 11 images (--image-chargement N --scale 2 --shot)
           ('fin_place/gros', '8th'): 0.0,   # le jeu n'a pas de « 8th » dans sa planche (rayures à la place) : dessiné quand même
           ('fin_phrase', 'SEE YOU AT THE US OPEN!!!'): 0.30, ('fin_phrase', 'YOU CAME IN'): 0.40,   # phrases très penchées (Bangers, la plus proche à l'œil : 0,32 et 0,44)
          ('petite', 'L'): 0.40, ('petite', '7'): 0.40,
          # le 1 étroit du compte à rebours jaune (0,42), le « Pts » du TOTAL de la fiche du parcours (0,44) et TRICK
          # de la même fiche (0,45 : de justesse) restaient en pixels
          ('chiffres24', '1'): 0.40, ('petite', 'pts/Pts'): 0.40, ('splash', 'TRICK'): 0.40,
          # messages de course et DEMO PLAY rejetés de peu (0,40 à 0,44)
          ('bust', 'Bust A'): 0.40, ('bust', 'Trick!!'): 0.30, ('coolcourse', 'Cool'): 0.38, ('fin', 'FINISH'): 0.40, ('demo', 'DEMO PLAY'): 0.38,
          ('petite', 'sec'): 0.40, (None, 'mph'): 0.40,
          ('bandeau16', 'PRESS START'): 0.40, ('bandeau16', 'ALL'): 0.38,   # PRESS START d'origine (0,45 de justesse) restait en pixels
          ('chargement/fleche', '↑+/↓+'): 0.40, ('note', 'BOO!'): 0.42, ('resultat', 'YOU LOSE'): 0.42,
          ('boutons', 'SELECT'): 0.40,
          # noms des riders au feutre (traits de 2 texels tournés : recouvrement 0,32 à 0,50 même bien placés)
          ('nom_rider', None): 0.28,
          # police fine de la bulle du hub (traits d'un à deux texels : 7, F, i, ? entre 0,28 et 0,45 bien placés)
          ('bulle_titre', None): 0.25,
          # GAME OVER tigré : rayures sombres dans les lettres et bords en dents de scie (0,42 bien placé)
          ('gameover', 'GAME OVER'): 0.38,
          # suffixes T-1 / T-2 des pilules ALPINE du RANKING : T en « 7 » penché, à barre courte (0,37 et 0,42 ; T-3 : 0,47)
          ('pilule/suffixe', 'T-1'): 0.36, ('pilule/suffixe', 'T-2'): 0.40,
          # noms sur les photos des parcours : traits d'un texel, anticrénelés sur le ciel (recouvrement 0,2 à 0,4 même juste)
          ('photo', None): 0.18}
VERSION_MESURE = 3                              # à monter quand fit() change (invalide le cache)

# Familles d'écriture : nom -> polices permises (plusieurs quand le jeu mélange deux dessins dans une même planche :
# lettres au pinceau et chiffres penchés de la petite police). Une famille absente d'ici n'admet qu'une police.
FAMILLES = {}
# Police de chaque famille (choisie par essai : la meilleure en moyenne et la moins rejetée sur tous les membres) ; elle
# remplace celle écrite dans le catalogue, sauf pour les textes en morceaux de polices différentes (« 8|TH »).
POLICES = {'petite': 'passion', 'bandeau12': 'knewave', 'bandeau16': 'knewave', 'bandeau24': 'knewave', 'tour': 'caveat',
           'round': 'caveat', 'chiffres16': 'caveat', 'chrono12': 'changa', 'rank/place16': 'kalam', 'etiq': 'noto', 'rank': 'luckiest', 'rank/place': 'kalam', 'stats': 'londrina', 'bulle': 'luckiest',
           'cool': 'bangers', 'cool/24': 'bangers', 'cool/25': 'bangers', 'remix': 'noto', 'hub': 'knewave', 'ready': 'knewave',
           'titre/remix': 'noto', 'replay': 'archivo', 'juges': 'anton', 'juges/gros': 'anton', 'chargement': 'comicrelief',
           'splash': 'knewave', 'type': 'luckiest', 'pilule': 'knewave', 'pilule/suffixe': 'noto', 'chargement/fleche': 'liberation'}
# Familles dessinées « pleines » : la planche des juges est rayée une ligne sur deux (une ligne claire, une sombre) et
# READY est chromé en dégradé : tout l'opaque est du remplissage, le contour n'est pas mesuré.
POLICES.update({'compranking': 'knewave', 'resultat': 'knewave', 'vs': 'luckiest', 'classement': 'luckiest', 'chronorank': 'changa', 'graffiti': 'knewave'})
FAMILLES['unite'] = ['noto']
FAMILLES['bulle_titre'] = ['kalam', 'comicrelief', 'marker', 'caveat']
FAMILLES['wearlogo'] = ['knewave', 'marker', 'bangers']
FAMILLES['note'] = ['luckiest', 'bangers']        # UNCOOL! est plus serré que GOOD! (Bangers)
FAMILLES['bust'] = ['knewave', 'marker']; FAMILLES['fin'] = ['knewave', 'marker']; FAMILLES['gameover'] = ['knewave', 'marker']   # pinceaux voisins, chacun le mieux ajusté
PLEIN = {'juges', 'juges/gros', 'ready', 'cool/25', 'gameover'}   # (GAME OVER : rayures tigrées jusqu'au bas des lettres)

# (texte, police, endroit dans la mémoire vidéo : page x, page y, profondeur, palette x, palette y, u0, v0, largeur,
#  hauteur ; empreinte attendue, ou None : toutes les variantes trouvées à cet endroit dont le texte s'ajuste ;
#  famille). Texte sous forme de liste : variantes essayées (« ' » ou « , »), la mieux ajustée est gardée ; police sous
#  forme de liste : idem ; tuple de polices : une par morceau du texte (« 8|TH »).
ATLAS = -1      # glyphe d'une planche de caractères : il suffit que la planche (page + palette) serve dans un vidage
CATALOGUE = [
    ('FREE STYLE', 'changa', (512, 256, 0, 768, 451, 0, 0, 128, 24), None, 'titres'),
    ('HALFPIPE', 'changa', (512, 0, 0, 768, 452, 0, 176, 112, 24), None, 'titres'),
    ('BIG AIR', 'changa', (576, 256, 0, 768, 450, 0, 96, 88, 24), None, 'titres'),
    ('2P', 'changa', (640, 256, 0, 912, 456, 0, 112, 24, 18), None, 'titres'),
    ('1P', 'changa', (576, 256, 0, 896, 456, 208, 48, 24, 18), None, 'titres'),
    ('MASTER', 'changa', (512, 256, 0, 848, 456, 168, 208, 72, 24), None, 'titres'),
    ('CONTEST', 'changa', (640, 0, 0, 832, 456, 184, 144, 72, 24), None, 'titres'),
    ('COMPETITION', 'changa', (640, 0, 0, 768, 449, 0, 0, 152, 24), None, 'titres'),
    ('LOAD', 'changa', (640, 256, 0, 800, 456, 48, 112, 56, 32), None, 'titres'),
    ('NEW', 'changa', (512, 256, 0, 784, 456, 112, 208, 56, 32), None, 'titres'),
    ('T', 'marker', (320, 0, 0, 768, 466, 0, 0, 24, 24), 0xf34f1f77, 'tour'),
    ('O', 'marker', (320, 0, 0, 768, 466, 24, 0, 24, 24), 0x7dbbaa6f, 'tour'),
    ('U', 'marker', (320, 0, 0, 768, 466, 48, 0, 24, 24), 0xd86a9f7a, 'tour'),
    ('R', 'marker', (320, 0, 0, 768, 466, 72, 0, 24, 24), None, 'tour'),      # (planche T O U R C M P / E I N)
    ('C', 'marker', (320, 0, 0, 768, 466, 96, 0, 24, 24), 0xedc3a33a, 'tour'),
    ('M', 'marker', (320, 0, 0, 768, 466, 120, 0, 24, 24), 0xe4d09a35, 'tour'),
    ('P', 'marker', (320, 0, 0, 768, 466, 144, 0, 24, 24), 0x44d0f7d6, 'tour'),
    ('E', 'marker', (320, 0, 0, 768, 466, 0, 24, 24, 24), 0x3411e776, 'tour'),
    ('I', 'marker', (320, 0, 0, 768, 466, 24, 24, 24, 24), 0x2582e8cc, 'tour'),
    ('N', 'marker', (320, 0, 0, 768, 466, 48, 24, 24, 24), None, 'tour'),
    ('R', 'marker', (320, 0, 0, 784, 466, 168, 0, 16, 24), 0x32c82793, 'round'),
    ('O', 'marker', (320, 0, 0, 784, 466, 184, 0, 16, 24), 0xb521c42d, 'round'),
    ('U', 'marker', (320, 0, 0, 784, 466, 200, 0, 16, 24), 0x952edd88, 'round'),
    ('N', 'marker', (320, 0, 0, 784, 466, 216, 0, 16, 24), 0x00a71f07, 'round'),
    ('D', 'marker', (320, 0, 0, 784, 466, 232, 0, 16, 24), 0xbd4ccb27, 'round'),
    ('1st STAGE', 'marker', (320, 0, 0, 816, 466, 0, 72, 72, 16), 0xde321a10, 'bandeau16'),
    ('BIG AIR', 'marker', (320, 0, 0, 832, 466, 0, 88, 100, 16), 0xed01aca0, 'bandeau16'),
    ('2nd STAGE', 'marker', (320, 0, 0, 848, 466, 72, 72, 72, 16), 0x517127f3, 'bandeau16'),
    ('PRESS START', 'marker', (320, 0, 0, 864, 465, 128, 152, 80, 16), 0x18b96f50, 'bandeau16'),
    ('BOARDER CROSS', 'marker', (320, 0, 0, 864, 466, 0, 104, 100, 16), 0xa659dc57, 'bandeau16'),
    ('FREE', 'marker', (320, 0, 0, 880, 463, 0, 112, 32, 16), 0xdf47ddde, 'bandeau16'),
    ('ALL', 'marker', (320, 0, 0, 880, 463, 64, 112, 32, 16), 0x72d8543b, 'bandeau16'),
    ('1stTRY', 'marker', (320, 0, 0, 880, 466, 168, 24, 64, 24), 0x93426fab, 'bandeau24'),
    ('2ndTRY', 'marker', (320, 0, 0, 880, 466, 160, 48, 72, 24), 0x5ddd5e97, 'bandeau24'),
    ('COMP CLEAR POINTS', 'marker', (320, 0, 0, 896, 466, 100, 88, 120, 16), 0xf51c30c8, 'bandeau16'),
    ('YOUR POINTS', 'marker', (320, 0, 0, 912, 466, 144, 72, 80, 16), 0x30414bb8, 'bandeau16'),
    ('START RANK', 'marker', (320, 0, 0, 928, 466, 100, 104, 80, 16), 0x1f52f663, 'bandeau16'),
    ('JACKET', 'caveat', (320, 0, 0, 944, 463, 0, 144, 49, 17), 0xac285a7a, 'wear'),
    ('PANTS', 'caveat', (320, 0, 0, 944, 463, 48, 144, 49, 17), 0xeadd649a, 'wear'),
    ('SPEED', 'marker', (320, 0, 0, 944, 466, 180, 104, 40, 16), 0xf89927bf, 'bandeau16'),
    ('SPIN', 'marker', (320, 0, 0, 944, 466, 0, 120, 40, 16), 0xc720705c, 'bandeau16'),
    ('FAKIE', 'marker', (320, 0, 0, 944, 466, 40, 120, 40, 16), 0x98ae99e2, 'bandeau16'),
    ('GRAB', 'marker', (320, 0, 0, 944, 466, 80, 120, 40, 16), 0x0764ab11, 'bandeau16'),
    ('DISTANCE', 'marker', (320, 0, 0, 944, 466, 120, 120, 40, 16), 0x5c26312f, 'bandeau16'),
    ('LANDING', 'marker', (320, 0, 0, 944, 466, 160, 120, 40, 16), 0xaf67ce28, 'bandeau16'),
    ('2nd STAGE RESULT', 'marker', (320, 256, 0, 768, 465, 0, 176, 128, 16), 0x28b6219c, 'bandeau16'),
    ('FAKIE', 'marker', (320, 256, 0, 832, 464, 128, 144, 40, 12), 0x8e504223, 'bandeau12'),
    ('POINT', 'marker', (320, 256, 0, 848, 465, 128, 160, 32, 12), 0x2d96a7d7, 'bandeau12'),
    ('BOARD', 'marker', (320, 256, 0, 848, 465, 80, 192, 40, 12), 0x1b5d8035, 'bandeau12'),
    ('2ndTRY', 'marker', (320, 256, 0, 848, 465, 120, 192, 40, 12), 0x24e0950b, 'bandeau12'),
    ('TIMELAG', 'marker', (320, 256, 0, 848, 465, 160, 192, 40, 12), 0x85e7dd8d, 'bandeau12'),
    ('IRIN', 'marker', (320, 256, 0, 880, 465, 200, 192, 40, 12), 0xf2ec2a47, 'bandeau12'),
    ('1st STAGE RESULT', 'marker', (320, 256, 0, 1008, 464, 0, 160, 128, 16), 0xe5cf55cf, 'bandeau16'),
    ('ROUND', 'marker', (384, 256, 0, 784, 465, 192, 36, 48, 16), 0x4b9d2cce, 'bandeau16'),
    # titre de l'écran du classement général de la Compétition (après le Boarder Cross ; le propriétaire, le 9 décembre
    # 2026 : « ça c'est pas vectorisé ») : famille à part, mesurée seule (les autres bandeaux gardent leurs recettes)
    ('COMP POINT RANKING', 'marker', (384, 256, 0, 912, 465, 0, 144, 136, 16), 0x88f3d099, 'compranking'),
    ('CLEAR RANK', 'marker', (384, 256, 0, 816, 461, 0, 96, 80, 16), 0xc3f73b84, 'bandeau16'),
    ('1stTRY', 'marker', (384, 256, 0, 816, 465, 192, 52, 48, 16), 0x791a8bf8, 'bandeau16'),
    ('2ndTRY', 'marker', (384, 256, 0, 832, 465, 192, 68, 48, 16), 0x99e1ec85, 'bandeau16'),
    ('TIME', 'marker', (384, 256, 0, 848, 460, 80, 48, 32, 12), 0xf1c3f211, 'etiq'),
    ('RANK', 'marker', (384, 256, 0, 848, 465, 192, 0, 32, 12), 0x74ec8553, 'bandeau12'),
    ('BOARDER', 'marker', (384, 256, 0, 848, 465, 224, 0, 32, 12), 0x44095682, 'bandeau12'),
    ('1stTRY', 'marker', (384, 256, 0, 848, 465, 192, 12, 32, 12), 0x71baf7cb, 'bandeau12'),
    ('TOTAL', 'marker', (384, 256, 0, 848, 465, 224, 12, 32, 12), 0x021fb257, 'bandeau12'),
    ('TIME', 'marker', (384, 256, 0, 848, 465, 192, 112, 24, 12), 0x5d8e541d, 'bandeau12'),
    ('JICCHI', 'marker', (384, 256, 0, 880, 465, 192, 24, 48, 12), 0x7d002468, 'bandeau12'),
    ('JIN', 'marker', (384, 256, 0, 880, 465, 192, 100, 24, 12), 0xeba2b142, 'bandeau12'),
    ('NICK', 'marker', (384, 256, 0, 880, 465, 168, 160, 40, 12), 0xcb77425e, 'bandeau12'),
    ('YAGGI', 'marker', (384, 256, 0, 880, 465, 208, 160, 40, 12), 0xdba17c73, 'bandeau12'),
    ('KELLY', 'marker', (384, 256, 0, 880, 465, 0, 176, 48, 12), 0xbb002839, 'bandeau12'),
    ('CINDY', 'marker', (384, 256, 0, 880, 465, 48, 176, 40, 12), 0x91b43993, 'bandeau12'),
    ('BOSS', 'marker', (384, 256, 0, 880, 465, 88, 176, 40, 12), 0x29352bd1, 'bandeau12'),
    # GRAY et SNOWMAN : autre dessin dans le jeu (bâton gras, plus bas sur la feuille), redessinés dans la police des autres
    # noms à la demande du propriétaire (« Gray est pas dans la même police ») ; famille à part (paramètres mesurés sur eux)
    ('GRAY', 'knewave', (384, 256, 0, 880, 465, 188, 239, 38, 12), 0xff3afb6f, 'nom_gs'),
    ('SNOWMAN', 'knewave', (384, 256, 0, 880, 465, 120, 239, 61, 12), 0xa666ae26, 'nom_gs'),
    ('RECORD', 'marker', (384, 256, 0, 944, 460, 144, 0, 48, 12), 0x9d59b943, 'etiq'),
    ('HALFPIPE', 'changa', (512, 0, 0, 768, 452, 0, 176, 112, 24), 0x6e6dc0ae, 'titres'),
    ('FREE STYLE', 'changa', (512, 256, 0, 768, 451, 0, 0, 128, 24), 0xed9a08a6, 'titres'),
    ('NEW', 'changa', (512, 256, 0, 784, 456, 112, 208, 56, 32), 0x0a6449e5, 'titres'),
    ('MASTER', 'changa', (512, 256, 0, 848, 456, 168, 208, 72, 24), 0xb469dbb4, 'titres'),
    ('BIG AIR', 'changa', (576, 256, 0, 768, 450, 0, 96, 88, 24), 0x9c7ece2a, 'titres'),
    ('1P', 'changa', (576, 256, 0, 896, 456, 208, 48, 24, 18), 0xae6df7a4, 'titres'),
    ('COMPETITION', 'changa', (640, 0, 0, 768, 449, 0, 0, 152, 24), 0x6697afca, 'titres'),
    ('CONTEST', 'changa', (640, 0, 0, 832, 456, 184, 144, 72, 24), 0xa60884f6, 'titres'),
    ('LOAD', 'changa', (640, 256, 0, 800, 456, 48, 112, 56, 32), 0xd02a8701, 'titres'),
    ('2P', 'changa', (640, 256, 0, 912, 456, 0, 112, 24, 18), 0x1ee1aeef, 'titres'),
]
# lettres du téléviseur de l'écran des modes (planche 10 x 3 de cases 24 x 24, A..Z)
CATALOGUE += [(ch, 'tinos', (704, 256, 0, 976, 457, (k % 10) * 24, (k // 10) * 24, 24, 24), ATLAS, 'tv') for k, ch in enumerate('ABCDEFGHIJKLMNOPQRSTUVWXYZ')]
CATALOGUE += [(str(k), 'changa', (320, 256, 0, 816, 460, 24 * k, 208, 24, 24), None, 'chiffres24') for k in range(10)]

# HUD des épreuves (Big Air : tableau des points ; courses : chiffres et petite police).
CATALOGUE += [
    ('SPEED', 'marker', (320, 0, 0, 944, 466, 180, 104, 40, 16), None, 'bandeau16'),
    ('SPIN', 'marker', (320, 0, 0, 944, 466, 0, 120, 40, 16), None, 'bandeau16'),
    ('FAKIE', 'marker', (320, 0, 0, 944, 466, 40, 120, 40, 16), None, 'bandeau16'),
    ('GRAB', 'marker', (320, 0, 0, 944, 466, 80, 120, 40, 16), None, 'bandeau16'),
    ('DISTANCE', 'marker', (320, 0, 0, 944, 466, 120, 120, 40, 16), None, 'bandeau16'),
    ('LANDING', 'marker', (320, 0, 0, 944, 466, 160, 120, 40, 16), None, 'bandeau16'),
    # « Pts » des points (TRICK 2500Pts) : même police et mêmes paramètres que les chiffres voisins (famille petite)
    ('Pts', 'changa', (320, 256, 0, 976, 465, 240, 144, 16, 12), None, 'petite'),
    (['pts', 'Pts'], 'changa', (320, 0, 0, 896, 465, 232, 24, 24, 12), None, 'petite'),
]
# compteur F 49 (chiffres 12 x 16, teintés en jaune par le jeu)
CATALOGUE += [(str(k), 'changa', (384, 256, 0, 800, 460, 128 + 12 * k, 176, 12, 16), ATLAS, 'gros') for k in range(10)]
# chrono et vitesse (chiffres penchés 8 x 16, puis signes des minutes et des secondes, en forme de virgule)
CATALOGUE += [(str(k), 'changa', (384, 256, 0, 864, 461, 80 + 8 * k, 60, 8, 16), ATLAS, 'chrono') for k in range(10)]
CATALOGUE += [([',', "'"], 'changa', (384, 256, 0, 864, 461, 160, 60, 8, 16), ATLAS, 'chrono'),
              ([',,', '"'], 'changa', (384, 256, 0, 864, 461, 168, 60, 8, 16), ATLAS, 'chrono')]
CATALOGUE += [('km|/|h', ('changa', 'changa', 'changa'), (320, 256, 0, 784, 460, 168, 144, 24, 16), 0x833565f5, None),   # (même case : mph du disque américain, plus bas)
              ('/|8', ('changa', 'changa'), (320, 256, 0, 880, 460, 224, 144, 16, 16), None, None)]
# place : gros chiffre au pinceau (Caveat Brush, OFL : trait fin, boucles ouvertes ; Kalam croise le 8, Permanent Marker trop gras) + petit suffixe penché (Changa One),
# ajustés chacun dans sa partie de la case
CATALOGUE += [(t, ('caveat', 'changa'), (320, 256, 0, 864, 460, 24 * k, 232, 25, 24), ATLAS, 'places')
              for k, t in enumerate(['1|st', '2|nd', '3|rd', '4|TH', '5|TH', '6|TH', '7|TH', '8|TH'])]
# étiquettes du chrono (24 x 8 texels, lettres étroites et grasses : Anton)
CATALOGUE += [(t, 'anton', (384, 256, 0, 960, 460, u, v, 24, 8), None, 'etiq8')
              for t, u, v in [('TOTAL', 168, 36), ('SECT1', 168, 44), ('SECT2', 168, 52), ('SECT3', 112, 52)]]
# petite police manuscrite (planche ASCII 16 x 8 x 12, à partir de l'espace) : chiffres, ponctuation utile, majuscules
CATALOGUE += [(ch, 'marker', (320, 256, 0, 992, 460, (ord(ch) % 16) * 8, (ord(ch) - 32) // 16 * 12, 8, 12), ATLAS, 'petite')
              for ch in ':.-/!?+<>()' + "'" + '"#$%&*,;=[]_' + 'ABCDEFGHIJKLMNOPQRSTUVWXYZ']
# police système du jeu (planche ASCII 16 x 6 de cases 8 x 8, blanc gras cerné de noir : temps des secteurs, menus) :
# Archivo Black (OFL), la plus proche au remplissage et à la silhouette parmi 9 polices grasses essayées
# (l'apostrophe du jeu, signe des minutes, a la forme d'une virgule : effilée vers le bas ; 92 : un ¥ à la place de
# la barre inverse)
CATALOGUE += [(',' if k == 39 else chr(k), 'archivo', (320, 256, 0, 768, 460, (k - 32) % 16 * 8, 80 + (k - 32) // 16 * 8, 8, 8), ATLAS, 'systeme')
              for k in range(33, 127) if k != 92]
# ses chiffres : penchés, ronds (Changa One ; le 0 de Permanent Marker fait une goutte)
CATALOGUE += [(ch, 'changa', (320, 256, 0, 992, 460, (ord(ch) % 16) * 8, (ord(ch) - 32) // 16 * 12, 8, 12), ATLAS, 'petite') for ch in '0123456789']

# petite police : minuscules aussi (« Press X Button or Start Button » du titre)
CATALOGUE += [(ch, 'marker', (320, 256, 0, 992, 460, (ord(ch) % 16) * 8, (ord(ch) - 32) // 16 * 12, 8, 12), ATLAS, 'petite') for ch in 'abcdefghijklmnopqrstuvwxyz']
# police manuscrite de la bulle du hub (titre de la musique à côté du poste : « The Siren »...) : planche ASCII 16 x 6
# de cases 8 x 12 à la page 320,0 (u 128-255), palette 992,455 (encre noire sur la bulle blanche) ; feutre fin, autre
# dessin que la petite police. Chasse fixe de 8 texels comme le jeu. Trait noir plein (pas de contour) bordé de gris
# d'anticrénelage vers le blanc de la bulle : les gris les plus clairs (canal > 18) sont écartés de la mesure
CATALOGUE += [dict(text=chr(k), font='kalam', r=(320, 0, 0, 992, 455, 128 + (k % 16) * 8, (k - 32) // 16 * 12, 8, 12), zone=(0, 0, 8, 12),
                   texte=lambda c: c.max(-1) <= 18, plein=True, vram=True, fam='bulle_titre') for k in range(33, 127) if k != 92]

# ---- écrans de la Compétition et des résultats (relevés sur les disques PAL, Remix et américain ; empreintes cherchées
# dans chaque vidage) : chiffres jaunes de ROUND n (16 x 24), chiffre de ROUND n des résultats (8 x 16), places au pinceau
# blanc 1st..8th (16 x 16), unité « sec » des écarts de temps, temps des classements (chiffres 8 x 12 penchés), mph du
# compteur du disque américain (à la place du km/h)
CATALOGUE += [(str(k), 'caveat', (320, 0, 0, 800, 466, 16 * k, 48, 16, 24), ATLAS, 'chiffres16') for k in range(10)]
CATALOGUE += [(str(k), 'caveat', (320, 256, 0, 800, 465, 8 * k, 192, 8, 16), ATLAS, 'chiffres16') for k in range(10)]
# écran RESULTS de la fin de la Compétition (ENDING, page 320,256, palettes des lignes 460 / 461 ; quadrilatères de taille
# fixe qui défilent, coupés par la zone de dessin seulement) : demande du propriétaire « y'a rien qui va au niveau
# vectorisation là » (TOUR COMPETITION, WHITE RESORT, 1st). ROUND et ses chiffres ont déjà leur recette (mêmes empreintes
# que ceux des résultats). Polices : la meilleure en moyenne des polices libres essayées sur chaque groupe.
FIN = (320, 256, 0)
CATALOGUE += [(t, 'bangers', FIN + r, h, 'fin_nom') for t, r, h in (
    ('WHITE RESORT', (848, 461, 0, 192, 88, 16), 0xa70936b3), ('SUNSET DOWNHILL', (976, 460, 80, 128, 112, 16), 0x449ea70d),
    ('BEAR IN THE FOREST', (1008, 460, 96, 144, 128, 16), 0x4e428bcb), ('RAILROAD TRIP', (992, 460, 0, 144, 96, 16), 0xc0f8d780),
    ('TAKE IT EASY', (816, 461, 120, 176, 80, 16), 0xec67ec76), ('PIPELINE CANYON', (768, 461, 0, 160, 112, 16), 0x14ce7879),
    ('FREEZING POINT', (784, 461, 112, 160, 104, 16), 0x18f024d7), ('WINDING RIVER', (864, 461, 88, 192, 96, 16), 0xc19847e9),
    ('SNOW RUINS', (832, 461, 0, 128, 80, 16), 0xf9dabc1a), ('TOTAL POINT', (816, 460, 0, 56, 112, 16), 0x2f68e7d4))]
CATALOGUE += [('pts', 'passion', FIN + (960, 460, 200, 96, 24, 16), 0xa5ed2733, 'fin_pts')]   # minuscules (Bangers : PTS)
CATALOGUE += [(str(k), 'bangers', FIN + (944, 460, 104 + 8 * k, 96, 8, 16), ATLAS, 'fin_chiffres') for k in range(10)]   # points
CATALOGUE += [('TOUR COMPETITION', 'luckiest', FIN + (768, 460, 0, 24, 176, 16), 0xeaa7c63c, 'fin_tour'),
              ('RESULTS', 'knewave', FIN + (912, 460, 0, 96, 104, 24), 0xb3a53aab, 'fin_titre'),
              ('CONGRATULATIONS!', 'luckiest', FIN + (896, 460, 0, 72, 192, 24), 0x1e6dc368, 'fin_bravo'),
              ('RETIRE', 'changa', FIN + (800, 460, 192, 72, 48, 16), 0x96df39d1, 'fin_mot'),
              ('FINAL', 'changa', FIN + (928, 460, 112, 56, 48, 16), 0x78392551, 'fin_mot'),
              ('SEE YOU AT THE US OPEN!!!', 'bangers', FIN + (832, 460, 0, 208, 224, 32), 0x9e9bb439, 'fin_phrase'),
              ('YOU CAME IN', 'bangers', FIN + (832, 460, 104, 112, 88, 16), 0x7658cc70, 'fin_phrase'),
              ('PLACE', 'bangers', FIN + (832, 460, 208, 56, 40, 16), 0x1297bbdf, 'fin_phrase')]
# phrases au pinceau penché vers la droite (CONGRATULATIONS!, You came in, SEE YOU...) : la pente n'améliore presque pas le
# recouvrement (0,46 -> 0,50), la mesure les laissait droites ; pentes imposées
PENTES = {'fin_bravo': (0.2, 0.25, 0.3, 0.35), 'fin_phrase': (0.2, 0.25, 0.3, 0.35, 0.4), 'nom_gs': (0,)}   # nom_gs : penché comme Knewave, comme KELLY / BOSS (l'ajustement le redressait)
PLACES = ('1st', '2nd', '3rd', '4th', '5th', '6th', '7th', '8th')
CATALOGUE += [(t, 'knewave', FIN + (784, 460, 24 * k, 40, 24, 16), ATLAS, 'fin_place') for k, t in enumerate(PLACES)]        # par manche
CATALOGUE += [(t, 'knewave', FIN + (848, 460, 32 * k, 0, 32, 24), ATLAS, 'fin_place/gros') for k, t in enumerate(PLACES)]    # You came in
CATALOGUE += [(t, ('caveat', 'caveat'), (320, 0, 0, 848, 461, 128 + 16 * k, 168, 16, 16), ATLAS, 'rank/place16')
              for k, t in enumerate(['1|st', '2|nd', '3|rd', '4|th', '5|th', '6|th', '7|th', '8|th'])]
CATALOGUE += [('sec', 'changa', (384, 256, 0, 896, 465, 216, 100, 24, 12), None, 'petite')]
CATALOGUE += [(str(k), 'changa', (384, 256, 0, 864, 461, 80 + 8 * k, 88, 8, 12), ATLAS, 'chrono12') for k in range(10)]
CATALOGUE += [([',', "'"], 'changa', (384, 256, 0, 864, 461, 160, 88, 8, 12), ATLAS, 'chrono12'),
              ([',,', '"'], 'changa', (384, 256, 0, 864, 461, 168, 88, 8, 12), ATLAS, 'chrono12')]
CATALOGUE += [('mph', 'changa', (320, 256, 0, 784, 460, 168, 144, 24, 16), None, None)]

# ---- écran RANKING des records : chiffres italiques des temps (8 x 16, ' et " compris ; palettes blanche, grise et
# jaune), places 1st 2nd 3rd et « pts » ; police graffiti 16 x 16 du jeu (nom du joueur, ON / OFF des OPTIONS ; chiffres,
# puis A..O à partir de la 2e case, puis P..Z ! ? &) : aucune police libre ne la dessine, Knewave (pinceau gras) en est
# la plus proche ; les pictogrammes (étoile, note, visages, soucoupe) restent tels quels
for cy in (463, 465):
    CATALOGUE += [(str(k), 'changa', (768, 256, 0, 928, cy, 8 * k, 176, 8, 16), ATLAS, 'chronorank') for k in range(10)]
    CATALOGUE += [([',', "'"], 'changa', (768, 256, 0, 928, cy, 80, 176, 8, 16), ATLAS, 'chronorank'),
                  ([',,', '"'], 'changa', (768, 256, 0, 928, cy, 88, 176, 8, 16), ATLAS, 'chronorank')]
CATALOGUE += [(t, 'caveat', (896, 256, 0, 880, 465, u, v, 24, 16), None, 'rank/place') for t, u, v in [('1st', 192, 128), ('2nd', 216, 128), ('3rd', 192, 144)]]
CATALOGUE += [(ch, 'marker', (896, 256, 0, 848, 466, u, 144, 8, 16), None, 'petite16') for ch, u in [('p', 216), ('t', 224), ('s', 232)]]
GRAFFITI = [((512, 0, 0, 784, 463), 0), ((768, 256, 0, 832, 465), 128)]
for pl, v0 in GRAFFITI:
    CATALOGUE += [(str(k), 'knewave', pl + (16 * k, v0, 16, 16), ATLAS, 'graffiti') for k in range(10)]
    CATALOGUE += [(ch, 'knewave', pl + (16 + 16 * k, v0 + 16, 16, 16), ATLAS, 'graffiti') for k, ch in enumerate('ABCDEFGHIJKLMNO')]
    CATALOGUE += [(ch, 'knewave', pl + (16 * k, v0 + 32, 16, 16), ATLAS, 'graffiti') for k, ch in enumerate('PQRSTUVWXYZ!?&')]
# pilules des planches de RANKING (texte jaune saturé, suffixe T-n / SP blanc) : les 12 planches sont dans la mémoire
# vidéo à la fois, 4 cases 96 x 24 par style (T-1 0,128 ; T-2 96,128 ; T-3 0,152 ; SP 96,152) : page 960,256 ALPINE
# (palette 912,465), 896,256 ALL-AROUND (896,465), 832,256 FREESTYLE (864,465). Chaque pilule est une image à part (l'ALPINE
# de T-1 n'a pas les texels de celui de T-3) : une entrée par case. Zone du nom jusqu'au suffixe : jaune jusqu'à x 65
# (ALPINE, FREESTYLE), x 71 (ALL-AROUND, plus long, suffixe à partir de x 73)
# ALL-AROUND est dessiné autrement (lettres droites et étroites, ombre brune à gauche, suffixe droit) : famille à part,
# police choisie à l'essai parmi les grasses étroites (Knewave, pinceau penché de la famille pilule, le couchait) :
# recouvrement moyen du nom Passion One 0,74, Luckiest 0,73, Bangers 0,71, Anton 0,71 ; du suffixe Anton 0,70, Bangers 0,65
PILULES_RANKING = [('ALPINE', (960, 256, 0, 912, 465), (4, 2, 62, 20), (64, 2, 32, 20), 'pilule', 'marker', 'marker'),
                   ('ALL-AROUND', (896, 256, 0, 896, 465), (2, 2, 71, 20), (72, 2, 24, 20), 'allaround', 'passion', 'anton'),
                   ('FREESTYLE', (832, 256, 0, 864, 465), (0, 2, 66, 20), (64, 2, 32, 20), 'pilule', 'marker', 'marker')]
# (suffixe ALL-AROUND : famille à part, sinon l'harmonisation lui imposait l'ombre du nom, ou au nom l'absence d'ombre du suffixe)
for _nom, _pg, _zn, _zs, _fam, _fn, _fs in PILULES_RANKING:
    for _u, _v, _suf in ((0, 128, 'T-1'), (96, 128, 'T-2'), (0, 152, 'T-3'), (96, 152, 'SP')):
        CATALOGUE += [dict(text=_nom, font=_fn, r=_pg + (_u, _v, 96, 24), zone=_zn, texte='sat', tol=9, fam=_fam) if _fam != 'allaround' else
                      # ALL-AROUND : le texte = le jaune (rouge >= 16) ; le brun (12, 8, 0) à gauche et dessous des traits est
                      # l'ombre, imposée (trop fine pour être mesurée)
                      dict(text=_nom, font=_fn, r=_pg + (_u, _v, 96, 24), zone=_zn, texte=lambda c: (c[..., 0] >= 16) & (c[..., 0] - c[..., 2] >= 9), fam=_fam,
                           force=dict(sdx=-1, sdy=1, shadow=(12, 8, 0))),
                      dict(text=_suf, font=_fs, r=_pg + (_u, _v, 96, 24), zone=_zs, texte=[0x7fff, 0x779b, 0x7bde], tol=5, fam='pilule/suffixe' if _fam == 'pilule' else 'allaround_suffixe')]
# logo WEAR (graffiti bleu et rose, contour violet)
CATALOGUE += [('WEAR', ['knewave', 'marker', 'bangers'], (576, 256, 0, 1008, 463, 80, 24, 80, 24), ATLAS, 'wearlogo')]

# ---- Big Air : mots du juge (COOL / UNCOOL / STOOLIE), REPLAY ; half-pipe : panneau des juges (lettres étroites, Anton) ;
# la planche du jeu écrit « MANEOUVRES » (faute d'origine) : redessiné « MANOEUVRES »
CATALOGUE += [
    ('COOL', 'changa', (320, 0, 0, 768, 466, 0, 0, 40, 12), None, 'cool'),
    ('UNCOOL', 'changa', (320, 0, 0, 784, 466, 40, 0, 64, 12), None, 'cool'),
    ('S|TOOLIE', 'changa', (320, 0, 0, 864, 467, 96, 180, 97, 25), None, 'cool/25'),      # grande S puis TOOLIE
    ('COOL', 'changa', (320, 0, 0, 928, 468, 128, 144, 64, 24), None, 'cool/24'),
    ('REPLAY', 'archivo', (320, 0, 0, 784, 466, 0, 48, 88, 24), None, 'replay'),
]
JUGES = (320, 0, 0, 768, 466)
CATALOGUE += [(t, 'anton', JUGES + (u, v, w, h), None, 'juges') for t, u, v, w, h in
              [('AMPLITUDE', 128, 0, 64, 12), ('LANDING', 192, 0, 56, 12), ('ROTATION', 0, 12, 64, 12), ('TECHNICAL MERIT', 64, 12, 104, 12),
               ('TOTAL', 208, 24, 40, 12), ('PTS', 176, 24, 32, 16), ('PTS', 176, 40, 24, 8), ('STANDARD MANOEUVRES', 88, 48, 136, 12),
               # panneau compact du Remix (v123) : les deux longs intitulés coupés à leur premier mot
               ('STANDARD', 88, 48, 58, 12), ('TECHNICAL', 64, 12, 68, 12)]]
CATALOGUE += [(str(k), 'anton', JUGES + (168 + 8 * k, 12, 8, 12), ATLAS, 'juges') for k in range(10)] + [('.', 'anton', JUGES + (248, 12, 8, 12), ATLAS, 'juges')]
CATALOGUE += [(str(k), 'anton', JUGES + (16 * k, 24, 16, 24), ATLAS, 'juges/gros') for k in range(10)] + [('.', 'anton', JUGES + (160, 24, 16, 24), ATLAS, 'juges/gros')]
# touches de la manette (R1 R2 L1 L2, flèches) : une planche, une palette par couleur d'affichage
for cl in range(800, 928, 16):
    CATALOGUE += [(t, 'archivo', (320, 0, 0, cl, 466, u, 16, 16, 12), ATLAS, 'touches') for t, u in [('R1', 0), ('R2', 16), ('L1', 32), ('L2', 48)]]
    # (les flèches → ← ↑ ↓ de la même planche sont des symboles dessinés, sans équivalent dans une police : laissées telles quelles)
# ---- écran du hub (BOARDER / BOARD / COURSE / START, lettres au gros pinceau), fiche du rider, options
CATALOGUE += [('BOARDER', 'knewave', (448, 256, 1, 768, 450, 0, 0, 120, 32), None, 'hub'), ('BOARD', 'knewave', (448, 256, 1, 768, 451, 0, 40, 120, 32), None, 'hub'),
              ('COURSE', 'knewave', (448, 256, 1, 768, 452, 0, 192, 96, 64), None, 'hub'), ('START', 'knewave', (576, 256, 0, 768, 463, 144, 72, 64, 48), None, 'hub'),
              ('options', 'marker', (640, 256, 0, 944, 456, 104, 112, 64, 32), None, None), ('t-1', 'caveat', (320, 0, 0, 880, 463, 96, 112, 33, 17), None, None)]
STATS = (576, 256, 0, 1008, 455)
CATALOGUE += [(t, 'lilita', STATS + (u, v, 80, 12), None, 'stats') for t, u, v in
              [('MAXSPEED', 160, 0), ('RESPONSE', 160, 12), ('STABILITY', 160, 24), ('JUMP', 160, 36), ('TECHNIQUE', 160, 48), ('POWER', 160, 60), ('BALANCE', 112, 232), ('QUICKNESS', 112, 244)]]
# (la dernière ligne et la dernière colonne de ces éléments portent un bout du voisin sur la planche : zone sans eux)
CATALOGUE += [dict(text=t, font='changa', r=r, zone=z, fam='options') for t, r, z in
              [('OPTIONS', (576, 256, 0, 896, 457, 0, 160, 89, 25), (0, 0, 89, 24)), ('VOLUME', (640, 0, 0, 800, 457, 80, 120, 105, 25), (0, 0, 100, 24)),
               ('RANKING', (640, 0, 0, 816, 457, 184, 96, 72, 24), (0, 0, 72, 23)), ('BOARD EDIT', (640, 0, 0, 848, 457, 80, 96, 105, 25), (0, 0, 104, 24)),
               ('YOUR NAME', (640, 0, 0, 880, 457, 88, 160, 97, 25), (0, 0, 96, 24)), ('AUTO SAVE', (704, 256, 0, 992, 457, 0, 72, 105, 25), (0, 0, 105, 24))]]
# ---- classements du half-pipe / free style, suffixes, chrono dans une autre palette, score du half-pipe (chiffres bulle)
CATALOGUE += [('RANKING', 'bangers', (448, 256, 0, 816, 463, 176, 192, 80, 24), None, 'rank'), ('HALFPIPE', 'bangers', (448, 256, 0, 832, 463, 0, 208, 80, 16), None, 'rank'),
              ('BEST TRICK', 'bangers', (448, 256, 0, 848, 463, 0, 192, 88, 16), None, 'rank')]
CATALOGUE += [(t, 'caveat', (448, 256, 0, 864, 463, u, v, 24, 16), None, 'rank/place') for t, u, v in [('1st', 208, 80), ('2nd', 232, 80), ('3rd', 192, 96)]]
CATALOGUE += [(ch, 'marker', (448, 256, 0, 864, 464, u, 96, 8, 16), None, 'petite16') for ch, u in [('p', 216), ('t', 224), ('s', 232)]]
CATALOGUE += [('TOTAL TRICK', 'marker', (384, 256, 0, 912, 460, 64, 132, 64, 12), None, 'etiq'), ('TRICK', 'anton', (384, 256, 0, 960, 460, 144, 36, 24, 8), None, 'etiq8')]
CATALOGUE += [(str(k), 'changa', (384, 256, 0, 992, 460, 80 + 8 * k, 60, 8, 16), ATLAS, 'chrono') for k in range(10)]
CATALOGUE += [([',', "'"], 'changa', (384, 256, 0, 992, 460, 160, 60, 8, 16), ATLAS, 'chrono'), ([',,', '"'], 'changa', (384, 256, 0, 992, 460, 168, 60, 8, 16), ATLAS, 'chrono')]
CATALOGUE += [(str(k), 'luckiest', (448, 256, 0, 784, 463, 16 * k, 0, 16, 16), ATLAS, 'bulle') for k in range(10)] + [('.', 'luckiest', (448, 256, 0, 784, 463, 160, 0, 16, 16), ATLAS, 'bulle')]
# ---- REMIX du menu des modes (lettres 24 x 22 du mod)
CATALOGUE += [(ch, 'changa', (384, 0, 0, 448, 192, 24 * k, 0, 24, 22), None, 'remix') for k, ch in enumerate('REMIX')]
# ---- recettes partielles : textes incrustés dans les images (écrans de chargement, écran titre, READY en trois bandes)
LOAD_G = (832, 0, 1, 768, 511, 64, 0, 160, 240); LOAD_D = (896, 0, 1, 768, 511, 96, 0, 160, 240)
TITRE = [((832, 0, 1, 768, 511, 64, 0, 160, 256), 0, 0), ((896, 0, 1, 768, 511, 96, 0, 160, 256), 160, 0)]
READY = [((320, 256, 0, 1008, 460, 128, v, 128, h), 0, v) for v, h in ((0, 11), (10, 6), (15, 17))]
# « 0PTS » du TOTAL TRICK : chiffres jaunes 8 x 16 (ligne v=80 de la planche jaune) et « PTS » écrit sur deux cases 8 x 16
# (le T est coupé entre les deux) : une seule zone de 16 x 8 à cheval sur les deux cases
PTS2 = [((384, 256, 0, 928, 460, 176, 76, 8, 16), 0, 0), ((384, 256, 0, 928, 460, 184, 76, 8, 16), 8, 0)]
CATALOGUE += [(str(k), 'changa', (384, 256, 0, 928, 460, 8 * k, 80, 8, 16), ATLAS, 'chrono') for k in range(10)]
CATALOGUE += [
    dict(text='PTS', font='changa', pieces=PTS2, zone=(0, 8, 16, 8), fond=[], fam='chrono'),      # fond = le transparent seul
    # GO!! (même lettrage que READY : dégradé clair, contour sombre imposé)
    dict(text='GO!!', font='knewave', r=(384, 256, 0, 768, 461, 0, 48, 80, 32), zone=(0, 0, 80, 32), fond=lambda c: c.max(-1) < 12,
         force=dict(orad=1.0, sdx=1, sdy=1, shadow=(7, 6, 6)), fam='ready'),
    # REMIX du titre : lettres jaune-orangé en dégradé sur le logo (le « 2 » doré à gauche, le rouge au-dessus) : le texte = les
    # texels jaunes ; le contour brun n'est pas mesurable sur ce fond, il est imposé
    dict(text='REMIX', font=['noto', 'changa', 'bangers'], pieces=TITRE, zone=(218, 132, 90, 30), texte=lambda c: (c[..., 0] >= 17) & (c[..., 1] >= 11) & (c[..., 2] <= 13) & (c[..., 0] - c[..., 2] >= 9) & (c[..., 1] - c[..., 2] >= 4),
         force=dict(orad=1.0, sdx=1, sdy=1, shadow=(9, 2, 0)), fam='titre/remix'),
    dict(text='©', font='liberation', pieces=TITRE, zone=(83, 209, 14, 14), fond=('lum', 8), fam='titre/texte'),
    dict(text='1997 1998 UEP Systems,inc.', font='liberation', pieces=TITRE, zone=(100, 211, 142, 12), fond=('lum', 8), fam='titre/texte'),
    # signature du Remix (mod sign, cb2-remix remix/title.py) : rendue par police au moment où le paquet du Remix est
    # fait, ses texels changent avec la machine qui l'a fait (v98 : ea234e1e ; v103 à v108 : c935ded7, lettres
    # décalées d'un texel par endroits) ; chaque rendu a sa recette : vidage de l'écran titre de chaque disque Remix
    # (absente du disque d'origine : la zone y est noire)
    dict(text='Mod by soaresden - 11-2026', font='liberation', pieces=TITRE, zone=(93, 226, 134, 14), fond=('lum', 8), fam='titre/texte'),
    # READY chromé (dégradé bleu-blanc, contour sombre) : fond = les texels sombres ; contour imposé
    dict(text='READY', font=['kaushan', 'caveat', 'marker', 'knewave'], pieces=READY, zone=(0, 0, 128, 32), fond=lambda c: c.max(-1) < 12,
         force=dict(orad=1.0, sdx=1, sdy=1, shadow=(3, 5, 6)), fam='ready'),
    # boutons gris à texte coloré (RETRY bleu, EXIT rouge, SELECT violet, GHOST UPDATE vert) : le texte = les texels saturés,
    # tout entier du remplissage (plein : sans cela, les reflets clairs tramés dans les lettres étaient pris pour le texte et
    # l'ajustement tombait à 0,11) ; la plaque grise reste celle du jeu
    dict(text='RETRY', font='archivo', r=(320, 256, 0, 848, 462, 196, 232, 56, 24), zone=(4, 4, 48, 16), texte='sat', tol=5, plein=True, fam='boutons'),
    dict(text='EXIT', font='archivo', r=(384, 256, 0, 880, 462, 64, 188, 56, 24), zone=(4, 4, 48, 16), texte='sat', tol=5, plein=True, fam='boutons'),
    dict(text='SELECT', font='archivo', r=(448, 256, 0, 864, 462, 104, 224, 56, 24), zone=(1, 5, 54, 14), texte='sat', tol=5, plein=True, fam='boutons'),   # zone serrée : le reflet du haut de la plaque reste
    # les mêmes, grisés (bouton non sélectionné) : le fond = les couleurs du bord de la zone, tout l'opaque est du texte
    dict(text='RETRY', font='archivo', r=(320, 256, 0, 848, 462, 196, 232, 56, 24), zone=(4, 4, 48, 16), fond=None, tol=2, plein=True, gris=True, fam='boutons/gris'),
    dict(text='EXIT', font='archivo', r=(384, 256, 0, 880, 462, 64, 188, 56, 24), zone=(4, 4, 48, 16), fond=None, tol=2, plein=True, gris=True, fam='boutons/gris'),
    dict(text='SELECT', font='archivo', r=(448, 256, 0, 864, 462, 104, 224, 56, 24), zone=(0, 2, 56, 20), fond=None, tol=2, plein=True, gris=True, fam='boutons/gris'),
]
# ---- écrans de chargement : 11 images tirées au hasard (rand() % 11 en 0x80015828 de l'exe, \LOAD\LOAD.DAT : 38
# secteurs par image, palette de 256 couleurs et image 320 x 240 en 8 bits, moitiés LOAD_G et LOAD_D). Les textes changent
# de place d'une image à l'autre : une entrée par image (si = empreinte de sa moitié gauche) et par texte, zones en
# coordonnées de l'image entière. Textes blancs sans ombre (le jeu n'en a pas ; l'ombre mesurée, 2 x 1 texels, salissait
# COMMAND et doublait la flèche sur les photos claires, le propriétaire le 2026-12-09 : « c'est mal fait »).
# (image, nom, Now Loading..., COMMAND, flèches, zone des flèches). COMMAND de NOSE GRAB et STIFFIE gardé tel quel
# (None) : blanc sur la photo blanche, lisible par sa grosse ombre noire seulement. Touches (R1, L2...) gardées : dessins
# en relief dégradé ; redessinées en police pleine (Archivo, Passion), elles étaient plus grasses, sans le biseau, et le
# fond refait autour laissait des traits de photo (MUTE, STIFFIE, TAIL GRAB)
CHARGEMENTS = [
    (0xb722d6c2, 'MUTE GRAB', (161, 16, 150, 25), (12, 165, 113, 22), '↑+', (43, 187, 37, 31)),
    (0xbd4f11c2, 'NOSE GRAB', (138, 17, 150, 25), None, '↑↑+', (20, 183, 63, 33)),
    (0x1ba52c77, 'STALEFISH', (145, 17, 150, 25), (12, 162, 113, 22), '↓+', (40, 187, 42, 31)),
    (0x2fda66d4, 'STIFFIE', (158, 19, 150, 25), None, '↑+', (46, 182, 41, 33)),
    (0x804dc8d8, 'TAIL GRAB', (147, 14, 150, 25), (8, 161, 125, 22), '↓↓+', (27, 185, 59, 31)),
    (0x12d933a9, 'TWEAK', (159, 18, 150, 25), (10, 168, 113, 22), '↓+', (45, 190, 41, 31)),
    (0xd38dd3b6, 'MELANCHOLY', (163, 16, 150, 25), (9, 163, 113, 22), '↓+', (41, 188, 41, 31)),
    (0x1916ffce, 'INDY GRAB', (165, 16, 150, 25), (9, 168, 113, 22), '↑+', (46, 191, 39, 30)),
    (0x678f1726, 'INDY NOSEBONE', (165, 16, 150, 25), (10, 159, 113, 22), '↑+', (39, 183, 41, 31)),
    (0x464ce731, 'LIEN AIR', (164, 16, 150, 25), (12, 166, 113, 22), '↓+', (45, 187, 39, 31)),
    (0x6c507c2a, 'METHOD', (158, 17, 150, 25), (11, 166, 113, 22), '↓+', (38, 189, 42, 31)),
]
LOAD2 = [(LOAD_G, 0, 0), (LOAD_D, 160, 0)]
# sans ombre ; couleur d'ombre blanche : le portage (rep_fond, gpu.c) prend pour du texte les texels proches de la couleur
# d'ombre, et les sapins sombres de la photo sous COMMAND (METHOD) étaient effacés en bandes bleues
BLANC_SANS_OMBRE = dict(sdx=0, sdy=0, shadow=(31, 31, 31))


def _blanc(c):
    """texte blanc d'un chargement : texels blancs (à 6/31 près) qui ne touchent ni le haut ni le bas de la zone (le bas
    de la photo au-dessus des flèches, le haut des lettres NoSE sous « Now Loading... » : du fond ; les côtés restent,
    le « + » des flèches touche le bord droit)"""
    from scipy import ndimage
    m = (np.abs(c - 31) <= 6).all(-1); lab, n = ndimage.label(m)
    bord = set(np.concatenate([lab[0], lab[-1]]).tolist()) - {0}
    return m & ~np.isin(lab, list(bord))


for _si, _nom, _now, _cmd, _fl, _zf in CHARGEMENTS:
    CATALOGUE += [dict(text=['Now Loading...', 'Now Loading..', 'Now Loading.', 'Now Loading'], font='comicrelief', pieces=LOAD2, zone=_now, si=_si,
                       texte=_blanc, fam='chargement', force=BLANC_SANS_OMBRE),
                  dict(text=_fl, font='liberation', pieces=LOAD2, zone=_zf, si=_si, texte=_blanc, fam='chargement/fleche', force=BLANC_SANS_OMBRE)]
    if _cmd: CATALOGUE += [dict(text='COMMAND', font='comicrelief', pieces=LOAD2, zone=_cmd, si=_si, texte=_blanc, fam='chargement', force=BLANC_SANS_OMBRE)]
# GHOST UPDATE (fin d'une course de Free Style) : jamais dessiné dans les vidages, mais sa plaque est dans la mémoire
# vidéo de tous les menus de fin (page 384,256, case 64,212, sous EXIT ; palette 896,462 : texte vert) ; empreinte prise
# dans la mémoire vidéo (vram) ; taille de l'élément inconnue : 56 x 44 (jusqu'au bas de la page) et 56 x 40
for _h in (44, 40):
    CATALOGUE += [dict(text=t, font='archivo', r=(384, 256, 0, 896, 462, 64, 212, 56, _h), zone=z, texte='sat', tol=5, plein=True, vram=True, fam='boutons')
                  for t, z in (('GHOST', (2, 5, 52, 13)), ('UPDATE', (2, 20, 52, 13)))]
# fiche du parcours : étiquettes peintes dans les taches vertes (fond vert texturé : 0x200 et ses variantes) ; nom du rider
VERTS = [0x200, 0x1c0, 0x1e0, 0x1a2, 0x120]
T1 = (384, 0, 0, 768, 468, 0, 0, 105, 71); T2 = (384, 0, 0, 800, 468, 0, 70, 105, 81); T3 = (384, 0, 0, 816, 468, 0, 150, 105, 35)
CATALOGUE += [dict(text=t, font='marker', r=r, zone=z, fond=VERTS, tol=2, fam='splash') for t, r, z in
              [('LENGTH', T1, (0, 3, 52, 21)), ('MAXSLOPE', T1, (0, 24, 58, 21)), ('AVESLOPE', T1, (0, 45, 57, 20)),
               ('BEST', T2, (8, 0, 58, 24)), ('TIME', T2, (0, 22, 42, 18)), ('TRICK', T2, (0, 40, 48, 17)), ('TOTAL', T2, (0, 58, 46, 18)),
               ('Pts', T2, (82, 40, 23, 17)), ('Pts', T2, (82, 58, 23, 18)), ('OFFICIAL TIME', T3, (2, 0, 102, 18))]]
# menu de fin de manche de la Compétition (NEXT ROUND / GEAR SELECT / SAVE, table D_8008E9A8 de SBC2) et du GAME OVER
# (RETRY / EXIT, D_8008E980 ; EXIT sert aussi à la 4e ligne du Remix) : lettres au pinceau blanc-gris, contour noir, sur
# fond transparent ; jamais dessinés dans les vidages (manche gagnée) : empreintes prises dans la mémoire vidéo de SBC2
# Le jeu centre les cases sur x = 164 et les flèches du curseur sur 160 (milieu de l'écran) ; l'encre n'est pas centrée
# dans les cases : NEXT ROUND, GEAR SELECT et RETRY tombent sur 160, SAVE sur 164 et EXIT sur 157,5 (mots décalés,
# remarque du propriétaire du 7 décembre). Redessinés, les mots sont centrés sur l'axe des flèches : encre centrée à
# x = centre de la case (centre, en texels), SAVE (encre sur toute sa case) déplacé de 4 texels à gauche à l'affichage
# (COLONNES)
CATALOGUE += [dict(text=t, font=['knewave'], r=r, zone=(0, 0, r[7], r[8]), fond=('lum', -1), want=h, vram=True, centre=c, fam='menufin')
              for t, r, h, c in (('NEXT ROUND', (384, 256, 0, 928, 465, 0, 160, 88, 16), 0xaa55cfbe, 40),
                                 ('GEAR SELECT', (320, 256, 0, 928, 465, 160, 168, 88, 16), 0x0326ea31, 40),
                                 ('SAVE', (320, 256, 0, 944, 465, 128, 172, 32, 16), 0x7cd4d96d, 16),
                                 ('RETRY', (384, 256, 0, 944, 465, 192, 84, 48, 16), 0x0317ab95, 20),
                                 ('EXIT', (384, 256, 0, 944, 465, 136, 144, 40, 16), 0xdbd24f58, 16))]
# fiche d'un parcours du Big Air : BEST jaune en biais (monte vers la droite) et Pts brun (page 384,0, palette 832,464)
T4 = (384, 0, 0, 832, 464, 104, 150, 105, 35)
# (famille à part : ses voisines LENGTH... restent celles mesurées sur la fiche du Free Style ; Pts = ses texels orangés et
# son reflet clair, tout en remplissage, le contour brun foncé imposé)
CATALOGUE += [dict(text='BEST', font='knewave', r=T4, zone=(0, 0, 50, 33), fond=VERTS, tol=2, rots=(8, 12, 16, 20, 24, 28), fam='splash/ba'),
              dict(text='Pts', font=['knewave', 'marker'], r=T4, zone=(78, 11, 27, 24), texte=lambda c: (c[..., 0] >= 10) & (c[..., 0] - c[..., 2] >= 5),
                   plein=True, force=dict(orad=1.0, sdx=1, sdy=1, shadow=(6, 3, 1)), fam='ptsba')]
# panneau RANK de l'écran COURSE (sur le poste de radio, en bas à droite) : lettres jaune-crème penchées sur une coulure de
# peinture rouge (page 384,0, palette 864,466, case 208,100 de 40 x 16, dessinée en quadrilatère : vram) ; le texte =
# les texels jaune-crème (rouge et vert proches), tout en remplissage ; la zone laisse une colonne de chaque côté (recette
# partielle : la peinture rouge reste celle du jeu) ; contour rouge sombre imposé (celui du jeu sur la peinture)
CATALOGUE += [dict(text='RANK', font=['bangers', 'knewave', 'luckiest', 'marker', 'anton', 'passion'], r=(384, 0, 0, 864, 466, 208, 100, 40, 16), zone=(1, 0, 38, 16),
                   texte=lambda c: (c[..., 0] >= 11) & (c[..., 1] >= 10) & (np.abs(c[..., 0] - c[..., 1]) <= 2), plein=True, vram=True, want=0x58ef0885,
                   skews=(0, 0.06, 0.12, 0.18, 0.24), force=dict(orad=1.0, sdx=1, sdy=1, shadow=(8, 3, 3)), fam='rang')]
# nom du parcours peint sur sa photo (gris foncé penché, sur le ciel ou la neige) : toutes les photos passent par la même
# place de la mémoire vidéo (page 576,256 en 8 bits) ; chaque nom n'est cherché que dans sa photo (si : empreinte de la
# photo entière) ; zone = l'encre (gris neutre, canal le plus fort <= 19) à un texel près
PHOTO = (576, 256, 1, 768, 454, 0, 128, 113, 81)
CATALOGUE += [dict(text=t, font='liberation', r=PHOTO, zone=z, si=si, texte=lambda c: (c.max(-1) <= 19) & (c.max(-1) - c.min(-1) <= 6),
                   plein=True, skews=(0.3,), fam='photo') for si, t, z in (
    (0x9e9359d9, 'STADIUM', (29, 10, 38, 11)), (0x9e9359d9, 'KICKER', (54, 16, 34, 11)),
    (0xfae232d5, 'WHITE RESORT', (15, 14, 72, 12)),
    (0x00a42df3, 'SUNSET DOWNHILL', (17, 15, 83, 12)),
    (0x09bcf3e3, 'BEAR', (16, 12, 24, 8)), (0x09bcf3e3, 'IN THE FOREST', (19, 20, 67, 10)),
    (0x5b5be76b, 'DIVE INTO', (10, 54, 56, 11)), (0x5b5be76b, 'THE CAVE', (38, 65, 48, 11)),
    (0x6761c800, 'RAILROAD', (19, 11, 46, 9)), (0x6761c800, 'TRIP', (55, 19, 20, 8)),
    (0x632f1f2f, 'TAKE IT EASY', (16, 50, 64, 13)),
    (0x932f166c, 'PIPELINE CANYON', (14, 10, 79, 11)),
    (0x59b46fad, 'FREEZING POINT', (17, 52, 82, 12)),
    (0xb37d26fe, 'WINDING RIVER', (16, 53, 76, 14)),
    (0x404d5c11, 'SNOW RUINS', (31, 52, 62, 12)))]
# unités des longueurs et des pentes (m, °), petits signes bleu-vert à droite des valeurs, à moitié hors de la tache
# verte (fond transparent) : m penché et ° gras de Noto Black Italic (le m de Permanent Marker ressortait en « м », le °
# de Liberation en anneau fin qu'on ne voyait pas)
CATALOGUE += [dict(text=t, font=f, r=T1, zone=z, fond=VERTS, tol=2, fam='unite') for t, f, z in
              [('m', 'noto', (91, 10, 14, 11)), ('°', 'noto', (94, 26, 10, 9)), ('°', 'noto', (94, 46, 10, 9))]]
# nom du rider à côté de son portrait (hub, choix du rider, WEAR) : écrit au feutre blanc penché, tourné de 20 à 36°,
# cerné de gris foncé ; une case par nom dans la planche de la page 320,0 (palette 768,464), dessinée en quadrilatère
# (49 x 33, SNOWMAN 48 x 32 sur deux lignes). Mêmes empreintes sur le PAL, le Remix et le disque américain.
# Permanent Marker (le plus proche des polices libres : Caveat Brush, Kalam, Comic Relief essayés), amincie (trait du
# feutre plus fin que la police) ; la dernière ligne et la dernière colonne de la case sont le bord du nom voisin de la
# planche (vide : écartées de la mesure)
NOMS_RIDERS = [('YAGGI', 80, 160, 49, 33), ('CINDY', 128, 160, 49, 33), ('JIN', 176, 160, 49, 33), ('IRIN', 80, 192, 49, 33),
               ('BOSS', 128, 192, 49, 33), ('GRAY', 176, 192, 49, 33)]
CATALOGUE += [dict(text=t, font='marker', r=(320, 0, 0, 768, 464, u, v, w, h), zone=(0, 0, w, h), fond=('lum', -1), vide=[(48, 0, w, h), (0, 32, w, h)],
                   rots=(16, 20, 24, 28, 32, 36), force=dict(wg=-0.5, orad=1.0, sdx=0, sdy=0), fam='nom_rider') for t, u, v, w, h in NOMS_RIDERS]
# SNOW / MAN sur deux lignes : SNOW en haut à gauche, MAN en bas à droite (coupe parallèle aux lignes, penchées de 30°)
CATALOGUE += [dict(text='SNOW|MAN', font='marker', r=(320, 0, 0, 768, 464, 128, 224, 48, 32), zone=(0, 0, 48, 32), fond=('lum', -1),
                   rots=(24, 28, 32, 36), force=dict(wg=-0.5, orad=1.0, sdx=0, sdy=0), fam='nom_rider')]
# noms des riders ajoutés par le Remix (mod crew : Noto Sans Black Italic tourné de 14°, blanc cerné de noir), page
# 960,256 (cases 49 x 33 à u = 0, 48, 96, v = 96)
CATALOGUE += [dict(text=t, font='noto', r=(960, 256, 0, 768, 464, u, 96, 49, 33), zone=(0, 0, 49, 33), fond=('lum', -1),
                   vide=[(48, 0, 49, 33), (0, 32, 49, 33)], rots=(10, 12, 14, 16, 18), skews=(0,), fam='nom_crew') for t, u in (('JICCHI', 0), ('NICK', 48), ('KELLY', 96))]
# écran BOARD : types de planche, MAX, pilules du style (texte jaune saturé sur pilule bleu-gris)
CATALOGUE += [(t, 'marker', (320, 256, 0, 960, 455, u, 240, 64, 16), None, 'type') for t, u in [('TYPE-1', 0), ('TYPE-2', 64), ('TYPE-3', 128), ('SPECIAL', 192)]]
CATALOGUE += [('MAX', 'marker', (960, 256, 0, 960, 455, 160, 104, 64, 16), None, 'type')]
CATALOGUE += [dict(text=t, font='marker', r=r, zone=(4, 2, 104, 20), texte='sat', tol=9, fam='pilule') for t, r in
              [('FREESTYLE', (576, 256, 0, 896, 455, 0, 208, 112, 24)), ('ALL-AROUND', (576, 256, 0, 928, 455, 0, 232, 112, 24))]]
# pilules des parcours du free style (FREESTYLE jaune + T-1 blanc sur fond bleu-gris)
for u, v, suf in ((0, 48, 'T-1'), (96, 48, 'T-2'), (0, 72, 'T-3'), (96, 72, 'SP')):
    CATALOGUE += [dict(text='FREESTYLE', font='marker', r=(448, 256, 0, 800, 463, u, v, 96, 24), zone=(0, 2, 66, 20), texte='sat', tol=9, fam='pilule'),
                  dict(text=suf, font='marker', r=(448, 256, 0, 800, 463, u, v, 96, 24), zone=(64, 2, 32, 20), texte=[0x7fff, 0x779b, 0x7bde], tol=5, fam='pilule/suffixe')]

# ---- messages de course (planches des effets EFCT_*.FBD ; places, page, palette lues dans les enregistrements de
# sprites de l'overlay de course, 10 octets u v w h palette page, FREE.BIN 0x800976C8..0x80097FE6). Empreinte attendue
# (mesurée sur le disque) : l'élément est mesuré dans tout vidage où la mémoire vidéo le contient, même s'il n'est pas
# dessiné à cette image (une chute, une fin d'épreuve ne tombent pas sur l'image du vidage).
NOTES = ['luckiest', 'bangers']
CATALOGUE += [
    ('Bust A', ['kalam', 'caveat', 'comicrelief', 'marker', 'knewave'], (320, 0, 0, 768, 466, 176, 48, 48, 16), 0x1fe43ef1, 'bust'),
    ('Trick!!', ['kalam', 'caveat', 'comicrelief', 'marker', 'knewave'], (320, 0, 0, 768, 466, 128, 48, 48, 16), 0xefeda0b9, 'bust'),
    ('Cool', 'kalam', (320, 0, 0, 912, 466, 0, 112, 39, 23), 0x8d91e1e4, 'coolcourse'),
    ('BOO!', NOTES, (320, 0, 0, 800, 466, 80, 96, 48, 16), 0xb1a3c022, 'note'),
    ('GOOD!', NOTES, (320, 0, 0, 816, 466, 128, 16, 64, 16), 0x2a36e334, 'note'),
    ('GREAT!', NOTES, (320, 0, 0, 816, 466, 192, 16, 63, 16), 0xc1b372c0, 'note'),
    ('EXCELLENT!', NOTES, (320, 0, 0, 832, 466, 128, 32, 96, 16), 0xc324ea62, 'note'),
    ('UNBELIEVABLE!', NOTES, (320, 0, 0, 832, 466, 128, 0, 127, 16), 0x0915be6c, 'note'),
    ('FANTASTIC!!', NOTES, (320, 0, 0, 784, 467, 128, 144, 112, 16), 0x72e4434a, 'note'),
    ('UNCOOL!', NOTES, (320, 0, 0, 800, 466, 0, 96, 80, 16), 0x056d45aa, 'note'),
    ('FINISH', ['knewave', 'marker', 'caveat'], (320, 256, 0, 784, 461, 128, 32, 127, 31), 0x09b84f1b, 'fin'),
    ('TIME OVER', ['knewave', 'marker', 'caveat'], (320, 256, 0, 912, 461, 128, 64, 127, 31), 0xcafa89f0, 'fin'),
    # les mêmes sur 32 lignes : le jeu dessine FINISH (et TIME OVER) en trois bandes (10, 6 et 16 lignes : v 32-42, 42-48,
    # 48-64) ; la bande du bas va jusqu'à la 32e ligne, une recette de 31 lignes ne la couvrait pas (gpu.c : bande d'une
    # recette plus haute) et le bas du FINISH d'origine restait en pixels sous le FINISH redessiné
    ('FINISH', ['knewave', 'marker', 'caveat'], (320, 256, 0, 784, 461, 128, 32, 127, 32), 0x61ab1359, 'fin'),
    ('TIME OVER', ['knewave', 'marker', 'caveat'], (320, 256, 0, 912, 461, 128, 64, 127, 32), 0x5074fc11, 'fin'),
    # GAME OVER de la Compétition (au-dessus de RETRY / EXIT) : même planche que FINISH (u 128, v 96), palette tigrée orange,
    # brun et blanc 992,464 ; famille à part pour ne pas déplacer les réglages de FINISH
    ('GAME OVER', ['knewave', 'marker', 'caveat'], (320, 256, 0, 992, 464, 128, 96, 128, 32), 0x8c4660cf, 'gameover'),
    ('YOU WIN', ['knewave', 'luckiest', 'bangers'], (320, 0, 0, 848, 466, 0, 0, 127, 24), 0xf51393c0, 'resultat'),
    ('YOU LOSE', ['knewave', 'luckiest', 'bangers'], (320, 0, 0, 864, 466, 0, 24, 127, 24), 0x4aab6bba, 'resultat'),
    ('DRAW', ['knewave', 'luckiest', 'bangers'], (320, 0, 0, 880, 466, 0, 48, 127, 24), 0x9dacbf73, 'resultat'),
    ('TIME EXTEND', ['knewave', 'marker', 'bangers'], (320, 256, 0, 800, 461, 128, 128, 127, 16), 0x50650f73, 'extend'),
    ('TIME', 'luckiest', (448, 256, 0, 832, 463, 192, 112, 64, 16), 0x9e74351a, 'classement'),
    ('SECTIONBEST', 'luckiest', (448, 256, 0, 848, 463, 80, 208, 96, 16), 0x183de3bf, 'classement'),
    ('TRICK', 'luckiest', (448, 256, 0, 832, 463, 192, 128, 64, 16), 0xb870af4f, 'classement'),
    ('BESTTRICK', 'luckiest', (448, 256, 0, 848, 463, 0, 192, 96, 16), 0x49096956, 'classement'),
    ('TOTAL', 'luckiest', (448, 256, 0, 832, 463, 192, 144, 64, 16), 0x9e9a0f61, 'classement'),
    ('RESULTS', 'luckiest', (448, 256, 0, 992, 461, 0, 224, 104, 24), 0xb3a53aab, 'classement'),
    ('pts', 'changa', (448, 256, 0, 864, 464, 216, 96, 24, 16), 0xa5ed2733, 'pts16'),
    ('FREE STYLE', ['luckiest', 'changa', 'bangers'], (448, 256, 0, 1008, 461, 192, 160, 64, 12), 0xce182ce8, 'freestyle'),
    ('BOOST', ['knewave', 'bangers', 'luckiest'], (320, 0, 0, 864, 467, 0, 188, 72, 16), 0xc0206bb2, 'boost'),
    ('TIME', ['knewave', 'bangers', 'luckiest'], (320, 0, 0, 880, 467, 72, 188, 80, 16), 0x8e88ec64, 'boost'),
    ('1P WIN', ['luckiest', 'bangers', 'anton'], (384, 256, 0, 944, 462, 120, 240, 48, 12), 0x7de15a67, 'vs'),
    ('2P WIN', ['luckiest', 'bangers', 'anton'], (384, 256, 0, 960, 462, 168, 240, 48, 12), 0xef492e3f, 'vs'),
    ('YOU', ['luckiest', 'bangers', 'anton'], (384, 256, 0, 960, 464, 144, 24, 48, 12), 0xd8b2d88f, 'vs'),
    ('RIVAL', ['luckiest', 'bangers', 'anton'], (384, 256, 0, 976, 464, 144, 12, 48, 12), 0x0fee614a, 'vs'),
]
# DEMO PLAY de la démo : lettres rondes bleues (reflets clairs), contour noir d'un texel ; le contour est imposé (mesuré, le
# noir et le bleu foncé du bas des lettres se confondent : tout passait en remplissage, sans contour)
CATALOGUE += [dict(text='DEMO PLAY', font=['luckiest', 'bangers', 'londrina'], r=(320, 0, 0, 928, 467, 64, 228, 108, 20), zone=(0, 0, 108, 20),
                   fond=lambda c: c.max(-1) <= 4, want=0xba229bcf, vram=True, force=dict(orad=1.0, sdx=0, sdy=0, shadow=(3, 3, 3)), fam='demo')]
# boutons gris des règles (RULE BOOST TIME TRICK TOTAL : texte olive sur bouton gris, comme RETRY)
CATALOGUE += [dict(text=t, font='archivo', r=(320, 0, 0, 896, 467, u, v, 56, 24), zone=(4, 4, 48, 16), texte='sat', tol=5, fam='regles', want=h, vram=True)
              for t, u, v, h in [('RULE', 56, 204, 0x7d81a845), ('BOOST', 0, 204, 0x4646f824), ('TIME', 112, 204, 0xfb1e74af),
                                 ('TRICK', 168, 204, 0x3ce94187), ('TOTAL', 160, 164, 0x60d0a398)]]

F = ['x', 'y', 'w', 'h', 'px', 'py', 'dp', 'cx', 'cy', 'u0', 'v0', 'u1', 'v1', 'kind', 'semi', 'raw', 'r', 'g', 'b']


def load_dump(fn):
    d = open(fn, 'rb').read(); n = struct.unpack_from('<i', d)[0]; sz = 19 * 4
    els = [dict(zip(F, struct.unpack_from('<19i', d, 4 + i * sz))) for i in range(n)]
    vr = np.frombuffer(d, dtype='<u2', count=1024 * 512, offset=4 + n * sz).reshape(512, 1024)
    return els, vr


def texel(vr, px, py, dp, cx, cy, u, v):
    u &= 255; v &= 255
    if dp == 0: w = int(vr[(py + v) & 511, (px + (u >> 2)) & 1023]); return int(vr[cy, cx + ((w >> ((u & 3) * 4)) & 15)])
    if dp == 1: w = int(vr[(py + v) & 511, (px + (u >> 1)) & 1023]); return int(vr[cy, cx + ((w >> ((u & 1) * 8)) & 255)])
    return int(vr[(py + v) & 511, (px + u) & 1023])


def decode(vr, r):
    px, py, dp, cx, cy, u0, v0, w, h = r
    return np.array([[texel(vr, px, py, dp, cx, cy, u0 + i, v0 + j) for i in range(w)] for j in range(h)], dtype=np.uint16)


def fnv(t):
    h = 2166136261
    for c in t.flatten(): h = ((h ^ int(c)) * 16777619) & 0xffffffff
    return h


def rgb(t): return np.stack([t & 31, (t >> 5) & 31, (t >> 10) & 31], -1).astype(float)


# ---------------------------------------------------------------- contours : mise en page, aplatissement, tracé
def layout(font, text, track):
    """contours (en unités de la police, y vers le bas) du texte"""
    out = []; x = 0
    for ch in text:
        g = font.cmap.get(ord(ch), 0)
        for c in font.contours(g): out.append([(x + px, -py, on) for px, py, on in c])
        x += font.advance(g) + track * font.upem
    return out


def flatten(c, steps=6):
    """contour quadratique (points sur / hors courbe) -> polygone"""
    n = len(c); pts = []
    # point de départ sur la courbe
    k0 = next((i for i in range(n) if c[i][2]), None)
    if k0 is None: c = [((c[0][0] + c[1][0]) / 2, (c[0][1] + c[1][1]) / 2, 1)] + c; n += 1; k0 = 0
    seq = c[k0:] + c[:k0] + [c[k0]]
    cur = seq[0]; pts.append(cur[:2]); ctrl = None
    for p in seq[1:]:
        if p[2]:
            if ctrl is None: pts.append(p[:2])
            else:
                for s in range(1, steps + 1):
                    t = s / steps; a = (1 - t) ** 2; b = 2 * (1 - t) * t; d = t * t
                    pts.append((a * cur[0] + b * ctrl[0] + d * p[0], a * cur[1] + b * ctrl[1] + d * p[1]))
                ctrl = None
            cur = p
        else:
            if ctrl is not None:
                mid = ((ctrl[0] + p[0]) / 2, (ctrl[1] + p[1]) / 2, 1)
                for s in range(1, steps + 1):
                    t = s / steps; a = (1 - t) ** 2; b = 2 * (1 - t) * t; d = t * t
                    pts.append((a * cur[0] + b * ctrl[0] + d * mid[0], a * cur[1] + b * ctrl[1] + d * mid[1]))
                cur = mid
            ctrl = p
    return pts


def raster(polys, W, H, ss=4):
    """couverture (0..1) des polygones (règle non nulle), W x H points, ss x ss échantillons par point"""
    acc = np.zeros((H * ss, W * ss))
    edges = []
    for P in polys:
        for i in range(len(P) - 1):
            (x0, y0), (x1, y1) = P[i], P[i + 1]
            if y0 != y1: edges.append((x0 * ss, y0 * ss, x1 * ss, y1 * ss))
    E = np.array(edges) if edges else np.zeros((0, 4))
    ys = np.arange(H * ss) + 0.5
    for j, y in enumerate(ys):
        a = (E[:, 1] <= y) & (E[:, 3] > y); b = (E[:, 3] <= y) & (E[:, 1] > y)
        m = a | b
        if not m.any(): continue
        e = E[m]; t = (y - e[:, 1]) / (e[:, 3] - e[:, 1]); xs = e[:, 0] + t * (e[:, 2] - e[:, 0])
        wd = np.where(a[m], 1, -1); o = np.argsort(xs); xs = xs[o]; wd = wd[o]
        wn = 0
        for k in range(len(xs) - 1):
            wn += wd[k]
            if wn:
                l = max(0, int(math.ceil(xs[k] - 0.5))); r = min(W * ss, int(math.ceil(xs[k + 1] - 0.5)))
                if r > l: acc[j, l:r] = 1
    return acc.reshape(H, ss, W, ss).mean((1, 3))


SKEWS = (0, -0.06, -0.12, 0.06)   # pentes essayées ; mises par mesure_partielle (entrée skews : noms en italique des photos)
ROTS = (0,)   # angles essayés (degrés, positif : le texte monte vers la droite) ; mis par mesure_partielle (entrée rots)


def place(font, text, skew, track, box, rot=0):
    """polygones du texte, penchés de skew, tournés de rot degrés (BEST en biais du Big Air), mis dans la boîte
    box = (x0, y0, x1, y1) en texels"""
    cs = layout(font, text, track)
    cs = [[(x - skew * y, y, on) for x, y, on in c] for c in cs]
    if rot:
        ca, sa = math.cos(math.radians(rot)), math.sin(math.radians(rot))
        cs = [[(x * ca + y * sa, y * ca - x * sa, on) for x, y, on in c] for c in cs]
    polys = [flatten(c) for c in cs]
    allp = np.array([p for P in polys for p in P])
    mx, my = allp.min(0); Mx, My = allp.max(0)
    x0, y0, x1, y1 = box; sx = (x1 - x0) / (Mx - mx); sy = (y1 - y0) / (My - my)
    T = lambda x, y: (x0 + (x - mx) * sx, y0 + (y - my) * sy)
    return [[T(x, y) for x, y in P] for P in polys], [[T(x, y) + (on,) for x, y, on in c] for c in cs]


def iou(a, b): return (a & b).sum() / max(1, (a | b).sum())


def shift(m, dx, dy):
    o = np.zeros_like(m); H, W = m.shape
    o[max(0, dy):H + min(0, dy), max(0, dx):W + min(0, dx)] = m[max(0, -dy):H - max(0, dy), max(0, -dx):W - max(0, dx)]
    return o


def dilate(m, r):
    if r <= 0: return m.copy()
    o = m.copy(); R = int(math.ceil(r))
    for dy in range(-R, R + 1):
        for dx in range(-R, R + 1):
            if dx * dx + dy * dy <= r * r: o |= shift(m, dx, dy)
    return o


def effects(P, W, H, ro, dx, dy, wg=0):
    """silhouette (texels) : remplissage + contour de rayon ro + ombre décalée de (dx, dy), calculés 4 fois plus fin"""
    Q = [[(x * 4, y * 4) for x, y in p] for p in P]
    f = raster(Q, W * 4, H * 4, 2) >= 0.5
    if wg < 0: f = ~dilate(~f, -wg * 4)
    elif wg > 0: f = dilate(f, wg * 4)
    d = dilate(f, ro * 4); d = d | shift(d, dx * 4, dy * 4)
    return d.reshape(H, 4, W, 4).mean((1, 3)) >= 0.5


def row_color(cj, m):
    """couleur de remplissage d'une ligne de texels : médiane des pixels du remplissage ; sur un trait fin (1 ou 2
    texels : apostrophe, haut du 1) le plus clair, car le pinceau du jeu y a laissé des demi-teintes"""
    if not m.any(): return None
    v = cj[m]
    if len(v) <= 2: v = v[[int(np.argmax(v.sum(1)))]]
    return tuple(int(round(x)) for x in np.median(v, 0))


def split_fill(c, alpha):
    """remplissage = pixels clairs ; le contour / l'ombre (sombres, même rouges : luminance) n'en font pas partie.
    Seuil d'Otsu sur la luminance des pixels opaques ; s'il n'y a pas deux groupes nets : canal le plus fort > 8,5."""
    old = alpha & (c.max(-1) > 8.5)
    lum = c @ np.array([0.30, 0.59, 0.11])
    v = np.sort(lum[alpha])
    if len(v) < 8: return old
    best = None
    for k in range(1, len(v)):
        if v[k] == v[k - 1]: continue
        a, b = v[:k], v[k:]
        w = len(a) * len(b) * (a.mean() - b.mean()) ** 2
        if not best or w > best[0]: best = (w, (v[k - 1] + v[k]) / 2, a.mean(), b.mean())
    if not best or best[3] < 2 * max(best[2], 0.5): return old
    fill = alpha & (lum > best[1])
    return fill if fill.sum() >= 4 else old


def fill_rows(rows, H):
    """lignes sans couleur : celle de la plus proche ; puis dégradé lissé [1 2 1] (le jeu alterne des bandes)"""
    rows = list(rows)
    if not any(r is not None for r in rows): return [(31, 31, 31)] * H
    for j in range(H):
        if rows[j] is None:
            k = min((k for k in range(H) if rows[k] is not None), key=lambda k: abs(k - j)); rows[j] = rows[k]
    if H >= 3:
        R0 = [np.array(r, float) for r in rows]
        rows = [tuple(int(round(v)) for v in (R0[max(0, j - 1)] + 2 * R0[j] + R0[min(H - 1, j + 1)]) / 4) for j in range(H)]
    return rows


def colors(t, c, alpha, fill, big=None):
    """couleurs mesurées : ombre (médiane des pixels sombres), lignes du remplissage (brutes, None = ligne vide), drapeaux
    de demi-transparence, teinte moyenne du remplissage (pour grouper les membres d'une famille)"""
    H = t.shape[0]; dark = alpha & ~fill
    shadow = tuple(int(round(v)) for v in np.median(c[dark], 0)) if dark.any() else (0, 0, 0)
    stp = (t & 0x8000) != 0
    stp_f = bool(stp[fill].mean() >= 0.5); stp_s = bool(stp[dark].mean() >= 0.5) if dark.any() else stp_f
    if big is None: raw = [row_color(c[j], fill[j]) for j in range(H)]
    else: raw = [row_color(c[j], fill[j] & big[j] if (fill[j] & big[j]).any() else fill[j]) for j in range(H)]   # couleur de la ligne : celle du gros morceau s'il y en a
    if fill.sum() <= 8:                                       # signe minuscule (apostrophe) : tout en sa couleur la plus
        raw = [tuple(int(v) for v in c[fill][int(np.argmax(c[fill].sum(1)))]) if r else None for r in raw]   # claire
    return dict(shadow=shadow, rows_raw=raw, rows=fill_rows(raw, H), stp_f=stp_f, stp_s=stp_s, ndark=int(dark.sum()),
                teinte=tuple(float(v) for v in c[fill].mean(0)), nfill=int(fill.sum()))


def fit(font, text, t, plein=False):
    """mesure la recette d'un élément (texels décodés t) ; plein : tout l'opaque est du remplissage (planche rayée une
    ligne sur deux, lettres chromées en dégradé) : le contour n'est pas mesuré, seulement imposé (force)"""
    H, W = t.shape; c = rgb(t); alpha = t != 0
    fill = alpha if plein else split_fill(c, alpha)          # intérieur (pas le contour ni l'ombre, clairs ou sombres)
    if fill.sum() < 4: return None
    ys, xs = np.nonzero(fill); box0 = (xs.min(), ys.min(), xs.max() + 1, ys.max() + 1)
    if '|' in text: return fit_multi(font, text, t, c, alpha, fill)
    best = None
    tracks = (0,) if len(text) == 1 else (-0.04, -0.02, 0, 0.02, 0.05)
    for rot in ROTS:
        for skew in SKEWS:
            for track in tracks:
                for dx0 in (-0.5, 0, 0.5):
                    for dx1 in (-0.5, 0, 0.5):
                        box = (box0[0] + dx0, box0[1], box0[2] + dx1, box0[3])
                        P, _ = place(font, text, skew, track, box, rot)
                        s = iou(raster(P, W, H) >= 0.5, fill)
                        if not best or s > best[0]: best = (s, skew, track, box, rot)
    s, skew, track, box, rot = best
    P, C = place(font, text, skew, track, box, rot)
    wg = 0                                                  # graisse : essayée, déforme (BIG AIR) ; gardée à 0
    dark = alpha & ~fill
    bs = (iou(fill, alpha), 0, 0, 0)
    if dark.sum() >= 3:
        for ro in (0, 0.5, 1.0, 1.5):
            for dx in range(0, 3):
                for dy in range(0, 3):
                    v = iou(effects(P, W, H, ro, dx, dy, wg), alpha)
                    if v > bs[0] + 1e-9: bs = (v, ro, dx, dy)
    # rien de coupé : si le remplissage touche le bord de la case (planches de caractères serrées), le glyphe est
    # replacé un peu en retrait pour que contour et ombre tiennent entiers dans la case
    ro, sdx, sdy = bs[1], bs[2], bs[3]
    m = max(ro, 0.5 if dark.sum() >= 3 else 0)
    x0, y0, x1, y1 = box
    nb = (max(x0, m), max(y0, m), min(x1, W - m - sdx), min(y1, H - m - sdy))
    if nb != tuple(box) and nb[2] - nb[0] > 1 and nb[3] - nb[1] > 1:
        box = nb; P, C = place(font, text, skew, track, box, rot)
    R = dict(rot=rot, score=s, ombre_score=bs[0], skew=skew, track=track, box=box, C0=C, contours=contain(C, W, H, ro, sdx, sdy),
             orad=ro, sdx=sdx, sdy=sdy, wg=wg)
    R.update(colors(t, c, alpha, fill))
    return R


def components(m):
    """composantes connexes (4-voisins) d'un masque : liste de masques, la plus grande d'abord"""
    H, W = m.shape; lab = np.zeros((H, W), int); n = 0; out = []
    for y0 in range(H):
        for x0 in range(W):
            if not m[y0, x0] or lab[y0, x0]: continue
            n += 1; st = [(y0, x0)]; lab[y0, x0] = n
            while st:
                y, x = st.pop()
                for yy, xx in ((y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)):
                    if 0 <= yy < H and 0 <= xx < W and m[yy, xx] and not lab[yy, xx]: lab[yy, xx] = n; st.append((yy, xx))
            out.append(lab == n)
    return sorted(out, key=lambda k: -k.sum())


# découpe explicite des morceaux (texel x, y -> numéro du morceau) quand la règle « suffixe en bas à droite » ne va pas :
# km/h (« km » à gauche, « /h » le long de la grande barre), /8 (barre, puis le petit 8 en haut à droite)
def _kmh(x, y):
    d = x + 0.5 + 0.5 * y                                   # distance le long des traits penchés à 1/2
    return 0 if d < 19.25 else 1 if d < 22.25 else 2


def _place16(x, y): return 1 if x >= 9 and y >= 6 else 0      # places 16 x 16 de la Compétition : gros chiffre, suffixe en bas à droite


SPLITS = {(t, 16, 16): _place16 for t in ['1|st', '2|nd', '3|rd', '4|th', '5|th', '6|th', '7|th', '8|th']}   # (texte, case) : propre à cette taille
SPLITS.update({'SNOW|MAN': lambda x, y: 1 if y > 17 - 0.58 * (x - 26) else 0,   # MAN : sous la droite penchée comme les lignes
               'km|/|h': _kmh, '/|8': lambda x, y: 1 if x + 0.5 >= 11.0 - 0.5 * y else 0, 'S|TOOLIE': lambda x, y: 1 if x >= 17 else 0})
# morceaux de couleurs différentes : un calque (une recette) par morceau, même empreinte ; le moteur les superpose
LAYERED = {'/|8'}


def t_redresse(font, Pc, tc):
    """« t » de la police système (cases 8 x 8, « Pts » des valeurs du HUD) : le t du jeu n'a pas de hampe (aussi haut que
    le s), l'ajustement l'écrasait à 57 % de sa hauteur et le posait un texel au-dessus de la ligne de base (barre en
    « + », plus court que P et s). Redessiné ici d'après la police : même hauteur que le P (dans Archivo Black, la hampe du
    t monte à la hauteur des capitales) et même ligne de base que P et s ; largeur et place en x de l'ajustement gardées.
    Pc, tc : contours (texels) du P et du t ajustés ; rend les contours du t."""
    g = font.cmap[ord('t')]; gp = font.cmap[ord('P')]
    cs = font.contours(g); fx = [p[0] for c in cs for p in c]; fy = [p[1] for c in cs for p in c]
    py = [p[1] for c in font.contours(gp) for p in c]
    Py = [y for c in Pc for _, y, _ in c]; tx = [x for c in tc for x, _, _ in c]
    sy = (max(Py) - min(Py)) / (max(py) - min(py)); base = max(Py) + min(py) * sy          # ligne de base du P (texels)
    sx = (max(tx) - min(tx)) / (max(fx) - min(fx))
    out = [[(min(tx) + (x - min(fx)) * sx, base - y * sy, on) for x, y, on in c] for c in cs]
    bas = max(y for c in out for _, y, _ in c)                                              # jambage (-12) sous la base :
    if bas > max(Py): out = [[(x, y - (bas - max(Py)), on) for x, y, on in c] for c in out] # ramené dans la case comme le P
    return out


def t_droit(recs, fonts):
    """applique t_redresse aux recettes de la police système (famille systeme)"""
    P = next((R for R in recs if R.get('fam') == 'systeme' and R['text'] == 'P' and (R['w'], R['h']) == (8, 8)), None)
    if P is None: return
    for R in recs:
        if R.get('fam') == 'systeme' and R['text'] == 't' and (R['w'], R['h']) == (8, 8):
            R['C0'] = t_redresse(fonts[R['font']], P['contours'], R['contours'])
            R['contours'] = contain(R['C0'], 8, 8, R['orad'] + max(0, R['wg']), R['sdx'], R['sdy'])


def contain(C, W, H, ro, sdx, sdy, m=0.0):
    """rien de coupé : contours ramenés (homothétie, même centre) pour que remplissage + contour + ombre tiennent dans la
    case W x H (le rendu ne dessine rien hors de l'élément) ; une boîte accrochée au texel peut toucher la limite"""
    pts = np.array([p for c in C for p in flatten(c)])
    mx, my = pts.min(0); Mx, My = pts.max(0)
    lo_x, lo_y, hi_x, hi_y = ro + m, ro + m, W - ro - sdx - m, H - ro - sdy - m
    if mx >= lo_x - 1e-3 and my >= lo_y - 1e-3 and Mx <= hi_x + 1e-3 and My <= hi_y + 1e-3: return C
    sx = min(1.0, (hi_x - lo_x) / max(1e-6, Mx - mx)); sy = min(1.0, (hi_y - lo_y) / max(1e-6, My - my))
    nx0 = min(max(mx, lo_x), hi_x - (Mx - mx) * sx); ny0 = min(max(my, lo_y), hi_y - (My - my) * sy)
    return [[(nx0 + (x - mx) * sx, ny0 + (y - my) * sy, on) for x, y, on in c] for c in C]


def fit_multi(font, text, t, c, alpha, fill):
    """texte en morceaux de tailles différentes (« 8|TH » : gros chiffre + petit suffixe) : le 1er morceau va dans la plus
    grande tache du remplissage, le reste dans les autres taches ; chacun est ajusté dans sa propre boîte"""
    H, W = t.shape; segs = text.split('|'); fl = font if isinstance(font, (list, tuple)) else [font] * len(segs)
    comp = components(fill)
    # une colonne au bord de la case (bout de la case voisine sur une planche serrée) n'est pas une lettre : écartée
    edge = [m for m in comp if np.nonzero(m)[1].max() - np.nonzero(m)[1].min() < 1 and np.nonzero(m)[1].min() in (0, W - 1)]
    for m in edge: fill = fill & ~m; alpha = alpha & ~m
    comp = [m for m in comp if not any(m is e for e in edge)]
    if len(comp) < 1: return None
    # coupe : à droite, les colonnes dont le haut du remplissage reste dans le bas de la case (zone du suffixe) ;
    # le gros morceau prend tout le reste
    sk = (text, W, H) if (text, W, H) in SPLITS else text
    if sk in SPLITS:
        lab = np.array([[SPLITS[sk](x, y) for x in range(W)] for y in range(H)])
        masks = [fill & (lab == k) for k in range(len(segs))]
        if any(m.sum() < 3 for m in masks): return None
    else:
        top = [np.nonzero(fill[:, x])[0].min() if fill[:, x].any() else H for x in range(W)]
        zone = H - int(round(H * 0.42)); xc = W
        while xc > 0 and top[xc - 1] >= zone: xc -= 1
        suf = fill.copy(); suf[:, :xc] = False
        if suf.sum() < 4 or (fill & ~suf).sum() < 4: return None
        masks = [fill & ~suf, suf]
    P = []; C = []; segs_pc = []; segs_info = []; rots = []
    for seg, f, m in zip(segs, fl, masks):
        ys, xs = np.nonzero(m); b0 = (xs.min(), ys.min(), xs.max() + 1, ys.max() + 1); best = None
        tracks = (0,) if len(seg) == 1 else (-0.04, 0, 0.05)
        for rot in ROTS:                                    # (texte tourné : SNOW / MAN des noms des riders)
          for skew in ((0, -0.06, -0.12, 0.06, -0.2, 0.2, 0.35, 0.5) if ROTS == (0,) else SKEWS):
            for track in tracks:
                for dx0 in (-0.5, 0, 0.5):
                    for dx1 in (-0.5, 0, 0.5):
                        for dy0 in (-0.5, 0):
                            box = (b0[0] + dx0, b0[1] + dy0, b0[2] + dx1, b0[3])
                            Pp, _ = place(f, seg, skew, track, box, rot)
                            v = iou(raster(Pp, W, H) >= 0.5, m)
                            if not best or v > best[0]: best = (v, skew, track, box, rot)
        Pp, Cc = place(f, seg, best[1], best[2], best[3], best[4]); P += Pp; C += Cc; segs_pc.append((Pp, Cc)); segs_info.append((seg, best[1], best[2], best[3]))
        rots.append(best[4])
    if text in LAYERED:
        lab = np.array([[SPLITS[text](x, y) for x in range(W)] for y in range(H)])
        out = []
        for k, (Pp, Cc) in enumerate(segs_pc):
            R = finish(Pp, Cc, t, c, alpha & (lab == k), masks[k], masks[k])
            if R: out.append(R)
        if len(out) != len(segs_pc): return None
        sc = iou(raster(P, W, H) >= 0.5, fill)
        return dict(out[0], score=sc, ombre_score=min(r['ombre_score'] for r in out), layers=out, segs=segs_info)
    R = finish(P, C, t, c, alpha, fill, masks[0])
    if R: R['segs'] = segs_info; R['rot'] = rots[0]          # (tourné : pas réaligné par aligne)
    return R


def finish(P, C, t, c, alpha, fill, big):
    """graisse, contour, ombre, couleurs d'un dessin déjà placé (contours C, polygones P)"""
    H, W = t.shape
    # graisse et contour choisis ensemble : remplissage + silhouette (trous compris : les boucles du 8 restent ouvertes)
    Q = [[(x * 4, y * 4) for x, y in p] for p in P]
    f4 = raster(Q, W * 4, H * 4, 2) >= 0.5
    dark = alpha & ~fill; best = None
    for g in (0, -0.25, -0.5, -0.75):                       # traits plus fins (police plus grasse que le pinceau du jeu)
        m = ~dilate(~f4, -g * 4) if g else f4
        sf = iou(m.reshape(H, 4, W, 4).mean((1, 3)) >= 0.5, fill)
        bs = (iou(fill, alpha), 0, 0, 0)
        if dark.sum() >= 3:
            for ro in (0, 0.5, 1.0, 1.5):
                for dx in range(0, 3):
                    for dy in range(0, 3):
                        v = iou(effects(P, W, H, ro, dx, dy, g), alpha)
                        if v > bs[0] + 1e-9: bs = (v, ro, dx, dy)
        if not best or sf + bs[0] > best[0] + 0.005: best = (sf + bs[0], sf, g, bs)
    _, s, wg, bs = best
    R = dict(score=s, ombre_score=bs[0], skew=0, track=0, box=None, C0=C, contours=contain(C, W, H, bs[1] + max(0, wg), bs[2], bs[3]),
             orad=bs[1], sdx=bs[2], sdy=bs[3], wg=wg)
    R.update(colors(t, c, alpha, fill, big))
    return R


def c15(c, stp=False):
    v = c[0] | c[1] << 5 | c[2] << 10
    return v | 0x8000 if stp or not v else v


# ---------------------------------------------------------------- familles : paramètres unifiés, rapport des écarts
def _mediane_grille(vals, pas):
    v = sorted(vals); m = v[len(v) // 2] if len(v) % 2 else (v[len(v) // 2 - 1] + v[len(v) // 2]) / 2
    return round(m / pas) * pas


def _mode(vals):
    cnt = {}
    for v in vals: cnt[v] = cnt.get(v, 0) + 1
    return max(cnt, key=lambda k: (cnt[k], -abs(k[0]) - abs(k[1])))


def harmonise(recs, polices, rapport):
    """unifie les paramètres de chaque famille : police (contrôle), graisse, rayon du contour, ombre (médiane / mode des
    membres mesurés avec un contour), ombre et couleurs de remplissage (médiane ligne par ligne) par sous-groupe de même
    palette, même hauteur et même teinte ; puis replace les contours dans la case. Écrit les écarts dans rapport."""
    fams = {}
    for R in recs:
        if R.get('fam') and 'layers' not in R and not R.get('calque'): fams.setdefault(R['fam'].split('/')[0], []).append(R)
    for fam, G in sorted(fams.items()):
        fonts = sorted(set(R['font'] for R in G)); permises = FAMILLES.get(fam)
        for sf in sorted(set(R['fam'] for R in G)):          # une police par famille (« juges » et « juges/gros » peuvent différer)
            fs = sorted(set(R['font'] for R in G if R['fam'] == sf))
            if len(fs) > 1 and (permises is None or any(f not in permises for f in fs)): rapport.append('ERREUR famille %s : plusieurs polices %s' % (sf, fs))
        mes = [R for R in G if R['ndark'] >= 3] or G
        orad = _mediane_grille([R['orad'] for R in mes], 0.5); wg = _mediane_grille([R['wg'] for R in mes], 0.25)
        sdx, sdy = _mode([(R['sdx'], R['sdy']) for R in mes])
        shadow = tuple(int(round(v)) for v in np.median([R['shadow'] for R in mes], 0))
        # sous-groupes de couleurs : même palette, même hauteur, teinte moyenne proche (écart <= 5/31 par canal)
        sg = []
        for R in G:
            key = (R['cx'], R['cy'], R['h'])
            for s in sg:
                if s['key'] == key and all(abs(a - b) <= 5 for a, b in zip(s['teinte'], R['teinte'])): s['m'].append(R); break
            else: sg.append(dict(key=key, teinte=R['teinte'], m=[R]))
        for s in sg:
            H = s['key'][2]; raw = []
            for j in range(H):
                v = [R['rows_raw'][j] for R in s['m'] if R['rows_raw'][j] is not None]
                raw.append(tuple(int(round(x)) for x in np.median(v, 0)) if v else None)
            rows = fill_rows(raw, H)
            for R in s['m']: R['rows_fam'] = rows
        ecarts = []
        for R in G:
            d = []
            if R['orad'] != orad: d.append('contour %.1f>%.1f' % (R['orad'], orad))
            if R['wg'] != wg: d.append('graisse %+.2f>%+.2f' % (R['wg'], wg))
            if (R['sdx'], R['sdy']) != (sdx, sdy): d.append('ombre (%d,%d)>(%d,%d)' % (R['sdx'], R['sdy'], sdx, sdy))
            if max(abs(a - b) for a, b in zip(R['shadow'], shadow)) > 2: d.append('ombre couleur %s>%s' % (R['shadow'], shadow))
            dr = max(max(abs(a - b) for a, b in zip(x, y)) for x, y in zip(R['rows'], R['rows_fam']))
            if dr > 2: d.append('remplissage ecart %d/31' % dr)
            if d: ecarts.append('%s %08x : %s' % (R['text'], R['sum'], ', '.join(d)))
            R.update(orad=orad, wg=wg, sdx=sdx, sdy=sdy, shadow=shadow, rows=R['rows_fam'])
            if R.get('force_'): R.update(R['force_'])   # imposé (textes blancs des chargements : sans ombre, quelle que soit la famille)
        # pente commune aux textes d'une même écriture (TECHNICAL MERIT ressortait en italique parmi les lignes droites
        # du panneau des juges) : la pente de la majorité, si elle est nette (au moins 60 % des textes)
        for sf in sorted(set(R['fam'] for R in G)):
            T = [R for R in G if R['fam'] == sf and len(R['text']) > 1 and not R.get('segs') and R.get('box') is not None]
            if len(T) < 3: continue
            pm = _mode([(round(R['skew'], 2), 0) for R in T])[0]
            if sum(abs(R['skew'] - pm) <= 0.05 for R in T) < 0.6 * len(T): continue
            for R in T:
                if abs(R['skew'] - pm) > 0.05: rapport.append('    pente %s %08x : %.2f>%.2f' % (R['text'], R['sum'], R['skew'], pm)); R['skew'] = pm
        aligne(G, polices, rapport)
        for R in G: R['contours'] = contain(R['C0'], R['w'], R['h'], R['orad'] + max(0, R['wg']), R['sdx'], R['sdy'])
        rapport.append('famille %-10s %3d membres  police %-8s graisse %+.2f  contour %.1f  ombre (%d,%d) %s  %d groupes de couleurs  %d écarts corrigés' % (
            fam, len(G), '+'.join(fonts), wg, orad, sdx, sdy, shadow, len(sg), len(ecarts)))
        for e in ecarts: rapport.append('    ' + e)


# ---------------------------------------------------------------- alignement : ligne de base et haut des capitales communs, accrochés au texel
# Dans le jeu, les glyphes d'une même planche ne sont pas tous à la même hauteur dans leur case (le « 3 » du chrono est
# plus court que le « 0 », « SECT1 » est un demi-texel plus bas que ses chiffres). Ces écarts ne sont pas reproduits :
# par groupe (famille, taille de case), les glyphes seuls partagent la ligne de base, le haut des capitales, la pente,
# et chaque caractère sa boîte en x (médianes) ; un texte garde sa ligne de base et sa hauteur de capitale arrondies,
# ou celles qu'ALIGNE impose au groupe (étiquettes et valeurs d'une même ligne du HUD). Ligne de base et haut des
# capitales tombent sur des texels entiers (un pixel entier en x2, x3 et x4 : pas de bord flou), les côtés sur des
# demi-texels ; les rondes ne dépassent pas (bas et hauts identiques au pixel). Les minuscules sont posées d'après les
# métriques de la police (hauteur d'x, jambages) ; un jambage qui sortirait de la case est comprimé.
# familles dessinées au gabarit commun (planches de caractères à chasse fixe) : chaque glyphe garde les proportions de sa
# police (même facteur de largeur pour toute la planche), centré sur le centre commun des cases ; sinon chaque glyphe
# était étiré dans la boîte d'encre du pixel du jeu (un « 1 » de 2 texels, un « b » décalé, des écarts irréguliers)
NATUREL = {'petite', 'systeme', 'chrono', 'chrono12', 'chronorank', 'gros', 'chiffres24', 'juges', 'bulle', 'chiffres16', 'graffiti'}
NATUREL.add('fin_chiffres')   # points de la fin de la Compétition (planche de chiffres 8 x 16)
ALIGNE = {('chrono', 16): (2, 15), ('systeme', 8): (1, 7), ('etiq8', 8): (1, 7), ('petite', 12): (1, 10)}   # (haut des capitales, ligne de base)
# boîte d'un texte imposée (x0, x1, haut des capitales, ligne de base) quand l'ajustement l'a rapetissé : IRIN du classement
# (encre de l'original x 1-35, y 0-11 comme BOSS ou NICK ; l'ajustement donnait des capitales de 6 texels au lieu de 8)
BOITE_TEXTE = {0xf2ec2a47: (1.5, 35.5, 2, 10)}
# colonnes du HUD de course (correction d'affichage seule : l'exe décale les cases à l'écran, le jeu ne change pas) : les
# valeurs des lignes SECT1-3 (cases 8 x 8 à partir de x + 28 de l'étiquette, pas 8) sont posées à x + 34, au même x que
# la valeur de TIME (étiquette TIME de 32 texels, SECT de 24) ; le bloc RECORD (valeurs à x + 24) est déjà aligné
# (textes ancres, famille, case w, h, dx de la 1re, pas, nombre, décalage) ; SAVE du menu de fin de manche : sur l'axe des autres mots
COLONNES = [(('SECT1', 'SECT2', 'SECT3'), 'etiq8', 8, 8, 28, 8, 8, 6),
            (('SAVE',), 'menufin', 32, 16, 0, 1, 1, -4)]


def _arr(v, pas=1.0): return round(v / pas) * pas


def _cap(font):
    """hauteur de capitale et d'x (unités de la police) : haut du H (sinon du 0) et du x"""
    def top(ch):
        g = font.cmap.get(ord(ch), 0); ys = [py for c in font.contours(g) for _, py, _ in c]
        return max(ys) if ys else None
    cap = top('H') or top('0') or font.upem * 0.7; xh = top('x') or cap * 0.72
    return cap, xh


def cap_texte(font, text, track):
    """haut des capitales d'un texte (unités de la police) : le plus haut de ses chiffres et majuscules (sinon le haut du
    texte : rien n'est écrasé au-dessus), et hauteur d'x de la police"""
    tops = []; allt = []
    for ch, cs in zip(text, layout_g(font, text, track)):
        ys = [y for c in cs for _, y, _ in c]
        if not ys: continue
        allt.append(min(ys))
        if ch.isdigit() or ch.isupper(): tops.append(min(ys))
    cap = -(min(tops) if tops else min(allt) if allt else -font.upem * 0.7)
    return cap, _cap(font)[1]


def layout_g(font, text, track):
    """contours du texte, glyphe par glyphe (unités de la police, y vers le bas, ligne de base y = 0)"""
    out = []; x = 0
    for ch in text:
        g = font.cmap.get(ord(ch), 0)
        out.append([[(x + px, -py, on) for px, py, on in c] for c in font.contours(g)])
        x += font.advance(g) + track * font.upem
    return out


def etendue(font, text, skew, track):
    """boîte (unités de la police) du texte penché de skew"""
    pts = [(x - skew * y, y) for cs in layout_g(font, text, track) for c in cs for x, y, _ in c]
    return min(p[0] for p in pts), min(p[1] for p in pts), max(p[0] for p in pts), max(p[1] for p in pts)


def pose(font, text, skew, track, T):
    """contours du texte penchés de skew puis passés par T(x, y) -> (X, Y) texels ; renvoie polygones, contours (avec
    drapeaux sur / hors courbe) et n° de glyphe de chaque contour"""
    polys = []; C = []; gi = []
    for k, cs in enumerate(layout_g(font, text, track)):
        for c in cs:
            c2 = [(x - skew * y, y, on) for x, y, on in c]
            C.append([T(x, y) + (on,) for x, y, on in c2]); polys.append([T(x, y) for x, y in flatten(c2)]); gi.append(k)
    return polys, C, gi


def pose_texte(font, text, skew, track, X0, X1, Yc, Yb, cap, lo_y, hi_y):
    """texte posé d'après ses métriques : capitales de Yc à Yb (ligne de base), x de X0 à X1 (boîte d'encre) ; ce qui
    dépasse au-dessus des capitales ou au-dessous de la ligne de base et sortirait de la case est comprimé.
    Renvoie (polygones, contours, n° de glyphe), (compression haute, compression basse)"""
    mx, my, Mx, My = etendue(font, text, skew, track)
    s = (Yb - Yc) / cap; sx = (X1 - X0) / max(1e-6, Mx - mx)
    top, bot = Yb + my * s, Yb + My * s; ka = kd = 1.0
    if bot > hi_y + 1e-6: kd = max(0.0, (hi_y - Yb) / (bot - Yb))
    if top < lo_y - 1e-6: ka = max(0.0, (Yc - lo_y) / (Yc - top))
    def T(x, y):
        Y = Yb + y * s
        if Y > Yb: Y = Yb + (Y - Yb) * kd
        elif Y < Yc: Y = Yc - (Yc - Y) * ka
        return (X0 + (x - mx) * sx, Y)
    return pose(font, text, skew, track, T), (ka, kd)


def pose_boite(font, text, skew, track, X0, Y0, X1, Y1):
    """texte dont la boîte d'encre penchée est mise exactement dans (X0, Y0, X1, Y1) : hauts et bas identiques"""
    mx, my, Mx, My = etendue(font, text, skew, track)
    sx = (X1 - X0) / max(1e-6, Mx - mx); sy = (Y1 - Y0) / max(1e-6, My - my)
    return pose(font, text, skew, track, lambda x, y: (X0 + (x - mx) * sx, Y0 + (y - my) * sy))


def aplanir(C, gi, lignes, tol):
    """chaque glyphe dont le bas ou le haut tombe à tol près d'une ligne (base, capitales, x) y est amené exactement :
    plus de dépassement des rondes, bas et hauts identiques au pixel"""
    out = list(C)
    for k in range(max(gi) + 1 if gi else 0):
        idx = [i for i, g in enumerate(gi) if g == k]
        pts = [p for i in idx for p in flatten(C[i])]
        if not pts: continue
        y0 = min(p[1] for p in pts); y1 = max(p[1] for p in pts)
        n0 = min(lignes, key=lambda L: abs(L - y0)); n1 = min(lignes, key=lambda L: abs(L - y1))
        n0 = n0 if abs(n0 - y0) <= tol else y0; n1 = n1 if abs(n1 - y1) <= tol else y1
        if (n0, n1) == (y0, y1) or n1 - n0 < 0.5 or y1 - y0 < 1e-6: continue
        a = (n1 - n0) / (y1 - y0)
        for i in idx: out[i] = [(x, n0 + (y - y0) * a, on) for x, y, on in C[i]]
    return out


def _tol(Yc, Yb): return 0.05 * (Yb - Yc) + 0.15


def aligne(G, fonts, rapport):
    """membres G d'une famille (paramètres déjà unifiés) : contours replacés, par groupe (famille, taille de case)"""
    groupes = {}
    for R in G:
        if R.get('calque') or 'layers' in R or not R.get('pk') or R.get('rot'): continue   # (texte tourné : laissé tel que mesuré)
        groupes.setdefault((R['fam'], R['w'], R['h']), []).append(R)
    for (fam, W, H), M in sorted(groupes.items()):
        ro = M[0]['orad'] + max(0, M[0]['wg']); sdx, sdy = M[0]['sdx'], M[0]['sdy']
        lo_y, hi_y, lo_x, hi_x = ro, H - ro - sdy, ro, W - ro - sdx
        Yb_max, Yc_min = math.floor(hi_y + 1e-6), math.ceil(lo_y - 1e-6)
        force = ALIGNE.get((fam, H)); info = {}; notes = []
        def bornes(Yc, Yb):
            Yb = int(min(Yb, Yb_max)); Yc = int(max(Yc, Yc_min))
            if Yb <= Yc: Yc = max(Yc_min, Yb - 1)
            return Yc, Yb
        def xb(x0, x1):
            a = max(_arr(x0, 0.5), lo_x); b = min(_arr(x1, 0.5), hi_x)
            if b - a < 0.5: a, b = max(lo_x, (a + b) / 2 - 0.25), min(hi_x, (a + b) / 2 + 0.25)
            return a, b
        for R in M:                                           # mesures implicites : ligne de base, hauteur de capitale
            if R.get('box') is None or isinstance(R['pk'], tuple): continue
            font = fonts[R['pk']]; cap, xh = _cap(font) if len(R['text']) == 1 else cap_texte(font, R['text'], R['track'])
            mx, my, Mx, My = etendue(font, R['text'], R['skew'], R['track'])
            x0, y0, x1, y1 = R['box']; sy = (y1 - y0) / max(1e-6, My - my)
            info[id(R)] = dict(font=font, cap=cap, xh=xh, Yb=y0 - my * sy, Hc=cap * sy, x0=x0, x1=x1, y0=y0, y1=y1)
        seuls = [R for R in M if id(R) in info and len(R['text']) == 1]
        textes = [R for R in M if id(R) in info and len(R['text']) > 1]
        morceaux = [R for R in M if R.get('segs') and id(R) not in info and not R.get('calque')]
        if seuls:                                             # planche de caractères : paramètres communs du groupe
            caps = [R for R in seuls if R['text'].isdigit() or R['text'].isupper()] or seuls
            Yb = _arr(np.median([info[id(R)]['Yb'] for R in caps])); Hc = max(1, _arr(np.median([info[id(R)]['Hc'] for R in caps])))
            if force: Hc, Yb = force[1] - force[0], force[1]
            Yc, Yb = bornes(Yb - Hc, Yb)
            skew = _mode([(R['skew'], 0) for R in seuls])[0]
            xbox = {}
            for ch in set(R['text'] for R in seuls):
                mm = [R for R in seuls if R['text'] == ch]
                xbox[ch] = xb(np.median([info[id(R)]['x0'] for R in mm]), np.median([info[id(R)]['x1'] for R in mm]))
            kx = 1.0
            if fam in NATUREL:                                # gabarit commun : proportions de la police, centre commun
                nat = {}
                for R in seuls:
                    ch = R['text']; I = info[id(R)]
                    if not ch.isalnum(): continue
                    mx, my, Mx, My = etendue(I['font'], ch, skew, 0)
                    nat[ch] = (Mx - mx) * (Yb - Yc) / _cap(I['font'])[0]
                lar = [(xbox[ch][1] - xbox[ch][0]) / w for ch, w in nat.items() if w > 0.5 and xbox[ch][1] - xbox[ch][0] > 1.5]
                kx = min(1.3, max(0.4, float(np.median(lar)))) if lar else 1.0
                ctr = [(xbox[ch][0] + xbox[ch][1]) / 2 for ch in nat if ch.isdigit() or ch.isupper()] or [(lo_x + hi_x) / 2]
                cx = _arr(float(np.median(ctr)), 0.5)
                for ch, w in nat.items():
                    w = min(w * kx, hi_x - lo_x); a = max(lo_x, cx - w / 2); b = min(hi_x, a + w); a = b - w
                    if fam == 'petite':                       # recomposée par l'exe (hd2d_chasse) : encre au texel entier
                        a = max(math.ceil(lo_x - 1e-6), round(a)); b = min(math.floor(hi_x + 1e-6), max(a + 1, round(b)))
                    xbox[ch] = (a, b)
                notes.append('gabarit commun : largeur x%.2f des proportions de la police, centre x %.1f' % (kx, cx))
            dmax = 0.0
            for R in seuls:
                ch = R['text']; I = info[id(R)]; font = I['font']; a, b = xbox[ch]
                if ch.isdigit() or ch.isupper():              # capitale : boîte commune exactement
                    _, C, gi = pose_boite(font, ch, skew, 0, a, Yc, b, Yb); box = (a, Yc, b, Yb)
                elif ch.islower():                            # minuscule : métriques de la police, jambages compris
                    (_, C, gi), (ka, kd) = pose_texte(font, ch, skew, 0, a, b, Yc, Yb, I['cap'], lo_y, hi_y)
                    s = (Yb - Yc) / I['cap']; C = aplanir(C, gi, [Yb, Yc, Yb - I['xh'] * s], _tol(Yc, Yb)); box = (a, Yc, b, Yb)
                    if min(ka, kd) < 0.6:                     # jambage écrasé (le p de « pts » en 8 x 8 se lisait o) : la boîte
                        y0, y1 = bornes(_arr(I['y0']), _arr(I['y1']))   # d'encre mesurée, la lettre entière
                        if y1 - y0 >= 3: _, C, gi = pose_boite(font, ch, skew, 0, a, y0, b, y1); box = (a, y0, b, y1); ka = kd = 1.0
                    if min(ka, kd) < 0.999: notes.append('%s comprimé %.2f/%.2f' % (ch, ka, kd))
                elif fam in NATUREL and ch in '.,':           # point, virgule d'une planche au gabarit commun : proportions de
                    mx, my, Mx, My = etendue(font, ch, skew, 0)   # la police (un point rond, pas un trait bas), bas sur sa mesure
                    s = (Yb - Yc) / _cap(font)[0]; w = (Mx - mx) * s * kx; hh = (My - my) * s
                    y1 = min(Yb_max, _arr(I['y1'])) if ch == ',' else Yb; c0 = (I['x0'] + I['x1']) / 2
                    a = max(lo_x, c0 - w / 2); b = min(hi_x, a + w)
                    _, C, gi = pose_boite(font, ch, skew, 0, a, y1 - hh, b, y1); box = (a, y1 - hh, b, y1)
                else:                                         # ponctuation : sa propre boîte, arrondie au texel
                    y0, y1 = bornes(_arr(I['y0']), _arr(I['y1']))
                    if y1 <= y0: y1 = y0 + 1
                    _, C, gi = pose_boite(font, ch, skew, 0, a, y0, b, y1); box = (a, y0, b, y1)
                dmax = max(dmax, abs(I['y1'] - box[3]), abs(I['y0'] - box[1]))
                R.update(C0=C, box=box, skew=skew)
            rapport.append('    aligné %-12s %2dx%2d : %3d glyphes  capitales y %d-%d  pente %.2f  écart max %.2f texel%s' % (
                fam, W, H, len(seuls), Yc, Yb, skew, dmax, '  (ALIGNE)' if force else ''))
        for R in textes:                                      # texte entier : sa ligne de base et ses capitales arrondies
            I = info[id(R)]; font = I['font']
            if not any(ch.isalnum() for ch in R['text']):     # ponctuation seule (« ,, » : le signe des secondes) : sa boîte, arrondie
                y0, y1 = bornes(_arr(I['y0']), _arr(I['y1'])); a, b = xb(I['x0'], I['x1'])
                _, C, gi = pose_boite(font, R['text'], R['skew'], R['track'], a, y0, b, y1 if y1 > y0 else y0 + 1)
                R.update(C0=C, box=(a, y0, b, y1)); rapport.append('    aligné %-12s %2dx%2d : %-14s boîte y %d-%d' % (fam, W, H, R['text'], y0, y1)); continue
            Yb, Hc = (force[1], force[1] - force[0]) if force else (_arr(I['Yb']), max(1, _arr(I['Hc'])))
            Yc, Yb = bornes(Yb - Hc, Yb); a, b = xb(I['x0'], I['x1'])
            if R.get('sum') in BOITE_TEXTE: a, b, Yc, Yb = BOITE_TEXTE[R['sum']]
            (_, C, gi), (ka, kd) = pose_texte(font, R['text'], R['skew'], R['track'], a, b, Yc, Yb, I['cap'], lo_y, hi_y)
            s = (Yb - Yc) / I['cap']; C = aplanir(C, gi, [Yb, Yc, Yb - I['xh'] * s], _tol(Yc, Yb))
            R.update(C0=C, box=(a, Yc, b, Yb))
            rapport.append('    aligné %-12s %2dx%2d : %-14s capitales y %d-%d (étaient %.2f-%.2f)%s%s' % (
                fam, W, H, R['text'], Yc, Yb, I['Yb'] - I['Hc'], I['Yb'], '  (ALIGNE)' if force else '', '  comprimé %.2f/%.2f' % (ka, kd) if min(ka, kd) < 0.999 else ''))
        if morceaux:                                          # texte en morceaux (places « 1st ») : par morceau, boîte commune au groupe
            n = min(len(R['segs']) for R in morceaux)
            for i in range(n):
                vals = []
                for R in morceaux:
                    seg, skew, track, box = R['segs'][i]; pk = R['pk'][i] if isinstance(R['pk'], tuple) else R['pk']
                    font = fonts[pk]; cap, xh = cap_texte(font, seg, track); mx, my, Mx, My = etendue(font, seg, skew, track)
                    sy = (box[3] - box[1]) / max(1e-6, My - my); vals.append((box[1] - my * sy, cap * sy))
                Yb = _arr(np.median([v[0] for v in vals])); Hc = max(1, _arr(np.median([v[1] for v in vals])))
                Yc, Yb = bornes(Yb - Hc, Yb)
                for R in morceaux:
                    seg, skew, track, box = R['segs'][i]; pk = R['pk'][i] if isinstance(R['pk'], tuple) else R['pk']
                    font = fonts[pk]; cap, xh = cap_texte(font, seg, track); a, b = xb(box[0], box[2])
                    (_, C, gi), (ka, kd) = pose_texte(font, seg, skew, track, a, b, Yc, Yb, cap, lo_y, hi_y)
                    s = (Yb - Yc) / cap; C = aplanir(C, gi, [Yb, Yc, Yb - xh * s], _tol(Yc, Yb))
                    R.setdefault('_C', []).extend(C)
                rapport.append('    aligné %-12s %2dx%2d : morceau %d (%s)  capitales y %d-%d  %d membres' % (fam, W, H, i, '/'.join(R['segs'][i][0] for R in morceaux), Yc, Yb, len(morceaux)))
            for R in morceaux: R['C0'] = R.pop('_C')
        for nte in notes: rapport.append('        ' + nte)


# ---------------------------------------------------------------- cache des mesures (hors dépôt)
def cache_path(): return os.environ.get('HD2D_CACHE') or os.path.join(tempfile.gettempdir(), 'hd2d_cache.pkl')


def mesure(fonts, text, fk, t, h, cache, plein=False):
    """meilleure mesure parmi les variantes de texte et de police ; mise en cache par (texte, police, empreinte, taille)"""
    textes = text if isinstance(text, list) else [text]
    polices = fk if isinstance(fk, list) else [fk]
    best = None
    for tx in textes:
        for pk in polices:
            key = (VERSION_MESURE, tx, str(pk), h, t.shape[1], t.shape[0]) + ((True,) if plein else ()) + ((ROTS,) if ROTS != (0,) else ()) + ((SKEWS,) if SKEWS != (0, -0.06, -0.12, 0.06) else ())
            R = cache[key] if key in cache else False
            if R is False or (R and '|' in tx and 'segs' not in R):       # (segs : boîtes des morceaux, ajoutées après les premières mesures)
                R = fit([fonts[k] for k in pk] if isinstance(pk, tuple) else fonts[pk], tx, t, plein)
                cache[key] = R; cache['_dirty'] = True
            if R and (not best or R['score'] > best['score']): best = dict(R, text=tx.replace('|', ''), font=str(pk) if isinstance(pk, tuple) else pk, pk=pk)
    return best


def present(els, r, want):
    """l'élément r est-il dessiné dans ce vidage ? (ATLAS : il suffit que sa planche serve)"""
    if want == ATLAS and any((e['px'], e['py'], e['dp'], e['cx'], e['cy']) == r[:5] for e in els): return True
    return any(min(e['u0'], e['u1']) == r[5] and min(e['v0'], e['v1']) == r[6] and abs(e['u1'] - e['u0']) + 1 == r[7]
               and abs(e['v1'] - e['v0']) + 1 == r[8] and (e['px'], e['py'], e['dp'], e['cx'], e['cy']) == r[:5] for e in els)


# ---------------------------------------------------------------- glyphes des petites polices ailleurs dans la mémoire vidéo
# Le jeu recopie ses planches de caractères (petite police 8 x 12, police système 8 x 8) à d'autres endroits et avec
# d'autres palettes (écran titre, chargements). Un glyphe y est reconnu à la forme exacte de ses texels opaques, comparée
# à la planche de référence ; il reçoit le même texte, la même police et la même famille.
PLANCHES = [('petite', (320, 256, 0, 992, 460), lambda k: ((k % 16) * 8, (k - 32) // 16 * 12, 8, 12), lambda ch: 'changa' if ch.isdigit() else 'marker'),
            ('systeme', (320, 256, 0, 768, 460), lambda k: ((k - 32) % 16 * 8, 80 + (k - 32) // 16 * 8, 8, 8), lambda ch: 'archivo')]


def auto_glyphes(dumps, deja):
    out = []
    for fam, page, cell, police in PLANCHES:
        ref = {}; w, h = cell(65)[2:]
        for els, vr in dumps:
            if not any((e['px'], e['py'], e['dp'], e['cx'], e['cy']) == page for e in els): continue
            for k in range(33, 127):
                if k == 92: continue
                u, v, _, _ = cell(k); t = decode(vr, page + (u, v, w, h)); m = (t != 0)
                if m.sum() < 3 or m.all(): continue
                ref.setdefault(m.tobytes(), ',' if (k == 39 and fam == 'systeme') else chr(k))
            if ref: break
        if not ref: continue
        vus = set()
        for els, vr in dumps:
            for e in els:
                u0, u1 = sorted((e['u0'], e['u1'])); v0, v1 = sorted((e['v0'], e['v1']))
                if u1 - u0 + 1 != w or v1 - v0 + 1 != h: continue
                r = (e['px'], e['py'], e['dp'], e['cx'], e['cy'], u0, v0, w, h)
                if r[:5] == page or r in vus: continue
                vus.add(r)
                t = decode(vr, r); ch = ref.get((t != 0).tobytes())
                if ch is None: continue
                hh = fnv(t)
                if (hh, w, h) in deja: continue
                deja.add((hh, w, h)); out.append((ch, police(ch), r, hh, fam))
    print(len(out), 'glyphes reconnus hors des planches de référence')
    return out


# ---------------------------------------------------------------- recettes partielles (texte incrusté dans une image)
def fond_masque(tz, fond, tol=3, texte=None):
    """texels du fond de la zone. texte = couleurs du texte (15 bits) : tout le reste est fond ; fond = ('lum', n) : canal
    le plus fort <= n ; liste de couleurs 15 bits : proches (tol par canal) ; None : couleurs du bord de la zone"""
    c = rgb(tz)
    if callable(texte): return ~texte(c) | (tz == 0)                           # prédicat sur les couleurs (r, g, b en 0..31)
    if callable(fond): return fond(c) | (tz == 0)
    if texte == 'sat': return (c.max(-1) - c.min(-1) <= tol) | (tz == 0)      # texte = les texels colorés (bouton gris)
    if texte is not None:
        T = np.array([[f & 31, (f >> 5) & 31, (f >> 10) & 31] for f in texte], float); m = np.zeros(tz.shape, bool)
        for f in T: m |= (np.abs(c - f) <= tol).all(-1)
        return ~m | (tz == 0)
    if isinstance(fond, tuple) and fond[0] == 'lum': return (c.max(-1) <= fond[1]) | (tz == 0)
    if fond is None:
        bord = np.concatenate([tz[0], tz[-1], tz[:, 0], tz[:, -1]])
        fond = sorted(set(int(v) & 0x7fff for v in bord))
    F = np.array([[f & 31, (f >> 5) & 31, (f >> 10) & 31] for f in fond], float)
    m = np.zeros(tz.shape, bool)
    for f in F: m |= (np.abs(c - f) <= tol).all(-1)
    return m | (tz == 0)


def mesure_partielle(ent, dumps, fonts, cache, seen):
    """ent : dict(text, font, r | pieces=[(r, dx, dy)], zone=(x, y, w, h), want, fam, fond | texte, tol, force). Une recette par morceau
    d'image que la zone recouvre ; empreinte = texels décodés de la partie de la zone qui tombe dans le morceau."""
    pieces = ent.get('pieces') or [(tuple(ent['r']), 0, 0)]; zx, zy, zw, zh = ent['zone']; want = ent.get('want')
    variants = {}
    for els, vr in dumps:
        if not ent.get('vram') and not all(present(els, tuple(r), None) for r, _, _ in pieces): continue   # vram : empreinte want dans la mémoire vidéo
        dec = [decode(vr, tuple(r)) for r, _, _ in pieces]
        if ent.get('si') is not None and fnv(dec[0]) != ent['si']: continue   # dans cette image seulement (photo d'un parcours)
        W = max(dx + r[7] for r, dx, _ in pieces); H = max(dy + r[8] for r, _, dy in pieces)
        canvas = np.zeros((H, W), np.uint16)
        for t, (r, dx, dy) in zip(dec, pieces): canvas[dy:dy + r[8], dx:dx + r[7]] = t
        tz = canvas[zy:zy + zh, zx:zx + zw].copy(); hz = fnv(tz)
        if want is not None and hz != want: continue
        if hz in ent.get('sauf', ()): continue                   # zone d'un autre texte à cette place (écrit par une autre entrée)
        if ent.get('gris'):                                      # bouton grisé seulement : le même bouton en couleur (SELECT violet
            c = rgb(tz)[tz != 0]                                 # du TIME OVER) était mesuré tout entier comme texte, plaque comprise
            if len(c) and (c.max(-1) - c.min(-1)).max() > 4: continue
        variants.setdefault(hz, (tz, dec))
    out = []
    nom = ent['text'] if isinstance(ent['text'], str) else '/'.join(ent['text'])
    if not variants: print('  absent  %-14s (partielle)' % nom); return out
    for hz, (tz, dec) in variants.items():
        t = tz.copy(); t[fond_masque(tz, ent.get('fond'), ent.get('tol', 3), ent.get('texte'))] = 0
        for x0, y0, x1, y1 in ent.get('vide', ()): t[y0:y1, x0:x1] = 0   # bouts des cases voisines (empreinte inchangée)
        if (t != 0).sum() < 4: print('  rejeté %-14s %08x (zone vide hors du fond)' % (nom, hz)); continue
        global ROTS, SKEWS
        ROTS = tuple(ent.get('rots', (0,))); SKEWS = tuple(ent.get('skews', (0, -0.06, -0.12, 0.06)))
        R = mesure(fonts, ent['text'], ent['font'], t, hz, cache, ent.get('plein') or ent.get('fam') in PLEIN)
        ROTS = (0,); SKEWS = (0, -0.06, -0.12, 0.06)
        if not R or R['score'] < SEUILS.get((ent.get('fam'), nom), SEUILS.get((ent.get('fam'), None), SEUIL)): print('  rejeté %-14s %08x %s' % (nom, hz, R and round(R['score'], 2))); continue
        if ent.get('force'):                                  # contour / ombre imposés (fond trop sombre pour les mesurer)
            R.update(ent['force']); R['force_'] = dict(ent['force']); R['contours'] = contain(R['C0'], zw, zh, R['orad'] + max(0, R['wg']), R['sdx'], R['sdy'])
        if ent.get('centre') is not None and R.get('box') is not None:   # encre centrée sur x = centre de la case (mots d'un menu)
            d = ent['centre'] - (R['box'][0] + R['box'][2]) / 2; b = R['box']
            R['box'] = (b[0] + d, b[1], b[2] + d, b[3]); R['C0'] = [[(x + d, y, on) for x, y, on in c] for c in R['C0']]
            R['contours'] = contain(R['C0'], zw, zh, R['orad'] + max(0, R['wg']), R['sdx'], R['sdy'])
        print('%-18s %08x  recouvrement %.2f  silhouette %.2f  penche %.2f  espace %.2f  contour %.1f  ombre (%d,%d)  graisse %+.2f  %s (partielle)' % (
            R['text'], hz, R['score'], R['ombre_score'], R['skew'], R['track'], R['orad'], R['sdx'], R['sdy'], R['wg'], ent.get('fam') or ''))
        for tp, (r, dx, dy) in zip(dec, pieces):
            ox, oy = zx - dx, zy - dy
            x0, y0, x1, y1 = max(0, ox), max(0, oy), min(r[7], ox + zw), min(r[8], oy + zh)
            if x1 <= x0 or y1 <= y0: continue
            hp = fnv(tp[y0:y1, x0:x1])
            if (hp, zw, zh, r[7], r[8]) in seen: continue      # (taille de l'élément porteur comprise : GHOST UPDATE 56 x 44 et 56 x 40)
            seen.add((hp, zw, zh, r[7], r[8]))
            out.append(dict(R, text=R['text'], font=R['font'], w=zw, h=zh, sum=hp, fam=ent.get('fam'), cx=r[3], cy=r[4], calque=False, ew=r[7], eh=r[8], ox=ox, oy=oy))
    return out

# ---------------------------------------------------------------- formes dessinées : boutons du Remix (Croix, START)
# Le mod `touches` du Remix (branche remix, remix/touches.py) redessine des cases de la petite police 8 x 12 au moment
# du patch, depuis le disque du joueur : sur l'écran titre (police de MODE_SEL, page 512,0) et dans la démo (police de
# course, page 320,256), « { | } ~ DEL » deviennent un bouton START de 40 x 12 ; dans la démo, « @ ^ ` » une Croix de
# 24 x 12 (bouton de 12 x 12 centré) ; sur l'écran titre, la case 16 x 16 de la Croix des menus (page 704,256) un bouton
# rond. Ces cases ne sont pas des lettres : elles sont redessinées ici en formes nettes (cercles et capsules en courbes,
# lettres START d'une police libre), une recette par case et par calque (bord sombre, corps en dégradé, symbole), les
# contours de la forme entière décalés de la place de la case. Seules les cases du Remix sont reconnues (couverture
# opaque du bouton : les glyphes d'origine à ces places sont des traits fins).
def _arc(cx, cy, r, a0, a1, n):
    """points (x, y, sur la courbe) d'un arc de cercle de a0 à a1 (degrés, y vers le bas), sans le point de départ"""
    out = []; da = (a1 - a0) / n; k = 1 / math.cos(math.radians(da / 2))
    for i in range(n):
        am = math.radians(a0 + da * (i + 0.5)); ae = math.radians(a0 + da * (i + 1))
        out += [(cx + r * k * math.cos(am), cy + r * k * math.sin(am), 0), (cx + r * math.cos(ae), cy + r * math.sin(ae), 1)]
    return out


def _cercle(cx, cy, r): return [(cx + r, cy, 1)] + _arc(cx, cy, r, 0, 360, 8)[:-1]


def _capsule(x0, x1, cy, r):
    return [(x0, cy - r, 1), (x1, cy - r, 1)] + _arc(x1, cy, r, -90, 90, 4) + [(x0, cy + r, 1)] + _arc(x0, cy, r, 90, 270, 4)[:-1]


def _croix(cx, cy, a, w):
    """deux traits en diagonale (demi-longueur a, demi-largeur w), même sens de parcours : réunis par la règle non nulle"""
    out = []
    for sx in (1, -1):
        ux, uy = sx * a / math.sqrt(2), a / math.sqrt(2); nx, ny = -uy * w / a, ux * w / a
        out.append([(cx - ux + nx, cy - uy + ny, 1), (cx + ux + nx, cy + uy + ny, 1), (cx + ux - nx, cy + uy - ny, 1), (cx - ux - nx, cy - uy - ny, 1)])
    return out


def _degrade(h, y0, y1, c0, c1):
    """couleur de chaque ligne (5 bits par canal) : c0 en haut (y0) vers c1 en bas (y1)"""
    out = []
    for j in range(h):
        t = min(1, max(0, (j + 0.5 - y0) / max(1e-6, y1 - y0)))
        out.append(tuple(int(round(a + (b - a) * t)) for a, b in zip(c0, c1)))
    return out


def _calques(nom, cases, W, H, calques):
    """une recette par case (empreinte, x de la case dans la forme) et par calque (contours, couleurs des lignes)"""
    out = []
    for hh, x0 in cases:
        for k, (C, rows) in enumerate(calques):
            cs = [[(x - x0, y, on) for x, y, on in c] for c in C]
            out.append(dict(text=nom, font='forme', w=W, h=H, sum=hh, fam=None, contours=cs, rows=rows, shadow=(0, 0, 0), stp_f=False,
                            stp_s=False, sdx=0, sdy=0, orad=0, wg=0, calque=k > 0))
    return out


BORD = (2, 2, 3)                                    # bord sombre des boutons (comme le Remix)
def _bouton_start(fonts, H=12):
    """pastille START 40 x H : bord, corps gris clair en haut, lettres blanches (Archivo Black, OFL)"""
    cy = H / 2; r = H / 2 - 0.1
    _, L = place(fonts['archivo'], 'START', 0, 0.06, (9.2, cy - 2.9, 30.8, cy + 2.9))
    return [([_capsule(1 + r, 39 - r, cy, r)], [BORD] * H),
            ([_capsule(1 + r, 39 - r, cy, r - 1)], _degrade(H, 1.5, H - 1.5, (12, 12, 13), (5, 5, 6))),
            (L, [(31, 31, 31)] * H)]


def _bouton_croix(cx, cy, R, a, w, H):
    """rond bleu (bord sombre, dégradé clair en haut) et croix blanche"""
    return [([_cercle(cx, cy, R)], [BORD] * H),
            ([_cercle(cx, cy, R - 0.9)], _degrade(H, cy - R, cy + R, (12, 20, 31), (3, 8, 22))),
            (_croix(cx, cy, a, w), [(31, 31, 31)] * H)]


def _grand_start(fonts, t):
    """grand bouton START du Remix (mod touches v91 : PRESS START de la Compétition, 64 x 16 au milieu de la case 80 x 16) :
    bord sombre, corps gris en dégradé, lettres blanches ; couleurs lues dans les texels de la case"""
    c = rgb(t); op = t != 0; H = 16; cy = 8; r = 7.9
    clair = [tuple(int(v) for v in np.median(c[j][op[j] & (c[j].max(-1) >= 26)], 0)) if (op[j] & (c[j].max(-1) >= 26)).any() else (30, 30, 30) for j in range(H)]
    corps = [tuple(int(v) for v in np.median(c[j][op[j] & (c[j].max(-1) < 26) & (c[j].max(-1) > 3)], 0)) if (op[j] & (c[j].max(-1) < 26) & (c[j].max(-1) > 3)).any() else (6, 6, 6) for j in range(H)]
    _, L = place(fonts['archivo'], 'START', 0, 0.06, (16.2, 3.2, 63.8, 12.8))
    return [([_capsule(8 + r, 72 - r, cy, r)], [BORD] * H), ([_capsule(8 + r, 72 - r, cy, r - 1)], fill_rows(corps, H)), (L, fill_rows(clair, H))]


def _fleche(t):
    """flèche des places gagnées (16 x 16 : pointe en haut, tige ; dégradé rose clair -> rouge, bord sombre) : contour
    dessiné, couleurs des lignes lues dans les texels"""
    c = rgb(t); H = t.shape[0]
    rows = [row_color(c[j], (t[j] != 0) & (c[j].max(-1) > 6)) for j in range(H)]
    P = [(8.5, 1.3, 1), (14.6, 10.2, 1), (11.9, 10.2, 1), (11.9, 15.0, 1), (5.1, 15.0, 1), (5.1, 10.2, 1), (2.4, 10.2, 1)]
    return dict(text='flèche', font='forme', w=16, h=16, sum=fnv(t), fam=None, contours=[P], rows=fill_rows(rows, H), shadow=(1, 1, 1),
                stp_f=False, stp_s=False, sdx=0, sdy=0, orad=1.0, wg=0, calque=False)


def _fleche_menu(t, gauche):
    """flèche bleue 16 x 16 du menu de fin (à gauche et à droite du bouton choisi) : triangle à bord noir, dégradé du
    blanc (pointe) au bleu (base) en bandes verticales : un calque par bande, couleur lue dans les texels de la colonne.
    gauche : pointe à gauche (flèche à droite du bouton) ; sinon dessinée en miroir"""
    c = rgb(t); op = t != 0; H = 16
    X = (lambda x: x) if gauche else (lambda x: 16 - x)
    def tri(x0, yt, yb): return [(X(x0), 8.5, 1), (X(15.0), yt, 1), (X(15.0), yb, 1)]
    def bords(x, i):                                    # haut et bas du triangle intérieur en x
        k = (x - 1.7) / (15.0 - 1.7); return 8.5 - k * (8.5 - 1.9), 8.5 + k * (15.1 - 8.5)
    calques = [([tri(0.0, 0.9, 16.1)], [BORD] * H)]
    cols = []
    for x in range(1, 15):
        xx = x if gauche else 15 - x
        m = op[:, xx] & (c[:, xx].max(-1) > 6)
        cols.append(tuple(int(v) for v in np.median(c[m, xx], 0)) if m.any() else None)
    bandes = []                                          # colonnes voisines de même couleur
    for x, col in enumerate(cols, 1):
        if col is None: continue
        if bandes and bandes[-1][2] == col and bandes[-1][1] == x: bandes[-1][1] = x + 1
        else: bandes.append([x, x + 1, col])
    if bandes: bandes[0][0] = 1.7; bandes[-1][1] = 15.0
    for xa, xb, col in bandes:
        ta, ba = bords(max(xa, 1.7), 0); tb, bb = bords(xb, 0)
        P = [(X(max(xa, 1.7)), ta, 1), (X(xb), tb, 1), (X(xb), bb, 1), (X(max(xa, 1.7)), ba, 1)]
        calques.append(([P], [col] * H))
    return calques



# Planches du classement (cases 48 x 12 de la page 384,256 : sous l'inscription « T-2 » des tableaux de la Compétition) : trois planches
# vues de dessus (twin symétrique, directionnelle, alpine à talon carré), remplissage uni et liseré un peu plus sombre
# (texels à demi couverts du jeu). Contour redessiné à la main : profil du haut par quelques points (spatule, largeur
# maximale, taille de guêpe), lissé en Catmull-Rom et reflété en bas ; couleurs lues dans les texels de la case.
def _cr(p0, p1, p2, p3, n, a=0.5):
    """Catmull-Rom centripète de p1 à p2 (n points, p1 exclu)"""
    def tj(ti, pi, pj): return ti + max(1e-6, math.dist(pi, pj)) ** a
    t0 = 0; t1 = tj(t0, p0, p1); t2 = tj(t1, p1, p2); t3 = tj(t2, p2, p3); out = []
    def L(pa, pb, ta, tb, t): return tuple(((tb - t) * u + (t - ta) * v) / (tb - ta) for u, v in zip(pa, pb))
    for k in range(1, n + 1):
        t = t1 + (t2 - t1) * k / n
        A1, A2, A3 = L(p0, p1, t0, t1, t), L(p1, p2, t1, t2, t), L(p2, p3, t2, t3, t)
        out.append(L(L(A1, A2, t0, t2, t), L(A2, A3, t1, t3, t), t1, t2, t))
    return out


def _courbe(P, n=6):
    """contour fermé lisse par les points P (x, y, coin) : Catmull-Rom, cassé aux coins"""
    out = []
    for i in range(len(P)):
        a, b = P[i], P[(i + 1) % len(P)]
        p0 = a if a[2] else P[i - 1]; p3 = b if b[2] else P[(i + 2) % len(P)]
        out += [(round(x, 3), round(y, 3), 1) for x, y in _cr(p0[:2], a[:2], b[:2], p3[:2], n)]
    return out


SILHOUETTES = {   # v de la case : profil du haut, de la spatule gauche à droite (x, y, coin), bord du remplissage
    124: ('planche twin', [(0.15, 6, 0), (0.6, 4.1, 0), (1.5, 2.6, 0), (3.3, 1.3, 0), (6.4, 0.3, 0), (10, 0, 0), (13.6, 0.3, 0), (17, 1.0, 0),
                           (20.5, 1.8, 0), (24, 2.3, 0), (27.5, 1.8, 0), (31, 1.0, 0), (34.4, 0.3, 0), (38, 0, 0), (41.6, 0.3, 0), (44.7, 1.3, 0),
                           (46.5, 2.6, 0), (47.4, 4.1, 0), (47.85, 6, 0)]),
    136: ('planche directionnelle', [(0.2, 6, 0), (0.7, 4.0, 0), (1.9, 2.6, 0), (4.0, 1.4, 0), (6.8, 0.4, 0), (9.8, 0, 0), (12.6, 0.3, 0), (16, 0.95, 0),
                                     (19.5, 1.75, 0), (24, 2.3, 0), (28.5, 1.85, 0), (31.8, 1.15, 0), (35.5, 0.45, 0), (39.5, 0, 0), (42.6, 0.2, 0),
                                     (45.2, 0.95, 0), (46.9, 2.2, 0), (47.7, 3.7, 0), (47.95, 6, 0)]),
    148: ('planche alpine', [(0.55, 6, 0), (0.9, 4.0, 0), (1.6, 2.3, 0), (2.9, 1.2, 0), (4.6, 0.3, 0), (6.6, 0, 0), (9.6, 0.35, 0), (13.2, 1.0, 0),
                             (16.8, 1.75, 0), (20.5, 2.3, 0), (27.5, 2.3, 0), (31.5, 1.75, 0), (35.5, 1.05, 0), (39.5, 0.4, 0), (43.5, 0, 1), (48, 0, 1)]),
}


def _planche(t, v):
    """recette d'une planche : contour (profil et son miroir), remplissage = couleur la plus fréquente de la case,
    liseré (contour de 0,6 texel) = l'autre couleur"""
    nom, haut = SILHOUETTES[v]; H = t.shape[0]
    bas = [(x, H - y, c) for x, y, c in reversed(haut) if y < H / 2 - 1e-6]
    vals, cnt = np.unique(t[t != 0], return_counts=True)
    plein = int(vals[np.argmax(cnt)]); autre = [int(c) for c in vals if c != plein]
    col = lambda c: (c & 31, (c >> 5) & 31, (c >> 10) & 31)
    return dict(text=nom, font='forme', w=t.shape[1], h=H, sum=fnv(t), fam=None, contours=[_courbe(haut + bas)], rows=[col(plein)] * H,
                shadow=col(autre[0] if autre else plein), stp_f=False, stp_s=False, sdx=0, sdy=0, orad=0.6, wg=0, calque=False)


def _iso(m):
    """contours fermés de la ligne de niveau 0,5 d'un masque (carrés marchants entre les centres des texels) : les marches
    d'escalier du pixel deviennent des diagonales, rien d'autre n'est arrondi. Sens de parcours : intérieur à gauche (trous
    en sens inverse, règle non nulle)"""
    H, W = m.shape; g = np.zeros((H + 2, W + 2), bool); g[1:-1, 1:-1] = m
    segs = {}
    def mil(a, b): return ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
    for y in range(H + 1):
        for x in range(W + 1):
            c = [(x - 0.5, y - 0.5), (x + 0.5, y - 0.5), (x + 0.5, y + 0.5), (x - 0.5, y + 0.5)]   # coins : centres des texels
            v = [g[y, x], g[y, x + 1], g[y + 1, x + 1], g[y + 1, x]]
            k = sum(b << i for i, b in enumerate(v))
            if k in (0, 15): continue
            e = [mil(c[0], c[1]), mil(c[1], c[2]), mil(c[2], c[3]), mil(c[3], c[0])]   # haut, droite, bas, gauche
            # arêtes : (entrée, sortie) avec l'intérieur à gauche du sens de parcours (y vers le bas)
            T = {1: [(0, 3)], 2: [(1, 0)], 3: [(1, 3)], 4: [(2, 1)], 5: [(0, 1), (2, 3)], 6: [(2, 0)], 7: [(2, 3)], 8: [(3, 2)],
                 9: [(0, 2)], 10: [(1, 2), (3, 0)], 11: [(1, 2)], 12: [(3, 1)], 13: [(0, 1)], 14: [(3, 0)]}[k]
            for a, b in T: segs[e[a]] = e[b]
    out = []
    while segs:
        p0, q = segs.popitem(); P = [p0]
        while q != p0 and q in segs: P.append(q); q = segs.pop(q)
        Q = [P[i] for i in range(len(P)) if (P[i - 1][0] - P[i][0]) * (P[(i + 1) % len(P)][1] - P[i][1]) != (P[i - 1][1] - P[i][1]) * (P[(i + 1) % len(P)][0] - P[i][0])]
        if len(Q) >= 3: out.append([(x, y, 1) for x, y in Q])
    return out


def _bulle_hub(t):
    """bulle blanche dentelée du hub (titre de la musique) : silhouette noire (tous les texels opaques), puis l'intérieur
    blanc (texels clairs), tracés le long des texels du jeu ; couleurs des lignes : médianes des texels du jeu"""
    c = rgb(t); op = t != 0; blanc = op & (c.min(-1) >= 20); noir = op & ~blanc; H = t.shape[0]
    def lignes(m, defaut):
        out = []
        for j in range(H):
            cc = c[j][m[j]]
            out.append(tuple(int(round(v)) for v in np.median(cc, 0)) if len(cc) else defaut)   # (médiane : le gris d'anticrénelage ne voile pas les lignes du bord)
        return out
    return [(_iso(op), lignes(noir, (1, 1, 1))), (_iso(blanc), lignes(blanc, (31, 31, 31)))]


def formes(dumps, fonts):
    out = []; vus = set()
    for els, vr in dumps:                                           # grand START du Remix, flèche des places, planches
        for e in els:
            if e['kind'] > 1 or e['dp'] != 0: continue
            u0, u1 = sorted((e['u0'], e['u1'])); v0, v1 = sorted((e['v0'], e['v1'])); w, h = u1 - u0 + 1, v1 - v0 + 1
            r = (e['px'], e['py'], e['dp'], e['cx'], e['cy'], u0, v0, w, h)
            if (w, h, e['cx'], e['cy']) == (80, 16, 864, 465):
                t = decode(vr, r)
                cc = rgb(t)[t != 0]                                     # (le PRESS START rose d'origine est aussi dense : gris seulement)
                if (t != 0).mean() >= 0.6 and (cc.max(-1) - cc.min(-1)).mean() < 2 and (fnv(t), 80, 16) not in vus:
                    vus.add((fnv(t), 80, 16)); out += _calques('START (Remix, grand)', [(fnv(t), 0)], 80, 16, _grand_start(fonts, t)); print('START grand (Remix) %08x' % fnv(t))
            elif (w, h, e['px'], e['py']) == (16, 16, 448, 256) and (e['cx'], e['cy'], u0, v0) in ((992, 462, 192, 80), (976, 462, 240, 64)):
                t = decode(vr, r)
                if (fnv(t), 16, 16) not in vus:
                    vus.add((fnv(t), 16, 16)); out += _calques('flèche du menu de fin', [(fnv(t), 0)], 16, 16, _fleche_menu(t, u0 == 192)); print('flèche du menu    %08x' % fnv(t))
            elif (w, h, e['px'], e['py'], e['cx'], e['cy'], u0) == (48, 12, 384, 256, 992, 465, 192) and v0 in SILHOUETTES:
                t = decode(vr, r)
                if (t != 0).mean() >= 0.8 and len(np.unique(t[t != 0])) <= 3 and (fnv(t), 48, 12) not in vus:
                    vus.add((fnv(t), 48, 12)); out.append(_planche(t, v0)); print('%-17s %08x' % (SILHOUETTES[v0][0], fnv(t)))
            elif (w, h, e['px'], e['py'], e['cx'], e['cy'], u0, v0) == (144, 48, 448, 256, 768, 455, 0, 144):   # bulle du hub
                t = decode(vr, r)
                if (fnv(t), 144, 48) not in vus and (t != 0).mean() >= 0.6:
                    vus.add((fnv(t), 144, 48)); out += _calques('bulle du hub', [(fnv(t), 0)], 144, 48, _bulle_hub(t)); print('bulle du hub      %08x' % fnv(t))
            elif (w, h, e['cx'], e['cy'], u0, v0) == (16, 16, 832, 461, 200, 120):
                t = decode(vr, r)
                if (fnv(t), 16, 16) not in vus: vus.add((fnv(t), 16, 16)); out.append(_fleche(t)); print('flèche            %08x' % fnv(t))
    titre = (512, 0, 0, 992, 460, 108); course = (320, 256, 0, 992, 460, 60)
    for els, vr in dumps:
        for px, py, dp, cx, cy, v in (titre, course):
            dessin = set((min(e['u0'], e['u1']), min(e['v0'], e['v1'])) for e in els if (e['px'], e['py'], e['dp'], e['cx'], e['cy']) == (px, py, dp, cx, cy))
            if (88, v) not in dessin: continue                          # la ligne « Press ... » est dessinée dans ce vidage
            cel = [decode(vr, (px, py, dp, cx, cy, 88 + 8 * k, v, 8, 12)) for k in range(5)]
            if (np.hstack(cel) != 0).mean() >= 0.8:                      # START du Remix (les glyphes { | } ~ : 30 %)
                cs = [(fnv(t), 8 * k) for k, t in enumerate(cel) if (fnv(t), 8, 12) not in vus]
                vus.update((h, 8, 12) for h, _ in cs)
                if cs: out += _calques('START (Remix)', cs, 8, 12, _bouton_start(fonts)); print('START (Remix)     %d cases' % len(cs))
            if (px, py) == (320, 256):
                cel = [decode(vr, (px, py, dp, cx, cy, u, vv, 8, 12)) for u, vv in ((0, 24), (112, 36), (0, 48))]
                if (cel[1] != 0).mean() >= 0.8:                            # Croix de la démo du Remix (le ^ d'origine : 27 %)
                    cs = [(fnv(t), 8 * k) for k, t in enumerate(cel) if (fnv(t), 8, 12) not in vus]
                    vus.update((h, 8, 12) for h, _ in cs)
                    if cs: out += _calques('Croix (Remix)', cs, 8, 12, _bouton_croix(12, 6, 6, 2.5, 0.85, 12)); print('Croix (Remix)     %d cases' % len(cs))
        if not present(els, (704, 256, 0, 864, 459, 240, 16, 16, 16), None): continue
        t = decode(vr, (704, 256, 0, 864, 459, 240, 16, 16, 16)); c = rgb(t)
        bleu = ((c[..., 2] - c[..., 0] >= 8) & (t != 0)).sum()               # symbole bleu du Remix (la Croix d'origine : cyan pâle)
        if (t != 0).mean() >= 0.66 and bleu >= 12 and (fnv(t), 16, 16) not in vus:
            vus.add((fnv(t), 16, 16)); out += _calques('Croix (Remix, menus)', [(fnv(t), 0)], 16, 16, _bouton_croix(7.5, 7.5, 7.45, 3.3, 1.05, 16))
            print('Croix 16 (Remix)  %08x' % fnv(t))
    return out


# ---------------------------------------------------------------- plaques métallisées des boutons du menu de fin
# RETRY / EXIT / SELECT / GHOST UPDATE : la plaque grise du jeu est tramée (reflet du haut en points alternés) et faisait
# sale agrandie. Recette entière (empreinte de tout l'élément, prioritaire sur les recettes du texte seul) : bord sombre
# (couleur des colonnes du bord, ligne par ligne), corps en dégradé lisse (moyenne des texels gris de chaque ligne, loin
# des lettres : le tramage du jeu devient sa teinte moyenne), puis les lettres déjà ajustées (recettes partielles de la
# famille boutons, décalées à leur place). Mêmes couleurs que le jeu, rien d'inventé.
def plaques(recs, dumps):
    from scipy import ndimage as nd
    part = [R for R in recs if (R.get('fam') or '').startswith('boutons') and (R.get('ew', R['w']), R.get('eh', R['h'])) != (R['w'], R['h']) or R.get('ox') or R.get('oy')]
    part = [R for R in part if (R.get('fam') or '').startswith('boutons')]
    ents = [e for e in CATALOGUE if isinstance(e, dict) and (e.get('fam') or '').startswith('boutons') and 'r' in e]
    out = []; vus = set()
    for els, vr in dumps:
        for e in ents:
            r = tuple(e['r'])
            if not e.get('vram') and not present(els, r, None): continue
            t = decode(vr, r); W, H = r[7], r[8]; h = fnv(t)
            if (h, W, H) in vus: continue
            txt = [R for R in part if R['ew'] == W and R['eh'] == H and R['cx'] == r[3] and R['cy'] == r[4]
                   and R['sum'] == fnv(t[max(0, R['oy']):R['oy'] + R['h'], max(0, R['ox']):R['ox'] + R['w']])]
            if not txt: continue
            vus.add((h, W, H))
            Hp = 40 if H > 24 else H                            # GHOST UPDATE : plaque de 40 lignes (56 x 44 : 4 lignes de plus, unies)
            c = rgb(t).astype(float); sat = c.max(-1) - c.min(-1)
            lettres = np.zeros(t.shape, bool)
            for R in txt:
                z = np.zeros(t.shape, bool); z[R['oy']:R['oy'] + R['h'], R['ox']:R['ox'] + R['w']] = True
                lettres |= z & (sat > 5 if not R['fam'].endswith('gris') else True)
            if any(R['fam'].endswith('gris') for R in txt):     # bouton grisé : les lettres = ce qui s'écarte du dégradé de la ligne
                for R in txt:
                    for j in range(R['oy'], R['oy'] + R['h']):
                        ref = np.concatenate([c[j, 1:R['ox'] + 1], c[j, R['ox'] + R['w']:W - 1]]) if R['ox'] > 0 else c[j, 1:2]
                        m = np.median(ref, 0) if len(ref) else c[j, 1]
                        lettres[j, R['ox']:R['ox'] + R['w']] = np.abs(c[j, R['ox']:R['ox'] + R['w']] - m).max(-1) > 2
            loin = ~nd.binary_dilation(lettres, iterations=1)
            bord = [tuple(int(v) for v in c[j, 0]) for j in range(Hp)]
            bord[0] = tuple(int(round(v)) for v in np.median(c[0, :W], 0)); bord[Hp - 1] = tuple(int(round(v)) for v in np.median(c[Hp - 1, :W], 0))
            corps = []
            for j in range(Hp):
                m = loin[j].copy(); m[:2] = False; m[W - 2:] = False; m &= (t[j] != 0)
                corps.append(tuple(int(round(v)) for v in c[j][m].mean(0)) if m.sum() >= 6 else None)
            corps[0] = bord[0]; corps[Hp - 1] = bord[Hp - 1]
            calques = [([[(0, 0, 1), (W, 0, 1), (W, Hp, 1), (0, Hp, 1)]], bord + [bord[-1]] * (H - Hp)),
                       ([[(1, 1, 1), (W - 1, 1, 1), (W - 1, Hp - 1, 1), (1, Hp - 1, 1)]], fill_rows(corps, Hp) + [bord[-1]] * (H - Hp))]
            if H > Hp:
                bas = [tuple(int(round(v)) for v in np.median(c[j], 0)) for j in range(Hp, H)]
                calques.append(([[(0, Hp, 1), (W, Hp, 1), (W, H, 1), (0, H, 1)]], [bas[0]] * Hp + bas))
            for k, (C, rows) in enumerate(calques):
                out.append(dict(text='plaque ' + txt[0]['text'], font='forme', w=W, h=H, sum=h, fam=None, contours=C, rows=rows, shadow=(0, 0, 0),
                                stp_f=False, stp_s=False, sdx=0, sdy=0, orad=0, wg=0, calque=k > 0))
            for R in txt:                                        # lettres : recette du texte, décalée dans la plaque
                rows = [R['rows'][0]] * R['oy'] + list(R['rows']) + [R['rows'][-1]] * (H - R['oy'] - R['h'])
                cs = [[(x + R['ox'], y + R['oy'], on) for x, y, on in C] for C in R['contours']]
                out.append(dict(R, w=W, h=H, sum=h, contours=cs, rows=rows[:H], calque=True, ew=W, eh=H, ox=0, oy=0, fam=None, font='forme', text='plaque ' + R['text']))
            print('plaque %-12s %08x %dx%d  %s' % ('/'.join(R['text'] for R in txt), h, W, H, ' '.join(R['fam'] for R in txt)))
    return out

def charge_polices(): return {k: Font(v if os.path.isabs(v) else os.path.join(POL, v)) for k, v in FONTS.items()}


def main():
    import glob
    fonts = charge_polices()
    dumps = [load_dump(f) for d in sys.argv[1:] for f in sorted(glob.glob(os.path.join(d, '*.bin')))]
    print(len(dumps), 'vidages')
    cache = {}
    if os.path.exists(cache_path()):
        try: cache = pickle.load(open(cache_path(), 'rb'))
        except Exception: cache = {}
    cache['_dirty'] = False
    recs = []; seen = set(); rapport = []
    deja = set((e[3], e[2][7], e[2][8]) for e in CATALOGUE if isinstance(e, tuple) and e[3] not in (None, ATLAS))
    catalogue = CATALOGUE + auto_glyphes(dumps, deja)
    sauf = [f for f in os.environ.get('HD2D_SAUF', '').split(',') if f]       # familles laissées de côté (commits par étapes)
    seulement = [f for f in os.environ.get('HD2D_SEULEMENT', '').split(',') if f]
    def garde(fam):
        fam = fam or ''
        if seulement and not any(fam == f or fam.startswith(f + '/') for f in seulement): return False
        return not any(fam == f or fam.startswith(f + '/') for f in sauf)
    for ent in catalogue:
        if not garde(ent.get('fam') if isinstance(ent, dict) else (ent[4] if len(ent) > 4 else None)): continue
        if isinstance(ent, dict):
            if ent.get('fam') in POLICES: ent = dict(ent, font=POLICES[ent['fam']])
            recs += mesure_partielle(ent, dumps, fonts, cache, seen); continue
        text, fk, r, want = ent[:4]; fam = ent[4] if len(ent) > 4 else None
        if fam in POLICES and not isinstance(fk, tuple): fk = POLICES[fam]
        r = tuple(r); found = {}
        global SKEWS
        if fam in PENTES: SKEWS = PENTES[fam]
        for els, vr in dumps:
            if not (want not in (None, ATLAS) or present(els, r, want)): continue   # empreinte attendue : la mémoire vidéo suffit
            t = decode(vr, r); h = fnv(t)
            if want is not None and want != ATLAS and h != want: continue
            if not (t != 0).any(): continue
            if h not in found: found[h] = t
        nom = text if isinstance(text, str) else '/'.join(text)
        for h, t in found.items():
            if (h, r[7], r[8]) in seen: continue
            R = mesure(fonts, text, fk, t, h, cache, fam in PLEIN)
            if not R or R['score'] < SEUILS.get((fam, nom), 0.35 if fam == 'rank/place16' else 0.24 if fam == 'graffiti' else 0.30 if fam == 'wearlogo' else SEUIL):   # places au pinceau : 0,38 à 0,41
                print('  rejeté %-14s %08x %s' % (nom, h, R and round(R['score'], 2))); continue
            seen.add((h, r[7], r[8]))
            for L in R.get('layers', [R]): L.update(text=R['text'], font=R['font'], w=r[7], h=r[8], sum=h, fam=fam, cx=r[3], cy=r[4], calque='layers' in R)
            print('%-18s %08x  recouvrement %.2f  silhouette %.2f  penche %.2f  espace %.2f  contour %.1f  ombre (%d,%d)  graisse %+.2f  %s' % (
                R['text'], h, R['score'], R['ombre_score'], R['skew'], R['track'], R['orad'], R['sdx'], R['sdy'], R['wg'], fam or ''))
            recs += R.get('layers', [R])
        SKEWS = (0, -0.06, -0.12, 0.06)
        if not found: print('  absent  %-14s' % nom)
        if cache.get('_dirty') and len(cache) % 25 == 0: pickle.dump(cache, open(cache_path(), 'wb')); cache['_dirty'] = False
    if cache.get('_dirty'): pickle.dump(cache, open(cache_path(), 'wb'))
    harmonise(recs, fonts, rapport)
    t_droit(recs, fonts)                                      # « t » de « Pts » (HUD) : hauteur et ligne de base du P
    recs += formes(dumps, fonts)
    recs += plaques(recs, dumps)
    # une case dessinée par le Remix (bouton START, Croix) n'est pas un glyphe : sur un disque Remix, la planche de
    # référence de la petite police a ces cases redessinées, et auto_glyphes prenait le bout gauche du START pour « { »
    # (même empreinte, recette trouvée avant celles du bouton : un « ( » fin dessiné à sa place)
    fk = set((R['sum'], R['w'], R['h']) for R in recs if R.get('font') == 'forme')
    recs = [R for R in recs if R.get('font') == 'forme' or (R['sum'], R['w'], R['h']) not in fk]
    print(NL + 'Familles (paramètres unifiés) :'); print(NL.join(rapport))
    sortie = os.path.join(ICI, '..', 'src', 'hd2d_recettes.c')
    anciens = []
    if os.environ.get('HD2D_FUSION') and os.path.exists(sortie):
        remplace = [f for f in os.environ.get('HD2D_REMPLACE', '').split(',') if f]
        anciens = lire_c(sortie, set((R['sum'], R['w'], R['h']) for R in recs), remplace)
    write_c(recs, sortie, anciens)


# ---------------------------------------------------------------- fusion avec les recettes déjà écrites
# HD2D_FUSION=1 : les recettes du fichier existant que ces vidages ne refont pas sont gardées telles quelles (écrans non
# revus : on n'a pas à refaire tous les vidages pour corriger quelques familles). HD2D_REMPLACE=fam1,fam2 : les anciennes
# recettes de ces familles sont retirées même si ces vidages ne les refont pas (famille refaite en entier).
def lire_c(path, nouveaux, remplace):
    import re
    src = open(path, encoding='utf-8').read()
    arr = {(m.group(1), int(m.group(2))): m.group(3) for m in re.finditer(r'static const (?:unsigned )?short ([pnr])(\d+)\[\] = \{ (.*?) \};', src)}
    out = []; retire = set(int(v, 16) for v in os.environ.get('HD2D_RETIRE', '').split(',') if v)
    for m in re.finditer(r'    \{ 0x([0-9a-f]{8})u, (-?\d+), (-?\d+), p(\d+), n\d+, (\d+), r\d+, (.*?) \},   /\* (.*) \*/', src):
        sm, w, h, i = int(m.group(1), 16), int(m.group(2)), int(m.group(3)), int(m.group(4))
        com = m.group(7); fm = re.search(r' \(([^()]*)\)$', com); fam = fm.group(1) if fm else ''
        if (sm, w, h) in nouveaux: continue
        if sm in retire: continue                       # HD2D_RETIRE=empreinte,... : recettes fausses à enlever
        if fam and any(fam == f or fam.startswith(f + '/') for f in remplace): continue
        out.append(dict(sum=sm, w=w, h=h, ncont=int(m.group(5)), reste=m.group(6), com=com, p=arr[('p', i)], n=arr[('n', i)], r=arr[('r', i)]))
    cols = re.findall(r'    \{ 0x([0-9a-f]{8})u, (.*?) \},   /\* (.*) \*/', src.split('hd2d_colonnes[] = {')[1]) if 'hd2d_colonnes[] = {' in src else []
    print(len(out), 'anciennes recettes gardées (fusion)')
    # glyphes à chasse fixe : sans eux, une fusion d'une seule famille (HD2D_SEULEMENT=boutons) vidait la liste et la petite
    # police n'était plus recomposée (« C o n t i n u e » du menu de pause)
    ch = [int(v, 16) for v in re.findall(r'0x([0-9a-f]{8})u', src.split('hd2d_chasse[] = {')[1].split('};')[0])] if 'hd2d_chasse[] = {' in src else []
    ch8 = [int(v, 16) for v in re.findall(r'0x([0-9a-f]{8})u', src.split('hd2d_chasse8[] = {')[1].split('};')[0])] if 'hd2d_chasse8[] = {' in src else []
    return dict(recs=out, cols=cols, chasse=ch, chasse8=ch8)


def write_c(recs, path, anciens=None):
    L = ['/* Généré par port/tools/hd2d.py : textes du jeu redessinés en vectoriel (contours de polices libres, port/polices).',
         ' * Empreintes, couleurs et positions mesurées sur le disque du joueur ; aucune image du jeu. */',
         '#include "hd2d.h"', '']
    for i, R in enumerate(recs):
        pts = []; cnt = []
        for c in R['contours']:
            cnt.append(len(c))
            for x, y, on in c: pts += [int(round(x * 32)) * 2 + (1 if on else 0), int(round(y * 32))]
        L.append('static const short p%d[] = { %s };' % (i, ', '.join(map(str, pts))))
        L.append('static const unsigned short n%d[] = { %s };' % (i, ', '.join(map(str, cnt))))
        L.append('static const unsigned short r%d[] = { %s };' % (i, ', '.join('0x%04x' % c15(c, R['stp_f']) for c in R['rows'])))
    old = (anciens or {}).get('recs', [])
    for k, A in enumerate(old):
        i = len(recs) + k
        L.append('static const short p%d[] = { %s };' % (i, A['p'])); L.append('static const unsigned short n%d[] = { %s };' % (i, A['n']))
        L.append('static const unsigned short r%d[] = { %s };' % (i, A['r']))
    L.append('')
    L.append('const Hd2dRecette hd2d_recettes[] = {')
    for i, R in enumerate(recs):
        L.append('    { 0x%08xu, %d, %d, p%d, n%d, %d, r%d, 0x%04x, %d, %d, %d, %d, %d, %d, %d, %d },   /* %s%s */' % (
            R['sum'], R['w'], R['h'], i, i, len(R['contours']), i, c15(R['shadow'], R['stp_s']), R['sdx'], R['sdy'],
            int(round(R['orad'] * 16)), int(round(R['wg'] * 16)), R.get('ew', R['w']), R.get('eh', R['h']), R.get('ox', 0), R.get('oy', 0),
            R['text'], ' (%s)' % R['fam'] if R.get('fam') else ''))
    for k, A in enumerate(old):
        i = len(recs) + k
        L.append('    { 0x%08xu, %d, %d, p%d, n%d, %d, r%d, %s },   /* %s */' % (A['sum'], A['w'], A['h'], i, i, A['ncont'], i, A['reste'], A['com']))
    L.append('};')
    L.append('const int hd2d_nrecettes = %d;' % (len(recs) + len(old)))
    cols = []                                                 # colonnes du HUD : recettes ancres (étiquettes) et décalage des cases de leur ligne
    for textes, fam, cw, ch, dx, pas, n, decal in COLONNES:
        for R in recs:
            if R['text'] in textes and R.get('fam') == fam and not R.get('calque'):
                cols.append('    { 0x%08xu, %d, %d, %d, %d, %d, %d, %d, %d },   /* %s */' % (R['sum'], R['w'], R['h'], cw, ch, dx, pas, n, decal, R['text']))
    vus = set(c.split(',')[0] for c in cols)
    for sm, reste, com in (anciens or {}).get('cols', []):
        if '    { 0x%su' % sm not in vus: cols.append('    { 0x%su, %s },   /* %s */' % (sm, reste, com))
    L.append('')
    L.append('/* Colonnes du HUD (affichage seul) : sur la ligne d\'une étiquette ancre, les cases cw x ch posées à x + dx, x + dx + pas, ... sont décalées de decal texels. */')
    L.append('const Hd2dColonne hd2d_colonnes[] = {')
    L += cols or ['    { 0, 0, 0, 0, 0, 0, 0, 0, 0 },']
    L.append('};')
    L.append('const int hd2d_ncolonnes = %d;' % len(cols))
    ch = sorted(set(R['sum'] for R in recs if R.get('fam') == 'petite' and R['w'] == 8 and R['h'] == 12 and len(R['text']) == 1 and not R.get('calque')) | set((anciens or {}).get('chasse', [])))
    L.append('')
    L.append('/* Glyphes de la petite police (cases 8 x 12, chasse fixe du jeu) recomposés à l\'affichage avec un espacement régulier (gpu.c). */')
    L.append('const unsigned hd2d_chasse[] = {')
    L += ['    %s' % ', '.join('0x%08xu' % v for v in ch[k:k + 8]) + ',' for k in range(0, len(ch), 8)] or ['    0']
    L.append('};')
    L.append('const int hd2d_nchasse = %d;' % len(ch))
    ch = sorted(set(R['sum'] for R in recs if R.get('fam') == 'systeme' and R['w'] == 8 and R['h'] == 8 and len(R['text']) == 1 and not R.get('calque')) | set((anciens or {}).get('chasse8', [])))
    L.append('')
    L.append('/* Glyphes de la police système (cases 8 x 8, chasse fixe du jeu) : valeurs des étiquettes du HUD recomposées à l\'affichage (gpu.c). */')
    L.append('const unsigned hd2d_chasse8[] = {')
    L += ['    %s' % ', '.join('0x%08xu' % v for v in ch[k:k + 8]) + ',' for k in range(0, len(ch), 8)] or ['    0']
    L.append('};')
    L.append('const int hd2d_nchasse8 = %d;' % len(ch))
    open(path, 'w', encoding='utf-8', newline=NL).write(NL.join(L) + NL)
    print(path, len(recs), 'recettes')


if __name__ == '__main__':
    main()
