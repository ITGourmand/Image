#include "FilterRemap.hpp"
#include "Utils.hpp"
#include <limits>
#include <cmath>
#include <algorithm>

namespace gd {
    namespace Filters {
        namespace {

            // Recherche de la règle la plus proche dans l'espace Oklab
            const std::pair<Pixel, Pixel>* find_closest_rule(const gd::Lab& currentLab, const std::vector<std::pair<Pixel, Pixel>>& rules, float tolerance) {
                if (rules.empty()) return nullptr;

                float min_dist = std::numeric_limits<float>::max();
                const std::pair<Pixel, Pixel>* best_rule = nullptr;

                float max_L_diff = tolerance / 180.0f; 

                for (const auto& rule : rules) {
                    gd::Lab srcLab = rule.first.toOklab();
                    float dl = currentLab.L - srcLab.L;
                    
                    // Si la différence de luminosité perçue est supérieure à la tolérance, on ignore cette règle
                    if (std::abs(dl) > max_L_diff) {
                        continue;
                    }

                    float da = currentLab.a - srcLab.a;
                    float db = currentLab.b - srcLab.b;
                    float dist = (dl * dl) + (da * da) + (db * db);
                    
                    if (dist < min_dist) {
                        min_dist = dist;
                        best_rule = &rule;
                    }
                }
                return best_rule;
            }

            const std::pair<Pixel, Pixel>* find_closest_chromatic_rule( const gd::Lab& currentLab, const gd::HSV& colorHSV, const std::vector<std::pair<Pixel, Pixel>>& rules, float tolerance) {
                if (rules.empty()) return nullptr;

                float min_dist = std::numeric_limits<float>::max();
                const std::pair<Pixel, Pixel>* best_rule = nullptr;

                for (const auto& rule : rules) {
                    gd::HSV srcHSV = rule.first.toHSV();
                    auto [distHUE, _] = gd::Utils::get_hue_distance_and_delta(srcHSV.h, colorHSV.h);
                    if (distHUE > tolerance) {
                        continue;
                    }

                    gd::Lab srcLab = rule.first.toOklab();
                    float dl = currentLab.L - srcLab.L;
                    float da = currentLab.a - srcLab.a;
                    float db = currentLab.b - srcLab.b;
                    float dist = (dl * dl) + (da * da) + (db * db);
                    
                    if (dist < min_dist) {
                        min_dist = dist;
                        best_rule = &rule;
                    }
                }
                return best_rule;
            }

            // Interpolation bilinéaire (split-scale)
            float transfer_bilinear(float valIn, float valSrc, float valTgt) {
                if (valIn >= valSrc) {
                    float denom = 1.0f - valSrc;
                    float pct = (denom > 0.0001f) ? (valIn - valSrc) / denom : 0.0f;
                    return valTgt + pct * (1.0f - valTgt);
                } else {
                    float denom = valSrc;
                    float pct = (denom > 0.0001f) ? (valSrc - valIn) / denom : 0.0f;
                    return valTgt * (1.0f - pct);
                }
            }

            // Traitement si la couleur source ciblée est neutre (ex: Blanc -> Rouge)
            gd::Pixel process_achromatic_rule(const gd::HSV& colorHSV, const gd::HSV& srcHSV, const gd::HSV& tgtHSV, uint8_t alpha) {
                
                float threshold = 0.1f;

                if (srcHSV.v <= threshold) {
                    gd::Pixel white(255, 255, 255, alpha);
                    gd::Pixel tgtPixel(tgtHSV, alpha);
                    return gd::PixelLerp(tgtPixel, white, colorHSV.v);

                } else if (srcHSV.v >= 1.0f - threshold) {
                    gd::Pixel black(0, 0, 0, alpha);
                    gd::Pixel tgtPixel(tgtHSV, alpha);
                    return gd::PixelLerp(black, tgtPixel, colorHSV.v);
                    
                } else {
                    float v_ratio = colorHSV.v / srcHSV.v;
                    return gd::Pixel(gd::HSV{tgtHSV.h, tgtHSV.s, std::min(1.0f, tgtHSV.v * v_ratio)}, alpha);
                }
            }

            // Traitement si la couleur source ciblée est vive (ex: Bleu -> Jaune)
            gd::Pixel process_chromatic_rule(const gd::Pixel& current, const gd::HSV& colorHSV, const gd::Pixel& srcColor, const gd::Pixel& tgtColor, float tolerance) {
                gd::HSV srcHSV = srcColor.toHSV();
                gd::HSV tgtHSV = tgtColor.toHSV();

                if (gd::Utils::is_colorless(srcHSV)) return current;
                auto [dist, _] = gd::Utils::get_hue_distance_and_delta(srcHSV.h, colorHSV.h);
                if (dist > tolerance) return current;

                float L_in = gd::Utils::perceived_luminance(current);
                float L_src = gd::Utils::perceived_luminance(srcColor);
                float L_tgt = gd::Utils::perceived_luminance(tgtColor);

                float S_in = colorHSV.s;
                float S_src = srcHSV.s;
                float S_tgt = tgtHSV.s;

                bool is_tgt_achrom = gd::Utils::is_colorless(tgtHSV);

                float targetL = transfer_bilinear(L_in, L_src, L_tgt);
                float targetS = is_tgt_achrom ? 0.0f : transfer_bilinear(S_in, S_src, S_tgt);

                float solvedS = is_tgt_achrom ? 0.0f : std::max(0.00f, std::min(1.0f, targetS));
                float finalHue = is_tgt_achrom ? 0.0f : tgtHSV.h;
                
                float L_at_v1 = gd::Utils::perceived_luminance(gd::Pixel(gd::HSV{finalHue, solvedS, 1.0f}, 255));
                float solvedV = (L_at_v1 > 0.0001f) ? (targetL / L_at_v1) : 0.0f;
                solvedV = std::max(0.00f, std::min(1.0f, solvedV));

                gd::Pixel algo_res(gd::HSV{finalHue, solvedS, solvedV}, current.a);

                if (current.r == srcColor.r && current.g == srcColor.g && current.b == srcColor.b) {
                    return gd::Pixel(tgtColor.r, tgtColor.g, tgtColor.b, current.a);
                }

                float dR = float(current.r - srcColor.r) * INV_255;
                float dG = float(current.g - srcColor.g) * INV_255;
                float dB = float(current.b - srcColor.b) * INV_255;
                float rDist = std::sqrt(dR * dR + dG * dG + dB * dB);


                constexpr float correction_radius = 0.02f; 
                if (rDist < correction_radius) {
                    float t = rDist / correction_radius;
                    gd::Pixel exact_target(tgtColor.r, tgtColor.g, tgtColor.b, current.a);
                    return gd::PixelLerp(exact_target, algo_res, t);
                }

                return algo_res;
            }

            // Conservé uniquement pour le filtre unitaire "RemapColor"
            gd::Pixel process_single_remap(const gd::Pixel& current, const gd::Pixel& srcColor, const gd::Pixel& tgtColor, float tolerance) {
                gd::HSV srcHSV = srcColor.toHSV();
                gd::HSV tgtHSV = tgtColor.toHSV();
                gd::HSV colorHSV = current.toHSV();
                float k_chroma = gd::Utils::calculate_k_chroma(colorHSV);

                if (gd::Utils::is_colorless(srcHSV)) {
                    gd::Pixel res_achromatic = process_achromatic_rule(colorHSV, srcHSV, tgtHSV, current.a);
                    return gd::PixelLerp(res_achromatic, current, k_chroma);
                } else {
                    gd::Pixel res_chromatic = process_chromatic_rule(current, colorHSV, srcColor, tgtColor, tolerance);
                    return gd::PixelLerp(current, res_chromatic, k_chroma);
                }
            }
        } // namespace anonyme

        Filter ColorRemap(const Pixel& srcColor, const Pixel& tgtColor, float tolerance) {
            return Filter("Remap Color", [srcColor, tgtColor, tolerance](Pixel* pixels, size_t count) {
                for (size_t i = 0; i < count; ++i) {
                    pixels[i] = process_single_remap(pixels[i], srcColor, tgtColor, tolerance);
                }
            });
        }

        Filter PaletteRemap(const ColorMapping& palette, float tolerance) {
            return Filter("Remap Palette", [palette, tolerance](Pixel* pixels, size_t count) {
                if (palette.empty()) return;

                // 1. Séparation initiale de la palette
                std::vector<std::pair<Pixel, Pixel>> achromatic_rules;
                std::vector<std::pair<Pixel, Pixel>> chromatic_rules;
                achromatic_rules.reserve(palette.size());
                chromatic_rules.reserve(palette.size());

                for (const auto& [src, tgt] : palette) {
                    if (gd::Utils::is_colorless(src.toHSV())) {
                        achromatic_rules.push_back({src, tgt});
                    } else {
                        chromatic_rules.push_back({src, tgt});
                    }
                }

                // 2. Traitement des pixels
                for (size_t i = 0; i < count; ++i) {
                    Pixel current = pixels[i];
                    gd::HSV colorHSV = current.toHSV();
                    gd::Lab currentLab = current.toOklab();
                    
                    float k_chroma = gd::Utils::calculate_k_chroma(colorHSV);

                    // Branche Neutre : On n'interroge Oklab que si le pixel a une part de gris
                    Pixel res_achromatic = current;
                    if (k_chroma < 1.0f) {
                        if (const auto* rule = find_closest_rule(currentLab, achromatic_rules, tolerance)) {
                            res_achromatic = process_achromatic_rule(colorHSV, rule->first.toHSV(), rule->second.toHSV(), current.a);
                        }
                    }

                    // Branche Colorée : On n'interroge Oklab que si le pixel a une part colorée
                    Pixel res_chromatic = current;
                    if (k_chroma > 0.0f) {
                        if (const auto* rule = find_closest_chromatic_rule(currentLab, colorHSV, chromatic_rules, tolerance)) {
                            res_chromatic = process_chromatic_rule(current, colorHSV, rule->first, rule->second, tolerance);
                        }
                    }

                    // 3. Fusion finale unique et propre
                    if (achromatic_rules.empty()) {
                        pixels[i] = res_chromatic;
                    } else if (chromatic_rules.empty()) {
                        pixels[i] = res_achromatic;
                    } else {
                        pixels[i] = gd::PixelLerp(res_achromatic, res_chromatic, k_chroma);
                    }
                }
            });
        }

        Filter LabelRemap(const PaletteLabel& source, const PaletteLabel& target, float maxHUE) {
            ColorMapping mapping;

            size_t rampCount = std::min(source.ramps.size(), target.ramps.size());
            for (size_t i = 0; i < rampCount; ++i) {
                const auto& s = source.ramps[i];
                const auto& t = target.ramps[i];
                
                if (s.dark && t.dark)       mapping[*s.dark]    = *t.dark;
                if (s.mid && t.mid)         mapping[*s.mid]     = *t.mid;
                if (s.light && t.light)     mapping[*s.light]   = *t.light;
                if (s.outline && t.outline) mapping[*s.outline] = *t.outline;
            }

            for (const auto& color : source.stabilizers) {
                mapping[color] = color;
            }

            return PaletteRemap(mapping, maxHUE);
        }
    }
}