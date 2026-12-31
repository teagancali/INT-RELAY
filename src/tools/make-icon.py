#!/usr/bin/env python3
"""Draws the INTMON mark at every icon size and packs them into one .ico file.

Usage: make-icon.py src/hud.ico   (needs Pillow)

Large sizes are filled with the short upright dashes of the app's logo; at 32
pixels and under the dashes would turn to mud, so those stay solid.
"""
import io
import math
import struct
import sys

from PIL import Image, ImageDraw

INK = (244, 248, 250)
SIGNAL = (100, 218, 255)


def mark(size):
    big = size * 8
    small = size <= 24
    tile = Image.new("RGBA", (big, big))
    d = ImageDraw.Draw(tile)
    shade = Image.new("RGBA", (big, big))
    ds = ImageDraw.Draw(shade)
    for y in range(big):
        k = y / big
        ds.line([(0, y), (big, y)], (int(22 - 16 * k), int(30 - 21 * k), int(38 - 26 * k), 255))
    margin, radius = big * .02, big * .22
    shape = Image.new("L", (big, big))
    ImageDraw.Draw(shape).rounded_rectangle([margin, margin, big - margin, big - margin], radius, 255)
    tile.paste(shade, (0, 0), shape)
    d.rounded_rectangle([margin, margin, big - margin, big - margin], radius,
                        outline=(52, 68, 80, 255), width=max(1, int(big * .018)))

    scale = big / 24 * (.80 if small else .70)
    ox, oy = big * .5 - 11.9 * scale, big * .5 - 11.6 * scale
    at = lambda x, y: (ox + x * scale, oy + y * scale)

    ink = Image.new("L", (big, big))
    g = ImageDraw.Draw(ink)
    bowl = [at(10.5 + 7 * math.cos(math.radians(a)), 12 + 7 * math.sin(math.radians(a)))
            for a in range(45, 226, 3)]
    g.polygon(bowl, 255)
    g.polygon([at(8.6, 15), at(11.6, 16.5), at(14, 22.4), at(5.4, 22.4)], 255)
    g.line([at(10.5, 12), at(14.6, 7.9)], 255, int((2 if small else 1.5) * scale))
    g.ellipse([at(12.8, 6.1), at(16.4, 9.7)], 255)

    wave = Image.new("L", (big, big))
    g = ImageDraw.Draw(wave)
    width = (2.5 if small else 1.9) * scale
    for r in ([6.6] if small else [4.4, 7.8]):
        outer = r + width / scale / 2
        g.arc([at(14.6 - outer, 7.9 - outer), at(14.6 + outer, 7.9 + outer)], 280, 350, 255, int(width))

    for layer, colour in ((ink, INK), (wave, SIGNAL)):
        if size > 32:
            layer = dashes(layer, size)
        tile.paste(Image.new("RGBA", (big, big), colour + (255,)), (0, 0), layer)
    return tile.resize((size, size), Image.LANCZOS)


def dashes(layer, size):
    """Cuts a shape into dashes on whole icon pixels, fading down each run."""
    big = layer.width
    pitch = max(2, round(size / 32))
    wide = max(1, round(pitch * .6))
    row = max(3, round(pitch * 1.7))
    tall = row - max(1, round(row * .28))
    out = Image.new("L", (big, big))
    d = ImageDraw.Draw(out)
    px = layer.load()
    for x in range(0, size, pitch):
        mid = min(big - 1, int((x + wide / 2) * 8))
        column = [px[mid, y] > 110 for y in range(big)]
        y = 0
        while y < big:
            if not column[y]:
                y += 1
                continue
            end = y
            while end < big and column[end]:
                end += 1
            head, bottom = round(y / 8), round(end / 8)
            deep = max(8, (bottom - head) * 1.4)
            top = size - row
            while top + tall > head:
                a, b = max(top, head), min(top + tall, bottom)
                if b > a:
                    strength = max(.72, 1 - (a - head) / deep)
                    d.rectangle([x * 8, a * 8, (x + wide) * 8 - 1, b * 8 - 1], int(255 * strength))
                top -= row
            d.rectangle([x * 8, head * 8, (x + wide) * 8 - 1, head * 8 + 7], 255)
            y = end
    return out


def main(out):
    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
    images = []
    for size in sizes:
        data = io.BytesIO()
        mark(size).save(data, "PNG")
        images.append(data.getvalue())
    head = struct.pack("<HHH", 0, 1, len(sizes))
    at = 6 + 16 * len(sizes)
    for size, data in zip(sizes, images):
        head += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(data), at)
        at += len(data)
    with open(out, "wb") as f:
        f.write(head + b"".join(images))


if __name__ == "__main__":
    main(sys.argv[1])
