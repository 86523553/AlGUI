#pragma once

#include "core/error.h"

#include <expected>

#if !defined(__cpp_lib_expected) || __cpp_lib_expected < 202202L
#error "AlGUI implementation requires a C++23 standard library with std::expected"
#endif

namespace alg {
template<class T>
using Result = std::expected<T, Error>;

inline auto fail(ErrorCode code, const char* operation) noexcept {
    return std::unexpected(Error{code, operation});
}

template<class T>
T to_abi(Result<T> result, T fallback = {}) noexcept {
    if (result) return std::move(*result);
    report_error(result.error().code, result.error().operation);
    return fallback;
}

inline bool to_abi(Result<void> result) noexcept {
    if (result) return true;
    report_error(result.error().code, result.error().operation);
    return false;
}
} // namespace alg
