// 每个 Engine 实例管理自己的窗口、字体和后端资源。
#pragma once

#include "core/event.h"
#include "core/error.h"
#include "core/dispatcher.h"
#include "core/handles.h"
#include "core/image.h"
#include "core/types.h"
#include "core/widget_class.h"

#include <cstdint>
#include <functional>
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
using NativeMessageFilter = bool (*)(void* native_event, void* user);

struct EngineConfig {
    std::string default_font_utf8{default_font_family};
    float       default_font_size = 14.0f;
};

class Engine {
    UiThreadLease ui_thread_;  // Declare first so it outlives all handle owners.
    // Destroy plugin state after every object that can still call plugin code.
    struct ReleaseStack {
        std::vector<std::function<void()>> callbacks;
        ~ReleaseStack();
    } releases_;
public:
    Engine();
    ~Engine();

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    bool init(const EngineConfig& cfg);
    void shutdown();
    void on_release(std::function<void()> release) { releases_.callbacks.push_back(std::move(release)); }

    void set_error(std::string_view msg) noexcept { report_message(msg); }

    RenderBackend& render() const noexcept { return *render_; }
    Platform&      platform() const noexcept { return *platform_; }
    const EngineConfig& config() const noexcept { return cfg_; }

    // 句柄：对外只给编号，不给地址
    Handle handle() const noexcept { return handle_; }

    // 控件类注册表
    bool register_widget_class(WidgetClassDef def, std::string& err);
    const WidgetClassDef* find_widget_class(const std::string& name) const;
    Widget* create_widget_of_class(const std::string& class_name, Widget* parent, const RectF& rect);

    // 控件反射元数据存储（由 ABI 反射层持有并随 Engine 生命周期自动释放）
    std::shared_ptr<void>& reflect_store() noexcept { return reflect_store_; }
    const std::shared_ptr<void>& reflect_store() const noexcept { return reflect_store_; }

    // 图像资源（引擎持有；同路径只解码一次）
    ImageResource* load_image_file(const std::string& utf8_path);
    ImageResource* load_image_memory(const void* data, size_t size);
    ImageResource* load_svg(const void* data, size_t size, int width, int height,
                            const std::string& cache_path = {});
    ImageResource* load_svg_file(const std::string& path, int width, int height);
    ImageResource* create_image_bgra(int32_t width, int32_t height, const void* bgra_pixels, int32_t stride,
                                     const std::string& cache_path = {});
    ImageResource* find_image(Handle handle) const;
    void           destroy_image(ImageResource* image);

    // 后端能力（运行期数据，替代散落的 #ifdef）
    Capabilities capabilities() const;

    // 系统字体族按名称排序，首次枚举后缓存。
    int32_t font_family_count() const;
    bool    font_family_at(int32_t index, FontFamilyInfo& out) const;

    Window* create_window(const WindowDesc& desc);
    void    destroy_window(Window* w);

    /// 收到某个窗口的 Close 事件：记账 + （只剩它自己时）退引擎
    void on_window_close(Window* window);
    /// 安全点：真正析构"已关掉的窗口"（`exclude` = 正在派发事件的那个，必须跳过）
    void sweep_closed_windows(Window* exclude);
    /// 还活着的窗口数（已请求关闭、但还没到安全点的仍算活着 —— 契约写进头文件注释）
    int32_t window_count() const { return static_cast<int32_t>(windows_.size()); }

    int  run(int* next_wait_ms = nullptr);
    int  run_modal(const std::function<bool()>& keep_running);
    void quit();
    bool delivering() const noexcept;
    Dispatcher dispatcher;
    void set_native_message_filter(NativeMessageFilter fn, void* user);

private:
    ImageResource* adopt_image(Image* raw, const std::string& path);
    EngineConfig            cfg_{};
    std::unique_ptr<Platform>      platform_;
    std::unique_ptr<RenderBackend> render_;
    std::vector<std::unique_ptr<Window>> windows_;

    /// 系统字体族快照（惰性；`mutable` 是因为 `font_family_at` 是 const 查询）
    mutable std::vector<FontFamilyInfo> font_families_;
    mutable bool                        font_families_loaded_ = false;
    void ensure_font_families() const;

    // 关闭事件可能在目标窗口的回调内触发。先登记请求，待下次派发前再析构。
    // 关闭单个窗口不影响其他窗口，最后一个窗口销毁时才退出消息循环。
    std::vector<Window*> pending_close_;
    std::vector<std::unique_ptr<ImageResource>> images_;
    std::unordered_map<std::string, ImageResource*> image_cache_;   ///< 路径 utf8 → 资源
    std::unordered_map<std::string, WidgetClassDef> widget_classes_;
    std::shared_ptr<void>   reflect_store_;
    std::string             backend_label_{};
    Capabilities            capabilities_{};
    Handle                  handle_ = kInvalidHandle;
    bool                    initialized_ = false;
    bool                    hosted_ = false;
};

} // namespace alg
