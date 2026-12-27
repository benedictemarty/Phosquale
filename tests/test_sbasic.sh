#!/bin/sh
# SPDX-License-Identifier: EUPL-1.2
# Cartouches SBASIC (roms/sbasic_*.bin, non versionnées) : programme, tracé, cassette, jeu Squash.
P=$1; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; F=0
for f in roms/sqmon_2r1.bin roms/charset_ef9365.rom roms/sbasic_236.bin roms/sbasic_237.bin roms/sbasic_237_squash.bin; do
    [ -f $f ] || { echo "SBASIC : $f absent, essai sauté"; exit 0; }; done
[ "$(cat roms/sbasic_236.bin roms/sbasic_237.bin roms/sbasic_237_squash.bin | cksum)" = "1381429769 98304" ] || { echo "SBASIC : autres cartouches que celles de l'essai, essai sauté"; exit 0; }
# essai NOM CARTOUCHE SOMME OPTIONS, une ligne tapée par ligne d'entrée ; « ! » envoie sans Ret
essai() { n=$1; c=$2; s=$3; shift 3
    { printf 'f 400\nk 15/01/85\\n\nf 1500\n'
      while IFS= read -r l; do case $l in !*) printf 'k %s\nf 700\n' "${l#!}";; *) printf 'k %s\\n\nf 560\n' "$l";; esac; done
      echo q; } > "$T/c"
    "$P" -n -d -c "roms/$c.bin" "$@" --screenshot "$T/$n.ppm" < "$T/c" >/dev/null
    v=$(cksum < "$T/$n.ppm"); [ "$v" = "$s 196623" ] || { echo "ÉCHEC : SBASIC, $n ($v)"; F=1; }; }
for v in 236 237; do
    [ $v = 236 ] && s=2181908656 || s=569789101
    essai programme_$v sbasic_$v $s <<E
10 for i=1 to 5
20 print i,i*i
30 next i
run
E
done
essai arc sbasic_237 932385809 <<E
10 color 4
20 gr
30 clrg
40 color 3
50 arc 128,128,,228,128
run
E
essai csave sbasic_237 240911950 --record "$T/k.wav" <<E
10 print "bonjour"
csave "essai"

E
essai cload sbasic_237 78810207 -t "$T/k.wav" <<E
cload "essai"


run
E
essai squash sbasic_237_squash 1262798659 <<E
!j
!1
!1
!c
E
printf 'f 400\nk 15/01/85\\n\nf 1500\nk 10 print "bonjour"\\n\nf 560\nk plist\\n\nf 560\nq\n' > "$T/c"
"$P" -n -d -c roms/sbasic_237.bin --printer "$T/l.txt" < "$T/c" >/dev/null
[ "$(cat "$T/l.txt" 2>/dev/null)" = "$(printf '\n    10 PRINT "bonjour"')" ] || { echo "ÉCHEC : SBASIC, PLIST"; F=1; }
# crayon : XPEN vaut le double de X plus 4, par paliers de 8 (calcul du moniteur 2R1)
essai crayon sbasic_237 2007838269 --pen 100,128 <<E
pen 2
print xpen;ypen
E
# partie de Squash coupée en deux par un instantané : même image que d'une traite
printf 'f 400\nk 15/01/85\\n\nf 1500\nk j\nf 700\nk 1\nf 300\nk 1\nf 300\nk c\nf 250\nq\n' > "$T/c"
"$P" -n -d -c roms/sbasic_237_squash.bin --save-state "$T/s.sqs" < "$T/c" >/dev/null
sed 's/^q$/f 300\nq/' "$T/c" > "$T/c2"
"$P" -n -d -c roms/sbasic_237_squash.bin --screenshot "$T/x.ppm" < "$T/c2" >/dev/null
"$P" -n -f 300 --state "$T/s.sqs" --screenshot "$T/y.ppm"
"$P" -n -f 1 --state "$T/s.sqs" --screenshot "$T/z.ppm"
cmp -s "$T/x.ppm" "$T/y.ppm" && ! cmp -s "$T/y.ppm" "$T/z.ppm" || { echo "ÉCHEC : SBASIC, partie reprise d'un instantané"; F=1; }
[ $F = 0 ] && echo "SBASIC : OK"
exit $F
