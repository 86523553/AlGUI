#pragma once

#include "scene.h"
#include <algui/algui_edit.h>
#include <mutex>
#include <string>

// Only the engine thread accesses widgets. The platform receives a copy and
// returns the focus token with every edit, including delayed IME callbacks.
struct SceneEditorState {
    enum { Multiline = 1, Password = 2, Digits = 4 };
    int focus{}, flags{}, anchor{}, caret{}, ack{};
    bool show{};
    std::string text;
};

struct SceneEdit {
    enum Op { Compose, Replace, Select, Key };
    int focus{}, sequence{}, op{}, start{}, end{}, anchor{}, caret{};
    std::string text;
};

class SceneEditor {
    const bool composite_;
    alg_widget target_{};
    alg_window window_{};
    int generation_{};
    uint64_t revision_{};
    std::mutex mutex_;
    SceneEditorState snapshot_;
    bool dirty_{};

    alg_window input_window(alg_window root) const {
        return composite_ ? alg_host_input_window(root) : root;
    }

public:
    explicit SceneEditor(bool composite = false) : composite_(composite) {}

    bool take(SceneEditorState& state) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!dirty_) return false;
        state = snapshot_;
        snapshot_.show = dirty_ = false;
        return true;
    }

    // Called after input and on presentation (programmatic focus/text changes).
    bool sync(alg_window root, bool tap = false, const SceneEdit* completed = nullptr) {
        const auto win = input_window(root);
        auto w = win ? alg_window_focused_widget(win) : 0;
        int32_t anchor = 0, caret = 0;
        const auto style = [&](const char* key) {
            return alg_widget_style_number(w, key, 0, ALG_STYLE_ANY_STATE) != 0;
        };
        if (w && (!algui_edit_box_selection_utf8(w, &anchor, &caret) ||
                  !alg_widget_is_visible(w) || alg_widget_get_state(w) == ALG_STATE_DISABLED ||
                  style(ALGUI_STYLE_READONLY))) w = 0;
        const int flags = !w ? 0 :
            (style(ALGUI_STYLE_MULTILINE) ? SceneEditorState::Multiline : 0) |
            (style(ALGUI_STYLE_PASSWORD) ? SceneEditorState::Password : 0) |
            (style(ALGUI_STYLE_EDIT_DIGITS_ONLY) ? SceneEditorState::Digits : 0);
        const bool changed = target_ != w || (w && (window_ != win || snapshot_.flags != flags));
        if (!w && !changed) return false;
        if (tap && w) {
            const auto bounds = alg_widget_get_bounds(w);
            float x{}, y{};
            tap = alg_window_pointer_pos(win, &x, &y) && x >= bounds.x && y >= bounds.y &&
                  x < bounds.x + bounds.w && y < bounds.y + bounds.h;
        }
        if (changed) {
            target_ = w;
            window_ = w ? win : 0;
            if (++generation_ == INT32_MAX) generation_ = 1;
        }
        const bool readable = w && !(flags & SceneEditorState::Password);
        const auto revision = readable ? alg_widget_text_revision(w) : 0;
        if (!readable) anchor = caret = 0;
        const int ack = completed && completed->focus == generation_ ? completed->sequence : 0;

        std::lock_guard<std::mutex> lock(mutex_);
        auto& s = snapshot_;
        if (!changed && !tap && !ack && s.anchor == anchor && s.caret == caret && revision_ == revision)
            return false;
        if (changed) {
            s.focus = w ? generation_ : 0;
            s.flags = flags;
            s.show = false;
            s.ack = 0;
        } else if (ack > s.ack) {
            s.ack = ack;
        }
        s.show |= tap && w;
        if (changed || revision_ != revision) {
            s.text = readable ? alg_widget_get_text(w) : "";
            revision_ = revision;
        }
        s.anchor = anchor;
        s.caret = caret;
        dirty_ = true;
        return true;
    }

    void apply(alg_window root, const SceneEdit& edit) {
        const auto active = [&] {
            return target_ && generation_ == edit.focus && input_window(root) == window_ &&
                   alg_window_focused_widget(window_) == target_;
        };
        sync(root);
        if (!active()) return;
        const bool password = (snapshot_.flags & SceneEditorState::Password) != 0;
        if (edit.op == SceneEdit::Compose && !edit.text.empty() && !password) {
            if (!algui_edit_box_preedit(target_, nullptr, 0))
                alg_window_inject_ime_start(window_, 0);
            if (active()) alg_window_inject_ime_composition(window_, edit.text.c_str(), edit.caret, 0);
            return;
        }
        if (algui_edit_box_preedit(target_, nullptr, 0)) alg_window_inject_ime_cancel(window_);
        if (!active()) return;
        if (edit.op == SceneEdit::Key) {
            alg_window_inject_key(window_, static_cast<alg_key>(edit.start), edit.end);
            return;
        }
        if (edit.op == SceneEdit::Replace) {
            if (!password && edit.start >= 0)
                algui_edit_box_set_selection_utf8(target_, edit.start, edit.end);
            if (!edit.text.empty()) alg_window_inject_text(window_, edit.text.c_str());
            else if (edit.end > edit.start) alg_window_inject_key(window_, ALG_KEY_DELETE, 0);
        }
        // Text callbacks can open a modal loop, destroy this widget or move focus.
        if (!password && edit.anchor >= 0 && active())
            algui_edit_box_set_selection_utf8(target_, edit.anchor, edit.caret);
    }
};

bool scene_editor_state(alg_mobile_scene* scene, SceneEditorState& state);
bool scene_edit(alg_mobile_scene* scene, const SceneEdit& edit);
