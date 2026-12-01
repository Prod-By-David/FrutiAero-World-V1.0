#include "core/hud.hpp"

#include <cctype>
#include <cstdio>
#include <cstring>

#include "core/mathx.hpp"

namespace fruti {
namespace {

struct Glyph {
    char c;
    uint8_t rows[7];  // 5 bits per row, bit 4 = leftmost pixel
};

const Glyph kGlyphs[] = {
    {' ', {0, 0, 0, 0, 0, 0, 0}},
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}}, {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
    {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}}, {'D', {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}}, {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
    {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}}, {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}}, {'J', {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}},
    {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}}, {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}}, {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}}, {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}}, {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}}, {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}}, {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11}}, {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
    {'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}}, {'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}},
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}}, {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}}, {'3', {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}}, {'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
    {'6', {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}}, {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}}, {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
    {'.', {0, 0, 0, 0, 0, 0x0C, 0x0C}},               {':', {0, 0x0C, 0x0C, 0, 0x0C, 0x0C, 0}},
    {'!', {0x04, 0x04, 0x04, 0x04, 0x04, 0, 0x04}},   {'-', {0, 0, 0, 0x1F, 0, 0, 0}},
    {'/', {0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10}}, {'?', {0x0E, 0x11, 0x01, 0x02, 0x04, 0, 0x04}},
    {'+', {0, 0x04, 0x04, 0x1F, 0x04, 0x04, 0}},       {',', {0, 0, 0, 0, 0x0C, 0x04, 0x08}},
    {'\'', {0x04, 0x04, 0x08, 0, 0, 0, 0}},
};

const Glyph* findGlyph(char c) {
    const char u = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    for (const Glyph& g : kGlyphs)
        if (g.c == u) return &g;
    return &kGlyphs[0];  // unknown characters render as blanks
}

struct Col {
    float r, g, b, a;
};
Col mixc(const Col& a, const Col& b, float t) {
    return {lerpf(a.r, b.r, t), lerpf(a.g, b.g, t), lerpf(a.b, b.b, t), lerpf(a.a, b.a, t)};
}

class Ui {
public:
    Ui(std::vector<Vertex>& out, int w, int h) : out_(out), w_(static_cast<float>(w)), h_(static_cast<float>(h)) {}

    void tri(float x0, float y0, const Col& c0, float x1, float y1, const Col& c1, float x2, float y2, const Col& c2) {
        push(x0, y0, c0);
        push(x1, y1, c1);
        push(x2, y2, c2);
    }
    void rect(float x, float y, float w, float h, const Col& top, const Col& bottom) {
        tri(x, y, top, x + w, y, top, x + w, y + h, bottom);
        tri(x, y, top, x + w, y + h, bottom, x, y + h, bottom);
    }
    // Rounded rectangle with a vertical colour gradient, triangulated as a fan around its centre.
    void roundedRect(float x, float y, float w, float h, float r, const Col& top, const Col& bottom) {
        r = std::min(r, std::min(w, h) * 0.5f);
        constexpr int kSeg = 6;
        std::vector<std::pair<float, float>> pts;
        // Corner centres in perimeter order: top-right, bottom-right, bottom-left, top-left.
        const float cx[4] = {x + w - r, x + w - r, x + r, x + r};
        const float cy[4] = {y + r, y + h - r, y + h - r, y + r};
        for (int c = 0; c < 4; ++c)
            for (int s = 0; s <= kSeg; ++s) {
                const float a = (static_cast<float>(c) * 0.5f + 0.5f * static_cast<float>(s) / kSeg) * kPi - kPi * 0.5f;
                pts.emplace_back(cx[c] + std::cos(a) * r, cy[c] + std::sin(a) * r);
            }
        const Col mid = mixc(top, bottom, 0.5f);
        for (size_t i = 0; i < pts.size(); ++i) {
            const auto& p = pts[i];
            const auto& q = pts[(i + 1) % pts.size()];
            tri(x + w * 0.5f, y + h * 0.5f, mid, p.first, p.second, mixc(top, bottom, (p.second - y) / h), q.first,
                q.second, mixc(top, bottom, (q.second - y) / h));
        }
    }
    void disc(float cx, float cy, float r, const Col& c) {
        constexpr int kSeg = 12;
        for (int i = 0; i < kSeg; ++i) {
            const float a0 = 2.0f * kPi * static_cast<float>(i) / kSeg, a1 = 2.0f * kPi * static_cast<float>(i + 1) / kSeg;
            tri(cx, cy, c, cx + std::cos(a0) * r, cy + std::sin(a0) * r, c, cx + std::cos(a1) * r, cy + std::sin(a1) * r, c);
        }
    }
    void text(float x, float y, int scale, const std::string& s, const Col& c) {
        const float u = static_cast<float>(scale);
        for (size_t i = 0; i < s.size(); ++i) {
            const Glyph* g = findGlyph(s[i]);
            for (int row = 0; row < 7; ++row)
                for (int col = 0; col < 5; ++col)
                    if (g->rows[row] & (0x10 >> col))
                        rect(x + (static_cast<float>(i) * 6.0f + static_cast<float>(col)) * u, y + static_cast<float>(row) * u, u, u, c, c);
        }
    }
    void shadowText(float x, float y, int scale, const std::string& s, const Col& c) {
        text(x + static_cast<float>(scale), y + static_cast<float>(scale), scale, s, {0.0f, 0.15f, 0.3f, c.a * 0.55f});
        text(x, y, scale, s, c);
    }
    // The signature Aero "glass pill": gradient body, white gloss on the upper half, thin bright rim.
    void glossPill(float x, float y, float w, float h, float alpha, const Col& top, const Col& bottom) {
        const float r = h * 0.5f;
        roundedRect(x - 1.5f, y - 1.5f, w + 3.0f, h + 3.0f, r + 1.5f, {1, 1, 1, 0.55f * alpha}, {1, 1, 1, 0.25f * alpha});
        roundedRect(x, y, w, h, r, {top.r, top.g, top.b, top.a * alpha}, {bottom.r, bottom.g, bottom.b, bottom.a * alpha});
        roundedRect(x + h * 0.12f, y + h * 0.07f, w - h * 0.24f, h * 0.45f, r * 0.7f, {1, 1, 1, 0.62f * alpha}, {1, 1, 1, 0.08f * alpha});
    }

private:
    void push(float px, float py, const Col& c) {
        out_.push_back({px / w_ * 2.0f - 1.0f, 1.0f - py / h_ * 2.0f, 0.0f, 0, 0, 1, c.r, c.g, c.b, c.a});
    }
    std::vector<Vertex>& out_;
    float w_, h_;
};

}  // namespace

int hudTextWidth(const std::string& text, int scale) {
    return text.empty() ? 0 : static_cast<int>(text.size()) * 6 * scale - scale;
}

void buildHud(std::vector<Vertex>& out, const HudState& s) {
    out.clear();
    Ui ui(out, s.width, s.height);
    const int u = std::max(2, s.height / 360);
    const float fu = static_cast<float>(u);

    // Fruit counter panel.
    {
        const float x = 12 * fu, y = 12 * fu, w = 84 * fu, h = 46 * fu;
        ui.glossPill(x, y, w, h, 1.0f, {0.30f, 0.85f, 1.0f, 0.88f}, {0.00f, 0.52f, 0.88f, 0.88f});
        ui.shadowText(x + 12 * fu, y + 6 * fu, u, "FRUTAS", {1, 1, 1, 1});
        char buf[32];
        std::snprintf(buf, sizeof buf, "%d/%d", s.fruits, s.totalFruits);
        ui.shadowText(x + 12 * fu, y + 15 * fu, u * 2, buf, {1, 1, 1, 1});
        // Progress bar.
        const float bx = x + 12 * fu, by = y + h - 12 * fu, bw = w - 24 * fu, bh = 5 * fu;
        const float frac = s.totalFruits > 0 ? clampf(static_cast<float>(s.fruits) / static_cast<float>(s.totalFruits), 0.0f, 1.0f) : 0.0f;
        ui.roundedRect(bx, by, bw, bh, bh * 0.5f, {0, 0.25f, 0.45f, 0.55f}, {0, 0.35f, 0.6f, 0.55f});
        if (frac > 0.0f) ui.roundedRect(bx, by, std::max(bh, bw * frac), bh, bh * 0.5f, {0.85f, 1.0f, 0.45f, 1}, {0.35f, 0.9f, 0.2f, 1});
    }

    // Bubble counter (small pill under the panel).
    {
        char buf[32];
        std::snprintf(buf, sizeof buf, "BURBUJAS %d", s.bubbles);
        const float w = static_cast<float>(hudTextWidth(buf, u)) + 20 * fu, h = 14 * fu;
        const float x = 12 * fu, y = 64 * fu;
        ui.glossPill(x, y, w, h, 0.9f, {0.75f, 0.95f, 1.0f, 0.75f}, {0.35f, 0.75f, 0.95f, 0.75f});
        ui.shadowText(x + 10 * fu, y + 3.5f * fu, u, buf, {1, 1, 1, 1});
    }

    // FPS (top-right).
    {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%d FPS", static_cast<int>(s.fps + 0.5f));
        const float w = static_cast<float>(hudTextWidth(buf, u));
        ui.shadowText(static_cast<float>(s.width) - w - 14 * fu, 14 * fu, u, buf, {1, 1, 1, 0.85f});
    }

    // Message pill (bottom centre).
    if (s.messageAlpha > 0.01f && !s.message.empty()) {
        const int ts = u * 2;
        const float tw = static_cast<float>(hudTextWidth(s.message, ts));
        const float w = tw + 36 * fu, h = 22 * fu;
        const float x = (static_cast<float>(s.width) - w) * 0.5f, y = static_cast<float>(s.height) - 76 * fu;
        ui.glossPill(x, y, w, h, s.messageAlpha, {0.35f, 0.9f, 0.75f, 0.9f}, {0.05f, 0.62f, 0.55f, 0.9f});
        ui.shadowText(x + 18 * fu, y + 4 * fu, ts, s.message, {1, 1, 1, s.messageAlpha});
    }

    // Controls hint (bottom-left, fades out).
    if (s.helpAlpha > 0.01f) {
        ui.shadowText(12 * fu, static_cast<float>(s.height) - 16 * fu, u,
                      "WASD MOVER  ESPACIO SALTAR  SHIFT CORRER  M MUSICA  H HUD  R RECARGAR  ESC SALIR",
                      {1, 1, 1, s.helpAlpha});
    }

    // Crosshair.
    ui.disc(static_cast<float>(s.width) * 0.5f, static_cast<float>(s.height) * 0.5f, 1.6f * fu, {1, 1, 1, 0.85f});
}

}  // namespace fruti
