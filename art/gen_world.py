#!/usr/bin/env python3
"""Lone Star Legend art: font tiles, overworld tiles + map (40x30),
sprites (player/NPC/enemies/boss/items), Mode 3 title bitmap.
Outputs gfx.h and map.h. All art is original."""
from PIL import Image, ImageDraw, ImageFont
import os, random

OUT = os.path.dirname(os.path.abspath(__file__))
FONT = os.path.join(OUT, 'PressStart2P.ttf')
random.seed(20261225)

def rgb555(c):
    r, g, b = c
    return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)

def pack_tiles(im):
    """P-mode image -> u32 words, 8x8 tiles row-major."""
    w, h = im.size
    px = im.load()
    data = bytearray()
    for by in range(0, h, 8):
        for bx in range(0, w, 8):
            for y in range(8):
                for x in range(0, 8, 2):
                    data.append((px[bx + x, by + y] & 0xF) | ((px[bx + x + 1, by + y] & 0xF) << 4))
    words = []
    for i in range(0, len(data), 4):
        w32 = 0
        for j in range(4):
            w32 |= data[i + j] << (8 * j)
        words.append(w32)
    return words

def emit(name, words, typ='unsigned int'):
    lines = [f"static const {typ} {name}[{len(words)}] = {{"]
    for i in range(0, len(words), 8):
        lines.append("    " + ', '.join(f"0x{w:08X}" for w in words[i:i + 8]) + ",")
    lines.append("};")
    return '\n'.join(lines)

def emit_u16(name, vals):
    lines = [f"static const unsigned short {name}[{len(vals)}] = {{"]
    for i in range(0, len(vals), 10):
        lines.append("    " + ', '.join(f"0x{v:04X}" for v in vals[i:i + 10]) + ",")
    lines.append("};")
    return '\n'.join(lines)

def emit_pal(name, colors):
    vals = [rgb555(c) for c in colors] + [0] * (16 - len(colors))
    return f"static const unsigned short {name}[16] = {{ " + ', '.join(f"0x{v:04X}" for v in vals[:16]) + " };"

# ------------------------------------------------------------------ font
TEXTPAL = [(0, 0, 0), (250, 250, 250), (28, 28, 44), (52, 199, 123), (250, 220, 90),
           (230, 90, 80), (110, 170, 250), (150, 150, 160)]

def gen_font():
    f = ImageFont.truetype(FONT, 8)
    tiles = Image.new('P', (8 * 16, 8 * 8), 0)
    d = ImageDraw.Draw(tiles)
    for i, ch in enumerate(chr(c) for c in range(32, 96)):
        d.text(((i % 16) * 8, (i // 16) * 8), ch, font=f, fill=1)
    obj_tiles = tiles.copy()
    px = tiles.load()
    for yy in range(tiles.size[1]):
        for xx in range(tiles.size[0]):
            if px[xx, yy] == 0:
                px[xx, yy] = 2
    box = Image.new('P', (8 * 16, 8), 0)
    bd = ImageDraw.Draw(box)
    def bt(idx, fn, base=2):
        sub = Image.new('P', (8, 8), base)
        sd = ImageDraw.Draw(sub)
        fn(sd)
        box.paste(sub, (idx * 8, 0))
    bt(0, lambda sd: None)
    bt(1, lambda sd: sd.rectangle((0, 0, 7, 0), fill=1))
    bt(2, lambda sd: sd.rectangle((0, 7, 7, 7), fill=1))
    bt(3, lambda sd: sd.rectangle((0, 0, 0, 7), fill=1))
    bt(4, lambda sd: sd.rectangle((7, 0, 7, 7), fill=1))
    bt(5, lambda sd: (sd.rectangle((0, 0, 7, 0), fill=1), sd.rectangle((0, 0, 0, 7), fill=1)))
    bt(6, lambda sd: (sd.rectangle((0, 0, 7, 0), fill=1), sd.rectangle((7, 0, 7, 7), fill=1)))
    bt(7, lambda sd: (sd.rectangle((0, 7, 7, 7), fill=1), sd.rectangle((0, 0, 0, 7), fill=1)))
    bt(8, lambda sd: (sd.rectangle((0, 7, 7, 7), fill=1), sd.rectangle((7, 0, 7, 7), fill=1)))
    bt(9, lambda sd: sd.rectangle((0, 0, 7, 7), fill=1))
    bt(10, lambda sd: sd.rectangle((0, 0, 7, 7), fill=3))
    bt(11, lambda sd: None, base=0)
    full = Image.new('P', (8 * 16, 8 * 9), 0)
    full.paste(tiles, (0, 0))
    full.paste(box, (0, 64))
    return full, obj_tiles

# ------------------------------------------------------------------ overworld tiles
BGPAL = [(24, 60, 28), (96, 176, 80), (64, 140, 60), (140, 210, 110), (216, 188, 130),
         (150, 110, 70), (188, 74, 58), (244, 230, 196), (120, 80, 48), (64, 120, 220),
         (120, 180, 250), (40, 110, 50), (80, 170, 70), (250, 150, 190), (250, 220, 90),
         (170, 170, 175)]

def tile8(fn):
    im = Image.new('P', (8, 8), 0)
    d = ImageDraw.Draw(im)
    fn(d, im.load())
    return im

def speckle(d, base, dots, n=6):
    d.rectangle((0, 0, 7, 7), fill=base)
    for _ in range(n):
        d.point((random.randint(0, 7), random.randint(0, 7)), fill=random.choice(dots))

def gen_ow_tiles():
    T = []
    T.append(tile8(lambda d, p: speckle(d, 1, [2, 3], 4)))                    # 0 grass
    T.append(tile8(lambda d, p: (speckle(d, 1, [2], 3),
                                 d.point((2, 2), fill=13), d.point((5, 5), fill=14),
                                 d.point((6, 1), fill=13))))                  # 1 flower grass
    def tall(d, p, off):
        d.rectangle((0, 0, 7, 7), fill=1)
        for x in range(8):
            h = 4 + ((x + off) % 3)
            d.line((x, 8, x, 8 - h), fill=11 if x % 2 else 2)
            d.point((x, 8 - h), fill=3)
    T.append(tile8(lambda d, p: tall(d, p, 0)))                                # 2 tallgrass A
    T.append(tile8(lambda d, p: tall(d, p, 1)))                                # 3 tallgrass B
    T.append(tile8(lambda d, p: speckle(d, 4, [5, 7], 5)))                    # 4 path
    T.append(tile8(lambda d, p: speckle(d, 5, [8, 4], 5)))                    # 5 dirt
    def canopy(d, p, seed):
        d.rectangle((0, 0, 7, 7), fill=11)
        for _ in range(10):
            d.point((random.randint(0, 7), random.randint(0, 7)), fill=12)
        for _ in range(3):
            d.point((random.randint(0, 7), random.randint(0, 7)), fill=2)
    T.append(tile8(lambda d, p: canopy(d, p, 1)))                             # 6 tree TL
    T.append(tile8(lambda d, p: canopy(d, p, 2)))                             # 7 tree TR
    def trunk(d, p, left):
        d.rectangle((0, 0, 7, 7), fill=11)
        for _ in range(6):
            d.point((random.randint(0, 7), random.randint(0, 3)), fill=12)
        d.rectangle((0, 4, 7, 7), fill=1)
        if left:
            d.rectangle((3, 3, 5, 7), fill=8)
        else:
            d.rectangle((2, 3, 4, 7), fill=8)
    T.append(tile8(lambda d, p: trunk(d, p, True)))                           # 8 tree BL
    T.append(tile8(lambda d, p: trunk(d, p, False)))                          # 9 tree BR
    def roof(d, p, kind):
        d.rectangle((0, 0, 7, 7), fill=6)
        for y in (2, 5):
            d.line((0, y, 7, y), fill=5)
        if kind == 'L':
            d.line((0, 0, 0, 7), fill=5)
        if kind == 'R':
            d.line((7, 0, 7, 7), fill=5)
    T.append(tile8(lambda d, p: roof(d, p, 'L')))                             # 10 roof L
    T.append(tile8(lambda d, p: roof(d, p, 'M')))                             # 11 roof M
    T.append(tile8(lambda d, p: roof(d, p, 'R')))                             # 12 roof R
    def wall(d, p, kind):
        d.rectangle((0, 0, 7, 7), fill=7)
        d.line((0, 7, 7, 7), fill=8)
        if kind == 'L':
            d.line((0, 0, 0, 7), fill=8)
        if kind == 'R':
            d.line((7, 0, 7, 7), fill=8)
    T.append(tile8(lambda d, p: wall(d, p, 'L')))                             # 13 wall L
    T.append(tile8(lambda d, p: wall(d, p, 'M')))                             # 14 wall M
    T.append(tile8(lambda d, p: wall(d, p, 'R')))                             # 15 wall R
    def door(d, p):
        d.rectangle((0, 0, 7, 7), fill=8)
        d.rectangle((1, 1, 6, 7), fill=5)
        d.point((5, 4), fill=14)
    T.append(tile8(door))                                                     # 16 door
    def window(d, p):
        d.rectangle((0, 0, 7, 7), fill=7)
        d.rectangle((1, 1, 6, 5), fill=9)
        d.rectangle((3, 1, 3, 5), fill=8)
        d.line((0, 7, 7, 7), fill=8)
        d.point((2, 2), fill=10)
    T.append(tile8(window))                                                   # 17 window
    def fenceh(d, p):
        d.rectangle((0, 0, 7, 7), fill=4)
        d.rectangle((0, 2, 7, 3), fill=8)
        d.rectangle((0, 5, 7, 6), fill=8)
        d.rectangle((3, 1, 4, 7), fill=5)
    T.append(tile8(fenceh))                                                   # 18 fence H
    def fencev(d, p):
        d.rectangle((0, 0, 7, 7), fill=4)
        d.rectangle((2, 0, 3, 7), fill=8)
        d.rectangle((5, 0, 6, 7), fill=8)
        d.rectangle((1, 3, 7, 4), fill=5)
    T.append(tile8(fencev))                                                   # 19 fence V
    def water(d, p, spark):
        d.rectangle((0, 0, 7, 7), fill=9)
        d.line((1, 2, 4, 2), fill=10)
        d.line((3, 5, 6, 5), fill=10)
        if spark:
            d.point((6, 1), fill=7); d.point((1, 6), fill=7)
    T.append(tile8(lambda d, p: water(d, p, False)))                          # 20 water
    T.append(tile8(lambda d, p: water(d, p, True)))                           # 21 water spark
    def sign(d, p):
        d.rectangle((0, 0, 7, 7), fill=1)
        d.rectangle((3, 3, 4, 7), fill=8)
        d.rectangle((1, 0, 6, 3), fill=8)
        d.rectangle((2, 1, 5, 2), fill=7)
    T.append(tile8(sign))                                                     # 22 sign
    T.append(tile8(lambda d, p: speckle(d, 4, [7, 5], 4)))                    # 23 sand
    def scrub(d, p):
        speckle(d, 4, [7, 5], 3)
        for x in (1, 4, 6):
            d.line((x, 7, x, 4), fill=11)
            d.point((x, 3), fill=2)
    T.append(tile8(scrub))                                                    # 24 scrub
    def cactus(d, p):
        speckle(d, 4, [7], 2)
        d.rectangle((3, 1, 4, 7), fill=12)
        d.rectangle((1, 3, 2, 5), fill=12); d.rectangle((1, 3, 3, 3), fill=12)
        d.rectangle((5, 2, 6, 4), fill=12); d.rectangle((4, 2, 6, 2), fill=12)
        d.line((3, 1, 3, 7), fill=11)
    T.append(tile8(cactus))                                                   # 25 cactus
    def rock(d, p):
        speckle(d, 4, [7], 2)
        d.polygon([(1, 7), (2, 3), (5, 2), (7, 4), (6, 7)], fill=15)
        d.line((2, 3, 5, 2), fill=7)
        d.point((3, 5), fill=8)
    T.append(tile8(rock))                                                     # 26 rock
    sheet = Image.new('P', (8 * len(T), 8), 0)
    for i, t in enumerate(T):
        sheet.paste(t, (i * 8, 0))
    return sheet

# ------------------------------------------------------------------ map
MAPW, MAPH = 40, 30
SOLID = {6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 25, 26}
HOUSE = [[10, 11, 11, 11, 12],
         [10, 11, 11, 11, 12],
         [13, 17, 14, 17, 15],
         [13, 14, 16, 14, 15]]

def gen_map():
    m = [[0] * MAPW for _ in range(MAPH)]
    # wild flats: sand east of x=16, with dirt blobs and scrub
    for y in range(MAPH):
        for x in range(17, MAPW):
            m[y][x] = 23
    for _ in range(46):
        x, y = random.randint(17, MAPW - 1), random.randint(0, MAPH - 1)
        m[y][x] = 24
    for _ in range(10):
        cx, cy = random.randint(18, MAPW - 3), random.randint(1, MAPH - 3)
        for dy in range(2):
            for dx in range(2):
                if m[cy + dy][cx + dx] == 23:
                    m[cy + dy][cx + dx] = 5
    # flower speckles in town
    for _ in range(36):
        x, y = random.randint(1, 15), random.randint(1, MAPH - 2)
        if m[y][x] == 0:
            m[y][x] = 1
    # main street: horizontal path y=14..15 across the whole map
    for x in range(MAPW):
        m[14][x] = 4; m[15][x] = 4
    # town street: vertical x=8..9
    for y in range(MAPH):
        if m[y][8] in (0, 1):
            m[y][8] = 4
        if m[y][9] in (0, 1):
            m[y][9] = 4
    # houses: sheriff office (2,2), house B (11,2), house C (3,9)
    def house(hx, hy):
        for dy, row in enumerate(HOUSE):
            for dx, t in enumerate(row):
                m[hy + dy][hx + dx] = t
    house(2, 2); house(11, 2); house(3, 9)
    for hx, hy in ((4, 6), (13, 6), (5, 13)):
        m[hy][hx] = 5
    # pond SW of town
    for y in range(24, 28):
        for x in range(11, 15):
            m[y][x] = 20 if (x * y) % 3 else 21
    # town corral fence (west, decorative)
    for x in range(2, 8):
        m[19][x] = 18; m[23][x] = 18
    for y in range(20, 23):
        m[y][2] = 19; m[y][7] = 19
    m[23][4] = 0  # corral gate gap (2 wide: the player's feet box is 10px)
    m[23][5] = 0
    # boss corral in the NE wild: fence ring x 32..38, y 2..8, gap at (35,8)
    for x in range(32, 39):
        m[2][x] = 18
        if x not in (35, 36):
            m[8][x] = 18
    for y in range(3, 8):
        m[y][32] = 19; m[y][38] = 19
    m[5][35] = 23  # boss ground marker stays sand
    # signs: town centre (7,13), gate to the wild (15,13)
    m[13][7] = 22
    m[13][15] = 22
    # cacti scattered in the wild (keep clear of path, corral, shard/enemy spots)
    keep_clear = {(22, 5), (20, 25), (33, 21), (35, 5),
                  (24, 10), (30, 17), (26, 27), (28, 7), (24, 21)}
    placed = 0
    while placed < 26:
        x, y = random.randint(18, MAPW - 2), random.randint(1, MAPH - 2)
        if m[y][x] in (23, 24) and (x, y) not in keep_clear:
            m[y][x] = 25
            placed += 1
    # keep the boss corral interior clear: he needs room to charge
    for yy in range(3, 8):
        for xx in range(33, 38):
            if m[yy][xx] == 25:
                m[yy][xx] = 23
    # rocks: a few in the wild + two by the corral mouth
    for x, y in ((31, 9), (39, 9), (19, 3), (37, 27), (28, 13), (18, 28)):
        if m[y][x] in (23, 24):
            m[y][x] = 26
    # border: trees on the town side, cactus/rock on the wild side
    def tree(tx, ty):
        m[ty][tx] = 6; m[ty][tx + 1] = 7; m[ty + 1][tx] = 8; m[ty + 1][tx + 1] = 9
    for x in range(0, 16, 2):
        tree(x, 0); tree(x, MAPH - 2)
    for y in range(2, MAPH - 3, 2):
        tree(0, y)
    for x in range(17, MAPW):
        m[0][x] = 25 if x % 3 else 26
        m[MAPH - 1][x] = 26 if x % 3 else 25
    for y in range(MAPH):
        m[y][MAPW - 1] = 25 if y % 2 else 26
    # street must reach the east edge visually: restore path over border rocks
    m[14][MAPW - 1] = 4; m[15][MAPW - 1] = 4
    return m

# ------------------------------------------------------------------ sprites
PLAYERPAL = [(0, 0, 0), (38, 30, 44), (244, 196, 150), (140, 90, 50), (200, 60, 60),
             (40, 180, 130), (50, 60, 110), (100, 66, 36), (255, 255, 255),
             (20, 20, 30), (90, 60, 30), (250, 200, 60)]
SHERIFFPAL = [(0, 0, 0), (38, 30, 44), (226, 172, 128), (240, 235, 220), (40, 60, 140),
              (70, 90, 170), (50, 50, 60), (60, 50, 44), (255, 255, 255),
              (20, 20, 30), (200, 195, 185), (250, 200, 60)]
MAPAL = [(0, 0, 0), (38, 30, 44), (244, 196, 150), (216, 210, 200), (250, 200, 90),
         (232, 120, 160), (110, 70, 90), (100, 66, 36), (255, 255, 255),
         (20, 20, 30), (200, 195, 185), (250, 200, 60)]
WEEDPAL = [(0, 0, 0), (90, 64, 36), (140, 104, 58), (196, 156, 96), (110, 84, 46),
           (0, 0, 0), (0, 0, 0), (0, 0, 0), (226, 196, 140)]
CRITPAL = [(0, 0, 0), (52, 40, 34), (168, 128, 88), (206, 172, 122), (120, 88, 56),
           (244, 230, 205), (20, 20, 26), (190, 90, 80)]
BOSSPAL = [(0, 0, 0), (24, 20, 26), (214, 164, 116), (74, 48, 30), (16, 14, 18),
           (122, 44, 38), (44, 40, 52), (70, 46, 30), (250, 200, 60), (150, 144, 150)]
ITEMPAL = [(0, 0, 0), (150, 110, 60), (216, 178, 110), (250, 204, 48), (255, 244, 190),
           (232, 52, 66), (120, 26, 34), (96, 96, 108)]

def person(direction, frame):
    im = Image.new('P', (16, 16), 0)
    d = ImageDraw.Draw(im)
    bob = 1 if frame == 2 else 0
    oy = -bob
    if direction in ('down', 'up'):
        if frame == 0:
            d.rectangle((4, 12, 6, 14), fill=6); d.rectangle((9, 12, 11, 14), fill=6)
            d.rectangle((4, 14, 6, 15), fill=7); d.rectangle((9, 14, 11, 15), fill=7)
        elif frame == 1:
            d.rectangle((3, 12, 5, 15), fill=6); d.rectangle((3, 15, 5, 15), fill=7)
            d.rectangle((10, 12, 12, 13), fill=6); d.rectangle((10, 13, 12, 14), fill=7)
        else:
            d.rectangle((10, 12, 12, 15), fill=6); d.rectangle((10, 15, 12, 15), fill=7)
            d.rectangle((3, 12, 5, 13), fill=6); d.rectangle((3, 13, 5, 14), fill=7)
    else:
        if frame == 0:
            d.rectangle((5, 12, 7, 14), fill=6); d.rectangle((8, 12, 10, 14), fill=6)
            d.rectangle((5, 14, 7, 15), fill=7); d.rectangle((8, 14, 10, 15), fill=7)
        elif frame == 1:
            d.rectangle((3, 12, 5, 14), fill=6); d.rectangle((2, 14, 4, 15), fill=7)
            d.rectangle((9, 12, 11, 13), fill=6); d.rectangle((10, 13, 12, 14), fill=7)
        else:
            d.rectangle((10, 12, 12, 14), fill=6); d.rectangle((11, 14, 13, 15), fill=7)
            d.rectangle((4, 12, 6, 13), fill=6); d.rectangle((3, 13, 5, 14), fill=7)
    d.rectangle((4, 8 + oy, 11, 12), fill=5)
    d.rectangle((3, 8 + oy, 4, 11), fill=5)
    d.rectangle((11, 8 + oy, 12, 11), fill=5)
    d.rectangle((3, 11, 4, 11), fill=2); d.rectangle((11, 11, 12, 11), fill=2)
    d.point((7, 10 + oy), fill=11)  # star badge
    if direction == 'down':
        d.rectangle((4, 3 + oy, 11, 8 + oy), fill=2)
        d.point((6, 6 + oy), fill=9); d.point((9, 6 + oy), fill=9)
        d.rectangle((4, 7 + oy, 11, 7 + oy), fill=10)
        d.rectangle((4, 6 + oy, 4, 7 + oy), fill=10); d.rectangle((11, 6 + oy, 11, 7 + oy), fill=10)
    elif direction == 'up':
        d.rectangle((4, 3 + oy, 11, 8 + oy), fill=10)
    else:
        flip = direction == 'left'
        d.rectangle((5, 3 + oy, 10, 8 + oy), fill=2)
        ex = 5 if flip else 10
        d.point((ex, 6 + oy), fill=9)
        hx = (3, 8) if flip else (7, 12)
        d.rectangle((hx[0], 3 + oy, hx[1], 8 + oy), fill=10)
    d.rectangle((2, 2 + oy, 13, 3 + oy), fill=3)
    d.rectangle((5, 0 + oy, 10, 2 + oy), fill=3)
    d.rectangle((5, 2 + oy, 10, 2 + oy), fill=4)
    return im

def gen_player_frames():
    frames = []
    for direction in ('down', 'up', 'left', 'right'):
        for frame in (0, 1, 2):
            frames.append(person(direction, frame))
    return frames

def tumbleweed(frame):
    im = Image.new('P', (16, 16), 0)
    d = ImageDraw.Draw(im)
    cx, cy, r = 8, 8, 6
    d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=2)
    d.ellipse((cx - r + 1, cy - r + 1, cx + r - 1, cy + r - 1), outline=3)
    off = 0 if frame == 0 else 2
    for a in range(6):
        x1 = cx + int(5.5 * [1, 0.5, -0.5, -1, -0.5, 0.5][a])
        y1 = cy + int(5.5 * [0, 0.86, 0.86, 0, -0.86, -0.86][a])
        d.line((cx, cy, x1, y1), fill=1 if (a + off) % 2 else 4)
    d.point((cx, cy), fill=8)
    return im

def critter(frame):
    im = Image.new('P', (16, 16), 0)
    d = ImageDraw.Draw(im)
    # tail up at back (left), body, head at right with ears and snout
    d.line((1, 6, 3, 9), fill=4); d.point((1, 5), fill=3)
    d.rectangle((3, 7, 11, 11), fill=2)
    d.rectangle((3, 7, 11, 8), fill=3)
    d.rectangle((10, 5, 14, 9), fill=2)       # head
    d.polygon([(10, 5), (11, 2), (12, 5)], fill=2)   # ear back
    d.polygon([(12, 5), (13, 2), (14, 5)], fill=2)   # ear front
    d.point((11, 3), fill=4); d.point((13, 3), fill=4)
    d.rectangle((13, 8, 15, 9), fill=3)       # snout
    d.point((15, 8), fill=7)                 # nose
    d.point((12, 6), fill=6)                 # eye
    if frame == 0:
        d.rectangle((4, 11, 5, 14), fill=4); d.rectangle((9, 11, 10, 14), fill=4)
        d.rectangle((6, 11, 7, 13), fill=4); d.rectangle((11, 11, 12, 13), fill=4)
    else:
        d.rectangle((5, 11, 6, 14), fill=4); d.rectangle((10, 11, 11, 14), fill=4)
        d.rectangle((3, 11, 4, 13), fill=4); d.rectangle((12, 11, 13, 13), fill=4)
    return im

def boss():
    im = Image.new('P', (32, 32), 0)
    d = ImageDraw.Draw(im)
    # legs + boots
    d.rectangle((10, 24, 14, 30), fill=6); d.rectangle((18, 24, 22, 30), fill=6)
    d.rectangle((9, 29, 14, 31), fill=7); d.rectangle((18, 29, 23, 31), fill=7)
    # poncho
    d.polygon([(9, 12), (23, 12), (26, 25), (6, 25)], fill=5)
    d.polygon([(9, 12), (16, 12), (16, 25), (6, 25)], fill=5)
    d.line((16, 13, 16, 24), fill=1)
    d.rectangle((13, 18, 19, 19), fill=8)  # belt buckle band
    # arms
    d.rectangle((5, 13, 8, 20), fill=5); d.rectangle((24, 13, 27, 20), fill=5)
    d.rectangle((5, 20, 8, 22), fill=2); d.rectangle((24, 20, 27, 22), fill=2)
    # head + mask
    d.rectangle((11, 5, 21, 12), fill=2)
    d.rectangle((11, 7, 21, 9), fill=4)     # mask band
    d.point((13, 8), fill=9); d.point((19, 8), fill=9)  # eyes over mask
    d.rectangle((14, 11, 18, 11), fill=1)
    # hat
    d.rectangle((6, 3, 26, 5), fill=3)
    d.rectangle((11, 0, 21, 3), fill=3)
    d.rectangle((11, 3, 21, 3), fill=1)
    return im

def lasso(frame):
    im = Image.new('P', (16, 16), 0)
    d = ImageDraw.Draw(im)
    if frame == 0:
        d.ellipse((4, 4, 12, 12), outline=2)
        d.ellipse((5, 5, 11, 11), outline=1)
        d.line((8, 12, 8, 15), fill=1)
    else:
        d.ellipse((1, 2, 14, 13), outline=2)
        d.ellipse((2, 3, 13, 12), outline=1)
        d.point((7, 7), fill=2)
        d.line((7, 13, 7, 15), fill=1)
    return im

def star():
    im = Image.new('P', (16, 16), 0)
    d = ImageDraw.Draw(im)
    pts = [(8, 1), (10, 6), (15, 6), (11, 9), (12.5, 14), (8, 11), (3.5, 14), (5, 9), (1, 6), (6, 6)]
    d.polygon(pts, fill=3, outline=1)
    d.point((8, 8), fill=4); d.point((7, 7), fill=4)
    return im

def heart(kind):
    im = Image.new('P', (16, 16), 0)
    d = ImageDraw.Draw(im)
    shape = [(8, 14), (2, 8), (2, 4), (4, 2), (7, 2), (8, 4), (9, 2), (12, 2), (14, 4), (14, 8)]
    if kind == 0:      # full
        d.polygon(shape, fill=5)
        d.point((5, 4), fill=4)
    elif kind == 1:    # half: left red, right dark
        d.polygon(shape, fill=6)
        d.polygon([(8, 14), (2, 8), (2, 4), (4, 2), (7, 2), (8, 4)], fill=5)
        d.point((5, 4), fill=4)
    else:              # empty
        d.polygon(shape, fill=6, outline=7)
    return im

def gen_title():
    W, H = 240, 160
    im = Image.new('RGB', (W, H), (0, 0, 0))
    d = ImageDraw.Draw(im)
    top = (46, 26, 84); mid = (198, 92, 66); low = (250, 178, 96)
    for y in range(0, 118):
        t = y / 118
        if t < 0.55:
            c = tuple(int(top[i] + (mid[i] - top[i]) * (t / 0.55)) for i in range(3))
        else:
            c = tuple(int(mid[i] + (low[i] - mid[i]) * ((t - 0.55) / 0.45)) for i in range(3))
        d.line((0, y, W, y), fill=c)
    d.ellipse((188, 66, 224, 102), fill=(252, 226, 150))
    d.rectangle((0, 96, 66, 118), fill=(120, 58, 48)); d.rectangle((6, 90, 58, 96), fill=(120, 58, 48))
    d.rectangle((176, 100, 239, 120), fill=(104, 50, 44)); d.rectangle((184, 94, 232, 100), fill=(104, 50, 44))
    d.rectangle((0, 118, 239, 159), fill=(88, 52, 40))
    d.rectangle((0, 118, 239, 121), fill=(64, 38, 32))
    # cactus silhouette
    d.rectangle((20, 122, 24, 142), fill=(40, 70, 40))
    d.rectangle((14, 128, 19, 136), fill=(40, 70, 40)); d.rectangle((14, 128, 24, 130), fill=(40, 70, 40))
    d.rectangle((25, 124, 30, 132), fill=(40, 70, 40)); d.rectangle((20, 124, 30, 126), fill=(40, 70, 40))
    # big star badge above the title
    cx, cy = 120, 34
    pts = []
    import math
    for i in range(10):
        ang = -math.pi / 2 + i * math.pi / 5
        r = 15 if i % 2 == 0 else 6.5
        pts.append((cx + r * math.cos(ang), cy + r * math.sin(ang)))
    d.polygon(pts, fill=(250, 204, 48), outline=(120, 70, 20))
    fbig = ImageFont.truetype(FONT, 16)
    for txt, y, col in (('LONE STAR', 52, (250, 220, 90)), ('LEGEND', 72, (250, 150, 80))):
        layer = Image.new('RGBA', (240, 24), (0, 0, 0, 0))
        td = ImageDraw.Draw(layer)
        w = td.textlength(txt, font=fbig)
        td.text(((240 - w) / 2 + 2, 2), txt, font=fbig, fill=(30, 16, 40, 255))
        td.text(((240 - w) / 2, 0), txt, font=fbig, fill=col + (255,))
        im.paste(layer, (0, y), layer)
    fsmall = ImageFont.truetype(FONT, 8)
    d.text((66, 148), '(C) 2026 JADE STATIC', font=fsmall, fill=(240, 230, 210))
    im.save(os.path.join(OUT, 'title_preview.png'))
    vals = []
    px = im.load()
    for y in range(H):
        for x in range(W):
            vals.append(rgb555(px[x, y]))
    return vals

def main():
    out = ["// generated by gen_world.py - do not edit"]
    font_im, font_obj_im = gen_font()
    out.append(emit_pal('text_pal', TEXTPAL))
    out.append(emit('font_tiles', pack_tiles(font_im)))
    out.append(emit('font_obj_tiles', pack_tiles(font_obj_im)))
    ow = gen_ow_tiles()
    out.append(emit_pal('bg_pal', BGPAL))
    out.append(emit('ow_tiles', pack_tiles(ow)))
    # sprites: concat per-sprite tile packs in OBJ order
    sprites = []
    sprites += gen_player_frames()                    # 12 x 16x16 -> tiles 0..47
    sprites += [tumbleweed(0), tumbleweed(1)]         # tiles 48..55
    sprites += [critter(0), critter(1)]               # tiles 56..63
    sprites += [boss()]                               # 32x32 -> tiles 64..79
    sprites += [lasso(0), lasso(1)]                   # tiles 80..87
    sprites += [star()]                               # tiles 88..91
    sprites += [heart(0), heart(1), heart(2)]         # tiles 92..103
    words = []
    for s in sprites:
        words += pack_tiles(s)
    out.append(emit('sprite_tiles', words))
    out.append(emit_pal('player_pal', PLAYERPAL))
    out.append(emit_pal('sheriff_pal', SHERIFFPAL))
    out.append(emit_pal('ma_pal', MAPAL))
    out.append(emit_pal('weed_pal', WEEDPAL))
    out.append(emit_pal('crit_pal', CRITPAL))
    out.append(emit_pal('boss_pal', BOSSPAL))
    out.append(emit_pal('item_pal', ITEMPAL))
    out.append(emit_u16('title_bitmap', gen_title()))
    with open(os.path.join(OUT, 'gfx.h'), 'w') as f:
        f.write('\n\n'.join(out) + '\n')
    m = gen_map()
    flat = [t for row in m for t in row]
    lines = [f"// map {MAPW}x{MAPH}: town west, wild flats east",
             f"#define MAP_W {MAPW}", f"#define MAP_H {MAPH}",
             f"static const unsigned char game_map[{len(flat)}] = {{"]
    for i in range(0, len(flat), 24):
        lines.append("    " + ', '.join(str(v) for v in flat[i:i + 24]) + ",")
    lines.append("};")
    solid = [1 if t in SOLID else 0 for t in range(27)]
    lines.append("static const unsigned char tile_solid[27] = { " +
                 ', '.join(str(v) for v in solid) + " };")
    with open(os.path.join(OUT, 'map.h'), 'w') as f:
        f.write('\n'.join(lines) + '\n')
    print('gfx.h + map.h written')

if __name__ == '__main__':
    main()
