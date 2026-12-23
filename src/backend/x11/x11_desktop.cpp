#include "x11_desktop.h"

#include <X11/Xatom.h>
#include <X11/extensions/randr.h>
#include <dlfcn.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <utility>

namespace alg::desktop {
namespace {

// X11 基础安装未必带 RandR 或 systemd 开发包。运行时缺少可选库时仍能使用根窗口。
struct Library {
    void* handle;
    explicit Library(const char* name) : handle(dlopen(name, RTLD_NOW | RTLD_LOCAL)) {}
    ~Library() { if (handle) dlclose(handle); }
    Library(const Library&) = delete;
    Library& operator=(const Library&) = delete;
    template<class F> F load(const char* name) const {
        return handle ? reinterpret_cast<F>(dlsym(handle, name)) : nullptr;
    }
};

struct RandR {
    // libXrandr 1.5 的 XRRMonitorInfo ABI。
    struct Info {
        Atom name;
        Bool primary, automatic;
        int noutput, x, y, width, height, mwidth, mheight;
        XID* outputs;
    };
    Library lib{"libXrandr.so.2"};
    Bool (*query)(Display*, int*, int*) = lib.load<decltype(query)>("XRRQueryExtension");
    Status (*version)(Display*, int*, int*) = lib.load<decltype(version)>("XRRQueryVersion");
    void (*select)(Display*, ::Window, int) = lib.load<decltype(select)>("XRRSelectInput");
    int (*update)(XEvent*) = lib.load<decltype(update)>("XRRUpdateConfiguration");
    Info* (*get)(Display*, ::Window, Bool, int*) = lib.load<decltype(get)>("XRRGetMonitors");
    void (*release)(Info*) = lib.load<decltype(release)>("XRRFreeMonitors");
    int event_base = -1;
    bool has_monitors = false;

    explicit RandR(Display* d) {
        int error, major, minor;
        if (!query || !version || !select || !query(d, &event_base, &error) || !version(d, &major, &minor)) {
            event_base = -1;
            return;
        }
        has_monitors = get && release && (major > 1 || (major == 1 && minor >= 5));
        int mask = RRScreenChangeNotifyMask;
        if (major > 1 || minor >= 2) mask |= RRCrtcChangeNotifyMask | RROutputChangeNotifyMask;
        select(d, DefaultRootWindow(d), mask);
    }
};

// 仅订阅本机桌面门户和 logind。两条连接的 fd 交给 AlGUI 的 poll，不创建后台线程。
struct sd_bus;
struct sd_bus_slot;
struct sd_bus_message;
struct sd_bus_error;
using SignalHandler = int (*)(sd_bus_message*, void*, sd_bus_error*);

struct DesktopBus {
    Library lib{"libsystemd.so.0"};
    int (*open_system)(sd_bus**) = lib.load<decltype(open_system)>("sd_bus_open_system");
    int (*open_user)(sd_bus**) = lib.load<decltype(open_user)>("sd_bus_open_user");
    sd_bus* (*close)(sd_bus*) = lib.load<decltype(close)>("sd_bus_close_unref");
    int (*get_fd)(sd_bus*) = lib.load<decltype(get_fd)>("sd_bus_get_fd");
    int (*get_events)(sd_bus*) = lib.load<decltype(get_events)>("sd_bus_get_events");
    int (*process)(sd_bus*, sd_bus_message**) = lib.load<decltype(process)>("sd_bus_process");
    int (*set_timeout)(sd_bus*, uint64_t) = lib.load<decltype(set_timeout)>("sd_bus_set_method_call_timeout");
    int (*match)(sd_bus*, sd_bus_slot**, const char*, const char*, const char*, const char*,
                 SignalHandler, void*) = lib.load<decltype(match)>("sd_bus_match_signal");
    int (*call)(sd_bus*, const char*, const char*, const char*, const char*, sd_bus_error*,
                sd_bus_message**, const char*, ...) = lib.load<decltype(call)>("sd_bus_call_method");
    int (*read)(sd_bus_message*, const char*, ...) = lib.load<decltype(read)>("sd_bus_message_read");
    sd_bus_message* (*unref)(sd_bus_message*) = lib.load<decltype(unref)>("sd_bus_message_unref");
    sd_bus* system = nullptr;
    sd_bus* user = nullptr;
    Theme mode = Theme::Unknown;
    std::vector<Event> pending;

    static int power_changed(sd_bus_message* msg, void* context, sd_bus_error*) {
        auto& self = *static_cast<DesktopBus*>(context);
        int sleeping = 0;
        if (self.read(msg, "b", &sleeping) > 0)
            self.pending.push_back(sleeping ? Event::Suspend : Event::Resume);
        return 0;
    }

    static Theme preference(uint32_t value) {
        if (value == 1) return Theme::Dark;
        if (value == 2) return Theme::Light;
        return Theme::Unknown;
    }

    static int setting_changed(sd_bus_message* msg, void* context, sd_bus_error*) {
        auto& self = *static_cast<DesktopBus*>(context);
        const char *group, *key;
        uint32_t value = 0;
        if (self.read(msg, "ss", &group, &key) > 0 &&
            std::strcmp(group, "org.freedesktop.appearance") == 0 && std::strcmp(key, "color-scheme") == 0 &&
            self.read(msg, "v", "u", &value) > 0 && self.mode != preference(value)) {
            self.mode = preference(value);
            self.pending.push_back(Event::ThemeChanged);
        }
        return 0;
    }

    DesktopBus() {
        if (!close || !get_fd || !get_events || !process || !match || !read || !set_timeout) return;
        if (open_system && open_system(&system) >= 0) {
            set_timeout(system, 250000);
            if (match(system, nullptr, "org.freedesktop.login1", "/org/freedesktop/login1",
                      "org.freedesktop.login1.Manager", "PrepareForSleep", power_changed, this) < 0)
                system = close(system);
        }
        if (!open_user || !call || !unref || open_user(&user) < 0) return;
        const char* service = "org.freedesktop.portal.Desktop";
        const char* path = "/org/freedesktop/portal/desktop";
        const char* iface = "org.freedesktop.portal.Settings";
        set_timeout(user, 250000);
        if (match(user, nullptr, service, path, iface, "SettingChanged", setting_changed, this) < 0) {
            user = close(user);
            return;
        }
        sd_bus_message* reply = nullptr;
        // 兼容尚未提供 ReadOne 且 Settings.Read 返回双层 variant 的早期门户。
        if (call(user, service, path, iface, "Read", nullptr, &reply, "ss",
                 "org.freedesktop.appearance", "color-scheme") >= 0) {
            uint32_t value = 0;
            if (read(reply, "v", "v", "u", &value) > 0) mode = preference(value);
            unref(reply);
        }
    }

    ~DesktopBus() {
        if (system) close(system);
        if (user) close(user);
    }
    pollfd fd(sd_bus* bus) const {
        if (!bus) return {-1, 0, 0};
        const int events = get_events(bus);
        if (events < 0) return {-1, 0, 0};
        return {get_fd(bus), static_cast<short>(events), 0};
    }
    void drain(sd_bus*& bus) {
        if (!bus) return;
        int result;
        do { result = process(bus, nullptr); } while (result > 0);
        if (result < 0) bus = close(bus);
    }
};

// XGetWindowProperty 返回的 32 位 CARDINAL 在 LP64 下以 long 储存。
bool cardinals(Display* d, Atom property, long offset, long count, long* out) {
    Atom type;
    int format;
    unsigned long n, after;
    unsigned char* bytes = nullptr;
    const bool ok = XGetWindowProperty(d, DefaultRootWindow(d), property, offset, count, False,
        XA_CARDINAL, &type, &format, &n, &after, &bytes) == Success && type == XA_CARDINAL &&
        format == 32 && n == static_cast<unsigned long>(count);
    if (ok) std::copy_n(reinterpret_cast<const long*>(bytes), count, out);
    if (bytes) XFree(bytes);
    return ok;
}

Rect intersect(Rect monitor, Rect work) {
    if (work.w <= 0 || work.h <= 0) return monitor;
    const int x = std::max(monitor.x, work.x);
    const int y = std::max(monitor.y, work.y);
    const auto right = std::min(int64_t(monitor.x) + monitor.w, int64_t(work.x) + work.w);
    const auto bottom = std::min(int64_t(monitor.y) + monitor.h, int64_t(work.y) + work.h);
    if (right <= x || bottom <= y) return monitor;
    return {x, y, int(right - x), int(bottom - y)};
}

// XEmbed 图标被重挂为面板的子窗口。若面板先销毁了它，Dispose / Expose
// 不能再发送针对旧 XID 的请求。同步与写请求之间仅持有一次短暂的服务端锁。
struct TrayRequest {
    Display* d;
    explicit TrayRequest(Display* display) : d(display) { XGrabServer(d); }
    ~TrayRequest() { XUngrabServer(d); XFlush(d); }
    bool alive(::Window& icon) const {
        if (icon) {
            XSync(d, False);
            XEvent event{};
            if (XCheckTypedWindowEvent(d, icon, DestroyNotify, &event)) icon = None;
        }
        return icon != None;
    }
};

struct Client {
    Listener listener;
    ::Window icon = None;
    std::vector<uint8_t> pixels;
    int width = 0, height = 0;
    int icon_w = 24, icon_h = 24;
    std::string tip;
    Time last_press = 0;

    void paint(Display* d) {
        if (!icon || pixels.empty()) return;
        std::vector<uint8_t> scaled(icon_w * icon_h * 4);
        for (int y = 0; y < icon_h; ++y) {
            for (int x = 0; x < icon_w; ++x) {
                const int source = ((y * height / icon_h) * width + x * width / icon_w) * 4;
                std::copy_n(pixels.data() + source, 4, scaled.data() + (y * icon_w + x) * 4);
            }
        }
        const TrayRequest request(d);
        if (request.alive(icon)) present_icon(d, icon, scaled.data(), icon_w, icon_h);
    }
};
} // namespace

struct X11Desktop::State {
    Display* d;
    RandR randr;
    std::unique_ptr<DesktopBus> bus;
    std::map<void*, Client> clients;
    Atom workarea, current, manager, tray, opcode, embed_info, net_name, utf8;

    explicit State(Display* display) : d(display), randr(d) {
        auto atom = [this](const char* name) { return XInternAtom(d, name, False); };
        workarea = atom("_NET_WORKAREA");
        current = atom("_NET_CURRENT_DESKTOP");
        manager = atom("MANAGER");
        tray = atom(("_NET_SYSTEM_TRAY_S" + std::to_string(DefaultScreen(d))).c_str());
        opcode = atom("_NET_SYSTEM_TRAY_OPCODE");
        embed_info = atom("_XEMBED_INFO");
        net_name = atom("_NET_WM_NAME");
        utf8 = atom("UTF8_STRING");
        XWindowAttributes attr{};
        XGetWindowAttributes(d, DefaultRootWindow(d), &attr);
        XSelectInput(d, DefaultRootWindow(d), attr.your_event_mask | PropertyChangeMask | StructureNotifyMask);
        XFlush(d);
    }

    DesktopBus& services() {
        if (!bus) bus = std::make_unique<DesktopBus>();
        return *bus;
    }

    void notify(Event event) {
        // 事件回调可以销毁或修改任意窗口，返回后根据 key 重新定位迭代器。
        for (auto it = clients.begin(); it != clients.end();) {
            void* key = it->first;
            if (auto callback = it->second.listener) callback(event, 0, 0);
            it = clients.upper_bound(key);
        }
    }

    bool dock(Client& c, const std::string& tip, bool restart) {
        const TrayRequest request(d);
        const ::Window owner = XGetSelectionOwner(d, tray);
        if (!owner) return false;
        const bool exists = request.alive(c.icon);
        if (!exists) {
            c.icon = XCreateSimpleWindow(d, DefaultRootWindow(d), 0, 0, c.icon_w, c.icon_h, 0, 0, 0);
            XSelectInput(d, c.icon, ExposureMask | StructureNotifyMask | ButtonPressMask | ButtonReleaseMask);
            const unsigned long flags[] = {0, 1};  // XEMBED_VERSION, XEMBED_MAPPED
            XChangeProperty(d, c.icon, embed_info, embed_info, 32, PropModeReplace,
                            reinterpret_cast<const unsigned char*>(flags), 2);
        }
        XChangeProperty(d, c.icon, net_name, utf8, 8, PropModeReplace,
                        reinterpret_cast<const unsigned char*>(tip.data()), int(tip.size()));
        if (exists && !restart) return true;
        XEvent ev{};
        ev.xclient.type = ClientMessage;
        ev.xclient.window = owner;
        ev.xclient.message_type = opcode;
        ev.xclient.format = 32;
        ev.xclient.data.l[0] = CurrentTime;
        ev.xclient.data.l[1] = 0;  // SYSTEM_TRAY_REQUEST_DOCK
        ev.xclient.data.l[2] = c.icon;
        if (XSendEvent(d, owner, False, NoEventMask, &ev)) return true;
        if (!exists) {
            XDestroyWindow(d, c.icon);
            c.icon = None;
        }
        return false;
    }
};

X11Desktop::X11Desktop() = default;
X11Desktop::~X11Desktop() = default;
X11Desktop::State& X11Desktop::ensure() {
    if (!state) state = std::make_unique<State>(display);
    return *state;
}
void X11Desktop::reset() {
    state.reset();
    display = nullptr;
}
void X11Desktop::forget(void* native) {
    if (!state) return;
    remove_tray(native);
    state->clients.erase(native);
}
pollfd X11Desktop::system_events() const {
    return state && state->bus ? state->bus->fd(state->bus->system) : pollfd{-1, 0, 0};
}
pollfd X11Desktop::user_events() const {
    return state && state->bus ? state->bus->fd(state->bus->user) : pollfd{-1, 0, 0};
}
void X11Desktop::pump() {
    if (!state || !state->bus) return;
    auto& bus = *state->bus;
    bus.drain(bus.system);
    bus.drain(bus.user);
    auto events = std::move(bus.pending);
    for (Event event : events) state->notify(event);
}

bool X11Desktop::dispatch(XEvent& ev) {
    if (!state) return false;
    auto& s = *state;
    if (s.randr.event_base >= 0 && (ev.type == s.randr.event_base + RRScreenChangeNotify ||
                                    ev.type == s.randr.event_base + RRNotify)) {
        if (s.randr.update && ev.type == s.randr.event_base + RRScreenChangeNotify) s.randr.update(&ev);
        s.notify(Event::DisplayChanged);
        return true;
    }
    if (ev.xany.window == DefaultRootWindow(display)) {
        if (ev.type == ConfigureNotify || (ev.type == PropertyNotify &&
            (ev.xproperty.atom == s.workarea || ev.xproperty.atom == s.current))) {
            s.notify(Event::DisplayChanged);
        } else if (ev.type == ClientMessage && ev.xclient.message_type == s.manager &&
                   ev.xclient.format == 32 && Atom(ev.xclient.data.l[1]) == s.tray) {
            for (auto& [key, client] : s.clients)
                if (!client.pixels.empty()) s.dock(client, client.tip, true);
        }
        return false;
    }
    for (auto& entry : s.clients) {
        auto& c = entry.second;
        if (!c.icon || c.icon != ev.xany.window) continue;
        if (ev.type == DestroyNotify) c.icon = None;
        else if (ev.type == ConfigureNotify) {
            c.icon_w = std::clamp(ev.xconfigure.width, 1, 512);
            c.icon_h = std::clamp(ev.xconfigure.height, 1, 512);
            c.paint(display);
        } else if (ev.type == Expose && ev.xexpose.count == 0) c.paint(display);
        else if (ev.type == ButtonRelease && (ev.xbutton.button == Button1 || ev.xbutton.button == Button3)) {
            Event action = Event::Context;
            if (ev.xbutton.button == Button1) {
                const bool twice = c.last_press && uint32_t(ev.xbutton.time - c.last_press) <= 400;
                action = twice ? Event::DoubleClick : Event::Click;
                c.last_press = twice ? 0 : ev.xbutton.time;
            }
            if (auto callback = c.listener) callback(action, ev.xbutton.x_root, ev.xbutton.y_root);
        }
        return true;
    }
    return false;
}

std::vector<Monitor> monitors(void* native) {
    auto& context = desktop_for(native);
    if (!context.display) return {};
    auto& s = context.ensure();
    Rect work{};
    long index = 0, area[4]{};
    cardinals(s.d, s.current, 0, 1, &index);
    if (index >= 0 && index < 65536 && cardinals(s.d, s.workarea, index * 4, 4, area))
        work = {int(area[0]), int(area[1]), int(area[2]), int(area[3])};
    std::vector<Monitor> result;
    if (s.randr.has_monitors) {
        int count = 0;
        auto* items = s.randr.get(s.d, DefaultRootWindow(s.d), True, &count);
        std::unique_ptr<RandR::Info, decltype(s.randr.release)> guard(items, s.randr.release);
        for (int i = 0; items && i < count; ++i) {
            const auto& m = items[i];
            if (m.width <= 0 || m.height <= 0) continue;
            Rect bounds{m.x, m.y, m.width, m.height};
            result.push_back({bounds, intersect(bounds, work), m.primary != False});
        }
    }
    if (result.empty()) {
        XWindowAttributes root{};
        if (!XGetWindowAttributes(s.d, DefaultRootWindow(s.d), &root)) return {};
        Rect bounds{0, 0, root.width, root.height};
        result.push_back({bounds, intersect(bounds, work), true});
    }
    if (std::none_of(result.begin(), result.end(), [](const Monitor& m) { return m.primary; }))
        result.front().primary = true;
    return result;
}

Theme theme(void* native) {
    auto& ctx = desktop_for(native);
    if (!ctx.display) return Theme::Unknown;
    return ctx.ensure().services().mode;
}

bool listen(void* native, Listener listener) {
    auto& ctx = desktop_for(native);
    if (!ctx.display) return false;
    if (!listener && !ctx.state) return true;
    auto& s = ctx.ensure();
    if (listener) s.services();
    s.clients[native].listener = std::move(listener);
    return true;
}

bool set_tray(void* native, const uint8_t* bgra, int width, int height, const char* tooltip) {
    auto& ctx = desktop_for(native);
    if (!ctx.display) return false;
    auto& s = ctx.ensure();
    Client& client = s.clients[native];
    std::string tip(tooltip);
    if (tip.size() > 65535) return false;
    std::vector<uint8_t> pixels(bgra, bgra + width * height * 4);
    if (!s.dock(client, tip, false)) return false;
    client.tip = std::move(tip);
    client.width = width;
    client.height = height;
    client.pixels = std::move(pixels);
    client.paint(s.d);
    return true;
}

void remove_tray(void* native) {
    auto& ctx = desktop_for(native);
    if (!ctx.state) return;
    const auto found = ctx.state->clients.find(native);
    if (found == ctx.state->clients.end()) return;
    auto& c = found->second;
    if (c.icon) {
        const TrayRequest request(ctx.display);
        if (request.alive(c.icon)) XDestroyWindow(ctx.display, c.icon);
    }
    auto listener = std::move(c.listener);
    c = {};
    c.listener = std::move(listener);
}
} // namespace alg::desktop
