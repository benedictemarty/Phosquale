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
        lda     ligne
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
        rts

* Dessine la case X à la place du curseur. Perd D.
dessine ldd     ,x
* Dessine à la place du curseur le caractère A, couleurs B : texte dans les bits 7 à 4, fond dans les bits 3 à 0. Perd D.
peint   pshs    d
        bsr     place           ; B = colonne de points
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
* Un octet : à partir de $80, vecteur court de la puce ; sinon place, y dans les bits 6 à 4, x dans les bits 2 à 0 ; $08 : fin ;
* $09 : continue au rang donné par l'octet suivant.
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
.pret   lda     EFCMD           ; attend sur place : 2 200 cycles au plus par caractère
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
.fin    lsrb
        bcc     .arret
        ldb     ,x              ; suite commune à plusieurs lettres
        ldx     #traces
        abx
        bra     .suite
.arret  puls    d
        stb     EFYL
        lda     trait
        sta     EFCTRL2
        puls    x,pc

* Efface le curseur de l'écran : redessine la case. Perd D, X.
cache   lda     cvu
        beq     .fin
        clr     cvu
        bsr     teinter
        jsr     case
        jmp     dessine
.fin    rts

* Dessine le curseur s'il est permis : la case, dans les couleurs courantes échangées. Perd D, X.
montre  lda     curseur
        beq     rien
        sta     cvu
        jsr     case
        lda     couleurs        ; après 04, le curseur garde l'ancienne couleur jusqu'au code suivant
        ldb     #16
        mul
        orb     crayon
        lda     ,x
        jsr     peint
* Un texte affiché laisse aux tracés sa couleur, et le bas de la case suivante comme point courant, à l'exemple de l'original.
* Perd D.
encre   lda     ligne
        ldb     #9
        mul
        negb
        addb    #249
        std     py              ; A = 0
        lda     colonne
        ldb     #6
        mul
        addb    #8
        std     px
* La couleur du texte devient celle des tracés. Perd A.
teinter lda     couleurs
        lsra
        lsra
        lsra
        lsra
        sta     crayon
rien    rts

* Affiche ou exécute A. Perd D, X.
sortie  ldb     seqn
        bne     .param
        cmpa    #$20
        bhs     ecrit
        ldx     #genres
        ldb     a,x
        bne     .debut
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

* 12 n : écrit n modulo 64 fois le caractère de la case d'avant le curseur ; 0 : 256 fois ; en haut à gauche, des espaces
repete  jsr     case
        lda     blanc
        cmpx    #ECRAN
        beq     .pret
        lda     -2,x
.pret   ldb     seqp+3
        andb    #63
        pshs    d
.encore lda     ,s
        bsr     pose
        dec     1,s
        bne     .encore
        puls    d,pc

* Écrit le caractère A sur la case du curseur et avance
ecrit   bsr     pose
        jmp     montre
pose    cmpa    #$94
        blo     .ok
        lda     #$20
.ok     pshs    a
        jsr     case
        puls    a
        ldb     couleurs
        std     ,x
        clr     cvu
        jsr     dessine
        ldb     curseur         ; montré, il donnera le point courant
        beq     .cache
        jsr     teinter
        jmp     avance
.cache  jsr     encre
        jmp     avance

codes   fdb     rien,vaen,ditou,rien,coult,coulf,fenetre,cloche
        fdb     recule,avance,descend,remonte,vide,debut,effbas,effin
        fdb     touteli,rien,repete,rien,curoui,curnon,rouleau,enpage
        fdb     effbas,rien,rien,rien,rien,rien,coin,vaus
* Par code : nombre de paramètres
genres  fcb     0,2,0,0,1,1,4,0,0,0,0,0,0,0,0,0
        fcb     0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,2

* Le curseur peut être hors de la fenêtre, où SWI 01 le place librement : il s'y déplace sans défiler ni changer de ligne.
* C = 1 s'il est dehors. Perd A.
dehors  lda     ligne
        cmpa    fen0
        blo     .fin
        lda     fen1
        cmpa    ligne
        blo     .fin
        lda     colonne
        cmpa    fen0+1
        blo     .fin
        lda     fen1+1
        cmpa    colonne
.fin    rts
* A = première, ou dernière colonne permise au curseur ; C comme dehors
premc   bsr     dehors
        lda     #1
        bcs     .fin
        lda     fen0+1
.fin    rts
dernc   bsr     dehors
        bcc     .fin            ; A = fen1+1
        lda     #COLONNES
.fin    rts

avance  lda     colonne
        cmpa    fen1+1
        beq     .voir
        cmpa    #COLONNES
        bne     .plus
.voir   bsr     dernc
        cmpa    colonne
        beq     .bout
.plus   inc     colonne
        rts
.bout   bcs     fait1           ; la comparaison laisse C = 0
        bsr     dehors
        bcs     fait1
        bsr     debut
* Ligne suivante ; au bas de la fenêtre, défile ou repart en haut. De dehors : à la place « suite »
descend bsr     dehors
        bcs     perdu
        lda     ligne
        cmpa    fen1
        blo     .plus
        lda     fen0
        tst     page
        lbeq    defile
        sta     ligne
        rts
.plus   inc     ligne
fait1   rts
perdu   ldd     suite
        bra     va
debut   bsr     premc
        sta     colonne
        rts
recule  bsr     premc
        cmpa    colonne
        beq     .bord
        dec     colonne
        rts
.bord   bsr     dehors
        bcs     fait1
        sta     colonne         ; A = fen1+1
remonte lda     fen0
        cmpa    ligne
        bhs     .haut
        dec     ligne
        rts
.haut   bsr     dehors
        bcs     fait1
        lda     fen1
        sta     ligne
        rts
* 1E : en haut à gauche de la fenêtre
coin    ldd     fen0
va      std     ligne
        rts
* Appelées avec A non nul
curoui  sta     curseur
        rts
curnon  lda     curseur
        beq     .fin
        clr     curseur
        jmp     encre
.fin    rts
enpage  sta     page
        rts
rouleau clr     page
        rts

* 01 l c, dans l'écran, sans égard à la fenêtre. Colonne trop grande ou ligne 0 : rien. Ligne trop grande : la colonne seule.
* Colonne 0 : la première.
vaen    ldd     seqp+2
        anda    #63
        beq     .fin
        andb    #63
        cmpb    #COLONNES
        bhi     .fin
        cmpa    #LIGNES
        bhi     .col
        sta     ligne
.col    tstb
        bne     .pose
        incb
.pose   stb     colonne
.fin    rts

* 1F l c, comme sur Minitel. c >= $40 : ligne l modulo 64 plus 1, colonne c - $40. Sinon les deux chiffres du numéro
* de la ligne, plus 1, et la colonne 2, comme sur l'original. Hors de l'écran : rien.
vaus    ldd     seqp+2
        anda    #$7F
        cmpb    #$40
        bhs     .col
        anda    #15
        andb    #15
        pshs    b
        ldb     #10
        mul
        addb    ,s+
        tfr     b,a
        ldb     #2
        bra     .pose
.col    andb    #63
        beq     .fin
        cmpb    #COLONNES
        bhi     .fin
        tsta
        beq     .fin
        anda    #63
.pose   inca
        cmpa    #LIGNES
        bhi     .fin
        std     ligne
.fin    rts

* 02 : la place du curseur, à lire comme au clavier
ditou   ldd     ligne
        adda    #$40
        bsr     ajoute
        lda     colonne
        adda    #$40
* Ajoute A aux caractères à lire. Perd B, X.
ajoute  tsta                    ; 0 : rien à lire
        beq     .plein
        ldb     nfile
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
* Prend les couleurs A. Perd D.
metsa   sta     couleurs
        rts

* 06 l0 c0 l1 c1. Une borne nulle ou trop grande rend l'écran entier. Bornes inversées : le curseur est toujours dehors.
fenetre ldx     #seqp
        ldb     #LIGNES
.borne  lda     ,x
        anda    #63
        lbeq    fenent
        sta     ,x+
        pshs    b
        cmpa    ,s+
        lbhi    fenent
        eorb    #49             ; LIGNES et COLONNES tour à tour
        cmpx    #seqp+4
        bne     .borne
        ldd     seqp+2
        std     fen1
        ldd     seqp
        std     fen0
        jmp     va

cloche  ldx     #sonnette
* Envoie à l'AY les paires (registre, donnée) en X, jusqu'à un registre négatif. Perd D, X.
son     ldd     ,x++
        bmi     .fin
        std     AY
        bra     son
.fin    rts

* Efface la fenêtre, curseur en haut à gauche
vide    jsr     teinter
        ldd     fen0
        std     ligne
        std     suite
        cmpd    #$0101
        bne     videpar
        jsr     dims
        cmpd    fen1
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
        ldx     #ECRAN
        lda     #$20
.case   std     ,x++
        cmpx    #ECRANF
        bne     .case
        clr     cvu
        rts
videpar lda     couleurs
        anda    #15
        jsr     couleur
        lda     fen0
        deca
        bsr     sous
        ldd     fen0
        std     ligne
        std     suite
        rts

touteli ldx     ligne
        pshs    x
        lda     fen0+1
        sta     colonne
        jsr     effbas
        jmp     rends
* 0E, 18 : comme sur l'original, écrit autant d'espaces qu'il y a de cases jusqu'au bord, puis remet le curseur. Sur la dernière
* ligne, le dernier fait donc défiler, sauf en mode page ; à gauche de la fenêtre, la suite va sur les lignes d'après.
effbas  ldx     ligne
        pshs    x
        jsr     dernc
        suba    colonne
        inca
        pshs    a
.case   lda     #$20
        jsr     pose
        dec     ,s
        bne     .case
        leas    1,s
       lbra     rends
* 0F : les colonnes de la fenêtre sur les lignes suivantes, puis la fin de la ligne
effin   ldd     fen0            ; le code 0A ira au début de la ligne suivante, comme sur l'original
        lda     ligne
        cmpa    #LIGNES
        bhs     .suite
        inca
.suite  std     suite
        lda     couleurs
        anda    #15
        jsr     couleur
        lda     ligne
        bsr     sous
        bra     effbas

* Efface les colonnes de la fenêtre, de la ligne sous A à la dernière, sans joints. Comme sur l'original, le nombre de lignes de
* points est pris modulo 256, 0 valant 256 : depuis la dernière ligne ou plus bas, l'effacement remonte du bas de la fenêtre et
* reprend par le bas de l'écran, à l'image seulement ; un défilement ne redessine ensuite que les cases qui changent. Perd D, X, Y.
sous    ldx     ligne
        pshs    a,x
        lda     fen1
        suba    ,s
        ldb     #9
        mul
        pshs    b
        jsr     attend
        clr     EFDY            ; le type de trait reste celui des tracés, comme sur l'original
        ldd     fen1
        subb    fen0+1
        incb
        lda     #6
        mul
        decb
        stb     EFDX
        lda     fen1
        ldb     #9
        mul
        negb
        addb    #249
        clra
        std     EFY
        lda     fen0+1
        ldb     #6
        mul
        addb    #2
        std     EFX
.trait  jsr     attend
        stb     EFXL
        lda     #$10
        sta     EFCMD
        jsr     attend
        inc     EFYL
        dec     ,s
        bne     .trait
        leas    1,s
        puls    a
        ldb     fen1            ; cases oubliées : jusqu'à cette ligne, ou la dernière de l'écran en partant de plus bas
        cmpa    fen1
        blo     .borne
        ldb     #LIGNES
.borne  pshs    b
.ligne  inca
        cmpa    ,s
        bhi     .fin
        ldb     fen0+1
        std     ligne
        jsr     case
        ldy     blanc
        ldb     fen1+1
        subb    colonne
.case   sty     ,x++
        decb
        bpl     .case
        lda     ligne
        bra     .ligne
.fin    leas    1,s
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
        jsr     dernc
        suba    colonne
        tfr     a,b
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
        lbeq    defbas
        jsr     debut
        jsr     case
        jsr     place
        ldb     EFXL
        stb     col40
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
        ldb     col40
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
        ldb     col40
        stb     EFXL
        ldb     r1texte
        stb     REG1
        sta     EFCMD
.suite  ldb     col40
        addb    #6
        stb     col40
        leax    2,x
        dec     reste
        bne     .case
        inc     ligne
        bra     .ligne
.accent jsr     attend
        ldb     col40
        stb     EFXL
        ldb     r1texte
        stb     REG1
        jsr     accent
        bra     .suite
defbas  jsr     debut
        jsr     finlig
        jmp     rends
* Reprend la fenêtre entière et l'état de départ du texte, sans effacer
entier  clr     seqn
        lda     #$20
        sta     blanc
        sta     curseur
        ldd     #$0101
        std     suite
fenent  ldd     #$0101
        std     fen0
        std     ligne
        bsr     dims
        std     fen1
        rts
* D = dernière ligne et dernière colonne de l'écran
dims    ldd     #LIGNES*256+COLONNES
        rts

* SWI 20 et 21 : mode graphique, écran noir ; les couleurs du texte et des tracés restent ; point courant en (0, 0)
graphe  clr     curseur
        clra
        clrb
        std     px
        std     py
        bsr     typetr
        ldb     #15
        jmp     efftout
* SWI 22 : mode texte
modetxt bsr     entier          ; le curseur attend le prochain caractère pour paraître
        jsr     teinter
        jsr     vide
        sta     cvu             ; comme s'il était dessiné : le prochain code rend aux tracés la couleur du texte
        rts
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
rangs   fcb     0,15,19,31,40,55,67,78,87,99
        fcb     108,114,120,126,136,149,155,160,165,170,175
traces
        fcb     $10,$F9,$FB,$34,$FF,$30,$F9,$A9,$54,$D3,$14,$AF,$23,$FB,$08 ; 7F grise
        fcb     $73,$AF,$09,57 ; 80 é
        fcb     $10,$9A,$E0,$34,$94,$63,$A9,$62,$8A,$71,$AF,$08 ; 81 ñ
        fcb     $30,$D1,$24,$AF,$C6,$AB,$72,$80,$08 ; 82 ¿
        fcb     $13,$E6,$74,$E6,$60,$AD,$C0,$33,$C6,$AB,$33,$AD,$33,$A9,$08 ; 83 §
        fcb     $71,$AD,$13,$C6,$AB,$92,$A9,$C0,$AD,$31,$E0,$08 ; 84 è
        fcb     $71,$AD,$50,$9C,$AD,$A0,$A9,$54,$9C,$8C,$08 ; 85 ù
        fcb     $40,$94,$D5,$D1,$51,$C0,$12,$AF,$08 ; 86 ç
        fcb     $71,$AD,$31,$E0,$D3,$A6,$12,$A6,$AB,$14,$D3,$08 ; 87 à
        fcb     $53,$8A,$60,$8C,$72,$A6,$41,$A0,$08 ; 88 °
        fcb     $12,$9A,$8A,$72,$80,$08 ; 89 ¡
        fcb     $71,$80,$73,$80,$09,89 ; 8A ä
        fcb     $71,$80,$73,$80,$09,57 ; 8B ë
        fcb     $71,$80,$73,$80,$51,$A0,$9C,$13,$C6,$08 ; 8C ï
        fcb     $71,$80,$73,$80,$13,$C6,$AB,$92,$A9,$C0,$AD,$94,$08 ; 8D ö
        fcb     $71,$80,$73,$80,$09,69 ; 8E ü
        fcb     $61,$A9,$AD,$09,89 ; 8F â
        fcb     $61,$A9,$AD,$09,57 ; 90 ê
        fcb     $61,$A9,$AD,$09,130 ; 91 î
        fcb     $61,$A9,$AD,$09,140 ; 92 ô
        fcb     $61,$A9,$AD,$09,69 ; 93 û
