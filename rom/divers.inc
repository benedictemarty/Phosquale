* SPDX-License-Identifier: EUPL-1.2
* Manettes, musique, cassette, mode du port série.

* SWI 38 : manettes et boutons ; les autres canaux rendent 0
manette clrb
        cmpa    #3
        bhi     .fin
        pshs    a
        lsra                    ; canaux 0 et 1 : port A de l'AY, 2 et 3 : port B
        adda    #14
        sta     AY
        ldb     AYD
        lda     #$0F
        lsr     ,s+
        bcc     .croix
        lda     #$80
.croix  pshs    a
        andb    ,s+
.fin    stb     1,u
        rts

* SWI 39 : joue une chaîne. Réglages gardés d'un appel à l'autre.
musique ldy     ,x
        ldx     2,x
        pshs    u
        leau    ,x              ; U = octets restants
.suite  jsr     .octet
        bcs     .fin
.note   cmpa    #'0'
        beq     .silence
        cmpa    #'A'
        blo     .suite
        cmpa    #'L'
        bls     .joue
        ldx     #reglage-4
.cherche leax   4,x
        ldb     ,x
        beq     .suite
        pshs    b
        cmpa    ,s+
        bne     .cherche
        jsr     .octet          ; le chiffre qui suit
        bcs     .fin
        tfr     a,b
        subb    #'0'
        cmpb    1,x
        blo     .note           ; pas un réglage : le caractère compte pour lui-même
        cmpb    2,x
        bhi     .note
        pshs    b
        lda     #VARS/256
        ldb     3,x
        tfr     d,x
        puls    b
        stb     ,x
        bra     .suite
.fin    puls    u,pc

.silence clrb
        bra     .duree
.joue   suba    #'A'
        asla
        ldx     #periodes
        ldd     a,x
        pshs    d
        lda     octave
.divise deca                    ; garde la retenue : le dernier bit perdu arrondit
        beq     .haut
        lsr     ,s
        ror     1,s
        bra     .divise
.haut   puls    d
        adcb    #0
        adca    #0
        pshs    a
        clra
        std     AY
        puls    b
        inca
        std     AY
        lda     #8
        ldb     volume
        std     AY
        ldb     #1
* B = 0 : silence. Le son est proportionnel au tempo, le silence final n'en dépend pas ; parts donne les deux.
.duree  pshs    b
        ldb     duree
        cmpb    #2
        blo     .rang           ; N0 et N1 : à part
        andb    #1
        addb    #2              ; paire : longue, impaire : courte
.rang   lda     style
        asla
        asla
        asla
        pshs    a
        addb    ,s+
        ldx     #parts
        abx
        ldb     4,x
        lda     #115
        bsr     .temps
        pshs    d               ; silence final
        ldb     ,x
        lda     tempo
        asla
        asla
        pshs    a
        asla
        asla
        adda    ,s+             ; vingt fois le tempo
        bsr     .temps
        tfr     d,x
        ldd     #$073E
        tst     2,s
        bne     .son
        incb
.son    std     AY
        bsr     .attente
        ldd     #$073F
        std     AY
        puls    x
        leas    1,s
        cmpx    #0
        lbeq    .suite
        bsr     .attente
        lbra    .suite
* D = A x B / 64, moins le temps de préparer la note : durée en unités de 432 cycles. Garde X.
.temps  pshs    x
        mul
        beq     .nul
        subd    #24
        ldx     #6              ; divise par 64
.div    lsra
        rorb
        leax    -1,x
        bne     .div
.nul    puls    x,pc
* Attend X fois 432 cycles, à peu près une demi-milliseconde. Perd B, X.
.attente ldb    #84
.att    decb
        bne     .att
        nop
        leax    -1,x
        bne     .attente
        rts
* A = octet suivant, en majuscule ; C = 1 à la fin
.octet  cmpu    #0
        beq     .bout
        leau    -1,u
        lda     ,y+
        cmpa    #'a'
        blo     .pris
        cmpa    #'z'
        bhi     .pris
        suba    #$20
.pris   andcc   #$FE
        rts
.bout   orcc    #1
        rts

reglage fcb     'O',1,8,octave&255,'N',0,9,duree&255,'S',0,2,style&255
        fcb     'T',1,9,tempo&255,'V',0,15,volume&255,0
* Pour N0, N1, longue et courte : son, à multiplier par vingt fois le tempo, puis silence, à multiplier par 115,
* en 64es de 432 cycles ; S0, S1, S2
parts   fcb     52,78,209,140,32,48,127,86
        fcb     46,70,186,125,64,96,255,171
        fcb     58,87,232,156,0,0,0,0
* Périodes de l'octave 1, de do à si
periodes fdb    3344,3157,2980,2812,2655,2506,2365,2232,2107,1989,1877,1772

* SWI 3B : cassette. B = 0 prépare l'écriture, 1 la lecture, 2 écrit A, 3 lit dans A ; 4, en plus de la
* spécification : termine, RTS au repos. Z = 1 et C = 0 si tout va bien, Z = 0 et C = 1 si erreur.
kcass   bsr     .faire
        lda     ,u
        anda    #$FA            ; garde la retenue
        bcs     .mal
        adda    #3
.mal    inca
        sta     ,u
        rts
.faire  tstb
        beq     .ecriture
        decb
        beq     .lecture
        decb
        beq     .emet
        decb
        lbeq    .lit
        decb
        bne     .bon
        ldx     #20             ; le dernier octet, puis une demi-seconde
        bsr     .libre
        ldx     #530
        jsr     pause
        lda     #$51
        sta     ACIAC
        clrb
        bra     .vitesse
.ecriture ldb   #$10
        bsr     .vitesse
        ldd     #$0311
        sta     ACIAC
        stb     ACIAC
        ldx     #3050           ; trois secondes de porteuse
        jsr     pause
.bon    andcc   #$FE
        rts
* B = bit 4 de REG1 : horloge d'émission. C = 0.
.vitesse jsr    attend
        lda     reg1
        anda    #$EF
        pshs    b
        ora     ,s+
        jsr     ecrreg1
        bra     .bon
* Attend que l'émission soit libre, X millisecondes au plus ; Z = 0 si elle l'est
.libre  lda     ACIAC
        bita    #2
        bne     .oui
        pshs    x
        ldx     #1
        jsr     pause
        puls    x
        leax    -1,x
        bne     .libre
.oui    rts
.emet   pshs    a
        ldx     #400
        bsr     .libre
        puls    a
        beq     .rate
        sta     ACIAD
        bra     .bon
.lecture lda    #5              ; dix secondes pour le premier octet : il y a trois secondes de porteuse avant
        sta     kdelai
        ldb     #$10
        bsr     .vitesse
        ldd     #$0351
        sta     ACIAC
        stb     ACIAC
        ldy     #56000          ; une minute, en tours de 930 cycles
.porteuse bsr   .echap
        beq     .rate
        ldx     #1
        jsr     pause
        lda     ACIAC
        ldb     ACIAD           ; efface la perte mémorisée
        bita    #4
        beq     .bon
        leay    -1,y
        bne     .porteuse
.rate   orcc    #1
        rts
.lit    ldb     kdelai
.tour   ldy     #33650          ; deux secondes en tours de 52 cycles
.arrive lda     ACIAC
        bita    #4
        bne     .rate
        bita    #1
        bne     .recu
        bsr     .echap
        beq     .rate
        leay    -1,y
        bne     .arrive
        decb
        bne     .tour
        bra     .rate
.recu   ldb     #1
        stb     kdelai
        ldb     ACIAD
        stb     1,u
        bita    #$30            ; format, octet perdu
        bne     .rate
        jmp     .bon
* Z = 1 si Échap est enfoncé. Perd A.
.echap  lda     #$FD
        sta     CLAVA
        lda     CLAVB
        bita    #4
        rts

* SWI 47 : mode de l'ACIA, ligne du modem
smode   tfr     a,b
        andb    #$FC
        cmpb    #$40
        beq     .ligne
        andb    #$F8
        cmpb    #$20
        bne     .rien
        asla
        asla
        anda    #$1C
        inca                    ; diviseur 16, RTS actif
        ldb     #3
        stb     ACIAC
        sta     ACIAC
        bra     .zero
.ligne  ldb     #16             ; bits 1 et 0 vers bits 5 et 4
        anda    #3
        mul
        pshs    b
        jsr     attend
        lda     reg1
        anda    #$CF
        ora     ,s+
        jsr     ecrreg1
.zero   clr     1,u
.rien   rts
