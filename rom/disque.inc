* SPDX-License-Identifier: EUPL-1.2
* Unités logiques, WD1770, cartouche. Bloc d'une unité : pilote, option, secteurs simple, secteurs double, piste.

ERRSEL  equ     $0F             ; unité absente
ERRINT  equ     $10             ; introuvable
ERRPROT equ     $40             ; protégée
CHOIXF  equ     4               ; fonction qui place la tête sans plus

* A = unité : Y = son bloc, ou C = 1 si elle n'existe pas. Garde X, U, perd D.
bloc    cmpa    #3
        bhi     .non
        ldb     #5
        mul
        addd    #unites
        tfr     d,y             ; retenue à 0
        rts
.non    orcc    #1
        rts

* SWI 10 : associe l'unité A et le pilote B
dassoc  bsr     bloc
        bcs     .rien
        ldd     1,u
        ldx     #numeros
        stb     a,x
        cmpb    #9
        bhi     .libre
        beq     .cart
        tstb
        beq     .aucun
        subb    #2              ; 1 : lecteur 1, 2 : lecteur 0, 3 : lecteur 3...
        negb
        andb    #3
        orb     #$20            ; pas simple
        lda     #1
        ldx     #$4A10          ; vitesse 1, 10 et 16 secteurs
        bra     .range
.cart   lda     #3
        fcb     $8C             ; saute l'instruction suivante
.aucun  clra
        nop
        clrb
        ldx     #0
        bra     .range
.libre  ldd     6,u
        tfr     d,x
        ldd     4,u
.range  std     ,y
        stx     2,y
        lda     #$FF            ; tête à une place inconnue
        sta     4,y
.rien   rts

* SWI 11 : dit le pilote de l'unité A, ou change sa densité courante
dinfo   bsr     bloc
        bcs     .absente
        ldb     2,u
        bne     .change
        ldd     ,y
        std     4,u
        ldd     2,y
        std     6,u
        bra     .rend
.change lda     ,y
        cmpa    #1
        bne     .rend
        lda     1,y
        eora    #8
        sta     1,y
.rend   lda     1,u
        ldx     #numeros
        ldb     a,x
        lda     ,y
        fcb     $8C
.absente clra
        clrb
        std     1,u
        rts

* SWI 12 : choisit l'unité A. C = 0, Z = 1 et B = 0, ou C = 1, Z = 0 et B = $0F
dchoix  bsr     choisit
        lda     ,u
        anda    #$FA            ; garde la retenue
        bcs     .mal
        adda    #3
        clrb
        fcb     $8C             ; saute l'instruction suivante
.mal    ldb     #ERRSEL
        inca
        sta     ,u
        stb     2,u
        rts

* Choisit l'unité A ; C = 1 si c'est impossible. Y = son bloc. Perd D, X.
choisit pshs    a
        jsr     bloc
        bcs     .non
        lda     ,y
        cmpa    #3
        beq     .bon
        cmpa    #1
        bne     .non
        ldx     piste           ; piste 0, face 0 en attendant
        clr     piste
        clr     secteur
        bsr     porte
        stx     piste
        tstb
        bne     .non
.bon    puls    a
        sta     unite
        andcc   #$FE
        rts
.non    puls    a
        orcc    #1
        rts

* Choisit lecteur, face et densité pour piste et secteur ; Y = bloc. B = 0 si la carte est là. Perd D.
porte   pshs    x
        ldb     1,y
        tst     piste
        bne     .autre
        lsrb                    ; le bit 6 vaut pour la piste 0
        lsrb
        lsrb
.autre  bitb    #8
        beq     .simple
        clrb
        lda     3,y
        bra     .face
.simple ldb     #$20
        lda     2,y
        anda    #$3F
.face   cmpa    secteur
        bhs     .zero
        orb     #$10
.zero   lda     1,y
        anda    #3
        ldx     #lecteurs
        orb     a,x
        stb     FDCPB
        subb    FDCPB
        puls    x,pc
lecteurs fcb    8,4,2,1

* SWI 13 : choisit l'unité A et revient en piste 0
dzero   bsr     choisit
        ldb     #ERRSEL
        lbcs    rendd
        clr     piste
        lda     ,y
        cmpa    #3
        beq     bond
        jsr     origine
        bra     rendd

* SWI 14 à 18 et 1F : fonction dans A, puis travail commun
dlit    std     piste
drelit  clra
        bra     acces
decrit  std     piste
        lda     #1
        bra     acces
dverif  lda     #2
        bra     acces
dplace  std     piste
        lda     #CHOIXF
        bra     acces
* La face d'une piste à formater vient du premier numéro de secteur de son image
dformat sta     piste
        ldb     #1
        stb     secteur
        ldy     #512
.cherche lda    ,x+
        cmpa    #$FE
        beq     .marque
        leay    -1,y
        bne     .cherche
        bra     .fait
.marque lda     2,x
        sta     secteur
.fait   ldx     4,u
        lda     #3

* Fait la fonction A sur piste et secteur de l'unité courante, mémoire en X
acces   sta     fonction
        stx     adresse
        lda     #4
        sta     essais
        lda     unite
        jsr     bloc
        ldb     #ERRSEL
        lda     ,y
        beq     rendd
        cmpa    #3
        lbeq    cartou
.essai  jsr     porte
        tstb
        beq     .carte
        ldb     #ERRSEL
        bra     rendd
.carte  bsr     cherche
        tstb
        bne     .faute
        lda     fonction
        cmpa    #CHOIXF
        beq     bond
        jsr     transfert
        tstb
        beq     rendd
.faute  bitb    #ERRPROT
        bne     rendd
        lda     #$FF            ; reprend depuis la piste 0
        sta     4,y
        dec     essais
        bgt     .essai
        fcb     $8C             ; garde B
bond    clrb
        nop
* Rend l'état B, et Z = 1 s'il est nul
rendd   stb     2,u
        jmp     rendz

* Mène la tête à piste ; Y = bloc. B = 0 si tout va bien. Perd D, X.
cherche clr     delai
        lda     4,y
        inca
        bne     .connue
        bsr     origine
        tstb
        bne     .fin
.connue lda     4,y
        cmpa    piste
        beq     .la
        bsr     pas
        sta     FDC+1
        lda     piste
        sta     4,y
        bsr     pas
        sta     FDC+3
        lda     #$10
        bsr     deplace
        lda     #4              ; la tête doit se poser
        sta     delai
.la     lda     piste
        sta     FDC+1
        lda     secteur
        sta     FDC+2
        clrb
.fin    rts
* A = piste : la double si l'unité avance de deux pas
pas     ldb     1,y
        bitb    #$20
        bne     .fin
        asla
.fin    rts

* Tête en piste 0 ; Y = bloc. B = 0 si tout va bien. Perd D, X.
origine clra
        bsr     deplace
        clr     4,y
        rts
* Commande de déplacement A, à la vitesse de l'unité ; attend la fin. B = 0 ou ERRINT. Perd D, X.
deplace ldb     2,y
        rolb
        rolb
        rolb
        andb    #3
        pshs    b
        ora     ,s+
        bsr     ordre
        bsr     attfin
        bcs     .fin
        clrb
.fin    rts

* Donne la commande A et laisse au WD1770 le temps de lever son bit 0. Perd B.
ordre   sta     FDC
        ldb     #12
.att    decb
        bne     .att
        rts

* Attend la fin de la commande, trois secondes au plus. B = erreurs ; C = 1 et B = ERRINT si le temps est dépassé.
* Un dépassement interdit les autres essais. Perd D, X.
attfin  ldx     #0
.att    ldb     FDC
        bitb    #1
        beq     .fin
        mul
        mul
        leax    -1,x
        bne     .att
expire  lda     #$D0
        bsr     ordre
        lda     #1
        sta     essais
        ldb     #ERRINT
        orcc    #1
        rts
attfin.fin
        andb    #$5C
        andcc   #$FE
        rts

* Échange un secteur ou une piste avec le disque ; Y = bloc. B = erreurs. Perd D, X.
* En double densité, un octet toutes les 28 cycles : interruptions masquées, DP sur les puces, U = boucle de la fonction.
transfert
        pshs    cc,dp,y,u
        ldb     fonction
        ldx     #ordres
        abx
        abx
        abx
        ldu     1,x
        lda     ,x
        ora     delai
        ldx     adresse
        orcc    #$50
        ldb     #FDC/256
        tfr     b,dp
        setdp   FDC/256
        bsr     ordre
        ldy     #3*CPUMS/4      ; tours de 256 fois 14 cycles : trois secondes
.att    lda     FDC
        bita    #2
        bne     .octet
        decb
        bne     .att
        lda     FDC
        bita    #2
        bne     .octet
        lsra
        bcc     .fin
        leay    -1,y
        bne     .att
        puls    cc,dp,y,u
        bra     expire
.octet  clrb
        jmp     ,u

litoct  lda     FDC+3
        sta     ,x+
        decb
        beq     transfert.fin
.att    lda     FDC
        bita    #2
        bne     litoct
        lsra
        bcs     .att
        bra     transfert.fin
veroct  lda     FDC+3
        decb
        beq     transfert.fin
.att    lda     FDC
        bita    #2
        bne     veroct
        lsra
        bcs     .att
transfert.fin
        puls    cc,dp,y,u
        setdp   VARS/256
        jmp     attfin
        setdp   FDC/256
* Secteur ou piste à écrire : l'octet est prêt d'avance, et le WD1770 sait quand s'arrêter
ecritoct ldb    ,x+
.att    lda     FDC
        bita    #2
        bne     .envoie
        lsra
        bcs     .att
        bra     transfert.fin
.envoie stb     FDC+3
        bra     ecritoct
        setdp   VARS/256
CPUMS   equ     875
ordres  fcb     $80
        fdb     litoct
        fcb     $A0
        fdb     ecritoct
        fcb     $80
        fdb     veroct
        fcb     $F0
        fdb     ecritoct

* La même chose pour la cartouche, en lecture seule
cartou  lda     piste
        sta     4,y
        ldb     fonction
        cmpb    #CHOIXF
        beq     .bon
        bitb    #1              ; écriture ou formatage
        beq     .lire
        ldb     #ERRPROT
        bra     .rend
* Bloc de 256 octets : secteur / 2 en piste 0, sinon 10 x piste + secteur - 8
.lire   lda     piste
        bne     .autre
        ldb     secteur
        lsrb
        bra     .compte
.autre  ldb     #10
        mul
        addb    secteur
        adca    #0
        subd    #8
        tsta
        bne     .hors
.compte equ     *
        lda     fonction
        bne     .bon
        lda     #$3C            ; compteur à zéro
        sta     CLAVCB
        lda     #$34
        sta     CLAVCB
        tstb
        beq     .ici
.page   lda     #64
.saute  tst     CARTE
        tst     CARTE
        tst     CARTE
        tst     CARTE
        deca
        bne     .saute
        decb
        bne     .page
.ici    ldx     adresse         ; B = 0 : 256 octets
.octet  lda     CARTE
        sta     ,x+
        decb
        bne     .octet
.bon    clrb
        bra     .rend
.hors   ldb     #ERRINT
.rend   jmp     rendd
