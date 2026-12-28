#!/bin/sh
# SPDX-License-Identifier: EUPL-1.2
# Outil cassette : bandes créées, relues, abîmées, et chargées par le moniteur dans l'émulateur.
C=$1; P=$2; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; F=0
rate() { echo "ÉCHEC : cassette, $1"; F=1; }
head -c 3000 rom/moniteur.bin > "$T/a.bin"; head -c 700 build/exemples/bouge.rom > "$T/b.bin"
# deux morceaux, relus à l'identique
"$C" creer "$T/x.wav" -l 1234 "$T/a.bin@1000" "$T/b.bin@4000" > "$T/s" || rate création
grep -q "relue et bonne" "$T/s" && grep -q "lancement en 1234, 3700 octets" "$T/s" || rate "compte rendu"
mkdir "$T/d"; "$C" lire "$T/x.wav" "$T/d" > /dev/null || rate lecture
cmp -s "$T/d/01-1000.bin" "$T/a.bin" && cmp -s "$T/d/02-4000.bin" "$T/b.bin" || rate "contenu relu"
"$C" lire "$T/x.wav" "$T/d" > /dev/null 2>&1 && rate "fichier écrasé"
# volumes, et octets tous semblables
for v in 5 100; do "$C" creer "$T/v.wav" -v $v "$T/b.bin@C100" > /dev/null || rate "volume $v"; done
head -c 500 /dev/zero > "$T/z.bin"; tr '\0' '\377' < "$T/z.bin" > "$T/f.bin"
"$C" creer "$T/z.wav" "$T/z.bin@2000" "$T/f.bin@3000" > /dev/null || rate "zéros et FF"
# programme FLEX : ses adresses viennent du fichier
"$C" creer "$T/c.wav" build/INVASION.CMD | grep -q "lancement en 1000" || rate "programme .CMD"
# refus, sans laisser de bande
non() { m=$1; shift; "$C" creer "$T/n.wav" "$@" > /dev/null 2>&1 && rate "accepté : $m"; [ -e "$T/n.wav" ] && rate "bande laissée : $m"; }
non "sans adresse" "$T/a.bin"
non "adresse fausse" "$T/a.bin@XYZ"
non "déborde" "$T/a.bin@E500"
non "recouvrement" "$T/a.bin@1000" "$T/b.bin@1100"
non "volume nul" -v 0 "$T/a.bin@1000"
non "absent" "$T/rien.bin@1000"
# bande coupée, bruit, faux WAV
head -c 400000 "$T/x.wav" > "$T/k.wav"; "$C" lire "$T/k.wav" > /dev/null 2>&1 && rate "bande coupée acceptée"
{ head -c 44 "$T/x.wav"; head -c 200000 rom/moniteur.asm; } > "$T/b.wav"; "$C" lire "$T/b.wav" > /dev/null 2>&1 && rate "bruit accepté"
"$C" lire "$T/a.bin" > /dev/null 2>&1 && rate "faux WAV accepté"
# le moniteur la charge et lance : le carré jaune de l'exemple
fin=$(awk '$1 == "fin" { print $2 }' build/exemples/bouge.sym); deb=$(awk '$1 == "debut" { print $2 }' build/exemples/bouge.sym)
head -c $((0x$fin - 0xC100)) build/exemples/bouge.rom > "$T/j.bin"
for v in 5 60 100; do
    "$C" creer "$T/j.wav" -l "$deb" -v $v "$T/j.bin@C100" > /dev/null
    "$P" --no-config -n --rom libre -t "$T/j.wav" --type-keys e -f 1200 --screenshot "$T/j.ppm" > /dev/null
    n=$(tail -c 196608 "$T/j.ppm" | od -An -v -tx1 -w3 | grep -c "ff ff 00"); [ "$n" = 64 ] || rate "chargement par le moniteur, volume $v ($n points)"
done
[ $F = 0 ] && echo "outil cassette : OK"
exit $F
