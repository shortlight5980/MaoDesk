from pathlib import Path
from shutil import copy2
import sys
from zipfile import ZIP_DEFLATED, ZipFile

from PIL import Image

BASE = Path(__file__).resolve().parent
SRC = BASE / "MaoDesk"
OUT = BASE / "package-b"
QA = SRC / "build/qa-panel60"


def preview():
    sys.path.insert(0, str(BASE / "media_pkgs"))
    import av

    frames = []
    paths = sorted((BASE / "frames-b").glob("frame-*.png"))
    assert len(paths) == 361
    with av.open(str(OUT / "动效预览.mp4"), "w", options={"movflags": "+faststart"}) as clip:
        stream = clip.add_stream("libx264", rate=60)
        stream.width, stream.height = 576, 480
        stream.pix_fmt = "yuv420p"
        stream.options = {"crf": "16", "preset": "fast"}
        for i, file in enumerate(paths[:-1]):
            with Image.open(file) as original:
                picture = original.convert("RGBA")
            bg = Image.new("RGBA", picture.size, "#c4c5bf")
            bg.alpha_composite(picture)
            rgb = bg.convert("RGB")
            for packet in stream.encode(av.VideoFrame.from_image(rgb)):
                clip.mux(packet)
            if i % 2 == 0:
                frames.append(rgb.resize((384, 320), Image.Resampling.LANCZOS))
        for packet in stream.encode():
            clip.mux(packet)
    swatch = Image.new("RGB", (384*3, 320*2))
    for i, j in enumerate((0, 30, 60, 92, 129, 150)):
        swatch.paste(frames[j], (i%3*384, i//3*320))
    palette = swatch.quantize(colors=256, method=Image.Quantize.MEDIANCUT)
    images = [f.quantize(palette=palette,dither=Image.Dither.NONE) for f in frames]
    times = [10*(round((i+1)*100/30)-round(i*100/30)) for i in range(len(images))]
    images[0].save(OUT/"动效预览.gif", save_all=True, append_images=images[1:],
                   duration=times, loop=0, optimize=False, disposal=1)


def sources(current_checks=QA):
    archive = OUT/"MaoDesk-source.zip"
    with ZipFile(archive,"w",ZIP_DEFLATED) as z:
        for file in sorted(SRC.rglob("*")):
            rel = file.relative_to(SRC)
            if file.is_file() and not {"build", "__pycache__"}.intersection(rel.parts):
                z.write(file, f"MaoDesk/{rel.as_posix()}")
        verification = "MaoDesk/verification"
        for name in ("checks.json", "bench-samples.csv"):
            z.write(current_checks/name, f"{verification}/{name}")
        desktop = verification if current_checks == QA else f"{verification}/previous-build"
        for name in ("raw-e2e.json","raw-input-samples.csv","desktop-pixel-samples.csv",
                     "active-frame-intervals.csv","transport-counts.txt"):
            z.write(QA/name, f"{desktop}/{name}")
        z.write(SRC/"build/qa-pointer/pointer-e2e.json", f"{desktop}/pointer-e2e.json")
        current_pointer = current_checks/"qa-pointer/pointer-e2e.json"
        if current_checks != QA and current_pointer.is_file():
            z.write(current_pointer, f"{verification}/pointer-e2e.json")
    with ZipFile(archive) as z:
        assert z.testzip() is None
        assert "MaoDesk/rig_anchors.json" in z.namelist()


if __name__ == "__main__":
    OUT.mkdir(exist_ok=True)
    copy2(SRC/"build/Release/MaoDesk.exe",OUT/"MaoDesk.exe")
    preview()
    sources(Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else QA)
