# Draws the mod-page art: python tools/make_modpage_images.py <repo folder>
# docs/modpage/banner.png (1280x720), icon.png (256x256), gallery-*.png (1280x720). Needs Pillow and Windows fonts.
# The minimaps are illustrations, not game screenshots.
import math
import random
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

root = sys.argv[1]
out = root + '/docs/modpage/'
PURPLE, MAGENTA, ORANGE = (0x8a, 0x24, 0x8f), (0xc9, 0x34, 0x9b), (0xf7, 0x8f, 0x5a)
RED, BLUE = (0xff, 0x3b, 0x3b), (0x2f, 0x7b, 0xff)
BOLD, REG = 'C:/Windows/Fonts/segoeuib.ttf', 'C:/Windows/Fonts/segoeui.ttf'
S = 3  # supersampling for smooth edges


def font(path, size):
    return ImageFont.truetype(path, size * S)


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def gradient(w, h):
    img = Image.new('RGB', (w, h))
    d = ImageDraw.Draw(img)
    for x in range(w):
        t = x / (w - 1) * 2
        d.line([(x, 0), (x, h)], fill=lerp(PURPLE, MAGENTA, t) if t < 1 else lerp(MAGENTA, ORANGE, t - 1))
    return img.convert('RGBA')


def shadow(canvas, box, radius, blur, alpha=110, ellipse=False):
    layer = Image.new('RGBA', canvas.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    x0, y0, x1, y1 = box
    off = blur // 3
    shape = [x0, y0 + off, x1, y1 + off]
    (d.ellipse if ellipse else lambda b, fill: d.rounded_rectangle(b, radius, fill=fill))(shape, fill=(0, 0, 0, alpha))
    canvas.alpha_composite(layer.filter(ImageFilter.GaussianBlur(blur)))


def dot(d, x, y, r, colour):
    d.ellipse([x - r - 3 * S, y - r - 3 * S, x + r + 3 * S, y + r + 3 * S], fill=(255, 255, 255))
    d.ellipse([x - r, y - r, x + r, y + r], fill=colour)


def minimap(size, cops, seed=7):
    """A round GTA-style minimap: dark land, water, a road grid, the player arrow in the middle.
    cops: list of (dx, dy, big, colour) relative to the centre, in 0..1 of the radius."""
    n = size * S
    img = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    m = Image.new('RGBA', (n, n), (0x2b, 0x30, 0x38, 255))
    d = ImageDraw.Draw(m)
    rnd = random.Random(seed)
    d.polygon([(0, n * 0.72), (n * 0.35, n * 0.8), (n * 0.55, n), (0, n)], fill=(0x1d, 0x3b, 0x55))  # bay
    for _ in range(26):  # blocks
        x, y = rnd.uniform(0, n), rnd.uniform(0, n * 0.75)
        w, h = rnd.uniform(n * 0.05, n * 0.14), rnd.uniform(n * 0.05, n * 0.12)
        d.rectangle([x, y, x + w, y + h], fill=(0x35, 0x3b, 0x44))
    road = (0x5a, 0x61, 0x6b)
    for i in range(1, 6):
        d.line([(i * n / 6 + n * 0.02 * (i % 2), 0), (i * n / 6 - n * 0.03, n)], fill=road, width=int(n * 0.018))
        d.line([(0, i * n / 6), (n, i * n / 6 + n * 0.04 * (i % 3 - 1))], fill=road, width=int(n * 0.014))
    d.line([(0, n * 0.95), (n, n * 0.25)], fill=(0x75, 0x7c, 0x86), width=int(n * 0.03))  # highway
    c = n / 2
    for dx, dy, big, colour in cops:
        r = n * (0.034 if big else 0.024)
        dot(d, c + dx * c * 0.9, c + dy * c * 0.9, r, colour)
    a = n * 0.055  # player arrow
    d.polygon([(c, c - a), (c + a * 0.7, c + a * 0.75), (c, c + a * 0.35), (c - a * 0.7, c + a * 0.75)], fill=(255, 255, 255))
    mask = Image.new('L', (n, n), 0)
    ImageDraw.Draw(mask).ellipse([0, 0, n - 1, n - 1], fill=255)
    img.paste(m, (0, 0), mask)
    ring = ImageDraw.Draw(img)
    ring.ellipse([0, 0, n - 1, n - 1], outline=(255, 255, 255, 235), width=int(n * 0.018))
    return img


def place_map(canvas, mm, x, y):
    w = mm.size[0] // S
    shadow(canvas, (x, y, x + w, y + w), 0, 28, ellipse=True)
    canvas.alpha_composite(mm.resize((w, w), Image.LANCZOS), (x, y))


def text(canvas, xy, s, f, fill=(255, 255, 255), anchor='la'):
    big = Image.new('RGBA', (canvas.size[0] * S, canvas.size[1] * S), (0, 0, 0, 0))
    ImageDraw.Draw(big).text((xy[0] * S, xy[1] * S), s, font=f, fill=fill, anchor=anchor)
    canvas.alpha_composite(big.resize(canvas.size, Image.LANCZOS))


STREET = [(0.42, -0.35, False, RED), (-0.5, 0.15, False, BLUE), (0.18, 0.5, True, RED), (-0.15, -0.6, False, BLUE),
          (0.62, 0.22, False, RED)]


def banner():
    c = gradient(1280, 720)
    text(c, (90, 175), 'VI-CopBlips', font(BOLD, 104))
    text(c, (96, 330), 'Police back on your GTA VI minimap', font(REG, 38))
    for i, line in enumerate(['Red and blue flashing cop dots', 'One bigger dot per police car',
                              'One file, with or without VISE']):
        y = 410 + i * 58
        d = ImageDraw.Draw(c)
        d.ellipse([106, y + 18, 120, y + 32], fill=(255, 255, 255))
        text(c, (136, y), line, font(REG, 32))
    place_map(c, minimap(400, STREET), 800, 160)
    c.convert('RGB').save(out + 'banner.png')


def icon():
    n = 256
    c = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    bg = gradient(n, n)
    mask = Image.new('L', (n, n), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, n - 1, n - 1], 46, fill=255)
    c.paste(bg, (0, 0), mask)
    mm = minimap(200, [(0.45, -0.3, True, RED), (-0.42, 0.32, True, BLUE)], seed=3)
    c.alpha_composite(mm.resize((200, 200), Image.LANCZOS), (28, 28))
    c.save(out + 'icon.png')


def caption(c, title, sub):
    text(c, (640, 70), title, font(BOLD, 56), anchor='ma')
    text(c, (640, 150), sub, font(REG, 28), fill=(255, 255, 255, 230), anchor='ma')


def gallery_minimap():
    c = gradient(1280, 720)
    caption(c, 'Cops on your minimap', 'Every officer within 200 m gets a dot that follows them')
    place_map(c, minimap(470, STREET), 405, 215)
    c.convert('RGB').save(out + 'gallery-1-minimap.png')


def gallery_vehicles():
    c = gradient(1280, 720)
    caption(c, 'One bigger dot per police car', 'Cops in the same car share a dot. When they get out, each gets their own')
    place_map(c, minimap(400, [(0.35, -0.3, True, RED)], seed=11), 170, 245)
    place_map(c, minimap(400, [(0.28, -0.36, False, RED), (0.44, -0.22, False, RED)], seed=11), 710, 245)
    text(c, (370, 668), 'In the car', font(BOLD, 28), anchor='ma')
    text(c, (910, 668), 'On foot', font(BOLD, 28), anchor='ma')
    d = ImageDraw.Draw(c)
    d.polygon([(610, 430), (660, 445), (610, 460)], fill=(255, 255, 255))
    d.line([(588, 445), (615, 445)], fill=(255, 255, 255), width=8)
    c.convert('RGB').save(out + 'gallery-2-vehicles.png')


def gallery_flash():
    c = gradient(1280, 720)
    caption(c, 'Red and blue, like GTA V', 'The dots switch colour every half second')
    cops = [(0.4, -0.3, False), (-0.45, 0.2, False), (0.15, 0.5, True)]
    place_map(c, minimap(400, [(x, y, b, RED) for x, y, b in cops], seed=5), 170, 225)
    place_map(c, minimap(400, [(x, y, b, BLUE) for x, y, b in cops], seed=5), 710, 225)
    d = ImageDraw.Draw(c)
    d.polygon([(610, 410), (660, 425), (610, 440)], fill=(255, 255, 255))
    d.line([(588, 425), (615, 425)], fill=(255, 255, 255), width=8)
    c.convert('RGB').save(out + 'gallery-3-flash.png')


def gallery_install():
    c = gradient(1280, 720)
    caption(c, 'With or without VISE', 'Pick the one file that matches your setup. Never both')
    d = ImageDraw.Draw(c)
    for i, (who, name, folder) in enumerate([('Without VISE', 'VI-CopBlips.dll', 'mods'),
                                             ('With VISE', 'VI-CopBlips.asi', 'plugins')]):
        x = 150 + i * 520
        box = (x, 250, x + 460, 610)
        shadow(c, box, 28, 24)
        d.rounded_rectangle(box, 28, fill=(0x1d, 0x0a, 0x33, 235))
        text(c, (x + 230, 290), who, font(BOLD, 36), anchor='ma')
        d.rounded_rectangle((x + 50, 370, x + 410, 450), 18, fill=(0x2b, 0x30, 0x38))
        text(c, (x + 230, 393), name, font(BOLD, 30), fill=(RED, BLUE)[i], anchor='ma')
        text(c, (x + 230, 485), "goes in your runner's", font(REG, 26), fill=(255, 255, 255, 210), anchor='ma')
        text(c, (x + 230, 525), folder + ' folder', font(BOLD, 30), anchor='ma')
    c.convert('RGB').save(out + 'gallery-4-install.png')


for f in (banner, icon, gallery_minimap, gallery_vehicles, gallery_flash, gallery_install):
    f()
print('done')
