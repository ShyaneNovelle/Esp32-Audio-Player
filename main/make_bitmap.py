import sys
from PIL import Image

src, dst = sys.argv[1], sys.argv[2]
invert = "--invert" in sys.argv

img = Image.open(src).convert("RGBA")
bg = Image.new("RGBA", img.size, (255, 255, 255, 255))
img = Image.alpha_composite(bg, img).convert("L").resize((32, 32), Image.LANCZOS)

out = bytearray()
for y in range(32):
    for x0 in range(0, 32, 8):
        byte = 0
        for bit in range(8):
            lit = img.getpixel((x0 + bit, y)) > 127
            if invert:
                lit = not lit
            if lit:
                byte |= 0x80 >> bit
        out.append(byte)

with open(dst, "wb") as f:
    f.write(out)
print(f"Wrote {len(out)} bytes")