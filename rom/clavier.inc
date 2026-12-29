* SPDX-License-Identifier: EUPL-1.2
* Clavier : balayé seulement quand un programme lit ou teste.

* SWI 00 : attend un caractère
lit     bsr     attcar
        sta     1,u
        rts
* F109 : avec écho
litecho bsr     lit
        jmp     sortie
* SWI 03 : teste
teste   bsr     caratt
        jmp     rendz

* Attend un caractère et le rend dans A. Perd B, X.
attcar  bsr     caratt
        beq     attcar
        lda     nfile
        bne     .file
        lda     kcode
        clr     kcode
        rts
.file   dec     nfile
        ldx     #file
        ldb     #NFILE-1
        lda     ,x
        pshs    a
.pousse lda     1,x
        sta     ,x+
        decb
        bne     .pousse
        puls    a,pc

* Z = 0 si un caractère attend. Perd D, X.
caratt  lda     nfile
        ora     kcode
        bne     .fin
        bsr     balaie
        lda     kcode
.fin    rts

* Balaie le clavier : verrouillage, touche nouvelle, répétition. Le caractère va dans kcode. Perd D, X.
balaie  bsr     modifs
        lda     EFCMD             ; le retour de trame sert d'horloge
        anda    #2
        cmpa    kvb
        beq     .matrice
        sta     kvb
        tsta
        beq     .matrice
        lda     kcpt
        beq     .matrice
        dec     kcpt
.matrice ldx    #matrice
        lda     #$FD
balign  sta     CLAVA
        ldb     CLAVB
        comb
        cmpb    ,x
        bne     change
memeli  leax    1,x
        orcc    #1
        rola
        bcs     balign
        lda     kcpt
        bne     .fin
        ldx     kligne
        lda     ,x
        anda    kbit
        beq     .fin
        lda     krep
        sta     kcode
        lda     #4
        sta     kcpt
.fin    rts

* Lit Shift, Ctrl et Lock dans kmod ; Lock verrouille, Shift déverrouille. Perd D.
modifs  lda     #15
        sta     AY
        ldb     AYD
        stb     kmod
        lda     reg1            ; bit 6 à 0 : verrouillé, voyant allumé
        bitb    #$20
        beq     .libre
        bitb    #$10
        bne     .fin
        anda    #$BF
        bra     .voyant
.libre  ora     #$40
.voyant cmpa    reg1
        beq     .fin
        jsr     attend
        jsr     ecrreg1
.fin    rts

* La ligne X a changé : la surveille cinq millisecondes, puis cherche une touche de plus. Une touche n'est relâchée que si elle est
* restée ouverte tout ce temps ; elle est enfoncée si elle l'est à la fin. Plus long, un caractère du modem (8,3 ms) se perdrait.
change  pshs    a,x
        clr     ,-s
        ldx     #187
.guette ldb     CLAVB
        comb
        orb     ,s
        stb     ,s
        leax    -1,x
        bne     .guette
        bsr     modifs          ; Shift a pu arriver en même temps que la touche
        puls    b
        andb    [1,s]
        pshs    b
        ldb     CLAVB
        comb
        orb     ,s+
        puls    a,x
        pshs    a
        lda     ,x
        stb     ,x
        coma
        pshs    a
        andb    ,s+
        puls    a
        tstb
        beq     memeli
        stb     kbit
        negb
        andb    kbit
        stb     kbit            ; une seule touche
        stx     kligne
        tfr     x,d
        subb    #matrice&255
        aslb
        aslb
        aslb
        ldx     #touches-1
        abx
        lda     kbit
.rang   leax    1,x
        lsra
        bcc     .rang
        clrb                    ; colonne : 1 Shift, 2 Ctrl
        lda     reg1
        bita    #$40
        beq     .shift
        lda     kmod
        bita    #$20
        bne     .ctrl
.shift  incb
.ctrl   lda     kmod
        bita    #$40
        bne     .code
        addb    #2
.code   lda     ,x
        beq     .rien
        bmi     .autre
        tstb
        beq     .trouve
        anda    #$1F
        cmpb    #1
        bne     .trouve
        ora     #$40
        bra     .trouve
.autre  asla
        asla
        ldx     #autres
        leax    b,x
        tfr     a,b
        abx
        lda     ,x
        beq     .rien
        cmpa    #$8A
        beq     .mort
        cmpa    #$8F
        beq     .mort
.trouve ldb     kmort
        beq     .pose
        clr     kmort
        ldx     #voyelles
.voy    cmpa    ,x+
        beq     .accent
        incb
        tst     ,x
        bne     .voy
        bra     .pose
.accent tfr     b,a
.pose   sta     kcode
        sta     krep
        lda     #25             ; une demi-seconde
        sta     kcpt
        rts
.mort   sta     kmort
.rien   clr     kbit
        rts

voyelles fcb    "aeiou",0
* Matrice : un caractère, ou $80 plus le rang dans la table qui suit
touches:
        fcb     $00,$61,$83,$8A,$00,$00,$00,$00 ; PA1
        fcb     $65,$7A,$84,$8B,$78,$73,$71,$77 ; PA2
        fcb     $74,$72,$85,$8C,$76,$66,$64,$63 ; PA3
        fcb     $79,$75,$86,$8D,$91,$68,$67,$62 ; PA4
        fcb     $69,$6F,$87,$8E,$92,$6B,$6A,$6E ; PA5
        fcb     $70,$81,$88,$8F,$93,$6C,$6D,$96 ; PA6
        fcb     $80,$82,$89,$90,$00,$94,$95,$97 ; PA7
* Touches qui ne sont pas des lettres : seule, Shift, Ctrl, Ctrl et Shift
autres:
        fcb     $0B,$0B,$5E,$5E
        fcb     $7F,$7F,$FF,$FF
        fcb     $3B,$2B,$1B,$1B
        fcb     $1B,$1B,$FE,$FE
        fcb     $33,$23,$7E,$81
        fcb     $35,$25,$7D,$83
        fcb     $36,$26,$40,$84
        fcb     $39,$29,$5D,$87
        fcb     $30,$30,$60,$88
        fcb     $0D,$0D,$0D,$0D
        fcb     $31,$21,$5C,$8A
        fcb     $32,$22,$5E,$80
        fcb     $34,$24,$7B,$82
        fcb     $37,$27,$7C,$85
        fcb     $38,$28,$5B,$86
        fcb     $3A,$2A,$3A,$89
        fcb     $2D,$3D,$2D,$8F
        fcb     $20,$20,$00,$00
        fcb     $2C,$3C,$1C,$1C
        fcb     $2E,$3E,$1E,$1E
        fcb     $08,$08,$5F,$5F
        fcb     $09,$09,$1D,$1D
        fcb     $2F,$3F,$1F,$1F
        fcb     $0A,$0A,$0A,$0A
