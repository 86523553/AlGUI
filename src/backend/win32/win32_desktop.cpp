#include "backend/desktop.h"

#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <windowsx.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <utility>

namespace alg::desktop {
namespace {

Rect from_rect(RECT r) {
    return {r.left, r.top, r.right - r.left, r.bottom - r.top};
}

BOOL CALLBACK enumerate(HMONITOR monitor, HDC, LPRECT, LPARAM param) {
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(monitor, &info)) {
        auto& result = *reinterpret_cast<std::vector<Monitor>*>(param);
        try {
            result.push_back({from_rect(info.rcMonitor), from_rect(info.rcWork),
                              (info.dwFlags & MONITORINFOF_PRIMARY) != 0});
        } catch (...) { return FALSE; }
    }
    return TRUE;
}

UINT tray_message() {
    static const UINT message = RegisterWindowMessageW(L"AlGUI.TrayIcon.v1");
    return message;
}

UINT taskbar_created() {
    static const UINT message = RegisterWindowMessageW(L"TaskbarCreated");
    return message;
}

struct Subscription {
    Listener listener;
    NOTIFYICONDATAW icon{};
    bool version4 = false;
    bool suspended = false;
    bool closed = false;

    void remove() {
        if (!icon.hIcon) return;
        auto old = std::exchange(icon, NOTIFYICONDATAW{});
        version4 = false;
        Shell_NotifyIconW(NIM_DELETE, &old);
        DestroyIcon(old.hIcon);
    }

    void set_version() {
        icon.uVersion = NOTIFYICON_VERSION_4;
        version4 = Shell_NotifyIconW(NIM_SETVERSION, &icon) != FALSE;
    }

    void emit(Event event, int x = 0, int y = 0) const {
        // 回调允许注销自己或销毁窗口。
        try {
            if (auto notify = listener) notify(event, x, y);
        } catch (...) { /* C++ 异常不能越过窗口过程。 */ }
    }

    void tray_click(WPARAM wp, LPARAM lp) const {
        if (!icon.hIcon || (version4 ? HIWORD(lp) : wp) != icon.uID) return;
        POINT point{};
        if (version4) point = {GET_X_LPARAM(wp), GET_Y_LPARAM(wp)};
        else GetCursorPos(&point);
        const UINT code = LOWORD(lp);
        if (code == WM_LBUTTONDBLCLK) emit(Event::DoubleClick, point.x, point.y);
        else if (version4 ? (code == NIN_SELECT || code == NIN_KEYSELECT) : code == WM_LBUTTONUP)
            emit(Event::Click, point.x, point.y);
        else if (code == UINT(version4 ? WM_CONTEXTMENU : WM_RBUTTONUP))
            emit(Event::Context, point.x, point.y);
    }
};

// Shell 通知和应用回调均可同步重入，WM_NCDESTROY 只释放窗口持有的引用。
using SubscriptionRef = std::shared_ptr<Subscription>;

LRESULT CALLBACK desktop_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data) {
    auto* slot = reinterpret_cast<SubscriptionRef*>(data);
    const auto keep_alive = *slot;
    auto& state = *keep_alive;
    if (msg == WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd, desktop_proc, id);
        delete slot;
        state.closed = true;
        state.remove();
        return DefSubclassProc(hwnd, msg, wp, lp);
    }
    if (msg && msg == tray_message()) {
        state.tray_click(wp, lp);
        return 0;
    }
    if (msg && msg == taskbar_created() && state.icon.hIcon) {
        if (Shell_NotifyIconW(NIM_ADD, &state.icon) && !state.closed) state.set_version();
    }
    switch (msg) {
        case WM_THEMECHANGED:
        case WM_SYSCOLORCHANGE:
            state.emit(Event::ThemeChanged);
            break;
        case WM_SETTINGCHANGE:
            if (wp == SPI_SETWORKAREA) state.emit(Event::DisplayChanged);
            else if (!lp || lstrcmpiW(reinterpret_cast<LPCWSTR>(lp), L"ImmersiveColorSet") == 0)
                state.emit(Event::ThemeChanged);
            break;
        case WM_DISPLAYCHANGE:
            state.emit(Event::DisplayChanged);
            break;
        case WM_POWERBROADCAST:
            if (wp == PBT_APMSUSPEND) {
                state.suspended = true;
                state.emit(Event::Suspend);
            } else if (wp == PBT_APMRESUMEAUTOMATIC || (wp == PBT_APMRESUMESUSPEND && state.suspended)) {
                state.suspended = false;
                state.emit(Event::Resume);
            }
            break;
    }
    return state.closed ? 0 : DefSubclassProc(hwnd, msg, wp, lp);
}

SubscriptionRef subscription(HWND hwnd, bool create) {
    DWORD_PTR data = 0;
    if (GetWindowSubclass(hwnd, desktop_proc, 1, &data)) return *reinterpret_cast<SubscriptionRef*>(data);
    if (!create) return nullptr;
    auto state = std::make_shared<Subscription>();
    auto slot = std::make_unique<SubscriptionRef>(state);
    if (!SetWindowSubclass(hwnd, desktop_proc, 1, reinterpret_cast<DWORD_PTR>(slot.get()))) return nullptr;
    slot.release();
    return state;
}

HICON make_icon(const uint8_t* pixels, int width, int height) {
    BITMAPINFO dib{};
    dib.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    dib.bmiHeader.biWidth = width;
    dib.bmiHeader.biHeight = -height;
    dib.bmiHeader.biPlanes = 1;
    dib.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP color = CreateDIBSection(nullptr, &dib, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!color) return nullptr;
    std::memcpy(bits, pixels, width * height * 4);
    ICONINFO info{};
    info.fIcon = TRUE;
    info.hbmColor = color;
    info.hbmMask = CreateBitmap(width, height, 1, 1, nullptr);
    HICON icon = info.hbmMask ? CreateIconIndirect(&info) : nullptr;
    if (info.hbmMask) DeleteObject(info.hbmMask);
    DeleteObject(color);
    return icon;
}
} // namespace

std::vector<Monitor> monitors(void*) {
    std::vector<Monitor> result;
    if (!EnumDisplayMonitors(nullptr, nullptr, enumerate, reinterpret_cast<LPARAM>(&result))) result.clear();
    return result;
}

bool get_bounds(void* native, Rect& rect) {
    HWND hwnd = static_cast<HWND>(native);
    RECT bounds{};
    if (IsIconic(hwnd) || IsZoomed(hwnd)) {
        WINDOWPLACEMENT where{};
        where.length = sizeof(where);
        if (!GetWindowPlacement(hwnd, &where)) return false;
        bounds = where.rcNormalPosition;
        // 普通顶层窗口的 rcNormalPosition 是工作区坐标，工具窗使用桌面坐标。
        if (!(GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW)) {
            MONITORINFO monitor{};
            monitor.cbSize = sizeof(monitor);
            if (!GetMonitorInfoW(MonitorFromRect(&bounds, MONITOR_DEFAULTTONEAREST), &monitor)) return false;
            OffsetRect(&bounds, monitor.rcWork.left - monitor.rcMonitor.left, monitor.rcWork.top - monitor.rcMonitor.top);
        }
    } else if (!GetWindowRect(hwnd, &bounds)) return false;
    rect = from_rect(bounds);
    return true;
}

bool set_bounds(void* native, Rect rect) {
    HWND hwnd = static_cast<HWND>(native);
    if (IsIconic(hwnd) || IsZoomed(hwnd)) return false;
    const auto move = [&] {
        return SetWindowPos(hwnd, nullptr, rect.x, rect.y, rect.w, rect.h, SWP_NOZORDER | SWP_NOACTIVATE) != FALSE;
    };
    // 跨屏时 WM_DPICHANGED 的建议矩形可能覆盖这次定位。
    UINT dpi = GetDpiForWindow(hwnd);
    if (!move() || !IsWindow(hwnd)) return false;
    return dpi == GetDpiForWindow(hwnd) || move();
}

Theme theme(void*) {
    DWORD light = 0, bytes = sizeof(light);
    const auto status = RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &bytes);
    if (status == ERROR_SUCCESS) return light ? Theme::Light : Theme::Dark;
    return status == ERROR_FILE_NOT_FOUND ? Theme::Light : Theme::Unknown;
}

bool listen(void* native, Listener listener) {
    auto state = subscription(static_cast<HWND>(native), bool(listener));
    if (!state) return !listener;
    state->listener = std::move(listener);
    return true;
}

bool set_tray(void* native, const uint8_t* bgra, int width, int height, const char* tooltip) {
    HWND hwnd = static_cast<HWND>(native);
    auto state = subscription(hwnd, true);
    if (!state || !tray_message()) return false;
    NOTIFYICONDATAW icon{};
    icon.cbSize = sizeof(icon);
    icon.hWnd = hwnd;
    icon.uID = 1;
    icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    icon.uCallbackMessage = tray_message();
    const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, tooltip, -1, nullptr, 0);
    if (!n) return false;
    std::wstring text(n, 0);
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, tooltip, -1, text.data(), n);
    size_t len = std::min(text.size() - 1, std::size(icon.szTip) - 1);
    if (len && IS_HIGH_SURROGATE(text[len - 1])) --len;
    std::copy_n(text.data(), len, icon.szTip);
    icon.hIcon = make_icon(bgra, width, height);
    if (!icon.hIcon) return false;
    const HICON old = state->icon.hIcon;
    const bool modified = old && Shell_NotifyIconW(NIM_MODIFY, &icon);
    if ((!modified && !Shell_NotifyIconW(NIM_ADD, &icon)) || state->closed || state->icon.hIcon != old) {
        DestroyIcon(icon.hIcon);
        return false;
    }
    state->icon = icon;
    if (!modified) state->set_version();
    if (old) DestroyIcon(old);
    return true;
}

void remove_tray(void* native) {
    if (auto state = subscription(static_cast<HWND>(native), false)) state->remove();
}
} // namespace alg::desktop
