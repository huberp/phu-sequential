"""Mondrian-style composition with a 3D extruded-tile effect."""
from PIL import Image, ImageDraw, ImageFilter
import numpy as np

S = 2                      # supersampling factor
W = H = 1600 * S
MARGIN = 55 * S
GAP = 20 * S               # black channel width between tiles

RED    = (216, 30, 35)
BLUE   = (26, 68, 178)
YELLOW = (250, 198, 20)
WHITE  = (245, 244, 238)
BLACK  = (14, 14, 16)

# (x0, y0, x1, y1, color, extrusion height in px @1x)  -- unit square layout
cells = [
    (0.00, 0.00, 0.30, 0.35, RED,    30),
    (0.00, 0.35, 0.30, 0.55, WHITE,  12),
    (0.00, 0.55, 0.15, 1.00, WHITE,  16),
    (0.15, 0.55, 0.30, 1.00, BLUE,   24),
    (0.30, 0.00, 0.78, 0.18, WHITE,  10),
    (0.78, 0.00, 1.00, 0.18, YELLOW, 18),
    (0.30, 0.18, 1.00, 0.35, WHITE,  14),
    (0.30, 0.35, 0.66, 0.62, RED,    26),
    (0.66, 0.35, 1.00, 0.62, WHITE,  12),
    (0.30, 0.62, 1.00, 0.82, WHITE,  18),
    (0.30, 0.82, 0.55, 1.00, YELLOW, 14),
    (0.55, 0.82, 0.74, 1.00, BLACK,   0),
    (0.74, 0.82, 1.00, 1.00, WHITE,  22),
]

def scale(v):
    return int(MARGIN + v * (W - 2 * MARGIN))

def darken(c, f):
    return tuple(max(0, int(round(ch * f))) for ch in c)

def lighten(c, f):
    return tuple(min(255, int(round(ch * f))) for ch in c)

# --- background -------------------------------------------------------------
bg = Image.new("RGB", (W, H), (17, 17, 19))
draw = ImageDraw.Draw(bg)

ao_layer = Image.new("L", (W, H), 0)        # ambient occlusion silhouettes
sh_layer = Image.new("L", (W, H), 0)        # drop-shadow silhouettes
ao_draw = ImageDraw.Draw(ao_layer)
sh_draw = ImageDraw.Draw(sh_layer)

tiles = []  # (rect, color, e) in pixel coords
for x0, y0, x1, y1, col, e in cells:
    r = (scale(x0) + GAP // 2, scale(y0) + GAP // 2,
         scale(x1) - GAP // 2, scale(y1) - GAP // 2)
    tiles.append((r, col, e * S))
tiles.sort(key=lambda t: (t[0][1], t[0][0]))

for r, col, e in tiles:
    if col == BLACK:
        continue
    pad = 4 * S
    ao_draw.rectangle([r[0] - pad, r[1] - pad, r[2] + pad, r[3] + pad], fill=80)
    off = int(e * 0.75)
    sh_draw.rectangle([r[0] + off, r[1] + off, r[2] + off, r[3] + off], fill=115)

ao_layer = ao_layer.filter(ImageFilter.GaussianBlur(6 * S))
sh_layer = sh_layer.filter(ImageFilter.GaussianBlur(11 * S))

black = Image.new("RGB", (W, H), (0, 0, 0))
bg = Image.composite(black, bg, ao_layer.point(lambda p: p * 55 // 100))
bg = Image.composite(black, bg, sh_layer)
draw = ImageDraw.Draw(bg)

# --- tiles ------------------------------------------------------------------
def top_face_img(w, h, col):
    """Top face with a soft top-left light gradient."""
    xs = np.linspace(0, 1, w, dtype=np.float32)
    ys = np.linspace(0, 1, h, dtype=np.float32)
    t = (xs[None, :] + ys[:, None]) / 2.0
    f = (1.10 - 0.16 * t)[..., None]
    base = np.array(col, dtype=np.float32)[None, None, :]
    arr = np.clip(base * f, 0, 255).astype(np.uint8)
    return Image.fromarray(arr, "RGB")

for r, col, e in tiles:
    x0, y0, x1, y1 = r
    if col == BLACK:
        draw.rectangle(r, fill=(8, 8, 10))
        draw.line([x0, y1 - 1, x1, y1 - 1], fill=(70, 70, 76), width=2 * S)
        draw.line([x1 - 2 * S, y0, x1 - 2 * S, y1], fill=(52, 52, 58), width=2 * S)
        continue

    tx0, ty0, tx1, ty1 = x0 - e, y0 - e, x1 - e, y1 - e  # top face rect

    draw.polygon([(x1, y0), (x1, y1), (tx1, ty1), (tx1, ty0)],
                 fill=darken(col, 0.60))                    # right side
    draw.polygon([(x0, y1), (x1, y1), (tx1, ty1), (tx0, ty1)],
                 fill=darken(col, 0.42))                    # bottom side

    w, h = tx1 - tx0, ty1 - ty0
    bg.paste(top_face_img(w, h, col), (tx0, ty0))

    lw = 2 * S
    draw.line([tx0, ty0, tx1, ty0], fill=lighten(col, 1.30), width=lw)   # top edge light
    draw.line([tx0, ty0, tx0, ty1], fill=lighten(col, 1.18), width=lw)   # left edge light
    draw.line([tx1, ty0, tx1, ty1], fill=darken(col, 0.52), width=lw)    # crease right
    draw.line([tx0, ty1, tx1, ty1], fill=darken(col, 0.40), width=lw)    # crease bottom

# --- finish -----------------------------------------------------------------
final = bg.resize((W // S, H // S), Image.LANCZOS)

arr = np.asarray(final, dtype=np.float32)
hh, ww = arr.shape[:2]
ys = np.linspace(-1, 1, hh, dtype=np.float32)[:, None]
xs = np.linspace(-1, 1, ww, dtype=np.float32)[None, :]
rad = np.sqrt(xs ** 2 + ys ** 2) / np.sqrt(2)
vig = (1.0 - 0.10 * rad ** 2)[..., None]
final = Image.fromarray(np.clip(arr * vig, 0, 255).astype(np.uint8), "RGB")

final.save("/workspace/mondrian_3d.png")
print("saved /workspace/mondrian_3d.png", final.size)
