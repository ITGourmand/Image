#pragma once

#include <cstdint>
#include <utility>
#include "Pixel.hpp"

namespace gd::Utils {

    // Convertit hue (0-360) + chroma + second-largest + offset en composantes RGB [0, 255]
    void hueToRGB(float hue, float c, float x, float m, uint8_t& r, uint8_t& g, uint8_t& b);

    // Calcule le Hue (0-360) à partir de composantes RGB normalisées [0, 1]
    float computeHue(float fr, float fg, float fb, float cmax, float delta);

    // Calcule la luminance perçue d'un pixel
    float perceived_luminance(const Pixel& p);

    // Calcule analytiquement la luminance nominale pour un Hue donné
    float get_nominal_hue_luminance(float hue);

    // Calcule la distance absolue et le delta signés sur un cercle de 360°
    std::pair<float, float> get_hue_distance_and_delta(float h1, float h2);

    // Détermine si une couleur HSV est considérée comme achromatique (neutre/gris)
    bool is_colorless(const HSV& hsv, float threshold = 0.04f);

    // Détermine si un Pixel est considéré comme achromatique (neutre/gris)
    bool is_colorless(const Pixel& p, float threshold = 0.04f);

    // Calcule le facteur d'atténuation selon la pureté de la couleur (HSV)
    float calculate_k_chroma(const HSV& hsv);

    // Calcule le facteur d'atténuation selon la pureté de la couleur (Pixel)
    float calculate_k_chroma(const Pixel& p);

    // Normalise une valeur de Hue en degrés pour qu'elle reste dans l'intervalle [0, 360[
    float normalize_hue(float hue);

    // Calcule la luminance relative standard (ITU-R BT.709) d'un Pixel
    float relative_luminance(const Pixel& p);

} // namespace gd::Utils
