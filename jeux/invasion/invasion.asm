; SPDX-License-Identifier: EUPL-1.2
; Invasion, jeu de tir spatial pour le Squale, sur cartouche. Règles des jeux d'envahisseurs de 1978 ; code, dessins et sons originaux.
; Écran : le champ de jeu fait 224 points de large, de 16 à 239 ; y vers le haut. Le jeu compte en pas de 60 par seconde : six pas pour cinq images.

        INCLUDE "../../build/titre.inc"
EF      EQU $F000               ; EF9365 : état et commande
CTRL1   EQU $F001
CTRL2   EQU $F002
CSIZE   EQU $F003
DELTAX  EQU $F005
DELTAY  EQU $F007
XH      EQU $F008
XL      EQU $F009
YH      EQU $F00A
YL      EQU $F00B
REG1    EQU $F010
CLAVA   EQU $F044               ; clavier : lignes
CLAVAC  EQU $F045
CLAVB   EQU $F046               ; rangées
CLAVBC  EQU $F047
CARTE   EQU $F048               ; cartouche : octet suivant
CARTEC  EQU $F049
AYREG   EQU $F060
AYVAL   EQU $F061
MONIT   EQU $F100

; couleurs pour REG1, voyant Lock éteint
BLANC   EQU $40
JAUNE   EQU $41
ROSE    EQU $42
ROUGE   EQU $43
CYAN    EQU $44
VERT    EQU $45
FOND    EQU $47                 ; noir
SOL     EQU $48                 ; gris
ABRI    EQU $49                 ; jaune sombre

NB      EQU 55
GAUCHE  EQU 18                  ; demi-tour de la flotte
DROITE  EQU 226
JMIN    EQU 32                  ; course du vaisseau
JMAX    EQU 201
YJ      EQU 32                  ; hauteur du vaisseau
YABRI   EQU 48
YBONUS  EQU 208
HAUT    EQU 216                 ; plafond du tir
YSOL    EQU 15

; ---------- variables, page 0 ----------
        ORG $0000
pos     RMB 2                   ; coin bas gauche d'un dessin
coul    RMB 1
taille  RMB 1
tmp     RMB 4
acc     RMB 1                   ; reste des soixantièmes
tictac  RMB 2                   ; pas de jeu
images  RMB 2                   ; images affichées
etat    RMB 1                   ; 0 en jeu, 1 manche gagnée, 2 fini, 3 abandon
cmde    RMB 1                   ; bit 0 gauche, 1 droite, 2 tir, 3 Échap
relache RMB 1                   ; non nul : le bouton de tir a été relâché
record  RMB 2
; propre à chaque joueur, de score à bonus_t : echange les permute
score   RMB 2                   ; décimal codé
vies    RMB 1
extra   RMB 1                   ; vie supplémentaire déjà donnée
manche  RMB 1
nenv    RMB 1                   ; envahisseurs restants
cur     RMB 2                   ; dernier déplacé
dx      RMB 1
dy      RMB 1
bord    RMB 1
refx    RMB 1                   ; colonne de gauche et rangée du bas, à peu près
refy    RMB 1
ntirs   RMB 1                   ; tirs de la manche, fait le prix du bonus
note    RMB 1
marche_t RMB 1
bonus_t RMB 2                   ; pas avant le prochain bonus
fin_j
joueurs RMB 1                   ; 0 : un seul, 1 : deux, chacun son tour
qui     RMB 1                   ; 0 ou 1, celui qui joue
eclat_t RMB 1                   ; durée de l'éclat, flotte arrêtée
eclat_p RMB 2
jx      RMB 1
mort    RMB 1
tir     RMB 1                   ; 0 rien, 1 en vol, sinon durée de l'éclat au plafond
tirx    RMB 1
tiry    RMB 1
tirv    RMB 1                   ; hauteur où le missile est peint
fente   RMB 1                   ; tir ennemi du pas : 0 à 2
bonus   RMB 1                   ; 0 absent, 1 en route, sinon durée d'affichage des points
bonusx  RMB 1
bonusd  RMB 1
hasard  RMB 2
masque  RMB 3
mptr    RMB 2
mus     RMB 15                  ; trois voies : adresse, images restantes, volume, images avant de baisser
mvoix   RMB 1
mcpt    RMB 1
retour  RMB 1                   ; bit de retour de trame, pour garder le rythme pendant le dessin
kcode   RMB 3                   ; touches : gauche, droite, tir
kechap  RMB 1
manette RMB 1
kmas    RMB 8                   ; pour chaque touche : ligne à baisser, bit à lire
tk      RMB 1
tprec   RMB 1
rang_n  RMB 1                   ; rang en cours de saisie, $FF : aucun
long    RMB 1
basy    RMB 1                   ; y sous l'image en cours de dessin
jcar    RMB 1                   ; lettre choisie à la manette, 0 : aucune
jprec   RMB 1
adr     RMB 2
relesc  RMB 1                   ; non nul : Échap a été relâché
portee  RMB 1                   ; hauteur du tir ennemi à comparer aux abris
tm      RMB 1
compte  RMB 1
compte2 RMB 1
son     RMB 12                  ; trois voies : durée, adresse, bruit
tirs    RMB 15                  ; trois tirs ennemis : actif, x, y, forme, âge
vue     RMB 1                   ; titre : 0 illustration, sinon points
duree   RMB 2
atten   RMB 1                   ; volume : 0 au plus fort, 16 muet
vrep    RMB 1
vmas    RMB 1                   ; flèches haut et bas disponibles pour le son
vaff    RMB 1                   ; images avant d'effacer le niveau
enjeu   RMB 1                   ; 0 titre, 1 partie, 2 annonce d'une manche
fois    RMB 1                   ; image en cours : tracés qui restent à faire de la même ligne
pal     RMB 2                   ; couleurs des envahisseurs du tableau
demo    RMB 1
demo_t  RMB 2
cible   RMB 2
cabri   RMB 1                   ; couleur des abris

fin_p0

        ORG $0200
env     RMB 220                 ; par envahisseur : sorte (0 mort), x, y, pose
env_fin
abris   RMB 192                 ; quatre abris de 16 lignes de 3 octets

tabsc   RMB 50                  ; cinq meilleurs scores : deux octets, puis huit lettres
bas_ram
        ORG $0400
autre   RMB 460                 ; l'autre joueur : de score à fin_j, puis env et abris

; ---------- chargement : le moniteur n'a lu que 256 octets ----------
        ORG $C100
        ORCC #$50
        LDA #0
        TFR A,DP
        LDS #$BF00
        CLR CARTEC
        CLR CARTE
        LDA #$2C                ; une impulsion par lecture
        STA CARTEC
        LDA #$3C                ; compteur de la cartouche à zéro
        STA CLAVBC
        LDA #$34
        STA CLAVBC
        LDX #$C100
.copie  LDA CARTE
        STA ,X+
        CMPX #fin
        BNE .copie
        LDX #TITRE              ; l'image du titre suit le programme dans la cartouche
.image  LDA CARTE
        STA ,X+
        CMPX #TITREF
        BNE .image
        JMP debut
        SETDP 0

; entrée directe pour la cassette et la disquette
debut   ORCC #$50
        CLRA
        TFR A,DP
        LDS #$BF00
        LDX #0
.zero   CLR ,X+
        CMPX #$0400
        BNE .zero
        CLR CLAVAC              ; port A en sortie, port B en entrée
        LDA #$FF
        STA CLAVA
        LDA #4
        STA CLAVAC
        LDA #$30
        STA CLAVBC
        CLR CLAVB
        LDA #$34
        STA CLAVBC
        JSR silence
        JSR attente
        LDA #3                  ; plume baissée, pas d'écran cyclique
        STA CTRL1
        CLR CTRL2
        CLR XH
        CLR YH
        CLR DELTAY
        LDD #$ACE1
        STD hasard
        LDX #kdef               ; touches et scores de départ
        LDU #kcode
        LDB #5
.k      LDA ,X+
        STA ,U+
        DECB
        BNE .k
        JSR masques
        LDX #tabdef
        LDU #tabsc
.s      LDA ,X+
        STA ,U+
        CMPU #tabsc+50
        BNE .s
        LDD tabsc
        STD record

; ---------- page de titre ----------
titre   CLR qui
        JSR silence
        JSR debut_m
        CLR relache
        CLR relesc
        CLR vue
        CLR enjeu
pages
.page   LDA vue
        BEQ .image
        CMPA #1
        BEQ .points
        CMPA #3
        BEQ .cred
        LDA #$FF
        STA rang_n
        JSR page_s
        CLR duree
        CLR duree+1
        LBRA .att
.cred   LDX #CREDITS
        JSR affiche
        LDX #tcred
        JSR textes
        CLR duree
        CLR duree+1
        LBRA .att
.image  LDX #TITRE
        JSR affiche
        LDX #tillus
        JSR textes
        CLRB
        JSR invite
        CLR duree
        CLR duree+1
        BRA .att
.points JSR ecran
        LDX #ciel2
        JSR etoiles
        CLR duree
        CLR duree+1
        LDX #ttitre
        JSR textes
        LDD #BLANC*256+24
        JSR invite2
        LDB #74
        JSR listek
        LDX #ltitre
.des    LDD ,X++
        BEQ .att
        STD pos
        LDA ,X+
        STA coul
        LDU ,X++
        PSHS X
        TFR U,X
        JSR dessin
        PULS X
        BRA .des
.att    JSR trame
        JSR musique
        INC hasard+1
        JSR choix
        LDD duree
        ADDD #1
        STD duree
        CMPD #450               ; neuf secondes, puis l'autre page
        BLO .anime
        INC vue
        LDA vue
        CMPA #4
        LBEQ demontre           ; toutes les pages vues : une partie de démonstration
        LBRA .page
.anime  LDA vue
        BEQ .inv
        CMPA #1
        BNE .att
        BITB #7                 ; page des points : la soucoupe scintille
        BNE .att
        LDX #80*256+144
        STX pos
        LDA #ROUGE
        STA coul
        TFR B,A
        LSRA
        LSRA
        LSRA
        JSR peint_s
        BRA .att
.inv
        BITB #31
        BNE .att
        JSR invite
        BRA .att

; touches du titre : tirer commence, R règle, C montre les crédits, Échap sort ; il faut avoir relâché tir et Échap depuis la partie
choix   LDA #C_R
        JSR testk
        LBNE reglages
        LDA #C_1                ; le tir marche aussi
        JSR testk
        LBNE partie
        LDA #C_2
        JSR testk
        LBNE partie_a2
        LDA vue
        CMPA #3
        BEQ .ent
        LDA #C_C
        JSR testk
        BNE .cred
.ent
        JSR entrees
        LDA #1
        LDB cmde
        BITB #8
        BNE .echap
        STA relesc
.t      BITB #4
        LBNE .tir
        STA relache
.r      RTS
.cred   LDS #$BF00
        LDA #3
        STA vue
        LBRA pages
.tir    TST relache
        BEQ .r
        LBRA partie
.echap  TST relesc
        BEQ .t
        LDS #$BF00
        JSR silence
.lache  JSR entrees             ; que le moniteur ne voie pas la touche
        LDA cmde
        BNE .lache
        CLR REG1
        JMP MONIT

; ---------- illustration ----------
; image X de tools/titre.c, à partir du haut ; un tir pendant le dessin lance la partie
affiche PSHS X
        JSR noir
        PULS X
        LDD ,X++
        STA basy
        STB portee
        LDD #$FF00
        STD tmp                 ; y, x
.ligne  LDA portee
        STA fois
.encore PSHS X
.l      LDB ,X+
        TFR B,A
        LSRA
        LSRA
        LSRA
        LSRA
        ANDB #15
        CMPB #15
        BNE .c
        LDB ,X+
.c      PSHS A
        TST enjeu               ; en partie : ni musique ni touches
        BNE .meme
        LDA EF
        ANDA #2
        CMPA retour
        BEQ .meme
        STA retour
        TSTA
        BEQ .meme
        PSHS B,X
        JSR musique
        JSR volume
        PULS B,X
.meme   PULS A
        CMPA #7
        BEQ .saut
        ORA #$40
        JSR attente
        STA REG1
        STB DELTAX
        LDA tmp+1
        STA XL
        LDA tmp
        STA YL
        LDA #$18
        STA EF
.saut   ADDB tmp+1
        INCB
        STB tmp+1
        BNE .l
        PULS U                  ; début de la ligne
        TST enjeu
        BNE .bas
        PSHS X,U
        JSR choix
        PULS X,U
.bas    DEC tmp
        DEC fois
        BEQ .finie
        LEAX ,U
        LBRA .encore
.finie  LDA tmp
        CMPA basy
        LBNE .ligne
        RTS

; l'invite clignote, selon B
invite  LDA #BLANC
        BITB #32
        BEQ .c
        INCA                    ; JAUNE
.c      LDB #17
; en couleur A, à la hauteur B
invite2 JSR attente
        STA REG1
        STB YL
        LDA #11
        STA XL
        LDA #$11
        STA CSIZE
        LDX #tinvite
        JMP textes2

; ---------- partie ----------
partie_a2 LDB #1
        BRA parties
partie  CLRB
parties STB joueurs
        CLR demo
partie2 LDS #$BF00              ; appelée depuis le titre, à toute profondeur
        LDA #1
        STA enjeu
        JSR silence
        CLR qui
        JSR vierge
        JSR echange
        BSR vierge
        CLR qui
nouvelle JSR annonce
        JSR prepare
        TST demo
        BEQ jeu
        LDX #tdemo
        JSR textes
jeu     JSR trame
        LDA acc
        ADDA #6
.pas    SUBA #5
        BCS .fini
        STA acc
        JSR pas
        TST etat
        BNE sortie
        LDA acc
        BRA .pas
.fini   ADDA #5
        STA acc
        BRA jeu

sortie  JSR silence
        LDA etat
        CMPA #1
        BNE .perdu
        INC manche
        LDB #60
        JSR pause
        BRA nouvelle
.perdu  CMPA #3
        BEQ .titre
        TST demo
        BNE .titre
        CMPA #4                 ; à deux, une vie perdue : au tour de l'autre
        BEQ .tour
        LDX #tfin
        JSR textes
        LDB #200
        JSR pause
        CLR vies                ; ils sont peut-être arrivés en bas
        TST joueurs
        BEQ .seul
.tour   TST nenv                ; le dernier ennemi est parti avec lui
        BNE .e
        INC manche
.e      JSR echange
        TST vies
        BNE nouvelle
        JSR echange
        TST vies
        BNE nouvelle
        JSR classe              ; finis tous les deux
        JSR echange
.seul   JSR classe
.titre  JMP titre

vierge  LDD #0
        STD score
        STA extra
        STA manche
        STA nenv
        LDA #3
        STA vies
        RTS

; l'autre joueur prend la place
echange LDA qui
        EORA #1
        STA qui
        LDY #autre
        LDX #score
        LDB #fin_j-score
        BSR .s
        LDX #env                ; env et abris, 412 octets
        LDB #206
        BSR .s
        LDB #206
.s      LDA ,X
        PSHS A
        LDA ,Y
        STA ,X+
        PULS A
        STA ,Y+
        DECB
        BNE .s
        RTS

pause   PSHS B
.a      JSR trame
        DEC ,S
        BNE .a
        PULS B,PC

; un pas de jeu
pas     LDD tictac
        ADDD #1
        STD tictac
        JSR sons
        JSR entrees
        TST demo
        BEQ .vrai
        JSR robot
.vrai   LDA cmde
        BITA #8
        BEQ .joue
        LDA #3
        STA etat
        RTS
.joue   TST mort
        LBNE mourir
        JSR joueur
        JSR tirer
        JSR ennemi
        TST mort
        BNE .r
        JSR flotte
        JSR leurre
        JSR marche
        TST nenv
        BNE .r
        TST eclat_t
        BNE .r
        LDA #1
        STA etat
.r      RTS

; ---------- démonstration ----------
demontre LDA #1
        STA demo
        CLR joueurs
        LDD #2700               ; 45 secondes au plus
        STD demo_t
        LDD #env
        STD cible
        LBRA partie2

; remplace les commandes ; tirer lance une vraie partie, toute autre touche ramène au titre
robot   LDA cmde
        BITA #4
        LBNE partie
        TSTA
        BNE .fin
        CLR CLAVA               ; toutes les lignes à la fois
        LDA CLAVB
        COMA
        BNE .fin
        LDD demo_t
        SUBD #1
        STD demo_t
        BNE .suite
.fin    LDA #8
        STA cmde
        RTS
.suite  LDX #tirs               ; éviter un tir proche
        LDB #3
.t      TST ,X
        BEQ .s
        LDA 2,X
        CMPA #80
        BHS .s
        CMPA #28
        BLO .s
        LDA 1,X
        SUBA jx
        ADDA #4
        CMPA #22
        BHI .s
        CMPA #11
        BLO .fuitd
        LDA jx
        CMPA #38
        BLO .droite
        BRA .gauche
.fuitd  LDA jx
        CMPA #195
        BHI .gauche
        BRA .droite
.s      LEAX 5,X
        DECB
        BNE .t
        LDU cible
        TST ,U
        BEQ .choisir
        LDA 2,U                 ; où sera-t-il quand le tir arrivera
        SUBA #40
        LSRA
        LSRA
        CLRB
.q      SUBA nenv
        BCS .q2
        ADDB dx
        BRA .q
.q2     ADDB 1,U
        DECB
        CMPB #JMIN
        BHS .q3
        LDB #JMIN
.q3     CMPB #JMAX
        BLS .q4
        LDB #JMAX
.q4     STB tk
        LDA jx
        SUBA tk
        ADDA #2
        CMPA #4
        BLS .feu
        LDA jx
        CMPA tk
        BLO .droite
.gauche LDA #1
        BRA .va
.droite LDA #2
.va     STA cmde
        RTS
.feu    TST tir
        BNE .r
        TST relache
        BEQ .r
        LDA #4
        STA cmde
.choisir LDA hasard             ; un vivant au hasard
        ANDA #63
        CMPA #NB
        BLO .c1
        SUBA #32
.c1     LDB #4
        MUL
        ADDD #env
        TFR D,U
        LDB #NB
.c2     TST ,U
        BNE .c4
        LEAU 4,U
        CMPU #env_fin
        BNE .c3
        LDU #env
.c3     DECB
        BNE .c2
.c4     STU cible
.r      RTS

; ---------- tableaux : quatre décors, l'un après l'autre ----------
; par tableau : paysage, ciel, nom, couleur du sol, des abris, puis des trois sortes d'envahisseurs. Jamais la couleur de leurs yeux : drone ROSE, robot ROUGE, cyclope JAUNE
tableaux FDB LUNE,CIEL_LUNE,tlune
        FCB SOL,ABRI,CYAN,JAUNE,ROSE
        FDB MARS,CIEL_MARS,tmars
        FCB $4B,$4C,JAUNE,VERT,CYAN
        FDB SATURNE,CIEL_SATURNE,tsaturne
        FCB $4C,ABRI,VERT,CYAN,ROSE
        FDB ESPACE,CIEL_ESPACE,tespace
        FCB $4E,$4D,JAUNE,ROSE,VERT
; U = tableau de la manche
tableau LDA manche
        ANDA #3
        LDB #11
        MUL
        ADDD #tableaux
        TFR D,U
        RTS

; le paysage, le numéro et le nom, une seconde et demie ; tirer passe
annonce LDA #2
        STA enjeu
        CLR relache
        BSR tableau
        PSHS U
        LDX ,U
        JSR affiche
        TST joueurs
        BEQ .seul
        LDX #tjou2
        JSR textes
        LDB qui
        INCB
        BSR chiffre
.seul
        LDX #tmanche
        JSR textes
        LDB manche              ; à partir de 1, sur un ou deux chiffres
        INCB
        CLRA
.d      CMPB #10
        BLO .u
        SUBB #10
        INCA
        CMPA #10
        BNE .d
        CLRA
        BRA .d
.u      TSTA
        BEQ .un
        PSHS B
        TFR A,B
        BSR chiffre
        PULS B
.un     BSR chiffre
        PULS U
        LDX 4,U
        JSR textes
        LDX #s_man
        LDA #1
        JSR lance
        LDB #75
.a      PSHS B
        JSR trame
        JSR sons
        JSR entrees
        PULS B
        LDA cmde
        BITA #4
        BNE .tir
        LDA #1
        STA relache
        BRA .s
.tir    TST demo
        LBNE partie
        TST relache
        BNE .f
.s      DECB
        BNE .a
.f      LDA #1
        STA enjeu
        JMP silence

; B, un chiffre, à la suite du texte
chiffre ADDB #'0
        JSR attente
        STB EF
        RTS

; JOUEUR et son numéro en D, petites lettres
nomme   STD pos
        LDA #CYAN
        STA coul
        LDX #tjoueur
        JSR ecrit
        LDA qui
        ADDA #'1
        JMP carac

; ---------- mise en place d'une manche, ou reprise de celle du joueur ----------
prepare JSR tableau
        LEAX 8,U
        STX pal
        PSHS U
        LDX 2,U
        JSR affiche
        PULS U
        LDA 6,U
        STA coul
        LDA 7,U
        STA cabri
        JSR ligne_sol
        CLR etat
        CLR mort
        CLR tir
        CLR bonus
        CLR eclat_t
        CLR fente
        CLR relache
        LDX #tirs
        LDB #15
.t      CLR ,X+
        DECB
        BNE .t
        LDX #ttete
        JSR textes
        TST joueurs
        BEQ .seul
        LDD #24*256+244         ; à la place de SCORE
        BSR nomme
        LDD #116*256+4          ; en bas, le score de l'autre
        STD pos
        LDA #SOL
        STA coul
        LDA #'J
        JSR carac
        LDA #'2
        SUBA qui
        JSR carac
        LDA #32
        JSR carac
        LDX #autre
        LDB #4
        JSR nombre
.seul   JSR montre
        JSR montrec
        JSR montrev
        TST nenv
        BNE .peint
        CLR ntirs
        CLR bord
        CLR dy
        CLR note
        LDA #40
        STA refx
        STA marche_t
        LDA #2
        STA dx
        LDD #1536
        STD bonus_t
        LDA #NB
        STA nenv
; abris
        LDX #abris
        LDB #4
.ab     PSHS B
        LDU #abri_p
        LDB #48
.ab2    LDA ,U+
        STA ,X+
        DECB
        BNE .ab2
        PULS B
        DECB
        BNE .ab
; flotte
        LDB manche
        CMPB #9
        BLO .m
.m9     SUBB #8                 ; les manches suivantes reprennent à la deuxième hauteur
        CMPB #9
        BHS .m9
.m      LDX #hauteurs
        ABX
        LDB ,X
        STB tmp+1
        STB refy
        LDU #env
        LDX #sortes
.rang   LDA #40
        STA tmp
        LDB #11
.col    LDA ,X
        STA ,U
        LDA tmp
        STA 1,U
        ADDA #16
        STA tmp
        LDA tmp+1
        STA 2,U
        CLR 3,U
        LEAU 4,U
        DECB
        BNE .col
        LDA tmp+1
        ADDA #16
        STA tmp+1
        LEAX 1,X
        CMPX #sortes+5
        BNE .rang
        LDU #env-4
        STU cur
; tout montrer
.peint  LDU #env
.trace  TST ,U
        BEQ .mort
        JSR dessenv
.mort   LEAU 4,U
        CMPU #env_fin
        BNE .trace
        JSR attente             ; les abris, point par point, avec leurs trous
        LDA cabri
        STA REG1
        LDX #abris
        LDA #48
.abri   STA pos
        LDB #YABRI
        STB pos+1
.ligne  LDA pos
        STA tmp
        LDB #3
.octet  PSHS B
        LDA ,X+
        LDB #8
.bit    ASLA
        BCC .vide
        PSHS A
        JSR attente
        LDA tmp
        STA XL
        LDA pos+1
        STA YL
        LDA #$80
        STA EF
        PULS A
.vide   INC tmp
        DECB
        BNE .bit
        PULS B
        DECB
        BNE .octet
        INC pos+1
        LDA pos+1
        CMPA #YABRI+16
        BNE .ligne
        LDA pos
        ADDA #45
        CMPA #48+180
        BNE .abri
place   LDA #JMIN                ; le vaisseau, à gauche
        STA jx
dessj   LDA #VERT
        STA coul
        LDA jx
        LDB #YJ
        STD pos
        LDX #vaisseau
        JMP dessin

sortes  FCB 1,1,2,2,3
hauteurs FCB 120,96,80,72,72,72,64,64,64

; ---------- vaisseau ----------
joueur  LDA cmde
        BITA #1
        BEQ .dr
        LDB jx
        CMPB #JMIN
        BLS .tir
        DECB
        BRA .va
.dr     BITA #2
        BEQ .tir
        LDB jx
        CMPB #JMAX
        BHS .tir
        INCB
.va     PSHS B
        LDA jx
        LDB #YJ
        JSR efface16
        PULS B
        STB jx
        JSR dessj
.tir    LDA cmde
        BITA #4
        BNE .feu
        LDA #1
        STA relache
        RTS
.feu    TST relache
        BEQ .r
        TST tir
        BNE .r
        CLR relache
        INC tir
        INC ntirs
        LDA jx
        ADDA #7
        LDB #YJ+11
        STD tirx
        LDX #s_tir
        LDA #1
        JSR lance
        JSR trait
.r      RTS

; le missile : pointe en tiry + 3 ; peint en tiry, ou effacé là où il était, trait par trait
trait   LDA tiry
        STA tirv
        LDA #BLANC
        LDB #ROUGE
        BRA traitb
gomme   LDA #FOND
        TFR A,B
traitb  PSHS B
        STA coul
        LDA tirx
        DECA
        LDB tirv
        SUBB #3
        STD pos
        LDX #missile
        JSR dessin
        PULS A
        STA coul
        LDX #reacteur
        JMP dessin

; ---------- tir du vaisseau ----------
tirer   LDA tir
        BEQ .r
        CMPA #1
        BEQ .vole
        DECA                    ; éclat au plafond
        STA tir
        CMPA #1
        BNE .r
        CLR tir
        LDA tirx
        SUBA #3
        LDB #HAUT
        JMP efface12
.r      RTS
; les calculs d'abord : effacé puis repeint aussitôt, le missile ne clignote pas
.vole   LDB tiry
        ADDB #4
        STB tiry
        CMPB #HAUT
        BLO .plus
        JSR gomme
        LDA #12
        STA tir
        LDA #ROSE
        STA coul
        LDA tirx
        SUBA #3
        LDB #HAUT
        STD pos
        LDX #plafond
        JMP dessin
.plus   CMPB #YABRI+16
        BHS .haut
        JSR touche_abri
        BCS .haut
        CLR tir
        JMP gomme
.haut   TST bonus
        BEQ .env
        LDA bonus
        CMPA #1
        BNE .env
        LDB tiry
        CMPB #YBONUS-3
        BLO .env
        CMPB #YBONUS+8
        BHS .env
        LDA tirx
        SUBA bonusx
        INCA
        CMPA #18
        BHS .env
        CLR tir
        JSR gomme
        JMP gagne
.env    LDU #env
.b      LDA ,U
        BEQ .n
        LDA tirx
        SUBA 1,U
        INCA
        CMPA #14                ; les ailettes touchent aussi
        BHS .n
        LDB tiry
        ADDB #3
        SUBB 2,U
        CMPB #11
        BLO .mort
.n      LEAU 4,U
        CMPU #env_fin
        BNE .b
        JSR gomme
        JMP trait
.mort   CLR tir
        JSR gomme
        JSR finieclat           ; un éclat encore affiché
        LDA ,U
        CLR ,U
        DEC nenv
        LDX #prix
        LDB A,X
        CLRA
        JSR marque
        LDD 1,U
        STD eclat_p
        JSR efface12
        LDA #JAUNE
        STA coul
        LDD eclat_p
        STD pos
        LDX #eclat
        JSR dessin
        LDA #16
        STA eclat_t
        LDX #s_mort
        LDA #1
        JMP lance

prix    FCB 0,$10,$20,$30

finieclat TST eclat_t
        BEQ .r
        CLR eclat_t
        LDD eclat_p
        JMP efface12
.r      RTS

; ---------- flotte : un envahisseur par pas ----------
flotte  TST eclat_t
        BEQ .libre
        DEC eclat_t
        BNE .r
        LDD eclat_p
        JMP efface12
.r      RTS
.libre  TST nenv
        BEQ .r
        LDU cur
.suiv   LEAU 4,U
        CMPU #env_fin
        BLO .v
        BSR passe
        LDU #env
.v      LDA ,U
        BEQ .suiv
        STU cur
        LDD 1,U
        JSR efface12
        LDD 1,U
        ADDA dx
        ADDB dy
        STD 1,U
        COM 3,U
        TST dx                  ; seulement le bord vers lequel il va : le dernier recule moins qu'il n'avance
        BMI .gau
        CMPA #DROITE
        BLO .dedans
        BRA .bord
.gau    CMPA #GAUCHE
        BHI .dedans
.bord   INC bord
.dedans CMPB #YJ
        BHI .abri
        LDA #2                  ; ils sont en bas : fini, quel que soit le nombre de vies
        STA etat
.abri   LDB 2,U
        CMPB #YABRI+16
        BHS dessenv
        JSR rase
        LDD 1,U
        JSR efface12
dessenv LDA 1,U
        LDB 2,U
        STD pos
        LDB ,U
        LDX pal
        DECB
        LDA B,X
        INCB
        STA coul
        ASLB
        ASLB
        TST 3,U
        BEQ .p
        ADDB #2
.p      LDX #poses-4
        LDX B,X
        JMP dessin

passe   LDA dx
        TST bord
        BEQ .droit
        CLR bord
        NEGA
        LDB #-8
        BRA .met
.droit  CLRB
.met    STB dy
        ADDB refy
        STB refy
        LDB nenv
        CMPB #1
        BNE .nb
        TSTA                    ; le dernier : trois à droite, deux à gauche
        BMI .g
        LDA #3
        BRA .nb
.g      LDA #-2
.nb     STA dx
        ADDA refx
        STA refx
        RTS

poses   FDB drone1,drone2,robot1,robot2,cyclope1,cyclope2

; ---------- tirs ennemis : un des trois à chaque pas ----------
ennemi  LDB fente
        INCB
        CMPB #3
        BLO .f
        CLRB
.f      STB fente
        LDA #5
        MUL
        LDU #tirs
        LEAU D,U
        LDA ,U
        LBEQ .essai
        JSR ote
        INC 4,U                 ; âge, sans dépasser 255
        BNE .age
        DEC 4,U
.age    LDD 1,U
        SUBB #4
        LDA nenv
        CMPA #9
        BHS .lent
        DECB
.lent   STB 2,U
        LDA #5
        STA portee
        COM 3,U
        CMPB #YSOL+1
        BHS .air
        CLR ,U                  ; le sol reste entier
        RTS
.air    CMPB #YJ+7              ; le vaisseau ?
        BHI .abri
        LDA 1,U
        INCA
        SUBA jx
        CMPA #16
        BHS .abri
        CMPB #YJ-6
        BLO .abri
        CLR ,U
        LDA #110
        STA mort
        LDX #s_fin
        LDA #2
        JMP lance
.abri   CMPB #YABRI+16
        BHS .tir
        CMPB #YABRI-4
        BLO .tir
        LDA 1,U                 ; ses trois colonnes
        STD tmp+2
        LDA #3
        STA compte2
.trois  LDA portee
        JSR abrin
        BCS .rate
        CLR ,U
        RTS
.rate   LDA 2,U
        STA tmp+3
        INC tmp+2
        DEC compte2
        BNE .trois
.tir    LDA tir                 ; rencontre avec le tir du vaisseau
        CMPA #1
        BNE .montre
        LDA 1,U
        INCA
        SUBA tirx
        INCA
        CMPA #3
        BHS .montre
        LDB tiry
        ADDB #3
        SUBB 2,U
        CMPB #11
        BHS .montre
        CLR ,U
        CLR tir
        JMP gomme
.montre LDA #BLANC
        LBRA peint
.r      RTS
; partir ? les deux autres doivent être assez vieux
.essai  LDX #tirs
        LDB #3
        STB compte
        JSR cadence
.vieux  LDA ,X
        BEQ .ok
        CMPB 4,X
        BHI .r
.ok     LEAX 5,X
        DEC compte
        BNE .vieux
        LDA nenv
        BEQ .r
        LDB fente
        BEQ .vise
        CMPB #1
        BNE .troi
        CMPA #1                 ; le dernier envahisseur n'a pas cette arme
        BEQ .r
        BRA .sort
.troi   TST bonus               ; ni celle-ci pendant le bonus
        BNE .r
.sort   JSR alea
        TFR A,B
.mod    CMPB #11
        BLO .col
        SUBB #11
        BRA .mod
.vise   LDA jx
        ADDA #8
        SUBA refx
        BCC .d
        CLRA
.d      LSRA
        LSRA
        LSRA
        LSRA
        CMPA #10
        BLS .b
        LDA #10
.b      TFR A,B
.col    ASLB
        ASLB
        LDX #env
        ABX
        LDB #5
.bas    LDA ,X
        BNE .feu
        LEAX 44,X
        DECB
        BNE .bas
        RTS
.feu    LDD 1,X
        ADDA #5
        SUBB #8
        CMPB #YJ+8
        BLO .r2
        STD 1,U
        LDA #1
        STA ,U
        CLR 3,U
        CLR 4,U
        LDB #8                  ; il peut naître dans un abri
        STB portee
        LDB 2,U
        LBRA .abri
.r2     RTS
; le tir U : l'efface trait par trait, sans toucher à ce qu'il frôle, ou le peint en A
ote     LDA #FOND
peint   STA coul
        LDD 1,U
        STD pos
        TFR U,D
        SUBD #tirs              ; 0, 5 ou 10
        LDA #0
.k      SUBB #5
        BCS .q
        ADDA #4
        BRA .k
.q      TST 3,U
        BEQ .p
        ADDA #2
.p      LDX #formes
        LDX A,X
        JMP dessin
formes  FDB tir0a,tir0b,tir1a,tir1b,tir2a,tir2b

; âge minimal des autres tirs, dans B, selon le score
cadence LDD score
        CMPD #$0200
        BHI .a
        LDB #48
        RTS
.a      CMPD #$1000
        BHI .b
        LDB #16
        RTS
.b      CMPD #$2000
        BHI .c
        LDB #11
        RTS
.c      CMPD #$3000
        BHI .d
        LDB #8
        RTS
.d      LDB #7
        RTS

; hasard : A, 16 bits à décalage
alea    LDD hasard
        LSRA
        RORB
        BCC .a
        EORA #$B4
.a      STD hasard
        EORA tictac+1
        RTS

; ---------- mort du vaisseau ----------
mourir  LDA mort
        DECA
        STA mort
        BEQ .fini
        CMPA #109
        BNE .anime
        LDU #tirs               ; tout s'arrête, les tirs disparaissent
.t      LDA ,U
        BEQ .n
        CLR ,U
        JSR ote
.n      LEAU 5,U
        CMPU #tirs+15
        BNE .t
        LDA tir
        CMPA #1
        BNE .m
        CLR tir
        JSR gomme
.m      LDA mort
.anime  CMPA #20
        BEQ .vide
        BLO .r
        BITA #7
        BNE .r
        BITA #8
        PSHS CC
        LDA jx
        LDB #YJ
        JSR efface16
        LDA #ROUGE
        STA coul
        LDA jx
        LDB #YJ
        STD pos
        LDX #mort1
        PULS CC
        BEQ .d
        LDX #mort2
.d      JMP dessin
.vide   LDA jx
        LDB #YJ
        JMP efface16
.r      RTS
.fini   DEC vies
        JSR montrev
        LDA #2
        TST vies
        BEQ .etat
        TST joueurs
        BEQ .encore
        LDA #4
.etat   STA etat
        RTS
.encore CLR relache
        JMP place

; ---------- bonus ----------
leurre  LDA bonus
        BNE .la
        LDA refy                ; pas avant la première descente
        CMPA #120
        BHS .r
        LDD bonus_t
        SUBD #1
        STD bonus_t
        BNE .r
        LDD #1536
        STD bonus_t
        LDA nenv
        CMPA #8
        BLO .r
        TST tirs+10             ; pas en même temps que la troisième arme
        BEQ .part
        LDD #1
        STD bonus_t
        RTS
.part   LDA #1
        STA bonus
        LDB #2
        LDA #18
        PSHS A
        LDA ntirs               ; le nombre de tirs décide du côté
        BITA #1
        PULS A
        BEQ .c
        NEGB
        LDA #222
.c      STA bonusx
        STB bonusd
        LDX #s_bonus
        LDA #2
        JSR lance
        BRA .trace
.r      RTS
.la     CMPA #1
        LBNE .prix
        LDA fente               ; deux points tous les trois pas
        BNE .r
        LDA bonusx
        LDB #YBONUS
        JSR efface16
        LDA bonusx
        ADDA bonusd
        STA bonusx
        CMPA #18
        LBLO .part2
        CMPA #222
        LBHI .part2
.trace  LDA #ROUGE
        STA coul
        LDA bonusx
        LDB #YBONUS
        STD pos
        LSRA                    ; ses lumières défilent
        LSRA
        JMP peint_s
.part2  CLR bonus
        LDA #2
        JMP coupe
.prix   DECA
        STA bonus
        CMPA #1
        LBNE .r
        CLR bonus
        LDA bonusx
        LDB #YBONUS
        LDX #$0A44              ; 20 points de large au moins : deux pavés
        JSR efface16
        LDA bonusx
        ADDA #8
        LDB #YBONUS
        JMP efface16

; soucoupe en pos, lumières selon A
peint_s ANDA #3
        ASLA
        LDX #lumieres
        LDX A,X
        JMP dessin
lumieres FDB soucoupe0,soucoupe1,soucoupe2,soucoupe3

gagne   LDA bonusx
        LDB #YBONUS
        JSR efface16
        LDA #60
        STA bonus
        LDB ntirs
.mod    CMPB #15
        BLO .m
        SUBB #15
        BRA .mod
.m      LDX #cadeaux
        ASLB
        ABX
        LDD ,X
        STD tmp+2
        JSR marque
        LDD tmp+2
        LDX #tmp+2
        LDA bonusx
        LDB #YBONUS
        STD pos
        LDA #ROUGE
        STA coul
        LDB #3                  ; trois chiffres
        JSR nombre
        LDX #s_gagne
        LDA #2
        JMP lance
; 300 points au 23e tir, puis tous les quinze
cadeaux FDB $0100,$0050,$0050,$0100,$0150,$0100,$0100,$0050,$0300,$0100,$0100,$0100,$0050,$0150,$0100

; ---------- abris ----------
; colonne A : C = 1 hors des abris ; sinon X = octet de la ligne du bas, B = masque
colonne SUBA #48
        BCS .hors
        LDX #abris
.c      CMPA #22
        BLO .la
        LEAX 48,X
        SUBA #45
        BCS .hors
        CMPX #abris+192
        BNE .c
.hors   ORCC #1
        RTS
.la     TFR A,B
        LSRB
        LSRB
        LSRB
        ABX
        ANDA #7
        LDB #$80
.m      DECA
        BMI .f
        LSRB
        BRA .m
.f      ANDCC #$FE
        RTS

; point A, B : C = 0 si plein, avec X et tm = masque
point   CMPB #YABRI
        BLO .non
        CMPB #YABRI+16
        BHS .non
        PSHS B
        BSR colonne
        STB tm
        PULS B
        BCS .non
        SUBB #YABRI
        PSHS B
        ASLB
        ADDB ,S+
        ABX
        LDB ,X
        ANDB tm
        BEQ .non
        ANDCC #$FE
        RTS
.non    ORCC #1
        RTS

; tir du vaisseau sur un abri
touche_abri LDD tirx            ; ses trois colonnes, quatre points sous la pointe
        DECA
        STD tmp+2
        LDA #3
        STA compte2
.k      LDA #4
        BSR abrin
        BCC .r
        LDA tiry
        STA tmp+3
        INC tmp+2
        DEC compte2
        BNE .k
        ORCC #1
.r      RTS
; à partir de tmp+2, tmp+3 vers le haut : C = 0 si touché, le trou est fait
; A points
abrin   STA compte
.p      LDD tmp+2
        BSR point
        BCC trou
        INC tmp+3
        DEC compte
        BNE .p
        ORCC #1
        RTS

; trou de 8 x 8 autour de tmp+2, tmp+3
trou    LDD tmp+2
        SUBA #3
        SUBB #3
        STD tmp
        LDX #forme
        STX mptr
        LDA #8
        STA compte
.lg     LDX mptr
        LDA ,X+
        STX mptr
        STA masque
        LDA tmp
        STA masque+1
.b      ASL masque
        BCC .n
        LDA masque+1
        LDB tmp+1
        BSR point
        BCS .n
        LDB tm
        COMB
        ANDB ,X
        STB ,X
        LDA masque+1
        LDB tmp+1
        JSR attente
        STA XL
        STB YL
        LDA #FOND
        STA REG1
        LDA #$80                ; un seul point
        STA EF
.n      INC masque+1
        TST masque
        BNE .b
        INC tmp+1
        DEC compte
        LBNE .lg
        ANDCC #$FE
        RTS
forme   FCB $24,$99,$5A,$3C,$7E,$3D,$5A,$91

; un envahisseur, U, passe sur un abri : 12 colonnes, 8 lignes
rase    CLR masque
        CLR masque+1
        CLR masque+2
        LDD #0
        STD mptr
        LDA 1,U
        STA tmp
        LDA #12
        STA compte
.c      LDA tmp
        JSR colonne
        BCS .n
        PSHS B
        TFR X,D                 ; abri et octet dans la ligne
        SUBD #abris
        PSHS A
        CLRA
        STA tmp+1
        PULS A
.d      CMPB #48
        BLO .e
        SUBB #48
        INC tmp+1
        BRA .d
.e      LDX #masque
        ABX
        PULS B
        ORB ,X
        STB ,X
        LDA #48
        LDB tmp+1
        MUL
        ADDD #abris
        STD mptr
.n      INC tmp
        DEC compte
        BNE .c
        LDX mptr
        BEQ .r
        LDB 2,U
        LDA #8
        STA compte
.l      CMPB #YABRI
        BLO .s
        CMPB #YABRI+16
        BHS .s
        PSHS B,X
        SUBB #YABRI
        PSHS B
        ASLB
        ADDB ,S+
        ABX
        LDA masque
        COMA
        ANDA ,X
        STA ,X
        LDA masque+1
        COMA
        ANDA 1,X
        STA 1,X
        LDA masque+2
        COMA
        ANDA 2,X
        STA 2,X
        PULS B,X
.s      INCB
        DEC compte
        BNE .l
.r      RTS

; ---------- affichage ----------
attente PSHS A
        LDA #4
.a      BITA EF
        BEQ .a
        PULS A,PC

noir    CLR vaff
        JSR attente
        LDA #FOND
        STA REG1
        LDA #$0C
        STA EF
        JMP attente

ecran   BSR noir                ; puis le sol et les étoiles
        LDA #SOL
        STA coul
        BSR ligne_sol
        LDX #ciel
        BRA etoiles
ligne_sol JSR attente
        LDA #16
        STA XL
        LDA #YSOL
        STA YL
        LDA coul
        STA REG1
        LDA #223
        STA DELTAX
        LDA #$18
        STA EF
        RTS
; étoiles : suite de x, y ; 0, 0 termine. En jeu, seulement là où rien ne passe
etoiles JSR attente
        LDA #SOL
        STA REG1
.e      LDD ,X++
        BEQ .f
        JSR attente
        STA XL
        STB YL
        LDA #$80
        STA EF
        BRA .e
.f      JMP attente

; dessin X, en pos, couleur coul
dessin  JSR attente
        LDA coul
        STA REG1
.l      LDA #4
.a      BITA EF
        BEQ .a
        LDD ,X++
        BMI .f
        ADDD pos
        STA XL
        STB YL
        LDD ,X++
        STA DELTAX
        STB EF
        BRA .l
.f      CMPA #$FE               ; change de couleur
        BNE .r
        STB REG1
        BRA .l
.r      RTS

; pavés de fond en D : 12 ou 16 points de large, 8 de haut
efface12 PSHS A
        LDA #$32
        BRA efface
efface16 PSHS A
        LDA #$42
efface  JSR attente
        STA CSIZE
        LDA #FOND
        STA REG1
        PULS A
        STA XL
        STB YL
        LDA #$0B
        STA EF
        RTS

; suite de textes : x, y, taille, couleur, caractères, 0 ; $FF termine
textes  LDA ,X+
        CMPA #$FF
        LBEQ texte_f
        JSR attente
        STA XL
        LDA ,X+
        STA YL
        LDA ,X+
        STA CSIZE
        LDA ,X+
        STA REG1
textes2      LDA ,X+
        BEQ textes
        JSR attente
        STA EF
        BRA textes2
texte_f RTS

; B derniers chiffres du nombre décimal codé en X, en pos, couleur coul ; efface dessous
nombre  STB compte
        LDD ,X
        STD tmp
.d      LDA #4
        SUBA compte             ; rang du chiffre, 0 à gauche
        TFR A,B
        LSRA
        LDX #tmp
        LDA A,X
        BITB #1
        BNE .bas
        LSRA
        LSRA
        LSRA
        LSRA
.bas    ANDA #15
        ADDA #'0
        BSR carac
        DEC compte
        BNE .d
        RTS

; caractère A en pos, couleur coul, fond effacé ; avance ; garde X et U
carac   PSHS A
        JSR attente
        LDA #$11
        STA CSIZE
        LDD pos
        STA XL
        STB YL
        LDA #FOND
        STA REG1
        LDA #$0A
        STA EF
        JSR attente
        LDA pos
        STA XL
        ADDA #6
        STA pos
        LDA coul
        STA REG1
        PULS A
        STA EF
        RTS
; efface jusqu'à la colonne B
blancs  PSHS B
.l      LDA pos
        CMPA ,S
        BHS .f
        LDA #32
        JSR carac
        BRA .l
.f      PULS B,PC
; texte X, terminé par 0
ecrit   LDA ,X+
        BEQ .f
        BSR carac
        BRA ecrit
.f      RTS

montre  LDX #score
        LDD #30*256+234
        BRA quatre
montrec LDX #record
        LDD #196*256+234
quatre  STD pos
        LDA #BLANC
        STA coul
        LDB #4
        LBRA nombre

montrev LDA #16                 ; vies restantes : chiffre, puis un vaisseau par vie
        LDB #3
.e      PSHS D
        JSR efface16
        PULS D
        ADDA #16
        CMPA #112
        BNE .e
        JSR attente
        LDA #18
        STA XL
        LDA #4
        STA YL
        LDA #$11
        STA CSIZE
        LDA #BLANC
        STA REG1
        LDA vies
        ADDA #'0
        STA EF
        LDA #VERT
        STA coul
        LDB vies
        STB compte
        LDD #30*256+5
.p      DEC compte
        BMI .r
        STD pos
        PSHS D
        LDX #petit
        JSR dessin
        PULS D
        ADDA #14
        BRA .p
.r      RTS

; ajoute D, décimal codé, au score
marque  EXG A,B
        ADDA score+1
        DAA
        STA score+1
        TFR B,A
        ADCA score
        DAA
        STA score
        JSR montre
        LDD score
        CMPD record
        BLS .v
        TST demo                ; la démonstration ne bat pas de record
        BNE .v
        STD record
        PSHS U
        JSR montrec
        PULS U
.v      TST extra
        BNE .r
        LDD score
        CMPD #$1500
        BLO .r
        INC extra
        INC vies
        JSR montrev
        LDX #s_vie
        LDA #2
        JMP lance
.r      RTS

; attend le début du retour de trame
trame   LDA #2
.a      BITA EF
        BNE .a
.b      BITA EF
        BEQ .b
        LDD images
        ADDD #1
        STD images
; flèches haut et bas : le volume
volume  TST vaff
        BEQ .v
        DEC vaff
        BNE .v
        LDX #tnom_j             ; remet ce que le niveau cachait
        TST enjeu
        BNE .rem
        LDX #tvide
.rem    BSR coin
.v      LDA #$7F
        STA CLAVA
        LDB CLAVB
        COMB
        ANDB vmas
        BNE .app
        CLR vrep
.r      RTS
.app    TST vrep
        BEQ .go
        DEC vrep
        RTS
.go     LDA #9
        STA vrep
        LDA atten
        BITB #1
        BNE .plus
        CMPA #16
        BHS .aff
        ADDA #2
        BRA .met
.plus   TSTA
        BEQ .aff
        SUBA #2
.met    STA atten
.aff    LDA enjeu
        CMPA #2                 ; pas sur le paysage
        BEQ .r
        TSTA
        BNE .mon
        LDA vue
        CMPA #3                 ; pas sur l'image des crédits
        BEQ .r
.mon    LDA #50
        STA vaff
        LDX #tson
        BSR coin
        LDA #16
        SUBA atten
        LSRA
        ADDA #'0
        LDX pos
        PSHS X
        LDB #224
        STB pos
        LDB #4
        STB pos+1
        LDB coul
        PSHS B
        LDB #SOL
        STB coul
        JSR carac
        PULS B
        STB coul
        PULS X
        STX pos
        RTS
; texte X en bas à droite, sans changer pos ni coul
coin    LDD pos
        PSHS D
        LDA coul
        PSHS A
        LDD #188*256+4
        STD pos
        LDA #SOL
        STA coul
        JSR ecrit
        PULS A
        STA coul
        PULS D
        STD pos
        RTS
tnom_j  FCC "INVASION",0
tson    FCC "SON :   ",0
tvide   FCC "        ",0

; ---------- commandes : touches réglées, et manette 1 si elle est active ----------
entrees PSHS X
        CLR cmde
        LDX #kmas
        LDB #1
.l      LDA ,X+
        STA CLAVA
        LDA CLAVB
        COMA
        ANDA ,X+
        BEQ .n
        TFR B,A
        ORA cmde
        STA cmde
.n      ASLB
        CMPB #16
        BNE .l
        PULS X
        BSR baton
        BITB #2
        BEQ .m2
        LDA cmde
        ORA #1
        STA cmde
.m2     BITB #1
        BEQ .m3
        LDA cmde
        ORA #2
        STA cmde
.m3     TSTB
        BPL .r
        LDA cmde
        ORA #4
        STA cmde
.r      RTS

; prépare kmas d'après kcode
masques LDD #$8107              ; une flèche choisie pour jouer ne règle plus le son
        LDX #kcode
.f      CMPB ,X
        BNE .f2
        ANDA #$80
.f2     PSHS A
        LDA ,X+
        CMPA #7*8+7
        PULS A
        BNE .f3
        ANDA #1
.f3     CMPX #kcode+3
        BNE .f
        STA vmas
        LDX #kcode
        LDU #kmas
.l      LDA ,X
        ANDA #7
        LDY #bits
        LDA A,Y
        COMA
        LDB ,X+
        LSRB
        LSRB
        LSRB
        LDB B,Y
        STD ,U++
        CMPX #kechap+1
        BNE .l
        RTS

; manette dans B, 0 si elle est coupée
baton   CLRB
        TST manette
        BEQ .r
        LDA #14
        BSR .lit
        TST qui
        BEQ .r
        PSHS B
        INCA
        BSR .lit
        ORB ,S+
.r      RTS
.lit    STA AYREG
        LDB AYVAL
        COMB
        ANDB #$8F
        RTS

; touche A = rangée (PB) * 8 + ligne (PA) : Z = 0 si elle est enfoncée
testk   PSHS X
        TFR A,B
        ANDA #7
        LDX #bits
        LDA A,X
        COMA
        STA CLAVA
        LSRB
        LSRB
        LSRB
        LDB B,X
        LDA CLAVB
        COMA
        STA tk
        ANDB tk
        PULS X,PC
bits    FCB 1,2,4,8,16,32,64,128

; première touche enfoncée dans A, ou $FF ; appui : seulement quand elle change
clavier CLRB
.l      LDX #bits
        LDA B,X
        COMA
        STA CLAVA
        LDA CLAVB
        COMA
        BNE .la
        INCB
        CMPB #8
        BNE .l
        LDA #$FF
        RTS
.la     STB tk
        CLRB
.r      LSRA
        BCS .f
        ADDB #8
        BRA .r
.f      ADDB tk
        TFR B,A
        RTS
appui   BSR clavier
        CMPA tprec
        BEQ .non
        STA tprec
        RTS
.non    LDA #$FF
        RTS

ligne   STA CLAVA
        LDB CLAVB
        COMB
        RTS

; ---------- sons ----------
; Effet : suite de durée, volume (bit 7 : bruit), période sur deux octets ; durée 0 : fin ; $FF : reprendre à l'adresse qui suit
silence LDX #son
        LDB #12
.z      CLR ,X+
        DECB
        BNE .z
        LDD #$0800
        BSR ay
        LDD #$0900
        BSR ay
        LDD #$0A00
        BSR ay
        LDD #$0738
ay      STA AYREG
        STB AYVAL
        RTS
ayv     SUBB atten              ; volume B sur la voie A - 8
        BHI ay
        CLRB
        BRA ay

lance   LDB #4                  ; effet X sur la voie A
        MUL
        ADDD #son
        PSHS U
        TFR D,U
        LDA #1
        STA ,U
        STX 1,U
        PULS U,PC
coupe   LDX #rien
        BRA lance

sons    LDU #son
        CLRB
.v      PSHS B
        LDA ,U
        BEQ .n
        DEC ,U
        BNE .n
        LDX 1,U
.lit    LDA ,X
        BEQ .fin
        CMPA #$FF
        BNE .joue
        LDX 1,X
        BRA .lit
.joue   STA ,U
        LEAY 4,X
        STY 1,U
        LDA ,S                  ; période
        ASLA
        LDB 3,X
        BSR ay
        INCA
        LDB 2,X
        BSR ay
        LDB 1,X
        STB 3,U
        ANDB #15
        LDA ,S
        ADDA #8
        BSR ayv
        TST 1,X
        BPL .n
        LDB 3,X
        LDA #6
        BSR ay
        BRA .n
.fin    LDA ,S
        ADDA #8
        CLRB
        BSR ay
        CLR 3,U
.n      LEAU 4,U
        PULS B
        INCB
        CMPB #3
        BNE .v
        LDB #$38                ; mélangeur : son partout, ou bruit seul sur la voie qui le demande
        TST son+3
        BPL .b
        EORB #$09
.b      TST son+7
        BPL .c
        EORB #$12
.c      TST son+11
        BPL .m
        EORB #$24
.m      LDA #7
        JMP ay

; la marche : quatre notes graves, de plus en plus serrées
marche  TST eclat_t
        BNE .r
        DEC marche_t
        BNE .r
        LDX #tempo
        LDA nenv
.c      CMPA ,X++
        BLO .c
        LDA -1,X
        STA marche_t
        LDB note
        INCB
        ANDB #3
        STB note
        ASLB
        LDX #notes
        LDX B,X
        CLRA
        JMP lance
.r      RTS
; envahisseurs restants au moins, pas entre deux notes
tempo   FCB 50,52,43,46,36,39,28,34,22,28,17,24,13,21,10,19,8,16,7,14,6,13,5,12,4,11,3,9,2,7,0,5
notes   FDB n1,n2,n3,n4
n1      FCB 5,13,$06,$92,0
n2      FCB 5,13,$07,$5D,0
n3      FCB 5,13,$07,$C4,0
n4      FCB 5,13,$08,$B8,0
rien    FCB 0
s_tir   FCB 1,12,0,60,1,12,0,70,1,11,0,82,1,11,0,96,1,10,0,112,1,9,0,130,2,8,0,150,2,6,0,175,2,4,0,200,0
s_mort  FCB 2,$8D,0,10,2,14,1,$40,2,$8C,0,16,2,12,2,$00,2,$8A,0,22,2,9,2,$C0,2,$86,0,28,0
s_fin   FCB 6,$8F,0,12,6,$8F,0,18,8,$8E,0,24,8,$8D,0,31,10,$8B,0,26,10,$89,0,31,12,$87,0,31,14,$84,0,31,0
s_bonus FCB 3,8,0,180,3,8,0,160,3,8,0,142,3,8,0,160,$FF
        FDB s_bonus
s_gagne FCB 4,12,0,200,4,12,0,150,4,12,0,100,4,12,0,200,4,12,0,150,4,12,0,100,8,9,0,75,0
s_man   FCB 6,12,1,$A2,6,12,1,$3A,6,12,1,$17,14,12,0,209,0
s_vie   FCB 5,13,0,209,5,13,0,166,5,13,0,139,12,13,0,104,0

; ---------- réglages ----------
C_ECHAP EQU 2*8+1
C_RET   EQU 2*8+7
C_SUPP  EQU 1*8+6
C_R     EQU 1*8+3
C_C     EQU 7*8+3
C_1     EQU 3*8+1
C_2     EQU 3*8+2
kdef    FCB 5*8+7,6*8+7,4*8+4,C_ECHAP,1 ; flèches gauche et droite, espace, manette active

reglages LDS #$BF00
        CLR vue
        LDA #C_R
        STA tprec
        JSR ecran
        LDX #treg
        JSR textes
.refait JSR masques
        LDB #160                ; seulement les lignes qui changent : une touche tapée vite n'est pas perdue
        JSR listek
        LDD #68*256+118
        STD pos
        LDX #tnon
        TST manette
        BEQ .n
        LDX #toui
.n      JSR ecrit
        LDD #38*256+60          ; efface l'invite
        STD pos
        LDB #218
        JSR blancs
.att    JSR trame
        JSR musique
        JSR appui
        CMPA #C_ECHAP
        BEQ .fin
        CMPA #C_RET
        BEQ .fin
        CMPA #3*8+3             ; 4
        BEQ .man
        CLRB
        CMPA #3*8+1             ; 1
        BEQ .change
        INCB
        CMPA #3*8+2             ; 2
        BEQ .change
        INCB
        CMPA #2*8+2             ; 3
        BNE .att
.change STB rang_n
        CLR vmas                ; les flèches aussi peuvent être choisies
        LDX #tappuie
        JSR textes
.attk   JSR trame
        JSR musique
        JSR appui
        CMPA #$FF
        BEQ .attk
        CMPA #C_ECHAP
        BEQ .refait
        CMPA #C_R               ; réservées au titre
        BEQ .attk
        CMPA #C_C
        BEQ .attk
        CMPA #C_1
        BEQ .attk
        CMPA #C_2
        BEQ .attk
        LDX #kcode              ; déjà prise : les deux s'échangent
        LDB rang_n
        LDB B,X
        STB tk
        LDB #3
.e      CMPA ,X+
        BNE .e2
        PSHS A
        LDA tk
        STA -1,X
        PULS A
.e2     DECB
        BNE .e
        LDX #kcode
        LDB rang_n
        STA B,X
        LBRA .refait
.man    LDA manette
        EORA #1
        STA manette
        LBRA .refait
.fin    JMP titre

; les trois touches, à partir de la hauteur B, 14 points par ligne
listek  STB adr+1
        LDA #VERT
        STA coul
        CLR long
.l      LDA #68
        LDB adr+1
        STD pos
        LDB long
        ASLB
        LDX #actions
        LDX B,X
        BSR ecrit2
        LDX #kcode
        LDB long
        LDA B,X
        LDX #lettres
        LDA A,X
        CMPA #8
        BHS .c
        ASLA
        LDX #speciales
        LDX A,X
        BSR ecrit2
        BRA .n
.c      JSR carac
.n      LDB #218
        JSR blancs
        LDB adr+1
        SUBB #14
        STB adr+1
        INC long
        LDA long
        CMPA #3
        BNE .l
        RTS
ecrit2  JMP ecrit
actions FDB tgau,tdro,ttir
tgau    FCC "GAUCHE  : ",0
tdro    FCC "DROITE  : ",0
ttir    FCC "TIR     : ",0
speciales FDB s_rien,s_haut,s_bas,s_gau,s_dro,s_sup,s_ret,s_esp
s_rien  FCC "TOUCHE SANS NOM",0
s_haut  FCC "FLECHE HAUT",0
s_bas   FCC "FLECHE BAS",0
s_gau   FCC "FLECHE GAUCHE",0
s_dro   FCC "FLECHE DROITE",0
s_sup   FCC "SUPPR",0
s_ret   FCC "RET",0
s_esp   FCC "ESPACE",0
; par rangée puis ligne ; moins de 8 : touche nommée dans speciales
lettres FCB 0,0
        FCC "ETYIP"
        FCB 1,0
        FCC "AZRUO"
        FCB 5
        FCC ";"
        FCB 0,0
        FCC "35690"
        FCB 6,0
        FCC "12478:-"
        FCB 0,0
        FCC "XV"
        FCB 7
        FCC ",."
        FCB 0,0,0
        FCC "SFHKL"
        FCB 3,0,0
        FCC "QDGJM"
        FCB 4,0,0
        FCC "WCBN/"
        FCB 2

; ---------- meilleurs scores ----------
tabdef  FDB $1000
        FCC "CYCLOPE "
        FDB $0800
        FCC "ROBOT   "
        FDB $0600
        FCC "DRONE   "
        FDB $0400
        FCC "PILOTE  "
        FDB $0200
        FCC "RECRUE  "

; range le score de la partie s'il entre dans le tableau, puis demande le nom
classe  CLR enjeu
        LDX #tabsc
        CLRB
.c      LDU ,X
        CMPU score
        BLO .la                 ; à égalité, le plus ancien reste devant
        LEAX 10,X
        INCB
        CMPB #5
        BNE .c
        RTS
.la     STB rang_n
        STX adr
        LDU #tabsc+50           ; décale les suivants
.d      LEAU -1,U
        CMPU adr
        BLO .d2
        CMPU #tabsc+10
        BLO .d2
        LDA -10,U
        STA ,U
        BRA .d
.d2     LDX adr
        LDD score
        STD ,X++
        STX adr                 ; le nom
        LDB #8
        LDA #32
.v      STA ,X+
        DECB
        BNE .v
        CLR long
        CLR jcar
        LDA #$FF
        STA jprec
        JSR debut_m
        JSR page_s
        LDX #tnom
        JSR textes
        TST joueurs
        BEQ .cl
        LDD #103*256+24
        JSR nomme
.cl     JSR clavier
        STA tprec
.att    JSR trame
        JSR ligne_s             ; au début de l'image, et seulement si le nom a changé
        BRA .lu
.att2   JSR trame
.lu     JSR musique
        JSR baton               ; manette : haut et bas choisissent, bouton ou droite valide, gauche efface
        TFR B,A
        COMB
        ORB jprec
        COMB                    ; ce qui vient d'être enfoncé
        STA jprec
        TSTB
        BEQ .clav
        BITB #2
        BNE .efface
        BITB #8
        BNE .plus
        BITB #4
        BNE .moins
        LDA jcar
        BNE .ajoute
        TST long
        BEQ .att2
        BRA .fini
.plus   LDA jcar
        INCA
        CMPA #'A
        BHS .p2
        LDA #'A
.p2     CMPA #'Z
        BLS .p3
        CLRA
.p3     STA jcar
        BRA .att
.moins  LDA jcar
        BNE .m2
        LDA #'Z+1
.m2     DECA
        CMPA #'A
        BHS .p3
        CLRA
        BRA .p3
.clav   JSR appui
        CMPA #$FF
        BEQ .att2
        CMPA #C_RET
        BEQ .ret
        CMPA #C_ECHAP
        BEQ .ret
        CMPA #C_SUPP
        BEQ .efface
        LDX #lettres
        LDA A,X
        CMPA #7
        BNE .l2
        LDA #32
        TST long                ; pas d'espace au début : le tir est peut-être encore tenu
        BEQ .att2
.l2     CMPA #8
        BLO .att2
.ajoute LDB long
        CMPB #8
        BHS .att
        LDX adr
        STA B,X
        INC long
        CLR jcar
        JMP .att
.efface CLR jcar
        LDB long
        BEQ .ea
        DECB
        STB long
        LDX adr
        LDA #32
        STA B,X
.ea     JMP .att
.ret    LDA jcar                ; une lettre choisie mais pas validée compte
        BEQ .fini
        LDB long
        CMPB #8
        BHS .fini
        LDX adr
        STA B,X
        INC long
.fini   CLR jcar
        TST long
        BNE .r
        LDX #anonyme
        LDU adr
        LDB #8
.a      LDA ,X+
        STA ,U+
        DECB
        BNE .a
.r      RTS
anonyme FCC "ANONYME "

; page des scores
page_s  JSR ecran
        LDX #ciel2
        JSR etoiles
        LDX #tscores
        JSR textes
        CLRA
.l      PSHS A
        BSR ligne_r
        PULS A
        INCA
        CMPA #5
        BNE .l
        RTS
ligne_s LDA rang_n
; rang A : numéro, nom, score
ligne_r PSHS A
        LDB #JAUNE
        CMPA rang_n
        BEQ .j
        LDB #CYAN
.j      STB coul
        LDB #18
        MUL
        STB tk
        LDB #152
        SUBB tk
        LDA #62
        STD pos
        LDA ,S
        ADDA #'1
        JSR carac
        LDA pos
        ADDA #12
        STA pos
        LDA ,S
        LDB #10
        MUL
        ADDD #tabsc+2
        TFR D,U
        CLR tk
.n      LDB tk
        LDA B,U
        TST coul
        PSHS A
        LDA 1,S                 ; curseur sur la ligne en cours de saisie
        CMPA rang_n
        BNE .nc
        CMPB long
        BNE .nc
        LDA jcar
        BNE .cu
        LDA #'-
.cu     STA ,S
.nc     PULS A
        JSR carac
        INC tk
        LDA tk
        CMPA #8
        BNE .n
        LDA pos
        ADDA #18
        STA pos
        LEAX -2,U
        LDB #4
        JSR nombre
        PULS A,PC

; ---------- musique du titre ----------
debut_m LDU #mus
        LDY #voix
        LDB #3
.v      LDX ,Y
        STX ,U
        LDA #1
        STA 2,U
        LEAU 5,U
        LEAY 5,Y
        DECB
        BNE .v
        RTS

; une image
musique LDU #mus
        LDY #voix
        CLR mvoix
.v      DEC 2,U
        BNE .env
        LDX ,U
.lit    LDA ,X+
        CMPA #$FE
        BNE .note
        LDX ,X
        BRA .lit
.note   PSHS A
        LDA ,X+
        STX ,U
        LDB #pas_m
        MUL
        STB 2,U
        LDA ,S
        LSRA
        LSRA
        LSRA
        LSRA
        STA mcpt                ; octave
        PULS A
        ANDA #15
        ASLA
        LDX #gamme
        LDD A,X
.oct    DEC mcpt
        BMI .per
        LSRA
        RORB
        BRA .oct
.per    PSHS A,B
        LDA mvoix
        ASLA
        LDB 1,S
        JSR ay
        INCA
        LDB ,S
        JSR ay
        PULS A,B
        LDA 2,Y
        STA 3,U
        LDA 3,Y
        STA 4,U
        BRA .vol
.env    DEC 4,U
        BNE .suiv
        LDA 3,Y
        STA 4,U
        LDA 3,U
        CMPA 4,Y
        BLS .suiv
        DECA
        STA 3,U
.vol    LDA mvoix
        ADDA #8
        LDB 3,U
        JSR ayv
.suiv   LEAU 5,U
        LEAY 5,Y
        INC mvoix
        LDA mvoix
        CMPA #3
        BNE .v
        RTS
        INCLUDE "musique.asm"

; ---------- textes ----------
tjou2   FCB 80,234,$22,CYAN
tjoueur FCC "JOUEUR ",0
        FCB $FF
tmanche FCB 80,128,$22,BLANC
        FCC "MANCHE ",0
        FCB $FF
tlune   FCB 86,104,$22,JAUNE
        FCC "LA LUNE",0
        FCB $FF
tmars   FCB 104,104,$22,JAUNE
        FCC "MARS",0
        FCB $FF
tsaturne FCB 86,104,$22,JAUNE
        FCC "SATURNE",0
        FCB $FF
tespace FCB 44,104,$22,JAUNE
        FCC "ESPACE PROFOND",0
        FCB $FF
ciel    FCB 4,210,10,171,2,138,12,96,6,61,9,28,247,222,252,187,244,150,250,113,245,74,253,39,98,240,121,228,143,245,160,232,176,226,84,226,0,0
ciel2   FCB 30,214,61,226,212,206,226,170,33,152,58,118,28,94,70,82,206,140,229,120,198,88,216,72,232,48,24,44,186,30,205,24,128,84,146,160,52,186,218,232,0,0
ttete   FCB 24,244,$11,CYAN
        FCC "SCORE",0
        FCB 190,244,$11,CYAN
        FCC "RECORD",0
        FCB 188,4,$11,SOL
        FCC "INVASION",0
        FCB $FF
tdemo   FCB 89,4,$11,JAUNE
        FCC "DEMONSTRATION",0
        FCB $FF
treg    FCB 56,206,$22,CYAN
        FCC "REGLAGES",0
        FCB 38,160,$11,JAUNE
        FCC "1",0
        FCB 38,146,$11,JAUNE
        FCC "2",0
        FCB 38,132,$11,JAUNE
        FCC "3",0
        FCB 38,118,$11,JAUNE
        FCC "4",0
        FCB 68,104,$11,VERT
        FCC "SON     : FLECHES HAUT ET BAS",0
        FCB 38,88,$11,BLANC
        FCC "TAPEZ 1, 2 OU 3 POUR CHANGER",0
        FCB 38,76,$11,BLANC
        FCC "UNE TOUCHE, 4 POUR LA MANETTE",0
        FCB 38,46,$11,BLANC
        FCC "RET : RETOUR AU TITRE",0
        FCB $FF
toui    FCC "MANETTE : ACTIVE",0
tnon    FCC "MANETTE : COUPEE",0
tappuie FCB 38,60,$11,ROSE
        FCC "APPUYEZ SUR LA NOUVELLE TOUCHE",0
        FCB $FF
tcred   FCB 32,224,$22,CYAN
        FCC "CREDITS",0
        FCB 32,196,$11,JAUNE
        FCC "FAIT PAR BENE",0
        FCB 32,180,$11,JAUNE
        FCC "A L'AIDE DE L'IA CLAUDE CODE",0
        FCB 32,160,$11,BLANC
        FCC "D'APRES LE JEU D'ARCADE DE 1978",0
        FCB 32,148,$11,BLANC
        FCC "DE T. NISHIKADO, CHEZ TAITO",0
        FCB 32,128,$11,BLANC
        FCC "POUR LE SQUALE D'APOLLO 7",0
        FCB 32,116,$11,8
        FCC "2026 - LICENCE EUPL 1.2",0
        FCB 32,96,$11,VERT
        FCC "MERCI D'AVOIR JOUE !",0
        FCB $FF
tscores FCB 32,196,$22,CYAN
        FCC "MEILLEURS SCORES",0
        FCB $FF
tnom    FCB 26,54,$11,BLANC
        FCC "BRAVO ! TAPEZ VOTRE PSEUDO, PUIS RET",0
        FCB 32,40,$11,VERT
        FCC "MANETTE : HAUT ET BAS, PUIS TIR",0
        FCB $FF
tillus  FCB 83,4,$11,SOL
        FCC "2026 - EUPL 1.2",0
        FCB $FF
tinvite FCC "1:SEUL  2:A DEUX  R:REGLAGES  C:CREDITS",0
        FCB $FF
ttitre  FCB 32,196,$44,CYAN
        FCC "INVASION",0
        FCB 77,172,$11,BLANC
        FCC "DEFENDEZ LA TERRE",0
        FCB 104,144,$11,ROUGE
        FCC "= SURPRISE",0
        FCB 104,128,$11,ROSE
        FCC "= 30 POINTS",0
        FCB 104,112,$11,JAUNE
        FCC "= 20 POINTS",0
        FCB 104,96,$11,CYAN
        FCC "= 10 POINTS",0
        FCB 83,4,$11,SOL
        FCC "2026 - EUPL 1.2",0
        FCB $FF
tfin    FCB 62,176,$22,BLANC
        FCC "TERMINE...",0
        FCB $FF
ltitre  FCB 80,144,ROUGE
        FDB soucoupe0
        FCB 82,128,ROSE
        FDB cyclope1
        FCB 82,112,JAUNE
        FDB robot1
        FCB 82,96,CYAN
        FDB drone1
        FDB 0

        INCLUDE "../../build/dessins.inc"
fin
