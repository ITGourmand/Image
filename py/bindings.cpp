#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/numpy.h>
#include <pybind11/operators.h>
#include <pybind11/functional.h>
#include "Pixel.h"
#include "Filter.h"
#include "Image.h"

namespace py = pybind11;

PYBIND11_MODULE(gd_core, m) {
    py::class_<gd::HSL>(m, "HSL")
        .def(py::init<float, float, float>())
        .def_readwrite("h", &gd::HSL::h)
        .def_readwrite("s", &gd::HSL::s)
        .def_readwrite("l", &gd::HSL::l);

    py::class_<gd::Pixel>(m, "Pixel")
        .def(py::init<>())
        .def(py::init<uint8_t, uint8_t, uint8_t, uint8_t>(), py::arg("r"), py::arg("g"), py::arg("b"), py::arg("a") = 255)
        .def(py::init<uint32_t>())
        .def(py::init<const gd::HSL&, uint8_t>(), py::arg("hsl"), py::arg("a") = 255)
        .def_readwrite("r", &gd::Pixel::r)
        .def_readwrite("g", &gd::Pixel::g)
        .def_readwrite("b", &gd::Pixel::b)
        .def_readwrite("a", &gd::Pixel::a)
        .def_readwrite("n", &gd::Pixel::n)
        .def("ToABGR", &gd::Pixel::ToABGR)
        .def("ToRGBA", &gd::Pixel::ToRGBA)
        .def("ToHSL", &gd::Pixel::ToHSL)
        .def("inv", &gd::Pixel::inv)
        .def(py::self == py::self)
        .def(py::self != py::self)
        .def(py::self + py::self)
        .def(py::self - py::self)
        .def(py::self * py::self)
        .def(py::self * float())
        .def(py::self / float())
        .def("__repr__", [](const gd::Pixel& p) {
            return "(" + std::to_string(p.r) + "," + std::to_string(p.g) + "," + std::to_string(p.b) + "," + std::to_string(p.a) + ")";
        })
        .def("__hash__", [](const gd::Pixel& p) { return std::hash<gd::Pixel>{}(p); });

    m.def("PixelF", &gd::PixelF, py::arg("r"), py::arg("g"), py::arg("b"), py::arg("a") = 1.0f);
    m.def("PixelHSL", &gd::PixelHSL, py::arg("h"), py::arg("s"), py::arg("l"), py::arg("a") = 1.0f);
    m.def("PixelLerp", &gd::PixelLerp);

    m.attr("GREY") = gd::GREY;
    m.attr("DARK_GREY") = gd::DARK_GREY;
    m.attr("VERY_DARK_GREY") = gd::VERY_DARK_GREY;
    m.attr("RED") = gd::RED;
    m.attr("DARK_RED") = gd::DARK_RED;
    m.attr("VERY_DARK_RED") = gd::VERY_DARK_RED;
    m.attr("YELLOW") = gd::YELLOW;
    m.attr("DARK_YELLOW") = gd::DARK_YELLOW;
    m.attr("VERY_DARK_YELLOW") = gd::VERY_DARK_YELLOW;
    m.attr("GREEN") = gd::GREEN;
    m.attr("DARK_GREEN") = gd::DARK_GREEN;
    m.attr("VERY_DARK_GREEN") = gd::VERY_DARK_GREEN;
    m.attr("CYAN") = gd::CYAN;
    m.attr("DARK_CYAN") = gd::DARK_CYAN;
    m.attr("VERY_DARK_CYAN") = gd::VERY_DARK_CYAN;
    m.attr("BLUE") = gd::BLUE;
    m.attr("DARK_BLUE") = gd::DARK_BLUE;
    m.attr("VERY_DARK_BLUE") = gd::VERY_DARK_BLUE;
    m.attr("MAGENTA") = gd::MAGENTA;
    m.attr("DARK_MAGENTA") = gd::DARK_MAGENTA;
    m.attr("VERY_DARK_MAGENTA") = gd::VERY_DARK_MAGENTA;
    m.attr("PINK") = gd::PINK;
    m.attr("DARK_PINK") = gd::DARK_PINK;
    m.attr("VERY_DARK_PINK") = gd::VERY_DARK_PINK;
    m.attr("WHITE") = gd::WHITE;
    m.attr("BLACK") = gd::BLACK;
    m.attr("BLANK") = gd::BLANK;
    m.attr("TANGERINE") = gd::TANGERINE;

    py::class_<gd::Filter>(m, "Filter")
        .def(py::init<std::string, std::function<gd::Pixel(const gd::Pixel&)>>())
        .def_readwrite("name", &gd::Filter::name);

    py::module_ f = m.def_submodule("Filters");
    f.attr("Sepia") = gd::Filters::Sepia;
    f.attr("Grayscale") = gd::Filters::Grayscale;
    f.attr("Negative") = gd::Filters::Negative;
    f.def("CreateHueShift", &gd::Filters::CreateHueShift);
    f.def("CreateLuminosityShift", &gd::Filters::CreateLuminosityShift);
    f.def("CreatePaletteRemap", &gd::Filters::CreatePaletteRemap);

    py::class_<gd::Image>(m, "Image")
        .def(py::init<>())
        .def(py::init<uint32_t, uint32_t, const gd::Pixel&>(), py::arg("width"), py::arg("height"), py::arg("defaultColor") = gd::BLANK)
        .def(py::init<uint32_t, uint32_t, const std::vector<gd::Pixel>&>())
        .def(py::init([](py::array_t<uint8_t> array) {
            auto buf = array.request();
            if (buf.ndim != 3 || buf.shape[2] != 4) throw std::runtime_error("RGBA numpy array required");
            uint32_t h = static_cast<uint32_t>(buf.shape[0]);
            uint32_t w = static_cast<uint32_t>(buf.shape[1]);
            
            gd::Image img(w, h);
            std::memcpy(img.GetData(), buf.ptr, buf.size * sizeof(uint8_t));
            return img;
        }))
        .def("GetWidth", &gd::Image::GetWidth)
        .def("GetHeight", &gd::Image::GetHeight)
        .def("IsEmpty", &gd::Image::IsEmpty)
        .def("SetPixel", &gd::Image::SetPixel)
        .def("GetPixel", py::overload_cast<uint32_t, uint32_t>(&gd::Image::GetPixel))
        .def("ReplaceColor", &gd::Image::ReplaceColor)
        .def("HasColor", &gd::Image::HasColor)
        .def("CountColor", &gd::Image::CountColor)
        .def("GetAllColorCounts", &gd::Image::GetAllColorCounts)
        .def("Clear", &gd::Image::Clear, py::arg("color") = gd::BLANK)
        .def("Resize", &gd::Image::Resize, py::arg("width"), py::arg("height"), py::arg("fillColor") = gd::BLANK)
        .def_static("Load", &gd::Image::Load)
        .def("Save", &gd::Image::Save)
        .def("ApplyFilter", &gd::Image::ApplyFilter)
        .def("to_numpy", [](const gd::Image& img) {
            auto result = py::array_t<uint8_t>({ img.GetHeight(), img.GetWidth(), 4u });
            std::memcpy(result.request().ptr, img.GetData(), img.GetWidth() * img.GetHeight() * 4);
            return result;
        })
        .def("__getitem__", [](const gd::Image& img, std::pair<uint32_t, uint32_t> idx) {
            return img.GetPixel(idx.first, idx.second);
        })
        .def("__setitem__", [](gd::Image& img, std::pair<uint32_t, uint32_t> idx, const gd::Pixel& p) {
            img.SetPixel(idx.first, idx.second, p);
        })
        .def("__repr__", [](const gd::Image& img) {
            return "gd::Image[" + std::to_string(img.GetWidth()) + "x" + std::to_string(img.GetHeight()) + "]";
        });
}