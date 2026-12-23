// 解析诊断。样式表和 JSON 文档共用消息格式与行列位置。
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace alg::decl {

struct Diagnostic {
    enum class Level : uint8_t { Warning, Error };

    Level       level = Level::Error;
    int         line = 0;        ///< 1 起（0 = 与位置无关，例如 JSON 结构问题）
    int         column = 0;      ///< 1 起
    std::string message;
};

/// 一组诊断。接口刻意与 vector 兼容（push_back + range-for），
/// 这样各解析器里的 `diags_.push_back({...})` 不用改写法。
class Diagnostics {
public:
    void push_back(Diagnostic d) { items_.push_back(std::move(d)); }
    void add(Diagnostic::Level level, int line, int column, std::string message) {
        items_.push_back(Diagnostic{level, line, column, std::move(message)});
    }

    size_t error_count() const noexcept;
    size_t warning_count() const noexcept;
    /// 是否存在包含指定片段的消息。
    bool contains(std::string_view substring) const;
    /// 多行文本，每行形如 `[错误] 12:5 消息`
    std::string report() const;

    auto begin() const noexcept { return items_.begin(); }
    auto end() const noexcept { return items_.end(); }
    size_t size() const noexcept { return items_.size(); }
    bool empty() const noexcept { return items_.empty(); }
    void clear() noexcept { items_.clear(); }

    std::vector<Diagnostic>&       items() noexcept { return items_; }
    const std::vector<Diagnostic>& items() const noexcept { return items_; }

private:
    std::vector<Diagnostic> items_;
};

} // namespace alg::decl
