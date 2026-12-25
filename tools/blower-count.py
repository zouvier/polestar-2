"""Count repeated blade edges in the MY24 31497510 donor image.

Pass a local copy of the original JPEG or omit the argument to fetch it.
The radial samples check a part count only. No physical scale is assumed.
"""
import argparse
import hashlib
from io import BytesIO
from pathlib import Path
from urllib.request import urlopen

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter1d, map_coordinates
from scipy.signal import find_peaks

SOURCE = ("https://cdn.pacificmotors.com/parts/286933991639/"
          "hvac-heater-ac-blower-motor-fan-w-resistor-31497510-31497512-polestar-2-2024-6.jpg")
EXPECTED = "9f14d78a6bd1ecd34282e21a2c8d841f1d64cd6ef868b8d3fba9b1c8a70c60ca"


def sample(image):
    n = 4096
    t = np.arange(n) * (2 * np.pi / n)
    for radius in (177, 188, 193, 199, 203, 210, 215):
        y = 263 + np.sin(t)*radius
        x = 461 + np.cos(t)*radius
        values = map_coordinates(image, [y, x], order=1)
        # Repeat the ring to avoid losing a peak at the 0/360 boundary.
        smooth = gaussian_filter1d(np.tile(values, 3), sigma=3.8)
        peaks, _ = find_peaks(smooth, distance=64, prominence=25)
        yield radius, int(np.count_nonzero((peaks >= n) & (peaks < 2*n)))


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("jpeg",type=Path,nargs="?")
    local=parser.parse_args().jpeg
    data=local.read_bytes() if local else urlopen(SOURCE, timeout=30).read()
    if hashlib.sha256(data).hexdigest()!=EXPECTED:
        raise SystemExit("Unexpected JPEG. The sampling centres need verification.")
    image=np.asarray(Image.open(BytesIO(data)).convert("L"), dtype=float)
    counts=dict(sample(image))
    print("Radius (pixels) and peak count",counts)
    if set(counts.values())!={43}:
        raise SystemExit("Inspect the edge counts.")
