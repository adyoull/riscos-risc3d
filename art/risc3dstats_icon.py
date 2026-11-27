# !RISC3DStats's icon: the RISC3D cube (draw.py's), with a small dark
# monitor in front of its lower right showing a green graph and orange
# bars. Drawn at 8x and scaled down. Writes risc3dstats<size>.png.
# (Before 0.05: a plain dark screen with a graph, as !GPUTop.)
# Copyright (c) 2026 Andrew Youll. MIT licence (see LICENSE).
from PIL import Image, ImageDraw, ImageFilter, ImageChops
from draw import cube


def icon(size, ss=8):
    S = size * ss
    k = 0.866
    # the cube, up and to the left
    cx, cy, s = S * 0.42, S * 0.43, S * 0.37
    line = max(ss, int(S * 0.03))
    base = Image.new('RGB', (S, S), (0, 0, 0))
    cube(base, cx, cy, s, line=line, mesh=size >= 24, n=3 if size >= 48 else 2)
    alpha = Image.new('L', (S, S), 0)
    ad = ImageDraw.Draw(alpha)
    hexp = [(cx, cy - s), (cx + k * s, cy - s / 2), (cx + k * s, cy + s / 2), (cx, cy + s),
            (cx - k * s, cy + s / 2), (cx - k * s, cy - s / 2)]
    ad.polygon(hexp, fill=255)
    ad.line(hexp + [hexp[0], hexp[1]], fill=255, width=line, joint='curve')
    img = base.convert('RGBA')
    img.putalpha(alpha)

    # the monitor: a rounded dark panel with a shadow
    x0, y0, x1, y1 = S * 0.44, S * 0.53, S * 0.97, S * 0.93
    r = S * 0.07
    sh = Image.new('L', (S, S), 0)
    ImageDraw.Draw(sh).rounded_rectangle([x0 + S * 0.02, y0 + S * 0.03, x1 + S * 0.02, y1 + S * 0.03], radius=r, fill=140)
    sh = sh.filter(ImageFilter.GaussianBlur(S * 0.02))
    shadow = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    shadow.putalpha(sh)
    img = Image.alpha_composite(img, shadow)
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([x0, y0, x1, y1], radius=r, fill=(10, 18, 48, 255))	# the cube's outline colour
    m = S * 0.035
    gx0, gy0, gx1, gy1 = x0 + m, y0 + m, x1 - m, y1 - m
    d.rounded_rectangle([gx0, gy0, gx1, gy1], radius=r * 0.55, fill=(20, 32, 60, 255))
    w = max(1, int(S * 0.008))
    for kk in (1, 2, 3):
        y = gy0 + (gy1 - gy0) * kk / 4
        d.line([gx0 + w, y, gx1 - w, y], fill=(40, 60, 100, 255), width=w)
    # bars, orange
    bw = (gx1 - gx0) / 9
    for i, h in enumerate([0.35, 0.6, 0.45]):
        bx = gx0 + bw * (0.7 + i * 1.35)
        d.rectangle([bx, gy1 - (gy1 - gy0) * h, bx + bw, gy1 - w], fill=(245, 165, 36, 255))
    # the graph line, green, in the cube's light cyan's spirit
    pts = [(0.0, 0.75), (0.16, 0.55), (0.32, 0.65), (0.5, 0.3), (0.66, 0.42), (0.82, 0.15), (1.0, 0.25)]
    xy = [(gx0 + (gx1 - gx0) * (0.06 + 0.88 * a), gy0 + (gy1 - gy0) * (0.1 + 0.8 * b)) for a, b in pts]
    d.line(xy, fill=(61, 214, 140, 255), width=int(S * 0.045), joint='curve')
    return img.resize((size, size), Image.LANCZOS)


if __name__ == '__main__':
    for sz in (34, 68, 512):
        icon(sz).save('risc3dstats%d.png' % sz)
