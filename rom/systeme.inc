* SPDX-License-Identifier: EUPL-1.2
* Démarrage, fonctions de base, imprimante, port série.

* Table des SWI, de 00 à 48 puis fonctions internes ; une adresse sans son bit 15 est en banque 1
fonctions
        fdb     lit,sortie,imprcar,teste,imprete,rien,rien,rien                                ; 00
        fdb     rien,C0.chaud,rien,rien,rien,rien,rien,rien                                      ; 08
        fdb     dassoc-$8000,dinfo-$8000,dchoix-$8000,dzero-$8000                               ; 10
        fdb     dlit-$8000,decrit-$8000,dverif-$8000,dformat-$8000                              ; 14
        fdb     dplace-$8000,rien,rien,rien,rien,rien,rien,drelit-$8000                         ; 18
        fdb     graphe,graphe,modetxt,plein,metscou,typetr,rien,rien                            ; 20
        fdb     rien,rien,gpoint-$8000,gsegm-$8000                                              ; 28
        fdb     gsuite-$8000,gdepl-$8000,glieu-$8000,gcoul-$8000                                ; 2C
        fdb     gcrayon-$8000,gremplt-$8000,grempll-$8000,garc-$8000                            ; 30
        fdb     garcs-$8000,gtexte-$8000,gmotif-$8000,rien                                      ; 34
        fdb     manette-$8000,musique-$8000,date,kcass-$8000,rien,rien,rien,rien                ; 38
        fdb     message,saut,hexad,ajoute,slit,semet,steste,smode-$8000,slibre                         ; 40
        fdb     litecho,initout                                                                 ; 49, 4A

date    ldx     #DATE+2
        stx     4,u
        rts

* SWI 40 : affiche le message en X, fini par $04
message lda     ,x+
        cmpa    #4
        beq     fmess
        pshs    x
        jsr     sortie
        puls    x
        bra     message
fmess   rts
* SWI 41 : CR et LF
saut    lda     #13
        jsr     sortie
        lda     #10
        jmp     sortie
* SWI 42 : A en hexadécimal
hexad   pshs    a
        lsra
        lsra
        lsra
        lsra
        bsr     .chiffre
        puls    a
        anda    #15
.chiffre adda   #'0'
        cmpa    #'9'
        bls     .ok
        adda    #7
.ok     jmp     sortie

* SWI 02 : imprime A, après avoir attendu l'imprimante
imprcar pshs    a
.att    bsr     prete
        beq     .att
        lda     IMPR            ; efface l'acquittement
        puls    a
        sta     IMPR
        lda     #$36            ; validation basse, puis haute
        sta     IMPRC
        lda     #$3E
        sta     IMPRC
        sta     imprime
        rts
* SWI 04 : l'imprimante est-elle prête ?
imprete bsr     prete
        jmp     rendz
* Z = 0 si l'imprimante est prête. Perd B.
prete   ldb     #$80
        tst     imprime
        beq     .oui
        bitb    IMPRC
        rts
.oui    tstb
        rts

* SWI 44 : attend un octet de l'ACIA
slit    lda     ACIAC
        lsra
        bcc     slit
        lda     ACIAD
        sta     1,u
        rts
* SWI 45 : émet A quand l'émission est libre
semet   ldb     ACIAC
        bitb    #2
        beq     semet
        sta     ACIAD
        rts
* SWI 46 et 48 : octet arrivé ? émission libre ?
steste  ldb     #1
        bra     sbit
slibre  ldb     #2
sbit    bitb    ACIAC
        jmp     rendz
* F103 : toutes les puces et l'écran. SWI 4A en interne.
initout bsr     puces
        lda     unite           ; cartouche : SWI 1F repart du premier bloc
        ldb     #5
        mul
        ldx     #unites
        lda     b,x
        cmpa    #3
        bne     .couleur
        clr     piste
        clr     secteur
.couleur
        lda     #$1E            ; jaune sur bleu sombre
        jsr     metsa
        jmp     modetxt

* Met les puces dans leur état de départ, sans toucher à l'écran ni à REG1. Perd D, X, Y.
puces   clr     page
        jsr     attend
        ldy     #reglages
        ldx     #$F080
.suite  ldd     ,y++
        beq     .fin
        stb     a,x
        bra     .suite
.fin    clr     trait
        clr     imprime
        rts

* Paires (adresse - $F080, valeur), finies par 0, 0
reglages
        fcb     $81,$0B,$82,$00,$83,$11                         ; EF9365 : CTRL1, CTRL2, CSIZE
        fcb     $C5,$00,$C4,$FF,$C5,$04,$C4,$FF                 ; clavier : A sort les lignes
        fcb     $C7,$30,$C6,$00,$C7,$34                         ; B lit les rangées, CB2 bas
        fcb     $C9,$00,$C8,$00,$C9,$2C                         ; cartouche : une impulsion par lecture
        fcb     $CB,$38,$CA,$FF,$CB,$3E                         ; imprimante : validation haute
        fcb     $D0,$03,$D0,$55                                 ; ACIA : 8N1, RTS au repos
        fcb     $E0,$07,$E1,$3F,$E0,$08,$E1,$00                 ; AY : silence, ports en entrée
        fcb     $E0,$09,$E1,$00,$E0,$0A,$E1,$00
        fcb     $0B,$00,$0A,$FF,$0B,$04                         ; carte de disquettes : B en sortie
        fcb     0,0

* ---- Démarrage à froid. La pile n'est pas encore bonne. ----
demarre clra
        clrb
        ldx     #RAM
.zero   std     ,x++
        cmpx    #VSWI3
        bne     .zero
        ldd     #C0.rti
.vect   std     ,x++
        cmpx    #$F000
        bne     .vect
        lds     #PILE
        lda     #VARS/256
        tfr     a,dp
        ldd     #C0.swi
        std     VSWI
        lda     #4
        sta     DATE+2
        lda     #7
        ldx     #matrice        ; toute touche déjà tenue est ignorée
.mat    com     ,x+
        deca
        bne     .mat
        ldd     #$0404          ; O4 N4 S0 T5 V9
        std     octave
        ldd     #$0509
        std     tempo
        inc     crayon
        jsr     $F103
        ldx     #titre
        swi
        fcb     $40
* Cartouche, sauf si ses 256 premiers octets valent $FF
        ldx     #ordrec
        bsr     amorce
        bne     .disque         ; X = CHARGE
.vide   lda     ,x+
        inca
        bne     lance
        tfr     x,d
        tstb
        bne     .vide
.disque bsr     demdisq
        jmp     $F100

* Démarre sur la disquette ; ne revient qu'en cas d'échec
demdisq ldx     #ordred
        bsr     amorce
        beq     lance
        rts

* Pilotes des unités 0 à 2, les deux tables se recouvrent
* Numéro physique, pilote, option
ordrec  fcb     9,3,0           ; sur cartouche : cartouche, lecteurs 0 et 1
ordred  fcb     2,1,$20,1,1,$21,9,3,0                           ; sur disquette : lecteurs 0 et 1, cartouche

* Associe les unités selon la table X, sauf si l'unité 0 est déjà la bonne : elle garde alors ses réglages.
* Puis lit piste 0, secteur 1 de l'unité 0 en $C100 ; Z = 1 si bon. Perd D, X, Y.
amorce  clra
        ldb     ,x
        cmpb    numeros
        beq     .lit
.suite  ldb     ,x+
        ldy     #0
        cmpb    #9
        beq     .cart
        ldy     #$4A10          ; vitesse 1, 10 et 16 secteurs
.cart   pshs    x
        ldx     ,x
        swi
        fcb     $10
        puls    x
        leax    2,x
        inca
        cmpa    #3
        bne     .suite
        clra
.lit    swi
        fcb     $12
        bcs     .fin            ; Z = 0
        ldb     #1              ; A = 0
        ldx     #CHARGE
        swi
        fcb     $14
.fin    rts

* Lance le programme chargé en $C100
lance   orcc    #$50
        lds     #PILE
        clra
        clrb
        tfr     d,y
        tfr     d,u
        tfr     a,dp
        ldx     #CHARGE
        jmp     ,x

titre   fcb     "SQLMON 2026.8 PAR BMARTY - EUPL 1.2",13,10,4
