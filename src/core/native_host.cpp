#include "core/native_host.h"

#include "core/engine.h"
#include "core/style_names.h"
#include "core/window.h"

namespace alg {

NativeHost::NativeHost(Engine& engine) : Widget(engine, WidgetKind::NativeHost) {
    set_focusable(true);
    set_bg(rgba(0, 0, 0, 0));
}

NativeHost::~NativeHost() {
    tearing_down_ = true;
    if (adapter_.on_destroy != nullptr) {
        auto fn = adapter_.on_destroy;
        void* user = adapter_.user;
        adapter_.on_destroy = nullptr;
        fn(*this, user);
    }
    if (Window* w = window()) {
        w->unregister_native_host(this);
    }
    destroy_platform_host();
}

void NativeHost::paint(Canvas& c) {
    // 离屏 PNG 导出或无平台宿主时按背景色占位绘制，避免画面留白洞
    const Color fill = style_values().color(style_names::kBackground, bg());
    if (fill.a > 0) {
        c.fill_rect(bounds(), fill);
    }
}

bool NativeHost::on_widget_event(const WidgetEventInfo& info) {
    if (info.kind == WidgetEventKind::FocusIn) {
        if (adapter_.on_focus != nullptr) adapter_.on_focus(*this, true, adapter_.user);
        // 由原生子窗点击触发的激活不反抢子控件焦点；程序化/Tab 聚焦时把 OS 焦点交给原生宿主
        if (!in_native_activate_ && platform_host_ != nullptr) {
            engine().platform().native_host_focus(platform_host_);
        }
        return true;
    }
    if (info.kind == WidgetEventKind::FocusOut) {
        if (adapter_.on_focus != nullptr) adapter_.on_focus(*this, false, adapter_.user);
        return true;
    }
    return false;
}

void NativeHost::on_window_changed(Window* prev, Window* next) {
    if (prev == next) return;
    if (prev != nullptr) {
        prev->unregister_native_host(this);
    }
    // 跨窗迁移（如 Dock 浮出）时保留外部已挂载子窗，待新视口建好后再挂回
    NativeHandle prev_attached = attached_handle();
    const uint32_t prev_flags = attach_flags_;
    if (prev_attached.kind != NativeKind::None && next != nullptr) {
        if (platform_host_ != nullptr) {
            engine().platform().native_host_detach(platform_host_, false);
        }
    }
    destroy_platform_host();

    if (next != nullptr) {
        create_platform_host(next);
        next->register_native_host(this);
        if (prev_attached.kind != NativeKind::None && platform_host_ != nullptr) {
            attach(prev_attached, prev_flags);
        }
        next->sync_native_hosts();
    }
}

void NativeHost::create_platform_host(Window* w) {
    if (w == nullptr || w->native_handle() == nullptr || platform_host_ != nullptr) return;
    NativeHostCallbacks cb{};
    cb.on_activate = &NativeHost::on_platform_activate;
    cb.on_attached_destroyed = &NativeHost::on_platform_attached_destroyed;
    cb.user = this;
    platform_host_ = engine().platform().create_native_host(w->native_handle(), cb, host_handle_);
    snapshot_.host = host_handle_;
}

void NativeHost::destroy_platform_host() {
    if (platform_host_ != nullptr) {
        void* doomed = platform_host_;
        platform_host_ = nullptr;
        host_handle_ = {};
        snapshot_.host = {};
        engine().platform().destroy_native_host(doomed);
    }
}

bool NativeHost::attach(const NativeHandle& child, uint32_t flags) {
    if (platform_host_ == nullptr && window() != nullptr) {
        create_platform_host(window());
    }
    if (platform_host_ == nullptr) return false;
    if (!engine().platform().native_host_attach(platform_host_, child, flags)) return false;
    attach_flags_ = flags;
    if (window() != nullptr) window()->sync_native_hosts();
    return true;
}

void NativeHost::detach(bool restore_original) {
    if (platform_host_ == nullptr) return;
    engine().platform().native_host_detach(platform_host_, restore_original);
}

NativeHandle NativeHost::attached_handle() const {
    if (platform_host_ == nullptr) return NativeHandle{};
    return engine().platform().native_host_attached(platform_host_);
}

void NativeHost::set_adapter(const NativeHostAdapter& adapter) {
    adapter_ = adapter;
    if (window() != nullptr) window()->sync_native_hosts();
}

void NativeHost::apply_sync(const NativeHostSnapshot& snap, Color bg, void* higher_platform_host) {
    snapshot_ = snap;
    snapshot_.host = host_handle_;
    if (platform_host_ != nullptr) {
        NativeHostSyncState ps{};
        ps.pixel_rect = snapshot_.pixel_rect;
        ps.pixel_clip = snapshot_.pixel_clip;
        ps.dpi_scale = snapshot_.dpi_scale;
        ps.visible = snapshot_.visible;
        ps.z_order = snapshot_.z_order;
        ps.background = bg;
        ps.occluders = snapshot_.occluders.empty() ? nullptr : snapshot_.occluders.data();
        ps.occluder_count = static_cast<int32_t>(snapshot_.occluders.size());
        ps.higher_native_host = higher_platform_host;
        engine().platform().sync_native_host(platform_host_, ps);
    }
    if (adapter_.on_sync != nullptr) {
        adapter_.on_sync(*this, snapshot_, adapter_.user);
    }
}

void NativeHost::detach_for_window_close() {
    if (platform_host_ != nullptr && (attach_flags_ & kNativeAttachRestoreOnDetach) != 0) {
        engine().platform().native_host_detach(platform_host_, true);
    }
}

void NativeHost::handle_native_activate() {
    if (tearing_down_ || destroy_pending() || in_native_activate_) return;
    in_native_activate_ = true;
    // 沿祖先链广播激活，MDI 子窗通过注册的回调置顶并记录焦点。
    notify_ancestors(true);
    if (Window* w = window()) {
        w->set_focus(this);
        w->sync_native_hosts();
        w->invalidate();
    }
    if (adapter_.on_activate != nullptr) {
        adapter_.on_activate(*this, adapter_.user);
    }
    in_native_activate_ = false;
}

void NativeHost::handle_attached_destroyed() {
    if (tearing_down_) return;
    if (adapter_.on_attached_destroyed != nullptr) {
        adapter_.on_attached_destroyed(*this, adapter_.user);
    }
}

void NativeHost::on_platform_activate(void* user) {
    if (auto* self = static_cast<NativeHost*>(user)) {
        self->handle_native_activate();
    }
}

void NativeHost::on_platform_attached_destroyed(void* user) {
    if (auto* self = static_cast<NativeHost*>(user)) {
        self->handle_attached_destroyed();
    }
}

} // namespace alg
