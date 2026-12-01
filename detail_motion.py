import sys

import numpy as np

from inspect_video import BASE, SOURCE, av
from review_motion import grid


def details():
    batches = {
        "reach": (list(range(17, 37, 1)), (15, 338, 403, 733)),
        "stroke": (list(range(128, 187, 3)), (15, 340, 401, 731)),
        "startkeys": (list(range(204, 230, 1)), (9, 365, 419, 732)),
        "tap": (list(range(468, 496, 1)), (10, 345, 419, 719)),
        "mix": (list(range(682, 725, 2)), (0, 300, 419, 670)),
        "ending": (list(range(1257, 1278, 1)), (0, 230, 432, 730)),
    }
    required = set().union(*(set(ns) for ns, _ in batches.values()))
    pictures = {}
    with SOURCE.open("rb") as file, av.open(file) as container:
        for idx, frame in enumerate(container.decode(video=0)):
            if idx in required:
                pictures[idx] = frame.to_image()
    for name, (ns, crop) in batches.items():
        grid([(n, pictures[n]) for n in ns], f"review/detail-{name}.jpg",
             5 if len(ns) % 7 else 7, 228, 220, crop)

    with SOURCE.open("rb") as file, av.open(file) as container:
        chunks = []
        rate = container.streams.audio[0].rate
        for frame in container.decode(audio=0):
            audio = frame.to_ndarray().astype("float32")
            chunks.append(audio.mean(axis=0))
        signal = np.concatenate(chunks)
        size = int(rate / 2)
        levels = [round(20 * np.log10(np.sqrt(np.mean(s ** 2)) + 1e-12), 1)
                  for s in np.array_split(signal[:len(signal) // size * size], len(signal) // size)]
        print("Half-second audio levels in dBFS:", levels)


if __name__ == "__main__":
    details()
