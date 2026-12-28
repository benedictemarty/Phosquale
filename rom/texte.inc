* SPDX-License-Identifier: EUPL-1.2
* Écran texte. ECRAN garde le code et les couleurs de chaque case ; seules celles qui changent sont redessinées.

* X = adresse de la case du curseur. Perd D.
case    lda     ligne
        ldb     #COLONNES*2
        mul
        addd    #ECRAN-COLONNES*2-2
        tfr     d,x
        ldb     colonne
        abx
        abx
        rts

* Place l'EF9365 en bas à gauche de la case du curseur. Perd D.
place   lda     EFCMD
        bita    #4
        beq     place
        lda     colonne
        ldb     #6
        mul
        addb    #2
        std     EFX
        lda     ligne
        ldb     #9
        mul
        negb
        addb    #249
        std     EFY
        rts

* Dessine la case X à la place du curseur. Perd D.
dessine ldd     ,x
* Dessine à la place du curseur le caractère A, couleurs B : texte dans les bits 7 à 4, fond dans les bits 3 à 0. Perd D.
peint   pshs    d
.pret   lda     EFCMD
        bita    #4
        beq     .pret
        lda     ligne           ; comme place
        ldb     #9
        mul
        negb
        addb    #249
        std     EFY
        lda     colonne
        ldb     #6
        mul
        addb    #2
        std     EFX
        lda     1,s
        anda    #15
        jsr     teinte
        lda     #$0A            ; pavé
        sta     EFCMD
        lda     ,s
        cmpa    #$21
        blo     .fin
.pave   lda     EFCMD
        bita    #4
        beq     .pave
        stb     EFXL            ; revient sous le pavé
        lda     1,s
        lsra
        lsra
        lsra
        lsra
        jsr     teinte
        lda     ,s
        cmpa    #$7F
        bhs     .accent
        sta     EFCMD
.fin    puls    d,pc
.accent bsr     accent
        puls    d,pc

* Dessine le caractère A, de $7F à $93, à la place de l'EF9365, qui garde sa ligne. Perd D.
* Un octet : à partir de $80, vecteur court de la puce ; sinon place, y dans les bits 6 à 4, x dans les bits 2 à 0 ; $08 : fin.
accent  pshs    x
        suba    #$7F
        ldx     #rangs
        ldb     a,x
        ldx     #traces
        abx
        jsr     attend
        clr     EFCTRL2         ; trait continu
        lda     EFXL
        ldb     EFYL
        pshs    d
.suite  ldb     ,x+
.pret   lda     EFCMD           ; attend sur place : 1 900 cycles au plus par caractère
        bita    #4
        beq     .pret
        tstb
        bpl     .place
        stb     EFCMD
        bra     .suite
.place  bitb    #8
        bne     .fin
        tfr     b,a
        anda    #7
        adda    ,s
        sta     EFXL
        lsrb
        lsrb
        lsrb
        lsrb
        addb    1,s
        stb     EFYL
        bra     .suite
.fin    puls    d
        stb     EFYL
        lda     trait
        sta     EFCTRL2
        puls    x,pc

* Efface le curseur de l'écran : redessine la case. Perd D, X.
cache   tst     cvu
        beq     .fin
        clr     cvu
        jsr     case
        jmp     dessine
.fin    rts

* Dessine le curseur s'il est permis : la case, dans les couleurs courantes échangées. Perd D, X.
montre  lda     curseur
        beq     .fin
        sta     cvu
        jsr     case
        lda     couleurs
        ldb     #16
        mul
        pshs    a
        orb     ,s+
        lda     ,x
        jmp     peint
.fin    rts

* Affiche ou exécute A. Perd D, X.
sortie  ldb     seqn
        bne     .param
        cmpa    #$20
        bhs     ecrit
        cmpa    #$18
        bhi     .rien
        ldb     #2
        cmpa    #$01
        beq     .debut
        ldb     #4
        cmpa    #$06
        beq     .debut
        ldb     #1
        cmpa    #$04
        beq     .debut
        cmpa    #$05
        beq     .debut
.fait   pshs    a
        bsr     cache
        puls    a
        asla
        ldx     #codes
        jsr     [a,x]
        bra     montre
.debut  sta     seqcode
        stb     seqn
.rien   rts
.param  ldx     #seqp+4
        negb
        sta     b,x
        dec     seqn
        bne     .rien
        lda     seqcode
        bra     .fait

* Écrit le caractère A sur la case du curseur et avance
ecrit   cmpa    #$94
        blo     .ok
        lda     #$20
.ok     pshs    a
        jsr     case
        puls    a
        ldb     couleurs
        std     ,x
        clr     cvu
        jsr     dessine
        bsr     avance
        bra     montre

codes   fdb     rien,vaen,ditou,rien,coult,coulf,fenetre,cloche
        fdb     recule,avance,descend,remonte,vide,debut,finlig,finfen
        fdb     touteli,rien,rien,rien,curoui,curnon,rouleau,enpage,finlig

avance  inc     colonne
        lda     colonne
        cmpa    fen1+1
        bls     fait1
        bsr     debut
* Ligne suivante ; au bas de la fenêtre, défile ou repart en haut
descend lda     ligne
        cmpa    fen1
        blo     .plus
        lda     fen0
        tst     page
        lbeq    defile
        sta     ligne
        rts
.plus   inc     ligne
fait1   rts
debut   lda     fen0+1
        sta     colonne
rien    rts
recule  dec     colonne
        lda     colonne
        cmpa    fen0+1
        bhs     fait1
        lda     fen1+1
        sta     colonne
remonte dec     ligne
        lda     ligne
        cmpa    fen0
        bhs     fait1
        lda     fen1
        sta     ligne
        rts
* Appelées avec A non nul
curoui  sta     curseur
        rts
curnon  clr     curseur
        rts
enpage  sta     page
        rts
rouleau clr     page
        rts

* 01 l c. Colonne trop grande ou ligne avant la première : rien. Ligne trop grande : la colonne seule.
* Colonne avant la première : la première.
vaen    ldd     seqp+2
        anda    #63
        andb    #63
        cmpb    fen1+1
        bhi     .fin
        cmpa    fen0
        blo     .fin
        cmpa    fen1
        bhi     .col
        sta     ligne
.col    cmpb    fen0+1
        bhs     .pose
        ldb     fen0+1
.pose   stb     colonne
.fin    rts

* 02 : la place du curseur, à lire comme au clavier
ditou   ldd     ligne
        adda    #$40
        bsr     ajoute
        lda     colonne
        adda    #$40
* Ajoute A aux caractères à lire. Perd B, X.
ajoute  ldb     nfile
        cmpb    #NFILE
        bhs     .plein
        ldx     #file
        sta     b,x
        inc     nfile
.plein  rts

coult   lda     seqp+3
        ldb     #16
        mul
        lda     couleurs
        anda    #$0F
        bra     mets
coulf   ldb     seqp+3
        andb    #$0F
        lda     couleurs
        anda    #$F0
mets    pshs    b
        ora     ,s+
        sta     couleurs
        rts

* 06 l0 c0 l1 c1. Une fenêtre impossible est ignorée.
fenetre ldx     #seqp
        ldb     #4
.mod    lda     ,x
        anda    #63
        sta     ,x+
        decb
        bne     .mod
        ldd     seqp
        tsta
        beq     .non
        tstb
        beq     .non
        cmpa    seqp+2
        bhi     .non
        cmpb    seqp+3
        bhi     .non
        ldx     seqp+2
        lda     seqp+2
        cmpa    #LIGNES
        bhi     .non
        lda     seqp+3
        cmpa    #COLONNES
        bhi     .non
        stx     fen1
        ldd     seqp
        std     fen0
        std     ligne
.non    rts

cloche  ldx     #sonnette
* Envoie à l'AY les paires (registre, donnée) en X, jusqu'à un registre négatif. Perd D, X.
son     ldd     ,x++
        bmi     .fin
        std     AY
        bra     son
.fin    rts

* Efface la fenêtre, curseur en haut à gauche
vide    ldd     fen0
        std     ligne
        cmpd    #$0101
        bne     videpar
        ldd     fen1
        cmpd    #LIGNES*256+COLONNES
        bne     videpar
        ldb     couleurs
* Écran entier et toutes ses cases dans la couleur B, bits 3 à 0. Perd D, X.
efftout tfr     b,a
        anda    #15
        pshs    a
        jsr     couleur
        lda     #$0C
        sta     EFCMD
        ldb     couleurs
        andb    #$F0
        orb     ,s+
        lda     #$20
        ldx     #ECRAN
.case   std     ,x++
        cmpx    #ECRANF
        bne     .case
        clr     cvu
        rts
videpar bsr     finfen
        ldd     fen0
        std     ligne
        rts

touteli ldx     ligne
        pshs    x
        jsr     debut
        bsr     finlig
        bra     rends
finfen  ldx     ligne
        pshs    x
.ligne  bsr     finlig
        jsr     debut
        inc     ligne
        lda     ligne
        cmpa    fen1
        bls     .ligne
rends   puls    x
        stx     ligne
        rts

* Efface du curseur à la fin de la ligne, pavé par pavé : la puce avance seule d'une case. Perd D, X, Y.
finlig  jsr     place
        lda     couleurs
        anda    #15
        jsr     couleur
        jsr     case
        ldy     blanc
        ldb     fen1+1
        subb    colonne
.case   sty     ,x++
        jsr     attend
        lda     #$0A
        sta     EFCMD
        decb
        bpl     .case
        rts

* Monte la fenêtre d'une ligne ; le curseur ne bouge pas. Une case change à l'écran si son code ou ses couleurs changent.
* Boucle serrée : 1 000 cases en moins de 200 000 cycles.
defile  ldx     ligne
        pshs    x
        lda     fen0
        sta     ligne
.ligne  lda     ligne
        cmpa    fen1
        lbeq    .bas
        jsr     debut
        jsr     case
        jsr     place
        ldb     EFXL
        stb     colx
        ldb     fen1+1
        subb    colonne
        incb
        stb     reste
        lda     reg1
        anda    #$F0
        sta     r1haut
.case   ldd     COLONNES*2,x
        cmpd    ,x
        beq     .suite
        std     ,x
        andb    #$0F
        orb     r1haut
        stb     r1fond
        ldb     #4
.pret   bitb    EFCMD
        beq     .pret
        ldb     colx
        stb     EFXL
        ldb     r1fond
        stb     REG1
        ldb     #$0A
        stb     EFCMD
        cmpa    #$21
        blo     .suite
        ldb     1,x
        lsrb
        lsrb
        lsrb
        lsrb
        orb     r1haut
        stb     r1texte
        cmpa    #$7F
        bhs     .accent
        ldb     #4
.pret2  bitb    EFCMD
        beq     .pret2
        ldb     colx
        stb     EFXL
        ldb     r1texte
        stb     REG1
        sta     EFCMD
.suite  ldb     colx
        addb    #6
        stb     colx
        leax    2,x
        dec     reste
        bne     .case
        inc     ligne
        bra     .ligne
.accent jsr     attend
        ldb     colx
        stb     EFXL
        ldb     r1texte
        stb     REG1
        jsr     accent
        bra     .suite
.bas    jsr     debut
        jsr     finlig
        jmp     rends
* Reprend la fenêtre entière et l'état de départ du texte, sans effacer
entier  clr     seqn
        clr     page
        ldd     #$0101
        std     fen0
        std     ligne
        stb     curseur
        ldd     #LIGNES*256+COLONNES
        std     fen1
        lda     #$20
        sta     blanc
        rts

* SWI 20 et 21 : mode graphique, écran noir ; les couleurs du texte et des tracés restent
graphe  clr     curseur
        clra
        jsr     typetr
        ldb     #15
        jmp     efftout
* SWI 22 : mode texte
modetxt bsr     entier
        jsr     vide
        jmp     montre
* SWI 23 : remplit l'écran
plein   ldb     crayon
        jsr     efftout
        jmp     montre
* SWI 24 : couleur courante
metscou anda    #15
        sta     crayon
        jmp     couleur
* SWI 25 : type de trait
typetr  anda    #3
        sta     trait
        jsr     attend
        sta     EFCTRL2
        rts

sonnette fcb    0,125,1,0,8,16,11,0,12,12,13,0,7,$3E,$FF
* Dessins de $7F à $93, et leur place dans la liste
rangs   fcb     0,15,26,38,47,62,73,84,93,105,114
        fcb     120,135,149,159,172,185,197,210,219,231
traces
        fcb     $10,$F9,$FB,$34,$FF,$30,$F9,$A9,$54,$D3,$14,$AF,$23,$FB,$08 ; 7F grise
        fcb     $31,$E0,$73,$FF,$94,$11,$C0,$44,$AB,$A6,$08 ; 80 é
        fcb     $10,$9A,$E0,$34,$94,$63,$A9,$62,$8A,$71,$AF,$08 ; 81 ñ
        fcb     $30,$D1,$24,$AF,$C6,$AB,$72,$80,$08 ; 82 ¿
        fcb     $13,$E6,$74,$E6,$60,$AD,$C0,$33,$C6,$AB,$33,$AD,$33,$A9,$08 ; 83 §
        fcb     $71,$FD,$31,$E0,$13,$C6,$AB,$92,$53,$C6,$08 ; 84 è
        fcb     $20,$9A,$24,$9A,$12,$A6,$71,$AD,$23,$AD,$08 ; 85 ù
        fcb     $40,$94,$D5,$D1,$51,$C0,$12,$AF,$08 ; 86 ç
        fcb     $31,$E0,$D3,$14,$D3,$12,$A6,$AB,$71,$AD,$AF,$08 ; 87 à
        fcb     $53,$8A,$60,$8C,$72,$A6,$41,$A0,$08 ; 88 °
        fcb     $12,$9A,$8A,$72,$80,$08 ; 89 ¡
        fcb     $31,$E0,$D3,$12,$A6,$AB,$14,$D3,$71,$80,$51,$A0,$73,$80,$08 ; 8A ä
        fcb     $34,$E6,$20,$92,$13,$C6,$44,$AB,$C6,$71,$80,$73,$80,$08 ; 8B ë
        fcb     $22,$9A,$A6,$13,$C6,$71,$80,$73,$80,$08 ; 8C ï
        fcb     $51,$C0,$24,$92,$40,$94,$13,$C6,$73,$80,$71,$80,$08 ; 8D ö
        fcb     $20,$9A,$24,$9A,$23,$AD,$73,$80,$11,$A0,$71,$80,$08 ; 8E ü
        fcb     $31,$E0,$FB,$8C,$14,$D3,$12,$A6,$AB,$63,$AB,$08 ; 8F â
        fcb     $34,$E6,$11,$C0,$40,$94,$51,$C0,$AD,$61,$A9,$AD,$08 ; 90 ê
        fcb     $52,$9C,$13,$C6,$63,$AB,$51,$8A,$08 ; 91 î
        fcb     $20,$92,$53,$C6,$44,$94,$13,$C6,$61,$A9,$AD,$08 ; 92 ô
        fcb     $44,$9C,$20,$9A,$D1,$D5,$34,$D7,$A6,$08 ; 93 û
