// Sounding bodies: shape primitives (proto/core/shapes.py), radiation
// (proto/core/radiation.py), the body catalog (proto/core/bodies.py and the
// scene factories) and SoundingBody = modes + radiation + rigid click
// (proto bodies.body_sound).
#pragma once

#include <string>
#include <vector>

#include "procaudio/core.h"
#include "procaudio/dsp.h"

namespace pa {

// ---- shapes: return modes and the total mass (kg) via `mass_out`
std::vector<Mode> bar_modes(double length, double width, double thickness,
                            const Material& mat, double strike, int n_modes,
                            double* mass_out);
std::vector<Mode> plate_ss_modes(double a, double b, double thickness,
                                 const Material& mat, double tan_phi, double x,
                                 double y, double f_max, double* mass_out);
std::vector<Mode> sphere_modes(double radius, const Material& mat, int l_max,
                               int overtones, double* mass_out);

// ---- radiation efficiency
double sigma_compact(double f, double area);
double coincidence_freq(double h, const Material& phys);
double sigma_plate(double f, double a, double b, double h, const Material& phys);
inline double velocity_to_pressure(double sigma, double area) {
    return kRhoAir * kCAir * std::sqrt(sigma * area / (2.0 * kPi)) / kRListen;
}

struct Radiator {
    bool plate = false;        // false: compact dipole
    double a = 0, b = 0, h = 0;
    Material phys;
    // Forced (drive-point) radiation only above this frequency (Hz, 0 = no
    // limit). The formula is the infinite plate's; a finite panel does not
    // bend below its lowest mode: it moves as a whole (the rigid click) or is
    // held by its edges. Without the limit a light panel (a cardboard box
    // wall, 0.56 kg/m^2) turns the whole contact force into a 30-80 Hz
    // pressure pulse 20 dB above its own sound. Set by make_body().
    double forced_fmin = 0.0;
    // kg/m^2 resting on the panel (box contents): it loads the forced
    // radiation and raises the coincidence frequency (add_box_contents)
    double added_areal_mass = 0.0;
};

struct Body {
    std::string slug, description;
    Material mat;              // contact material (Hertz)
    std::vector<Mode> modes;
    double mass = 0.0;         // kg
    // rigid-body effective mass at the contact point (kg): a free stick hit
    // at its end feels like M/4, a held stick's tip like M/3. 0 -> mass.
    double strike_mass = 0.0;
    // distance from the contact point to the body's center (m): where it
    // radiates from. Two free bodies push the air in opposite directions, so
    // their rigid-body clicks cancel unless this separation is accounted for.
    double center_offset = 0.0;
    double area = 0.0;         // m^2, radiating area
    double contact_radius = 0.0;  // m; <= 0 = flat
    bool fixed = false;        // floors: no rigid click
    // The contact meets this body where it is stiff, so its modes ring from
    // the force but do not soften the contact (contact_modes): a hollow box
    // landing on a floor stops on its walls' edges, not on the middle of its
    // bottom panel (add_box_contact).
    bool rigid_contact = false;
    // The modes then ring from the box's deceleration: each one weighted by
    // rho h sweep / M (ContactVoice keeps a separate set of modes for that,
    // so slides still drive the panel at the contact point), and the contact
    // stiffness uses this modulus (Pa, 0 = the material's): the crushable
    // edge it lands on.
    double landing_E = 0.0;
    Radiator rad;
    // rigid-body geometry for drops: a ball rebounds, a box rocks on its
    // edges (Housner). box_size = full extents a x b x c (c = height).
    bool is_ball = false;
    double box_a = 0.0, box_b = 0.0, box_c = 0.0;
};

// Highest plate mode kept (panels, boxes, floors). Small boards keep their
// modes up to 20 kHz: the recorded ones ring up to ~15.5 kHz (1/4" steel
// plate 10.8-15.5 kHz, glass board 12.6 kHz) and slides put much of their
// energy up there. A large panel would have thousands of modes by then
// (a 3 m wooden ramp ~1200): it keeps the old 10 kHz cap, so its cost per
// voice stays where it was. Mode count below f: N = S f sqrt(rho h / D) / 2.
constexpr double kPlateModeFMax = 20000.0, kPlateModeFMaxLarge = 10000.0;
// How far in from a box face's fold its landing force acts (m): the fold is
// not a perfect hinge, so a box landing on one edge drives its faces as a
// line force this close to the edge (Mode::edge). Rings the higher face modes
// that a flat landing (deceleration only) leaves silent.
constexpr double kBoxEdgeDrive = 0.02;
constexpr double kPlateModeBudget = 400.0;
double plate_mode_fmax(double a, double b, double thickness, const Material& mat);

// Solid rectangular block a x b x c (a longest, c the height it stands on:
// a brick, a stone, a concrete block). Its modes are the bending modes of a
// short thick bar along a, in both cross directions, with a Timoshenko shear
// correction (Euler-Bernoulli puts a brick's ~25 % too high), plus the first
// longitudinal modes. The contact force acts on the bottom face (across c):
// bending across c couples fully, across b and along a weakly (modal mass x4,
// x8). A 20 x 10 x 6 cm brick's first mode lands near 3.6 kHz, as a slid
// brick rings (audio recordings/processed/Sliding/brick_small.wav).
Body block_body(double a, double b, double c, const std::string& material,
                double strike);

// Loose contents resting on a box's bottom panel (the panel it slides and
// lands on): their mass loads that panel, f -> f sqrt(M / (M + m)) and modal
// masses x (M + m) / M (M: panel mass), and they damp it, decay += pi f loss.
// Adds m to the body's mass.
void add_box_contents(Body& box, double kg, double loss);

// Extra loss into a contact: decay += pi f loss (bodies.with_contact_damping)
void add_contact_damping(Body& body, double loss);

// ---- catalog
Body floor_body(const std::string& slug);              // FLOOR_SPECS + derived
Body solid_ball(double radius, const std::string& material,
                const std::string& word, const std::string& size_word);
Body box_body(double a, double b, double c, const std::string& material,
              double wall, double loss, const std::string& word,
              double contact_x = 0.37, double contact_y = 0.43);
Body plank_body(double L, double w, double t, const std::string& material,
                double strike = 0.3);
// Plate-like sliders: contact mass from the panel point impedance
// Z = 8 sqrt(D rho h) at 1 kHz (scenes/drag.contact_mass); else `fallback`.
double plate_contact_mass(const Body& body, double fallback);
// Point impedance of a plate body's contact face, Z = 8 sqrt(D rho_s) (N s/m;
// rho_s includes contents resting on it). 0 for non-plate bodies (solid).
double plate_point_impedance(const Body& body);

// ---- radiating body: driven by a force (N) sample by sample, returns a
// pressure proxy (Pa at 1 m). Modes: per-mode radiation gain folded in,
// output = velocity (difference of the displacement sum). Free bodies add
// the rigid "click" (ClickFilter on sign * F / M).
class SoundingBody {
public:
    void setup(const Body& body, double fs);
    double process(double force, double sign);
    // n samples at once (out overwritten), same result as n process() calls up
    // to the modal sum's grouping (ModalBank::process_block)
    void process_block(const double* force, double* out, int n, double sign);
    void reset();
private:
    ModalBank bank_;
    ClickFilter click_;
    Biquad forced_lp_;          // plates: forced (drive-point) radiation
    Biquad forced_hp_;          // ... above the panel's lowest mode (Radiator::forced_fmin)
    bool forced_hp_on_ = false;
    double forced_gain_ = 0.0;  // rho_0 / (2 pi r rho_s); 0 for non-plates
    bool has_click_ = false;
    bool has_modes_ = false;
    double inv_mass_ = 0.0, fs_ = 48000.0, prev_ = 0.0;
};

}  // namespace pa
