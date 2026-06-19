#include <algorithm>
#include <cstdint>
#include <optional>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include <emscripten/bind.h>
#include <emscripten/val.h>

#include "../Filter.hpp"
#include "../FilterRemap.hpp"
#include "../Image.hpp"
#include "../PaletteIO.hpp"
#include "../Pixel.hpp"
#include "../Transformer.hpp"

using namespace emscripten;

namespace {

uint8_t byteFromVal(const val& value, uint8_t fallback = 0) {
    if (value.isUndefined() || value.isNull()) return fallback;
    return static_cast<uint8_t>(std::clamp(value.as<int>(), 0, 255));
}

bool isJsArray(const val& value) {
    return val::global("Array").call<bool>("isArray", value);
}

gd::Pixel pixelFromJs(const val& value) {
    if (value.isUndefined() || value.isNull()) return gd::BLANK;

    const std::string type = value.typeOf().as<std::string>();
    if (type == "string") return gd::Pixel(value.as<std::string>());
    if (type == "number") return gd::Pixel(value.as<uint32_t>());

    if (isJsArray(value)) {
        const uint32_t length = value["length"].as<uint32_t>();
        if (length >= 3) {
            return gd::Pixel(
                byteFromVal(value[0]),
                byteFromVal(value[1]),
                byteFromVal(value[2]),
                length >= 4 ? byteFromVal(value[3], 255) : 255
            );
        }
    }

    if (!value["r"].isUndefined()) {
        return gd::Pixel(
            byteFromVal(value["r"]),
            byteFromVal(value["g"]),
            byteFromVal(value["b"]),
            byteFromVal(value["a"], 255)
        );
    }

    return value.as<gd::Pixel>();
}

val pixelToJs(const gd::Pixel& pixel) {
    val out = val::object();
    out.set("r", pixel.r);
    out.set("g", pixel.g);
    out.set("b", pixel.b);
    out.set("a", pixel.a);
    out.set("n", pixel.n);
    out.set("hex", pixel.toHex(false));
    out.set("hexA", pixel.toHex(true));
    return out;
}

gd::ColorMapping mappingFromJsArray(const val& rulesArray) {
    gd::ColorMapping mapping;
    if (rulesArray.isUndefined() || rulesArray.isNull()) return mapping;

    const uint32_t length = rulesArray["length"].as<uint32_t>();
    mapping.reserve(length);

    for (uint32_t i = 0; i < length; ++i) {
        const val rule = rulesArray[i];
        if (rule.isUndefined() || rule.isNull()) continue;

        if (isJsArray(rule) && rule["length"].as<uint32_t>() >= 2) {
            mapping[pixelFromJs(rule[0])] = pixelFromJs(rule[1]);
            continue;
        }

        if (!rule["from"].isUndefined() && !rule["to"].isUndefined()) {
            mapping[pixelFromJs(rule["from"])] = pixelFromJs(rule["to"]);
        }
    }

    return mapping;
}

gd::PaletteLabel labelFromJs(const val& value) {
    gd::PaletteLabel label;
    if (value.isUndefined() || value.isNull()) return label;

    if (!value["name"].isUndefined() && !value["name"].isNull()) {
        label.name = value["name"].as<std::string>();
    }

    const val ramps = value["ramps"];
    if (!ramps.isUndefined() && !ramps.isNull()) {
        const uint32_t length = ramps["length"].as<uint32_t>();
        label.ramps.reserve(length);
        for (uint32_t i = 0; i < length; ++i) {
            const val item = ramps[i];
            gd::ColorRamp ramp;
            if (!item["dark"].isUndefined() && !item["dark"].isNull()) ramp.dark = pixelFromJs(item["dark"]);
            if (!item["mid"].isUndefined() && !item["mid"].isNull()) ramp.mid = pixelFromJs(item["mid"]);
            if (!item["light"].isUndefined() && !item["light"].isNull()) ramp.light = pixelFromJs(item["light"]);
            if (!item["outline"].isUndefined() && !item["outline"].isNull()) ramp.outline = pixelFromJs(item["outline"]);
            label.ramps.push_back(ramp);
        }
    }

    const val stabilizers = value["stabilizers"];
    if (!stabilizers.isUndefined() && !stabilizers.isNull()) {
        const uint32_t length = stabilizers["length"].as<uint32_t>();
        label.stabilizers.reserve(length);
        for (uint32_t i = 0; i < length; ++i) {
            label.stabilizers.push_back(pixelFromJs(stabilizers[i]));
        }
    }

    return label;
}

val mappingToJsArray(const gd::ColorMapping& mapping) {
    val out = val::array();
    uint32_t index = 0;
    for (const auto& pair : mapping) {
        val item = val::object();
        item.set("from", pixelToJs(pair.first));
        item.set("to", pixelToJs(pair.second));
        out.set(index++, item);
    }
    return out;
}

std::string pixelToString(const gd::Pixel& pixel) {
    std::ostringstream os;
    os << pixel;
    return os.str();
}

std::string imageToString(const gd::Image& image) {
    std::ostringstream os;
    os << image;
    return os.str();
}

val imagePixelView(gd::Image& image) {
    const size_t byteCount = static_cast<size_t>(image.GetWidth()) * image.GetHeight() * sizeof(gd::Pixel);
    return val(typed_memory_view(byteCount, reinterpret_cast<uint8_t*>(image.GetData())));
}

void imageSetData(gd::Image& image, const val& bytes) {
    if (image.IsEmpty() || bytes.isUndefined() || bytes.isNull()) return;

    const size_t expected = static_cast<size_t>(image.GetWidth()) * image.GetHeight() * sizeof(gd::Pixel);
    const size_t length = bytes["length"].as<size_t>();
    const size_t copyLength = std::min(expected, length);
    if (copyLength == 0) return;

    val dst = val(typed_memory_view(copyLength, reinterpret_cast<uint8_t*>(image.GetData())));
    val src = bytes.call<val>("subarray", 0, copyLength);
    dst.call<void>("set", src);
}

gd::Image imageFromRgbaBytes(uint32_t width, uint32_t height, const val& bytes) {
    gd::Image image(width, height, gd::BLANK);
    imageSetData(image, bytes);
    return image;
}

} // namespace

EMSCRIPTEN_BINDINGS(gd_core) {
    register_vector<gd::Pixel>("VectorPixel");
    register_vector<gd::ColorRamp>("VectorColorRamp");
    register_map<gd::Pixel, uint32_t>("PixelCountMap");
    register_map<gd::Pixel, gd::Pixel>("ColorMapping");

    constant("nDefaultPixel", gd::nDefaultPixel);
    constant("INV_255", gd::INV_255);

    class_<gd::HSL>("HSL")
        .constructor<>()
        .constructor<float, float, float>()
        .property("h", &gd::HSL::h)
        .property("s", &gd::HSL::s)
        .property("l", &gd::HSL::l);

    class_<gd::Lab>("Lab")
        .constructor<>()
        .constructor<float, float, float>()
        .property("L", &gd::Lab::L)
        .property("a", &gd::Lab::a)
        .property("b", &gd::Lab::b);

    class_<gd::Pixel>("Pixel")
        .constructor<>()
        .constructor<uint8_t, uint8_t, uint8_t, uint8_t>()
        .constructor<uint32_t>()
        .property("r", &gd::Pixel::r)
        .property("g", &gd::Pixel::g)
        .property("b", &gd::Pixel::b)
        .property("a", &gd::Pixel::a)
        .property("n", &gd::Pixel::n)
        .function("ToABGR", &gd::Pixel::ToABGR)
        .function("ToRGBA", &gd::Pixel::ToRGBA)
        .function("toHSL", &gd::Pixel::toHSL)
        .function("toOklab", &gd::Pixel::toOklab)
        .function("inv", &gd::Pixel::inv)
        .function("getDeltaEsq", &gd::Pixel::getDeltaEsq)
        .function("toHex", optional_override([](const gd::Pixel& self, bool includeAlpha) {
            return self.toHex(includeAlpha);
        }))
        .function("toHexDef", optional_override([](const gd::Pixel& self) {
            return self.toHex(false);
        }))
        .function("equals", optional_override([](const gd::Pixel& self, const gd::Pixel& other) {
            return self == other;
        }))
        .function("notEquals", optional_override([](const gd::Pixel& self, const gd::Pixel& other) {
            return self != other;
        }))
        .function("greaterThan", optional_override([](const gd::Pixel& self, const gd::Pixel& other) {
            return self > other;
        }))
        .function("lessThan", optional_override([](const gd::Pixel& self, const gd::Pixel& other) {
            return self < other;
        }))
        .function("add", optional_override([](const gd::Pixel& self, const gd::Pixel& other) {
            return self + other;
        }))
        .function("sub", optional_override([](const gd::Pixel& self, const gd::Pixel& other) {
            return self - other;
        }))
        .function("mul", optional_override([](const gd::Pixel& self, const gd::Pixel& other) {
            return self * other;
        }))
        .function("mulScalar", optional_override([](const gd::Pixel& self, float value) {
            return self * value;
        }))
        .function("divScalar", optional_override([](const gd::Pixel& self, float value) {
            return self / value;
        }))
        .function("toObject", &pixelToJs)
        .function("toString", &pixelToString)
        .class_function("fromHex", optional_override([](const std::string& hex) {
            return gd::Pixel(hex);
        }))
        .class_function("fromHSL", optional_override([](const gd::HSL& hsl, uint8_t alpha) {
            return gd::Pixel(hsl, alpha);
        }))
        .class_function("fromLab", optional_override([](const gd::Lab& lab, uint8_t alpha) {
            return gd::Pixel(lab, alpha);
        }))
        .class_function("fromJS", &pixelFromJs);

    function("PixelF", &gd::PixelF);
    function("PixelFDef", optional_override([](float r, float g, float b) {
        return gd::PixelF(r, g, b);
    }));
    function("PixelHSL", &gd::PixelHSL);
    function("PixelHSLDef", optional_override([](float h, float s, float l) {
        return gd::PixelHSL(h, s, l);
    }));
    function("PixelLab", &gd::PixelLab);
    function("PixelLabDef", optional_override([](float L, float a, float b) {
        return gd::PixelLab(L, a, b);
    }));
    function("PixelLerp", &gd::PixelLerp);

    constant("GREY", gd::GREY);
    constant("DARK_GREY", gd::DARK_GREY);
    constant("VERY_DARK_GREY", gd::VERY_DARK_GREY);
    constant("RED", gd::RED);
    constant("DARK_RED", gd::DARK_RED);
    constant("VERY_DARK_RED", gd::VERY_DARK_RED);
    constant("YELLOW", gd::YELLOW);
    constant("DARK_YELLOW", gd::DARK_YELLOW);
    constant("VERY_DARK_YELLOW", gd::VERY_DARK_YELLOW);
    constant("GREEN", gd::GREEN);
    constant("DARK_GREEN", gd::DARK_GREEN);
    constant("VERY_DARK_GREEN", gd::VERY_DARK_GREEN);
    constant("CYAN", gd::CYAN);
    constant("DARK_CYAN", gd::DARK_CYAN);
    constant("VERY_DARK_CYAN", gd::VERY_DARK_CYAN);
    constant("BLUE", gd::BLUE);
    constant("DARK_BLUE", gd::DARK_BLUE);
    constant("VERY_DARK_BLUE", gd::VERY_DARK_BLUE);
    constant("MAGENTA", gd::MAGENTA);
    constant("DARK_MAGENTA", gd::DARK_MAGENTA);
    constant("VERY_DARK_MAGENTA", gd::VERY_DARK_MAGENTA);
    constant("PINK", gd::PINK);
    constant("DARK_PINK", gd::DARK_PINK);
    constant("VERY_DARK_PINK", gd::VERY_DARK_PINK);
    constant("WHITE", gd::WHITE);
    constant("BLACK", gd::BLACK);
    constant("BLANK", gd::BLANK);
    constant("TANGERINE", gd::TANGERINE);

    class_<gd::ColorRamp>("ColorRamp")
        .constructor<>()
        .property("dark",
            optional_override([](const gd::ColorRamp& ramp) -> val {
                return ramp.dark ? val(*ramp.dark) : val::undefined();
            }),
            optional_override([](gd::ColorRamp& ramp, const val& value) {
                ramp.dark = (value.isUndefined() || value.isNull()) ? std::optional<gd::Pixel>{} : std::optional<gd::Pixel>{pixelFromJs(value)};
            }))
        .property("mid",
            optional_override([](const gd::ColorRamp& ramp) -> val {
                return ramp.mid ? val(*ramp.mid) : val::undefined();
            }),
            optional_override([](gd::ColorRamp& ramp, const val& value) {
                ramp.mid = (value.isUndefined() || value.isNull()) ? std::optional<gd::Pixel>{} : std::optional<gd::Pixel>{pixelFromJs(value)};
            }))
        .property("light",
            optional_override([](const gd::ColorRamp& ramp) -> val {
                return ramp.light ? val(*ramp.light) : val::undefined();
            }),
            optional_override([](gd::ColorRamp& ramp, const val& value) {
                ramp.light = (value.isUndefined() || value.isNull()) ? std::optional<gd::Pixel>{} : std::optional<gd::Pixel>{pixelFromJs(value)};
            }))
        .property("outline",
            optional_override([](const gd::ColorRamp& ramp) -> val {
                return ramp.outline ? val(*ramp.outline) : val::undefined();
            }),
            optional_override([](gd::ColorRamp& ramp, const val& value) {
                ramp.outline = (value.isUndefined() || value.isNull()) ? std::optional<gd::Pixel>{} : std::optional<gd::Pixel>{pixelFromJs(value)};
            }));

    class_<gd::PaletteLabel>("PaletteLabel")
        .constructor<>()
        .property("name", &gd::PaletteLabel::name)
        .property("ramps", &gd::PaletteLabel::ramps)
        .property("stabilizers", &gd::PaletteLabel::stabilizers)
        .class_function("fromJS", &labelFromJs);

    class_<gd::Filter>("Filter")
        .property("name", &gd::Filter::name);

    constant("FilterSepia", gd::Filters::Sepia);
    constant("FilterGrayscale", gd::Filters::Grayscale);
    constant("FilterNegative", gd::Filters::Negative);

    function("GetFilterSepia", optional_override([]() { return gd::Filters::Sepia; }));
    function("GetFilterGrayscale", optional_override([]() { return gd::Filters::Grayscale; }));
    function("GetFilterNegative", optional_override([]() { return gd::Filters::Negative; }));
    function("HueShift", &gd::Filters::HueShift);
    function("LuminosityShift", &gd::Filters::LuminosityShift);
    function("MergeColor", &gd::Filters::MergeColor);
    function("MergeColorDef", optional_override([](const gd::Pixel& color) {
        return gd::Filters::MergeColor(color);
    }));
    function("PaletteRemap", &gd::Filters::PaletteRemap);
    function("LabelRemap", &gd::Filters::LabelRemap);
    function("LabelRemapDef", optional_override([](const gd::PaletteLabel& source, const gd::PaletteLabel& target) {
        return gd::Filters::LabelRemap(source, target);
    }));
    function("CreateHueShift", &gd::Filters::HueShift);
    function("CreateLuminosityShift", &gd::Filters::LuminosityShift);
    function("CreateMergeColor", &gd::Filters::MergeColor);
    function("CreatePaletteRemap", &gd::Filters::PaletteRemap);
    function("CreatePaletteRemapFromArray", optional_override([](const val& rulesArray, float maxHUE) {
        return gd::Filters::PaletteRemap(mappingFromJsArray(rulesArray), maxHUE);
    }));
    function("CreatePaletteRemapFromArrayDef", optional_override([](const val& rulesArray) {
        return gd::Filters::PaletteRemap(mappingFromJsArray(rulesArray));
    }));
    function("CreateLabelRemap", &gd::Filters::LabelRemap);
    function("CreateLabelRemapFromObjects", optional_override([](const val& source, const val& target, float maxHUE) {
        return gd::Filters::LabelRemap(labelFromJs(source), labelFromJs(target), maxHUE);
    }));
    function("CreateLabelRemapFromObjectsDef", optional_override([](const val& source, const val& target) {
        return gd::Filters::LabelRemap(labelFromJs(source), labelFromJs(target));
    }));

    class_<gd::Transformer>("Transformer")
        .property("name", &gd::Transformer::name);

    constant("AppendRight", static_cast<uint8_t>(gd::Transformers::AppendRight));
    constant("AppendLeft", static_cast<uint8_t>(gd::Transformers::AppendLeft));
    constant("AppendUp", static_cast<uint8_t>(gd::Transformers::AppendUp));
    constant("AppendDown", static_cast<uint8_t>(gd::Transformers::AppendDown));
    constant("TransformerFlipHorizontal", gd::Transformers::FlipHorizontal);
    constant("TransformerFlipVertical", gd::Transformers::FlipVertical);
    constant("TransformerRotate90", gd::Transformers::Rotate90);

    function("GetTransformerFlipHorizontal", optional_override([]() { return gd::Transformers::FlipHorizontal; }));
    function("GetTransformerFlipVertical", optional_override([]() { return gd::Transformers::FlipVertical; }));
    function("GetTransformerRotate90", optional_override([]() { return gd::Transformers::Rotate90; }));
    function("CreateCrop", &gd::Transformers::Crop);
    function("CreateAppend", &gd::Transformers::Append);
    function("CreateAppendDef", optional_override([](const gd::Image& otherImage) {
        return gd::Transformers::Append(otherImage);
    }));
    function("CreateMergeTransformer", &gd::Transformers::Merge);
    function("CreateMergeTransformerDef", optional_override([](const gd::Image& otherImage) {
        return gd::Transformers::Merge(otherImage);
    }));

    class_<gd::Image>("Image")
        .constructor<>()
        .constructor<uint32_t, uint32_t>()
        .constructor<uint32_t, uint32_t, const gd::Pixel&>()
        .function("getWidth", &gd::Image::GetWidth)
        .function("getHeight", &gd::Image::GetHeight)
        .function("isEmpty", &gd::Image::IsEmpty)
        .function("setPixel", &gd::Image::SetPixel)
        .function("getPixel", optional_override([](const gd::Image& self, uint32_t x, uint32_t y) {
            return self.GetPixel(x, y);
        }))
        .function("replaceColor", &gd::Image::ReplaceColor)
        .function("hasColor", &gd::Image::HasColor)
        .function("countColor", &gd::Image::CountColor)
        .function("getAllColorCounts", &gd::Image::GetAllColorCounts)
        .function("getData", &imagePixelView)
        .function("getPixelView", &imagePixelView)
        .function("setData", &imageSetData)
        .function("clear", optional_override([](gd::Image& self, const gd::Pixel& color) {
            self.Clear(color);
        }))
        .function("clearDef", optional_override([](gd::Image& self) {
            self.Clear();
        }))
        .function("resize", optional_override([](gd::Image& self, uint32_t width, uint32_t height, const gd::Pixel& fillColor) {
            self.Resize(width, height, fillColor);
        }))
        .function("resizeDef", optional_override([](gd::Image& self, uint32_t width, uint32_t height) {
            self.Resize(width, height);
        }))
        .function("applyFilter", optional_override([](gd::Image& self, const gd::Filter& filter, bool useCache) {
            self.ApplyFilter(filter, useCache);
        }))
        .function("applyFilterDef", optional_override([](gd::Image& self, const gd::Filter& filter) {
            self.ApplyFilter(filter);
        }))
        .function("getFiltered", optional_override([](const gd::Image& self, const gd::Filter& filter, bool useCache) {
            return self.GetFiltered(filter, useCache);
        }))
        .function("getFilteredDef", optional_override([](const gd::Image& self, const gd::Filter& filter) {
            return self.GetFiltered(filter);
        }))
        .function("applyTransformer", &gd::Image::ApplyTransformer)
        .function("getTransformed", &gd::Image::GetTransformed)
        .function("save", &gd::Image::Save)
        .function("toString", &imageToString)
        .class_function("Load", &gd::Image::Load)
        .class_function("fromRGBA", &imageFromRgbaBytes);

    class_<gd::PaletteIO>("PaletteIO")
        .class_function("ToFormat", optional_override([](const std::string& prefix, const gd::ColorMapping& mapping) {
            return gd::PaletteIO::ToFormat(prefix, mapping);
        }))
        .class_function("ToFormatFromArray", optional_override([](const std::string& prefix, const val& rulesArray) {
            return gd::PaletteIO::ToFormat(prefix, mappingFromJsArray(rulesArray));
        }))
        .class_function("ParseMappingString", optional_override([](const std::string& line) {
            return gd::PaletteIO::ParseMappingString(line);
        }))
        .class_function("ParseMappingStringToArray", optional_override([](const std::string& line) {
            return mappingToJsArray(gd::PaletteIO::ParseMappingString(line));
        }));
}
