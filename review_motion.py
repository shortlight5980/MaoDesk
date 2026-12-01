import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

from inspect_video import BASE, SOURCE, av


def grid(frames, filename, cols, cell_width, cell_height, crop=None):
    rows = math.ceil(len(frames) / cols)
    sheet = Image.new("RGB", (cols * cell_width, rows * (cell_height + 25)), "#eff2f4")
    pen = ImageDraw.Draw(sheet)
    font = ImageFont.truetype("C:/Windows/Fonts/consola.ttf", 16)
    for k, (n, image) in enumerate(frames):
        picture = image.crop(crop) if crop else image.copy()
        picture.thumbnail((cell_width - 4, cell_height), Image.Resampling.LANCZOS)
        px = k % cols * cell_width + (cell_width - picture.width) // 2
        py = k // cols * (cell_height + 25)
        sheet.paste(picture, (px, py))
        pen.text((px, py + cell_height + 2), f"{n/30:05.2f}s  f{n:04d}", font=font, fill="#222e35")
    sheet.save(BASE / filename, quality=91)


def samples():
    folders = BASE / "review"
    folders.mkdir(exist_ok=True)
    times = {}
    main = (0, 2.8, 5.7, 8.5, 12, 17, 24, 29.3, 33.8, 36.8, 40.6, 42.4)
    for t in main:
        times[round(t * 30)] = t
    series = []
    with SOURCE.open("rb") as file, av.open(file) as container:
        for n, frame in enumerate(container.decode(video=0)):
            if n % 15 != 0 and n not in times:
                continue
            picture = frame.to_image()
            if n in times:
                picture.save(folders / f"full-{n:04d}.png")
            if n % 15 == 0:
                series.append((n, picture))
            if len(series) == 15 or n == 1275:
                grid(series, f"review/sequence-{series[0][0]//15:02d}.jpg", 5, 265, 265,
                     (0, 310, 432, 735))
                series = []
    grid([(n, Image.open(folders / f"full-{n:04d}.png")) for n in times],
         "review/fullset.jpg", 4, 260, 560)


if __name__ == "__main__":
    samples()
