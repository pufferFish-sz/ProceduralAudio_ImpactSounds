// procaudio_drop_grid: renders the model's FIRST IMPACT for each recorded drop
// (audio recordings/processed/Drop: 4 surfaces x 9 objects, 20 or 50 cm), at
// the recording's drop speed v = sqrt(2 g h). Driven by
// proto/analysis/drop_grid.py, which writes the case list and compares the
// renders with the recordings' first impacts.
//
//   procaudio_drop_grid <cases.txt> <out_dir>
//
// cases.txt: one line per surface/object pair, "surface|object|height_m".
// Each case writes <surface>__<object>.wav: 0.1 s of silence, then one impact
// (ContactVoice::impact with the pair's own effective mass and dissipation),
// 1.5 s in all, in Pa at 1 m (0 dBFS = 1 Pa; analysis converts to dB SPL).
//
// The objects and boards are the recorded ones (recording notes, 2026-11);
// where the model has no matching shape the closest is used and marked APPROX.
#include <cmath>
#include <cstdint>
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

BodyDesc desc(Shape s, const char* mat, double size, double thick, Mount m,
              Finish fin = Finish::Bare) {
    BodyDesc d;
    d.shape = s;
    d.material = mat;
    d.size = size;
    d.thickness = thick;
    d.mount = m;
    d.finish = fin;
    return d;
}

const std::map<std::string, BodyDesc>& surfaces() {
    const Mount B = Mount::BuiltIn, R = Mount::Resting;   // boards lie on a table / the floor
    static const std::map<std::string, BodyDesc> s = {
        {"Bamboo", desc(Shape::Panel, "wood", 17.6 * kIn, 0.017, R)},          // 17.6" board, 1.7 cm
        {"Glass", desc(Shape::Panel, "glass", 16 * kIn, 0.005, R)},            // 16 x 12" board, 5 mm
        {"Metal", desc(Shape::Panel, "metal", 12 * kIn, 0.25 * kIn, R)},       // 12 x 12 x 1/4" A36
        {"Bumped Foam", desc(Shape::Panel, "wood", 2.4, 0.0, B, Finish::Foam)},  // EVA tiles on the floor
    };
    return s;
}

const std::map<std::string, BodyDesc>& objects() {
    const Mount F = Mount::Free;
    static const std::map<std::string, BodyDesc> o = {
        {"Cardboard Box", desc(Shape::Box, "cardboard", 0.148, 0.0, F)},       // 14.8 cm, empty
        {"Glass Cube", desc(Shape::Box, "glass", 2 * kIn, 2 * kIn, F)},        // solid K9 cube
        {"Metal Cube", desc(Shape::Box, "metal", 1 * kIn, 1 * kIn, F)},        // solid 1" steel
        {"Wooden Cube", desc(Shape::Box, "wood", 2 * kIn, 2 * kIn, F)},        // solid 2" block
        {"Rubber Cube", desc(Shape::Box, "rubber", 0.05, 0.0004, F)},          // APPROX: 4 g ribbed foam pad
        {"Glass Sphere", desc(Shape::Ball, "glass", 2 * kIn, 0.0, F)},
        {"Metal Sphere", desc(Shape::Ball, "metal", 1 * kIn, 0.0, F)},
        {"Rubber Sphere", desc(Shape::Ball, "rubber", 2.5 * kIn, 0.0, F)},     // lacrosse ball
        {"Wooden Sphere", desc(Shape::Ball, "wood", 2 * kIn, 0.0, F)},
    };
    return o;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: procaudio_drop_grid <cases.txt> <out_dir>\n");
        return 2;
    }
    const double fs = 48000.0;
    std::ifstream cf(argv[1]);
    if (!cf) {
        std::fprintf(stderr, "cannot read %s\n", argv[1]);
        return 1;
    }
    const std::string out = argv[2];
    std::string line;
    int n = 0;
    while (std::getline(cf, line)) {
        std::istringstream ss(line);
        std::string surf, obj, hs;
        if (!std::getline(ss, surf, '|') || !std::getline(ss, obj, '|') || !std::getline(ss, hs)) continue;
        auto si = surfaces().find(surf);
        auto oi = objects().find(obj);
        if (si == surfaces().end() || oi == objects().end()) {
            std::fprintf(stderr, "skip unknown case: %s\n", line.c_str());
            continue;
        }
        const double v = std::sqrt(2.0 * 9.81 * std::stod(hs));
        auto voice = make_desc_voice(oi->second, si->second, fs, false);
        std::vector<float> y(static_cast<std::size_t>(1.6 * fs));
        voice->impact(v, static_cast<int>(0.1 * fs));
        voice->process(y.data(), static_cast<int>(y.size()), 1.0);
        write_wav(out + "/" + surf + "__" + obj + ".wav", y, static_cast<int>(fs));
        const Body b = make_body(oi->second);
        std::printf("%-12s %-14s v %.2f m/s  mass %.3f kg  %zu modes  contact %.2f ms\n", surf.c_str(),
                    obj.c_str(), v, b.mass, b.modes.size(), 1e3 * voice->last_contact_time());
        ++n;
    }
    std::printf("rendered %d cases\n", n);
    return 0;
}
