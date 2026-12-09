// procaudio_slide_grid: renders the slide model for the recorded sliding set
// (audio recordings/processed/Sliding: 5 boards x 9 objects x 3 speeds), one
// WAV per recording, at that recording's own speed. Driven by
// proto/analysis/slide_grid.py, which writes the case list and scores the
// renders against the recordings.
//
//   procaudio_slide_grid <cases.txt> <out_dir> [surface_set]
//
// surface_set: the boards' roughness, 0 Tuned presets (default), 1 Measured
// (BodyDesc::surface_set; 2 is 1 at a fixed lower gain, which levels-relative
// scores cannot see).
//
// cases.txt: one line per recording, "surface speed object duration_s distance_m".
// The push is a Tukey (30 %) speed profile whose mean speed is distance / duration.
//
// The objects and boards below are the ones actually recorded (sizes and
// masses from the recording notes, 2026-11-21). Where the model has no
// matching shape or texture the closest one is used and marked APPROX.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "procaudio/body_desc.h"
#include "procaudio/catalog.h"

using namespace pa;

namespace {

void write_wav(const std::string& path, const std::vector<float>& x, int fs) {
    std::ofstream f(path, std::ios::binary);
    auto u32 = [&](uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
    auto u16 = [&](uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
    const uint32_t bytes = static_cast<uint32_t>(4 * x.size());
    f.write("RIFF", 4); u32(36 + bytes); f.write("WAVE", 4);
    f.write("fmt ", 4); u32(16); u16(3); u16(1); u32(static_cast<uint32_t>(fs));
    u32(static_cast<uint32_t>(fs) * 4); u16(4); u16(32);
    f.write("data", 4); u32(bytes);
    f.write(reinterpret_cast<const char*>(x.data()), bytes);
}

constexpr double kIn = 0.0254;

BodyDesc board(const char* mat, double span, double thick, Finish fin = Finish::Bare,
               Mount mount = Mount::Resting) {   // boards lie on a table / the floor
    BodyDesc d;
    d.shape = Shape::Panel;
    d.material = mat;
    d.size = span;
    d.thickness = thick;
    d.mount = mount;
    d.finish = fin;
    return d;
}

BodyDesc block(const char* mat, double size, double wall) {
    BodyDesc d;
    d.shape = Shape::Box;
    d.material = mat;
    d.size = size;
    d.thickness = wall;
    d.mount = Mount::Resting;
    return d;
}

// a box with loose contents, `total` kg in all
BodyDesc filled(BodyDesc d, double total) {
    d.contents = std::max(0.0, total - make_body(d).mass);
    return d;
}

BodyDesc held_ball(const char* mat, double dia) {
    BodyDesc d;
    d.shape = Shape::Ball;
    d.material = mat;
    d.size = dia;
    d.mount = Mount::Held;   // held so it cannot turn: it slides
    return d;
}

const std::map<std::string, BodyDesc>& surfaces() {
    static const std::map<std::string, BodyDesc> s = {
        {"BambooCutboard", board("wood", 17.6 * kIn, 0.017)},
        {"Foam_Ground", board("wood", 2.4, 0.0, Finish::Foam, Mount::BuiltIn)},       // EVA foam tiles on the floor
        {"Furnished_Wood_Floor", board("wood", 2.4, 0.0, Finish::Polished, Mount::BuiltIn)},
        {"Glass", board("glass", 16 * kIn, 0.005)},
        {"Metal", board("metal", 12 * kIn, 0.25 * kIn)},
    };
    return s;
}

const std::map<std::string, BodyDesc>& objects() {
    static const std::map<std::string, BodyDesc> o = {
        {"cardboard_box", filled(block("cardboard", 0.148, 0.0), 0.390)},   // filled, 390 g in all
        {"glass_cube", block("glass", 2 * kIn, 0.65 * kIn)},     // APPROX: solid K9 cube
        {"metal_cube", block("metal", 1 * kIn, 0.33 * kIn)},     // APPROX: 1" block, Box min 5 cm
        {"rubber_cube", block("rubber", 0.05, 0.005)},           // APPROX: ribbed foam pad, 4 g
        {"wood_cube", block("wood", 2 * kIn, 0.65 * kIn)},       // APPROX: solid block, 56 g
        {"glass_sphere", held_ball("glass", 2 * kIn)},
        {"metal_sphere", held_ball("metal", 1 * kIn)},
        {"rubber_sphere", held_ball("rubber", 2.5 * kIn)},       // lacrosse ball
        {"wood_sphere", held_ball("wood", 2 * kIn)},
    };
    return o;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: procaudio_slide_grid <cases.txt> <out_dir>\n");
        return 2;
    }
    const double fs = 48000.0;
    std::ifstream cf(argv[1]);
    if (!cf) {
        std::fprintf(stderr, "cannot read %s\n", argv[1]);
        return 1;
    }
    const std::string out = argv[2];
    const int set = argc >= 4 ? std::atoi(argv[3]) : 0;
    std::string line;
    int n = 0;
    while (std::getline(cf, line)) {
        std::istringstream ss(line);
        std::string surf, speed, obj;
        double dur = 0.0, dist = 0.0;
        if (!(ss >> surf >> speed >> obj >> dur >> dist)) continue;
        auto si = surfaces().find(surf);
        auto oi = objects().find(obj);
        if (si == surfaces().end() || oi == objects().end()) {
            std::fprintf(stderr, "skip unknown case: %s\n", line.c_str());
            continue;
        }
        BodyDesc tgt = si->second;
        tgt.surface_set = set;
        auto v = make_desc_voice(oi->second, tgt, fs, true);
        v->set_motion(Motion::Slide);
        const int n0 = static_cast<int>(0.3 * fs), nT = static_cast<int>(dur * fs),
                  n1 = static_cast<int>(0.5 * fs);
        std::vector<double> spd(static_cast<std::size_t>(n0 + nT + n1), 0.0);
        const double taper = 0.3;
        double sum = 0.0;
        for (int i = 0; i < nT; ++i) {
            const double x = static_cast<double>(i) / nT;
            double w = 1.0;
            if (x < taper / 2) w = 0.5 * (1 - std::cos(2 * kPi * x / taper));
            else if (x > 1 - taper / 2) w = 0.5 * (1 - std::cos(2 * kPi * (1 - x) / taper));
            spd[static_cast<std::size_t>(n0 + i)] = w;
            sum += w;
        }
        const double vmax = dist / (sum / fs);
        for (double& q : spd) q *= vmax;
        std::vector<float> y(spd.size());
        v->process(y.data(), static_cast<int>(y.size()), 1.0, spd.data());
        write_wav(out + "/" + surf + "_model_" + speed + "_" + obj + ".wav", y, static_cast<int>(fs));
        ++n;
    }
    std::printf("rendered %d cases\n", n);
    return 0;
}
