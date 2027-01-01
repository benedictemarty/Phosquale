#!/usr/bin/env python3
# SPDX-License-Identifier: EUPL-1.2
# Auteur : bmarty
"""Essai de tools/serveur.py : test_serveur.py SERVEUR.py DISQUE SYSTEME.imd. Tout reste sur ce PC : Prophet est remplacé par un faux."""
import http.client
import importlib.util
import os
import random
import re
import subprocess
import sys
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

serveur, disque, systeme = sys.argv[1:4]
spec = importlib.util.spec_from_file_location("serveur", serveur)
module = importlib.util.module_from_spec(spec)
sys.dont_write_bytecode = True
spec.loader.exec_module(module)
essais = rates = 0


def verifie(ok, quoi):
    global essais, rates
    essais += 1
    if not ok:
        rates += 1
        print("  RATÉ", quoi)


vues = []


class Faux(BaseHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def do_GET(self):
        vues.append((self.path, dict(self.headers)))
        ok = self.path == "/files/n-squale/2"
        self.send_response(206 if ok else 404)
        self.send_header("Content-Length", "256" if ok else "0")
        self.end_headers()
        self.wfile.write(b"P" * 256 if ok else b"")


with tempfile.TemporaryDirectory() as t:
    d, page = t + "/disquettes", t + "/page"
    os.mkdir(d)
    os.mkdir(page)
    imd = open(systeme, "rb").read()
    open(d + "/Systeme.imd", "wb").write(imd)
    open(d + "/faux.imd", "wb").write(b"IMD rien\x1a")
    open(d + "/coupe.imd", "wb").write(imd[:len(imd) // 2])
    open(d + "/brut.dsk", "wb").write(bytes(range(256)) * 4)
    open(d + "/notes.txt", "w").write("privé")
    open(t + "/secret.imd", "wb").write(imd)
    open(t + "/secret.txt", "w").write("privé")
    open(page + "/index.html", "w").write("accueil")
    os.symlink(t + "/secret.txt", page + "/lien.txt")
    subprocess.run([disque, "brut", systeme, t + "/ref.dsk"], check=True, stdout=subprocess.DEVNULL)
    ref = open(t + "/ref.dsk", "rb").read()
    faux = ThreadingHTTPServer(("127.0.0.1", 0), Faux)
    threading.Thread(target=faux.serve_forever, daemon=True).start()

    def lance(*plus):
        p = subprocess.Popen([sys.executable, serveur, d, "--port", "0", "--prophet", f"http://127.0.0.1:{faux.server_address[1]}", *plus], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
        dit = ""
        while "Ctrl+C" not in dit:
            l = p.stdout.readline()
            if not l:
                sys.exit("le serveur ne démarre pas : " + dit)
            dit += l
        return p, int(re.search(r"127\.0\.0\.1:(\d+)", dit)[1]), dit

    p, port, dit = lance("--page", page)
    try:
        c = http.client.HTTPConnection("127.0.0.1", port, timeout=10)

        def demande(chemin, plage=None, methode="GET"):
            c.request(methode, chemin, headers={"Range": plage} if plage else {})
            r = c.getresponse()
            return r.status, r.read(), r.headers

        verifie("Systeme.imd" in dit and "Ce PC seulement" in dit and "notes.txt" not in dit, "annonce : " + dit)
        verifie(demande("/Systeme.imd")[:2] == (200, ref), "image entière")
        verifie(demande("/SYSTEME.IMD", "bytes=00000512-00000767")[:2] == (206, ref[512:768]), "un secteur, nom en capitales")
        for x in random.Random(1).sample(range(len(ref) // 256), 100):
            verifie(demande("/Systeme.imd", f"bytes={x * 256:08}-{x * 256 + 255:08}")[:2] == (206, ref[x * 256:x * 256 + 256]), f"secteur {x}")
        r = demande("/brut.dsk", "bytes=768-2000")
        verifie(r[:2] == (206, bytes(range(256))) and r[2]["Content-Range"] == "bytes 768-1023/1024", "fin de l'image")
        for x in ("bytes=1024-1279", "bytes=9-3"):
            verifie(demande("/brut.dsk", x)[:2] == (416, b""), "plage fausse " + x)
        verifie(demande("/")[:2] == (200, b"accueil"), "page")
        for x in ("/faux.imd", "/coupe.imd", "/notes.txt", "/absent.imd", "/../secret.imd", "/%2e%2e/secret.imd", "/..%2fsecret.txt", "/../secret.txt", "//etc/passwd", "/lien.txt", "/%00", "/disquettes/Systeme.imd", "/files/../secret.txt"):
            verifie(demande(x)[:2] == (404, b""), "servi à tort : " + x)
        # relais : la demande et la plage, rien d'autre
        verifie(demande("/files/n-squale/2", "bytes=0-255")[:2] == (206, b"P" * 256) and vues[-1][0] == "/files/n-squale/2" and vues[-1][1]["Range"] == "bytes=0-255", "relais")
        verifie(set(vues[-1][1]) <= {"Host", "Range", "User-Agent", "Connection", "Accept-Encoding"} and vues[-1][1]["User-Agent"] == "phosquale", f"le relais en dit trop : {vues[-1][1]}")
        verifie(demande("/files/absent/2")[0] == 404, "relais, absent")
        n = len(vues)
        for x in ("/files/n-squale", "/files/n-squale/2/x", "/upload/x", "/files/A/1"):
            verifie(demande(x)[0] == 404 and len(vues) == n, "relayé à tort : " + x)
        faux.shutdown()
        faux.server_close()
        verifie(demande("/files/n-squale/2")[0] == 502, "Prophet absent")
        # fichier changé pendant le service
        open(d + "/brut.dsk", "wb").write(b"Z" * 512)
        verifie(demande("/brut.dsk")[:2] == (200, b"Z" * 512), "fichier changé")
        verifie(demande("/brut.dsk", methode="PUT")[0] == 501, "écriture")
        c.close()
        verifie(open(d + "/Systeme.imd", "rb").read() == imd, "disquette modifiée")
    finally:
        p.terminate()
        p.wait()
    # sans page : ni page, ni relais
    p, port, dit = lance()
    try:
        c = http.client.HTTPConnection("127.0.0.1", port, timeout=10)
        verifie(demande("/")[0] == 404 and demande("/files/n-squale/2")[0] == 404 and demande("/brut.dsk")[0] == 200, "sans page")
        c.close()
    finally:
        p.terminate()
        p.wait()
    # .imd abîmées au hasard : refusées ou lues, jamais d'autre erreur
    h = random.Random(2)
    for i in range(300):
        x = bytearray(imd[:h.randrange(40, len(imd))] if i % 2 else imd)
        for _ in range(h.randrange(1, 20)):
            x[h.randrange(min(len(x), 3000))] = h.randrange(256)
        try:
            module.brute(bytes(x))
        except (ValueError, IndexError):
            pass
        except Exception as e:
            verifie(False, f"abîmée {i} : {e!r}")
    essais += 1
print(f"serveur : {essais} contrôles, {rates} ratés")
sys.exit(rates != 0)
