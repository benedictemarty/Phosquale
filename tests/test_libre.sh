#!/bin/sh
# SPDX-License-Identifier: EUPL-1.2
# Moniteur libre contre moniteur d'origine : mêmes logiciels, mêmes touches, écrans et fichiers comparés. Rien n'est lu dans l'original.
P=$1; L=${2:-rom/moniteur.bin}; O=roms/sqmon_2r1.bin; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
for f in $L $O roms/charset_ef9365.rom roms/sbasic_237.bin roms/sbasic_237_squash.bin roms/os_forth.imd; do [ -f $f ] || { echo "moniteur libre et logiciels : $f absent, essai sauté"; exit 0; }; done
[ -n "$KEEP" ] && mkdir -p "$KEEP"
# essai NOM OPTIONS : commandes du débogueur sur l'entrée, les mêmes pour les deux ROM
essai() { n=$1; shift; cat > "$T/c"
    for r in o l; do
        [ $r = o ] && rom=$O || rom=$L
        rm -f "$T/d.imd"; cp roms/os_forth.imd "$T/d.imd"; chmod u+w "$T/d.imd"
        "$P" -n -d --rom $rom "$@" --screenshot "$T/$n.$r.ppm" < "$T/c" > "$T/$n.$r.txt" 2>&1
        cp "$T/d.imd" "$T/$n.$r.imd"
        [ -f "$T/p.txt" ] && mv "$T/p.txt" "$T/$n.$r.prn"
    done
    [ -n "$KEEP" ] && cp "$T/$n".?.ppm "$KEEP"
    cmp -s "$T/$n.o.ppm" "$T/$n.l.ppm" || { echo "ÉCHEC : $n, écrans différents"; touch "$T/echec"; }
    cmp -s "$T/$n.o.imd" "$T/$n.l.imd" || { echo "ÉCHEC : $n, disquettes différentes"; touch "$T/echec"; }
    [ ! -f "$T/$n.o.prn" ] || cmp -s "$T/$n.o.prn" "$T/$n.l.prn" || { echo "ÉCHEC : $n, impressions différentes"; touch "$T/echec"; }; }
# tape LIGNES : une ligne validée par ligne lue, « ! » : sans Ret
tape() { while IFS= read -r l; do case $l in !*) printf 'k %s\nf 900\n' "${l#!}";; *) printf 'k %s\\n\nf 900\n' "$l";; esac; done; echo q; }
date() { printf 'f 500\nk 15/01/85\\n\nf 2000\n'; }
B="-c roms/sbasic_237.bin"
{ date; tape <<E
10 for i=1 to 30
20 print i,i*i,"Essai de defilement"
30 next i
run
E
} | essai basic $B
{ date; tape <<E
10 print "un"
plist
E
} | essai papier $B --printer "$T/p.txt"
{ date; tape <<E
!j
!1
!1
E
} | essai squash -c roms/sbasic_237_squash.bin
{ printf 'f 1500\nk \\n\nf 600\n'; tape <<E
2 3 + .
FLEX
o,essai,cat
cat
E
} | sed 's/^q$/f 4000\nq/' | essai flex --disk "$T/d.imd"
[ -f roms/vccc2025.rom ] && { printf 'f 600\nk 25/12/25\\n\nf 900\nk vccc2025\\n\nf 1200\nq\n' | essai flocon -c roms/vccc2025.rom; }
# cassette écrite avec une ROM, relue avec l'autre
for r in $O $L; do
    [ $r = $O ] && a=$L || a=$O
    { date; printf 'k 10 print "bonjour"\\n\nf 900\nk csave "essai"\\n\nf 900\nk \\n\nf 1500\nq\n'; } | "$P" -n -d --rom $r $B --record "$T/k.wav" >/dev/null 2>&1
    { date; printf 'k cload "essai"\\n\nf 900\nk \\n\nf 1500\nk plist\\n\nf 900\nq\n'; } | "$P" -n -d --rom $a $B -t "$T/k.wav" --printer "$T/k.txt" >/dev/null 2>&1
    grep -q '10 PRINT "bonjour"' "$T/k.txt" 2>/dev/null || { echo "ÉCHEC : cassette de $r relue avec $a"; touch "$T/echec"; }
    rm -f "$T/k.wav" "$T/k.txt"
done
[ -f "$T/echec" ] && exit 1
echo "moniteur libre et logiciels : OK"
