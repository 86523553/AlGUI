#pragma once

#include "backend/transfer.h"
#include <xcb/xcb.h>

#include <chrono>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace alg {

// Selections have their own X connection so a synchronous paste can process
// clipboard transfers without dispatching input or repainting widgets.
class X11Clipboard {
public:
    ~X11Clipboard();
    void open(const char* display_name);
    void close();

    bool get_text(std::string& text);
    bool set_data(ClipboardData formats);
    bool get_data(const std::string& mime, std::string& bytes);

    struct DropTarget {
        FileDropHandler handler;
        xcb_window_t source = XCB_WINDOW_NONE;
        bool accepts_files = false;
        int x = 0, y = 0;
    };
    bool set_drop_enabled(xcb_window_t window, bool enabled);
    bool drop_event(xcb_window_t window, DropTarget& drop, xcb_atom_t message, const long* args);

    int fd() const;
    void pump();
    int next_timeout_ms() const;

private:
    using Clock = std::chrono::steady_clock;

    using Selection = std::unordered_map<xcb_atom_t, std::shared_ptr<const std::string>>;

    struct Transfer {
        xcb_window_t window;
        xcb_atom_t property;
        xcb_atom_t type;
        std::shared_ptr<const std::string> bytes;
        size_t sent = 0;
        Clock::time_point deadline;
    };

    struct Atoms {
        xcb_atom_t clipboard, targets, utf8, plain_utf8, plain, rtf, app_rtf, incr, property;
        xcb_atom_t uri_list, aware, enter, position, status, leave, drop, finished, action_copy,
                   type_list, selection;
    } atoms_{};

    xcb_window_t selection_owner() const;
    bool get_rtf(std::string& rtf);
    bool request(xcb_atom_t target, xcb_atom_t& type, std::string& bytes,
                 xcb_atom_t selection = XCB_ATOM_NONE, xcb_timestamp_t time = XCB_CURRENT_TIME);
    void dispatch(const xcb_generic_event_t& event);
    void serve(const xcb_selection_request_event_t& request);
    void remove_transfer(size_t index, bool window_alive);

    xcb_connection_t* connection_ = nullptr;
    xcb_window_t root_ = XCB_WINDOW_NONE;
    xcb_window_t owner_ = XCB_WINDOW_NONE;
    Selection data_;
    std::vector<Transfer> transfers_;
    size_t chunk_size_ = 0;
};

}  // namespace alg
