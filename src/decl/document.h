// ============================================================================
//  JSON 文档 → 控件树（声明式层的入口）
//
//  设计取舍（对照两库的 XML 加载器）：
//    * **没有属性名 → setter 的映射表**。XCGUI 为 27 种元素各写了一套
//      create + CSS_Handle + CSS_Handle2（约 80 个函数），新增一个属性要改 4 处。
//      这里只有一件事：把声明写进**命名样式属性**，剩下的交给控件自己读。
//      于是"控件认识哪些属性"由控件决定，文档层不需要知道。
//    * 结构（谁是子节点、放哪）走显式字段：`rect` + `children`，不做自动布局
//      （XCGUI 也没有；它唯一的弹性布局是命令式搭出来的 pane 百分比树）。
//    * 样式与结构分离：`styles` 是 CSS 文本（可多段），元素上的 `style` 是内联覆盖。
//      内联**最后写**，因此天然胜过样式表（与 CSS 的直觉一致），不靠特异性去凑。
//    * 类型名直接映射控件：button / label / container，其它名字走
//      alg_widget_create_ex（已注册的扩展控件类也能被文档实例化）。
// ============================================================================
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
    alg_widget* widget = nullptr;
    std::string type;                    ///< button / label / container / 自定义类名
    std::string id;                      ///< #id
    std::vector<std::string> classes;    ///< .class
    std::vector<Node> children;
    std::string json_path;               ///< 出错时回显用，形如 window.children[0]
    /// 元素上的内联样式（解析后的声明）。**必须留着**：换肤时要重新写一遍，
    /// 否则"重新套一遍样式表"会把内联覆盖冲掉（CSS 里内联不该被样式表改掉）
    std::vector<Declaration> inline_declarations;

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
    static Document build(alg_engine* engine, alg_widget* parent, std::string_view json_utf8);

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
    alg_engine* engine_ = nullptr;
    Node        root_{};
    StyleSheet  sheet_{};
    Diagnostics diagnostics_;
    std::unique_ptr<AssetTable> assets_;
    ImageResolver resolver_{};
};

} // namespace alg::decl
