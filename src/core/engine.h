// ============================================================================
//  引擎实例（不是全局单例）
//
//  ExDUIR 用 Ex_Init() + 两个全局表 g_Li/g_Ri：一个进程只能有一套引擎，
//  默认字体/DPI/句柄表全进程共享，多后端并存和单测隔离都做不到。
//  这里所有状态挂在 Engine 实例上，由 alg_engine_create 返回句柄。
// ============================================================================
#pragma once

#include "core/abi_types.h"
#include "core/types.h"

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

namespace alg {

class Platform;
class RenderBackend;
class Widget;
class Window;

struct EngineConfig {
    std::string default_font_utf8{"Microsoft YaHei UI"};
    float       default_font_size = 14.0f;
};

class Engine : public alg_engine {
public:
    Engine();
    ~Engine();

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    bool init(const EngineConfig& cfg);
    void shutdown();

    const std::string& last_error() const noexcept { return error_; }
    void set_error(std::string msg) { error_ = std::move(msg); }

    RenderBackend& render() const noexcept { return *render_; }
    Platform&      platform() const noexcept { return *platform_; }
    const EngineConfig& config() const noexcept { return cfg_; }

    // ---- 句柄校验：ABI 层靠这两个注册表拦住野指针 ----
    void register_widget(Widget* w) { widgets_.insert(w); }
    void unregister_widget(Widget* w) { widgets_.erase(w); }
    bool is_valid_widget(const Widget* w) const { return w != nullptr && widgets_.count(w) != 0; }

    Window* create_window(const std::string& title_utf8, int width, int height);
    void    destroy_window(Window* w);
    bool    is_valid_window(const Window* w) const;

    int  run();
    void quit();
    uint32_t thread_id() const;

private:
    EngineConfig            cfg_{};
    std::unique_ptr<Platform>      platform_;
    std::unique_ptr<RenderBackend> render_;
    std::vector<std::unique_ptr<Window>> windows_;
    std::unordered_set<const Widget*>    widgets_;
    std::string             error_{};
    bool                    initialized_ = false;
};

} // namespace alg
