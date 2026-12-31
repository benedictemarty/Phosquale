#!/bin/sh
# SPDX-License-Identifier: EUPL-1.2
# Dynastar 2.2 sous SQLDOS : le module d'écran, puis, si roms/dynastar (non versionné) est là, trente lignes tapées et l'écran
# comparé à l'image regardée. Travaille dans build/dos/essai_dynastar, réécrit à chaque fois. $1 : phosquale ; $2 : ce dossier.
P=$1; T=$2; G=build/dos/GOTOXY.GXY; R=roms/dynastar; F=0
[ -n "$T" ] && mkdir -p "$T" || exit 2
[ "$(od -An -tu1 -N2 $G | awk '{ print $1 * 256 + $2 + 2 }')" = "$(wc -c <$G | tr -d ' ')" ] || { echo "ÉCHEC : longueur du module d'écran"; F=1; }
for f in DS.CMD DYNASTAR.SYS INTERP15.SYS; do [ -f $R/$f ] || { echo "Dynastar : $R/$f absent, essai sauté"; exit $F; }; done
# la copie qui circule depuis 1999 a perdu ses octets $0A et ne marche nulle part
[ "$(cksum <$R/DYNASTAR.SYS)" = "2943467690 14364" ] || { echo "Dynastar : autre fichier que celui de l'essai, essai sauté"; exit $F; }
D=build/dos/disque
cp build/dos/systeme.imd "$T/0.imd"
$D creer "$T/1.imd" -n TEXTES >/dev/null || F=1
for f in DS.CMD DYNASTAR.SYS INTERP15.SYS; do $D ajouter "$T/0.imd" -b $R/$f $f >/dev/null || F=1; done
$D ajouter "$T/0.imd" -b $G GOTOXY.SYS >/dev/null || F=1
{ printf 'f 900\nk \\n\nf 400\nk ASN,W=1\\n\nf 300\nk DS ESSAI.TXT\\n\nf 4000\n'
  i=1; while [ $i -le 30 ]; do printf 'k LIGNE %d\\n\nf 160\n' $i; i=$((i + 1)); done; printf 'f 300\nq\n'; } |
  "$P" -n -d --rom libre --charset libre --disk "$T/0.imd" --disk2 "$T/1.imd" --screenshot "$T/ecran.ppm" >/dev/null
[ "$(cksum <"$T/ecran.ppm")" = "1328966359 196623" ] || { echo "ÉCHEC : écran de Dynastar, $(cksum <"$T/ecran.ppm")"; F=1; }
[ $F = 0 ] && echo "Dynastar : OK"
exit $F
