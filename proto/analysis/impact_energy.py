"""Energy bookkeeping and peak pressure of one impact (paper Sec. 6,
"Energy and Level"; rolling_sliding_vs_recordings.md Sec. 12).

Case: the large steel ball (r = 30 mm, the plug-in's default "Steel ball L")
dropped at 2 m/s onto the varnished wooden floor bay (2.4 x 1.2 m, 22 mm),
restitution calibrated as in the scenes. Reports:
  - kinetic energy the ball loses, 1/2 M (v_in^2 - v_out^2);
  - vibration energy in the floor's modes at the end of the contact (time T):
    the same force drives every mode, so a lightly damped mode starting at
    rest holds |sum f(t) exp(-d_n (T - t)) exp(-i w_n t) dt|^2 / (2 m_n);
  - sound energy radiated by the floor: W = 2 pi r^2 p^2 / (rho c) over a
    hemisphere at r = 1 m, integrated over the floor's pressure (modes +
    forced radiation), and as a share of the floor's vibration energy;
  - the same estimate from the radiation damping alone, sum of
    E_n d_rad / (d_rad + d_rest), as a cross-check;
  - peak pressure of object + floor at 1 m (Pa, dB SPL).

    python -m proto.analysis.impact_energy          # current code
    python -m proto.analysis.impact_energy --head   # radiation code at git HEAD
"""
from __future__ import annotations

import importlib.util
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np

from ..core import bodies as B
from ..core import radiation as R
from ..scenes.roll import rolling_floor, solid_ball

FS = 48000
V_IN = 2.0
DUR = 3.0


def use_head_radiation() -> None:
    """Swap in proto/core/radiation.py as committed at git HEAD."""
    root = Path(__file__).resolve().parents[2]
    src = subprocess.run(["git", "show", "HEAD:proto/core/radiation.py"], cwd=root,
                         check=True, capture_output=True, text=True).stdout
    path = Path(tempfile.mkdtemp()) / "radiation_head.py"
    path.write_text(src, encoding="utf-8")
    spec = importlib.util.spec_from_file_location("radiation_head", path)
    old = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(old)
    B.sigma_of = old.sigma_of
    B.accel_to_pressure = old.accel_to_pressure
    B.radiating_area = lambda radiator, area: area


def main() -> None:
    if "--head" in sys.argv:
        use_head_radiation()
    ball = solid_ball(0.030, "metal", "steel", "large", "polished")
    floor = rolling_floor("varnished-wood-floor")
    mu = B.calibrate_mu(ball, floor, V_IN, FS)
    force, info = B.contact_pulse(ball, floor, V_IN, FS, mu)

    m = info["m_eff"]
    ball_loss = 0.5 * m * (V_IN**2 - info["v_out"]**2)

    # energy given to each floor mode by the (sim-rate) force history
    f_sim, t_sim = info["force"], info["force_t"]
    dt = t_sim[1] - t_sim[0]
    T = t_sim[-1]
    e_modes, e_rad_damp = [], 0.0
    for i, md in enumerate(floor.modes):
        w = 2 * np.pi * md.freq
        F_w = np.sum(f_sim * np.exp(-md.decay * (T - t_sim)) * np.exp(-1j * w * t_sim)) * dt
        e = abs(F_w) ** 2 / (2.0 * md.mass)
        e_modes.append(e)
        sig = float(np.ravel(B.sigma_of(floor.radiator, floor.area, md.freq))[0])
        d_rad = R.RHO_AIR * R.C_AIR * sig * floor.area / (2.0 * floor.mass)
        e_rad_damp += e * d_rad / (md.decay + d_rad)
    e_floor = float(np.sum(e_modes))

    n = int(DUR * FS)
    f_long = np.zeros(n)
    f_long[:len(force)] = force[:n]
    snd_floor = B.body_sound(floor, f_long, FS, +1.0)
    snd_ball = B.body_sound(ball, f_long, FS, -1.0)
    p_floor = snd_floor["mix"]
    e_rad = 2 * np.pi * R.R_LISTEN**2 / (R.RHO_AIR * R.C_AIR) * np.sum(p_floor**2) / FS
    p_mix = p_floor + snd_ball["mix"]
    peak = float(np.max(np.abs(p_mix)))
    peak_ball = float(np.max(np.abs(snd_ball["mix"])))
    peak_floor = float(np.max(np.abs(p_floor)))

    tag = "git HEAD radiation" if "--head" in sys.argv else "current code"
    print(f"[{tag}] {ball.description} onto {floor.description} at {V_IN} m/s")
    print(f"  mass {ball.mass:.3f} kg, rebound {info['rebound']:.3f} m/s (e = {info['rebound']/V_IN:.2f}), "
          f"contact {info['contact_time']*1e3:.2f} ms, Hunt-Crossley mu {mu:.3g} s/m, "
          f"ball modes {len(ball.modes)}")
    print(f"  ball loses             {ball_loss:6.3f} J")
    print(f"  floor modes receive    {e_floor:6.3f} J ({len(floor.modes)} modes)")
    print(f"  floor radiates (p^2)   {e_rad:6.3f} J = {100*e_rad/e_floor:4.1f} % of its vibration")
    print(f"  floor radiates (damp.) {e_rad_damp:6.3f} J = {100*e_rad_damp/e_floor:4.1f} % (modes only)")
    print(f"  peak at 1 m: mix {peak:5.1f} Pa ({20*np.log10(peak/20e-6):5.1f} dB SPL), "
          f"ball alone {peak_ball:5.1f} Pa, floor alone {peak_floor:5.1f} Pa")


if __name__ == "__main__":
    main()
