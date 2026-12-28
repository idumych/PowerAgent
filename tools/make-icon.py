#!/usr/bin/env python3
"""make-hvif-icon.py — writes a Haiku vector icon (HVIF) as an .rdef resource.

Haiku has no host-side HVIF tool, so this encodes the flat icon format
directly (Haiku's src/libs/icon/flat_icon/FlatIconFormat.h): solid and
vertical-gradient styles, closed polygon paths, one path per shape. Copy it
into the app's tools/ and replace build() with the app's design (64x64
grid). The build() below is PowerAgent's icon.

Check the result on Haiku: Tracker must show it (a generic icon means it
didn't parse); see references/porting.md section 5.

    python3 tools/make-icon.py icon.rdef [preview.svg]

then replace the vector_icon resource at the end of EasyPaint.rdef with the
contents of icon.rdef.
"""
import math
import struct
import sys

STYLE_SOLID = 1
STYLE_GRADIENT = 2
GRADIENT_LINEAR = 0
GRADIENT_FLAG_TRANSFORM = 1 << 1
PATH_FLAG_CLOSED = 1 << 1
PATH_FLAG_NO_CURVES = 1 << 3
SHAPE_PATH_SOURCE = 10


def coord(value):
    if value == int(value) and -32 <= value <= 95:
        return bytes([int(value) + 32])
    fixed = int(round((value + 128.0) * 102.0))
    return bytes([0x80 | (fixed >> 8), fixed & 0xff])


def float24(value):
    if value == 0:
        return b"\0\0\0"
    bits = struct.unpack("<I", struct.pack("<f", value))[0]
    sign = bits >> 31
    exponent = ((bits >> 23) & 0xff) - 127 + 32
    mantissa = (bits & 0x7fffff) >> 6
    packed = (sign << 23) | (exponent << 17) | mantissa
    return bytes([packed >> 16, (packed >> 8) & 0xff, packed & 0xff])


def solid(r, g, b, a=255):
    return {"kind": "solid", "color": (r, g, b, a)}


def vertical_gradient(top, bottom, y0, y1):
    """A linear gradient from y0 (colour top) to y1 (colour bottom)."""
    return {"kind": "gradient", "stops": [(0, top), (255, bottom)],
            "y0": y0, "y1": y1}


def encode_style(style):
    if style["kind"] == "solid":
        return bytes([STYLE_SOLID]) + bytes(style["color"])
    # Gradient space runs from -64 to 64 along x; map it onto y0..y1.
    half = (style["y1"] - style["y0"]) / 128.0
    matrix = [0.0, half, -half, 0.0, 32.0, (style["y0"] + style["y1"]) / 2]
    out = bytes([STYLE_GRADIENT, GRADIENT_LINEAR, GRADIENT_FLAG_TRANSFORM,
                 len(style["stops"])])
    for value in matrix:
        out += float24(value)
    for offset, color in style["stops"]:
        out += bytes([offset]) + bytes(color)
    return out


def encode_path(points):
    assert 2 <= len(points) <= 255
    out = bytes([PATH_FLAG_CLOSED | PATH_FLAG_NO_CURVES, len(points)])
    for x, y in points:
        out += coord(round(x, 2)) + coord(round(y, 2))
    return out


def rounded_rect(left, top, right, bottom, radius, steps=6):
    points = []
    corners = [(right - radius, top + radius, -90),
               (right - radius, bottom - radius, 0),
               (left + radius, bottom - radius, 90),
               (left + radius, top + radius, 180)]
    for cx, cy, start in corners:
        for i in range(steps + 1):
            angle = math.radians(start + 90.0 * i / steps)
            points.append((cx + radius * math.cos(angle),
                           cy + radius * math.sin(angle)))
    return points


def quarter_ring(cx, cy, inner, outer, steps=14):
    """From straight up (angle 90) round to the right (angle 0)."""
    points = []
    for i in range(steps + 1):
        angle = math.radians(90 - 90.0 * i / steps)
        points.append((cx + outer * math.cos(angle),
                       cy - outer * math.sin(angle)))
    for i in range(steps + 1):
        angle = math.radians(90.0 * i / steps)
        points.append((cx + inner * math.cos(angle),
                       cy - inner * math.sin(angle)))
    return points


def rect(left, top, right, bottom):
    return [(left, top), (right, top), (right, bottom), (left, bottom)]


def ellipse(cx, cy, rx, ry, steps=28, start=0.0, stop=360.0):
    """Points on an ellipse (or an arc of one, from start to stop degrees)."""
    pts = []
    for i in range(steps + 1 if stop - start < 360 else steps):
        a = math.radians(start + (stop - start) * i / steps)
        pts.append((cx + rx * math.cos(a), cy + ry * math.sin(a)))
    return pts


def grow(points, by):
    """The same outline, pushed out from its centre: the dark BeOS-style border."""
    cx = sum(x for x, _ in points) / len(points)
    cy = sum(y for _, y in points) / len(points)
    out = []
    for x, y in points:
        dx, dy = x - cx, y - cy
        d = math.hypot(dx, dy) or 1
        out.append((x + dx / d * by, y + dy / d * by))
    return out


def build():
    """PowerAgent: one blocky person in the classic BeOS people style (isometric
    body with a lit front, dark side and light shoulders, a split between the
    legs, a grey ball for a head, heavy black outlines), dressed as an agent:
    black suit, white shirt, tie, dark sunglasses."""
    styles = [
        solid(10, 10, 12),                                  # 0 outline
        vertical_gradient((66, 68, 78, 255),
                          (20, 20, 24, 255), 26, 60),       # 1 suit front
        solid(14, 14, 17),                                  # 2 suit side
        solid(150, 152, 162),                               # 3 shoulders (lit top)
        solid(250, 250, 250),                               # 4 shirt
        solid(150, 20, 24),                                 # 5 tie
        vertical_gradient((240, 240, 240, 255),
                          (120, 120, 124, 255), 4, 24),     # 6 head
        solid(255, 255, 255, 220),                          # 7 head shine
        solid(6, 6, 8),                                     # 8 glasses
        solid(140, 160, 190, 210),                          # 9 lens shine
    ]
    # The body is two boxes seen from the front left: arms and torso, then legs.
    upper_front = [(13, 24), (31, 28), (31, 44), (13, 40)]
    upper_top = [(13, 24), (21, 20), (39, 24), (31, 28)]
    upper_side = [(31, 28), (39, 24), (39, 40), (31, 44)]
    upper_hull = [(13, 24), (21, 20), (39, 24), (39, 40), (31, 44), (13, 40)]
    legs_front = [(15, 40), (29, 43.1), (29, 61), (15, 57.9)]
    legs_side = [(29, 43.1), (37, 39.1), (37, 57), (29, 61)]
    legs_hull = [(15, 40), (37, 39.1), (37, 57), (29, 61), (15, 57.9)]
    slit = [(21.4, 46), (22.8, 46.3), (22.8, 59.6), (21.4, 59.3)]
    shirt = [(17.5, 25), (26.5, 27), (22, 37)]
    tie = [(20.9, 26.4), (23.1, 26.9), (23.4, 33.5), (22.1, 36), (20.8, 33.2)]
    head = ellipse(24, 13, 9.2, 9.2)
    shine = ellipse(20, 8.8, 2.8, 2, 14)
    lens_l = [(15.4, 11), (22, 12.4), (21.6, 16.4), (16.4, 15.5)]
    lens_r = [(24, 12.8), (30, 14.1), (29.3, 17.8), (24.2, 16.9)]
    bridge = [(21.8, 12.9), (24.2, 13.4), (24.2, 14.6), (21.8, 14.1)]
    temple = [(29.8, 14), (33, 14.6), (32.9, 15.8), (29.6, 15.3)]
    lens_shine_l = [(16.8, 12.2), (19.4, 12.8), (17.3, 14.5)]
    lens_shine_r = [(25.2, 13.9), (27.6, 14.4), (25.6, 16)]

    def centred(points):
        return [(x + 7, y) for x, y in points]

    shapes = [
        (0, grow(legs_hull, 1.6)),
        (2, grow(legs_side, -0.5)), (1, grow(legs_front, -0.5)),
        (0, slit),
        (0, grow(upper_hull, 1.6)),
        (2, grow(upper_side, -0.5)), (3, grow(upper_top, -0.5)),
        (1, grow(upper_front, -0.5)),
        (4, shirt), (5, tie),
        (0, grow(head, 1.6)), (6, head), (7, shine),
        (8, lens_l), (8, lens_r), (8, bridge), (8, temple),
        (9, lens_shine_l), (9, lens_shine_r),
    ]
    shapes = [(style, centred(points)) for style, points in shapes]
    return styles, shapes


def encode(styles, shapes):
    out = b"ncif"
    out += bytes([len(styles)])
    for style in styles:
        out += encode_style(style)
    out += bytes([len(shapes)])
    for _, points in shapes:
        out += encode_path(points)
    out += bytes([len(shapes)])
    for index, (style, _) in enumerate(shapes):
        out += bytes([SHAPE_PATH_SOURCE, style, 1, index, 0])
    return out


def svg(styles, shapes):
    lines = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" '
             'width="256" height="256">', '<defs>']
    for index, style in enumerate(styles):
        if style["kind"] == "gradient":
            (o0, c0), (o1, c1) = style["stops"]
            lines.append(
                f'<linearGradient id="g{index}" gradientUnits="userSpaceOnUse"'
                f' x1="0" y1="{style["y0"]}" x2="0" y2="{style["y1"]}">'
                f'<stop offset="0" stop-color="rgb{c0[:3]}"/>'
                f'<stop offset="1" stop-color="rgb{c1[:3]}"/>'
                '</linearGradient>')
    lines.append('</defs>')
    for style_index, points in shapes:
        style = styles[style_index]
        if style["kind"] == "gradient":
            fill = f'url(#g{style_index})'
            opacity = 1
        else:
            fill = f'rgb{style["color"][:3]}'
            opacity = style["color"][3] / 255
        path = " ".join(f"{x:.2f},{y:.2f}" for x, y in points)
        lines.append(f'<polygon points="{path}" fill="{fill}" '
                     f'fill-opacity="{opacity:.2f}"/>')
    lines.append('</svg>')
    return "\n".join(lines)


def main():
    styles, shapes = build()
    data = encode(styles, shapes)
    hex_data = data.hex().upper()
    rows = [hex_data[i:i + 64] for i in range(0, len(hex_data), 64)]
    with open(sys.argv[1], "w") as rdef:
        rdef.write("// Generated by tools/make-icon.py; don't edit.\n")
        rdef.write("resource vector_icon {\n")
        for row in rows:
            rdef.write(f'\t$"{row}"\n')
        rdef.write("};\n")
    if len(sys.argv) > 2:
        with open(sys.argv[2], "w") as preview:
            preview.write(svg(styles, shapes))
    print(f"{len(data)} bytes of HVIF")


if __name__ == "__main__":
    main()
