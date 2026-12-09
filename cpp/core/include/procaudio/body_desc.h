// Body descriptions: any sounding body from Shape + Material + Size + Mount.
//
// The preset catalog (catalog.h) hard-wires "object X on floor Y". A
// BodyDesc describes either side of a contact the same way, so a stick can
// hit a ball, two equal glasses can clink, and a floor is just a body whose
// Mount is BuiltIn. Pair physics (hardness, effective mass, restitution)
// is computed from the two descriptions, so N bodies need N descriptions,
// not N x N presets. Design: proto/docs/plugin_body_design.md.
#pragma once

#include <memory>
#include <string>

#include "procaudio/voice.h"

namespace pa {

enum class Shape { Ball, Stick, Box, Panel, Ground, Count };
enum class Mount { Free, Held, Resting, BuiltIn, Count };
// Surface finish: what the contact touches and how rough it is. Tiled and
// Carpeted cover the body (a tiled slab rings like the slab but is touched
// through ceramic, a rug sits on a wood floor); Polished is a smooth coat
// (varnish, lacquer, polish): same hardness, smoother to roll and slide on.
// The plugin offers Finish for the TARGET only ("Floor finish"): it is the
// surface the object hits, lands, rolls or slides on, and it applies to
// floors (Panel, Ground) only: see floor_finish().
// Foam: soft EVA / rubber floor tiles (gym and play mats) laid on the floor.
enum class Finish { Bare, Polished, Tiled, Carpeted, Foam, Count };

const char* shape_name(Shape s);   // "Ball", "Stick", ...
const char* mount_name(Mount m);   // "Free", "Held", ...
const char* finish_name(Finish f); // "Bare", "Polished", ...

// Materials offered for bodies, in deck order (plugin dropdown).
int num_body_materials();
const char* body_material(int i);   // "metal", "glass", ...

// What the Size knob means for each shape (m):
//   Ball  diameter                 Stick  length
//   Box   longest side             Panel  longer span (b = a / 2)
//   Ground span (a = b): a slab on the earth; its sound barely depends on it
// thickness (m, 0 = shape/material default):
//   Stick cross-section (square), Box wall, Panel / Ground plate thickness;
//   ignored for Ball (solid).
// hit: where it is struck, 0 = center, 1 = end / edge (Stick, Box, Panel).
struct BodyDesc {
    Shape shape = Shape::Ball;
    std::string material = "wood";
    double size = 0.05;
    double thickness = 0.0;
    Mount mount = Mount::Free;
    double hit = 0.3;
    Finish finish = Finish::Bare;
    // Surfaces only (the target): which roughness its slides read
    // (surface_spec(name, set)): 0 Tuned presets, 1 Measured, 2 Measured with
    // the slide level matched to Tuned (kMatchedSlideGain). For A/B listening.
    int surface_set = 0;
    // Box: a hollow box (thickness = wall), or a SOLID BLOCK (block_body) when
    // it is stone or concrete, or its walls would meet (thickness >= size / 3).
    // A block is size x size/2 x height; height = thickness (default size / 3
    // for stone and concrete: a brick), or size x t x t when the walls met,
    // t = thickness (thickness = size: a cube). A resting block barely loses
    // its ring to the floor (kBlockRestLoss).
    // Box only: kg of loose contents on its bottom panel (0 = empty). They
    // load and damp the panel (add_box_contents, loss kContentsLoss).
    double contents = 0.0;
};

// Loss a hollow box's modes get while it lands on or rests on a floor (its
// bottom panel touches it). By material: a thin steel / tin panel touches at
// a few points and keeps ringing (tin box references: T60 0.6-1 s at 1-4 kHz,
// a total loss of ~0.001-0.004, audio recordings/processed/Metal); a
// cardboard or plastic box lies flat and goes dead (the old 0.10 for all).
double box_contact_loss(const Material& m);
// ...plus a decay that does not grow with frequency (1/s): a box resting on
// its rim loses energy there at about the same rate in every mode. Metal,
// glass, ceramic: 3.5/s, so the lowest panel mode of a tin box rings ~1.1 s
// (references: ~1-1.4 s at 250 Hz) while its high modes keep their ring.
double box_rest_decay(const Material& m);
// Both of the above, on a hollow box's modes.
void add_box_contact(Body& box);

// True when this Box description builds a solid block.
bool is_solid_block(const BodyDesc& d);

// Loss factor of loose box contents (paper, clothes, packed goods). A fit to
// a filled 390 g cardboard box sliding on five boards (slide_grid.py).
extern const double kContentsLoss;

// The finish that applies: floors (Panel, Ground) only. Other shapes are
// always Bare (a "tiled ball" is not a thing the plugin offers).
Finish floor_finish(const BodyDesc& d);
// Surface texture (profile.h SURFACE_PROFILES key) that a rolling or
// sliding object meets on this body: from the floor finish, else the material.
const char* texture_of(const BodyDesc& d);
// Contact material after the finish (Tiled: ceramic, Carpeted: carpet).
std::string contact_material(const BodyDesc& d);

double size_min(Shape s);
double size_max(Shape s);
// Shape/material default thickness for a body of this size (m).
double default_thickness(Shape s, const std::string& material, double size);

// Loss factor of a whole installed/built object (panel, box, slab) of this
// material: material damping plus joints and supports.
double installed_loss(const Material& m);

// Builds the body. Size is clamped to [size_min, size_max]; Ground is always
// BuiltIn. Throws std::out_of_range for an unknown material.
Body make_body(const BodyDesc& d);

// Ground: a floor slab on the earth (concrete, stone). Its many high modes are inaudible next
// to the object (the ground loads and damps them), so only modes below
// kSlabModeFmax are kept, plus the plate's forced radiation, which carries
// the contact "thud". See test_slab_ab() for the check against the full plate.
extern const double kSlabModeFmax;
// The slab itself, with an explicit mode cutoff (mode_fmax), for A/B tests.
Body slab_body(const std::string& material, double span, double thickness,
               double hit, double mode_fmax);

// ---------------------------------------------------------- pair physics

// Restitution of a material against a hard, heavy partner (rough presets).
double material_restitution(const Material& m);
// Pair restitution: the lossier body dominates, e = min(e_a, e_b).
double pair_restitution(const Material& a, const Material& b);
// Hunt-Crossley damping mu = lambda / k (s/m) that gives restitution e at
// impact speed v (Flores et al. 2011: lambda = 8 (1 - e) k / (5 e v)).
// Accounts for contact losses only, not energy that goes into the modes.
double flores_mu(double e, double v);
// Contact damping mu (s/m) that gives restitution e_target at speed v for
// this pair, counting what the two bodies' modes absorb. One probe solve
// without contact damping measures the modal loss e_modes; then
// flores_mu(e_target / e_modes), refined by at most 6 solves. If the modes
// alone already take more than e_target allows, mu = 0; if the compliance
// is in the modes (thin box walls), contact damping cannot reach e_target
// and the result stays above it. Each solve is one
// short contact (~ms for hundreds of modes): a build-time cost, not
// audio-thread work. e_achieved (optional) reports the result.
double pair_mu(const Body& o, const Body& t, double e_target, double fs, double v = 1.0,
               double* e_achieved = nullptr);

// A ContactVoice for `object` hitting `target` (impacts and drops; roll /
// slide need surface textures and come in a later phase). Restitution from
// pair_restitution(), dissipation from pair_mu().
std::unique_ptr<ContactVoice> make_pair_voice(const BodyDesc& object, const BodyDesc& target,
                                              double fs);

// ---------------------------------------------------------- what makes sense

// How the two bodies meet (the plugin's Motion list).
enum class Action { Impact, Drop, Roll, Slide, None, Count };
const char* action_name(Action a);   // "Impact", "Drop", "Roll", "Slide", "None"

// True when the target can carry the object: a flat top (Box, Panel,
// Ground) that holds still (Ground, Built-in, Resting, or Held level like a
// tray). A ball or a stick has no flat top; a free body is flying.
bool target_supports(const BodyDesc& target);

// What actually plays when `wanted` is asked for, and why it differs.
// Ground is always Built-in. Free and Held bodies move; Resting and
// Built-in ones sit still (a Resting body can still be pushed). The rules
// (the plugin enforces them; the ProcAudio panel hides what they exclude;
// design doc Part 11 charts every combination):
//   Impact  something moves (object or target Free or Held).
//   Drop    a Free object onto a supporting target.
//   Roll    a Ball free to turn (Free or Resting) on a supporting target.
//   Slide   a body that can move and does not turn (not a Free / Resting
//           ball: it rolls), pressed against the target by a hand (Held
//           object; the target must hold still) or by gravity (on a
//           supporting target).
// When `wanted` cannot happen the closest motion plays if it can (Drop ->
// Impact, Roll -> Slide, Slide -> Roll), else None.
// reason: "" when `wanted` plays as asked, else why not ("only balls roll",
// "a free ball rolls instead", ...).
struct ActionCheck {
    Action use = Action::Impact;
    const char* reason = "";
};
ActionCheck check_action(const BodyDesc& object, const BodyDesc& target, Action wanted);

}  // namespace pa
