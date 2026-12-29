#!/bin/sh
# SPDX-License-Identifier: EUPL-1.2
# Exécutable Windows, sous Wine, contre la version Linux : mêmes options, mêmes fichiers attendus.
# test_windows.sh phosquale phosquale.exe test_menu.exe
L=$(realpath "$1"); W=$(realpath "$2"); R=$(realpath roms); M=$(realpath "$3"); I=$(realpath cartouches/invasion.rom); S=$(realpath disquettes/invasion.imd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
export WINEDEBUG=-all
rate() { echo "ÉCHEC : $*"; touch "$T/echec"; }
# essai NOM FICHIERS OPTIONS : lancé dans deux dossiers identiques
essai() { n=$1; f=$2; shift 2
    rm -f "$T"/?/e.ppm
    for s in l w; do
        mkdir -p "$T/$s/roms"; cp "$R"/* "$T/$s/roms/" 2>/dev/null; cp "$I" "$T/$s/invasion.rom"; cp "$S" "$T/$s/Été.imd"; chmod -R u+w "$T/$s"
    done
    (cd "$T/l" && "$L" -n "$@" --screenshot e.ppm > sortie.txt 2>&1); a=$?
    (cd "$T/w" && wine "$W" -n "$@" --screenshot e.ppm 2>&1 | tr -d '\r' > sortie.txt; ) 
    [ -z "$VUES" ] || cp "$T/w/e.ppm" "$VUES/$n.ppm" 2>/dev/null
    case " $* " in *" --new-disk "*) ;; *) f="e.ppm $f";; esac
    for x in $f; do [ -s "$T/l/$x" ] || rate "$n, $x absent sous Linux ($a)"; cmp -s "$T/l/$x" "$T/w/$x" && echo "  $n : $x identique" || rate "$n, $x différent"; done; }
# le menu F1 et son parcours des dossiers, avec lecteurs et noms accentués
mkdir -p "$T/menu/roms" "$T/menu/rom" "$T/menu/cassettes" "$T/menu/disquettes"
wine "$M" "$(winepath -w "$T/menu")" 2>&1 | tr -d '\r' > "$T/menu.txt"
grep -q '^menu : OK' "$T/menu.txt" && grep '^lecteurs' "$T/menu.txt" && echo "  menu F1 : OK" || { cat "$T/menu.txt"; rate "menu F1"; }
# les caractères de l'EF9365, à côté de l'exécutable lancé d'un autre dossier
mkdir -p "$T/à côté" "$T/ici"; cp "$W" "$T/à côté/phosquale.exe"
absents() { (cd "$T/ici" && wine "$T/à côté/phosquale.exe" -n --rom libre -f 2 2>&1) | grep -c "EF9365 absents"; }
a=$(absents); head -c 480 /dev/zero > "$T/à côté/charset_ef9365.rom"; b=$(absents)
[ "$a$b" = 10 ] && echo "  caractères à côté du programme : OK" || rate "caractères à côté du programme ($a, $b)"
essai invasion "son.wav i.sqs" -f 1500 --rom libre -c invasion.rom --audio-wav son.wav --save-state i.sqs
essai reprise "" -f 300 --state i.sqs
essai accents "Été.imd" -f 1500 --rom libre --disk "Été.imd"
essai vierge "vierge.imd" --rom libre -f 100 --new-disk vierge.imd
if [ -f "$R/sbasic_237.bin" ]; then
    essai sbasic "papier/p.txt" -f 6000 -c roms/sbasic_237.bin --printer papier/p.txt --type-at 500 --type-keys '15/01/85\n                                                                                10 print "bonjour"\n          plist\n'
    essai flocon "" -f 3000 -c roms/vccc2025.rom --type-at 400 --type-keys '25/12/25\n                                        vccc2025\n'
    essai flex "roms/os_forth.imd" -f 12000 --disk roms/os_forth.imd --type-at 1500 --type-keys '\n                              FLEX\n                              o,essai,cat\n'
fi
[ -f "$T/echec" ] && exit 1
echo "Windows sous Wine : OK"
