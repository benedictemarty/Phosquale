#!/bin/sh
# SPDX-License-Identifier: EUPL-1.2
# Paquet Linux (make dist) : version de glibc demandée, bibliothèques, et chaque commande de la notice, dans un dossier à part
P=$(realpath "$1"); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; F=0
rate() { echo "ÉCHEC paquet : $1"; F=1; }
G=$(objdump -T "$P/phosquale" | grep -o 'GLIBC_[0-9.]*' | sort -Vu | tail -1)
[ "$(printf '%s\n' "$G" GLIBC_2.34 | sort -V | tail -1)" = GLIBC_2.34 ] || rate "demande $G"
ldd "$P/phosquale" | grep "not found" && rate "bibliothèque absente"
grep -l '@' "$P/desc.yaml" "$P/INSTALL.txt" && rate "champ non rempli"
V=$("$P/phosquale" -V | awk '{ print $2 }'); grep -q "version-number: $V\$" "$P/desc.yaml" || rate "version"
strings "$P/phosquale" | grep -n '/home/' && rate "chemin personnel dans le programme"
cp -r "$P" "$T/p" && cd "$T/p" || exit 1
./phosquale --no-config -n -f 900 -c invasion.rom --screenshot ../titre.ppm >/dev/null 2>&1 || rate "invasion.rom"
printf 'f 900\nk 1\nf 500\np ../jeu.ppm\nq\n' | ./phosquale --no-config -n -d -c invasion.rom >/dev/null 2>&1 || rate "partie"
printf 'f 1500\nk \\n\nf 600\nk CAT 0\\n\nf 1500\np ../sqldos.ppm\nk BUILD NOTE\\n\nf 700\nk BONJOUR\\n\nf 400\nk #\\n\nf 900\nq\n' | ./phosquale --no-config -n -d --rom libre --disk sqldos.imd >/dev/null 2>&1 || rate "sqldos.imd"
cmp -s sqldos.imd "$P/sqldos.imd" && rate "SQLDOS n'a rien écrit"
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout 4 ./phosquale --no-config -c invasion.rom >/dev/null 2>&1; [ $? = 124 ] || rate "la fenêtre ne reste pas ouverte"
[ $F = 0 ] && cp ../*.ppm "$P/.." && echo "paquet Linux $V : OK ($G)"
exit $F
