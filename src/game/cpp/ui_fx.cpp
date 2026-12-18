// Scanline-clipped vertical gradient renderer for rounded buttons.

#include <math.h>
#include <stdint.h>

extern "C" void rect(float x, float y, float w, float h, uint32_t color);

namespace {

// Keep the vertical shading clearly visible, but softer than the old glossy
// 1.24 / 0.72 split.  This preserves depth instead of making faces look flat.
constexpr float kTopShade = 1.16f;
constexpr float kBottomShade = 0.84f;

constexpr uint32_t kAlphaMask = 0xFF000000u;

inline uint32_t channel_of(uint32_t color, int shift) {
    return (color >> shift) & 0xFFu;
}

inline uint32_t scaled_channel(uint32_t value, float k) {
    float v = static_cast<float>(value) * k;
    if (v > 255.0f) {
        v = 255.0f;
    }
    return static_cast<uint32_t>(v + 0.5f);
}

uint32_t shade_argb(uint32_t color, float k) {
    return (color & kAlphaMask) | (scaled_channel(channel_of(color, 16), k) << 16) |
           (scaled_channel(channel_of(color, 8), k) << 8) |
           scaled_channel(channel_of(color, 0), k);
}

inline uint32_t mix_channel(uint32_t top_c, uint32_t bottom_c, float t) {
    // Subtract in float: uint32_t would underflow when the bottom shade is darker.
    float v = static_cast<float>(top_c) +
              (static_cast<float>(bottom_c) - static_cast<float>(top_c)) * t;
    return static_cast<uint32_t>(v + 0.5f);
}

uint32_t lerp_argb(uint32_t top, uint32_t bottom, float t) {
    uint32_t r = mix_channel(channel_of(top, 16), channel_of(bottom, 16), t);
    uint32_t g = mix_channel(channel_of(top, 8), channel_of(bottom, 8), t);
    uint32_t b = mix_channel(channel_of(top, 0), channel_of(bottom, 0), t);
    return (top & kAlphaMask) | (r << 16) | (g << 8) | b;
}

// Compute horizontal corner-arc inset at vertical distance |dy| from arc center.
inline float row_inset(float dy, float rad) {
    float d = fabsf(dy);
    if (d >= rad) {
        return rad;
    }
    return rad - sqrtf(rad * rad - d * d);
}

inline float row_inset_for(float row_center, float cy, float rad) {
    if (rad <= 0.0f) {
        return 0.0f;
    }
    return row_inset(row_center - cy, rad);
}

}  // namespace

extern "C" void cb_button_gradient(float x, float y, float w, float h, float rad, uint32_t color) {
    if (w <= 0.0f || h <= 0.0f) {
        return;
    }
    if (rad > h / 2.0f) {
        rad = h / 2.0f;
    }
    if (rad > w / 2.0f) {
        rad = w / 2.0f;
    }
    const uint32_t top = shade_argb(color, kTopShade);
    const uint32_t bottom = shade_argb(color, kBottomShade);
    const float cy_top = y + rad;
    const float cy_bottom = y + h - rad;
    const float y_end = y + h;
    // Emit pixel-aligned scanline strips clipped to [y, y + h].
    const int first = static_cast<int>(floorf(y));
    const int last = static_cast<int>(ceilf(y_end));
    for (int py = first; py < last; ++py) {
        const float r0 = fmaxf(static_cast<float>(py), y);
        const float r1 = fminf(static_cast<float>(py) + 1.0f, y_end);
        if (r1 <= r0) {
            continue;
        }
        // Sample row center clamped to the clipped scanline bounds.
        const float rc = fminf(fmaxf(static_cast<float>(py) + 0.5f, r0), r1);
        const float t = (h > 1.0f) ? (rc - y) / h : 0.0f;
        const uint32_t c = lerp_argb(top, bottom, t);
        // Apply corner-arc inset outside straight side segments.
        float inset = 0.0f;
        if (rc < cy_top) {
            inset = row_inset_for(rc, cy_top, rad);
        } else if (rc > cy_bottom) {
            inset = row_inset_for(rc, cy_bottom, rad);
        }
        const float sw = w - 2.0f * inset;
        if (sw > 0.0f) {
            rect(x + inset, r0, sw, r1 - r0, c);
        }
    }
}

// A small finger-centred diffuse highlight. Rows are conservatively clipped to
// the rounded face (including both row edges), without changing GPU scissor
// state or interfering with nested scroll views. Only emitted while held.
extern "C" void cb_button_glow(float x, float y, float w, float h, float rad,
                                float px, float py, float alpha) {
    if (w <= 0 || h <= 0 || alpha <= 0) return;
    rad = fmaxf(0, fminf(rad, fminf(w, h) * 0.5f));
    /* A soft, local spot directly underneath the finger. */
    float radius = fmaxf(1, fminf(w * 0.28f, h * 0.90f));
    float top = fmaxf(y, py - radius), bottom = fminf(y + h, py + radius);
    if (top >= bottom) return;
    const int rows = 24, cols = 32;
    for (int row = 0; row < rows; ++row) {
        float y0 = top + (bottom - top) * row / rows;
        float y1 = top + (bottom - top) * (row + 1) / rows;
        float inset0 = y0 < y + rad ? row_inset_for(y0, y + rad, rad)
                     : y0 > y + h - rad ? row_inset_for(y0, y + h - rad, rad) : 0;
        float inset1 = y1 < y + rad ? row_inset_for(y1, y + rad, rad)
                     : y1 > y + h - rad ? row_inset_for(y1, y + h - rad, rad) : 0;
        float inset = fmaxf(inset0, inset1);
        float left = fmaxf(x + inset, px - radius);
        float right = fminf(x + w - inset, px + radius);
        if (left >= right) continue;
        for (int col = 0; col < cols; ++col) {
            float x0 = left + (right - left) * col / cols;
            float x1 = left + (right - left) * (col + 1) / cols;
            float dx = ((x0 + x1) * 0.5f - px) / radius;
            float dy = ((y0 + y1) * 0.5f - py) / radius;
            float q = dx * dx + dy * dy;
            if (q >= 1) continue;
            float strength = (1 - q) * (1 - q) * 0.32f * fminf(alpha, 1);
            unsigned a = static_cast<unsigned>(strength * 255.0f);
            if (a) rect(x0, y0, x1 - x0, y1 - y0, (a << 24) | 0x00FFFFFFu);
        }
    }
}
