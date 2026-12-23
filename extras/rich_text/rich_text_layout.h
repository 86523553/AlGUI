#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace algrich {

struct RichInlineSize {
    int32_t start;
    float width;
    float height;
};

struct RichLine {
    int32_t start = 0;    ///< 行首字节偏移（含）
    int32_t end = 0;      ///< 行尾字节偏移（不含分隔符本身；行尾 EOP 不算进来）
    int32_t eop = 0;      ///< 本行末尾换行符的字节数（0 = 软折行/文末；1..2 = \n/\r\n）
    float   y = 0.0f;     ///< 行顶（相对文本起点，像素）
    float   h = 0.0f;     ///< 行高（像素，引擎量的）
    float   text_h = 0.0f; ///< 本行字符所需高度，图片可以把总行高撑得更高
    float   width = 0.0f; ///< 排版前进量（含尾随空白）
    bool    first_in_para = true;
};

class RichLayout {
public:
    /// 量一段文本在 max_width 内的尺寸。返回 {w, h}。
    /// 真实实现 = alg_window_measure_text(win, widget, text, max_width)。
    using MeasureFn = std::function<void(std::string_view text, float max_width, float* w,
                                         float* h)>;
    using LineHeightFn = std::function<float()>;
    // 根据文本段起点的格式设置排版参数。
    using PrepareFn = std::function<void(std::string_view text, size_t byte_at)>;

    // 返回指定宽度内的行数和最宽行宽度。
    using MeasureLinesFn =
        std::function<bool(std::string_view text, float max_width, int32_t* lines, float* widest)>;

    /// 重建行表与逐簇 x 表。
    /// text / avail_width 是缓存键（连同调用方自己的 model revision）。
    /// wrap = false 时整篇算一行（\n 也只当普通字符 —— 单行模式）。
    /// prepare 为 null 时按"整篇同一排版"处理（见 PrepareFn 的说明）。
    void rebuild(std::string_view text, float avail_width, bool wrap, const MeasureFn& measure,
                 const LineHeightFn& line_height,
                 const MeasureLinesFn& measure_lines = nullptr,
                 const PrepareFn& prepare = nullptr,
                 std::span<const RichInlineSize> images = {});

    void invalidate() { valid_ = false; }

    bool  valid() const noexcept { return valid_; }
    float width() const noexcept { return width_; }
    float height() const noexcept { return height_; }
    float line_height() const noexcept { return line_h_; }
    int32_t line_count() const noexcept { return static_cast<int32_t>(lines_.size()); }

    const RichLine& line(int32_t i) const;
    /// 位置 pos 所在行下标（越界夹取）。
    int32_t line_index_at(int32_t pos) const;
    // 纵坐标相对于内容区，越界时返回首行或末行。
    int32_t line_index_at_y(float y) const;
    /// 位置 pos 的 x（相对文本起点；落在簇内部时回退到该簇起点）。
    float x_at(int32_t pos) const;
    /// 位置 pos 的 y（行顶）。
    float y_at(int32_t pos) const;
    // 按相对于文本起点的坐标查找字节偏移。
    int32_t pos_at(float x, float y) const;

    /// 缓存键（调用方存下来，用于判断要不要 rebuild）。
    uint32_t key_revision = ~0u;
    float    key_width = -1.0f;
    bool     key_wrap = false;

private:
    /// 一行的逐簇 x（xs[0] == 0 表示行首；xs[i] 是第 i 个簇的起点 x）。
    struct LineX {
        std::vector<int32_t> byte;   ///< 每个簇的字节偏移（行首相对文本起点）
        std::vector<float>   x;      ///< 对应的 x（行首相对文本起点）
        float                width = 0.0f;
    };

    std::vector<RichLine> lines_{};
    std::vector<LineX>    xs_{};
    float width_ = 0.0f;
    float height_ = 0.0f;
    float line_h_ = 0.0f;
    bool  valid_ = false;
};

}  // namespace algrich
