"""Compare two native previews using the same recorded input at real and half speed."""
from pathlib import Path
import sys

from PIL import Image, ImageDraw, ImageFont

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE / "media_pkgs"))
import av


def compare():
    package = BASE / "package-b"
    width, height = 448, 374
    size = (2 * width, height + 42)
    font = ImageFont.truetype("C:/Windows/Fonts/msyh.ttc", 19)
    small = ImageFont.truetype("C:/Windows/Fonts/msyh.ttc", 15)
    sources = (BASE / "mouse-pose-before", BASE / "frames-b")
    with av.open(str(package / "鼠标动作对比.mp4"), "w", options={"movflags": "+faststart"}) as clip:
        stream = clip.add_stream("libx264", rate=60)
        stream.width, stream.height = size
        stream.pix_fmt = "yuv420p"
        stream.options = {"crf": "16", "preset": "fast"}
        for repeats, speed in ((1, "原速"), (2, "半速回放")):
            for frame in range(108):
                canvas = Image.new("RGB", size, "#d5d7d1")
                pen = ImageDraw.Draw(canvas)
                for side, (source, label) in enumerate(zip(sources, ("修改前", "修改后"))):
                    x = side * width
                    pen.text((x + 20, 10), label, font=font, fill="#26342e")
                    with Image.open(source / f"frame-{frame:03d}.png") as image:
                        rgba = image.convert("RGBA").resize((width, height), Image.Resampling.LANCZOS)
                    canvas.paste(rgba, (x, 42), rgba)
                pen.line((width, 10, width, size[1] - 10), fill="#b6bcb6", width=1)
                pen.text((size[0] - 16, 13), speed, anchor="rt", font=small, fill="#47544d")
                if repeats == 1 and frame == 55:
                    canvas.save(BASE / "mouse-compare-far.png")
                if repeats == 1 and frame == 32:
                    canvas.save(BASE / "mouse-compare-near.png")
                for _ in range(repeats):
                    for packet in stream.encode(av.VideoFrame.from_image(canvas)):
                        clip.mux(packet)
        for packet in stream.encode():
            clip.mux(packet)


if __name__ == "__main__":
    compare()
