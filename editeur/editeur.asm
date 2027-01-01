; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Éditeur de pages Vidéotex sur le Squale (épopée E20, étape 3c).
; Noyau G0/G1 + attributs de couleur : une page 40x24 en RAM (codes + couleurs),
; curseur aux flèches, saisie de texte, couleur courante par ESC+attribut,
; mode graphique G1 par SO/SI (drapeau dans le plan de couleurs),
; affichage par le moniteur (SWI 01), sérialisation en flux .VDT (codes Télétel).
; À la manière de l'éditeur de pages de la Télématic du Telestrat.
; Le rendu bitmap des mosaïques G1 (pour l'instant un pavé grisé à l'écran) et
; les accents G2 viennent aux étapes suivantes ; le flux .VDT est, lui, complet.

; ---------- cartouche ----------
CARTE   EQU $F048
CARTEC  EQU $F049
CLAVBC  EQU $F047

; ---------- page ----------
GRIDW   EQU 40          ; colonnes
GRIDH   EQU 24          ; rangées utiles (la rangée 0 de l'écran reste au moniteur)
GRID    EQU $6000       ; codes G0 : GRIDW*GRIDH octets
COLGRID EQU $6400       ; couleurs : 1 octet/case, encre (poids fort) et fond, indices Télétel 0-7
VDTBUF  EQU $6800       ; flux .VDT sérialisé (FF ... 0)
DEFCOL  EQU $70         ; défaut Vidéotex : encre blanc (7), fond noir (0)

; ---------- codes moniteur (SWI 01) ----------
CLR     EQU $0C         ; efface la fenêtre, curseur en haut à gauche
POSE    EQU $01         ; 01 l c : place le curseur (l, c tels quels)
US      EQU $1F         ; 1F l c : positionnement façon Vidéotex
TXTCOL  EQU $04         ; 04 c : couleur du texte (indices moniteur)
BGCOL   EQU $05         ; 05 c : couleur du fond
CURON   EQU $14
CUROFF  EQU $15

; ---------- touches ----------
KLEFT   EQU $08
KRIGHT  EQU $09
KDOWN   EQU $0A
KUP     EQU $0B
KRET    EQU $0D
KQUIT   EQU $03         ; CTRL-C : sérialise la page
ESC     EQU $1B         ; ESC puis un attribut Télétel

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
debut   JSR INITG               ; page vide (espaces, couleur par défaut)
        CLR CX
        CLR CY
        LDA #DEFCOL
        STA CURCOL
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
        CMPA #ESC
        BEQ kesc
        CMPA #$0E               ; SO : passe en mode graphique G1
        LBEQ kg1
        CMPA #$0F               ; SI : repasse en G0
        LBEQ kg0
        CMPA #$20               ; caractère imprimable G0/G1 ?
        BLO boucle
        CMPA #$7F
        BHS boucle
        JSR PUTCH               ; écrit dans la grille, colore, dessine, avance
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

; --- ESC + attribut : change la couleur courante, sans déplacer le curseur ---
kesc    JSR GETKEY
        CMPA #$40
        BLO efin
        CMPA #$48               ; $40-$47 : couleur d'encre
        BHS epap
        ANDA #$07
        LSLA
        LSLA
        LSLA
        LSLA                    ; encre en poids fort
        STA TMP
        LDA CURCOL
        ANDA #$0F
        ORA TMP
        STA CURCOL
        BRA efin
epap    CMPA #$50               ; $50-$57 : couleur de fond
        BLO efin
        CMPA #$58
        BHS efin
        ANDA #$07
        STA TMP
        LDA CURCOL
        ANDA #$F0
        ORA TMP
        STA CURCOL
efin    LBRA boucle

; --- SO / SI : bascule le mode graphique de la couleur courante (bit 7) ---
kg1     LDA CURCOL
        ORA #$80
        STA CURCOL
        LBRA boucle
kg0     LDA CURCOL
        ANDA #$7F
        STA CURCOL
        LBRA boucle

; --- remplit la grille d'espaces et le plan de couleurs du défaut ---
INITG   LDX #GRID
        LDY #GRIDW*GRIDH
.lp     LDA #$20
        STA ,X+
        LEAY -1,Y
        BNE .lp
        LDX #COLGRID
        LDY #GRIDW*GRIDH
.lp2    LDA #DEFCOL
        STA ,X+
        LEAY -1,Y
        BNE .lp2
        RTS

; --- affiche toute la page : efface puis dessine les 24 rangées avec leurs couleurs ---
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
        LDA #$FF                ; force l'émission de la couleur en début de rangée
        STA LASTC
        LDA ROW                 ; X = GRID + ROW*GRIDW
        LDB #GRIDW
        MUL
        LDX #GRID
        LEAX D,X
        LEAY GRIDW,X            ; fin de la rangée
        STY ENDP
.cl     LDB GRIDCOL,X           ; couleur de la case
        CMPB LASTC
        BEQ .draw
        STB LASTC
        JSR EMITCOL            ; émet $04/$05 (préserve X)
.draw   LDA ,X                 ; code de la case
        LDB GRIDCOL,X
        BITB #$80              ; case graphique G1 ?
        BEQ .drw
        LDA #$7F               ; pavé grisé : rendu mosaïque provisoire
.drw    JSR OUT
        LEAX 1,X
        CMPX ENDP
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

; --- écrit le caractère A en (CY,CX) avec la couleur courante, le dessine, avance CX ---
PUTCH   PSHS A
        JSR GADDR               ; X = &grille(CY,CX)
        LDA ,S
        STA ,X                  ; code dans la grille
        LDB CURCOL
        STB GRIDCOL,X           ; couleur dans le plan de couleurs
        JSR EMITCOL             ; B = CURCOL : émet la couleur (préserve X)
        LDA CURCOL
        BITA #$80               ; case graphique G1 ?
        BEQ .g0
        LDA #$7F                ; pavé grisé : rendu mosaïque provisoire
        BRA .drw
.g0     LDA ,S                  ; le caractère saisi
.drw    JSR OUT                 ; dessine (le moniteur avance son curseur)
        PULS A                  ; équilibre la pile
        LDA CX
        CMPA #GRIDW-1
        BHS .r
        INC CX
.r      JSR POS                 ; resynchronise le curseur moniteur
        RTS

; --- émet la couleur B (encre<<4 | fond, Télétel) par les codes moniteur $04/$05 ---
; préserve X ; traduit les indices Télétel en indices moniteur par T2M.
EMITCOL PSHS X,B
        LDA #TXTCOL
        JSR OUT
        LDA ,S                  ; octet couleur
        LSRA
        LSRA
        LSRA
        LSRA
        ANDA #7                 ; encre 0-7 (ignore le drapeau G1)
        LDX #T2M
        LDA A,X
        JSR OUT
        LDA #BGCOL
        JSR OUT
        LDA ,S
        ANDA #7                 ; fond 0-7
        LDX #T2M
        LDA A,X
        JSR OUT
        PULS X,B,PC

; --- X = GRID + CY*GRIDW + CX ---
GADDR   LDA CY
        LDB #GRIDW
        MUL
        ADDB CX
        ADCA #0
        ADDD #GRID
        TFR D,X
        RTS

; --- sérialise la grille en flux .VDT dans VDTBUF : FF, puis par rangée US + (ESC attributs + texte), 0 ---
SERIAL  LDX #VDTBUF
        LDA #CLR                ; FF ($0C) en tête
        STA ,X+
        CLR ROW
.rl     LDA #US
        STA ,X+
        LDA ROW                 ; ligne : $40+ROW
        ADDA #$40
        STA ,X+
        LDA #$41                ; colonne 1
        STA ,X+
        LDA #$FF
        STA LASTC
        CLR LASTMODE            ; chaque rangée commence en G0
        LDA ROW                 ; Y = GRID + ROW*GRIDW (codes)
        LDB #GRIDW
        MUL
        LDY #GRID
        LEAY D,Y
        LDB #GRIDW
.cl     LDA GRIDCOL,Y           ; couleur + drapeau G1 de la case
        PSHS A
        ANDA #$80               ; bit de mode
        CMPA LASTMODE
        BEQ .modeok
        STA LASTMODE
        BEQ .si
        LDA #$0E                ; SO : passage en G1
        BRA .emode
.si     LDA #$0F                ; SI : retour en G0
.emode  STA ,X+
.modeok LDA ,S                  ; couleur sans le drapeau
        ANDA #$7F
        CMPA LASTC
        BEQ .txt
        STA LASTC
        PSHS A
        LDA #ESC                ; ESC, $40+encre
        STA ,X+
        LDA ,S
        LSRA
        LSRA
        LSRA
        LSRA
        ANDA #7
        ADDA #$40
        STA ,X+
        LDA #ESC                ; ESC, $50+fond
        STA ,X+
        LDA ,S
        ANDA #7
        ADDA #$50
        STA ,X+
        PULS A
.txt    PULS A                  ; retire couleur+drapeau de la case
        LDA ,Y+                 ; code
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

; correspondance indice Télétel -> indice moniteur (0 blanc..7 noir)
; Télétel : 0 noir,1 rouge,2 vert,3 jaune,4 bleu,5 magenta,6 cyan,7 blanc
T2M     FCB 7,3,5,1,6,2,4,0

; écart entre le plan de couleurs et la grille de codes, pour l'adressage indexé
GRIDCOL EQU COLGRID-GRID

; ---------- variables (en RAM après recopie) ----------
CX      FCB 0
CY      FCB 0
ROW     FCB 0
CURCOL  FCB DEFCOL
LASTC   FCB 0
LASTMODE FCB 0
TMP     FCB 0
ENDP    FDB 0

fin
