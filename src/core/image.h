// ============================================================================
//  图像资源：引擎持有的图像对象
//
//  分工：
//    * 解码与"画一块图"由后端负责（Windows 走 WIC 全家桶，Linux 走 cairo 的 PNG）
//    * **九宫格拉伸不在这里也不在后端** —— 它是"拼 9 次 draw_image_rect"，
//      属于核外组合逻辑（见 ABI 层的 alg_canvas_draw_image_nine）
//    * 同路径的图片只解码一次（按钮图标往往被多个控件共用）
// ============================================================================
#pragma once

#include "core/handles.h"
#include "core/types.h"

#include <string>

namespace alg {

class Image;            // backend/backend.h
class RenderBackend;
class Engine;

class ImageResource final {
public:
    ImageResource(Engine& owner, RenderBackend& backend, Image* image, SizeF size,
                  std::string path_utf8);
    ~ImageResource();

    ImageResource(const ImageResource&) = delete;
    ImageResource& operator=(const ImageResource&) = delete;

    Handle         handle() const noexcept { return handle_; }
    const Image*   backend_image() const noexcept { return image_; }
    SizeF          size() const noexcept { return size_; }
    const std::string& path() const noexcept { return path_; }
    Engine&        owner_engine() const noexcept { return *owner_; }

private:
    Engine*        owner_ = nullptr;
    RenderBackend* backend_ = nullptr;
    Image*         image_ = nullptr;
    SizeF          size_{};
    std::string    path_{};
    Handle         handle_ = kInvalidHandle;
};

} // namespace alg
