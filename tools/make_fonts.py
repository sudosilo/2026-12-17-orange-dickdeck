# GREEN PHONE EDIT
# Turns two open licensed typefaces into firmware/dickdeck/deck_font.h (4 bit smooth glyphs and the sine table).
# Usage: python3 tools/make_fonts.py LilitaOne.ttf DMSans-SemiBold.ttf    Needs: pip install pillow
import math, sys
from PIL import Image, ImageDraw, ImageFont
out = ['// GREEN PHONE EDIT', '// Made by tools/make_fonts.py from Lilita One and DM Sans (both SIL Open Font License).', '#pragma once', '#include <stdint.h>',
       'struct Glyph { uint16_t off; uint8_t w, h; int8_t xo, yo; uint8_t adv; };', 'struct Font { const uint8_t *bits; const Glyph *g; uint8_t lh; };']
def make(name, ttf, size, chars, space=0):
    f = ImageFont.truetype(ttf, size); cap = f.getbbox('H')[1]; bits = []; gl = []
    for c in range(32, 127):
        ch = chr(c); adv = round(f.getlength(ch)) + (space if ch == ' ' else 0); b = f.getbbox(ch); w, h = b[2] - b[0], b[3] - b[1]
        if ch not in chars or w <= 0 or h <= 0: gl.append((0, 0, 0, 0, 0, adv if ch == ' ' or ch in chars else 0)); continue
        im = Image.new('L', (w, h)); ImageDraw.Draw(im).text((-b[0], -b[1]), ch, font=f, fill=255)
        off = len(bits); p = [round(v / 17) for v in im.tobytes()] + ([0] if w * h % 2 else [])
        bits += [p[i] << 4 | p[i + 1] for i in range(0, len(p), 2)]; gl.append((off, w, h, b[0], b[1] - cap, adv))
    H = f.getbbox('H')
    out.append('static const uint8_t %s_bits[] = {%s};' % (name, ','.join(map(str, bits))))
    out.append('static const Glyph %s_g[95] = {%s};' % (name, ','.join('{%d,%d,%d,%d,%d,%d}' % g for g in gl)))
    out.append('static const Font %s = {%s_bits, %s_g, %d};' % (name, name, name, H[3] - H[1]))
every = ''.join(map(chr, range(33, 127)))
make('F_S', sys.argv[2], 13, every)
make('F_M', sys.argv[1], 21, every, 3)
make('F_L', sys.argv[1], 44, ''.join(c for c in every if not c.islower()))
out.append('static const int8_t SIN8[256] = {' + ','.join(str(round(127 * math.sin(i * math.pi / 128))) for i in range(256)) + '};')
open('firmware/dickdeck/deck_font.h', 'w').write('\n'.join(out) + '\n')
