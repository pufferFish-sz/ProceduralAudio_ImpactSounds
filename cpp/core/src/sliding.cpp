#include <algorithm>
#include <cmath>
#include <complex>
#include <map>
#include <mutex>

#include "procaudio/exciters.h"

namespace pa {

static constexpr double kUpRatio = 10.0;     // upward following limit, x N/m_p
static constexpr double kRAsperity = 5e-4;   // m, asperity tip radius (landings)
static constexpr double kTOn = 3e-4;         // s, force build-up after a landing
// tanh through one exp: 1 - 2 / (e^2x + 1). MSVC's std::tanh costs ~38 ns, this
// ~14 ns; it was a quarter of a slide on a hard floor. Absolute error <= ~3e-16
// (exact at both ends: +-1); it only scales the up-force, never a lift-off test.
static inline double tanh_fast(double x) {
    const double e = std::exp(2.0 * x);
    return 1.0 - 2.0 / (e + 1.0);
}
static constexpr double kBinRatio = 1.002;   // long-pulse length grid (0.2 %)
static constexpr int kMaxBins = 128;         // long-pulse bins in use at once
static constexpr int kMaxPulse = 1 << 14;    // longest pulse (pending_ ring)
static constexpr std::size_t kMaxCancels = 8192;   // long pulses in flight

// rms of white noise through the wobble low-pass at rate fs_s, measured once
// per rate (20 s of noise) and cached: it cost ~50 ms per voice
static double wobble_rms(double fs_s, const Biquad& lp) {
    static std::mutex mtx;
    static std::map<long long, double> cache;
    std::lock_guard<std::mutex> lock(mtx);
    long long key = std::llround(fs_s);
    auto it = cache.find(key);
    if (it != cache.end()) return it->second;
    Biquad probe = lp;
    Rng r(999);
    double ss = 0.0;
    const long warm = static_cast<long>(fs_s), cnt = static_cast<long>(20.0 * fs_s);
    for (long i = 0; i < warm + cnt; ++i) {
        double y = probe.process(r.normal());
        if (i >= warm) ss += y * y;
    }
    return cache[key] = std::sqrt(ss / cnt);
}

std::vector<SplinePtr> SlideExciter::build_tables(const SlideParams& p,
                                                  const SurfaceSpec& surface) {
    const int n = std::max(1, p.n_tracks);
    std::vector<SplinePtr> tabs;
    for (int j = 0; j < n; ++j) {
        // contact sizes log-spaced over the tracks (one size = a hump at
        // v / (2 pi sigma); a spread = the recordings' flat spectrum)
        double sig = (n == 1) ? p.sigma_lo
                              : p.sigma_lo * std::pow(p.sigma_hi / p.sigma_lo,
                                                      static_cast<double>(j) / (n - 1));
        uint64_t seed = (n == 1) ? p.seed : p.seed + 101ULL * static_cast<uint64_t>(j);
        auto sp = std::make_shared<PeriodicSpline>();
        sp->build(surface_tile(surface, p.tile_points, sig, seed), kDX);
        tabs.push_back(sp);
    }
    return tabs;
}

void SlideExciter::prepare(double fs, const SlideParams& p, const SurfaceSpec& surface) {
    prepare_shared(fs, p, build_tables(p, surface));
}

void SlideExciter::prepare_from_tables(double fs, const SlideParams& p,
                                       const std::vector<std::vector<double>>& tabs) {
    std::vector<SplinePtr> sp;
    for (const auto& t : tabs) {
        auto s = std::make_shared<PeriodicSpline>();
        s->build(t, kDX);
        sp.push_back(s);
    }
    prepare_shared(fs, p, sp);
}

void SlideExciter::prepare_shared(double fs, const SlideParams& p,
                                  const std::vector<SplinePtr>& tables) {
    setup_common(fs, p);
    const double k_asp = hertz_stiffness(p.slider_mat, p.floor_mat, kRAsperity);
    tracks_.assign(tables.size(), Track{});
    for (std::size_t j = 0; j < tables.size(); ++j) {
        tracks_[j].tab = tables[j];
        tracks_[j].k_asp = k_asp;
        tracks_[j].on_len = n_on_;
    }
    // the tables' contact sizes, as build_tables lays them out
    const int n = static_cast<int>(tables.size());
    std::vector<double> sig(static_cast<std::size_t>(n));
    for (int j = 0; j < n; ++j)
        sig[static_cast<std::size_t>(j)] =
            (n == 1) ? p.sigma_lo
                     : p.sigma_lo * std::pow(p.sigma_hi / p.sigma_lo, static_cast<double>(j) / (n - 1));
    setup_hf(sig);
}

void SlideParams::set_contact(const Material& a, const Material& b) {
    // 20 kHz for a contact as stiff as E* = 1 GPa (hard pairs: above the
    // band), scaling as sqrt(E*): foam ~2.3 kHz, carpet ~0.4 kHz. A fit.
    contact_fc = 20000.0 * std::sqrt(effective_modulus(a, b) / 1e9);
}

void SlideParams::set_body(double mass, const Material& a, const Material& b) {
    // Contact stiffness of a flat face resting on a few asperity clusters,
    // k = 2 E* r with r = 5 mm (a preset): a 3 kg brick on concrete ~1 kHz, a
    // 1 kg wooden box ~0.5 kHz, anything on carpet a few tens of Hz.
    body_mass = mass;
    const double k = 2.0 * effective_modulus(a, b) * 5e-3;
    body_fc = mass > 0.0 ? std::sqrt(k / mass) / (2.0 * kPi) : 0.0;
}

void SlideParams::set_slip(const Material& a, const Material& b) {
    // the mean scored better than min(a, b) on the recorded set (slide_grid.py,
    // 2026-11-21): object loudness 12.3 vs 11.5 dB rms, boards 16.9 vs 17.2,
    // band shape 9.5 vs 10.6 dB
    stick = 0.5 * (a.stick + b.stick);
    // the finer-grained face sets the rhythm: rubber on glass hisses (rubber's
    // dense slips), glass on glass chatters (recorded kurtosis 4 vs 50)
    const Material& s = a.slip_len <= b.slip_len ? a : b;
    slip_len = s.slip_len;
    slip_tau = s.slip_tau;
}

void SlideExciter::setup_hf(const std::vector<double>& sigmas) {
    slip_on_ = p_.slip_gain > 0.0 && p_.stick > 0.0 && p_.slip_len > 0.0;
    slip_state_ = 0.0;
    slip_decay_ = std::exp(-1.0 / (std::max(p_.slip_tau, 1e-7) * fs_));
    slip_rng_ = Rng(p_.seed + 9001);
    hf_ct_on_ = p_.contact_fc > 0.0 && p_.contact_fc < 0.45 * fs_;
    if (hf_ct_on_) {
        hf_ct_.lowpass(p_.contact_fc, fs_);
        tr_ct_.lowpass(p_.contact_fc, fs_);
    }
    hf_on_ = p_.hf_gain > 0.0 && p_.rough_h_rms > 0.0 && !sigmas.empty();
    hf_v_ = -1.0;
    hf_std_ = 0.0;
    hf_count_ = 0;
    n_tilt_ = 0;
    const double gm = p_.rough_gamma;
    hf_gamma_ = p_.hf_gamma > 0.0 ? p_.hf_gamma : gm;
    if (!hf_on_) return;
    hf_rng_ = Rng(p_.seed + 7001);
    // tables' roughness PSD (one-sided, per 1/m): the fractal part of
    // surface_tile, unit rms over k = 10 .. 1 / (2 kDX), times h_rms^2 (1 - share)
    const double k_lo = 10.0, k_nyq = 0.5 / kDX;
    const double band = (std::pow(k_lo, 1.0 - gm) - std::pow(k_nyq, 1.0 - gm)) / (gm - 1.0);
    auto S_tab = [&](double k) {
        return p_.rough_h_rms * p_.rough_h_rms * (1.0 - p_.rough_share) * std::pow(k, -gm) / band;
    };
    // crossover: where the tracks' mean contact-average power gain
    // exp(-(2 pi k sigma)^2) has fallen to 1/2 (bisection in log k)
    auto avg_gain = [&](double k) {
        double g = 0.0;
        for (double sg : sigmas) g += std::exp(-std::pow(2.0 * kPi * k * sg, 2.0));
        return g / static_cast<double>(sigmas.size());
    };
    double lo = std::log(1.0), hi = std::log(1e8);
    for (int it = 0; it < 80; ++it) {
        const double mid = 0.5 * (lo + hi);
        (avg_gain(std::exp(mid)) > 0.5 ? lo : hi) = mid;
    }
    hf_kx_ = std::min(std::exp(0.5 * (lo + hi)), 0.5 * k_nyq);   // the grid also limits the tables
    // thin-walled slider: one-pole low-pass at Z / (2 pi m_eff), m_eff below
    hf_z_a_ = 0.0;
    hf_z_y_ = 0.0;
    // noise std at the output rate, from the force PSD at f_ref:
    //   S_F(f_ref) = m^2 (2 pi f_ref)^4 S_tab(k_x) (f_ref / k_x)^-g v^(g - 1)
    //   std = sqrt(S_F fs / 2) = hf_c_ v^((g - 1) / 2)
    // m: the tracks are independent, so their force powers add: m_p / sqrt(n)
    const double f_ref = 1000.0;
    const double m_eff = p_.m_p / std::sqrt(static_cast<double>(sigmas.size()));
    const double w4 = std::pow(2.0 * kPi * f_ref, 4.0);
    const double S0 = m_eff * m_eff * w4 * S_tab(hf_kx_) * std::pow(f_ref / hf_kx_, -hf_gamma_);
    hf_c_ = p_.hf_gain * std::sqrt(S0 * fs_ / 2.0);
    if (p_.slider_Z > 0.0 && m_eff > 0.0) {
        const double fz = p_.slider_Z / (2.0 * kPi * m_eff);
        if (fz < 0.45 * fs_) hf_z_a_ = 1.0 - std::exp(-2.0 * kPi * fz / fs_);
    }
    // tilt: |H(f)| ~ (f / f_ref)^((4 - g) / 2) from first-order sections,
    // poles every 2 octaves from 20 Hz, zeros at pole * 4^-alpha (bilinear,
    // prewarped), normalized to 1 at f_ref
    const double alpha = 0.5 * (4.0 - hf_gamma_);
    const double R = 4.0, K = 2.0 * fs_;
    auto warp = [&](double f) { return K * std::tan(kPi * std::min(f, 0.45 * fs_) / fs_); };
    for (double fp = 20.0; fp < 0.45 * fs_ && n_tilt_ < kMaxShelves; fp *= R) {
        const double wp = warp(fp), wz = warp(fp * std::pow(R, -alpha));
        Shelf& sh = tilt_[n_tilt_++];
        sh = Shelf{};
        sh.b0 = (K + wz) / (K + wp);
        sh.b1 = (wz - K) / (K + wp);
        sh.a1 = (wp - K) / (K + wp);
    }
    const std::complex<double> z1 = std::polar(1.0, -2.0 * kPi * f_ref / fs_);
    double mag = 1.0;
    for (int i = 0; i < n_tilt_; ++i)
        mag *= std::abs((tilt_[i].b0 + tilt_[i].b1 * z1) / (1.0 + tilt_[i].a1 * z1));
    if (n_tilt_ > 0) {
        tilt_[0].b0 /= mag;
        tilt_[0].b1 /= mag;
    }
    hf_hp_.highpass(1.0, fs_);
    hf_lp1_.lowpass(0.45 * fs_, fs_);
    hf_lp2_.lowpass(0.45 * fs_, fs_);
}

double SlideExciter::process_hf(double speed) {
    if (!hf_on_) return 0.0;
    const double v = std::abs(speed);
    if (hf_count_-- <= 0) {
        hf_count_ = 15;   // corners and level follow the speed every 16 samples
        if (v < 1e-4) {
            hf_std_ = 0.0;
        } else if (hf_v_ < 0.0 || std::abs(v - hf_v_) > 0.005 * hf_v_) {
            hf_v_ = v;
            const double fmax = 0.45 * fs_;
            hf_hp_.set_highpass(std::clamp(v * hf_kx_, 1.0, fmax), fs_);
            const double fc = std::min(1.15 * v / (2.0 * kPi * p_.hf_sigma), fmax);
            hf_lp1_.set_lowpass(fc, fs_);
            hf_lp2_.set_lowpass(fc, fs_);
            hf_std_ = hf_c_ * std::pow(v, 0.5 * (hf_gamma_ - 1.0));
        }
    }
    double x = hf_std_ * hf_rng_.normal();
    for (int i = 0; i < n_tilt_; ++i) x = tilt_[i].process(x);
    double y = hf_lp2_.process(hf_lp1_.process(hf_hp_.process(x)));
    if (hf_ct_on_) y = hf_ct_.process(y);
    if (hf_z_a_ > 0.0) {   // unity gain at DC, -6 dB/oct above f_z
        hf_z_y_ += hf_z_a_ * (y - hf_z_y_);
        y = hf_z_y_;
    }
    return y;
}

double SlideExciter::process_slip(double speed) {
    if (!slip_on_) return 0.0;
    const double v = std::abs(speed);
    double x = 0.0;
    if (v > 1e-4) {
        // events this sample: Poisson(v / (slip_len fs)), by inversion
        const double mean = v / (p_.slip_len * fs_);
        const double A = p_.slip_gain * p_.stick * std::pow(v / 0.1, 0.5 * (hf_gamma_ - 2.0));
        int k = 0;
        if (mean > 30.0) {
            k = std::max(0, static_cast<int>(std::lround(mean + std::sqrt(mean) * slip_rng_.normal())));
        } else {
            double u = slip_rng_.uniform(), pk = std::exp(-mean), cdf = pk;
            while (u > cdf && k < 200) { ++k; pk *= mean / k; cdf += pk; }
        }
        for (int i = 0; i < k; ++i)
            x += (slip_rng_.uniform() < 0.5 ? -A : A) * slip_rng_.exponential(1.0);
    }
    slip_state_ = slip_state_ * slip_decay_ + x;
    return slip_state_;
}

void SlideExciter::setup_common(double fs, const SlideParams& p) {
    p_ = p;
    fs_ = fs;
    os_ = std::max(1, p.oversample);
    fs_s_ = fs * os_;
    n_on_ = std::max(1, static_cast<int>(std::lround(kTOn * fs_s_)));
    // shared normal-force wobble: white noise through a 6 Hz 2nd-order
    // Butterworth, normalized by its rms (measured once here)
    wobble_lp_.lowpass(6.0, fs_s_);
    noise_ = Rng(p.seed + 100);
    wobble_rms_ = wobble_rms(fs_s_, wobble_lp_);
    for (long i = 0; i < static_cast<long>(fs_s_); ++i)
        wobble_lp_.process(noise_.normal());   // settle the filter
    pending_.assign(std::size_t(kMaxPulse), 0.0);
    pend_pos_ = 0;
    // long-pulse resonator bins (preallocated: process() never allocates)
    const double lg = std::log(kBinRatio);
    key0_ = static_cast<int>(std::lround(std::log(static_cast<double>(kLongPulse)) / lg));
    const int nkeys = static_cast<int>(std::lround(std::log(static_cast<double>(kMaxPulse)) / lg)) - key0_ + 2;
    bins_.assign(kMaxBins, PulseBin{});
    bin_of_key_.assign(static_cast<std::size_t>(nkeys), -1);
    active_bins_.clear();
    active_bins_.reserve(kMaxBins);
    free_bins_.clear();
    for (int b = kMaxBins - 1; b >= 0; --b) free_bins_.push_back(b);
    cancels_.clear();
    cancels_.reserve(kMaxCancels);
    step_ = 0;
    dec_.setup(os_);
    started_ = false;
    v_prev_ = v_last_ = last_out_ = 0.0;
    moving_steps_ = flight_steps_ = landings_ = 0;
    body_on_ = p.body_mass > 0.0 && p.body_fc > 0.0;
    if (body_on_) {
        const double fc = std::min(p.body_fc, 0.45 * fs_s_);
        body_lp1_.lowpass(fc, fs_s_);
        body_lp2_.lowpass(fc, fs_s_);
    }
}

double SlideExciter::process(double velocity) {
    const double dt = 1.0 / fs_s_;
    const std::size_t nt = tracks_.size();
    const double inv_n = 1.0 / static_cast<double>(nt);
    const std::size_t pend_mask = pending_.size() - 1;
    for (int jj = 1; jj <= os_; ++jj) {
        double v = v_prev_ + (velocity - v_prev_) * static_cast<double>(jj) / os_;
        double a = started_ ? (v - v_last_) * fs_s_ : 0.0;
        v_last_ = v;
        double w = wobble_lp_.process(noise_.normal()) / wobble_rms_;
        double N = p_.N0 * std::max(1.0 + p_.wobble * w, 0.2);
        double Nj = N * inv_n, mpj = p_.m_p * inv_n, a_dn = Nj / mpj;
        bool moving = std::abs(v) > 1e-4;
        if (moving) ++moving_steps_;
        double total = 0.0, ztt_sum = 0.0;
        for (Track& t : tracks_) {
            t.x += v * dt;
            double z1, z2;
            double z = t.tab->eval(t.x, &z1, &z2);
            double zt = z1 * v, ztt = z2 * v * v + z1 * a;
            ztt_sum += ztt;
            if (!started_) { t.y = z; t.yt = zt; t.contact = true; }
            double f = 0.0;
            if (!moving) {
                t.contact = true; t.y = z; t.yt = zt;
                total += Nj;
                continue;
            }
            if (t.contact) {
                if (ztt < -a_dn) {               // surface drops away: lift off
                    t.contact = false;
                    t.y = z; t.yt = zt;
                } else {
                    double a_up = kUpRatio * a_dn;
                    f = Nj + mpj * a_up * tanh_fast(ztt / a_up);
                    if (t.on_len < n_on_) f *= static_cast<double>(t.on_len) / n_on_;
                    ++t.on_len;
                    total += f;
                    continue;
                }
            }
            // flight: pressed down by N, no contact force
            ++flight_steps_;
            t.yt -= a_dn * dt;
            t.y += t.yt * dt;
            if (t.y <= z) {                      // lands: Hertz micro-impact
                double v_rel = zt - t.yt;
                if (v_rel > 0.0) {
                    ++landings_;
                    double J = mpj * v_rel;
                    double tau = hertz_contact_time(mpj, t.k_asp, v_rel);
                    int L = std::max(2, static_cast<int>(std::lround(tau * fs_s_)));
                    L = std::min<int>(L, static_cast<int>(pending_.size()) - 1);
                    // long pulses (soft floors): a resonator bin, O(1) per landing
                    if (L < kLongPulse || !add_long_pulse(J * fs_s_, L)) {
                        // half-sine pulse sin(pi (i + 1/2) / L), normalized to unit
                        // area: sum_i sin((i + 1/2) th) = 1 / sin(th / 2), th = pi / L.
                        // The sines come from a rotation recurrence (two sin() calls
                        // per sample cost too much on long pulses).
                        const double th = kPi / L;
                        const double cr = std::cos(th), sr = std::sin(th);
                        double sn = std::sin(0.5 * th), cn = std::cos(0.5 * th);
                        const double amp = J * fs_s_ * sn;   // J fs / sum
                        for (int i = 0; i < L; ++i) {
                            pending_[(pend_pos_ + static_cast<std::size_t>(i)) & pend_mask] += amp * sn;
                            const double s2 = sn * cr + cn * sr;
                            cn = cn * cr - sn * sr;
                            sn = s2;
                        }
                    }
                }
                t.contact = true; t.y = z; t.yt = zt;
                t.on_len = 0;                    // force builds up again
            }
        }
        if (body_on_) {
            // the whole body follows the AVERAGE surface under its face, below body_fc
            double zb = body_lp2_.process(body_lp1_.process(moving ? ztt_sum * inv_n : 0.0));
            const double g = 9.81, up = kUpRatio * g;
            zb = zb >= 0.0 ? up * tanh_fast(zb / up) : g * tanh_fast(zb / g);
            total += p_.body_mass * p_.body_follow * zb;
        }
        started_ = true;
        total += pending_[pend_pos_] + run_pulse_bins();
        pending_[pend_pos_] = 0.0;
        pend_pos_ = (pend_pos_ + 1) & pend_mask;
        double out;
        if (dec_.push(total - N, out)) last_out_ = out;   // DC + slow wobble are silent
    }
    v_prev_ = velocity;
    const double tracks = hf_ct_on_ ? tr_ct_.process(last_out_) : last_out_;
    return p_.out_gain * (tracks + process_hf(velocity) + process_slip(velocity));
}

bool SlideExciter::add_long_pulse(double area, int L) {
    // area: the pulse's sum over its samples (J fs_s), as the direct path
    static const double lg = std::log(kBinRatio);
    int key = static_cast<int>(std::lround(std::log(static_cast<double>(L)) / lg)) - key0_;
    key = std::clamp(key, 0, static_cast<int>(bin_of_key_.size()) - 1);
    if (cancels_.size() >= kMaxCancels) return false;   // full (never seen): direct path
    int b = bin_of_key_[static_cast<std::size_t>(key)];
    if (b < 0) {
        if (free_bins_.empty()) return false;
        b = free_bins_.back();
        free_bins_.pop_back();
        PulseBin& q = bins_[static_cast<std::size_t>(b)];
        q.L = static_cast<int>(std::lround(std::exp((key + key0_) * lg)));
        q.L = std::clamp(q.L, 2, kMaxPulse - 1);
        const double th = kPi / q.L;
        q.c2 = 2.0 * std::cos(th);
        const double sh = std::sin(0.5 * th);
        q.s2 = sh * sh;
        q.y1 = q.y2 = q.x_now = q.x_next = 0.0;
        q.pending = 0;
        q.key = key;
        bin_of_key_[static_cast<std::size_t>(key)] = b;
        active_bins_.push_back(b);
    }
    PulseBin& q = bins_[static_cast<std::size_t>(b)];
    // y[n] = c2 y[n-1] - y[n-2] + x[n] answers x = a (d[n] + d[n-1]) with
    // a sin(th (n + 1/2)) / sin(th / 2); the pulse is area sin(th/2) sin(th (n + 1/2))
    const double a = area * q.s2;
    q.x_now += a;
    q.x_next += a;
    cancels_.push_back(Cancel{step_ + q.L, b, a});   // the same two impulses, L later
    std::push_heap(cancels_.begin(), cancels_.end());
    ++q.pending;
    return true;
}

double SlideExciter::run_pulse_bins() {
    // due cancellations: the pulse's two impulses again, at L and L + 1
    while (!cancels_.empty() && cancels_.front().t == step_) {
        const Cancel c = cancels_.front();
        std::pop_heap(cancels_.begin(), cancels_.end());
        cancels_.pop_back();
        PulseBin& q = bins_[static_cast<std::size_t>(c.bin)];
        q.x_now += c.a;
        q.x_next += c.a;
        --q.pending;
    }
    double sum = 0.0;
    for (std::size_t i = 0; i < active_bins_.size();) {
        PulseBin& q = bins_[static_cast<std::size_t>(active_bins_[i])];
        const double x = q.x_now;
        q.x_now = q.x_next;
        q.x_next = 0.0;
        const double y = q.c2 * q.y1 - q.y2 + x;
        q.y2 = q.y1;
        q.y1 = y;
        sum += y;
        if (q.pending == 0 && q.x_now == 0.0) {   // every pulse has ended: exactly 0 from here
            bin_of_key_[static_cast<std::size_t>(q.key)] = -1;
            free_bins_.push_back(active_bins_[i]);
            active_bins_[i] = active_bins_.back();
            active_bins_.pop_back();
            continue;
        }
        ++i;
    }
    ++step_;
    return sum;
}

double SlideExciter::lift_off_fraction() const {
    return moving_steps_ ? static_cast<double>(flight_steps_) /
                               (static_cast<double>(moving_steps_) * tracks_.size())
                         : 0.0;
}

double SlideExciter::landings_per_second() const {
    return moving_steps_ ? landings_ / (moving_steps_ / fs_s_) / tracks_.size() : 0.0;
}

}  // namespace pa
