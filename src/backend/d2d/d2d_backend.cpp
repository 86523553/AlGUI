// Windows Direct2D 后端。D3D11 提供渲染表面，DirectWrite 负责文本排版，WIC 负责图像编解码。
#include "backend/backend.h"

#include <windows.h>

#include <d2d1_1.h>
#include <d2d1_1helper.h>
#include <d2d1effects.h>
#include <d3d11.h>
#include <dwrite.h>
#include <dxgi1_2.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace alg {
#ifdef ALGUI_D2D_RECOVERY_TEST
// 独立静态构建可在实际绘制调用后模拟设备错误。
static thread_local unsigned bitmap_uploads = 0;
unsigned d2d_test_bitmap_uploads() { return bitmap_uploads; }
static thread_local HRESULT next_draw_error = S_OK;
static thread_local HRESULT next_readback_error = S_OK;
void d2d_test_fail_next_frame(HRESULT draw, HRESULT readback) {
    next_draw_error = draw;
    next_readback_error = readback;
}
#endif
namespace {

// 内联标准 Direct2D 1.1 内置特效 CLSID，无需额外链接 dxguid.lib
constexpr GUID kClsidD2DGaussianBlur = {
    0x1feb6d69, 0x2fe6, 0x4ac9, {0x8c, 0x58, 0x1d, 0x7f, 0x93, 0xe7, 0xa6, 0xa5}};
constexpr GUID kClsidD2DColorMatrix = {
    0x921f03d6, 0x641c, 0x47df, {0x85, 0x2d, 0xb4, 0xbb, 0x61, 0x53, 0xae, 0x11}};
constexpr GUID kClsidD2DShadow = {
    0xc67ea361, 0x1863, 0x4e69, {0x89, 0xdb, 0x69, 0x5d, 0x3e, 0x9a, 0x5b, 0x6b}};

static_assert(sizeof(wchar_t) == sizeof(char16_t), "Windows 上 wchar_t 必须是 16 位");

/// UTF-16（内核边界类型）→ Windows WCHAR：Windows 上两者同宽同序，直接视图转换
const wchar_t* as_wide(const char16_t* s) noexcept {
    return reinterpret_cast<const wchar_t*>(s);
}

/// 后端内部的 UTF-8 → UTF-16（用于文件路径等平台参数）
std::wstring widen_utf8(std::string_view utf8) {
    if (utf8.empty()) return {};
    int n = ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(),
                                  static_cast<int>(utf8.size()), nullptr, 0);
    UINT flags = MB_ERR_INVALID_CHARS;
    if (n <= 0) {                       // 含非法字节 → 容错模式，避免整条路径失败
        flags = 0;
        n = ::MultiByteToWideChar(CP_UTF8, flags, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
        if (n <= 0) return {};
    }
    std::wstring out(static_cast<size_t>(n), L'\0');
    ::MultiByteToWideChar(CP_UTF8, flags, utf8.data(), static_cast<int>(utf8.size()), out.data(), n);
    return out;
}

/// 后端内部的 UTF-16 → UTF-8（字体族名要从 DWrite 的 WCHAR 拿回内核的 UTF-8）
std::string narrow_utf8(std::wstring_view wide) {
    if (wide.empty()) return {};
    int n = ::WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()),
                                  nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(static_cast<size_t>(n), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()),
                          out.data(), n, nullptr, nullptr);
    return out;
}

uint64_t hash_bytes(std::string_view s) noexcept {
    uint64_t h = 1469598103934665603ull;   // FNV-1a
    for (const char c : s) {
        h ^= static_cast<uint64_t>(static_cast<unsigned char>(c));
        h *= 1099511628211ull;
    }
    return h;
}

uint64_t hash_mix(uint64_t h, uint64_t v) noexcept {
    h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    return h;
}

/// AlGUI 和 D2D1_COLOR_F 均使用非预乘 RGBA。通道值只需归一化到 [0, 1]，
/// 提前乘 alpha 会让 D2D 在混合时再次衰减半透明颜色。
D2D1_COLOR_F to_d2d(Color c) noexcept {
    return D2D1::ColorF(static_cast<float>(c.r) / 255.0f,
                        static_cast<float>(c.g) / 255.0f,
                        static_cast<float>(c.b) / 255.0f,
                        static_cast<float>(c.a) / 255.0f);
}

D2D1_RECT_F to_d2d(const RectF& r) noexcept {
    return D2D1::RectF(r.x, r.y, r.x + r.w, r.y + r.h);
}

bool equals_ascii_nocase(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

/// 经典点阵中文字体（宋体/新宋体）在 12~18px 1x DPI 下内嵌了逐像素 EBDT 点阵；
/// 使用 GDI 兼容排版与非抗锯齿光栅化，保留小字号点阵字形的清晰边缘。
bool is_classic_bitmap_cjk_font(std::string_view family_utf8, float size_px) noexcept {
    if (size_px <= 0.0f || size_px > 18.5f) return false;
    return equals_ascii_nocase(family_utf8, "SimSun") ||
           equals_ascii_nocase(family_utf8, "NSimSun") ||
           equals_ascii_nocase(family_utf8, "SimSun-ExtB") ||
           family_utf8 == "\xe5\xae\x8b\xe4\xbd\x93" ||       // 宋体
           family_utf8 == "\xe6\x96\xb0\xe5\xae\x8b\xe4\xbd\x93"; // 新宋体
}

} // namespace

class D2DBackend;


//  位图随设备重建。自持一份紧密排列的 32bppPBGRA，不能依赖原路径或调用方的缓冲区。

class D2DImage final : public Image {
public:
    D2DImage(D2DBackend& owner, UINT w, UINT h, std::unique_ptr<BYTE[]> pixels)
        : owner_(owner), width_(w), height_(h), pixels_(std::move(pixels)) {}

    SizeF size() const noexcept override {
        return {static_cast<float>(width_), static_cast<float>(height_)};
    }

private:
    friend class D2DBackend;
    D2DBackend& owner_;
    UINT width_, height_;
    std::unique_ptr<BYTE[]> pixels_;
    mutable ComPtr<ID2D1Bitmap1> bitmap_;
};


//  表面：同时实现 Surface（生命周期）与 Canvas（绘制），窗口/离屏共用

class D2DSurface final : public Surface, public Canvas {
public:
    D2DSurface(D2DBackend& backend, void* native_window, int w, int h);
    ~D2DSurface() override;

    D2DSurface(const D2DSurface&) = delete;
    D2DSurface& operator=(const D2DSurface&) = delete;

    // Surface
    bool  resize(int w, int h) override;
    SizeF size() const override { return SizeF{static_cast<float>(width_), static_cast<float>(height_)}; }
    void  set_scale(float scale) override { scale_ = (scale > 0.1f) ? scale : 1.0f; }
    float scale() const override { return scale_; }
    void  begin() override;
    Canvas& canvas() override { return *this; }
    void  end() override;
    void  present() override;
    void  present_region(const RectF& region) override;
    bool  save_png(const std::string& path_utf8) override;

    // Canvas
    void  clear(Color c) override;
    void  fill_rect(const RectF& r, Color c) override;
    void  fill_round_rect(const RectF& r, float radius, Color c) override;
    void  stroke_rect(const RectF& r, Color c, float width) override;
    void  stroke_round_rect(const RectF& r, float radius, Color c, float width) override;
    void  fill_round_rect_gradient(const RectF& r, float radius, Color begin, Color end,
                                   bool horizontal) override;
    void  fill_round_rect_gradient_stops(const RectF& r, float radius, const float* positions,
                                         const Color* colors, int32_t n_stops, float x0, float y0,
                                         float x1, float y1, bool extend_wrap) override;
    void  fill_ellipse(const RectF& r, Color c) override;
    void  fill_ellipse_gradient(const RectF& r, Color inner, Color outer) override;
    void  fill_ring_sector(const RectF& r, float r_in, float start_deg, float sweep_deg,
                           Color c) override;
    void  fill_polygon(const PointF* points, int count, Color c) override;
    void  fill_path(const PathCmd* cmds, int32_t count, Color c, FillRule rule) override;
    void  stroke_path(const PathCmd* cmds, int32_t count, Color c,
                      const PathStrokeStyle& style) override;
    void  push_clip_path(const PathCmd* cmds, int32_t count, FillRule rule) override;
    void  push_clip_rect(const RectF& r) override;
    void  push_clip_round_rect(const RectF& r, float radius) override;
    void  pop_clip() override;
    void  push_translation(float x, float y) override;
    void  pop_translation() override;
    void  push_rotation(float angle_deg, float cx, float cy) override;
    void  pop_rotation() override;
    void  push_scale(float sx, float sy, float cx, float cy) override;
    void  pop_scale() override;
    void  push_skew(float skew_x, float skew_y, float cx, float cy) override;
    void  pop_skew() override;
    void  push_perspective_3d(const Transform3D& desc) override;
    void  push_matrix_44(const float row_major_16[16]) override;
    void  pop_transform() override;
    void  push_opacity(float alpha, const RectF* bounds) override;
    void  push_filter_layer(const RectF* bounds, const LayerFilterStyle& filter) override;
    void  pop_layer() override;
    void  draw_round_rect_shadow(const RectF& r, float radius, float dx, float dy,
                                 float blur_sigma, float spread, Color c) override;
    void  stroke_round_rect_gradient(const RectF& r, float radius, float width,
                                     const float* positions, const Color* colors, int32_t n_stops,
                                     float angle_deg, float glow_sigma) override;
    void  stroke_round_rect_sweep(const RectF& r, float radius, float width,
                                  const float* positions, const Color* colors, int32_t n_stops,
                                  float angle_deg, float glow_sigma) override;
    SizeF measure_text(const TextRun& run, float max_width) override;
    TextLineMetrics measure_text_lines(const TextRun& run, float max_width) override;
    std::vector<int32_t> text_line_starts(const TextRun& run, float max_width) override;
    void  draw_text(const TextRun& run, const RectF& rect, Color c, HAlign h, VAlign v) override;
    void  draw_edit_line(const TextRun& run, const RectF& rect, Color color) override;
    bool  draw_text_weighted(const TextRun& run, const RectF& rect, Color c, HAlign h, VAlign v,
                             int32_t weight) override;
    bool  draw_text_effect(const TextRun& run, const RectF& rect, HAlign h, VAlign v,
                           const TextEffectStyle& fx) override;
    void  draw_image(const Image& image, const RectF& dst, uint8_t opacity) override;
    void  draw_image_rect(const Image& image, const RectF& dst, const RectF& src,
                          uint8_t opacity) override;

private:
    friend class D2DBackend;
    void discard_device_resources();
    bool create_target_texture();          ///< 窗口与离屏共用的渲染目标
    bool create_encoding_bitmap();         ///< 仅离屏：PNG 编码与 CPU 回读用
    bool map_staging(D3D11_MAPPED_SUBRESOURCE& mapped);   ///< GPU → CPU 回读
    void unmap_staging();
    void present_physical(const RectF& region);
    bool set_brush(Color c);

    D2DBackend&                  backend_;
    ComPtr<ID2D1DeviceContext>   ctx_;
    ComPtr<ID2D1Bitmap1>         target_;
    ComPtr<ID3D11Texture2D>      texture_;    ///< 渲染目标纹理（窗口/离屏都是它）
    ComPtr<ID3D11Texture2D>      staging_;    ///< 回读用暂存纹理（复用）
    ComPtr<IWICBitmap>           wic_;        ///< 仅离屏：PNG 编码源
    std::vector<uint8_t>         present_buffer_;   ///< 呈现用：按行打包的连续缓冲
    ComPtr<ID2D1SolidColorBrush> brush_;
    /// 记录矩形裁剪、圆角图层与离屏滤镜图层的压栈顺序。弹出时须按后进先出选择对应 API。
    struct FilterLayerEntry {
        ComPtr<ID2D1DeviceContext>   prev_ctx;
        ComPtr<ID2D1SolidColorBrush> prev_brush;
        ComPtr<ID2D1CommandList>     cmd_list;
        LayerFilterStyle             filter{};
        D2D1_MATRIX_3X2_F            saved_xf{};
    };
    static constexpr int kMaxClipDepth = 32;
    uint8_t                        clip_kinds_[kMaxClipDepth] = {};
    ComPtr<ID2D1Geometry>          clip_geoms_[kMaxClipDepth];
    D2D1_RECT_F                    clip_rects_[kMaxClipDepth] = {};
    D2D1_MATRIX_3X2_F              clip_xfs_[kMaxClipDepth] = {};
    float                          clip_opacities_[kMaxClipDepth] = {};
    int                            clip_depth_ = 0;
    ComPtr<ID2D1Bitmap1>           backdrop_bmp_;
    int                            backdrop_w_ = 0;
    int                            backdrop_h_ = 0;
    std::vector<FilterLayerEntry>  filter_stack_;
    void*                        window_ = nullptr;    ///< 窗口表面的 HWND（离屏为 null）
    bool                         offscreen_ = false;
    bool                         drawing_ = false;
    HRESULT                      last_hr_ = S_OK;      // 最近一次 BeginDraw/EndDraw 的结果
    int                          width_ = 0;
    int                          height_ = 0;
    float                        scale_ = 1.0f;
    std::vector<D2D1_MATRIX_3X2_F> transform_stack_;
};


//  后端：设备与资源缓存

class D2DBackend final : public RenderBackend {
public:
    bool     edit_line_positions(const TextRun& run, const size_t* offsets, size_t count,
                                 float* positions) override;
    bool     init(std::string& err) override;
    void     shutdown() override;
    uint64_t device_generation() const noexcept override { return generation_; }
    Surface* create_window_surface(void* native_window, int w, int h) override;
    Surface* create_offscreen_surface(int w, int h) override;
    void     destroy_surface(Surface* s) override;
    Image*   load_image_from_file(const std::string& utf8_path, std::string& err) override;
    Image*   load_image_from_memory(const void* data, size_t size, std::string& err) override;
    Image*   create_image_bgra(int32_t width, int32_t height, const void* bgra_pixels,
                               int32_t stride, std::string& err) override;
    void     destroy_image(Image* image) override;
    int32_t  font_family_count() override;
    bool     font_family_at(int32_t index, FontFamilyInfo& out) override;
    Capabilities capabilities() const override;

    ID2D1Device*        device() const noexcept { return device_.d2d.Get(); }
    ID2D1Factory1*      factory() const noexcept { return d2d_factory_.Get(); }
    ID3D11Device*       d3d_device() const noexcept { return device_.d3d.Get(); }
    ID3D11DeviceContext* d3d_context() const noexcept { return device_.context.Get(); }
    IDWriteFactory*          dwrite() const noexcept { return dwrite_.Get(); }
    IDWriteRenderingParams*  gdi_aliased_params() const noexcept { return gdi_aliased_params_.Get(); }
    IWICImagingFactory*      wic() const noexcept { return wic_.Get(); }

    IDWriteTextFormat* text_format(const TextStyle& style);
    IDWriteTextLayout* text_layout(const TextRun& run, float max_width);

private:
    friend class D2DSurface;
    bool create_device(D3D_DRIVER_TYPE driver);
    bool ensure_device();
    bool check_device_result(HRESULT hr);
    Image* cache_image(UINT width, UINT height, std::unique_ptr<BYTE[]> pixels, std::string& err);
    ID2D1Bitmap1* bitmap_for(const D2DImage& image);
    Image* wrap_wic_source(IWICBitmapSource* source, std::string& err);
    /// 惰性建系统字体族快照（见 `font_family_count` 上方那段说明）
    void   ensure_font_families();

    struct Device {
        ComPtr<ID3D11Device> d3d;
        ComPtr<ID3D11DeviceContext> context;
        ComPtr<ID2D1Device> d2d;
        ComPtr<ID2D1DeviceContext> loader;
        bool hardware = false;
    } device_;
    uint64_t generation_ = 0;
    unsigned consecutive_losses_ = 0;
    std::unordered_set<D2DSurface*> surfaces_;
    std::unordered_set<D2DImage*> images_;
    ComPtr<ID2D1Factory1>       d2d_factory_;
    ComPtr<IDWriteFactory>          dwrite_;
    ComPtr<IDWriteRenderingParams>  gdi_aliased_params_;
    ComPtr<IWICImagingFactory>      wic_;

    std::unordered_map<uint64_t, ComPtr<IDWriteTextFormat>> formats_;
    std::unordered_map<uint64_t, ComPtr<IDWriteTextLayout>> layouts_;

    /// 系统字体族在首次查询时枚举并缓存。运行时安装或移除字体不会更新这份快照。
    std::vector<FontFamilyInfo> font_families_;
    bool                        font_families_loaded_ = false;
};


//  D2DBackend

bool D2DBackend::create_device(D3D_DRIVER_TYPE driver) {
    // 所有依赖都创建成功后再发布，硬件失败时可独立尝试 WARP。
    Device next;
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    D3D_FEATURE_LEVEL levels11_1[] = {
        D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL levels11_0[] = {
        D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};

    D3D_FEATURE_LEVEL obtained = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = ::D3D11CreateDevice(nullptr, driver, nullptr, flags,
                                     levels11_1, ARRAYSIZE(levels11_1), D3D11_SDK_VERSION,
                                     &next.d3d, &obtained, &next.context);
    if (hr == E_INVALIDARG) {
        // 老系统没有 11.1 运行时，会返回 E_INVALIDARG —— 退到 11.0 重试
        hr = ::D3D11CreateDevice(nullptr, driver, nullptr, flags,
                                 levels11_0, ARRAYSIZE(levels11_0), D3D11_SDK_VERSION,
                                 &next.d3d, &obtained, &next.context);
    }
    ComPtr<IDXGIDevice> dxgi_device;
    if (FAILED(hr) || FAILED(next.d3d.As(&dxgi_device)) ||
        FAILED(d2d_factory_->CreateDevice(dxgi_device.Get(), &next.d2d)) ||
        FAILED(next.d2d->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &next.loader))) {
        return false;
    }
    next.hardware = driver == D3D_DRIVER_TYPE_HARDWARE;
    device_ = std::move(next);
    return true;
}

bool D2DBackend::ensure_device() {
    if (device_.d2d) return true;
    // 驱动重置期间也可能建得出新设备、但第一帧就再次丢失，此时直接使用软件设备。
    if (consecutive_losses_ < 2 && create_device(D3D_DRIVER_TYPE_HARDWARE)) return true;
    return create_device(D3D_DRIVER_TYPE_WARP);
}

bool D2DBackend::check_device_result(HRESULT hr) {
    if (SUCCEEDED(hr)) return true;
    if (!device_.d3d) return false;
    if (hr != D2DERR_RECREATE_TARGET && hr != DXGI_ERROR_DEVICE_REMOVED &&
        hr != DXGI_ERROR_DEVICE_HUNG && hr != DXGI_ERROR_DEVICE_RESET &&
        hr != DXGI_ERROR_DRIVER_INTERNAL_ERROR && SUCCEEDED(device_.d3d->GetDeviceRemovedReason())) {
        return false;
    }

    // 所有窗口共用一个 D3D 设备。包括尚未收到 WM_PAINT 的窗口和离屏测量画布，
    // 都不能在重建后继续使用旧资源。重建放在下一次绘制或加载图像时。
    ++generation_;
    ++consecutive_losses_;
    for (D2DSurface* surface : surfaces_) {
        surface->discard_device_resources();
        // 软件设备同样不可用时，等待下一次外部重绘，防止内部 WM_PAINT 无限空转。
        if (surface->window_ && consecutive_losses_ <= 2) {
            ::InvalidateRect(static_cast<HWND>(surface->window_), nullptr, FALSE);
        }
    }
    for (D2DImage* image : images_) image->bitmap_.Reset();
    device_ = {};
    return false;
}

bool D2DBackend::init(std::string& err) {
    // D2D 工厂与设备
    D2D1_FACTORY_OPTIONS options{};
    void* factory_raw = nullptr;
    HRESULT hr = ::D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1),
                                     &options, &factory_raw);
    if (FAILED(hr)) { err = "D2D1CreateFactory 失败"; return false; }
    d2d_factory_.Attach(static_cast<ID2D1Factory1*>(factory_raw));

    if (!ensure_device()) { err = "D3D11/D2D 硬件及 WARP 设备初始化失败"; return false; }

    // DirectWrite（DWRITE_FACTORY_TYPE_SHARED：跨引擎实例共享字体缓存）
    hr = ::DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                               reinterpret_cast<IUnknown**>(dwrite_.GetAddressOf()));
    if (FAILED(hr)) { err = "DWriteCreateFactory 失败"; return false; }
    (void)dwrite_->CreateCustomRenderingParams(
        1.8f, 0.5f, 0.0f, DWRITE_PIXEL_GEOMETRY_FLAT, DWRITE_RENDERING_MODE_ALIASED,
        &gdi_aliased_params_);

    // WIC（离屏位图、PNG 编码、图像解码）
    hr = ::CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                            IID_PPV_ARGS(&wic_));
    if (FAILED(hr)) { err = "WIC 工厂创建失败"; return false; }

    return true;
}

void D2DBackend::shutdown() {
    layouts_.clear();
    formats_.clear();
    device_ = {};
    wic_.Reset();
    gdi_aliased_params_.Reset();
    dwrite_.Reset();
    d2d_factory_.Reset();
}

Surface* D2DBackend::create_window_surface(void* native_window, int w, int h) {
    return new D2DSurface(*this, native_window, w, h);
}

Surface* D2DBackend::create_offscreen_surface(int w, int h) {
    return new D2DSurface(*this, nullptr, w, h);
}

void D2DBackend::destroy_surface(Surface* s) {
    delete s;
}

Capabilities D2DBackend::capabilities() const {
    // D2D1.1 + DirectWrite：GPU 加速、能合成彩色字体（COLR/CPAL）
    // WIC 负责解码：PNG / JPEG / BMP / GIF / TIFF / ICO 都能开
    return Capabilities{"direct2d-1.1 + directwrite", device_.hardware, /*color_emoji*/ true,
                        /*frame_scheduling*/ false, /*dpi_awareness*/ true,
                        /*image_png*/ true, /*image_jpeg*/ true};
}

// 从 DirectWrite 系统字体集合枚举字体族，缓存每族的类型和可用样式。
// 只记录真实字形，忽略 GetSimulations 标记的合成粗体和斜体。
void D2DBackend::ensure_font_families() {
    if (font_families_loaded_) return;
    font_families_loaded_ = true;      // 失败也不重试：字体集合拿不到就是这台机器的问题
    if (dwrite_ == nullptr) return;

    ComPtr<IDWriteFontCollection> collection;
    if (FAILED(dwrite_->GetSystemFontCollection(&collection, FALSE)) || collection == nullptr) {
        return;
    }

    // 用户界面语言（DirectWrite 内部按 BCP-47 小写存 locale，所以这里也转小写）
    std::wstring locale;
    {
        wchar_t buf[LOCALE_NAME_MAX_LENGTH] = {};
        if (::GetUserDefaultLocaleName(buf, LOCALE_NAME_MAX_LENGTH) > 0) {
            locale = buf;
            for (wchar_t& c : locale) {
                if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
            }
        }
    }

    const UINT32 count = collection->GetFontFamilyCount();
    font_families_.reserve(count);

    for (UINT32 i = 0; i < count; ++i) {
        ComPtr<IDWriteFontFamily> family;
        if (FAILED(collection->GetFontFamily(i, &family)) || family == nullptr) continue;

        FontFamilyInfo info;

        // 族名：优先用户界面语言，其次 en-us，最后第 0 条
        ComPtr<IDWriteLocalizedStrings> names;
        if (SUCCEEDED(family->GetFamilyNames(&names)) && names != nullptr) {
            UINT32 index = 0;
            BOOL found = FALSE;
            if (!locale.empty()) names->FindLocaleName(locale.c_str(), &index, &found);
            if (!found) names->FindLocaleName(L"en-us", &index, &found);
            if (!found) index = 0;
            UINT32 len = 0;
            if (SUCCEEDED(names->GetStringLength(index, &len)) && len > 0) {
                std::wstring wide(static_cast<size_t>(len) + 1, L'\0');
                if (SUCCEEDED(names->GetString(index, wide.data(), len + 1))) {
                    wide.resize(len);
                    info.name_utf8 = narrow_utf8(wide);
                }
            }
        }
        if (info.name_utf8.empty()) continue;

        // 类型位 + 真实字形位：逐 face 看，跳过引擎合成的
        const UINT32 face_count = family->GetFontCount();
        for (UINT32 f = 0; f < face_count; ++f) {
            ComPtr<IDWriteFont> font;
            if (FAILED(family->GetFont(f, &font)) || font == nullptr) continue;
            if (font->GetSimulations() != DWRITE_FONT_SIMULATIONS_NONE) continue;

            const bool bold   = font->GetWeight() >= DWRITE_FONT_WEIGHT_BOLD;
            const DWRITE_FONT_STYLE style = font->GetStyle();
            const bool italic = (style == DWRITE_FONT_STYLE_ITALIC ||
                                 style == DWRITE_FONT_STYLE_OBLIQUE);
            if (bold && italic)   info.faces |= kFontFaceBoldItalic;
            else if (bold)        info.faces |= kFontFaceBold;
            else if (italic)      info.faces |= kFontFaceItalic;
            else                  info.faces |= kFontFaceRegular;

            ComPtr<IDWriteFontFace> face;
            if (FAILED(font->CreateFontFace(&face)) || face == nullptr) continue;
            switch (face->GetType()) {
                case DWRITE_FONT_FACE_TYPE_CFF:
                case DWRITE_FONT_FACE_TYPE_RAW_CFF:
                    info.type |= kFontTypePsOpenType;      // CFF = PostScript 轮廓
                    break;
                case DWRITE_FONT_FACE_TYPE_TRUETYPE:
                case DWRITE_FONT_FACE_TYPE_TRUETYPE_COLLECTION:
                    info.type |= kFontTypeTrueType;
                    break;
                case DWRITE_FONT_FACE_TYPE_TYPE1:
                    info.type |= kFontTypeType1;
                    break;
                case DWRITE_FONT_FACE_TYPE_BITMAP:
                    info.type |= kFontTypeRaster;          // 位图字体
                    break;
                default:
                    // 矢量字体与未知类型不设置以上标志。
                    break;
            }
        }

        font_families_.push_back(std::move(info));
    }
}

int32_t D2DBackend::font_family_count() {
    ensure_font_families();
    return static_cast<int32_t>(font_families_.size());
}

bool D2DBackend::font_family_at(int32_t index, FontFamilyInfo& out) {
    ensure_font_families();
    if (index < 0 || static_cast<size_t>(index) >= font_families_.size()) return false;
    out = font_families_[static_cast<size_t>(index)];
    return true;
}

// 图像
ID2D1Bitmap1* D2DBackend::bitmap_for(const D2DImage& image) {
    if (&image.owner_ != this || !device_.loader) return nullptr;
    if (!image.bitmap_) {
        const D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_NONE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.0f, 96.0f);
#ifdef ALGUI_D2D_RECOVERY_TEST
        ++bitmap_uploads;
#endif
        const HRESULT hr = device_.loader->CreateBitmap(
            D2D1::SizeU(image.width_, image.height_), image.pixels_.get(), image.width_ * 4u,
            &props, &image.bitmap_);
        if (!check_device_result(hr)) return nullptr;
    }
    return image.bitmap_.Get();
}

Image* D2DBackend::cache_image(UINT width, UINT height, std::unique_ptr<BYTE[]> pixels, std::string& err) {
    // 解码时保留可用于设备恢复的像素。未绘制的图像不在 D3D 队列中创建纹理。
    // 首次绘制和设备重建后都由 bitmap_for 上传，避免每次销毁都强制 Flush。
    if (!ensure_device() || width > device_.loader->GetMaximumBitmapSize() ||
        height > device_.loader->GetMaximumBitmapSize()) {
        err = "D2D 设备不可用或图像尺寸超出限制";
        return nullptr;
    }
    auto image = std::make_unique<D2DImage>(*this, width, height, std::move(pixels));
    images_.insert(image.get());
    return image.release();
}

Image* D2DBackend::wrap_wic_source(IWICBitmapSource* source, std::string& err) {
    if (wic_ == nullptr) {
        err = "解码上下文未初始化";
        return nullptr;
    }
    // 统一转成 32bpp 预乘 BGRA：与 D2D 目标的像素格式一致，省一次绘制期转换
    ComPtr<IWICFormatConverter> converter;
    if (FAILED(wic_->CreateFormatConverter(&converter))) {
        err = "创建格式转换器失败";
        return nullptr;
    }
    if (FAILED(converter->Initialize(source, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone,
                                     nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
        err = "像素格式转换失败";
        return nullptr;
    }

    UINT width = 0;
    UINT height = 0;
    if (FAILED(converter->GetSize(&width, &height)) || width == 0 || height == 0 ||
        width > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION || height > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION) {
        err = "图像尺寸无效或超出 D3D11 限制";
        return nullptr;
    }
    const UINT bytes = width * height * 4u;
    std::unique_ptr<BYTE[]> pixels(new (std::nothrow) BYTE[bytes]);
    if (!pixels || FAILED(converter->CopyPixels(nullptr, width * 4u, bytes, pixels.get()))) {
        err = "读取位图像素失败";
        return nullptr;
    }
    return cache_image(width, height, std::move(pixels), err);
}

Image* D2DBackend::load_image_from_file(const std::string& utf8_path, std::string& err) {
    const std::wstring path = widen_utf8(utf8_path);
    if (path.empty()) {
        err = "路径为空";
        return nullptr;
    }
    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(wic_->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                               WICDecodeMetadataCacheOnLoad, &decoder))) {
        err = "打不开文件或格式不支持";
        return nullptr;
    }
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, &frame))) {
        err = "读取首帧失败";
        return nullptr;
    }
    return wrap_wic_source(frame.Get(), err);
}

Image* D2DBackend::load_image_from_memory(const void* data, size_t size, std::string& err) {
    if (wic_ == nullptr || data == nullptr || size == 0 || size > MAXDWORD) {
        err = "参数无效";
        return nullptr;
    }
    ComPtr<IWICStream> stream;
    if (FAILED(wic_->CreateStream(&stream))) {
        err = "创建流失败";
        return nullptr;
    }
    if (FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(static_cast<const BYTE*>(data)),
                                            static_cast<DWORD>(size)))) {
        err = "初始化内存流失败（大小超过 4GB？）";
        return nullptr;
    }
    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(wic_->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad,
                                             &decoder))) {
        err = "解码失败或格式不支持";
        return nullptr;
    }
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, &frame))) {
        err = "读取首帧失败";
        return nullptr;
    }
    return wrap_wic_source(frame.Get(), err);
}

Image* D2DBackend::create_image_bgra(int32_t width, int32_t height, const void* bgra_pixels,
                                     int32_t stride, std::string& err) {
    if (!bgra_pixels || width <= 0 || height <= 0 ||
        width > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION || height > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION ||
        stride < width * 4 || static_cast<size_t>(stride) > SIZE_MAX / static_cast<size_t>(height)) {
        err = "参数无效";
        return nullptr;
    }
    const size_t row_bytes = static_cast<size_t>(width) * 4u;
    std::unique_ptr<BYTE[]> pixels(new (std::nothrow) BYTE[row_bytes * height]);
    if (!pixels) {
        err = "分配 BGRA 像素缓冲失败";
        return nullptr;
    }
    for (int32_t y = 0; y < height; ++y) {
        std::memcpy(pixels.get() + y * row_bytes,
                    static_cast<const BYTE*>(bgra_pixels) + static_cast<size_t>(y) * stride, row_bytes);
    }
    return cache_image(width, height, std::move(pixels), err);
}

void D2DBackend::destroy_image(Image* image) {
    images_.erase(static_cast<D2DImage*>(image));
    delete image;                     // Image 有虚析构，D2DImage 的 ComPtr 会释放位图
}

IDWriteTextFormat* D2DBackend::text_format(const TextStyle& style) {
    uint64_t key = hash_bytes(style.font_family_utf8);
    key = hash_mix(key, static_cast<uint64_t>(style.size * 4.0f));
    key = hash_mix(key, static_cast<uint64_t>(style.weight));
    key = hash_mix(key, style.italic ? 1u : 0u);
    key = hash_mix(key, style.wrap ? 1u : 0u);
    key = hash_mix(key, style.ellipsis ? 1u : 0u);

    if (const auto it = formats_.find(key); it != formats_.end()) return it->second.Get();

    const std::wstring family = widen_utf8(style.font_family_utf8);
    ComPtr<IDWriteTextFormat> format;
    HRESULT hr = dwrite_->CreateTextFormat(
        family.c_str(), nullptr, static_cast<DWRITE_FONT_WEIGHT>(style.weight),
        style.italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, style.size, L"", &format);
    if (FAILED(hr)) return nullptr;

    format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    format->SetWordWrapping(style.wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);

    return formats_.emplace(key, std::move(format)).first->second.Get();
}

IDWriteTextLayout* D2DBackend::text_layout(const TextRun& run, float max_width) {
    if (run.text == nullptr || run.style == nullptr || run.text->empty()) return nullptr;

    const TextStore& text = *run.text;
    IDWriteTextFormat* format = text_format(*run.style);
    if (format == nullptr) return nullptr;

    const float width = max_width > 1.0f ? max_width : 1.0f;

    // 缓存键包含文本 revision —— set_text 之后自动失效，不需要手动打脏标记
    const auto* raw = reinterpret_cast<const char*>(text.utf16());
    uint64_t key = hash_bytes(std::string_view(raw, text.utf16_len() * sizeof(char16_t)));
    key = hash_mix(key, text.revision());
    key = hash_mix(key, static_cast<uint64_t>(width * 4.0f));
    key = hash_mix(key, static_cast<uint64_t>(run.style->size * 4.0f));
    key = hash_mix(key, static_cast<uint64_t>(run.style->weight));
    key = hash_mix(key, hash_bytes(run.style->font_family_utf8));
    key = hash_mix(key, run.style->ellipsis ? 1u : 0u);

    if (const auto it = layouts_.find(key); it != layouts_.end()) return it->second.Get();

    if (layouts_.size() > 512) layouts_.clear();   // 简单上限，避免无界增长

    ComPtr<IDWriteTextLayout> layout;
    HRESULT hr = E_FAIL;
    if (is_classic_bitmap_cjk_font(run.style->font_family_utf8, run.style->size)) {
        hr = dwrite_->CreateGdiCompatibleTextLayout(
            as_wide(text.utf16()), static_cast<UINT32>(text.utf16_len()), format,
            width, 1.0e6f, 1.0f, nullptr, FALSE, &layout);
    }
    if (FAILED(hr) || !layout) {
        hr = dwrite_->CreateTextLayout(as_wide(text.utf16()),
                                       static_cast<UINT32>(text.utf16_len()), format,
                                       width, 1.0e6f, &layout);
    }
    if (FAILED(hr)) return nullptr;

    // 在文本布局上设置单行省略规则。
    if (run.style->ellipsis) {
        const DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        layout->SetTrimming(&trimming, nullptr);
    }

    return layouts_.emplace(key, std::move(layout)).first->second.Get();
}


//  D2DSurface

D2DSurface::D2DSurface(D2DBackend& backend, void* native_window, int w, int h)
    : backend_(backend), window_(native_window), offscreen_(native_window == nullptr),
      width_(w > 0 ? w : 1), height_(h > 0 ? h : 1) {
    backend_.surfaces_.insert(this);
}

D2DSurface::~D2DSurface() {
    backend_.surfaces_.erase(this);
    discard_device_resources();
}

void D2DSurface::discard_device_resources() {
    while (!filter_stack_.empty()) {
        if (ctx_) ctx_->EndDraw();
        auto entry = std::move(filter_stack_.back());
        filter_stack_.pop_back();
        ctx_ = std::move(entry.prev_ctx);
        brush_ = std::move(entry.prev_brush);
    }
    if (ctx_ != nullptr) {
        while (clip_depth_ > 0) {
            --clip_depth_;
            if (clip_kinds_[clip_depth_] == 1) {
                ctx_->PopLayer();
                clip_geoms_[clip_depth_].Reset();
            } else if (clip_kinds_[clip_depth_] == 0) {
                ctx_->PopAxisAlignedClip();
            }
        }
        if (drawing_) ctx_->EndDraw();
        ctx_->SetTarget(nullptr);
    }
    drawing_ = false;
    last_hr_ = E_FAIL;
    transform_stack_.clear();
    backdrop_bmp_.Reset();
    backdrop_w_ = 0;
    backdrop_h_ = 0;
    target_.Reset();
    staging_.Reset();
    texture_.Reset();
    brush_.Reset();
    ctx_.Reset();
}

/// 窗口与离屏绘制都以 D3D11 纹理的 DXGI 表面为目标。
/// 从 WIC 创建的位图不会将绘制结果写回原对象。
bool D2DSurface::create_target_texture() {
    if (!backend_.ensure_device()) return false;
    if (!ctx_ && !backend_.check_device_result(
            backend_.device()->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &ctx_))) {
        return false;
    }

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = static_cast<UINT>(width_);
    desc.Height = static_cast<UINT>(height_);
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET;
    if (!backend_.check_device_result(backend_.d3d_device()->CreateTexture2D(&desc, nullptr, &texture_))) {
        return false;
    }

    ComPtr<IDXGISurface> surface;
    if (!backend_.check_device_result(texture_.As(&surface))) return false;

    const D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        // 渲染目标使用预乘 Alpha，与离屏图像格式保持一致。
    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.0f, 96.0f);
    const HRESULT hr = ctx_->CreateBitmapFromDxgiSurface(surface.Get(), &props, &target_);
    return backend_.check_device_result(hr);
}

/// GPU → CPU 回读：CopyResource 到暂存纹理再 Map（窗口呈现与 PNG 导出共用）
bool D2DSurface::map_staging(D3D11_MAPPED_SUBRESOURCE& mapped) {
    ID3D11Device* device = backend_.d3d_device();
    ID3D11DeviceContext* context = backend_.d3d_context();
    if (device == nullptr || context == nullptr || texture_ == nullptr) return false;

    if (staging_ == nullptr) {
        D3D11_TEXTURE2D_DESC desc{};
        texture_->GetDesc(&desc);
        desc.Usage = D3D11_USAGE_STAGING;
        desc.BindFlags = 0;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        desc.MiscFlags = 0;
        if (!backend_.check_device_result(device->CreateTexture2D(&desc, nullptr, &staging_))) return false;
    }
    context->CopyResource(staging_.Get(), texture_.Get());
    HRESULT hr = context->Map(staging_.Get(), 0, D3D11_MAP_READ, 0, &mapped);
#ifdef ALGUI_D2D_RECOVERY_TEST
    if (SUCCEEDED(hr) && FAILED(next_readback_error)) {
        unmap_staging();
        hr = next_readback_error;
        next_readback_error = S_OK;
    }
#endif
    if (!backend_.check_device_result(hr)) return false;
    backend_.consecutive_losses_ = 0;
    return true;
}

void D2DSurface::unmap_staging() {
    ID3D11DeviceContext* context = backend_.d3d_context();
    if (staging_ != nullptr && context != nullptr) context->Unmap(staging_.Get(), 0);
}

/// PNG 编码与 CPU 回读用的 WIC 位图（不是渲染目标）
bool D2DSurface::create_encoding_bitmap() {
    if (backend_.wic() == nullptr) return false;
    wic_.Reset();
    return SUCCEEDED(backend_.wic()->CreateBitmap(
        static_cast<UINT>(width_), static_cast<UINT>(height_),
        GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &wic_));
}

bool D2DSurface::resize(int w, int h) {
    if (w <= 0 || h <= 0) return false;
    if (w == width_ && h == height_ && target_ != nullptr) return true;

    width_ = w;
    height_ = h;
    if (ctx_ != nullptr) ctx_->SetTarget(nullptr);
    target_.Reset();                 // 必须先释放对旧纹理的引用才能重建
    texture_.Reset();
    staging_.Reset();

    wic_.Reset();
    if (create_target_texture()) return true;
    discard_device_resources();
    return false;
}

void D2DSurface::begin() {
    if (!target_ && !resize(width_, height_)) return;
    ctx_->SetTarget(target_.Get());
    last_hr_ = S_OK;
    transform_stack_.clear();
    ctx_->SetTransform(D2D1::Matrix3x2F::Scale(scale_, scale_));
    ctx_->SetUnitMode(D2D1_UNIT_MODE_PIXELS);     // 1 绘制单位 = 1 物理像素
    ctx_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    // ClearType 需要不透明目标；离屏是带 alpha 的位图，改用灰度抗锯齿
    ctx_->SetTextAntialiasMode(offscreen_ ? D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE
                                          : D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    ctx_->BeginDraw();
    drawing_ = true;
}

void D2DSurface::end() {
    if (!drawing_) return;
    drawing_ = false;
    last_hr_ = ctx_->EndDraw();
#ifdef ALGUI_D2D_RECOVERY_TEST
    if (SUCCEEDED(last_hr_) && FAILED(next_draw_error)) {
        last_hr_ = next_draw_error;
        next_draw_error = S_OK;
    }
#endif
    backend_.check_device_result(last_hr_);
}

/// 用 SetDIBitsToDevice 将脏区复制到窗口 DC。
/// 纹理的 RowPitch 可能带额外对齐，传给 DIB 前必须逐行紧密打包。
void D2DSurface::present() {
    present_physical(RectF{0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_)});
}

void D2DSurface::present_region(const RectF& region) {
    if (scale_ == 1.0f) {
        present_physical(region);
        return;
    }
    const float x0 = std::floor(region.x * scale_);
    const float y0 = std::floor(region.y * scale_);
    const float x1 = std::ceil((region.x + region.w) * scale_);
    const float y1 = std::ceil((region.y + region.h) * scale_);
    present_physical(RectF{x0, y0, x1 - x0, y1 - y0});
}

void D2DSurface::present_physical(const RectF& region) {
    if (offscreen_ || window_ == nullptr || texture_ == nullptr || FAILED(last_hr_)) return;

    const RectF full{0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_)};
    const RectF area = clip_to(region, full);
    if (empty(area)) return;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (!map_staging(mapped)) return;

    const int x0 = static_cast<int>(area.x);
    const int y0 = static_cast<int>(area.y);
    const int x1 = static_cast<int>(area.x + area.w);
    const int y1 = static_cast<int>(area.y + area.h);
    const int band_w = x1 - x0;
    const int band_h = y1 - y0;
    if (band_w <= 0 || band_h <= 0) { unmap_staging(); return; }

    const size_t row_bytes = static_cast<size_t>(band_w) * 4u;
    const size_t needed = row_bytes * static_cast<size_t>(band_h);
    if (present_buffer_.size() < needed) present_buffer_.resize(needed);

    const auto* src = static_cast<const uint8_t*>(mapped.pData);
    for (int y = 0; y < band_h; ++y) {
        std::memcpy(present_buffer_.data() + static_cast<size_t>(y) * row_bytes,
                    src + static_cast<size_t>(y0 + y) * mapped.RowPitch +
                        static_cast<size_t>(x0) * 4u,
                    row_bytes);
    }
    unmap_staging();

    HDC hdc = ::GetDC(static_cast<HWND>(window_));
    if (hdc != nullptr) {
        BITMAPINFO bmi{};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = band_w;
        bmi.bmiHeader.biHeight = -band_h;          // 负数 = 自上而下
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;
        ::SetDIBitsToDevice(hdc, x0, y0, static_cast<UINT>(band_w), static_cast<UINT>(band_h),
                            0, 0, 0, static_cast<UINT>(band_h), present_buffer_.data(), &bmi,
                            DIB_RGB_COLORS);
        ::GdiFlush();
        ::ReleaseDC(static_cast<HWND>(window_), hdc);
    }
}

bool D2DSurface::save_png(const std::string& path_utf8) {
    if (!offscreen_ || !backend_.wic()) return false;
    if (FAILED(last_hr_)) return false;      // 这一帧本来就没画成功，不要导出误导性的图
    if (!wic_ && !create_encoding_bitmap()) return false;

    // GPU → CPU 回读 → 写入 WIC 位图（与窗口呈现共用同一套回读）
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (!map_staging(mapped)) return false;

    const UINT row_bytes = static_cast<UINT>(width_) * 4u;
    bool copied = false;
    {
        WICRect rc{0, 0, width_, height_};
        ComPtr<IWICBitmapLock> lock;
        if (SUCCEEDED(wic_->Lock(&rc, WICBitmapLockWrite, &lock))) {
            UINT  stride = 0;
            UINT  capacity = 0;
            BYTE* dst = nullptr;
            if (SUCCEEDED(lock->GetStride(&stride)) &&
                SUCCEEDED(lock->GetDataPointer(&capacity, &dst)) && dst != nullptr) {
                const auto* src = static_cast<const BYTE*>(mapped.pData);
                for (int y = 0; y < height_; ++y) {
                    std::memcpy(dst + static_cast<size_t>(y) * stride,
                                src + static_cast<size_t>(y) * mapped.RowPitch, row_bytes);
                }
                copied = true;
            }
        }
    }
    unmap_staging();
    if (!copied) return false;

    const std::wstring path = widen_utf8(path_utf8);
    if (path.empty()) return false;

    ComPtr<IWICStream> stream;
    if (FAILED(backend_.wic()->CreateStream(&stream))) return false;
    if (FAILED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE))) return false;

    ComPtr<IWICBitmapEncoder> encoder;
    if (FAILED(backend_.wic()->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder))) return false;
    if (FAILED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache))) return false;

    ComPtr<IWICBitmapFrameEncode> frame;
    ComPtr<IPropertyBag2>         props;
    if (FAILED(encoder->CreateNewFrame(&frame, &props))) return false;
    if (FAILED(frame->Initialize(props.Get()))) return false;
    if (FAILED(frame->SetSize(static_cast<UINT>(width_), static_cast<UINT>(height_)))) return false;

    WICPixelFormatGUID format = GUID_WICPixelFormat32bppPBGRA;
    if (FAILED(frame->SetPixelFormat(&format))) return false;
    if (FAILED(frame->WriteSource(wic_.Get(), nullptr))) return false;
    if (FAILED(frame->Commit())) return false;
    return SUCCEEDED(encoder->Commit());
}

bool D2DSurface::set_brush(Color c) {
    if (ctx_ == nullptr) return false;
    if (brush_ == nullptr) {
        if (!backend_.check_device_result(ctx_->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &brush_))) {
            return false;
        }
    }
    brush_->SetColor(to_d2d(c));
    return true;
}

void D2DSurface::clear(Color c) {
    if (ctx_ == nullptr) return;
    ctx_->Clear(to_d2d(c));
}

void D2DSurface::fill_rect(const RectF& r, Color c) {
    if (ctx_ == nullptr || !set_brush(c)) return;
    ctx_->FillRectangle(to_d2d(r), brush_.Get());
}

void D2DSurface::fill_round_rect(const RectF& r, float radius, Color c) {
    if (ctx_ == nullptr || !set_brush(c)) return;
    const float rad = radius > 0.0f ? radius : 0.0f;
    ctx_->FillRoundedRectangle(D2D1::RoundedRect(to_d2d(r), rad, rad), brush_.Get());
}

void D2DSurface::stroke_rect(const RectF& r, Color c, float width) {
    if (ctx_ == nullptr || !set_brush(c)) return;
    ctx_->DrawRectangle(to_d2d(r), brush_.Get(), width > 0.0f ? width : 1.0f);
}

void D2DSurface::stroke_round_rect(const RectF& r, float radius, Color c, float width) {
    if (ctx_ == nullptr || !set_brush(c)) return;
    const float rad = radius > 0.0f ? radius : 0.0f;
    ctx_->DrawRoundedRectangle(D2D1::RoundedRect(to_d2d(r), rad, rad), brush_.Get(),
                               width > 0.0f ? width : 1.0f);
}

void D2DSurface::fill_round_rect_gradient(const RectF& r, float radius, Color begin, Color end,
                                          bool horizontal) {
    if (ctx_ == nullptr) return;
    const D2D1_POINT_2F p0 = D2D1::Point2F(r.x, r.y);
    const D2D1_POINT_2F p1 = horizontal ? D2D1::Point2F(r.x + r.w, r.y)
                                        : D2D1::Point2F(r.x, r.y + r.h);

    D2D1_GRADIENT_STOP stops[2]{};
    stops[0].position = 0.0f;
    stops[0].color = to_d2d(begin);
    stops[1].position = 1.0f;
    stops[1].color = to_d2d(end);

    ComPtr<ID2D1GradientStopCollection> collection;
    if (!backend_.check_device_result(ctx_->CreateGradientStopCollection(stops, 2, &collection))) return;

    ComPtr<ID2D1LinearGradientBrush> gradient;
    if (!backend_.check_device_result(ctx_->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(p0, p1),
                                               collection.Get(), &gradient))) {
        return;
    }

    const float rad = radius > 0.0f ? radius : 0.0f;
    ctx_->FillRoundedRectangle(D2D1::RoundedRect(to_d2d(r), rad, rad), gradient.Get());
}

/// 按调用方提供的位置和颜色创建渐变色标集合。
void D2DSurface::fill_round_rect_gradient_stops(const RectF& r, float radius,
                                                const float* positions, const Color* colors,
                                                int32_t n_stops, float x0, float y0, float x1,
                                                float y1, bool extend_wrap) {
    if (ctx_ == nullptr || positions == nullptr || colors == nullptr || n_stops < 2) return;
    if (x0 == x1 && y0 == y1) return;      // 两点重合：没有轴，画不出渐变

    // 栈上放常见档数（2~8 足够覆盖按钮/hero 卡/柱），超了才上堆。
    // `D2D1_GRADIENT_STOP` 是 POD，直接 memcpy 语义构造，不必逐个字段赋值。
    D2D1_GRADIENT_STOP inline_stops[8];
    std::vector<D2D1_GRADIENT_STOP> heap_stops;
    D2D1_GRADIENT_STOP* stops = inline_stops;
    if (n_stops > 8) {
        heap_stops.resize(static_cast<size_t>(n_stops));
        stops = heap_stops.data();
    }
    for (int32_t i = 0; i < n_stops; ++i) {
        stops[i].position = positions[i];
        stops[i].color = to_d2d(colors[i]);
    }

    // 按 Gamma 2.2 插值，轴外按设置重复或夹取端点颜色。
    ComPtr<ID2D1GradientStopCollection> collection;
    if (!backend_.check_device_result(ctx_->CreateGradientStopCollection(
            stops, static_cast<UINT32>(n_stops), D2D1_GAMMA_2_2,
            extend_wrap ? D2D1_EXTEND_MODE_WRAP : D2D1_EXTEND_MODE_CLAMP, &collection))) {
        return;
    }

    ComPtr<ID2D1LinearGradientBrush> gradient;
    if (!backend_.check_device_result(ctx_->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(x0, y0), D2D1::Point2F(x1, y1)),
            collection.Get(), &gradient))) {
        return;
    }

    const float rad = radius > 0.0f ? radius : 0.0f;
    ctx_->FillRoundedRectangle(D2D1::RoundedRect(to_d2d(r), rad, rad), gradient.Get());
}

void D2DSurface::fill_ellipse(const RectF& r, Color c) {
    if (ctx_ == nullptr || !set_brush(c)) return;
    const D2D1_ELLIPSE ellipse = D2D1::Ellipse(
        D2D1::Point2F(r.x + r.w * 0.5f, r.y + r.h * 0.5f), r.w * 0.5f, r.h * 0.5f);
    ctx_->FillEllipse(ellipse, brush_.Get());
}

void D2DSurface::fill_ring_sector(const RectF& r, float r_in, float start_deg, float sweep_deg,
                                  Color c) {
    if (ctx_ == nullptr || c.a == 0 || std::fabs(sweep_deg) <= 1e-4f || !set_brush(c)) return;
    ID2D1Factory1* factory = backend_.factory();
    if (factory == nullptr) return;
    const float rx = r.w * 0.5f;
    const float ry = r.h * 0.5f;
    const float min_r = std::min(rx, ry);
    if (min_r <= 0.0f) return;
    const float clamped_in = std::max(0.0f, r_in);
    if (clamped_in >= min_r - 1e-4f) return;
    const float cx = r.x + rx;
    const float cy = r.y + ry;
    const float ratio = clamped_in > 0.0f ? (clamped_in / min_r) : 0.0f;
    const float irx = rx * ratio;
    const float iry = ry * ratio;

    ComPtr<ID2D1PathGeometry> geom;
    if (FAILED(factory->CreatePathGeometry(&geom))) return;
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(geom->Open(&sink))) return;

    constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
    if (std::fabs(sweep_deg) >= 359.99f) {
        sink->SetFillMode(D2D1_FILL_MODE_ALTERNATE);
        sink->BeginFigure(D2D1::Point2F(cx + rx, cy), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(cx - rx, cy), D2D1::SizeF(rx, ry), 0.0f,
                                      D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
        sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(cx + rx, cy), D2D1::SizeF(rx, ry), 0.0f,
                                      D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        if (clamped_in > 0.0f) {
            sink->BeginFigure(D2D1::Point2F(cx + irx, cy), D2D1_FIGURE_BEGIN_FILLED);
            sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(cx - irx, cy), D2D1::SizeF(irx, iry), 0.0f,
                                          D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
            sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(cx + irx, cy), D2D1::SizeF(irx, iry), 0.0f,
                                          D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        }
    } else {
        const float a0 = start_deg * kDegToRad;
        const float a1 = (start_deg + sweep_deg) * kDegToRad;
        const D2D1_POINT_2F o0 = D2D1::Point2F(cx + rx * std::cos(a0), cy + ry * std::sin(a0));
        const D2D1_POINT_2F o1 = D2D1::Point2F(cx + rx * std::cos(a1), cy + ry * std::sin(a1));
        const D2D1_SWEEP_DIRECTION dir = sweep_deg >= 0.0f ? D2D1_SWEEP_DIRECTION_CLOCKWISE
                                                           : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE;
        const D2D1_SWEEP_DIRECTION rev = sweep_deg >= 0.0f ? D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE
                                                           : D2D1_SWEEP_DIRECTION_CLOCKWISE;
        const D2D1_ARC_SIZE asz = std::fabs(sweep_deg) > 180.0f ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL;
        if (clamped_in <= 0.0f) {
            sink->BeginFigure(D2D1::Point2F(cx, cy), D2D1_FIGURE_BEGIN_FILLED);
            sink->AddLine(o0);
            sink->AddArc(D2D1::ArcSegment(o1, D2D1::SizeF(rx, ry), 0.0f, dir, asz));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        } else {
            const D2D1_POINT_2F i0 = D2D1::Point2F(cx + irx * std::cos(a0), cy + iry * std::sin(a0));
            const D2D1_POINT_2F i1 = D2D1::Point2F(cx + irx * std::cos(a1), cy + iry * std::sin(a1));
            sink->BeginFigure(o0, D2D1_FIGURE_BEGIN_FILLED);
            sink->AddArc(D2D1::ArcSegment(o1, D2D1::SizeF(rx, ry), 0.0f, dir, asz));
            sink->AddLine(i1);
            sink->AddArc(D2D1::ArcSegment(i0, D2D1::SizeF(irx, iry), 0.0f, rev, asz));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        }
    }
    if (SUCCEEDED(sink->Close())) {
        ctx_->FillGeometry(geom.Get(), brush_.Get());
    }
}

/// 填充多边形：D2D 的 FillGeometry 需要一个几何对象，所以过一遍工厂建路径。
/// （和圆角裁剪那条路一样，工厂在 D2DBackend 上，这里只是借用。）
void D2DSurface::fill_polygon(const PointF* points, int count, Color c) {
    if (ctx_ == nullptr || points == nullptr || count < 3 || !set_brush(c)) return;
    ID2D1Factory1* factory = backend_.factory();
    if (factory == nullptr) return;

    ComPtr<ID2D1PathGeometry> geometry;
    if (FAILED(factory->CreatePathGeometry(&geometry))) return;
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(geometry->Open(&sink))) return;

    sink->BeginFigure(D2D1::Point2F(points[0].x, points[0].y), D2D1_FIGURE_BEGIN_FILLED);
    for (int i = 1; i < count; ++i) {
        sink->AddLine(D2D1::Point2F(points[i].x, points[i].y));
    }
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    if (FAILED(sink->Close())) return;

    ctx_->FillGeometry(geometry.Get(), brush_.Get());
}

namespace {
ComPtr<ID2D1PathGeometry> build_d2d_path(ID2D1Factory1* factory, const PathCmd* cmds,
                                         int32_t count, FillRule rule, bool filled) {
    if (factory == nullptr || cmds == nullptr || count <= 0) return {};
    ComPtr<ID2D1PathGeometry> geom;
    if (FAILED(factory->CreatePathGeometry(&geom))) return {};
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(geom->Open(&sink))) return {};

    sink->SetFillMode(rule == FillRule::EvenOdd ? D2D1_FILL_MODE_ALTERNATE
                                                : D2D1_FILL_MODE_WINDING);
    const D2D1_FIGURE_BEGIN fig_begin =
        filled ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW;
    bool in_figure = false;
    auto ensure_figure = [&](D2D1_POINT_2F pt) {
        if (!in_figure) {
            sink->BeginFigure(pt, fig_begin);
            in_figure = true;
        }
    };

    constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
    for (int32_t i = 0; i < count; ++i) {
        const PathCmd& cmd = cmds[i];
        switch (static_cast<PathOp>(cmd.op)) {
            case PathOp::MoveTo:
                if (in_figure) sink->EndFigure(D2D1_FIGURE_END_OPEN);
                sink->BeginFigure(D2D1::Point2F(cmd.x0, cmd.y0), fig_begin);
                in_figure = true;
                break;
            case PathOp::LineTo:
                ensure_figure(D2D1::Point2F(0.0f, 0.0f));
                sink->AddLine(D2D1::Point2F(cmd.x0, cmd.y0));
                break;
            case PathOp::QuadTo:
                ensure_figure(D2D1::Point2F(0.0f, 0.0f));
                sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
                    D2D1::Point2F(cmd.x0, cmd.y0), D2D1::Point2F(cmd.x1, cmd.y1)));
                break;
            case PathOp::CubicTo:
                ensure_figure(D2D1::Point2F(0.0f, 0.0f));
                sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(cmd.x0, cmd.y0),
                                                    D2D1::Point2F(cmd.x1, cmd.y1),
                                                    D2D1::Point2F(cmd.x2, cmd.y2)));
                break;
            case PathOp::ArcTo: {
                if (cmd.x1 <= 0.0f || cmd.y1 <= 0.0f || std::fabs(cmd.y2) <= 1e-4f) break;
                const float rx = cmd.x1 * 0.5f;
                const float ry = cmd.y1 * 0.5f;
                const float cx = cmd.x0 + rx;
                const float cy = cmd.y0 + ry;
                const float a0 = cmd.x2 * kDegToRad;
                const D2D1_POINT_2F p0 = D2D1::Point2F(cx + rx * std::cos(a0), cy + ry * std::sin(a0));
                if (!in_figure) {
                    sink->BeginFigure(p0, fig_begin);
                    in_figure = true;
                } else {
                    sink->AddLine(p0);
                }
                const float sweep = std::clamp(cmd.y2, -359.99f, 359.99f);
                const float a1 = (cmd.x2 + sweep) * kDegToRad;
                const D2D1_POINT_2F p1 = D2D1::Point2F(cx + rx * std::cos(a1), cy + ry * std::sin(a1));
                const D2D1_SWEEP_DIRECTION dir = sweep >= 0.0f
                                                     ? D2D1_SWEEP_DIRECTION_CLOCKWISE
                                                     : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE;
                const D2D1_ARC_SIZE asz =
                    std::fabs(sweep) > 180.0f ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL;
                sink->AddArc(D2D1::ArcSegment(p1, D2D1::SizeF(rx, ry), 0.0f, dir, asz));
                break;
            }
            case PathOp::Close:
                if (in_figure) {
                    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                    in_figure = false;
                }
                break;
        }
    }
    if (in_figure) sink->EndFigure(D2D1_FIGURE_END_OPEN);
    if (FAILED(sink->Close())) return {};
    return geom;
}
} // namespace

void D2DSurface::fill_path(const PathCmd* cmds, int32_t count, Color c, FillRule rule) {
    if (ctx_ == nullptr || c.a == 0 || !set_brush(c)) return;
    ComPtr<ID2D1PathGeometry> geom = build_d2d_path(backend_.factory(), cmds, count, rule, true);
    if (!geom) return;
    ctx_->FillGeometry(geom.Get(), brush_.Get());
}

void D2DSurface::stroke_path(const PathCmd* cmds, int32_t count, Color c,
                             const PathStrokeStyle& style) {
    if (ctx_ == nullptr || c.a == 0 || !set_brush(c)) return;
    if (style.trim_enable && !style.trim_inverted &&
        std::clamp(style.trim_end, 0.0f, 1.0f) <= std::clamp(style.trim_start, 0.0f, 1.0f) + 1e-6f) {
        return;
    }
    ComPtr<ID2D1PathGeometry> geom =
        build_d2d_path(backend_.factory(), cmds, count, FillRule::Winding, false);
    if (!geom) return;

    const float sw = style.width > 0.0f ? style.width : 1.0f;
    D2D1_STROKE_STYLE_PROPERTIES props{};
    const D2D1_CAP_STYLE cap = style.cap == StrokeCap::Round    ? D2D1_CAP_STYLE_ROUND
                               : style.cap == StrokeCap::Square ? D2D1_CAP_STYLE_SQUARE
                                                                : D2D1_CAP_STYLE_FLAT;
    props.startCap = cap;
    props.endCap = cap;
    props.dashCap = cap;
    props.lineJoin = style.join == StrokeJoin::Round   ? D2D1_LINE_JOIN_ROUND
                     : style.join == StrokeJoin::Bevel ? D2D1_LINE_JOIN_BEVEL
                                                       : D2D1_LINE_JOIN_MITER;
    props.miterLimit = style.miter_limit > 0.0f ? style.miter_limit : 4.0f;

    std::vector<FLOAT> dashes;
    if (style.dash_intervals != nullptr && style.dash_count >= 2) {
        const int32_t n = style.dash_count & ~1;
        dashes.reserve(static_cast<size_t>(n));
        for (int32_t i = 0; i < n; ++i) {
            dashes.push_back(std::max(0.0f, style.dash_intervals[i]) / sw);
        }
        props.dashStyle = D2D1_DASH_STYLE_CUSTOM;
        props.dashOffset = style.dash_phase / sw;
    } else {
        props.dashStyle = D2D1_DASH_STYLE_SOLID;
    }

    ComPtr<ID2D1StrokeStyle> stroke_style;
    (void)backend_.factory()->CreateStrokeStyle(
        props, dashes.empty() ? nullptr : dashes.data(), static_cast<UINT32>(dashes.size()),
        &stroke_style);

    // 路径截取（Trim）：按总弧长采样 [trim_start, trim_end] 子曲线
    ComPtr<ID2D1PathGeometry> draw_geom = geom;
    if (style.trim_enable) {
        FLOAT total_len = 0.0f;
        if (SUCCEEDED(geom->ComputeLength(nullptr, &total_len)) && total_len > 0.5f) {
            const float t0 = std::clamp(style.trim_start, 0.0f, 1.0f);
            const float t1 = std::clamp(style.trim_end, 0.0f, 1.0f);
            auto append_range = [&](ID2D1GeometrySink* sink, float a, float b) {
                if (b <= a + 1e-5f) return;
                const float d0 = a * total_len;
                const float d1 = b * total_len;
                const int steps = std::clamp(static_cast<int>(std::ceil((d1 - d0) / 2.5f)), 2, 1024);
                D2D1_POINT_2F pt{}, tan{};
                if (FAILED(geom->ComputePointAtLength(d0, nullptr, &pt, &tan))) return;
                sink->BeginFigure(pt, D2D1_FIGURE_BEGIN_HOLLOW);
                for (int i = 1; i <= steps; ++i) {
                    const float dist = d0 + (d1 - d0) * (static_cast<float>(i) / static_cast<float>(steps));
                    if (SUCCEEDED(geom->ComputePointAtLength(dist, nullptr, &pt, &tan))) {
                        sink->AddLine(pt);
                    }
                }
                sink->EndFigure(D2D1_FIGURE_END_OPEN);
            };
            ComPtr<ID2D1PathGeometry> trimmed;
            ComPtr<ID2D1GeometrySink> sink;
            if (SUCCEEDED(backend_.factory()->CreatePathGeometry(&trimmed)) &&
                SUCCEEDED(trimmed->Open(&sink))) {
                if (!style.trim_inverted) {
                    append_range(sink.Get(), std::min(t0, t1), std::max(t0, t1));
                } else {
                    append_range(sink.Get(), 0.0f, std::min(t0, t1));
                    append_range(sink.Get(), std::max(t0, t1), 1.0f);
                }
                if (SUCCEEDED(sink->Close())) draw_geom = std::move(trimmed);
            }
        }
    }

    // 柔和霓虹外辉光（多层递增半透明描边叠加）
    if (style.glow_sigma > 0.25f) {
        const float g = style.glow_sigma;
        const float widths[3] = {sw + g * 2.2f, sw + g * 1.25f, sw + g * 0.55f};
        const float alphas[3] = {0.14f, 0.24f, 0.36f};
        for (int pass = 0; pass < 3; ++pass) {
            Color gc = c;
            gc.a = static_cast<uint8_t>(std::clamp(static_cast<float>(c.a) * alphas[pass], 1.0f, 255.0f));
            if (set_brush(gc)) {
                ctx_->DrawGeometry(draw_geom.Get(), brush_.Get(), widths[pass], stroke_style.Get());
            }
        }
        if (!set_brush(c)) return;
    }

    ctx_->DrawGeometry(draw_geom.Get(), brush_.Get(), sw, stroke_style.Get());
}

void D2DSurface::push_clip_path(const PathCmd* cmds, int32_t count, FillRule rule) {
    if (ctx_ == nullptr || backend_.factory() == nullptr || clip_depth_ >= kMaxClipDepth) return;
    ComPtr<ID2D1PathGeometry> geom = build_d2d_path(backend_.factory(), cmds, count, rule, true);
    if (!geom) return;
    D2D1_LAYER_PARAMETERS1 params = D2D1::LayerParameters1(
        D2D1::InfiniteRect(), geom.Get(), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    params.layerOptions = D2D1_LAYER_OPTIONS1_INITIALIZE_FROM_BACKGROUND;
    D2D1_MATRIX_3X2_F xf{};
    ctx_->GetTransform(&xf);
    ctx_->PushLayer(params, nullptr);
    clip_kinds_[clip_depth_] = 1;
    clip_geoms_[clip_depth_] = std::move(geom);
    clip_rects_[clip_depth_] = D2D1::InfiniteRect();
    clip_xfs_[clip_depth_] = xf;
    clip_opacities_[clip_depth_] = 1.0f;
    ++clip_depth_;
}

/// 轴对齐裁剪仅支持矩形，圆角裁剪需使用几何蒙版。
void D2DSurface::push_clip_rect(const RectF& r) {
    if (ctx_ == nullptr) return;
    if (clip_depth_ >= kMaxClipDepth) return;
    D2D1_MATRIX_3X2_F xf{};
    ctx_->GetTransform(&xf);
    const D2D1_RECT_F dr = to_d2d(r);
    ctx_->PushAxisAlignedClip(dr, D2D1_ANTIALIAS_MODE_ALIASED);
    clip_kinds_[clip_depth_] = 0;
    clip_rects_[clip_depth_] = dr;
    clip_xfs_[clip_depth_] = xf;
    clip_opacities_[clip_depth_] = 1.0f;
    ++clip_depth_;
}

void D2DSurface::push_clip_round_rect(const RectF& r, float radius) {
    if (ctx_ == nullptr || backend_.factory() == nullptr) return;
    if (clip_depth_ >= kMaxClipDepth) return;
    const float rad = radius > 0.0f ? radius : 0.0f;
    ComPtr<ID2D1RoundedRectangleGeometry> geometry;
    if (FAILED(backend_.factory()->CreateRoundedRectangleGeometry(
            D2D1::RoundedRect(to_d2d(r), rad, rad), &geometry))) {
        return;
    }
    D2D1_LAYER_PARAMETERS1 params = D2D1::LayerParameters1(
        D2D1::InfiniteRect(), geometry.Get(), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    params.layerOptions = D2D1_LAYER_OPTIONS1_INITIALIZE_FROM_BACKGROUND;
    D2D1_MATRIX_3X2_F xf{};
    ctx_->GetTransform(&xf);
    ctx_->PushLayer(params, nullptr);
    clip_kinds_[clip_depth_] = 1;
    clip_geoms_[clip_depth_] = std::move(geometry);
    clip_rects_[clip_depth_] = D2D1::InfiniteRect();
    clip_xfs_[clip_depth_] = xf;
    clip_opacities_[clip_depth_] = 1.0f;
    ++clip_depth_;
}

void D2DSurface::pop_clip() {
    if (ctx_ == nullptr || clip_depth_ <= 0) return;
    --clip_depth_;
    const uint8_t kind = clip_kinds_[clip_depth_];
    if (kind == 2 && !filter_stack_.empty()) {
        // 结束离屏滤镜 CommandList，应用 Direct2D 1.1 GPU Effect 链后合成回父上下文
        (void)ctx_->EndDraw();
        auto entry = std::move(filter_stack_.back());
        filter_stack_.pop_back();
        if (entry.cmd_list) (void)entry.cmd_list->Close();
        ctx_ = std::move(entry.prev_ctx);
        brush_ = std::move(entry.prev_brush);

        if (ctx_ && entry.cmd_list) {
            ComPtr<ID2D1Effect> blur_fx;
            ComPtr<ID2D1Effect> cm_fx;
            ComPtr<ID2D1Effect> shadow_fx;
            ID2D1Image* cur = entry.cmd_list.Get();

            if ((entry.filter.flags & kFilterBlur) != 0 && entry.filter.blur_sigma_x > 0.01f) {
                if (SUCCEEDED(ctx_->CreateEffect(kClsidD2DGaussianBlur, &blur_fx))) {
                    blur_fx->SetInput(0, cur);
                    const float sigma = std::max(0.0f, entry.filter.blur_sigma_x * scale_);
                    (void)blur_fx->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION, sigma);
                    (void)blur_fx->SetValue(D2D1_GAUSSIANBLUR_PROP_BORDER_MODE, D2D1_BORDER_MODE_SOFT);
                    blur_fx->GetOutput(&cur);
                }
            }
            if ((entry.filter.flags & kFilterColorMatrix) != 0) {
                if (SUCCEEDED(ctx_->CreateEffect(kClsidD2DColorMatrix, &cm_fx))) {
                    cm_fx->SetInput(0, cur);
                    const float* s = entry.filter.color_matrix;
                    // Skia 4x5 行优先矩阵转置为 D2D 5x4 列主矩阵（row 4 为偏移）
                    D2D1_MATRIX_5X4_F m{};
                    m._11 = s[0];  m._12 = s[5];  m._13 = s[10]; m._14 = s[15];
                    m._21 = s[1];  m._22 = s[6];  m._23 = s[11]; m._24 = s[16];
                    m._31 = s[2];  m._32 = s[7];  m._33 = s[12]; m._34 = s[17];
                    m._41 = s[3];  m._42 = s[8];  m._43 = s[13]; m._44 = s[18];
                    m._51 = s[4];  m._52 = s[9];  m._53 = s[14]; m._54 = s[19];
                    (void)cm_fx->SetValue(D2D1_COLORMATRIX_PROP_COLOR_MATRIX, m);
                    (void)cm_fx->SetValue(D2D1_COLORMATRIX_PROP_ALPHA_MODE, D2D1_COLORMATRIX_ALPHA_MODE_STRAIGHT);
                    (void)cm_fx->SetValue(D2D1_COLORMATRIX_PROP_CLAMP_OUTPUT, TRUE);
                    cm_fx->GetOutput(&cur);
                }
            }

            D2D1_MATRIX_3X2_F cur_xf{};
            ctx_->GetTransform(&cur_xf);
            // CommandList 已记录原始 scale_/平移，合成时设回单位矩阵对齐物理像素
            ctx_->SetTransform(D2D1::Matrix3x2F::Identity());

            const bool shadow_only = (entry.filter.flags & kFilterDropShadowOnly) != 0;
            const bool has_shadow = shadow_only || (entry.filter.flags & kFilterDropShadow) != 0;
            if (has_shadow && SUCCEEDED(ctx_->CreateEffect(kClsidD2DShadow, &shadow_fx))) {
                shadow_fx->SetInput(0, cur);
                (void)shadow_fx->SetValue(D2D1_SHADOW_PROP_BLUR_STANDARD_DEVIATION,
                                          std::max(0.0f, entry.filter.shadow_sigma_x * scale_));
                (void)shadow_fx->SetValue(D2D1_SHADOW_PROP_COLOR, to_d2d(entry.filter.shadow_color));
                ctx_->DrawImage(shadow_fx.Get(),
                                D2D1::Point2F(entry.filter.shadow_dx * scale_, entry.filter.shadow_dy * scale_),
                                D2D1_INTERPOLATION_MODE_LINEAR, D2D1_COMPOSITE_MODE_SOURCE_OVER);
            }
            if (!shadow_only) {
                ctx_->DrawImage(cur, D2D1::Point2F(0.0f, 0.0f),
                                D2D1_INTERPOLATION_MODE_LINEAR, D2D1_COMPOSITE_MODE_SOURCE_OVER);
            }
            ctx_->SetTransform(cur_xf);
        }
    } else if (kind == 1) {
        ctx_->PopLayer();
        clip_geoms_[clip_depth_].Reset();
    } else {
        ctx_->PopAxisAlignedClip();
    }
    clip_kinds_[clip_depth_] = 0;
}

/// 径向渐变椭圆：软边涟漪 / 发光（内圈实、外圈透明）
void D2DSurface::fill_ellipse_gradient(const RectF& r, Color inner, Color outer) {
    if (ctx_ == nullptr) return;
    const D2D1_POINT_2F center = D2D1::Point2F(r.x + r.w * 0.5f, r.y + r.h * 0.5f);

    D2D1_GRADIENT_STOP stops[2]{};
    stops[0].position = 0.0f;
    stops[0].color = to_d2d(inner);
    stops[1].position = 1.0f;
    stops[1].color = to_d2d(outer);

    ComPtr<ID2D1GradientStopCollection> collection;
    if (!backend_.check_device_result(ctx_->CreateGradientStopCollection(stops, 2, &collection))) return;

    ComPtr<ID2D1RadialGradientBrush> gradient;
    const D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES props = D2D1::RadialGradientBrushProperties(
        center, D2D1::Point2F(0.0f, 0.0f), r.w * 0.5f, r.h * 0.5f);
    if (!backend_.check_device_result(ctx_->CreateRadialGradientBrush(props, collection.Get(), &gradient))) return;

    ctx_->FillEllipse(D2D1::Ellipse(center, r.w * 0.5f, r.h * 0.5f), gradient.Get());
}

SizeF D2DSurface::measure_text(const TextRun& run, float max_width) {
    IDWriteTextLayout* layout = backend_.text_layout(run, max_width);
    if (layout == nullptr) return SizeF{};
    DWRITE_TEXT_METRICS metrics{};
    if (FAILED(layout->GetMetrics(&metrics))) return SizeF{};
    // 使用包含行尾空白的推进宽度。width 会忽略尾随空格，导致光标位置和文本测量不一致。
    return SizeF{metrics.widthIncludingTrailingWhitespace, metrics.height};
}

// GetMetrics reads the cached layout in one call, including trailing spaces
// and mixed-direction runs. A hit-test fragment can cover only part of a line.
TextLineMetrics D2DSurface::measure_text_lines(const TextRun& run, float max_width) {
    auto* layout = backend_.text_layout(run, max_width);
    DWRITE_TEXT_METRICS metrics{};
    if (!layout || FAILED(layout->GetMetrics(&metrics))) return {0, 0.0f};
    return {static_cast<int32_t>(metrics.lineCount), metrics.widthIncludingTrailingWhitespace};
}

std::vector<int32_t> D2DSurface::text_line_starts(const TextRun& run, float max_width) {
    std::vector<int32_t> out;
    if (run.text == nullptr) return out;
    IDWriteTextLayout* layout = backend_.text_layout(run, max_width);
    if (layout == nullptr) return out;
    DWRITE_TEXT_METRICS tm{};
    if (FAILED(layout->GetMetrics(&tm)) || tm.lineCount == 0) return out;
    std::vector<DWRITE_LINE_METRICS> lm(tm.lineCount);
    UINT32 actual = 0;
    if (FAILED(layout->GetLineMetrics(lm.data(), tm.lineCount, &actual)) || actual == 0) return out;
    std::vector<size_t> starts;
    starts.reserve(actual);
    size_t u16 = 0;
    for (UINT32 i = 0; i < actual; ++i) {
        starts.push_back(u16);
        u16 += static_cast<size_t>(lm[i].length);
    }
    return alg::utf16_starts_to_utf8_offsets(run.text->utf8(), starts);
}

void D2DSurface::draw_text(const TextRun& run, const RectF& rect, Color c, HAlign h, VAlign v) {
    if (ctx_ == nullptr || !set_brush(c)) return;
    IDWriteTextLayout* layout = backend_.text_layout(run, rect.w);
    if (layout == nullptr) return;

    DWRITE_TEXT_METRICS metrics{};
    if (FAILED(layout->GetMetrics(&metrics))) return;

    float x = rect.x;
    float y = rect.y;
    switch (h) {
        case HAlign::Center: x += (rect.w - metrics.width) * 0.5f; break;
        case HAlign::Right:  x += rect.w - metrics.width; break;
        case HAlign::Left:   break;
    }
    switch (v) {
        case VAlign::Middle: y += (rect.h - metrics.height) * 0.5f; break;
        case VAlign::Bottom: y += rect.h - metrics.height; break;
        case VAlign::Top:    break;
    }

    // 整数像素对齐，避免 1px 中文横画落在小数扫描线上发虚；经典点阵宋体在 1x DPI 下启用 GDI 点阵渲染
    const D2D1_POINT_2F origin{std::floor(x + 0.5f), std::floor(y + 0.5f)};
    const bool use_gdi_bitmap =
        scale_ <= 1.05f && run.style != nullptr &&
        is_classic_bitmap_cjk_font(run.style->font_family_utf8, run.style->size);
    if (use_gdi_bitmap) {
        ctx_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_ALIASED);
        if (auto* rp = backend_.gdi_aliased_params()) ctx_->SetTextRenderingParams(rp);
    }
    ctx_->DrawTextLayout(origin, layout, brush_.Get(), D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
    if (use_gdi_bitmap) {
        ctx_->SetTextRenderingParams(nullptr);
        ctx_->SetTextAntialiasMode(offscreen_ ? D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE
                                              : D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    }
}

void D2DSurface::push_translation(float x, float y) {
    if (ctx_ == nullptr) return;
    D2D1_MATRIX_3X2_F cur{};
    ctx_->GetTransform(&cur);
    transform_stack_.push_back(cur);
    ctx_->SetTransform(D2D1::Matrix3x2F::Translation(x, y) * cur);
}

void D2DSurface::pop_translation() {
    if (ctx_ == nullptr || transform_stack_.empty()) return;
    const D2D1_MATRIX_3X2_F prev = transform_stack_.back();
    transform_stack_.pop_back();
    ctx_->SetTransform(prev);
}

void D2DSurface::push_rotation(float angle_deg, float cx, float cy) {
    if (ctx_ == nullptr) return;
    D2D1_MATRIX_3X2_F cur{};
    ctx_->GetTransform(&cur);
    transform_stack_.push_back(cur);
    ctx_->SetTransform(D2D1::Matrix3x2F::Rotation(angle_deg, D2D1::Point2F(cx, cy)) * cur);
}

void D2DSurface::pop_rotation() {
    pop_translation();
}

void D2DSurface::push_scale(float sx, float sy, float cx, float cy) {
    if (ctx_ == nullptr) return;
    D2D1_MATRIX_3X2_F cur{};
    ctx_->GetTransform(&cur);
    transform_stack_.push_back(cur);
    ctx_->SetTransform(D2D1::Matrix3x2F::Scale(sx, sy, D2D1::Point2F(cx, cy)) * cur);
}

void D2DSurface::pop_scale() {
    pop_translation();
}

void D2DSurface::push_skew(float skew_x, float skew_y, float cx, float cy) {
    if (ctx_ == nullptr) return;
    constexpr float kRadToDeg = 180.0f / 3.14159265358979323846f;
    D2D1_MATRIX_3X2_F cur{};
    ctx_->GetTransform(&cur);
    transform_stack_.push_back(cur);
    ctx_->SetTransform(D2D1::Matrix3x2F::Skew(std::atan(skew_x) * kRadToDeg,
                                              std::atan(skew_y) * kRadToDeg,
                                              D2D1::Point2F(cx, cy)) *
                       cur);
}

void D2DSurface::pop_skew() {
    pop_translation();
}

void D2DSurface::push_perspective_3d(const Transform3D& desc) {
    if (ctx_ == nullptr) return;
    constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
    // D2D 仅原生支持 3x2 仿射矩阵：按 3D 旋转投影压扁比例 + Z 旋转 + 平移做优雅近似
    const float sx = std::cos(desc.rotate_y_deg * kDegToRad);
    const float sy = std::cos(desc.rotate_x_deg * kDegToRad);
    D2D1_MATRIX_3X2_F cur{};
    ctx_->GetTransform(&cur);
    transform_stack_.push_back(cur);
    const D2D1_POINT_2F center = D2D1::Point2F(desc.cx, desc.cy);
    const D2D1::Matrix3x2F m = D2D1::Matrix3x2F::Scale(sx, sy, center) *
                               D2D1::Matrix3x2F::Rotation(desc.rotate_z_deg, center) *
                               D2D1::Matrix3x2F::Translation(desc.translate_x, desc.translate_y);
    ctx_->SetTransform(m * cur);
}

void D2DSurface::push_matrix_44(const float row_major_16[16]) {
    if (ctx_ == nullptr) return;
    D2D1_MATRIX_3X2_F cur{};
    ctx_->GetTransform(&cur);
    transform_stack_.push_back(cur);
    if (row_major_16 != nullptr) {
        const D2D1_MATRIX_3X2_F m = D2D1::Matrix3x2F(
            row_major_16[0], row_major_16[4], row_major_16[1], row_major_16[5],
            row_major_16[3], row_major_16[7]);
        ctx_->SetTransform(m * cur);
    }
}

void D2DSurface::pop_transform() {
    pop_translation();
}

void D2DSurface::push_opacity(float alpha, const RectF* bounds) {
    if (ctx_ == nullptr || clip_depth_ >= kMaxClipDepth) return;
    const D2D1_RECT_F b = bounds != nullptr ? to_d2d(*bounds) : D2D1::InfiniteRect();
    const float a = std::clamp(alpha, 0.0f, 1.0f);
    D2D1_LAYER_PARAMETERS1 params = D2D1::LayerParameters1(
        b, nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1::IdentityMatrix(), a);
    params.layerOptions = D2D1_LAYER_OPTIONS1_INITIALIZE_FROM_BACKGROUND;
    D2D1_MATRIX_3X2_F xf{};
    ctx_->GetTransform(&xf);
    ctx_->PushLayer(params, nullptr);
    clip_kinds_[clip_depth_] = 1;
    clip_geoms_[clip_depth_].Reset();
    clip_rects_[clip_depth_] = b;
    clip_xfs_[clip_depth_] = xf;
    clip_opacities_[clip_depth_] = a;
    ++clip_depth_;
}

void D2DSurface::push_filter_layer(const RectF* bounds, const LayerFilterStyle& filter) {
    if (ctx_ == nullptr || clip_depth_ >= kMaxClipDepth) return;
    const bool is_backdrop = (filter.flags & kFilterBackdrop) != 0;

    if (is_backdrop) {
        // Backdrop 实时毛玻璃：临时落盘外层裁剪/图层到 target_，抓取实时像素经 GPU 高斯模糊回贴至当前裁剪区
        if (target_ && filter_stack_.empty() && width_ > 0 && height_ > 0) {
            D2D1_MATRIX_3X2_F cur_xf{};
            ctx_->GetTransform(&cur_xf);

            // 1) 自顶向下临时弹出当前上下文中的裁剪/图层，将既有画面合成到 target_
            const int saved_depth = clip_depth_;
            for (int i = saved_depth - 1; i >= 0; --i) {
                if (clip_kinds_[i] == 1) ctx_->PopLayer();
                else if (clip_kinds_[i] == 0) ctx_->PopAxisAlignedClip();
            }
            (void)ctx_->Flush();

            // 2) 抓取实时背景到可读取位图 backdrop_bmp_
            if (!backdrop_bmp_ || backdrop_w_ != width_ || backdrop_h_ != height_) {
                backdrop_bmp_.Reset();
                const D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
                    D2D1_BITMAP_OPTIONS_NONE,
                    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
                    96.0f, 96.0f);
                if (SUCCEEDED(ctx_->CreateBitmap(D2D1::SizeU(static_cast<UINT32>(width_), static_cast<UINT32>(height_)),
                                                 nullptr, 0, bp, &backdrop_bmp_))) {
                    backdrop_w_ = width_;
                    backdrop_h_ = height_;
                }
            }
            const bool captured = backdrop_bmp_ &&
                                  SUCCEEDED(backdrop_bmp_->CopyFromBitmap(nullptr, target_.Get(), nullptr));

            // 3) 自底向上还原全部裁剪/图层（INITIALIZE_FROM_BACKGROUND 完整保留背景像素）
            for (int i = 0; i < saved_depth; ++i) {
                ctx_->SetTransform(clip_xfs_[i]);
                if (clip_kinds_[i] == 1) {
                    D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1(
                        clip_rects_[i], clip_geoms_[i].Get(), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                        D2D1::IdentityMatrix(), clip_opacities_[i]);
                    lp.layerOptions = D2D1_LAYER_OPTIONS1_INITIALIZE_FROM_BACKGROUND;
                    ctx_->PushLayer(lp, nullptr);
                } else if (clip_kinds_[i] == 0) {
                    ctx_->PushAxisAlignedClip(clip_rects_[i], D2D1_ANTIALIAS_MODE_ALIASED);
                }
            }

            // 4) 在已恢复的圆角裁剪内绘制 GPU 实时高斯模糊背景
            if (captured && (filter.flags & kFilterBlur) != 0 && filter.blur_sigma_x > 0.01f) {
                ComPtr<ID2D1Effect> blur_fx;
                if (SUCCEEDED(ctx_->CreateEffect(kClsidD2DGaussianBlur, &blur_fx))) {
                    blur_fx->SetInput(0, backdrop_bmp_.Get());
                    (void)blur_fx->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION,
                                            std::max(0.0f, filter.blur_sigma_x * scale_));
                    (void)blur_fx->SetValue(D2D1_GAUSSIANBLUR_PROP_BORDER_MODE, D2D1_BORDER_MODE_HARD);
                    ctx_->SetTransform(D2D1::Matrix3x2F::Identity());
                    ctx_->DrawImage(blur_fx.Get(), D2D1::Point2F(0.0f, 0.0f),
                                    D2D1_INTERPOLATION_MODE_LINEAR, D2D1_COMPOSITE_MODE_SOURCE_OVER);
                }
            }
            ctx_->SetTransform(cur_xf);
        }
        const float alpha = (filter.flags & kFilterOpacity) != 0 ? filter.opacity : 1.0f;
        push_opacity(alpha, bounds);
        return;
    }

    // 离屏滤镜图层（Gooey 液态融合 / 高斯模糊 / 投影）：切入独立 CommandList 上下文录制
    const bool need_fx = (filter.flags & (kFilterBlur | kFilterColorMatrix |
                                          kFilterDropShadow | kFilterDropShadowOnly)) != 0;
    if (need_fx && backend_.device()) {
        ComPtr<ID2D1DeviceContext> fctx;
        ComPtr<ID2D1CommandList> cmd_list;
        if (SUCCEEDED(backend_.device()->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &fctx)) &&
            SUCCEEDED(fctx->CreateCommandList(&cmd_list))) {
            D2D1_MATRIX_3X2_F cur_xf{};
            ctx_->GetTransform(&cur_xf);
            fctx->SetDpi(96.0f, 96.0f);
            fctx->SetTarget(cmd_list.Get());
            fctx->BeginDraw();
            fctx->SetTransform(cur_xf);

            FilterLayerEntry entry{};
            entry.prev_ctx = std::move(ctx_);
            entry.prev_brush = std::move(brush_);
            entry.cmd_list = std::move(cmd_list);
            entry.filter = filter;
            entry.saved_xf = cur_xf;
            filter_stack_.push_back(std::move(entry));

            ctx_ = std::move(fctx);
            brush_.Reset();
            clip_kinds_[clip_depth_] = 2;
            ++clip_depth_;
            return;
        }
    }

    const float alpha = (filter.flags & kFilterOpacity) != 0 ? filter.opacity : 1.0f;
    push_opacity(alpha, bounds);
}

void D2DSurface::pop_layer() {
    pop_clip();
}

void D2DSurface::stroke_round_rect_gradient(const RectF& r, float radius, float width,
                                            const float* positions, const Color* colors,
                                            int32_t n_stops, float angle_deg, float glow_sigma) {
    if (ctx_ == nullptr || empty(r) || colors == nullptr || n_stops < 2) return;
    const float sw = width > 0.0f ? width : 1.0f;
    const float half = sw * 0.5f;
    const RectF sr{r.x + half, r.y + half, std::max(0.0f, r.w - sw), std::max(0.0f, r.h - sw)};
    if (empty(sr)) return;
    const float rad = std::max(0.0f, radius - half);
    const float a_rad = (angle_deg - 90.0f) * 0.01745329252f;
    const float cx = sr.x + sr.w * 0.5f, cy = sr.y + sr.h * 0.5f;
    const float dx = std::cos(a_rad) * sr.w * 0.5f;
    const float dy = std::sin(a_rad) * sr.h * 0.5f;

    std::vector<D2D1_GRADIENT_STOP> stops(static_cast<size_t>(n_stops));
    for (int32_t i = 0; i < n_stops; ++i) {
        stops[static_cast<size_t>(i)].position = positions ? positions[i] : static_cast<float>(i) / static_cast<float>(n_stops - 1);
        stops[static_cast<size_t>(i)].color = to_d2d(colors[i]);
    }
    ComPtr<ID2D1GradientStopCollection> coll;
    ComPtr<ID2D1LinearGradientBrush> gb;
    if (!backend_.check_device_result(ctx_->CreateGradientStopCollection(stops.data(), static_cast<UINT32>(n_stops), &coll)) ||
        !backend_.check_device_result(ctx_->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(cx - dx, cy - dy), D2D1::Point2F(cx + dx, cy + dy)),
            coll.Get(), &gb))) {
        return;
    }
    const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(to_d2d(sr), rad, rad);
    if (glow_sigma > 0.25f) {
        gb->SetOpacity(0.22f);
        ctx_->DrawRoundedRectangle(rr, gb.Get(), sw + glow_sigma * 1.8f);
        gb->SetOpacity(0.38f);
        ctx_->DrawRoundedRectangle(rr, gb.Get(), sw + glow_sigma * 0.8f);
        gb->SetOpacity(1.0f);
    }
    ctx_->DrawRoundedRectangle(rr, gb.Get(), sw);
}

void D2DSurface::stroke_round_rect_sweep(const RectF& r, float radius, float width,
                                         const float* positions, const Color* colors,
                                         int32_t n_stops, float angle_deg, float glow_sigma) {
    if (ctx_ == nullptr || empty(r) || colors == nullptr || n_stops < 2) return;
    const float sw = width > 0.0f ? width : 1.0f;
    const float half = sw * 0.5f;
    const RectF sr{r.x + half, r.y + half, std::max(0.0f, r.w - sw), std::max(0.0f, r.h - sw)};
    if (empty(sr)) return;
    const float rad = std::clamp(radius - half, 0.0f, std::min(sr.w, sr.h) * 0.5f);

    // 沿圆角矩形周长均匀采样闭合点列
    constexpr float kPi = 3.14159265358979323846f;
    std::vector<D2D1_POINT_2F> pts;
    pts.reserve(128);
    auto add_line = [&](float x0, float y0, float x1, float y1, int segs) {
        for (int i = 0; i < segs; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(segs);
            pts.push_back(D2D1::Point2F(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t));
        }
    };
    auto add_arc = [&](float cx, float cy, float a0, float a1, int segs) {
        if (rad <= 0.1f) return;
        for (int i = 0; i < segs; ++i) {
            const float a = a0 + (a1 - a0) * (static_cast<float>(i) / static_cast<float>(segs));
            pts.push_back(D2D1::Point2F(cx + std::cos(a) * rad, cy + std::sin(a) * rad));
        }
    };
    const float x0 = sr.x, y0 = sr.y, x1 = sr.x + sr.w, y1 = sr.y + sr.h;
    add_line(x0 + rad, y0, x1 - rad, y0, 20);
    add_arc(x1 - rad, y0 + rad, -kPi * 0.5f, 0.0f, 8);
    add_line(x1, y0 + rad, x1, y1 - rad, 14);
    add_arc(x1 - rad, y1 - rad, 0.0f, kPi * 0.5f, 8);
    add_line(x1 - rad, y1, x0 + rad, y1, 20);
    add_arc(x0 + rad, y1 - rad, kPi * 0.5f, kPi, 8);
    add_line(x0, y1 - rad, x0, y0 + rad, 14);
    add_arc(x0 + rad, y0 + rad, kPi, kPi * 1.5f, 8);
    if (pts.size() < 4) return;

    auto sample_stop = [&](float t) -> Color {
        t = t - std::floor(t);
        for (int32_t i = 0; i < n_stops - 1; ++i) {
            const float p0 = positions ? positions[i] : static_cast<float>(i) / static_cast<float>(n_stops - 1);
            const float p1 = positions ? positions[i + 1] : static_cast<float>(i + 1) / static_cast<float>(n_stops - 1);
            if (t <= p1 || i == n_stops - 2) {
                const float f = (p1 > p0 + 1e-6f) ? std::clamp((t - p0) / (p1 - p0), 0.0f, 1.0f) : 0.0f;
                const auto lerp_u8 = [f](uint8_t a, uint8_t b) {
                    return static_cast<uint8_t>(std::clamp(static_cast<float>(a) + (static_cast<float>(b) - static_cast<float>(a)) * f, 0.0f, 255.0f));
                };
                return Color{lerp_u8(colors[i].r, colors[i + 1].r),
                             lerp_u8(colors[i].g, colors[i + 1].g),
                             lerp_u8(colors[i].b, colors[i + 1].b),
                             lerp_u8(colors[i].a, colors[i + 1].a)};
            }
        }
        return colors[n_stops - 1];
    };

    D2D1_STROKE_STYLE_PROPERTIES sp{};
    sp.startCap = D2D1_CAP_STYLE_ROUND;
    sp.endCap = D2D1_CAP_STYLE_ROUND;
    ComPtr<ID2D1StrokeStyle> round_cap;
    (void)backend_.factory()->CreateStrokeStyle(sp, nullptr, 0, &round_cap);

    const float cx = sr.x + sr.w * 0.5f, cy = sr.y + sr.h * 0.5f;
    const float inv_rx = 2.0f / std::max(1.0f, sr.w);
    const float inv_ry = 2.0f / std::max(1.0f, sr.h);
    const float shift = angle_deg / 360.0f;

    auto draw_ring = [&](float stroke_w, float alpha_mul) {
        const size_t n = pts.size();
        for (size_t i = 0; i < n; ++i) {
            const D2D1_POINT_2F& a = pts[i];
            const D2D1_POINT_2F& b = pts[(i + 1) % n];
            const float mx = (a.x + b.x) * 0.5f - cx;
            const float my = (a.y + b.y) * 0.5f - cy;
            const float ang = std::atan2(my * inv_ry, mx * inv_rx) / (2.0f * kPi);
            Color col = sample_stop(ang - shift);
            col.a = static_cast<uint8_t>(std::clamp(static_cast<float>(col.a) * alpha_mul, 0.0f, 255.0f));
            if (col.a > 0 && set_brush(col)) {
                ctx_->DrawLine(a, b, brush_.Get(), stroke_w, round_cap.Get());
            }
        }
    };

    if (glow_sigma > 0.25f) {
        draw_ring(sw + glow_sigma * 2.1f, 0.16f);
        draw_ring(sw + glow_sigma * 1.0f, 0.30f);
    }
    draw_ring(sw, 1.0f);
}

void D2DSurface::draw_round_rect_shadow(const RectF& r, float radius, float dx, float dy,
                                        float blur_sigma, float spread, Color c) {
    if (ctx_ == nullptr || c.a == 0) return;
    const int rings = blur_sigma > 0.5f ? 4 : 1;
    for (int i = rings; i >= 1; --i) {
        const float t = static_cast<float>(i) / static_cast<float>(rings);
        const float expand = spread + blur_sigma * 1.4f * t;
        const RectF sr{r.x + dx - expand, r.y + dy - expand,
                       r.w + expand * 2.0f, r.h + expand * 2.0f};
        if (empty(sr)) continue;
        Color layer = c;
        layer.a = static_cast<uint8_t>(
            std::clamp(static_cast<float>(c.a) * (1.0f - t * 0.72f) / static_cast<float>(rings),
                       1.0f, 255.0f));
        fill_round_rect(sr, std::max(0.0f, radius + expand), layer);
    }
}

void D2DSurface::draw_edit_line(const TextRun& run, const RectF& rect, Color color) {
    if (ctx_ == nullptr || !set_brush(color)) return;
    IDWriteTextLayout* layout = backend_.text_layout(run, 1.0e6f);
    if (layout == nullptr) return;
    DWRITE_TEXT_METRICS metrics{};
    if (FAILED(layout->GetMetrics(&metrics))) return;
    const float x = std::floor(rect.x + 0.5f);
    const float y = std::floor(rect.y + (rect.h - metrics.height) * 0.5f + 0.5f);
    const bool use_gdi_bitmap =
        scale_ <= 1.05f && run.style != nullptr &&
        is_classic_bitmap_cjk_font(run.style->font_family_utf8, run.style->size);
    if (use_gdi_bitmap) {
        ctx_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_ALIASED);
        if (auto* rp = backend_.gdi_aliased_params()) ctx_->SetTextRenderingParams(rp);
    }
    ctx_->DrawTextLayout(D2D1_POINT_2F{x, y}, layout, brush_.Get(),
                         D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
    if (use_gdi_bitmap) {
        ctx_->SetTextRenderingParams(nullptr);
        ctx_->SetTextAntialiasMode(offscreen_ ? D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE
                                              : D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    }
}

bool D2DSurface::draw_text_weighted(const TextRun& run, const RectF& rect, Color c, HAlign h,
                                    VAlign v, int32_t weight) {
    if (ctx_ == nullptr || !set_brush(c) || run.text == nullptr || run.style == nullptr) {
        draw_text(run, rect, c, h, v);
        return false;
    }
    IDWriteTextLayout* cached = backend_.text_layout(run, rect.w);
    if (cached == nullptr) return false;
    const DWRITE_FONT_WEIGHT w = static_cast<DWRITE_FONT_WEIGHT>(std::clamp(weight, 100, 950));
    const DWRITE_TEXT_RANGE all{0u, static_cast<UINT32>(run.text->utf16_len())};
    cached->SetFontWeight(w, all);
    DWRITE_TEXT_METRICS metrics{};
    if (SUCCEEDED(cached->GetMetrics(&metrics))) {
        float x = rect.x;
        float y = rect.y;
        switch (h) {
            case HAlign::Center: x += (rect.w - metrics.width) * 0.5f; break;
            case HAlign::Right:  x += rect.w - metrics.width; break;
            case HAlign::Left:   break;
        }
        switch (v) {
            case VAlign::Middle: y += (rect.h - metrics.height) * 0.5f; break;
            case VAlign::Bottom: y += rect.h - metrics.height; break;
            case VAlign::Top:    break;
        }
        const bool use_gdi_bitmap =
            scale_ <= 1.05f && w <= DWRITE_FONT_WEIGHT_REGULAR &&
            is_classic_bitmap_cjk_font(run.style->font_family_utf8, run.style->size);
        if (use_gdi_bitmap) {
            ctx_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_ALIASED);
            if (auto* rp = backend_.gdi_aliased_params()) ctx_->SetTextRenderingParams(rp);
        }
        ctx_->DrawTextLayout(D2D1_POINT_2F{std::floor(x + 0.5f), std::floor(y + 0.5f)},
                             cached, brush_.Get(), D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
        if (use_gdi_bitmap) {
            ctx_->SetTextRenderingParams(nullptr);
            ctx_->SetTextAntialiasMode(offscreen_ ? D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE
                                                  : D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
        }
    }
    cached->SetFontWeight(DWRITE_FONT_WEIGHT_REGULAR, all);
    return true;
}

bool D2DSurface::draw_text_effect(const TextRun& run, const RectF& rect, HAlign h, VAlign v,
                                  const TextEffectStyle& fx) {
    if (ctx_ == nullptr || run.text == nullptr || run.style == nullptr || run.text->empty()) {
        return false;
    }
    TextStyle st = *run.style;
    if (fx.size_pt > 0.0f) st.size = fx.size_pt;
    if (fx.weight > 0) st.weight = std::clamp(fx.weight, 100, 900);
    if (fx.italic) st.italic = true;
    const TextRun erun{run.text, &st};
    IDWriteTextLayout* layout = backend_.text_layout(erun, rect.w);
    if (layout == nullptr) return false;
    DWRITE_TEXT_METRICS m{};
    if (FAILED(layout->GetMetrics(&m))) return false;
    float x = rect.x;
    float y = rect.y;
    switch (h) {
        case HAlign::Center: x += (rect.w - m.width) * 0.5f; break;
        case HAlign::Right:  x += rect.w - m.width; break;
        case HAlign::Left:   break;
    }
    switch (v) {
        case VAlign::Middle: y += (rect.h - m.height) * 0.5f; break;
        case VAlign::Bottom: y += rect.h - m.height; break;
        case VAlign::Top:    break;
    }
    auto draw_at = [&](float ox, float oy, Color c) {
        if (c.a == 0 || !set_brush(c)) return;
        ctx_->DrawTextLayout(D2D1::Point2F(x + ox, y + oy), layout, brush_.Get(),
                             D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
    };
    if (fx.kind == 1) {
        const float r = std::max(1.0f, fx.stroke_width * 0.6f);
        const Color sc = fx.stroke.a > 0 ? fx.stroke : Color{32, 36, 44, 255};
        for (int k = 0; k < 8; ++k) {
            const float a = static_cast<float>(k) * 0.78539816f;
            draw_at(std::cos(a) * r, std::sin(a) * r, sc);
        }
        draw_at(0.0f, 0.0f, fx.fill);
    } else if (fx.kind == 2) {
        draw_at(fx.shadow_dx, fx.shadow_dy, fx.shadow);
        draw_at(0.0f, 0.0f, fx.fill);
    } else if (fx.kind == 3) {
        const int32_t steps = std::clamp(fx.extrude_steps > 0 ? fx.extrude_steps : 5, 1, 20);
        for (int32_t k = steps; k >= 1; --k) {
            const float f = static_cast<float>(k) * 0.7f;
            draw_at(f * (fx.shadow_dx != 0.0f ? fx.shadow_dx : 1.0f),
                    f * (fx.shadow_dy != 0.0f ? fx.shadow_dy : 1.0f), fx.shadow);
        }
        draw_at(0.0f, 0.0f, fx.fill);
    } else if (fx.kind == 4) {
        draw_at(fx.shadow_dx, fx.shadow_dy, fx.shadow);
        D2D1_GRADIENT_STOP stops[2] = {{0.0f, to_d2d(fx.fill)}, {1.0f, to_d2d(fx.fill_end)}};
        ComPtr<ID2D1GradientStopCollection> coll;
        ComPtr<ID2D1LinearGradientBrush> gb;
        if (ctx_ && backend_.check_device_result(ctx_->CreateGradientStopCollection(stops, 2, &coll)) &&
            backend_.check_device_result(ctx_->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(x, y),
                                                    D2D1::Point2F(x + m.width, y + m.height)),
                coll.Get(), &gb))) {
            ctx_->DrawTextLayout(D2D1::Point2F(x, y), layout, gb.Get(),
                                 D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
        } else {
            draw_at(0.0f, 0.0f, fx.fill);
        }
    } else if (fx.kind == 5 || fx.kind == 6) {
        const Color hi{255, 255, 255, 230};
        const Color lo = fx.shadow.a > 0 ? fx.shadow : Color{40, 48, 60, 210};
        draw_at(-1.1f, -1.1f, fx.kind == 5 ? hi : lo);
        draw_at(1.1f, 1.1f, fx.kind == 5 ? lo : hi);
        draw_at(0.0f, 0.0f, fx.fill);
    } else {
        draw_at(0.0f, 0.0f, fx.fill);
    }
    return true;
}

bool D2DBackend::edit_line_positions(const TextRun& run, const size_t* offsets, size_t count,
                                     float* positions) {
    if (count == 0) return true;
    if (offsets == nullptr || positions == nullptr || run.text == nullptr || run.style == nullptr) {
        return false;
    }
    IDWriteTextLayout* layout = text_layout(run, 1.0e6f);
    if (layout == nullptr) return false;

    const std::string& utf8 = run.text->utf8();
    const size_t n = utf8.size();
    std::vector<UINT32> u8_to_u16(n + 1, 0);
    UINT32 u16_pos = 0;
    size_t i = 0;
    while (i < n) {
        const unsigned char b = static_cast<unsigned char>(utf8[i]);
        size_t adv = 1;
        UINT32 u16_adv = 1;
        if (b < 0x80u) { adv = 1; u16_adv = 1; }
        else if ((b & 0xE0u) == 0xC0u) { adv = 2; u16_adv = 1; }
        else if ((b & 0xF0u) == 0xE0u) { adv = 3; u16_adv = 1; }
        else if ((b & 0xF8u) == 0xF0u) { adv = 4; u16_adv = 2; }
        if (i + adv > n) adv = n - i;
        for (size_t k = 0; k < adv; ++k) u8_to_u16[i + k] = u16_pos;
        i += adv;
        u16_pos += u16_adv;
    }
    u8_to_u16[n] = u16_pos;

    for (size_t k = 0; k < count; ++k) {
        const size_t off = std::min(offsets[k], n);
        const UINT32 idx = u8_to_u16[off];
        FLOAT px = 0.0f, py = 0.0f;
        DWRITE_HIT_TEST_METRICS htm{};
        if (SUCCEEDED(layout->HitTestTextPosition(idx, FALSE, &px, &py, &htm))) {
            positions[k] = px;
        } else {
            positions[k] = 0.0f;
        }
    }
    return true;
}

void D2DSurface::draw_image(const Image& image, const RectF& dst, uint8_t opacity) {
    const SizeF size = image.size();
    draw_image_rect(image, dst, RectF{0.0f, 0.0f, size.w, size.h}, opacity);
}

void D2DSurface::draw_image_rect(const Image& image, const RectF& dst, const RectF& src,
                                 uint8_t opacity) {
    if (ctx_ == nullptr) return;
    // dynamic_cast 而非 static_cast：万一跨后端传了图像（比如 cairo 的图给 D2D 画），
    // 这里会得到 nullptr 而不是崩掉
    const auto* d2d_image = dynamic_cast<const D2DImage*>(&image);
    if (!d2d_image || empty(dst) || empty(src)) return;
    ID2D1Bitmap1* bitmap = backend_.bitmap_for(*d2d_image);
    if (!bitmap) return;

    const D2D1_RECT_F dst_rect = to_d2d(dst);
    const D2D1_RECT_F src_rect = to_d2d(src);
    ctx_->DrawBitmap(bitmap, &dst_rect, static_cast<float>(opacity) / 255.0f,
                     D2D1_INTERPOLATION_MODE_LINEAR, &src_rect);
}


std::unique_ptr<RenderBackend> create_render_backend() {
    return std::make_unique<D2DBackend>();
}

} // namespace alg
