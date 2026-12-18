#!/usr/bin/env python3
"""Pixel art for the player: a vintage Vespa and a cafe racer rider.

Pure Python (no Pillow needed), so it runs on any machine with Python 3:
    python3 tools/scooter_art.py            writes Source/images/scooter-table-48-48.png
    python3 tools/scooter_art.py --preview  also writes build/scooter-preview.png (4x)

Also writes Source/images/boost.png, the 16x16 boost pickup.

The table has 4 frames, 48x48 each:
    0, 1  riding upright   (wheel hubs and scarf alternate between frames)
    2, 3  tucked down low  (used while holding A / boosting)
Wheels touch row 47; the axles sit on row 41 at x=10 (rear) and x=37 (front).
render.c relies on those numbers.

Pixels: '#' black, 'o' white, ':' 50% checker dither, ' ' transparent.
"""
import os
import struct
import sys
import zlib

W = H = 48
REAR = (10, 41)
FRONT = (37, 41)

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


class Canvas:
    def __init__(self):
        self.g = [[" "] * W for _ in range(H)]

    def px(self, x, y, c):
        if 0 <= x < W and 0 <= y < H:
            self.g[y][x] = c

    def get(self, x, y):
        return self.g[y][x] if 0 <= x < W and 0 <= y < H else " "

    def poly(self, pts, c):
        for y in range(H):
            yc = y + 0.5
            xs = []
            for i in range(len(pts)):
                (x1, y1), (x2, y2) = pts[i], pts[(i + 1) % len(pts)]
                if (y1 <= yc < y2) or (y2 <= yc < y1):
                    xs.append(x1 + (yc - y1) * (x2 - x1) / (y2 - y1))
            xs.sort()
            for a, b in zip(xs[::2], xs[1::2]):
                for x in range(W):
                    if a <= x + 0.5 < b:
                        self.px(x, y, c)

    def ellipse(self, cx, cy, rx, ry, c):
        for y in range(H):
            for x in range(W):
                if ((x + 0.5 - cx) / rx) ** 2 + ((y + 0.5 - cy) / ry) ** 2 <= 1.0:
                    self.px(x, y, c)

    def line(self, x0, y0, x1, y1, c, t=1):
        n = int(max(abs(x1 - x0), abs(y1 - y0)) * 2) + 1
        for i in range(n + 1):
            x = round(x0 + (x1 - x0) * i / n)
            y = round(y0 + (y1 - y0) * i / n)
            for dx in range(t):
                for dy in range(t):
                    self.px(x + dx, y + dy, c)

    def rect(self, x0, y0, x1, y1, c):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                self.px(x, y, c)

    def outline(self):
        """Black 1px outline around every non-black shape (NES style)."""
        add = []
        for y in range(H):
            for x in range(W):
                if self.g[y][x] != " ":
                    continue
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    if self.get(x + dx, y + dy) not in " #":
                        add.append((x, y))
                        break
        for x, y in add:
            self.g[y][x] = "#"

    def stamp(self, x0, y0, rows):
        """Hand-placed pixels: '#' black, 'o' white, ':' dither, '.' leave alone."""
        for dy, row in enumerate(rows):
            for dx, ch in enumerate(row):
                if ch in "#o:":
                    self.px(x0 + dx, y0 + dy, ch)

    def layer(self, other):
        for y in range(H):
            for x in range(W):
                if other.g[y][x] != " ":
                    self.g[y][x] = other.g[y][x]


def wheel(c, cx, cy, frame):
    c.ellipse(cx + 0.5, cy + 0.5, 6.5, 6.5, "#")
    c.ellipse(cx + 0.5, cy + 0.5, 4.0, 4.0, "o")
    c.ellipse(cx + 0.5, cy + 0.5, 1.6, 1.6, "#")
    # hub bolts turn between frames
    pts = ((-2, -2), (2, 2)) if frame == 0 else ((2, -2), (-2, 2))
    for dx, dy in pts:
        c.px(cx + dx, cy + dy, "#")


def scooter(frame):
    c = Canvas()
    wheel(c, *REAR, frame)

    body = Canvas()
    # Bulbous rear side cowl, flat underneath
    body.ellipse(12.5, 34, 12.5, 8.5, "o")
    body.rect(0, 39, 30, 47, " ")
    # Long dual seat on top of the cowl
    body.poly([(2, 28), (3, 25), (7, 24), (22, 24), (24, 26), (23, 28)], "o")
    # Floorboard
    body.rect(22, 37, 32, 39, "o")
    # Curved legshield, bowed forward
    body.poly([(30, 39), (31, 31), (33, 23), (35, 18), (38, 18),
               (39, 24), (38, 31), (36, 39)], "o")
    # Headset with the headlight in its nose
    body.poly([(30, 13), (39, 12), (42, 14), (42, 18), (31, 18)], "o")
    # Bulbous front fender over the wheel
    body.poly([(31, 37), (32, 33), (36, 31), (41, 32), (44, 35), (45, 38), (31, 38)], "o")
    body.outline()
    c.layer(body)

    # Seat is black leather with white piping
    c.poly([(3, 28), (4, 25), (7, 25), (22, 25), (23, 27), (22, 28)], "#")
    c.line(6, 26, 21, 26, "o")
    c.px(13, 25, "o")  # seam between rider and pillion halves
    # Chrome trim along the cowl and three louvres
    c.line(2, 32, 22, 32, "#")
    for i in range(3):
        c.line(14 + i * 3, 34, 15 + i * 3, 37, "#")
    c.rect(0, 30, 1, 32, "#")  # tail light
    c.px(0, 31, "o")
    # Chrome exhaust under the cowl
    c.rect(12, 41, 25, 43, "#")
    c.line(13, 42, 24, 42, "o")
    c.px(26, 41, "#")
    # Floorboard runners
    for x in (24, 27, 30):
        c.px(x, 38, "#")
    # Horn grille on the legshield and its centre crease
    c.line(34, 37, 36, 24, "#")
    c.stamp(35, 26, ["##", "#o", "##", "#o", "##"])
    # Headlight
    c.ellipse(41.5, 15.5, 2.6, 2.6, "#")
    c.ellipse(41.5, 15.5, 1.5, 1.5, "o")
    c.px(42, 15, "#")
    # Handlebar and one round mirror on a stalk
    c.line(28, 13, 31, 13, "#")
    c.line(34, 12, 33, 7, "#")
    c.stamp(31, 3, [".##.", "#oo#", "#oo#", ".##."])

    wheel(c, *FRONT, frame)
    # fender lip drawn over the front tyre
    c.line(32, 33, 36, 31, "#")
    c.line(36, 31, 41, 32, "#")
    c.line(41, 32, 44, 35, "#")
    return c


def rider_upright(frame):
    r = Canvas()
    # Jeans: thigh along the seat to the knee, shin down to the floorboard
    r.poly([(13, 25), (16, 21), (27, 21), (29, 25), (16, 26)], ":")
    r.poly([(25, 22), (29, 22), (31, 35), (27, 35)], ":")
    # Black leather jacket, leaning a little forward
    r.poly([(13, 24), (14, 17), (17, 12), (23, 11), (26, 13), (24, 18), (21, 24)], "#")
    # Helmet (open-face jet) and face
    r.ellipse(22, 5.5, 5.0, 5.0, "o")
    r.rect(22, 9, 26, 11, "o")
    r.outline()
    # Sleeve straight out to the grip, with a highlight along the top
    r.line(23, 13, 30, 14, "#", 2)
    r.line(24, 13, 28, 13, "o")

    # Boot planted on the floorboard
    r.rect(26, 34, 32, 36, "#")
    r.px(31, 34, "o")
    # Jacket details: zip highlight and belt; glove on the grip
    r.line(18, 13, 21, 22, "o")
    r.line(14, 23, 21, 23, "o")
    r.rect(29, 13, 31, 15, "#")
    # Helmet: racing stripe, goggles strap and lens, chin
    r.line(19, 1, 21, 9, "#")
    r.rect(18, 5, 27, 6, "#")
    r.rect(25, 5, 26, 5, "o")
    r.px(26, 8, "#")
    r.px(26, 10, "#")
    # Scarf trailing back, flapping between frames
    if frame == 0:
        r.stamp(11, 10, [
            ".######.....",
            "#oooooo####.",
            ".##oooooooo#",
            "...#####oo#.",
            "........##..",
        ])
    else:
        r.stamp(10, 9, [
            "#####........",
            "#ooooo#####..",
            ".#ooooooooo#.",
            "..###oooo###.",
            ".....####....",
        ])
    return r


def rider_tucked(frame):
    r = Canvas()
    # Legs tucked up, knee forward against the legshield
    r.poly([(12, 25), (15, 21), (28, 22), (29, 26), (15, 26)], ":")
    r.poly([(26, 23), (30, 23), (31, 35), (27, 35)], ":")
    # Jacket almost flat along the scooter
    r.poly([(12, 24), (13, 18), (18, 14), (27, 12), (30, 15), (25, 19), (20, 24)], "#")
    # Elbow tucked in, forearm to the grip
    r.line(26, 15, 26, 17, "#", 2)
    r.line(26, 17, 30, 14, "#", 2)
    # Helmet down low behind the headset
    r.ellipse(29.5, 9.5, 4.6, 4.3, "o")
    r.rect(30, 12, 33, 13, "o")
    r.outline()

    r.rect(26, 34, 32, 36, "#")
    r.px(31, 34, "o")
    r.line(16, 16, 26, 13, "o")
    r.line(13, 23, 20, 23, "o")
    r.line(27, 5, 30, 13, "#")
    r.rect(26, 9, 34, 10, "#")
    r.px(33, 9, "o")
    # Scarf streaming straight back at speed
    if frame == 0:
        r.stamp(9, 12, [
            ".##########......",
            "#oooooooooo######",
            ".##########oooo#.",
            "...........####..",
        ])
    else:
        r.stamp(8, 11, [
            "######...........",
            "#ooooo##########.",
            ".#ooooooooooooo#.",
            "..##############.",
        ])
    return r


def frame(pose, wheel_frame):
    c = scooter(wheel_frame)
    c.layer(rider_upright(wheel_frame) if pose == 0 else rider_tucked(wheel_frame))
    return c


def frames():
    """Four frames as lists of strings, in table order."""
    out = []
    for pose in (0, 1):
        for wf in (0, 1):
            out.append(["".join(row) for row in frame(pose, wf).g])
    return out


def pixel(ch, x, y):
    if ch == "#":
        return (0, 0, 0, 255)
    if ch == "o":
        return (255, 255, 255, 255)
    if ch == ":":
        return (0, 0, 0, 255) if (x + y) % 2 == 0 else (255, 255, 255, 255)
    return (0, 0, 0, 0)


def write_png(path, rows, scale=1, bg=None):
    h = len(rows) * scale
    w = len(rows[0]) * scale
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        for x in range(w):
            p = pixel(rows[y // scale][x // scale], x // scale, y // scale)
            if bg is not None and p[3] == 0:
                p = bg
            raw.extend(p)

    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(bytes(raw), 9)))
        f.write(chunk(b"IEND", b""))


def table_rows():
    fr = frames()
    return ["".join(f[y] for f in fr) for y in range(H)]


def boost_rows():
    """16x16 boost pickup: a round badge with a lightning bolt."""
    c = Canvas()
    c.ellipse(8, 8, 7.0, 7.0, "o")
    c.outline()
    c.ellipse(8, 8, 5.2, 5.2, ":")
    c.ellipse(8, 8, 4.2, 4.2, "o")
    c.poly([(9, 2), (4, 9), (8, 9), (6, 14), (12, 6), (8, 6), (10, 2)], "#")
    return ["".join(row[:16]) for row in c.g[:16]]


def main():
    out = os.path.join(ROOT, "Source", "images", "scooter-table-48-48.png")
    write_png(out, table_rows())
    print(f"scooter-table-48-48.png: {W * len(frames())}x{H}")
    write_png(os.path.join(ROOT, "Source", "images", "boost.png"), boost_rows())
    print("boost.png: 16x16")
    if "--preview" in sys.argv:
        os.makedirs(os.path.join(ROOT, "build"), exist_ok=True)
        write_png(os.path.join(ROOT, "build", "scooter-preview.png"), table_rows(),
                  scale=6, bg=(200, 220, 200, 255))


if __name__ == "__main__":
    main()
