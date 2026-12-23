#include "access.h"
#include "../../extras/shared/abi_size.h"
#include "core/engine.h"
#include "core/native_host.h"
#include "core/widget.h"
#include "core/window.h"
#include <memory>
#include <unordered_map>

using namespace algui::abi;

// 跨平台原生客户区宿主
namespace {
alg_rect from_rect(const alg::RectF& r) noexcept { return alg_rect{r.x, r.y, r.w, r.h}; }

alg_native_handle to_c_native_handle(const alg::NativeHandle& h) noexcept {
    alg_native_handle out{};
    out.kind = static_cast<int32_t>(h.kind);
    out.handle = h.handle;
    out.display = h.display;
    return out;
}

alg::NativeHandle from_c_native_handle(const alg_native_handle& h) noexcept {
    alg::NativeHandle out{};
    out.kind = static_cast<alg::NativeKind>(h.kind);
    out.handle = h.handle;
    out.display = h.display;
    return out;
}

alg::NativeHost* as_native_host(alg_widget widget) {
    alg::Widget* w = as_widget(widget);
    if (w == nullptr || w->kind() != alg::WidgetKind::NativeHost) return nullptr;
    return static_cast<alg::NativeHost*>(w);
}

struct NativeHostCBridge {
    alg_native_host_adapter adapter{};
    void*                   user = nullptr;
    std::vector<alg_rect>   scratch_occluders;
};

std::unordered_map<const alg::NativeHost*, NativeHostCBridge>& native_host_bridges() {
    static std::unordered_map<const alg::NativeHost*, NativeHostCBridge> map;
    return map;
}

void fill_c_native_state(const alg::NativeHostSnapshot& snap,
                         std::vector<alg_rect>& scratch,
                         alg_native_host_state& out) {
    out.host = to_c_native_handle(snap.host);
    out.logical_rect = from_rect(snap.logical_rect);
    out.clip_rect = from_rect(snap.clip_rect);
    out.pixel_rect = from_rect(snap.pixel_rect);
    out.pixel_clip = from_rect(snap.pixel_clip);
    out.dpi_scale = snap.dpi_scale;
    out.visible = snap.visible ? 1 : 0;
    out.z_order = snap.z_order;
    scratch.resize(snap.occluders.size());
    for (size_t i = 0; i < snap.occluders.size(); ++i) {
        scratch[i] = from_rect(snap.occluders[i]);
    }
    out.occluders = scratch.empty() ? nullptr : scratch.data();
    out.occluder_count = static_cast<int32_t>(scratch.size());
}

void native_host_bridge_sync(alg::NativeHost& host, const alg::NativeHostSnapshot& snap, void*) {
    auto& bridges = native_host_bridges();
    auto it = bridges.find(&host);
    if (it == bridges.end() || it->second.adapter.on_sync == nullptr) return;
    alg::invoke_callback("native_host.on_sync", [&] {
        alg_native_host_state st{};
        fill_c_native_state(snap, it->second.scratch_occluders, st);
        it->second.adapter.on_sync(widget_handle(&host), &st, it->second.user);
    });
}

void native_host_bridge_focus(alg::NativeHost& host, bool focused, void*) {
    auto& bridges = native_host_bridges();
    auto it = bridges.find(&host);
    if (it == bridges.end() || it->second.adapter.on_focus == nullptr) return;
    alg::invoke_callback("native_host.on_focus", [&] { it->second.adapter.on_focus(widget_handle(&host), focused ? 1 : 0, it->second.user); });
}

void native_host_bridge_activate(alg::NativeHost& host, void*) {
    auto& bridges = native_host_bridges();
    auto it = bridges.find(&host);
    if (it == bridges.end() || it->second.adapter.on_activate == nullptr) return;
    alg::invoke_callback("native_host.on_activate", [&] { it->second.adapter.on_activate(widget_handle(&host), it->second.user); });
}

void native_host_bridge_attached_destroyed(alg::NativeHost& host, void*) {
    auto& bridges = native_host_bridges();
    auto it = bridges.find(&host);
    if (it == bridges.end() || it->second.adapter.on_attached_destroyed == nullptr) return;
    alg::invoke_callback("native_host.on_attached_destroyed", [&] { it->second.adapter.on_attached_destroyed(widget_handle(&host), it->second.user); });
}

void native_host_bridge_destroy(alg::NativeHost& host, void*) {
    auto& bridges = native_host_bridges();
    auto it = bridges.find(&host);
    if (it == bridges.end()) return;
    auto fn = it->second.adapter.on_destroy;
    void* user = it->second.user;
    bridges.erase(it);
    if (fn != nullptr) alg::invoke_callback("native_host.destroy", [&] { return fn(widget_handle(&host), user); });
}

} // namespace

extern "C" {

alg_native_handle ALG_CALL alg_window_native_handle_info(alg_window window) {
    alg::Window* w = as_window(window);
    if (w == nullptr) return alg_native_handle{};
    return to_c_native_handle(w->native_handle_info());
}

void ALG_CALL alg_window_sync_native_hosts(alg_window window) {
    if (alg::Window* w = as_window(window)) {
        w->sync_native_hosts();
    }
}

alg_widget ALG_CALL alg_native_host_create(alg_widget parent, const alg_rect* rect) {
    try {
        alg::Widget* p = as_widget(parent);
        if (p == 0) return 0;
        auto host = std::make_unique<alg::NativeHost>(p->engine());
        if (rect != nullptr) host->set_bounds(to_rect(*rect));
        alg::Widget* raw = p->add_child(std::move(host));
        if (raw != nullptr && raw->window() != nullptr) {
            raw->window()->sync_native_hosts();
        }
        return widget_handle(raw);
    } catch (...) {
        set_global_error("alg_native_host_create 异常");
        return 0;
    }
}

alg_native_handle ALG_CALL alg_native_host_handle(alg_widget host) {
    alg::NativeHost* h = as_native_host(host);
    return h != nullptr ? to_c_native_handle(h->host_handle()) : alg_native_handle{};
}

int32_t ALG_CALL alg_native_host_attach(alg_widget host, alg_native_handle child, uint32_t flags) {
    alg::NativeHost* h = as_native_host(host);
    if (h == nullptr) return 0;
    return h->attach(from_c_native_handle(child), flags) ? 1 : 0;
}

void ALG_CALL alg_native_host_detach(alg_widget host, int32_t restore_original) {
    if (alg::NativeHost* h = as_native_host(host)) {
        h->detach(restore_original != 0);
    }
}

alg_native_handle ALG_CALL alg_native_host_attached(alg_widget host) {
    alg::NativeHost* h = as_native_host(host);
    return h != nullptr ? to_c_native_handle(h->attached_handle()) : alg_native_handle{};
}

void ALG_CALL alg_native_host_set_adapter(alg_widget host,
                                          const alg_native_host_adapter* adapter,
                                          void* user) {
    alg::NativeHost* h = as_native_host(host);
    if (h == nullptr) return;
    auto& bridges = native_host_bridges();
    if (adapter == nullptr) {
        bridges.erase(h);
        h->set_adapter(alg::NativeHostAdapter{});
        return;
    }
    alg_native_host_adapter fields{};
    if (!algui::abi::read_prefix(adapter, fields, {
            offsetof(alg_native_host_adapter, on_focus),
            offsetof(alg_native_host_adapter, on_activate),
            offsetof(alg_native_host_adapter, on_attached_destroyed),
            offsetof(alg_native_host_adapter, on_destroy)}, algui::abi::ZeroSize::CurrentLayout)) {
        set_global_error("alg_native_host_set_adapter: struct_size 过小");
        return;
    }
    NativeHostCBridge& b = bridges[h];
    b.adapter = fields;
    b.user = user;
    alg::NativeHostAdapter core_adapter{};
    core_adapter.on_sync = &native_host_bridge_sync;
    core_adapter.on_focus = &native_host_bridge_focus;
    core_adapter.on_activate = &native_host_bridge_activate;
    core_adapter.on_attached_destroyed = &native_host_bridge_attached_destroyed;
    core_adapter.on_destroy = &native_host_bridge_destroy;
    h->set_adapter(core_adapter);
}

int32_t ALG_CALL alg_native_host_get_state(alg_widget host, alg_native_host_state* out_state,
                                           alg_rect* out_occluders, int32_t occluder_cap) {
    alg::NativeHost* h = as_native_host(host);
    if (h == nullptr || out_state == nullptr) return 0;
    const alg::NativeHostSnapshot& snap = h->snapshot();
    out_state->host = to_c_native_handle(snap.host);
    out_state->logical_rect = from_rect(snap.logical_rect);
    out_state->clip_rect = from_rect(snap.clip_rect);
    out_state->pixel_rect = from_rect(snap.pixel_rect);
    out_state->pixel_clip = from_rect(snap.pixel_clip);
    out_state->dpi_scale = snap.dpi_scale;
    out_state->visible = snap.visible ? 1 : 0;
    out_state->z_order = snap.z_order;
    const int32_t total = static_cast<int32_t>(snap.occluders.size());
    out_state->occluder_count = total;
    if (out_occluders != nullptr && occluder_cap > 0) {
        const int32_t copy_n = total < occluder_cap ? total : occluder_cap;
        for (int32_t i = 0; i < copy_n; ++i) {
            out_occluders[i] = from_rect(snap.occluders[static_cast<size_t>(i)]);
        }
        out_state->occluders = out_occluders;
    } else {
        out_state->occluders = nullptr;
    }
    return 1;
}

} // extern "C"
