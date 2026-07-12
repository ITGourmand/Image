#include "Pixel.hpp"
#include "Utils.hpp"

namespace gd {

    // ── Constructeurs depuis espaces colorimétriques ─────────────────────────

    Pixel::Pixel(const HSL& hsl, uint8_t alpha) {
        float c = (1.0f - std::abs(2.0f * hsl.l - 1.0f)) * hsl.s;
        float x = c * (1.0f - std::abs(std::fmod(hsl.h / 60.0f, 2.0f) - 1.0f));
        float m = hsl.l - c / 2.0f;
        Utils::hueToRGB(hsl.h, c, x, m, r, g, b);
        a = alpha;
    }

    Pixel::Pixel(const HSV& hsv, uint8_t alpha) {
        float h_mod = std::fmod(hsv.h, 360.0f);
        if (h_mod < 0.0f) h_mod += 360.0f;

        float c = hsv.v * hsv.s;
        float x = c * (1.0f - std::abs(std::fmod(h_mod / 60.0f, 2.0f) - 1.0f));
        float m = hsv.v - c;
        Utils::hueToRGB(h_mod, c, x, m, r, g, b);
        a = alpha;
    }

    Pixel::Pixel(const Lab& c, uint8_t alpha) {
        float l_ = c.L + 0.3963377774f * c.a + 0.2158037573f * c.b;
        float m_ = c.L - 0.1055613458f * c.a - 0.0638541728f * c.b;
        float s_ = c.L - 0.0894841775f * c.a - 1.2914855480f * c.b;
        float l = l_ * l_ * l_;
        float m = m_ * m_ * m_;
        float s = s_ * s_ * s_;
        float fr = +4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s;
        float fg = -1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s;
        float fb = -0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s;
        auto toSRGB = [](float linear) {
            return (linear <= 0.0031308f) ? (12.92f * linear) : (1.055f * std::pow(linear, 1.0f / 2.4f) - 0.055f);
        };
        r = static_cast<uint8_t>(std::roundf(std::clamp(toSRGB(fr), 0.0f, 1.0f) * 255.0f));
        g = static_cast<uint8_t>(std::roundf(std::clamp(toSRGB(fg), 0.0f, 1.0f) * 255.0f));
        b = static_cast<uint8_t>(std::roundf(std::clamp(toSRGB(fb), 0.0f, 1.0f) * 255.0f));
        a = alpha;
    }

    Pixel::Pixel(std::string_view hex) {
        n = nDefaultPixel;
        if (hex.empty()) return;
        if (hex[0] == '#') hex.remove_prefix(1);
        auto hexToUint8 = [](char c1, char c2) -> uint8_t {
            auto parseNibble = [](char c) -> uint8_t {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                return 0;
            };
            return (parseNibble(c1) << 4) | parseNibble(c2);
        };
        if (hex.length() >= 6) {
            r = hexToUint8(hex[0], hex[1]);
            g = hexToUint8(hex[2], hex[3]);
            b = hexToUint8(hex[4], hex[5]);
            a = (hex.length() == 8) ? hexToUint8(hex[6], hex[7]) : 255;
        }
    }

    // ── Conversions ─────────────────────────────────────────────────────────

    uint32_t Pixel::ToABGR() const {
        return (uint32_t(a) << 24) | (uint32_t(b) << 16) | (uint32_t(g) << 8) | uint32_t(r);
    }

    uint32_t Pixel::ToRGBA() const {
        return (uint32_t(r) << 24) | (uint32_t(g) << 16) | (uint32_t(b) << 8) | uint32_t(a);
    }

    HSL Pixel::toHSL() const {
        float fr = r * INV_255, fg = g * INV_255, fb = b * INV_255;
        float cmax = std::max({fr, fg, fb});
        float cmin = std::min({fr, fg, fb});
        float delta = cmax - cmin;
        float l = (cmax + cmin) / 2.0f;
        float divisor = 1.0f - std::abs(2.0f * l - 1.0f);
        float s = (delta == 0.0f || divisor <= 0.0001f) ? 0.0f : delta / divisor;
        return {Utils::computeHue(fr, fg, fb, cmax, delta), s, l};
    }

    HSV Pixel::toHSV() const {
        float fr = r * INV_255, fg = g * INV_255, fb = b * INV_255;
        float cmax = std::max({fr, fg, fb});
        float cmin = std::min({fr, fg, fb});
        float delta = cmax - cmin;
        float s = (cmax == 0.0f) ? 0.0f : delta / cmax;
        return {Utils::computeHue(fr, fg, fb, cmax, delta), s, cmax};
    }

    Lab Pixel::toOklab() const {
        auto toLinear = [](float c) {
            return (c <= 0.04045f) ? (c / 12.92f) : std::pow((c + 0.055f) / 1.055f, 2.4f);
        };
        float fr = toLinear(r * INV_255);
        float fg = toLinear(g * INV_255);
        float fb = toLinear(b * INV_255);
        float l = 0.4122214708f * fr + 0.5363320363f * fg + 0.0514459929f * fb;
        float m = 0.2119034982f * fr + 0.6806995451f * fg + 0.1073969566f * fb;
        float s = 0.0883024619f * fr + 0.2817188376f * fg + 0.6299787005f * fb;
        float l_ = std::cbrt(l); float m_ = std::cbrt(m); float s_ = std::cbrt(s);
        return {
            0.2104542553f * l_ + 0.7936177850f * m_ - 0.0040720468f * s_,
            1.9779984951f * l_ - 2.4285922050f * m_ + 0.4505937099f * s_,
            0.0259040371f * l_ + 0.7827717662f * m_ - 0.8086757660f * s_
        };
    }

    std::string Pixel::toHex(bool includeAlpha) const {
        const char hexChars[] = "0123456789ABCDEF";
        std::string res = includeAlpha ? "#00000000" : "#000000";
        res[1] = hexChars[(r >> 4) & 0x0F]; res[2] = hexChars[r & 0x0F];
        res[3] = hexChars[(g >> 4) & 0x0F]; res[4] = hexChars[g & 0x0F];
        res[5] = hexChars[(b >> 4) & 0x0F]; res[6] = hexChars[b & 0x0F];
        if (includeAlpha) {
            res[7] = hexChars[(a >> 4) & 0x0F]; res[8] = hexChars[a & 0x0F];
        }
        return res;
    }

    float Pixel::getDeltaEsq(const Pixel& other) const {
        Lab lab1 = this->toOklab();
        Lab lab2 = other.toOklab();
        float dL = lab1.L - lab2.L;
        float da = lab1.a - lab2.a;
        float db = lab1.b - lab2.b;
        return dL * dL + da * da + db * db;
    }

    // ── Opérateurs arithmétiques ────────────────────────────────────────────

    Pixel Pixel::operator*(const float i) const {
        return Pixel(
            static_cast<uint8_t>(std::clamp(float(r) * i, 0.0f, 255.0f)),
            static_cast<uint8_t>(std::clamp(float(g) * i, 0.0f, 255.0f)),
            static_cast<uint8_t>(std::clamp(float(b) * i, 0.0f, 255.0f)),
            a
        );
    }

    Pixel Pixel::operator/(const float i) const {
        if (i == 0.0f) return Pixel(0, 0, 0, a);
        return Pixel(
            static_cast<uint8_t>(std::clamp(float(r) / i, 0.0f, 255.0f)),
            static_cast<uint8_t>(std::clamp(float(g) / i, 0.0f, 255.0f)),
            static_cast<uint8_t>(std::clamp(float(b) / i, 0.0f, 255.0f)),
            a
        );
    }

    Pixel& Pixel::operator*=(const float i) { *this = *this * i; return *this; }
    Pixel& Pixel::operator/=(const float i) { *this = *this / i; return *this; }

    Pixel Pixel::operator+(const Pixel& p) const {
        return Pixel(uint8_t(std::min(255, r + p.r)), uint8_t(std::min(255, g + p.g)),
                     uint8_t(std::min(255, b + p.b)), uint8_t(std::min(255, a + p.a)));
    }

    Pixel Pixel::operator-(const Pixel& p) const {
        return Pixel(uint8_t(std::max(0, r - p.r)), uint8_t(std::max(0, g - p.g)),
                     uint8_t(std::max(0, b - p.b)), uint8_t(std::max(0, a - p.a)));
    }

    Pixel& Pixel::operator+=(const Pixel& p) { *this = *this + p; return *this; }
    Pixel& Pixel::operator-=(const Pixel& p) { *this = *this - p; return *this; }

    Pixel Pixel::operator*(const Pixel& p) const {
        return Pixel(uint8_t((float(r) * float(p.r)) * INV_255), uint8_t((float(g) * float(p.g)) * INV_255),
                     uint8_t((float(b) * float(p.b)) * INV_255), uint8_t((float(a) * float(p.a)) * INV_255));
    }

    Pixel& Pixel::operator*=(const Pixel& p) { *this = *this * p; return *this; }

    std::ostream& operator<<(std::ostream& os, const Pixel& p) {
        os << "(" << (int)p.r << "," << (int)p.g << "," << (int)p.b << "," << (int)p.a << ")";
        return os;
    }

    // ── Fonctions utilitaires de construction ───────────────────────────────

    Pixel PixelF(float red, float green, float blue, float alpha) {
        return Pixel(uint8_t(red * 255.0f), uint8_t(green * 255.0f), uint8_t(blue * 255.0f), uint8_t(alpha * 255.0f));
    }

    Pixel PixelHSL(float h, float s, float l, float alpha) {
        return Pixel(HSL{h, s, l}, uint8_t(alpha * 255.0f));
    }

    Pixel PixelHSV(float h, float s, float v, float alpha) {
        return Pixel(HSV{h, s, v}, uint8_t(alpha * 255.0f));
    }

    Pixel PixelLab(float L, float a, float b, float alpha) {
        return Pixel(Lab{L, a, b}, uint8_t(alpha * 255.0f));
    }

    Pixel PixelLerp(const gd::Pixel& p1, const gd::Pixel& p2, float t) {
        const float ct = std::clamp(t, 0.0f, 1.0f);
        return Pixel(
            static_cast<uint8_t>(std::roundf(std::clamp(float(p1.r) + float(p2.r - p1.r) * ct, 0.0f, 255.0f))),
            static_cast<uint8_t>(std::roundf(std::clamp(float(p1.g) + float(p2.g - p1.g) * ct, 0.0f, 255.0f))),
            static_cast<uint8_t>(std::roundf(std::clamp(float(p1.b) + float(p2.b - p1.b) * ct, 0.0f, 255.0f))),
            static_cast<uint8_t>(std::roundf(std::clamp(float(p1.a) + float(p2.a - p1.a) * ct, 0.0f, 255.0f)))
        );
    }

    Pixel PixelPaintLerp(const gd::Pixel& p1, const gd::Pixel& p2, float t) {
        const float ct = std::clamp(t, 0.0f, 1.0f);

        uint8_t r = 0, g = 0, b = 0;
        mixbox_lerp(p1.r, p1.g, p1.b, p2.r, p2.g, p2.b, ct, &r, &g, &b);

        uint8_t a = static_cast<uint8_t>(p1.a * (1.0f - ct) + p2.a * ct);
        return Pixel(r, g, b, a);
    }

    // ── Constantes de couleur ───────────────────────────────────────────────

    const Pixel GREY(192, 192, 192), DARK_GREY(128, 128, 128), VERY_DARK_GREY(64, 64, 64);
    const Pixel RED(255, 0, 0), DARK_RED(128, 0, 0), VERY_DARK_RED(64, 0, 0);
    const Pixel YELLOW(255, 255, 0), DARK_YELLOW(128, 128, 0), VERY_DARK_YELLOW(64, 64, 0);
    const Pixel GREEN(0, 255, 0), DARK_GREEN(0, 128, 0), VERY_DARK_GREEN(0, 64, 0);
    const Pixel CYAN(0, 255, 255), DARK_CYAN(0, 128, 128), VERY_DARK_CYAN(0, 64, 64);
    const Pixel BLUE(0, 0, 255), DARK_BLUE(0, 0, 128), VERY_DARK_BLUE(0, 0, 64);
    const Pixel MAGENTA(200, 0, 255), DARK_MAGENTA(128, 0, 255), VERY_DARK_MAGENTA(64, 0, 128);
    const Pixel PINK(255, 0, 200), DARK_PINK(255, 0, 128), VERY_DARK_PINK(128, 0, 64);
    const Pixel WHITE(255, 255, 255), BLACK(0, 0, 0), BLANK(0, 0, 0, 0), TANGERINE(255, 165, 0);
}
