//  AlGUI 声明式 UI 的 C++ header-only 链式封装
//
//  完全建立在公共纯 C ABI（<algui/algui_decl.h>）之上：
//    * 不引入任何内部头或 C++ ABI 依赖，静态库与动态库（DLL/.so）同样可用；
//    * 提供 RAII 生命周期、lambda 命令路由、链式换肤，并可直接与 algui::Widget /
//      algui::Button 配合使用。

#pragma once

#include <algui/algui.hpp>
#include <algui/algui_decl.h>

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace algui {

class DeclDoc {
public:
    using CommandHandler = std::function<void(alg_widget widget, std::string_view command,
                                              std::string_view id)>;

    DeclDoc() = default;
    explicit DeclDoc(alg_decl_doc* raw) noexcept : handle_(raw) {}
    ~DeclDoc() { reset(); }

    DeclDoc(const DeclDoc&) = delete;
    DeclDoc& operator=(const DeclDoc&) = delete;

    DeclDoc(DeclDoc&& other) noexcept
        : handle_(std::exchange(other.handle_, nullptr)),
          handler_(std::move(other.handler_)) {}

    DeclDoc& operator=(DeclDoc&& other) noexcept {
        if (this != &other) {
            reset();
            handle_ = std::exchange(other.handle_, nullptr);
            handler_ = std::move(other.handler_);
        }
        return *this;
    }

    static DeclDoc build(alg_engine engine, alg_widget parent, const char* json_utf8) {
        return DeclDoc(alg_decl_build(engine, parent, json_utf8));
    }

    static DeclDoc build(const Engine& engine, const Window& window, const char* json_utf8) {
        return DeclDoc(alg_decl_build(engine.handle(), window.root().handle(), json_utf8));
    }

    static DeclDoc build(const Engine& engine, const Ui& ui, const char* json_utf8) {
        return DeclDoc(alg_decl_build(engine.handle(), ui.handle(), json_utf8));
    }

    void reset() noexcept {
        if (handle_ != nullptr) {
            alg_decl_destroy(handle_);
            handle_ = nullptr;
        }
        handler_.reset();
    }

    alg_decl_doc* handle() const noexcept { return handle_; }
    bool          valid() const noexcept { return handle_ != nullptr; }
    bool          ok() const noexcept { return handle_ != nullptr && alg_decl_ok(handle_) != 0; }
    explicit operator bool() const noexcept { return ok(); }

    int32_t error_count() const noexcept { return alg_decl_error_count(handle_); }
    int32_t warning_count() const noexcept { return alg_decl_warning_count(handle_); }
    std::string_view diagnostics() const noexcept {
        const char* text = alg_decl_diagnostics(handle_);
        return text != nullptr ? std::string_view(text) : std::string_view{};
    }

    alg_widget root() const noexcept { return alg_decl_root(handle_); }
    alg_widget find(const char* id_utf8) const noexcept { return alg_decl_find(handle_, id_utf8); }
    Widget      widget(const char* id_utf8) const noexcept { return Widget(find(id_utf8)); }
    Button      button(const char* id_utf8) const noexcept { return Button(find(id_utf8)); }

    std::string_view command_of(const char* id_utf8) const noexcept {
        const char* cmd = alg_decl_command(handle_, id_utf8);
        return cmd != nullptr ? std::string_view(cmd) : std::string_view{};
    }

    int32_t node_count() const noexcept { return alg_decl_node_count(handle_); }

    DeclDoc& reapply_css(const char* css_utf8, int32_t* changed_out = nullptr) {
        const int32_t changed = alg_decl_reapply_css(handle_, css_utf8);
        if (changed_out != nullptr) *changed_out = changed;
        return *this;
    }

    DeclDoc& on_command(CommandHandler fn) {
        if (!handle_) return *this;
        if (!fn) {
            alg_decl_bind_commands(handle_, nullptr, nullptr);
            handler_.reset();
            return *this;
        }
        handler_ = std::make_unique<CommandHandler>(std::move(fn));
        alg_decl_bind_commands(handle_, &command_thunk, handler_.get());
        return *this;
    }

private:
    static void ALG_CALL command_thunk(alg_widget widget, const char* command_utf8,
                                       const char* id_utf8, void* user) {
        auto* fn = static_cast<CommandHandler*>(user);
        if (fn != nullptr && *fn) {
            (*fn)(widget,
                  command_utf8 != nullptr ? std::string_view(command_utf8) : std::string_view{},
                  id_utf8 != nullptr ? std::string_view(id_utf8) : std::string_view{});
        }
    }

    alg_decl_doc*                   handle_ = nullptr;
    std::unique_ptr<CommandHandler> handler_;
};

inline DeclDoc decl_ui(const Engine& engine, const Ui& ui, const char* json_utf8) {
    return DeclDoc::build(engine, ui, json_utf8);
}

inline DeclDoc decl_ui(const Engine& engine, const Window& window, const char* json_utf8) {
    return DeclDoc::build(engine, window, json_utf8);
}

} // namespace algui
