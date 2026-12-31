#!/bin/sh
# SPDX-License-Identifier: EUPL-1.2
# Paquet Windows (make dist-windows) : l'archive, dépliée à part, a tous ses fichiers et démarre sous Wine avec les commandes de la notice
Z=$(realpath "$1"); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; F=0; export WINEDEBUG=-all
rate() { echo "ÉCHEC paquet Windows : $1"; F=1; }
unzip -q "$Z" -d "$T" && cd "$T"/phosquale-* || exit 1
for f in phosquale.exe invasion.rom sqldos.imd LICENSE.txt NOTICE.txt INSTALL.txt licences/SDL2.txt licences/mingw-w64.txt licences/gcc.txt; do [ -s "$f" ] || rate "$f absent"; done
grep -l '@VERSION@\|@DATE@' ./*.txt && rate "champ non rempli"
V=$(wine phosquale.exe -V 2>/dev/null | tr -d '\r' | awk '{ print $2 }'); grep -q "^Phosquale $V " INSTALL.txt || rate "version « $V »"
strings phosquale.exe | grep -n '/home/' && rate "chemin personnel dans le programme"
x86_64-w64-mingw32-objdump -p phosquale.exe | sed -n 's/.*DLL Name: //p' | grep -vix 'advapi32.dll\|gdi32.dll\|imm32.dll\|kernel32.dll\|msvcrt.dll\|ole32.dll\|oleaut32.dll\|setupapi.dll\|shell32.dll\|user32.dll\|version.dll\|winmm.dll\|ws2_32.dll' && rate "bibliothèque à joindre"
for e in jeu dos moniteur; do
    case $e in jeu) set -- -f 900 -c invasion.rom;; dos) set -- -f 1500 --rom libre --disk sqldos.imd;; moniteur) set -- -f 400;; esac
    wine phosquale.exe --no-config -n "$@" --screenshot $e.ppm >/dev/null 2>&1; [ -s $e.ppm ] || rate "$e ne démarre pas"
done
cmp -s jeu.ppm moniteur.ppm && rate "le jeu ne démarre pas"; cmp -s dos.ppm moniteur.ppm && rate "SQLDOS ne démarre pas"
[ $F = 0 ] && echo "paquet Windows $V : OK (sous Wine)"
exit $F
