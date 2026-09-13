#include "decl/assets.h"

#include <algorithm>

namespace alg::decl {

AssetTable::~AssetTable() {
    for (auto& [path, image] : cache_) {
        (void)path;
        if (image != nullptr) alg_image_destroy(image);
    }
}

void AssetTable::define(const std::string& name, const std::string& path_utf8) {
    paths_[name] = path_utf8;
}

bool AssetTable::defined(const std::string& name) const {
    return paths_.find(name) != paths_.end();
}

alg_image* AssetTable::get(const std::string& name, Diagnostics& diagnostics) {
    auto it = paths_.find(name);
    if (it == paths_.end()) {
        std::string known;
        for (const auto& [key, value] : paths_) {
            (void)value;
            if (!known.empty()) known += " / ";
            known += key;
        }
        diagnostics.add(Diagnostic::Level::Error, 0, 0,
                        "素材 '" + name + "' 没有定义" +
                            (known.empty() ? "（文档里一个素材都没登记）" : "（已登记: " + known + "）"));
        return nullptr;
    }

    // 按路径缓存：两个名字指同一个文件也只解码一次
    auto cached = cache_.find(it->second);
    if (cached != cache_.end()) return cached->second;
    if (failed_.find(it->second) != failed_.end()) return nullptr;   // 失败过就不再重试

    alg_image* image = alg_image_load(engine_, it->second.c_str());
    if (image == nullptr) {
        failed_[it->second] = it->second;
        diagnostics.add(Diagnostic::Level::Error, 0, 0,
                        "素材 '" + name + "' 读不出来: " + it->second);
        return nullptr;
    }
    cache_[it->second] = image;
    decoded_paths_.push_back(it->second);
    return image;
}

std::vector<std::string> AssetTable::names() const {
    std::vector<std::string> out;
    out.reserve(paths_.size());
    for (const auto& [name, value] : paths_) {
        (void)value;
        out.push_back(name);
    }
    return out;
}

} // namespace alg::decl
