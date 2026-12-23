#include "core/engine.h"

#include <plutosvg.h>

#include <cmath>
#include <filesystem>
#include <fstream>

namespace alg {
namespace {
constexpr size_t max_svg_bytes = 16 * 1024 * 1024;
constexpr int max_edge = 16384;
constexpr int max_pixels = 16 * 1024 * 1024;
}

ImageResource* Engine::load_svg_file(const std::string& path, int width, int height) {
    const bool natural = !width && !height;
    if (natural) {
        if (auto it = image_cache_.find(path); it != image_cache_.end()) return it->second;
    }
    std::ifstream input(std::filesystem::path(std::u8string(path.begin(), path.end())),
                        std::ios::binary | std::ios::ate);
    const auto length = static_cast<std::streamoff>(input.tellg());
    if (length <= 0 || static_cast<uint64_t>(length) > max_svg_bytes) {
        set_error("Invalid SVG file or file size: " + path);
        return nullptr;
    }
    std::vector<char> data(static_cast<size_t>(length));
    if (!input.seekg(0).read(data.data(), length)) {
        set_error("Failed to read SVG file: " + path);
        return nullptr;
    }
    return load_svg(data.data(), data.size(), width, height, natural ? path : std::string{});
}

ImageResource* Engine::load_svg(const void* data, size_t size, int width, int height,
                                const std::string& cache_path) {
    if (!data || !size || size > max_svg_bytes || width < 0 || height < 0) {
        set_error("Invalid SVG buffer or requested size");
        return nullptr;
    }
    std::unique_ptr<plutosvg_document_t, decltype(&plutosvg_document_destroy)> document(
        plutosvg_document_load_from_data(static_cast<const char*>(data), static_cast<int>(size),
                                         -1, -1, nullptr, nullptr), plutosvg_document_destroy);
    if (!document) {
        set_error("Invalid SVG document");
        return nullptr;
    }
    const double w = plutosvg_document_get_width(document.get());
    const double h = plutosvg_document_get_height(document.get());
    const double output_w = width ? width : std::ceil(height ? height * w / h : w);
    const double output_h = height ? height : std::ceil(width ? width * h / w : h);
    if (!(w > 0 && h > 0 && std::isfinite(w) && std::isfinite(h) &&
          output_w > 0 && output_h > 0 && output_w <= max_edge && output_h <= max_edge &&
          output_w * output_h <= max_pixels)) {
        set_error("Invalid or oversized SVG dimensions");
        return nullptr;
    }
    width = static_cast<int>(output_w);
    height = static_cast<int>(output_h);
    std::unique_ptr<plutovg_surface_t, decltype(&plutovg_surface_destroy)> surface(
        plutosvg_document_render_to_surface(document.get(), nullptr, width, height,
                                            nullptr, nullptr, nullptr), plutovg_surface_destroy);
    if (!surface) {
        set_error("SVG rasterization failed");
        return nullptr;
    }
    // PlutoVG's premultiplied ARGB32 is BGRA in memory on our little-endian targets.
    return create_image_bgra(width, height, plutovg_surface_get_data(surface.get()),
                             plutovg_surface_get_stride(surface.get()), cache_path);
}
} // namespace alg
