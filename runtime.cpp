#include "runtime.hpp"

#include <Windows.h>
#include <TlHelp32.h>

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace rt {
namespace {

using Handler = void (*)(Call*);
std::unordered_map<std::uint64_t, Handler> g_handlers;

std::mutex g_log_mutex, g_status_mutex;
std::string g_status = "Starting...";

// The hook: the game's script interpreter (scrThread_interp, VISE profile 1.0.2.1), entered once per
// script thread per frame with that thread current, which blip natives need. Its first 19 bytes are
// whole instructions with no RIP-relative operands (8 pushes, sub rsp,4D8h), so they copy to a trampoline.
constexpr std::size_t kPatchSize = 19;
constexpr std::uintptr_t kInterpRva = 0x03DE2550;
constexpr std::uint8_t kInterpPrologue[kPatchSize] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57,
                                                      0x55, 0x53, 0x48, 0x81, 0xEC, 0xD8, 0x04, 0x00, 0x00};
constexpr std::uintptr_t kGameTlsIndexRva = 0x06E08B2C;  // the game's _tls_index (VISE research)

std::uintptr_t g_update{};
std::uint8_t g_saved[kPatchSize]{};
std::uint8_t* g_trampoline{};
void (*g_original)(void*) = nullptr;
std::atomic<bool> g_live{};
std::atomic<int> g_inflight{};
std::atomic<void (*)(void*)> g_tick{};
Image g_image{};
bool g_added_unwind{};

int fault_filter(DWORD code) {
    switch (code) {
        case EXCEPTION_ACCESS_VIOLATION:
        case EXCEPTION_IN_PAGE_ERROR:
        case EXCEPTION_ILLEGAL_INSTRUCTION:
        case EXCEPTION_PRIV_INSTRUCTION:
        case EXCEPTION_INT_DIVIDE_BY_ZERO:
            return EXCEPTION_EXECUTE_HANDLER;
        default:
            return EXCEPTION_CONTINUE_SEARCH;
    }
}
// SEH only (no C++ objects in here): a native fed a handle that is being created or destroyed
// can fault inside the game; that becomes a failed call instead of a crash.
bool guarded_native(Handler h, Call* c) {
    __try {
        h(c);
        return true;
    } __except (fault_filter(GetExceptionCode())) {
        return false;
    }
}
bool guarded_tick(void (*fn)(void*), void* thread) {
    __try {
        fn(thread);
        return true;
    } __except (fault_filter(GetExceptionCode())) {
        return false;
    }
}

bool readable(std::uintptr_t address, std::size_t size) {
    MEMORY_BASIC_INFORMATION m{};
    if (!VirtualQuery(reinterpret_cast<void*>(address), &m, sizeof(m)) || m.State != MEM_COMMIT) return false;
    if (m.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return false;
    return address + size <= reinterpret_cast<std::uintptr_t>(m.BaseAddress) + m.RegionSize;
}

// A native's stub starts by checking the argument count (cmp dword ptr [rcx+10h], 0) and jumps on a
// negative count to an error path that loads the native's 64-bit hash (mov r64, imm64). Reading that
// immediate tells us which native the function is.
bool stub_hash(const std::uint8_t* fn, std::uint32_t size, const Image& img, std::uint64_t& hash) {
    const std::uint32_t limit = size < 64 ? size : 64;
    for (std::uint32_t i = 0; i + 12 < limit; ++i) {
        if (!(fn[i] == 0x83 && fn[i + 1] == 0x79 && fn[i + 2] == 0x10 && fn[i + 3] == 0x00)) continue;
        const std::uint8_t* target = nullptr;
        for (std::uint32_t j = i + 4; j < i + 16 && j + 6 <= limit; ++j) {
            if (fn[j] == 0x78) {  // js rel8
                target = fn + j + 2 + static_cast<std::int8_t>(fn[j + 1]);
                break;
            }
            if (fn[j] == 0x0F && fn[j + 1] == 0x88) {  // js rel32
                std::int32_t rel;
                std::memcpy(&rel, fn + j + 2, 4);
                target = fn + j + 6 + rel;
                break;
            }
        }
        const auto t = reinterpret_cast<std::uintptr_t>(target);
        if (!target || t < img.text || t + 32 > img.text_end) return false;
        for (int k = 0; k < 16; ++k) {
            if (target[k] == 0x48 && target[k + 1] >= 0xB8 && target[k + 1] <= 0xBF) {
                std::memcpy(&hash, target + k + 2, 8);
                return hash != 0;
            }
        }
        return false;
    }
    return false;
}

}  // namespace

std::uint32_t index_of_game_slot() {
    std::uint32_t index = 0xFFFFFFFF;
    read_memory(g_image.base + kGameTlsIndexRva, &index, 4);
    return index;
}

// The script record in one TLS slot, or <= 0 when it has none.
long long record_in_slot(const std::uintptr_t* tls, std::uint32_t index) {
    std::uintptr_t block = 0, machine = 0, vtable = 0, record = 0, handler = 0;
    std::uint32_t state = 7;
    if (!read_memory(reinterpret_cast<std::uintptr_t>(tls + index), &block, 8) || block < 0x10000) return -1;
    if (!read_memory(block + 0x1478, &machine, 8) || machine < 0x10000 || !read_memory(machine, &vtable, 8)) return -2;
    if (vtable < g_image.base || vtable >= g_image.base + kBuildImageSize) return -3;
    if (!read_memory(machine + 8, &record, 8) || record < 0x10000) return -4;
    if (!read_memory(record + 0x344, &state, 4) || state == 7) return -5;
    if (!read_memory(record + 0x378, &handler, 8) || !handler) return -6;
    return static_cast<long long>(record);
}

// True when a game script with a script handler is current (the blip natives dereference that handler
// unchecked). Layout from VISE's script-handler probe. Runners that map the game themselves may not put
// its TLS block in the game's own slot, so like VISE this falls back to scanning every slot once.
bool script_ready() {
    static std::atomic<int> found_slot{-1};
    const auto* tls = reinterpret_cast<const std::uintptr_t*>(__readgsqword(0x58));
    if (!tls) return false;
    int slot = found_slot.load();
    if (slot < 0) {
        std::uint32_t index = 0;
        if (read_memory(g_image.base + kGameTlsIndexRva, &index, 4) && index < 128 && record_in_slot(tls, index) > 0) {
            slot = static_cast<int>(index);
        } else {
            for (int i = 0; i < 128 && slot < 0; ++i)
                if (record_in_slot(tls, static_cast<std::uint32_t>(i)) > 0) slot = i;
        }
        if (slot < 0) return false;
        found_slot = slot;
        log("Game script data found in TLS slot %d (game's own index: %u).", slot, index_of_game_slot());
    }
    return record_in_slot(tls, static_cast<std::uint32_t>(slot)) > 0;
}

namespace {

void hooked_interp(void* thread) {
    g_inflight.fetch_add(1);
    // The game runs scripts on several threads, and natives can re-enter the interpreter: one tick at a time.
    static std::atomic<bool> busy{};
    if (g_live.load() && !busy.exchange(true)) {
        if (auto tick = g_tick.load(); tick && !guarded_tick(tick, thread)) log("The tick faulted once.");
        busy = false;
    }
    g_original(thread);
    g_inflight.fetch_sub(1);
}

// Writes the patch while every other thread is paused and none of them is inside the bytes being changed.
bool patch_code(std::uintptr_t at, const std::uint8_t* bytes, std::size_t size) {
    for (int attempt = 0; attempt < 100; ++attempt) {
        std::vector<HANDLE> paused;
        bool busy = false;
        const HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snap == INVALID_HANDLE_VALUE) return false;
        THREADENTRY32 te{sizeof(te)};
        for (BOOL more = Thread32First(snap, &te); more; more = Thread32Next(snap, &te)) {
            if (te.th32OwnerProcessID != GetCurrentProcessId() || te.th32ThreadID == GetCurrentThreadId()) continue;
            const HANDLE t = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, te.th32ThreadID);
            if (!t) continue;
            if (SuspendThread(t) == static_cast<DWORD>(-1)) { CloseHandle(t); continue; }
            paused.push_back(t);
            CONTEXT ctx{};
            ctx.ContextFlags = CONTEXT_CONTROL;
            if (GetThreadContext(t, &ctx) && ctx.Rip >= at && ctx.Rip < at + size) busy = true;
        }
        CloseHandle(snap);
        bool done = false;
        if (!busy) {
            DWORD old;
            if (VirtualProtect(reinterpret_cast<void*>(at), size, PAGE_EXECUTE_READWRITE, &old)) {
                std::memcpy(reinterpret_cast<void*>(at), bytes, size);
                VirtualProtect(reinterpret_cast<void*>(at), size, old, &old);
                FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(at), size);
                done = true;
            }
        }
        for (HANDLE t : paused) {
            ResumeThread(t);
            CloseHandle(t);
        }
        if (done) return true;
        if (!busy) return false;
        Sleep(1);
    }
    return false;
}

void absolute_jump(std::uint8_t* at, std::uintptr_t to) {  // jmp qword ptr [rip+0]; dq to
    at[0] = 0xFF;
    at[1] = 0x25;
    std::memset(at + 2, 0, 4);
    std::memcpy(at + 6, &to, 8);
}

}  // namespace

// ---------- logging / status ----------

void log(const char* fmt, ...) {
    char line[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    std::lock_guard lock(g_log_mutex);
    static std::FILE* file = [] {
        HMODULE self{};
        wchar_t path[MAX_PATH];
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&log), &self);
        const DWORD n = GetModuleFileNameW(self, path, MAX_PATH);
        if (!n || n >= MAX_PATH) return static_cast<std::FILE*>(nullptr);
        return _wfsopen(std::filesystem::path(path).replace_extension(L".log").c_str(), L"w", _SH_DENYNO);  // fresh each start
    }();
    SYSTEMTIME t;
    GetLocalTime(&t);
    if (file) {
        std::fprintf(file, "[%02d:%02d:%02d] %s\n", t.wHour, t.wMinute, t.wSecond, line);
        std::fflush(file);
    }
}
std::string status() {
    std::lock_guard lock(g_status_mutex);
    return g_status;
}
void set_status(const std::string& text) {
    {
        std::lock_guard lock(g_status_mutex);
        g_status = text;
    }
    log("%s", text.c_str());
}

// ---------- the game image ----------

bool image_matches(std::uintptr_t base) {
    if (!readable(base, 0x400)) return false;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 0x300) return false;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    return nt->Signature == IMAGE_NT_SIGNATURE && nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
           nt->FileHeader.TimeDateStamp == kBuildTimestamp && nt->OptionalHeader.SizeOfImage == kBuildImageSize;
}

bool read_sections(std::uintptr_t base, Image& out) {
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    const auto* sec = IMAGE_FIRST_SECTION(nt);
    out = {};
    out.base = base;
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        if (std::memcmp(sec[i].Name, ".text", 6) == 0) {
            out.text = base + sec[i].VirtualAddress;
            out.text_end = out.text + (sec[i].Misc.VirtualSize ? sec[i].Misc.VirtualSize : sec[i].SizeOfRawData);
        }
    }
    const auto& ex = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    out.pdata = ex.VirtualAddress ? base + ex.VirtualAddress : 0;
    out.pdata_count = ex.Size / sizeof(RUNTIME_FUNCTION);
    return out.text && out.pdata && out.pdata_count;
}

// The runner maps the Xbox executable itself, so it may not be in the module list: walk the address
// space for an allocation that starts with this build's PE header.
bool find_live_image(Image& out) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    auto at = reinterpret_cast<std::uintptr_t>(si.lpMinimumApplicationAddress);
    const auto max = reinterpret_cast<std::uintptr_t>(si.lpMaximumApplicationAddress);
    std::uintptr_t found = 0;
    MEMORY_BASIC_INFORMATION m{};
    while (at < max && VirtualQuery(reinterpret_cast<void*>(at), &m, sizeof(m))) {
        const auto base = reinterpret_cast<std::uintptr_t>(m.BaseAddress);
        if (m.State == MEM_COMMIT && m.BaseAddress == m.AllocationBase && image_matches(base)) {
            if (found) {
                log("Two copies of the game image are mapped; not guessing which one is live.");
                return false;
            }
            found = base;
        }
        if (base + m.RegionSize <= at) break;
        at = base + m.RegionSize;
    }
    return found && read_sections(found, out);
}

std::size_t collect_handlers(const Image& img) {
    g_handlers.clear();
    const auto* fns = reinterpret_cast<const RUNTIME_FUNCTION*>(img.pdata);
    for (std::uint32_t i = 0; i < img.pdata_count; ++i) {
        if (fns[i].EndAddress <= fns[i].BeginAddress) continue;
        const auto start = img.base + fns[i].BeginAddress;
        const auto size = fns[i].EndAddress - fns[i].BeginAddress;
        if (start < img.text || start + size > img.text_end) continue;
        std::uint64_t hash;
        if (stub_hash(reinterpret_cast<const std::uint8_t*>(start), size, img, hash))
            g_handlers.emplace(hash, reinterpret_cast<Handler>(start));
    }
    return g_handlers.size();
}

bool has_native(std::uint64_t hash) { return g_handlers.count(hash) != 0; }

std::uintptr_t find_update_function(const Image& img, std::string& error) {
    const auto at = img.base + kInterpRva;
    if (!readable(at, kPatchSize) || std::memcmp(reinterpret_cast<const void*>(at), kInterpPrologue, kPatchSize) != 0) {
        error = "The script interpreter isn't as expected (another mod such as VISE may already hook it).";
        return 0;
    }
    return at;
}

bool invoke_raw(std::uint64_t hash, Call& c) {
    const auto it = g_handlers.find(hash);
    if (it == g_handlers.end()) return false;
    return guarded_native(it->second, &c);
}

// ---------- start / stop ----------

std::uintptr_t game_base() { return g_update ? g_image.base : 0; }

bool guarded(void (*fn)(void*), void* arg) {
    __try {
        fn(arg);
        return true;
    } __except (fault_filter(GetExceptionCode())) {
        return false;
    }
}

// Reads under SEH instead of asking VirtualQuery first: in the game's huge address space each
// VirtualQuery can take milliseconds (it measures the whole region), which stalled every step.
bool read_memory(std::uintptr_t address, void* out, std::size_t size) {
    if (address < 0x10000) return false;
    __try {
        std::memcpy(out, reinterpret_cast<const void*>(address), size);
        return true;
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION || GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ||
                        GetExceptionCode() == STATUS_GUARD_PAGE_VIOLATION
                    ? EXCEPTION_EXECUTE_HANDLER
                    : EXCEPTION_CONTINUE_SEARCH) {
        return false;
    }
}

void set_tick(void (*fn)(void*)) { g_tick.store(fn); }

bool start(std::string& error) {
    if (!find_live_image(g_image)) {
        error = "GTA VI (Scarlett 1.0.2.1) isn't loaded in this process yet.";
        return false;
    }
    log("Game image at 0x%llx.", static_cast<unsigned long long>(g_image.base));
    const auto count = collect_handlers(g_image);
    log("Found %zu native handlers.", count);
    if (count < 1000) {
        error = "Only " + std::to_string(count) + " game functions were found; this doesn't look like build 1.0.2.1.";
        return false;
    }
    g_update = find_update_function(g_image, error);
    if (!g_update) return false;

    // without unwind data for the game's code, a fault inside a native couldn't reach our handler
    DWORD64 image_base = 0;
    if (!RtlLookupFunctionEntry(static_cast<DWORD64>(g_update), &image_base, nullptr)) {
        g_added_unwind = RtlAddFunctionTable(reinterpret_cast<PRUNTIME_FUNCTION>(g_image.pdata), g_image.pdata_count,
                                             static_cast<DWORD64>(g_image.base)) != FALSE;
        log("Registered the game's unwind data: %s.", g_added_unwind ? "yes" : "failed");
    }

    g_trampoline = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!g_trampoline) {
        error = "Couldn't allocate the hook trampoline.";
        return false;
    }
    std::memcpy(g_saved, reinterpret_cast<void*>(g_update), kPatchSize);
    std::memcpy(g_trampoline, g_saved, kPatchSize);
    absolute_jump(g_trampoline + kPatchSize, g_update + kPatchSize);
    g_original = reinterpret_cast<void (*)(void*)>(g_trampoline);

    std::uint8_t patch[kPatchSize];
    std::memset(patch, 0x90, sizeof(patch));
    absolute_jump(patch, reinterpret_cast<std::uintptr_t>(&hooked_interp));
    g_live = true;
    if (!patch_code(g_update, patch, kPatchSize)) {
        g_live = false;
        error = "Couldn't install the script-interpreter hook.";
        return false;
    }
    log("Script-interpreter hook installed at 0x%llx.", static_cast<unsigned long long>(g_update));
    return true;
}

void stop() {
    g_live = false;
    g_tick = nullptr;
    if (g_update && !patch_code(g_update, g_saved, kPatchSize)) log("Couldn't remove the hook!");
    // let a frame that is already inside our hook finish before this DLL goes away
    for (int i = 0; i < 200 && g_inflight.load() != 0; ++i) Sleep(5);
    Sleep(100);
    if (g_added_unwind) RtlDeleteFunctionTable(reinterpret_cast<PRUNTIME_FUNCTION>(g_image.pdata));
    // the trampoline stays allocated: 64 bytes, and nothing can still be jumping into freed memory
    g_update = 0;
    log("Hook removed.");
}

}  // namespace rt
