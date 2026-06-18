#include <emscripten/bind.h>
#include <emscripten/val.h>
#include <string>
#include <vector>
#include <optional>
#include <unordered_map>

#include "Pixel.h"
#include "Filter.h"
#include "Image.h"
#include "PaletteIO.h"
#include "FilterRemap.h"

using namespace emscripten;

EMSCRIPTEN_BINDINGS(gd_core) {
    // =========================================================================
    // VECTORS & MAPS (Nécessaires pour les API qui renvoient ou acceptent des collections)
    // =========================================================================
    register_vector<gd::Pixel>("VectorPixel");
    register_map<gd::Pixel, uint32_t>("PixelCountMap");
    register_map<gd::Pixel, gd::Pixel>("ColorMapping");

    // =========================================================================
    // COLOR SPACES (HSL & Lab)
    // =========================================================================
    class_<gd::HSL>("HSL")
        .constructor<float, float, float>()
        .property("h", &gd::HSL::h)
        .property("s", &gd::HSL::s)
        .property("l", &gd::HSL::l);

    class_<gd::Lab>("Lab")
        .constructor<float, float, float>()
        .property("L", &gd::Lab::L)
        .property("a", &gd::Lab::a)
        .property("b", &gd::Lab::b);

    // =========================================================================
    // PIXEL BINDING
    // =========================================================================
    class_<gd::Pixel>("Pixel")
        .constructor<>()
        .constructor<uint8_t, uint8_t, uint8_t, uint8_t>()
        .constructor<uint32_t>()
        
        // Propriétés
        .property("r", &gd::Pixel::r)
        .property("g", &gd::Pixel::g)
        .property("b", &gd::Pixel::b)
        .property("a", &gd::Pixel::a)
        .property("n", &gd::Pixel::n)

        // Méthodes de conversion et utilitaires
        .function("ToABGR", &gd::Pixel::ToABGR)
        .function("ToRGBA", &gd::Pixel::ToRGBA)
        .function("toHSL", &gd::Pixel::toHSL)
        .function("toOklab", &gd::Pixel::toOklab)
        .function("inv", &gd::Pixel::inv)
        .function("getDeltaEsq", &gd::Pixel::getDeltaEsq)

        // Gestion de l'export hexadécimal
        .function("toHex", optional_override([](const gd::Pixel& self, bool includeAlpha) { return self.toHex(includeAlpha); }))
        .function("toHexDef", optional_override([](const gd::Pixel& self) { return self.toHex(false); }))

        // Importation statique depuis l'Hex (Évite les problèmes liés à std::string_view dans embind)
        .class_function("fromHex", optional_override([](const std::string& hex) { return gd::Pixel(hex); }))
        .class_function("fromHSL", optional_override([](const gd::HSL& hsl, uint8_t alpha) { return gd::Pixel(hsl, alpha); }))
        .class_function("fromLab", optional_override([](const gd::Lab& lab, uint8_t alpha) {  return gd::Pixel(lab, alpha); }))

        // Surcharge des Opérateurs
        .function("equals", optional_override([](const gd::Pixel& self, const gd::Pixel& other) { return self == other; }))
        .function("add", optional_override([](const gd::Pixel& self, const gd::Pixel& other) { return self + other; }))
        .function("sub", optional_override([](const gd::Pixel& self, const gd::Pixel& other) { return self - other; }))
        .function("mul", optional_override([](const gd::Pixel& self, const gd::Pixel& other) { return self * other; }))
        .function("mulScalar", optional_override([](const gd::Pixel& self, float val) { return self * val; }))
        .function("divScalar", optional_override([](const gd::Pixel& self, float val) { return self / val; }))
        .function("toString", optional_override([](const gd::Pixel& p) {
            return "(" + std::to_string(p.r) + "," + std::to_string(p.g) + "," + std::to_string(p.b) + "," + std::to_string(p.a) + ")";
        }));

    // Fonctions globales pour Pixel
    function("PixelF", &gd::PixelF);
    function("PixelHSL", &gd::PixelHSL);
    function("PixelLab", &gd::PixelLab);
    function("PixelLerp", &gd::PixelLerp);

    // Constantes de couleur
    constant("GREY", gd::GREY); constant("DARK_GREY", gd::DARK_GREY); constant("VERY_DARK_GREY", gd::VERY_DARK_GREY);
    constant("RED", gd::RED); constant("DARK_RED", gd::DARK_RED); constant("VERY_DARK_RED", gd::VERY_DARK_RED);
    constant("YELLOW", gd::YELLOW); constant("DARK_YELLOW", gd::DARK_YELLOW); constant("VERY_DARK_YELLOW", gd::VERY_DARK_YELLOW);
    constant("GREEN", gd::GREEN); constant("DARK_GREEN", gd::DARK_GREEN); constant("VERY_DARK_GREEN", gd::VERY_DARK_GREEN);
    constant("CYAN", gd::CYAN); constant("DARK_CYAN", gd::DARK_CYAN); constant("VERY_DARK_CYAN", gd::VERY_DARK_CYAN);
    constant("BLUE", gd::BLUE); constant("DARK_BLUE", gd::DARK_BLUE); constant("VERY_DARK_BLUE", gd::VERY_DARK_BLUE);
    constant("MAGENTA", gd::MAGENTA); constant("DARK_MAGENTA", gd::DARK_MAGENTA); constant("VERY_DARK_MAGENTA", gd::VERY_DARK_MAGENTA);
    constant("PINK", gd::PINK); constant("DARK_PINK", gd::DARK_PINK); constant("VERY_DARK_PINK", gd::VERY_DARK_PINK);
    constant("WHITE", gd::WHITE); constant("BLACK", gd::BLACK); constant("BLANK", gd::BLANK); constant("TANGERINE", gd::TANGERINE);


    // =========================================================================
    // FILTER & PALETTE STRUCTURES
    // =========================================================================
    
    // std::optional n'est pas supporté nativement, on utilise emscripten::val (undefined <-> nullopt)
    class_<gd::ColorRamp>("ColorRamp")
        .constructor<>()
        .property("dark", 
            +[](const gd::ColorRamp& r) -> val { return r.dark ? val(*r.dark) : val::undefined(); },
            +[](gd::ColorRamp& r, val v) { if (v.isUndefined() || v.isNull()) r.dark = std::nullopt; else r.dark = v.as<gd::Pixel>(); })
        .property("mid", 
            +[](const gd::ColorRamp& r) -> val { return r.mid ? val(*r.mid) : val::undefined(); },
            +[](gd::ColorRamp& r, val v) { if (v.isUndefined() || v.isNull()) r.mid = std::nullopt; else r.mid = v.as<gd::Pixel>(); })
        .property("light", 
            +[](const gd::ColorRamp& r) -> val { return r.light ? val(*r.light) : val::undefined(); },
            +[](gd::ColorRamp& r, val v) { if (v.isUndefined() || v.isNull()) r.light = std::nullopt; else r.light = v.as<gd::Pixel>(); })
        .property("outline", 
            +[](const gd::ColorRamp& r) -> val { return r.outline ? val(*r.outline) : val::undefined(); },
            +[](gd::ColorRamp& r, val v) { if (v.isUndefined() || v.isNull()) r.outline = std::nullopt; else r.outline = v.as<gd::Pixel>(); });

    register_vector<gd::ColorRamp>("VectorColorRamp");

    class_<gd::PaletteLabel>("PaletteLabel")
        .constructor<>()
        .property("name", &gd::PaletteLabel::name)
        .property("ramps", &gd::PaletteLabel::ramps)
        .property("stabilizers", &gd::PaletteLabel::stabilizers);

    class_<gd::Filter>("Filter")
        .constructor<std::string, std::function<gd::Pixel(const gd::Pixel&)>>()
        .property("name", &gd::Filter::name);

    // Filtres statiques de base
    constant("FilterSepia", gd::Filters::Sepia);
    constant("FilterGrayscale", gd::Filters::Grayscale);
    constant("FilterNegative", gd::Filters::Negative);

    // Fonctions créatrices de Filtres
    function("CreateHueShift", &gd::Filters::CreateHueShift);
    function("CreateLuminosityShift", &gd::Filters::CreateLuminosityShift);
    
    // Création de Palette Remap (Surcharge prenant un tableau JS simplifié)
    function("CreatePaletteRemapFromArray", optional_override([](const val& rulesArray, float maxHUE) {
        gd::ColorMapping cpp_map;
        unsigned int length = rulesArray["length"].as<unsigned int>();
        for (unsigned int i = 0; i < length; ++i) {
            val rule = rulesArray[i]; 
            gd::Pixel from(rule[0][0].as<uint8_t>(), rule[0][1].as<uint8_t>(), rule[0][2].as<uint8_t>());
            gd::Pixel to(rule[1][0].as<uint8_t>(), rule[1][1].as<uint8_t>(), rule[1][2].as<uint8_t>());
            cpp_map[from] = to;
        }
        return gd::Filters::CreatePaletteRemap(cpp_map, maxHUE);
    }));

    // Création de Palette Remap (Prenant un objet Map C++ natif)
    function("CreatePaletteRemap", optional_override([](const gd::ColorMapping& mapping, float maxHUE) {
        return gd::Filters::CreatePaletteRemap(mapping, maxHUE);
    }));

    // Création de Label Remap
    function("CreateLabelRemap", optional_override([](const gd::PaletteLabel& source, const gd::PaletteLabel& target, float maxHUE) {
        return gd::Filters::CreateLabelRemap(source, target, maxHUE);
    }));


    // =========================================================================
    // IMAGE BINDING
    // =========================================================================
    class_<gd::Image>("Image")
        .constructor<>()
        .constructor<uint32_t, uint32_t, const gd::Pixel&>()
        
        // Accesseurs
        .function("getWidth", &gd::Image::GetWidth)
        .function("getHeight", &gd::Image::GetHeight)
        .function("isEmpty", &gd::Image::IsEmpty)
        
        // Manipulation des pixels
        .function("setPixel", &gd::Image::SetPixel)
        .function("getPixel", optional_override([](const gd::Image& self, uint32_t x, uint32_t y) { return self.GetPixel(x, y); }))
        .function("replaceColor", &gd::Image::ReplaceColor)
        .function("hasColor", &gd::Image::HasColor)
        .function("countColor", &gd::Image::CountColor)
        .function("getAllColorCounts", &gd::Image::GetAllColorCounts)
        
        // Gestion de la mémoire et Utilitaires
        .function("clear", optional_override([](gd::Image& self, const gd::Pixel& color) { self.Clear(color); }))
        .function("clearDef", optional_override([](gd::Image& self) { self.Clear(); }))
        .function("resize", optional_override([](gd::Image& self, uint32_t w, uint32_t h, const gd::Pixel& color) { self.Resize(w, h, color); }))
        .function("resizeDef", optional_override([](gd::Image& self, uint32_t w, uint32_t h) { self.Resize(w, h); }))
        
        // Application de Filtre avec paramètre cache
        .function("applyFilter", optional_override([](gd::Image& self, const gd::Filter& filter, bool useCache) { self.ApplyFilter(filter, useCache); }))
        .function("applyFilterDef", optional_override([](gd::Image& self, const gd::Filter& filter) { self.ApplyFilter(filter); }))

        // IMPORT/EXPORT (Web)
        .class_function("Load", &gd::Image::Load) // Attention: nécessite MEMFS
        .function("save", &gd::Image::Save)

        // Pont vers JavaScript (Typed Arrays)
        .function("getPixelView", optional_override([](gd::Image& self) {
            return val(typed_memory_view(self.GetWidth() * self.GetHeight() * 4, reinterpret_cast<uint8_t*>(self.GetData())));
        }))
        .function("setData", optional_override([](gd::Image& self, const val& uint8Array) {
            unsigned int len = uint8Array["length"].as<unsigned int>();
            val memoryView = val(typed_memory_view(len, reinterpret_cast<uint8_t*>(self.GetData())));
            memoryView.call<void>("set", uint8Array);
        }))
        .function("toString", optional_override([](const gd::Image& img) {
            return "gd::Image[" + std::to_string(img.GetWidth()) + "x" + std::to_string(img.GetHeight()) + "]";
        }));

    // =========================================================================
    // PALETTE I/O BINDING
    // =========================================================================
    class_<gd::PaletteIO>("PaletteIO")
        .class_function("ToFormat", optional_override([](const std::string& prefix, const gd::ColorMapping& mapping) {
            return gd::PaletteIO::ToFormat(prefix, mapping);
        }))
        .class_function("ParseMappingString", optional_override([](const std::string& line) {
            return gd::PaletteIO::ParseMappingString(line);
        }));
}