// ============================================================================
//  Win32 平台后端：窗口类注册 / 子类化消息泵 / 鼠标 / DPI / COM 初始化
//
//  只做"平台"这一件事：不碰绘制、不认识 D2D。core 的 Window 通过
//  WindowCallbacks 拿到事件，因此这个文件反过来也不依赖 core。
//
//  子类化（SetWindowSubclass）而不是另造窗口过程：与 ExDUIR 同思路，
//  好处是可以与别人共存、可以安全链式传递 DefSubclassProc。
// ============================================================================
#include "backend/backend.h"

#include <windows.h>
#include <commctrl.h>
#include <ole2.h>          // OleInitialize / OleUninitialize（WIN32_LEAN_AND_MEAN 不含 OLE）
#include <windowsx.h>

#include <string>

// 启用 comctl32 v6：SetWindowSubclass / TrackMouseEvent 等行为的现代实现
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' " \
                        "version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace alg {
namespace {

constexpr wchar_t kWindowClassName[] = L"AlGUI.Window.v1";

std::wstring widen_utf8(std::string_view utf8) {
    if (utf8.empty()) return {};
    UINT flags = MB_ERR_INVALID_CHARS;
    int n = ::MultiByteToWideChar(CP_UTF8, flags, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (n <= 0) {
        flags = 0;                       // 容错：非法字节也不让整条路径失败
        n = ::MultiByteToWideChar(CP_UTF8, flags, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
        if (n <= 0) return {};
    }
    std::wstring out(static_cast<size_t>(n), L'\0');
    ::MultiByteToWideChar(CP_UTF8, flags, utf8.data(), static_cast<int>(utf8.size()), out.data(), n);
    return out;
}

/// 进程级 DPI 感知：Per-Monitor V2（Win10 1703+ 才有，动态取函数指针避免硬依赖）
void enable_per_monitor_dpi() {
    using SetPdaFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
    const HMODULE user32 = ::GetModuleHandleW(L"user32.dll");
    if (user32 == nullptr) return;
    const auto fn = reinterpret_cast<SetPdaFn>(::GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
    if (fn != nullptr) {
        fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);   // 需要 WINVER >= Win10（已在 CMake 里抬高）
    }
}

LRESULT CALLBACK WindowSubclassProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam,
                                    UINT_PTR subclass_id, DWORD_PTR ref_data) {
    auto* cb = reinterpret_cast<WindowCallbacks*>(ref_data);
    if (cb != nullptr) {
        switch (msg) {
            case WM_ERASEBKGND:
                return 1;                                  // 全自绘，禁止系统擦背景（防闪烁）
            case WM_PAINT:
                cb->on_paint();
                ::ValidateRect(hwnd, nullptr);
                return 0;
            case WM_SIZE:
                if (wparam != SIZE_MINIMIZED) {
                    cb->on_resize(static_cast<int>(LOWORD(lparam)), static_cast<int>(HIWORD(lparam)));
                }
                return 0;
            case WM_MOUSEMOVE: {
                TRACKMOUSEEVENT tme{};
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = hwnd;
                ::TrackMouseEvent(&tme);
                cb->on_mouse_move(static_cast<float>(GET_X_LPARAM(lparam)),
                                  static_cast<float>(GET_Y_LPARAM(lparam)), false);
                return 0;
            }
            case WM_MOUSELEAVE:
                cb->on_mouse_move(-1.0f, -1.0f, true);
                return 0;
            case WM_LBUTTONDOWN:
                ::SetCapture(hwnd);
                cb->on_mouse_down(static_cast<float>(GET_X_LPARAM(lparam)),
                                  static_cast<float>(GET_Y_LPARAM(lparam)));
                return 0;
            case WM_LBUTTONUP:
                if (::GetCapture() == hwnd) ::ReleaseCapture();
                cb->on_mouse_up(static_cast<float>(GET_X_LPARAM(lparam)),
                                static_cast<float>(GET_Y_LPARAM(lparam)));
                return 0;
            case WM_DESTROY:
                cb->on_close();
                ::PostQuitMessage(0);
                return 0;
            case WM_NCDESTROY:
                ::RemoveWindowSubclass(hwnd, WindowSubclassProc, subclass_id);
                break;                                     // 交给 DefSubclassProc 收尾
            default:
                break;
        }
    }
    return ::DefSubclassProc(hwnd, msg, wparam, lparam);
}

class Win32Platform final : public Platform {
public:
    bool init(std::string& err) override;
    void shutdown() override;

    void* create_window(const std::string& title_utf8, int w, int h,
                        WindowCallbacks& cb, std::string& err) override;
    void destroy_window(void* native) override;
    void show_window(void* native) override;
    void invalidate(void* native) override;
    SizeF client_size(void* native) override;

    int  run() override;
    void quit() override;
    uint32_t thread_id() const override;

private:
    HINSTANCE instance_ = nullptr;
    bool      ole_initialized_ = false;
    bool      class_registered_ = false;
};

bool Win32Platform::init(std::string& err) {
    enable_per_monitor_dpi();

    // OLE 初始化：WIC 需要 COM；同时为将来的拖放/剪贴板留好门
    const HRESULT hr = ::OleInitialize(nullptr);
    if (SUCCEEDED(hr)) {
        ole_initialized_ = true;
    } else if (hr != RPC_E_CHANGED_MODE) {      // 已被别人改成 MTA 之类：不致命
        err = "OleInitialize 失败";
        return false;
    }

    instance_ = ::GetModuleHandleW(nullptr);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = ::DefWindowProcW;         // 真正的过程由子类化挂上
    wc.hInstance = instance_;
    wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;                // 自绘
    wc.lpszClassName = kWindowClassName;

    if (::RegisterClassExW(&wc) == 0) {
        const DWORD last = ::GetLastError();
        if (last != ERROR_CLASS_ALREADY_EXISTS) {
            err = "RegisterClassExW 失败, GetLastError=" + std::to_string(last);
            return false;
        }
    }
    class_registered_ = true;
    return true;
}

void Win32Platform::shutdown() {
    if (ole_initialized_) {
        ::OleUninitialize();
        ole_initialized_ = false;
    }
}

void* Win32Platform::create_window(const std::string& title_utf8, int w, int h,
                                   WindowCallbacks& cb, std::string& err) {
    const std::wstring title = widen_utf8(title_utf8);

    const DWORD style = WS_OVERLAPPEDWINDOW;
    RECT rc{0, 0, w > 0 ? w : 800, h > 0 ? h : 600};
    ::AdjustWindowRectEx(&rc, style, FALSE, 0);         // 让"客户区"等于请求尺寸

    HWND hwnd = ::CreateWindowExW(0, kWindowClassName, title.c_str(), style,
                                  CW_USEDEFAULT, CW_USEDEFAULT,
                                  rc.right - rc.left, rc.bottom - rc.top,
                                  nullptr, nullptr, instance_, nullptr);
    if (hwnd == nullptr) {
        err = "CreateWindowExW 失败, GetLastError=" + std::to_string(::GetLastError());
        return nullptr;
    }

    if (!::SetWindowSubclass(hwnd, WindowSubclassProc, 1, reinterpret_cast<DWORD_PTR>(&cb))) {
        err = "SetWindowSubclass 失败";
        ::DestroyWindow(hwnd);
        return nullptr;
    }
    return hwnd;
}

void Win32Platform::destroy_window(void* native) {
    if (native == nullptr) return;
    ::DestroyWindow(static_cast<HWND>(native));
}

void Win32Platform::show_window(void* native) {
    if (native == nullptr) return;
    HWND hwnd = static_cast<HWND>(native);
    ::ShowWindow(hwnd, SW_SHOW);
    ::UpdateWindow(hwnd);
}

void Win32Platform::invalidate(void* native) {
    if (native == nullptr) return;
    ::InvalidateRect(static_cast<HWND>(native), nullptr, FALSE);
}

SizeF Win32Platform::client_size(void* native) {
    if (native == nullptr) return SizeF{};
    RECT rc{};
    if (!::GetClientRect(static_cast<HWND>(native), &rc)) return SizeF{};
    return SizeF{static_cast<float>(rc.right - rc.left), static_cast<float>(rc.bottom - rc.top)};
}

int Win32Platform::run() {
    MSG msg{};
    while (true) {
        const BOOL got = ::GetMessageW(&msg, nullptr, 0, 0);
        if (got == 0) break;             // WM_QUIT
        if (got == -1) return -1;
        ::TranslateMessage(&msg);
        ::DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

void Win32Platform::quit() {
    ::PostQuitMessage(0);
}

uint32_t Win32Platform::thread_id() const {
    return static_cast<uint32_t>(::GetCurrentThreadId());
}

} // namespace

std::unique_ptr<Platform> create_platform() {
    return std::make_unique<Win32Platform>();
}

} // namespace alg
