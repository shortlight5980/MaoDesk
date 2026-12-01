import math
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE / "media_pkgs"))
import av

SOURCE = BASE / "reference.mp4"


def overview():
    with SOURCE.open("rb") as file, av.open(file) as container:
        video = container.streams.video[0]
        duration = container.duration / av.time_base
        print(f"Duration: {duration:.4f}s, size: {video.width}x{video.height}, "
              f"average FPS: {video.average_rate}, frames: {video.frames}")
        print([(s.type, s.codec_context.name) for s in container.streams])
        count = 16
        fraction = min(400 / video.width, 280 / video.height)
        width, height = round(video.width * fraction), round(video.height * fraction)
        canvas = Image.new("RGB", (4 * (width + 8), math.ceil(count / 4) * (height + 32)), "#eff2f4")
        draw = ImageDraw.Draw(canvas)
        font = ImageFont.truetype("C:/Windows/Fonts/consola.ttf", 16)
        targets = [i * max(0, duration - 1 / float(video.average_rate)) / (count - 1)
                   for i in range(count)]
        index = 0
        prev = None
        for frame in container.decode(video):
            t = float(frame.time)
            if index < count and t >= targets[index] - 0.5 / float(video.average_rate):
                x = (index % 4) * (width + 8) + 4
                y = (index // 4) * (height + 32) + 3
                canvas.paste(frame.to_image().resize((width, height), Image.Resampling.LANCZOS), (x, y))
                draw.text((x, y + height + 3), f"{t:06.2f} s", fill="#202c34", font=font)
                index += 1
            prev = t
        print(f"Last presentation time: {prev:.6f} s; {index} sampled frames")
        canvas.save(BASE / "overview.jpg", quality=92)


if __name__ == "__main__":
    overview()
