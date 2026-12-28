* SPDX-License-Identifier: EUPL-1.2
* Texte en 64 colonnes, banque 0 : cases, couleurs, effacement, défilement. Le dessin est en banque 1, police.inc.
* Chaque ligne a deux jeux de couleurs et un état : bit 0, le prochain jeu à remplacer ; bit 1, les deux ont servi ;
* bit 7, un troisième est venu, donc l'écran peut montrer des couleurs oubliées.

* X = case du curseur. Perd D.
case64  lda     ligne
        ldb     #64
        mul
        addd    #CASES-65
        tfr     d,x
        ldb     colonne
        abx
        rts
* X = couleurs de la ligne du curseur. Perd D.
jeux    lda     ligne
        ldb     #3
        mul
        ldx     #ECRAN-3
        abx
        rts

* B = 0 ou $80 : le jeu de la ligne X qui a les couleurs A ; au besoin, elles remplacent le plus ancien. Garde X.
jeu     cmpa    ,x
        beq     .zero
        cmpa    1,x
        beq     .un
        ldb     2,x
        bitb    #2
        beq     .libre
        orb     #$80
.libre  orb     #2
        eorb    #1
        stb     2,x
        andb    #1
        eorb    #1
        sta     b,x
        tstb
        beq     .zero
.un     ldb     #$80
        rts
.zero   clrb
        rts

* D = valeurs de REG1, banque 1, pour le fond et pour le texte des couleurs B
teintes pshs    b
        lda     reg1
        anda    #$70
        ora     #$80
        sta     r1haut
        lsrb
        lsrb
        lsrb
        lsrb
        orb     r1haut
        puls    a
        anda    #15
        ora     r1haut
        rts

* colx et ybas : la case du curseur à l'écran. Perd D.
place64 lda     colonne
        deca
        asla
        asla
        sta     colx
* Juste sous la ligne du curseur. Perd D.
base    lda     ligne
        ldb     #9
        mul
        negb
        addb    #248
        stb     ybas
        rts

* D = caractère et couleurs de la case du curseur. Perd X.
lis64   bsr     case64
        lda     ,x
        pshs    a
        bsr     jeux
        ldb     ,x
        lda     ,s+
        bpl     .fin
        ldb     1,x
        anda    #$7F
.fin    rts

* Le curseur : la case, dans les couleurs courantes échangées
montre64 bsr    lis64
        ldb     couleurs
        bra     peint64
cache64 bsr     lis64
* Dessine à la place du curseur le caractère A, couleurs B. Perd D, X, Y.
peint64 ldy     #cell64
peintre pshs    a
        bsr     teintes
        tst     cvu
        beq     .droit
        exg     a,b
.droit  std     r1fond
        bsr     place64
        puls    b
* Appelle Y en banque 1, trait continu
dessin  lda     EFCMD
        bita    #4
        beq     dessin
        clr     EFCTRL2
        clr     EFY
        clr     colh
        lda     #$12            ; le pavé de 4 x 4 couvre 4 x 8 points
        sta     EFCSIZE
        jsr     C0.vers1
        lda     #$11
        sta     EFCSIZE
retrait lda     trait
        sta     EFCTRL2
        rts

* Écrit le caractère A et avance
ecrit64 cmpa    #$80
        blo     .simple
        ldx     #lettres+128
        lda     a,x
.simple pshs    a
        jsr     jeux
        lda     couleurs
        jsr     jeu
        orb     ,s
        pshs    b
        jsr     case64
        puls    b
        stb     ,x
        clr     cvu
        lda     curseur
        beq     .seul
        lda     colonne
        cmpa    fen1+1
        beq     .seul
        lda     1,x             ; le curseur va sur la case voisine : les deux d'un coup
        anda    #$7F
        sta     voisin
        ldy     #duo64
        puls    a
        ldb     couleurs
        bsr     peintre
        inc     colonne
        rts
.seul   puls    a
        ldb     couleurs
        bsr     peint64
        jsr     avance
        jmp     montre

* Z = 1 si du curseur à la fin de la fenêtre il y a toute une ligne d'écran. Perd A.
pleine  lda     colonne
        deca
        bne     .fin
        lda     fen1+1
        cmpa    #64
.fin    rts

* Efface du curseur à la fin de la ligne, par huit traits. Perd D, X.
finlig64 jsr    jeux
        bsr     pleine
        bne     .part
        lda     couleurs
        sta     ,x
        sta     1,x
        ldb     #1
        stb     2,x
        clrb
        bra     .bit
.part   lda     couleurs
        jsr     jeu
.bit    orb     #$20
        pshs    b
        jsr     case64
        puls    b
        lda     fen1+1
        suba    colonne
        inca
        pshs    a
.case   stb     ,x+
        deca
        bne     .case
        lda     couleurs
        anda    #15
        jsr     couleur
        clr     EFCTRL2
        puls    a
        asla
        asla
        deca
        sta     EFDX
        jsr     place64
        clr     EFY
        clr     colh
        ldx     colh
        ldb     #8
        pshs    b
        ldb     ybas
        incb
.trait  jsr     attend
        stb     EFYL
        stx     EFX
        lda     #$10
        sta     EFCMD
        incb
        dec     ,s
        bne     .trait
        puls    a
        jsr     attend
        jmp     retrait

* Toutes les cases vides, couleurs B ; X = ECRAN
remplit64 lda   #1
.ligne  stb     ,x+
        stb     ,x+
        sta     ,x+
        cmpx    #CASES
        bne     .ligne
        ldd     #$2020
.case   std     ,x++
        cmpx    #CASESF
        bne     .case
        clr     cvu
        rts

* Monte la fenêtre d'une ligne. Une ligne entière emporte ses deux jeux ; un bout de ligne les mêle à ceux qu'il trouve.
defile64 ldx    ligne
        pshs    x
        lda     fen0
        sta     ligne
.ligne  lda     ligne
        cmpa    fen1
        lbeq    defbas
        jsr     debut
        jsr     jeux
        ldd     #$0080
        std     bit0
        jsr     pleine
        bne     .part
        lda     2,x
        anda    #$80
        sta     force
        ldd     3,x
        cmpd    ,x
        beq     .pareil
        inc     force
.pareil std     ,x
        lda     5,x
        anda    #3
        sta     2,x
        lda     force
        beq     .peint          ; mêmes couleurs : les cases pareilles restent
        bra     .tout
.part   lda     3,x
        jsr     jeu
        stb     bit0
        lda     4,x
        jsr     jeu
        stb     bit1
* Tout est à redessiner : aucune case ne vaut 0
.tout   jsr     case64
        bsr     .compte
.case   ldb     64,x
        bmi     .un
        orb     bit0
        bra     .range
.un     andb    #$7F
        orb     bit1
.range  stb     64,x
        clr     ,x+
        deca
        bne     .case
.peint  jsr     jeux
        ldb     ,x
        jsr     teintes
        std     teinte0
        ldb     1,x
        jsr     teintes
        std     teinte1
        jsr     base
        jsr     case64
        bsr     .compte
        sta     reste
        ldy     #ligne64
        jsr     dessin
        inc     ligne
        jmp     .ligne
.compte lda     fen1+1
        suba    colonne
        inca
        rts

* Lettres sans accent de $80 à $93
lettres fcb     "en?Seuca",$27,"!aeiouaeiou"
