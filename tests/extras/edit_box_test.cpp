// ============================================================================
//  编辑框 + 字符输入通路的断言测试
//
//  为什么单独一个测试程序（而不是塞进 demo 自检）：
//  这条链路的正确性几乎全在"边界"上 —— 字符簇边界、光标边界、最大长度边界、
//  只读边界。这些用返回值断言最清楚，不需要窗口像素，跑得也快。
//  渲染与窗口像素由 demo 的 --selftest / --window-selftest 覆盖。
//
//  要钉死的行为：
//    * 字符真的走到**焦点控件**（不是窗口、也不是别的控件）
//    * 焦点进/出事件（光标闪烁的开关）在所有聚焦来源下都发生
//    * 光标按**字符簇**走：组合音标 / ZWJ 连字 / 肤色 / 旗帜 / 非 BMP emoji 都是一个"字符"
//    * 退格/删除只删一个簇，且绝不会删掉半个 UTF-8 序列
//    * 最大长度按簇截断（宁可少插，不插半个）
//    * 只读不改值；密码掩码不破坏真实值
//    * 空格/回车被编辑框认领（不会触发"激活"），Tab 放行（焦点导航），Escape 放行（清焦点）
//    * 光标闪烁由帧调度驱动（注入 tick 就能看到相位翻转）
//    * JSON + CSS 能直接生成并配置编辑框（声明式层一行都没改）
// ============================================================================
#include <algui/algui.h>
#include <algui/algui_extras.h>

#if defined(ALGUI_EDIT_TEST_HAS_DECL)
#  include "decl/document.h"
#endif

#include <cstdio>
#include <cstring>
#include <exception>
#include <string>

#if defined(_WIN32)
// 只有最后那段"真后端路径"需要它：往窗口发 WM_CHAR，验证平台层到控件的整条链路。
// 测试程序可以用平台头（库本身不行 —— 那才是"后端只在 src/backend/"这条规则的边界）。
#  include <windows.h>
#elif defined(__linux__)
// 同理：用 XSendEvent 往自己的窗口发真 X11 按键事件
#  include <X11/Xlib.h>
#  include <X11/keysym.h>
#endif

namespace {

int g_failures = 0;

void check(bool ok, const char* name, const std::string& detail = {}) {
    std::printf("[edit] %-58s %s%s%s\n", name, ok ? "OK" : "不符 ✘",
                detail.empty() ? "" : "  ", detail.c_str());
    if (!ok) ++g_failures;
}

std::string hex(alg_color c) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", c.r, c.g, c.b);
    return buf;
}

// ---------------------------------------------------------------------------
//  最小回显控件：验证"字符真的进来了"这一段
//  它什么都不画，只记录收到的事件 —— 先把输入通路单独钉死，再谈编辑框本体
// ---------------------------------------------------------------------------
struct EchoState {
    int32_t inputs;        ///< 收到几次字符输入
    int32_t focus_in;
    int32_t focus_out;
    int32_t key_downs;
    char    last[128];     ///< 最后一次收到的字符（UTF-8）
};

int32_t ALG_CALL echo_proc(alg_widget* self, int32_t event,
                           const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<EchoState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;
    switch (event) {
        case ALG_WE_INIT:                       // user_data 是零初始化原始内存：全部写实
            state->inputs = 0;
            state->focus_in = 0;
            state->focus_out = 0;
            state->key_downs = 0;
            state->last[0] = '\0';
            return 1;
        case ALG_WE_TEXT_INPUT:
            ++state->inputs;
            std::snprintf(state->last, sizeof(state->last), "%s",
                          info->text_utf8 != nullptr ? info->text_utf8 : "");
            return 1;
        case ALG_WE_FOCUS_IN:
            ++state->focus_in;
            return 1;
        case ALG_WE_FOCUS_OUT:
            ++state->focus_out;
            return 1;
        case ALG_WE_KEY_DOWN:
            ++state->key_downs;
            return 0;
        default:
            return 0;
    }
}

std::string text_of(alg_widget* widget) {
    const char* text = widget != nullptr ? alg_widget_get_text(widget) : nullptr;
    return text != nullptr ? std::string(text) : std::string();
}

#if defined(__linux__)
/// 往自己的窗口里发一条**真 X11 按键事件**（XSendEvent）。
/// 为什么这样而不是 xdotool/XTEST：不需要在目标机上装任何东西（libX11 本来就在链），
/// 事件也走完全相同的通道（XNextEvent → dispatch → 平台层 → core → 焦点控件）。
/// 注意：XLookupString 是按 keycode + 修饰键查**服务器键盘映射**得到 keysym 的，
/// 所以只能发键盘映射里真有的键（ASCII 与功能键）；0x01000000 起的 Unicode 键区没有键位，
/// 这条测试覆盖不到（那一段只有人眼审查 + Windows 侧 WM_CHAR 的代理对测试作参照）。
void send_keysym(Display* display, Window window, KeySym keysym, unsigned state) {
    const KeyCode code = XKeysymToKeycode(display, keysym);
    if (code == 0) return;                       // 键盘映射里没有这个键：跳过，不当成失败
    XKeyEvent key{};
    key.type = KeyPress;
    key.display = display;
    key.window = window;
    key.root = DefaultRootWindow(display);
    key.subwindow = None;
    key.time = CurrentTime;
    key.x = 1;
    key.y = 1;
    key.x_root = 1;
    key.y_root = 1;
    key.same_screen = True;
    key.keycode = code;
    key.state = state;
    XSendEvent(display, window, False, KeyPressMask, reinterpret_cast<XEvent*>(&key));
    XFlush(display);
}

/// 从 X 服务器侧找到自己刚显示出来的那个窗口。
/// 为什么要绕这一下：`alg_window_native_handle()` 在 X11 上目前返回的是**后端内部对象指针**，
/// 不是 XID（Windows 上它确实是 HWND）。要给 X11 侧做互操作（输入法候选窗定位、
/// 设置 WM 属性…）得先把这个口子补成真 XID，那是独立一步 —— 这里用"root 的子窗口里
/// 尺寸对得上的那个"先认领自己，找不到就跳过，不当失败。
Window find_own_window(Display* display, int width, int height) {
    ::Window root = DefaultRootWindow(display);
    ::Window parent = 0;
    ::Window* children = nullptr;
    unsigned count = 0;
    if (XQueryTree(display, root, &root, &parent, &children, &count) == 0) return 0;
    Window found = 0;
    for (unsigned i = 0; i < count; ++i) {
        XWindowAttributes attributes{};
        if (XGetWindowAttributes(display, children[i], &attributes) == 0) continue;
        if (attributes.map_state != IsViewable) continue;
        if (attributes.width == width && attributes.height == height) {
            found = children[i];
            break;
        }
    }
    if (children != nullptr) XFree(children);
    return found;
}

/// 队列最后放一条 WM_DELETE_WINDOW：消息循环处理完前面那些键就退出（X 事件是 FIFO）
void send_close(Display* display, Window window) {
    const Atom wm_delete = XInternAtom(display, "WM_DELETE_WINDOW", False);
    XEvent event{};
    event.type = ClientMessage;
    event.xclient.window = window;
    event.xclient.message_type = wm_delete;
    event.xclient.format = 32;
    event.xclient.data.l[0] = static_cast<long>(wm_delete);
    XSendEvent(display, window, False, NoEventMask, &event);
    XFlush(display);
}
#endif

// 常用的几个"一个字符"（都是**一个字符簇**，但字节数各不相同）：
constexpr const char* kCombining = "a\xCC\x81";                  // a + U+0301 组合尖音符
constexpr const char* kZwjFamily = "\xF0\x9F\x91\xA8\xE2\x80\x8D"  // 👨 ZWJ
                                   "\xF0\x9F\x91\xA9\xE2\x80\x8D"  // 👩 ZWJ
                                   "\xF0\x9F\x91\xA7";             // 👧
constexpr const char* kFlag       = "\xF0\x9F\x87\xA8\xF0\x9F\x87\xB3";   // 🇨🇳 两个区域指示符
constexpr const char* kSkinTone   = "\xF0\x9F\x91\x8D\xF0\x9F\x8F\xBD";   // 👍🏽
constexpr const char* kEmoji      = "\xF0\x9F\x98\x80";                   // 😀 非 BMP
constexpr const char* kCjk        = "\xE4\xBD\xA0";                       // 你（3 字节一个簇）

int run_checks() {
    alg_engine_desc engine_desc{};
    engine_desc.struct_size = sizeof(engine_desc);
    engine_desc.default_font_utf8 = "Microsoft YaHei UI";
    engine_desc.default_font_size = 15.0f;
    alg_engine* engine = alg_engine_create(&engine_desc);
    if (engine == nullptr) {
        std::printf("[edit] 引擎创建失败: %s\n", alg_last_error(nullptr));
        return 1;
    }

    alg_window_desc window_desc{};
    window_desc.struct_size = sizeof(window_desc);
    window_desc.title_utf8 = "edit box test";
    window_desc.width = 640;
    window_desc.height = 480;
    alg_window* window = alg_window_create(engine, &window_desc);
    if (window == nullptr) {
        std::printf("[edit] 窗口创建失败: %s\n", alg_last_error(engine));
        alg_engine_destroy(engine);
        return 1;
    }
    alg_widget* root = alg_window_root(window);

    // ---- 扩展控件的注册（编辑框就在这一批里，内核没有它的任何代码） ----
    const int32_t registered = algui_extras_register(engine);
    check(registered == 12,
          "扩展控件类注册 12 个（图标/图片 · 编辑框 · 第二批 5 个 · 滚动与布局 4 个）",
          std::to_string(registered));

    // ---- 1) 最小回显控件：字符输入真的投给了焦点控件 ----
    alg_widget_class echo_class{};
    echo_class.struct_size = sizeof(echo_class);
    echo_class.class_name_utf8 = "edit_test.echo";
    echo_class.user_data_size = sizeof(EchoState);
    echo_class.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    echo_class.cursor = ALG_CURSOR_TEXT;
    echo_class.proc = &echo_proc;
    const int32_t echo_registered = alg_widget_class_register(engine, &echo_class);

    const alg_rect echo_rect{10.0f, 10.0f, 200.0f, 32.0f};
    alg_widget* echo = echo_registered ? alg_widget_create_ex(root, "edit_test.echo", &echo_rect)
                                       : nullptr;
    auto* echo_state = static_cast<EchoState*>(echo != nullptr ? alg_widget_user_data(echo) : nullptr);

    check(echo != nullptr && echo_state != nullptr, "回显控件创建成功");
    if (echo == nullptr || echo_state == nullptr) {
        alg_engine_destroy(engine);
        return 1;
    }

    // 没有焦点控件时字符被丢弃（不是崩溃、也不会跑到窗口层去）
    alg_window_inject_text(window, "丢弃");
    check(echo_state->inputs == 0, "没有焦点控件时字符被丢弃（不投给任何控件）",
          std::to_string(echo_state->inputs));

    alg_widget_set_focus(echo);
    check(echo_state->focus_in == 1, "聚焦投出 ALG_WE_FOCUS_IN", std::to_string(echo_state->focus_in));

    alg_window_inject_text(window, kCjk);
    check(echo_state->inputs == 1 && echo_state->last == std::string(kCjk),
          "注入的 UTF-8 原样到达焦点控件", echo_state->last);

    alg_window_inject_text(window, kEmoji);
    check(echo_state->inputs == 2 && echo_state->last == std::string(kEmoji),
          "非 BMP emoji 也原样到达（代理对没被劈开）", echo_state->last);

    // 焦点转移：旧的收到 FocusOut，新的收到 FocusIn
    alg_widget* edit = alg_widget_create_ex(root, ALGUI_CLASS_EDIT_BOX, &echo_rect);
    if (edit != nullptr) {
        const alg_rect edit_rect{10.0f, 60.0f, 260.0f, 36.0f};   // 具名量：不能对临时量取地址
        alg_widget_set_bounds(edit, &edit_rect);
    }
    check(edit != nullptr, "编辑框创建成功（algui.edit_box）");

    algui_edit_box_focus(edit);
    check(echo_state->focus_out == 1, "失去焦点投出 ALG_WE_FOCUS_OUT",
          std::to_string(echo_state->focus_out));
    check(alg_window_focused_widget(window) == edit, "编辑框拿到了焦点");

    // 焦点已转移：字符现在只进编辑框
    const int32_t echo_inputs_before = echo_state->inputs;
    alg_window_inject_text(window, "hello");
    check(echo_state->inputs == echo_inputs_before, "焦点转移后字符不再进旧控件");
    check(text_of(edit) == "hello", "字符进了编辑框（值就在控件自己的文本里）", text_of(edit));

    // ---- 2) 编辑框：控制键 ----
    const int32_t edits_after_typing = algui_edit_box_edit_count(edit);
    check(edits_after_typing == 1, "插入算一次修改", std::to_string(edits_after_typing));
    check(algui_edit_box_caret(edit) == 5 && algui_edit_box_length(edit) == 5,
          "光标在末尾、长度按字符簇 = 5");

    alg_window_inject_key(window, ALG_KEY_HOME, 0);
    check(algui_edit_box_caret(edit) == 0, "Home → 光标回到开头");
    alg_window_inject_key(window, ALG_KEY_DELETE, 0);
    check(text_of(edit) == "ello", "Delete 删掉光标后的一个字符", text_of(edit));
    alg_window_inject_key(window, ALG_KEY_END, 0);
    check(algui_edit_box_caret(edit) == 4, "End → 光标到末尾");
    alg_window_inject_key(window, ALG_KEY_BACKSPACE, 0);
    check(text_of(edit) == "ell", "退格删掉一个字符", text_of(edit));
    alg_window_inject_key(window, ALG_KEY_LEFT, 0);
    alg_window_inject_key(window, ALG_KEY_LEFT, 0);
    check(algui_edit_box_caret(edit) == 1, "左移两次从位置 3 到 1");
    alg_window_inject_key(window, ALG_KEY_LEFT, 0);
    check(algui_edit_box_caret(edit) == 0, "再左移一次到达开头");
    alg_window_inject_key(window, ALG_KEY_LEFT, 0);
    check(algui_edit_box_caret(edit) == 0, "已经在开头时左移不动");

    // 插入到中间：光标位置就是插入点
    alg_window_inject_key(window, ALG_KEY_RIGHT, 0);
    alg_window_inject_text(window, "X");
    check(text_of(edit) == "eXll", "字符插在光标处（不是永远追加到末尾）", text_of(edit));
    check(algui_edit_box_caret(edit) == 2, "插入后光标跟到插入内容之后");

    // ---- 3) 字符簇：光标与删除都以"用户眼里的一个字符"为单位 ----
    struct ClusterCase { const char* text; const char* name; };
    const ClusterCase cases[] = {
        {kCjk, "中文（3 字节/簇）"},
        {kEmoji, "非 BMP emoji（代理对）"},
        {kCombining, "组合音标（2 个码点 = 1 簇）"},
        {kZwjFamily, "ZWJ 连字（家庭 emoji）"},
        {kSkinTone, "肤色修饰"},
        {kFlag, "旗帜（两个区域指示符）"},
    };
    for (const ClusterCase& c : cases) {
        alg_widget_set_text(edit, c.text);
        algui_edit_box_set_caret(edit, 0);
        const int32_t length = algui_edit_box_length(edit);
        // ① 光标从末尾左移一格必须落到 0（一整个簇）
        algui_edit_box_set_caret(edit, length);
        alg_window_inject_key(window, ALG_KEY_LEFT, 0);
        const int32_t caret_after = algui_edit_box_caret(edit);
        // ② 在末尾退格必须把整簇删掉（不会剩下半个）
        algui_edit_box_set_caret(edit, length);
        alg_window_inject_key(window, ALG_KEY_BACKSPACE, 0);
        const std::string remaining = text_of(edit);
        const bool ok = (length == 1) && (caret_after == 0) && remaining.empty();
        const std::string case_name = std::string("一个字符簇 = 一个字符：") + c.name;
        check(ok, case_name.c_str(),
              "长度=" + std::to_string(length) + " 左移后光标=" + std::to_string(caret_after) +
                  " 退格后='" + remaining + "'");
    }

    // ---- 4) 最大长度：按簇、按整簇截断 ----
    algui_edit_box_set_max_length(edit, 3);
    alg_widget_set_text(edit, "");
    algui_edit_box_set_caret(edit, 0);
    alg_window_inject_text(window, "abcdef");
    check(text_of(edit) == "abc", "最大长度 3：多出来的字符被截掉", text_of(edit));
    const int32_t edits_at_limit = algui_edit_box_edit_count(edit);
    alg_window_inject_text(window, "ghi");
    check(text_of(edit) == "abc" && algui_edit_box_edit_count(edit) == edits_at_limit,
          "已经到上限：不再算一次修改（也不重绘）");

    alg_widget_set_text(edit, "");
    algui_edit_box_set_caret(edit, 0);
    const std::string four_emoji = std::string(kEmoji) + kEmoji + kEmoji + kEmoji;
    alg_window_inject_text(window, four_emoji.c_str());
    check(text_of(edit) == std::string(kEmoji) + kEmoji + kEmoji,
          "上限 3 个簇时插 4 个 emoji：截在第 3 个簇上，不会插进半个", text_of(edit));
    algui_edit_box_set_max_length(edit, 0);
    check(alg_widget_style_number(edit, ALGUI_STYLE_MAX_LENGTH, -1.0f, ALG_STYLE_ANY_STATE) == 0.0f,
          "最大长度 <= 0 = 不限");

    // ---- 5) 只读：认领输入但不动值 ----
    alg_widget_set_text(edit, "locked");
    algui_edit_box_set_readonly(edit, 1);
    algui_edit_box_set_caret(edit, 6);
    const int32_t edits_readonly = algui_edit_box_edit_count(edit);
    alg_window_inject_text(window, "!");
    alg_window_inject_key(window, ALG_KEY_BACKSPACE, 0);
    check(text_of(edit) == "locked" && algui_edit_box_edit_count(edit) == edits_readonly,
          "只读：插入与退格都不改值", text_of(edit));
    alg_window_inject_key(window, ALG_KEY_HOME, 0);
    check(algui_edit_box_caret(edit) == 0, "只读仍可移动光标（只读 ≠ 禁用）");
    algui_edit_box_set_readonly(edit, 0);

    // ---- 6) 密码掩码：只在绘制时替换，值始终是明文 ----
    alg_widget_set_text(edit, "");
    algui_edit_box_set_password(edit, 1);
    alg_window_inject_text(window, "秘密123");
    check(text_of(edit) == "秘密123", "密码模式取回的是明文（掩码只在绘制时做）", text_of(edit));
    check(algui_edit_box_length(edit) == 5, "密码模式下长度仍按字符簇算",
          std::to_string(algui_edit_box_length(edit)));
    algui_edit_box_set_password(edit, 0);

    // ---- 7) 空格/回车被认领，Tab/Escape 放行 ----
    alg_widget_set_text(edit, "");
    algui_edit_box_set_caret(edit, 0);
    alg_window_inject_key(window, ALG_KEY_SPACE, 0);      // 空格：KeyDown 被认领
    alg_window_inject_text(window, " ");                  // 字符由 TEXT_INPUT 插进来
    check(text_of(edit) == " " && alg_window_focused_widget(window) == edit,
          "空格被编辑框认领（没有触发窗口的'激活'逻辑，也没丢焦点）", text_of(edit));
    alg_window_inject_key(window, ALG_KEY_ENTER, 0);
    check(text_of(edit) == " ", "单行框：回车不插入换行", text_of(edit));

    alg_window_inject_key(window, ALG_KEY_TAB, 0);
    check(alg_window_focused_widget(window) != edit, "Tab 放行 → 焦点导航照常工作");
    algui_edit_box_focus(edit);
    alg_window_inject_key(window, ALG_KEY_ESCAPE, 0);
    check(alg_window_focused_widget(window) == nullptr, "Escape 放行 → 焦点被清空（有路退出编辑）");

    // ---- 8) 光标闪烁由帧调度驱动 ----
    algui_edit_box_focus(edit);
    const int32_t visible_at_focus = algui_edit_box_caret_visible(edit);
    alg_window_inject_tick(window, 300.0f);               // 半周期 500ms：还在"亮"的相位
    const int32_t visible_mid = algui_edit_box_caret_visible(edit);
    alg_window_inject_tick(window, 300.0f);               // 累计 600ms > 500ms：翻到"灭"
    const int32_t visible_off = algui_edit_box_caret_visible(edit);
    alg_window_inject_tick(window, 500.0f);               // 累计 1100ms → 100ms：又亮回来
    const int32_t visible_on = algui_edit_box_caret_visible(edit);
    check(visible_at_focus == 1 && visible_mid == 1 && visible_off == 0 && visible_on == 1,
          "闪烁相位按 dt 翻转（聚焦即亮 → 灭 → 亮）",
          std::to_string(visible_at_focus) + std::to_string(visible_mid) +
              std::to_string(visible_off) + std::to_string(visible_on));

    alg_widget_set_style_number(edit, ALGUI_STYLE_CARET_BLINK, 0.0f, ALG_STYLE_ANY_STATE);
    alg_window_inject_tick(window, 2000.0f);
    check(algui_edit_box_caret_visible(edit) == 1, "caret-blink: 0 → 常亮（也就不要帧调度）");
    alg_widget_reset_style(edit, ALGUI_STYLE_CARET_BLINK);

    // 失去焦点后不再闪烁：光标不画，帧也停（tick 返回 0）
    alg_widget_set_focus(echo);
    alg_window_inject_tick(window, 2000.0f);
    check(algui_edit_box_caret_visible(edit) == 1, "失焦后 tick 不再推进相位（说明帧时钟已停）");

    // ---- 9) 外部改文本（alg_widget_set_text / JSON 的 text）后光标自动夹回簇边界 ----
    algui_edit_box_focus(edit);
    alg_widget_set_text(edit, std::string(kEmoji).c_str());     // 4 字节的单个簇
    algui_edit_box_set_caret(edit, 9);                          // 越界的光标位置
    check(algui_edit_box_caret(edit) == 1, "越界光标被夹到末尾（并按簇计）",
          std::to_string(algui_edit_box_caret(edit)));
    alg_widget_set_text(edit, "ab");
    check(algui_edit_box_caret(edit) == 1 || algui_edit_box_caret(edit) == 2,
          "文本被换短后光标不会停在越界处",
          std::to_string(algui_edit_box_caret(edit)));

    // ---- 10) 类型校验：把别的控件句柄传给编辑框 setter 必须被静默拒绝 ----
    algui_edit_box_set_max_length(echo, 5);
    algui_edit_box_set_password(echo, 1);
    const int32_t bad_length = algui_edit_box_length(echo);
    check(bad_length == 0 && alg_widget_style_has(echo, ALGUI_STYLE_PASSWORD, ALG_STYLE_ANY_STATE) == 0,
          "把回显控件当编辑框用：setter 被静默拒绝（没写坏它的状态）",
          std::to_string(bad_length));

#if defined(ALGUI_EDIT_TEST_HAS_DECL)
    // ---- 11) 声明式层：JSON + CSS 直接生成并配置编辑框（decl 层一行都没改） ----
    {
        // 注意：JSON 字符串里不能有裸换行（解析器会正确地报 Unescaped control character），
        // 所以 CSS 必须写在一行里 —— 这条在 HANDOFF 的 bug 日志里记过，别再犯。
        const char* document_text = R"({
          "styles": [
            "#pw { password: 1; max-length: 4; placeholder: \"请输入口令\"; caret-color: #FF5C5C; background-color: #262A33; color: #E8ECF4; }",
            "#note { placeholder: \"说明\"; readonly: 1; }"
          ],
          "window": { "children": [
            { "type": "algui.edit_box", "id": "pw", "text": "abcd", "rect": [10, 120, 240, 36] },
            { "type": "algui.edit_box", "id": "note", "text": "只读", "rect": [10, 168, 240, 36] }
          ]}
        })";
        alg::decl::Document doc = alg::decl::Document::build(engine, root, document_text);
        check(doc.ok(), "JSON 文档里的 algui.edit_box 构建成功", doc.diagnostics().report());

        alg::decl::Node* pw = doc.root().find_by_id("pw");
        alg::decl::Node* note = doc.root().find_by_id("note");
        check(pw != nullptr && note != nullptr, "按 id 找到两个编辑框节点");
        if (pw != nullptr && note != nullptr) {
            check(text_of(pw->widget) == "abcd", "JSON 的 text 就是编辑框的值（不需要 set_value）",
                  text_of(pw->widget));
            check(algui_edit_box_length(pw->widget) == 4, "长度按字符簇 = 4",
                  std::to_string(algui_edit_box_length(pw->widget)));

            const float password = alg_widget_style_number(pw->widget, ALGUI_STYLE_PASSWORD, -1.0f,
                                                          ALG_STYLE_ANY_STATE);
            const float max_length = alg_widget_style_number(pw->widget, ALGUI_STYLE_MAX_LENGTH,
                                                            -1.0f, ALG_STYLE_ANY_STATE);
            const char* placeholder = alg_widget_style_string(pw->widget, ALGUI_STYLE_PLACEHOLDER,
                                                             "", ALG_STYLE_ANY_STATE);
            const alg_color caret = alg_widget_style_color(pw->widget, ALGUI_STYLE_CARET_COLOR,
                                                           alg_color{0, 0, 0, 0}, ALG_STYLE_ANY_STATE);
            check(password == 1.0f && max_length == 4.0f && std::strcmp(placeholder, "请输入口令") == 0 &&
                      hex(caret) == "#FF5C5C",
                  "CSS 把 password / max-length / placeholder / caret-color 全配上了",
                  "password=" + std::to_string(password) + " max-length=" +
                      std::to_string(max_length) + " placeholder=" + placeholder +
                      " caret=" + hex(caret));

            const float note_readonly = alg_widget_style_number(note->widget, ALGUI_STYLE_READONLY,
                                                                -1.0f, ALG_STYLE_ANY_STATE);
            check(note_readonly == 1.0f, "#note 的 readonly 来自 CSS");

            // 上限是 4：再多注入就被挡住（说明 CSS 的值真的在起作用，不只是存着）
            algui_edit_box_focus(pw->widget);
            alg_window_inject_text(window, "XYZ");
            check(text_of(pw->widget) == "abcd", "CSS 的 max-length 真的拦住了输入",
                  text_of(pw->widget));
            check(algui_edit_box_caret_visible(pw->widget) == 1, "聚焦的编辑框光标处于可见相位");
        }

        // 拼错属性名仍然要被发现（已知名字表里加了编辑框的属性，但没变成"什么都能写"）
        const std::string typo = R"({
          "styles": "#typo { placeholder-colorr: #fff; }",
          "window": { "children": [ { "type": "algui.edit_box", "id": "typo", "rect": [0,0,10,10] } ] }
        })";
        alg::decl::Document typo_doc = alg::decl::Document::build(engine, root, typo);
        check(typo_doc.diagnostics().contains("不在已知表里"),
              "编辑框属性名拼错 → 仍然报警告", typo_doc.diagnostics().report());
    }
#endif

    // ---- 12) 真后端路径（仅 Windows）：WM_CHAR → 平台层 → 消息循环 → 焦点控件 ----
    // 前面所有用例走的是 alg_window_inject_text（公共注入入口），**绕过了平台层**。
    // 这一段把平台层也钉住：真往窗口发 WM_CHAR（含代理对的两条消息、含控制字符），
    // 再跑一次真消息循环，看字符是否原样进了编辑框。
    // 这段值得写，是因为它覆盖了三个只在真后端才会错的点：
    //   * 代理对必须拼回去（emoji 不能被劈成两个非法码元）
    //   * 控制字符（退格 \b、回车 \r）必须被过滤掉 —— 它们的动作走 KeyDown
    //   * 字符只投给**焦点**控件
#if defined(_WIN32)
    {
        alg_widget* ws_box = alg_widget_create_ex(root, ALGUI_CLASS_EDIT_BOX, &echo_rect);
        if (ws_box != nullptr) {
            const alg_rect ws_rect{10.0f, 220.0f, 260.0f, 36.0f};
            alg_widget_set_bounds(ws_box, &ws_rect);
        }
        algui_edit_box_focus(ws_box);

        HWND hwnd = static_cast<HWND>(alg_window_native_handle(window));
        const bool posted = hwnd != nullptr &&
                            ::PostMessageW(hwnd, WM_CHAR, static_cast<WPARAM>(L'A'), 0) != 0 &&
                            ::PostMessageW(hwnd, WM_CHAR, 0xD83Du, 0) != 0 &&   // 😀 的高位代理
                            ::PostMessageW(hwnd, WM_CHAR, 0xDE00u, 0) != 0 &&   // 😀 的低位代理
                            ::PostMessageW(hwnd, WM_CHAR, static_cast<WPARAM>(L'\b'), 0) != 0 &&
                            ::PostMessageW(hwnd, WM_CHAR, static_cast<WPARAM>(L'\r'), 0) != 0;
        // 队列里再放一个 WM_QUIT：消息循环处理完前面几条就退出（顺序是 FIFO）
        if (posted) ::PostQuitMessage(0);
        const int rc = posted ? alg_run(engine) : -1;

        const std::string got = text_of(ws_box);
        check(posted && rc == 0, "WM_CHAR 投递 + 真消息循环跑通", "rc=" + std::to_string(rc));
        check(got == std::string("A") + kEmoji,
              "WM_CHAR：ASCII + 代理对拼回的 emoji 原样进控件，控制字符被过滤", got);
        check(ws_box != nullptr && algui_edit_box_length(ws_box) == 2,
              "按字符簇算长度 = 2（A 与 😀）",
              std::to_string(algui_edit_box_length(ws_box)));
    }
#endif

    // ---- 13) 真后端路径（仅 Linux）：真 X11 按键事件 → 平台层 → 焦点控件 ----
    // 与上面 Windows 那段对称：字符输入的真源头在平台层，只测公共注入入口等于没测它。
    // 这一段覆盖：可打印字符（XLookupString 的 keysym → 码点 → UTF-8）、Shift 生效、
    // 空格"既是键又是字符"的两条事件、退格/Home 走 KeyDown。
#if defined(__linux__)
    {
        alg_widget* x11_box = alg_widget_create_ex(root, ALGUI_CLASS_EDIT_BOX, &echo_rect);
        if (x11_box != nullptr) {
            const alg_rect x11_rect{10.0f, 220.0f, 260.0f, 36.0f};
            alg_widget_set_bounds(x11_box, &x11_rect);
        }
        algui_edit_box_focus(x11_box);
        alg_window_show(window);                       // X11 是延迟 realize：先显示才有窗口 id
        Display* display = XOpenDisplay(nullptr);
        const Window x11_window =
            display != nullptr ? find_own_window(display, 640, 480) : 0;
        if (display == nullptr || x11_window == 0) {
            std::printf("[edit] X11 真按键路径：跳过（没有 X display 或没找到自己的窗口）\n");
        } else {
            send_keysym(display, x11_window, XK_a, 0);                  // 'a'
            send_keysym(display, x11_window, XK_b, ShiftMask);          // 'B'（Shift 必须生效）
            send_keysym(display, x11_window, XK_space, 0);              // 空格：键 + 字符两条
            send_keysym(display, x11_window, XK_1, 0);                  // '1'
            send_keysym(display, x11_window, XK_BackSpace, 0);          // 删掉 '1'
            send_keysym(display, x11_window, XK_Home, 0);               // 光标回开头
            send_close(display, x11_window);                            // 让消息循环退出

            const int rc = alg_run(engine);            // 真消息循环：XNextEvent → dispatch
            const std::string got = text_of(x11_box);
            check(rc == 0 && got == "aB ",
                  "X11 按键：字符进焦点控件、Shift 生效、退格删除", got);
            check(algui_edit_box_caret(x11_box) == 0 && algui_edit_box_length(x11_box) == 3,
                  "X11 按键：Home 把光标移到开头，长度按字符簇 = 3",
                  std::to_string(algui_edit_box_caret(x11_box)) + "/" +
                      std::to_string(algui_edit_box_length(x11_box)));
            XCloseDisplay(display);
        }
    }
#endif

    alg_engine_destroy(engine);

    if (g_failures == 0) {        std::printf("[edit] 全部通过 ✔\n");
        return 0;
    }
    std::printf("[edit] 失败 %d 项 ✘\n", g_failures);
    return 1;
}

} // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try {
        return run_checks();
    } catch (const std::exception& e) {
        std::printf("[edit] 逃逸的异常: %s\n", e.what());
        return 2;
    } catch (...) {
        std::printf("[edit] 逃逸的未知异常\n");
        return 3;
    }
}
