from pathlib import Path
from PIL import Image, ImageChops, ImageDraw

project = Path(__file__).resolve().parents[1]
with Image.open(project / "assets/B-idle.png") as source:
    head = source.convert("RGBA").crop((384, 60, 800, 476))
mask = Image.new("L", head.size)
draw = ImageDraw.Draw(mask)
draw.rectangle((0, 0, 415, 221), fill=255)
draw.ellipse((0, 49, 415, 405), fill=255)
head.putalpha(ImageChops.multiply(head.getchannel("A"), mask))
head.save(project / "mao.ico", sizes=[(n, n) for n in (16, 20, 24, 32, 48, 64, 128, 256)])
