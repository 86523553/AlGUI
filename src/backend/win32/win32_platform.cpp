// ============================================================================
//  Win32 平台后端：窗口类注册 / 子类化消息泵 / 鼠标 / 键盘 / 光标 / 帧调度 / DPI
//
//  职责边界：只做"把原生消息翻译成归一化 Event"，以及窗口生命周期。
//  它不认识 core 的控件，也不认识 D2D —— 它是窗口和消息的唯一入口与出口。
//
//  子类化（SetWindowSubclass）而不是另造窗口过程：与 ExDUIR 同思路，
//  好处是可以与别人共存、可以安全链式传递 DefSubclassProc。
// ============================================================================
#include "backend/backend.h"

#include <windows.h>
#include <commctrl.h>
#include <ole2.h>          // OleInitialize / OleUninitialize（WIN32_LEAN_AND_MEAN 不含 OLE）
#include <windowsx.h>

#include <chrono>
#include <string>
#include <string_view>
#include <unordered_map>

// 启用 comctl32 v6：SetWindowSubclass / TrackMouseEvent 等行为的现代实现
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' " \
                        "version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace alg {
namespace {

constexpr wchar_t kWindowClassName[] = L"AlGUI.Window.v1";
constexpr wchar_t kCursorProp[] = L"AlGUI.WantCursor";
constexpr UINT_PTR kFrameTimerId = 1;

/// 窗口级的帧调度状态（一次一帧：触发后由 core 决定是否续帧）
struct FrameState {
    float delay_ms = 16.0f;
    bool  pending = false;
    std::chrono::steady_clock::time_point requested_at{};   ///< 用于实测帧间隔
};

std::unordered_map<HWND, FrameState> g_frames;

/// 归一化按键：VK_* → alg::Key（core 只认归一化后的键）
Key map_vk(WPARAM vk) {
    switch (vk) {
        case VK_TAB:    return Key::Tab;
        case VK_SPACE:  return Key::Space;
        case VK_RETURN: return Key::Enter;
        case VK_ESCAPE: return Key::Escape;
        case VK_LEFT:   return Key::Left;
        case VK_RIGHT:  return Key::Right;
        case VK_UP:     return Key::Up;
        case VK_DOWN:   return Key::Down;
        default:        return Key::Unknown;
    }
}

HCURSOR load_cursor(int cursor) {
    switch (cursor) {
        case static_cast<int>(Cursor::Hand): return ::LoadCursorW(nullptr, IDC_HAND);
        case static_cast<int>(Cursor::Text): return ::LoadCursorW(nullptr, IDC_IBEAM);
        default:                             return ::LoadCursorW(nullptr, IDC_ARROW);
    }
}

/// UTF-8 → UTF-16（平台边界的转换；内核一律 UTF-8）
/// 严格模式失败时退到容错模式，避免一个非法字节让整条路径失败
std::wstring widen_utf8(std::string_view utf8) {
    if (utf8.empty()) return {};
    UINT flags = MB_ERR_INVALID_CHARS;
    int n = ::MultiByteToWideChar(CP_UTF8, flags, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (n <= 0) {
        flags = 0;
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
        fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    }
}

void post(WindowCallbacks* cb, const Event& ev) {
    if (cb != nullptr) cb->on_event(ev);
}

LRESULT CALLBACK WindowSubclassProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam,
                                    UINT_PTR subclass_id, DWORD_PTR ref_data) {
    auto* cb = reinterpret_cast<WindowCallbacks*>(ref_data);
    if (cb != nullptr) {
        Event ev;
        switch (msg) {
            case WM_ERASEBKGND:
                return 1;                                  // 全自绘，禁止系统擦背景（防闪烁）
            case WM_PAINT: {
                // 用系统给的更新区（rcPaint）当脏区：系统会自动合并重叠的失效区域，
                // 于是 core 只需要重绘这么一小块，而不是每帧整窗重绘
                PAINTSTRUCT ps{};
                ::BeginPaint(hwnd, &ps);
                const int pw = ps.rcPaint.right - ps.rcPaint.left;
                const int ph = ps.rcPaint.bottom - ps.rcPaint.top;
                if (pw > 0 && ph > 0) {
                    ev.kind = EventKind::Paint;
                    ev.x = static_cast<float>(ps.rcPaint.left);
                    ev.y = static_cast<float>(ps.rcPaint.top);
                    ev.width = pw;
                    ev.height = ph;
                    post(cb, ev);
                }
                ::EndPaint(hwnd, &ps);
                return 0;
            }
            case WM_SIZE:
                if (wparam == SIZE_MINIMIZED) return 0;
                ev.kind = EventKind::Resize;
                ev.width = static_cast<int>(LOWORD(lparam));
                ev.height = static_cast<int>(HIWORD(lparam));
                post(cb, ev);
                return 0;
            case WM_MOUSEMOVE: {
                TRACKMOUSEEVENT tme{};
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = hwnd;
                ::TrackMouseEvent(&tme);
                ev.kind = EventKind::PointerMove;
                ev.x = static_cast<float>(GET_X_LPARAM(lparam));
                ev.y = static_cast<float>(GET_Y_LPARAM(lparam));
                post(cb, ev);
                return 0;
            }
            case WM_MOUSELEAVE:
                ev.kind = EventKind::PointerLeave;
                post(cb, ev);
                return 0;
            case WM_LBUTTONDOWN:
                ::SetCapture(hwnd);
                ev.kind = EventKind::PointerDown;
                ev.x = static_cast<float>(GET_X_LPARAM(lparam));
                ev.y = static_cast<float>(GET_Y_LPARAM(lparam));
                post(cb, ev);
                return 0;
            case WM_LBUTTONUP:
                if (::GetCapture() == hwnd) ::ReleaseCapture();
                ev.kind = EventKind::PointerUp;
                ev.x = static_cast<float>(GET_X_LPARAM(lparam));
                ev.y = static_cast<float>(GET_Y_LPARAM(lparam));
                post(cb, ev);
                return 0;
            case WM_MOUSEWHEEL:
                ev.kind = EventKind::Wheel;
                ev.delta = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wparam)) / WHEEL_DELTA;
                post(cb, ev);
                return 0;
            case WM_KEYDOWN: {
                const Key key = map_vk(wparam);
                if (key == Key::Unknown) return 0;
                ev.kind = EventKind::KeyDown;
                ev.key = key;
                ev.shift = (::GetKeyState(VK_SHIFT) & 0x8000) != 0;
                ev.ctrl = (::GetKeyState(VK_CONTROL) & 0x8000) != 0;
                ev.alt = (::GetKeyState(VK_MENU) & 0x8000) != 0;
                post(cb, ev);
                return 0;
            }
            case WM_SETFOCUS:
                ev.kind = EventKind::FocusGained;
                post(cb, ev);
                return 0;
            case WM_KILLFOCUS:
                ev.kind = EventKind::FocusLost;
                post(cb, ev);
                return 0;
            case WM_TIMER:
                if (wparam == kFrameTimerId) {
                    // 一次一帧：先停表，由 core 决定是否续帧（与 X11 侧语义一致）
                    ::KillTimer(hwnd, kFrameTimerId);
                    float dt = 16.0f;
                    const auto now = std::chrono::steady_clock::now();
                    if (const auto it = g_frames.find(hwnd); it != g_frames.end()) {
                        it->second.pending = false;
                        // 用**实测**间隔而不是请求值：Windows 定时器粒度约 15.6ms，
                        // 用请求值会让动画忽快忽慢
                        const float measured = std::chrono::duration<float, std::milli>(
                                                   now - it->second.requested_at).count();
                        dt = (measured > 0.0f && measured < 200.0f) ? measured : it->second.delay_ms;
                    }
                    ev.kind = EventKind::Timer;
                    ev.delta = dt;
                    post(cb, ev);
                    return 0;
                }
                break;
            case WM_SETCURSOR: {
                // 光标由 core 的 Window 在悬停变化时设置，这里负责在系统询问时维持住
                const auto want = reinterpret_cast<HCURSOR>(::GetPropW(hwnd, kCursorProp));
                if (want != nullptr) {
                    ::SetCursor(want);
                    return TRUE;
                }
                break;
            }
            case WM_DESTROY:
                g_frames.erase(hwnd);
                ev.kind = EventKind::Close;
                post(cb, ev);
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
    void invalidate_rect(void* native, const RectF& region) override;
    void set_cursor(void* native, int cursor) override;
    SizeF client_size(void* native) override;
    void request_frame(void* native, float delay_ms) override;
    void cancel_frame(void* native) override;

    int  run() override;
    void quit() override;
    uint32_t thread_id() const override;

    Capabilities capabilities() const override;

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
    g_frames.clear();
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
    g_frames[hwnd] = FrameState{};
    return hwnd;
}

void Win32Platform::destroy_window(void* native) {
    if (native == nullptr) return;
    HWND hwnd = static_cast<HWND>(native);
    g_frames.erase(hwnd);
    ::DestroyWindow(hwnd);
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

void Win32Platform::invalidate_rect(void* native, const RectF& region) {
    if (native == nullptr) return;
    RECT rc{static_cast<LONG>(region.x), static_cast<LONG>(region.y),
            static_cast<LONG>(region.x + region.w + 0.999f),
            static_cast<LONG>(region.y + region.h + 0.999f)};
    ::InvalidateRect(static_cast<HWND>(native), &rc, FALSE);   // FALSE：背景自绘
}

void Win32Platform::set_cursor(void* native, int cursor) {
    if (native == nullptr) return;
    HWND hwnd = static_cast<HWND>(native);
    HCURSOR handle = load_cursor(cursor);
    // 存成窗口属性：WM_SETCURSOR 时用它维持光标，窗口销毁自动清理
    ::SetPropW(hwnd, kCursorProp, reinterpret_cast<HANDLE>(handle));
    ::SetCursor(handle);
}

SizeF Win32Platform::client_size(void* native) {
    if (native == nullptr) return SizeF{};
    RECT rc{};
    if (!::GetClientRect(static_cast<HWND>(native), &rc)) return SizeF{};
    return SizeF{static_cast<float>(rc.right - rc.left), static_cast<float>(rc.bottom - rc.top)};
}

void Win32Platform::request_frame(void* native, float delay_ms) {
    if (native == nullptr) return;
    HWND hwnd = static_cast<HWND>(native);
    FrameState& state = g_frames[hwnd];
    state.delay_ms = delay_ms > 0.0f ? delay_ms : 1.0f;
    state.pending = true;
    state.requested_at = std::chrono::steady_clock::now();
    ::SetTimer(hwnd, kFrameTimerId, static_cast<UINT>(state.delay_ms + 0.5f), nullptr);
}

void Win32Platform::cancel_frame(void* native) {
    if (native == nullptr) return;
    HWND hwnd = static_cast<HWND>(native);
    ::KillTimer(hwnd, kFrameTimerId);
    if (const auto it = g_frames.find(hwnd); it != g_frames.end()) it->second.pending = false;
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

Capabilities Win32Platform::capabilities() const {
    // Win10+ + Per-Monitor V2 DPI；帧调度用 SetTimer（一次一帧语义）
    return Capabilities{"win32 + comctl32 v6", /*gpu*/ false, /*color_emoji*/ false,
                        /*frame_scheduling*/ true, /*dpi_awareness*/ true};
}

} // namespace

std::unique_ptr<Platform> create_platform() {
    return std::make_unique<Win32Platform>();
}

} // namespace alg
