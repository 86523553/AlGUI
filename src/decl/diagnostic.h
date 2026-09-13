// ============================================================================
//  诊断信息（解析类模块共用）
//
//  为什么要专门立一个类型：样式表与 JSON 文档都会遇到"看不懂的输入"，
//  而两边源码的教训都指向同一件事 —— **静默失败最贵**：
//    * XCGUI：颜色长度不对、资源名拼错、属性名写错、<color> 资源没人读，全都悄悄不生效，
//      排查时只能靠猜；它的 .css 里甚至有引用了不存在符号的选择器宏。
//    * ExDUIR：主题只在创建时快照，样式没生效时看不出是"没匹配上"还是"被覆盖了"。
//  所以这里的规矩是：不认识的东西一律报出来，并且**指向真正的原因**
//  （比如"漏了分号"而不是"颜色字符非法"），带上行号列号。
// ============================================================================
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
    /// 是否有某条消息包含该片段（测试与调用方判断用）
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
