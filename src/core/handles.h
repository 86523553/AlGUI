// ============================================================================
//  句柄表：句柄 = 索引 + 世代 + 类型标签（打包进 64 位值）
//
//  为什么不用"裸指针当句柄"（对照 ExDUIR 的 HandleTable + _handle_validate）：
//    * 世代号让**已销毁的旧句柄永久失效**：即使槽位被新对象复用，旧句柄也不会
//      悄悄指向别的对象（防 ABA）—— 单靠"指针在不在存活集合里"挡不住这个
//    * 类型标签让"窗口句柄当控件句柄"这类错误被确定性拒绝
//    * 客户端拿到的是编号而不是地址，不泄漏内存布局
//
//  编码（64 位）：
//    [ 0..23 ] 槽位索引 + 1（0 永远无效）
//    [24..31 ] 类型标签 HandleTag
//    [32..63 ] 世代号
// ============================================================================
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace alg {

static_assert(sizeof(void*) == 8, "句柄打包进 64 位，目前要求 64 位平台");

using Handle = uint64_t;

inline constexpr Handle kInvalidHandle = 0;
inline constexpr uint32_t kIndexBits = 24;
inline constexpr Handle kIndexMask = (Handle{1} << kIndexBits) - 1;
inline constexpr uint32_t kTagShift = 24;
inline constexpr uint32_t kGenShift = 32;

enum class HandleTag : uint32_t {
    None = 0,
    Engine = 1,
    Window = 2,
    Widget = 3,
    Image = 4
};

class HandleTable {
public:
    /// 登记一个对象，返回它的句柄
    Handle alloc(HandleTag tag, void* ptr);

    /// 校验并取出对象指针；句柄无效 / 类型不符 / 世代过期都返回 nullptr
    void* get(Handle handle, HandleTag tag) const;

    /// 释放句柄：世代号自增，旧句柄立即永久失效
    void free(Handle handle);

    size_t alive_count() const noexcept { return alive_; }

private:
    struct Slot {
        uint32_t generation = 1;   ///< 世代号：每次复用都 +1
        uint32_t tag = 0;
        void*    ptr = nullptr;
        bool     used = false;
    };

    std::vector<Slot>     slots_{};
    std::vector<uint32_t> free_slots_{};
    size_t                alive_ = 0;
};

/// 进程级句柄表。
/// 说明：这是"资源注册表"，不是引擎状态 —— 引擎实例之间依然互相隔离；
/// 用进程级是为了让任何 API 都能在不额外传引擎参数的前提下校验句柄。
HandleTable& engine_handles();
HandleTable& window_handles();
HandleTable& widget_handles();
HandleTable& image_handles();

// ---- 小工具：句柄 ↔ 指针 ----------------------------------------------
inline Handle handle_of(const void* ptr) noexcept {
    return static_cast<Handle>(reinterpret_cast<uintptr_t>(ptr));
}
inline void* ptr_of(Handle handle) noexcept {
    return reinterpret_cast<void*>(static_cast<uintptr_t>(handle));
}

} // namespace alg
