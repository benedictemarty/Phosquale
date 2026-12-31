; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Variables du DOS, avec leurs valeurs de départ, puis zone privée et imprimante.

FCBMES  EQU $C980       ; FCB du système pour ERRORS.SYS et STARTUP.TXT
TEMP    EQU $CAC0       ; secteur de passage : SIR, répertoire, carte, secteur libre
; État des quatre lecteurs, huit octets chacun : somme du SIR, premier et dernier secteurs libres, nombre
ETATS   EQU $CBC0
ESOM    EQU 0
ETETE   EQU 2
EQUEUE  EQU 4
ELIB    EQU 6
NOMS    EQU $CBE0       ; renommer : nouveau nom, ancien
VIEUX   EQU $CBEB
SENS    EQU $CBF6       ; accès en cours : 0 lire, 1 écrire
; Secteurs pris dans la place libre, un bit chacun, lecteurs 0 et 1
CARTES  EQU $E000
LCARTE  EQU 320          ; 2560 secteurs : 80 pistes, 2 faces, 16 par face

        ORG $CC00
        FCB $08         ; CC00 effacement arrière
        FCB $18         ; CC01 annulation
        FCB $3A         ; CC02 séparateur de commandes
        FCB 0           ; CC03 lignes par page
        FCB 0           ; CC04 caractères par ligne
        FCB 0           ; CC05 zéros après CR LF
        FCB 0           ; CC06 tabulation
        FCB $08         ; CC07 écho de l'effacement
        FCB 0           ; CC08 lignes blanches
        FCB $FF         ; CC09 ne pas attendre à chaque page
        FCB $1B         ; CC0A arrêt
        FCB 0,0         ; CC0B, CC0C lecteurs
        FCB 0           ; CC0D touché par des programmes : sans effet
        FCB 0,0,0       ; CC0E date
        FCB 0           ; CC11
        FDB 0           ; CC12 table du programmeur
        FDB LIGCMD      ; CC14
        FDB WARMS       ; CC16
        FCB 0,0,0       ; CC18, CC19, CC1A
        FDB 0           ; CC1B décalage
        FCB 0           ; CC1D
        FDB 0           ; CC1E
        FCB 0,0,0,0     ; CC20 à CC23
        FDB 0,0         ; CC24, CC26
        FCB 0,0,0       ; CC28 à CC2A
        FDB $BFFF       ; CC2B MEMEND
        FDB 0           ; CC2D
        FCB $FF         ; CC2F

; CC30-CC4D : aux programmes du système, rien ici.
; CC50-CCBF : zone privée.
        ORG $CC50
SAUVS   FDB 0           ; pile de l'appelant de DOCMND
LECDON  FCB 0           ; GETFIL : non nul si le lecteur est donné
NOMBRE  FDB 0           ; nombre à afficher

TEXTENS FCC "BINTXTCMDBASSYSBAKSCRDATBACDIRPRTOUT"
PUISS   FDB 10000,1000,100,10,1
NOMMES  FCC "ERRORS",0,0,"SYS"
INVITE  FCC "+++",FIN
MANNUL  FCC "???",FIN

; Imprimante : pilote absent
        ORG $CCC0
        RTS             ; initialiser
        ORG $CCD8
IPRETE  SWI             ; N = 1 si l'imprimante est prête
        FCB MIMPR
        BEQ .non
        ORCC #$08
        RTS
.non    ANDCC #$F7
        RTS
        ORG $CCE4
        RTS             ; envoyer A ; $39 tant qu'aucun pilote n'est chargé
        ORG $CCFC
        FCB 0           ; pas d'impression de fond
        FCC "SQ",1      ; CCFD : version des places que le pilote de N: emploie, voir JOURNAL.md
