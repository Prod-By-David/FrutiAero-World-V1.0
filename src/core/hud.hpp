// Heads-up display built entirely from code: glossy "Aero" pills and an embedded 5x7 bitmap font.
#pragma once
#include <string>
#include <vector>

#include "core/geometry.hpp"

namespace fruti {

struct HudState {
    int width = 1280, height = 720;
    int fruits = 0, totalFruits = 0, bubbles = 0, round = 1;
    std::string message;
    float messageAlpha = 0.0f;
    float helpAlpha = 0.0f;
    float fps = 0.0f;
};

// Appends a triangle list in NDC to `out` (cleared first).
void buildHud(std::vector<Vertex>& out, const HudState& state);

// Width in pixels of `text` drawn with the embedded font at the given pixel scale.
int hudTextWidth(const std::string& text, int scale);

}  // namespace fruti
