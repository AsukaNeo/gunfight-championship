"""shots.py [out.png] [scale]: screenshots/*.bmp (F12 / RECOMP_SCREENSHOT_EVERY)
as one contact sheet, oldest first, then the BMPs are deleted. Needs numpy."""
import glob, os, struct, sys
import numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "uc1dump"))
from pixels import png

def bmp(fn):
    b = open(fn, "rb").read()
    off, w, h, bpp = struct.unpack_from("<I", b, 10)[0], *struct.unpack_from("<iiHH", b, 18)[:2], struct.unpack_from("<H", b, 28)[0]
    stride = (w * bpp // 8 + 3) & ~3
    a = np.frombuffer(b, np.uint8, stride * abs(h), off).reshape(abs(h), stride)[:, :w * bpp // 8].reshape(abs(h), w, bpp // 8)
    if h > 0:
        a = a[::-1]
    rgb = a[..., [2, 1, 0]]
    return np.concatenate([rgb, np.full(rgb.shape[:2] + (1,), 255, np.uint8)], -1)

files = sorted(glob.glob("screenshots/*.bmp"))
out = sys.argv[1] if len(sys.argv) > 1 else "screenshots/sheet.png"
k = int(sys.argv[2]) if len(sys.argv) > 2 else 2
imgs = [bmp(f)[::k, ::k] for f in files]
if not imgs:
    sys.exit("no screenshots")
h = max(i.shape[0] for i in imgs); w = max(i.shape[1] for i in imgs)
cols = min(4, len(imgs)); rows = (len(imgs) + cols - 1) // cols
sheet = np.zeros((rows * h, cols * w, 4), np.uint8); sheet[..., 3] = 255
for n, i in enumerate(imgs):
    r, c = divmod(n, cols)
    sheet[r * h:r * h + i.shape[0], c * w:c * w + i.shape[1]] = i
png(out, sheet)
for f in files:
    os.remove(f)
print(out, len(imgs), "shots")
