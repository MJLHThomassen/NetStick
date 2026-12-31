#!/usr/bin/env python3
"""Make the letters and icons for the screen of the stick.

The firmware can't draw smooth shapes itself, so this script draws them. It writes three files in
components/screen/assets/. Run it again after a change to a letter size or an icon:

    pip install pillow==13.0.0
    python tools/screen_assets.py <folder with the fonts>

The folder needs BarlowCondensed-Bold.ttf and BarlowCondensed-SemiBold.ttf from
https://github.com/google/fonts/tree/main/ofl/barlowcondensed

Every letter and icon is a mask: a small picture that says how much color every pixel gets, from
0 (nothing) to 15 (all). screen_mask.h explains the files.
"""
import struct
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

OUTPUT = Path(__file__).parent.parent / "components/screen/assets"

# ---- Letters

LETTERS = [*range(0x20, 0x7F), *range(0xA1, 0x180), 0x2026]  # English and most of Europe
DIGITS = [ord(c) for c in "/0123456789?"]

FONTS = {  # name: (file, size, letters). The largest comes first.
    "BOLD_44": ("Bold", 44, DIGITS),
    "BOLD_35": ("Bold", 35, LETTERS),
    "BOLD_30": ("Bold", 30, LETTERS),
    "BOLD_26": ("Bold", 26, LETTERS),
    "BOLD_22": ("Bold", 22, LETTERS),
    "BOLD_19": ("Bold", 19, LETTERS),
    "BOLD_17": ("Bold", 17, LETTERS),
    "BOLD_15": ("Bold", 15, LETTERS),
    "THIN_16": ("SemiBold", 16, LETTERS),
    "THIN_15": ("SemiBold", 15, LETTERS),
}

# ---- Icons

SMOOTH = 8  # draw this much larger, and then make it smaller
CANVAS = 160
ORIGIN = 40  # room on the left and above, for parts with a position below 0


class Pen:
    """Draws one icon. Most icons are designed on a square of 40 pixels, times a scale."""

    def __init__(self, scale=1.0):
        self.scale = scale
        self.mask = Image.new("L", (CANVAS * SMOOTH, CANVAS * SMOOTH), 0)
        self.draw = ImageDraw.Draw(self.mask)

    def point(self, x, y):
        return ((ORIGIN + x * self.scale) * SMOOTH, (ORIGIN + y * self.scale) * SMOOTH)

    def size(self, value):
        return value * self.scale * SMOOTH

    def dot(self, x, y, radius, fill=255):
        (cx, cy), r = self.point(x, y), self.size(radius)
        self.draw.ellipse((cx - r, cy - r, cx + r, cy + r), fill=fill)

    def line(self, points, width, fill=255):
        placed = [self.point(x, y) for x, y in points]
        self.draw.line(placed, fill=fill, width=int(self.size(width)), joint="curve")
        for x, y in (points[0], points[-1]):
            self.dot(x, y, width / 2, fill)

    def box(self, x, y, width, height, radius=0, fill=255):
        (left, top), (right, bottom) = self.point(x, y), self.point(x + width, y + height)
        self.draw.rounded_rectangle((left, top, right - 1, bottom - 1), self.size(radius), fill=fill)

    def shape(self, points, fill=255):
        self.draw.polygon([self.point(x, y) for x, y in points], fill=fill)

    def arc(self, x, y, radius, width, start, end, fill=255):
        (cx, cy), r = self.point(x, y), self.size(radius)
        box = (cx - r, cy - r, cx + r, cy + r)
        self.draw.arc(box, start, end, fill=fill, width=int(self.size(width)))


def usb_stick(p):
    p.box(13, 2.5, 14, 10.5)
    p.box(16, 5.8, 2.8, 3.6, fill=0)
    p.box(21.2, 5.8, 2.8, 3.6, fill=0)
    p.box(9.5, 15, 21, 22.5, 3.5)
    p.box(9.5, 15, 21, 12)  # only the bottom is round
    p.dot(20, 31.5, 2.4, 0)


def server(p):
    for y in (4.5, 15.5, 26.5):
        p.box(5, y, 30, 9, 2.5)
        p.dot(11, y + 4.5, 1.9, fill=0)
        p.box(18, y + 3.3, 13, 2.4, 1, fill=0)


def wifi_dot(p):
    p.dot(20, 33.5, 3.9)


def wifi_arc(radius):
    return lambda p: p.arc(20, 35, radius, 5, 226, 314)


def sync(p):
    p.arc(20, 20, 15, 4.5, 200, 335)
    p.arc(20, 20, 15, 4.5, 20, 155)
    p.line([(34, 5), (34, 14), (25, 14)], 4.5)
    p.line([(6, 35), (6, 26), (15, 26)], 4.5)


def cross(radius):
    """A round mark with a cross. The point (0, 0) is in the middle."""
    def draw(p):
        p.dot(0, 0, radius)
        k = radius * 0.42
        p.line([(-k, -k), (k, k)], radius * 0.32, fill=0)
        p.line([(k, -k), (-k, k)], radius * 0.32, fill=0)
    return draw


def cross_edge(radius):
    return lambda p: p.dot(0, 0, radius + 2.5)


def sd_card(edge):
    """An SD card of 44 x 62 pixels, or only its inside."""
    corner = 11 - edge * 0.6
    left, top, right, bottom = edge, edge, 44 - edge, 62 - edge
    points = [(left, top), (right - corner, top), (right, top + corner), (right, bottom), (left, bottom)]
    return lambda p: p.shape(points)


def file(p):
    p.shape([(8, 3), (24, 3), (33, 12), (33, 37), (8, 37)])
    p.line([(24, 4), (24, 12), (32, 12)], 2, fill=0)


def folder(p):
    p.box(4, 7, 16, 10, 3)
    p.box(4, 11, 32, 23, 3)


def phone(p):
    p.box(9, 2, 22, 36, 4)
    p.box(12.5, 7, 15, 23, 1, fill=0)
    p.dot(20, 34, 1.8, fill=0)


def download(p):
    p.line([(20, 4), (20, 24)], 5.5)
    p.line([(10.5, 15.5), (20, 25), (29.5, 15.5)], 5.5)
    p.line([(5, 25), (5, 35), (35, 35), (35, 25)], 5)


def hourglass(p):
    p.line([(8, 4), (32, 4)], 5)
    p.line([(8, 36), (32, 36)], 5)
    p.shape([(11, 8), (29, 8), (20, 21)])
    p.shape([(20, 19), (30, 33), (10, 33)])


def check(p):
    p.line([(6, 21), (16, 31), (35, 10)], 7)


def warning(p):
    p.dot(20, 20, 18)
    p.line([(20, 11), (20, 21)], 5, fill=0)
    p.dot(20, 29, 3, fill=0)


def factory_reset(p):
    """An arrow around the stick. The point (0, 0) is in the middle."""
    p.arc(0, 1, 22, 4.5, -95, 190)
    p.shape([(-15, -16.5), (0, -28), (0, -10)])
    p.box(-5.5, -3, 11, 14, 2.5)
    p.box(-3.5, -8.5, 7, 4.5, 1)


def ring(p):
    """The circle around a countdown. The point (0, 0) is in the middle."""
    p.arc(0, 0, 32, 8, 0, 360)


def logo(p):
    p.line([(13, 17), (27, 17), (27, 36), (13, 36), (13, 17)], 3.6)
    p.line([(16.5, 17), (16.5, 12.5), (23.5, 12.5), (23.5, 17)], 3.6)
    p.arc(20, 20, 16, 3.6, 222, 318)


def picture(p):
    p.box(3, 7, 34, 27, 2)
    p.box(6.5, 10.5, 27, 20, fill=0)
    p.dot(26, 16, 3)
    p.shape([(6.5, 30.5), (15, 17), (22, 26), (25.5, 22.5), (33.5, 30.5)])


def thread_spool(p):
    p.box(8, 3, 24, 6, 1.5)
    p.box(8, 31, 24, 6, 1.5)
    p.box(12, 10.5, 16, 19)
    for y in (13.5, 18.5, 23.5):
        p.line([(12, y + 3), (28, y)], 1.6, fill=0)
    p.line([(28, 27), (35, 24), (35, 14)], 2)


def cube(p):
    p.line([(20, 4), (35, 12), (35, 28), (20, 36), (5, 28), (5, 12), (20, 4)], 3.6)
    p.line([(5, 12), (20, 20), (35, 12)], 3.6)
    p.line([(20, 20), (20, 36)], 3.6)


def document(p):
    file(p)
    for y, width in ((17, 17), (22.5, 17), (28, 11)):
        p.box(12, y, width, 2.4, 0.8, fill=0)


def music(p):
    p.line([(14, 30), (14, 8), (33, 4), (33, 26)], 4)
    p.dot(10, 30, 5.5)
    p.dot(29, 26, 5.5)


def video(p):
    p.box(3, 7, 34, 26, 4)
    p.shape([(16, 13.5), (26.5, 20), (16, 26.5)], fill=0)


ICONS = {  # name: (function, scale)
    "USB_STICK": (usb_stick, 1.05),
    "SERVER": (server, 1.05),
    "WIFI_DOT": (wifi_dot, 1.1),
    "WIFI_ARC_1": (wifi_arc(13), 1.1),
    "WIFI_ARC_2": (wifi_arc(21.5), 1.1),
    "WIFI_ARC_3": (wifi_arc(30), 1.1),
    "LARGE_WIFI_DOT": (wifi_dot, 1.6),
    "LARGE_WIFI_ARC_1": (wifi_arc(13), 1.6),
    "LARGE_WIFI_ARC_2": (wifi_arc(21.5), 1.6),
    "LARGE_WIFI_ARC_3": (wifi_arc(30), 1.6),
    "SMALL_WIFI_DOT": (wifi_dot, 0.86),
    "SMALL_WIFI_ARC_1": (wifi_arc(13), 0.86),
    "SMALL_WIFI_ARC_2": (wifi_arc(21.5), 0.86),
    "SMALL_WIFI_ARC_3": (wifi_arc(30), 0.86),
    "SMALL_SERVER": (server, 0.88),
    "SMALL_SYNC": (sync, 0.6),
    "CROSS": (cross(11), 1),
    "CROSS_EDGE": (cross_edge(11), 1),
    "SMALL_CROSS": (cross(7), 1),
    "SMALL_CROSS_EDGE": (cross_edge(7), 1),
    "SD_CARD": (sd_card(0), 1),
    "SD_CARD_INSIDE": (sd_card(4), 1),
    "FILE": (file, 0.88),
    "SMALL_FILE": (file, 0.46),
    "SMALL_FOLDER": (folder, 0.4),
    "PHONE": (phone, 0.95),
    "SMALL_PHONE": (phone, 0.75),
    "DOWNLOAD": (download, 1.3),
    "HOURGLASS": (hourglass, 1.3),
    "CHECK": (check, 1.3),
    "WARNING": (warning, 1.0),
    "FACTORY_RESET": (factory_reset, 1),
    "RING": (ring, 1),
    "LOGO": (logo, 1.75),
    "TYPE_OTHER": (file, 1.15),
    "TYPE_PICTURE": (picture, 1.15),
    "TYPE_EMBROIDERY": (thread_spool, 1.15),
    "TYPE_MODEL": (cube, 1.15),
    "TYPE_DOCUMENT": (document, 1.15),
    "TYPE_MUSIC": (music, 1.15),
    "TYPE_VIDEO": (video, 1.15),
}

# ---- Files


def pack(image):
    """@returns The pixels as bits. A pixel is short if it is the same as the one above or before."""
    bits = ""
    above = [0] * image.width
    for y in range(image.height):
        row = [(image.getpixel((x, y)) + 8) // 17 for x in range(image.width)]
        before = 0
        for x, amount in enumerate(row):
            if amount == above[x]:
                bits += "1"
            elif amount == before:
                bits += "01"
            else:
                bits += f"00{amount:04b}"
            before = amount
        above = row
    bits += "0" * (-len(bits) % 8)
    return bytes(int(bits[i:i + 8], 2) for i in range(0, len(bits), 8))


def cut(image, origin_x, origin_y):
    """@returns The part of the image that is not empty, and its position from the origin"""
    box = image.getbbox()
    if box is None:
        return Image.new("L", (0, 0)), 0, 0
    return image.crop(box), box[0] - origin_x, box[1] - origin_y


def make_font(font_folder, style, size, letters):
    """@returns A list of (code, advance, image, left, top)"""
    font = ImageFont.truetype(font_folder / f"BarlowCondensed-{style}.ttf", size)
    glyphs = []
    for code in letters:
        image = Image.new("L", (size * 3, size * 3), 0)
        ImageDraw.Draw(image).text((size, size * 2), chr(code), font=font, fill=255, anchor="ls")
        glyphs.append((code, round(font.getlength(chr(code)) * 64), *cut(image, size, size * 2)))
    return glyphs


def make_icon(draw, scale):
    pen = Pen(scale)
    draw(pen)
    return cut(pen.mask.resize((CANVAS, CANVAS), Image.BOX), ORIGIN, ORIGIN)


def write_masks(path, tables):
    """Write the number of masks in every table, then all masks, and then their pixels."""
    masks = [mask for table in tables for mask in table]
    header = struct.pack(f"<{len(tables)}H", *(len(table) for table in tables))
    entries, pixels = b"", b""
    start = len(header) + 12 * len(masks)
    for code, advance, image, left, top in masks:
        entries += struct.pack(
            "<IHHBBbb", start + len(pixels), code, advance, image.width, image.height, left, top)
        pixels += pack(image)
    path.write_bytes(header + entries + pixels)
    print(path.name, len(header + entries + pixels), "bytes")


def write_names(path):
    lines = ["// Made by tools/screen_assets.py. Don't change this file.", "#ifndef SCREEN_ASSETS_H",
             "#define SCREEN_ASSETS_H", "", "typedef enum screen_font_e", "{"]
    lines += [f"    SCREEN_FONT_{name}," for name in FONTS]
    lines += ["    SCREEN_FONT_COUNT,", "} screen_font_t;", "", "typedef enum screen_icon_e", "{"]
    lines += [f"    SCREEN_ICON_{name}," for name in ICONS]
    lines += ["    SCREEN_ICON_COUNT,", "} screen_icon_t;", "", "#endif // SCREEN_ASSETS_H", ""]
    path.write_text("\n".join(lines))


def main():
    font_folder = Path(sys.argv[1])
    fonts = [make_font(font_folder, *font) for font in FONTS.values()]
    icons = [(0, 0, *make_icon(*icon)) for icon in ICONS.values()]
    write_masks(OUTPUT / "fonts.bin", fonts)
    write_masks(OUTPUT / "icons.bin", [icons])
    write_names(OUTPUT / "screen_assets.h")


main()
