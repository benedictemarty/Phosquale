#!/usr/bin/env python3
# SPDX-License-Identifier: EUPL-1.2
# Auteur : bmarty
"""Partage un dossier de disquettes avec le lecteur N: de SQLDOS, en lecture seule. Sous SQLDOS : NET 127.0.0.1:8090/NOM.imd

Les .imd sont lues telles quelles, les .dsk sont des images sans en-tête. Avec --page, sert aussi la version pour navigateur, et relaie
vers le catalogue Prophet les seules demandes /files/PAQUET/NUMÉRO, pour que NET sans adresse y marche. N'écoute que ce PC, sauf --reseau."""
import argparse
import os
import re
import sys
import urllib.error
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import unquote

PROPHET = "http://prophet.3617.fr:8998"
TAILLE_MAX = 4 << 20
TYPES = {".html": "text/html; charset=utf-8", ".js": "text/javascript; charset=utf-8", ".css": "text/css; charset=utf-8", ".wasm": "application/wasm",
         ".svg": "image/svg+xml", ".json": "application/json", ".txt": "text/plain; charset=utf-8"}


def brute(d):
    """Contenu d'une .imd, en image sans en-tête : autant de secteurs de 256 octets dans chaque piste, piste 0 comprise. ValueError si ce n'est pas une disquette FLEX."""
    if d[:4] != b"IMD ":
        raise ValueError("pas une .imd")
    i, sect = d.index(b"\x1a") + 1, {}
    while i < len(d):
        _, cyl, tete, n, code = d[i:i + 5]
        i += 5
        if code > 6:
            raise ValueError("taille de secteur inconnue")
        numeros = d[i:i + n]
        i += n * (1 + bool(tete & 0x80) + bool(tete & 0x40))       # cartes des cylindres et des têtes, facultatives
        octets = 128 << code
        for r in numeros:
            genre = d[i]
            i += 1
            if genre == 0:
                continue
            if genre > 8:
                raise ValueError("secteur inconnu")
            if genre % 2:
                contenu = d[i:i + octets]
                i += octets
            else:
                contenu = d[i:i + 1] * octets
                i += 1
            if len(contenu) != octets:
                raise ValueError("fichier tronqué")
            if octets == 256:
                sect[cyl, r] = contenu
    sir = sect.get((0, 3))
    if not sir or not sir[38] or not sir[39]:
        raise ValueError("pas une disquette FLEX")
    return b"".join(sect.get((p, s), bytes(256)) for p in range(sir[38] + 1) for s in range(1, sir[39] + 1))


class Dossier:
    def __init__(self, chemin):
        self.chemin, self.cache = chemin, {}

    def noms(self):
        return sorted(n for n in os.listdir(self.chemin) if n.lower().endswith((".imd", ".dsk")) and os.path.isfile(os.path.join(self.chemin, n)))

    def image(self, demande):
        for nom in self.noms():
            if nom.lower() == demande.lower():
                p = os.path.join(self.chemin, nom)
                e = os.stat(p)
                if e.st_size > TAILLE_MAX:
                    return None
                cle = e.st_mtime_ns, e.st_size
                if self.cache.get(nom, (None,))[0] != cle:          # relue si le fichier a changé
                    with open(p, "rb") as f:
                        d = f.read()
                    try:
                        self.cache[nom] = cle, brute(d) if nom.lower().endswith(".imd") else d
                    except (ValueError, IndexError) as x:
                        print(f"{nom} : {x}", file=sys.stderr, flush=True)
                        return None
                return self.cache[nom][1]
        return None


def fichier_de_page(page, nom):
    racine = os.path.realpath(page)
    p = os.path.realpath(os.path.join(racine, nom or "index.html"))
    if not p.startswith(racine + os.sep) or not os.path.isfile(p):
        return None
    with open(p, "rb") as f:
        return f.read()


def gere(dossier, page, prophet):
    class Reponse(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"
        timeout = 60

        def log_message(self, *_):
            pass

        def envoie(self, code, d, genre="application/octet-stream", plus=""):
            # d'un seul envoi : en deux, chaque secteur attendrait 40 ms
            self.wfile.write(f"HTTP/1.1 {code} -\r\nContent-Type: {genre}\r\nContent-Length: {len(d)}\r\nAccept-Ranges: bytes\r\nX-Content-Type-Options: nosniff\r\n{plus}\r\n".encode() + d)

        def do_GET(self):
            nom = unquote(self.path.split("?")[0]).lstrip("/")
            plage = re.fullmatch(r"bytes=(\d{1,12})-(\d{1,12})", self.headers.get("Range", ""))
            if page and re.fullmatch(r"files/[a-z0-9-]{1,64}/\d{1,3}", nom):
                return self.relaie(nom)
            d = None if "/" in nom or "\0" in nom else dossier.image(nom)
            genre = "application/octet-stream"
            if d is None and page and "\0" not in nom:
                d, genre = fichier_de_page(page, nom), TYPES.get(os.path.splitext(nom or "x.html")[1], genre)
            if d is None:
                return self.envoie(404, b"")
            if not plage:
                return self.envoie(200, d, genre)
            a, b = int(plage[1]), min(int(plage[2]), len(d) - 1)
            if a > b:
                return self.envoie(416, b"", genre, f"Content-Range: bytes */{len(d)}\r\n")
            return self.envoie(206, d[a:b + 1], genre, f"Content-Range: bytes {a}-{b}/{len(d)}\r\n")

        def relaie(self, nom):
            q = urllib.request.Request(f"{prophet}/{nom}", headers={"User-Agent": "phosquale"})
            if self.headers.get("Range"):
                q.add_header("Range", self.headers["Range"])
            try:
                with urllib.request.urlopen(q, timeout=10) as r:
                    d = r.read(TAILLE_MAX + 1)
                    return self.envoie(r.status, d) if len(d) <= TAILLE_MAX else self.envoie(502, b"")
            except urllib.error.HTTPError as x:
                return self.envoie(x.code, b"")
            except (OSError, ValueError):
                return self.envoie(502, b"")
    return Reponse


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("dossier", nargs="?", default="disquettes", help="dossier des disquettes (défaut : disquettes)")
    a.add_argument("--port", type=int, default=8090)
    a.add_argument("--page", metavar="DOSSIER", help="version pour navigateur, build/web")
    a.add_argument("--reseau", action="store_true", help="répondre aussi aux autres machines du réseau : tout le dossier leur est lisible")
    a.add_argument("--prophet", default=PROPHET, help=argparse.SUPPRESS)
    o = a.parse_args()
    for d in (o.dossier, o.page):
        if d and not os.path.isdir(d):
            a.error(f"dossier introuvable : {d}")
    dossier = Dossier(o.dossier)
    s = ThreadingHTTPServer(("" if o.reseau else "127.0.0.1", o.port), gere(dossier, o.page, o.prophet))
    port = s.server_address[1]
    if o.page:
        print(f"Page : http://127.0.0.1:{port}/")
    for n in dossier.noms():
        print(f"NET 127.0.0.1:{port}/{n}" + ("   nom impossible à taper : pas d'espace ni d'accent, 42 lettres au plus" if not re.fullmatch(r"[!-~]{1,42}", n) else ""))
    print("Ouvert au réseau local : mettre l'adresse de ce PC à la place de 127.0.0.1" if o.reseau else "Ce PC seulement (--reseau pour les autres machines)", "; Ctrl+C arrête", flush=True)
    try:
        s.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
