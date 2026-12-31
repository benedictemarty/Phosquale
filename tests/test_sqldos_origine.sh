#!/bin/sh
# SPDX-License-Identifier: EUPL-1.2
# SQLDOS avec le moniteur d'origine et avec FLEX (non versionnés) : démarrage de chaque sorte de disquette, disquette neuve
# faite par FORMAT, COPY et LINK, puis échanges de fichiers dans les deux sens avec FLEX.
P=$1; D=$2; E=$3; K=$D/disque; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; F=0
M=roms/sqmon_2r1.bin; X=roms/os_forth.imd
[ -f $M ] || { echo "SQLDOS et moniteur d'origine : $M absent, essai sauté"; exit 0; }
rate() { echo "ÉCHEC : $1"; F=1; }
joue() { n=$1; shift; "$P" --no-config -n -d "$@" >"$T/$n.txt" 2>&1; }

# Chaque sorte de disquette démarre : BUILD, tapé après le démarrage, doit laisser son texte sur la disquette
sorte() # nom, options de disque creer
{
    n=$1; shift
    "$K" creer "$T/$n.imd" -n ESSAI -v 1 -d 28/12/26 "$@" && "$K" ajouter "$T/$n.imd" -b "$D/SQLDOS.SYS" SQLDOS.SYS &&
    "$K" ajouter "$T/$n.imd" -b "$D/BUILD.CMD" BUILD.CMD && "$K" amorce "$T/$n.imd" "$D/amorce.bin" SQLDOS.SYS || rate "$n : préparation"
    printf 'f 1500\nk \\n\nf 600\nk BUILD NOTE\\n\nf 700\nk BONJOUR\\n\nf 400\nk #\\n\nf 900\nq\n' | joue "$n" --rom $M --disk "$T/$n.imd"
    "$K" extraire "$T/$n.imd" NOTE.TXT "$T/note" -t 2>/dev/null && grep -q BONJOUR "$T/note" || rate "$n : SQLDOS ne démarre pas, ou n'écrit pas"
    "$K" controler "$T/$n.imd" >/dev/null || rate "$n : disquette abîmée"
    rm -f "$T/note"
}
sorte double2; sorte double1 -f 1; sorte simple2 -s; sorte simple1 -s -f 1

# Disquette neuve, puis démarrage sur elle
cp "$D/systeme.imd" "$T/s.imd"; chmod u+w "$T/s.imd"
"$P" --new-disk "$T/n.imd" >/dev/null
printf 'f 1500\nk \\n\nf 600\nk FORMAT 1,NEUVE,7\\n\nf 1800\nk O\nf 700\nk FORMAT\\n\nf 9000\nk COPY 0,1\\n\nf 12000\nk LINK 1.SQLDOS\\n\nf 1500\nq\n' | joue neuve --rom $M --disk "$T/s.imd" --disk2 "$T/n.imd"
"$K" controler "$T/n.imd" >/dev/null 2>&1 || rate "FORMAT et COPY : disquette abîmée"
printf 'f 1500\nk \\n\nf 600\nk BUILD NOTE\\n\nf 700\nk BONJOUR\\n\nf 400\nk #\\n\nf 900\nq\n' | joue neuf --rom $M --disk "$T/n.imd"
"$K" lister "$T/n.imd" 2>/dev/null | grep -q NOTE.TXT || rate "la disquette neuve ne démarre pas"

# FLEX lit, renomme et écrit sur une disquette de SQLDOS ; SQLDOS relit
if [ "$(cksum < $X 2>/dev/null)" = "81359296 327402" ]; then
    cp $X "$T/f.imd"; cp "$D/systeme.imd" "$T/s.imd"; chmod u+w "$T/f.imd" "$T/s.imd"
    "$K" extraire "$T/s.imd" LISEZMOI.TXT "$T/avant"
    printf 'f 1100\nk \\n\nf 400\nk FLEX\\n\nf 500\nk copy,1.lisezmoi.txt,0\\n\nf 2500\nk rename,1.lisezmoi.txt,flexnom.txt\\n\nf 1500\nk copy,0.startup.txt,1\\n\nf 2500\nq\n' | joue flex --rom $M --disk "$T/f.imd" --disk2 "$T/s.imd"
    "$K" extraire "$T/f.imd" LISEZMOI.TXT "$T/a" && cmp -s "$T/avant" "$T/a" || rate "fichier de SQLDOS mal lu par FLEX"
    "$K" extraire "$T/s.imd" FLEXNOM.TXT "$T/b" && cmp -s "$T/avant" "$T/b" || rate "fichier renommé par FLEX"
    printf 'f 1500\nk \\n\nf 1200\nk COPY 1.STARTUP.TXT,0.DEFLEX\\n\nf 2500\nk DELETE FLEXNOM.TXT\\n\nf 1200\nk O\nf 900\nq\n' | joue retour --rom libre --disk "$T/s.imd" --disk2 "$T/f.imd"
    "$K" extraire "$T/f.imd" STARTUP.TXT "$T/c" && "$K" extraire "$T/s.imd" DEFLEX.TXT "$T/d" && cmp -s "$T/c" "$T/d" || rate "fichier de FLEX mal copié par SQLDOS"
    "$K" lister "$T/s.imd" | grep -q FLEXNOM && rate "fichier renommé par FLEX, non effacé par SQLDOS"
    "$K" controler "$T/s.imd" >/dev/null || rate "disquette abîmée après les échanges avec FLEX"
else echo "SQLDOS et FLEX : $X absente ou différente, échanges sautés"; fi
# pilote d'imprimante, avec ce moniteur
mkdir -p "$T/imp" && cp "$D"/*.imd "$D"/*.CMD "$D"/*.SYS "$D"/amorce.bin "$D"/dos.sym "$D"/disque dos/erreurs.txt dos/lisezmoi.txt "$T/imp/" && cp $M "$T/imp/moniteur.bin"
"$E" "$T/imp" imprimante > "$T/imp.log" 2>&1 || { rate "imprimante"; grep RATÉ "$T/imp.log"; }
[ $F = 0 ] && echo "SQLDOS, moniteur d'origine et FLEX : OK"
exit $F
