// Contact exciters: they turn motion into a contact-force signal (N) that
// drives SoundingBody objects.
//   simulate_impact_implicit  proto impact._simulate_implicit
//   RollExciter               proto rolling.roll_force, streaming
//   SlideExciter              proto slide_profile.profile_slide_force
//                             (model C: tracks, oversampling), streaming
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "procaudio/core.h"
#include "procaudio/dsp.h"
#include "procaudio/profile.h"

namespace pa {

// ------------------------------------------------------------ impact

struct ImpactResult {
    std::vector<double> force;   // N, at fs, from first contact to separation
    double contact_time = 0.0;   // s, first contiguous contact
    double f_max = 0.0;
    double v_out = 0.0;          // striker velocity after (negative = rebound)
    int n_contacts = 0;
    bool stable = true;
};

// Striker (mass m_s, speed v_in) into a modal resonator, Hunt-Crossley
// force f = k x^alpha + lam x^alpha xdot (f >= 0), trapezoidal (bilinear)
// discretization, one scalar implicit solve per sample (bracketed Newton).
// `oversample` > 1 runs the solve at oversample * fs and block-averages the
// force back to fs (proto contact.force_at_rate: preserves the impulse).
ImpactResult simulate_impact_implicit(double m_s, double v_in, double k,
                                      double alpha, double lam,
                                      const std::vector<Mode>& modes, double fs,
                                      double t_contact_max = 0.05,
                                      int oversample = 1);

// ------------------------------------------------------------ rolling

struct RollParams {
    double radius = 0.02;     // m
    double mass = 0.1;        // kg
    double k = 1e8;           // contact law k (N/m^alpha)
    double alpha = 1.5;       // 1.5 sphere (Hertz point), 1.0 cylinder (line)
    double zeta = 0.22;       // contact damping ratio (micro-landing restitution)
    double track_width = 0.0; // m, line-contact length (0 = point contact)
    double t_on = 3e-4;       // s, damping build-up after touchdown
    int oversample = 0;       // 0 = auto (4..16 from the contact resonance)
    uint64_t seed = 0;
    std::size_t tile_points = std::size_t(1) << 17;   // 2.6 m surface tile
};

// One vertical degree of freedom riding the circle-dilated, contact-averaged
// surface tile plus the object's rim profile; Kelvin-Voigt contact with the
// touchdown ramp. process(): one audio-rate speed sample (m/s, >= 0) in, one
// normal-force fluctuation sample (N, f - m g) out. Output lags the Python
// batch version by Decimator::kDelay samples.
using SplinePtr = std::shared_ptr<const PeriodicSpline>;

// Read-only tables of one rolling object on one surface. They depend on the
// object (radius, Hertz contact width, rim) and the surface, not on fs or on
// the instance, so a cache can build them once and share them.
struct RollTables {
    SplinePtr surface, rim;
};

class RollExciter {
public:
    // build the tables (off the audio thread: FFTs + circle dilation)
    static RollTables build_tables(const RollParams& p, const SurfaceSpec& surface,
                                   const RimSpec& rim);
    void prepare(double fs, const RollParams& p, const SurfaceSpec& surface,
                 const RimSpec& rim);
    // shared tables from build_tables (cheap: no table work)
    void prepare_shared(double fs, const RollParams& p, const RollTables& tables);
    // golden tests: use given (already dilated + smoothed) periodic tables
    void prepare_from_tables(double fs, const RollParams& p,
                             const std::vector<double>& surface_tab,
                             const std::vector<double>& rim_tab, double rim_dx);
    double process(double speed);
    // diagnostics (since prepare)
    double airborne_fraction() const;
    double landings_per_second() const;
    double contact_resonance_hz() const { return f_contact_; }
    double contact_resonance_used_hz() const { return f_contact_used_; }
    int oversample() const { return os_; }
private:
    void setup_contact(double fs, const RollParams& p, double* a_hertz);
    void reset_state();
    RollParams p_;
    SplinePtr surf_, rim_;
    Decimator dec_;
    int os_ = 4;
    double fs_ = 48000.0, fs_s_ = 0.0, k_ = 0.0, d0_ = 0.0, c0_ = 0.0, ce_ = 0.0;
    double f_contact_ = 0.0, f_contact_used_ = 0.0;
    int n_on_ = 1, on_len_ = 1, min_flight_ = 1, off_len_ = 0;
    bool started_ = false, was_off_ = false;
    double x_ = 0.0, y_ = 0.0, yd_ = 0.0, v_prev_ = 0.0, last_out_ = 0.0;
    long long steps_ = 0, airborne_ = 0, landings_ = 0, moving_samples_ = 0;
};

// ------------------------------------------------------------ sliding

struct SlideParams {
    double N0 = 1.0;          // N, normal force (weight)
    double m_p = 0.010;       // kg, contact mass (all tracks together)
    Material slider_mat, floor_mat;
    double wobble = 0.15;     // +- normal-force variation (< 6 Hz)
    int n_tracks = 1;         // asperity contact tracks under a flat face
    double sigma_lo = 1e-4;   // m, contact sizes, log-spaced over the tracks
    double sigma_hi = 1e-4;
    int oversample = 1;
    uint64_t seed = 0;
    std::size_t tile_points = std::size_t(1) << 18;   // 5.2 m surface tile
    // Micro-roughness band (hf_gain 0 = off, the golden-test reference).
    // The tracks' tables only hold roughness down to the contact sizes
    // sigma_lo..sigma_hi (tens of um): their force dies above ~v / (2 pi
    // sigma), a few hundred Hz at hand speeds, while real slides stay flat
    // to ~10 kHz. The band continues the same roughness spectrum past that
    // point as shaped noise, with no table: force PSD
    //   S_F(f) = m^2 (2 pi f)^4 S_z(f / v) / v,
    //   S_z(k) = S_z(k_x) (k / k_x)^-hf_gamma above the crossover k_x,
    // high-passed at k_x (where the tables hand over) and low-passed at
    // v / (2 pi hf_sigma). Its level grows as v^((hf_gamma - 1) / 2) and its
    // force spectrum slopes as f^(4 - hf_gamma).
    // Overall gain on the slide force (1 = as computed). The recordings
    // compare levels only RELATIVELY, so the absolute level is a calibration:
    // the catalog keeps it where the micro band's arrival found it (the demo's
    // FMOD mix was set by ear against that level).
    double out_gain = 1.0;
    // Whole-body following (body_mass 0 = off). Below the contact resonance
    // body_fc = sqrt(k_c / M) / 2 pi the WHOLE slider rides the surface's coarse
    // roughness (averaged over its tracks), so that part of the force scales
    // with its mass: F = M z''_avg, low-passed at body_fc, unable to pull
    // (>= -M g) and soft-limited above. The tracks' small contact mass m_p is
    // what follows above it. Without this a 3 kg brick and a 50 g block sound
    // equally light: no rumble (a slid brick has 27-69 % of its energy below
    // 300 Hz: brick_small / brick_grainy.wav). set_body().
    double body_mass = 0.0, body_fc = 0.0;
    // the share of the tracks' coarse-roughness acceleration the whole body
    // follows: a face bridges most asperities and rests on a few (fit to the
    // brick recordings' low-frequency share)
    double body_follow = 1.0;
    void set_body(double mass, const Material& a, const Material& b);
    double hf_gain = 0.0;     // amplitude multiplier on the physical level
    double hf_gamma = 0.0;    // micro-roughness PSD slope (0: rough_gamma)
    double hf_sigma = 1e-6;   // m, micro contact size (upper cutoff)
    // Contact softness: the micro band is low-passed (2nd order) at
    // contact_fc (Hz; 0 = none). A soft covering (foam, carpet) cannot push
    // the slider through micro-roughness at kHz rates. set_contact().
    double contact_fc = 0.0;
    // Thin-walled slider (slider_Z > 0: its face's point impedance, N s/m):
    // the micro band's force is m (2 pi f)^2 z only while the face is stiffer
    // than the contact mass; above f_z = Z / (2 pi m) the sheet gives way and
    // the force falls a further 6 dB/oct (one-pole low-pass). A 1 mm tin box
    // bottom: ~2.5 kHz (metal box slide references are dark, centroid
    // 0.4-0.8 kHz). Solid bodies: 0, no limit.
    double slider_Z = 0.0;
    // Slip band (slip_gain 0 = off): stick-slip micro-slips as a shot noise,
    // events every slip_len of travel (Poisson), each a +-exp(-t / slip_tau)
    // force pulse with an exponentially distributed size of mean
    //   A(v) = slip_gain * stick * (v / 0.1 m/s)^((hf_gamma - 2) / 2)  (N),
    // so its power follows the same v^(hf_gamma - 1) as the micro band.
    // Dense short slips (rubber, foam) are a bright hiss; sparse ones
    // (mirror-smooth glass or metal on itself) a chatter. set_slip().
    double slip_gain = 0.0, stick = 0.0, slip_len = 1e-3, slip_tau = 20e-6;
    void set_contact(const Material& a, const Material& b);
    void set_slip(const Material& a, const Material& b);
    // roughness of the surface the tables were built from (set_roughness)
    double rough_h_rms = 0.0, rough_gamma = 2.6, rough_share = 0.0;
    void set_roughness(const SurfaceSpec& s) {
        rough_h_rms = s.h_rms;
        rough_gamma = s.gamma;
        rough_share = s.reson_share;
    }
};

// Surface-profile slide exciter. process(): one SIGNED audio-rate velocity
// sample (m/s; back-and-forth strokes re-trace the same patch) in, one
// normal-force fluctuation sample (N, f - N) out.
class SlideExciter {
public:
    // one table per track (surface, contact size, seed); shareable
    static std::vector<SplinePtr> build_tables(const SlideParams& p,
                                               const SurfaceSpec& surface);
    void prepare(double fs, const SlideParams& p, const SurfaceSpec& surface);
    void prepare_shared(double fs, const SlideParams& p,
                        const std::vector<SplinePtr>& tables);
    // golden tests: one given periodic table per track
    void prepare_from_tables(double fs, const SlideParams& p,
                             const std::vector<std::vector<double>>& tabs);
    double process(double velocity);
    double lift_off_fraction() const;
    double landings_per_second() const;
private:
    struct Track {
        SplinePtr tab;
        double x = 0.0, y = 0.0, yt = 0.0;
        bool contact = true;
        int on_len = 0;
        double k_asp = 0.0;
    };
    void setup_common(double fs, const SlideParams& p);
    void setup_hf(const std::vector<double>& sigmas);
    double process_hf(double speed);
    double process_slip(double speed);
    Biquad hf_ct_;            // contact softness low-pass
    // The same contact low-pass on the tracks' force (following, landings,
    // whole-body term): a soft covering cannot push the slider through its
    // pile at kHz rates either (2026-11-22; plugin_body_design.md Part 13).
    Biquad tr_ct_;
    double hf_z_a_ = 0.0, hf_z_y_ = 0.0;   // thin-slider one-pole (a = 0: off)
    bool hf_ct_on_ = false;
    bool slip_on_ = false;
    double slip_state_ = 0.0, slip_decay_ = 0.0;
    Rng slip_rng_{0};
    // micro-roughness band, at the output rate
    struct Shelf {   // first-order section (tilt filter)
        double b0 = 1, b1 = 0, a1 = 0, x1 = 0, y1 = 0;
        double process(double x) {
            double y = b0 * x + b1 * x1 - a1 * y1;
            x1 = x; y1 = y;
            return y;
        }
    };
    static constexpr int kMaxShelves = 8;
    Shelf tilt_[kMaxShelves];
    int n_tilt_ = 0;
    Biquad hf_hp_, hf_lp1_, hf_lp2_;
    Rng hf_rng_{0};
    bool hf_on_ = false;
    double hf_kx_ = 0.0;      // 1/m, crossover from the tables
    double hf_c_ = 0.0;       // noise std = hf_c_ * v^((hf_gamma - 1) / 2)
    double hf_gamma_ = 2.6, hf_v_ = -1.0, hf_std_ = 0.0;
    int hf_count_ = 0;
    // Long landing pulses (soft floors: a rug's contacts last ~70 ms, 14k
    // samples at fs_s, and land ~8000 times a second) as resonator bins
    // instead of sample-by-sample writes. A half-sine pulse of length L is the
    // impulse response of a 2-pole resonator at th = pi / L driven by two
    // equal impulses (at 0 and 1), cancelled exactly by the same two impulses
    // delayed by L. Pulses are grouped by length on a 0.2 % grid: each keeps
    // its impulse (area) exactly, its duration within +-0.1 %. Pulses shorter
    // than kLongPulse (hard floors, the golden cases) keep the direct writes.
    // The cancellations wait in one min-heap by time (a rug keeps ~700 pulses
    // in flight, over 1000 of them in one bin).
    static constexpr int kLongPulse = 1024;
    struct PulseBin {
        int L = 0, key = -1, pending = 0;   // pending: cancellations in the heap
        double c2 = 0.0, s2 = 0.0;          // 2 cos(th), sin^2(th / 2)
        double y1 = 0.0, y2 = 0.0, x_now = 0.0, x_next = 0.0;
    };
    struct Cancel {
        long long t;
        int bin;
        double a;
        bool operator<(const Cancel& o) const { return t > o.t; }   // std heap: earliest on top
    };
    bool add_long_pulse(double area, int L);   // false: no room, write directly
    double run_pulse_bins();
    std::vector<PulseBin> bins_;
    std::vector<Cancel> cancels_;              // heap, capacity reserved in setup
    std::vector<int> bin_of_key_, active_bins_, free_bins_;
    int key0_ = 0;
    long long step_ = 0;
    SlideParams p_;
    std::vector<Track> tracks_;
    Decimator dec_;
    Biquad wobble_lp_;
    Rng noise_{0};
    std::vector<double> pending_;   // landing pulses, ring buffer at fs_s
    std::size_t pend_pos_ = 0;
    int os_ = 1, n_on_ = 1;
    double fs_ = 48000.0, fs_s_ = 48000.0, wobble_rms_ = 1.0;
    double v_prev_ = 0.0, v_last_ = 0.0, last_out_ = 0.0;
    Biquad body_lp1_, body_lp2_;   // whole-body following, at fs_s
    bool body_on_ = false;
    bool started_ = false;
    long long moving_steps_ = 0, flight_steps_ = 0, landings_ = 0;
};

}  // namespace pa
