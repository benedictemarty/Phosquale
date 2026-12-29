* SPDX-License-Identifier: EUPL-1.2
* Bloc commun : assemblé à la même adresse dans les deux banques, pour passer de l'une à l'autre.
* Rien que des étiquettes locales : la banque 0 les nomme C0.xxx, la banque 1 C1.xxx.

* Entrées directes. BSR range l'adresse du numéro qui suit.
        jmp     .chaud
        bsr     .direct         ; F103
        fcb     $4A
        bsr     .direct         ; F106
        fcb     $00
        bsr     .direct         ; F109
        fcb     $49
        bsr     .direct         ; F10C
        fcb     $03
        bsr     .direct         ; F10F
        fcb     $01
.rts    rts                     ; F112
        bsr     .direct         ; F113
        fcb     $14

* Bâtit la même pile que SWI, avec un retour par .rts
.direct pshs    cc,a,b,dp,x,y,u
        ldx     10,s
        ldb     ,x
        ldx     #.rts
        stx     10,s
        bra     .appel

* Répartiteur des SWI. Une fonction reçoit A, B, X et les masques de l'appelant, U = pile des registres (0 CC, 1 A, 2 B,
* 3 DP, 4 X, 6 Y, 8 U), DP = page du système. Elle garde U, perd le reste, et rend ses résultats dans la pile.
.swi    ldx     10,s
        ldb     ,x+
        stx     10,s
        cmpb    #$48
        bhi     .fin
.appel  tfr     s,u
        lda     #VARS/256
        tfr     a,dp
        lda     BANQUE
        pshs    a
        beq     .zero
        clra
        bsr     .banque
.zero   aslb
        ldx     #fonctions
        abx
        ldy     ,x              ; bit 15 à 0 : fonction de la banque 1
        bmi     .ici
        leay    $8000,y
.att2   lda     EFCMD           ; comme .banque, sans le détour : points et segments passent ici
        bita    #4
        beq     .att2
        lda     reg1
        ora     #$80
        sta     reg1
        sta     REG1
.ici
        ldb     ,u
        ldx     4,u
        tfr     b,cc
        ldd     1,u
        jsr     ,y
        puls    a
        cmpa    BANQUE
        beq     .fin
.att3   lda     EFCMD           ; le tracé est fini quand l'appelant reprend
        bita    #4
        beq     .att3
        lda     reg1
        eora    #$80
        sta     reg1
        sta     REG1
.fin    puls    cc,a,b,dp,x,y,u,pc

* A = 0 ou $80 : passe dans cette banque. Perd A.
.banque pshs    a
        bsr     .attend
        lda     reg1
        anda    #$7F
        ora     ,s+
* Écrit A dans REG1 et sa copie. Garde tout.
.reg1   sta     reg1
        sta     REG1
        rts

* Attend que l'EF9365 soit prêt. Garde A, B, X, Y, U.
.attend pshs    a
.att1   lda     EFCMD
        bita    #4
        beq     .att1
        puls    a,pc

* A = couleur, 0 à 15 : la donne au prochain tracé. Garde B, X, Y, perd A.
.couleur pshs   a
.cou1   lda     EFCMD           ; comme .attend, sans le détour : chaque caractère passe ici
        bita    #4
        beq     .cou1
        bra     .cou2
* La même chose quand l'EF9365 est déjà prêt
.teinte pshs    a
.cou2   lda     reg1
        anda    #$F0
        ora     ,s+
        bra     .reg1

* Attend X fois 865 cycles, à peu près une milliseconde. Perd X.
.pause  pshs    b
.pau1   ldb     #171
.pau2   decb
        bne     .pau2
        leax    -1,x
        bne     .pau1
        puls    b,pc

* Range Z dans le CC rendu à l'appelant. Garde A, perd B.
.rendz  tfr     cc,b
        andb    #4
        pshs    b
        ldb     ,u
        andb    #$FB
        orb     ,s+
        stb     ,u
        rts

.chaud  orcc    #$50
        lds     #PILE
        lda     #VARS/256
        tfr     a,dp
        clra
        bsr     .banque
        jmp     invitation
.froid  orcc    #$50
        clr     REG1
        jmp     demarre

.vswi3  jmp     [VSWI3]
.vswi2  jmp     [VSWI3+2]
.vfirq  jmp     [VSWI3+4]
.virq   jmp     [VSWI3+6]
.vswi   jmp     [VSWI3+8]
.vnmi   jmp     [VSWI3+10]
.rti    rti
