#!/bin/bash
# Essai de prophet.sh en vase clos : faux Phosquale, faux serveur, faux dépôt ; ssh, scp, pct, curl, systemctl remplacés. Rien n'est envoyé.
set -euo pipefail
P="$(realpath "$(dirname "$0")/../paquet/prophet.sh")"; E=$(mktemp -d); trap 'rm -rf "$E"' EXIT
export HOME="$E/moi" PHOSQUALE="$E/phosquale" ATTENTE=0 PROPHET_CONF="$E/prophet.conf" E R="$E/serveur" GIT_CONFIG_GLOBAL=/dev/null; N="$HOME/Projets/Neo6502Prophet"; B="$PHOSQUALE/build/paquet"
verifie() { if "${@:2}"; then echo "ok    $1"; else echo "RATÉ  $1"; exit 1; fi; }
refuse() { local q="$1" m="$2"; shift 2; if s=$("$P" "$@" 2>&1); then echo "RATÉ  $q (accepté)"; exit 1; fi; verifie "$q" grep -q "$m" <<<"$s"; verifie "  et rien envoyé" [ ! -e "$E/envois" ]; }
mkdir -p "$E/faux" "$PHOSQUALE/include" "$B/couvertures" "$R/root" "$R/srv/prophet"/{local/tools/{sqldos,sqlmon},local/emulateurs/phosquale-windows,shots} "$N"/{depot/emulateurs/phosquale-windows,shots}
cat > "$E/faux/scp" <<'F'
#!/bin/bash
echo "scp ${3%%:*}" >> "$E/envois"; cp "$2" "$R${3#*:}"
F
cat > "$E/faux/ssh" <<'F'
#!/bin/bash
echo "ssh $1 $(grep -o "pct exec [0-9]*" <<<"$2")" >> "$E/envois"; c=${*:2}; set -- ${c#*bash -s -- }; t=$1; shift; PROPHET_RACINE="$R" bash -s -- "$R$t" "$@"
F
printf '#!/bin/sh\nexit 0\n' | tee "$E"/faux/{chown,systemctl,journalctl,curl} >/dev/null; chmod +x "$E"/faux/*; export PATH="$E/faux:$PATH"
echo '#define PHOSQUALE_VERSION "9.9.9"' > "$PHOSQUALE/include/squale.h"
for n in phosquale phosquale-9.9.9-windows-x64 squale/{sqldos,sqlmon,dynastar-squale,atelier-squale,invasion-squale}; do
  mkdir -p "$B/$n"; for f in INSTALL.txt LICENSE.txt NOTICE.txt; do echo "$n" > "$B/$n/$f"; done; echo 'version-number: 9.9.9' > "$B/$n/desc.yaml"
  m=${n##*/}; echo neuf > "$B/couvertures/${m/-9.9.9-windows-x64/-windows}.png"
done
W="$B/phosquale-9.9.9-windows-x64"; rm "$W/desc.yaml"; echo 'version-number: 9.9.9' > "$W.yaml"; echo zip > "$W.zip"; mkdir "$W/licences"
echo ancien | tee "$R/srv/prophet/local/tools/"{sqldos,sqlmon}/desc.yaml "$R/srv/prophet/shots/sqldos.png" "$R/srv/prophet/local/emulateurs/phosquale-windows/vieux.zip" "$N/depot/emulateurs/phosquale-windows/vieux.zip" >/dev/null
g() { git -C "$N" -c user.name=essai -c user.email=essai@exemple.invalid "$@"; }; g init -q; g add .; g commit -qm essai

"$P" --essai > "$E/sortie"; verifie "--essai liste sqldos" grep -q '^tools/sqldos/desc.yaml' "$E/sortie"; verifie "--essai n'envoie rien" [ ! -e "$E/envois" ]
verifie "--essai ne touche pas au dépôt" [ -z "$(g status --porcelain)" ]; verifie "plus de sqdos" [ -z "$(grep sqdos "$P")" ]
refuse "ancien nom refusé" 'fiche inconnue' sqdos
refuse "n-squale refusé" 'fiche inconnue' n-squale
sed -i s/9.9.9/9.9.8/ "$B/squale/sqldos/desc.yaml"; refuse "paquet d'une autre version refusé" "sqldos n'est pas en 9.9.9" --maj; sed -i s/9.9.8/9.9.9/ "$B/squale/sqldos/desc.yaml"
mv "$B/squale/atelier-squale" "$E/"; refuse "paquet manquant refusé" 'paquet à refaire' --maj; mv "$E/atelier-squale" "$B/squale/"
echo autre > "$N/depot/emulateurs/phosquale-windows/vieux.zip"; refuse "dépôt modifié refusé" 'non enregistrées' --maj; g checkout -q .
refuse "réglages absents : refusé" 'prophet.conf absent' --maj
echo HOTE=essai > "$PROPHET_CONF"; refuse "réglages incomplets : refusé" 'HOTE ou CT manque' --maj
echo CT=999 >> "$PROPHET_CONF"
if "$P" > "$E/sortie" 2>&1; then echo "RATÉ  remplace sans --maj"; exit 1; fi
verifie "hôte et conteneur pris dans les réglages" [ "$(cat "$E/envois")" = "$(printf 'scp essai\nssh essai pct exec 999')" ]
verifie "déjà en ligne : refusé sans --maj" grep -q 'déjà en ligne' "$E/sortie"; verifie "  serveur intact" grep -qx ancien "$R/srv/prophet/local/tools/sqldos/desc.yaml"; verifie "  dépôt intact" [ -z "$(g status --porcelain)" ]
"$P" --maj > "$E/sortie"; l="$R/srv/prophet/local"
for p in emulateurs/phosquale emulateurs/phosquale-windows tools/sqldos tools/dynastar-squale tools/atelier-squale; do verifie "$p en ligne" grep -q 9.9.9 "$l/$p/desc.yaml"; verifie "  identique au dépôt" diff -r "$l/$p" "$N/depot/$p"; done
verifie "zip Windows en ligne" [ -s "$l/emulateurs/phosquale-windows/phosquale-9.9.9-windows-x64.zip" ]; verifie "ancien zip parti" [ ! -e "$l/emulateurs/phosquale-windows/vieux.zip" ]
verifie "sqlmon non touché" grep -qx ancien "$l/tools/sqlmon/desc.yaml"; verifie "invasion non ajouté" [ ! -e "$l/games/invasion-squale" ]
verifie "ancienne fiche gardée" grep -qx ancien "$R"/root/phosquale-avant-9.9.9-*/tools/sqldos/desc.yaml; verifie "ancienne jaquette gardée" grep -qx ancien "$R"/root/phosquale-avant-9.9.9-*/shots/sqldos.png
verifie "jaquette en ligne et au dépôt" cmp "$R/srv/prophet/shots/sqldos.png" "$N/shots/sqldos.png"; verifie "pas de reste sur le serveur" [ -z "$(ls -A "$R/srv/prophet" | grep '^\.')" ]
sleep 1      # la sauvegarde porte la date à la seconde
"$P" --maj sqlmon invasion-squale > "$E/sortie" 2>&1; verifie "sqlmon publié à la demande" grep -q 9.9.9 "$l/tools/sqlmon/desc.yaml"; verifie "invasion publié à la demande" grep -q 9.9.9 "$l/games/invasion-squale/desc.yaml"
echo "tout est bon"
