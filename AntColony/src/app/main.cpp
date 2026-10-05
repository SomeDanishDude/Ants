// AntColony.exe entry point (options: see app/CommandLine.h).
//   AntColony.exe                    open the game window
//   AntColony.exe --smoke out.png    toolchain check: window + OpenGL context, gradient, system fonts,
//                                    GLSL shader compile, off-screen render saved as PNG.
// Every run writes %APPDATA%\AntColony\logs\last.log (GL driver, fonts, results).
#include <exception>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

#include <windows.h>
#include <GL/gl.h>
#include <objbase.h>

#include "app/CommandLine.h"
#include "app/Game.h"
#include "platform/Log.h"
#include "render/IconAtlas.h"
#include "platform/Paths.h"
#include "render/Sfml.h"
#include "ui/Fonts.h"

namespace {

// GLSL 1.20: SFML uses a compatibility context, so the fixed-function inputs (gl_Color) are available.
const char* kTestShader = R"(#version 120
void main() {
    vec4 c = gl_Color;
    gl_FragColor = vec4(c.rgb * vec3(1.0, 0.97, 0.88), c.a);
}
)";

std::ostringstream g_sfErr;   // SFML's error stream, copied into the log

void flushSfmlErrors() {
    const std::string s = g_sfErr.str();
    if (s.empty()) return;
    ant::log::info("sfml: {}", s);
    g_sfErr.str({});
}

std::filesystem::path utf8Path(const std::string& s) { return std::filesystem::path(reinterpret_cast<const char8_t*>(s.c_str())); }

std::string glString(GLenum e) {
    const GLubyte* s = glGetString(e);
    return s ? reinterpret_cast<const char*>(s) : "?";
}

void vertical(sf::VertexArray& va, float x0, float y0, float x1, float y1, sf::Color top, sf::Color bottom) {
    const sf::Vector2f p[6] = {{x0, y0}, {x1, y0}, {x0, y1}, {x1, y0}, {x1, y1}, {x0, y1}};
    const sf::Color c[6] = {top, top, bottom, top, bottom, bottom};
    for (int i = 0; i < 6; i++) {
        sf::Vertex v;
        v.position = p[i];
        v.color = c[i];
        va.append(v);
    }
}

// Sky + ground gradient, a cream card drawn through the test shader, and serif/sans text.
void drawScene(sf::RenderTarget& t, const ant::ui::Fonts& fonts, const sf::Shader* shader) {
    const float W = float(t.getSize().x), H = float(t.getSize().y);
    const float ground = H * 0.62f;
    sf::VertexArray bg(sf::PrimitiveType::Triangles);
    vertical(bg, 0, 0, W, ground, sf::Color(0x5f, 0x9f, 0xd8), sf::Color(0xcf, 0xe6, 0xf2));
    vertical(bg, 0, ground, W, ground + 6, sf::Color(0x6a, 0x9a, 0x3c), sf::Color(0x55, 0x80, 0x2e));
    vertical(bg, 0, ground + 6, W, H, sf::Color(0x8a, 0x64, 0x3c), sf::Color(0x4a, 0x33, 0x1d));
    t.draw(bg);

    sf::RectangleShape card({W * 0.5f, H * 0.3f});
    card.setPosition({W * 0.25f, H * 0.18f});
    card.setFillColor(sf::Color(0xf6, 0xef, 0xdc));
    card.setOutlineColor(sf::Color(0x8a, 0x6f, 0x45));
    card.setOutlineThickness(2.f);
    sf::RenderStates st;
    st.shader = shader;
    t.draw(card, st);

    sf::Text title(fonts.serif(), "Ant Colony", 44);
    title.setFillColor(sf::Color(0x3b, 0x2a, 0x17));
    title.setPosition({W * 0.25f + 28.f, H * 0.18f + 18.f});
    t.draw(title);
    sf::Text sub(fonts.sans(), "Native C++ / SFML 3 - toolchain smoke test", 18);
    sub.setFillColor(sf::Color(0x5a, 0x48, 0x30));
    sub.setPosition({W * 0.25f + 30.f, H * 0.18f + 84.f});
    t.draw(sub);
}

int runSmoke(const std::filesystem::path& out) {
    bool ok = true;
    sf::RenderWindow window(sf::VideoMode({960u, 540u}), "Ant Colony - smoke test", sf::Style::Default, sf::State::Windowed);
    window.setVerticalSyncEnabled(true);
    if (!window.setActive(true)) { ant::log::info("FAIL window.setActive"); ok = false; }
    const sf::ContextSettings cs = window.getSettings();
    ant::log::info("GL vendor:   {}", glString(GL_VENDOR));
    ant::log::info("GL renderer: {}", glString(GL_RENDERER));
    ant::log::info("GL version:  {} (context {}.{}, depth {}, stencil {}, aa {}, flags {})", glString(GL_VERSION),
                   cs.majorVersion, cs.minorVersion, cs.depthBits, cs.stencilBits, cs.antiAliasingLevel, cs.attributeFlags);

    ant::ui::Fonts fonts;
    if (!fonts.load()) { ant::log::info("FAIL no usable system font"); ok = false; }
    ant::log::info("fonts: {}", fonts.describe());

    sf::Shader shader;
    const bool shadersAvailable = sf::Shader::isAvailable();
    bool shaderOk = false;
    if (shadersAvailable) shaderOk = shader.loadFromMemory(kTestShader, sf::Shader::Type::Fragment);
    ant::log::info("shaders: available={} test-compile={}", shadersAvailable, shaderOk);
    if (!shaderOk) ok = false;
    flushSfmlErrors();

    sf::RenderTexture rt;
    if (!rt.resize({960u, 540u})) { ant::log::info("FAIL RenderTexture"); return 3; }
    drawScene(rt, fonts, shaderOk ? &shader : nullptr);
    rt.display();
    const sf::Image img = rt.getTexture().copyToImage();
    if (img.saveToFile(out)) {
        ant::log::info("png: {}", out.string());
    } else {
        ant::log::info("FAIL writing {}", out.string());
        ok = false;
    }
    flushSfmlErrors();

    // Show the frame briefly so the window path (swap, events, DPI) is exercised too.
    sf::Clock clock;
    sf::Sprite sprite(rt.getTexture());
    while (window.isOpen() && clock.getElapsedTime().asSeconds() < 1.5f) {
        while (const std::optional ev = window.pollEvent())
            if (ev->is<sf::Event::Closed>()) window.close();
        window.clear();
        window.draw(sprite);
        window.display();
    }
    ant::log::info("smoke: {}", ok ? "OK" : "FAILED");
    return ok ? 0 : 2;
}

} // namespace

int main(int argc, char** argv) {
    // --data DIR must apply before the log file opens
    for (int i = 1; i + 1 < argc; i++)
        if (std::string(argv[i]) == "--data") ant::paths::setAppData(utf8Path(argv[i + 1]));
    ant::log::open();
    // COM for the Windows file dialogs (import / export)
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    sf::err().rdbuf(g_sfErr.rdbuf());
    std::vector<std::string> args(argv + 1, argv + argc);
    ant::log::info("AntColony start, SFML {}.{}.{}, args: {}", SFML_VERSION_MAJOR, SFML_VERSION_MINOR, SFML_VERSION_PATCH, args.size());
    try {
        const ant::CommandLine cl = ant::CommandLine::parse(args);
        for (const auto& e : cl.errors) ant::log::info("command line: {}", e);
        if (cl.smoke) return runSmoke(utf8Path(*cl.smoke));
        if (cl.iconSheet) {
            ant::ui::Fonts fonts;
            fonts.load();
            ant::IconAtlas atlas;
            const bool ok = atlas.build() && atlas.saveSheet(utf8Path(*cl.iconSheet), &fonts.sans(), 4);
            ant::log::info("icon sheet {} -> {}", *cl.iconSheet, ok ? "ok" : "FAILED");
            return ok ? 0 : 2;
        }
        int rc = 0;
        {
            ant::Game game(cl);
            rc = cl.shot ? game.shot() : game.run();
        }
        flushSfmlErrors();
        if (SUCCEEDED(com)) CoUninitialize();
        return rc;
    } catch (const std::exception& e) {
        flushSfmlErrors();
        ant::log::info("FATAL: {}", e.what());
        MessageBoxA(nullptr, e.what(), "Ant Colony", MB_ICONERROR | MB_OK);
        return 1;
    }
}
