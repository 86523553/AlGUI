#pragma once

#include <algui/algui.h>

#include <cstdint>

namespace {

struct VisibleRow {
    int32_t kind;    ///< 0 = 数据行，1 = 分组头
    int32_t id;      ///< kind==0 时是条目 id；kind==1 时是组号
    int32_t group;   ///< 所属组（-1 = 无）
    int32_t depth;   ///< 树的缩进层（0 = 根层；分组/平表恒为 0）
};

} // namespace
