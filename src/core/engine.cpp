#include "core/engine.h"

#include "backend/backend.h"
#include "core/error.h"
#include "core/widget.h"
#include "core/window.h"

#include <algorithm>
#include <cctype>
#include <string_view>

namespace alg {

Engine::ReleaseStack::~ReleaseStack() {
    for (auto it = callbacks.rbegin(); it != callbacks.rend(); ++it) {
        try { (*it)(); }
        catch (...) { report_error(ErrorCode::internal, "alg_engine_on_release"); }
    }
}

Engine::Engine() {
    if (ui_thread_) handle_ = engine_handles().alloc(HandleTag::Engine, this);
}

Engine::~Engine() {
    shutdown();
    if (handle_) engine_handles().free(handle_);
    handle_ = kInvalidHandle;
}

bool Engine::init(const EngineConfig& cfg) {
    if (!ui_thread_) {
        report_error(ErrorCode::wrong_thread, "alg_engine_create");
        return false;
    }
    if (!handle_) {
        set_error("alg_engine_create: engine handle table exhausted");
        return false;
    }
    cfg_ = cfg;
    if (cfg_.default_font_utf8.empty()) cfg_.default_font_utf8 = default_font_family;
    if (cfg_.default_font_size <= 0.0f) cfg_.default_font_size = 14.0f;

    std::string err;

    platform_ = create_platform();
    if (!platform_ || !platform_->init(err)) {
        set_error("平台后端初始化失败: " + err);
        return false;
    }

    render_ = create_render_backend();
    if (!render_ || !render_->init(err)) {
        set_error("渲染后端初始化失败: " + err);
        platform_->shutdown();
        platform_.reset();
        return false;
    }

    initialized_ = true;

    // 后端能力在初始化时定型（运行期数据，供上层降级用，而不是散落的 #ifdef）
    capabilities_ = Capabilities{};
    if (platform_) {
        capabilities_ = platform_->capabilities();
    }
    if (render_) {
        const Capabilities r = render_->capabilities();
        capabilities_.gpu_accelerated = capabilities_.gpu_accelerated || r.gpu_accelerated;
        capabilities_.color_emoji = capabilities_.color_emoji || r.color_emoji;
        capabilities_.frame_scheduling = capabilities_.frame_scheduling || r.frame_scheduling;
        capabilities_.dpi_awareness = capabilities_.dpi_awareness || r.dpi_awareness;
        capabilities_.image_png = capabilities_.image_png || r.image_png;
        capabilities_.image_jpeg = capabilities_.image_jpeg || r.image_jpeg;
        capabilities_.backend_name = r.backend_name;   // 渲染后端名信息量更大
    }
    backend_label_ = std::string(capabilities_.backend_name) + " + " +
                     (platform_ ? platform_->capabilities().backend_name : "no-platform");
    capabilities_.backend_name = backend_label_.c_str();
    dispatcher.attach(handle_, *platform_);
    return true;
}

void Engine::shutdown() {
    if (!initialized_) return;
    dispatcher.close();
    // 顺序很重要：窗口依赖 render/platform，图像也要在后端销毁前释放
    // A docking host can request a float's closure from its widget destructor.
    // Detach the full list first so those teardown requests see an empty engine.
    auto windows = std::move(windows_);
    windows.clear();
    pending_close_.clear();
    images_.clear();
    image_cache_.clear();
    if (render_) { render_->shutdown(); render_.reset(); }
    if (platform_) { platform_->shutdown(); platform_.reset(); }
    initialized_ = false;
}

Window* Engine::create_window(const WindowDesc& desc) {
    if (!initialized_) {
        set_error("引擎未初始化");
        return nullptr;
    }
    auto win = std::make_unique<Window>(*this);

    std::string err;
    if (!win->create(desc, err)) {
        set_error("创建窗口失败: " + err);
        return nullptr;
    }
    Window* raw = win.get();
    windows_.push_back(std::move(win));
    return raw;
}

void Engine::destroy_window(Window* w) {
    // 显式销毁的窗口可能已进入待关闭队列，先移除对应记录。
    pending_close_.erase(std::remove(pending_close_.begin(), pending_close_.end(), w),
                         pending_close_.end());
    const auto it = std::find_if(windows_.begin(), windows_.end(),
                                 [w](const std::unique_ptr<Window>& p) { return p.get() == w; });
    if (it != windows_.end()) {
        auto owned = std::move(*it);
        windows_.erase(it);
        // Tear down after erase: a composite control can queue another window.
        owned.reset();
    }
}

void Engine::on_window_close(Window* window) {
    if (window == nullptr ||
        std::none_of(windows_.begin(), windows_.end(),
                     [window](const auto& entry) { return entry.get() == window; })) return;
    if (std::find(pending_close_.begin(), pending_close_.end(), window) == pending_close_.end()) {
        pending_close_.push_back(window);
    }
    // Reap the queued window on a surviving window's event, even when the user is idle.
    for (const auto& survivor : windows_) {
        if (std::find(pending_close_.begin(), pending_close_.end(), survivor.get()) ==
            pending_close_.end()) {
            survivor->request_frame(1.0f);
            return;
        }
    }
    quit();
}

void Engine::sweep_closed_windows(Window* exclude) {
    if (pending_close_.empty()) return;
    // destroy_window 会修改 pending_close_，因此遍历副本。
    const std::vector<Window*> snapshot = pending_close_;
    for (Window* w : snapshot) {
        // 正在派发事件的那个（以及已经不在册的）留到下一个安全点
        if (!w || w == exclude ||
            std::find(pending_close_.begin(), pending_close_.end(), w) == pending_close_.end() ||
            w->in_delivery()) continue;
        destroy_window(w);      // 这里才真正析构；它会把 w 从 pending_close_ 里摘掉
    }
}

bool Engine::delivering() const noexcept {
    return std::any_of(windows_.begin(), windows_.end(),
                       [](const auto& w) { return w->in_delivery(); });
}

int Engine::run(int* next_wait_ms) {
    if (!initialized_) {
        set_error("引擎未初始化");
        return -1;
    }
    const char* operation = next_wait_ms ? "alg_engine_pump" : "alg_run";
    if (dispatcher.running || delivering()) {
        report_error(ErrorCode::unavailable, operation);
        return -1;
    }
    if (!dispatcher.attached()) return 0;
    dispatcher.running = true;
    hosted_ = next_wait_ms != nullptr;
    int result = -1;
    try {
        if (hosted_) {
            *next_wait_ms = platform_->pump(dispatcher);
            // A host may have no further events once its last visible view closes.
            sweep_closed_windows(nullptr);
            result = dispatcher.attached() ? 1 : 0;
        } else {
            result = platform_->run(dispatcher);
        }
    } catch (const std::bad_alloc&) {
        report_error(ErrorCode::out_of_memory, operation);
    } catch (...) {
        report_error(ErrorCode::internal, operation);
    }
    dispatcher.running = false;
    hosted_ = false;
    return result;
}

int Engine::run_modal(const std::function<bool()>& keep_running) {
    if (!initialized_ || !keep_running) {
        report_error(ErrorCode::invalid_argument, "alg_engine_run_modal");
        return -1;
    }
    if (!dispatcher.attached() || dispatcher.destroy_requested) return 0;
    const bool prev_running = dispatcher.running;
    const bool prev_hosted = hosted_;
    dispatcher.running = true;
    hosted_ = false;
    int rc = 0;
    try {
        while (dispatcher.attached() && !dispatcher.destroy_requested && keep_running()) {
            bool quit_received = false;
            const int wait = platform_->pump_modal(dispatcher, quit_received);
            sweep_closed_windows(nullptr);
            if (quit_received || !dispatcher.attached() || dispatcher.destroy_requested) {
                rc = 0;
                break;
            }
            if (!keep_running()) {
                rc = 1;
                break;
            }
            const int slice = (wait < 0 || wait > 20) ? 20 : wait;
            if (slice > 0 && !platform_->wait_events(slice)) {
                rc = -1;
                break;
            }
        }
        if (dispatcher.attached() && !dispatcher.destroy_requested && !keep_running()) {
            rc = 1;
        }
    } catch (const std::bad_alloc&) {
        report_error(ErrorCode::out_of_memory, "alg_engine_run_modal");
        rc = -1;
    } catch (...) {
        report_error(ErrorCode::internal, "alg_engine_run_modal");
        rc = -1;
    }
    sweep_closed_windows(nullptr);
    dispatcher.running = prev_running;
    hosted_ = prev_hosted;
    return rc;
}

void Engine::quit() {
    if (initialized_ && dispatcher.attached()) {
        // WM_QUIT belongs to the thread. An idle engine must not stop a peer's loop.
        if (dispatcher.running && !hosted_) platform_->quit();
        dispatcher.close();
    }
}

void Engine::set_native_message_filter(NativeMessageFilter fn, void* user) {
    if (initialized_ && platform_) {
        platform_->set_native_message_filter(fn, user);
    }
}

bool Engine::register_widget_class(WidgetClassDef def, std::string& err) {
    if (def.name.empty()) {
        err = "控件类名不能为空";
        return false;
    }
    if (def.proc == nullptr) {
        err = "控件类 " + def.name + " 缺少 proc";
        return false;
    }
    if (widget_classes_.count(def.name) != 0) {
        err = "控件类已注册: " + def.name;
        return false;
    }
    widget_classes_.emplace(def.name, std::move(def));
    return true;
}

const WidgetClassDef* Engine::find_widget_class(const std::string& name) const {
    const auto it = widget_classes_.find(name);
    return it == widget_classes_.end() ? nullptr : &it->second;
}

Widget* Engine::create_widget_of_class(const std::string& class_name, Widget* parent,
                                       const RectF& rect) {
    if (!initialized_) {
        set_error("引擎未初始化");
        return nullptr;
    }
    const WidgetClassDef* def = find_widget_class(class_name);
    if (def == nullptr) {
        set_error("未注册的控件类: " + class_name);
        return nullptr;
    }
    if (parent == nullptr) {
        set_error("自定义控件必须挂到父控件（通常传窗口根容器）");
        return nullptr;
    }
    auto widget = std::make_unique<CustomWidget>(*this, *def);
    widget->set_bounds(rect);
    auto* custom = widget.get();
    const auto handle = custom->handle();
    if (!handle || !parent->add_child(std::move(widget))) return nullptr;
    // Init needs the live parent and may destroy the widget itself.
    auto alive = [=] { return widget_handles().get(handle, HandleTag::Widget) == custom; };
    const bool ready = invoke_callback("alg_widget_class.init", [&] {
        custom->deliver_init();
        return true;
    });
    if (!alive()) return nullptr;
    if (!ready) {
        auto* window = custom->window();
        auto owned = custom->detach_from_parent();
        if (window && owned) window->forget_subtree(owned.get());
        return nullptr;
    }
    return custom;
}

Capabilities Engine::capabilities() const {
    return capabilities_;
}

// 系统字体族
void Engine::ensure_font_families() const {
    if (font_families_loaded_) return;
    font_families_loaded_ = true;

    const int32_t n = render_ ? render_->font_family_count() : 0;
    font_families_.reserve(n > 0 ? static_cast<size_t>(n) : 0);
    for (int32_t i = 0; i < n; ++i) {
        FontFamilyInfo info;
        if (render_->font_family_at(i, info) && !info.name_utf8.empty()) {
            font_families_.push_back(std::move(info));
        }
    }

    // 字体名按 UTF-8 字节排序，仅对 ASCII 忽略大小写。排序不依赖系统区域设置。
    std::sort(font_families_.begin(), font_families_.end(),
              [](const FontFamilyInfo& a, const FontFamilyInfo& b) {
                  return std::lexicographical_compare(
                      a.name_utf8.begin(), a.name_utf8.end(),
                      b.name_utf8.begin(), b.name_utf8.end(),
                      [](char x, char y) {
                          const auto lx = static_cast<unsigned char>(x);
                          const auto ly = static_cast<unsigned char>(y);
                          return std::tolower(lx) < std::tolower(ly);
                      });
              });
}

int32_t Engine::font_family_count() const {
    ensure_font_families();
    return static_cast<int32_t>(font_families_.size());
}

bool Engine::font_family_at(int32_t index, FontFamilyInfo& out) const {
    ensure_font_families();
    if (index < 0 || static_cast<size_t>(index) >= font_families_.size()) return false;
    out = font_families_[static_cast<size_t>(index)];
    return true;
}

// 图像
ImageResource* Engine::load_image_file(const std::string& utf8_path) {
    if (!initialized_) {
        set_error("引擎未初始化");
        return nullptr;
    }
    if (const auto it = image_cache_.find(utf8_path); it != image_cache_.end()) {
        return it->second;                       // 同路径复用（图标常被多个控件共用）
    }
    if (utf8_path.size() >= 4) {
        auto extension = utf8_path.substr(utf8_path.size() - 4);
        for (auto& c : extension) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (extension == ".svg") return load_svg_file(utf8_path, 0, 0);
    }

    std::string err;
    Image* raw = render_->load_image_from_file(utf8_path, err);
    if (raw == nullptr) {
        set_error("加载图像失败: " + utf8_path + (err.empty() ? "" : (" (" + err + ")")));
        return nullptr;
    }

    return adopt_image(raw, utf8_path);
}

ImageResource* Engine::load_image_memory(const void* data, size_t size) {
    if (!initialized_ || data == nullptr || size == 0) {
        set_error("load_image_memory: 参数无效");
        return nullptr;
    }
    std::string err;
    const std::string_view bytes(static_cast<const char*>(data), size);
    if (bytes.starts_with("<") || bytes.starts_with("\xef\xbb\xbf") ||
        std::isspace(static_cast<unsigned char>(bytes.front()))) {
        if (bytes.find("<svg") != std::string_view::npos) return load_svg(data, size, 0, 0);
    }
    Image* raw = render_->load_image_from_memory(data, size, err);
    if (raw == nullptr) {
        set_error("解码内存图像失败" + (err.empty() ? "" : (": " + err)));
        return nullptr;
    }
    return adopt_image(raw, std::string{});
}

ImageResource* Engine::create_image_bgra(int32_t width, int32_t height,
                                         const void* bgra_pixels, int32_t stride,
                                         const std::string& cache_path) {
    if (!initialized_ || width <= 0 || height <= 0 || bgra_pixels == nullptr || stride / 4 < width) {
        set_error("create_image_bgra: 参数无效");
        return nullptr;
    }
    std::string err;
    Image* raw = render_->create_image_bgra(width, height, bgra_pixels, stride, err);
    if (raw == nullptr) {
        set_error("创建 BGRA 图像失败" + (err.empty() ? "" : (": " + err)));
        return nullptr;
    }
    return adopt_image(raw, cache_path);
}

ImageResource* Engine::adopt_image(Image* raw, const std::string& path) {
    auto release = [this](Image* image) { render_->destroy_image(image); };
    std::unique_ptr<Image, decltype(release)> guard(raw, release);
    auto resource = std::make_unique<ImageResource>(*this, *render_, raw, raw->size(), path);
    guard.release();
    auto* result = resource.get();
    if (!result->handle()) {
        set_error("Image handle table exhausted");
        return nullptr;
    }
    images_.push_back(std::move(resource));
    if (!path.empty()) {
        try {
            image_cache_.emplace(path, result);
        } catch (...) {
            images_.pop_back();
            throw;
        }
    }
    return result;
}

ImageResource* Engine::find_image(Handle handle) const {
    return reinterpret_cast<ImageResource*>(
        image_handles().get(handle, HandleTag::Image));
}

void Engine::destroy_image(ImageResource* image) {
    if (image == nullptr) return;
    if (!image->path().empty()) image_cache_.erase(image->path());
    for (auto it = images_.begin(); it != images_.end(); ++it) {
        if (it->get() == image) {
            images_.erase(it);                   // 析构 → 释放后端图像 + 句柄
            return;
        }
    }
}

} // namespace alg
