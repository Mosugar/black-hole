"""Runs blackhole.c frame by frame and adds the hook and the code panel."""
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "_engine"))
import numpy as np                                            # noqa: E402
from PIL import Image, ImageDraw, ImageFont                   # noqa: E402
from studio import FONTS, VIEW_H, W, ease, glow, run          # noqa: E402

SOURCE, PROGRAM = HERE / "blackhole.c", HERE / "blackhole"


def build():
    if PROGRAM.exists() and PROGRAM.stat().st_mtime > SOURCE.stat().st_mtime:
        return
    base = ["cc", "-O3", "-ffast-math", str(SOURCE), "-o", str(PROGRAM),
            "-lm"]
    for extra in (["-fopenmp", "-march=native"], ["-fopenmp"],
                  ["-mcpu=native"], []):        # Linux, then plain macOS
        if subprocess.run(base + extra, capture_output=True).returncode == 0:
            return
    sys.exit("Could not compile blackhole.c")


build()
ENGINE = subprocess.Popen([str(PROGRAM)], stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE)
FONT = ImageFont.truetype(FONTS / "JetBrainsMono-Bold.ttf", 64)


def hook(img, t):
    """'I coded a black hole.' for the first seconds."""
    a = ease(t, 0.2, 0.7) * (1 - ease(t, 3.2, 3.9))
    if a <= 0:
        return img
    layer = Image.new("L", (W, 140))
    ImageDraw.Draw(layer).text((W / 2, 70), "I coded a black hole.",
                               255, FONT, anchor="mm")
    m = np.asarray(layer, np.float32)[..., None] / 255 * a
    top = img[150:290].astype(np.float32)
    img[150:290] = np.clip(top * (1 - m) + 255 * m, 0, 255).astype(np.uint8)
    return img


def frame(t):
    ENGINE.stdin.write(f"{t}\n".encode())
    ENGINE.stdin.flush()
    raw = ENGINE.stdout.read(W * VIEW_H * 3)
    img = np.frombuffer(raw, np.uint8).reshape(VIEW_H, W, 3).copy()
    return hook(glow(img, 0.6, 12), t)


if __name__ == "__main__":
    run(frame, 16, SOURCE, first="/* ---------- noise")
