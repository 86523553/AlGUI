// ============================================================================
//  CSS 式样式表：解析 + 层叠求值
//
//  学两库的教训（子 agent 把两边的实现都核实过了）：
//    * XCGUI 的"伪 CSS"其实是一次性把属性翻译成 setter 调用：三档匹配（all/class/id）、
//      无特异性、状态编码进属性名（image_leave/stay/down/...）、样式无条件覆盖内联。
//      结果是"新增一个属性要改 4 个地方"，而且 hover 想同时改底色+文字色都表达不了。
//    * ExDUIR 的主题是 .ext 包 + INI，创建时快照，没有选择器/层叠，换肤得重建控件。
//
//  这里就做四件事，并把每件事的语义写清楚：
//    1. 选择器：类型 / .class / #id / :伪类（可组合，逗号分隔列表）
//    2. 特异性：id=100, class=10, 伪类=10, 类型=1；同分才看出现顺序
//    3. 变量：--name: value 定义，var(--name[, fallback]) 引用（换肤 = 换一份变量表）
//    4. 伪类不参与匹配、只决定"写进哪个状态槽"：
//       因为控件本来就是按状态查调色板的，所以 button:hover { … } 只要把值写进
//       hover 那一格就够了 —— 不需要在状态变化时重跑层叠。这是状态调色板设计的红利。
//
//  不做的事（明确写下来，免得当成"应该有"）：后代/子代组合器、媒体查询、!important、
//  简写展开（margin/padding 四值）、多伪类组合。缺了就要报出来，不能静默忽略。
// ============================================================================
#pragma once

#include "core/types.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace alg::decl {

// ---------------------------------------------------------------------------
//  值
// ---------------------------------------------------------------------------
struct Value {
    enum class Kind : uint8_t { None, Color, Number, String };

    Kind   kind = Kind::None;
    Color  color{};
    float  number = 0.0f;
    /// 原文（报错时回显用；String 类型时是去引号后的内容）
    std::string text;

    bool empty() const noexcept { return kind == Kind::None; }
};

// ---------------------------------------------------------------------------
//  选择器
// ---------------------------------------------------------------------------
struct Selector {
    std::string type;                 ///< 类型名：button / label / window / 自定义类名
    std::string id;                   ///< #id（空表示不限）
    std::vector<std::string> classes; ///< .class（可多个）
    std::string pseudo;               ///< 伪类名（空 = 不限定状态）；见 pseudo_state()
    int32_t     state = -1;           ///< 伪类映射出的状态槽；-1 = 不限
    /// `:root` 只当"变量袋"用（CSS 里它匹配根元素，这里严格地说**不匹配任何控件**）：
    /// 变量在解析后统一收集，规则本身不往控件上写值，所以命中与否不影响结果。
    bool        variables_only = false;
    uint32_t    specificity = 0;      ///< id*100 + class*10 + 伪类*10 + 类型*1
    size_t      order = 0;            ///< 出现顺序（同分时的决胜）

    bool matches(std::string_view node_type, std::string_view node_id,
                 const std::vector<std::string>& node_classes) const;
    std::string to_string() const;
};

/// 伪类名 → 状态槽。不认识返回 -1（调用方据此报错，而不是静默当"正常态"）
int32_t pseudo_state(std::string_view pseudo);
/// 状态槽 → 伪类名（报错信息与调试输出用）
const char* pseudo_name(int32_t state);

// ---------------------------------------------------------------------------
//  声明与规则
// ---------------------------------------------------------------------------
struct Declaration {
    std::string name;    ///< 属性名（background-color / border-radius / --变量）
    Value       value;
    size_t      order = 0;   ///< 出现顺序（同一规则内后者覆盖前者）
};

struct Rule {
    std::vector<Selector>    selectors;     ///< 逗号分隔的列表，任一命中即生效
    std::vector<Declaration> declarations;
    size_t                   order = 0;
};

/// 一条解析出来的诊断（行号从 1 开始）。不静默、不丢：调用方打印或断言
struct Diagnostic {
    enum class Level : uint8_t { Warning, Error };
    Level       level = Level::Error;
    int         line = 0;
    int         column = 0;
    std::string message;
};

// ---------------------------------------------------------------------------
//  样式表
// ---------------------------------------------------------------------------
class StyleSheet {
public:
    /// 解析失败不抛异常：错误进 diagnostics，已解析成功的部分照常可用
    static StyleSheet parse(std::string_view css);

    const std::vector<Rule>& rules() const noexcept { return rules_; }
    const std::vector<Declaration>& variables() const noexcept { return variables_; }
    const std::vector<Diagnostic>& diagnostics() const noexcept { return diagnostics_; }

    size_t error_count() const noexcept;
    /// 诊断汇总成一行行文本（demo/自检直接打印）
    std::string report() const;

    struct Match {
        std::string type;
        std::string id;
        std::vector<std::string> classes;
    };

    /// 某状态槽下，命中该元素的所有声明，**已按 (特异性, 顺序) 排序**（后者覆盖前者）。
    /// 基态槽用 kAnyStateSlot（= ALG_STYLE_ANY_STATE）。
    std::vector<const Declaration*> resolve(const Match& element, int32_t state) const;

    /// 该元素命中的全部状态槽（用于"这一条元素要不要重算"的判断）
    std::vector<int32_t> matched_states(const Match& element) const;

    /// 基态槽：不带伪类的规则
    static constexpr int32_t kAnyStateSlot = -1;

private:
    std::vector<Rule>        rules_;
    std::vector<Declaration> variables_;   ///< :root / 任意位置的 --变量（后者覆盖前者）
    std::vector<Diagnostic>  diagnostics_;
};

} // namespace alg::decl
