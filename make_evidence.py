from PIL import Image, ImageDraw, ImageFont

from inspect_video import BASE, SOURCE, av

DEST = BASE / "draft_a61ffe1d_folder"
INK = "#1b2826"
SUBTLE = "#52625f"
PAPER = "#f5f7f6"
TEAL = "#206851"
REG = "C:/Windows/Fonts/msyh.ttc"
BOLD = "C:/Windows/Fonts/msyhbd.ttc"
MONO = "C:/Windows/Fonts/consola.ttf"

STRIPS = [
    ("mouse-reach", (15, 344, 394, 721), [
        (18, "双爪垂下"), (21, "画面左爪伸出"), (24, "爪尖搭上白鼠标")]),
    ("key-strike", (20, 323, 364, 667), [
        (476, "爪子蜷在胸前"), (477, "向键面伸爪"),
        (483, "爪尖触键，F 显示"), (487, "爪子收回，F 仍在")]),
    ("pet-face", (20, 336, 407, 723), [
        (137, "手形指针到脸前"), (143, "眼睛合成细弧"),
        (165, "爪下鼠标亮起"), (204, "睁眼，瞳孔朝上")]),
]


def font(path, size):
    return ImageFont.truetype(path, size)


def make_strip(name, crop, labels, frames):
    width, gap, margin = 1200, 14, 14
    tile = (width - margin * 2 - gap * (len(labels) - 1)) // len(labels)
    box_height = round(tile * (crop[3] - crop[1]) / (crop[2] - crop[0]))
    sheet = Image.new("RGB", (width, 48 + box_height + 62), PAPER)
    pen = ImageDraw.Draw(sheet)
    for index, (n, label) in enumerate(labels):
        left = margin + index * (tile + gap)
        pen.text((left + 1, 9), f"{n / 30:05.2f} s", fill=TEAL, font=font(MONO, 25))
        shot = frames[n].crop(crop).resize((tile, box_height), Image.Resampling.LANCZOS)
        sheet.paste(shot, (left, 48))
        pen.text((left + 1, box_height + 60), label, fill=INK, font=font(BOLD, 23))
    sheet.save(DEST / f"{name}.jpg", quality=94, subsampling=0)


def animated_example(frames, start, stop):
    crop = (0, 266, 419, 667)
    size = (crop[2] - crop[0], crop[3] - crop[1])
    images = []
    for n in range(start, stop, 2):
        image = frames[n].crop(crop)
        panel = Image.new("RGB", (size[0], size[1] + 36), PAPER)
        panel.paste(image, (0, 0))
        pen = ImageDraw.Draw(panel)
        pen.text((11, size[1] + 4), f"{n/30:05.2f} s", fill=TEAL, font=font(MONO, 20))
        pen.text((size[0] - 102, size[1] + 4), "原速回放", fill=SUBTLE, font=font(REG, 18))
        images.append(panel)
    swatch = Image.new("RGB", (100 * 5, 100 * 4))
    for i, panel in enumerate(images[::2][:20]):
        swatch.paste(panel.resize((100, 100)), (100 * (i % 5), 100 * (i // 5)))
    palette = swatch.quantize(colors=256, method=Image.Quantize.MEDIANCUT)
    converted = [panel.quantize(palette=palette, dither=Image.Dither.NONE) for panel in images]
    durations = [10 * (round((i + 1) * 100 / 15) - round(i * 100 / 15))
                 for i in range(len(converted))]
    converted[0].save(DEST / "mouse-keyboard-loop.gif", save_all=True,
                      append_images=converted[1:], duration=durations, loop=0,
                      optimize=False, disposal=1)


def main():
    start, stop = 682, 760
    needed = set(range(start, stop, 2))
    for _, _, labels in STRIPS:
        needed.update(n for n, _ in labels)
    frames = {}
    with SOURCE.open("rb") as file, av.open(file) as container:
        for n, frame in enumerate(container.decode(video=0)):
            if n in needed:
                frames[n] = frame.to_image()
            if n >= stop:
                break
    for name, crop, labels in STRIPS:
        make_strip(name, crop, labels, frames)
    animated_example(frames, start, stop)
    for path in sorted(DEST.glob("*")):
        if path.suffix.lower() in {".jpg", ".gif"}:
            with Image.open(path) as img:
                print(path.name, img.size, getattr(img, "n_frames", 1), path.stat().st_size)


if __name__ == "__main__":
    main()
