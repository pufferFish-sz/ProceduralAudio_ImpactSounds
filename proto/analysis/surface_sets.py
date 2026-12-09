"""Tuned (perceptual) vs measured surface roughness: one comparison table.

The two roughness sets of the slide model (BodyDesc::surface_set):
  0  Tuned     presets set by ear, as earlier procedural models do
  1  Measured  the same descriptions with h_rms set so that R_a after a
               0.8 mm cut-off matches published measurements (profile.cpp)

For each surface the table gives the roughness (rms height, and R_a as a
stylus measurement would report it), the published R_a, how loud and how
granular a slide becomes, and, for the boards in the user's recordings, how
well each set matches them (proto/analysis/slide_grid.py scorecards).

Inputs (regenerate with --render, ~10 min):
  proto/renders/surface_sets/demo_levels_set{0,1}.csv  procaudio_render demo_levels 48000 <set>
  proto/renders/surface_sets/slide_grain.csv           procaudio_render slide_grain 48000
  proto/renders/slide_grid/scorecard.txt               python -m proto.analysis.slide_grid
  proto/renders/slide_grid_measured/scorecard.txt      ... --surface-set 1
Outputs: proto/renders/surface_sets/table.{md,csv,tex}

    python -m proto.analysis.surface_sets [--render]
"""
from __future__ import annotations

import argparse
import csv
import re
import statistics as st
import subprocess
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "proto" / "renders" / "surface_sets"
RENDER = ROOT / "cpp" / "build" / "Release" / "procaudio_render.exe"
SG = ROOT / "proto" / "renders"

# profile.cpp surface_spec (tuned) and surface_spec(name, 1) (measured h_rms):
# slug: (label, h_rms tuned, h_rms measured, gamma, k_r, q, share,
#        published R_a (um) text, source key, demo floor name or None)
SURFACES = {
    "wood-floor": ("sanded wood floor", 6e-6, 31.3e-6, 2.6, 600, 3, 0.5,
                   "2.2-4.7 (oiled floors); 1.0-5.3 (sanded P120-P180)",
                   "mikleci2021wood, laskowska2025sanded", "wood floor"),
    "varnished-wood-floor": ("varnished wood floor", 1.5e-6, 7.28e-6, 2.6, 600, 3, 0.1,
                             "0.3-0.4 (polyurethane floors); 0.5-7 (varnished veneer)",
                             "mikleci2021wood, bekhta2022varnished", "varnished wood"),
    "tile-floor": ("glazed tiles", 0.5e-6, 9.59e-6, 2.8, 2000, 2, 0.1,
                   "0.21-7.8; mean 1.9 of 23 porcelain floors",
                   "sudol2021tiles, randolph2024tiles", "tiles"),
    "steel-plate-floor": ("steel deck", 1.5e-6, 4.49e-6, 2.8, 1500, 4, 0.3,
                          "0.88-1.78 (hot-rolled, pickled)", "chang2013pickled", "steel deck"),
    "wood-board": ("wood / bamboo board (recorded)", 4e-6, 40.1e-6, 2.6, 600, 3, 0.3,
                   "2.2-4.7 (oiled wood)", "mikleci2021wood", None),
    "steel-plate": ("steel plate (recorded)", 3e-6, 7.51e-6, 2.6, 1500, 2, 0.1,
                    "0.88-1.78", "chang2013pickled", None),
    "glass-pane": ("glass (recorded)", 0.02e-6, 0.02e-6, 2.8, 2000, 2, 0.0,
                   "0.0003-0.002", "fernandezposada2019glass", None),
    "concrete-slab": ("rough concrete", 60e-6, 60e-6, 2.4, 250, 1.5, 0.3,
                      "none (spectrum: H = 0.9)", "persson2025rubber", "concrete"),
}
DX = 20e-6
K = np.logspace(1, np.log10(0.5 / DX), 20000)


def ra_um(h, g, kr, q, s, lc=0.8e-3):
    """R_a of the model's profile after an ISO 16610-21 Gaussian filter (R_a = R_q / 1.25)."""
    a = np.sqrt(np.log(2) / np.pi)
    T = (1 - np.exp(-np.pi * (a * lc * K) ** 2)) ** 2
    pf = K ** -g
    pr = np.exp(-0.5 * ((K - kr) / (kr / q)) ** 2)
    pf, pr = pf / np.trapz(pf, K), pr / np.trapz(pr, K)
    return 1e6 * np.sqrt(np.trapz(h * h * ((1 - s) * pf + s * pr) * T, K)) / 1.25


def read_csv(p):
    with open(p, encoding="utf-8") as f:
        return list(csv.DictReader(f))


def scorecard(p):
    """name -> value for the summary lines of a slide_grid scorecard."""
    out = {}
    for line in Path(p).read_text(encoding="utf-8").splitlines():
        m = re.match(r"\s+(.+?)\s{2,}(-?[\d.]+)\s*$", line)
        if m:
            out[m.group(1).strip()] = float(m.group(2))
    return out


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--render", action="store_true", help="re-run the level and grain renders")
    a = ap.parse_args(argv)
    OUT.mkdir(parents=True, exist_ok=True)
    if a.render:
        for s in (0, 1):
            with open(OUT / f"demo_levels_set{s}.csv", "w") as f:
                subprocess.run([str(RENDER), "demo_levels", "48000", str(s)], stdout=f, check=True)
        with open(OUT / "slide_grain.csv", "w") as f:
            subprocess.run([str(RENDER), "slide_grain", "48000"], stdout=f, check=True)

    L0 = {(r["object"], r["floor"], r["motion"], r["speed"]): float(r["heard_db_spl"])
          for r in read_csv(OUT / "demo_levels_set0.csv")}
    L1 = {(r["object"], r["floor"], r["motion"], r["speed"]): float(r["heard_db_spl"])
          for r in read_csv(OUT / "demo_levels_set1.csv")}
    G = {}
    for r in read_csv(OUT / "slide_grain.csv"):
        G.setdefault(r["floor"], {}).setdefault(r["set"], []).append(r)

    rows = []
    for slug, (label, h0, h1, g, kr, q, sh, pub, src, demo) in SURFACES.items():
        r = dict(surface=label, slug=slug, h_tuned=h0 * 1e6, h_measured=h1 * 1e6,
                 ra_tuned=ra_um(h0, g, kr, q, sh), ra_measured=ra_um(h1, g, kr, q, sh),
                 ra_published=pub, source=src)
        if demo:
            d = [L1[k] - L0[k] for k in L0 if k[1] == demo and k[2] == "Slide" and k in L1]
            r["slide_level_change_db"] = st.median(d) if d else float("nan")
            gr = G.get(demo)
            if gr:
                wood0 = [x for x in gr["0"] if x["object"] == "Wooden Box"]
                wood1 = [x for x in gr["1"] if x["object"] == "Wooden Box"]
                r["landings_tuned"] = float(wood0[0]["landings_per_s"]) if wood0 else float("nan")
                r["landings_measured"] = float(wood1[0]["landings_per_s"]) if wood1 else float("nan")
        rows.append(r)

    S0 = scorecard(SG / "slide_grid" / "scorecard.txt")
    S1 = scorecard(SG / "slide_grid_measured" / "scorecard.txt")
    metrics = [
        ("band shape error, dB rms (250 Hz-16 kHz re 1 kHz)", "band shape error, dB"),
        ("LTAS distance >300 Hz, dB", "long-term spectrum distance, dB"),
        ("centroid error, octaves |model/rec|", "centroid error, octaves"),
        ("speed law error, dB/doubling (median |m-r|)", "speed-law error, dB per doubling"),
        ("kurtosis >1k model (median)", "kurtosis above 1 kHz (recordings: %s)"),
        ("object loudness error re wood block, dB rms", "object loudness error, dB"),
        ("board loudness error re polished floor, dB rms", "board loudness error, dB"),
    ]
    rec_kurt = S0.get("kurtosis >1k rec (median)", float("nan"))

    TRIM_DB = 20 * np.log10(1 / 0.127)   # the tuned set's slide output trim (catalog.cpp out_gain)
    g3 = lambda x: f"{x:.3g}"
    f2 = lambda x, d=1: "–" if x is None or (isinstance(x, float) and not np.isfinite(x)) else f"{x:.{d}f}"
    md = ["# Tuned (perceptual) vs measured surface roughness", "",
          "Tuned: the presets set by ear (surface_set 0). Measured: h_rms set so that R_a after a 0.8 mm "
          "cut-off matches published values (surface_set 1); everything else is the same. "
          "R_a model: the model's profile filtered as a stylus measurement would be (ISO 16610-21, 0.8 mm). "
          "Slide level: median change over the Unity demo's objects at 0.3 and 1 m/s (Measured also drops the "
          "-18 dB output trim, so a surface whose roughness is unchanged still gains 18 dB). "
          "Landings: a 20 cm wooden box sliding at 0.5 m/s, contact landings per second.", "",
          "| surface | h_rms tuned / measured, um | R_a model tuned / measured, um | R_a published, um | "
          "slide level change, dB (from roughness alone) | landings/s tuned / measured |", "|---|---|---|---|---|---|"]
    for r in rows:
        lvl = r.get("slide_level_change_db")
        lvl_s = f"{lvl:+.1f} ({lvl - TRIM_DB + 0.0:+.1f})".replace("-0.0", "+0.0") if lvl is not None and np.isfinite(lvl) else "–"
        md.append(f"| {r['surface']} | {f2(r['h_tuned'], 2)} / {f2(r['h_measured'], 2)} | "
                  f"{g3(r['ra_tuned'])} / {g3(r['ra_measured'])} | {r['ra_published']} | {lvl_s} | "
                  f"{f2(r.get('landings_tuned'), 0)} / {f2(r.get('landings_measured'), 0)} |")
    md += ["", "Agreement with the recorded slides (135 files, 5 boards x 9 objects x 3 speeds; "
           "proto/analysis/slide_grid.py). Lower is better except kurtosis, which should match the recordings.", "",
           "| measure | tuned | measured |", "|---|---|---|"]
    for key, label in metrics:
        lab = label % f"{rec_kurt:.2f}" if "%s" in label else label
        md.append(f"| {lab} | {f2(S0.get(key), 2)} | {f2(S1.get(key), 2)} |")
    (OUT / "table.md").write_text("\n".join(md) + "\n", encoding="utf-8")

    with open(OUT / "table.csv", "w", encoding="utf-8", newline="") as f:
        keys = ["surface", "slug", "h_tuned", "h_measured", "ra_tuned", "ra_measured", "ra_published",
                "source", "slide_level_change_db", "landings_tuned", "landings_measured"]
        w = csv.DictWriter(f, fieldnames=keys, extrasaction="ignore")
        w.writeheader()
        for r in rows:
            w.writerow(r)
        f.write("\nmeasure,tuned,measured\n")
        for key, label in metrics:
            f.write(f"\"{key}\",{S0.get(key, '')},{S1.get(key, '')}\n")

    tex = [r"% generated by proto/analysis/surface_sets.py -- do not edit by hand",
           r"\begin{table*}[t]", r"\centering", r"\footnotesize",
           r"\caption{Tuned (perceptual) and measured surface roughness. $R_a$ of the model after a "
           r"\SI{0.8}{\milli\metre} cut-off. Slide level: median change over the demonstration's objects "
           r"(Measured also omits the slide's output trim). Landings: a \SI{20}{\centi\metre} wooden box "
           r"sliding at \SI{0.5}{\metre\per\second}.}",
           r"\label{tab:surface_sets}",
           r"\begin{tabular}{lrrrrlrr}", r"\hline",
           r"Surface & \multicolumn{2}{c}{$h_{\mathrm{rms}}$ (\si{\micro\metre})} & "
           r"\multicolumn{2}{c}{$R_a$ model (\si{\micro\metre})} & $R_a$ published (\si{\micro\metre}) & "
           r"Level (\si{\decibel}) & Landings (\si{\per\second}) \\",
           r" & tuned & measured & tuned & measured & & total (roughness) & tuned / measured \\", r"\hline"]
    for r in rows:
        lvl = r.get("slide_level_change_db")
        PUB = re.sub(r"(\d)-(\d)", lambda m: m.group(1) + "--" + m.group(2), r["ra_published"]).replace(";", ",")
        tex.append(f"{r['surface']} & {f2(r['h_tuned'], 2)} & {f2(r['h_measured'], 2)} & "
                   f"{g3(r['ra_tuned'])} & {g3(r['ra_measured'])} & "
                   f"{PUB}~\\cite{{{r['source'].replace(' ', '')}}} & "
                   f"{(f'${lvl:+.1f}$ (${lvl - TRIM_DB:+.1f}$)') if lvl is not None and np.isfinite(lvl) else '--'} & "
                   f"{f2(r.get('landings_tuned'), 0).replace('–', '--')} / {f2(r.get('landings_measured'), 0).replace('–', '--')} \\\\")
    tex += [r"\hline", r"\end{tabular}", r"\end{table*}"]
    (OUT / "table.tex").write_text("\n".join(tex) + "\n", encoding="utf-8")
    print("\n".join(md))
    return 0


if __name__ == "__main__":
    sys.exit(main())
