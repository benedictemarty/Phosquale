* SPDX-License-Identifier: EUPL-1.2
* Invite et commandes. Elles se servent des SWI comme un programme.

* Entrée à chaud ; la pile, DP et la banque sont bons
invitation
        ldd     #C0.swi
        std     VSWI
        jsr     puces
        ldd     ligne
        pshs    d
        jsr     entier
        puls    d
        std     ligne           ; le curseur reste où il est
invite  lds     #PILE
        lda     colonne
        deca
        beq     .debut
        swi
        fcb     $41
.debut  lda     #'*'
        swi
        fcb     $01
.touche bsr     touche
        ldx     #commande
.cherche cmpa   ,x+
        beq     .trouve
        leax    2,x
        tst     ,x
        bne     .cherche
        bsr     bip
        bra     .touche
.trouve swi
        fcb     $01
        jsr     [,x]
        bra     invite

commande fcb    'C'
        fdb     cmdc
        fcb     'E'
        fdb     cmde
        fcb     'S'
        fdb     cmds
        fcb     'G'
        fdb     cmdg
        fcb     'M'
        fdb     cmdm
        fcb     'D'
        fdb     cmdd
        fcb     'R'
        fdb     C0.froid
        fcb     'W'
        fdb     cmdw
        fcb     0

* Attend une touche, la rend en majuscule dans A
touche  swi
        fcb     $00
        cmpa    #'a'
        blo     .fin
        cmpa    #'z'
        bhi     .fin
        suba    #$20
.fin    rts
bip     lda     #7
        swi
        fcb     $01
        rts

* C = 0 et B = valeur si A est un chiffre hexadécimal en majuscule. Garde A.
valeur  tfr     a,b
        subb    #'0'
        blo     .fin
        cmpb    #10
        blo     .bon
        subb    #7
        cmpb    #10
        blo     .fin
        cmpb    #16
        blo     .bon
        orcc    #1
.fin    rts
.bon    andcc   #$FE
        rts

* Lit quatre chiffres ; X = le nombre. Échap revient à l'invite. Perd D.
nombre  lda     #4
        pshs    a
.suite  bsr     touche
        cmpa    #$1B
        beq     invite
        bsr     valeur
        bcc     .bon
        bsr     bip
        bra     .suite
.bon    swi
        fcb     $01
        lda     #16
.decale asl     hexa+1
        rol     hexa
        asra
        cmpa    #1
        bne     .decale
        orb     hexa+1
        stb     hexa+1
        dec     ,s
        bne     .suite
        ldx     hexa
        puls    a,pc

* Gxxxx
cmdg    bsr     nombre
executer jsr    ,x
        jmp     $F100

* W : 40 ou 64 colonnes
cmdw    lda     #$1F
        swi
        fcb     $01
        lda     #'6'
        ldb     large
        beq     .ok
        lda     #'4'
.ok     swi
        fcb     $01
        rts

* D : démarre sur la disquette, même si la cartouche était l'unité 0
cmdd    jsr     demdisq
        ldx     #mdisque
        bra     dire

* Sxxxxyyyyzzzz
cmds    bsr     nombre
        pshs    x
        bsr     nombre
        pshs    x
        bsr     nombre
        stx     entete+4
        puls    d
        std     entete+2
        puls    x
        stx     entete
        cmpx    entete+2
        bhi     erreur
        clrb
        bsr     cassette
        ldb     #2
        ldx     #entete
.tete   lda     ,x+
        bsr     cassette
        cmpx    #entete+6
        bne     .tete
        ldx     entete
.octet  cmpx    entete+2
        beq     .fin
        lda     ,x+
        bsr     cassette
        bra     .octet
.fin    clra
        bsr     cassette
        ldb     #4
        bsr     cassette
        bra     bien

* E : charge et lance
cmde    bsr     charger
        bcs     erreur
        ldx     entete+4
        bra     executer
* C : charge
cmdc    bsr     charger
        bcs     erreur
bien    ldx     #mbien
        bra     dire
erreur  ldx     #merreur
dire    swi
        fcb     $40
        rts

* Charge les enregistrements de la cassette ; C = 1 si erreur. Perd D, X.
charger ldb     #1
        bsr     cassette
        bcs     .fin
        ldb     #3
.enreg  ldx     #entete
.tete   bsr     cassette
        bcs     .fin
        sta     ,x+
        cmpx    #entete+6
        bne     .tete
        ldx     entete
        cmpx    entete+2
        bhi     .faux
.octet  cmpx    entete+2
        beq     .suivant
        bsr     cassette
        bcs     .fin
        sta     ,x+
        bra     .octet
.suivant bsr    cassette
        bcs     .fin
        tsta
        bne     .enreg
        bra     .fin
.faux   orcc    #1
.fin    pshs    cc
        ldb     #4
        bsr     cassette
        puls    cc,pc
cassette swi
        fcb     $3B
        rts

* Mxxxx : montre et modifie la mémoire
cmdm    jsr     nombre
        stx     mpage
        stx     madr
        clr     mdemi
mtout   lda     #12
        swi
        fcb     $01
        lda     #$15            ; sans curseur, deux fois plus vite
        swi
        fcb     $01
        ldx     mpage
        lda     #16
.ligne  pshs    a
        jsr     mligne
        swi
        fcb     $41
        puls    a
        deca
        bne     .ligne
        ldx     #maide
        bsr     dire
mcurs   ldd     madr
        subd    mpage
        tfr     b,a
        andb    #7
        pshs    a
        lda     #3
        mul
        addb    #7
        addb    mdemi
        puls    a
        jsr     mplace
        jsr     touche
        cmpa    #'Q'
        beq     .quitte
        cmpa    #$1B
        beq     .quitte
        jsr     valeur
        bcc     .change
        ldx     #mtouches-2
.cherche leax   2,x
        ldb     ,x+
        beq     .faux
        pshs    b
        cmpa    ,s+
        bne     .cherche
        ldd     ,x
.bouge  addd    madr
        std     madr
        clr     mdemi
        ldd     madr
        subd    mpage
        cmpd    #128
        blo     mcurs
        tsta
        bmi     .avant
        ldd     #128
        bra     .page
.avant  ldd     #-128
.page   addd    mpage
        std     mpage
        bra     mtout
.faux   jsr     bip
        bra     mcurs
.quitte lda     #12
        swi
        fcb     $01
        rts
.change ldx     madr
        jsr     octet
        tst     mdemi
        bne     .bas
        anda    #$0F
        aslb
        aslb
        aslb
        aslb
        inc     mdemi
        bra     .range
.bas    anda    #$F0
        clr     mdemi
.range  pshs    b
        ora     ,s+
        sta     ,x
        ldd     madr
        subd    mpage
        andb    #$78
        pshs    b
        ldx     mpage
        abx
        puls    a
        ldb     #1
        bsr     mplace
        bsr     mligne
        ldd     #1
        tst     mdemi
        beq     .bouge
        jmp     mcurs

mtouches fcb    8
        fdb     -1
        fcb     9
        fdb     1
        fcb     10
        fdb     8
        fcb     11
        fdb     -8
        fcb     'N'
        fdb     128
        fcb     'P'
        fdb     -128
        fcb     0

* Curseur sur la ligne de l'octet de rang A, colonne B. Perd D.
mplace  lsra
        lsra
        lsra
        inca
        pshs    d
        lda     #1
        swi
        fcb     $01
        puls    a
        swi
        fcb     $01
        puls    a
        swi
        fcb     $01
        rts

* Une ligne : adresse, huit octets, huit caractères. X avance de 8. Perd D.
mligne  tfr     x,d
        swi
        fcb     $42
        tfr     b,a
        swi
        fcb     $42
        bsr     mblanc
        bsr     mblanc
        ldb     #8
.octet  bsr     octet
        leax    1,x
        swi
        fcb     $42
        bsr     mblanc
        decb
        bne     .octet
        bsr     mblanc
        leax    -8,x
        ldb     #8
.car    bsr     octet
        leax    1,x
        cmpa    #$20
        blo     .point
        cmpa    #$7E
        bls     .ok
.point  lda     #'.'
.ok     swi
        fcb     $01
        decb
        bne     .car
        rts
mblanc  lda     #' '
        swi
        fcb     $01
        rts

* A = octet en X, ou $FF dans la page des entrées et sorties, que lire dérangerait
octet   cmpx    #$F000
        blo     .lire
        cmpx    #$F100
        bhs     .lire
        lda     #$FF
        rts
.lire   lda     ,x
        rts

mbien   fcb     " OK",4
merreur fcb     13,10,"Erreur",4
mdisque fcb     13,10,"Disquette illisible",4
maide   fcb     "Fl",$84,"ches, 0-F, N, P, Q",$14,4
