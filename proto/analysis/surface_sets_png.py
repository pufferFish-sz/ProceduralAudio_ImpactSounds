"""PNG images of the two tuned-vs-measured tables (proto/analysis/surface_sets.py).

    python -m proto.analysis.surface_sets_png
writes proto/renders/surface_sets/table1_roughness.png and table2_recordings.png.
Needs matplotlib.
"""
from __future__ import annotations

import csv
import re
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "proto" / "renders" / "surface_sets"
import math
TRIM_DB = 20 * math.log10(1 / 0.127)   # the tuned set's slide output trim (out_gain 0.127)

HEAD_BG, HEAD_FG, ROW_A, ROW_B, EDGE = "#2f3e55", "white", "#ffffff", "#f1f4f8", "#c9d1dc"
WIN_BG = "#dff0e2"


def read_tables():
    text = (OUT / "table.csv").read_text(encoding="utf-8")
    first, second = text.split("\n\n", 1)
    rows = list(csv.DictReader(first.splitlines()))
    metrics = list(csv.DictReader(second.strip().splitlines()))
    return rows, metrics


def num(s):
    try:
        return float(s)
    except (TypeError, ValueError):
        return None


def g3(x):
    return "–" if x is None else f"{x:.3g}"


def draw(path, title, note, header, body, col_w, highlight=None):
    """A styled table: header row, banded rows, optional per-cell highlight."""
    n_rows = len(body) + 1
    note_lines = len(note.splitlines())
    fig_w = sum(col_w) + 0.2
    fig_h = 0.42 * n_rows + 0.95 + 0.2 * note_lines
    fig = plt.figure(figsize=(fig_w, fig_h), dpi=200)
    ax = fig.add_axes([0.01, 0.02, 0.98, 0.98])
    ax.axis("off")
    ax.set_xlim(0, fig_w)
    ax.set_ylim(0, fig_h)
    y = fig_h - 0.42
    ax.text(0.08, y, title, fontsize=12.5, fontweight="bold", va="center", color="#1c2533")
    y -= 0.25
    ax.text(0.08, y, note, fontsize=7.6, va="top", color="#4a5568", linespacing=1.4)
    y -= 0.2 * note_lines + 0.32
    row_h = 0.42
    for r, cells in enumerate([header] + body):
        x = 0.08
        for c, cell in enumerate(cells):
            w = col_w[c] - (0.16 if c == len(cells) - 1 else 0) * 0
            if r == 0:
                bg, fg, wt = HEAD_BG, HEAD_FG, "bold"
            else:
                bg = ROW_A if r % 2 else ROW_B
                if highlight and highlight(r - 1, c):
                    bg = WIN_BG
                fg, wt = "#1c2533", "normal"
            ax.add_patch(plt.Rectangle((x, y - row_h / 2), col_w[c] - 0.02, row_h,
                                       facecolor=bg, edgecolor=EDGE, linewidth=0.6))
            ax.text(x + 0.08 if c == 0 else x + (col_w[c] - 0.02) / 2, y, cell,
                    ha="left" if c == 0 else "center", va="center", fontsize=8.2 if r else 8.0,
                    color=fg, fontweight=wt)
            x += col_w[c]
        y -= row_h
    fig.savefig(path, facecolor="white")
    plt.close(fig)


def main() -> int:
    rows, metrics = read_tables()

    # ---------------------------------------------------------- table 1
    header = ["Surface", "Roughness height (rms), µm\ntuned / measured", "Model R_a, µm\ntuned / measured",
              "Published R_a, µm", "Slide level change, dB\n(roughness alone)", "Landings per s\ntuned / measured"]
    body = []
    for r in rows:
        lvl = num(r["slide_level_change_db"])
        lv = "–" if lvl is None else f"{lvl:+.1f} ({lvl - TRIM_DB + 0.0:+.1f})".replace("(-0.0)", "(+0.0)")
        lt, lm = num(r["landings_tuned"]), num(r["landings_measured"])
        land = "–" if lt is None else f"{lt:,.0f} / {lm:,.0f}"
        pub = r["ra_published"].replace("; ", "\n")
        body.append([r["surface"].replace(" (recorded)", "\n(recorded board)"),
                     f"{num(r['h_tuned']):.2f} / {num(r['h_measured']):.2f}",
                     f"{g3(num(r['ra_tuned']))} / {g3(num(r['ra_measured']))}",
                     pub, lv, land])
    draw(OUT / "table1_roughness.png",
         "Table 1. Tuned (by ear) vs measured surface roughness",
         "Tuned: presets set by ear. Measured: roughness scaled so R_a after a 0.8 mm cut-off matches published values; "
         "nothing else changes.\nModel R_a: the model's profile as a stylus would read it. Slide level: median over the "
         "Unity demo's objects; in brackets without the tuned set's -18 dB trim.\nLandings: a 20 cm wooden box sliding "
         "at 0.5 m/s, contact landings per second.",
         header, body, [2.3, 2.0, 1.75, 3.0, 1.9, 1.75])

    # ---------------------------------------------------------- table 2
    label = {
        "band shape error, dB rms (250 Hz-16 kHz re 1 kHz)": ("Band-shape error, dB", "low"),
        "LTAS distance >300 Hz, dB": ("Long-term spectrum distance, dB", "low"),
        "centroid error, octaves |model/rec|": ("Centroid error, octaves", "low"),
        "speed law error, dB/doubling (median |m-r|)": ("Speed-law error, dB per doubling", "low"),
        "kurtosis >1k model (median)": ("Kurtosis above 1 kHz (recordings 5.95)", 5.95),
        "object loudness error re wood block, dB rms": ("Object loudness error, dB", "low"),
        "board loudness error re polished floor, dB rms": ("Board loudness error, dB", "low"),
    }
    body, wins = [], []
    for m in metrics:
        key = m["measure"]
        if key not in label:
            continue
        name, rule = label[key]
        t, s = num(m["tuned"]), num(m["measured"])
        body.append([name, f"{t:.2f}", f"{s:.2f}"])
        if rule == "low":
            wins.append(1 if t < s else 2 if s < t else 0)
        else:
            dt, ds = abs(t - rule), abs(s - rule)
            wins.append(1 if dt < ds else 2 if ds < dt else 0)
    draw(OUT / "table2_recordings.png",
         "Table 2. Agreement with the 135 recorded slides",
         "5 boards x 9 objects x 3 speeds (proto/analysis/slide_grid.py). Lower is better, except kurtosis, which "
         "should match the recordings.\nLevels are compared relative to each other, so the output trim does not "
         "matter. Green: the better set for that measure.",
         ["Measure", "Tuned (by ear)", "Measured roughness"], body, [3.6, 1.7, 1.9],
         highlight=lambda r, c: c > 0 and wins[r] == c)
    print(OUT / "table1_roughness.png")
    print(OUT / "table2_recordings.png")
    return 0


if __name__ == "__main__":
    sys.exit(main())
