#!/usr/bin/env python3
"""Generer pokeball_sprites.h: 18 Pokeball-sprites (Bulbapedia SV bag sprites) som
RGB565-farge + 8-bit alfa, slik at firmwaren kan skalere dem jevnt og tegne myke kanter.

  python3 tools/gen_pokeball_sprites.py <kilde-mappe> [ut-header] [storrelse]
  python3 tools/gen_pokeball_sprites.py --from-header <gammel-header> [ut-header]

Kilde-mappen skal inneholde Bag_<Navn>_Ball_SV_Sprite.png (160x160 RGBA); da beholdes
bildets egen myke alfa. --from-header gjenbruker 48x48-dataene i en eldre header
(chroma-key 0xF81F, harde kanter) og gir kantene ny, antialiasert alfa ut fra ballens sirkel.
"""
import os
import re
import sys

from PIL import Image

SIZE = 48
KEY = 0xF81F
MARGIN = 1  # px luft rundt ballen i ruten

BALLS = [  # rekkefolge = enum BallType
    ("BALL_POKE", "Poke"), ("BALL_GREAT", "Great"), ("BALL_ULTRA", "Ultra"),
    ("BALL_MASTER", "Master"), ("BALL_FAST", "Fast"), ("BALL_LEVEL", "Level"),
    ("BALL_HEAVY", "Heavy"), ("BALL_MOON", "Moon"), ("BALL_FRIEND", "Friend"),
    ("BALL_LOVE", "Love"), ("BALL_NET", "Net"), ("BALL_NEST", "Nest"),
    ("BALL_REPEAT", "Repeat"), ("BALL_TIMER", "Timer"), ("BALL_DIVE", "Dive"),
    ("BALL_LUXURY", "Luxury"), ("BALL_DUSK", "Dusk"), ("BALL_QUICK", "Quick"),
]


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def from565(c):
    r = (c >> 11) & 31
    g = (c >> 5) & 63
    b = c & 31
    return ((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2))


def unpremul(r, g, b, a):
    if a == 0:
        return 0, 0, 0
    return (min(255, r * 255 // a), min(255, g * 255 // a), min(255, b * 255 // a))


def convert_png(path, size):
    """PNG -> (farger, alfa). Beholder kildebildets myke kant."""
    im = Image.open(path).convert("RGBA")
    im = im.crop(im.getchannel("A").point(lambda v: 255 if v >= 8 else 0).getbbox())
    inner = size - 2 * MARGIN
    w, h = im.size
    sc = inner / max(w, h)
    nw, nh = max(1, round(w * sc)), max(1, round(h * sc))
    pm = im.convert("RGBa").resize((nw, nh), Image.LANCZOS)  # premultiplisert: ingen farge-halo
    canvas = Image.new("RGBa", (size, size), (0, 0, 0, 0))
    canvas.paste(pm, ((size - nw) // 2, (size - nh) // 2))
    px = canvas.load()
    cols, alph = [], []
    for y in range(size):
        for x in range(size):
            r, g, b, a = px[x, y]
            cols.append(rgb565(*unpremul(r, g, b, a)) if a else 0)
            alph.append(a)
    return cols, alph


def disc_coverage(x, y, cx, cy, r, n=8):
    inside = 0
    for j in range(n):
        for i in range(n):
            dx = x + (i + 0.5) / n - cx
            dy = y + (j + 0.5) / n - cy
            if dx * dx + dy * dy <= r * r:
                inside += 1
    return inside * 255 // (n * n)


def convert_keyed(vals, size):
    """Gammel chroma-key-sprite -> (farger, alfa) med antialiasert sirkelkant."""
    op = [c != KEY for c in vals]
    xs = [k % size for k in range(size * size) if op[k]]
    ys = [k // size for k in range(size * size) if op[k]]
    cx = (min(xs) + max(xs) + 1) / 2
    cy = (min(ys) + max(ys) + 1) / 2
    r = max(max(xs) - min(xs) + 1, max(ys) - min(ys) + 1) / 2

    def opaque(x, y):
        return 0 <= x < size and 0 <= y < size and op[y * size + x]

    cols, alph = [], []
    for y in range(size):
        for x in range(size):
            k = y * size + x
            nb = [(x + dx, y + dy) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1),
                                                    (1, 1), (1, -1), (-1, 1), (-1, -1))]
            edge = any(opaque(*p) != op[k] for p in nb)
            if op[k]:
                a = disc_coverage(x, y, cx, cy, r) if edge else 255
                cols.append(vals[k] if a else 0)
                alph.append(max(a, 0))
            elif edge:
                a = disc_coverage(x, y, cx, cy, r)
                src = [from565(vals[p[1] * size + p[0]]) for p in nb if opaque(*p)]
                avg = tuple(sum(c[i] for c in src) // len(src) for i in range(3))
                cols.append(rgb565(*avg) if a else 0)
                alph.append(a)
            else:
                cols.append(0)
                alph.append(0)
    return cols, alph


def load_from_header(path):
    src = open(path).read()
    size = int(re.search(r"BALL_SPRITE_SIZE (\d+)", src).group(1))
    out = {}
    for name, body in re.findall(r"BALL_SPRITE_(\w+)\[\d+\] PROGMEM = \{(.*?)\};", src, re.S):
        out[name] = [int(x, 16) for x in re.findall(r"0x[0-9A-Fa-f]{4}", body)]
    if "BALL_ALPHA_" in src:
        sys.exit("header har allerede alfa; bruk PNG-kildene for a regenerere")
    return size, out


DRAW_CODE = r"""
// Tegn Pokeball-sprite sentrert i (cx, cy) som size x size piksler rett i et RGB565-
// framebuffer. Hver malpiksel er snittet av 4x4 delprover (premultiplisert alfa),
// sa nedskalering blir jevn og kantene myke mot det som allerede ligger under.
static inline void drawBallSpriteFB(uint16_t *fb, int fbW, int fbH, uint8_t ballType,
                                    int cx, int cy, int size) {
  if (!fb || size <= 0) return;
  if (ballType >= 18) ballType = 0;
  const uint16_t *col = BALL_SPRITES[ballType];
  const uint8_t *alp = BALL_ALPHAS[ballType];
  const int S = BALL_SPRITE_SIZE;
  const int SUB = 4;
  const int x0 = cx - size / 2, y0 = cy - size / 2;
  // kildeindeks for hver delprove langs en akse (samme for x og y)
  int16_t idx[SUB * 160];
  if (size > 160) return;
  for (int i = 0; i < size * SUB; i++) {
    int s = ((2 * i + 1) * S) / (2 * size * SUB);
    idx[i] = (int16_t)(s < S ? s : S - 1);
  }
  for (int y = 0; y < size; y++) {
    int py = y0 + y;
    if (py < 0 || py >= fbH) continue;
    uint16_t *row = fb + py * fbW;
    for (int x = 0; x < size; x++) {
      int px = x0 + x;
      if (px < 0 || px >= fbW) continue;
      uint32_t ar = 0, ag = 0, ab = 0, aa = 0;
      for (int j = 0; j < SUB; j++) {
        int base = idx[y * SUB + j] * S;
        for (int i = 0; i < SUB; i++) {
          int k = base + idx[x * SUB + i];
          uint32_t a = pgm_read_byte(&alp[k]);
          if (!a) continue;
          uint16_t c = pgm_read_word(&col[k]);
          ar += a * (c >> 11);
          ag += a * ((c >> 5) & 0x3F);
          ab += a * (c & 0x1F);
          aa += a;
        }
      }
      if (!aa) continue;
      const uint32_t N = SUB * SUB * 255;  // full dekning
      uint16_t d = row[px];
      uint32_t inv = N - aa;
      uint32_t r = (ar + inv * (d >> 11) + N / 2) / N;
      uint32_t g = (ag + inv * ((d >> 5) & 0x3F) + N / 2) / N;
      uint32_t b = (ab + inv * (d & 0x1F) + N / 2) / N;
      row[px] = (uint16_t)((r << 11) | (g << 5) | b);
    }
  }
}

// GFX = Arduino_Canvas (eller noe annet med getFramebuffer()/width()/height()).
template <typename GFX>
static inline void drawBallSprite(GFX *g, uint8_t ballType, int cx, int cy, int size) {
  drawBallSpriteFB(g->getFramebuffer(), g->width(), g->height(), ballType, cx, cy, size);
}
"""


def write_header(dst, size, sprites, source_note):
    L = [
        "// AUTOGENERERT av tools/gen_pokeball_sprites.py - ikke rediger for hand.",
        "// Kilde: Bulbapedia, Scarlet/Violet bag sprites (Bag_<Ball>_Ball_SV_Sprite.png).",
        "// " + source_note,
        "#pragma once",
        "#include <stdint.h>",
        "#ifdef ARDUINO",
        "#include <pgmspace.h>",
        "#else",
        "#ifndef PROGMEM",
        "#define PROGMEM",
        "#endif",
        "#ifndef pgm_read_word",
        "#define pgm_read_word(p) (*(const uint16_t *)(p))",
        "#endif",
        "#ifndef pgm_read_byte",
        "#define pgm_read_byte(p) (*(const uint8_t *)(p))",
        "#endif",
        "#endif",
        "",
        "#define BALL_SPRITE_SIZE %d" % size,
        "",
    ]
    for enum_name, nm in BALLS:
        cols, alph = sprites[nm]
        U = nm.upper()
        L.append("// %s" % enum_name)
        L.append("static const uint16_t BALL_SPRITE_%s[%d] PROGMEM = {" % (U, size * size))
        for y in range(size):
            L.append("  " + ",".join("0x%04X" % c for c in cols[y * size:(y + 1) * size]) + ",")
        L.append("};")
        L.append("static const uint8_t BALL_ALPHA_%s[%d] PROGMEM = {" % (U, size * size))
        for y in range(size):
            L.append("  " + ",".join("%d" % a for a in alph[y * size:(y + 1) * size]) + ",")
        L.append("};")
        L.append("")
    for kind, pref in (("uint16_t", "SPRITE"), ("uint8_t", "ALPHA")):
        L.append("static const %s *const BALL_%sS[18] = {" % (kind, pref))
        for i in range(0, 18, 3):
            L.append("  " + " ".join("BALL_%s_%s," % (pref, BALLS[j][1].upper()) for j in range(i, i + 3)))
        L.append("};")
        L.append("")
    L.append(DRAW_CODE)
    open(dst, "w").write("\n".join(L))


def main():
    args = sys.argv[1:]
    if args and args[0] == "--from-header":
        size, old = load_from_header(args[1])
        dst = args[2] if len(args) > 2 else "pokeball_sprites.h"
        sprites = {nm: convert_keyed(old[nm.upper()], size) for _, nm in BALLS}
        note = "Laget med --from-header: 48x48-data med antialiasert sirkelkant."
    else:
        src = args[0]
        dst = args[1] if len(args) > 1 else "pokeball_sprites.h"
        size = int(args[2]) if len(args) > 2 else SIZE
        sprites = {nm: convert_png(os.path.join(src, "Bag_%s_Ball_SV_Sprite.png" % nm), size)
                   for _, nm in BALLS}
        note = "Laget fra PNG-kildene (myk alfa fra bildet)."
    write_header(dst, size, sprites, note)
    print("wrote", dst, "size", size)


if __name__ == "__main__":
    main()
