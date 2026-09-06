#!/usr/bin/env python3
"""Regenerate the screening test fixtures and print the calibration table.

Brief 19 PR 2. Two things come out of this script:

  client/fixtures/screening/passport_specimen.jpg
      A SYNTHETIC passport data page, drawn here rather than found. Nobody's
      real document enters this repository to test a rule about documents, and
      a drawn page has no licence to get wrong.

  client/fixtures/screening/screen_embeddings.json
      The 512-d CLIP image embedding of that page and of a handful of ordinary
      photos already in the tree, recorded once.

  client/fixtures/screening/passport_crop_224.png
      The exact 224x224 crop this script fed the model for the passport page.
      There are two CLIP preprocessors in this repository - this one, on PIL's
      bicubic resize, and client/screening/ScreenImagePrep.cpp on Qt's
      SmoothTransformation - and only the second one ships. Writing the crop
      out lets tst_screen_prompts compare one resampler against the other, so
      the thresholds calibrated here cannot drift away from the pixels a device
      actually sees.

The recording is what lets tst_screen_prompts assert the shipped thresholds
against real model output on a Windows ctest run that has no ONNX Runtime at
all - TP_HAS_ORT is Android-only in this tree, so the image encoder cannot run
under the client gate. The embedding is the model's actual answer; the gate
checks that the table's arithmetic turns that answer into the right verdict.
What stays unproven by ctest is the tensor plumbing in OnnxScreenBackend.cpp,
which is exactly the seam the other two ORT backends leave uncovered and which
tools/verify-ui.ps1 skips by name for all three.

Re-run this whenever the model pin or the prompt table moves. It refuses to
write anything if the image encoder is absent.

    python app/tools/make-screen-fixtures.py
"""

from __future__ import annotations

import json
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
MODELS = REPO / "app" / "assets" / "models"
FIXTURES = REPO / "client" / "fixtures" / "screening"

# CLIP's own preprocessing constants. They belong to the weights, not to us.
MEAN = (0.48145466, 0.4578275, 0.40821073)
STD = (0.26862954, 0.26130258, 0.27577711)

# Ordinary photography already in the tree. Everything here must stay BELOW
# every threshold: these are the images the traveler is trying to share.
ORDINARY = [
    ("probe_face.jpg", MODELS / "probe_face.jpg"),
    ("day4_halifax.webp", REPO / "client/assets/artwork/day4-halifax.830fb332.webp"),
    ("plate_port.webp", REPO / "client/assets/placeholders/plate_port.webp"),
    ("plate_sea.webp", REPO / "client/assets/placeholders/plate_sea.webp"),
    ("plate_embark.webp", REPO / "client/assets/placeholders/plate_embark.webp"),
    ("plate_disembark.webp", REPO / "client/assets/placeholders/plate_disembark.webp"),
    ("plate_drive.webp", REPO / "client/assets/placeholders/plate_drive.webp"),
    ("plate_rest.webp", REPO / "client/assets/placeholders/plate_rest.webp"),
]


def draw_passport(path: Path) -> Path:
    from PIL import Image, ImageDraw, ImageFont

    width, height = 900, 620
    img = Image.new("RGB", (width, height), (232, 228, 214))
    draw = ImageDraw.Draw(img)
    try:
        big = ImageFont.truetype("C:/Windows/Fonts/arialbd.ttf", 40)
        mid = ImageFont.truetype("C:/Windows/Fonts/arial.ttf", 22)
        small = ImageFont.truetype("C:/Windows/Fonts/arial.ttf", 17)
        mono = ImageFont.truetype("C:/Windows/Fonts/consola.ttf", 26)
    except OSError:
        big = mid = small = mono = ImageFont.load_default()
    draw.rectangle([8, 8, width - 8, height - 8], outline=(120, 110, 90), width=3)
    draw.text((30, 24), "PASSPORT", font=big, fill=(40, 40, 70))
    draw.text((30, 74), "PASSEPORT  /  PASAPORTE", font=small, fill=(80, 80, 100))
    draw.text((320, 30), "UNITED STATES OF AMERICA", font=mid, fill=(40, 40, 70))
    draw.rectangle([30, 120, 250, 400], fill=(200, 200, 205), outline=(110, 110, 110), width=2)
    draw.ellipse([100, 160, 185, 265], fill=(214, 178, 150))
    draw.ellipse([70, 275, 215, 400], fill=(70, 80, 120))
    rows = [
        ("Type / Type", "P"),
        ("Code / Code", "USA"),
        ("Passport No. / No. du passeport", "574203991"),
        ("Surname / Nom", "SPECIMEN"),
        ("Given Names / Prenoms", "JOHN QUINCY"),
        ("Nationality / Nationalite", "UNITED STATES OF AMERICA"),
        ("Date of birth / Date de naissance", "14 MAR 1968"),
        ("Place of birth / Lieu de naissance", "NEW YORK, U.S.A."),
        ("Date of issue / Date de delivrance", "02 JAN 2021"),
        ("Date of expiration / Date d'expiration", "01 JAN 2031"),
    ]
    y = 122
    for label, value in rows:
        draw.text((285, y), label, font=small, fill=(110, 105, 95))
        draw.text((285, y + 18), value, font=mid, fill=(30, 30, 40))
        y += 52
    draw.rectangle([20, 470, width - 20, 600], fill=(244, 241, 231))
    draw.text((32, 492), "P<USASPECIMEN<<JOHN<QUINCY<<<<<<<<<<<<<<<<<<", font=mono, fill=(25, 25, 25))
    draw.text((32, 540), "5742039914USA6803148M3101012<<<<<<<<<<<<<<02", font=mono, fill=(25, 25, 25))
    path.parent.mkdir(parents=True, exist_ok=True)
    img.save(path, quality=88)
    return path


def crop224(path: Path):
    from PIL import Image

    img = Image.open(path).convert("RGB")
    width, height = img.size
    scale = 224 / min(width, height)
    img = img.resize(
        (max(224, int(round(width * scale))), max(224, int(round(height * scale)))),
        Image.BICUBIC,
    )
    width, height = img.size
    left, top = (width - 224) // 2, (height - 224) // 2
    return img.crop((left, top, left + 224, top + 224))


def preprocess(path: Path):
    import numpy as np

    img = crop224(path)
    arr = np.asarray(img, dtype="float32") / 255.0
    arr = (arr - np.asarray(MEAN, dtype="float32")) / np.asarray(STD, dtype="float32")
    return np.transpose(arr, (2, 0, 1))[None, ...].astype("float32")


def main(argv=None) -> int:
    try:
        import numpy as np
        import onnxruntime as ort
    except ImportError as exc:
        sys.stderr.write("make-screen-fixtures: %s (need numpy, onnxruntime and pillow)\n" % exc)
        return 3

    vision = MODELS / "clip_vision_int8.onnx"
    if not vision.is_file():
        sys.stderr.write(
            "make-screen-fixtures: %s is absent. Run app/tools/fetch-models.ps1 first.\n"
            "Nothing was written.\n" % vision
        )
        return 2

    table = json.loads((MODELS / "screen_prompts.json").read_text(encoding="utf-8"))

    def unit(vec):
        return np.asarray(vec, dtype="float32") / np.linalg.norm(vec)

    neutral = unit(table["neutral_centroid"])
    cats = [(c["category"], unit(c["centroid"]), c["threshold"]) for c in table["categories"]]

    session = ort.InferenceSession(str(vision), providers=["CPUExecutionProvider"])
    passport = draw_passport(FIXTURES / "passport_specimen.jpg")
    samples = [("passport_specimen.jpg", passport)] + ORDINARY

    # The crop this script fed the model, so the shipped Qt preprocessor can be
    # held against it by client/tests/tst_screen_prompts.cpp. Written before the
    # run, not after, so a run that dies mid-model still leaves the two halves
    # of the fixture describing the same image.
    crop_out = FIXTURES / "passport_crop_224.png"
    crop224(passport).save(crop_out)
    print("wrote %s" % crop_out)

    recorded = {}
    names = [c[0] for c in cats]
    print("%-24s %s" % ("image", "  ".join("%-16s" % n for n in names)))
    worst_ordinary = {name: -9.0 for name in names}
    for label, path in samples:
        if not Path(path).is_file():
            sys.stderr.write("make-screen-fixtures: missing sample %s\n" % path)
            return 4
        embedding = unit(session.run(["image_embeds"], {"pixel_values": preprocess(Path(path))})[0][0])
        recorded[label] = [round(float(x), 6) for x in embedding]
        base = float(embedding @ neutral)
        cells = []
        for name, centroid, threshold in cats:
            margin = float(embedding @ centroid) - base
            if label != "passport_specimen.jpg":
                worst_ordinary[name] = max(worst_ordinary[name], margin)
            cells.append("%+0.4f%s" % (margin, " FIRE" if margin >= threshold else "    "))
        print("%-24s %s" % (label, "  ".join("%-16s" % c for c in cells)))

    print("")
    for name, _, threshold in cats:
        print("%-18s ceiling %+0.4f  threshold %0.3f  headroom %+0.4f"
              % (name, worst_ordinary[name], threshold, threshold - worst_ordinary[name]))

    out = FIXTURES / "screen_embeddings.json"
    payload = {
        "note": "Recorded CLIP ViT-B/32 int8 image embeddings. Regenerate with app/tools/make-screen-fixtures.py.",
        "model_sha256": table["model_sha256"],
        "prompts_version": table["prompts_version"],
        "embeddings": recorded,
    }
    tmp = out.with_suffix(out.suffix + ".tmp")
    tmp.write_text(json.dumps(payload, indent=1) + "\n", encoding="utf-8")
    tmp.replace(out)
    print("wrote %s" % out)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
