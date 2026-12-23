// A view owned by the application supplies size, contacts and a UI event loop.
// Each window keeps the last completed frame independently of Skia's next draw.
#include "host_platform.h"
#include "backend/skia/skia_port.h"
#include "core/error.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRRect.h"
#include "include/core/SkSamplingOptions.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fcntl.h>
#include <map>
#include <poll.h>
#if defined(__APPLE__)
#include <pthread.h>
#elif !defined(__ANDROID__)
#include <sys/syscall.h>
#endif
#include <unistd.h>
#include <utility>
#include <vector>

namespace alg {
namespace {

using Clock = std::chrono::steady_clock;
using Millis = std::chrono::milliseconds;

struct View {
    uint64_t id{};
    WindowCallbacks* callbacks{};
    SizeF size{};
    float scale = 1;
    bool modal{}, popup{};
    bool visible{};
    bool close_pending{};
    RectF dirty{};
    Clock::time_point requested{}, due = Clock::time_point::max();
    std::vector<uint8_t> pixels;
    HostFrame frame;
    uint64_t presented{};
};

View& view(void* native) { return *static_cast<View*>(native); }

// One physical rectangle serves both Skia and the inverse input transform.
RectF placement(const View& root, const View& v) {
    const float w = std::round(root.size.w * root.scale);
    const float h = std::round(root.size.h * root.scale);
    if (&v == &root) return {0, 0, w, h};
    const float margin = std::min({12.f * root.scale, w / 8, h / 8});
    const float scale = std::min({root.scale, (w - 2 * margin) / v.size.w,
                                             (h - 2 * margin) / v.size.h});
    const float width = std::max(1.f, std::round(v.size.w * scale));
    const float height = std::max(1.f, std::round(v.size.h * scale));
    return {std::floor((w - width) / 2), std::floor((h - height) / 2), width, height};
}

float raster_scale(const View& root, const View& v) {
    return std::clamp(placement(root, v).w / v.size.w, .5f, 4.f);
}

SkImageInfo image_info(const HostFrame& f) {
    return SkImageInfo::Make(f.width, f.height, kBGRA_8888_SkColorType, kPremul_SkAlphaType);
}

SkRect sk_rect(RectF r) { return SkRect::MakeXYWH(r.x, r.y, r.w, r.h); }

void draw_layer(SkCanvas& canvas, const View& root, const View& v) {
    const auto& f = v.frame;
    const SkPixmap pixels(image_info(f), f.bgra, f.stride);
    // This raster draw completes before any of the view buffers can change.
    auto image = SkImages::RasterFromPixmap(pixels, nullptr, nullptr);
    if (!image) return;
    const auto dst = sk_rect(placement(root, v));
    if (v.modal) canvas.drawColor(0x680A1428);
    const float radius = 8 * v.scale;
    SkPaint shadow;
    shadow.setAntiAlias(true);
    shadow.setColor(0x33081024);
    canvas.drawRoundRect(dst.makeOffset(0, 3 * v.scale), radius, radius, shadow);
    canvas.save();
    canvas.clipRRect(SkRRect::MakeRectXY(dst, radius, radius), true);
    canvas.drawImageRect(image, dst, SkSamplingOptions(SkFilterMode::kLinear));
    canvas.restore();
}

class HostPlatform final : public Platform {
    int pipe_[2]{-1, -1};
    uint64_t last_id_{};
    std::map<uint64_t, View> views_;
    View* root_{};
    std::function<void(const HostFrame&)> present_;
    uint64_t serial_{};
    bool stack_changed_{};
    std::vector<View*> layers_;
    std::vector<uint8_t> composite_;
    std::map<std::pair<PointerDevice, uint32_t>, uint64_t> contacts_;

    void remove_layer(View& v) {
        if (&v == root_) {
            set_present(&v, {});
        } else if (std::erase(layers_, &v)) {
            stack_changed_ = true;
            std::erase_if(contacts_, [&](const auto& item) { return item.second == v.id; });
            // Removal can happen after the drawing pass in a dispatched task.
            wake();
        }
    }

    void show_layer(View& v) {
        if (!root_ || &v == root_ || v.popup) return;
        std::erase(layers_, &v);
        auto pos = v.modal ? layers_.end() : std::find_if(layers_.begin(), layers_.end(),
            [](const View* layer) { return layer->modal; });
        layers_.insert(pos, &v);
        stack_changed_ = true;
    }

    // Layer changes affect the backdrop. Otherwise retain the composite and
    // rebuild only the union of damage reported by the individual windows.
    void publish() {
        if (!root_ || !root_->visible || !root_->frame.bgra) return;
        const auto& base = root_->frame;
        const RectF bounds{0, 0, float(base.width), float(base.height)};
        RectF damage{};
        if (stack_changed_) damage = bounds;
        else if (base.serial != root_->presented) damage = base.dirty;
        for (const auto* v : layers_) {
            const auto& f = v->frame;
            if (!f.bgra) return;
            if (f.serial == v->presented) continue;
            const auto r = placement(*root_, *v);
            damage = unite(damage, align_out({r.x + f.dirty.x * r.w / f.width,
                                              r.y + f.dirty.y * r.h / f.height,
                                              f.dirty.w * r.w / f.width, f.dirty.h * r.h / f.height}));
        }
        damage = clip_to(damage, bounds);
        if (empty(damage)) return;
        auto pixels = base.bgra;
        if (!layers_.empty()) {
            composite_.resize(size_t(base.stride) * base.height);
            auto canvas = SkCanvas::MakeRasterDirect(image_info(base), composite_.data(), base.stride);
            if (!canvas) return;
            canvas->clipRect(sk_rect(damage));
            for (int y = int(damage.y); y < int(damage.y + damage.h); ++y) {
                const size_t offset = size_t(y) * base.stride + int(damage.x) * 4;
                std::memcpy(composite_.data() + offset, base.bgra + offset, size_t(damage.w) * 4);
            }
            for (auto* v : layers_) {
                draw_layer(*canvas, *root_, *v);
                v->presented = v->frame.serial;
            }
            pixels = composite_.data();
        }
        root_->presented = base.serial;
        stack_changed_ = false;
        present_({pixels, base.width, base.height, base.stride, ++serial_, damage});
    }

public:
    bool compositing() const { return root_ != nullptr; }
    bool set_present(void* native, std::function<void(const HostFrame&)> fn) {
        if (!native || (root_ && native != root_)) return false;
        root_ = fn ? &view(native) : nullptr;
        present_ = std::move(fn);
        layers_.clear();
        contacts_.clear();
        stack_changed_ = root_ != nullptr;
        if (root_) {
            for (auto& [_, v] : views_) if (v.visible) show_layer(v);
            wake();
        } else {
            std::vector<uint8_t>().swap(composite_);
        }
        return true;
    }
    View* input_window(void* native) const {
        if (!root_ || native != root_ || !root_->visible || root_->close_pending) return nullptr;
        // A closing dialog still blocks its owner until the next dispatch.
        auto* top = layers_.empty() ? root_ : layers_.back();
        return top->visible && !top->close_pending ? top : nullptr;
    }
    bool back(void* native) {
        const auto* top = input_window(native);
        if (!top) return root_ && native == root_;
        const auto id = top->id;
        if (top->callbacks->accept_close_request()) {
            // The confirmation callback can destroy the window or enter a modal loop.
            if (auto it = views_.find(id); it != views_.end())
                window_action(&it->second, WindowAction::RequestClose);
        }
        return true;
    }
    bool pointer(void* native, PointerSample sample) {
        if (native != root_) return view(native).callbacks->on_pointer(sample);
        const auto key = std::pair{sample.device, sample.id};
        View* target = root_;
        auto capture = contacts_.find(key);
        if (capture != contacts_.end() && sample.phase != PointerPhase::Down) {
            auto it = views_.find(capture->second);
            if (sample.phase != PointerPhase::Move) contacts_.erase(capture);
            if (it == views_.end()) return false;
            target = &it->second;
        } else {
            if (sample.phase != PointerPhase::Down && sample.device != PointerDevice::Mouse)
                return false;
            for (auto it = layers_.rbegin(); it != layers_.rend(); ++it) {
                if (contains(placement(*root_, **it), sample.x * root_->scale, sample.y * root_->scale)) {
                    target = *it;
                    break;
                }
                if ((*it)->modal) return false;
            }
        }
        if (target->close_pending) return false;
        if (target != root_) {
            const auto r = placement(*root_, *target);
            sample.x = (sample.x * root_->scale - r.x) * target->size.w / r.w;
            sample.y = (sample.y * root_->scale - r.y) * target->size.h / r.h;
        }
        if (sample.phase == PointerPhase::Down) contacts_[key] = target->id;
        return target->callbacks->on_pointer(sample);
    }
    void cancel(void* native) {
        if (native != root_) return view(native).callbacks->cancel_contacts();
        contacts_.clear();
        const auto limit = last_id_;
        uint64_t id = 0;
        for (;;) {
            auto it = views_.upper_bound(id);
            if (it == views_.end() || it->first > limit) break;
            id = it->first;
            if (it->second.visible) it->second.callbacks->cancel_contacts();
        }
    }

    ~HostPlatform() override { shutdown(); }
    bool init(std::string& error) override {
        if (pipe(pipe_) == 0) {
            bool ok = true;
            for (int fd : pipe_) {
                if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0 || fcntl(fd, F_SETFD, FD_CLOEXEC) < 0)
                    ok = false;
            }
            if (ok) return true;
            shutdown();
        }
        error = "无法创建宿主唤醒管道";
        return false;
    }
    void shutdown() override {
        for (int& fd : pipe_) {
            if (fd >= 0) close(fd);
            fd = -1;
        }
    }
    bool wake() override {
        const char byte = 1;
        ssize_t n;
        do { n = write(pipe_[1], &byte, 1); } while (n < 0 && errno == EINTR);
        return n == 1 || (n < 0 && errno == EAGAIN);
    }
    WaitSources wait_sources() const override {
        WaitSources sources;
        sources.entries[0] = {static_cast<uintptr_t>(pipe_[0]), POLLIN};
        sources.count = 1;
        return sources;
    }
    void* create_window(const std::string&, int width, int height, const WindowStyle& style,
                        WindowCallbacks& cb, std::string&) override {
        auto& v = views_[++last_id_];
        v.id = last_id_;
        v.callbacks = &cb;
        v.size = {float(width), float(height)};
        v.modal = style.modal;
        v.popup = style.popup;
        if (root_ && !v.popup) v.scale = raster_scale(*root_, v);
        return &v;
    }
    void destroy_window(void* native) override {
        auto& v = view(native);
        remove_layer(v);
        const auto id = v.id;
        views_.erase(id);
    }
    void show_window(void* native, bool) override {
        auto& v = view(native);
        v.visible = true;
        show_layer(v);
        invalidate(native);
        if (root_ && v.modal && !contacts_.empty()) cancel(root_);
    }
    void invalidate(void* native) override {
        auto& v = view(native);
        v.dirty = {0, 0, v.size.w, v.size.h};
    }
    void invalidate_rect(void* native, const RectF& rect) override {
        auto& v = view(native);
        v.dirty = unite(v.dirty, rect);
    }
    SizeF client_size(void* native) override { return view(native).size; }
    float window_dpi_scale(void* native) const override { return view(native).scale; }
    bool resize_host(void* native, SizeF logical, float scale) override {
        auto& v = view(native);
        v.size = logical;
        v.scale = scale;
        v.frame.bgra = nullptr;
        if (&v == root_) stack_changed_ = true;
        invalidate(native);
        return true;
    }
    HostFrame host_frame(void* native) const override { return view(native).frame; }

    void request_frame(void* native, float delay_ms) override {
        auto& v = view(native);
        const auto now = Clock::now();
        const auto due = now + Millis(static_cast<int>(std::clamp(
            std::isfinite(delay_ms) ? std::ceil(delay_ms) : 1.f, 1.f, 86400000.f)));
        if (due >= v.due) return;
        v.requested = now;
        v.due = due;
    }
    void cancel_frame(void* native) override { view(native).due = Clock::time_point::max(); }
    int pump(Dispatcher& dispatcher) override {
        char bytes[128];
        for (;;) {
            const auto n = read(pipe_[0], bytes, sizeof bytes);
            if (n > 0 || (n < 0 && errno == EINTR)) continue;
            break;
        }
        // A timer or paint callback can close any view. Reacquire by ID after
        // each callback and defer newly opened views to the next iteration.
        const auto limit = last_id_;
        uint64_t id = 0;
        while (dispatcher.attached()) {
            auto it = views_.upper_bound(id);
            if (it == views_.end() || it->first > limit) break;
            id = it->first;
            auto& v = it->second;
            if (v.close_pending) {
                v.close_pending = false;
                v.visible = false;
                remove_layer(v);
                v.callbacks->on_event(Event{EventKind::Close});
                continue;
            }
            if (!v.visible) continue;
            if (root_ && &v != root_ && !v.popup) {
                const float scale = raster_scale(*root_, v);
                if (scale != v.scale) {
                    v.scale = scale;
                    v.frame.bgra = nullptr;
                    Event dpi{EventKind::DpiChanged};
                    dpi.delta = scale;
                    v.callbacks->on_event(dpi);
                    if (!dispatcher.attached() || !views_.contains(id) || v.close_pending) continue;
                }
            }
            const auto now = Clock::now();
            if (now >= v.due) {
                v.due = Clock::time_point::max();
                Event tick{EventKind::Timer};
                tick.delta = std::chrono::duration<float, std::milli>(now - v.requested).count();
                v.callbacks->on_event(tick);
                if (!dispatcher.attached() || !views_.contains(id) || v.close_pending) continue;
            }
            if (!empty(v.dirty)) {
                Event paint{EventKind::Paint};
                paint.x = v.dirty.x;
                paint.y = v.dirty.y;
                paint.width = static_cast<int>(std::ceil(v.dirty.w));
                paint.height = static_cast<int>(std::ceil(v.dirty.h));
                v.dirty = {};
                v.callbacks->on_event(paint);
            }
        }
        if (dispatcher.attached()) publish();
        int wait = dispatcher.dispatch();
        const auto now = Clock::now();
        for (const auto& entry : views_) {
            const auto& v = entry.second;
            if (v.close_pending) return 0;
            if (!v.visible) continue;
            if (!empty(v.dirty) || v.due <= now) return 0;
            if (v.due == Clock::time_point::max()) continue;
            const int remaining = static_cast<int>(std::chrono::ceil<Millis>(v.due - now).count());
            if (wait < 0 || wait > remaining) wait = remaining;
        }
        return wait;
    }
    int window_action(void* native, WindowAction action) override {
        if (action == WindowAction::RequestClose && !view(native).close_pending) {
            // Already confirmed. Deliver from pump after the caller's event returns.
            view(native).close_pending = true;
            wake();
        }
        return 0;
    }
    bool wait_events(int timeout_ms) override {
        pollfd fd{pipe_[0], POLLIN, 0};
        return ::poll(&fd, 1, timeout_ms) >= 0 || errno == EINTR;
    }
    int run(Dispatcher& dispatcher) override {
        if (!root_) {
            report_error(ErrorCode::unavailable, "alg_run: use alg_engine_pump or alg_host_set_present");
            return -1;
        }
        while (root_ && dispatcher.attached()) {
            const int wait = pump(dispatcher);
            if (!root_ || !dispatcher.attached()) break;
            if (wait != 0 && !wait_events(wait)) return -1;
        }
        return 0;
    }
    void quit() override {}
    uint32_t thread_id() const override {
#if defined(__APPLE__)
        return pthread_mach_thread_np(pthread_self());
#elif defined(__ANDROID__)
        return static_cast<uint32_t>(gettid());
#else
        return static_cast<uint32_t>(syscall(SYS_gettid));
#endif
    }
    Capabilities capabilities() const override { return {"host", false, false, true, true}; }

    void set_cursor(void*, int) override {}
    PointF client_origin_on_screen(void*) override { return {}; }
    bool move_client_origin(void*, PointF) override { return false; }
    void activate_window(void*) override {}
    void raise_window(void*) override {}
    void ime_set_spot(void*, float, float, float, const char*, float) override {}
    void ime_notify(void*, bool) override {}
    bool ime_available(void*) const override { return false; }
    bool clipboard_get_text(std::string&) override { return false; }
    bool clipboard_set_text(void*, const std::string&) override { return false; }
    void set_drag_band(void*, const RectF&) override {}
    void set_resize_border(void*, int) override {}
    bool is_maximized(void*) override { return false; }
};
} // namespace

std::unique_ptr<Platform> create_platform() { return std::make_unique<HostPlatform>(); }

bool host_compositing(Platform& platform) {
    return static_cast<HostPlatform&>(platform).compositing();
}
bool host_present(Platform& platform, void* native, std::function<void(const HostFrame&)> fn) {
    return static_cast<HostPlatform&>(platform).set_present(native, std::move(fn));
}
bool host_back(Platform& platform, void* native) {
    return static_cast<HostPlatform&>(platform).back(native);
}
WindowCallbacks* host_input_window(Platform& platform, void* native) {
    const auto* v = static_cast<HostPlatform&>(platform).input_window(native);
    return v ? v->callbacks : nullptr;
}
bool host_pointer(Platform& platform, void* native, const PointerSample& sample) {
    return static_cast<HostPlatform&>(platform).pointer(native, sample);
}
void host_cancel(Platform& platform, void* native) {
    static_cast<HostPlatform&>(platform).cancel(native);
}

void skia_port::present_bgra(void* native, const SkPixmap& pixmap, const RectF& region,
                             std::vector<uint8_t>&) {
    auto& v = view(native);
    const int width = pixmap.width(), height = pixmap.height();
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384 || width * height > 16777216)
        return;
    const int stride = width * 4;
    const bool full = !v.frame.bgra || v.frame.width != width || v.frame.height != height;
    const int x = full ? 0 : static_cast<int>(region.x);
    const int y = full ? 0 : static_cast<int>(region.y);
    const int right = full ? width : static_cast<int>(region.x + region.w);
    const int bottom = full ? height : static_cast<int>(region.y + region.h);
    v.pixels.resize(static_cast<size_t>(height) * stride);
    for (int row = y; row < bottom; ++row)
        std::memcpy(v.pixels.data() + row * stride + x * 4, pixmap.addr(x, row), (right - x) * 4);
    v.frame = {v.pixels.data(), width, height, stride, v.frame.serial + 1,
               {float(x), float(y), float(right - x), float(bottom - y)}};
}
} // namespace alg
