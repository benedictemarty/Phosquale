* SPDX-License-Identifier: EUPL-1.2
* Dessin des caractères de 64 colonnes, banque 1. Tout est tracé par vecteurs verticaux, plume continue.
* r1fond et r1texte sont prêts à mettre dans REG1.

* Monte une ligne : reste cases à partir de X, prises 64 octets plus loin ; ne dessine que celles qui changent
ligne64 ldb     reste
.case   lda     64,x
        cmpa    ,x+
        bne     .change
.suite  decb
        bne     .case
        rts
.change pshs    b,x
        sta     -1,x
        bmi     .un
        ldd     teinte0
        bra     .teinte
.un     ldd     teinte1
.teinte std     r1fond
        tfr     x,d             ; les lignes de cases commencent à un multiple de 64
        decb
        aslb
        aslb
        stb     colx
        ldb     -1,x
        andb    #$7F
        bsr     cell64
        puls    b,x
        bra     .suite

* Dessine le caractère B, puis le curseur sur la case voisine
duo64   bsr     cell64
        ldd     r1fond
        exg     a,b
        std     r1fond
        lda     colx
        adda    #4
        sta     colx
        inc     cvu
        ldb     voisin
* Dessine le caractère B en colx, ybas : un pavé dans la couleur de fond, puis le caractère. Perd D, X, Y.
cell64  lda     ybas
        inca
        sta     EFYL
        ldy     colh
        sty     EFX
        lda     r1fond
        sta     REG1
        lda     #$0B
        sta     EFCMD
        lda     #3
        mul
        addd    #police-$21*3
        tfr     d,x
.pret   lda     EFCMD
        bita    #4
        beq     .pret
        lda     r1texte
        sta     REG1
        tst     cvu
        beq     .lettre
        dec     EFXL            ; le pavé du curseur n'a que trois colonnes
        ldd     #$0712
        sta     EFDY
        stb     EFCMD
.pret2  lda     EFCMD
        bita    #4
        beq     .pret2
.lettre cmpx    #police         ; espace, ou case perdue
        blo     .fin
        sty     EFX
        bsr     .colonne
        bsr     .colonne
* Une colonne : un octet, le bas au bit 0 ; un vecteur par suite de points
.colonne ldb    ,x+
        beq     .droite
        lda     ybas
.vide   inca
        lsrb
        bcc     .vide
        sta     EFYL
        lda     #-1
.plein  inca
        lsrb
        bcs     .plein
        sta     EFDY
        lda     #$12
        sta     EFCMD
.pret3  lda     EFCMD
        bita    #4
        beq     .pret3
        lda     EFYL            ; le vecteur s'arrête sur son dernier point
        inca
        tstb
        bne     .vide
.droite inc     EFXL
.fin    rts

* Trois colonnes par caractère, de $21 à $7F ; le bit 0 est la rangée des jambages
police
        fcb     $00,$FA,$00             ; !
        fcb     $C0,$00,$C0             ; "
        fcb     $7C,$28,$7C             ; #
        fcb     $24,$D6,$48             ; $
        fcb     $8E,$10,$E2             ; %
        fcb     $6C,$92,$0E             ; &
        fcb     $00,$C0,$00             ; '
        fcb     $00,$7C,$82             ; (
        fcb     $82,$7C,$00             ; )
        fcb     $54,$38,$54             ; *
        fcb     $10,$38,$10             ; +
        fcb     $01,$06,$00             ; ,
        fcb     $10,$10,$10             ; -
        fcb     $00,$02,$00             ; .
        fcb     $06,$38,$C0             ; /
        fcb     $7C,$82,$7C             ; 0
        fcb     $42,$FE,$02             ; 1
        fcb     $46,$9A,$62             ; 2
        fcb     $82,$92,$6C             ; 3
        fcb     $F8,$08,$3E             ; 4
        fcb     $F2,$92,$8C             ; 5
        fcb     $7C,$92,$8C             ; 6
        fcb     $80,$9E,$E0             ; 7
        fcb     $6C,$92,$6C             ; 8
        fcb     $62,$92,$7C             ; 9
        fcb     $00,$22,$00             ; :
        fcb     $01,$26,$00             ; ;
        fcb     $10,$28,$44             ; <
        fcb     $28,$28,$28             ; =
        fcb     $44,$28,$10             ; >
        fcb     $80,$9A,$60             ; ?
        fcb     $7C,$B2,$72             ; @
        fcb     $7E,$90,$7E             ; A
        fcb     $FE,$92,$6C             ; B
        fcb     $7C,$82,$82             ; C
        fcb     $FE,$82,$7C             ; D
        fcb     $FE,$92,$82             ; E
        fcb     $FE,$90,$80             ; F
        fcb     $7C,$82,$9E             ; G
        fcb     $FE,$10,$FE             ; H
        fcb     $82,$FE,$82             ; I
        fcb     $04,$02,$FC             ; J
        fcb     $FE,$28,$C6             ; K
        fcb     $FE,$02,$02             ; L
        fcb     $FE,$60,$FE             ; M
        fcb     $FE,$80,$7E             ; N
        fcb     $FE,$82,$FE             ; O
        fcb     $FE,$90,$60             ; P
        fcb     $FC,$84,$FE             ; Q
        fcb     $FE,$90,$6E             ; R
        fcb     $62,$92,$8C             ; S
        fcb     $80,$FE,$80             ; T
        fcb     $FE,$02,$FE             ; U
        fcb     $F8,$06,$F8             ; V
        fcb     $FE,$0C,$FE             ; W
        fcb     $C6,$38,$C6             ; X
        fcb     $E0,$1E,$E0             ; Y
        fcb     $86,$BA,$C2             ; Z
        fcb     $00,$FE,$82             ; [
        fcb     $C0,$38,$06             ; \
        fcb     $82,$FE,$00             ; ]
        fcb     $40,$80,$40             ; ^
        fcb     $01,$01,$01             ; _
        fcb     $80,$40,$00             ; `
        fcb     $24,$2A,$1E             ; a
        fcb     $FE,$22,$1C             ; b
        fcb     $1C,$22,$22             ; c
        fcb     $1C,$22,$FE             ; d
        fcb     $1C,$2A,$1A             ; e
        fcb     $10,$7E,$90             ; f
        fcb     $19,$25,$3E             ; g
        fcb     $FE,$20,$1E             ; h
        fcb     $22,$BE,$02             ; i
        fcb     $02,$21,$BE             ; j
        fcb     $FE,$08,$36             ; k
        fcb     $80,$FE,$02             ; l
        fcb     $3E,$30,$3E             ; m
        fcb     $3E,$20,$1E             ; n
        fcb     $1C,$22,$1C             ; o
        fcb     $3F,$24,$18             ; p
        fcb     $18,$24,$3F             ; q
        fcb     $3E,$10,$20             ; r
        fcb     $12,$2A,$24             ; s
        fcb     $20,$FC,$22             ; t
        fcb     $3E,$02,$3E             ; u
        fcb     $38,$06,$38             ; v
        fcb     $3E,$0C,$3E             ; w
        fcb     $36,$08,$36             ; x
        fcb     $39,$05,$3E             ; y
        fcb     $26,$2A,$32             ; z
        fcb     $10,$6C,$82             ; {
        fcb     $00,$FE,$00             ; |
        fcb     $82,$6C,$10             ; }
        fcb     $18,$10,$30             ; ~
        fcb     $AA,$55,$AA             ; pavé grisé
