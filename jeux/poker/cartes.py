#!/usr/bin/env python3
# SPDX-License-Identifier: EUPL-1.2
"""Refait cartes.txt depuis les dessins de Dmitry Fomin (CC0, Wikimedia Commons) :
cartes.py english_pattern_playing_cards_deck.svg atlas_deck_card_back_blue_and_brown.svg cartes.txt
Il faut rsvg-convert et Pillow. Le jeu se construit sans : cartes.txt est fourni, et se retouche à la main."""
import io
import subprocess
import sys
from PIL import Image

W, H = 48, 88
RANGS = "A23456789TVDR"                    # comme dans l'aide du jeu : valet, dame, roi
LETTRES = {"A": "01110 10001 10001 11111 10001 10001 10001", "2": "01110 10001 00001 00110 01000 10000 11111",
           "3": "11110 00001 00001 01110 00001 00001 11110", "4": "00010 00110 01010 10010 11111 00010 00010",
           "5": "11111 10000 11110 00001 00001 10001 01110", "6": "01110 10000 10000 11110 10001 10001 01110",
           "7": "11111 00001 00010 00100 01000 01000 01000", "8": "01110 10001 10001 01110 10001 10001 01110",
           "9": "01110 10001 10001 01111 00001 00001 01110", "T": "100111 101101 101101 101101 101101 101101 100111",
           "V": "10001 10001 10001 10001 01010 01010 00100", "D": "11110 10001 10001 10001 10001 10001 11110",
           "R": "11110 10001 10001 11110 10100 10010 10001"}
SIGNES = ["0001000 0011100 0111110 1111111 1111111 0101010 0011100", "0110110 1111111 1111111 1111111 0111110 0011100 0001000",
          "0001000 0011100 0111110 1111111 0111110 0011100 0001000", "0011100 0011100 1101011 1111111 1101011 0001000 0011100"]
BASES = [((255, 255, 255), "."), ((0, 0, 0), "#"), ((255, 85, 85), "R"), ((85, 85, 170), "B"), ((255, 255, 85), "J")]
DOS = [((255, 255, 255), "."), ((85, 85, 170), "B"), ((170, 120, 90), "C")]


def image(svg, w):
    return Image.open(io.BytesIO(subprocess.run(["rsvg-convert", "-w", str(w), svg], check=True, capture_output=True).stdout)).convert("RGBA")


def proche(p, bases):
    return min(bases, key=lambda b: sum((a - c) ** 2 for a, c in zip(p, b[0])) * (0.6 if b[1] == "#" else 1))[1]


def couleur(p, rang, signe):
    if rang not in "VDR":                  # deux couleurs seulement
        return "." if min(p) > 150 else "R" if signe in (1, 2) else "#"
    if max(p) - min(p) < 60:               # un gris : trait noir lissé
        return "." if min(p) > 150 else "#"
    return proche(p, BASES)


def coins(t):
    """Coins arrondis : la table se voit au travers."""
    for y, n in ((0, 2), (1, 1)):
        for x in range(n):
            for u, v in ((x, y), (W - 1 - x, y), (x, H - 1 - y), (W - 1 - x, H - 1 - y)):
                t[v][u] = "x"


def pose(t, dessin, x0, y0, c):
    """Un dessin et le même, tête en bas, dans le coin opposé."""
    for y, l in enumerate(dessin.split()):
        for x, b in enumerate(l):
            if b == "1":
                t[y0 + y][x0 + x] = c
                t[H - 1 - y0 - y][W - 1 - x0 - x] = c


def carte(im, rang, signe):
    im = im.resize((W, H), Image.LANCZOS)
    t = [[couleur(im.getpixel((x, y))[:3], rang, signe) for x in range(W)] for y in range(H)]
    for y in range(23):                    # le rang et le signe des coins, illisibles une fois réduits
        for x in range(9):
            t[y][x] = t[H - 1 - y][W - 1 - x] = "."
    c = "R" if signe in (1, 2) else "#"
    pose(t, LETTRES[rang], 1 if rang == "T" else 2, 2, c)
    pose(t, SIGNES[signe], 1, 11, c)
    coins(t)
    return t


def bandes(vides):
    r, d = [], None
    for i, v in enumerate(vides + [True]):
        if not v and d is None:
            d = i
        if v and d is not None:
            r.append((d, i))
            d = None
    return r


planche = image(sys.argv[1], 5100 // 2).convert("RGB")
w, h = planche.size
fond = lambda p: abs(p[0] - 85) < 12 and abs(p[1] - 170) < 12 and abs(p[2] - 85) < 12
cols = bandes([sum(fond(planche.getpixel((x, y))) for y in range(0, h, 9)) > h / 9 * .9 for x in range(w)])
rows = bandes([sum(fond(planche.getpixel((x, y))) for x in range(0, w, 9)) > w / 9 * .9 for y in range(h)])
assert len(cols) == 13 and len(rows) == 4, (cols, rows)
dos = image(sys.argv[2], 960)
blanc = Image.new("RGBA", dos.size, "white")
dos = Image.alpha_composite(blanc, dos).convert("RGB").resize((W, H), Image.LANCZOS)
with open(sys.argv[3], "w") as f:
    f.write("; Cartes du poker, " + f"{W} x {H}" + " points. D'après « English pattern playing cards deck » et « Atlas deck card back blue and brown »\n"
            "; de Dmitry Fomin, Wikimedia Commons, domaine public (CC0 1.0). Rangs et signes des coins redessinés.\n"
            "; . blanc, # noir, R rouge, B bleu, J jaune, C cyan, x la table. Ordre : pique, coeur, carreau, trèfle, de l'as au roi ; puis le dos.\n")
    for s, (y0, y1) in enumerate(rows):
        for r, (x0, x1) in enumerate(cols):
            f.write(f"carte {RANGS[r]}{'PCKT'[s]}\n" + "".join("".join(l) + "\n" for l in carte(planche.crop((x0, y0, x1, y1)), RANGS[r], s)))
    t = [[proche(dos.getpixel((x, y)), DOS) for x in range(W)] for y in range(H)]
    for y in range(H):
        for x in range(W):
            if x in (0, 1, W - 1, W - 2) or y in (0, 1, H - 1, H - 2):
                t[y][x] = "."
    coins(t)
    f.write("carte dos\n" + "".join("".join(l) + "\n" for l in t))
