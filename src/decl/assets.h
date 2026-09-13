// ============================================================================
//  素材表：名字 → 文件路径 → 图像句柄
//
//  为什么要它：样式里写 `background-image: "@gear"`（或 `url(...)`）比写文件路径好 ——
//  换素材只改一处，样式文本也更好读。这是从 XCGUI 学来的**唯一**一条：
//  `@资源名` 的间接引用解耦了"布局/样式"与"具体文件"。
//
//  但 XCGUI 那套的实现要换掉（子 agent 核实过）：
//    * 它在**查找函数里顺手解码**，同一张图被 N 个控件引用就解 N 次 → 这里按路径缓存；
//    * 资源名拼错返回 NULL，调用处 `if(hImage)` 才 setter → 静默不生效。
//      这里缺失引用**必须报进 diagnostics**，并且能在文档层查出来。
// ============================================================================
#pragma once

#include "decl/diagnostic.h"

#include <algui/algui.h>

#include <map>
#include <string>
#include <vector>

namespace alg::decl {

class AssetTable {
public:
    explicit AssetTable(alg_engine* engine) : engine_(engine) {}
    ~AssetTable();
    AssetTable(const AssetTable&) = delete;
    AssetTable& operator=(const AssetTable&) = delete;

    /// 登记名字（不立刻解码；用到才读盘）
    void define(const std::string& name, const std::string& path_utf8);
    bool defined(const std::string& name) const;

    /// 取图：未登记 → nullptr 并记一条"未定义"；登记了但读盘失败 → nullptr 并记一条"读不出来"
    alg_image* get(const std::string& name, Diagnostics& diagnostics);

    /// 已登记的名字（文档层报错时列出来，便于对照拼写）
    std::vector<std::string> names() const;
    /// 真正解码过的文件路径（自检用：验证"按路径缓存"确实只解一次）
    const std::vector<std::string>& decoded_paths() const noexcept { return decoded_paths_; }

private:
    alg_engine* engine_ = nullptr;
    std::map<std::string, std::string> paths_;
    std::map<std::string, alg_image*> cache_;   ///< 按**路径**缓存：两个名字指同一文件只解一次
    std::map<std::string, std::string> failed_; ///< 失败的路径也记住，避免每个控件都重试一次
    std::vector<std::string> decoded_paths_;
};

} // namespace alg::decl
