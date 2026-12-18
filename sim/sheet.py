"""Puts the rendered .pbm screens side by side in one PNG, 3x size."""
import sys
from pathlib import Path

from PIL import Image, ImageDraw

SCALE, PAD, COLS = 3, 16, 4
LIT = (242, 246, 255)


def main(src: str, dst: str) -> None:
    files = sorted(Path(src).glob("*.pbm"))
    w, h = 128 * SCALE, 64 * SCALE
    rows = (len(files) + COLS - 1) // COLS
    sheet = Image.new("RGB", (COLS * (w + PAD) + PAD, rows * (h + PAD + 18) + PAD), (17, 18, 20))
    draw = ImageDraw.Draw(sheet)
    for i, f in enumerate(files):
        bits = [line for line in f.read_text().splitlines()[2:]]
        img = Image.new("RGB", (128, 64))
        for y, line in enumerate(bits):
            for x, ch in enumerate(line):
                if ch == "1":
                    img.putpixel((x, y), LIT)
        x0 = PAD + (i % COLS) * (w + PAD)
        y0 = PAD + (i // COLS) * (h + PAD + 18)
        sheet.paste(img.resize((w, h), Image.NEAREST), (x0, y0))
        draw.text((x0, y0 + h + 3), f.stem, fill=(180, 183, 190))
    sheet.save(dst)
    print("wrote", dst)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
