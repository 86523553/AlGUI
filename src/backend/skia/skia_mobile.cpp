#include "skia_port.h"

#if defined(SK_BUILD_FOR_ANDROID)
#include "include/ports/SkFontMgr_android.h"
#include "include/ports/SkFontScanner_FreeType.h"
#elif defined(SK_BUILD_FOR_IOS)
#include "include/ports/SkFontMgr_mac_ct.h"
#else
#error "This Skia font port requires Android or iOS"
#endif

namespace alg::skia_port {

bool SystemFonts::init(std::string& error) {
    if (manager_) return true;
#if defined(SK_BUILD_FOR_ANDROID)
    // Skia reads the system fonts.xml even on devices below API 29.
    manager_ = SkFontMgr_New_Android(nullptr, SkFontScanner_Make_FreeType());
#elif defined(SK_BUILD_FOR_IOS)
    manager_ = SkFontMgr_New_CoreText(nullptr);
#endif
    if (!manager_ || manager_->countFamilies() == 0) {
        manager_.reset();
        error = "Skia 无法加载系统字体";
        return false;
    }
    return true;
}

void SystemFonts::reset() { manager_.reset(); }

// A mobile view can rotate or be composited onto a different display.
SkSurfaceProps surface_props() {
    return SkSurfaceProps(0, kUnknown_SkPixelGeometry);
}

SkFont::Edging font_edging() { return SkFont::Edging::kAntiAlias; }

} // namespace alg::skia_port
