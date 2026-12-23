#pragma once

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace alg {

constexpr size_t kTransferLimit = 128u * 1024 * 1024;
constexpr size_t kMaxTransferFiles = 65536;
using ClipboardData = std::vector<std::pair<std::string, std::string>>;
using FileDropHandler = std::function<void(const std::vector<std::string>&, float, float)>;

}  // namespace alg
