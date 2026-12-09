"""Slide model vs the recorded sliding set: render, score, report.

The recordings (audio recordings/processed/Sliding) are 5 boards x 9 objects
x 3 speeds, all true slides (spheres held so they cannot turn), one fixed
mic at the same distance and gain for every file, noise-reduced, no filter.
Speed = slide distance / file length. procaudio_slide_grid renders each case
at that speed; this script scores the renders against the recordings.

Levels are uncalibrated, so only DIFFERENCES are compared: band shape re the
1 kHz octave, dB per doubling of speed, object re the wood block on the same
board, board re the polished floor with the same object.

Run (from the repo root, after building cpp/build):
    python -m proto.analysis.slide_grid            # render + score
    python -m proto.analysis.slide_grid --no-render  # score existing renders
    python -m proto.analysis.slide_grid --surface-set 1   # measured roughness,
                                                     # into proto/renders/slide_grid_measured
"""
from __future__ import annotations

import argparse
import glob
import os
import re
import subprocess
import sys
from pathlib import Path

import numpy as np
import soundfile as sf
from scipy.signal import stft

from . import texture_stats as ts

ROOT = Path(__file__).resolve().parents[2]
REC_DIR = ROOT / "audio recordings" / "processed" / "Sliding"
OUT_DIR = ROOT / "proto" / "renders" / "slide_grid"
EXE = ROOT / "cpp" / "build" / "Release" / "procaudio_slide_grid.exe"

IN = 0.0254
DIST = {"BambooCutboard": 16 * IN, "Glass": 16 * IN, "Metal": 12 * IN,
        "Foam_Ground": 24 * IN, "Furnished_Wood_Floor": 24 * IN}
SPEEDS = ["slow", "medium", "fast"]
OCT = np.array([125, 250, 500, 1000, 2000, 4000, 8000, 16000])
LOW_SNR_DB = -70.0   # recordings quieter than this are mostly room/noise: not scored
PRE_S = 0.3          # silence before the push in each render


def parse(name: str):
    m = re.match(r"(.+?)_(?:Mixed_Mono|model)_(slow|medium|fast)_(\w+?)_(box|cube|sphere)\.wav", name)
    if m is None:
        return None   # not part of the grid (e.g. the brick_*.wav references)
    surf, spd, mat, shape = m.groups()
    return surf, spd, mat.replace("rubbere", "rubber") + "_" + shape


def write_cases(path: Path) -> dict:
    cases = {}
    with open(path, "w") as f:
        for p in sorted(glob.glob(str(REC_DIR / "*.wav"))):
            k = parse(os.path.basename(p))
            if k is None:
                continue
            dur = sf.info(p).duration
            cases[k] = (dur, Path(p))
            f.write(f"{k[0]} {k[1]} {k[2]} {dur:.4f} {DIST[k[0]]:.4f}\n")
    return cases


def analyse(y, fs, i0, i1) -> dict:
    core = y[i0 + int(0.2 * (i1 - i0)): i1 - int(0.2 * (i1 - i0))]
    s = ts.stats(y[i0:i1], fs)
    f, _, Z = stft(core, fs, nperseg=4096, noverlap=3072)
    P = (np.abs(Z) ** 2).mean(1)
    bands = np.array([10 * np.log10(P[(f >= c / 2 ** .5) & (f < c * 2 ** .5)].sum() + 1e-30)
                      for c in OCT])
    sel = (f > 300) & (f < 12000)
    return dict(level=10 * np.log10(np.mean(core ** 2) + 1e-30),
                cen=float((f[sel] * P[sel]).sum() / P[sel].sum()),
                kurt=s["kurtosis"], bands=bands - bands[3],
                ltas_grid=s["ltas_grid"], ltas_db=s["ltas_db"])


def load_all(cases: dict):
    R, M = {}, {}
    for k, (dur, p) in cases.items():
        y, fs = sf.read(str(p))
        y = y - y.mean()
        R[k] = dict(analyse(y, fs, 0, len(y)), dur=dur)
        q = OUT_DIR / f"{k[0]}_model_{k[1]}_{k[2]}.wav"
        y, fs = sf.read(str(q))
        i0 = int(PRE_S * fs)
        M[k] = dict(analyse(y, fs, i0, i0 + int(dur * fs)), dur=dur)
    return R, M


def speed_law(D, s, o):
    x = [np.log2(DIST[s] / D[(s, sp, o)]["dur"]) for sp in SPEEDS]
    return float(np.polyfit(x, [D[(s, sp, o)]["level"] for sp in SPEEDS], 1)[0])


def score(R, M) -> tuple[dict, list[str]]:
    surfs = sorted({k[0] for k in R})
    objs = sorted({k[2] for k in R})
    good = [k for k in R if R[k]["level"] > LOW_SNR_DB]
    lines = []
    sc = {}

    band_err = [float(np.sqrt(np.mean((M[k]["bands"][1:] - R[k]["bands"][1:]) ** 2))) for k in good]
    sc["band shape error, dB rms (250 Hz-16 kHz re 1 kHz)"] = np.median(band_err)
    sc["LTAS distance >300 Hz, dB"] = np.median([ts.ltas_distance(M[k], R[k], lo=300.0) for k in good])
    sc["centroid error, octaves |model/rec|"] = np.median([abs(np.log2(M[k]["cen"] / R[k]["cen"])) for k in good])
    sc["centroid rec, Hz (median)"] = np.median([R[k]["cen"] for k in good])
    sc["centroid model, Hz (median)"] = np.median([M[k]["cen"] for k in good])

    groups = [(s, o) for s in surfs for o in objs
              if all(R[(s, sp, o)]["level"] > LOW_SNR_DB for sp in SPEEDS)]
    lr = [speed_law(R, s, o) for s, o in groups]
    lm = [speed_law(M, s, o) for s, o in groups]
    sc["speed law rec, dB/doubling (median)"] = np.median(lr)
    sc["speed law model, dB/doubling (median)"] = np.median(lm)
    sc["speed law error, dB/doubling (median |m-r|)"] = np.median(np.abs(np.array(lm) - np.array(lr)))

    kr = [R[k]["kurt"] for k in good]
    km = [M[k]["kurt"] for k in good]
    sc["kurtosis >1k rec (median)"] = np.median(kr)
    sc["kurtosis >1k model (median)"] = np.median(km)
    sc["files with model kurtosis > 60 (click storms)"] = int(np.sum(np.array(km) > 60))

    rel_o = []
    for s in surfs:
        for o in objs:
            k, w = (s, "medium", o), (s, "medium", "wood_cube")
            if k in good and w in good and o != "wood_cube":
                rel_o.append((M[k]["level"] - M[w]["level"]) - (R[k]["level"] - R[w]["level"]))
    sc["object loudness error re wood block, dB rms"] = float(np.sqrt(np.mean(np.square(rel_o))))
    rel_s = []
    for s in surfs:
        if s == "Furnished_Wood_Floor":
            continue
        for o in objs:
            k, f0 = (s, "medium", o), ("Furnished_Wood_Floor", "medium", o)
            if k in good and f0 in good:
                rel_s.append((M[k]["level"] - M[f0]["level"]) - (R[k]["level"] - R[f0]["level"]))
    sc["board loudness error re polished floor, dB rms"] = float(np.sqrt(np.mean(np.square(rel_s))))
    sph = lambda D: np.mean([D[k]["level"] for k in good if k[2].endswith("sphere")]) - \
        np.mean([D[k]["level"] for k in good if not k[2].endswith("sphere")])
    sc["spheres re cubes, dB rec"] = sph(R)
    sc["spheres re cubes, dB model"] = sph(M)

    lines.append(f"scored {len(good)} of {len(R)} recordings (level > {LOW_SNR_DB:.0f} dBFS), "
                 f"{len(groups)} speed-law groups")
    for k, v in sc.items():
        lines.append(f"  {k:52s} {v:8.2f}" if isinstance(v, float) else f"  {k:52s} {v:8d}")

    lines.append("\nmean octave-band shape, dB re 1 kHz (scored files)")
    lines.append(f"{'':28s}" + "".join(f"{c:>7d}" for c in OCT))
    for s in surfs:
        for lab, D in (("rec", R), ("model", M)):
            b = np.mean([D[k]["bands"] for k in good if k[0] == s], 0)
            lines.append(f"{s[:20]:20s} {lab:6s} " + "".join(f"{v:7.1f}" for v in b))

    lines.append("\nper file (medium): level re wood block | centroid Hz | kurtosis   (rec / model)")
    for s in surfs:
        for o in objs:
            k, w = (s, "medium", o), (s, "medium", "wood_cube")
            flag = "" if k in good else "  (low SNR, not scored)"
            lines.append(f"  {s[:12]:12s} {o:14s} {R[k]['level'] - R[w]['level']:6.1f} / "
                         f"{M[k]['level'] - M[w]['level']:6.1f} | {R[k]['cen']:6.0f} / {M[k]['cen']:6.0f} | "
                         f"{R[k]['kurt']:6.1f} / {M[k]['kurt']:6.1f}{flag}")
    return sc, lines


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--no-render", action="store_true", help="score existing renders")
    ap.add_argument("--tag", default="", help="label written into the scorecard")
    ap.add_argument("--surface-set", type=int, default=0,
                    help="boards' roughness: 0 tuned presets, 1 measured (renders go to slide_grid_measured)")
    a = ap.parse_args(argv)
    global OUT_DIR
    if a.surface_set:
        OUT_DIR = ROOT / "proto" / "renders" / "slide_grid_measured"
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    cases = write_cases(OUT_DIR / "cases.txt")
    if not a.no_render:
        if not EXE.exists():
            print(f"build first: {EXE} not found", file=sys.stderr)
            return 1
        subprocess.run([str(EXE), str(OUT_DIR / "cases.txt"), str(OUT_DIR), str(a.surface_set)], check=True)
    R, M = load_all(cases)
    _, lines = score(R, M)
    text = (f"# slide grid scorecard {a.tag}\n" + "\n".join(lines) + "\n")
    (OUT_DIR / "scorecard.txt").write_text(text)
    print(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
