"""Generates SQLane.ico, the application icon, into SQLTools/res.

The design is a rounded blue tile in the style of Windows 11 app icons, holding a white database
cylinder crossed by an amber lane that ends in an arrow (the query). It is drawn on a 256-unit
grid at 8x and scaled down; below 32 px the cylinder loses its disc separator and the lane is
drawn thicker, and the dashed lane marking only appears from 40 px, where it stays visible.

    python tools/app_icon.py
"""

from pathlib import Path

from PIL import Image, ImageDraw

SIZES = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]
SUPERSAMPLING = 8

TILE_TOP = (30, 136, 222)
TILE_BOTTOM = (0, 84, 158)  # FlatVisualStyle kAccentPressed
CYLINDER_BODY = (214, 233, 250)
CYLINDER_TOP = (255, 255, 255)
SEPARATOR = (0, 103, 192)  # FlatVisualStyle kAccent
LANE = (255, 185, 0)
LANE_EDGE = (196, 122, 0)
LANE_MARK = (255, 255, 255)

RES_DIR = Path(__file__).resolve().parent.parent / "SQLTools" / "res"


class Canvas:
    def __init__(self, size):
        self.size = size
        self.big = size * SUPERSAMPLING
        self.scale = self.big / 256.0
        self.img = Image.new("RGBA", (self.big, self.big), (0, 0, 0, 0))
        self.draw = ImageDraw.Draw(self.img)

    def box(self, *units):
        return [round(u * self.scale) for u in units]

    def width(self, units):
        return max(1, round(units * self.scale))

    def points(self, pairs):
        return [(round(x * self.scale), round(y * self.scale)) for x, y in pairs]

    def scaled_down(self):
        return self.img.resize((self.size, self.size), Image.LANCZOS)


def draw_tile(canvas):
    mask = Image.new("L", (canvas.big, canvas.big), 0)
    ImageDraw.Draw(mask).rounded_rectangle(canvas.box(16, 16, 240, 240), radius=canvas.width(52), fill=255)
    gradient = Image.new("RGBA", (canvas.big, canvas.big))
    gd = ImageDraw.Draw(gradient)
    for y in range(canvas.big):
        t = y / (canvas.big - 1)
        gd.line([(0, y), (canvas.big, y)],
                fill=tuple(int(TILE_TOP[i] + (TILE_BOTTOM[i] - TILE_TOP[i]) * t) for i in range(3)))
    canvas.img.paste(gradient, (0, 0), mask)


def draw_cylinder(canvas, small):
    x0, x1, top_y, bottom_y, ry = 64, 192, 74, 182, 22
    d = canvas.draw
    d.rectangle(canvas.box(x0, top_y, x1, bottom_y), fill=CYLINDER_BODY)
    d.ellipse(canvas.box(x0, bottom_y - ry, x1, bottom_y + ry), fill=CYLINDER_BODY)
    if not small:
        d.arc(canvas.box(x0, 112 - ry, x1, 112 + ry), 0, 180, fill=SEPARATOR, width=canvas.width(6))
    d.ellipse(canvas.box(x0, top_y - ry, x1, top_y + ry), fill=CYLINDER_TOP)


def draw_lane(canvas, small):
    y, h = 150, (44 if small else 36)
    x_start, x_tip, head = 30, 230, (40 if small else 34)
    top, bottom, base = y - h / 2, y + h / 2, x_tip - head
    canvas.draw.polygon(
        canvas.points([(x_start, top), (base, top), (base, top - h * 0.35), (x_tip, y),
                       (base, bottom + h * 0.35), (base, bottom), (x_start, bottom)]),
        fill=LANE, outline=LANE_EDGE, width=canvas.width(3))
    if canvas.size >= 40:
        for xs in range(x_start + 14, base - 16, 30):
            canvas.draw.rounded_rectangle(canvas.box(xs, y - 3.5, xs + 18, y + 3.5),
                                          radius=canvas.width(3), fill=LANE_MARK)


def render(size):
    canvas = Canvas(size)
    small = size < 32
    draw_tile(canvas)
    draw_cylinder(canvas, small)
    draw_lane(canvas, small)
    return canvas.scaled_down()


def main():
    images = [render(n) for n in SIZES]
    largest = images[-1]
    largest.save(RES_DIR / "SQLane.ico", sizes=[(n, n) for n in SIZES], append_images=images[:-1])


if __name__ == "__main__":
    main()
