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

/// 无边框窗口（自绘标题栏）的额外状态。
/// 拖拽带与缩放边宽度由 core 给（**客户区**坐标），这里只负责把它们翻译成 WM_NCHITTEST 的返回值。
struct ChromeState {
    bool frameless = false;
    bool has_band = false;
    RECT drag_band{0, 0, 0, 0};
    int  resize_border = 8;
};

std::unordered_map<HWND, ChromeState> g_chrome;

/// Win11 的 DWM 圆角偏好。为什么要走系统而不是自己画圆角：
/// 自绘圆角意味着画布要带 alpha（premultiplied），而 **ClearType 需要不透明渲染目标** ——
/// 于是中文小字只能用灰度抗锯齿、明显发虚（ExDUIR 那个 dashboard 就是这条路，
/// README 里专门记了"换字体 + 最小字号提到 12"来硬扛）。
/// 交给 DWM 的话，画布保持不透明：圆角、投影、清晰文字三者都能要。
/// Win10 上没有这个属性，调用失败即忽略（窗口就是直角，其余照常）。
void enable_dwm_round_corners(HWND hwnd, bool enable) {
    const HMODULE dwm = ::LoadLibraryW(L"dwmapi.dll");
    if (dwm == nullptr) return;
    using SetAttrFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    const auto set_attr = reinterpret_cast<SetAttrFn>(::GetProcAddress(dwm, "DwmSetWindowAttribute"));
    if (set_attr != nullptr) {
        const DWORD kCornerPreference = 33;                       // DWMWA_WINDOW_CORNER_PREFERENCE
        const DWORD value = enable ? 2u : 1u;                     // DWMWCP_ROUND / DWMWCP_DONOTROUND
        set_attr(hwnd, kCornerPreference, &value, sizeof(value));
    }
    ::FreeLibrary(dwm);
}

/// 最大化区域要按**工作区**算：无边框窗口带 WS_THICKFRAME 时，系统默认会让它盖住任务栏
/// （经典坑：最大化后底下一半被任务栏压住、或者内容溢出屏幕几个像素）。
void adjust_maximized_rect(HWND hwnd, MINMAXINFO* info) {
    const HMONITOR monitor = ::MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!::GetMonitorInfoW(monitor, &mi)) return;
    const RECT work = mi.rcWork;
    const RECT full = mi.rcMonitor;
    info->ptMaxPosition.x = work.left - full.left;
    info->ptMaxPosition.y = work.top - full.top;
    info->ptMaxSize.x = work.right - work.left;
    info->ptMaxSize.y = work.bottom - work.top;
    // 也限制最大跟踪尺寸，免得"拖到屏幕上方自动最大化"时算错
    info->ptMaxTrackSize.x = info->ptMaxSize.x;
    info->ptMaxTrackSize.y = info->ptMaxSize.y;
}

/// 归一化按键：VK_* → alg::Key（core 只认归一化后的键）
Key map_vk(WPARAM vk) {
    switch (vk) {
        case VK_TAB:      return Key::Tab;
        case VK_SPACE:    return Key::Space;
        case VK_RETURN:   return Key::Enter;
        case VK_ESCAPE:   return Key::Escape;
        case VK_LEFT:     return Key::Left;
        case VK_RIGHT:    return Key::Right;
        case VK_UP:       return Key::Up;
        case VK_DOWN:     return Key::Down;
        // 编辑类控件要用的键。注意 VK_BACK 与 WM_CHAR 的 '\b' 是**同一个物理键的两条消息**：
        // 这里映射成 Key::Backspace（删除动作），WM_CHAR 那条会被下面的控制字符过滤掉，
        // 于是"退格"只有一条路径 —— 两库那种"键和字符都插一遍"的双份输入就是这样来的。
        case VK_BACK:     return Key::Backspace;
        case VK_DELETE:   return Key::Delete;
        case VK_HOME:     return Key::Home;
        case VK_END:      return Key::End;
        default:          return Key::Unknown;
    }
}

/// UTF-16 → UTF-8（平台边界转换；内核一律 UTF-8）
std::string narrow_utf16(std::wstring_view utf16) {
    if (utf16.empty()) return {};
    const int n = ::WideCharToMultiByte(CP_UTF8, 0, utf16.data(), static_cast<int>(utf16.size()),
                                        nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(static_cast<size_t>(n), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, utf16.data(), static_cast<int>(utf16.size()), out.data(), n,
                          nullptr, nullptr);
    return out;
}

/// 代理对的另一半：WM_CHAR 送来的是 **UTF-16 码元**，BMP 之外的字符会是连续两条消息
/// （高位代理 + 低位代理）。不拼回去就会让 emoji 一进来就被劈成两个非法码元 ——
/// 这正是 XCGUI "一个 wchar_t 一个 item" 那套的根因，不能在后端重复它。
/// 状态放在匿名命名空间的线程局部里：它只在"相邻两条 WM_CHAR"之间有意义。
thread_local wchar_t g_pending_high_surrogate = 0;

/// 把一条 WM_CHAR 转成 UTF-8 文本；返回空串表示"这不是字符"（控制字符或代理对被拆开）
std::string char_message_to_utf8(wchar_t unit) {
    // 控制字符一律不当文本：回车/退格/Tab/Esc 各自有 Key 事件（见 map_vk），
    // 否则同一个键会既触发动作又被插进文本里
    if (unit < 0x20 || unit == 0x7F) {
        g_pending_high_surrogate = 0;
        return {};
    }

    if (unit >= 0xD800 && unit <= 0xDBFF) {          // 高位代理：先存着，等配对
        g_pending_high_surrogate = unit;
        return {};
    }
    if (unit >= 0xDC00 && unit <= 0xDFFF) {          // 低位代理
        const wchar_t high = g_pending_high_surrogate;
        g_pending_high_surrogate = 0;
        if (high == 0) return {};                    // 落单的低位代理：丢弃（不产生非法 UTF-8）
        const wchar_t pair[2] = {high, unit};
        return narrow_utf16(std::wstring_view(pair, 2));
    }
    g_pending_high_surrogate = 0;
    const wchar_t one[1] = {unit};
    return narrow_utf16(std::wstring_view(one, 1));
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
    const auto chrome_it = g_chrome.find(hwnd);
    const bool frameless = chrome_it != g_chrome.end() && chrome_it->second.frameless;
    if (cb != nullptr) {
        Event ev;
        switch (msg) {
            // ---- 无边框窗口（自绘标题栏）的四条消息 ----
            // 配方就是一句：**客户区撑满整个窗口**（WM_NCCALCSIZE 返回 0），
            // 圆角/投影交给 DWM，拖拽与缩放在 WM_NCHITTEST 里按 core 给的带子回答。
            case WM_NCCALCSIZE:
                if (frameless && wparam == TRUE) {
                    // 客户区撑满整窗；但**最大化**时不能用"窗口矩形"当客户区：
                    // WS_THICKFRAME 的窗口在最大化时会比工作区大一圈（四周各多一个边框厚度），
                    // 直接用就会顶到屏幕外面去。所以最大化时干脆把客户区**设成显示器工作区** ——
                    // 这比"减掉边框厚度"稳（不用猜 SM_CXSIZEFRAME/CXPADDEDBORDER 的组合，
                    // 那笔减法在 125% DPI 下还会跟任务栏位置打架）。
                    auto* params = reinterpret_cast<NCCALCSIZE_PARAMS*>(lparam);
                    if (::IsZoomed(hwnd)) {
                        MONITORINFO mi{};
                        mi.cbSize = sizeof(mi);
                        if (::GetMonitorInfoW(::MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST),
                                              &mi)) {
                            params->rgrc[0] = mi.rcWork;
                        }
                    }
                    return 0;
                }
                break;
            case WM_NCHITTEST: {
                if (!frameless || chrome_it == g_chrome.end()) break;
                const ChromeState& chrome = chrome_it->second;
                RECT window_rect{};
                ::GetWindowRect(hwnd, &window_rect);
                const int w = window_rect.right - window_rect.left;
                const int h = window_rect.bottom - window_rect.top;
                const int x = GET_X_LPARAM(lparam) - window_rect.left;
                const int y = GET_Y_LPARAM(lparam) - window_rect.top;

                // 1) 边缘缩放带（最大化时不给：贴着屏幕边缘拖会误触）
                const int border = chrome.resize_border;
                if (border > 0 && !::IsZoomed(hwnd)) {
                    const bool left = x < border, right = x >= w - border;
                    const bool top = y < border, bottom = y >= h - border;
                    if (top && left) return HTTOPLEFT;
                    if (top && right) return HTTOPRIGHT;
                    if (bottom && left) return HTBOTTOMLEFT;
                    if (bottom && right) return HTBOTTOMRIGHT;
                    if (left) return HTLEFT;
                    if (right) return HTRIGHT;
                    if (top) return HTTOP;
                    if (bottom) return HTBOTTOM;
                }
                // 2) 拖拽带：按住这里 = 拖窗口（对应系统标题栏的行为：双击最大化也照搬）
                if (chrome.has_band) {
                    POINT pt{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
                    ::ScreenToClient(hwnd, &pt);
                    if (pt.x >= chrome.drag_band.left && pt.x < chrome.drag_band.right &&
                        pt.y >= chrome.drag_band.top && pt.y < chrome.drag_band.bottom) {
                        return HTCAPTION;
                    }
                }
                break;                       // 其余交给 DefSubclassProc → HTCLIENT
            }
            case WM_NCACTIVATE:
                if (frameless) return TRUE;  // 不要系统去画非客户区（激活时闪一下标题栏）
                break;
            case WM_NCPAINT:
                if (frameless) return 0;
                break;
            case WM_GETMINMAXINFO:
                if (frameless) adjust_maximized_rect(hwnd, reinterpret_cast<MINMAXINFO*>(lparam));
                break;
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
                // 滚轮消息里的坐标是**屏幕**坐标（其它鼠标消息是客户区坐标）——
                // 必须转成客户区，否则"滚轮投给指针下的控件"会投错人（嵌套滚动区直接失效）
                {
                    POINT pt{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
                    ::ScreenToClient(hwnd, &pt);
                    ev.kind = EventKind::Wheel;
                    ev.x = static_cast<float>(pt.x);
                    ev.y = static_cast<float>(pt.y);
                    ev.delta = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wparam)) / WHEEL_DELTA;
                    post(cb, ev);
                }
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
            case WM_CHAR: {
                // 字符输入。WM_CHAR 由 TranslateMessage 从 WM_KEYDOWN 派生（消息循环里已经调过），
                // 所以这里拿到的就是"最终该插入的字符"——粘字符、输入法、Alt 码都走这一条。
                const std::string utf8 = char_message_to_utf8(static_cast<wchar_t>(wparam));
                if (utf8.empty()) return 0;              // 控制字符/半个代理对：不是文本
                ev.kind = EventKind::TextInput;
                ev.text_utf8 = utf8.c_str();             // 生命周期到 post() 返回为止（同步调用）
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
                g_chrome.erase(hwnd);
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
                        const WindowStyle& style, WindowCallbacks& cb, std::string& err) override;
    void destroy_window(void* native) override;
    void show_window(void* native) override;
    void invalidate(void* native) override;
    void invalidate_rect(void* native, const RectF& region) override;
    void set_cursor(void* native, int cursor) override;
    SizeF client_size(void* native) override;
    void request_frame(void* native, float delay_ms) override;
    void cancel_frame(void* native) override;
    void set_drag_band(void* native, const RectF& band) override;
    void set_resize_border(void* native, int pixels) override;
    int  window_action(void* native, WindowAction action) override;
    bool is_maximized(void* native) override;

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
                                   const WindowStyle& style, WindowCallbacks& cb, std::string& err) {
    const std::wstring title = widen_utf8(title_utf8);

    // 无边框自绘标题栏的标准配方：
    //   WS_POPUP      —— 不要系统标题栏
    //   WS_THICKFRAME —— 保留系统的**缩放边**与投影（客户区靠 WM_NCCALCSIZE 撑满整窗）
    //   MIN/MAXBOX    —— 让 ShowWindow(SW_MAXIMIZE)、双击标题栏等行为照常
    DWORD style_bits = WS_OVERLAPPEDWINDOW;
    if (style.frameless) {
        style_bits = WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX;
    }
    if (!style.resizable) style_bits &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
    if (!style.frameless && !style.resizable) style_bits &= ~WS_SIZEBOX;

    RECT rc{0, 0, w > 0 ? w : 800, h > 0 ? h : 600};
    if (!style.frameless) {
        ::AdjustWindowRectEx(&rc, style_bits, FALSE, 0);   // 让"客户区"等于请求尺寸
    }

    HWND hwnd = ::CreateWindowExW(0, kWindowClassName, title.c_str(), style_bits,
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
    ChromeState chrome{};
    chrome.frameless = style.frameless;
    g_chrome[hwnd] = chrome;
    if (style.frameless) {
        enable_dwm_round_corners(hwnd, true);
        // 关键一步：**子类化是在 CreateWindowExW 之后才挂上的**，所以窗口创建期间那次
        // WM_NCCALCSIZE 走的是系统默认算法 —— 客户区已经被系统边框吃掉一圈。
        // SWP_FRAMECHANGED 强制重新算一次客户区，让"撑满整窗"立刻生效，
        // 否则 core 在创建后马上取到的客户区尺寸就是错的（自检抓到：946x606 而不是 960x620）。
        // 注意：这里会**同步**发一次 WM_SIZE，而此刻 core 还没拿到原生句柄 ——
        // core 的 ensure_surface 因此加了"没有 native 就不建表面"的守卫（见 window.cpp）。
        ::SetWindowPos(hwnd, nullptr, 0, 0, rc.right - rc.left, rc.bottom - rc.top,
                       SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
    return hwnd;
}

void Win32Platform::destroy_window(void* native) {
    if (native == nullptr) return;
    HWND hwnd = static_cast<HWND>(native);
    g_frames.erase(hwnd);
    g_chrome.erase(hwnd);
    ::DestroyWindow(hwnd);
}

void Win32Platform::set_drag_band(void* native, const RectF& band) {
    if (native == nullptr) return;
    HWND hwnd = static_cast<HWND>(native);
    ChromeState& chrome = g_chrome[hwnd];
    if (empty(band)) {
        chrome.has_band = false;
        return;
    }
    chrome.has_band = true;
    chrome.drag_band = RECT{static_cast<LONG>(band.x), static_cast<LONG>(band.y),
                            static_cast<LONG>(band.x + band.w), static_cast<LONG>(band.y + band.h)};
}

void Win32Platform::set_resize_border(void* native, int pixels) {
    if (native == nullptr) return;
    g_chrome[static_cast<HWND>(native)].resize_border = pixels > 0 ? pixels : 0;
}

int Win32Platform::window_action(void* native, WindowAction action) {
    if (native == nullptr) return 0;
    HWND hwnd = static_cast<HWND>(native);
    switch (action) {
        case WindowAction::Minimize:
            ::ShowWindow(hwnd, SW_MINIMIZE);
            return 0;
        case WindowAction::ToggleMaximize:
            ::ShowWindow(hwnd, ::IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE);
            return ::IsZoomed(hwnd) ? 1 : 0;
        case WindowAction::RequestClose:
            // 走消息队列：Close 事件照常发给 core，由它决定什么时候真的销毁
            ::PostMessageW(hwnd, WM_CLOSE, 0, 0);
            return 0;
        case WindowAction::ToggleTopmost: {
            const bool topmost = (::GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
            ::SetWindowPos(hwnd, topmost ? HWND_NOTOPMOST : HWND_TOPMOST, 0, 0, 0, 0,
                           SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            return topmost ? 0 : 1;
        }
    }
    return 0;
}

bool Win32Platform::is_maximized(void* native) {
    if (native == nullptr) return false;
    return ::IsZoomed(static_cast<HWND>(native)) != 0;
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
