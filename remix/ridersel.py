# Choix du rider rapide (mod `ridersel`) : écran BOARDER (MAIN_SEL) sans la présentation, changement de rider
# immédiat, barres de stats pleines tout de suite, et Haut / Bas pour changer de rangée dans la grille 2 x 5 de crew.
#
# Boucle de l'écran BOARDER : sel_drawBoarderStats (0x80061020, appelée par le hub func_80060200). Gauche / Droite
# (s4 = 1 / -1) lancent un glissement de 10 images (s5 = image, table de 10 pas copiée de 0x8007A32C en sp + 48,
# position 0x8007C400) : à la 4e image la position passe à -/+4096, le rider change (func_80063E7C, crochet navB de
# crew en 0x80061570 ; modèle func_80064A08) et les barres repartent de 0 ; la manette n'est pas lue pendant le
# glissement. Changements :
#   - 0x80061540 `li v0, 4` -> 1 et 0x800615C0 `li v1, 10` -> 1 : le rider change dès la 1re image et le glissement
#     s'arrête là ; 0x80061558 `sw v0, 0(a1)` -> `sw zero` : la position revient à 0 (le rider est en place).
#   - barres (sp + 32, 6 demi-mots, + 8 par image jusqu'à 9 x stat) : + 0x400 par image à l'ouverture (0x800612DC),
#     dans la boucle (0x80061494) et à la sortie (0x800618EC) : pleines en une image (9 x stat < 0x400 + marge 16 bits).
#   - présentation func_80064300 (le rider se tourne, 2e animation, cri, musique baissée, 10 images d'attente) :
#     appels en 0x80061700 (X sur un rider >= 4 : Boss, Gray, Snowman ; 5 avec le mod crew, qui ouvre WEAR pour Boss)
#     et 0x8006231C (après l'écran WEAR) -> nop. Elle n'a pas d'autre appelant (ni saut ni pointeur dans aucun
#     fichier, vérifié) : son début devient la place du code ci-dessous (avant le premier mot que crew y change,
#     0x800643D4 ; max change des mots plus loin). Elle ne laisse aucun état (volume remis, compteur de rotation
#     0x8007C412 que la boucle fait de toute façon tourner).
#   - Haut / Bas (si le mod crew est là : son crochet navB est en place en 0x80061570, sinon rien ne change) : changent
#     de rangée dans la grille de crew (10 cases dans l'ordre de la liste : YAGGI JIN CINDY IRIN JICCHI / NICK KELLY BOSS
#     GRAY SNOWMAN ; case = ACUR + 3 pour un alias de crew, sinon rider (< 4) ou rider + 3) en UN SEUL pas : un son, un
#     modèle, un portrait. v94 (avant : Gauche / Droite injectés cinq fois de suite, cinq sons et cinq riders vus).
#     . la lecture des appuis `lhu v1, 0xD186(v1)` en 0x80061628 devient `jal rpad` : sur Haut / Bas, rpad note la case
#       de départ et le sens dans sp + 0x44 du cadre de sel_drawBoarderStats (mot jamais utilisé par la fonction ;
#       0x5250 << 16 | Bas 0x100 | case) et rend au jeu un seul appui Droite (Bas : rider suivant) ou Gauche (Haut) : le jeu joue son
#       son de curseur une fois et lance son pas (s4 = 1 / -1) ;
#     . à l'image suivante, le pas du jeu (0x80061568 `sll a1, s4, 16`, puis `jal navB` de crew et `jal mdl`) passe
#       par `jal rstep` : sans état, rstep fait le `sll` et rend la main au `jal navB` ; avec l'état, rstep appelle
#       navB (adresse lue dans le `jal` de 0x80061570) autant de fois qu'il faut, sans rien dessiner ni charger, puis
#       revient en 0x80061578 (après le `jal navB` du jeu) avec le rider d'arrivée : le jeu ne prépare que son modèle.
#       Arrivée : la case de la même colonne dans l'autre rangée ; les riders verrouillés sont sautés par navB : au-delà
#       de 5 cases, on reste si la case est dans l'autre rangée, sinon un pas en arrière si on est passé par l'autre
#       rangée, sinon (autre rangée toute verrouillée) on continue jusqu'au départ ; arrêt dès que navB n'avance plus.
#   - Modèle d'un alias (Jicchi, Nick, Kelly, Boss en noir) : crew le lit sur le CD (quelques images) et montrait en
#     attendant le modèle de base (Yaggi, Jin, Cindy, Boss) : c'est « Cindy à la place de Kelly ». v94 : le modèle 3D de
#     l'écran (0x800627F8 `jal func_80064BC4` de sel_drawBoarderInfo) passe par `rdraw`, qui ne le dessine pas tant
#     qu'un modèle de crew est en cours de lecture (crew.PENDING) ; portrait, nom et barres sont déjà ceux du rider
#     choisi ; et rpad ignore X pendant ce temps (pas de validation sur un modèle absent : WEAR montrerait le modèle de
#     base). Gauche / Droite / Haut / Bas restent libres (crew ne garde que la dernière demande). v97 : Rond et Triangle
#     aussi ignorés pendant ce temps (sortir de l'écran pendant la lecture laissait le hub sans musique : la reprise
#     de crew n'a lieu que sur cet écran) ; crew.PENDING est non nul dès la demande (attente de crew.WAIT pas de mpoll).
#   En 2 joueurs, l'écran du joueur 2 recopie déjà les mots de sa manette sur ceux du joueur 1 avant 0x80061628 ;
#   le rider lu est 0x8007B310 + 2 x joueur (sp + 0x48).
import struct
from asm import asm
import crew

OVL = 0x8005AEA8
MS = '/MAIN_SEL.BIN'
NAV_SITE, NAV_ORIG = 0x80061570, 0x0C018F9F           # jal func_80063E7C (crew : jal navB)
PAD_SITE = 0x80061628                                  # lhu v1, -0x2E7A(v1) : appuis 0x8007D186
STEP_SITE, STEP_ORIG = 0x80061568, 0x00142C00          # sll a1, s4, 16 (pas du jeu, avant jal navB)
DRAW_SITE = 0x800627F8                                 # jal func_80064BC4 : modèle 3D de sel_drawBoarderInfo
FN_DRAW = 0x80064BC4
# dans la présentation func_80064300 (morte avec ce mod) : mots changés par crew (0x800643D4, 0x800643FC, 0x8006476C,
# 0x80064794) et max (0x800644B4/B8, 0x8006450C/10, 0x8006484C...) évités
CODE, CODE_END = 0x80064300, 0x800643D4
CODE3, CODE3_END = 0x80064514, 0x8006476C
STATE = 0x44                                           # sp + 0x44 du cadre de sel_drawBoarderStats
MAGIC = 0x5250
FILL = 0x400
FRAME = 0x28                                           # cadre de rstep
WORDS = [   # (adresse, mot d'origine, nouveau mot)
    (0x80061540, 0x24020004, 0x24020001),              # li v0, 4 -> 1 : changement à la 1re image
    (0x80061558, 0xACA20000, 0xACA00000),              # sw v0, 0(a1) -> sw zero, 0(a1) : position 0
    (0x800615C0, 0x2403000A, 0x24030001),              # li v1, 10 -> 1 : fin du glissement
    (0x800612DC, 0x24630008, 0x24630000 | FILL),       # barres à l'ouverture
    (0x80061494, 0x24630008, 0x24630000 | FILL),       # barres dans la boucle
    (0x800618EC, 0x24630008, 0x24630000 | FILL),       # barres à la sortie
    (0x80061700, 0x0C0190C0, 0x00000000),              # jal func_80064300 (riders >= 4)
    (0x8006231C, 0x0C0190C0, 0x00000000),              # jal func_80064300 (après WEAR)
]


def H(a): return ((a + 0x8000) >> 16) & 0xffff
def L(a): return a - (((a + 0x8000) >> 16) << 16)


def crew_here(reg, lab):   # crew absent (son crochet navB pas en place) : saut à lab
    return [f'lui {reg}, {H(NAV_SITE):#x}', f'lw {reg}, {L(NAV_SITE)}({reg})', f'lui at, {NAV_ORIG >> 16:#x}',
            f'ori at, at, {NAV_ORIG & 0xffff:#x}', f'beq {reg}, at, {lab}']


def code():
    # rpad (appuis du jeu, v1 = 0x8008) : v1 = appuis rendus au jeu ; feuille, cadre de sel_drawBoarderStats
    S = ['rpad:', 'lhu v1, -11898(v1)', f'sw zero, {STATE}(sp)',
         *crew_here('t1', 'rpz'), f'lui t1, {H(crew.PENDING):#x}',
         f'lw t1, {L(crew.PENDING)}(t1)', 'nop', 'beqz t1, rp0', 'andi t1, v1, 0x5000',
         'andi v1, v1, 0xff8f',                                  # modèle de crew demandé ou en lecture : ni X (validation) ni Rond / Triangle (sortie, v97)
         'rp0:', 'beqz t1, rpz', 'andi t3, v1, 0x4000',          # ni Haut ni Bas
         'lhu t1, 0x48(sp)', 'lui t2, 0x8008', 'sll t1, t1, 1', 'addu t2, t2, t1', 'lh a0, -19696(t2)',   # rider (0x8007B310)
         'move t8, ra', 'jal rcase', 'nop', 'move ra, t8',
         f'lui t0, {MAGIC:#x}', 'or t0, t0, v0',
         'beqz t3, rpu', 'ori v1, zero, 0x8000', 'ori t0, t0, 0x100', 'ori v1, zero, 0x2000',
         'rpu:', 'jr ra', f'sw t0, {STATE}(sp)',
         'rpz:', 'jr ra', 'nop',
         # rcase(a0 = rider) -> v0 = case de la grille (ACUR de crew) ; ni t8 ni t9
         'rcase:', f'lui at, {H(crew.ACUR):#x}', f'lw v0, {L(crew.ACUR)}(at)', 'nop', 'bnez v0, rcr', 'addiu v0, v0, 3',
         'slti at, a0, 4', 'bnez at, rcr', 'move v0, a0', 'addiu v0, a0, 3',
         'rcr:', 'jr ra', 'nop']
    # rstep : à la place de `sll a1, s4, 16` (0x80061568 ; le délai du jal a fait lh a0, 0(s0) ; s0 = rider du joueur)
    S3 = ['rstep:', f'lw t0, {STATE}(sp)', f'ori t1, zero, {MAGIC:#x}', 'srl t2, t0, 16', 'beq t2, t1, rs1', 'nop',
          'jr ra', 'sll a1, s4, 16',                                   # pas ordinaire : comme le jeu
          'rs1:', f'addiu sp, sp, -{FRAME:#x}', 'sw ra, 0x10(sp)', 'sw s1, 0x14(sp)', 'sw s2, 0x18(sp)', 'sw s3, 0x1c(sp)',
          f'sw zero, {FRAME + STATE:#x}(sp)', 'andi s1, t0, 15', 'andi s2, t0, 0x100', 'move s3, zero',
          # s1 = case de départ, s2 = 0x100 Bas | 0x200 passé par l'autre rangée, s3 = distance du dernier pas
          'rsl:', 'lh a0, 0(s0)', 'jal rnav', 'move a1, s4', 'sh v0, 0(s0)', 'jal rcase', 'move a0, v0',
          'andi t0, s2, 0x100', 'bnez t0, rs2', 'subu t1, v0, s1', 'subu t1, s1, v0',   # 0x100 (Bas) : vers l'avant
          'rs2:', 'bgez t1, rs3', 'nop', 'addiu t1, t1, 10',
          'rs3:', 'slt t0, s3, t1', 'beqz t0, rsx', 'move s3, t1',      # pas avancé (bloqué, revenu au départ) : fin
          'slti t2, v0, 5', 'slti t3, s1, 5', 'beq t2, t3, rs4', 'nop', 'ori s2, s2, 0x200',
          'rs4:', 'slti t0, t1, 5', 'bnez t0, rsl', 'addiu t0, t1, -5',   # moins de 5 : encore
          'beqz t0, rsx', 'nop',                                       # 5 : arrivé
          'bne t2, t3, rsx', 'andi t0, s2, 0x200',                     # plus de 5, autre rangée : on reste
          'beqz t0, rsl', 'nop',                                       # autre rangée jamais vue : jusqu'au départ
          'lh a0, 0(s0)', 'jal rnav', 'subu a1, zero, s4', 'sh v0, 0(s0)',   # sinon un pas en arrière
          'rsx:', 'lh v0, 0(s0)', 'lw ra, 0x10(sp)', 'lw s1, 0x14(sp)', 'lw s2, 0x18(sp)', 'lw s3, 0x1c(sp)',
          f'addiu sp, sp, {FRAME:#x}', 'addiu ra, ra, 8', 'jr ra', 'nop',  # retour après le jal navB du jeu
          # rnav : navB de crew (cible du jal de 0x80061570)
          'rnav:', f'lui t9, {H(NAV_SITE):#x}', f'lw t9, {L(NAV_SITE)}(t9)', 'nop', 'sll t9, t9, 6', 'srl t9, t9, 4',
          'lui at, 0x8000', 'or t9, t9, at', 'jr t9', 'nop',
          # rdraw : modèle 3D de l'écran, sauf pendant la lecture d'un modèle de crew
          'rdraw:', *crew_here('t0', 'rdg'), f'lui t0, {H(crew.PENDING):#x}', f'lw t0, {L(crew.PENDING)}(t0)', 'nop',
          'bnez t0, rdn', 'nop',
          'rdg:', f'j {FN_DRAW:#x}', 'nop',
          'rdn:', 'jr ra', 'nop']
    c1, l1 = asm(S, CODE)
    c3, l3 = asm(S3, CODE3, l1)
    assert c1[-1][0] < CODE_END and c3[-1][0] < CODE3_END, (hex(c1[-1][0]), hex(c3[-1][0]))
    return c1 + c3, l3


def ops(disc):
    d = disc.read_file(MS)
    w = lambda a: struct.unpack_from('<I', d, a - OVL)[0]
    out = []
    for a, old, new in WORDS:
        assert w(a) == old, hex(a)
        out.append(['w', MS, a - OVL, old, new])
    # la présentation n'est appelée que par les deux jal neutralisés ci-dessus (vérifié dans tous les fichiers)
    assert w(NAV_SITE) == NAV_ORIG and w(PAD_SITE) == 0x9463D186 and w(PAD_SITE + 4) == 0 and w(PAD_SITE - 4) == 0x3C038008
    assert w(STEP_SITE) == STEP_ORIG and w(STEP_SITE + 4) == 0x86040000 and w(STEP_SITE + 12) == 0x00052C03
    assert w(DRAW_SITE) == (3 << 26) | (FN_DRAW >> 2 & 0x3ffffff)
    c, lb = code()
    assert w(CODE) == 0x27BDFF90                                # addiu sp, sp, -112 : début de func_80064300
    out += [['w', MS, a - OVL, w(a), n] for a, n in c]
    jal = lambda lab: (3 << 26) | ((lb[lab] >> 2) & 0x3ffffff)
    for site, lab in ((PAD_SITE, 'rpad'), (STEP_SITE, 'rstep'), (DRAW_SITE, 'rdraw')):
        out.append(['w', MS, site - OVL, w(site), jal(lab)])
    return out


if __name__ == '__main__':
    c, lb = code()
    print(len(c), 'mots', ', '.join('%08X %08X' % x for x in c))
