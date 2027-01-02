#!/bin/bash
# Publie sur prophet.3617.fr les fiches de Phosquale, depuis build/paquet, puis les recopie dans ~/Projets/Neo6502Prophet.
# Usage : paquet/prophet.sh [--essai] [--maj] [fiche...]
#   --essai : prépare et contrôle tout, n'envoie et ne modifie rien
#   --maj   : remplace les fiches déjà en ligne ; les anciennes sont gardées dans /root/phosquale-avant-VERSION-DATE sur la CT
#   fiches  : phosquale phosquale-windows sqldos dynastar-squale atelier-squale (par défaut, toutes celles-là),
#             sqlmon et invasion-squale, à nommer quand elles ont changé
# Avant : make dist, puis make dist-squale, puis dist-dynastar, dist-atelier et dist-windows.
# Non traités : n-squale (n.dsk doit rester /files/n-squale/2) et la version web (/srv/prophet/squale).
# Serveur : paquet/prophet.conf, hors git, deux lignes : HOTE=alias ssh du serveur, CT=numéro du conteneur Proxmox.
# Après : enregistrer depot/ et shots/ par un commit dans Neo6502Prophet, dont tools/publish.sh remplace tout le serveur.
set -euo pipefail
S="${PHOSQUALE:-$(realpath "$(dirname "$0")/..")}"; B="$S/build/paquet"; N="$HOME/Projets/Neo6502Prophet"
C="${PROPHET_CONF:-$S/paquet/prophet.conf}"; HOTE=; CT=; MAJ=non; ESSAI=non; L=()
arret() { echo "$*, rien envoyé" >&2; exit 1; }
for a in "$@"; do case $a in
  --maj) MAJ=oui;; --essai) ESSAI=oui;;
  phosquale|phosquale-windows) L+=("emulateurs/$a");;
  sqldos|sqlmon|dynastar-squale|atelier-squale) L+=("tools/$a");;
  invasion-squale) L+=("games/$a");;
  *) arret "$a : option ou fiche inconnue";;
esac; done
[ ${#L[@]} -gt 0 ] || L=(emulateurs/phosquale emulateurs/phosquale-windows tools/sqldos tools/dynastar-squale tools/atelier-squale)
V=$(sed -n 's/^#define PHOSQUALE_VERSION "\([0-9.]*\)".*/\1/p' "$S/include/squale.h"); [ -n "$V" ] || arret "version de Phosquale introuvable"

W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
mkdir "$W/shots"
for p in "${L[@]}"; do
  n=${p##*/}; mkdir -p "$W/$p"
  case $n in
    phosquale) d="$B/phosquale";;
    phosquale-windows) d="$B/phosquale-$V-windows-x64";;
    *) d="$B/squale/$n";;
  esac
  [ -d "$d" ] || arret "$d absent : paquet à refaire"
  if [ $n = phosquale-windows ]; then cp "$d"/{INSTALL,LICENSE,NOTICE}.txt "$d.zip" "$W/$p/"; cp "$d.yaml" "$W/$p/desc.yaml"
  else cp "$d"/* "$W/$p/"; fi
  grep -qx "version-number: $V" "$W/$p/desc.yaml" || arret "$n n'est pas en $V : paquet à refaire"
  cp "$B/couvertures/$n.png" "$W/shots/"
  [ -d "$N/depot" ] || arret "$N/depot absent"
  m=$(git -C "$N" status --porcelain -- "depot/$p" "shots/$n.png")
  [ -z "$m" ] || arret "modifications non enregistrées dans $N pour $n"
done
echo "Phosquale $V : ${L[*]}"
if [ $ESSAI = oui ]; then (cd "$W" && find . -type f -printf '%P  %s octets\n' | sort); echo "essai : rien envoyé, rien modifié"; exit 0; fi

[ -r "$C" ] || arret "$C absent : y mettre HOTE=alias ssh et CT=numéro du conteneur"
. "$C"; [ -n "$HOTE" ] && [ -n "$CT" ] || arret "HOTE ou CT manque dans $C"
T=/root/phosquale-prophet-$V.tar; A=$(mktemp); trap 'rm -rf "$W" "$A"' EXIT
tar -cf "$A" -C "$W" .
scp -q "$A" "$HOTE:$T"
ssh "$HOTE" "pct push $CT $T $T </dev/null && rm -f $T && pct exec $CT -- bash -s -- $T $V $MAJ ${L[*]}" <<'FIN'
set -euo pipefail
T=$1; V=$2; MAJ=$3; shift 3
R=${PROPHET_RACINE:-}; D=$R/srv/prophet/local; A=$R/root/phosquale-avant-$V-$(date +%Y%m%d-%H%M%S)      # PROPHET_RACINE : pour l'essai seulement
W=$(mktemp -d "$R/srv/prophet/.phosquale.XXXX"); trap 'rm -rf "$W" "$T"' EXIT
for p in "$@"; do if [ -e "$D/$p" ] && [ "$MAJ" != oui ]; then echo "$p déjà en ligne (--maj pour remplacer), rien changé"; exit 1; fi; done
tar -C "$W" --no-same-owner -xf "$T"
for p in "$@"; do [ -s "$W/$p/desc.yaml" ] && [ -s "$W/shots/${p##*/}.png" ] || { echo "$p incomplet, rien changé"; exit 1; }; done
chown -R root:prophet "$W"; find "$W" -type d -exec chmod 750 {} +; find "$W" -type f -exec chmod 640 {} +
mkdir "$A"
for p in "$@"; do
  n=${p##*/}; mkdir -p "$A/${p%/*}" "$A/shots" "$D/${p%/*}"
  if [ -e "$D/$p" ]; then mv "$D/$p" "$A/$p"; fi
  if [ -e "$R/srv/prophet/shots/$n.png" ]; then cp -p "$R/srv/prophet/shots/$n.png" "$A/shots/"; fi
  mv "$W/$p" "$D/$p"; mv "$W/shots/$n.png" "$R/srv/prophet/shots/$n.png"
done
echo "fiches en place, anciennes dans $A"
systemctl start prophet-refresh.service || true
journalctl -u prophet-refresh.service -n 3 --no-pager -o cat || true
echo "si le journal dit KO : attendre 4 minutes, puis systemctl start prophet-refresh.service"
FIN

# la production est à jour : le même contenu dans le dépôt de Neo6502Prophet, sans garder les fichiers disparus
for p in "${L[@]}"; do
  rm -rf "${N:?}/depot/$p"; mkdir -p "$N/depot/$p" "$N/shots"
  cp "$W/$p"/* "$N/depot/$p/"; cp "$W/shots/${p##*/}.png" "$N/shots/"
done
echo "recopié dans $N : reste à y faire le commit"
sleep "${ATTENTE:-5}"
for p in "${L[@]}"; do curl -sS -m 20 -o /dev/null -w "${p##*/} : HTTP %{http_code}\n" "https://prophet.3617.fr/app/${p##*/}" || true; done
