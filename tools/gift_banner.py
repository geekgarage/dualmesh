# SPDX-License-Identifier: MIT
# Makes the banner for the project's Amazon gift list (hardware for developing the firmware), in the style of the boot logo (black background,
# the logo, "DualMesh" and "MeshCore + Meshtastic" in their colors): 3000x600 (Amazon list cover, 5:1, at least 1500x300), 1500x500 (3:1) and
# 1000x1000 (square). Requires Pillow (e.g. C:\Claude\tools\mapvenv). Usage: python tools/gift_banner.py
# Fonts: Montserrat (OFL, fonts/montserrat). Logo: assets/logo/png.
import os

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "assets", "social")
S = 2  # draw at double size and scale down (nicer edges)

BG = (0, 0, 0)  # the boot logo's background
FG, MUTED, DIM = (226, 230, 233), (150, 160, 166), (110, 120, 126)
BLUE, GREEN = (56, 189, 248), (74, 222, 128)  # MeshCore, Meshtastic (as the boot screen)

TITLE = "DualMesh"
HEAD = "Hardware for developing DualMesh"
SUB = "Devices from this list are used to develop and test the firmware and add support for them."
FOOT = "MeshCore and Meshtastic with one radio · open source (MIT)"


def font(name, size):
    return ImageFont.truetype(os.path.join(ROOT, "fonts", "montserrat", name), size * S)


def logo(size):
    im = Image.open(os.path.join(ROOT, "assets", "logo", "png", "dualmesh-logo-dark-1024.png")).convert("RGBA")
    return im.resize((size, size), Image.LANCZOS)


def nets_line(d, x, y, f, center=False):
    """'MeshCore  +  Meshtastic' in the two colors (as under the logo on the boot screen)."""
    parts = [("MeshCore", BLUE), ("  +  ", MUTED), ("Meshtastic", GREEN)]
    w = sum(d.textlength(t, font=f) for t, _ in parts)
    if center:
        x -= w / 2
    for t, c in parts:
        d.text((x, y), t, font=f, fill=c)
        x += d.textlength(t, font=f)


def wrap(d, text, f, width):
    words, lines, cur = text.split(), [], ""
    for w in words:
        t = (cur + " " + w).strip()
        if d.textlength(t, font=f) <= width or not cur:
            cur = t
        else:
            lines.append(cur)
            cur = w
    if cur:
        lines.append(cur)
    return lines


def wide(path, W=1500, H=500):
    im = Image.new("RGB", (W * S, H * S), BG)
    d = ImageDraw.Draw(im)
    ls = int(H * 0.72) * S
    lx, ly = int(W * 0.07) * S, (H * S - ls) // 2
    im.paste(lg := logo(ls), (lx, ly), lg)
    x = lx + ls + int(W * 0.04) * S
    tw = W * S - x - int(W * 0.06) * S
    f_t, f_n = font("Montserrat-SemiBold.ttf", 78), font("Montserrat-Medium.ttf", 30)
    f_h, f_s, f_f = font("Montserrat-SemiBold.ttf", 40), font("Montserrat-Medium.ttf", 24), font("Montserrat-Medium.ttf", 19)
    y = int(H * 0.15) * S
    d.text((x, y), TITLE, font=f_t, fill=FG)
    y += int(96 * S)
    nets_line(d, x + 4 * S, y, f_n)
    y += int(70 * S)
    for line in wrap(d, HEAD, f_h, tw):
        d.text((x, y), line, font=f_h, fill=FG)
        y += int(50 * S)
    y += int(6 * S)
    for line in wrap(d, SUB, f_s, tw):
        d.text((x, y), line, font=f_s, fill=MUTED)
        y += int(32 * S)
    d.text((x, H * S - int(H * 0.11) * S), FOOT, font=f_f, fill=DIM)
    im.resize((W, H), Image.LANCZOS).save(path)


def square(path, N=1000):
    im = Image.new("RGB", (N * S, N * S), BG)
    d = ImageDraw.Draw(im)
    ls = int(N * 0.40) * S
    im.paste(lg := logo(ls), ((N * S - ls) // 2, int(N * 0.07) * S), lg)
    cx = N * S // 2
    f_t, f_n = font("Montserrat-SemiBold.ttf", 86), font("Montserrat-Medium.ttf", 34)
    f_h, f_s, f_f = font("Montserrat-SemiBold.ttf", 42), font("Montserrat-Medium.ttf", 24), font("Montserrat-Medium.ttf", 20)
    y = int(N * 0.07) * S + ls + int(22 * S)
    d.text((cx, y), TITLE, font=f_t, fill=FG, anchor="mt")
    y += int(104 * S)
    nets_line(d, cx, y, f_n, center=True)
    y += int(80 * S)
    for line in wrap(d, HEAD, f_h, int(N * 0.86) * S):
        d.text((cx, y), line, font=f_h, fill=FG, anchor="mt")
        y += int(54 * S)
    y += int(8 * S)
    for line in wrap(d, SUB, f_s, int(N * 0.94) * S):
        d.text((cx, y), line, font=f_s, fill=MUTED, anchor="mt")
        y += int(34 * S)
    d.text((cx, N * S - int(N * 0.06) * S), FOOT, font=f_f, fill=DIM, anchor="mb")
    im.resize((N, N), Image.LANCZOS).save(path)


def cover(path, W=1500, H=300, OUT_SCALE=2):
    """Amazon list cover: at least 1500x300 (5:1). Logo left, name + networks in the middle, the text
    about the list on the right. Saved at OUT_SCALE x the size (3000x600), so it stays sharp."""
    im = Image.new("RGB", (W * S, H * S), BG)
    d = ImageDraw.Draw(im)
    ls = int(H * 0.78) * S
    lx, ly = int(W * 0.04) * S, (H * S - ls) // 2
    im.paste(lg := logo(ls), (lx, ly), lg)
    f_t, f_n = font("Montserrat-SemiBold.ttf", 66), font("Montserrat-Medium.ttf", 25)
    f_h, f_s, f_f = font("Montserrat-SemiBold.ttf", 31), font("Montserrat-Medium.ttf", 19), font("Montserrat-Medium.ttf", 15)
    # Name block, vertically centered next to the logo.
    x1 = lx + ls + int(W * 0.025) * S
    th = int(66 * 1.0 * S) + int(14 * S) + int(25 * S)
    y = (H * S - th) // 2 - int(8 * S)
    d.text((x1, y), TITLE, font=f_t, fill=FG)
    nets_line(d, x1 + 3 * S, y + int(84 * S), f_n)
    # A thin divider, then the list text.
    x2 = x1 + int(d.textlength(TITLE, font=f_t)) + int(W * 0.035) * S
    d.line([(x2, int(H * 0.22) * S), (x2, int(H * 0.78) * S)], fill=(40, 46, 50), width=2 * S)
    x3 = x2 + int(W * 0.035) * S
    tw = W * S - x3 - int(W * 0.04) * S
    head = wrap(d, HEAD, f_h, tw)
    sub = wrap(d, SUB, f_s, tw)
    bh = len(head) * int(40 * S) + int(8 * S) + len(sub) * int(27 * S) + int(14 * S) + int(18 * S)
    y = (H * S - bh) // 2
    for line in head:
        d.text((x3, y), line, font=f_h, fill=FG)
        y += int(40 * S)
    y += int(8 * S)
    for line in sub:
        d.text((x3, y), line, font=f_s, fill=MUTED)
        y += int(27 * S)
    y += int(14 * S)
    d.text((x3, y), FOOT, font=f_f, fill=DIM)
    im.resize((W * OUT_SCALE, H * OUT_SCALE), Image.LANCZOS).save(path)


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    cover(os.path.join(OUT, "dualmesh-gift-cover-3000x600.png"))
    wide(os.path.join(OUT, "dualmesh-gift-banner-1500x500.png"))
    square(os.path.join(OUT, "dualmesh-gift-banner-1000x1000.png"))
    print("written to", OUT)
