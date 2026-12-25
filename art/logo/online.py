# Génère le logo d'ES-ONLINE pour la page web : le nom, et l'icône aux deux flèches qui se répondent (deux joueurs).
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from letters import word

BG, AMBER, WHITE = "#0A0C10", "#F2B84B", "#F2F4F8"
SITE = HERE / "../../server/site"


def letters(d, color):
    return f'<path d="{d}" fill="{color}" fill-rule="evenodd" stroke="{color}" stroke-linejoin="round"/>'


def svg(w, h, *shapes):
    return f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">{"".join(shapes)}</svg>\n'


def name():
    white, w1 = word("ES", 4, 124, 120, anchor="start")
    amber, w2 = word("-ONLINE", 20 + w1, 124, 120, anchor="start")
    return svg(round(24 + w1 + w2), 128, letters(white, WHITE), letters(amber, AMBER))


def arrow(center, radius, start, end, size):
    a0, a1 = math.radians(start), math.radians(end)
    x0, y0 = center + radius * math.cos(a0), center + radius * math.sin(a0)
    x1, y1 = center + radius * math.cos(a1), center + radius * math.sin(a1)
    ahead, side = (-math.sin(a1) * size * 1.7, math.cos(a1) * size * 1.7), (math.cos(a1) * size, math.sin(a1) * size)
    tip = [(x1 + ahead[0], y1 + ahead[1]), (x1 + side[0], y1 + side[1]), (x1 - side[0], y1 - side[1])]
    points = " ".join(f"{x:.1f},{y:.1f}" for x, y in tip)
    return (
        f'<path d="M{x0:.1f} {y0:.1f}A{radius} {radius} 0 0 1 {x1:.1f} {y1:.1f}" fill="none" stroke="{AMBER}" stroke-width="11"/>'
        f'<polygon points="{points}" fill="{AMBER}"/>'
    )


def icon():
    frame = "M86 16H426L496 86V426L426 496H86L16 426V86Z"
    return svg(
        512,
        512,
        f'<path d="{frame}" fill="{BG}" stroke="{AMBER}" stroke-width="10"/>',
        arrow(256, 190, 196, 318, 20),
        arrow(256, 190, 16, 138, 20),
        letters(word("ES", 256, 246, 112, gap=18)[0], WHITE),
        letters(word("ON", 256, 378, 112, gap=18)[0], AMBER),
    )


(SITE / "logo.svg").write_text(name(), encoding="utf-8")
(SITE / "icon.svg").write_text(icon(), encoding="utf-8")
