* SPDX-License-Identifier: EUPL-1.2
* Graphiques. X désigne le bloc de l'appelant, jamais modifié sauf par SWI 2E.

* SWI 2D : déplace le point courant
gdepl   ldd     ,x
        std     px
        ldd     2,x
        std     py
        rts
* SWI 2E : dit le point courant
glieu   ldd     px
        std     ,x
        ldd     py
        std     2,x
        rts
* SWI 2A : point. La puce est prête : le répartiteur l'a attendue.
gpoint  bsr     gdepl
        lda     px
        ora     py
        bne     gsuite
        lda     reg1
        anda    #$F0
        ora     crayon
        sta     reg1
        sta     REG1
        ldd     px
        std     EFX
        ldd     py
        std     EFY
        lda     #$80
        sta     EFCMD
        rts
* SWI 2C : segment depuis le point courant
gsuite  bsr     depart
        bra     garrive
* Le départ du prochain segment est le point courant
depart  ldd     px
        std     x0
        ldd     py
        std     y0
        rts
* SWI 2B : segment
gsegm   ldd     ,x++
        std     x0
        ldd     ,x++
        std     y0
garrive bsr     gdepl

* Trace de (x0, y0) à (px, py) compris, dans la couleur courante. Perd D, X, Y.
trace   lda     EFCMD
        bita    #4
        beq     trace
        lda     reg1
        anda    #$F0
        ora     crayon
        sta     reg1
        sta     REG1
        lda     x0
        ora     y0
        ora     px
        ora     py
        bne     .coupe
        ldd     x0              ; tout est visible : un vecteur de l'EF9365
        std     EFX
        ldd     y0
        std     EFY
        lda     #$11
        ldb     px+1
        subb    x0+1
        bcc     .dx
        negb
        ora     #2
.dx     stb     EFDX
        ldb     py+1
        subb    y0+1
        bcc     .dy
        negb
        ora     #4
.dy     stb     EFDY
        sta     EFCMD
.fin    rts

* Sinon point par point, en sautant d'un coup au premier rang k qui peut se voir. Mêmes points que l'EF9365 :
* petit axe = partie entière de (k x pt + (nn - 1) / 2) / nn
.coupe  clr     echange
        ldx     #x0
        jsr     .ecart
        std     nn
        sty     sm
        ldx     #y0
        jsr     .ecart
        std     pt
        sty     sn
        ldy     x0
        ldx     y0
        cmpd    nn
        blo     .ordre
        exg     x,y             ; |dy| >= |dx| : le grand axe est vertical
        inc     echange
        pshs    u
        ldu     nn
        std     nn
        stu     pt
        ldd     sm
        ldu     sn
        stu     sm
        std     sn
        puls    u
.ordre  sty     mj
        stx     mn
        ldd     mj
        tst     sm
        bmi     .baisse
        jsr     oppose
        bmi     .zero
        bra     .rang
.baisse tsta
        bmi     .zero
        subd    #255
        bhi     .rang
.zero   ldd     #0
.rang   std     kk
        ldd     nn
        beq     .moitie
        subd    #1
.moitie lsra
        rorb
        std     km              ; (nn - 1) / 2
        ldd     kk
        beq     .boucle
        cmpd    nn
        bhi     .fin
        bsr     saute
.boucle lda     mj
        bne     .fin            ; sorti de l'écran par le grand axe
        lda     mn
        bne     .suite
        ldb     trait           ; le même pointillé que la puce
        ldx     #blancs
        lda     b,x
        beq     .plein
        anda    kk+1
        cmpa    b,x
        beq     .suite
.plein  lda     mj+1
        ldb     mn+1
        tst     echange
        beq     .pose
        exg     a,b
.pose   bsr     vise
        lda     #$80
        sta     EFCMD
.suite  ldd     kk
        cmpd    nn
        beq     .fin2
        addd    #1
        std     kk
        ldd     mj
        addd    sm
        std     mj
        ldd     km
        addd    pt
        bcs     .pas
        cmpd    nn
        blo     .reste
.pas    subd    nn
        std     km
        ldd     mn
        addd    sn
        std     mn
        bra     .boucle
.reste  std     km
        bra     .boucle
.fin2   rts
* X = x0 ou y0 : D = distance à parcourir, Y = son sens
.ecart  ldy     #1
        ldd     4,x
        subd    ,x
        bge     .fin2
        ldy     #-1
        jsr     oppose
        rts
blancs  fcb     0,2,4,$0A       ; rang & masque = masque : point laissé blanc

* Place l'EF9365 en x = A, y = B. Garde D.
vise    jsr     attend
        clr     EFX
        clr     EFY
        sta     EFXL
        stb     EFYL
        rts

* Avance de kk pas : mj, mn et le reste km. Produit et quotient bit à bit, sur 16 bits et retenue. Perd D, X.
saute   ldd     kk
        tst     sm
        bpl     .plus
        jsr     oppose
.plus   addd    mj
        std     mj
        ldd     kk
        pshs    d
        ldx     #16
        ldd     #0
        std     qq
.bit    aslb
        rola
        bsr     .retire
        rol     qq+1
        rol     qq
        asl     1,s
        rol     ,s
        bcc     .non
        addd    pt
        bsr     .retire
        bsr     .compte
.non    leax    -1,x
        bne     .bit
        addd    km
        bsr     .retire
        bsr     .compte
        std     km
        puls    d
        ldd     qq
        tst     sn
        bpl     .ajoute
        jsr     oppose
.ajoute addd    mn
        std     mn
        rts
* Ôte nn du nombre de 17 bits C:D s'il y tient ; C = 1 si oui
.retire bcs     .ote
        cmpd    nn
        blo     .reste
.ote    subd    nn
        orcc    #1
        rts
.reste  andcc   #$FE
        rts
.compte bcc     .fait
        inc     qq+1
        bne     .fait
        inc     qq
.fait   rts

* SWI 2F : couleur du point ; celle du fond hors de l'écran
gcoul   jsr     gdepl
        lda     ,x
        ora     2,x
        bne     .dehors
        ldd     ,x
        std     EFX
        ldd     2,x
        std     EFY
        lda     #$0F
        sta     EFCMD
        lda     1,x
.att    ldb     EFCMD
        bitb    #4
        beq     .att
        bsr     extrait
        fcb     $8C
.dehors ldb     couleurs
        andb    #15
        stb     1,u
        rts

* B = couleur du point x = A, y = B. Garde A.
lecture jsr     vise
        ldb     #$0F
        stb     EFCMD
        jsr     attend
* B = couleur du point x = A parmi les quatre déjà lus. Garde A.
extrait ldb     POINTS0
        bita    #2
        beq     .paire
        ldb     POINTS2
.paire  bita    #1
        bne     .droite
        lsrb
        lsrb
        lsrb
        lsrb
.droite andb    #15
        rts

* ---- Remplissages ----
* Une graine est un point au début d'une suite à remplir, sur deux octets. Leur pile descend de GRAINES, puis dans les
* cases de l'écran texte s'il le faut ; toute graine reprise laisse une case au contenu inconnu, donc à redessiner.
* Si même ces cases ne suffisent pas, les graines de trop sont perdues.

* SWI 31 : remplit la zone de même couleur que le point
gremplt lda     #1
        fcb     $8C
* SWI 32 : remplit jusqu'à une limite
grempll clra
        nop
        ldb     ,x
        orb     2,x
        lbne    .fin            ; hors de l'écran
        pshs    a
        lda     1,x
        ldb     3,x
        std     fx
        lda     4,x
        anda    #15
        pshs    a
        lda     fx
        bsr     lecture
        lda     1,s
        beq     .limite
        stb     ,s
.limite cmpb    crayon          ; déjà de la bonne couleur
        lbeq    .rend
        eora    #1              ; tout point est à remplir, sauf la limite et la couleur
        ldx     #aremplir       ; ou l'inverse : un seul l'est
        ldb     #16
.table  sta     ,x+
        decb
        bne     .table
        eora    #1
        ldx     #aremplir
        ldb     ,s
        sta     b,x
        ldb     crayon
        clr     b,x
        clr     latch
        ldb     #255
        stb     avantg
        clr     avantd
        lda     crayon
        jsr     couleur
        clr     EFCTRL2
        clr     EFDY
        ldy     #GRAINES
        ldd     fx
        std     ,--y
.graine cmpy    #GRAINES
        beq     .termine
        cmpy    #ECRAN+1000
        blo     .reprend
        clr     tasse
.reprend ldd    ,y
        std     fx
        lda     inconnu
        ldb     couleurs
        std     ,y++
        jsr     etat
        beq     .graine
.agauche lda    fx
        beq     .bord
        dec     fx
        jsr     etat
        bne     .agauche
        inc     fx
.bord   lda     fx
        sta     gauche
        lda     #255
        sta     fmax
        lda     #1
        jsr     parcour
        bcs     .bout
        dec     fx
.bout   lda     fx
        sta     droite
        lda     gauche
        ldb     fy
        jsr     attend
        sta     EFXL
        stb     EFYL
        ldb     droite
        subb    gauche
        stb     EFDX
        ldb     #$10
        stb     EFCMD
        clr     latch
        lda     fy
        sta     fligne
        inca
        beq     .dessous
        bsr     voisine
.dessous lda    fligne
        beq     .retient
        deca
        bsr     voisine
.retient ldd    fligne
        std     avantl
        lda     droite
        sta     avantd
        bra     .graine
.termine jsr    attend
        lda     trait
        sta     EFCTRL2
.rend   leas    2,s
.fin    rts

* Cherche les suites à remplir de la ligne A, au-dessus ou au-dessous du trait, et empile une graine pour chacune.
* La ligne d'où l'on vient n'est pas relue si elle déborde des deux côtés.
voisine cmpa    avantl
        bne     .oui
        ldb     gauche
        cmpb    avantg
        blo     .oui
        ldb     droite
        cmpb    avantd
        bls     .fin
.oui    sta     fy
        lda     gauche
        sta     fx
        lda     droite
        sta     fmax
.cherche clra
        bsr     parcour
        bcs     .fin
        cmpy    #ECRAN+2
        bhs     .range
        tst     tasse
        bne     .pleine
        bsr     tasser
        cmpy    #ECRAN+256
        bhs     .range
        inc     tasse
        cmpy    #ECRAN+2
        blo     .pleine
.range  ldd     fx
        std     ,--y
.pleine lda     #1
        bsr     parcour
        bcc     .cherche
.fin    rts

* La place manque : ne garde que les graines encore à remplir. Y = nouveau sommet. Perd D, X.
tasser  ldd     fx
        pshs    d,y,u
        ldu     #GRAINES
        tfr     u,y
.suite  cmpu    2,s
        beq     .fin
        ldd     ,--u
        std     fx
        lda     inconnu
        ldb     couleurs
        std     ,u
        bsr     etat
        beq     .suite
        ldd     fx
        std     ,--y
        bra     .suite
.fin    puls    d
        std     fx
        leas    2,s
        puls    u,pc

* A = 1 si le point (fx, fy) est à remplir, sinon 0, et Z. Perd B, X.
etat    lda     fx
        ora     #3
        ldb     fy
        cmpd    latch
        beq     .lu
        std     latch
        jsr     attend
        sta     EFXL
        stb     EFYL
        lda     #$0F
        sta     EFCMD
        jsr     attend
.lu     lda     fx
        jsr     extrait
        ldx     #aremplir
        lda     b,x
        rts

* Avance fx tant que l'état des points est A. C = 1 si fmax est atteint. Quatre points à la fois quand ils sont pareils.
parcour sta     voulu
        lda     #1              ; $01 n'est pas un octet de deux points égaux
        sta     uni
.quatre lda     fx
        bita    #3
        bne     .un
        jsr     attend
        ldb     fy
        stb     EFYL
        ora     #3
.saute  cmpa    fmax
        bhi     .reste
        sta     EFXL
        ldb     #$0F
        stb     EFCMD
.pret   ldb     EFCMD
        bitb    #4
        beq     .pret
        ldb     POINTS0
        cmpb    POINTS2
        bne     .melange
        cmpb    uni
        bne     .nouveau
.suite  adda    #4
        bcc     .saute
.bout   lda     fmax
        sta     fx
        clr     latch
        orcc    #1
        rts
.nouveau pshs   a,b
        tfr     b,a
        lsra
        lsra
        lsra
        lsra
        andb    #15
        pshs    b
        cmpa    ,s+
        bne     .autre
        ldx     #aremplir
        lda     b,x
        cmpa    voulu
.autre  puls    a,b
        bne     .melange
        stb     uni
        bra     .suite
.reste  clr     latch
        suba    #3
        sta     fx
        cmpa    fmax
        bhi     .bout
        bra     .un
.melange ldb    fy
        std     latch
        suba    #3
        sta     fx
.un     jsr     etat
        cmpa    voulu
        bne     .non
        lda     fx
        cmpa    fmax
        beq     .bout
        inc     fx
        bra     .quatre
.non    andcc   #$FE
        rts

* ---- Arcs ----
* Suite de segments. Chaque point est le rayon de départ tourné de l'angle parcouru, donc sans erreur qui s'accumule. Un tour
* vaut 65536. Le pas, un multiple de 512, tombe sur une case de la table des sinus. Rayon petit, dx et dy sur un octet : pas de
* 1024, 2048 ou 4096 selon |dx| + |dy|, l'arc s'écarte d'un tiers de point au plus de ses segments, d'un demi au-delà de 255 ; un quart de tour est calculé
* d'avance dans TDX et TDY, les autres s'en déduisent. Rayon plus grand : pas de 512, multiplications à chaque pas.
TDX     equ     ECRANF          ; dx fois le sinus, 17 cases de 0 à 90 degrés, en 1/64 de point ; la place des graines
TDY     equ     34              ; plus loin : dy fois le sinus

* SWI 33 : arc depuis un point donné
garc    leax    6,x
        jsr     gdepl
        leax    -6,x
* SWI 34 : arc depuis le point courant
garcs   ldd     ,x
        std     centrex
        ldd     2,x
        std     centrey
        ldd     4,x
        sta     sens
        bpl     .plus
        jsr     oppose
.plus   std     angle
        ldd     px
        subd    centrex
        jsr     borne
        std     arcx
        ldd     py
        subd    centrey
        jsr     borne
        std     arcy
        ldx     #0              ; angle x 65536 / 3600, à 1/256 près : 18,2 ($1234 / 256), puis 3/8 de 1/256
        stx     acc
        stx     acc+2
        ldd     angle
        ldx     #$1234
        jsr     cumule
        ldd     angle
        lsra
        rorb
        lsra
        rorb
        std     fa
        lsra
        rorb
        addd    fa
        addd    acc+2
        std     acc+2
        bcc     .mode
        inc     acc+1
        bne     .mode
        inc     acc
.mode   ldd     acc+1           ; le bout, à un tour près
        std     angle
        ldd     arcx
        jsr     courte
        bcs     .grand
        pshs    b
        ldd     arcy
        jsr     courte
        puls    a
        bcs     .grand
        pshs    a
        addb    ,s+
        lda     #4
        bcs     .pas
        cmpb    #48
        bhi     .pas
        asla
        cmpb    #12
        bhi     .pas
        asla
        fcb     $8C             ; saute l'instruction suivante
.grand  lda     #2
.pas    sta     arcpas
        sta     fa
        ldd     acc             ; nombre de pas entiers
        lsr     fa
.moitie lsra
        rorb
        lsr     fa
        bne     .moitie
        std     arcn
        beq     arcbout
        clra
        clrb
        std     fait
        lda     arcpas
        cmpa    #2
        bne     arcvite
.lent   ldd     fait
        adda    arcpas
        std     fait
        bsr     arcpt
        ldx     arcn
        leax    -1,x
        stx     arcn
        bne     .lent
* Le bout de l'arc, s'il ne tombe pas sur un pas entier
arcfin  lda     arcpas
        deca
        anda    angle
        ora     angle+1
        bne     arcbout
        rts
arcbout ldd     angle
* Va au point d'angle D
arcpt   pshs    d
        jsr     sinus
        tst     sens
        bpl     .direct
        jsr     oppose
.direct std     sinu
        puls    d
        adda    #$40            ; un quart de tour de plus : le cosinus
        jsr     sinus
        std     cosin
        jsr     depart
        ldx     cosin
        ldd     sinu            ; x = cx + dx cos - dy sin
        jsr     oppose
        tfr     d,y
        ldd     centrex
        jsr     tourne
        std     px
        ldx     sinu            ; y = cy + dx sin + dy cos
        ldy     cosin
        ldd     centrey
        jsr     tourne
        std     py
        jmp     trace

* B = |D|, C = 1 s'il ne tient pas sur un octet
courte  tsta
        beq     .oui
        jsr     oppose
        tsta
        beq     .oui
        orcc    #1
        rts
.oui    andcc   #$FE
        rts

* Les arcs de petit rayon. Dans un quart de tour : x = dx cos - dy sin, y = dx sin + dy cos ; puis des quarts de tour entiers.
arcvite pshs    u
        clr     quart
        ldx     #TDX
        ldd     arcx
        jsr     .table
        ldx     #TDX+TDY
        ldd     arcy
        tst     sens            ; sens des aiguilles d'une montre : la même chose dans un miroir
        bpl     .droit
        jsr     oppose
.droit  jsr     .table
.quart  ldu     #TDX            ; sinus
        ldx     #TDX+32         ; cosinus
.un     ldb     arcpas
        lsrb
        leau    b,u
        negb
        leax    b,x
        ldd     ,u
        addd    TDY,x
        bsr     .arrondi
        std     fb
        ldd     ,x
        subd    TDY,u
        bsr     .arrondi
        std     fa
        pshs    x
        ldb     quart
        lsrb
        bcc     .pair
        ldx     fa              ; un quart de tour : (x, y) devient (-y, x)
        ldd     fb
        jsr     oppose
        std     fa
        stx     fb
.pair   lda     quart
        bita    #2
        beq     .miroir
        ldd     fa
        jsr     oppose
        std     fa
        ldd     fb
        jsr     oppose
        std     fb
.miroir tst     sens
        bpl     .place
        ldd     fb
        jsr     oppose
        std     fb
.place  jsr     depart
        ldd     centrex
        addd    fa
        bsr     borne
        std     px
        ldd     centrey
        addd    fb
        bsr     borne
        std     py
        jsr     trace
        puls    x
        ldd     arcn
        subd    #1
        std     arcn
        beq     .fini
        cmpx    #TDX
        bne     .un
        inc     quart
        bra     .quart
.fini   puls    u
        jmp     arcfin
* D / 64, arrondi
.arrondi addd   #32
        asra
        rorb
        asra
        rorb
        asra
        rorb
        asra
        rorb
        asra
        rorb
        asra
        rorb
        rts
* Range en X, un pas sur deux ou sur quatre s'il le faut, D fois les sinus d'un quart de tour, en 1/64
.table  sta     fa
        bpl     .signe
        jsr     oppose
.signe  stb     fa+1
        ldy     #sinusq
.case   lda     1,y
        ldb     fa+1
        mul
        sta     fb
        lda     ,y
        ldb     fa+1
        mul
        addb    fb
        adca    #0
        tst     fa
        bpl     .range
        jsr     oppose
.range  std     ,x
        ldb     arcpas
        leay    b,y
        lsrb
        abx
        cmpy    #sinusq+64
        bls     .case
        rts

* D = -D
oppose  nega
        negb
        sbca    #0
        rts

* Après une addition ou une soustraction : ramène D à +-32767 s'il y a eu dépassement
borne   bvc     .fin
        bmi     .haut
        ldd     #-32767
.fin    rts
.haut   ldd     #32767
        rts

* D = centre + arcx x X + arcy x Y, facteurs en 1/16384, arrondi et borné. Perd X, Y.
tourne  pshs    d
        ldd     #0
        std     acc
        ldd     #$2000          ; pour arrondir
        std     acc+2
        ldd     arcx
        bsr     cumule
        ldd     arcy
        leax    ,y
        bsr     cumule
        ldd     acc
        asl     acc+2
        rolb
        rola
        bvs     .trop
        asl     acc+2
        rolb
        rola
.trop   bsr     borne
        addd    ,s++
        bra     borne

* acc = acc + D x X, signés. Perd D.
cumule  std     fa
        stx     fb
        lda     fa+1
        ldb     fb+1
        mul
        addd    acc+2
        std     acc+2
        bcc     .croise
        inc     acc+1
        bne     .croise
        inc     acc
.croise lda     fa
        ldb     fb+1
        mul
        bsr     .milieu
        lda     fa+1
        ldb     fb
        mul
        bsr     .milieu
        lda     fa
        ldb     fb
        mul
        addd    acc
        tst     fa              ; un facteur négatif vaut 65536 de trop
        bpl     .autre
        subd    fb
.autre  tst     fb
        bpl     .range
        subd    fa
.range  std     acc
        rts
.milieu addd    acc+1
        std     acc+1
        bcc     .fin
        inc     acc
.fin    rts

* D = angle, 65536 pour un tour : D = son sinus, en 1/16384. Perd X.
sinus   pshs    a
        anda    #$7F
        bita    #$40
        beq     .montant
        pshs    d               ; symétrie du second quart
        ldd     #$8000
        subd    ,s++
.montant lsra                   ; A = case de la table, B = fraction
        rorb
        asla
        ldx     #sinusq
        leax    a,x
        pshs    b
        ldd     2,x
        subd    ,x
        pshs    d
        ldb     2,s
        mul                     ; l'écart est petit : son poids fort vaut 3 au plus
        std     fa
        ldd     1,s
        mul
        tfr     a,b
        clra
        addd    fa
        addd    ,x
        leas    3,s
        tst     ,s+
        bpl     .fin
        jsr     oppose
.fin    rts
* Sinus d'un quart de tour en 32 pas
sinusq
        fdb     0,804,1606,2404,3196,3981,4756,5520
        fdb     6270,7005,7723,8423,9102,9760,10394,11003
        fdb     11585,12140,12665,13160,13623,14053,14449,14811
        fdb     15137,15426,15679,15893,16069,16207,16305,16364
        fdb     16384,16364

* ---- Texte, motif, crayon ----

* SWI 35 : chaîne en caractères de l'EF9365. Écran non cyclique : la puce coupe ce qui dépasse un peu, et les caractères
* trop loin ne sont pas envoyés.
gtexte  lda     crayon
        jsr     couleur
        lda     4,x
        ldb     #16
        mul
        pshs    b
        lda     5,x
        anda    #15
        ora     ,s+
        sta     EFCSIZE
        lda     6,x
        anda    #3
        asla
        asla
        sta     tgdir
        ora     trait
        sta     EFCTRL2
        lda     EFCTRL1
        anda    #$77
        sta     EFCTRL1
        lda     4,x             ; 0 vaut 16
        deca
        anda    #15
        inca
        ldb     #6
        mul
        std     tgpas
        ldd     ,x
        std     tgx
        ldd     2,x
        std     tgy
        ldy     7,x
        ldx     9,x
.car    beq     .fin
        lda     tgx
        bsr     .loin
        bcc     .passe
        lda     tgy
        bsr     .loin
        bcc     .passe
        lda     ,y
        bmi     .passe
        cmpa    #$20
        blo     .passe
        jsr     attend
        ldd     tgx
        std     EFX
        ldd     tgy
        std     EFY
        lda     ,y
        sta     EFCMD
.passe  leay    1,y
        pshs    x
        ldx     #tgx
        lda     tgdir
        bita    #8
        beq     .avance
        ldx     #tgy
.avance ldd     ,x
        addd    tgpas
        std     ,x
        puls    x
        tsta
        bmi     .encore
        bne     .fin            ; au-delà du bord : plus rien à voir
.encore leax    -1,x
        bra     .car
.fin    ldd     tgx             ; la fin de la chaîne devient le point courant
        std     px
        ldd     tgy
        std     py
        jsr     attend
        lda     #$11
        sta     EFCSIZE
        lda     trait
        sta     EFCTRL2
        lda     EFCTRL1
        ora     #8
        sta     EFCTRL1
        rts
* C = 1 si le poids fort A est de -2 à 1
.loin   adda    #2
        cmpa    #4
        rts

* SWI 36 : motif, lettre modulo 8 et chiffres modulo 4. L'arrivée devient le point courant.
* Un trait est un vecteur court de l'EF9365, qui a les mêmes directions. La puce tient la position, sur 12 bits, et coupe ce
* qui dépasse : écran non cyclique. Par blocs de 85 traits, soit 255 points au plus : un bloc qui part à plus de 256 points de
* l'écran ne peut pas se voir, il est suivi plume levée.
gmotif  pshs    u
        jsr     gdepl
        ldu     4,x
        ldd     6,x
.bloc   subd    #3
        lblo    .fin
        std     pt              ; octets restants après le premier trait
        cmpd    #252
        bls     .court
        ldd     #252
.court  leay    d,u
        sty     sn              ; un trait commence au plus tard à cette adresse
        lda     crayon
        jsr     teinte          ; la puce est prête : le répartiteur, ou le bloc d'avant, l'a attendue
        ldd     px
        std     EFX
        ldd     py
        std     EFY
        ldb     EFCTRL1
        stb     sm
        andb    #$F7
        lda     px
        ora     py
        beq     .plume
        lda     px
        jsr     gtexte.loin
        bcc     .leve
        lda     py
        jsr     gtexte.loin
        bcs     .plume
.leve   andb    #$FE
.plume  stb     EFCTRL1
.trait  ldd     1,u             ; commande : 1, dx, dy, direction
        anda    #3
        sta     nn
        aslb
        aslb
        andb    #$0C
        orb     nn
        aslb
        aslb
        aslb
        stb     nn
        ldb     ,u
        decb                    ; A = $41 : direction 0
        andb    #7
        orb     nn
        orb     #$80
.pret   lda     EFCMD
        bita    #4
        beq     .pret
        stb     EFCMD
        leau    3,u
        cmpu    sn
        bls     .trait
        jsr     attend
        lda     sm
        sta     EFCTRL1
        ldd     EFX             ; ajoute au point courant le chemin fait par la puce, modulo 4096
        subd    px
        anda    #15
        eora    #8
        suba    #8
        addd    px
        std     px
        ldd     EFY
        subd    py
        anda    #15
        eora    #8
        suba    #8
        addd    py
        std     py
        ldd     pt
        subd    #252
        lbhi    .bloc
.fin    puls    u,pc

* SWI 30 : crayon
gcrayon bsr     .mesure
        bcs     .rend
        lda     1,u
        beq     gcrayon
        tfr     y,d
.rend   ldx     4,u
        std     ,x
        sty     2,x
        rts
* A = 2 : écran blanc. C = 1 et D, Y = place, ou C = 0 et -1
.mesure ldb     #$09
        cmpa    #2
        bne     .noir
        decb
.noir   jsr     attend
        stb     EFCMD
.att    ldb     EFCMD
        bitb    #1
        beq     .att
        ldb     EFXLP
        bitb    #1
        beq     .rien
        andb    #$FC
        subb    #4
        pshs    b
        ldb     EFYLP
        clra
        tfr     d,y
        puls    b
        orcc    #1
        rts
.rien   ldd     #-1
        tfr     d,y
        andcc   #$FE
        rts
