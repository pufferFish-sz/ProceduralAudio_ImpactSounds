# Cardboard box drops: recordings vs model, before and after the cavity

Listening set for the box cavity change (2026-12-09). Not needed by any script.

- `<Box>_<h>_1_recording.wav`: the recordings in `audio recordings/processed/Drop`
  (iPhone, 180 cm away; each one normalized by the recorder).
  Small 15 x 8 x 16.5 cm, Medium 37.5 x 28.2 x 14.5 cm, Large 46.2 x 57 x 31.2 cm.
- `_2_model_before` / `_3_model_after`: the model, the same box (4 mm board)
  dropped from that height on a polished 30 cm concrete slab. Each file is
  normalized to -6 dBFS peak, so these compare timbre only.
- `unity_fmod/`: the demo's three cardboard boxes (40, 50, 60 cm) dropped from
  60 cm (3.4 m/s), rendered through the real FMOD banks and plug-in at 2 m,
  before and after: true levels. A steel ball's drop is the level reference.

The recorded small box keeps the old model (its trapped air is a weak spring
next to its faces), so its before and after are the same. The demo's smallest
box (40 cm) does change.
