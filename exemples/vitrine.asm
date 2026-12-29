; SPDX-License-Identifier: EUPL-1.2
; Exemple 8 : cartouche de démonstration. Ce que l'EF9365 sait faire, durées mesurées par la machine elle-même.
; Les tableaux se suivent seuls ; espace ou le bouton passe au suivant.
        INCLUDE "depart.inc"

IMAGE   EQU 17472               ; cycles par image : 312 lignes de 56
HAUTY   EQU 236                 ; les objets restent entre ces lignes
BASY    EQU 14

debut   JSR prepare
encore  JSR page
        JSR flotte5
        JSR flotte10
        JSR boules
        JSR bandes
        JSR tissage
        JSR vitesse
        BRA encore

; ---------- tableau 1 : une page de petites lettres ----------
page    JSR efface
        LDA #CYAN
        STA couleur
        LDX #p_titre
        LDA #60
        LDB #238
        JSR ecris
        LDA #BLANC
        STA couleur
        LDX #p_texte            ; lignes de 64 signes au plus, finies par 0 ; 255 à la fin
        LDB #220
page1   LDA ,X
        CMPA #255
        BEQ page2
        CLRA
        JSR petit
page3   LDA ,X+                 ; ligne suivante
        BNE page3
        SUBB #8
        BRA page1
page2   LDX #600
        JMP patiente

; ---------- tableau 2 : cinq vaisseaux à chaque image ----------
flotte5 LDX #t_cinq
        JSR titre
        LDA #1
        STA pas
        LDX #sens1
        LDY #groupe1
        LDB #5
        JSR arrive
flo5_1  JSR mesure
        LDY #groupe1
        LDB #5
        JSR vole
        JSR apres
        BNE flo5_1
        RTS

; ---------- tableau 3 : deux groupes, une image sur deux chacun ----------
flotte10 LDX #t_dix
        JSR titre
        LDA #2
        STA pas
        LDX #sens2
        LDY #groupe1
        LDB #10
        JSR arrive
flo10_1 JSR mesure
        LDY #groupe1
        LDA tours
        BITA #1
        BEQ flo10_2
        LDY #groupe2
flo10_2 LDB #5
        JSR vole
        JSR apres
        BNE flo10_1
        RTS

; ---------- tableau 4 : grands sprites unis ----------
boules  LDX #t_boules
        JSR titre
        LDA #1
        STA pas
        LDD #boule
        STD dessine
        LDD #sens3
        STD listes
        LDA #256-boule_l
        STA maxx
        LDA #BASY+boule_h
        STA miny
        LDY #groupe3
        LDB #3
        JSR arrive2
boules1 JSR mesure
        LDY #groupe3
        LDB #3
        JSR vole
        JSR apres
        BNE boules1
        RTS

; prépare un groupe de vaisseaux : X = glissements, Y = groupe, B = nombre ; et le dessine
arrive  STX listes
        LDX #vaisseau
        STX dessine
        LDA #256-vaisseau_l
        STA maxx
        LDA #BASY+vaisseau_h
        STA miny
arrive2 CLR repare
        STB reste
arrive3 LDD ,Y
        LDX dessine
        JSR sprite
        LEAY 3,Y
        DEC reste
        BNE arrive3
        JSR mesure              ; part au début d'une image ; ce qui précède ne compte pas
        LDD #0
        STD maxi
        RTS

; fait avancer B objets rangés en Y : x, y du haut, sens (bit 0 à gauche, bit 1 vers le bas) ; puis en redessine un en entier
vole    STB reste
        STB nombre
        STY groupe
vole1   LDB 2,Y
        PSHS B                  ; le sens de ce pas
        LDA ,Y
        BITB #1
        BNE vole2
        ADDA pas
        CMPA maxx
        BLO vole3
        BRA vole4
vole2   SUBA pas
        CMPA pas
        BHS vole3
vole4   EORB #1                 ; au bord : l'autre sens au prochain pas
vole3   STA ,Y
        LDA 1,Y
        BITB #2
        BNE vole5
        ADDA pas
        CMPA #HAUTY-1
        BLO vole6
        BRA vole7
vole5   SUBA pas
        CMPA miny
        BHS vole6
vole7   EORB #2
vole6   STA 1,Y
        STB 2,Y
        PULS B
        ASLB
        LDX listes
        ABX
        LDX ,X
        LDD ,Y
        JSR sprite
        LEAY 3,Y
        DEC reste
        BNE vole1
        LDA tours               ; quand un chiffre s'écrit, l'image est déjà bien remplie
        ANDA #31
        CMPA #6
        BLO vole9
        LDB repare              ; les croisements trouent : un dessin entier par passage, chacun son tour
        INCB
        CMPB nombre
        BLO vole8
        CLRB
vole8   STB repare
        LDA #3
        MUL
        LDX groupe
        ABX
        LDD ,X
        LDX dessine
        JMP sprite
vole9   RTS

; ---------- tableau 5 : un seul remplissage, couleur changée pendant le balayage ----------
bandes  LDX #t_bandes
        JSR annonce
        LDA #150                ; un remplissage occupe la puce deux images : 25 par seconde
        STA duree
        CLR phase
bandes1 JSR attente
        JSR trame
        LDA phase
        INCA
        CMPA #24
        BLO bandes2
        CLRA
bandes2 STA phase
        LSRA
        LDX #arc
        LEAX A,X
        LDA ,X+
        STA REG1
        LDA #$0C
        STA EF
        LDA #2                  ; attend la première ligne
bandes3 BITA EF
        BNE bandes3
        LDY #31
        LDB #83                 ; première bande un peu plus courte : la couleur change entre deux lignes
        BRA bandes5
bandes4 LDA ,X+                 ; 6
        STA REG1                ; 5
        LDB #85                 ; 2
bandes5 DECB                    ; 2, fois 85
        BNE bandes5             ; 3
        NOP                     ; 2
        LEAY -1,Y               ; 5
        BNE bandes4             ; 3 : 448 cycles, huit lignes
        LDA ,X+
        STA REG1
        JSR bouton
        BNE bandes6
        DEC duree
        BNE bandes1
bandes6 JMP attente

; ---------- tableau 6 : la couleur change au milieu des traits ----------
tissage LDX #t_tissage
        JSR annonce
        LDA #40
        STA duree
        CLR phase
tissa1  LDA phase
        INCA
        CMPA #12
        BLO tissa2
        CLRA
tissa2  STA phase
        LDX #arc
        LEAX A,X
        STX tis_x
        CLRB
        JSR attente
        CLR DELTAY
        LDA #255
        STA DELTAX
tissa3  JSR attente
        STB YL
        CLR XL
        LDX tis_x
        LDA #$18
        STA EF
tissa4  LDA ,X+                 ; une couleur tous les 21 cycles
        STA REG1
        LDA EF
        BITA #4
        BEQ tissa4
        INCB
        BNE tissa3
        JSR bouton
        BNE tissa5
        DEC duree
        BNE tissa1
tissa5  JMP attente

; ---------- tableau 7 : traits tracés en une seconde, écran allumé puis coupé ----------
vitesse LDX #t_vitesse
        JSR entete
        LDX #v_allume
        LDD #190
        JSR ligne
        LDX #v_coupe
        LDB #174
        JSR ligne
        LDA #3
        JSR seconde
        STX v_un
        LDA #7                  ; bit 2 : écriture rapide, la puce n'affiche plus
        JSR seconde
        STX v_deux
        LDA #3
        STA CTRL1
        LDA #JAUNE
        STA couleur
        LDD v_un
        LDX #chiffres
        JSR decimal
        LDA #150
        LDB #190
        JSR petit
        LDD v_deux
        JSR decimal
        LDA #150
        LDB #174
        JSR petit
        LDX #400
        JMP patiente
ligne   LDA #BLANC
        STA couleur
        LDA #20
        JMP petit

; compte les traits de 256 points tracés en 50 images : A = valeur de CTRL1, résultat dans X
seconde JSR attente
        STA CTRL1
        CLR DELTAY
        CLR phase
        LDA #255
        STA DELTAX
        JSR trame
        LDA #50
        STA duree
        LDX #0
        LDY #arc
        CLRB
second1 LDA EF
        BITA #2                 ; compte les débuts de retour de trame
        BEQ second2
        TST phase
        BNE second3
        INC phase
        DEC duree
        BEQ second4
        BRA second3
second2 CLR phase
second3 BITA #4
        BEQ second1
        CLR XL
        TFR B,A                 ; les traits passent et repassent sur 128 lignes
        ANDA #127
        ADDA #20
        STA YL
        TFR B,A
        LSRA
        LSRA
        LSRA
        LSRA
        LDA A,Y
        STA REG1
        LDA #$18
        STA EF
        LEAX 1,X
        INCB
        BRA second1
second4 JMP attente

; ---------- mesure ----------
; attend l'image suivante et compte le temps libre, 21 cycles par tour ; retient l'image la plus chargée dans « maxi »
mesure  LDX #0
        LDA #2
mesure1 BITA EF                 ; 5
        BEQ mesure2             ; 3
        LEAX 1,X                ; 5
        BRN mesure1             ; 3
        NOP                     ; 2
        BRA mesure1             ; 3 : 21 cycles
mesure2 BITA EF
        BNE mesure3
        LEAX 1,X
        BRN mesure2
        NOP
        BRA mesure2
mesure3 TFR X,D                 ; X tours font 21 X cycles
        STD libre
        ASLB
        ROLA
        ASLB
        ROLA
        ADDD libre              ; 5
        ASLB
        ROLA
        ASLB
        ROLA
        ADDD libre              ; 21
        STD libre
        LDD #IMAGE
        SUBD libre
        BHS mesure4
        LDD #0
mesure4 CMPD maxi
        BLS mesure5
        STD maxi
mesure5 RTS

; après les tracés : un chiffre du compteur, les touches, le temps qui passe. BEQ ensuite : tableau fini
apres   JSR chiffre
        INC tours
        JSR bouton
        BNE apres1
        LDX minuteur
        LEAX -1,X
        STX minuteur
        RTS
apres1  CLRA
        RTS

; toutes les 32 images, « maxi » en décimal, un chiffre par image pour ne pas peser
chiffre LDB tours
        ANDB #31
        BNE chiff1
        LDD maxi
        LDX #chiffres
        JSR decimal
        LDD #0
        STD maxi
        RTS
chiff1  CMPB #5
        BHI chiff2
        DECB
        LDX #chiffres
        LDA B,X
        STA un_signe
        ASLB
        ASLB
        PSHS B
        JSR attente
        LDA #NOIR
        STA REG1
        PULS A                  ; x = 0, 4, 8...
        STA XL
        LDB #2
        STB YL
        LDB #$12                ; pavé de 4 x 8
        STB CSIZE
        LDB #$0B
        STB EF
        LDB #JAUNE
        STB couleur
        LDB #2
        LDX #un_signe
        JMP petit
chiff2  RTS

; D en cinq signes dans X, sans zéros de tête ; X est gardé
decimal PSHS X,Y
        LDY #dizaines
        CLR dec_z
deci1   CLR ,X
deci2   SUBD ,Y
        BLO deci3
        INC ,X
        BRA deci2
deci3   ADDD ,Y++
        PSHS D
        LDA ,X
        BNE deci4
        TST dec_z
        BNE deci4
        CMPY #dizaines+10       ; le dernier s'écrit toujours
        BEQ deci4
        LDA #32
        BRA deci5
deci4   INC dec_z
        ORA #48
deci5   STA ,X+
        PULS D
        CMPY #dizaines+10
        BNE deci1
        PULS X,Y,PC
dizaines FDB 10000,1000,100,10,1

; ---------- présentation ----------
; écran neuf, titre X en haut, ligne du compteur en bas, tout à zéro
titre   JSR entete
        LDA #BLANC
        STA couleur
        LDX #t_sur
        LDA #24
        LDB #2
        JSR petit
        LDD #0
        STD maxi
        LDA #1                  ; premier nombre dans 31 images
        STA tours
        LDX #500                ; dix secondes
        STX minuteur
        RTS

; écran neuf, titre X en haut
entete  JSR efface
        LDA #CYAN
        STA couleur
        LDA #4
        LDB #246
        JMP petit

; annonce X, seule au milieu de l'écran, deux secondes
annonce JSR efface
        LDA #CYAN
        STA couleur
        LDA #4
        LDB #130
        JSR petit
        LDX #100
; attend X images, ou le bouton
patiente JSR trame
        JSR bouton
        BNE patien1
        LEAX -1,X
        BNE patiente
patien1 RTS

; BNE ensuite : le bouton vient d'être enfoncé
bouton  JSR touches
        ANDA #T_TIR
        LDB avant
        STA avant
        COMB
        PSHS B
        ANDA ,S+
        RTS

sens1   FDB vaisseau_g0,vaisseau_g1,vaisseau_g2,vaisseau_g3
sens2   FDB vaisseau_g4,vaisseau_g5,vaisseau_g6,vaisseau_g7
sens3   FDB boule_g0,boule_g1,boule_g2,boule_g3
groupe1 FCB 10,200,0,60,100,1,110,220,2,160,60,3,210,150,0
groupe2 FCB 30,60,1,90,160,2,130,110,3,180,210,0,230,90,1
groupe3 FCB 20,200,0,100,90,3,180,150,1

; couleurs des bandes, assez répétées pour que chaque départ trouve sa suite
arc     FCB $4B,$43,$49,$41,$4D,$45,$4C,$44,$4E,$46,$4A,$42
        FCB $4B,$43,$49,$41,$4D,$45,$4C,$44,$4E,$46,$4A,$42
        FCB $4B,$43,$49,$41,$4D,$45,$4C,$44,$4E,$46,$4A,$42
        FCB $4B,$43,$49,$41,$4D,$45,$4C,$44,$4E,$46,$4A,$42

p_titre FCC "CE QUE FAIT LE SQUALE",0
p_texte FCC "CETTE PAGE EST ECRITE EN LETTRES DE 3 X 5 POINTS, 64 PAR LIGNE.",0
        FCC "LA PUCE N'EN CONNAIT QUE DE 5 X 8, 42 PAR LIGNE : CELLES-CI SONT",0
        FCC "FAITES DE TRAITS COURTS, UN SEUL OCTET CHACUN.",0
        FCC " ",0
        FCC "ABCDEFGHIJKLMNOPQRSTUVWXYZ 0123456789 +-*/=<>()[] !?.,:;'#$%&@",0
        FCC " ",0
        FCC "LES TABLEAUX QUI SUIVENT :",0
        FCC " 1. CINQ VAISSEAUX, 50 FOIS PAR SECONDE",0
        FCC " 2. DIX VAISSEAUX, 25 FOIS PAR SECONDE CHACUN",0
        FCC " 3. TROIS BOULES DE 32 X 32 POINTS, 50 FOIS PAR SECONDE",0
        FCC " 4. DES BANDES DE COULEUR EN UN SEUL REMPLISSAGE",0
        FCC " 5. DES TRAITS QUI CHANGENT DE COULEUR EN ROUTE",0
        FCC " 6. LA PUCE LANCEE A FOND, ECRAN ALLUME PUIS COUPE",0
        FCC " ",0
        FCC "LE NOMBRE EN BAS DE L'ECRAN EST MESURE PAR LA MACHINE : LE TEMPS",0
        FCC "PRIS PAR L'IMAGE LA PLUS CHARGEE, SUR 17472 CYCLES.",0
        FCC " ",0
        FCC "ESPACE OU BOUTON DE LA MANETTE : TABLEAU SUIVANT",0
        FCB 255
t_cinq  FCC "CINQ VAISSEAUX, 50 IMAGES PAR SECONDE",0
t_dix   FCC "DIX VAISSEAUX, 25 IMAGES PAR SECONDE CHACUN",0
t_boules FCC "32 X 32 POINTS : SEULS LES BORDS SONT RETRACES",0
t_bandes FCC "UN SEUL REMPLISSAGE, LA COULEUR CHANGE PENDANT LE BALAYAGE",0
t_tissage FCC "DES TRAITS DROITS, LA COULEUR CHANGE PENDANT LE TRACE",0
t_vitesse FCC "TRAITS DE 256 POINTS TRACES EN UNE SECONDE",0
v_allume FCC "ECRAN ALLUME",0
v_coupe FCC "ECRAN COUPE",0
t_sur   FCC "CYCLES SUR 17472",0

chiffres FCB 32,32,32,32,32,0
un_signe FCB 32,0
dec_z   RMB 1
pas     RMB 1
listes  RMB 2
dessine RMB 2
groupe  RMB 2
maxx    RMB 1
miny    RMB 1
nombre  RMB 1
reste   RMB 1
repare  RMB 1
tours   RMB 1
minuteur RMB 2
duree   RMB 1
phase   RMB 1
tis_x   RMB 2
maxi    RMB 2
libre   RMB 2
v_un    RMB 2
v_deux  RMB 2
avant   FCB 0
        INCLUDE "../build/exemples/vitrine.inc"
        INCLUDE "sprites.inc"
        INCLUDE "petit.inc"
        INCLUDE "outils.inc"
