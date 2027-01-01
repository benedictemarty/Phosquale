; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Éditeur de pages Vidéotex sur le Squale (épopée E20, étape 3c.1).
; Noyau G0 : une page 40x24 en RAM, curseur aux flèches, saisie de texte,
; affichage par le moniteur (SWI 01), sérialisation en flux .VDT en RAM.
; À la manière de l'éditeur de pages de la Télématic du Telestrat.
; Les attributs (couleurs, clignotement), les mosaïques G1 et les accents G2
; viennent aux étapes suivantes (E20.3c.2 et au-delà).

; ---------- cartouche ----------
CARTE   EQU $F048
CARTEC  EQU $F049
CLAVBC  EQU $F047

; ---------- page ----------
GRIDW   EQU 40          ; colonnes
GRIDH   EQU 24          ; rangées utiles (la rangée 0 de l'écran reste au moniteur)
GRID    EQU $6000       ; modèle de page : GRIDW*GRIDH octets (codes G0)
VDTBUF  EQU $6800       ; flux .VDT sérialisé (FF ... 0)

; ---------- codes moniteur (SWI 01) ----------
CLR     EQU $0C         ; efface la fenêtre, curseur en haut à gauche
POSE    EQU $01         ; 01 l c : place le curseur (l, c tels quels)
US      EQU $1F         ; 1F l c : positionnement façon Vidéotex
CURON   EQU $14
CUROFF  EQU $15

; ---------- touches ----------
KLEFT   EQU $08
KRIGHT  EQU $09
KDOWN   EQU $0A
KUP     EQU $0B
KRET    EQU $0D
KQUIT   EQU $03         ; CTRL-C : sérialise la page

        ORG $C100
; --- amorce : le moniteur charge 256 octets, on recopie la cartouche puis « debut » ---
        ORCC #$50
        CLRA
        TFR A,DP
        LDS #$BF00
        CLR CARTEC
        CLR CARTE
        LDA #$2C
        STA CARTEC
        LDA #$3C
        STA CLAVBC
        LDA #$34
        STA CLAVBC
        LDX #$C100
amorce  LDA CARTE
        STA ,X+
        CMPX #fin
        BNE amorce
        JMP debut

; ---------------------------------------------------------------------------
debut   JSR INITG               ; page vide (espaces)
        CLR CX
        CLR CY
        JSR AFFICHE             ; efface l'écran et dessine la page
        JSR POS                 ; curseur en (0,0)
        LDA #CURON
        JSR OUT
boucle  JSR GETKEY
        CMPA #KLEFT
        BEQ kleft
        CMPA #KRIGHT
        BEQ kright
        CMPA #KDOWN
        BEQ kdown
        CMPA #KUP
        BEQ kup
        CMPA #KRET
        BEQ kret
        CMPA #KQUIT
        BEQ ksave
        CMPA #$20               ; caractère imprimable G0 ?
        BLO boucle
        CMPA #$7F
        BHS boucle
        JSR PUTCH               ; écrit dans la grille, dessine, avance
        BRA boucle
kleft   LDA CX
        BEQ boucle
        DEC CX
        BRA repos
kright  LDA CX
        CMPA #GRIDW-1
        BHS boucle
        INC CX
        BRA repos
kdown   LDA CY
        CMPA #GRIDH-1
        BHS boucle
        INC CY
        BRA repos
kup     LDA CY
        BEQ boucle
        DEC CY
        BRA repos
kret    CLR CX
        LDA CY
        CMPA #GRIDH-1
        BHS repos
        INC CY
repos   JSR POS
        BRA boucle
ksave   JSR SERIAL
        BRA boucle

; --- remplit la grille d'espaces ---
INITG   LDX #GRID
        LDY #GRIDW*GRIDH
.lp     LDA #$20
        STA ,X+
        LEAY -1,Y
        BNE .lp
        RTS

; --- affiche toute la page : efface puis dessine les 24 rangées ---
AFFICHE LDA #CUROFF
        JSR OUT
        LDA #CLR
        JSR OUT
        CLR ROW
.rl     LDA #POSE               ; 01 (ROW+1) 1
        JSR OUT
        LDA ROW
        INCA
        JSR OUT
        LDA #1
        JSR OUT
        LDA ROW                 ; source = GRID + ROW*GRIDW
        LDB #GRIDW
        MUL
        LDX #GRID
        LEAX D,X
        LDB #GRIDW
.cl     LDA ,X+
        JSR OUT
        DECB
        BNE .cl
        INC ROW
        LDA ROW
        CMPA #GRIDH
        BLO .rl
        RTS

; --- place le curseur du moniteur en (CY,CX) : 01 (CY+1) (CX+1) ---
POS     LDA #POSE
        JSR OUT
        LDA CY
        INCA
        JSR OUT
        LDA CX
        INCA
        JSR OUT
        RTS

; --- écrit le caractère A dans la grille en (CY,CX), le dessine, avance CX ---
PUTCH   PSHS A
        JSR GADDR               ; X = &grille(CY,CX)
        LDA ,S
        STA ,X                  ; range dans la grille
        JSR OUT                 ; dessine (le moniteur avance son curseur)
        PULS A
        LDA CX
        CMPA #GRIDW-1
        BHS .r
        INC CX
.r      JSR POS                 ; resynchronise le curseur moniteur
        RTS

; --- X = GRID + CY*GRIDW + CX ---
GADDR   LDA CY
        LDB #GRIDW
        MUL
        ADDB CX
        ADCA #0
        ADDD #GRID
        TFR D,X
        RTS

; --- sérialise la grille en flux .VDT dans VDTBUF : FF, puis par rangée US+texte, 0 ---
SERIAL  LDX #VDTBUF
        LDA #CLR                ; FF ($0C) en tête
        STA ,X+
        CLR ROW
.rl     LDA #US
        STA ,X+
        LDA ROW                 ; ligne : $40+ROW -> ligne ROW+1 côté Vidéotex
        ADDA #$40
        STA ,X+
        LDA #$41                ; colonne 1
        STA ,X+
        LDA ROW                 ; source = GRID + ROW*GRIDW
        LDB #GRIDW
        MUL
        LDY #GRID
        LEAY D,Y
        LDB #GRIDW
.cl     LDA ,Y+
        STA ,X+
        DECB
        BNE .cl
        INC ROW
        LDA ROW
        CMPA #GRIDH
        BLO .rl
        CLR ,X                  ; terminateur 0
        RTS

; --- affiche l'octet A par le moniteur (SWI 01) ---
OUT     SWI
        FCB $01
        RTS

; --- attend une touche, rendue dans A (SWI 00) ---
GETKEY  SWI
        FCB $00
        RTS

; ---------- variables (en RAM après recopie) ----------
CX      FCB 0
CY      FCB 0
ROW     FCB 0

fin
