// 64 位句柄编码：位 0–23 为槽位索引加一，24–31 为类型标签，32–63 为世代号。
// 零值无效。复用槽位时更新世代号，避免旧句柄指向新对象。
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>
#if UINTPTR_MAX < UINT64_MAX
#include <unordered_map>
#endif

namespace alg {

static_assert(sizeof(uint64_t) == 8, "Handle 固定为 64 位无符号整数（x86/x64 通用）");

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
    Image = 4,
    Timer = 5
};

// The first live engine claims the process UI thread. Further engines may
// share it. Release only after the last engine's members have been destroyed.
class UiThreadLease {
public:
    UiThreadLease() noexcept;
    ~UiThreadLease();
    UiThreadLease(const UiThreadLease&) = delete;
    UiThreadLease& operator=(const UiThreadLease&) = delete;
    explicit operator bool() const noexcept { return acquired_; }

private:
    bool acquired_ = false;
};

bool on_ui_thread() noexcept;
bool ui_thread_active() noexcept;

class HandleTable {
public:
    /// 登记一个对象，返回它的句柄
    Handle alloc(HandleTag tag, void* ptr);

    /// 校验并取出对象指针；句柄无效 / 类型不符 / 世代过期都返回 nullptr
    void* get(Handle handle, HandleTag tag) const noexcept;

    /// 释放句柄：世代号自增，旧句柄立即永久失效
    void free(Handle handle) noexcept;

    size_t alive_count() const noexcept;

    // Widget callback tokens borrow a live slot. Only 32-bit clients need a translation table.
    uintptr_t widget_token(Handle widget);
    Handle widget_from_token(uintptr_t token) const noexcept;

private:
    struct Slot {
        uint32_t generation = 1;   ///< 世代号：每次复用都 +1
        uint32_t tag = 0;
        void*    ptr = nullptr;
        uint32_t next_free = 0;   ///< 以 1 为起点的空闲槽号，0 表示链尾
#if UINTPTR_MAX < UINT64_MAX
        uint32_t user_token = 0;
#endif
        bool     used = false;
    };

#if UINTPTR_MAX < UINT64_MAX
    std::unordered_map<uintptr_t, Handle> widget_tokens_;
    uintptr_t next_token_ = 1;
#endif
    std::vector<Slot>     slots_{};
    uint32_t              first_free_ = 0;
    size_t                alive_ = 0;
};

/// 进程级句柄表。
/// 说明：这是"资源注册表"，不是引擎状态 —— 引擎实例之间依然互相隔离；
/// 用进程级是为了让任何 API 都能在不额外传引擎参数的前提下校验句柄。
HandleTable& engine_handles();
HandleTable& window_handles();
HandleTable& widget_handles();
HandleTable& image_handles();


} // namespace alg
