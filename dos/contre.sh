#!/bin/sh
# SPDX-License-Identifier: EUPL-1.2
# Auteur : bmarty
# Contre-épreuves : introduit un défaut dans une copie des sources, reconstruit la disquette, et vérifie que le groupe d'essais
# désigné échoue bien, sur un contrôle raté et non sur une erreur d'outil. Rend 0 si tous les défauts sont vus.
# contre.sh ESSAI : programme d'essai ; lancé par make contre-dos.
ESSAI=$(realpath "$1") || exit 2
cd "$(dirname "$0")" || exit 2
B=$(realpath ../build/dos) || exit 2
T=$(realpath ../tools)
M=$B/contre
rm -rf $M
mkdir -p $M

epreuve() # nom, groupe, fichier, commande sed
{
    juge "$@"
    rm -rf "${M:?}/$1/construction"      # les images prennent de la place
}
juge()
{
    d=$M/$1
    mkdir -p "$d/construction"
    cp *.asm *.inc Makefile erreurs.txt lisezmoi.txt "$d/"
    cp "$B/asmram" "$B/disque" "$d/construction/"
    sed -i "$4" "$d/$3"
    if cmp -s "$3" "$d/$3"; then echo "MANQUÉ  $1 : le défaut n'est pas introduit"; return; fi
    touch "$d"/construction/asmram "$d"/construction/disque
    if ! make -s -C "$d" B=construction OUTILS="$T" >"$d/journal" 2>&1; then echo "MANQUÉ  $1 : ne se construit pas"; return; fi
    cp ../rom/moniteur.bin erreurs.txt "$d/construction/"
    "$ESSAI" "$d/construction" "$2" >"$d/resultat" 2>&1
    if [ $? = 1 ]; then echo "vu      $1 : $(grep -c RATÉ "$d/resultat") raté(s), $(grep -m1 RATÉ "$d/resultat" | tr -d '\r' | cut -c1-90 | sed 's/^ *//')"
    else echo "MANQUÉ  $1 : l'essai « $2 » ne le voit pas"; fi
}

{
epreuve titre demarrage titre.inc 's/SQDOS 2026/SQDOS 2025/' &
epreuve bissextile demarrage date.inc 's/BITB #3/BITB #0/' &
epreuve amorce-boucle demarrage amorce.asm 's/^        CMPY 2,X/        CMPY 2,X\n        ORCC #4/' &
epreuve decalage interprete noyau.inc 's/^        STX DECAL/        NOP/' &
epreuve pile-docmnd interprete noyau.inc 's/^        LDS SAUVS       ;.*/        NOP/' &
epreuve suite-apres-erreur interprete noyau.inc 's/^        CLR DERNSEP     ;.*/        NOP/' &
wait
epreuve ligne-127 saisie noyau.inc 's/LIGCMD+127/LIGCMD+128/' &
epreuve registre-B entrees noyau.inc 's/^\.non    STA DERNSEP/.non    CLRB\n        STA DERNSEP/' &
epreuve registre-Y entrees noyau.inc 's/^        PULS Y$/        LEAS 2,S/' &
epreuve page pages noyau.inc 's/^        BHI \.va/        BHS .va/' &
epreuve largeur pages noyau.inc 's/^        CMPB COLONNE/        CMPB #255/' &
epreuve abandon-page pages noyau.inc 's/^        CLR LIGNE       ;.*/        NOP/' &
wait
epreuve fichier-cache commandes cat.asm 's/BITA #\$10/BITA #0/' &
epreuve espaces fichiers fms.inc 's/CMPA #\$09/CMPA #$08/' &
epreuve piste-suivante fichiers fms.inc 's/^        INC ,S$/        NOP/' &
epreuve registre-X fichiers fms.inc 's/^        PULS B,X,Y,U,PC/        PULS B\n        LEAS 2,S\n        PULS Y,U,PC/' &
epreuve fcb-recouvert fichiers fms.inc 's/^        BEQ \.coupe/        BEQ .r/' &
epreuve cartouche fichiers fms.inc 's/CMPD #\$FFFF/CMPD #$FFFE/' &
wait
epreuve seconde-carte formats fms.inc 's/^        BCC \.grp/        BCC .trop/' &
epreuve densite-sir formats disques.inc 's/^        LDB #\$08/        CLRB/' &
epreuve autre-densite formats disques.inc 's/^\.autre  BSR INVERSE/.autre  NOP/' &
epreuve numero defauts fms.inc 's/CMPD FENR,U/CMPD FTAMP+2,U/' &
epreuve boucle-repertoire defauts fms.inc 's/CMPD FREPERE,U/CMPD #$FFFF/' &
epreuve lecteur-vide defauts disques.inc '/^\.vide/,/PULS/s/ORCC #1/ANDCC #$FE/' &
wait
epreuve hors-disquette defauts disques.inc 's/^        BHI \.hors/        BRN .hors/;s/^        BLO \.hors/        BRN .hors/' &
epreuve ecriture defauts disques.inc 's/^DINTERD LDB #\$40/DINTERD SWI\n        FCB $15\n        LDB #$40/' &
epreuve choix-lecteur deux disques.inc 's/^DUNITE  LDA FLECT,X/DUNITE  CLRA/' &
epreuve touche-breve pages noyau.inc 's/^        JSR TESTE/        NOP/' &
wait
epreuve effacement-saisie saisie noyau.inc 's/^        LDA #\$08        ; pour \$7F/        LDA #$7F/' &
epreuve effacement-date demarrage noyau.inc 's/^        LDA #\$08        ; pour \$7F/        LDA #$7F/' &
epreuve effacement-clavier clavier noyau.inc 's/^        LDA #\$08        ; pour \$7F/        LDA #$7F/' &
epreuve recul-invite clavier noyau.inc 's/^        LDA #\$09/        LDA #0/' &
wait
epreuve mot-D3E5 entrees noyau.inc 's/FDB MUETTE /FDB TOUCHE /' &
epreuve mot-D3FB entrees noyau.inc 's/FDB TOUCHE /FDB MUETTE /' &
epreuve inch-sans-effacement entrees noyau.inc 's/^TOUCHE  BSR MUETTE/TOUCHE  SWI\n        FCB MLIRE/' &
epreuve fichier-7F entrees noyau.inc '/^\.fich   JSR FMS/,/BNE/s/BNE \.fin/BNE .fin\n        CMPA #$7F\n        BNE *+4\n        LDA #$08/' &
wait
} | sort >$M/bilan
cat $M/bilan
VUS=$(grep -c "^vu" $M/bilan)
PREVUS=$(grep -c "^epreuve .* &\$" contre.sh)
echo "$VUS défauts vus sur $PREVUS"
[ "$VUS" -gt 0 ] && [ "$VUS" = "$PREVUS" ]
