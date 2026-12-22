# launcher_art.py <assets dir> <out dir>: the TV launcher's pictures for LisaIPTV from the app's logo, each with the app's
# name in it (the launcher shows a name of its own only in some places): icon.png (80), largeIcon.png (130), bgImage.png
# (1920x1080: the splash backdrop, the logo in a circle, the name) and imageForRecents.png (400x350, transparent)
import sys
from PIL import Image, ImageDraw, ImageFont
a, out = sys.argv[1], sys.argv[2]
NAME, CREAM = "LisaIPTV", (251, 243, 236, 255)
logo = Image.open(f"{a}/logo.png").convert("RGBA")
def font(px):
    import glob
    f = ImageFont.truetype(sorted(glob.glob(f"{a}/fonts/Inter*.ttf"))[0], px)
    try: f.set_variation_by_axes([32, 800] if len(f.get_variation_axes()) > 1 else [800])
    except OSError: pass
    return f
def fit(width):
    px = 8
    while font(px + 1).getlength(NAME) <= width: px += 1
    return font(px)
def mask(size, radius):
    m = Image.new("L", (size * 4, size * 4), 0); ImageDraw.Draw(m).rounded_rectangle((0, 0, size * 4 - 1, size * 4 - 1), radius * 4, fill=255); return m.resize((size, size), Image.LANCZOS)
def tile(size):  # drawn at 8 times its size: the cat, a shade rising from the bottom edge, the name on it
    s = size * 8; im = logo.resize((s, s), Image.LANCZOS); im = Image.alpha_composite(Image.new("RGBA", (s, s), (0, 0, 0, 255)), im)
    sh = Image.new("L", (1, s)); [sh.putpixel((0, y), int(235 * min(1, max(0, (y / s - 0.5) / 0.26)))) for y in range(s)]
    im.paste((13, 11, 10, 255), (0, 0), sh.resize((s, s)))
    ImageDraw.Draw(im).text((s / 2, s * 0.865), NAME, font=fit(s * 0.86), fill=CREAM, anchor="mm")
    im = im.resize((size, size), Image.LANCZOS); im.putalpha(mask(size, round(size * 0.18))); return im
tile(80).save(f"{out}/icon.png", optimize=True); tile(130).save(f"{out}/largeIcon.png", optimize=True)
def disc(size): im = logo.resize((size, size), Image.LANCZOS); base = Image.new("RGBA", (size, size), (0, 0, 0, 255)); base.alpha_composite(im); base.putalpha(mask(size, size // 2)); return base
bg = Image.open(f"{a}/splashbg.jpg").convert("RGB").resize((1920, 1080), Image.LANCZOS).convert("RGBA")
bg.alpha_composite(disc(460), (730, 220)); ImageDraw.Draw(bg).text((960, 790), NAME, font=fit(460), fill=CREAM, anchor="mm")
bg.convert("RGB").save(f"{out}/bgImage.png", optimize=True)
r = Image.new("RGBA", (400, 350), (0, 0, 0, 0)); r.alpha_composite(disc(240), (80, 20)); ImageDraw.Draw(r).text((200, 305), NAME, font=fit(230), fill=CREAM, anchor="mm")
r.save(f"{out}/imageForRecents.png", optimize=True)
print("ok")
