#!/bin/sh
# SPDX-License-Identifier: EUPL-1.2
# Disquette Dynastar du catalogue (make dist-dynastar) : écrire, enregistrer, quitter, relire, avec un seul lecteur
P=$1; D=$2; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; F=0
rate() { echo "ÉCHEC paquet Dynastar : $1"; F=1; }
grep -q '@' "$D/desc.yaml" "$D/README.txt" && rate "champ non rempli"
grep -q 'public domain' "$D/README.txt" || rate "autorisation de l'auteur absente"
for R in "" roms/sqmon_2r1.bin; do
  [ -z "$R" ] || [ -f "$R" ] || continue
  "$P" "$D/dynastar.imd" "$T/d.imd" "$D/../../dynastar" $R || { rate "séance impossible $R"; continue; }
  build/dos/disque controler "$T/d.imd" >/dev/null || rate "disquette abîmée $R"
  : > "$T/l"; build/dos/disque extraire "$T/d.imd" LETTRE.TXT "$T/l" -t >/dev/null 2>&1
  [ "$(tr -d '\r' < "$T/l" | sed '/^$/d')" = "CHERS AMIS,
VOICI DYNASTAR SUR LE SQUALE." ] || rate "texte non enregistré $R"
  build/dos/disque lister "$T/d.imd" | grep -q SCRATCH && rate "brouillon laissé $R"
done
[ $F = 0 ] && echo "paquet Dynastar : OK"
exit $F
