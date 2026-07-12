#include "Utils.hpp"
#include <cmath>
#include <algorithm>

namespace gd::Utils {

    void hueToRGB(float hue, float c, float x, float m, uint8_t& r, uint8_t& g, uint8_t& b) {
        float fr = 0.0f, fg = 0.0f, fb = 0.0f;
        if      (hue <  60.0f)  { fr = c; fg = x; }
        else if (hue < 120.0f)  { fr = x; fg = c; }
        else if (hue < 180.0f)  { fg = c; fb = x; }
        else if (hue < 240.0f)  { fg = x; fb = c; }
        else if (hue < 300.0f)  { fr = x; fb = c; }
        else                    { fr = c; fb = x; }
        r = static_cast<uint8_t>(std::roundf(std::clamp(fr + m, 0.0f, 1.0f) * 255.0f));
        g = static_cast<uint8_t>(std::roundf(std::clamp(fg + m, 0.0f, 1.0f) * 255.0f));
        b = static_cast<uint8_t>(std::roundf(std::clamp(fb + m, 0.0f, 1.0f) * 255.0f));
    }

    float computeHue(float fr, float fg, float fb, float cmax, float delta) {
        if (delta == 0.0f) return 0.0f;
        float h;
        if      (cmax == fr) h = 60.0f * std::fmod((fg - fb) / delta, 6.0f);
        else if (cmax == fg) h = 60.0f * ((fb - fr) / delta + 2.0f);
        else                 h = 60.0f * ((fr - fg) / delta + 4.0f);
        if (h < 0.0f) h += 360.0f;
        return h;
    }

    float perceived_luminance(const Pixel& p) {
        return (p.r + p.g + p.b) / (3.0f * 255.0f);
    }

    float get_nominal_hue_luminance(float hue) {
        float h_mod = std::fmod(hue, 360.0f);
        if (h_mod < 0.0f) h_mod += 360.0f;
        float x = 1.0f - std::abs(std::fmod(h_mod / 60.0f, 2.0f) - 1.0f);
        return (1.0f + x) / 3.0f;
    }

    std::pair<float, float> get_hue_distance_and_delta(float h1, float h2) {
        float delta = h2 - h1;
        if (delta > 180.0f)       delta -= 360.0f;
        else if (delta < -180.0f) delta += 360.0f;
        return {std::abs(delta), delta};
    }

    bool is_colorless(const HSV& hsv, float threshold) {
        float chroma = hsv.v * hsv.s;
        bool imperceptible = (hsv.v <= (60.0f / 255.0f)) || 
                             ((hsv.v * (1.0f - hsv.s)) >= (220.0f / 255.0f));
        return (chroma <= threshold) || imperceptible;
    }

    bool is_colorless(const Pixel& p, float threshold) {
        return is_colorless(p.toHSV(), threshold);
    }

    float calculate_k_chroma(const HSV& hsv) {
        float chroma = hsv.v * hsv.s;
        constexpr float chroma_low = 0.03f;
        constexpr float chroma_high = 0.15f;

        if (chroma <= chroma_low)       return 0.0f;
        if (chroma >= chroma_high)      return 1.0f;
        return (chroma - chroma_low) / (chroma_high - chroma_low);
    }

    float calculate_k_chroma(const Pixel& p) {
        return calculate_k_chroma(p.toHSV());
    }

    float normalize_hue(float hue) {
        float h = std::fmod(hue, 360.0f);
        if (h < 0.0f) h += 360.0f;
        return h;
    }

    float relative_luminance(const Pixel& p) {
        auto toLinear = [](float c) {
            return (c <= 0.04045f) ? (c / 12.92f) : std::pow((c + 0.055f) / 1.055f, 2.4f);
        };
        float r_lin = toLinear(p.r * INV_255);
        float g_lin = toLinear(p.g * INV_255);
        float b_lin = toLinear(p.b * INV_255);
        return 0.2126f * r_lin + 0.7152f * g_lin + 0.0722f * b_lin;
    }

} // namespace gd::Utils
