#include "core/error.h"

// Calls inside the library keep their original C++ unwinding semantics. Catch
// only at the outer C boundary, after local RAII cleanup has run.
namespace {
template<typename T>
T failure() noexcept { return T{}; }
template<> void failure<void>() noexcept {}
}

#define ALGUI_ENTRY(result, name, params, args, fallback)                              \
    extern "C" result ALG_CALL alg_private_##name params;                               \
    extern "C" ALG_API result ALG_CALL name params {                                    \
        try { return alg_private_##name args; }                                        \
        catch (const std::bad_alloc&) { alg::report_error(alg::ErrorCode::out_of_memory, #name); } \
        catch (...) { alg::report_error(alg::ErrorCode::internal, #name); }              \
        return fallback;                                                                \
    }

#include "algui_entries.inc"

#include <algui/algui_host_api.h>

extern "C" ALG_API const alg_host_api* ALG_CALL alg_host_api_get(void) {
    static const alg_host_api kHostApi = {
        static_cast<uint32_t>(sizeof(alg_host_api)),
        ALG_HOST_API_VERSION,
#include "algui_host_api_init.inc"
    };
    return &kHostApi;
}
