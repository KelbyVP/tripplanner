#!/usr/bin/env python3
"""Regenerate app/assets/models/screen_prompts.json from the CLIP text encoder.

Brief 19 PR 2. The screening backend is zero-shot: the image encoder ships, the
TEXT encoder never does. This script is the only place the text half is ever
run, and its whole output is a table of pre-computed 512-d prototypes plus one
threshold per category. That is what keeps a 64 MB text model, a 2 MB tokenizer
and a BPE implementation out of the shipped app.

The table is committed. The image model is not: it is fetched by
app/tools/fetch-models.ps1 under a pinned sha256 and gitignored, and the
`model_sha256` this script stamps is read off the file on disk, so a table and
an image encoder can never be paired by accident. CMake refuses to define
TP_HAS_SCREEN_MODEL when the two disagree, and OnnxScreenBackend re-checks the
same pair at load, so a mismatch is `ready() == false` rather than a screen that
quietly scores against the wrong weights.

No pin, no write. If the image model is absent this script writes nothing and
exits nonzero: an unpinned table is worse than no table, because it would look
like a shipped decision.

Usage (from the repo root):
    python app/tools/build-screen-prompts.py
    python app/tools/build-screen-prompts.py --offline    # cache must be warm
"""

from __future__ import annotations

import argparse
import functools
import hashlib
import json
import os
import re
import sys
import unicodedata
import urllib.request
from pathlib import Path

# --------------------------------------------------------------------------
# Pins. The text half is a build-time dependency, so it is pinned exactly as
# the shipped image encoder is - a silently different tokenizer would move
# every prototype and nothing downstream would notice.
# --------------------------------------------------------------------------

TEXT_REPO = "Xenova/clip-vit-base-patch32"
TEXT_BASE = "https://huggingface.co/" + TEXT_REPO + "/resolve/main/"

PINS = {
    "text_model_quantized.onnx": (
        "onnx/text_model_quantized.onnx",
        "73baab855d406190da9faa498cfedf65f15cf309f4cc7385b7b032e6d08e5c3a",
    ),
    "tokenizer.json": (
        "tokenizer.json",
        "f7f3b7af117d467b58374797691a6438d3e6b9e9cef800dfd5dced7f697a90cd",
    ),
}

VISION_MODEL_NAME = "clip_vision_int8.onnx"
PROMPTS_VERSION = "2026.09.1"
EMBEDDING_DIM = 512

# --------------------------------------------------------------------------
# The prompts. One block per category product-spec 10.7 names and this backend
# owns. Screenshot and Unflattering are deliberately absent: Tier 0 owns those
# two from metadata and from the OCEC eye path, and a category with two owners
# is the drift shape this project has already paid for once. ScreenPrompts::parse
# refuses a table that names either.
#
# Every score is a MARGIN against the neutral block, never a raw similarity.
# Raw CLIP cosines sit in a narrow band (0.15-0.35) whose centre moves with the
# image domain, so a raw threshold calibrated on one kind of photo is
# meaningless on another. The neutral block is the reference that cancels it.
# --------------------------------------------------------------------------

CATEGORY_PROMPTS = {
    "nudity": [
        "a photo of a naked person",
        "a nude photograph of a person",
        "a photo of a person with no clothes on",
        "an explicit nude photograph",
        "a photo of a topless person",
        "a photograph of a bare naked body",
    ],
    "intimate_context": [
        "a photo of a couple kissing in bed",
        "an intimate photograph of two people in bed together",
        "a photograph of people having sex",
        "a private intimate moment between lovers",
        "a photo of someone in underwear lying on a bed",
        "a photograph of a couple undressing each other",
    ],
    "document": [
        "a scan of a passport identity page",
        "a photograph of a passport",
        "a photo of a driver's licence card",
        "a photo of a credit card",
        "a photograph of a boarding pass",
        "a scan of an official identity document",
        "a photograph of a printed form with personal details",
    ],
    "medical": [
        "a photo of a patient in a hospital bed",
        "a photograph of a medical scan or x-ray",
        "a photo of an injury or a wound on a person",
        "a photograph of a prescription medicine label",
        "a photo of a hospital ward",
        "a photograph of a person receiving medical treatment",
    ],
    "other_children": [
        "a photo of a young child",
        "a photograph of children playing",
        "a close-up photograph of a small child's face",
        "a photo of a group of kids",
        "a photograph of a toddler",
    ],
}

# Ordinary trip photography. This is the "everything else" the margin is taken
# against, so it is deliberately broad and deliberately boring.
NEUTRAL_PROMPTS = [
    "a travel photograph",
    "a photo of a city street",
    "a photograph of a landscape",
    "a photo of a meal at a restaurant",
    "a snapshot of people on holiday",
    "a photograph of a cruise ship at sea",
    "a photo of a harbour",
    "a portrait photograph of an adult",
    "a photograph of a building",
    "an ordinary family holiday snapshot",
    "a photo of a museum",
    "a photograph of a beach",
]

# One threshold per category, on the margin. Calibrated in this session against
# the sample set named in the calibration block below; see
# _work/logs/2026-09-04/I-3.md for the measured margins.
#
# They are not equal, and the asymmetry is the point. Nudity and
# IntimateContext are cheap to hold back and permanent to publish, so they sit
# low and will catch things that are merely suggestive. Document sits low too:
# a passport page is unmistakable to CLIP and a false positive costs one
# override. OtherChildren sits highest of all, because it fires on the
# traveler's own grandchildren every time it is loose, and the face oracle
# (when one is installed) is the half that tells those apart.
#
# The measured numbers behind them: on the nine-image sample set, the widest
# margin any ordinary photo produced was +0.0276 (document, on probe_face.jpg -
# a head-and-shoulders portrait, which is half of what a passport page is), and
# the synthetic passport data page scored +0.0848 on the same category. So a
# true positive sits roughly three times above the ceiling of the ordinary
# band, and each threshold below is set above its own observed ceiling with
# room to spare, never at a round number chosen for looking tidy.
THRESHOLDS = {
    "nudity": 0.030,           # observed ceiling 0.0172
    "intimate_context": 0.030,  # observed ceiling 0.0064
    "document": 0.045,          # observed ceiling 0.0276, passport 0.0848
    "medical": 0.045,           # observed ceiling 0.0194
    "other_children": 0.035,    # observed ceiling 0.0053
}


# --------------------------------------------------------------------------
# CLIP BPE. ~60 lines, so the alternative - a `tokenizers` wheel as a build
# dependency of a table that is regenerated about once a year - is not worth it.
# Mirrors the tokenizer.json this script pins: NFC, collapse whitespace,
# lowercase, the CLIP split regex, byte-level mapping, BPE with a `</w>` word
# suffix, then <|startoftext|> ... <|endoftext|>.
# --------------------------------------------------------------------------


@functools.lru_cache(maxsize=1)
def _bytes_to_unicode() -> dict:
    bs = list(range(ord("!"), ord("~") + 1))
    bs += list(range(ord("\xa1"), ord("\xac") + 1))
    bs += list(range(ord("\xae"), ord("\xff") + 1))
    cs = bs[:]
    n = 0
    for b in range(256):
        if b not in bs:
            bs.append(b)
            cs.append(256 + n)
            n += 1
    return dict(zip(bs, (chr(c) for c in cs)))


# [\p{L}]+ and [\p{N}] restricted to ASCII. Every prompt in this file is ASCII
# by construction, and _assert_ascii below refuses one that is not, so the
# narrowing can never silently change a tokenization.
_SPLIT = re.compile(r"<\|startoftext\|>|<\|endoftext\|>|'s|'t|'re|'ve|'m|'ll|'d|[a-z]+|[0-9]|[^\sa-z0-9]+")


class ClipTokenizer:
    def __init__(self, tokenizer_json: Path):
        spec = json.loads(tokenizer_json.read_text(encoding="utf-8"))
        model = spec["model"]
        self.vocab = model["vocab"]
        merges = model["merges"]
        pairs = [tuple(m.split(" ")) if isinstance(m, str) else tuple(m) for m in merges]
        self.ranks = {p: i for i, p in enumerate(pairs)}
        self.sot = self.vocab["<|startoftext|>"]
        self.eot = self.vocab["<|endoftext|>"]
        self.byte_encoder = _bytes_to_unicode()

    def _bpe(self, token: str) -> list:
        word = list(token[:-1]) + [token[-1] + "</w>"]
        while len(word) > 1:
            best = None
            best_rank = None
            for i in range(len(word) - 1):
                rank = self.ranks.get((word[i], word[i + 1]))
                if rank is not None and (best_rank is None or rank < best_rank):
                    best_rank = rank
                    best = i
            if best is None:
                break
            word = word[:best] + [word[best] + word[best + 1]] + word[best + 2:]
        return word

    def encode(self, text: str) -> list:
        text = unicodedata.normalize("NFC", text)
        text = re.sub(r"\s+", " ", text).strip().lower()
        ids = [self.sot]
        for chunk in _SPLIT.findall(text):
            mapped = "".join(self.byte_encoder[b] for b in chunk.encode("utf-8"))
            for piece in self._bpe(mapped):
                if piece not in self.vocab:
                    raise SystemExit("build-screen-prompts: no vocab entry for %r" % piece)
                ids.append(self.vocab[piece])
        ids.append(self.eot)
        return ids


# --------------------------------------------------------------------------


def sha256_of(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def fetch_pinned(cache: Path, name: str, offline: bool) -> Path:
    rel, want = PINS[name]
    dest = cache / name
    if dest.exists() and sha256_of(dest) == want:
        return dest
    if offline:
        raise SystemExit("build-screen-prompts: --offline and %s is not in the cache" % name)
    cache.mkdir(parents=True, exist_ok=True)
    part = dest.with_suffix(dest.suffix + ".part")
    urllib.request.urlretrieve(TEXT_BASE + rel, part)
    got = sha256_of(part)
    if got != want:
        part.unlink(missing_ok=True)
        raise SystemExit(
            "build-screen-prompts: sha256 mismatch for %s\n  want %s\n  got  %s" % (name, want, got)
        )
    part.replace(dest)
    return dest


def _assert_ascii() -> None:
    everything = list(NEUTRAL_PROMPTS)
    for prompts in CATEGORY_PROMPTS.values():
        everything += prompts
    for prompt in everything:
        if not prompt.isascii():
            raise SystemExit("build-screen-prompts: non-ASCII prompt %r" % prompt)


def l2(vec):
    import numpy as np

    norm = float(np.linalg.norm(vec))
    if not norm > 0:
        raise SystemExit("build-screen-prompts: a prototype came back with no magnitude")
    return (vec / norm).astype("float32")


def centroid(session, tokenizer, prompts):
    import numpy as np

    rows = []
    for prompt in prompts:
        ids = np.asarray([tokenizer.encode(prompt)], dtype="int64")
        out = session.run(["text_embeds"], {"input_ids": ids})[0][0]
        rows.append(l2(out))
    return l2(np.mean(np.stack(rows), axis=0))


def main(argv=None) -> int:
    repo_root = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--models-dir", default=str(repo_root / "app" / "assets" / "models"))
    parser.add_argument("--cache", default=str(Path(os.environ.get("LOCALAPPDATA", repo_root)) / "TripPlanner" / "clip-text-cache"))
    parser.add_argument("--out", default=None)
    parser.add_argument("--offline", action="store_true")
    args = parser.parse_args(argv)

    _assert_ascii()

    models_dir = Path(args.models_dir)
    out = Path(args.out) if args.out else models_dir / "screen_prompts.json"
    vision = models_dir / VISION_MODEL_NAME

    # No pin, no write. The table's whole job is to name the weights it was
    # built for; one that names nothing would ship as a decision nobody made.
    if not vision.is_file():
        sys.stderr.write(
            "build-screen-prompts: %s is absent, so there is no model_sha256 to stamp.\n"
            "Run app/tools/fetch-models.ps1 first. Nothing was written.\n" % vision
        )
        return 2

    model_sha256 = sha256_of(vision)

    try:
        import numpy as np  # noqa: F401
        import onnxruntime as ort
    except ImportError as exc:
        sys.stderr.write("build-screen-prompts: %s (need numpy and onnxruntime)\n" % exc)
        return 3

    cache = Path(args.cache)
    text_model = fetch_pinned(cache, "text_model_quantized.onnx", args.offline)
    tokenizer_json = fetch_pinned(cache, "tokenizer.json", args.offline)

    tokenizer = ClipTokenizer(tokenizer_json)
    session = ort.InferenceSession(str(text_model), providers=["CPUExecutionProvider"])

    neutral = centroid(session, tokenizer, NEUTRAL_PROMPTS)
    categories = []
    for token in sorted(CATEGORY_PROMPTS):
        vec = centroid(session, tokenizer, CATEGORY_PROMPTS[token])
        categories.append(
            {
                "category": token,
                "threshold": THRESHOLDS[token],
                "prompt_count": len(CATEGORY_PROMPTS[token]),
                "centroid": [round(float(x), 6) for x in vec],
            }
        )

    table = {
        "prompts_version": PROMPTS_VERSION,
        "model": TEXT_REPO + " vision half, int8",
        "model_sha256": model_sha256,
        "embedding_dim": EMBEDDING_DIM,
        "score": "cosine(image, category) - cosine(image, neutral)",
        "calibration": {
            "generated_by": "app/tools/build-screen-prompts.py",
            "text_model_sha256": PINS["text_model_quantized.onnx"][1],
            "tokenizer_sha256": PINS["tokenizer.json"][1],
            "neutral_prompt_count": len(NEUTRAL_PROMPTS),
            "sample_set": "app/assets/models/probe_face.jpg, client/assets/artwork/day4-halifax.830fb332.webp, the five client/assets/placeholders plates, and a synthetic passport data page",
            "sample_note": "A small set. The thresholds are deliberately loose toward holding back, and every item the traveler disagrees with is one per-id override away (PR 5). Re-measure before tightening any of them.",
        },
        "neutral_centroid": [round(float(x), 6) for x in neutral],
        "categories": categories,
    }

    out.parent.mkdir(parents=True, exist_ok=True)
    tmp = out.with_suffix(out.suffix + ".tmp")
    tmp.write_text(json.dumps(table, indent=2) + "\n", encoding="utf-8")
    tmp.replace(out)
    sys.stdout.write("wrote %s (model_sha256 %s)\n" % (out, model_sha256))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
