#!/usr/bin/env python3
"""Pixel art for the rival riders, in the same style as scooter_art.py.

Pure Python (no Pillow needed). Writes Source/images/rivals-table-48-48.png:
    0, 1  Lambretta-style scooter (long boxy side panels, slim column,
          headlight in the headset) with a mod in a parka and target roundel
    2, 3  1950s Vespa (small round cowl, solo sprung saddle, headlight low on
          the front fender) with a rider in a white jacket and black helmet
    4, 5  two-tone Lambretta (dithered panels, black legshield), black helmet
Frames alternate wheel hubs. Same 48x48 layout as the player sprite: wheels
touch row 47, axles on row 41 at x=10 (rear) and x=37 (front).

    python3 tools/rival_art.py            write the table
    python3 tools/rival_art.py --preview  also write build/rivals-preview.png (6x)
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from scooter_art import Canvas, wheel, write_png, H, REAR, FRONT, ROOT  # noqa: E402


# --------------------------------------------------------------- scooters

def lambretta(frame):
    c = Canvas()
    wheel(c, *REAR, frame)

    body = Canvas()
    # Long, flat side panel with a rounded rear corner
    body.poly([(1, 39), (1, 33), (4, 29), (27, 29), (30, 32), (30, 39)], "o")
    # Flat dual seat
    body.poly([(4, 28), (5, 25), (23, 25), (24, 28)], "o")
    # Floorboard
    body.rect(22, 37, 32, 39, "o")
    # Straight, upright legshield
    body.poly([(30, 39), (31, 28), (33, 19), (36, 18), (37, 24), (36, 39)], "o")
    # Boxy headset with the headlight at the front
    body.poly([(31, 12), (40, 11), (42, 13), (42, 17), (31, 17)], "o")
    # Slim front mudguard hugging the wheel
    body.poly([(32, 37), (34, 34), (40, 33), (44, 36), (44, 38), (32, 38)], "o")
    body.outline()
    c.layer(body)

    # Black seat and a chrome rear rack
    c.poly([(5, 28), (6, 25), (22, 25), (23, 28)], "#")
    c.line(7, 26, 21, 26, "o")
    c.line(0, 25, 5, 25, "#")
    c.line(1, 25, 1, 28, "#")
    # Three chrome strips along the side panel
    for y in (32, 34, 36):
        c.line(5, y, 25, y, "#")
    c.rect(0, 30, 1, 32, "#")  # tail light
    # Exhaust
    c.rect(13, 41, 26, 43, "#")
    c.line(14, 42, 25, 42, "o")
    # Floorboard runners
    for x in (24, 27, 30):
        c.px(x, 38, "#")
    # Horn badge on the legshield
    c.stamp(33, 24, ["##", "#o", "##"])
    # Headlight
    c.ellipse(41.5, 14.5, 2.4, 2.4, "#")
    c.ellipse(41.5, 14.5, 1.3, 1.3, "o")
    # Handlebar and front damper
    c.line(28, 12, 31, 12, "#")
    wheel(c, *FRONT, frame)
    c.line(39, 34, 38, 40, "#")
    c.line(33, 35, 35, 33, "#")
    c.line(35, 33, 40, 33, "#")
    c.line(40, 33, 44, 36, "#")
    return c


def fifties(frame):
    c = Canvas()
    wheel(c, *REAR, frame)

    body = Canvas()
    # Small, very round cowl
    body.ellipse(12.0, 35.0, 10.5, 7.5, "o")
    body.rect(0, 39, 30, 47, " ")
    # Tunnel and floorboard
    body.poly([(18, 31), (24, 33), (24, 39), (18, 39)], "o")
    body.rect(22, 37, 32, 39, "o")
    # Narrow curved legshield
    body.poly([(30, 39), (31, 31), (32, 24), (34, 19), (36, 19), (37, 25), (36, 39)], "o")
    # Big round front fender
    body.poly([(31, 38), (32, 33), (35, 30), (40, 30), (44, 33), (46, 38)], "o")
    body.outline()
    c.layer(body)

    # Sprung solo saddle with springs, and a pillion pad behind
    c.poly([(9, 24), (10, 22), (18, 22), (19, 24), (17, 25), (10, 25)], "#")
    c.line(11, 23, 17, 23, "o")
    c.line(11, 26, 11, 27, "#")
    c.line(16, 26, 16, 27, "#")
    c.rect(2, 26, 7, 27, "#")
    c.px(4, 26, "o")
    # Cowl trim and tail light
    c.line(3, 33, 20, 33, "#")
    c.rect(0, 33, 1, 35, "#")
    # Exhaust
    c.rect(12, 41, 24, 42, "#")
    # Floorboard runners
    for x in (24, 27, 30):
        c.px(x, 38, "#")
    c.line(34, 37, 35, 24, "#")
    # Plain handlebar tube on a slim column (no headset light on these)
    c.line(34, 19, 33, 13, "#")
    c.line(28, 13, 36, 13, "#")
    c.line(28, 14, 30, 14, "#")
    # Headlight low on the front fender
    c.ellipse(43.5, 31.0, 2.6, 2.6, "#")
    c.ellipse(43.5, 31.0, 1.5, 1.5, "o")
    wheel(c, *FRONT, frame)
    c.line(32, 33, 35, 30, "#")
    c.line(35, 30, 40, 30, "#")
    c.line(40, 30, 44, 33, "#")
    return c


# --------------------------------------------------------------- riders

def rider_parka(frame):
    """Mod in a dithered parka with a target roundel, white open-face helmet."""
    r = Canvas()
    r.poly([(13, 25), (16, 21), (27, 21), (29, 25), (16, 26)], "#")  # dark trousers
    r.poly([(25, 22), (29, 22), (31, 35), (27, 35)], "#")
    r.poly([(11, 25), (13, 17), (17, 11), (23, 10), (26, 12), (24, 18), (21, 25)], ":")
    r.ellipse(22, 5.0, 4.8, 4.8, "o")
    r.rect(22, 8, 26, 10, "o")
    r.outline()
    # Target roundel on the back of the parka
    r.ellipse(15.5, 17.5, 3.6, 3.6, "#")
    r.ellipse(15.5, 17.5, 2.6, 2.6, "o")
    r.ellipse(15.5, 17.5, 1.3, 1.3, "#")
    # Fur-trimmed hood bunched at the neck
    r.stamp(16, 9, [".o.o.", "o:o:o"])
    # Sleeve to the grip
    r.line(23, 12, 29, 13, "#", 2)
    r.line(23, 12, 27, 12, ":")
    r.rect(28, 12, 30, 14, "#")
    # Boot
    r.rect(26, 34, 32, 36, "#")
    r.px(31, 34, "o")
    # Goggles and face
    r.rect(18, 4, 26, 5, "#")
    r.px(25, 4, "o")
    r.px(26, 7, "#")
    # Parka tail flapping
    if frame == 0:
        r.stamp(8, 22, ["###.", "#::#", ".###"])
    else:
        r.stamp(8, 23, ["####", ".##."])
    return r


def rider_jacket(frame):
    """Rider in a white jacket, jeans and a black pudding-basin helmet."""
    r = Canvas()
    r.poly([(13, 25), (16, 21), (27, 21), (29, 25), (16, 26)], ":")
    r.poly([(25, 22), (29, 22), (31, 35), (27, 35)], ":")
    r.poly([(13, 24), (14, 17), (17, 12), (23, 11), (26, 13), (24, 18), (21, 24)], "o")
    r.ellipse(22, 5.5, 4.6, 4.3, "#")
    r.rect(22, 8, 26, 11, "o")
    r.outline()
    # Helmet shine and goggle lens
    r.line(19, 3, 21, 2, "o")
    r.rect(24, 6, 26, 7, "#")
    r.px(25, 6, "o")
    r.px(26, 10, "#")
    # Jacket seams and pocket
    r.line(17, 14, 20, 22, "#")
    r.line(15, 20, 17, 20, "#")
    # Sleeve to the grip
    r.line(23, 13, 29, 14, "#", 2)
    r.line(23, 13, 27, 13, "o")
    r.rect(28, 13, 30, 15, "#")
    # Boot
    r.rect(26, 34, 32, 36, "#")
    r.px(31, 34, "o")
    # Collar flapping
    if frame == 0:
        r.stamp(15, 10, ["##.", "#o#"])
    else:
        r.stamp(14, 11, ["###", ".#o"])
    return r


def lambretta_two_tone(frame):
    """Same Lambretta, but with dithered (two-tone) side panels and a black legshield."""
    c = lambretta(frame)
    for y in range(30, 39):
        for x in range(2, 30):
            if c.g[y][x] == "o":
                c.g[y][x] = ":"
    for y in range(19, 39):
        for x in range(31, 37):
            if c.g[y][x] == "o":
                c.g[y][x] = "#"
    return c


def rider_parka_dark(frame):
    """Parka rider with a black helmet, for the two-tone Lambretta."""
    r = rider_parka(frame)
    for y in range(0, 11):
        for x in range(16, 28):
            if r.g[y][x] == "o":
                r.g[y][x] = "#"
    r.rect(23, 7, 26, 9, "o")  # face
    r.px(26, 7, "#")
    r.line(19, 2, 21, 1, "o")   # helmet shine
    return r


def frames():
    out = []
    for bike, rider in ((lambretta, rider_parka), (fifties, rider_jacket),
                        (lambretta_two_tone, rider_parka_dark)):
        for wf in (0, 1):
            c = bike(wf)
            c.layer(rider(wf))
            out.append(["".join(row) for row in c.g])
    return out


def table_rows():
    fr = frames()
    return ["".join(f[y] for f in fr) for y in range(H)]


def main():
    out = os.path.join(ROOT, "Source", "images", "rivals-table-48-48.png")
    write_png(out, table_rows())
    print("rivals-table-48-48.png: %dx%d" % (48 * len(frames()), H))
    if "--preview" in sys.argv:
        os.makedirs(os.path.join(ROOT, "build"), exist_ok=True)
        write_png(os.path.join(ROOT, "build", "rivals-preview.png"), table_rows(),
                  scale=6, bg=(200, 220, 200, 255))


if __name__ == "__main__":
    main()
