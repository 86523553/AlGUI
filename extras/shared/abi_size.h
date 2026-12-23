#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>

namespace algui::abi {

// Old callers can own an allocation shorter than the current C type.
template<class T>
std::uint32_t declared_size(const T* value) noexcept {
    static_assert(offsetof(T, struct_size) == 0 && sizeof(T::struct_size) == sizeof(std::uint32_t));
    std::uint32_t size;
    std::memcpy(&size, value, sizeof(size));
    return size;
}

// Historical output APIs accepted a zero-initialized, full-size buffer.
template<class T>
bool output_fits(const T* value) noexcept {
    if (!value) return false;
    const auto size = declared_size(value);
    return size == 0 || size >= sizeof(T);
}

// Each limit is the end of a complete, supported prefix, in ascending order.
// Passing zero for the size only means "current layout" on legacy interfaces.
enum class ZeroSize { Reject, CurrentLayout };
template<class T>
bool read_prefix(const T* source, T& result, std::initializer_list<std::size_t> limits,
                 ZeroSize zero = ZeroSize::Reject) noexcept {
    if (!source) return false;
    const auto size = declared_size(source);
    std::size_t bytes = sizeof(T);
    if (size < bytes && !(size == 0 && zero == ZeroSize::CurrentLayout)) {
        bytes = 0;
        for (auto end : limits) {
            if (end > size) break;
            bytes = end;
        }
        if (!bytes) return false;
    }
    result = {};
    std::memcpy(&result, source, bytes);
    result.struct_size = static_cast<std::uint32_t>(bytes);
    return true;
}

} // namespace algui::abi
