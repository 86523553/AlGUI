#pragma once

#include <cstdint>
#include <cstring>
#include <new>
#include <string_view>
#include <utility>

namespace alg {

enum class ErrorCode : uint8_t {
    invalid_argument, invalid_handle, wrong_thread, out_of_memory, unavailable, decode, callback, internal
};

struct Error {
    ErrorCode code;
    const char* operation;  // static name, never borrowed user data
};

constexpr std::string_view error_name(ErrorCode code) noexcept {
    switch (code) {
        case ErrorCode::invalid_argument: return "invalid_argument";
        case ErrorCode::invalid_handle:   return "invalid_handle";
        case ErrorCode::wrong_thread:     return "wrong_thread";
        case ErrorCode::out_of_memory:    return "out_of_memory";
        case ErrorCode::unavailable:      return "unavailable";
        case ErrorCode::decode:           return "decode";
        case ErrorCode::callback:         return "callback";
        case ErrorCode::internal:         return "internal";
    }
    return "internal";
}

// The failure path itself must work even when the allocator has failed.
inline thread_local char last_diagnostic[1024]{};

inline void report_message(std::string_view message, std::string_view prefix = {}) noexcept {
    size_t offset = 0;
    auto append = [&](std::string_view s) {
        const size_t room = sizeof(last_diagnostic) - 1 - offset;
        size_t n = s.size() < room ? s.size() : room;
        if (n < s.size()) {
            while (n && (static_cast<unsigned char>(s[n]) & 0xc0) == 0x80) --n;
        }
        if (n) std::memmove(last_diagnostic + offset, s.data(), n);
        offset += n;
    };
    if (!prefix.empty()) {
        append(prefix);
        append(": ");
    }
    append(message);
    last_diagnostic[offset] = 0;
}

inline void report_error(ErrorCode code, std::string_view operation) noexcept {
    report_message(operation, error_name(code));
}

// For foreign calls only. Ordinary failures are returned as values.
template<class Fn>
auto invoke_callback(const char* name, Fn&& fn) noexcept -> decltype(fn()) {
    using R = decltype(fn());
    try {
        return fn();
    } catch (const std::bad_alloc&) {
        report_error(ErrorCode::out_of_memory, name);
    } catch (...) {
        report_error(ErrorCode::callback, name);
    }
    return R();
}

} // namespace alg
