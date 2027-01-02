#include <Windows.h>
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include "runtime.hpp"

namespace rt {
namespace {
constexpr std::uint32_t SupportedTimestamp = 0x6AF783D4;
constexpr std::uint64_t SupportedImageSize = 0x0B06D000;  // at least: runners that start the game natively add sections at its end
const vise_host_api_v1* g_host = nullptr;
std::uintptr_t g_base = 0;

int access_fault(DWORD code) {
    return code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_IN_PAGE_ERROR ||
                   code == STATUS_GUARD_PAGE_VIOLATION
               ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH;
}
}  // namespace

vise_status_t attach(const vise_host_api_v1* host) {
    vise_target_image_info_v1 image{};
    image.size = sizeof(image);
    const auto status = host->target_image(host->ctx, &image);
    if (status != VISE_OK) return status;
    if (image.coff_timestamp != SupportedTimestamp || image.image_size < SupportedImageSize || !image.base_address) {
        constexpr char message[] = "VI-CopBlips: only game build 1.0.2.1 is supported.";
        host->log(host->ctx, VISE_LOG_WARN, {message, sizeof(message) - 1});
        return VISE_ERR_NOT_SUPPORTED;
    }
    g_base = static_cast<std::uintptr_t>(image.base_address);
    g_host = host;
    return VISE_OK;
}

void detach() {
    g_host = nullptr;
    g_base = 0;
}

std::uintptr_t game_base() { return g_base; }

bool invoke_raw(std::uint64_t hash, Call& call) {
    if (!g_host || call.argc < 0 || static_cast<std::uint32_t>(call.argc) > VISE_NATIVE_MAX_ARGS) return false;
    vise_native_ctx_v1 ctx{};
    ctx.size = sizeof(ctx);
    ctx.arg_count = static_cast<std::uint32_t>(call.argc);
    std::memcpy(ctx.args, call.argv, ctx.arg_count * sizeof(ctx.args[0]));
    if (g_host->invoke_native(g_host->ctx, hash, &ctx) != VISE_OK) return false;
    std::memcpy(call.retv, ctx.returns, sizeof(call.retv));
    return true;
}

bool guarded(void (*fn)(void*), void* arg) {
    __try {
        fn(arg);
        return true;
    } __except (access_fault(GetExceptionCode())) {
        return false;
    }
}

bool read_memory(std::uintptr_t address, void* out, std::size_t size) {
    if (address < 0x10000) return false;
    __try {
        std::memcpy(out, reinterpret_cast<const void*>(address), size);
        return true;
    } __except (access_fault(GetExceptionCode())) {
        return false;
    }
}

void log(const char* fmt, ...) {
    if (!g_host) return;
    char text[512] = "VI-CopBlips: ";
    constexpr std::size_t prefix = sizeof("VI-CopBlips: ") - 1;
    va_list args;
    va_start(args, fmt);
    const int n = std::vsnprintf(text + prefix, sizeof(text) - prefix, fmt, args);
    va_end(args);
    if (n >= 0) g_host->log(g_host->ctx, VISE_LOG_INFO, {text, std::min(prefix + static_cast<std::size_t>(n), sizeof(text) - 1)});
}
}  // namespace rt
