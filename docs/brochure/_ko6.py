from pathlib import Path
from PIL import Image
import numpy as np

SESSION = Path(r"C:\Users\kelby\.grok\sessions\D%3A%5Cprojects%5Ctripplanner\019ff0e2-03bd-7a53-bdae-7baec04f560c\images")
OUT = Path(r"D:\projects\tripplanner\docs\brochure")

def knockout(src: Path, dst: Path, tol: int = 30, target_w: int = 360):
    im = Image.open(src).convert("RGBA")
    arr = np.array(im).astype(np.int16)
    h, w = arr.shape[:2]
    samples = [
        arr[0:16, 0:16, :3].reshape(-1, 3).mean(0),
        arr[0:16, w - 16 : w, :3].reshape(-1, 3).mean(0),
        arr[h - 16 : h, 0:16, :3].reshape(-1, 3).mean(0),
        arr[h - 16 : h, w - 16 : w, :3].reshape(-1, 3).mean(0),
    ]
    bg = np.mean(samples, axis=0)
    rgb = arr[:, :, :3]
    dist = np.sqrt(((rgb - bg) ** 2).sum(2))
    match = dist < tol
    alpha = arr[:, :, 3].copy()
    alpha[match] = 0
    soft = (dist >= tol) & (dist < tol + 20)
    fade = ((tol + 20 - dist) / 20.0 * 255).clip(0, 255).astype(np.uint8)
    alpha[soft] = np.minimum(alpha[soft], 255 - fade[soft])
    out = arr.astype(np.uint8)
    out[:, :, 3] = alpha
    ys, xs = np.where(alpha > 12)
    if len(xs) > 50:
        pad = 6
        y0, y1 = max(0, ys.min() - pad), min(h, ys.max() + pad + 1)
        x0, x1 = max(0, xs.min() - pad), min(w, xs.max() + pad + 1)
        out = out[y0:y1, x0:x1]
    img = Image.fromarray(out)
    ratio = target_w / img.width
    img = img.resize((target_w, max(1, int(img.height * ratio))), Image.Resampling.LANCZOS)
    img.save(dst, "PNG")
    print(dst.name, img.size)

# Map by content after inspect - use 65,66,67 by size/order
# Results: 65 expenses?, 66 port?, 67 plan?
for n in (65, 66, 67):
    p = SESSION / f"{n}.jpg"
    im = Image.open(p)
    print(n, im.size, p.stat().st_size)
