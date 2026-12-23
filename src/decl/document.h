// JSON 文档以 rect 和 children 描述控件树，样式声明按属性名写入控件。
// 内联 style 优先于 styles 中的规则，扩展控件按已注册的类名创建。
#pragma once

#include "decl/apply.h"
#include "decl/assets.h"
#include "decl/diagnostic.h"
#include "decl/stylesheet.h"

#include <algui/algui.h>

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace alg::decl {

/// 文档里的一个节点：控件句柄 + 选择器匹配用的身份 + 结构
struct Node {
    alg_widget widget =  0;
    std::string type;                    ///< button / label / container / 自定义类名
    std::string id;                      ///< #id
    std::string command;                 ///< Application command identifier
    std::vector<std::string> classes;    ///< .class
    std::vector<Node> children;
    std::string json_path;               ///< 出错时回显用，形如 window.children[0]
    /// 元素上的内联样式原文与解析后的声明。留着原文是为了换肤时可重新求值内联 var(--*)，
    /// 否则内联引用 :root 变量在 reapply_styles 时无法跟随主题更新。
    std::string inline_css;
    std::vector<Declaration> inline_declarations;
    /// 上一次声明式层写入的属性名集合（换肤移除某属性时用于复位）
    std::vector<std::string> applied_properties;

    StyleSheet::Match match() const { return StyleSheet::Match{type, id, classes}; }
    /// 深度优先查找（含自身）
    Node* find_by_id(std::string_view wanted);
    /// 深度优先遍历（含自身）
    void visit(const std::function<void(Node&)>& fn);
    size_t count() const;
};

class Document {
public:
    Document() = default;
    Document(Document&&) noexcept = default;
    Document& operator=(Document&&) noexcept = default;

    /// 构建：解析 JSON → 建控件 → 套样式。
    /// parent 传窗口句柄（文档描述客户区内容）；失败时 root().widget 为 nullptr，
    /// 具体原因全在 diagnostics 里（不抛异常、不静默）
    static Document build(alg_engine engine, alg_widget parent, std::string_view json_utf8);

    const Diagnostics& diagnostics() const noexcept { return diagnostics_; }
    const StyleSheet&  style_sheet() const noexcept { return sheet_; }
    Node&              root() noexcept { return root_; }
    const Node&        root() const noexcept { return root_; }
    bool               ok() const noexcept { return diagnostics_.error_count() == 0; }

    /// 重新套一遍样式（换肤入口）：不清结构、不重建控件，只重算值。
    /// 返回真正发生变化的属性条数 —— 0 表示这次换肤对画面没有任何影响
    /// （内核按值差异决定要不要重绘，所以"白套一遍"不会引起无谓重画）。
    int reapply_styles(const StyleSheet& sheet);

    /// 素材表（文档里 `assets` 段登记的名字 → 文件路径）。
    /// 换肤/重套样式时要重新解析 `background-image: @名字`，所以它跟文档同寿命
    AssetTable* assets() noexcept { return assets_.get(); }
    /// 真正解码过几个文件（自检用：验证"按路径缓存"生效 —— 两个名字指同一文件只解一次）
    size_t decoded_asset_count() const noexcept {
        return assets_ != nullptr ? assets_->decoded_paths().size() : 0;
    }

private:
    ImageResolver make_resolver();

    alg_engine engine_ =  0;
    Node        root_{};
    StyleSheet  sheet_{};
    Diagnostics diagnostics_;
    std::unique_ptr<AssetTable> assets_;
};

} // namespace alg::decl
