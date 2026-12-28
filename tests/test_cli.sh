#!/bin/sh
# SPDX-License-Identifier: EUPL-1.2
# Ligne de commande : options, erreurs, copie d'écran, son.
P=$1; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; F=0
ok() { d=$1; shift; "$@" >/dev/null 2>&1 || { echo "ÉCHEC : $d"; F=1; }; }
ko() { d=$1; shift; if "$@" >/dev/null 2>&1; then echo "ÉCHEC : $d"; F=1; fi; }
ok version "$P" --version
ok aide "$P" --help
ok "copie d'écran et son" "$P" -n --boot-rom -f 20 --screenshot "$T/a.ppm" --audio-wav "$T/a.wav"
ok "taille de la copie" [ "$(wc -c < "$T/a.ppm")" -eq 196623 ]
ok "son écrit" [ "$(wc -c < "$T/a.wav")" -gt 35000 ]
ok "moniteur libre" "$P" -n --rom libre -f 150 --screenshot "$T/l.ppm"
ok "moniteur libre, titre affiché" [ "$(cksum < "$T/l.ppm")" != "$(cksum < "$T/a.ppm")" ]
ko "ROM absente" "$P" -n -r "$T/rien"
head -c 100 /dev/zero > "$T/court"
ko "ROM trop courte" "$P" -n -r "$T/court"
ko "caractères trop courts" "$P" -n --charset "$T/court"
head -c 65537 /dev/zero > "$T/long"
ko "cartouche trop longue" "$P" -n -c "$T/long"
ko "cassette illisible" "$P" -n -t "$T/court"
ko "rien à enregistrer" "$P" -n --boot-rom -f 5 --record "$T/r.wav"
ok "disquette vierge" "$P" --new-disk "$T/v.imd"
ko "disquette vierge sur un fichier existant" "$P" --new-disk "$T/v.imd"
ko "disquette vierge en .dsk" "$P" --new-disk "$T/v.dsk"
S1=$(cksum < "$T/v.imd")
ok "disquette insérée" "$P" -n --boot-rom -f 20 --disk "$T/v.imd" --protect
ok "disquette intacte" [ "$(cksum < "$T/v.imd")" = "$S1" ]
ko "disquette illisible" "$P" -n --disk "$T/court"
printf 'cartouche=%s\n' "$T/court" > "$T/c.cfg"
ok "réglages ignorés sans fenêtre" "$P" -n --boot-rom -f 5 --config "$T/c.cfg"
ok "sans réglages" "$P" -n --boot-rom -f 5 --no-config
ok "instantané enregistré" "$P" -n --boot-rom -f 5 --save-state "$T/i.sqs"
ok "instantané repris" "$P" -n -f 5 --state "$T/i.sqs"
ko "instantané illisible" "$P" -n --state "$T/court"
ok "imprimante" "$P" -n --boot-rom -f 5 --printer "$T/p.txt"
[ ! -e "$T/p.txt" ] || { echo "ÉCHEC : fichier d'imprimante créé sans impression"; exit 1; }
ok "crayon" "$P" -n --boot-rom -f 5 --pen 255,0
ko "crayon hors de l'écran" "$P" -n --boot-rom -f 5 --pen 256,0
ok "modem sans appel" "$P" -n --boot-rom -f 5 --modem localhost:1
ko "adresse de modem invalide" "$P" -n --boot-rom -f 5 --modem localhost
ko "nombre d'images invalide" "$P" -n -f 0
ko "texte impossible" "$P" -n --type-keys '~'
[ $F = 0 ] && echo "ligne de commande : OK"
exit $F
