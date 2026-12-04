#include "ui/view/art_glyph.hpp"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kPi = 3.14159265358979f;

/** The share of the smaller side of the tile that the glyph spans, from edge to edge */
constexpr float kSpan = 0.40f;

struct Vec {
    float x;
    float y;
};

// Each glyph is a union of signed distance shapes in a unit space: (0, 0) is the center, y points
// down and the glyph spans [-1, 1] on its larger side. Negative inside, positive outside.

float circle(Vec p, Vec c, float r) { return std::hypot(p.x - c.x, p.y - c.y) - r; }

float roundedBox(Vec p, Vec c, float hx, float hy, float r) {
    const float qx = std::fabs(p.x - c.x) - (hx - r);
    const float qy = std::fabs(p.y - c.y) - (hy - r);
    return std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - r;
}

/** A segment from a to b, `t` thick on each side, with round ends */
float capsule(Vec p, Vec a, Vec b, float t) {
    const float bax = b.x - a.x;
    const float bay = b.y - a.y;
    const float h   = std::clamp(((p.x - a.x) * bax + (p.y - a.y) * bay) / (bax * bax + bay * bay), 0.0f, 1.0f);
    return std::hypot(p.x - a.x - bax * h, p.y - a.y - bay * h) - t;
}

Vec rotate(Vec p, float angle) {
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    return {p.x * c - p.y * s, p.x * s + p.y * c};
}

float folder(Vec p) {
    float d = roundedBox(p, {0.0f, 0.12f}, 0.9f, 0.58f, 0.12f);
    d       = std::min(d, roundedBox(p, {-0.48f, -0.5f}, 0.4f, 0.2f, 0.1f));
    return d;
}

float sync(Vec p) {
    // The folder, with a down arrow carved through it
    const float d = folder(p);
    float arrow   = capsule(p, {0.0f, -0.18f}, {0.0f, 0.46f}, 0.085f);
    arrow         = std::min(arrow, capsule(p, {0.0f, 0.48f}, {-0.27f, 0.21f}, 0.085f));
    arrow         = std::min(arrow, capsule(p, {0.0f, 0.48f}, {0.27f, 0.21f}, 0.085f));
    return std::max(d, -arrow);
}

float neutral(Vec p) {
    float d = circle(p, {0.0f, 0.0f}, 0.62f);
    // Four bars through the center give the eight teeth
    for (int i = 0; i < 4; i++) {
        d = std::min(d, roundedBox(rotate(p, static_cast<float>(i) * kPi / 4), {0.0f, 0.0f}, 0.15f, 0.88f, 0.04f));
    }
    return std::max(d, -circle(p, {0.0f, 0.0f}, 0.26f));
}

float getDistance(ArtGlyph glyph, Vec p) {
    switch (glyph) {
        case ArtGlyph::Sync: return sync(p);
        case ArtGlyph::Folder: return folder(p);
        case ArtGlyph::Neutral: return neutral(p);
    }
    return 1e9f;
}

}  // namespace

float getArtGlyphCoverage(ArtGlyph glyph, int x, int y, int width, int height) {
    // How many pixels one unit of the glyph space covers: the glyph spans [-1, 1] over `kSpan` of the side
    const float scale = kSpan * static_cast<float>(std::min(width, height)) / 2.0f;
    if (scale <= 0.0f) return 0.0f;
    const Vec p = {(static_cast<float>(x) + 0.5f - static_cast<float>(width) / 2.0f) / scale,
                   (static_cast<float>(y) + 0.5f - static_cast<float>(height) / 2.0f) / scale};
    // The distance in pixels, as one pixel wide ramp
    return std::clamp(0.5f - getDistance(glyph, p) * scale, 0.0f, 1.0f);
}

void renderArtGlyph(uint32_t* pixels, int width, int height, int pitchPixels, ArtGlyph glyph, uint8_t alpha) {
    const float scale = kSpan * static_cast<float>(std::min(width, height)) / 2.0f;
    // The glyph stays within 1.1 units of the center
    const int reach = static_cast<int>(std::ceil(scale * 1.1f)) + 1;
    const int x0    = std::max(0, width / 2 - reach);
    const int x1    = std::min(width, width / 2 + reach);
    const int y0    = std::max(0, height / 2 - reach);
    const int y1    = std::min(height, height / 2 + reach);
    for (int y = y0; y < y1; y++) {
        uint32_t* row = pixels + static_cast<size_t>(y) * static_cast<size_t>(pitchPixels);
        for (int x = x0; x < x1; x++) {
            const float coverage = getArtGlyphCoverage(glyph, x, y, width, height);
            if (coverage <= 0.0f) continue;
            // White over the pixel, in premultiplied alpha: source + destination * (1 - source alpha)
            const float sourceAlpha = coverage * static_cast<float>(alpha) / 255.0f;
            const uint32_t pixel    = row[x];
            const auto blend        = [&](int shift) {
                const float destination = static_cast<float>((pixel >> shift) & 0xff);
                return static_cast<uint32_t>(std::clamp(255.0f * sourceAlpha + destination * (1.0f - sourceAlpha) + 0.5f, 0.0f, 255.0f));
            };
            row[x] = (blend(24) << 24) | (blend(16) << 16) | (blend(8) << 8) | blend(0);
        }
    }
}
