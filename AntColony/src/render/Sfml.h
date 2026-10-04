#pragma once
// Single include point for SFML. The project is written against SFML 3.0.x (pinned in vcpkg.json);
// a different major/minor version fails here instead of with confusing API errors elsewhere.
//
// SFML 3 API notes (differences from SFML 2 that matter in this code base):
//  - Events: `while (const std::optional e = window.pollEvent())`, then `e->is<T>()` / `e->getIf<T>()`.
//  - sf::Text needs a font at construction: sf::Text(font, string, size).
//  - Fonts load with openFromFile(); RenderTexture uses resize({w, h}) instead of create().
//  - Vectors are passed as braced pairs: setPosition({x, y}), VideoMode({w, h}).
//  - Primitive types are scoped: sf::PrimitiveType::Triangles.
#include <SFML/Config.hpp>
#include <SFML/Graphics.hpp>

static_assert(SFML_VERSION_MAJOR == 3 && SFML_VERSION_MINOR == 0, "AntColony is written for SFML 3.0.x (see vcpkg.json)");
