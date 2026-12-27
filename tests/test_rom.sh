#!/bin/sh
# SPDX-License-Identifier: EUPL-1.2
# Avec le moniteur d'origine et les caractères de l'EF9365 (roms/, non versionnés) : écrans déjà comparés à MAME 0.277,
# avant de porter la demi-intensité de 127 à 150.
P=$1; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; F=0
for f in roms/sqmon_2r1.bin roms/charset_ef9365.rom; do [ -f $f ] || { echo "moniteur d'origine : $f absent, essai sauté"; exit 0; }; done
[ "$(cksum < roms/sqmon_2r1.bin)" = "3903200525 8192" ] && [ "$(cksum < roms/charset_ef9365.rom)" = "1941055632 480" ] || { echo "moniteur d'origine : autres fichiers que ceux de l'essai, essai sauté"; exit 0; }
"$P" -n -f 150 --screenshot "$T/a.ppm"
[ "$(cksum < "$T/a.ppm")" = "2354357910 196623" ] || { echo "ÉCHEC : écran d'accueil"; F=1; }
"$P" -n -f 400 --type-keys mf100 --screenshot "$T/b.ppm"
[ "$(cksum < "$T/b.ppm")" = "2444674589 196623" ] || { echo "ÉCHEC : commande M F100"; F=1; }
[ $F = 0 ] && echo "moniteur d'origine : OK"
exit $F
