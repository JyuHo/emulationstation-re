# Génère icon.svg : icône 720x720 (tuile arrondie, palette Mono, lettrage maison).
# Rendu PNG : rsvg-convert -w 256 -h 256 -o ../../resources/window_icon_256.png icon.svg
# L'ICO Windows reprend des rendus rsvg-convert aux tailles 16, 24, 32, 48, 64 et 256.
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from letters import word

BG, AMBER, WHITE = '#0A0C10', '#F2B84B', '#F2F4F8'
OUT = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE / 'icon.svg'


def build():
    o = ['<svg xmlns="http://www.w3.org/2000/svg" width="720" height="720" viewBox="0 0 720 720">']
    o.append(f'<rect x="22" y="22" width="676" height="676" rx="118" fill="{BG}" stroke="{AMBER}" stroke-width="22"/>')
    size, gap = 252, 24
    top = (720 - (size * 2 + gap)) / 2
    b1 = top + size
    b2 = b1 + gap + size
    o.append('<g transform="translate(360 0) scale(1.15 1) translate(-360 0)">')
    for text, base, color in [('ES', b1, WHITE), ('RE', b2, AMBER)]:
        d, _ = word(text, 360, base, size, gap=10)
        o.append(f'<path d="{d}" fill="{color}" fill-rule="evenodd" stroke="{color}" stroke-width="5" stroke-linejoin="round"/>')
    o.append('</g>')
    o.append('</svg>')
    return '\n'.join(o)


OUT.write_text(build(), encoding='utf-8')
print(f'wrote {OUT}')
