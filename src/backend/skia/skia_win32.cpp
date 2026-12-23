#include "skia_port.h"

#include <windows.h>
#include "include/ports/SkTypeface_win.h"

#include <cstring>

namespace alg::skia_port {
namespace {

/// Windows 的 ICU 数据文件随可执行文件分发。
std::wstring exe_directory() {
    wchar_t buf[MAX_PATH * 2] = {};
    const DWORD n = ::GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(ARRAYSIZE(buf)));
    if (n == 0 || n >= ARRAYSIZE(buf)) return {};
    std::wstring path(buf, n);
    const size_t cut = path.find_last_of(L"\\/");
    if (cut == std::wstring::npos) return {};
    return path.substr(0, cut + 1);
}

} // namespace

bool SystemFonts::init(std::string& error) {
    // Check ICU before SkParagraph attempts to initialize the Unicode service.
    const std::wstring icu = exe_directory() + L"icudtl.dat";
    if (::GetFileAttributesW(icu.c_str()) == INVALID_FILE_ATTRIBUTES) {
        error = "缺少 icudtl.dat（SkParagraph 的 ICU 数据，必须与 exe 同目录）";
        return false;
    }
    manager_ = SkFontMgr_New_DirectWrite();
    if (!manager_) error = "Skia 系统字体管理器初始化失败";
    return manager_ != nullptr;
}

void SystemFonts::reset() { manager_.reset(); }

SkSurfaceProps surface_props() {
    return SkSurfaceProps(0, kRGB_H_SkPixelGeometry, 0.5f, 1.8f);
}

SkFont::Edging font_edging() { return SkFont::Edging::kSubpixelAntiAlias; }

void present_bgra(void* native, const SkPixmap& pixmap, const RectF& area,
                  std::vector<uint8_t>& scratch) {
    const int x0 = static_cast<int>(area.x);
    const int y0 = static_cast<int>(area.y);
    const int band_w = static_cast<int>(area.x + area.w) - x0;
    const int band_h = static_cast<int>(area.y + area.h) - y0;
    if (band_w <= 0 || band_h <= 0) return;

    const size_t row_bytes = static_cast<size_t>(band_w) * 4u;
    const size_t needed = row_bytes * static_cast<size_t>(band_h);
    if (scratch.size() < needed) scratch.resize(needed);

    const auto* base = static_cast<const uint8_t*>(pixmap.addr());
    const size_t stride = pixmap.rowBytes();
    for (int y = 0; y < band_h; ++y) {
        std::memcpy(scratch.data() + static_cast<size_t>(y) * row_bytes,
                    base + static_cast<size_t>(y0 + y) * stride + static_cast<size_t>(x0) * 4u,
                    row_bytes);
    }

    HDC hdc = ::GetDC(static_cast<HWND>(native));
    if (hdc == nullptr) return;
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = band_w;
    bmi.bmiHeader.biHeight = -band_h;          // 负数 = 自上而下
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    ::SetDIBitsToDevice(hdc, x0, y0, static_cast<UINT>(band_w), static_cast<UINT>(band_h), 0, 0, 0,
                        static_cast<UINT>(band_h), scratch.data(), &bmi, DIB_RGB_COLORS);
    ::GdiFlush();
    ::ReleaseDC(static_cast<HWND>(native), hdc);
}

} // namespace alg::skia_port
