// ============================================================================
//  引擎实例（不是全局单例）
//
//  ExDUIR 用 Ex_Init() + 两个全局表 g_Li/g_Ri：一个进程只能有一套引擎，
//  默认字体/DPI/句柄表全进程共享，多后端并存和单测隔离都做不到。
//  这里所有状态挂在 Engine 实例上，由 alg_engine_create 返回句柄。
// ============================================================================
#pragma once

#include "core/event.h"
#include "core/handles.h"
#include "core/image.h"
#include "core/types.h"
#include "core/widget_class.h"

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace alg {

class Platform;
class RenderBackend;
class Widget;
class Window;
struct WindowDesc;   ///< 定义在 window.h（engine.h 只按引用收它，不把 window.h 拉进来）

struct EngineConfig {
    std::string default_font_utf8{"Microsoft YaHei UI"};
    float       default_font_size = 14.0f;
};

class Engine {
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

    // ---- 句柄：对外只给编号，不给地址 ----
    Handle handle() const noexcept { return handle_; }

    // ---- 控件类注册表（第三方扩展点，对应 ExDUIR 的 Ex_ObjRegister）----
    bool register_widget_class(WidgetClassDef def, std::string& err);
    const WidgetClassDef* find_widget_class(const std::string& name) const;
    Widget* create_widget_of_class(const std::string& class_name, Widget* parent, const RectF& rect);

    // ---- 图像资源（引擎持有；同路径只解码一次）----
    ImageResource* load_image_file(const std::string& utf8_path);
    ImageResource* load_image_memory(const void* data, size_t size);
    ImageResource* find_image(Handle handle) const;
    void           destroy_image(ImageResource* image);

    // ---- 后端能力（运行期数据，替代散落的 #ifdef）----
    Capabilities capabilities() const;

    Window* create_window(const WindowDesc& desc);
    void    destroy_window(Window* w);

    int  run();
    void quit();
    uint32_t thread_id() const;

private:
    EngineConfig            cfg_{};
    std::unique_ptr<Platform>      platform_;
    std::unique_ptr<RenderBackend> render_;
    std::vector<std::unique_ptr<Window>> windows_;
    std::vector<std::unique_ptr<ImageResource>> images_;
    std::unordered_map<std::string, ImageResource*> image_cache_;   ///< 路径 utf8 → 资源
    std::unordered_map<std::string, WidgetClassDef> widget_classes_;
    std::string             backend_label_{};
    Capabilities            capabilities_{};
    std::string             error_{};
    Handle                  handle_ = kInvalidHandle;
    bool                    initialized_ = false;
};

} // namespace alg
