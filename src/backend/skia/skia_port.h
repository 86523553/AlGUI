// Private Skia platform services. A port provides fonts, pixel geometry,
// raster presentation and an optional GPU factory. No window-system types here.
#pragma once

#include "core/types.h"
#include "include/core/SkFont.h"
#include "include/core/SkFontMgr.h"
#include "include/core/SkPixmap.h"
#include "include/core/SkSurface.h"
#include "include/core/SkSurfaceProps.h"

#include <memory>
#include <string>
#include <vector>

class GrDirectContext;

namespace alg::skia_port {

// Keep the system manager alive until all cached paragraphs and faces are gone.
class SystemFonts final {
public:
    SystemFonts() = default;
    ~SystemFonts() { reset(); }
    SystemFonts(const SystemFonts&) = delete;
    SystemFonts& operator=(const SystemFonts&) = delete;

    bool init(std::string& error);
    void reset();
    const sk_sp<SkFontMgr>& manager() const { return manager_; }

private:
    sk_sp<SkFontMgr> manager_;
};

SkSurfaceProps surface_props();
SkFont::Edging font_edging();

// The rect is in physical pixels, already clipped to the BGRA pixmap.
// Scratch storage belongs to the window and can be reused between presents.
void present_bgra(void* native, const SkPixmap& pixels, const RectF& rect,
                  std::vector<uint8_t>& scratch);

class GpuTarget {
public:
    virtual ~GpuTarget() = default;
    virtual sk_sp<SkSurface> surface() const = 0;
    virtual bool activate() = 0;
    virtual GrDirectContext* flush() = 0;
    virtual void present() = 0;
};

class GpuDevice {
public:
    virtual ~GpuDevice() = default;
    virtual const char* name() const = 0;
    // A null window requests an offscreen target. Decline by returning null
    // to use raster for this surface without disabling other GPU windows.
    virtual std::unique_ptr<GpuTarget> create_target(void* native, int width, int height,
                                                     const SkSurfaceProps& props) = 0;
};

std::unique_ptr<GpuDevice> make_gpu_device();

} // namespace alg::skia_port
