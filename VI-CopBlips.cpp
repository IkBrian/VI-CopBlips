// VI-CopBlips: GTA VI mod that marks police on the GTA VI minimap, like GTA V did.
// Drop VI-CopBlips.dll into the "mods" folder beside vodka.exe. Edit settings below, then run build.bat.
// Natives and memory layout (GTA VI 1.0.2.1) come from VISE research (MIT, github.com/letilav0/VISE) and
// ragetools/vi-natives. The standalone runtime comes from VI Trainer.
#include <Windows.h>

#include <cstdint>
#include <vector>

#include "runtime.hpp"

using rt::Guid;
using rt::Vec3;

// ---- settings ----
static const float RangeMeters = 200.0f;  // only cops this close get a dot
static const int MaxBlips = 40;
static const ULONGLONG StepMs = 100;      // how often dots follow their cop
static const ULONGLONG FlashMs = 500;     // red/blue switch interval
static const float BigDotScale = 1.4f;    // size of the shared dot for cops in one vehicle
// ------------------

namespace {
constexpr std::uint64_t PLAYER_PED_ID = 0x2DFE46C8D8A0DAA1;            // (int 0) -> Guid
constexpr std::uint64_t GET_ENTITY_COORDS = 0x6C660BB25792A0F9;        // (Guid, true) -> Vec3
constexpr std::uint64_t GET_PED_RELATIONSHIP_GROUP_HASH = 0x9D26A0FB82422FB7;  // (Guid) -> u32
constexpr std::uint64_t IS_PED_A_COP = 0xCC532654BF7AE433;             // (Guid) -> bool: the ped's police flag
constexpr std::uint64_t IS_PED_DEAD_OR_DYING = 0x7736AFC7CCE82124;     // (Guid, true) -> bool
constexpr std::uint64_t BLIP_ADD_FOR_COORDS = 0x09692FFDAAB262AC;      // (u32 style, Vec3) -> blip (low 32 bits)
constexpr std::uint64_t SET_BLIP_COORDS = 0x1DC2B631B0098B0A;          // (blip, Vec3)
constexpr std::uint64_t REMOVE_BLIP = 0xB8555AB50D3C3625;              // (u64* blip cell)
constexpr std::uint64_t BLIP_ADD_MODIFIER = 0x40E921D099D2C9B5;        // (blip, u32 modifier) -> bool
constexpr std::uint64_t BLIP_REMOVE_MODIFIER = 0xC2873E904FA62842;     // (blip, u32 modifier) -> bool
constexpr std::uint64_t GET_VEHICLE_PED_IS_IN = 0xE5D157829F6B52FE;    // (Guid, false) -> Guid, none when on foot
constexpr std::uint64_t SET_BLIP_SCALE = 0x84D05DA82C78BBE9;           // (blip, float) -> bool
constexpr std::uint64_t BLIP_SET_TEXT_BY_HASH = 0xDDBB343E2839E45E;    // (blip, u32 text label)
constexpr std::uint64_t DOES_TEXT_LABEL_EXIST = 0x8BA6C1B45C849525;    // (u32 text label) -> bool
#ifndef COPBLIPS_VISE
constexpr std::uint64_t kNatives[] = {PLAYER_PED_ID, GET_ENTITY_COORDS, GET_PED_RELATIONSHIP_GROUP_HASH, IS_PED_A_COP, IS_PED_DEAD_OR_DYING,
                                      BLIP_ADD_FOR_COORDS, SET_BLIP_COORDS, REMOVE_BLIP,
                                      BLIP_ADD_MODIFIER, BLIP_REMOVE_MODIFIER, SET_BLIP_SCALE, BLIP_SET_TEXT_BY_HASH,
                                      DOES_TEXT_LABEL_EXIST, GET_VEHICLE_PED_IS_IN};
#endif

constexpr std::uintptr_t PED_POOL = 0x0ABB6918;       // pointer to {storage, u32 stride, u32 capacity, ..., +0x28 slot states, +0x30 mask}
constexpr std::uintptr_t ENTITY_TO_GUID = 0x002A6520;  // void (entity*, Guid* out, int 2)
constexpr std::uint32_t kCopGroup = 0xA49E591C;        // joaat("COP"), confirmed in game
// The game's person-dot blip style and its red/blue colour modifiers.
constexpr std::uint32_t kDotStyle = 0x811F9939;
constexpr std::uint32_t kRed = 0x291894AD, kBlue = 0x2262B668;
// The map shows a blip's name from one of the game's text labels; these are guesses at one that says
// "Police"/"Cop". The first that exists is used, and the log says which.
constexpr const char* kLabelGuesses[] = {"BLIP_COP", "BLIP_COPS", "BLIP_POLICE", "BLIP_LAW", "BLIP_POLICE_OFFICER",
                                         "BLIP_SHERIFF", "MAP_COP", "MAP_POLICE", "COP", "COPS", "POLICE",
                                         "LAW_ENFORCEMENT", "BLIP_STYLE_COP", "HUD_COP", "MAP_BLIP_COP"};
std::uint32_t g_label = 0;  // 0 = none found, the game's default name stays

// slot state word: bits 0-16 occupied mask, 17-26 generation (VISE); the bits above toggle on their own
constexpr std::uint32_t kStableStateBits = 0x07FFFFFF;

std::uint32_t joaat(const char* s) {
    std::uint32_t h = 0;
    for (; *s; ++s) {
        h += static_cast<std::uint8_t>(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

// One entry per ped-pool slot. A slot is only looked at again when its state word changes (a ped
// spawned or was removed), so the per-ped checks don't repeat every step.
struct Slot {
    std::uint32_t state = 0;
    bool cop = false;
    Guid ped;
    std::uint64_t blip = 0;  // REMOVE_BLIP takes a pointer to this cell
    bool big = false;        // the blip is scaled up for a group
};
std::vector<Slot> g_slots;
bool g_red = true;
int g_replaced = 0;  // dots that stopped moving and were made again, for the log

void remove_blip(Slot& s) {
    if (s.blip) rt::call(REMOVE_BLIP, &s.blip);
    s.blip = 0;
}
void remove_all() {
    for (auto& s : g_slots) remove_blip(s);
}
void set_colour(std::uint64_t blip, bool red) {
    rt::call<bool>(BLIP_REMOVE_MODIFIER, std::uint32_t(blip), red ? kBlue : kRed);
    rt::call<bool>(BLIP_ADD_MODIFIER, std::uint32_t(blip), red ? kRed : kBlue);
}

struct GuidArgs {
    std::uintptr_t entity;
    Guid out;
};
void entity_to_guid_call(void* p) {
    auto* a = static_cast<GuidArgs*>(p);
    reinterpret_cast<void (*)(void*, Guid*, int)>(rt::game_base() + ENTITY_TO_GUID)(reinterpret_cast<void*>(a->entity), &a->out, 2);
}

void step(ULONGLONG now) {
    const Guid player = rt::call<Guid>(PLAYER_PED_ID, 0);
    if (!player.ok()) return remove_all();
    const Vec3 me = rt::call<Vec3>(GET_ENTITY_COORDS, player, true);
    static bool label_checked = false;
    if (!label_checked) {
        label_checked = true;
        for (const char* name : kLabelGuesses) {
            if (!rt::call<bool>(DOES_TEXT_LABEL_EXIST, joaat(name))) continue;
            g_label = joaat(name);
            rt::log("Cop dots are named by the game's text label %s.", name);
            break;
        }
        if (!g_label) rt::log("None of the guessed text labels exist; dots keep the game's default name.");
    }

    std::uintptr_t pool = 0, storage = 0, slots = 0;
    std::uint32_t stride = 0, capacity = 0, mask = 0;
    if (!rt::read_memory(rt::game_base() + PED_POOL, &pool, 8) || !pool || !rt::read_memory(pool, &storage, 8) ||
        !rt::read_memory(pool + 8, &stride, 4) || !rt::read_memory(pool + 0xC, &capacity, 4) ||
        !rt::read_memory(pool + 0x28, &slots, 8) || !rt::read_memory(pool + 0x30, &mask, 4))
        return;
    if (!storage || !slots || !mask || stride < 0x40 || stride > 0x4000 || !capacity || capacity > 16384) return;
    static std::vector<std::uint32_t> states;
    states.resize(capacity);
    if (!rt::read_memory(slots, states.data(), states.size() * 4)) return;
    if (g_slots.size() != capacity) {
        remove_all();
        g_slots.assign(capacity, Slot{});
    }

    static ULONGLONG next_flash = 0;
    const bool flash = now >= next_flash;
    if (flash) {
        next_flash = now + FlashMs;
        g_red = !g_red;
    }

    struct Cop {
        std::uint32_t slot;
        Vec3 at;
        Guid vehicle;    // none on foot
        int group = -1;  // index of the cop whose dot this one shares
    };
    static std::vector<Cop> cops;
    cops.clear();
    for (std::uint32_t i = 0; i < capacity; ++i) {
        Slot& s = g_slots[i];
        const std::uint32_t state = states[i] & kStableStateBits;
        if (state != s.state) {  // a different ped (or none) is in this slot now
            remove_blip(s);
            s = Slot{state};
            if ((state & mask) == mask) {
                GuidArgs a{storage + std::uintptr_t(i) * stride, {}};
                if (rt::guarded(entity_to_guid_call, &a) && a.out.ok() && !(a.out == player)) {
                    s.ped = a.out;
                    // medics are in the COP group too; the police flag tells them apart
                    if (rt::call<std::uint32_t>(GET_PED_RELATIONSHIP_GROUP_HASH, s.ped) == kCopGroup) {
                        s.cop = rt::call<bool>(IS_PED_A_COP, s.ped);
                    }
                }
            }
        }
        if (!s.cop) continue;
        const Vec3 at = rt::call<Vec3>(GET_ENTITY_COORDS, s.ped, true);
        const float dx = at.x - me.x, dy = at.y - me.y, dz = at.z - me.z;
        if (dx * dx + dy * dy + dz * dz > RangeMeters * RangeMeters || rt::call<bool>(IS_PED_DEAD_OR_DYING, s.ped, true))
            remove_blip(s);
        else
            cops.push_back({i, at, rt::call<Guid>(GET_VEHICLE_PED_IS_IN, s.ped, false)});
    }

    // Cops in the same vehicle share one bigger dot, carried by the first of them; cops on foot get their own.
    int dots = 0;
    for (std::size_t i = 0; i < cops.size(); ++i) {
        if (cops[i].group >= 0) {  // shares another cop's dot
            remove_blip(g_slots[cops[i].slot]);
            continue;
        }
        int members = 1;
        if (cops[i].vehicle.ok())
            for (std::size_t j = i + 1; j < cops.size(); ++j)
                if (cops[j].group < 0 && cops[j].vehicle == cops[i].vehicle) {
                    cops[j].group = int(i);
                    ++members;
                }
        const Vec3 at = cops[i].at;
        Slot& s = g_slots[cops[i].slot];
        // a dot that can't be moved any more is replaced; remove it first so it can't stay behind
        if (s.blip && !rt::call<bool>(SET_BLIP_COORDS, std::uint32_t(s.blip), at)) {
            remove_blip(s);
            ++g_replaced;
        }
        if (s.blip) {
            if (flash) set_colour(s.blip, g_red);
        } else if (dots < MaxBlips) {
            s.blip = rt::call<std::uint64_t>(BLIP_ADD_FOR_COORDS, kDotStyle, at) & 0xFFFFFFFF;
            s.big = false;
            if (s.blip) {
                set_colour(s.blip, g_red);
                if (g_label) rt::call(BLIP_SET_TEXT_BY_HASH, std::uint32_t(s.blip), g_label);
            }
        }
        if (!s.blip) continue;
        ++dots;
        if (s.big != (members > 1)) {
            s.big = members > 1;
            rt::call<bool>(SET_BLIP_SCALE, std::uint32_t(s.blip), s.big ? BigDotScale : 1.0f);
        }
    }

    static ULONGLONG next_report = 0;
    if (now >= next_report) {
        next_report = now + 60000;
        rt::log("%zu cops nearby, %d dots, %d replaced in the last minute.", cops.size(), dots, g_replaced);
        g_replaced = 0;
    }
}

#ifdef COPBLIPS_VISE
vise_handle_t g_tick_handle{};

void VISE_CALL tick(void*, double) {
    static ULONGLONG next_step = 0;
    const ULONGLONG now = GetTickCount64();
    if (now < next_step) return;
    next_step = now + StepMs;
    step(now);
}
}  // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info) {
    if (!vise_host_compatible(host)) return VISE_ERR_ABI_MISMATCH;
    if (!info) return VISE_ERR_INVALID_ARG;
    if (vise_handle_valid(g_tick_handle)) return VISE_ERR_ALREADY_REGISTERED;
    if (const auto status = rt::attach(host); status != VISE_OK) return status;

    static constexpr char name[] = "VI-CopBlips";
    static constexpr char version[] = "1.0.3-vise.1";
    static constexpr char author[] = "IkBrian";
    *info = {sizeof(*info), VISE_ABI_MAJOR, VISE_ABI_MINOR,
             {name, sizeof(name) - 1}, {version, sizeof(version) - 1}, {author, sizeof(author) - 1}};
    const auto status = host->register_tick(host->ctx, tick, nullptr, &g_tick_handle);
    if (status != VISE_OK) {
        rt::detach();
        return status;
    }
    rt::log("Ready on the VISE script tick (200 m, 40 dots maximum).");
    return VISE_OK;
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    if (vise_handle_valid(g_tick_handle)) {
        host->unregister_tick(host->ctx, g_tick_handle);
        g_tick_handle = {};
    }
    remove_all();
    g_slots.clear();
    rt::detach();
}
#else
// Blips belong to the game script that made them, so all work runs on one script (the "owner"). If the
// owner stops running, the game cleans up its blips and another script takes over.
// Dots left behind by a script that paused instead of ending. A blip can only be removed from the script
// that made it, so they're removed the next time that script runs.
struct Orphan {
    void* owner;
    std::uint64_t blip;
};
std::vector<Orphan> g_orphans;

void remove_orphans(void* thread) {
    bool mine = false;
    for (const auto& o : g_orphans) mine |= o.owner == thread;
    if (!mine || !rt::script_ready()) return;
    for (auto it = g_orphans.begin(); it != g_orphans.end();) {
        if (it->owner != thread) { ++it; continue; }
        rt::call(REMOVE_BLIP, &it->blip);
        it = g_orphans.erase(it);
    }
}

void tick(void* thread) {
    static void* owner = nullptr;
    static ULONGLONG owner_seen = 0, next_step = 0;
    const ULONGLONG now = GetTickCount64();
    if (!g_orphans.empty()) remove_orphans(thread);
    if (thread == owner) {
        owner_seen = now;
    } else {
        if (owner && now - owner_seen < 2000) return;
        if (!rt::script_ready()) return;
        if (owner) rt::log("The script that held the dots stopped; switching to another one.");
        for (auto& s : g_slots) {
            // if that script ended, the game already removed these; if it only paused, they're cleaned up later
            if (s.blip && g_orphans.size() < 256) g_orphans.push_back({owner, s.blip});
            s.blip = 0;
        }
        owner = thread;
        owner_seen = now;
    }
    if (now < next_step || !rt::script_ready()) return;
    next_step = now + StepMs;
    step(now);
}

DWORD WINAPI start_thread(void*) {
    std::string error;
    for (int attempt = 0; attempt < 300; ++attempt) {  // the runner maps the game a while after loading mods
        if (rt::start(error)) {
            for (const auto hash : kNatives)
                if (!rt::has_native(hash)) rt::log("Missing native 0x%016llX.", static_cast<unsigned long long>(hash));
            rt::log("Ready.");
            rt::set_tick(tick);
            return 0;
        }
        Sleep(2000);
    }
    rt::log("Gave up: %s", error.c_str());
    return 0;
}
}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        if (const HANDLE t = CreateThread(nullptr, 0, start_thread, nullptr, 0, nullptr)) CloseHandle(t);
    }
    return TRUE;
}
#endif
