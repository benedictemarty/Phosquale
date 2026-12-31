; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Prolonger un fichier déjà fermé. Aucune fonction ne le fait : le programme ouvre en lecture ou en mise à jour, lit le dernier
; enregistrement par la fonction 9, met lui-même le mode à 2, puis écrit à la suite et ferme. XBASIC agrandit ainsi ses tableaux.

; D = somme du SIR en X, octets 16 à 39 : elle reconnaît la disquette ; garde X
SOMME   PSHS X
        LEAX 16,X
        LDA #12
        PSHS A
        CLRA
        CLRB
.b      ADDD ,X++
        ASLB
        ROLA
        ADCB #0
        DEC ,S
        BNE .b
        LEAS 1,S
        PULS X,PC

; Note dans l'état du lecteur la place libre du SIR en X ; garde X
NOTESIR JSR ETAT
        JSR SOMME
        STD ESOM,Y
        LDD 29,X
        STD ETETE,Y
        LDD 31,X
        STD EQUEUE,Y
        LDD 33,X
        STD ELIB,Y
        RTS

; Mode 2, FCB signé. C = 0 : ouvert en écriture, ou prêt à être prolongé. Le tampon doit tenir le dernier enregistrement
PROLONG CMPU FSIGNE,U
        LBEQ .r         ; C = 0
        LDD FPS,U
        CMPD FFIN,U
        LBNE .non
        LDD FENR,U
        CMPD FTAMP+2,U
        LBNE .non
        LDB #11
        LDA FPROT,U
        LBMI .err
        JSR AILLEURS
        BCS .r
        JSR ECRIVAI
        CMPB #1         ; ce FCB compte déjà
        BHI .carte
        LDX #TEMP       ; personne d'autre n'écrit : la place libre est celle de la disquette
        LDD #3
        JSR LIRED
        BCS .r
        BSR NOTESIR
        JSR DEMARQ
.carte  LDA FCARTE,U
        BEQ .pret
        LDD FDEB,U      ; fichier direct : retrouver le dernier groupe
        LDX #TEMP
        JSR LIRED
        BCS .r
        LDD TEMP
        STD FCAR2,U
        CLR FGN,U
        LDA #$FF
        STA FGRANG,U
.sect   LDX #TEMP+4
.grp    LDD ,X
        BEQ .fin
        STD FGPS,U
        LDA 2,X
        STA FGN,U
        INC FGRANG,U
        LEAX 3,X
        CMPX #TEMP+256
        BNE .grp
        LDA FGRANG,U
        CMPA #83
        BNE .fin
        LDD FCAR2,U
        LDX #TEMP
        JSR LIRED
        BCC .sect
.r      RTS
.fin    LDB #25
        LDA FGN,U
        BEQ .err
        LDD FPS,U
        STD FDERS,U
.pret   LDD FPS,U
        STD FJOINT,U
        STU FSIGNE,U
        ANDCC #$FE
        RTS
.non    LDB #18
.err    ORCC #1
        RTS

; Tampon plein, D = secteur suivant : écrit le tampon, relié à lui ; garde D. L'ancien dernier secteur d'un fichier prolongé reste
; sans suite jusqu'à la fermeture : une coupure laisse ainsi l'ancien fichier entier
RELIER  PSHS A,B
        LDX FPS,U
        CMPX FJOINT,U
        BNE .va
        STD FSUITE,U
        CLRA
        CLRB
.va     STD FTAMP,U
        JSR ECRSEC
        PULS A,B,PC

; À la fermeture, une fois tout le reste écrit
JOINDRE LDD FJOINT,U
        BEQ .r          ; C = 0
        CMPD FPS,U
        BEQ .r          ; rien ajouté ; C = 0
        LDX #TEMP
        JSR LIRED
        BCS .r
        LDD FSUITE,U
        STD TEMP
        LDD FJOINT,U
        JMP ECRID
.r      RTS

; ---------- 11 : écrire l'entrée d'un fichier en cours d'écriture ----------

; « Réservée » dans le manuel ; UNDELETE s'en sert, après avoir ouvert en écriture et rempli lui-même les octets 17 à 22
FICHENT LDB #18
        LDA FMODE,U
        CMPA #2
        BNE PROLONG.err
        JSR SIGNE
        BCS .r
        JMP ECRENT
.r      RTS

; Après une recherche, le nom est aussi dans les octets 36 à 46 : LLOAD l'y prend pour son message, RELASMB pour refaire
; le fichier qu'il vient d'effacer. C = 0
GARDNOM LEAX FNOM,U
        LEAY FREPERE,U
        LDB #11
.b      LDA ,X+
        STA ,Y+
        DECB
        BNE .b
        ANDCC #$FE
        RTS

; Met le FCB au bout de la chaîne : des programmes comptent sur D409 pour trouver le premier ouvert.
; Un FCB qui n'a plus l'air ouvert a été recouvert : la chaîne s'arrête avant lui
ENQUEUE LDX #PREMIER
        CLRB
.b      LDY ,X
        BEQ .la
        LDA FMODE-FLIEN,Y
        ANDA #$7F
        BEQ .la
        CMPA #3
        BHI .la
        TFR Y,X
        DECB            ; 256 au plus
        BNE .b
        LDX #PREMIER
.la     LEAY FLIEN,U
        STY ,X
        CLRA
        CLRB
        STD FLIEN,U     ; C = 0
        LDA FMODE,U     ; A = la fonction, comme FLEX
        RTS

; Premier octet d'un secteur à lire. Des programmes (RELASMB) reviennent au début sans fonction 5 : ils mettent l'adresse du premier
; secteur en 30-31, l'enregistrement à 0 et la place à 4, sans rien lire. Le secteur est alors lu ici, et donne son numéro
PLACE4  LDD FENR,U
        BNE .bon
        LDA FMODE,U
        CMPA #1
        BNE .bon
        JSR LITSEC
        BCS .r
        LDD FTAMP+2,U
        STD FENR,U
.bon    ANDCC #$FE
.r      RTS

; Secteur suivant du répertoire. Leur numéro est nul : une boucle se voit en gardant l'adresse du secteur
; parcouru au rang 1, 2, 4, 8... et en la comparant aux suivantes
REPSUI  LDD FTAMP,U
        BNE .va
        LDB #8
        ORCC #1
        RTS
.va     LDX FENR,U
        BEQ .pas
        CMPD FREPERE,U
        BEQ .boucle
.pas    STD FPS,U
        LEAX 1,X
        STX FENR,U
        TFR X,D
        SUBD #1
        ANDA FENR,U
        ANDB FENR+1,U
        PSHS A
        ORB ,S+
        LBNE LITSEC
        LDD FPS,U
        STD FREPERE,U
        JMP LITSEC
.boucle LDB #25
        ORCC #1
        RTS

; Fonction 9 : lit le secteur sans toucher à la place du prochain octet. RELASMB retrouve ainsi celle qu'il avait notée
LITFPS  LDB FPLACE,U
        PSHS B
        JSR LITSEC
        PULS A          ; B = erreur, C gardé
        STA FPLACE,U
        RTS

; Lire après la fin : erreur 8, et le numéro avance quand même
APRESFIN LDX FENR,U
        LEAX 1,X
        STX FENR,U
        LDB #8
        ORCC #1
        RTS
NHAUT   EQU *           ; place libre, prise par le pilote de N:
