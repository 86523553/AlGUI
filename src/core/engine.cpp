#include "core/engine.h"

#include "backend/backend.h"
#include "core/widget.h"
#include "core/window.h"

#include <algorithm>

namespace alg {

Engine::Engine() = default;

Engine::~Engine() {
    shutdown();
}

bool Engine::init(const EngineConfig& cfg) {
    cfg_ = cfg;
    if (cfg_.default_font_utf8.empty()) cfg_.default_font_utf8 = "Microsoft YaHei UI";
    if (cfg_.default_font_size <= 0.0f) cfg_.default_font_size = 14.0f;

    std::string err;

    platform_ = create_platform();
    if (!platform_ || !platform_->init(err)) {
        set_error("平台后端初始化失败: " + err);
        return false;
    }

    render_ = create_render_backend();
    if (!render_ || !render_->init(err)) {
        set_error("渲染后端初始化失败: " + err);
        platform_->shutdown();
        platform_.reset();
        return false;
    }

    initialized_ = true;
    return true;
}

void Engine::shutdown() {
    if (!initialized_) return;
    // 顺序很重要：窗口依赖 render/platform，必须先拆窗口
    windows_.clear();
    widgets_.clear();
    if (render_) { render_->shutdown(); render_.reset(); }
    if (platform_) { platform_->shutdown(); platform_.reset(); }
    initialized_ = false;
}

Window* Engine::create_window(const std::string& title_utf8, int width, int height) {
    if (!initialized_) {
        set_error("引擎未初始化");
        return nullptr;
    }
    auto win = std::make_unique<Window>(*this);
    WindowDesc desc;
    desc.title_utf8 = title_utf8;
    desc.width = width;
    desc.height = height;

    std::string err;
    if (!win->create(desc, err)) {
        set_error("创建窗口失败: " + err);
        return nullptr;
    }
    Window* raw = win.get();
    windows_.push_back(std::move(win));
    return raw;
}

void Engine::destroy_window(Window* w) {
    const auto it = std::find_if(windows_.begin(), windows_.end(),
                                 [w](const std::unique_ptr<Window>& p) { return p.get() == w; });
    if (it != windows_.end()) windows_.erase(it);
}

bool Engine::is_valid_window(const Window* w) const {
    return w != nullptr &&
           std::any_of(windows_.begin(), windows_.end(),
                       [w](const std::unique_ptr<Window>& p) { return p.get() == w; });
}

int Engine::run() {
    if (!initialized_) {
        set_error("引擎未初始化");
        return -1;
    }
    return platform_->run();
}

void Engine::quit() {
    if (initialized_) platform_->quit();
}

uint32_t Engine::thread_id() const {
    return initialized_ ? platform_->thread_id() : 0;
}

} // namespace alg
