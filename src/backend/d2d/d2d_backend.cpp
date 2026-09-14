// ============================================================================
//  D2D 渲染后端（Windows）
//
//  栈：D3D11 设备 → DXGI 交换链 / WIC 位图 → ID2D1DeviceContext（D2D1.1）
//      + DirectWrite（文本排版）+ WIC（离屏与 PNG 编码）
//
//  为什么用 D2D1.1 的 DeviceContext 而不是 HwndRenderTarget：
//    * 只有 D2D1.1 才支持 D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT（彩色 emoji）
//    * 同一个 device 可以派生出「窗口表面」和「离屏表面」两种目标，
//      两者共用全部绘制代码 —— 于是截图/无头测试天然成立
//
//  这个文件里的 D2D/DXGI/Win32 类型**只出现在这里**，绝不进入 backend.h 之上的层次
// ============================================================================
#include "backend/backend.h"

#include <windows.h>

#include <d2d1_1.h>
#include <d2d1_1helper.h>
#include <d3d11.h>
#include <dwrite.h>
#include <dxgi1_2.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace alg {
namespace {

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

/// AlGUI 对外是 RGBA 非预乘；D2D 的 COLOR_F 要求预乘
D2D1_COLOR_F to_d2d(Color c) noexcept {
    const float a = static_cast<float>(c.a) / 255.0f;
    return D2D1::ColorF(static_cast<float>(c.r) / 255.0f * a,
                        static_cast<float>(c.g) / 255.0f * a,
                        static_cast<float>(c.b) / 255.0f * a, a);
}

D2D1_RECT_F to_d2d(const RectF& r) noexcept {
    return D2D1::RectF(r.x, r.y, r.x + r.w, r.y + r.h);
}

} // namespace

class D2DBackend;

// ---------------------------------------------------------------------------
//  图像：包一层 D2D 位图（解码走 WIC，像素格式统一转成 32bppPBGRA）
// ---------------------------------------------------------------------------
class D2DImage final : public Image {
public:
    D2DImage(ComPtr<ID2D1Bitmap1> bitmap, SizeF size)
        : bitmap_(std::move(bitmap)), size_(size) {}
    ~D2DImage() override = default;

    SizeF size() const noexcept override { return size_; }
    ID2D1Bitmap1* bitmap() const noexcept { return bitmap_.Get(); }

private:
    ComPtr<ID2D1Bitmap1> bitmap_;
    SizeF                size_{};
};

// ---------------------------------------------------------------------------
//  表面：同时实现 Surface（生命周期）与 Canvas（绘制），窗口/离屏共用
// ---------------------------------------------------------------------------
class D2DSurface final : public Surface, public Canvas {
public:
    D2DSurface(D2DBackend& backend, void* native_window, int w, int h);
    ~D2DSurface() override;

    D2DSurface(const D2DSurface&) = delete;
    D2DSurface& operator=(const D2DSurface&) = delete;

    // ---- Surface ----
    bool  resize(int w, int h) override;
    SizeF size() const override { return SizeF{static_cast<float>(width_), static_cast<float>(height_)}; }
    void  begin() override;
    Canvas& canvas() override { return *this; }
    void  end() override;
    void  present() override;
    void  present_region(const RectF& region) override;
    bool  save_png(const std::string& path_utf8) override;

    // ---- Canvas ----
    void  clear(Color c) override;
    void  fill_rect(const RectF& r, Color c) override;
    void  fill_round_rect(const RectF& r, float radius, Color c) override;
    void  stroke_rect(const RectF& r, Color c, float width) override;
    void  stroke_round_rect(const RectF& r, float radius, Color c, float width) override;
    void  fill_round_rect_gradient(const RectF& r, float radius, Color begin, Color end,
                                   bool horizontal) override;
    void  fill_ellipse(const RectF& r, Color c) override;
    void  fill_ellipse_gradient(const RectF& r, Color inner, Color outer) override;
    void  fill_polygon(const PointF* points, int count, Color c) override;
    void  push_clip_rect(const RectF& r) override;
    void  push_clip_round_rect(const RectF& r, float radius) override;
    void  pop_clip() override;
    SizeF measure_text(const TextRun& run, float max_width) override;
    void  draw_text(const TextRun& run, const RectF& rect, Color c, HAlign h, VAlign v) override;
    void  draw_image(const Image& image, const RectF& dst, uint8_t opacity) override;
    void  draw_image_rect(const Image& image, const RectF& dst, const RectF& src,
                          uint8_t opacity) override;

private:
    bool create_target_texture();          ///< 窗口与离屏共用的渲染目标
    bool create_encoding_bitmap();         ///< 仅离屏：PNG 编码与 CPU 回读用
    bool map_staging(D3D11_MAPPED_SUBRESOURCE& mapped);   ///< GPU → CPU 回读
    void unmap_staging();
    bool set_brush(Color c);

    D2DBackend&                  backend_;
    ComPtr<ID2D1DeviceContext>   ctx_;
    ComPtr<ID2D1Bitmap1>         target_;
    ComPtr<ID3D11Texture2D>      texture_;    ///< 渲染目标纹理（窗口/离屏都是它）
    ComPtr<ID3D11Texture2D>      staging_;    ///< 回读用暂存纹理（复用）
    ComPtr<IWICBitmap>           wic_;        ///< 仅离屏：PNG 编码源
    std::vector<uint8_t>         present_buffer_;   ///< 呈现用：按行打包的连续缓冲
    ComPtr<ID2D1SolidColorBrush> brush_;
    /// 裁剪栈：图层遮罩用的几何要活到 PopLayer，所以自己存一份；
    /// kind: 0 = 轴对齐矩形裁剪（PushAxisAlignedClip），1 = 圆角图层（PushLayer）
    struct ClipEntry {
        ComPtr<ID2D1RoundedRectangleGeometry> geometry;
        uint8_t kind = 0;
    };
    std::vector<ClipEntry> clip_stack_;
    void*                        window_ = nullptr;    ///< 窗口表面的 HWND（离屏为 null）
    bool                         offscreen_ = false;
    bool                         target_ok_ = false;   // 目标位图是否可用于绘制
    HRESULT                      last_hr_ = S_OK;      // 最近一次 BeginDraw/EndDraw 的结果
    int                          width_ = 0;
    int                          height_ = 0;
};

// ---------------------------------------------------------------------------
//  后端：设备与资源缓存
// ---------------------------------------------------------------------------
class D2DBackend final : public RenderBackend {
public:
    bool     init(std::string& err) override;
    void     shutdown() override;
    Surface* create_window_surface(void* native_window, int w, int h) override;
    Surface* create_offscreen_surface(int w, int h) override;
    void     destroy_surface(Surface* s) override;
    Image*   load_image_from_file(const std::string& utf8_path, std::string& err) override;
    Image*   load_image_from_memory(const void* data, size_t size, std::string& err) override;
    void     destroy_image(Image* image) override;
    Capabilities capabilities() const override;

    ID2D1Device*        device() const noexcept { return d2d_device_.Get(); }
    ID2D1Factory1*      factory() const noexcept { return d2d_factory_.Get(); }
    ID3D11Device*       d3d_device() const noexcept { return d3d_device_.Get(); }
    ID3D11DeviceContext* d3d_context() const noexcept { return d3d_context_.Get(); }
    IDXGIFactory2*      dxgi_factory() const noexcept { return dxgi_factory_.Get(); }
    IDWriteFactory*     dwrite() const noexcept { return dwrite_.Get(); }
    IWICImagingFactory* wic() const noexcept { return wic_.Get(); }

    IDWriteTextFormat* text_format(const TextStyle& style);
    IDWriteTextLayout* text_layout(const TextRun& run, float max_width);

private:
    Image* wrap_wic_source(IWICBitmapSource* source, std::string& err);

    ComPtr<ID3D11Device>        d3d_device_;
    ComPtr<ID3D11DeviceContext> d3d_context_;
    ComPtr<IDXGIFactory2>       dxgi_factory_;
    ComPtr<ID2D1Factory1>       d2d_factory_;
    ComPtr<ID2D1Device>         d2d_device_;
    ComPtr<ID2D1DeviceContext>  loader_ctx_;    ///< 解码用上下文（图像创建需要一个）
    ComPtr<IDWriteFactory>      dwrite_;
    ComPtr<IWICImagingFactory>  wic_;

    std::unordered_map<uint64_t, ComPtr<IDWriteTextFormat>> formats_;
    std::unordered_map<uint64_t, ComPtr<IDWriteTextLayout>> layouts_;
};

// ===========================================================================
//  D2DBackend
// ===========================================================================
bool D2DBackend::init(std::string& err) {
    // --- D3D11 设备（BGRA 支持是 D2D 互操作的前提） ---
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    D3D_FEATURE_LEVEL levels11_1[] = {
        D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL levels11_0[] = {
        D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};

    D3D_FEATURE_LEVEL obtained = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = ::D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
                                     levels11_1, ARRAYSIZE(levels11_1), D3D11_SDK_VERSION,
                                     &d3d_device_, &obtained, &d3d_context_);
    if (FAILED(hr)) {
        // 老系统没有 11.1 运行时，会返回 E_INVALIDARG —— 退到 11.0 重试
        hr = ::D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
                                 levels11_0, ARRAYSIZE(levels11_0), D3D11_SDK_VERSION,
                                 &d3d_device_, &obtained, &d3d_context_);
    }
    if (FAILED(hr)) {
        err = "D3D11CreateDevice 失败 (hr=0x" + std::to_string(static_cast<unsigned long>(hr)) + ")";
        return false;
    }

    ComPtr<IDXGIDevice> dxgi_device;
    if (FAILED(d3d_device_.As(&dxgi_device))) {
        err = "ID3D11Device 无法取得 IDXGIDevice";
        return false;
    }
    ComPtr<IDXGIAdapter> adapter;
    if (FAILED(dxgi_device->GetAdapter(&adapter)) || FAILED(adapter->GetParent(IID_PPV_ARGS(&dxgi_factory_)))) {
        err = "无法取得 IDXGIFactory2";
        return false;
    }

    // --- D2D 工厂与设备 ---
    D2D1_FACTORY_OPTIONS options{};
    void* factory_raw = nullptr;
    hr = ::D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1),
                             &options, &factory_raw);
    if (FAILED(hr)) { err = "D2D1CreateFactory 失败"; return false; }
    d2d_factory_.Attach(static_cast<ID2D1Factory1*>(factory_raw));

    hr = d2d_factory_->CreateDevice(dxgi_device.Get(), &d2d_device_);
    if (FAILED(hr)) { err = "ID2D1Factory1::CreateDevice 失败"; return false; }

    // --- DirectWrite（DWRITE_FACTORY_TYPE_SHARED：跨引擎实例共享字体缓存） ---
    hr = ::DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                               reinterpret_cast<IUnknown**>(dwrite_.GetAddressOf()));
    if (FAILED(hr)) { err = "DWriteCreateFactory 失败"; return false; }

    // --- WIC（离屏位图、PNG 编码、图像解码） ---
    hr = ::CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                            IID_PPV_ARGS(&wic_));
    if (FAILED(hr)) { err = "WIC 工厂创建失败"; return false; }

    // 解码上下文：图像位图必须由某个 device context 创建
    if (FAILED(d2d_device_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &loader_ctx_))) {
        err = "解码用 D2D 上下文创建失败";
        return false;
    }

    return true;
}

void D2DBackend::shutdown() {
    layouts_.clear();
    formats_.clear();
    loader_ctx_.Reset();
    wic_.Reset();
    dwrite_.Reset();
    d2d_device_.Reset();
    d2d_factory_.Reset();
    dxgi_factory_.Reset();
    d3d_context_.Reset();
    d3d_device_.Reset();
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
    return Capabilities{"direct2d-1.1 + directwrite", /*gpu*/ true, /*color_emoji*/ true,
                        /*frame_scheduling*/ false, /*dpi_awareness*/ true,
                        /*image_png*/ true, /*image_jpeg*/ true};
}

// ---------------------------------------------------------------- 图像 ----
Image* D2DBackend::wrap_wic_source(IWICBitmapSource* source, std::string& err) {
    if (loader_ctx_ == nullptr || wic_ == nullptr) {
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
    converter->GetSize(&width, &height);

    const D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.0f, 96.0f);
    ComPtr<ID2D1Bitmap1> bitmap;
    if (FAILED(loader_ctx_->CreateBitmapFromWicBitmap(converter.Get(), &props, &bitmap))) {
        err = "创建 D2D 位图失败";
        return nullptr;
    }
    return new D2DImage(std::move(bitmap),
                        SizeF{static_cast<float>(width), static_cast<float>(height)});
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
    if (wic_ == nullptr || data == nullptr || size == 0) {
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

void D2DBackend::destroy_image(Image* image) {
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
    HRESULT hr = dwrite_->CreateTextLayout(as_wide(text.utf16()),
                                          static_cast<UINT32>(text.utf16_len()), format,
                                          width, 1.0e6f, &layout);
    if (FAILED(hr)) return nullptr;

    // 单行裁成"…"：trimming 是**layout** 上的属性（不是 format），所以只能在这里设。
    // 不传 trimming sign 时 DWrite 用默认的省略号 —— 正好是我们要的观感。
    if (run.style->ellipsis) {
        const DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        layout->SetTrimming(&trimming, nullptr);
    }

    return layouts_.emplace(key, std::move(layout)).first->second.Get();
}

// ===========================================================================
//  D2DSurface
// ===========================================================================
D2DSurface::D2DSurface(D2DBackend& backend, void* native_window, int w, int h)
    : backend_(backend), window_(native_window), offscreen_(native_window == nullptr),
      width_(w > 0 ? w : 1), height_(h > 0 ? h : 1) {
    backend_.device()->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &ctx_);
    // 窗口与离屏走**同一条**渲染目标路径（D3D11 纹理 + DXGI 表面）。
    // 参考 ExDUIR：它也不用 DXGI 交换链，而是渲染到自己的画布再呈现；
    // 交换链那套（flip model + Present1 + ResizeBuffers）在这里不值得引入风险。
    create_target_texture();
    if (offscreen_) create_encoding_bitmap();   // 离屏额外需要 WIC 位图做 PNG 编码
}

D2DSurface::~D2DSurface() {
    if (ctx_ != nullptr) {
        while (!clip_stack_.empty()) {          // 有未配对的 push 就先收掉
            if (clip_stack_.back().kind == 1) ctx_->PopLayer();
            else                              ctx_->PopAxisAlignedClip();
            clip_stack_.pop_back();
        }
        ctx_->SetTarget(nullptr);
    }
    target_.Reset();
    staging_.Reset();
    texture_.Reset();
    brush_.Reset();
    wic_.Reset();
    ctx_.Reset();
}

/// 渲染目标：D3D11 纹理 + DXGI 表面（窗口与离屏同一条路径，行为可预期）。
/// 踩过的坑：用 CreateBitmapFromWicBitmap 得到的位图当 TARGET 时，D2D 的写入
/// 不会回落到 WIC 位图（EndDraw 返回 S_OK，但读回来是空的），所以不用 WIC 当目标。
bool D2DSurface::create_target_texture() {
    if (ctx_ == nullptr || backend_.d3d_device() == nullptr) return false;

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = static_cast<UINT>(width_);
    desc.Height = static_cast<UINT>(height_);
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET;
    if (FAILED(backend_.d3d_device()->CreateTexture2D(&desc, nullptr, &texture_))) {
        target_ok_ = false;
        return false;
    }

    ComPtr<IDXGISurface> surface;
    if (FAILED(texture_.As(&surface))) { target_ok_ = false; return false; }

    const D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.0f, 96.0f);
    const HRESULT hr = ctx_->CreateBitmapFromDxgiSurface(surface.Get(), &props, &target_);
    target_ok_ = SUCCEEDED(hr);
    staging_.Reset();                       // 尺寸变了，暂存纹理要重做
    return target_ok_;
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
        if (FAILED(device->CreateTexture2D(&desc, nullptr, &staging_))) return false;
    }
    context->CopyResource(staging_.Get(), texture_.Get());
    return SUCCEEDED(context->Map(staging_.Get(), 0, D3D11_MAP_READ, 0, &mapped));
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

    if (!create_target_texture()) return false;
    return offscreen_ ? create_encoding_bitmap() : true;
}

void D2DSurface::begin() {
    if (ctx_ == nullptr || target_ == nullptr || !target_ok_) {
        last_hr_ = E_FAIL;                       // 没有可用目标：不要假装画了
        return;
    }
    // 注意：ID2D1DeviceContext::SetTarget 返回 void（D2D1.1 行为），
    // 目标可用性已经在建位图时（target_ok_）校验过了
    ctx_->SetTarget(target_.Get());
    last_hr_ = S_OK;
    ctx_->SetTransform(D2D1::Matrix3x2F::Identity());
    ctx_->SetUnitMode(D2D1_UNIT_MODE_PIXELS);     // 1 绘制单位 = 1 物理像素
    ctx_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    // ClearType 需要不透明目标；离屏是带 alpha 的位图，改用灰度抗锯齿
    ctx_->SetTextAntialiasMode(offscreen_ ? D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE
                                          : D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    ctx_->BeginDraw();
}

void D2DSurface::end() {
    if (ctx_ == nullptr) return;
    last_hr_ = ctx_->EndDraw();
    if (last_hr_ == D2DERR_RECREATE_TARGET) {
        // TODO(v0.2): 设备丢失恢复（重建 D3D 设备与所有表面资源）
        target_.Reset();
        target_ok_ = false;
    }
}

/// 呈现：把渲染结果位块传送到窗口 DC。
/// 与 ExDUIR 同思路（它也是"渲染到自己的画布 → BitBlt 到窗口 HDC"，
/// Wnd_ex.cpp:1753-1791），只是这里用 SetDIBitsToDevice 代替 GDI 互操作取 DC。
///
/// 两个坑：
/// 1. 暂存纹理的 RowPitch 会按 256 字节对齐（900*4=3600 实际 4096），
///    而 SetDIBitsToDevice 假定 DIB 扫描行**紧密排列**。直接传 mapped.pData 会
///    每行错位、累积成横向条纹 —— 所以必须按行打包。
/// 2. 必须支持"只传送脏区"：整窗 1.7MB/帧会很卡，只传按钮那一小块约 32KB/帧。
void D2DSurface::present() {
    present_region(RectF{0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_)});
}

void D2DSurface::present_region(const RectF& region) {
    if (offscreen_ || window_ == nullptr || texture_ == nullptr) return;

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
    if (wic_ == nullptr || backend_.wic() == nullptr) return false;
    if (FAILED(last_hr_)) return false;      // 这一帧本来就没画成功，不要导出误导性的图

    // --- GPU → CPU 回读 → 写入 WIC 位图（与窗口呈现共用同一套回读） ---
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
        if (FAILED(ctx_->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &brush_))) return false;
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
    if (FAILED(ctx_->CreateGradientStopCollection(stops, 2, &collection))) return;

    ComPtr<ID2D1LinearGradientBrush> gradient;
    if (FAILED(ctx_->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(p0, p1),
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

/// 圆角裁剪：用圆形几何做图层遮罩（D2D 的 PushAxisAlignedClip 只能裁矩形）
void D2DSurface::push_clip_rect(const RectF& r) {
    if (ctx_ == nullptr) return;
    ctx_->PushAxisAlignedClip(to_d2d(r), D2D1_ANTIALIAS_MODE_ALIASED);
    clip_stack_.push_back(ClipEntry{});
}

void D2DSurface::push_clip_round_rect(const RectF& r, float radius) {
    if (ctx_ == nullptr || backend_.factory() == nullptr) return;
    const float rad = radius > 0.0f ? radius : 0.0f;
    ComPtr<ID2D1RoundedRectangleGeometry> geometry;
    if (FAILED(backend_.factory()->CreateRoundedRectangleGeometry(
            D2D1::RoundedRect(to_d2d(r), rad, rad), &geometry))) {
        return;
    }
    const D2D1_LAYER_PARAMETERS1 params = D2D1::LayerParameters1(
        D2D1::InfiniteRect(), geometry.Get(), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    ctx_->PushLayer(params, nullptr);
    ClipEntry entry;
    entry.geometry = std::move(geometry);
    entry.kind = 1;
    clip_stack_.push_back(std::move(entry));
}

void D2DSurface::pop_clip() {
    if (ctx_ == nullptr || clip_stack_.empty()) return;
    if (clip_stack_.back().kind == 1) ctx_->PopLayer();
    else                              ctx_->PopAxisAlignedClip();
    clip_stack_.pop_back();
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
    if (FAILED(ctx_->CreateGradientStopCollection(stops, 2, &collection))) return;

    ComPtr<ID2D1RadialGradientBrush> gradient;
    const D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES props = D2D1::RadialGradientBrushProperties(
        center, D2D1::Point2F(0.0f, 0.0f), r.w * 0.5f, r.h * 0.5f);
    if (FAILED(ctx_->CreateRadialGradientBrush(props, collection.Get(), &gradient))) return;

    ctx_->FillEllipse(D2D1::Ellipse(center, r.w * 0.5f, r.h * 0.5f), gradient.Get());
}

SizeF D2DSurface::measure_text(const TextRun& run, float max_width) {
    IDWriteTextLayout* layout = backend_.text_layout(run, max_width);
    if (layout == nullptr) return SizeF{};
    DWRITE_TEXT_METRICS metrics{};
    if (FAILED(layout->GetMetrics(&metrics))) return SizeF{};
    return SizeF{metrics.width, metrics.height};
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

    // ENABLE_COLOR_FONT：让 D2D1.1 合成 COLR/CPAL 彩色字体 —— 彩色 emoji 的关键
    const D2D1_POINT_2F origin{x, y};
    ctx_->DrawTextLayout(origin, layout, brush_.Get(), D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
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
    if (d2d_image == nullptr || d2d_image->bitmap() == nullptr) return;
    if (empty(dst) || empty(src)) return;

    const D2D1_RECT_F dst_rect = to_d2d(dst);
    const D2D1_RECT_F src_rect = to_d2d(src);
    ctx_->DrawBitmap(d2d_image->bitmap(), &dst_rect, static_cast<float>(opacity) / 255.0f,
                     D2D1_INTERPOLATION_MODE_LINEAR, &src_rect);
}

// ===========================================================================
std::unique_ptr<RenderBackend> create_render_backend() {
    return std::make_unique<D2DBackend>();
}

} // namespace alg
