#include "access.h"
#include "result.h"
#include "core/engine.h"
#include "core/image.h"

using namespace algui::abi;

namespace {
alg::Result<alg_image> decode_memory(alg_engine engine, const void* data, size_t size) {
    auto* e = as_engine(engine);
    if (!e) return alg::fail(handle_failure(), "alg_image_load_memory");
    if (!data || !size) return alg::fail(alg::ErrorCode::invalid_argument, "alg_image_load_memory");
    auto* image = e->load_image_memory(data, size);
    if (!image) return alg::fail(alg::ErrorCode::decode, "alg_image_load_memory");
    return image_handle(image);
}
} // namespace

extern "C" {


//  图像资源与绘制


alg_image ALG_CALL alg_image_load(alg_engine engine, const char* path_utf8) {
    try {
        alg::Engine* e = as_engine(engine);
        if (e == nullptr || path_utf8 == nullptr) {
            set_global_error("alg_image_load: engine 或路径无效");
            return 0;
        }
        return image_handle(e->load_image_file(path_utf8));
    } catch (...) {
        set_global_error("alg_image_load 异常");
        return 0;
    }
}

alg_image ALG_CALL alg_image_load_memory(alg_engine engine, const void* data, size_t size) {
    return alg::to_abi(decode_memory(engine, data, size));
}

alg_image ALG_CALL alg_image_load_svg(alg_engine engine, const char* path, int32_t width, int32_t height) {
    try {
        auto* e = as_engine(engine);
        return e && path ? image_handle(e->load_svg_file(path, width, height)) : 0;
    } catch (...) {
        set_global_error("alg_image_load_svg failed");
        return 0;
    }
}

alg_image ALG_CALL alg_image_load_svg_memory(alg_engine engine, const void* data, size_t size,
                                            int32_t width, int32_t height) {
    try {
        auto* e = as_engine(engine);
        return e ? image_handle(e->load_svg(data, size, width, height)) : 0;
    } catch (...) {
        set_global_error("alg_image_load_svg_memory failed");
        return 0;
    }
}

alg_image ALG_CALL alg_image_create_bgra(alg_engine engine, int32_t width, int32_t height,
                                         const void* bgra_pixels, int32_t stride) {
    try {
        alg::Engine* e = as_engine(engine);
        if (e == nullptr) {
            set_global_error("alg_image_create_bgra: engine 无效");
            return 0;
        }
        return image_handle(e->create_image_bgra(width, height, bgra_pixels, stride));
    } catch (...) {
        set_global_error("alg_image_create_bgra 异常");
        return 0;
    }
}

void ALG_CALL alg_image_destroy(alg_image image) {
    alg::ImageResource* res = as_image(image);
    if (res == nullptr) return;
    res->owner_engine().destroy_image(res);
}

alg_size ALG_CALL alg_image_size(alg_image image) {
    const alg::ImageResource* res = as_image(image);
    if (res == nullptr) return alg_size{0.0f, 0.0f};
    const alg::SizeF size = res->size();
    return alg_size{size.w, size.h};
}

} // extern "C"
