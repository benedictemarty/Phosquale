* SPDX-License-Identifier: EUPL-1.2
* Adresses du matériel et de la RAM du système.

EFCMD   equ     $F000           ; état en lecture, commande en écriture
EFCTRL1 equ     $F001
EFCTRL2 equ     $F002
EFCSIZE equ     $F003
EFDX    equ     $F005
EFDY    equ     $F007
EFX     equ     $F008           ; 16 bits, poids fort d'abord
EFXL    equ     $F009
EFY     equ     $F00A
EFYL    equ     $F00B
EFXLP   equ     $F00C
EFYLP   equ     $F00D
REG1    equ     $F010
POINTS0 equ     $F020           ; points de colonnes 0 et 1 modulo 4
POINTS2 equ     $F030           ; colonnes 2 et 3
CLAVA   equ     $F044
CLAVB   equ     $F046
CLAVCB  equ     $F047
CARTE   equ     $F048           ; octet de la cartouche
IMPR    equ     $F04A
IMPRC   equ     $F04B
ACIAC   equ     $F050           ; état et commande
ACIAD   equ     $F051
AY      equ     $F060           ; numéro du registre, puis donnée
AYD     equ     $F061
FDC     equ     $F080           ; état et commande, piste, secteur, donnée
FDCPB   equ     $F08A
BANQUE  equ     $FFF0           ; $00 en banque 0, $80 en banque 1

* Carte de la RAM : pile, cases de l'écran, graines du remplissage, variables
RAM     equ     $E600
PILE    equ     $E6C8           ; 200 octets dessous, 64 au-dessus
ECRAN   equ     $E708           ; 25 x 40 cases : code, couleurs (texte, fond)
ECRANF  equ     ECRAN+2000      ; $EED8
CASES   equ     ECRAN+$78       ; multiple de 64 ; en 64 colonnes : 25 x 3 octets de couleurs (jeu 0, jeu 1, état), puis 25 x 64 codes
CASESF  equ     CASES+1600      ; bit 7 d'un code : jeu de couleurs de la case
GRAINES equ     $EF30           ; la pile des graines descend d'ici, et au besoin dans les cases
CHARGE  equ     $C100
DATE    equ     $EFE0
VSWI3   equ     $EFF4
VSWI    equ     $EFFC

LIGNES  equ     25
COLONNES equ    40
NFILE   equ     8               ; caractères en attente au plus

* ---- Zone de travail, sans valeur entre deux appels ----
        org     GRAINES
nn      rmb     2               ; longueur du segment sur le grand axe
pt      rmb     2               ; longueur sur le petit axe
sm      rmb     2               ; sens du grand axe, 1 ou -1
sn      rmb     2               ; sens du petit axe
mj      rmb     2               ; coordonnées courantes, grand axe et petit axe
mn      rmb     2
kk      rmb     2               ; rang du point
qq      rmb     2               ; quotient
km      rmb     2               ; multiplicateur, puis reste
echange rmb     1               ; non nul : le grand axe est vertical
arcx    rmb     2               ; rayon de départ
arcy    rmb     2
centrex rmb     2
centrey rmb     2
angle   rmb     2               ; angle à parcourir, sans signe
fait    rmb     2               ; angle parcouru
sens    rmb     1               ; signe de l'angle
cosin   rmb     2
sinu    rmb     2
acc     rmb     4               ; accumulateur de 32 bits
fa      rmb     2               ; facteurs de cumule
fb      rmb     2

* Remplissage : la même place
        org     nn
fx      rmb     1               ; point étudié
fy      rmb     1
fligne  rmb     1               ; ligne en cours ; gauche doit suivre
gauche  rmb     1
droite  rmb     1
fmax    rmb     1               ; dernière colonne à parcourir
voulu   rmb     1               ; état cherché
uni     rmb     1               ; octet de deux points égaux dont l'état est celui qu'on cherche
tasse   rmb     1               ; non nul : tasser les graines ne sert plus à rien
latch   rmb     2               ; les quatre points déjà lus : colonne ou 3, ligne ; colonne 0 : rien
avantl  rmb     1               ; dernière ligne tracée, et ses bouts
avantg  rmb     1
avantd  rmb     1
aremplir rmb    16              ; par couleur : 1 si le point est à remplir

* Texte graphique, disque et cassette : la même place
tgx     equ     nn
tgy     equ     pt
tgpas   equ     sm
tgdir   equ     sn
essais  equ     nn
fonction equ    nn+1
adresse equ     pt
delai   equ     sm
entete  equ     nn              ; début, fin, lancement d'un enregistrement
hexa    equ     mj              ; nombre en cours de frappe

* Défilement et effacement
reste   equ     nn
col40   equ     nn+1            ; colonne de points, en 40 colonnes
r1haut  equ     pt              ; REG1 sans couleur, pour le fond et pour le texte
r1fond  equ     pt+1
r1texte equ     sm              ; doit suivre r1fond
* En 64 colonnes, de plus ; mj n'est pas libre pendant un affichage (hexa)
ybas    equ     sm+1            ; sous le bas de la case
colh    equ     sn              ; toujours 0 ; colx doit suivre
colx    equ     sn+1
force   equ     nn+1            ; non nul : toute la ligne est à redessiner
voisin  equ     force           ; caractère de la case voisine
teinte0 equ     kk              ; fond et texte de chaque jeu de la ligne, pour REG1
teinte1 equ     qq
bit0    equ     km              ; nouveau bit 7 des cases de chaque jeu ; bit1 doit suivre
bit1    equ     km+1

* ---- Variables gardées ----
        org     $EF60
VARS    equ     *
reg1    rmb     1               ; copie de REG1
ligne   rmb     1               ; curseur ; colonne doit suivre
colonne rmb     1
fen0    rmb     2               ; fenêtre : première ligne et colonne, dernière ligne et colonne
fen1    rmb     2
blanc   rmb     1               ; toujours $20 ; avec couleurs : une case vide
couleurs rmb    1               ; texte (poids fort) et fond
inconnu rmb     1               ; toujours 0 : code d'une case au contenu inconnu
curseur rmb     1               ; non nul : montré
cvu     rmb     1               ; non nul : dessiné en ce moment
page    rmb     1               ; non nul : mode page
seqcode rmb     1               ; code dont on attend les paramètres
seqn    rmb     1               ; paramètres encore attendus
seqp    rmb     4
nfile   rmb     1               ; caractères à lire avant le clavier
file    rmb     NFILE
kcode   rmb     1               ; caractère du clavier en attente, 0 : aucun
kmort   rmb     1               ; accent en attente
krep    rmb     1               ; caractère à répéter
kcpt    rmb     1               ; images avant la répétition
kligne  rmb     2               ; touche tenue : adresse dans matrice, et bit
kbit    rmb     1
kvb     rmb     1               ; dernier retour de trame vu
kmod    rmb     1               ; Lock, Shift, Ctrl
matrice rmb     7               ; touches enfoncées, un octet par ligne
imprime rmb     1               ; non nul : un octet au moins est parti
unites  rmb     20
numeros rmb     4               ; numéros physiques
unite   rmb     1
piste   rmb     1               ; dernier secteur utilisé ; secteur doit suivre
secteur rmb     1
crayon  rmb     1               ; couleur courante des graphiques
trait   rmb     1
x0      rmb     2               ; départ du segment ; l'arrivée est le point courant
y0      rmb     2
px      rmb     2               ; point courant, doit suivre x0 et y0
py      rmb     2
octave  rmb     1
duree   rmb     1
style   rmb     1
tempo   rmb     1
volume  rmb     1
madr    rmb     2               ; commande M : octet montré, début de la page, demi-octet
mpage   rmb     2
mdemi   rmb     1
kdelai  rmb     1               ; cassette : attente du prochain octet, en fois deux secondes
inverse rmb     1               ; couleurs échangées, pour le curseur
rebours rmb     1               ; 256 moins le bloc suivant de la cartouche ; 0 : place inconnue, repartir du début
large   rmb     1               ; colonnes au-delà de 40 : 0 ou 24
FINVARS equ     *
