#include "render/Lighting.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <sstream>

#include "core/JsMath.h"
#include "platform/Log.h"
#include "render/LightMap.h"
#include "render/WorldView.h"
#include "sim/Weather.h"
#include "sim/World.h"

namespace ant {

namespace {

// GLSL 1.20 (SFML uses a compatibility context; the fixed-function vertex stage supplies
// gl_TexCoord[0] and gl_Color). `ground` holds, per view column, the ground line in view rows:
// 16 bits in R + G·256, in half rows, offset by 4096 rows. The exposure `e` reproduces the CPU
// tint's coverage: full above ground line + 2, a 0.35 band down to + 7, nothing below. Outdoors
// (G1) the light of the hour applies; underground (G2) the ambient light falls with depth and
// in enclosed tunnels, and the LightMap adds daylight from the openings and the chambers' glow.
// Water (G4) shimmers with slow moving bands of light, gets a little darker with depth, and where
// it is open to the sky its top reflects the sky.
// Tagged pixels (alpha 251-254, see WorldView) are drawn opaque; entity pixels (254) are never darker
// than `entityMin`.
const char* kShader = R"(#version 120
uniform sampler2D tex;
uniform sampler2D ground;
uniform sampler2D meta;
uniform vec2 size;
uniform vec2 origin;
uniform vec2 worldSize;
uniform vec3 mult;
uniform vec3 lift;
uniform float sat;
uniform vec3 flash;
uniform float flashX;
uniform float flashInvR;
uniform vec3 sky;
uniform float depthScale;
uniform float deep;
uniform float occlusion;
uniform float leak;
uniform vec3 glow;
uniform float glowEmit;
uniform float leakEmit;
uniform float entityMin;
uniform vec3 skyColor;
uniform float time;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 c = texture2D(tex, uv);
    vec2 p = floor(uv * size);
    vec4 g = texture2D(ground, vec2((p.x + 0.5) / size.x, 0.5));
    float gy = (floor(g.r * 255.0 + 0.5) + floor(g.g * 255.0 + 0.5) * 256.0) * 0.5 - 4096.0;
    float b1 = gy + 2.0, b2 = gy + 7.0;
    float covTop = clamp(b1 - p.y, 0.0, 1.0);
    float covBand = clamp(min(p.y + 1.0, b2) - max(p.y, b1), 0.0, 1.0);
    float e = covTop + 0.35 * covBand;
    float tag = floor(c.a * 255.0 + 0.5);
    bool entity = tag == 254.0;
    vec3 rgb = c.rgb;
    vec4 m = texture2D(meta, (origin + p + 0.5) / worldSize);

    if (tag == 251.0 || tag == 253.0) {
        // depth below the surface: the water cells straight above (up to 6)
        float d = 0.0;
        for (int k = 1; k <= 6; k++) {
            float ta = floor(texture2D(tex, uv - vec2(0.0, float(k) / size.y)).a * 255.0 + 0.5);
            if (ta != 251.0 && ta != 253.0) break;
            d += 1.0;
        }
        vec2 cell = origin + p;
        float wave = sin(cell.x * 0.31 + time * 1.6) * sin(cell.y * 0.47 - time * 1.1 + cell.x * 0.13);
        rgb *= (1.0 + 0.08 * wave) * (1.0 - 0.035 * d);
        rgb = mix(rgb, skyColor, max(e, m.r) * 0.28 * exp(-d * 0.6));
    }

    float luma = dot(rgb, vec3(0.299, 0.587, 0.114));
    vec3 lit = mix(vec3(luma), rgb, sat) * mult + lift;
    float dx = (p.x + 0.5 - flashX) * flashInvR;
    lit += flash * (0.25 + 0.75 * exp(-dx * dx)) * (0.35 + 0.65 * luma);

    float depth = 1.0 - exp(-max(p.y - b1, 0.0) / depthScale);
    vec3 L = vec3(mix(1.0, deep, depth) * (1.0 - occlusion * m.b)) + m.r * leak * sky + m.g * glow;
    if (entity) L = max(L, vec3(entityMin));
    vec3 under = rgb * min(L, vec3(1.3)) + m.g * glow * glowEmit + m.r * leak * sky * leakEmit;

    gl_FragColor = vec4(mix(under, lit, e), tag >= 251.0 ? 1.0 : c.a) * gl_Color;
}
)";

// G3: the world in the emissive image (render/Bloom). Glints: each water-surface cell (alpha 253)
// and wet ground cell (252) flashes now and then in the light of the hour; the warm chamber light
// glows a little. Every other opaque pixel is black, hiding what shines behind it; the sky stays
// transparent.
const char* kEmissive = R"(#version 120
uniform sampler2D tex;
uniform sampler2D meta;
uniform vec2 size;
uniform vec2 origin;
uniform vec2 worldSize;
uniform vec3 sky;
uniform vec3 glow;
uniform float glowBloom;
uniform float time;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 c = texture2D(tex, uv);
    if (c.a < 0.5) { gl_FragColor = vec4(0.0); return; }
    vec2 cell = origin + floor(uv * size);
    float tag = floor(c.a * 255.0 + 0.5);
    vec3 e = vec3(0.0);
    if (tag == 253.0 || tag == 252.0) {
        float h = fract(sin(dot(cell, vec2(12.9898, 78.233))) * 43758.5453);
        float spark = pow(max(0.0, sin(time * (1.3 + h * 2.2) + h * 40.0)), 28.0);
        e = sky * (tag == 253.0 ? spark * 1.6 + 0.07 : spark * 0.6);
    }
    if (tag != 254.0) {
        float g = texture2D(meta, (cell + 0.5) / worldSize).g;
        e += glow * g * g * glowBloom;
    }
    gl_FragColor = vec4(e, 1.0);
}
)";

// G2: underground light
constexpr double DEEP = 0.50;          // ambient light deep down
constexpr double DEPTH_SCALE = 110;    // cells below the ground line for the light to fall 63% of the way
constexpr double OCCLUSION = 0.45;     // darkening of fully enclosed dug cells
constexpr double LEAK = 0.55;          // daylight through the openings
constexpr double GLOW[3] = {0.45, 0.31, 0.14};   // warm amber chamber glow
constexpr double GLOW_EMIT = 0.22;     // ... which also lights the air in the chamber
constexpr double LEAK_EMIT = 0.10;     // daylight in the air of the tunnels
constexpr double ENTITY_MIN = 0.85;    // ants, brood and creatures stay readable
constexpr double GLOW_BLOOM = 0.5;     // G3: the chamber light in the emissive image

// The light of the hour (keys at the sky's hours): a multiplier and an added glow (0..255).
// Daytime is exactly 1 / 0, so noon looks as it always did.
struct LightKey { double h; std::array<double, 3> mult, lift; };
const LightKey KEYS[] = {
    {0, {0.38, 0.44, 0.62}, {5, 8, 20}},      // moonlight
    {4.4, {0.38, 0.44, 0.62}, {5, 8, 20}},
    {5.4, {0.52, 0.47, 0.62}, {10, 7, 18}},   // first light: violet
    {6.6, {1.00, 0.84, 0.68}, {8, 4, 0}},     // sunrise: warm orange
    {8.2, {1, 1, 1}, {0, 0, 0}},              // day
    {16.6, {1, 1, 1}, {0, 0, 0}},
    {18.1, {1.00, 0.90, 0.74}, {6, 3, 0}},    // golden hour
    {19.3, {0.94, 0.70, 0.60}, {10, 4, 6}},   // sunset: red-orange
    {20.6, {0.46, 0.44, 0.64}, {6, 7, 20}},   // dusk: blue-violet
    {22, {0.38, 0.44, 0.62}, {5, 8, 20}},
    {24, {0.38, 0.44, 0.62}, {5, 8, 20}},
};

} // namespace

bool Lighting::init() {
    ok_ = false;
    if (!sf::Shader::isAvailable()) {
        log::info("lighting: shaders not available, using the CPU night tint");
        return false;
    }
    // SFML reports compile errors on sf::err(); catch them for the log
    std::ostringstream errs;
    std::streambuf* old = sf::err().rdbuf(errs.rdbuf());
    ok_ = shader_.loadFromMemory(kShader, sf::Shader::Type::Fragment);
    emitOk_ = ok_ && emit_.loadFromMemory(kEmissive, sf::Shader::Type::Fragment);
    sf::err().rdbuf(old);
    if (ok_) log::info("lighting: shader ready{}", emitOk_ ? "" : " (no emissive shader: no bloom)");
    else log::info("lighting: shader failed, using the CPU night tint: {}", errs.str());
    return ok_;
}

LightParams Lighting::compute(double hour, double daylight, const Weather& w, double flash, double flashX) {
    std::array<double, 3> m{1, 1, 1}, l{0, 0, 0};
    for (size_t k = 0; k + 1 < std::size(KEYS); k++) {
        const LightKey& a = KEYS[k];
        const LightKey& b = KEYS[k + 1];
        if (hour < a.h || hour > b.h) continue;
        const double t = (hour - a.h) / (b.h - a.h);
        for (size_t c = 0; c < 3; c++) {
            m[c] = a.mult[c] + (b.mult[c] - a.mult[c]) * t;
            l[c] = a.lift[c] + (b.lift[c] - a.lift[c]) * t;
        }
        break;
    }
    double sat = 1;
    // clouds: dimmer, flatter, less coloured light (gentler at night: the moonlight is already low)
    const double cloud = js::clamp(w.cloud, 0, 1);
    const double avg = (m[0] + m[1] + m[2]) / 3;
    const double dim = 1 - 0.22 * cloud * (0.5 + 0.5 * daylight);
    for (double& c : m) c = (c + (avg - c) * cloud * 0.6) * dim;
    sat -= 0.3 * cloud;
    // heavy rain and storms: darker and cooler
    const double storm = js::clamp((w.rain - 0.3) / 0.7, 0, 1);
    const std::array<double, 3> cool{0.92, 0.97, 1.06};
    for (size_t c = 0; c < 3; c++) m[c] *= (1 - 0.3 * storm) * (1 + (cool[c] - 1) * storm);
    sat *= 1 - 0.25 * storm;
    // fog: milky and washed out
    const double fog = js::clamp(w.fog, 0, 1);
    const std::array<double, 3> haze{16, 17, 19};
    for (size_t c = 0; c < 3; c++) l[c] += haze[c] * fog * (0.3 + 0.7 * daylight);
    sat *= 1 - 0.25 * fog;
    // heat: a warmer, harsher sun
    const double heat = js::clamp((w.temp - 27) / 8, 0, 1) * daylight;
    m[0] *= 1 + 0.04 * heat;
    m[2] *= 1 - 0.10 * heat;

    LightParams p;
    p.mult = {float(m[0]), float(m[1]), float(m[2])};
    p.lift = {float(l[0] / 255), float(l[1] / 255), float(l[2] / 255)};
    p.sat = float(std::max(0.0, sat));
    const double f = js::clamp(flash, 0, 1) * 0.75;
    p.flash = {float(f * 0.80), float(f * 0.85), float(f)};
    p.flashX = flashX;
    // parallax layers: the hue of the light while the sun is up (they darken by themselves at night)
    const double top = std::max({m[0], m[1], m[2], 1e-6});
    const double hue = 0.4 * std::min(1.0, daylight * 2);
    auto byte = [](double v) { return uint8_t(js::round(js::clamp(v, 0, 1) * 255)); };
    p.backdrop = sf::Color(byte(1 + (m[0] / top - 1) * hue), byte(1 + (m[1] / top - 1) * hue), byte(1 + (m[2] / top - 1) * hue));
    p.clouds = sf::Color(byte(0.35 + 0.65 * (m[0] + l[0] / 255)), byte(0.35 + 0.65 * (m[1] + l[1] / 255)),
                         byte(0.35 + 0.65 * (m[2] + l[2] / 255)));
    p.skyDim = 1 - 0.3 * storm;
    p.sky = {float(js::clamp(m[0] + l[0] / 255, 0, 1)), float(js::clamp(m[1] + l[1] / 255, 0, 1)), float(js::clamp(m[2] + l[2] / 255, 0, 1))};
    return p;
}

const sf::Shader* Lighting::prepare(const WorldView& view, const LightMap& map, const World& world, const LightParams& p, double time) {
    if (!ok_ || view.vw <= 0 || !map.ok()) return nullptr;
    shader_.setUniform("tex", sf::Shader::CurrentTexture);
    shader_.setUniform("ground", view.groundTexture());
    shader_.setUniform("meta", map.texture());
    shader_.setUniform("size", sf::Glsl::Vec2(float(view.vw), float(view.vh)));
    shader_.setUniform("origin", sf::Glsl::Vec2(float(view.x0), float(view.y0)));
    shader_.setUniform("worldSize", sf::Glsl::Vec2(float(world.W), float(world.H)));
    shader_.setUniform("mult", p.mult);
    shader_.setUniform("lift", p.lift);
    shader_.setUniform("sat", p.sat);
    shader_.setUniform("flash", p.flash);
    shader_.setUniform("flashX", float(p.flashX - view.x0));
    shader_.setUniform("flashInvR", 1.f / p.flashRadius);
    shader_.setUniform("sky", p.sky);
    shader_.setUniform("depthScale", float(DEPTH_SCALE));
    shader_.setUniform("deep", float(DEEP));
    shader_.setUniform("occlusion", float(OCCLUSION));
    shader_.setUniform("leak", float(LEAK));
    shader_.setUniform("glow", sf::Glsl::Vec3(float(GLOW[0]), float(GLOW[1]), float(GLOW[2])));
    shader_.setUniform("glowEmit", float(GLOW_EMIT));
    shader_.setUniform("leakEmit", float(LEAK_EMIT));
    shader_.setUniform("entityMin", float(ENTITY_MIN));
    shader_.setUniform("skyColor", p.skyColor);
    shader_.setUniform("time", float(std::fmod(time, 3600.0)));
    return &shader_;
}

const sf::Shader* Lighting::prepareEmissive(const WorldView& view, const LightMap& map, const World& world, const LightParams& p,
                                            double time) {
    if (!emitOk_ || view.vw <= 0 || !map.ok()) return nullptr;
    emit_.setUniform("tex", sf::Shader::CurrentTexture);
    emit_.setUniform("meta", map.texture());
    emit_.setUniform("size", sf::Glsl::Vec2(float(view.vw), float(view.vh)));
    emit_.setUniform("origin", sf::Glsl::Vec2(float(view.x0), float(view.y0)));
    emit_.setUniform("worldSize", sf::Glsl::Vec2(float(world.W), float(world.H)));
    emit_.setUniform("sky", p.sky);
    emit_.setUniform("glow", sf::Glsl::Vec3(float(GLOW[0]), float(GLOW[1]), float(GLOW[2])));
    emit_.setUniform("glowBloom", float(GLOW_BLOOM));
    emit_.setUniform("time", float(std::fmod(time, 3600.0)));
    return &emit_;
}

double Lighting::underground(double depthCells) {
    return DEEP + (1 - DEEP) * std::exp(-std::max(0.0, depthCells) / DEPTH_SCALE);
}

} // namespace ant
