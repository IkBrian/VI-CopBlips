// VI-CopBlips: GTA VI mod that marks police on the GTA VI minimap, like GTA V did, and shows which of them see you.
// Drop VI-CopBlips.dll into the "mods" folder beside vodka.exe. Edit settings below, then run build.bat.
// Natives and memory layout (GTA VI 1.0.2.1) come from VISE research (MIT, github.com/letilav0/VISE) and
// ragetools/vi-natives. The standalone runtime comes from VI Trainer.
#include <Windows.h>

#include <cmath>
#include <cstdint>
#include <vector>

#include "runtime.hpp"
#include "settings.hpp"

using rt::Guid;
using rt::Vec3;

// ---- settings ----
// When dots show, their colours and range are in VI-CopBlips.ini (see settings.hpp).
static const int MaxBlips = 40;
static const ULONGLONG StepMs = 100;      // how often cops are looked for; the dots move every frame
static const ULONGLONG FlashMs = 500;     // red/blue switch interval of cops who are after you but don't see you
static const float BigDotScale = 1.4f;    // size of the shared dot for cops in one vehicle
static const float SightMeters = 60.0f;   // a cop further away than this doesn't count as seeing you
static const float SightDegrees = 75.0f;  // how far to either side of straight ahead a cop sees
static const float NoticeMeters = 3.0f;   // this close, a cop sees you whichever way they face
static const ULONGLONG SightMs = 400;     // how often each cop's sight is checked
static const ULONGLONG SeenHoldMs = 800;  // a dot stays red this long after the last check that saw you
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
constexpr std::uint64_t GET_BLIP_COORDS = 0x684259FCDFE3CE68;          // (blip) -> Vec3, zero when there is no such blip
constexpr std::uint64_t GET_ENTITY_FORWARD_VECTOR = 0xA44F6468DBED263F;  // (Guid) -> Vec3
// (Vec3 from, Vec3 to, int what blocks it, Guid entity to skip, int options) -> int test, 0 for none
constexpr std::uint64_t START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE = 0x5CE1AA79C886F927;
// (int test, int* hit, Vec3* at, Vec3* normal, Guid* entity, false) -> int, 2 when done
constexpr std::uint64_t GET_SHAPE_TEST_RESULT = 0xAEF704E212175383;
constexpr std::uint64_t IS_ENTITY_ATTACHED = 0x40A63F48119529C5;       // (Guid) -> bool
constexpr std::uint64_t GET_PED_MODE = 0xC70D608404473FE8;             // (Guid) -> int: 0 standing, 1 crouching, 2 prone
constexpr std::uint64_t GET_PLAYER_WANTED_LEVEL = 0xF6740262543ACD06;  // (Guid ped) -> int, 0 to 6
constexpr std::uint64_t GET_WANTED_INCIDENT_FOR_PED = 0xC6083B9EAAA46238;  // (Guid, int 0, false) -> int, -1 for none
constexpr std::uint64_t GET_EVASION_STATE_FOR_PED = 0x336FF3B161B9577A;  // (Guid, int 0, false) -> int, 0 when no cop sees the ped
#ifndef COPBLIPS_VISE
constexpr std::uint64_t kNatives[] = {PLAYER_PED_ID, GET_ENTITY_COORDS, GET_PED_RELATIONSHIP_GROUP_HASH, IS_PED_A_COP, IS_PED_DEAD_OR_DYING,
                                      BLIP_ADD_FOR_COORDS, SET_BLIP_COORDS, REMOVE_BLIP,
                                      BLIP_ADD_MODIFIER, BLIP_REMOVE_MODIFIER, SET_BLIP_SCALE, BLIP_SET_TEXT_BY_HASH,
                                      DOES_TEXT_LABEL_EXIST, GET_VEHICLE_PED_IS_IN,
                                      GET_BLIP_COORDS,
                                      GET_ENTITY_FORWARD_VECTOR, GET_PED_MODE,
                                      START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, GET_SHAPE_TEST_RESULT, IS_ENTITY_ATTACHED,
                                      GET_PLAYER_WANTED_LEVEL, GET_WANTED_INCIDENT_FOR_PED, GET_EVASION_STATE_FOR_PED};
#endif

constexpr std::uintptr_t PED_POOL = 0x0ABB6918;       // pointer to {storage, u32 stride, u32 capacity, ..., +0x28 slot states, +0x30 mask}
constexpr std::uintptr_t ENTITY_TO_GUID = 0x002A6520;  // void (entity*, Guid* out, int 2)
// What the HUD shows goes by a list of contexts, each with a count of those who hold it up: {.., +0x08 rows of {u32 hash,
// i32 count}, +0x10 u16 number of rows}. The game's own scripts hold one up and let go of it with these two functions.
constexpr std::uintptr_t HUD_CONTEXTS = 0x0A02D008;         // pointer to the list
constexpr std::uintptr_t HOLD_HUD_CONTEXT = 0x00450A00;     // bool (int* handle, u32 context, bool)
constexpr std::uintptr_t RELEASE_HUD_CONTEXT = 0x015448E0;  // void (int* handle)
// The game holds this one up for the first minute or so of a police search. Only the minimap asks for it.
constexpr std::uint32_t kMinimapContext = 0x6936C82F;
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
    int misses = 0;          // steps in a row that couldn't move the blip
    bool red = false;        // the blip's colour now
    ULONGLONG next_sight = 0;  // when to check again whether this cop sees the player
    ULONGLONG seen_until = 0;  // the cop counts as seeing the player until then
};
std::vector<Slot> g_slots;
std::uintptr_t g_slot_states = 0;  // the pool's state words, as the last step found them
bool g_red = true;
int g_replaced = 0;  // dots that stopped moving and were made again, for the log
int g_rays = 0, g_car_rays = 0;  // sight checks made, and those of cops in vehicles, for the log
bool g_sight_off = false;        // a sight check failed inside the game; no more are made until the next start
// A person's position is about a metre above the ground, also while they crouch or lie. From there to their eyes:
constexpr float kEyes = 0.6f, kEyesCrouching = 0.0f, kEyesProne = -0.65f;

// REMOVE_BLIP only removes a blip made by the game script that is running, and VISE ticks under more than one script.
// It zeroes the cell when it worked. Blips it left on the map wait here and are tried again on later steps.
std::vector<std::uint64_t> g_leaving;

bool blip_alive(std::uint64_t blip) {
    const Vec3 at = rt::call<Vec3>(GET_BLIP_COORDS, std::uint32_t(blip));
    return at.x != 0 || at.y != 0 || at.z != 0;
}
bool try_remove(std::uint64_t blip) {
    rt::call(REMOVE_BLIP, &blip);
    return !std::uint32_t(blip);
}
void remove_blip(Slot& s) {
    if (s.blip && !try_remove(s.blip) && blip_alive(s.blip)) g_leaving.push_back(s.blip);
    s.blip = 0;
    s.misses = 0;
}
void retry_removals() {
    std::erase_if(g_leaving, [](std::uint64_t blip) { return try_remove(blip) || !blip_alive(blip); });
}
void remove_all() {
    for (auto& s : g_slots) remove_blip(s);
}
bool set_colour(std::uint64_t blip, bool red) {
    rt::call<bool>(BLIP_REMOVE_MODIFIER, std::uint32_t(blip), red ? kBlue : kRed);
    return rt::call<bool>(BLIP_ADD_MODIFIER, std::uint32_t(blip), red ? kRed : kBlue);
}

Settings g_settings;

// Reads the .ini again when it changed. Called once a second.
void load_settings() {
    static FILETIME seen{};
    static const std::wstring path = [] {
        HMODULE self = nullptr;
        wchar_t file[1024]{};
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&load_settings), &self);
        GetModuleFileNameW(self, file, 1023);
        std::wstring p = file;
        return p.substr(0, p.find_last_of(L"\\/") + 1) + L"VI-CopBlips.ini";
    }();
    WIN32_FILE_ATTRIBUTE_DATA info{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &info)) return;
    if (CompareFileTime(&info.ftLastWriteTime, &seen) == 0) return;
    const HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                 nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;  // being written; next second
    char text[8192];
    DWORD n = 0;
    const bool ok = ReadFile(f, text, sizeof(text), &n, nullptr) != 0;
    CloseHandle(f);
    if (!ok || !n) return;
    seen = info.ftLastWriteTime;
    g_settings = parse_settings(std::string(text, n));
    rt::log("Settings: show %d (0 never, 1 when wanted, 2 always), flash %d, sight %d, range %.0f m, minimap %d.", g_settings.show,
            int(g_settings.flash), int(g_settings.sight), g_settings.range, int(g_settings.minimap));
}

// Whether nothing solid is between two points. Neither of the two vehicles ("none" on foot) blocks the view.
// This is a plain ray between points on purpose. HAS_ENTITY_CLEAR_LOS_TO_ENTITY takes the cop's eyes from their
// body data, which isn't always there (it happened when a police car came by), and then crashes while it holds a
// lock other natives need too. VISE catches the crash, but nothing releases the lock, which is most likely what
// froze the game.
bool clear_line(Vec3 from, const Vec3& to, Guid cop_vehicle, Guid my_vehicle) {
    constexpr int kSolid = 1 | 2 | 16;  // the map, vehicles and objects; people don't block the view
    constexpr int kSeeThrough = 2;      // nor do glass and wire fences
    for (int i = 0; i < 4; ++i) {
        struct {
            alignas(16) int hit[4];
            Vec3 at, normal;
            alignas(16) Guid entity;
        } r{};
        int test = 0, state = 0, held = 0;
        if (!rt::try_call(START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE, test, from, to, kSolid, cop_vehicle, kSeeThrough) ||
            (test && !rt::try_call(GET_SHAPE_TEST_RESULT, state, test, &r.hit[0], &r.at, &r.normal, &r.entity, false)) ||
            (r.entity.ok() && !rt::try_call(IS_ENTITY_ATTACHED, held, r.entity))) {
            g_sight_off = true;
            rt::log("A sight check failed inside the game, so none are made until the next start. Dots no longer turn red.");
            return false;
        }
        if (state != 2) return false;
        if (!r.hit[0] || (my_vehicle.ok() && r.entity == my_vehicle)) return true;
        if (!(held & 0xFF)) return false;
        // a gun or bag someone carries doesn't block the view: look on from just past it
        const float dx = to.x - r.at.x, dy = to.y - r.at.y, dz = to.z - r.at.z;
        const float left = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (left < 0.5f) return true;
        from = {r.at.x + dx * 0.3f / left, r.at.y + dy * 0.3f / left, r.at.z + dz * 0.3f / left};
    }
    return false;
}

// Within reach and facing the player, with nothing solid between their eyes. The game's own CAN_PED_SEE_PED_CACHED
// isn't used: it also says yes through walls once a ped has noticed you.
bool sees_player(Guid cop, Guid cop_vehicle, const Vec3& at, Guid my_vehicle, const Vec3& me, const Vec3& my_eyes) {
    static const float min_cos = std::cos(SightDegrees * 3.14159265f / 180.0f);
    const float dx = me.x - at.x, dy = me.y - at.y, dz = me.z - at.z;
    const float distance2 = dx * dx + dy * dy + dz * dz;
    if (distance2 > SightMeters * SightMeters) return false;
    if (distance2 > NoticeMeters * NoticeMeters) {
        const Vec3 ahead = rt::call<Vec3>(GET_ENTITY_FORWARD_VECTOR, cop);
        if (dx * ahead.x + dy * ahead.y < min_cos * std::sqrt(dx * dx + dy * dy)) return false;
    }
    ++g_rays;
    g_car_rays += cop_vehicle.ok();
    return clear_line({at.x, at.y, at.z + kEyes}, my_eyes, cop_vehicle, my_vehicle);
}

// While you're wanted the game keeps its own answer to "does any cop see the player". True only when it
// clearly says no; when it can't be asked, the cops' own checks decide.
bool out_of_sight(Guid player, int incident) {
    int state = -1;
    return incident >= 0 && rt::try_call(GET_EVASION_STATE_FOR_PED, state, player, 0, false) && state == 0;
}

struct GuidArgs {
    std::uintptr_t entity;
    Guid out;
};
void entity_to_guid_call(void* p) {
    auto* a = static_cast<GuidArgs*>(p);
    reinterpret_cast<void (*)(void*, Guid*, int)>(rt::game_base() + ENTITY_TO_GUID)(reinterpret_cast<void*>(a->entity), &a->out, 2);
}

// Keeping a dynamic minimap on screen. The game still hides it for its menus and scenes, and fades it out afterwards.
struct MinimapHold {
    std::uintptr_t list = 0;  // the game's list when the context was taken; 0 = not held
    int handle = -1;
    ULONGLONG since = 0;
    bool off = false;  // a call failed inside the game; no more are made until the next start
} g_minimap;

// The list, or 0 when the context isn't in it: the game would then write past its end.
std::uintptr_t minimap_context_list() {
    std::uintptr_t list = 0, rows = 0;
    std::uint16_t count = 0;
    if (!rt::read_memory(rt::game_base() + HUD_CONTEXTS, &list, 8) || !list || !rt::read_memory(list + 8, &rows, 8) || !rows ||
        !rt::read_memory(list + 0x10, &count, 2))
        return 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        std::uint32_t hash = 0;
        if (!rt::read_memory(rows + i * 8, &hash, 4)) return 0;
        if (hash == kMinimapContext) return list;
    }
    return 0;
}

void hold_context_call(void* handle) {
    reinterpret_cast<bool (*)(int*, std::uint32_t, bool)>(rt::game_base() + HOLD_HUD_CONTEXT)(static_cast<int*>(handle), kMinimapContext, true);
}
void release_context_call(void* handle) {
    reinterpret_cast<void (*)(int*)>(rt::game_base() + RELEASE_HUD_CONTEXT)(static_cast<int*>(handle));
}

void keep_minimap(bool keep, int stars, ULONGLONG now) {
    if (g_minimap.off || keep == (g_minimap.list != 0)) return;
    const std::uintptr_t list = minimap_context_list();
    if (keep) {
        if (!list) return;  // not there yet; next step
        g_minimap.handle = -1;
        if (!rt::guarded(hold_context_call, &g_minimap.handle)) {
            g_minimap.off = true;
            return rt::log("The minimap can't be kept on screen: the game refused.");
        }
        g_minimap.list = list;
        g_minimap.since = now;
        return rt::log("Minimap kept on screen (wanted level %d).", stars);
    }
    // a list that was made anew no longer has our hold
    if (list == g_minimap.list && !rt::guarded(release_context_call, &g_minimap.handle)) g_minimap.off = true;
    g_minimap.list = 0;
    rt::log("Minimap back to the game's own setting after %llu s.", (now - g_minimap.since) / 1000);
}

void step(ULONGLONG now) {
    static ULONGLONG next_settings = 0;
    if (now >= next_settings) {
        next_settings = now + 1000;
        load_settings();
    }
    if (!g_leaving.empty()) retry_removals();
    const Guid player = rt::call<Guid>(PLAYER_PED_ID, 0);
    if (!player.ok()) {
        keep_minimap(false, 0, now);
        return remove_all();
    }
    int stars = 0;
    if (!rt::try_call(GET_PLAYER_WANTED_LEVEL, stars, player)) {
        static bool told = false;
        if (!told) rt::log("The wanted level can't be read; cops who don't see you always stay blue.");
        told = true;
    }
    // The police can be looking for you before you have a star; the game then has an incident for you all the same.
    int incident = -1;
    if (!rt::try_call(GET_WANTED_INCIDENT_FOR_PED, incident, player, 0, false)) incident = -1;
    const bool hunted = stars > 0 || incident >= 0;
    keep_minimap(g_settings.minimap && hunted, stars, now);
    if (g_settings.show == Settings::Never || (g_settings.show == Settings::WhenWanted && !hunted)) return remove_all();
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
    g_slot_states = slots;
    if (g_slots.size() != capacity) {
        remove_all();
        g_slots.assign(capacity, Slot{});
    }

    const bool sight = g_settings.sight && !g_sight_off;
    const bool hidden = sight && stars > 0 && out_of_sight(player, incident);
    const Guid my_vehicle = rt::call<Guid>(GET_VEHICLE_PED_IS_IN, player, false);
    int stance = 0;
    if (!my_vehicle.ok()) rt::try_call(GET_PED_MODE, stance, player);
    stance &= 0xFFFF;
    const Vec3 my_eyes{me.x, me.y, me.z + (stance == 2 ? kEyesProne : stance == 1 ? kEyesCrouching : kEyes)};

    static ULONGLONG next_flash = 0;
    if (now >= next_flash) {
        next_flash = now + FlashMs;
        g_red = !g_red;
    }

    struct Cop {
        std::uint32_t slot;
        Vec3 at;
        Guid vehicle;    // none on foot
        bool sees;       // this cop, or one sharing the dot, sees the player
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
            s.next_sight = now + i % 4 * StepMs;  // spreads the sight checks over the steps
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
        if (dx * dx + dy * dy + dz * dz > g_settings.range * g_settings.range || rt::call<bool>(IS_PED_DEAD_OR_DYING, s.ped, true)) {
            remove_blip(s);
            continue;
        }
        const Guid vehicle = rt::call<Guid>(GET_VEHICLE_PED_IS_IN, s.ped, false);
        if (sight && now >= s.next_sight) {
            s.next_sight = now + SightMs;
            if (sees_player(s.ped, vehicle, at, my_vehicle, me, my_eyes)) s.seen_until = now + SeenHoldMs;
        }
        cops.push_back({i, at, vehicle, sight && now < s.seen_until && !hidden});
    }

    // Cops in the same vehicle share one bigger dot, carried by the first of them; cops on foot get their own.
    // Red: sees you. Flashing red and blue: you're wanted, but this one doesn't see you. Blue: neither.
    // With sight = 0 the colour says nothing, and the dots flash all the time.
    const bool flashing = g_settings.flash && (stars > 0 || !g_settings.sight);
    int dots = 0, seeing = 0;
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
                    cops[i].sees |= cops[j].sees;
                    ++members;
                }
        const Vec3 at = cops[i].at;
        Slot& s = g_slots[cops[i].slot];
        // a dot that can't be moved any more is replaced; remove it first so it can't stay behind
        // (a live one gets a second first: the script that made it may just not be the one running)
        if (s.blip) {
            if (rt::call<bool>(SET_BLIP_COORDS, std::uint32_t(s.blip), at)) {
                s.misses = 0;
            } else if (++s.misses >= 10 || !blip_alive(s.blip)) {
                remove_blip(s);
                ++g_replaced;
            }
        }
        const bool red = cops[i].sees || (flashing && g_red);
        if (s.blip) {
            // a refused change is tried again next step (another game script may be running)
            if (s.red != red && set_colour(s.blip, red)) s.red = red;
        } else if (dots < MaxBlips) {
            s.blip = rt::call<std::uint64_t>(BLIP_ADD_FOR_COORDS, kDotStyle, at) & 0xFFFFFFFF;
            s.big = false;
            if (s.blip) {
                s.red = set_colour(s.blip, red) ? red : !red;
                if (g_label) rt::call(BLIP_SET_TEXT_BY_HASH, std::uint32_t(s.blip), g_label);
            }
        }
        if (!s.blip) continue;
        ++dots;
        seeing += cops[i].sees;
        if (s.big != (members > 1)) {
            s.big = members > 1;
            rt::call<bool>(SET_BLIP_SCALE, std::uint32_t(s.blip), s.big ? BigDotScale : 1.0f);
        }
    }

    static ULONGLONG next_report = 0;
    if (now >= next_report) {
        next_report = now + 60000;
        rt::log("%zu cops nearby, %d dots (%d red: they see you), wanted level %d. In the last minute: %d sight checks, %d of them "
                "by cops in vehicles; %d dots replaced; %zu waiting for removal.", cops.size(), dots, seeing, stars, g_rays, g_car_rays,
                g_replaced, g_leaving.size());
        g_replaced = g_rays = g_car_rays = 0;
    }
}

// Runs on the ticks between two steps. Both versions tick once per game frame, so moving the dots here makes them
// glide instead of jumping every StepMs. New, dead and far cops, and dots that can't be moved, wait for the step.
void follow() {
    for (std::size_t i = 0; i < g_slots.size(); ++i) {
        const Slot& s = g_slots[i];
        if (!s.blip) continue;
        // the ped may be gone since the last step; then its dot stays put until the step removes it
        std::uint32_t state = 0;
        if (!rt::read_memory(g_slot_states + i * 4, &state, 4) || (state & kStableStateBits) != s.state) continue;
        rt::call<bool>(SET_BLIP_COORDS, std::uint32_t(s.blip), rt::call<Vec3>(GET_ENTITY_COORDS, s.ped, true));
    }
}

#ifdef COPBLIPS_VISE
vise_handle_t g_tick_handle{};

void VISE_CALL tick(void*, double) {
    static ULONGLONG next_step = 0;
    const ULONGLONG now = GetTickCount64();
    if (now < next_step) return follow();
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
    static constexpr char version[] = "1.3.0";
    static constexpr char author[] = "IkBrian";
    *info = {sizeof(*info), VISE_ABI_MAJOR, VISE_ABI_MINOR,
             {name, sizeof(name) - 1}, {version, sizeof(version) - 1}, {author, sizeof(author) - 1}};
    const auto status = host->register_tick(host->ctx, tick, nullptr, &g_tick_handle);
    if (status != VISE_OK) {
        rt::detach();
        return status;
    }
    rt::log("Ready on the VISE script tick (40 dots maximum).");
    return VISE_OK;
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    if (vise_handle_valid(g_tick_handle)) {
        host->unregister_tick(host->ctx, g_tick_handle);
        g_tick_handle = {};
    }
    keep_minimap(false, 0, GetTickCount64());
    remove_all();
    retry_removals();
    g_slots.clear();
    g_leaving.clear();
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
    if (!rt::script_ready()) return;
    if (now < next_step) return follow();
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
        if (rt::vise_present()) {
            rt::log("Not started: %s", error.c_str());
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
