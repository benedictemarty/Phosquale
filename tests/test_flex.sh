#!/bin/sh
# SPDX-License-Identifier: EUPL-1.2
# Disquette FLEX et Forth-83 (roms/os_forth.imd, non versionnée) : démarrage, calcul en Forth, écriture d'un fichier par FLEX.
P=$1; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; F=0
for f in roms/sqmon_2r1.bin roms/charset_ef9365.rom roms/os_forth.imd; do [ -f $f ] || { echo "FLEX : $f absent, essai sauté"; exit 0; }; done
[ "$(cksum < roms/os_forth.imd)" = "81359296 327402" ] || { echo "FLEX : autre disquette que celle de l'essai, essai sauté"; exit 0; }
cp roms/os_forth.imd "$T/d.imd"; chmod u+w "$T/d.imd"
"$P" -n -f 1000 --disk "$T/d.imd" --protect --screenshot "$T/a.ppm"
[ "$(cksum < "$T/a.ppm")" = "3746240864 196623" ] || { echo "ÉCHEC : page d'accueil du Forth"; F=1; }
printf 'f 1100\nk \\n\nf 400\nk 2 3 + .\\n\nf 400\nq\n' | "$P" -n -d --disk "$T/d.imd" --protect --screenshot "$T/b.ppm" >/dev/null
[ "$(cksum < "$T/b.ppm")" = "2785920257 196623" ] || { echo "ÉCHEC : calcul en Forth"; F=1; }
[ "$(cksum < "$T/d.imd")" = "81359296 327402" ] || { echo "ÉCHEC : disquette protégée modifiée"; F=1; }
printf 'f 1100\nk \\n\nf 400\nk FLEX\\n\nf 400\nk o,essai,cat\\n\nf 1500\nq\n' | "$P" -n -d --disk "$T/d.imd" >/dev/null
grep -aq 'Disque: SYSFORTH' "$T/d.imd" && ! grep -aq 'Disque: SYSFORTH' roms/os_forth.imd || F=2
[ $F = 2 ] && echo "ÉCHEC : fichier écrit par FLEX"
printf 'f 1100\nk \\n\nf 400\nk FLEX\\n\nf 500\nk p,cat\\n\nf 1500\nq\n' | "$P" -n -d --disk "$T/d.imd" --protect --printer "$T/cat.txt" >/dev/null
grep -q '^Disque: SYSFORTH' "$T/cat.txt" && grep -q '^PRINT   .SYS' "$T/cat.txt" && grep -q '^Secteurs occupes=' "$T/cat.txt" || { echo "ÉCHEC : catalogue imprimé par FLEX"; F=1; }
[ $F = 0 ] && echo "FLEX : OK"
exit $F
