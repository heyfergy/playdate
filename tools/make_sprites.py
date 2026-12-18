#!/usr/bin/env python3
"""Generate the game's 1-bit pixel-art sprites into Source/images/.

Every sprite is built from aliased shapes plus a few hand-placed pixels, using
only black, white and transparent, so it maps 1:1 onto the Playdate screen.
Run from the repo root:  python3 tools/make_sprites.py
Add --preview to also write a 4x contact sheet to build/sprite-preview.png.
"""
import os
import random
import sys

from PIL import Image, ImageDraw

BLACK = (0, 0, 0, 255)
WHITE = (255, 255, 255, 255)
CLEAR = (0, 0, 0, 0)
MARK = (255, 0, 0, 255)  # temporary colour, replaced by a dither pattern

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "Source", "images")


def canvas(w, h):
    img = Image.new("RGBA", (w, h), CLEAR)
    return img, ImageDraw.Draw(img)


def dither(img, pattern="checker"):
    """Replace MARK pixels with a 1-bit dither pattern."""
    px = img.load()
    w, h = img.size
    for y in range(h):
        for x in range(w):
            if px[x, y] != MARK:
                continue
            if pattern == "checker":
                on = (x + y) % 2 == 0
            elif pattern == "light":
                on = (x % 4 == 0 and y % 2 == 0) or (x % 4 == 2 and y % 2 == 1)
            elif pattern == "dark":
                on = not ((x % 2 == 0) and (y % 2 == 0))
            elif pattern == "hlines":
                on = y % 2 == 0
            else:
                on = True
            px[x, y] = BLACK if on else WHITE


def plot(img, points, color=BLACK):
    px = img.load()
    for x, y in points:
        if 0 <= x < img.width and 0 <= y < img.height:
            px[x, y] = color


def stamp(img, x0, y0, rows):
    """Hand-drawn detail: '#' black, 'o' white, anything else untouched."""
    px = img.load()
    for dy, row in enumerate(rows):
        for dx, ch in enumerate(row):
            if ch == "#":
                px[x0 + dx, y0 + dy] = BLACK
            elif ch == "o":
                px[x0 + dx, y0 + dy] = WHITE


# --------------------------------------------------------------- scooter

def scooter_table():
    """The Vespa and rider live in scooter_art.py, which also runs without Pillow."""
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import scooter_art

    rows = scooter_art.table_rows()
    img = Image.new("RGBA", (len(rows[0]), len(rows)), CLEAR)
    px = img.load()
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            px[x, y] = scooter_art.pixel(ch, x, y)
    return img


def boost():
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import scooter_art

    rows = scooter_art.boost_rows()
    img = Image.new("RGBA", (16, 16), CLEAR)
    px = img.load()
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            px[x, y] = scooter_art.pixel(ch, x, y)
    return img


# --------------------------------------------------------------- track objects

def ramp():
    w, h = 64, 24
    img, d = canvas(w, h)
    # supports under the deck
    for x in range(12, w, 12):
        top = h - 1 - int(x * (h - 1) / (w - 1))
        d.line((x, top, x, h - 1), fill=BLACK, width=2)
    d.line((8, h - 1, w - 1, h - 1), fill=BLACK)
    # deck: thick slanted plank with grain
    d.polygon([(0, h - 1), (w - 1, 0), (w - 1, 4), (4, h - 1)], fill=WHITE, outline=BLACK)
    for i in range(6, w - 4, 7):
        y = h - 1 - int(i * (h - 1) / (w - 1))
        d.line((i, y + 1, i + 2, y + 3), fill=BLACK)
    # side bracing dither
    tri = Image.new("RGBA", (w, h), CLEAR)
    td = ImageDraw.Draw(tri)
    td.polygon([(10, h - 2), (w - 2, 6), (w - 2, h - 2)], fill=MARK)
    dither(tri, "light")
    px = img.load()
    tpx = tri.load()
    for y in range(h):
        for x in range(w):
            if tpx[x, y] == BLACK and px[x, y][3] == 0:
                px[x, y] = BLACK
    # hazard stripes on the lip
    d.rectangle((w - 3, 0, w - 1, h - 1), fill=BLACK)
    for y in range(1, h, 4):
        d.line((w - 2, y, w - 2, y + 1), fill=WHITE)
    return img


def pothole():
    img, d = canvas(24, 10)
    d.ellipse((1, 1, 22, 9), fill=BLACK)
    d.ellipse((4, 2, 19, 7), fill=MARK)
    dither(img, "dark")
    # broken asphalt chunks around the rim
    plot(img, [(0, 4), (0, 5), (23, 5), (6, 0), (7, 0), (15, 0), (11, 9), (12, 9), (19, 9)])
    plot(img, [(5, 2), (16, 6), (9, 4)], WHITE)
    return img


# --------------------------------------------------------------- scenery

def brick(img, x0, y0, x1, y1):
    px = img.load()
    for y in range(y0, y1):
        for x in range(x0, x1):
            row = (y - y0) // 4
            if (y - y0) % 4 == 3:
                px[x, y] = BLACK
            elif (x + (4 if row % 2 else 0)) % 8 == 0:
                px[x, y] = BLACK
            else:
                px[x, y] = WHITE


def window(d, x, y, w, h, lit=False):
    d.rectangle((x - 1, y + h, x + w, y + h + 1), fill=BLACK)  # sill
    d.rectangle((x, y, x + w - 1, y + h - 1), fill=WHITE if lit else BLACK, outline=BLACK)
    if not lit:
        d.line((x + w // 2, y, x + w // 2, y + h - 1), fill=WHITE)
        d.line((x, y + h // 2, x + w - 1, y + h // 2), fill=WHITE)
        d.point((x + 1, y + 1), fill=WHITE)


def building_shop():
    w, h = 56, 72
    img, d = canvas(w, h)
    brick(img, 0, 6, w, h)
    d.rectangle((0, 0, w - 1, h - 1), outline=BLACK)
    # cornice
    d.rectangle((0, 0, w - 1, 5), fill=WHITE, outline=BLACK)
    for x in range(2, w - 2, 4):
        d.point((x, 3), fill=BLACK)
    # upper windows
    for x in (6, 22, 38):
        window(d, x, 12, 11, 14)
        window(d, x, 32, 11, 12, lit=(x == 22))
    # striped awning
    d.polygon([(2, 50), (w - 3, 50), (w - 1, 56), (0, 56)], fill=WHITE, outline=BLACK)
    for x in range(2, w, 6):
        d.polygon([(x, 50), (x + 3, 50), (x + 4, 56), (x + 1, 56)], fill=BLACK)
    for x in range(1, w, 6):
        d.pieslice((x, 54, x + 5, 59), 0, 180, fill=BLACK)
    # shop window and door
    d.rectangle((3, 59, 36, h - 2), fill=WHITE, outline=BLACK)
    d.line((4, 60, 10, 66), fill=BLACK)
    d.line((6, 60, 12, 66), fill=BLACK)
    d.rectangle((40, 58, 51, h - 1), fill=BLACK)
    d.rectangle((42, 60, 49, 65), fill=WHITE)
    d.point((48, 67), fill=WHITE)
    return img


def building_flats():
    w, h = 52, 98
    img, d = canvas(w, h)
    d.rectangle((0, 4, w - 1, h - 1), fill=WHITE, outline=BLACK)
    # roof parapet and water tank
    d.rectangle((0, 2, w - 1, 6), fill=BLACK)
    d.rectangle((36, 0, 46, 2), fill=BLACK)
    # vertical pilasters
    for x in (1, w - 3):
        d.rectangle((x, 7, x + 1, h - 1), fill=MARK)
    # grid of windows with a balcony row
    for row in range(5):
        y = 11 + row * 15
        for col in range(3):
            window(d, 6 + col * 15, y, 10, 10, lit=((row * 3 + col) % 4 == 1))
        if row == 2:
            d.line((3, y + 12, w - 4, y + 12), fill=BLACK)
            for x in range(4, w - 4, 3):
                d.line((x, y + 9, x, y + 12), fill=BLACK)
    # entrance
    d.rectangle((18, h - 16, 33, h - 1), fill=BLACK)
    d.pieslice((18, h - 22, 33, h - 10), 180, 360, fill=BLACK)
    d.rectangle((20, h - 14, 31, h - 1), fill=MARK)
    d.line((25, h - 14, 25, h - 1), fill=BLACK)
    dither(img, "checker")
    return img


def building_cafe():
    w, h = 60, 58
    img, d = canvas(w, h)
    d.rectangle((0, 8, w - 1, h - 1), fill=MARK, outline=BLACK)
    dither(img, "light")
    # pitched roof with tiles
    d.polygon([(0, 9), (8, 0), (w - 9, 0), (w - 1, 9)], fill=BLACK)
    for x in range(10, w - 10, 4):
        d.line((x, 2, x - 2, 7), fill=WHITE)
    # arched windows
    for x in (6, 24, 42):
        d.rectangle((x, 18, x + 11, 30), fill=BLACK)
        d.pieslice((x, 13, x + 11, 24), 180, 360, fill=BLACK)
        d.line((x + 5, 15, x + 5, 30), fill=WHITE)
        d.rectangle((x - 1, 31, x + 12, 32), fill=BLACK)
    # sign board "CAFE"
    d.rectangle((10, 36, w - 11, 44), fill=BLACK)
    stamp(img, 23, 38, [
        "ooo..o..ooo.ooo",
        "o...o.o.o...o..",
        "o...ooo.oo..oo.",
        "o...o.o.o...o..",
        "ooo.o.o.o...ooo",
    ])
    # door and tables
    d.rectangle((25, 46, 34, h - 1), fill=WHITE, outline=BLACK)
    d.point((32, 52), fill=BLACK)
    for x in (6, 46):
        d.line((x, 52, x + 7, 52), fill=BLACK, width=2)
        d.line((x + 3, 52, x + 3, h - 1), fill=BLACK)
    return img


def lamp_post():
    img, d = canvas(14, 52)
    d.rectangle((6, 6, 7, 49), fill=BLACK)
    d.rectangle((4, 48, 9, 51), fill=BLACK)
    d.line((7, 6, 11, 3), fill=BLACK)
    d.polygon([(8, 2), (13, 2), (12, 6), (9, 6)], fill=BLACK)
    d.line((10, 5, 11, 5), fill=WHITE)
    d.rectangle((5, 20, 8, 22), fill=BLACK)
    return img


def cloud():
    img, d = canvas(40, 16)
    for box in [(2, 6, 16, 15), (10, 1, 26, 15), (20, 4, 34, 15), (28, 8, 39, 15)]:
        d.ellipse(box, fill=BLACK)
    for box in [(3, 7, 15, 14), (11, 2, 25, 14), (21, 5, 33, 14), (29, 9, 38, 14)]:
        d.ellipse(box, fill=WHITE)
    d.rectangle((4, 12, 37, 14), fill=WHITE)
    d.line((4, 15, 37, 15), fill=BLACK)
    return img


def road_tile():
    """40px wide strip from the sidewalk (screen y 122) down to the verge (y 230)."""
    w, h = 40, 108
    top = 122
    img, d = canvas(w, h)
    rnd = random.Random(7)
    # sidewalk slabs
    d.rectangle((0, 0, w - 1, 10), fill=WHITE)
    d.line((0, 0, w - 1, 0), fill=BLACK)
    for x in (0, 20):
        d.line((x + 6, 1, x, 9), fill=BLACK)
    plot(img, [(rnd.randrange(w), rnd.randrange(2, 9)) for _ in range(4)])
    # curb stone
    d.rectangle((0, 9, w - 1, 11), fill=BLACK)
    d.line((0, 10, w - 1, 10), fill=WHITE)
    for x in (9, 29):
        d.point((x, 10), fill=BLACK)
    # asphalt with speckles
    road_top, road_bottom = 133 - top, 221 - top
    d.rectangle((0, 12, w - 1, road_bottom), fill=WHITE)
    d.line((0, 12, w - 1, 12), fill=BLACK)
    for _ in range(60):
        plot(img, [(rnd.randrange(w), rnd.randrange(road_top + 1, road_bottom - 1))])
    # gutter shadow
    for x in range(0, w, 2):
        plot(img, [(x, 13), (x + 1, 14)])
    # lane dashes (lane spacing 22, dividers 11px below each lane's wheel line)
    for lane in range(3):
        y = 144 + lane * 22 + 11 - top
        d.rectangle((0, y, 19, y + 1), fill=BLACK)
    # bottom curb and grass verge
    d.rectangle((0, road_bottom, w - 1, road_bottom + 3), fill=BLACK)
    d.line((0, road_bottom + 1, w - 1, road_bottom + 1), fill=WHITE)
    d.rectangle((0, road_bottom + 4, w - 1, h - 1), fill=WHITE)
    for x in (3, 14, 27, 35):
        plot(img, [(x, road_bottom + 6), (x - 1, road_bottom + 5), (x + 1, road_bottom + 5)])
    return img


CAR_W = 58  # keep in sync with CAR_W in src/game.h


def car_frame(frame):
    """A tiny round 1950s/60s Italian city car: the bad drivers. Faces right, wheels on row 35."""
    w, h = CAR_W, 36
    img, d = canvas(w, h)
    # rounded body: one big curve, flat underneath
    body = Image.new("RGBA", (w, h), CLEAR)
    bd = ImageDraw.Draw(body)
    bd.ellipse((0, 9, w - 1, 52), fill=BLACK)
    bd.ellipse((1, 10, w - 2, 51), fill=WHITE)
    # bubble cabin on top
    bd.ellipse((11, 0, 45, 30), fill=BLACK)
    bd.ellipse((12, 1, 44, 29), fill=WHITE)
    bd.rectangle((0, 32, w - 1, h - 1), fill=CLEAR)
    img.alpha_composite(body)
    d.line((1, 31, w - 2, 31), fill=BLACK)
    # roll-back canvas sunroof
    d.rectangle((19, 1, 36, 3), fill=MARK)
    dither(img, "checker")
    # windows: front quarter, door window, rear window
    win = Image.new("RGBA", (w, h), CLEAR)
    wd = ImageDraw.Draw(win)
    wd.ellipse((14, 4, 42, 30), fill=BLACK)
    wd.rectangle((0, 15, w - 1, h - 1), fill=CLEAR)
    img.alpha_composite(win)
    d.line((22, 5, 22, 14), fill=WHITE)   # B pillar
    d.line((34, 4, 35, 14), fill=WHITE)   # A pillar
    d.line((25, 12, 28, 7), fill=WHITE)   # glint
    # driver in a flat cap, chatting instead of watching the road
    d.ellipse((27, 7, 32, 13), fill=WHITE)
    d.rectangle((26, 6, 32, 7), fill=WHITE)
    d.point([(31, 9), (30, 11)], fill=BLACK)
    # beltline chrome strip, door seam with a front-hinged edge, handle
    d.line((5, 16, w - 6, 16), fill=BLACK)
    d.line((22, 15, 22, 28), fill=BLACK)
    d.line((34, 15, 35, 27), fill=BLACK)
    d.line((24, 18, 26, 18), fill=BLACK)
    # round headlight on the nose with a chrome eyebrow, tail light at the back
    d.ellipse((w - 7, 17, w - 2, 22), fill=WHITE, outline=BLACK)
    d.point((w - 4, 19), fill=BLACK)
    d.rectangle((1, 18, 2, 21), fill=BLACK)
    # engine-cover louvres on the rear
    for y in (20, 22, 24):
        d.line((3, y, 7, y), fill=BLACK)
    # slim chrome bumpers
    d.line((0, 27, 3, 27), fill=BLACK)
    d.line((w - 4, 27, w - 1, 27), fill=BLACK)
    # little wheels under round arches, with hubcaps
    for cx in (12, w - 13):
        d.pieslice((cx - 8, 22, cx + 8, 38), 180, 360, fill=BLACK)
        d.ellipse((cx - 5, 25, cx + 5, 35), fill=BLACK)
        d.ellipse((cx - 3, 27, cx + 3, 33), fill=WHITE)
        d.point((cx, 30), fill=BLACK)
        if frame == 0:
            d.point([(cx - 2, 30), (cx + 2, 30)], fill=BLACK)
        else:
            d.point([(cx, 28), (cx, 32)], fill=BLACK)
    d.point([(0, 31), (0, 30)], fill=BLACK)  # exhaust puff
    return img


def car_table():
    frames = [car_frame(0), car_frame(1)]
    sheet = Image.new("RGBA", (CAR_W * len(frames), 36), CLEAR)
    for i, f in enumerate(frames):
        sheet.paste(f, (i * CAR_W, 0))
    return sheet


def rivals_table():
    """Rival scooters live in rival_art.py (pure Python, like scooter_art.py)."""
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import rival_art
    import scooter_art
    rows = rival_art.table_rows()
    img = Image.new("RGBA", (len(rows[0]), len(rows)), CLEAR)
    px = img.load()
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            px[x, y] = scooter_art.pixel(ch, x, y)
    return img


SPRITES = {
    "car-table-58-36.png": car_table,
    "rivals-table-48-48.png": rivals_table,
    "scooter-table-48-48.png": scooter_table,
    "boost.png": boost,
    "ramp.png": ramp,
    "pothole.png": pothole,
    "building-shop.png": building_shop,
    "building-flats.png": building_flats,
    "building-cafe.png": building_cafe,
    "lamp.png": lamp_post,
    "cloud.png": cloud,
    "road.png": road_tile,
}


def main():
    os.makedirs(OUT, exist_ok=True)
    made = {}
    for name, fn in SPRITES.items():
        img = fn()
        img.save(os.path.join(OUT, name))
        made[name] = img
        print(f"{name}: {img.width}x{img.height}")

    if "--preview" in sys.argv:
        scale, pad = 4, 8
        width = sum(i.width for i in made.values()) + pad * (len(made) + 1)
        height = max(i.height for i in made.values()) + pad * 2
        sheet = Image.new("RGBA", (width, height), (200, 220, 200, 255))
        x = pad
        for img in made.values():
            sheet.alpha_composite(img, (x, pad))
            x += img.width + pad
        sheet = sheet.resize((width * scale, height * scale), Image.NEAREST)
        os.makedirs(os.path.join(ROOT, "build"), exist_ok=True)
        sheet.save(os.path.join(ROOT, "build", "sprite-preview.png"))


if __name__ == "__main__":
    main()
