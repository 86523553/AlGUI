#include "x11_clipboard.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <poll.h>
#include <string_view>

namespace alg {
namespace {

using namespace std::chrono_literals;
constexpr size_t kPreferredChunk = 64 * 1024;
constexpr size_t kMaxTransfers = 16;
constexpr auto kInitialWait = 500ms;
constexpr auto kTransferWait = 6s;

struct XcbFree {
    void operator()(void* value) const { std::free(value); }
};
template<typename T> using XcbPtr = std::unique_ptr<T, XcbFree>;

bool checked(xcb_connection_t* connection, xcb_void_cookie_t cookie) {
    return !XcbPtr<xcb_generic_error_t>(xcb_request_check(connection, cookie));
}

xcb_atom_t atom(xcb_connection_t* connection, std::string_view name) {
    XcbPtr<xcb_intern_atom_reply_t> reply(xcb_intern_atom_reply(connection,
        xcb_intern_atom(connection, 0, static_cast<uint16_t>(name.size()), name.data()), nullptr));
    return reply ? reply->atom : static_cast<xcb_atom_t>(XCB_ATOM_NONE);
}

xcb_window_t make_window(xcb_connection_t* connection, xcb_window_t root, uint32_t events) {
    const xcb_window_t window = xcb_generate_id(connection);
    return checked(connection, xcb_create_window_checked(connection, XCB_COPY_FROM_PARENT, window,
        root, 0, 0, 1, 1, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT, XCB_COPY_FROM_PARENT,
        XCB_CW_EVENT_MASK, &events)) ? window : static_cast<xcb_window_t>(XCB_WINDOW_NONE);
}

std::string to_latin1(std::string_view utf8) {
    std::string text;
    for (size_t i = 0; i < utf8.size(); ++i) {
        const auto byte = static_cast<unsigned char>(utf8[i]);
        if (byte < 0x80) text.push_back(static_cast<char>(byte));
        else if ((byte == 0xc2 || byte == 0xc3) && i + 1 < utf8.size() &&
                 (static_cast<unsigned char>(utf8[i + 1]) & 0xc0) == 0x80) {
            text.push_back(static_cast<char>(((byte & 3) << 6) | (utf8[++i] & 0x3f)));
        } else if (byte >= 0xc0) {
            text.push_back('?');
        }
    }
    return text;
}

std::string from_latin1(std::string_view latin1) {
    std::string utf8;
    for (unsigned char byte : latin1) {
        if (byte >= 0x80) utf8.push_back(static_cast<char>(0xc0 | (byte >> 6)));
        utf8.push_back(static_cast<char>(byte >= 0x80 ? 0x80 | (byte & 0x3f) : byte));
    }
    return utf8;
}

// text/uri-list is shared by clipboard clients and XDND sources. Only local
// absolute paths qualify, including percent-escaped UTF-8 and embedded spaces.
std::string file_uris(std::string_view paths) {
    if (paths.empty() || paths.back() != '\0') return {};
    constexpr char hex[] = "0123456789ABCDEF";
    std::string uris;
    size_t count = 0;
    while (!paths.empty()) {
        if (paths.front() != '/' || ++count > kMaxTransferFiles) return {};
        const size_t end = paths.find('\0');
        uris.append("file://");
        for (unsigned char c : paths.substr(0, end)) {
            if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
                (c >= 'A' && c <= 'Z') || std::strchr("/-._~", c)) {
                uris.push_back(static_cast<char>(c));
            } else {
                uris.push_back('%');
                uris.push_back(hex[c >> 4]);
                uris.push_back(hex[c & 15]);
            }
        }
        uris.append("\r\n");
        if (uris.size() > kTransferLimit) return {};
        paths.remove_prefix(end + 1);
    }
    return uris;
}

std::vector<std::string> local_files(std::string_view uris) {
    std::vector<std::string> paths;
    while (!uris.empty()) {
        const auto end = uris.find_first_of("\r\n");
        auto line = uris.substr(0, end);
        uris.remove_prefix(end == std::string_view::npos ? uris.size() : end + 1);
        if (line.empty() || line.front() == '#') continue;
        if (line.starts_with("file://localhost/")) line.remove_prefix(16);
        else if (line.starts_with("file:///")) line.remove_prefix(7);
        else if (line.starts_with("file:/") && !line.starts_with("file://")) line.remove_prefix(5);
        else continue;
        if (line.find_first_of("?#") != std::string_view::npos) continue;
        std::string path;
        for (size_t i = 0; i < line.size(); ++i) {
            unsigned char value = line[i];
            if (value == '%') {
                if (line.size() - i < 3) return {};
                const char* pos = line.data() + i + 1;
                auto parsed = std::from_chars(pos, pos + 2, value, 16);
                if (parsed.ec != std::errc{} || parsed.ptr != pos + 2 || value == '/') return {};
                i += 2;
            }
            if (!value) return {};
            path.push_back(static_cast<char>(value));
        }
        if (paths.size() >= kMaxTransferFiles) return {};
        paths.emplace_back(std::move(path));
    }
    return paths;
}

}  // namespace

X11Clipboard::~X11Clipboard() { close(); }

void X11Clipboard::open(const char* display_name) {
    int screen = 0;
    connection_ = xcb_connect(display_name, &screen);
    if (xcb_connection_has_error(connection_)) {
        close();
        return;
    }
    auto roots = xcb_setup_roots_iterator(xcb_get_setup(connection_));
    for (int i = 0; i < screen && roots.rem; ++i) xcb_screen_next(&roots);
    if (!roots.rem) {
        close();
        return;
    }
    root_ = roots.data->root;
    atoms_ = {atom(connection_, "CLIPBOARD"), atom(connection_, "TARGETS"),
              atom(connection_, "UTF8_STRING"), atom(connection_, "text/plain;charset=utf-8"),
              atom(connection_, "text/plain"), atom(connection_, "text/rtf"),
              atom(connection_, "application/rtf"), atom(connection_, "INCR"),
              atom(connection_, "_ALGUI_CLIPBOARD"), atom(connection_, "text/uri-list"),
              atom(connection_, "XdndAware"), atom(connection_, "XdndEnter"),
              atom(connection_, "XdndPosition"), atom(connection_, "XdndStatus"),
              atom(connection_, "XdndLeave"), atom(connection_, "XdndDrop"),
              atom(connection_, "XdndFinished"), atom(connection_, "XdndActionCopy"),
              atom(connection_, "XdndTypeList"), atom(connection_, "XdndSelection")};
    owner_ = make_window(connection_, root_, 0);
    const size_t request_bytes = static_cast<size_t>(xcb_get_setup(connection_)->maximum_request_length) * 4;
    if (!owner_ || request_bytes <= sizeof(xcb_change_property_request_t)) {
        close();
        return;
    }
    chunk_size_ = std::min(kPreferredChunk, request_bytes - sizeof(xcb_change_property_request_t));
}

void X11Clipboard::close() {
    transfers_.clear();
    data_.clear();
    if (connection_) xcb_disconnect(connection_);
    connection_ = nullptr;
    owner_ = XCB_WINDOW_NONE;
}

int X11Clipboard::fd() const {
    return connection_ ? xcb_get_file_descriptor(connection_) : -1;
}

xcb_window_t X11Clipboard::selection_owner() const {
    XcbPtr<xcb_get_selection_owner_reply_t> reply(xcb_get_selection_owner_reply(connection_,
        xcb_get_selection_owner(connection_, atoms_.clipboard), nullptr));
    return reply ? reply->owner : static_cast<xcb_window_t>(XCB_WINDOW_NONE);
}

bool X11Clipboard::set_data(ClipboardData formats) {
    if (!connection_ || formats.empty()) return false;
    Selection selection;
    for (auto& [mime, bytes] : formats) {
        if (bytes.size() > kTransferLimit) return false;
        auto data = std::make_shared<std::string>(std::move(bytes));
        if (mime == "text/plain" || mime == "text/plain;charset=utf-8") {
            if (selection.contains(atoms_.utf8) || data->find('\0') != std::string::npos) return false;
            selection[atoms_.utf8] = selection[atoms_.plain] = selection[atoms_.plain_utf8] = data;
            selection[XCB_ATOM_STRING] = std::make_shared<std::string>(to_latin1(*data));
        } else if (mime == "text/rtf" || mime == "application/rtf") {
            if (selection.contains(atoms_.rtf)) return false;
            selection[atoms_.rtf] = selection[atoms_.app_rtf] = data;
        } else {
            const bool files = mime == "application/x-algui-files";
            const auto target = files ? atoms_.uri_list : atom(connection_, mime);
            if (!target || selection.contains(target)) return false;
            if (files) {
                *data = file_uris(*data);
                if (data->empty()) return false;
            }
            selection.emplace(target, std::move(data));
        }
    }
    if (!checked(connection_, xcb_set_selection_owner_checked(connection_, owner_, atoms_.clipboard,
                                                               XCB_CURRENT_TIME)) ||
        selection_owner() != owner_) return false;
    data_ = std::move(selection);
    return true;
}

bool X11Clipboard::get_data(const std::string& mime, std::string& bytes) {
    if (mime == "text/plain" || mime == "text/plain;charset=utf-8") return get_text(bytes);
    if (mime == "text/rtf" || mime == "application/rtf") return get_rtf(bytes);
    if (!connection_) return false;
    const auto owner = selection_owner();
    if (!owner) return false;
    const bool files = mime == "application/x-algui-files";
    const auto target = files ? atoms_.uri_list : atom(connection_, mime);
    if (!target) return false;
    if (owner == owner_) {
        const auto found = data_.find(target);
        if (found == data_.end()) return false;
        bytes = *found->second;
    } else {
        xcb_atom_t type{};
        if (!request(target, type, bytes) || type != target) return false;
    }
    if (files) {
        const auto paths = local_files(bytes);
        bytes.clear();
        for (const auto& path : paths) bytes.append(path).push_back('\0');
    }
    return !bytes.empty();
}

bool X11Clipboard::get_text(std::string& text) {
    text.clear();
    if (!connection_) return false;
    const auto owner = selection_owner();
    if (!owner) return false;
    if (owner == owner_) {
        const auto found = data_.find(atoms_.utf8);
        if (found == data_.end()) return false;
        text = *found->second;
        return true;
    }

    xcb_atom_t type = XCB_ATOM_NONE;
    for (xcb_atom_t target : {atoms_.utf8, atoms_.plain_utf8, atoms_.plain,
                             static_cast<xcb_atom_t>(XCB_ATOM_STRING)}) {
        if (!request(target, type, text)) continue;
        if (type == XCB_ATOM_STRING) {
            text = from_latin1(text);
            return true;
        }
        if (type == atoms_.utf8 || type == atoms_.plain_utf8 || type == atoms_.plain) return true;
    }
    text.clear();
    return false;
}

bool X11Clipboard::get_rtf(std::string& rtf) {
    rtf.clear();
    if (!connection_) return false;
    const auto owner = selection_owner();
    if (!owner) return true;
    if (owner == owner_) {
        if (const auto found = data_.find(atoms_.rtf); found != data_.end()) rtf = *found->second;
        return true;
    }
    xcb_atom_t type = XCB_ATOM_NONE;
    for (xcb_atom_t target : {atoms_.rtf, atoms_.app_rtf}) {
        if (request(target, type, rtf) && (type == atoms_.rtf || type == atoms_.app_rtf)) return true;
    }
    rtf.clear();
    return true;
}

bool X11Clipboard::request(xcb_atom_t target, xcb_atom_t& type, std::string& bytes,
                           xcb_atom_t selection, xcb_timestamp_t time) {
    if (!selection) selection = atoms_.clipboard;
    const auto window = make_window(connection_, root_, XCB_EVENT_MASK_PROPERTY_CHANGE);
    if (!window) return false;
    struct RequestWindow {
        xcb_connection_t* connection;
        xcb_window_t window;
        ~RequestWindow() { xcb_destroy_window(connection, window); xcb_flush(connection); }
    } guard{connection_, window};

    const auto property = atoms_.property;
    bytes.clear();
    bool incremental = false;
    type = XCB_ATOM_NONE;
    auto deadline = Clock::now() + kInitialWait;
    xcb_convert_selection(connection_, window, selection, target, property, time);
    xcb_flush(connection_);
    while (Clock::now() < deadline) {
        XcbPtr<xcb_generic_event_t> event(xcb_poll_for_event(connection_));
        if (!event) {
            const auto left = std::chrono::ceil<std::chrono::milliseconds>(deadline - Clock::now()).count();
            pollfd descriptor{fd(), POLLIN, 0};
            if (left > 0 && poll(&descriptor, 1, static_cast<int>(left)) > 0 &&
                (descriptor.revents & POLLIN)) continue;
            break;
        }
        const auto kind = event->response_type & 0x7f;
        if (kind == XCB_SELECTION_NOTIFY) {
            const auto& reply = *reinterpret_cast<const xcb_selection_notify_event_t*>(event.get());
            if (reply.requestor != window || reply.selection != selection || reply.target != target) continue;
            if (reply.property != property) return false;
        } else if (kind == XCB_PROPERTY_NOTIFY) {
            const auto& change = *reinterpret_cast<const xcb_property_notify_event_t*>(event.get());
            if (change.window != window) {
                dispatch(*event);
                continue;
            }
            if (!incremental || change.atom != property || change.state != XCB_PROPERTY_NEW_VALUE) continue;
        } else {
            dispatch(*event);
            continue;
        }

        XcbPtr<xcb_get_property_reply_t> reply(xcb_get_property_reply(connection_,
            xcb_get_property(connection_, 1, window, property, XCB_GET_PROPERTY_TYPE_ANY, 0,
                             static_cast<uint32_t>((kTransferLimit - bytes.size() + 3) / 4)), nullptr));
        if (!reply || reply->bytes_after) return false;
        const size_t count = xcb_get_property_value_length(reply.get());
        const auto* value = static_cast<const char*>(xcb_get_property_value(reply.get()));
        if (!incremental && reply->type == atoms_.incr) {
            if (reply->format != 32 || count != sizeof(uint32_t)) return false;
            uint32_t bound = 0;
            std::memcpy(&bound, value, sizeof(bound));
            if (bound > kTransferLimit) return false;
            incremental = true;
            deadline = Clock::now() + kTransferWait;
            continue;
        }
        if (reply->format != 8 || reply->type == XCB_ATOM_NONE ||
            (type != XCB_ATOM_NONE && type != reply->type) || count > kTransferLimit - bytes.size()) {
            return false;
        }
        type = reply->type;
        bytes.append(value, count);
        if (!incremental || count == 0) return true;
    }
    return false;
}

void X11Clipboard::serve(const xcb_selection_request_event_t& request) {
    xcb_selection_notify_event_t reply{};
    reply.response_type = XCB_SELECTION_NOTIFY;
    reply.requestor = request.requestor;
    reply.selection = request.selection;
    reply.target = request.target;
    reply.time = request.time;
    const auto property = request.property ? request.property : request.target;
    const bool valid = !data_.empty() && request.owner == owner_ && request.selection == atoms_.clipboard;
    if (valid && request.target == atoms_.targets) {
        std::vector<xcb_atom_t> offered{atoms_.targets};
        for (const auto& item : data_) offered.push_back(item.first);
        if (checked(connection_, xcb_change_property_checked(connection_, XCB_PROP_MODE_REPLACE,
                      request.requestor, property, XCB_ATOM_ATOM, 32,
                      static_cast<uint32_t>(offered.size()), offered.data()))) {
            reply.property = property;
        }
    } else if (valid) {
        const auto found = data_.find(request.target);
        const auto bytes = found != data_.end() ? found->second : nullptr;

        const auto duplicate = std::find_if(transfers_.begin(), transfers_.end(), [&](const Transfer& item) {
            return item.window == request.requestor && item.property == property;
        });
        if (bytes && duplicate == transfers_.end()) {
            const auto size = static_cast<uint32_t>(bytes->size());
            if (size <= chunk_size_) {
                if (checked(connection_, xcb_change_property_checked(connection_, XCB_PROP_MODE_REPLACE,
                              request.requestor, property, request.target, 8, size, bytes->data()))) {
                    reply.property = property;
                }
            } else if (transfers_.size() < kMaxTransfers) {
                constexpr uint32_t events = XCB_EVENT_MASK_PROPERTY_CHANGE | XCB_EVENT_MASK_STRUCTURE_NOTIFY;
                if (checked(connection_, xcb_change_window_attributes_checked(connection_, request.requestor,
                              XCB_CW_EVENT_MASK, &events)) &&
                    checked(connection_, xcb_change_property_checked(connection_, XCB_PROP_MODE_REPLACE,
                              request.requestor, property, atoms_.incr, 32, 1, &size))) {
                    transfers_.push_back({request.requestor, property, request.target,
                                          bytes, 0,
                                          Clock::now() + kTransferWait});
                    reply.property = property;
                }
            }
        }
    }
    // xcb_send_event copies 32 bytes even though this event struct is shorter.
    std::array<char, 32> event{};
    std::memcpy(event.data(), &reply, sizeof(reply));
    checked(connection_, xcb_send_event_checked(connection_, 0, request.requestor,
                                                XCB_EVENT_MASK_NO_EVENT, event.data()));
}

bool X11Clipboard::set_drop_enabled(xcb_window_t window, bool enabled) {
    if (!connection_) return false;
    if (!enabled) return checked(connection_, xcb_delete_property_checked(connection_, window, atoms_.aware));
    constexpr uint32_t version = 5;
    return checked(connection_, xcb_change_property_checked(connection_, XCB_PROP_MODE_REPLACE,
                   window, atoms_.aware, XCB_ATOM_ATOM, 32, 1, &version));
}

bool X11Clipboard::drop_event(xcb_window_t window, DropTarget& drop, xcb_atom_t message,
                              const long* args) {
    if (!connection_ || !drop.handler) return false;
    const auto source = static_cast<xcb_window_t>(args[0]);
    if (message == atoms_.enter) {
        drop.source = source;
        drop.accepts_files = false;
        const uint32_t flags = static_cast<uint32_t>(args[1]);
        if (!source || (flags >> 24) < 3) return true;
        if ((flags & 1) == 0) {
            drop.accepts_files = std::find(args + 2, args + 5, atoms_.uri_list) != args + 5;
        } else {
            XcbPtr<xcb_get_property_reply_t> types(xcb_get_property_reply(connection_,
                xcb_get_property(connection_, 0, source, atoms_.type_list, XCB_ATOM_ATOM, 0, 4096), nullptr));
            if (types && types->format == 32 && types->type == XCB_ATOM_ATOM) {
                auto* first = static_cast<xcb_atom_t*>(xcb_get_property_value(types.get()));
                drop.accepts_files = std::find(first, first + types->value_len, atoms_.uri_list)
                                   != first + types->value_len;
            }
        }
        return true;
    }
    if (!source || source != drop.source) return false;
    const auto reply = [&](xcb_atom_t kind, bool accepted) {
        xcb_client_message_event_t response{};
        response.response_type = XCB_CLIENT_MESSAGE;
        response.format = 32;
        response.window = source;
        response.type = kind;
        response.data.data32[0] = window;
        response.data.data32[1] = (accepted ? 1u : 0u) | (kind == atoms_.status ? 2u : 0u);
        if (accepted) response.data.data32[kind == atoms_.status ? 4 : 2] = atoms_.action_copy;
        xcb_send_event(connection_, 0, source, XCB_EVENT_MASK_NO_EVENT,
                       reinterpret_cast<const char*>(&response));
        xcb_flush(connection_);
    };
    if (message == atoms_.position) {
        const uint32_t point = static_cast<uint32_t>(args[2]);
        XcbPtr<xcb_translate_coordinates_reply_t> xy(xcb_translate_coordinates_reply(connection_,
            xcb_translate_coordinates(connection_, root_, window, static_cast<int16_t>(point >> 16),
                                      static_cast<int16_t>(point)), nullptr));
        if (xy) {
            drop.x = xy->dst_x;
            drop.y = xy->dst_y;
        }
        reply(atoms_.status, drop.accepts_files && xy);
        return true;
    }
    if (message == atoms_.leave) {
        drop.source = XCB_WINDOW_NONE;
        return true;
    }
    if (message != atoms_.drop) return false;
    drop.source = XCB_WINDOW_NONE;
    std::string bytes;
    xcb_atom_t type{};
    std::vector<std::string> paths;
    if (drop.accepts_files && request(atoms_.uri_list, type, bytes, atoms_.selection,
                                      static_cast<xcb_timestamp_t>(args[2])) && type == atoms_.uri_list) {
        paths = local_files(bytes);
    }
    reply(atoms_.finished, !paths.empty());
    if (!paths.empty()) {
        // Window destruction or deregistration inside the callback is legal.
        auto deliver = drop.handler;
        deliver(paths, static_cast<float>(drop.x), static_cast<float>(drop.y));
    }
    return true;
}

void X11Clipboard::remove_transfer(size_t index, bool window_alive) {
    const auto window = transfers_[index].window;
    transfers_.erase(transfers_.begin() + static_cast<std::ptrdiff_t>(index));
    if (window_alive && std::none_of(transfers_.begin(), transfers_.end(), [=](const Transfer& item) {
            return item.window == window;
        })) {
        constexpr uint32_t events = XCB_EVENT_MASK_NO_EVENT;
        checked(connection_, xcb_change_window_attributes_checked(connection_, window, XCB_CW_EVENT_MASK, &events));
    }
}

void X11Clipboard::dispatch(const xcb_generic_event_t& event) {
    switch (event.response_type & 0x7f) {
        case XCB_SELECTION_REQUEST:
            serve(reinterpret_cast<const xcb_selection_request_event_t&>(event));
            break;
        case XCB_SELECTION_CLEAR: {
            const auto& clear = reinterpret_cast<const xcb_selection_clear_event_t&>(event);
            if (clear.selection == atoms_.clipboard && selection_owner() != owner_) data_.clear();
            break;
        }
        case XCB_DESTROY_NOTIFY: {
            const auto& gone = reinterpret_cast<const xcb_destroy_notify_event_t&>(event);
            std::erase_if(transfers_, [&](const Transfer& item) { return item.window == gone.window; });
            break;
        }
        case XCB_PROPERTY_NOTIFY: {
            const auto& change = reinterpret_cast<const xcb_property_notify_event_t&>(event);
            if (change.state != XCB_PROPERTY_DELETE) break;
            for (size_t i = 0; i < transfers_.size(); ++i) {
                auto& item = transfers_[i];
                if (item.window != change.window || item.property != change.atom) continue;
                const size_t size = std::min(chunk_size_, item.bytes->size() - item.sent);
                const bool sent = checked(connection_, xcb_change_property_checked(connection_,
                    XCB_PROP_MODE_REPLACE, item.window, item.property, item.type, 8,
                    static_cast<uint32_t>(size), item.bytes->data() + item.sent));
                if (!sent || size == 0) remove_transfer(i, sent);
                else {
                    item.sent += size;
                    item.deadline = Clock::now() + kTransferWait;
                }
                break;
            }
            break;
        }
    }
}

void X11Clipboard::pump() {
    if (!connection_) return;
    while (XcbPtr<xcb_generic_event_t> event{xcb_poll_for_event(connection_)}) dispatch(*event);
    const auto now = Clock::now();
    for (size_t i = transfers_.size(); i > 0; --i) {
        if (transfers_[i - 1].deadline <= now) remove_transfer(i - 1, true);
    }
}

int X11Clipboard::next_timeout_ms() const {
    if (transfers_.empty()) return -1;
    const auto first = std::min_element(transfers_.begin(), transfers_.end(),
        [](const Transfer& a, const Transfer& b) { return a.deadline < b.deadline; });
    const auto left = std::chrono::ceil<std::chrono::milliseconds>(first->deadline - Clock::now()).count();
    return left > 0 ? static_cast<int>(left) : 0;
}

}  // namespace alg
