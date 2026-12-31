#!/bin/sh
# SPDX-License-Identifier: EUPL-1.2
# Programmes pour le Squale (make dist-squale) : chaque fichier démarre, avec le moniteur du paquet
P=$1; D=$2; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; F=0
rate() { echo "ÉCHEC paquet squale : $1"; F=1; }
grep -rl '@' "$D"/*/desc.yaml "$D"/*/README.txt && rate "champ non rempli"
for y in "$D"/*/desc.yaml; do grep -q '^platform: squale$' "$y" || rate "$y : plateforme"; done
cp "$D/sqldos/sqldos.imd" "$D/invasion-squale/invasion.imd" "$T/"; M="$D/sqlmon/sqlmon.bin"
"$P" --no-config -n -f 900 --rom "$M" -c "$D/invasion-squale/invasion.rom" --screenshot "$T/rom.ppm" >/dev/null 2>&1
"$P" --no-config -n -f 2700 --rom "$M" --disk "$T/invasion.imd" --screenshot "$T/imd.ppm" >/dev/null 2>&1
"$P" --no-config -n -f 16000 --rom "$M" -t "$D/invasion-squale/invasion.wav" --type-keys E --screenshot "$T/wav.ppm" >/dev/null 2>&1
"$P" --no-config -n -f 400 --rom "$M" --screenshot "$T/vide.ppm" >/dev/null 2>&1
printf 'f 1500\nk \\n\nf 600\nk BUILD NOTE\\n\nf 700\nk BONJOUR\\n\nf 400\nk #\\n\nf 900\nk CAT 0\\n\nf 1500\np '"$T"'/dos.ppm\nq\n' | "$P" --no-config -n -d --rom "$M" --disk "$T/sqldos.imd" >/dev/null 2>&1
build/dos/disque controler "$T/sqldos.imd" >/dev/null && build/dos/disque lister "$T/sqldos.imd" | grep -q NOTE.TXT || rate "SQLDOS n'écrit pas"
# le jeu passe seul du titre à d'autres pages : seule compte ici la différence avec l'invite du moniteur
for f in rom imd wav; do [ "$(cksum < "$T/$f.ppm")" != "$(cksum < "$T/vide.ppm")" ] && python3 -I -c "
import sys
b = open(sys.argv[1], 'rb').read()[-196608:]
sys.exit(0 if len({b[i:i+3] for i in range(0, len(b), 3)}) >= 5 else 1)" "$T/$f.ppm" || rate "Invasion ne démarre pas ($f)"; done
[ $F = 0 ] && for f in rom imd wav vide dos; do cp "$T/$f.ppm" "$D/../squale-$f.ppm"; done && echo "programmes pour le Squale : OK"
exit $F
