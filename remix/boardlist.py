# Planches en mosaïque (mod `boardlist` : liste en v88, groupes en v95, mosaïque en v100) : l'écran BOARD (carrousel 3D
# d'une planche qui tourne, puis l'écran DESIGN) devient un seul écran, dans le style du jeu, où toutes les planches
# sont dessinées à plat avec leur vraie texture, en grille.
#
# - Une colonne par style (FREE STYLE, ALL-AROUND, ALPINE ; x GX + CW x style), une ligne par genre (y GY + RH x
#   genre : planche perso, TYPE-1, TYPE-2, TYPE-3, SPECIAL, MAX) : chaque case montre l'image de la planche (POLY_FT4
#   depuis son image déjà en VRAM, chargée de BOARD.DAT par le jeu). Une case n'existe que si la planche est permise
#   (planche perso dans la colonne de son style, SPECIAL selon les verrous, MAX si le mod max est actif). Gauche /
#   Droite change de colonne en gardant le genre (sinon le plus proche au-dessus), Haut / Bas parcourt la colonne
#   (mode 7, half-pipe : une seule colonne, comme le jeu n'offre qu'un style). La planche survolée est plus grande et
#   pleine lumière (les autres assombries) ; la bannière du jeu (func_80070450) nomme son style et son étiquette du jeu
#   (func_8007021C, TYPE-n / SPECIAL ; func_80070704, planche perso ; la routine msp du mod max pour MAX) est en haut à
#   droite, au-dessus de ses stats.
# - Ses stats à droite, avec les routines et les tables du jeu : étiquettes MAXSPEED / RESPONSE / STABILITY
#   (func_8005CC78, ids D_8007D048, places D_8007D098) et barres en dégradé (func_8005C6F4, couleurs D_8007D0A4),
#   longueur = 9 x valeur (D_8007D050 : style x 24 + type x 6 + 2 n) ; MAX : 10 partout (comme le mod max en course).
# - Les deux faces : chaque image du jeu fait 128 x 64, lignes 0..31 = dessus, 32..63 = dessous (docs/boards.md).
#   Toutes les 2 secondes (compteur de VSync du jeu, 0x8003BE30 avec -1 ; 100 VBlank en PAL, 120 en 60 Hz selon le
#   bit 20 de GPUSTAT) toutes les planches se retournent : la hauteur se referme puis se rouvre sur l'autre face en
#   8 VBlank (un retournement autour de la longueur, sans GTE ni matrice), et l'écran écrit TOP ou BOTTOM.
# - Motif : L1 / R1 parcourt les 6 motifs du style (communs à TYPE-1..3, comme l'écran DESIGN), ou les 21 motifs
#   pour MAX (comme le mod max) ; la SPECIAL et la planche perso ont leur motif. Indication « L1 R1 : DESIGN ».
# - Un son par mouvement : 1 Haut / Bas, 2 groupe, 3 motif, 4 X (valider), 5 Triangle / Rond (retour), ceux du jeu.
#
# Verrous : SPECIAL seulement si le bit du style est mis dans 0x80057442 ou si le mod special est en place (son mot
# 0x3405FFFF en 0x8006C5C8, lu en mémoire pour suivre l'écran REMIX) ; planche perso (BDEDIT : 0x80057452 style,
# 0x80057454 type, -1 sans) dans les modes 2, 5, 7, 8, dans le groupe de son style ; MAX (joueur 1 seulement, comme
# le mod max) si le mod max est en place et actif : son crochet 0x8006B68C (jal maxb) n'est pas revenu au mot
# d'origine (l'écran REMIX le remet en coupant max) ; son drapeau FLAGB est lu dans le code de max (ovh = 0x8002815C,
# 2e mot `lw t0, FLAGB(at)`, at = 0x80030000). Planche MAX = la dernière du style (SPECIAL si permise, sinon TYPE-3),
# comme la ligne MAX d'origine ; X écrit FLAGB (1 sur MAX, 0 sinon) que le crochet de course de max lit.
#
# MAIN_SEL : func_8006A998(ots, joueur) copie la planche 0x8005740A et le motif 0x80057410 (joueur 2 : 0x80057414 /
# 0x8005741A) dans 0x8007D03C + 2 j / 0x8007D040 + 2 j, appelle func_8006B2D0 (carrousel : 0 = annulé) puis
# func_8006CED4 (DESIGN : 1 = validé) et recopie les cases. Ici 0x8006AB74 `jal func_8006B2D0` -> `jal blist`,
# 0x8006AB88 `jal func_8006CED4` -> `addiu v0, zero, 1`. Les deux fonctions n'ont pas d'autre appelant : leur place
# reçoit le code, en évitant les mots qu'écrivent max et special (l'écran REMIX les remet à l'origine). Le code est
# posé automatiquement dans les trous (un `j` relie deux morceaux, jamais entre un saut et son créneau).
# Mémoire : rien hors du cadre de pile de blist (0xA8 octets) et des fonctions mortes ; aucune zone libre utilisée.
# Image : fond func_8005C2AC(ots, p, 12), titre func_8006ED18(ots, p, 16, 24, 10), badge 1P / 2P func_8005CEF8 en
# 2 joueurs, textes func_8005E784 (police 1), fin d'image func_8005BFD0. Manette : 0x8007D186 appuis, 0x8007D182
# répétition (Haut / Bas) ; en 2 joueurs l'écran du joueur 2 recopie sa manette sur celle du joueur 1 (comme le jeu).
import struct
from asm import asm

OVL = 0x8005AEA8
MS = '/MAIN_SEL.BIN'
CALL1, CALL1_ORIG = 0x8006AB74, 0x0C01ACB4     # jal func_8006B2D0
CALL2, CALL2_ORIG = 0x8006AB88, 0x0C01B3B5     # jal func_8006CED4
DEAD = (0x8006B2D0, 0x8006E940)
DATA, DATA_END = 0x8006E65C, 0x8006E940        # fin de func_8006CED4 (après 0x8006E658, max)
# mots des fonctions mortes qu'écrivent les mods special et max (l'écran REMIX les remet à l'origine) : on les saute
PROTECT = {0x8006B4F0, 0x8006BCA0, 0x8006C1CC, 0x8006C2B4, 0x8006C5C8, 0x8006C910,
           0x8006B544, 0x8006B68C, 0x8006BA80, 0x8006BCF4, 0x8006BE3C, 0x8006C0C0, 0x8006C964, 0x8006CAAC, 0x8006D38C,
           0x8006D42C, 0x8006D430, 0x8006D478, 0x8006D614, 0x8006D618, 0x8006DBB8, 0x8006DC58, 0x8006DC5C, 0x8006DC98,
           0x8006DEA0, 0x8006DEA4, 0x8006E0A8, 0x8006E0AC, 0x8006E120, 0x8006E124, 0x8006E1CC, 0x8006E3CC, 0x8006E46C,
           0x8006E470, 0x8006E4B8, 0x8006E654, 0x8006E658}
SPECIAL_SITE, SPECIAL_ON = 0x8006C5C8, 0x3405FFFF
SPECIAL_ORIG = 0x94A57442
MAXB_SITE, MAXB_ORIG = 0x8006B68C, 0x0C01731E  # jal func_8005CC78 ; mod max : jal maxb
OVH_LW = 0x80028160                            # 2e mot de ovh (mod max) : lw t0, FLAGB - 0x80030000(at)
MSP = 0x8001B790                               # msp du mod max (boardmax.MSP) : étiquette « MAX »
# présentation (écran 320 x 240)
YT, RH = 0x72, 20               # y de la 1re ligne de mkrows (non utilisé pour le dessin) ; écart des lignes de la grille
GX, GY, CW = 8, 98, 64          # grille : x de la 1re colonne, y du centre de la ligne 0 (planche perso), écart des colonnes
BW, BH = 56, 14                 # image d'une planche de la grille (largeur, hauteur) ...
SD, SH = 5, 18                  # ... la survolée : 2 x SD de plus en largeur, hauteur SH
LBX, LBY = 224, 0x44            # étiquette du jeu de la planche survolée (en haut à droite, au-dessus des stats)
MXY = -2                        # étiquette MAX (msp) : décalage en y
ON, OFF = 0x808080, 0x404040
TX, TY = GX + (3 * CW - 8) // 2, 236   # TOP / BOTTOM, centré sous la grille (police : 8 px par lettre, dessinée au-dessus de son y)
HX, HY = 200, 236               # L1 R1 : DESIGN
FONT = 1
STRS = [('s_top', b'TOP'), ('s_bot', b'BOTTOM'), ('s_hint', b'L1 R1 : DESIGN')]
# pile de blist
FR = 0xA8
ROWS = 0x20                     # 6 octets : genre de chaque ligne (0 perso, 1..4 type 0..3, 5 MAX)
K, M, FLB, CST, CTY, LO, HI, YB = 0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C, 0x40, 0x44
LOT, LI, LY, LK, SIDE, HF = 0x48, 0x4C, 0x50, 0x54, 0x58, 0x5C
CUR, COL = 0x60, 0x64           # style de la planche survolée ; colonne en cours de dessin
SAVE = 0x80                     # s0..s7, fp, ra


def H(a): return ((a + 0x8000) >> 16) & 0xffff
def L(a): return a - (((a + 0x8000) >> 16) << 16)


def data():
    """chaînes ASCII (0 final), alignées sur 4 octets"""
    b = bytearray(); lab = {}
    for k, s in STRS:
        lab[k] = DATA + len(b); b += s + b'\0'
        b += bytes(-len(b) % 4)
    return bytes(b), lab


def sound(n): return [f'addiu a0, zero, {n}', 'jal 0x80015BFC', 'addiu a1, zero, 127']


def text(lbl, x, y, hl=0):
    return [f'lui a2, {H(lbl)}', f'addiu a2, a2, {L(lbl)}', 'move a0, s0', 'move a1, s7', f'addiu a3, zero, {x}',
            f'addiu t0, zero, {y}', 'sw t0, 0x10(sp)', f'addiu t0, zero, {hl}', 'sw t0, 0x14(sp)', f'addiu t0, zero, {FONT}', 'jal 0x8005E784',
            'sw t0, 0x18(sp)', 'move s7, v0']


def source(lab):
    S = ['blist:', f'addiu sp, sp, -{FR}'] + [f'sw {r}, {SAVE + 4 * i}(sp)' for i, r in enumerate('s0 s1 s2 s3 s4 s5 s6 s7 fp ra'.split())]
    S += ['move s0, a0', 'sll s1, a1, 16', 'sra s1, s1, 16', 'sll t0, s1, 1',
          'lui s4, 0x8008', 'addiu s4, s4, -12228', 'addu s4, s4, t0',          # 0x8007D03C + 2 j : planche
          'lui s5, 0x8008', 'addiu s5, s5, -12224', 'addu s5, s5, t0',          # 0x8007D040 + 2 j : motif
          # SPECIAL : fp = bits des styles permis ; t9 = mode
          'lui t0, 0x8005', 'lhu fp, 0x7442(t0)', f'lui t1, {H(SPECIAL_SITE)}', f'lw t1, {L(SPECIAL_SITE)}(t1)',
          f'lui t2, {SPECIAL_ON >> 16:#x}', f'ori t2, t2, {SPECIAL_ON & 0xffff:#x}', 'bne t1, t2, e1', 'lw t9, 0x7420(t0)', 'addiu fp, zero, 7',
          # MAX : FLB = adresse du drapeau du mod max (0 : pas de ligne MAX)
          'e1:', f'sw zero, {FLB}(sp)', 'bnez s1, e2', f'lui t0, {H(MAXB_SITE)}', f'lw t1, {L(MAXB_SITE)}(t0)',
          f'lui t2, {MAXB_ORIG >> 16:#x}', f'ori t2, t2, {MAXB_ORIG & 0xffff:#x}', 'beq t1, t2, e2', 'lui t0, 0x8003',
          f'lw t1, {OVH_LW - 0x80030000}(t0)', 'ori t3, zero, 0x8C28', 'srl t2, t1, 16', 'bne t2, t3, e2', 'sll t1, t1, 16',
          'sra t1, t1, 16', 'addu t1, t1, t0', f'sw t1, {FLB}(sp)',
          # groupes : styles LO .. HI - 1 (mode 7 : celui de la planche)
          'e2:', 'lh t3, 0(s4)', f'sw zero, {LO}(sp)', 'sra s6, t3, 2', 'addiu t1, zero, 3', f'sw t1, {HI}(sp)', 'addiu t1, zero, 7',
          'bne t9, t1, e3', 'addiu t1, s6, 1', f'sw s6, {LO}(sp)', f'sw t1, {HI}(sp)',
          # planche perso : CST = son style (modes 2, 5, 7, 8), sinon -1 ; CTY = son type
          'e3:', 'addiu t1, zero, -1', f'sw t1, {CST}(sp)', 'lui t0, 0x8005', 'lh t1, 0x7454(t0)', 'nop', f'sw t1, {CTY}(sp)',
          'addiu t1, zero, 2', 'beq t9, t1, e4', 'addiu t1, zero, 5', 'beq t9, t1, e4', 'addiu t1, t9, -7', 'sltiu t1, t1, 2',
          'beqz t1, e5', 'nop', 'e4:', 'lh t1, 0x7452(t0)', 'nop', f'sw t1, {CST}(sp)',
          # motifs : M = motif actuel (< 21) pour MAX, K = motif % 6 (< 18) pour TYPE-1..3
          'e5:', 'lh t8, 0(s5)', f'sw zero, {M}(sp)', 'slti t1, t8, 21', 'beqz t1, e6', f'sw zero, {K}(sp)', f'sw t8, {M}(sp)',
          'e6:', 'slti t1, t8, 18', 'beqz t1, e8', 'move t1, t8',
          'e7:', 'slti t2, t1, 6', 'bnez t2, e7b', 'nop', 'j e7', 'addiu t1, t1, -6', 'e7b:', f'sw t1, {K}(sp)',
          # ligne de départ : MAX si le drapeau est mis, planche perso si motif 23, sinon le type de la planche
          'e8:', 'lh t3, 0(s4)', 'addiu t1, zero, 23', 'andi a0, t3, 3', 'bne t8, t1, e9', 'addiu a0, a0, 1', 'move a0, zero',
          'e9:', f'lw t1, {FLB}(sp)', 'nop', 'beqz t1, e10', 'nop', 'lw t1, 0(t1)', 'nop', 'beqz t1, e10', 'nop', 'addiu a0, zero, 5',
          'e10:', 'jal mkrows', 'sw a0, 0x10(sp)', 'jal findk', 'lw a0, 0x10(sp)', 'j frame', 'nop']
    # ---- lignes du groupe s6 -> octets ROWS, s3 = nombre, YB = y de la 1re ligne
    S += ['mkrows:', f'addiu t0, sp, {ROWS}', 'move s3, zero', f'lw t1, {CST}(sp)', 'nop', 'bne t1, s6, mk1', 'nop',
          'sb zero, 0(t0)', 'addiu t0, t0, 1', 'addiu s3, s3, 1',
          'mk1:', 'addiu t1, zero, 1', 'sb t1, 0(t0)', 'addiu t1, zero, 2', 'sb t1, 1(t0)', 'addiu t1, zero, 3', 'sb t1, 2(t0)',
          'addiu t0, t0, 3', 'addiu s3, s3, 3', 'srlv t1, fp, s6', 'andi t1, t1, 1', 'beqz t1, mk2', 'addiu t1, zero, 4',
          'sb t1, 0(t0)', 'addiu t0, t0, 1', 'addiu s3, s3, 1',
          'mk2:', f'lw t1, {FLB}(sp)', 'nop', 'beqz t1, mk3', 'addiu t1, zero, 5', 'sb t1, 0(t0)', 'addiu s3, s3, 1',
          'mk3:', f'lw t1, {CST}(sp)', f'addiu t2, zero, {YT}', 'bne t1, s6, mk4', 'nop', f'addiu t2, zero, {YT - RH}',
          'mk4:', 'jr ra', f'sw t2, {YB}(sp)']
    # ---- s2 = ligne du genre a0 (sinon du genre a0 - 1, ..., sinon 0)
    S += ['findk:', 'move s2, zero',
          'fk0:', 'bltz a0, fk9', 'move t0, zero',
          'fk1:', 'slt t1, t0, s3', 'beqz t1, fk3', 'addu t1, sp, t0', f'lbu t1, {ROWS}(t1)', 'nop', 'beq t1, a0, fk8', 'nop',
          'j fk1', 'addiu t0, t0, 1',
          'fk3:', 'j fk0', 'addiu a0, a0, -1',
          'fk8:', 'move s2, t0', 'fk9:', 'jr ra', 'nop']
    # ---- une image
    S += ['frame:', 'jal 0x8005DAC4', 'nop',
          'move a0, s0', 'lui a1, 0x8006', 'lw a1, -29172(a1)', 'jal 0x8005C2AC', 'addiu a2, zero, 12',
          'move a0, s0', 'move a1, v0', 'addiu a2, zero, 16', 'addiu a3, zero, 24', 'addiu t0, zero, 10', 'jal 0x8006ED18', 'sw t0, 0x10(sp)',
          'move s7, v0', 'lui t0, 0x8005', 'lw t0, 0x7420(t0)', 'addiu t1, zero, 3', 'bne t0, t1, f1', 'move a0, s0',
          'move a1, s7', 'addiu a2, zero, 16', 'addiu a3, zero, 32', 'addiu t0, zero, 10', 'sw t0, 0x10(sp)', 'sw s1, 0x14(sp)',
          'addiu t0, zero, 1', 'jal 0x8005CEF8', 'sw t0, 0x18(sp)', 'move s7, v0',
          # bannière du style, flèches (pas en mode 7)
          'f1:', 'move a0, s0', 'move a1, s7', 'addiu a2, zero, 0x68', 'addiu a3, zero, 0x40', 'addiu t0, zero, 10', 'sw t0, 0x10(sp)',
          'jal 0x80070450', 'sw s6, 0x14(sp)', 'move s7, v0',
          # entrée 10 de l'OT courante : *(ots + 20 i + 4) + 40
          'f2:', 'jal 0x8002E228', 'nop', 'sll t0, v0, 2', 'addu t0, t0, v0', 'sll t0, t0, 2', 'addu t0, t0, s0', 'lw t0, 4(t0)', 'nop',
          'addiu t0, t0, 40', f'sw t0, {LOT}(sp)',
          # face (SIDE) et ouverture (HF, 0..8) : VSync(-1) / période (100 en PAL, 120 en 60 Hz : bit 20 de GPUSTAT)
          'jal 0x8003BE30', 'addiu a0, zero, -1',
          'lui t0, 0x1F80', 'lw t0, 0x1814(t0)', 'lui t1, 0x10', 'and t0, t0, t1', 'beqz t0, f3', 'addiu t2, zero, 120', 'addiu t2, zero, 100',
          'f3:', 'divu v0, t2', 'mflo t3', 'mfhi t4', 'andi t3, t3, 1', f'sw t3, {SIDE}(sp)',
          'addiu t5, zero, 8', 'slti t1, t4, 8', 'beqz t1, f4', 'subu t1, t2, t4', 'move t5, t4',
          'f4:', 'slti t6, t1, 8', 'beqz t6, f5', 'nop', 'move t5, t1',
          'f5:', f'sw t5, {HF}(sp)', f'sw s6, {CUR}(sp)', f'lw t0, {LO}(sp)', 'nop', f'sw t0, {COL}(sp)']
    # boucle des colonnes (styles LO .. HI - 1) : les lignes de chacune (mkrows), puis retour à celle du curseur
    S += ['col:', f'lw s6, {COL}(sp)', f'lw t1, {HI}(sp)', 'nop', 'slt t0, s6, t1', 'beqz t0, cold', 'nop',
          'jal mkrows', f'sw zero, {LI}(sp)', 'j row', 'nop',
          'coln:', f'lw t0, {COL}(sp)', 'nop', 'addiu t0, t0, 1', 'j col', f'sw t0, {COL}(sp)',
          'cold:', f'lw s6, {CUR}(sp)', 'jal mkrows', 'nop', 'j lbl', 'nop']
    # boucle des lignes d'une colonne : t8 = y du centre de la case (GY + RH x genre)
    S += ['row:', f'lw t9, {LI}(sp)', 'nop', 'slt t0, t9, s3', 'beqz t0, coln', 'addu t0, sp, t9', f'lbu t7, {ROWS}(t0)', 'nop',
          'sll t1, t7, 4', 'sll t2, t7, 2', 'addu t1, t1, t2', f'addiu t8, t1, {GY}',
          f'sw t8, {LY}(sp)', f'sw t7, {LK}(sp)',
          # motif d (t4) : perso 23, TYPE style x 6 + K, SPECIAL 18 + style, MAX M
          'addiu t4, zero, 23', 'beqz t7, rd', 'addiu t1, zero, 4', 'beq t7, t1, rsp', 'addiu t1, zero, 5', 'beq t7, t1, rmx', 'nop',
          f'lw t4, {K}(sp)', 'sll t1, s6, 2', 'sll t2, s6, 1', 'addu t1, t1, t2', 'j rd', 'addu t4, t4, t1',
          'rsp:', 'j rd', 'addiu t4, s6, 18',
          'rmx:', f'lw t4, {M}(sp)', 'nop',
          # géométrie : t5 x0, t6 x1, t3 demi-hauteur, t0 couleur (primitives : x - 160, y - 120) ; survolée : même
          # colonne que le curseur (CUR) et même ligne (s2)
          'rd:', 'sll t1, s6, 6', f'addiu t5, t1, {GX - 160}', f'addiu t6, t1, {GX + BW - 160}', f'addiu t3, zero, {BH * 8 // 2}',
          f'lui t0, {OFF >> 16 | 0x2C00:#x}', f'ori t0, t0, {OFF & 0xffff:#x}', f'lw t1, {CUR}(sp)', 'nop', 'bne s6, t1, rg', 'nop',
          'bne t9, s2, rg', 'nop',
          f'addiu t5, t5, -{SD}', f'addiu t6, t6, {SD}', f'addiu t3, zero, {SH * 8 // 2}',
          f'lui t0, {ON >> 16 | 0x2C00:#x}', f'ori t0, t0, {ON & 0xffff:#x}',
          'rg:', 'sw t0, 4(s7)', f'lw t1, {HF}(sp)', 'nop', 'mult t3, t1', 'mflo t3', 'sra t3, t3, 6',
          'addiu t2, t8, -120', 'subu t1, t2, t3', 'addu t2, t2, t3', 'sll t1, t1, 16', 'sll t2, t2, 16',
          'andi t5, t5, 0xFFFF', 'andi t6, t6, 0xFFFF',
          'or t0, t1, t5', 'sw t0, 8(s7)', 'or t0, t1, t6', 'sw t0, 0x10(s7)', 'or t0, t2, t5', 'sw t0, 0x18(s7)', 'or t0, t2, t6', 'sw t0, 0x20(s7)',
          # dd = d < 16 ? d : d - 16 ; u = (dd & 1) x 128 ; v = (dd >> 2) x 64 + 32 x SIDE
          'slti t5, t4, 16', 'move t6, t4', 'bnez t5, rw3', 'nop', 'addiu t6, t4, -16',
          'rw3:', 'andi t7, t6, 1', 'sll t7, t7, 7', 'srl t6, t6, 2', 'sll t6, t6, 6', f'lw t1, {SIDE}(sp)', 'nop', 'sll t1, t1, 5', 'addu t6, t6, t1',
          'sb t7, 0xC(s7)', 'sb t6, 0xD(s7)', 'sb t7, 0x1C(s7)', 'addiu t5, t6, 31', 'sb t5, 0x1D(s7)', 'sb t5, 0x25(s7)',
          'addiu t5, t7, 127', 'sb t5, 0x14(s7)', 'sb t6, 0x15(s7)', 'sb t5, 0x24(s7)',
          # palette (768, 491 + d) ; page 8 bits, x 768 / 896, y 0 / 256
          'addiu t5, t4, 491', 'sll t5, t5, 6', 'ori t5, t5, 48', 'sh t5, 0xE(s7)',
          'andi t5, t4, 2', 'addiu t5, t5, 0x8C', 'slti t6, t4, 16', 'bnez t6, rw4', 'nop', 'addiu t5, t5, 0x10',
          'rw4:', 'sh t5, 0x16(s7)',
          # lien : OT[10]
          f'lw t0, {LOT}(sp)', 'lui t6, 0xFF', 'lw t5, 0(t0)', 'ori t6, t6, 0xFFFF', 'and t7, t5, t6', 'lui t1, 0x0900', 'or t7, t7, t1', 'sw t7, 0(s7)',
          'lui t1, 0xFF00', 'and t5, t5, t1', 'and t7, s7, t6', 'or t5, t5, t7', 'sw t5, 0(t0)', 'addiu s7, s7, 40',
          f'lw t9, {LI}(sp)', 'nop', 'addiu t9, t9, 1', 'j row', f'sw t9, {LI}(sp)']
    # étiquette du jeu de la planche survolée (« choisie » : 10), en haut à droite
    S += ['lbl:', 'addu t0, sp, s2', f'lbu t7, {ROWS}(t0)', 'move a0, s0', 'move a1, s7', f'addiu a2, zero, {LBX}', f'addiu a3, zero, {LBY}',
          'addiu t0, zero, 10', 'sw t0, 0x10(sp)', 'bnez t7, lb2', 'addiu t1, zero, 5',
          'jal 0x80070704', 'nop', 'j lb9', 'nop',
          'lb2:', 'beq t7, t1, lb3', 'addiu t1, t7, -1', 'jal 0x8007021C', 'sw t1, 0x14(sp)', 'j lb9', 'nop',
          'lb3:', 'addiu t4, zero, 1', f'jal {MSP:#x}', f'addiu a3, a3, {MXY}',
          'lb9:', 'move s7, v0']
    # stats de la planche choisie : t5 = sa ligne de D_8007D050 (style x 24 + type x 6), t7 = genre
    S += ['stats:', 'addu t0, sp, s2', f'lbu t7, {ROWS}(t0)', f'lw t1, {CTY}(sp)', 'beqz t7, st1', 'nop', 'addiu t1, t7, -1',
          'st1:', 'sll t2, t1, 1', 'addu t1, t1, t2', 'sll t1, t1, 1', 'sll t2, s6, 3', 'sll t3, s6, 4', 'addu t2, t2, t3', 'addu t1, t1, t2',
          'lui t5, 0x8008', 'addiu t5, t5, -12208', 'addu t5, t5, t1', f'sw t5, {LY}(sp)', f'sw t7, {LK}(sp)', f'sw zero, {LI}(sp)',
          'st2:', f'lw t9, {LI}(sp)', 'lui t8, 0x8008', 'sll t0, t9, 2', 'addu t0, t0, t8', 'lh a2, -12136(t0)', 'lh a3, -12134(t0)',
          'sll t0, t9, 1', 'addu t0, t0, t8', 'lh t0, -12216(t0)', 'move a0, s0', 'move a1, s7', 'jal 0x8005CC78', 'sw t0, 0x10(sp)',
          'move s7, v0',
          f'lw t9, {LI}(sp)', f'lw t5, {LY}(sp)', 'sll t0, t9, 1', 'addu t5, t5, t0', 'lh t1, 0(t5)', f'lw t7, {LK}(sp)', 'addiu t0, zero, 5',
          'bne t7, t0, st3', 'nop', 'addiu t1, zero, 10',
          'st3:', 'sll t0, t1, 3', 'addu t1, t1, t0', 'sw t1, 0x10(sp)', 'addiu t0, zero, 1', 'sw t0, 0x14(sp)',
          'lui t8, 0x8008', 'sll t0, t9, 3', 'addu t0, t0, t8', 'addiu t0, t0, -12124', 'sw t0, 0x18(sp)',
          'sll t0, t9, 2', 'addu t0, t0, t8', 'lh a2, -12136(t0)', 'lh a3, -12134(t0)', 'move a0, s0', 'jal 0x8005C6F4', 'move a1, s7',
          'move s7, v0', f'lw t9, {LI}(sp)', 'nop', 'addiu t9, t9, 1', f'sw t9, {LI}(sp)', 'slti t0, t9, 3', 'bnez t0, st2', 'nop',
          # TOP / BOTTOM, indication du motif (TYPE-1..3, MAX)
          f'lw t0, {SIDE}(sp)', 'nop', 'bnez t0, tb1', 'nop'] + text(lab['s_top'], TX - 4 * 3, TY, 1) + ['j tb2', 'nop', 'tb1:'] + text(lab['s_bot'], TX - 4 * 6, TY, 1)
    S += ['tb2:', f'lw t7, {LK}(sp)', 'addiu t0, zero, 4', 'beq t7, t0, pad', 'nop', 'beqz t7, pad', 'nop'] + text(lab['s_hint'], HX, HY)
    # ---- fin de l'image, manette
    S += ['pad:', 'lui at, 0x8006', 'sw s7, -29172(at)', 'jal 0x8005BFD0', 'move a0, s0',
          'lui t0, 0x8005', 'lw t0, 0x7420(t0)', 'addiu t1, zero, 3', 'bne t0, t1, pd1', 'addiu t1, zero, 1', 'bne s1, t1, pd1', 'lui t0, 0x8008',
          'lhu t1, -11896(t0)', 'lhu t2, -11904(t0)', 'lhu t3, -11900(t0)', 'sh t1, -11898(t0)', 'sh t2, -11906(t0)', 'sh t3, -11902(t0)',
          'pd1:', 'lui t0, 0x8008', 'lhu s7, -11898(t0)', 'lhu t9, -11902(t0)', 'addu t0, sp, s2', f'lbu t7, {ROWS}(t0)',
          'andi t1, s7, 0x40', 'beqz t1, pd2', 'andi t1, s7, 0x30',
          # X : planche et motif dans les cases de travail, drapeau MAX, 1
          'sll t1, s6, 2', 'bnez t7, px1', 'addiu t2, zero, 23', f'lw t3, {CTY}(sp)', 'j pxw', 'addu t1, t1, t3',
          'px1:', 'addiu t0, zero, 5', 'bne t7, t0, px2', 'addiu t0, zero, 4', 'srlv t3, fp, s6', 'andi t3, t3, 1', 'addiu t3, t3, 2', 'addu t1, t1, t3',
          f'lw t2, {M}(sp)', 'j pxw', 'nop',
          'px2:', 'addu t1, t1, t7', 'addiu t1, t1, -1', 'bne t7, t0, px3', 'addiu t2, s6, 18', 'j pxw', 'nop',
          'px3:', f'lw t2, {K}(sp)', 'sll t3, s6, 2', 'addu t2, t2, t3', 'sll t3, s6, 1', 'addu t2, t2, t3',
          'pxw:', 'sh t1, 0(s4)', 'sh t2, 0(s5)', f'lw t0, {FLB}(sp)', 'xori t1, t7, 5', 'beqz t0, px9', 'sltiu t1, t1, 1', 'sw t1, 0(t0)',
          'px9:'] + sound(4) + ['j out', 'addiu v0, zero, 1',
          'pd2:', 'beqz t1, pd3', 'nop'] + sound(5) + ['j out', 'move v0, zero',
          # Haut / Bas (répétition) : ligne
          'pd3:', 'andi t1, t9, 0x1000', 'beqz t1, pd4', 'andi t1, t9, 0x4000', 'addiu s2, s2, -1', 'bgez s2, pdm', 'nop', 'addiu s2, s3, -1', 'j pdm', 'nop',
          'pd4:', 'beqz t1, pd5', 'nop', 'addiu s2, s2, 1', 'slt t1, s2, s3', 'bnez t1, pdm', 'nop', 'move s2, zero',
          'pdm:'] + sound(1) + ['j frame', 'nop',
          # Gauche / Droite : groupe (style), en gardant le genre de la ligne
          'pd5:', 'andi t1, s7, 0xA000', 'beqz t1, pd7', f'lw t2, {HI}(sp)', f'lw t3, {LO}(sp)', 'nop', 'subu t0, t2, t3', 'slti t0, t0, 2',
          'bnez t0, pd7', 'andi t1, s7, 0x2000', 'beqz t1, pd6', 'addiu s6, s6, -1', 'addiu s6, s6, 2',
          'pd6:', 'slt t0, s6, t3', 'beqz t0, pd6b', 'nop', 'addiu s6, t2, -1',
          'pd6b:', 'slt t0, s6, t2', 'bnez t0, pd6c', 'nop', 'move s6, t3',
          'pd6c:', 'jal mkrows', 'sw t7, 0x10(sp)', 'jal findk', 'lw a0, 0x10(sp)'] + sound(2) + ['j frame', 'nop',
          # L1 / R1 : motif (TYPE-1..3 : K sur 6 ; MAX : M sur 21)
          'pd7:', 'andi t1, s7, 0x000C', 'beqz t1, frame', 'addiu t2, zero, 6', f'addiu t3, sp, {K}', 'addiu t0, zero, 5', 'bne t7, t0, pd8', 'nop',
          'addiu t2, zero, 21', f'addiu t3, sp, {M}', 'j pd9', 'nop',
          'pd8:', 'beqz t7, frame', 'addiu t0, zero, 4', 'beq t7, t0, frame', 'nop',
          'pd9:', 'lw t0, 0(t3)', 'andi t1, s7, 0x0008', 'beqz t1, pda', 'addiu t0, t0, -1', 'addiu t0, t0, 2',
          'pda:', 'bgez t0, pdb', 'nop', 'addiu t0, t2, -1',
          'pdb:', 'slt t1, t0, t2', 'bnez t1, pdc', 'nop', 'move t0, zero',
          'pdc:', 'sw t0, 0(t3)'] + sound(3) + ['j frame', 'nop',
          # ra d'abord : `jr ra` juste après `lw ra` lirait l'ancien ra (délai de chargement du R3000)
          'out:', f'lw ra, {SAVE + 36}(sp)'] + [f'lw {r}, {SAVE + 4 * i}(sp)' for i, r in enumerate('s0 s1 s2 s3 s4 s5 s6 s7 fp'.split())] + ['jr ra', f'addiu sp, sp, {FR}']
    return S


BR = {'b', 'beq', 'bne', 'beqz', 'bnez', 'blez', 'bgtz', 'bltz', 'bgez', 'j', 'jal', 'jr'}


def ranges():
    """trous libres de [DEAD[0], DATA) : mots consécutifs hors PROTECT"""
    out = []; a = DEAD[0]
    while a < DATA:
        if a in PROTECT: a += 4; continue
        b = a
        while b < DATA and b not in PROTECT: b += 4
        out.append((a, b)); a = b
    return out


def place(src):
    """pose le code dans les trous ; un `j` + `nop` relie deux morceaux, jamais entre un saut et son créneau"""
    units = []; pend = []; i = 0
    lines = [l for l in src if l.strip()]
    while i < len(lines):
        l = lines[i]
        if l.endswith(':'): pend.append(l); i += 1; continue
        u = [l]
        if l.split()[0] in BR: u.append(lines[i + 1]); i += 1
        assert not u[-1].endswith(':'), l
        units.append((pend, u)); pend = []; i += 1
    R = ranges(); ri = 0; pc = R[0][0]; chunks = [(pc, [])]; n = 0
    for k, (lab, u) in enumerate(units):
        last = k == len(units) - 1
        while pc + 4 * (len(u) + (0 if last else 2)) > R[ri][1]:
            ri += 1; pc = R[ri][0]; chunks[-1][1].extend([f'j {pc:#x}', 'nop']); chunks.append((pc, []))
        chunks[-1][1].extend(lab + u); pc += 4 * len(u); n += len(u)
    # étiquettes : une passe à blanc par morceau (les adresses ne dépendent pas des étiquettes)
    labels = {}
    for org, ch in chunks:
        _, lb = asm([x if x.endswith(':') else 'nop' for x in ch], org); labels.update({k: v for k, v in lb.items()})
    return chunks, labels


def code(lab):
    chunks, labels = place(source(lab))
    syms = dict(lab); syms.update(labels)
    out = []
    for org, ch in chunks:
        c, _ = asm(ch, org, syms); out += c
    for a, _ in out: assert a not in PROTECT and DEAD[0] <= a < DATA, hex(a)
    return out, syms


def ops(disc):
    d = disc.read_file(MS)
    w = lambda a: struct.unpack_from('<I', d, a - OVL)[0]
    assert w(CALL1) == CALL1_ORIG and w(CALL2) == CALL2_ORIG and w(CALL1 + 4) == 0x02002821 and w(CALL2 + 4) == 0x02002821
    assert w(SPECIAL_SITE) == SPECIAL_ORIG and w(MAXB_SITE) == MAXB_ORIG
    db, lab = data()
    c, l = code(lab)
    assert DATA + len(db) <= DATA_END
    out = [['w', MS, a - OVL, w(a), n] for a, n in c]
    out += [['w', MS, DATA + i - OVL, w(DATA + i), struct.unpack_from('<I', db, i)[0]] for i in range(0, len(db), 4)]
    out.append(['w', MS, CALL1 - OVL, CALL1_ORIG, (3 << 26) | ((l['blist'] >> 2) & 0x3ffffff)])
    out.append(['w', MS, CALL2 - OVL, CALL2_ORIG, 0x24020001])
    return out


if __name__ == '__main__':
    db, lab = data(); c, l = code(lab)
    print(len(c), 'mots', 'données', len(db), {k: hex(l[k]) for k in ('blist', 'frame', 'pad', 'stats')}, 'trous', len(ranges()))
