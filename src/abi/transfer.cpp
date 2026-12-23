#include <algui/algui_transfer.h>

#include "core/error.h"
#include "core/engine.h"
#include "core/window.h"

#include <algorithm>
#include <cstring>
#include <string_view>

namespace {

alg::Window* resolve_window(alg_window id) {
    return static_cast<alg::Window*>(alg::window_handles().get(id, alg::HandleTag::Window));
}

bool valid_mime(const char* mime) {
    if (!mime) return false;
    const std::string_view name(mime);
    const auto slash = name.find('/');
    return name.size() <= 255 && slash != std::string_view::npos && slash && slash + 1 < name.size()
        && std::all_of(name.begin(), name.end(), [](unsigned char c) { return c > 32 && c < 127; });
}

}  // namespace

int32_t ALG_CALL alg_clipboard_set_data(alg_window window, const alg_clipboard_item* items,
                                        int32_t count) try {
    auto* w = resolve_window(window);
    if (!w || !items || count <= 0 || count > 64) return 0;
    alg::ClipboardData formats;
    size_t remaining = alg::kTransferLimit;
    for (int32_t i = 0; i < count; ++i) {
        const auto& item = items[i];
        // Arrays have no stride argument. Never advance using a mismatched element size.
        if (item.struct_size < sizeof(item) || (count > 1 && item.struct_size != sizeof(item)) ||
            !valid_mime(item.mime) || !item.data ||
            item.size <= 0 || static_cast<size_t>(item.size) > remaining) return 0;
        if (std::any_of(formats.begin(), formats.end(),
                        [&](const auto& f) { return f.first == item.mime; })) return 0;
        remaining -= item.size;
        formats.emplace_back(item.mime, std::string(static_cast<const char*>(item.data), item.size));
    }
    return w->engine().platform().clipboard_set_data(w->native_handle(), std::move(formats));
} catch (...) { return 0; }

int32_t ALG_CALL alg_clipboard_get_data(alg_window window, const char* mime,
                                        void* buf, int32_t cap) try {
    auto* w = resolve_window(window);
    if (!w || !valid_mime(mime) || cap < 0) return 0;
    std::string data;
    if (!w->engine().platform().clipboard_get_data(mime, data) ||
        data.empty() || data.size() > alg::kTransferLimit) return 0;
    if (buf) {
        if (static_cast<size_t>(cap) < data.size()) return 0;
        std::memcpy(buf, data.data(), data.size());
    }
    return static_cast<int32_t>(data.size());
} catch (...) { return 0; }

int32_t ALG_CALL alg_window_set_drop_files_handler(alg_window window, alg_drop_files_fn fn,
                                                   void* user) try {
    auto* w = resolve_window(window);
    if (!w) return 0;
    alg::FileDropHandler handler;
    if (fn) {
        handler = [=](const std::vector<std::string>& paths, float x, float y) {
            if (!resolve_window(window) || paths.empty()) return;
            std::vector<const char*> names;
            names.reserve(paths.size());
            for (const auto& path : paths) names.push_back(path.c_str());
            alg::invoke_callback("transfer", [&] { fn(window, names.data(), static_cast<int32_t>(names.size()), x, y, user); });
        };
    }
    return w->engine().platform().set_drop_files_handler(w->native_handle(), std::move(handler));
} catch (...) { return 0; }
