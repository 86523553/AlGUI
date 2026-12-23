// 素材表将资源名映射到文件路径，按路径缓存解码结果。缺失引用写入诊断信息。
#pragma once

#include "decl/diagnostic.h"

#include <algui/algui.h>

#include <map>
#include <string>
#include <vector>

namespace alg::decl {

class AssetTable {
public:
    explicit AssetTable(alg_engine engine) : engine_(engine) {}
    ~AssetTable();
    AssetTable(const AssetTable&) = delete;
    AssetTable& operator=(const AssetTable&) = delete;

    /// 登记名字（不立刻解码；用到才读盘）
    void define(const std::string& name, const std::string& path_utf8);
    bool defined(const std::string& name) const;

    /// 取图：未登记 → nullptr 并记一条"未定义"；登记了但读盘失败 → nullptr 并记一条"读不出来"
    alg_image get(const std::string& name, Diagnostics& diagnostics);

    /// 已注册的资源名，用于错误提示。
    std::vector<std::string> names() const;
    /// 真正解码过的文件路径（自检用：验证"按路径缓存"确实只解一次）
    const std::vector<std::string>& decoded_paths() const noexcept { return decoded_paths_; }

private:
    alg_engine engine_ =  0;
    std::map<std::string, std::string> paths_;
    std::map<std::string, alg_image> cache_;   ///< 按路径缓存：两个名字指同一文件只解一次
    std::map<std::string, std::string> failed_; ///< 失败的路径也记住，避免每个控件都重试一次
    std::vector<std::string> decoded_paths_;
};

} // namespace alg::decl
