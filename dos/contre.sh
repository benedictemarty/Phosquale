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

epreuve() # nom, groupe, fichier, commande sed, et pour « coupures » le numéro de l'opération où le défaut se voit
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
    # un défaut peut allonger le code : lui laisser les places du pilote de N:
    sed -i 's/-z fms D400 .* -z fms5 DDFD DDFF/-z fms D400 DDFF/' "$d/Makefile"
    if cmp -s "$3" "$d/$3"; then echo "MANQUÉ  $1 : le défaut n'est pas introduit"; return; fi
    touch "$d"/construction/asmram "$d"/construction/disque
    if ! make -s -C "$d" B=construction OUTILS="$T" >"$d/journal" 2>&1; then echo "MANQUÉ  $1 : ne se construit pas"; return; fi
    cp ../rom/moniteur.bin erreurs.txt lisezmoi.txt "$d/construction/"
    env ${5:+COUPE=$5} "$ESSAI" "$d/construction" "$2" >"$d/resultat" 2>&1
    if [ $? = 1 ]; then echo "vu      $1 : $(grep -c RATÉ "$d/resultat") raté(s), $(grep -m1 RATÉ "$d/resultat" | tr -d '\r' | cut -c1-90 | sed 's/^ *//')"
    else echo "MANQUÉ  $1 : l'essai « $2 » ne le voit pas"; fi
}

{
epreuve net-protection reseau reseau.asm 's/LDB #\$40 .*/CLRB/' &
epreuve net-autre-lecteur reseau reseau.asm '/^ESTN/,/PULS/s/CMPA #3/CMPA #0/' &
epreuve net-code reseau reseau.asm 's/FCC "206",0/FCB 0/' &
epreuve net-coupure reseau reseau.asm 's/LDA #\$14/LDA #$10/' &
epreuve net-bavard reseau reseau.asm 's/LEAY -1,Y$/LEAY 1,Y/;s/LDY #4096/LDY #2/' &
epreuve net-piste reseau reseau.asm 's/LDA 39,X/LDA #31/' &
epreuve net-version reseau net.asm 's/CMPA #1$/CMPA #2/' &
epreuve net-debranche reseau net.asm 's/^ORIGINE FDB DLIT,DECR/ORIGINE FDB HLIT,DECR/' &
epreuve net-prefixe reseau noyau.inc "s/CMPA #'n$/CMPA #'!/" &
epreuve pilote-registre-B imprimante print.asm 's/PSHS A,B,X/CLRB\n        PSHS A,B,X/' &
epreuve pilote-amorce imprimante print.asm 's/STA IMPRC/STA $0100/' &
epreuve pilote-prete imprimante print.asm 's/ORCC #\$08/ANDCC #$F7/' &
epreuve pilote-muet imprimante print.asm 's/FCB MIMPRIM/FCB MIMPR/' &
wait
epreuve titre demarrage titre.inc 's/SQLDOS 2026/SQLDOS 2025/' &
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
epreuve secteur-suivant fichiers fms.inc 's/^        JMP SUIVANT     ;.*/        RTS/' &
epreuve mise-a-jour-chargee fichiers fms.inc '/^OUVRE/,/^ENCHAIN/s/JSR SUIVANT/NOP/' &
epreuve piste-suivante fichiers fms.inc 's/^        INC ,S$/        NOP/' &
epreuve registre-X fichiers fms.inc 's/^        PULS B,X,Y,U,PC/        PULS B\n        LEAS 2,S\n        PULS Y,U,PC/' &
epreuve fcb-recouvert fichiers fms.inc 's/^        BEQ \.coupe/        BEQ .r/' &
epreuve cartouche fichiers fms.inc 's/CMPD #\$FFFF/CMPD #$FFFE/' &
wait
epreuve seconde-carte formats fms.inc 's/^        BCC \.grp/        BCC .trop/' &
epreuve densite-sir formats disques.inc 's/^        LDB #\$08/        CLRB/' &
epreuve autre-densite formats disques.inc 's/^\.autre  BSR INVERSE/.autre  NOP/' &
epreuve numero defauts fms.inc 's/^        CMPX FTAMP+2,U$/        ORCC #4/' &
epreuve boucle-repertoire defauts prolonge.inc 's/CMPD FREPERE,U/CMPD #$FFFF/' &
epreuve lecteur-vide defauts disques.inc '/^\.vide/,/PULS/s/ORCC #1/ANDCC #$FE/' &
wait
epreuve hors-disquette defauts disques.inc 's/^        BHI \.hors/        BRN .hors/;s/^        BLO \.hors/        BRN .hors/' &
epreuve choix-lecteur deux disques.inc 's/^DUNITE  LDA FLECT,X/DUNITE  CLRA/' &
# ancien usage de X, que la fonction 11 du moniteur ne rend pas toujours
epreuve amorce-lit-X densite amorce.asm '/^        LDX #TAMPON$/,/^\.lu/{s/LDD PREMSEC$/LDD #3/;s/^        BEQ \.lu$/        LBNE ECHOUE\n        LDB TAMPON+39\n        CMPB #11\n        BLO .lu\n        CMPB #20\n        BEQ .lu\n        CLRA\n        LDB #$80\n        SWI\n        FCB MUNITE\n        TFR X,D\n        BITB #$08\n        BNE .lu/;s/^\.lu .*/.lu     LDD PREMSEC/}' &
epreuve systeme-lit-X densite disques.inc 's/^        LDA ,X$/        PSHS B\n        LDA UNITE\n        LDB #$80\n        SWI\n        FCB MUNITE\n        TFR X,D\n        ANDB #$08\n        TFR B,A\n        PULS B\n        LDX #DENS/' &
epreuve format-lit-X densite format.asm 's/^PISTES  JSR UNEPISTE/        LDA LECT\n        LDB #$80\n        SWI\n        FCB MUNITE\n        TFR X,D\n        BITB #$08\n        BNE PISTES\n        LDA LECT\n        LDB #1\n        SWI\n        FCB MUNITE\nPISTES  JSR UNEPISTE/;/^        LBEQ ZERO0/,/^        BEQ \.reussie/{/ZERO0/!d}' &
epreuve format-B-1 densite format.asm 's/^        JSR FAITIMAGE\.numero.*/        CLRB/' &
wait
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
# étape 2 : gestion des fichiers
epreuve boucle-libre limites ecriture.inc 's/^\.deja   ORCC #1/.deja   ANDCC #$FE/' &
epreuve adresse-libre limites ecriture.inc '/^VALIDE/,/^MARQUE/s/^\.non    ORCC #1/.non    ANDCC #$FE/' &
epreuve disquette-changee limites ecriture.inc 's/^        BNE \.autre/        BRN .autre/' &
epreuve protegee limites fms.inc 's/^\.rate   BITB #\$40/.rate   BITB #0/' &
epreuve verification limites fms.inc 's/^        LDB VERIF/        CLRB/' &
epreuve entree-reprise limites ecriture.inc 's/^\.rep    LDA FEFF+1,U/.rep    CLRA/' &
wait
epreuve bouts-du-fichier limites effacer.inc 's/^        BSR BOUTS/        ANDCC #$FE/' &
epreuve densite-ecriture limites disques.inc '/^DECR /,/^DVER/s/BSR INVERSE/NOP/' &
epreuve etat-relu ecriture fms.inc 's/^        BNE \.dens/        BRN .dens/' &
epreuve espaces-127 ecriture ecriture.inc 's/CMPB #127/CMPB #128/' &
epreuve taille ecriture ecriture.inc 's/^        STX FTAIL,U/        NOP/' &
epreuve protection-w ecriture effacer.inc 's/ANDA #\$C0/ANDA #$40/' &
wait
epreuve ouvert-ailleurs ecriture effacer.inc 's/JSR AILLEURS/ANDCC #$FE/' &
epreuve nom-existant ecriture effacer.inc 's/^        BCC \.existe/        NOP/' &
epreuve place-rendue ecriture effacer.inc 's/^        STD ELIB,Y/        NOP/' &
epreuve sortie-largeur ecriture noyau.inc '/ni largeur ni arr/{n;s/BNE/BRN/}' &
epreuve fcb-perdu ecriture ecriture.inc 's/^        BNE \.non$/        BRN .non/' &
epreuve jamais-ecrit ecriture fermer.inc 's/^\.efface LDA #\$80/.efface CLRA/' &
wait
epreuve groupe-255 directs ecriture.inc 's/^        BEQ \.non        ; 255/        NOP ;/' &
epreuve carte-pleine directs ecriture.inc 's/CMPA #167/CMPA #200/' &
epreuve maj-recrite directs fms.inc 's/^        LDA FMODIF,U/        CLRA/' &
epreuve rang-chaine directs fms.inc '/^METRANG/,/^LECTSUI/s/CMPB #4/CMPB #0/' &
epreuve piste-du-groupe hasard ecriture.inc '/^SUIT /,/^ECRGRP/s/LDB #1$/LDB #2/' &
epreuve suite-hasard hasard ecriture.inc 's/^        CMPB #2$/        CMPB #99/;s/^        CMPD EQUEUE,Y/        CMPD #0/' &
wait
epreuve ordre-fermeture coupures fermer.inc 's/^\.sir    JSR ECRISIR/.sir    ANDCC #$FE/;s/^        BSR MEMENT$/        JSR ECRISIR\n        JSR MEMENT/' 0 &
epreuve ordre-effacement coupures effacer.inc 's/^\.marque JSR MEMENT.efface/.marque ANDCC #$FE/;s/^        JMP ECRISIR/        JSR ECRISIR\n        JMP MEMENT.efface/' 2 &
epreuve ordre-repertoire coupures ecriture.inc '/^AGRANDI /,/^ECROCT/s/JSR ECRISIR/ANDCC #$FE/' 6 &
epreuve ordre-deux coupures ecriture.inc 's/^        CMPB #2$/        CMPB #99/' 4 &
epreuve ordre-remplacement coupures remplace.inc '/^        LDX ,S$/{n;s/BSR NOMTRAV/NOP/}' 7 &
wait
# étape 2 : commandes
epreuve copy-date ecrire copy.asm 's/^        STD FDATE,X/        NOP/' &
epreuve copy-protections ecrire copy.asm 's/^        LDA FCBSYS+FPROT/        CLRA/' &
epreuve copy-incomplet ecrire remplace.inc 's/^\.eff    LDA #12/.eff    LDA #20/' &
epreuve question ecrire nomme.inc "s/CMPA #'O/CMPA #'N/" &
epreuve save-zone ecrire save.asm 's/CMPX #\$C6FF/CMPX #$BFFF/' &
epreuve delete-relu ecrire delete.asm 's/^        BNE \.lire/        BRN .lire/' &
wait
epreuve append-trois ecrire append.asm 's/CMPA #3/CMPA #2/' &
epreuve prot-x ecrire prot.asm 's/^\.x      CLR GARDER/.x      NOP/' &
epreuve verify-off ecrire verify.asm 's/^        STB VERIF/        NOP/' &
epreuve ttyset-faute ecrire ttyset.asm 's/LDY #VALEURS$/LDY #EFFAR/' &
epreuve rename-lecteur ecrire rename.asm 's/^        CMPA FLECT,X/        CMPA NOUV+FLECT/' &
epreuve build-suite ecrire build.asm 's/^        LDA GSEP/        CLRA/' &
wait
epreuve format-face neuves format.asm 's/ADDB #16$/ADDB #0/' &
epreuve format-piste neuves format.asm 's/^\.relie  INCB/.relie  LDB PIST/' &
epreuve format-lecteur neuves format.asm 's/CMPA ORIGINE/CMPA #9/' &
epreuve format-mot neuves format.asm 's/^        INC ,S/        NOP/' &
epreuve link-etranger neuves link.asm 's/CMPD #\$5351/CMPD FTAMP+3,X/' &
epreuve recup-bout recup recup.asm 's/^        CMPD BOUT/        CMPD PREC/' &
epreuve recup-suite recup recup.asm 's/^\.vide   LDD ADR .*/.vide   CLRA\n        CLRB/' &
epreuve recup-repertoire recup recup.asm 's/^        JSR MARQUE$/        ANDCC #$FE/' &
epreuve recup-boucle recup recup.asm 's/^        BNE SUIVRE\.non/        BRN SUIVRE.non/' &
wait
epreuve recup-piste recup recup.asm 's/^        CMPB #9$/        CMPB #99/' &
epreuve recup-ouvert recup recup.asm 's/^DEPART  LDX OUVERTS/DEPART  LDX #0/' &
epreuve recup-changee recup recup.asm 's/^        JSR MEMESIR$/        NOP/' &
epreuve recup-ordre recup recup.asm '/^        STD LIBRES$/{n;s/JSR ECRISIR/NOP/}' &
wait
# programmes d'époque
epreuve sir-fonction-7 epoque fms.inc 's/^        LDA #16         ;.*/        LDA #4/' &
epreuve mode-83 epoque fms.inc 's/^        STB FMODIF,U$/        NOP/' &
epreuve fonction-21-octet-0 epoque fms.inc 's/^ALLER   CLR FFCT,U.*/ALLER   NOP/' &
epreuve ligne-de-docmnd epoque noyau.inc 's/^        JMP REPREND     ; la ligne.*/        LDX #LIGCMD\n        STX PTR\n        JMP REPREND/' &
epreuve commande-enchainee epoque noyau.inc '/^        LDX PTR         ; sur le/{n;s/LEAX 1,X/NOP/}' &
epreuve fin-de-nom entrees noyau.inc 's/^\.fin    JSR FINCH.*/.fin    CMPA #CR\n        BNE .faux\n        JSR FINCH/' &
wait
epreuve nom-garde epoque prolonge.inc 's/^GARDNOM LEAX FNOM,U/GARDNOM RTS/' &
epreuve ordre-de-la-chaine fichiers prolonge.inc '/^ENQUEUE/,/^\.la/s/^        BNE \.b$/        LDX #PREMIER/' &
epreuve place-fonction-9 epoque prolonge.inc '/^LITFPS/,/RTS/s/STA FPLACE,U/NOP/' &
epreuve debut-sans-lecture epoque prolonge.inc '/^PLACE4/,/RTS/s/^        JSR LITSEC/        ANDCC #$FE/' &
epreuve numero-apres-fin epoque prolonge.inc '/^APRESFIN/,/RTS/s/LEAX 1,X/NOP/' &
epreuve prolonger-au-milieu epoque prolonge.inc 's/^        CMPD FFIN,U/        CMPD FPS,U/' &
wait
epreuve prolonger-la-carte epoque prolonge.inc 's/^        INC FGRANG,U/        NOP/' &
epreuve prolonger-seconde-carte epoque prolonge.inc 's/CMPA #83/CMPA #200/' &
epreuve prolonger-protege epoque prolonge.inc 's/^        LDA FPROT,U/        CLRA/' &
epreuve prolonger-ouvert epoque prolonge.inc 's/^        JSR AILLEURS/        ANDCC #$FE/' &
epreuve fonction-11 epoque fms.inc 's/ECRSEC,FICHENT/ECRSEC,INCONNU/' &
epreuve prolonger-coupe coupures prolonge.inc 's/^        CMPX FJOINT,U/        CMPX #0/' 8 &
wait
epreuve sans-systeme neuves amorce.asm 's/^        LBEQ DIT/        LBRN DIT/;s/^        BEQ DIT/        BRN DIT/' &
wait
} | sort >$M/bilan
cat $M/bilan
VUS=$(grep -c "^vu" $M/bilan)
PREVUS=$(grep -c "^epreuve .* &\$" contre.sh)
echo "$VUS défauts vus sur $PREVUS"
[ "$VUS" -gt 0 ] && [ "$VUS" = "$PREVUS" ]
