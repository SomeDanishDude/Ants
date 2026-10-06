#include "render/Bloom.h"

#include <algorithm>
#include <sstream>

#include "platform/Log.h"

namespace ant {

namespace {

// Dual-filter (Kawase) downsample: the centre and four diagonal neighbours one source texel out
// (with bilinear filtering each tap averages 2x2 texels).
const char* kDown = R"(#version 120
uniform sampler2D src;
uniform vec2 texel;
void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 s = texture2D(src, uv) * 4.0;
    s += texture2D(src, uv - texel);
    s += texture2D(src, uv + texel);
    s += texture2D(src, uv + vec2(texel.x, -texel.y));
    s += texture2D(src, uv - vec2(texel.x, -texel.y));
    gl_FragColor = s / 8.0;
}
)";

// Upsample of the smaller level (an 8-tap tent) plus this level's own downsampled image.
const char* kUp = R"(#version 120
uniform sampler2D src;
uniform sampler2D add;
uniform vec2 texel;
uniform float addWeight;
void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 s = texture2D(src, uv + vec2(-texel.x * 2.0, 0.0));
    s += texture2D(src, uv + vec2(-texel.x, texel.y)) * 2.0;
    s += texture2D(src, uv + vec2(0.0, texel.y * 2.0));
    s += texture2D(src, uv + vec2(texel.x, texel.y)) * 2.0;
    s += texture2D(src, uv + vec2(texel.x * 2.0, 0.0));
    s += texture2D(src, uv + vec2(texel.x, -texel.y)) * 2.0;
    s += texture2D(src, uv + vec2(0.0, -texel.y * 2.0));
    s += texture2D(src, uv + vec2(-texel.x, -texel.y)) * 2.0;
    gl_FragColor = s / 12.0 + texture2D(add, uv) * addWeight;
}
)";

// Added onto the scene; a little noise where there is glow hides the 8-bit banding of soft gradients.
const char* kComposite = R"(#version 120
uniform sampler2D src;
uniform float strength;
void main() {
    vec3 c = texture2D(src, gl_TexCoord[0].xy).rgb * strength;
    float n = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - 0.5;
    c += step(0.004, max(c.r, max(c.g, c.b))) * n / 255.0;
    gl_FragColor = vec4(c, 1.0);
}
)";

// how much of each level's own image joins on the way up (0 = the emissive image itself, sharpest)
constexpr float ADD[] = {0.30f, 0.55f, 0.70f, 0.85f};

} // namespace

bool Bloom::init() {
    ok_ = false;
    if (!sf::Shader::isAvailable()) {
        log::info("bloom: shaders not available, no bloom");
        return false;
    }
    std::ostringstream errs;
    std::streambuf* old = sf::err().rdbuf(errs.rdbuf());
    ok_ = down_.loadFromMemory(kDown, sf::Shader::Type::Fragment) && up_.loadFromMemory(kUp, sf::Shader::Type::Fragment) &&
          composite_.loadFromMemory(kComposite, sf::Shader::Type::Fragment);
    sf::err().rdbuf(old);
    if (ok_) log::info("bloom: shaders ready");
    else log::info("bloom: shaders failed, no bloom: {}", errs.str());
    return ok_;
}

bool Bloom::begin(unsigned w, unsigned h) {
    if (!ok_ || w == 0 || h == 0) return false;
    if (!sized_ || size_ != sf::Vector2u(w, h)) {
        size_ = {w, h};
        sized_ = true;
        unsigned lw = std::max(1u, w / SCALE), lh = std::max(1u, h / SCALE);
        for (int k = 0; k < LEVELS; k++) {
            if (!levels_[size_t(k)].resize({lw, lh}) || !ups_[size_t(k)].resize({lw, lh})) {
                log::info("bloom: no render textures, no bloom");
                ok_ = false;
                return false;
            }
            levels_[size_t(k)].setSmooth(true);
            ups_[size_t(k)].setSmooth(true);
            lw = std::max(1u, lw / 2);
            lh = std::max(1u, lh / 2);
        }
    }
    sf::RenderTexture& e = levels_[0];
    e.setView(sf::View(sf::FloatRect({0.f, 0.f}, {float(w), float(h)})));
    e.clear(sf::Color::Black);
    return true;
}

void Bloom::apply(sf::RenderTarget& out, float strength) {
    if (!ok_ || !sized_) return;
    levels_[0].display();
    auto pass = [](sf::RenderTexture& dst, const sf::Texture& src, const sf::Shader& sh) {
        dst.setView(dst.getDefaultView());
        sf::Sprite s(src);
        s.setScale({float(dst.getSize().x) / float(src.getSize().x), float(dst.getSize().y) / float(src.getSize().y)});
        sf::RenderStates st;
        st.shader = &sh;
        st.blendMode = sf::BlendNone;
        dst.draw(s, st);
        dst.display();
    };
    for (int k = 1; k < LEVELS; k++) {
        const sf::Texture& src = levels_[size_t(k - 1)].getTexture();
        down_.setUniform("src", sf::Shader::CurrentTexture);
        down_.setUniform("texel", sf::Glsl::Vec2(1.f / float(src.getSize().x), 1.f / float(src.getSize().y)));
        pass(levels_[size_t(k)], src, down_);
    }
    const sf::Texture* cur = &levels_[LEVELS - 1].getTexture();
    for (int k = LEVELS - 2; k >= 0; k--) {
        up_.setUniform("src", sf::Shader::CurrentTexture);
        up_.setUniform("add", levels_[size_t(k)].getTexture());
        up_.setUniform("texel", sf::Glsl::Vec2(0.5f / float(cur->getSize().x), 0.5f / float(cur->getSize().y)));
        up_.setUniform("addWeight", ADD[k]);
        pass(ups_[size_t(k)], *cur, up_);
        cur = &ups_[size_t(k)].getTexture();
    }
    sf::Sprite s(*cur);
    s.setScale({float(size_.x) / float(cur->getSize().x), float(size_.y) / float(cur->getSize().y)});
    composite_.setUniform("src", sf::Shader::CurrentTexture);
    composite_.setUniform("strength", strength);
    sf::RenderStates st;
    st.shader = &composite_;
    st.blendMode = sf::BlendAdd;
    out.draw(s, st);
}

} // namespace ant
