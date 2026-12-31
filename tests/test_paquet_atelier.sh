#!/bin/sh
# SPDX-License-Identifier: EUPL-1.2
# Disquette atelier (make dist-atelier) : écrire un programme, le compiler, le lancer, l'imprimer, imprimer une lettre
P=$1; D=$2; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; F=0
rate() { echo "ÉCHEC paquet atelier : $1"; F=1; }
grep -q '@' "$D/desc.yaml" "$D/README.txt" && rate "champ non rempli"
grep -q 'public domain' "$D/README.txt" || rate "autorisation de l'auteur absente"
for R in "" roms/sqmon_2r1.bin; do
  [ -z "$R" ] || [ -f "$R" ] || continue
  rm -f "$T/papier"
  "$P" "$D/atelier.imd" "$T/d.imd" "$T/papier" $R <<'FIN' || { rate "séance impossible $R"; continue; }
a 900
t \n
a 500
t DS ESSAI.TXT\n
a 4000
t program essai;\nbegin writeln('ECRIT SUR LE SQUALE') end.\n
a 700
c N
a 900
t X
a 3500
t PASCAL ESSAI.TXT ESSAI\n
a 4000
t RUN ESSAI >P\n
a 1500
t PASCAL BONJOUR.TXT BONJOUR\n
a 4000
t RUN BONJOUR >P\n
a 1500
t DF LETTRE.TXT\n
a 5000
FIN
  build/dos/disque controler "$T/d.imd" >/dev/null || rate "disquette abîmée $R"
  [ "$(tr -d '\r\f' < "$T/papier" | sed 's/^ *//;s/ *$//;s/  */ /g;/^$/d')" = "ECRIT SUR LE SQUALE
BONJOUR DU SQUALE 55
L'ATELIER DU SQUALE
CHERS AMIS,
CETTE LETTRE EST ECRITE AVEC DYNASTAR
ET MISE EN PAGE PAR DYNAFORM.
1" ] || { rate "papier $R"; cat "$T/papier"; }
done
[ $F = 0 ] && echo "paquet atelier : OK"
exit $F
