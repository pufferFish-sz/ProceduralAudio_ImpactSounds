#include "procaudio/bodies.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace pa {

// ------------------------------------------------------------ shapes

static const double kBeamBetaL[] = {4.730041, 7.853205, 10.995608, 14.137165,
                                    17.278760, 20.420352, 23.561945, 26.703538};

static double beam_mode_shape(int n, double x_frac) {
    double bl = kBeamBetaL[n], bx = bl * x_frac;
    double sigma = (std::cosh(bl) - std::cos(bl)) / (std::sinh(bl) - std::sin(bl));
    return std::cosh(bx) + std::cos(bx) - sigma * (std::sinh(bx) + std::sin(bx));
}

std::vector<Mode> bar_modes(double length, double width, double thickness,
                            const Material& mat, double strike, int n_modes,
                            double* mass_out) {
    double area = width * thickness, I_over_A = thickness * thickness / 12.0;
    double M = mat.rho * area * length;
    double c = std::sqrt(mat.E / mat.rho);
    std::vector<Mode> modes;
    for (int n = 0; n < std::min(n_modes, 8); ++n) {
        double f = kBeamBetaL[n] * kBeamBetaL[n] / (2.0 * kPi * length * length) * c *
                   std::sqrt(I_over_A);
        double phi = beam_mode_shape(n, strike), phi2 = phi * phi;
        if (f > kFMax || phi2 < 1e-4) continue;
        modes.push_back({f, material_damping(f, mat.tan_phi), 1.0, M / phi2});
    }
    if (mass_out) *mass_out = M;
    return modes;
}

Body block_body(double a, double b, double c, const std::string& material_name,
                double strike) {
    Material mat = material(material_name);
    if (mat.tan_phi <= 0.0) mat.tan_phi = 0.004;     // stone-like solids (concrete entry is surface-only)
    Body body;
    const double M = mat.rho * a * b * c;
    const double cl = std::sqrt(mat.E / mat.rho);
    // Timoshenko: f = f_EB / sqrt(1 + (beta_n r / a)^2 (1 + E / (kappa G))), kappa = 5/6
    const double shear = 1.0 + 2.0 * (1.0 + mat.nu) / (5.0 / 6.0);
    auto bending = [&](double t, double mass_scale) {
        const double r = t / std::sqrt(12.0);
        for (int n = 0; n < 6; ++n) {
            const double bl = kBeamBetaL[n];
            double f = bl * bl / (2.0 * kPi * a * a) * cl * r;
            f /= std::sqrt(1.0 + std::pow(bl * r / a, 2.0) * shear);
            const double phi = beam_mode_shape(n, strike), phi2 = phi * phi;
            if (f > kFMax || phi2 < 1e-4) continue;
            body.modes.push_back({f, material_damping(f, mat.tan_phi), 1.0, mass_scale * M / phi2});
        }
    };
    bending(c, 1.0);   // across the height: the bottom face's push drives these
    bending(b, 4.0);   // across the width: weakly coupled
    for (int n = 1; n <= 2; ++n) {   // longitudinal, f = n c_L / (2 a)
        const double f = n * cl / (2.0 * a);
        if (f <= kFMax) body.modes.push_back({f, material_damping(f, mat.tan_phi), 1.0, 8.0 * M});
    }
    std::stable_sort(body.modes.begin(), body.modes.end(),
                     [](const Mode& p, const Mode& q) { return p.freq < q.freq; });
    body.mass = M;
    body.mat = material(material_name);
    body.area = a * b;
    body.contact_radius = 0.0;
    body.box_a = a; body.box_b = b; body.box_c = c;
    auto cm = [](double v) { return std::to_string(static_cast<int>(std::lround(v * 100))); };
    body.slug = material_name + "-block-" + cm(a) + "x" + cm(b) + "x" + cm(c) + "cm";
    body.description = "solid " + material_name + " block";
    return body;
}

double plate_mode_fmax(double a, double b, double thickness, const Material& mat) {
    const double D = mat.E * thickness * thickness * thickness / (12.0 * (1.0 - mat.nu * mat.nu));
    const double n20 = 0.5 * a * b * kPlateModeFMax * std::sqrt(mat.rho * thickness / D);
    return n20 <= kPlateModeBudget ? kPlateModeFMax : kPlateModeFMaxLarge;
}

// Simply supported plate modes with their indices (m, n), sorted by frequency.
struct PlateMode {
    Mode mode;
    int m, n;
};

static std::vector<PlateMode> plate_ss_modes_mn(double a, double b, double thickness,
                                                const Material& mat, double tan_phi, double x,
                                                double y, double f_max) {
    double D = mat.E * thickness * thickness * thickness / (12.0 * (1.0 - mat.nu * mat.nu));
    double M = mat.rho * a * b * thickness;
    double scale = kPi / 2.0 * std::sqrt(D / (mat.rho * thickness));
    int m_max = static_cast<int>(std::sqrt(f_max / scale) * a) + 1;
    int n_max = static_cast<int>(std::sqrt(f_max / scale) * b) + 1;
    std::vector<PlateMode> modes;
    for (int m = 1; m <= m_max; ++m)
        for (int n = 1; n <= n_max; ++n) {
            double f = scale * ((m / a) * (m / a) + (n / b) * (n / b));
            if (f > f_max) continue;
            double phi = 2.0 * std::sin(m * kPi * x) * std::sin(n * kPi * y);
            double phi2 = phi * phi;
            if (phi2 < 1e-3) continue;
            modes.push_back({{f, material_damping(f, tan_phi), 1.0, M / phi2}, m, n});
        }
    std::stable_sort(modes.begin(), modes.end(), [](const PlateMode& p, const PlateMode& q) {
        return p.mode.freq < q.mode.freq;
    });
    return modes;
}

std::vector<Mode> plate_ss_modes(double a, double b, double thickness,
                                 const Material& mat, double tan_phi, double x,
                                 double y, double f_max, double* mass_out) {
    std::vector<Mode> modes;
    for (const PlateMode& p : plate_ss_modes_mn(a, b, thickness, mat, tan_phi, x, y, f_max))
        modes.push_back(p.mode);
    if (mass_out) *mass_out = mat.rho * a * b * thickness;
    return modes;
}

// Lamb's free-sphere spheroidal equation times j_l(eta) j_l(xi) (no poles)
static double lamb_spheroidal(double eta, int l, double beta) {
    double xi = beta * eta;
    unsigned ul = static_cast<unsigned>(l);
    double jl = std::sph_bessel(ul, eta), jl1 = std::sph_bessel(ul + 1, eta);
    double xl = std::sph_bessel(ul, xi), xl1 = std::sph_bessel(ul + 1, xi);
    return (2.0 * (eta * eta * jl + (l - 1) * (l + 2) * (eta * jl1 - (l + 1) * jl))) * xi * xl1 +
           (-std::pow(eta, 4) / 2.0 + (l - 1) * (2 * l + 1) * eta * eta) * jl * xl +
           (eta * eta - 2.0 * l * (l - 1) * (l + 2)) * eta * jl1 * xl;
}

static std::vector<double> sphere_eta(int l, double nu, int n_roots) {
    double beta = std::sqrt((1.0 - 2.0 * nu) / (2.0 * (1.0 - nu)));
    std::vector<double> roots;
    const int N = 6000;
    double x0 = 0.2, x1 = 30.0, step = (x1 - x0) / (N - 1);
    double prev = lamb_spheroidal(x0, l, beta);
    for (int i = 1; i < N && static_cast<int>(roots.size()) < n_roots; ++i) {
        double x = x0 + i * step, g = lamb_spheroidal(x, l, beta);
        if ((prev < 0) != (g < 0)) {
            double lo = x - step, hi = x, glo = prev;
            for (int it = 0; it < 100; ++it) {
                double mid = 0.5 * (lo + hi), gm = lamb_spheroidal(mid, l, beta);
                if ((gm < 0) == (glo < 0)) { lo = mid; glo = gm; } else { hi = mid; }
            }
            roots.push_back(0.5 * (lo + hi));
        }
        prev = g;
    }
    return roots;
}

std::vector<Mode> sphere_modes(double radius, const Material& mat, int l_max,
                               int overtones, double* mass_out) {
    double M = mat.rho * 4.0 / 3.0 * kPi * radius * radius * radius;
    double c_t = std::sqrt(mat.E / (2.0 * (1.0 + mat.nu)) / mat.rho);
    std::vector<double> freqs;
    for (int l = 2; l <= l_max; ++l)
        for (double eta : sphere_eta(l, mat.nu, overtones))
            freqs.push_back(eta * c_t / (2.0 * kPi * radius));
    std::sort(freqs.begin(), freqs.end());
    std::vector<Mode> modes;
    for (std::size_t i = 0; i < freqs.size(); ++i) {
        if (freqs[i] > kFMax) break;
        modes.push_back({freqs[i], material_damping(freqs[i], mat.tan_phi), 1.0,
                         M * std::sqrt(static_cast<double>(i + 1))});
    }
    if (mass_out) *mass_out = M;
    return modes;
}

// ------------------------------------------------------------ radiation

double sigma_compact(double f, double area) {
    double a = std::sqrt(area / kPi);
    double ka4 = std::pow(2.0 * kPi * f / kCAir * a, 4.0);
    return ka4 / (4.0 + ka4);
}

double coincidence_freq(double h, const Material& phys) {
    double D = phys.E * h * h * h / (12.0 * (1.0 - phys.nu * phys.nu));
    return kCAir * kCAir / (2.0 * kPi) * std::sqrt(phys.rho * h / D);
}

double sigma_plate(double f, double a, double b, double h, const Material& phys) {
    // Maidanik (1962) average, simply supported baffled plate, corner term as
    // corrected in the 1975 erratum (radiation.sigma_plate). A panel small
    // against the wavelength uses Eq. (2.42); log-log blend over one octave.
    double fc = coincidence_freq(h, phys);
    double lc = kCAir / fc, S = a * b, P = 2.0 * (a + b);
    double s_cap = std::sqrt(a / lc) + std::sqrt(b / lc);
    const double f_hi = kCAir / (kPi * std::max(a, b));   // 1/2 k l_max = 1
    const double f_lo = 0.5 * f_hi;                         // 1/2 k l_max = 1/2
    double s;
    if (f >= fc) {
        s = (f > fc) ? std::pow(1.0 - fc / f, -0.5) : s_cap;
    } else {
        double al = std::sqrt(f / fc);
        double edge = P * lc / (4.0 * kPi * kPi * S) *
                      ((1.0 - al * al) * std::log((1.0 + al) / (1.0 - al)) + 2.0 * al) /
                      std::pow(1.0 - al * al, 1.5);
        double corner = 0.0;
        if (f < fc / 2.0)
            corner = 8.0 * lc * lc / (std::pow(kPi, 4) * S) * (1.0 - 2.0 * al * al) /
                     (al * std::sqrt(1.0 - al * al));
        s = corner + edge;
        if (f < f_hi) {
            const double s_small = 4.0 / std::pow(kPi, 4) * P * lc / S * al;
            const double t = (f <= f_lo) ? 0.0 : std::log(f / f_lo) / std::log(f_hi / f_lo);
            s = s_small * std::pow(s / s_small, t);
        }
    }
    return std::min(s, s_cap);
}

static double sigma_of(const Body& b, double f) {
    return b.rad.plate ? sigma_plate(f, b.rad.a, b.rad.b, b.rad.h, b.rad.phys)
                       : sigma_compact(f, b.area);
}

void add_contact_damping(Body& body, double loss) {
    for (auto& m : body.modes) m.decay += kPi * m.freq * loss;
}

// ------------------------------------------------------------ catalog

Body floor_body(const std::string& slug) {
    struct Spec { const char* desc; const char* mat; double a, b, h, loss; };
    auto base = [](const std::string& s) -> Spec {
        if (s == "concrete-slab")
            return {"concrete slab on ground, 4 x 4 m, 15 cm thick", "concrete", 4.0, 4.0, 0.15, 0.05};
        if (s == "wood-floor")
            return {"wooden plank floor bay, 2.4 x 1.2 m, 22 mm boards", "wood", 2.4, 1.2, 0.022, 0.03};
        if (s == "steel-plate-floor")
            return {"steel deck plate walkway, 1 x 1 m, 6 mm", "metal", 1.0, 1.0, 0.006, 0.005};
        throw std::out_of_range("unknown floor " + s);
    };
    // derived floors (scenes/roll.rolling_floor): same plate, other contact
    std::string plate = slug, contact = "";
    if (slug == "tile-floor") { plate = "concrete-slab"; contact = "ceramic"; }
    if (slug == "tile-on-timber") { plate = "wood-floor"; contact = "ceramic"; }
    if (slug == "rug") { plate = "wood-floor"; contact = "carpet"; }
    if (slug == "varnished-wood-floor" || slug == "varnished-wood-floor-tight")
        plate = "wood-floor";
    Spec sp = base(plate);
    const Material& mat = material(sp.mat);
    Body b;
    b.slug = slug;
    b.description = sp.desc;
    double M = 0.0;
    b.modes = plate_ss_modes(sp.a, sp.b, sp.h, mat, sp.loss, 0.37, 0.43,
                             plate_mode_fmax(sp.a, sp.b, sp.h, mat), &M);
    b.mass = M;
    b.area = sp.a * sp.b;
    b.contact_radius = 0.0;
    b.fixed = true;
    b.mat = contact.empty() ? mat : material(contact);
    b.rad.plate = true;
    b.rad.a = sp.a; b.rad.b = sp.b; b.rad.h = sp.h; b.rad.phys = mat;
    return b;
}

Body solid_ball(double radius, const std::string& material_name,
                const std::string& word, const std::string& size_word) {
    const Material& mat = material(material_name);
    Body b;
    double M = 0.0;
    b.modes = sphere_modes(radius, mat, 5, 2, &M);
    b.mass = M;
    b.mat = mat;
    b.area = kPi * radius * radius;
    b.contact_radius = radius;
    b.is_ball = true;
    b.slug = word + "-ball-" + size_word + "-r" +
             std::to_string(static_cast<int>(std::lround(radius * 1e3))) + "mm";
    b.description = "solid " + word + " ball, radius " +
                    std::to_string(radius * 100.0).substr(0, 4) + " cm";
    return b;
}

Body box_body(double a, double b_, double c, const std::string& material_name,
              double wall, double loss, const std::string& word,
              double contact_x, double contact_y) {
    const Material& mat = material(material_name);
    Body b;
    b.mass = mat.rho * wall * 2.0 * (a * b_ + a * c + b_ * c);
    // a box keeps the 10 kHz cap: a thin sheet-metal bottom has dozens of
    // modes above it, which a slide drove into a 14 kHz hiss (metal box slide
    // references fall 35-50 dB by 9-18 kHz)
    // The bottom panel's modes, coupled to the top panel through the air
    // shut inside. A mode with a net volume change (m and n odd) squeezes the
    // air: a spring K = rho_0 c^2 V_mn^2 / V_box between the two faces, with
    // V_mn = 8 a b / (pi^2 m n) the volume swept per unit of the mode shape
    // 2 sin sin. The two faces then move together as two modes:
    //  - in phase (no volume change): the panel's own frequency, radiating as
    //    the plate does;
    //  - breathing (both faces out, then in): f^2 = f_p^2 + 2 K / (4 pi^2 M),
    //    the hollow tone of an empty box, radiating as a pulsating volume.
    // Both have twice the drive-point mass (two faces move). For two recorded
    // cardboard boxes (57 x 46 x 31 cm and 38 x 28 x 15 cm, 4 mm board) this
    // puts the breathing mode at 172 and 274 Hz; the recordings peak at 179
    // and 287 Hz. The side walls are left rigid. The pressure is uniform only
    // below the box's first air resonance c / (2 L), so only those modes split.
    // Cardboard only, for now: the same holds for any closed box, but a tin
    // box then booms at its breathing mode for 0.4 s, and its sound was
    // matched to tin-box recordings without it (not re-checked).
    const bool cavity = mat.name == "cardboard" && c > 0.0;
    const double V_box = a * b_ * c;
    const double f_air = kCAir / (2.0 * std::max(a, std::max(b_, c)));
    const double K_over_M = kRhoAir * kCAir * kCAir / (V_box * mat.rho * a * b_ * wall);
    for (const PlateMode& p : plate_ss_modes_mn(a, b_, wall, mat, loss, contact_x, contact_y,
                                                kPlateModeFMaxLarge)) {
        const bool odd = p.m % 2 == 1 && p.n % 2 == 1;
        const double V_mn = odd ? 8.0 * a * b_ / (kPi * kPi * p.m * p.n) : 0.0;
        // drive-point mass M / phi^2 -> phi = sqrt(M / mass)
        const double phi = std::sqrt(mat.rho * a * b_ * wall / p.mode.mass);
        Mode panel = p.mode;
        panel.sweep = V_mn / phi;
        // a line force along the edge y = 0... b at x = d: the mode shape's
        // mean there, 2 sin(m pi d / a) 2 / (n pi) (n odd), over phi
        if (p.n % 2 == 1)
            panel.edge = std::abs(2.0 * std::sin(p.m * kPi * kBoxEdgeDrive / a) * 2.0 / (p.n * kPi)) / phi;
        const double w_p = 2.0 * kPi * p.mode.freq;
        const double w_air2 = 2.0 * K_over_M * V_mn * V_mn;
        // Only where the air is the main spring (w_air >= w_p): there the
        // faces breathe together, well above the panel's own mode. Where the
        // panel is the stiffer part the two faces barely couple and the
        // panel model stays (a 14.8 cm box, recorded: the breathing mode
        // would sit 4 % above the panel's, and the split made every measure
        // of the drop check worse).
        if (!cavity || !odd || p.mode.freq >= f_air || w_air2 < w_p * w_p) {
            b.modes.push_back(panel);
            continue;
        }
        const double f_b = std::sqrt(w_p * w_p + w_air2) / (2.0 * kPi);
        Mode in_phase = panel, breathing = panel;
        in_phase.mass *= 2.0;
        breathing.mass *= 2.0;
        breathing.freq = f_b;
        breathing.decay = material_damping(f_b, loss);
        breathing.vol = V_mn / phi;
        b.modes.push_back(in_phase);
        b.modes.push_back(breathing);
    }
    std::stable_sort(b.modes.begin(), b.modes.end(),
                     [](const Mode& p, const Mode& q) { return p.freq < q.freq; });
    b.mat = mat;
    b.area = a * b_;
    b.contact_radius = 0.0;
    b.rad.plate = true;
    b.rad.a = a; b.rad.b = b_; b.rad.h = wall; b.rad.phys = mat;
    b.box_a = a; b.box_b = b_; b.box_c = c;
    auto cm = [](double v) { return std::to_string(static_cast<int>(std::lround(v * 100))); };
    b.slug = word + "-box-" + cm(a) + "x" + cm(b_) + "x" + cm(c) + "cm";
    b.description = word + " box, empty, sliding on its bottom panel";
    return b;
}

void add_box_contents(Body& box, double kg, double loss) {
    if (kg <= 0.0 || !box.rad.plate) return;
    const double M = box.rad.phys.rho * box.rad.a * box.rad.b * box.rad.h;   // bottom panel
    const double fr = std::sqrt(M / (M + kg)), mr = (M + kg) / M;
    for (Mode& m : box.modes) {
        m.freq *= fr;
        m.decay = m.decay * fr + kPi * m.freq * loss;
        m.mass *= mr;
    }
    box.mass += kg;
    box.rad.added_areal_mass += kg / (box.rad.a * box.rad.b);
    box.description += ", with contents";
}

Body plank_body(double L, double w, double t, const std::string& material_name,
                double strike) {
    const Material& mat = material(material_name);
    Body b;
    double M = 0.0;
    b.modes = bar_modes(L, w, t, mat, strike, 8, &M);
    b.mass = M;
    b.mat = mat;
    b.area = L * w;
    b.contact_radius = 0.0;
    b.slug = material_name + "-plank";
    b.description = material_name + " plank lying flat on its broad face";
    return b;
}

double plate_point_impedance(const Body& body) {
    if (!body.rad.plate) return 0.0;
    const Material& ph = body.rad.phys;
    const double h = body.rad.h;
    const double D = ph.E * h * h * h / (12.0 * (1.0 - ph.nu * ph.nu));
    return 8.0 * std::sqrt(D * (ph.rho * h + body.rad.added_areal_mass));
}

double plate_contact_mass(const Body& body, double fallback) {
    if (!body.rad.plate || body.fixed) return fallback;
    const Material& ph = body.rad.phys;
    double h = body.rad.h;
    double D = ph.E * h * h * h / (12.0 * (1.0 - ph.nu * ph.nu));
    return 8.0 * std::sqrt(D * ph.rho * h) / (2.0 * kPi * 1000.0);
}

// ------------------------------------------------------------ SoundingBody

// Fixed pseudo-random +-1 per mode (Knuth multiplicative hash, top bit);
// same rule as proto bodies.mode_sign.
static double mode_sign(std::size_t i) {
    uint32_t h = static_cast<uint32_t>(static_cast<uint64_t>(i) * 2654435761ULL);
    return (h >> 31) ? -1.0 : 1.0;
}

void SoundingBody::setup(const Body& body, double fs) {
    fs_ = fs;
    std::vector<Mode> weighted;
    weighted.reserve(body.modes.size());
    for (std::size_t i = 0; i < body.modes.size(); ++i) {
        const Mode& m = body.modes[i];
        Mode q = m;
        if (m.vol > 0.0) {
            // a breathing mode: a pulsating volume Q = vol * v on the floor
            // (or both faces in free air), p = rho_0 f Q / r; it radiates
            // W = rho c k^2 Q^2 / 2 pi, a decay of W / 2E = rho c k^2 vol^2 / 4 pi m
            const double k = 2.0 * kPi * m.freq / kCAir;
            q.gain = m.gain * mode_sign(i) * kRhoAir * m.freq * m.vol / kRListen;
            q.decay += kRhoAir * kCAir * k * k * m.vol * m.vol / (4.0 * kPi * m.mass);
            weighted.push_back(q);
            continue;
        }
        double sig = sigma_of(body, m.freq);
        const double s_rad = body.rad.plate ? body.area : compact_radiating_area(body.area);
        double w = velocity_to_pressure(sig, s_rad);
        // each mode reaches the listener with its own sign (energy = sum of
        // modal powers), and loses the energy it radiates (radiation damping
        // rho c sigma S / 2M) -- proto bodies.body_sound
        q.gain = m.gain * mode_sign(i) * w * std::sqrt(m.mass / body.mass);
        q.decay += kRhoAir * kCAir * sig * s_rad / (2.0 * body.mass);
        weighted.push_back(q);
    }
    has_modes_ = !weighted.empty();
    if (has_modes_) bank_.setup(weighted, fs);
    // plates add their forced radiation p = rho_0 F / (2 pi r rho_s), coherent
    // with the force, low-passed at coincidence (proto bodies.forced_radiation)
    forced_gain_ = 0.0;
    // (none when the force goes in at stiff edges: rigid_contact)
    if (body.rad.plate && !body.rigid_contact) {
        const double rho_bare = body.rad.phys.rho * body.rad.h;
        const double rho_s = rho_bare + body.rad.added_areal_mass;
        forced_gain_ = kRhoAir / (2.0 * kPi * kRListen * rho_s);
        // coincidence f_c ~ sqrt(rho_s / D): a mass-loaded panel's is higher
        const double fco = coincidence_freq(body.rad.h, body.rad.phys) * std::sqrt(rho_s / rho_bare);
        forced_lp_.lowpass(std::min(fco, 0.45 * fs), fs);
        forced_hp_on_ = body.rad.forced_fmin > 0.0 && body.rad.forced_fmin < 0.45 * fs;
        if (forced_hp_on_) forced_hp_.highpass(body.rad.forced_fmin, fs);
    }
    has_click_ = !body.fixed;
    // rigid-body motion of the whole object radiates as a compact dipole,
    // even when its bending modes radiate like a plate
    if (has_click_) click_.setup(body.area, fs);
    inv_mass_ = 1.0 / body.mass;
    prev_ = 0.0;
}

double SoundingBody::process(double force, double sign) {
    double out = 0.0;
    if (has_modes_) {
        double y = bank_.process(force);
        out += (y - prev_) * fs_;
        prev_ = y;
    }
    if (has_click_) out += click_.process(sign * force * inv_mass_);
    if (forced_gain_ != 0.0) {
        double f = forced_lp_.process(force);
        if (forced_hp_on_) f = forced_hp_.process(f);
        out += sign * forced_gain_ * f;
    }
    return out;
}

void SoundingBody::process_block(const double* force, double* out, int n, double sign) {
    // the same terms in the same order as process(): modes, click, forced
    if (has_modes_) {
        bank_.process_block(force, out, n);
        for (int i = 0; i < n; ++i) {
            const double y = out[i];
            out[i] = 0.0 + (y - prev_) * fs_;
            prev_ = y;
        }
    } else {
        for (int i = 0; i < n; ++i) out[i] = 0.0;
    }
    if (has_click_)
        for (int i = 0; i < n; ++i) out[i] += click_.process(sign * force[i] * inv_mass_);
    if (forced_gain_ != 0.0) {
        for (int i = 0; i < n; ++i) {
            double f = forced_lp_.process(force[i]);
            if (forced_hp_on_) f = forced_hp_.process(f);
            out[i] += sign * forced_gain_ * f;
        }
    }
}

void SoundingBody::reset() {
    bank_.reset();
    prev_ = 0.0;
}

}  // namespace pa
