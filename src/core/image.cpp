#include "core/image.h"

#include "backend/backend.h"

namespace alg {

ImageResource::ImageResource(Engine& owner, RenderBackend& backend, Image* image, SizeF size,
                             std::string path_utf8)
    : owner_(&owner), backend_(&backend), image_(image), size_(size), path_(std::move(path_utf8)) {
    handle_ = image_handles().alloc(HandleTag::Image, this);
}

ImageResource::~ImageResource() {
    if (image_ != nullptr && backend_ != nullptr) backend_->destroy_image(image_);
    image_ = nullptr;
    image_handles().free(handle_);      // 世代自增：旧句柄永久失效
    handle_ = kInvalidHandle;
}

} // namespace alg
