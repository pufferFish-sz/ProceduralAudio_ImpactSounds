"""Drop verification: the model's first impact vs the recorded first impact.

Recordings: audio recordings/processed/Drop, "<h>cm Drop on <Surface> Surface_<take>_<Object>.wav",
4 surfaces (bumped EVA foam and glass board from 20 cm; bamboo board and 1/4" steel
plate from 50 cm) x 9 objects, 1-2 takes, 48 kHz mono, one fixed mic; the foam set
was recorded with +6 dB gain (removed here). Objects fell however they fell (cubes
on edges or corners), and bounce or rattle after the first contact: only the FIRST
IMPACT is compared.

Segmentation (recordings): onset = first 1 ms frame within 30 dB of the peak frame;
the window runs to just before the next hit (the 1 ms level rises >= 8 dB over its
running minimum after falling >= 10 dB), clamped to WIN_MIN..WIN_MAX. The model's
render (procaudio_drop_grid: one impact at v = sqrt(2 g h)) is cut to the SAME window
length from its own onset.

Measures per case (recordings: mean over takes):
  level    energy of the first LEVEL_MS ms (dB). Recordings are uncalibrated: one
           global offset (median rec - model over all cases) is fitted, and the table
           reports the residual (dB) and the rank correlation over cases.
  spectrum 1/3-octave band energies 125 Hz-16 kHz over the window, each normalized
           to its mean: shape distance = rms dB difference.
  centroid of the window's spectrum (Hz); error in octaves.
  decay    early decay rate (dB/s) from the 1 ms envelope, peak - 3 dB to - 25 dB
           (or the window end), windows >= 25 ms only; error in octaves of the rate.
Baseline: the same measures between take 01 and take 02 of a case (recording vs
recording), so the model's distances can be read against how much two drops of the
same object differ.

Run (repo root, after building cpp/build):
    python -m proto.analysis.drop_grid            # render + compare + tables
    python -m proto.analysis.drop_grid --no-render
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

ROOT = Path(__file__).resolve().parents[2]
REC_DIR = ROOT / "audio recordings" / "processed" / "Drop"
OUT_DIR = ROOT / "proto" / "renders" / "drop_grid"
EXE = ROOT / "cpp" / "build" / "Release" / "procaudio_drop_grid.exe"

FOAM_GAIN_DB = 6.0          # the foam set was recorded 6 dB hotter
WIN_MIN, WIN_MAX = 0.020, 0.060
LEVEL_MS = 20.0
P_REF = 20e-6               # model renders are in Pa at 1 m
THIRD = 125.0 * 2.0 ** (np.arange(0, 22) / 3.0)   # 125 Hz .. 16 kHz
SURF_ORDER = ["Bumped Foam", "Glass", "Bamboo", "Metal"]
# The model has no foam OBJECTS: the 4 g ribbed foam pad (filed as "Rubber Cube")
# cannot be built (a rubber box that light is a 0.4 mm shell with 600 modes). It is
# rendered and listed, but left out of the summary and the paper table.
NOT_MODELLED = {"Rubber Cube"}
SURF_LABEL = {"Bumped Foam": "EVA foam (20 cm)", "Glass": "Glass board (20 cm)",
              "Bamboo": "Bamboo board (50 cm)", "Metal": "Steel plate (50 cm)"}
OBJ_ORDER = ["Cardboard Box", "Glass Cube", "Metal Cube", "Rubber Cube", "Wooden Cube",
             "Glass Sphere", "Metal Sphere", "Rubber Sphere", "Wooden Sphere"]
OBJ_LABEL = {"Cardboard Box": "Cardboard box", "Glass Cube": "Glass cube", "Metal Cube": "Steel cube",
             "Rubber Cube": "Rubber pad", "Wooden Cube": "Wooden cube", "Glass Sphere": "Glass sphere",
             "Metal Sphere": "Steel sphere", "Rubber Sphere": "Lacrosse ball", "Wooden Sphere": "Wooden sphere"}


def parse(name: str):
    m = re.match(r"(\d+)cm Drop on (.+?) Surface_(\d+)_(.+)\.wav$", name)
    if not m:
        return None
    h, surf, take, obj = m.groups()
    return surf, obj, int(take), int(h) / 100.0


def env_db(y, fs, ms=1.0):
    n = max(1, int(ms * 1e-3 * fs))
    m = len(y) // n
    return 10 * np.log10(np.mean(y[:m * n].reshape(m, n) ** 2, 1) + 1e-30)


def first_impact(y, fs, rise_db=8.0):
    """(onset sample, window samples) of the first impact."""
    e = env_db(y, fs)
    pk = e.max()
    on = int(np.argmax(e > pk - 30))
    i_pk = on + int(np.argmax(e[on:on + 30]))
    end = min(len(e), on + int(WIN_MAX * 1000))
    run_min, fallen, stop = e[i_pk], False, end
    for i in range(i_pk + 1, end):
        run_min = min(run_min, e[i])
        fallen |= e[i_pk] - run_min >= 10
        if fallen and e[i] - run_min >= rise_db:
            j = i
            while j > i_pk and e[j - 1] > run_min + 3:
                j -= 1
            stop = j
            break
    win_ms = min(max(stop - on, WIN_MIN * 1000), WIN_MAX * 1000)
    n1 = int(1e-3 * fs)
    return on * n1, int(win_ms * n1)


def measures(y, fs, on, win):
    seg = y[on:on + win]
    lev = 10 * np.log10(np.sum(y[on:on + int(LEVEL_MS * 1e-3 * fs)] ** 2) / fs + 1e-30)
    nfft = 1 << int(np.ceil(np.log2(max(len(seg), 4096))))
    X = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), nfft)) ** 2
    f = np.fft.rfftfreq(nfft, 1 / fs)
    bands = np.array([X[(f >= c / 2 ** (1 / 6)) & (f < c * 2 ** (1 / 6))].sum() for c in THIRD])
    bdb = 10 * np.log10(bands + 1e-30)
    sel = (f > 100) & (f < 16000)
    cen = float((f[sel] * X[sel]).sum() / X[sel].sum())
    # early decay from the 1 ms envelope
    e = env_db(seg, fs)
    i_pk = int(np.argmax(e[:10]))
    tail = e[i_pk:] - e[i_pk]
    rate = np.nan
    if win >= 0.025 * fs:
        a = int(np.argmax(tail < -3)) if np.any(tail < -3) else None
        b = int(np.argmax(tail < -25)) if np.any(tail < -25) else len(tail)
        if a is not None and b - a >= 5:
            slope = np.polyfit(np.arange(a, b) * 1e-3, tail[a:b], 1)[0]
            rate = -slope if slope < 0 else np.nan
    return dict(level=lev, bands=bdb - bdb.mean(), cen=cen, rate=rate, win_ms=1e3 * win / fs)


def shape_dist(a, b):
    return float(np.sqrt(np.mean((a["bands"] - b["bands"]) ** 2)))


def oct_err(x, y):
    return float(abs(np.log2(x / y))) if np.isfinite(x) and np.isfinite(y) and x > 0 and y > 0 else np.nan


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--no-render", action="store_true")
    a = ap.parse_args(argv)
    OUT_DIR.mkdir(parents=True, exist_ok=True)

    recs = {}
    for p in sorted(glob.glob(str(REC_DIR / "*.wav"))):
        k = parse(os.path.basename(p))
        if k:
            recs.setdefault((k[0], k[1]), []).append((k[2], k[3], Path(p)))
    cases = sorted(recs)
    with open(OUT_DIR / "cases.txt", "w") as f:
        for s, o in cases:
            f.write(f"{s}|{o}|{recs[(s, o)][0][1]}\n")
    if not a.no_render:
        if not EXE.exists():
            print(f"build first: {EXE} not found", file=sys.stderr)
            return 1
        subprocess.run([str(EXE), str(OUT_DIR / "cases.txt"), str(OUT_DIR)], check=True)

    rows = []
    for s, o in cases:
        takes = []
        for take, h, p in sorted(recs[(s, o)]):
            y, fs = sf.read(str(p))
            y = y - y.mean()
            on, win = first_impact(y, fs)
            m = measures(y, fs, on, win)
            if s == "Bumped Foam":
                m["level"] -= FOAM_GAIN_DB
            takes.append((take, m, win))
        ym, fs = sf.read(str(OUT_DIR / f"{s}__{o}.wav"))
        on_m, _ = first_impact(ym, fs)
        mod = [measures(ym / P_REF, fs, on_m, win) for _, _, win in takes]   # dB re 20 uPa
        r = dict(surf=s, obj=o, n=len(takes), win_ms=np.mean([t[1]["win_ms"] for t in takes]))
        r["dist"] = np.mean([shape_dist(t[1], mm) for t, mm in zip(takes, mod)])
        r["cen_rec"] = np.mean([t[1]["cen"] for t in takes])
        r["cen_mod"] = np.mean([mm["cen"] for mm in mod])
        r["cen_err"] = np.mean([oct_err(mm["cen"], t[1]["cen"]) for t, mm in zip(takes, mod)])
        rr = [oct_err(mm["rate"], t[1]["rate"]) for t, mm in zip(takes, mod)]
        r["rate_err"] = np.nanmean(rr) if np.any(np.isfinite(rr)) else np.nan
        r["rate_rec"] = np.nanmean([t[1]["rate"] for t in takes]) if any(np.isfinite(t[1]["rate"]) for t in takes) else np.nan
        r["rate_mod"] = np.nanmean([mm["rate"] for mm in mod]) if any(np.isfinite(mm["rate"]) for mm in mod) else np.nan
        r["lev_rec"] = np.mean([t[1]["level"] for t in takes])
        r["lev_mod"] = np.mean([mm["level"] for mm in mod])
        if len(takes) >= 2:
            t1, t2 = takes[0][1], takes[1][1]
            r["b_dist"] = shape_dist(t1, t2)
            r["b_cen"] = oct_err(t1["cen"], t2["cen"])
            r["b_rate"] = oct_err(t1["rate"], t2["rate"])
            r["b_lev"] = abs(t1["level"] - t2["level"])
        rows.append(r)

    allrows = rows
    rows = [r for r in rows if r["obj"] not in NOT_MODELLED]
    off = float(np.median([r["lev_rec"] - r["lev_mod"] for r in rows]))
    for r in rows:
        r["lev_res"] = r["lev_rec"] - (r["lev_mod"] + off)
    lr = np.array([r["lev_rec"] for r in rows]); lm = np.array([r["lev_mod"] for r in rows])
    rank = lambda x: np.argsort(np.argsort(x))
    rho = float(np.corrcoef(rank(lr), rank(lm))[0, 1])

    def med(key, rs):
        v = [r[key] for r in rs if key in r and np.isfinite(r[key])]
        return float(np.median(v)) if v else np.nan

    summary = {
        "spectral shape distance, dB": (med("dist", rows), med("b_dist", rows)),
        "centroid error, octaves": (med("cen_err", rows), med("b_cen", rows)),
        "decay-rate error, octaves": (med("rate_err", rows), med("b_rate", rows)),
        "level error, dB (after one offset)": (float(np.median(np.abs([r["lev_res"] for r in rows]))), med("b_lev", rows)),
    }

    # ---------------------------------------------------------------- outputs
    order = sorted(rows, key=lambda r: (SURF_ORDER.index(r["surf"]), OBJ_ORDER.index(r["obj"])))
    skipped = sorted({OBJ_LABEL[r["obj"]] for r in allrows if r["obj"] in NOT_MODELLED})
    f2 = lambda x, d=1: "–" if not np.isfinite(x) else f"{x:.{d}f}"
    md = ["# Drop verification: model first impact vs recorded first impact", "",
          f"{len(rows)} cases (surface x object), {sum(r['n'] for r in rows)} recordings. "
          f"Level offset fitted once (median): {off:.1f} dB; rank correlation of levels over cases: {rho:.2f}. "
          f"Not modelled (left out): {', '.join(skipped) or 'none'}.", "",
          "| measure | model vs recording (median) | take 1 vs take 2 (median) |", "|---|---|---|"]
    for k, (m_, b_) in summary.items():
        md.append(f"| {k} | {f2(m_, 2)} | {f2(b_, 2)} |")
    md += ["", "| surface | object | takes | window ms | shape dist dB | centroid rec / model Hz | centroid err oct | "
           "decay rec / model dB/s | decay err oct | level residual dB |", "|---|---|---|---|---|---|---|---|---|---|"]
    for r in order:
        md.append(f"| {SURF_LABEL[r['surf']]} | {OBJ_LABEL[r['obj']]} | {r['n']} | {r['win_ms']:.0f} | {r['dist']:.1f} | "
                  f"{r['cen_rec']:.0f} / {r['cen_mod']:.0f} | {f2(r['cen_err'], 2)} | "
                  f"{f2(r['rate_rec'], 0)} / {f2(r['rate_mod'], 0)} | {f2(r['rate_err'], 2)} | {r['lev_res']:+.1f} |")
    (OUT_DIR / "table.md").write_text("\n".join(md) + "\n", encoding="utf-8")

    with open(OUT_DIR / "table.csv", "w", encoding="utf-8") as f:
        keys = ["surf", "obj", "n", "win_ms", "dist", "cen_rec", "cen_mod", "cen_err", "rate_rec", "rate_mod",
                "rate_err", "lev_rec", "lev_mod", "lev_res", "b_dist", "b_cen", "b_rate", "b_lev"]
        f.write(",".join(keys) + "\n")
        for r in order:
            f.write(",".join(str(r.get(k, "")) for k in keys) + "\n")

    tex = [r"% generated by proto/analysis/drop_grid.py -- do not edit by hand",
           r"\begin{table}[t]", r"\centering", r"\small",
           r"\caption{First impact of a drop: model vs.\ recording. Shape: rms difference of the "
           r"normalized 1/3-octave spectra (125~Hz--16~kHz) over the first impact; centroid and early-decay "
           r"errors in octaves; level: residual after one global offset. Last row: the same measures between "
           r"two recorded takes of the same drop.}",
           r"\label{tab:drop_verification}",
           r"\begin{tabular}{llrrrr}", r"\toprule",
           r"Surface & Object & Shape (dB) & Centroid (oct) & Decay (oct) & Level (dB) \\", r"\midrule"]
    last = None
    for r in order:
        sl = SURF_LABEL[r["surf"]] if r["surf"] != last else ""
        if r["surf"] != last and last is not None:
            tex.append(r"\addlinespace")
        last = r["surf"]
        tex.append(f"{sl} & {OBJ_LABEL[r['obj']]} & {r['dist']:.1f} & {f2(r['cen_err'], 2)} & "
                   f"{f2(r['rate_err'], 2)} & {r['lev_res']:+.1f} \\\\")
    tex += [r"\midrule",
            f"\\multicolumn{{2}}{{l}}{{Median, model vs.\\ recording}} & {summary['spectral shape distance, dB'][0]:.1f} & "
            f"{summary['centroid error, octaves'][0]:.2f} & {f2(summary['decay-rate error, octaves'][0], 2)} & "
            f"{summary['level error, dB (after one offset)'][0]:.1f} \\\\",
            f"\\multicolumn{{2}}{{l}}{{Median, take 1 vs.\\ take 2}} & {summary['spectral shape distance, dB'][1]:.1f} & "
            f"{summary['centroid error, octaves'][1]:.2f} & {f2(summary['decay-rate error, octaves'][1], 2)} & "
            f"{summary['level error, dB (after one offset)'][1]:.1f} \\\\",
            r"\bottomrule", r"\end{tabular}", r"\end{table}"]
    (OUT_DIR / "table.tex").write_text("\n".join(tex) + "\n", encoding="utf-8")
    print("\n".join(md))
    return 0


if __name__ == "__main__":
    sys.exit(main())
