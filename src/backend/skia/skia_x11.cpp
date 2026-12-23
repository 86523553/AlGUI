#include "skia_port.h"

#ifndef ALGUI_HOSTED
#include "backend/x11/x11_present.h"
#endif
#include "include/core/SkGraphics.h"
#include "include/ports/SkFontMgr_fontconfig.h"
#include "include/ports/SkFontScanner_FreeType.h"

#include <atomic>

namespace alg::skia_port {
namespace {

// Skia's glyph cache spans engines and retains Fontconfig match results.
std::atomic<unsigned> fontconfig_users{0};

} // namespace

bool SystemFonts::init(std::string& error) {
    if (manager_) return true;
    manager_ = SkFontMgr_New_FontConfig(nullptr, SkFontScanner_Make_FreeType());
    if (!manager_) {
        error = "Skia 系统字体管理器初始化失败";
        return false;
    }
    ++fontconfig_users;
    return true;
}

void SystemFonts::reset() {
    if (!manager_) return;
    manager_.reset();
    if (--fontconfig_users == 0) SkGraphics::PurgeFontCache();
}

SkSurfaceProps surface_props() {
    return SkSurfaceProps(0, kUnknown_SkPixelGeometry);
}

SkFont::Edging font_edging() { return SkFont::Edging::kAntiAlias; }

#ifndef ALGUI_HOSTED
void present_bgra(void* native, const SkPixmap& pixmap, const RectF& area,
                  std::vector<uint8_t>&) {
    present_x11_bgra(native, pixmap.addr(), pixmap.width(), pixmap.height(), pixmap.rowBytes(), area);
}
#endif

} // namespace alg::skia_port
