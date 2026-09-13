#include "core/engine.h"

#include "backend/backend.h"
#include "core/widget.h"
#include "core/window.h"

#include <algorithm>

namespace alg {

Engine::Engine() {
    handle_ = engine_handles().alloc(HandleTag::Engine, this);
}

Engine::~Engine() {
    shutdown();
    engine_handles().free(handle_);      // 世代自增：旧引擎句柄永久失效
    handle_ = kInvalidHandle;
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

    // 后端能力在初始化时定型（运行期数据，供上层降级用，而不是散落的 #ifdef）
    capabilities_ = Capabilities{};
    if (platform_) {
        capabilities_ = platform_->capabilities();
    }
    if (render_) {
        const Capabilities r = render_->capabilities();
        capabilities_.gpu_accelerated = capabilities_.gpu_accelerated || r.gpu_accelerated;
        capabilities_.color_emoji = capabilities_.color_emoji || r.color_emoji;
        capabilities_.frame_scheduling = capabilities_.frame_scheduling || r.frame_scheduling;
        capabilities_.dpi_awareness = capabilities_.dpi_awareness || r.dpi_awareness;
        capabilities_.backend_name = r.backend_name;   // 渲染后端名信息量更大
    }
    backend_label_ = std::string(capabilities_.backend_name) + " + " +
                     (platform_ ? platform_->capabilities().backend_name : "no-platform");
    capabilities_.backend_name = backend_label_.c_str();
    return true;
}

void Engine::shutdown() {
    if (!initialized_) return;
    // 顺序很重要：窗口依赖 render/platform，必须先拆窗口
    windows_.clear();
    if (render_) { render_->shutdown(); render_.reset(); }
    if (platform_) { platform_->shutdown(); platform_.reset(); }
    initialized_ = false;
}

Window* Engine::create_window(const std::string& title_utf8, int width, int height) {    if (!initialized_) {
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

bool Engine::register_widget_class(WidgetClassDef def, std::string& err) {
    if (def.name.empty()) {
        err = "控件类名不能为空";
        return false;
    }
    if (def.proc == nullptr) {
        err = "控件类 " + def.name + " 缺少 proc";
        return false;
    }
    if (widget_classes_.count(def.name) != 0) {
        err = "控件类已注册: " + def.name;
        return false;
    }
    widget_classes_.emplace(def.name, std::move(def));
    return true;
}

const WidgetClassDef* Engine::find_widget_class(const std::string& name) const {
    const auto it = widget_classes_.find(name);
    return it == widget_classes_.end() ? nullptr : &it->second;
}

Widget* Engine::create_widget_of_class(const std::string& class_name, Widget* parent,
                                       const RectF& rect) {
    if (!initialized_) {
        set_error("引擎未初始化");
        return nullptr;
    }
    const WidgetClassDef* def = find_widget_class(class_name);
    if (def == nullptr) {
        set_error("未注册的控件类: " + class_name);
        return nullptr;
    }
    if (parent == nullptr) {
        set_error("自定义控件必须挂到父控件（通常传窗口根容器）");
        return nullptr;
    }
    auto widget = std::make_unique<CustomWidget>(*this, *def);
    widget->set_bounds(rect);
    Widget* added = parent->add_child(std::move(widget));
    // 挂进树之后再投 Init：此时 bounds 已经设好，控件可以按自己的尺寸初始化
    if (added != nullptr && added->kind() == WidgetKind::Custom) {
        static_cast<CustomWidget*>(added)->deliver_init();
    }
    return added;
}

Capabilities Engine::capabilities() const {
    return capabilities_;
}

} // namespace alg
