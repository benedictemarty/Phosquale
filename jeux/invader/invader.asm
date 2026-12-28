; SPDX-License-Identifier: EUPL-1.2
; Invader, jeu de tir spatial pour le Squale, sur cartouche. Règles des jeux d'envahisseurs de 1978 ; code, dessins et sons originaux.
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
score   RMB 2                   ; décimal codé
record  RMB 2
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
eclat_t RMB 1                   ; durée de l'éclat, flotte arrêtée
eclat_p RMB 2
jx      RMB 1
mort    RMB 1
tir     RMB 1                   ; 0 rien, 1 en vol, sinon durée de l'éclat au plafond
tirx    RMB 1
tiry    RMB 1
tirv    RMB 1                   ; hauteur où le missile est peint
ntirs   RMB 1                   ; tirs de la manche, fait le prix du bonus
fente   RMB 1                   ; tir ennemi du pas : 0 à 2
bonus   RMB 1                   ; 0 absent, 1 en route, sinon durée d'affichage des points
bonusx  RMB 1
bonusd  RMB 1
bonus_t RMB 2                   ; pas avant le prochain
note    RMB 1
marche_t RMB 1
hasard  RMB 2
masque  RMB 3
mptr    RMB 2
mus     RMB 15                  ; trois voies : adresse, images restantes, volume, images avant de baisser
mvoix   RMB 1
mcpt    RMB 1
retour  RMB 1                   ; bit de retour de trame, pour garder le rythme pendant le dessin
relesc  RMB 1                   ; non nul : Échap a été relâché
portee  RMB 1                   ; hauteur du tir ennemi à comparer aux abris
tm      RMB 1
compte  RMB 1
compte2 RMB 1
son     RMB 12                  ; trois voies : durée, adresse, bruit
tirs    RMB 15                  ; trois tirs ennemis : actif, x, y, forme, âge
vue     RMB 1                   ; titre : 0 illustration, sinon points
duree   RMB 2

fin_p0

        ORG $0200
env     RMB 220                 ; par envahisseur : sorte (0 mort), x, y, pose
env_fin
abris   RMB 192                 ; quatre abris de 16 lignes de 3 octets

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

; ---------- page de titre ----------
titre   JSR silence
        JSR debut_m
        CLR relache
        CLR relesc
        CLR vue
.page   TST vue
        BNE .points
        JSR affiche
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
        COM vue
        BRA .page
.anime  TST vue
        BNE .att
        BITB #31
        BNE .att
        JSR invite
        BRA .att

; touches du titre : tirer commence, Échap sort ; il faut les avoir relâchées depuis la partie
choix   JSR entrees
        LDA #1
        LDB cmde
        BITB #8
        BNE .echap
        STA relesc
.t      BITB #4
        LBNE .tir
        STA relache
.r      RTS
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
; image de tools/titre.c, à partir du haut ; un tir pendant le dessin lance la partie
affiche JSR noir
        LDX #TITRE
        LDD #$FF00
        STD tmp                 ; y, x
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
        LDA EF
        ANDA #2
        CMPA retour
        BEQ .meme
        STA retour
        TSTA
        BEQ .meme
        PSHS B,X
        JSR musique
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
        JSR choix
        DEC tmp
        LDA tmp
        CMPA #TITREB
        BNE .l
        LDX #tillus
        JSR textes
        CLRB

; l'invite clignote, selon B
invite  LDX #tinvite
        BITB #32
        BEQ .c
        LDX #tinvite2
.c      JMP textes

; ---------- partie ----------
partie  LDS #$BF00              ; appelée depuis le titre, à toute profondeur
        JSR silence
        LDD #0
        STD score
        STA extra
        STA manche
        LDA #3
        STA vies
nouvelle JSR prepare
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
        LDX #tfin
        JSR textes
        LDB #200
        JSR pause
.titre  JMP titre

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
        LDA cmde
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

; ---------- mise en place d'une manche ----------
prepare JSR ecran
        CLR etat
        CLR mort
        CLR tir
        CLR bonus
        CLR eclat_t
        CLR ntirs
        CLR bord
        CLR dy
        CLR note
        CLR fente
        CLR relache
        LDA #40
        STA refx
        STA marche_t
        LDA #2
        STA dx
        LDD #1536
        STD bonus_t
        LDX #tirs
        LDB #15
.t      CLR ,X+
        DECB
        BNE .t
        LDA #NB
        STA nenv
        LDX #ttete
        JSR textes
        JSR montre
        JSR montrec
        JSR montrev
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
        LDA #ABRI
        STA coul
        LDD #48*256+YABRI
.ab3    STD pos
        LDX #abri
        PSHS D
        JSR dessin
        PULS D
        ADDA #45
        CMPA #48+180
        BNE .ab3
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
        LDU #env
.trace  JSR dessenv
        LEAU 4,U
        CMPU #env_fin
        BNE .trace
        LDU #env-4
        STU cur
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
        CMPA #GAUCHE
        BLS .bord
        CMPA #DROITE
        BLO .dedans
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
        LDX #teintes
        LDA B,X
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

teintes FCB 0,CYAN,JAUNE,ROSE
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
        CLR ,U
        JMP trou_sol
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

trou_sol LDA 1,U                ; le sol garde la trace
        LDB #YSOL
        JSR attente
        STA XL
        STB YL
        LDA #FOND
        STA REG1
        LDA #2
        STA DELTAX
        LDA #$18
        STA EF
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
        TST vies
        BNE .encore
        LDA #2
        STA etat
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
        BNE .prix
        LDA fente               ; deux points tous les trois pas
        BNE .r
        LDA bonusx
        LDB #YBONUS
        JSR efface16
        LDA bonusx
        ADDA bonusd
        STA bonusx
        CMPA #18
        BLO .part2
        CMPA #222
        BHI .part2
.trace  LDA #ROUGE
        STA coul
        LDA bonusx
        LDB #YBONUS
        STD pos
        LDX #soucoupe
        JMP dessin
.part2  CLR bonus
        LDA #2
        JMP coupe
.prix   DECA
        STA bonus
        CMPA #1
        BNE .r
        CLR bonus
        LDA bonusx
        LDB #YBONUS
        LDX #$0A44              ; 20 points de large au moins : deux pavés
        JSR efface16
        LDA bonusx
        ADDA #8
        LDB #YBONUS
        JMP efface16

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

noir    JSR attente
        LDA #FOND
        STA REG1
        LDA #$0C
        STA EF
        JMP attente

ecran   BSR noir                ; puis le sol et les étoiles
        LDA #16
        STA XL
        LDA #YSOL
        STA YL
        LDA #SOL
        STA REG1
        LDA #223
        STA DELTAX
        LDA #$18
        STA EF
        LDX #ciel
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
.f      RTS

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
        BEQ .f
        JSR attente
        STA XL
        LDA ,X+
        STA YL
        LDA ,X+
        STA CSIZE
        LDA ,X+
        STA REG1
.c      LDA ,X+
        BEQ textes
        JSR attente
        STA EF
        BRA .c
.f      RTS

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
        PSHS A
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
        DEC compte
        BNE .d
        RTS

montre  LDX #score
        LDD #30*256+234
        BRA quatre
montrec LDX #record
        LDD #196*256+234
quatre  STD pos
        LDA #BLANC
        STA coul
        LDB #4
        BRA nombre

montrev LDA #16                 ; vies restantes : chiffre, puis un vaisseau par vie en réserve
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
        BEQ .r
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
        RTS

; ---------- commandes : flèches et espace, ou manette 1 ----------
entrees CLR cmde
        LDA #$7F                ; flèches
        BSR ligne
        BITB #$20
        BEQ .d
        INC cmde
.d      BITB #$40
        BEQ .e
        LDA cmde
        ORA #2
        STA cmde
.e      LDA #$EF                ; espace
        BSR ligne
        BITB #$10
        BEQ .c
        LDA cmde
        ORA #4
        STA cmde
.c      LDA #$FD                ; Échap
        BSR ligne
        BITB #4
        BEQ .m
        LDA cmde
        ORA #8
        STA cmde
.m      LDA #14
        STA AYREG
        LDB AYVAL
        COMB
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
        BSR ay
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
s_vie   FCB 5,13,0,209,5,13,0,166,5,13,0,139,12,13,0,104,0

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
        JSR ay
.suiv   LEAU 5,U
        LEAY 5,Y
        INC mvoix
        LDA mvoix
        CMPA #3
        BNE .v
        RTS
        INCLUDE "musique.asm"

; ---------- textes ----------
ciel    FCB 4,210,10,171,2,138,12,96,6,61,9,28,247,222,252,187,244,150,250,113,245,74,253,39,98,240,121,228,143,245,160,232,176,226,84,226,0,0
ciel2   FCB 30,214,61,226,212,206,226,170,33,152,58,118,28,94,70,82,206,140,229,120,198,88,216,72,232,48,24,44,186,30,205,24,128,84,146,160,52,186,218,232,0,0
ttete   FCB 24,244,$11,CYAN
        FCC "SCORE",0
        FCB 190,244,$11,CYAN
        FCC "RECORD",0
        FCB 188,4,$11,SOL
        FCC "INVADER",0
        FCB $FF
tillus  FCB 50,4,$11,SOL
        FCC "2026 PAR BMARTY - EUPL 1.2",0
        FCB $FF
tinvite FCB 68,17,$11,BLANC
        FCC "TIREZ POUR COMMENCER",0
        FCB $FF
tinvite2 FCB 68,17,$11,FOND
        FCC "TIREZ POUR COMMENCER",0
        FCB $FF
ttitre  FCB 44,196,$44,CYAN
        FCC "INVADER",0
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
        FCB 38,66,$11,VERT
        FCC "FLECHES OU MANETTE : BOUGER",0
        FCB 38,54,$11,VERT
        FCC "ESPACE OU BOUTON   : TIRER",0
        FCB 38,34,$11,BLANC
        FCC "TIREZ POUR COMMENCER",0
        FCB 16,4,$11,SOL
        FCC "2026 PAR BMARTY - EUPL 1.2",0
        FCB $FF
tfin    FCB 62,176,$22,BLANC
        FCC "TERMINE...",0
        FCB $FF
ltitre  FCB 80,144,ROUGE
        FDB soucoupe
        FCB 82,128,ROSE
        FDB cyclope1
        FCB 82,112,JAUNE
        FDB robot1
        FCB 82,96,CYAN
        FDB drone1
        FDB 0

        INCLUDE "../../build/dessins.inc"
fin
