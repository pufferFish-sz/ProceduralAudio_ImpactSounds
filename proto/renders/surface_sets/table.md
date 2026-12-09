# Tuned (perceptual) vs measured surface roughness

Tuned: the presets set by ear (surface_set 0). Measured: h_rms set so that R_a after a 0.8 mm cut-off matches published values (surface_set 1); everything else is the same. R_a model: the model's profile filtered as a stylus measurement would be (ISO 16610-21, 0.8 mm). Slide level: median change over the Unity demo's objects at 0.3 and 1 m/s (Measured also drops the -18 dB output trim, so a surface whose roughness is unchanged still gains 18 dB). Landings: a 20 cm wooden box sliding at 0.5 m/s, contact landings per second.

| surface | h_rms tuned / measured, um | R_a model tuned / measured, um | R_a published, um | slide level change, dB (from roughness alone) | landings/s tuned / measured |
|---|---|---|---|---|---|
| sanded wood floor | 6.00 / 31.30 | 0.617 / 3.22 | 2.2-4.7 (oiled floors); 1.0-5.3 (sanded P120-P180) | +30.2 (+12.3) | 20 / 1712 |
| varnished wood floor | 1.50 / 7.28 | 0.0721 / 0.35 | 0.3-0.4 (polyurethane floors); 0.5-7 (varnished veneer) | +22.5 (+4.6) | 0 / 9 |
| glazed tiles | 0.50 / 9.59 | 0.0991 / 1.9 | 0.21-7.8; mean 1.9 of 23 porcelain floors | +23.2 (+5.3) | 1 / 1639 |
| steel deck | 1.50 / 4.49 | 0.418 / 1.25 | 0.88-1.78 (hot-rolled, pickled) | +22.5 (+4.6) | 86 / 1003 |
| wood / bamboo board (recorded) | 4.00 / 40.10 | 0.321 / 3.22 | 2.2-4.7 (oiled wood) | – | – / – |
| steel plate (recorded) | 3.00 / 7.51 | 0.5 / 1.25 | 0.88-1.78 | – | – / – |
| glass (recorded) | 0.02 / 0.02 | 0.000198 / 0.000198 | 0.0003-0.002 | – | – / – |
| rough concrete | 60.00 / 60.00 | 1.94 / 1.94 | none (spectrum: H = 0.9) | +17.9 (+0.0) | – / – |

Agreement with the recorded slides (135 files, 5 boards x 9 objects x 3 speeds; proto/analysis/slide_grid.py). Lower is better except kurtosis, which should match the recordings.

| measure | tuned | measured |
|---|---|---|
| band shape error, dB | 11.45 | 12.16 |
| long-term spectrum distance, dB | 9.07 | 9.07 |
| centroid error, octaves | 0.70 | 0.76 |
| speed-law error, dB per doubling | 2.25 | 2.54 |
| kurtosis above 1 kHz (recordings: 5.95) | 5.46 | 5.12 |
| object loudness error, dB | 11.16 | 9.61 |
| board loudness error, dB | 14.68 | 13.80 |
