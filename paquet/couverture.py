# SPDX-License-Identifier: EUPL-1.2
# Images de 320 x 240 pour le catalogue.
# couverture.py SORTIE.png TITRE SOUS-TITRE CENTRE.ppm [GAUCHE.ppm DROITE.ppm]
import sys
from PIL import Image, ImageDraw, ImageFont
o = Image.new('RGB', (320, 240), (0, 0, 40))
d = ImageDraw.Draw(o)
for y in range(240): d.line((0, y, 320, y), fill=(y // 8, 0, 30 + y // 3))
gras = '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
d.text((160, 24), sys.argv[2], font=ImageFont.truetype(gras, 36), fill=(255, 220, 40), anchor='mm', stroke_width=2, stroke_fill=(160, 0, 90))
d.text((160, 50), sys.argv[3], font=ImageFont.truetype(gras, 13), fill=(120, 230, 255), anchor='mm')
places = [(82, 66, 156), (6, 88, 116), (198, 88, 116)][:len(sys.argv) - 4]
for f, (x, y, t) in reversed(list(zip(sys.argv[4:], places))):
    d.rectangle((x - 3, y - 3, x + t + 2, y + t + 2), fill=(20, 20, 28), outline=(150, 150, 170))
    o.paste(Image.open(f).resize((t, t), Image.LANCZOS), (x, y))
o.save(sys.argv[1])
