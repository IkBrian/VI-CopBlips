// Runs the mod against a small fake game: script-owned blips, one ped pool. Needs vise.h (build with /DCOPBLIPS_VISE).
#include "../VI-CopBlips.cpp"
#include <cstdio>
#include <map>
struct FakeBlip { int owner; Vec3 at; bool red, blue; };
static std::map<std::uint32_t, FakeBlip> blips;
static std::uint32_t next_id = 100;
static int script = 1, wanted = 0, fails = 0;
static int crime = -1;                // an incident without a star yet
static struct { std::uint64_t list = 0x800000; std::uint32_t name = 0; int count = 0, holds = 0, releases = 0; bool fault = false; } hud;
static int evasion = 1, wall = 0;  // the game's own "a cop sees you"; something solid in the way
static Vec3 ahead{-1, 0, 0};       // the way every cop faces: towards the player
static bool colour_needs_owner = false, set_needs_owner = false, dead[4]{};
static Vec3 pos[4] = {{0, 0, 10}, {50, 0, 10}, {120, 0, 10}, {180, 0, 10}};  // slot 0 is the player
static std::uint32_t states[4] = {0x10001, 0x10001, 0x10001, 0x10001};
namespace rt {
std::uintptr_t game_base() { return 0x100000000; }
vise_status_t attach(const vise_host_api_v1*) { return VISE_OK; }
void detach() {}
void log(const char*, ...) {}
bool guarded(void (*fn)(void*), void* p) {
    if (fn == hold_context_call) { ++hud.holds; if (hud.fault) return false; ++hud.count; *static_cast<int*>(p) = 5; return true; }
    if (fn == release_context_call) { ++hud.releases; hud.count -= *static_cast<int*>(p) == 5; *static_cast<int*>(p) = -1; return true; }
    auto* a = static_cast<GuidArgs*>(p); a->out = {(a->entity - 0x500000) / 0x100 + 1, 7}; return true; }
bool read_memory(std::uintptr_t a, void* out, std::size_t n) {
    std::uint64_t v = 0;
    if (a == game_base() + PED_POOL) v = 0x600000;
    else if (a == game_base() + HUD_CONTEXTS) v = hud.list;
    else if (a == hud.list + 8) v = 0x900000;
    else if (a == hud.list + 0x10) v = 2;
    else if (a == 0x900000) v = 0x1234;
    else if (a == 0x900008) v = hud.name;
    else if (a == 0x600000) v = 0x500000;
    else if (a == 0x600008) v = 0x100;
    else if (a == 0x60000C) v = 4;
    else if (a == 0x600028) v = 0x700000;
    else if (a == 0x600030) v = 0x10001;
    else if (a >= 0x700000 && a < 0x700010) { std::memcpy(out, reinterpret_cast<char*>(states) + (a - 0x700000), n); return true; }
    else return false;
    std::memcpy(out, &v, n);
    return true;
}
bool invoke_raw(std::uint64_t h, Call& c) {
    const auto ped = c.argv[0] - 1;
    const auto id = std::uint32_t(c.argv[0]);
    const auto put = [&](const auto& v) { std::memcpy(c.retv, &v, sizeof(v)); };
    if (h == PLAYER_PED_ID) put(Guid{1, 7});
    else if (h == GET_ENTITY_COORDS) put(pos[ped]);
    else if (h == GET_PED_RELATIONSHIP_GROUP_HASH) put(kCopGroup);
    else if (h == IS_PED_A_COP) c.retv[0] = 1;
    else if (h == IS_PED_DEAD_OR_DYING) c.retv[0] = dead[ped];
    else if (h == GET_PLAYER_WANTED_LEVEL) put(wanted);
    else if (h == GET_WANTED_INCIDENT_FOR_PED) put(wanted > 0 ? 3 : crime);
    else if (h == GET_EVASION_STATE_FOR_PED) put(evasion);
    else if (h == GET_ENTITY_FORWARD_VECTOR) put(ahead);
    else if (h == START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE) c.retv[0] = 1;
    else if (h == GET_SHAPE_TEST_RESULT) { *reinterpret_cast<int*>(c.argv[1]) = wall; c.retv[0] = 2; }
    else if (h == BLIP_ADD_FOR_COORDS) { Vec3 v; std::memcpy(&v, &c.argv[1], 16); blips[next_id] = {script, v, false, false}; c.retv[0] = next_id++; }
    else if (h == SET_BLIP_COORDS) { auto it = blips.find(id); if (it != blips.end() && (!set_needs_owner || it->second.owner == script)) { std::memcpy(&it->second.at, &c.argv[1], 16); c.retv[0] = 1; } }
    else if (h == GET_BLIP_COORDS) { if (blips.count(id)) put(blips[id].at); }
    else if (h == REMOVE_BLIP) { auto* cell = reinterpret_cast<std::uint32_t*>(c.argv[0]); auto it = blips.find(*cell); if (it != blips.end() && it->second.owner == script) { blips.erase(it); *cell = 0; } }
    else if (h == BLIP_ADD_MODIFIER || h == BLIP_REMOVE_MODIFIER) { auto& b = blips.at(id); if (colour_needs_owner && b.owner != script) return true; (std::uint32_t(c.argv[1]) == kRed ? b.red : b.blue) = h == BLIP_ADD_MODIFIER; c.retv[0] = 1; }
    return true;
}
}  // namespace rt
static void check(bool ok, const char* what) { std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what); fails += !ok; }
static void write_ini(const char* text) {
    Sleep(20);
    FILE* f = std::fopen("VI-CopBlips.ini", "wb"); std::fputs(text, f); std::fclose(f);
}
static ULONGLONG t = 1000;
static void run(int steps, bool alternate = false) { while (steps--) { if (alternate) script = 3 - script; step(t += 100); follow(); } }
int main() {
    check(parse_settings("") == Settings{}, "no file: as the original mod");
    check(parse_settings("\xEF\xBB\xBFshow = 1\r\n;flash = 1\r\nflash=0\r\nrange = 150\r\n") == Settings{1, false, true, 150, false}, "reads values, BOM, CRLF, comments");
    check(parse_settings("show = 7\nflash = x\nrange = 9999\n") == Settings{}, "bad values keep the defaults");
    evasion = 0; write_ini("show = 1\nflash = 0\nrange = 150\n");
    run(3); check(blips.empty(), "not wanted: no dots");
    wanted = 2; run(20); check(blips.size() == 2, "wanted: dots within 150 m only");
    bool blue = true; for (int i = 0; i < 20; ++i) { run(1); for (auto& [k, b] : blips) blue &= b.blue && !b.red; }
    check(blue, "no flashing: always blue");
    pos[1].x = 55; run(1); check(blips.begin()->second.at.x == 55, "the dot follows");
    script = 2; wanted = 0; run(1); check(blips.size() == 2 && g_leaving.size() == 2, "removal under another script fails, is remembered");
    script = 1; run(1); check(blips.empty() && g_leaving.empty(), "and is done when the first script runs again");
    wanted = 1; run(1); script = 2; wanted = 0; run(1); blips.clear(); run(1); check(g_leaving.empty(), "blips the game removed are forgotten");
    // who sees you: the cop at 50 m does, the others are too far
    const auto colours = [](int steps) { std::string seen; for (auto& [k, b] : blips) seen += '.'; while (steps--) { run(1); int i = 0; for (auto& [k, b] : blips) { char& s = seen[i++]; const char now = b.red ? 'R' : 'B'; s = s == '.' || s == now ? now : 'F'; } } return seen; };
    pos[1].x = 50; script = 1; evasion = 1; wanted = 2; write_ini("show = 2\nflash = 1\nrange = 200\n"); run(12);
    check(colours(12) == "RFF", "wanted: red when seen, the others flash");
    evasion = 0; check((run(1), colours(12)) == "FFF", "the game says nobody sees you: no steady red"); evasion = 1;
    wanted = 0; run(6); check(colours(12) == "RBB", "not wanted: red when seen, the others blue");
    wall = 1; run(14); check(colours(12) == "BBB", "a wall in between: not seen"); wall = 0;
    ahead.x = 1; run(14); check(colours(12) == "BBB", "looking away: not seen"); ahead.x = -1; run(14);
    colour_needs_owner = true; script = 2; ahead.x = 1; run(14); script = 1; run(1); check(colours(3) == "BBB", "a refused colour is set later"); colour_needs_owner = false; ahead.x = -1;
    wanted = 2; write_ini("show = 2\nflash = 0\nrange = 200\n"); run(14); check(colours(12) == "RBB", "flash off: only red when seen");
    wanted = 0; blips.clear(); run(1); write_ini("show = 2\nflash = 1\nsight = 0\nrange = 200\n"); run(12); check(blips.size() == 3, "always, 200 m: changed while running");
    bool red = false; blue = false; for (int i = 0; i < 12; ++i) { run(1); for (auto& [k, b] : blips) { red |= b.red; blue |= b.blue; check(b.red != b.blue, "one colour at a time"); } }
    check(red && blue, "flashing: both colours");
    set_needs_owner = true; std::size_t most = 0; for (int i = 0; i < 100; ++i) { run(1, true); most = std::max(most, blips.size()); }
    check(most == 3, "alternating scripts: never a double dot"); set_needs_owner = false;
    dead[1] = true; run(3, true); check(blips.size() == 2, "a dead cop loses its dot");
    states[2] = 0x20000; run(3, true); check(blips.size() == 1, "a cop that left loses its dot");
    write_ini("show = 0\nflash = 1\nrange = 200\n"); run(14, true); check(blips.empty() && g_leaving.empty(), "never: nothing left on the map");
    // the minimap while the police look for you
    const auto held = [](int n, const char* what) { run(12); check(hud.count == n, what); };
    dead[1] = false; states[2] = 0x30001; pos[1].x = 50; script = 1; wanted = 2; held(0, "minimap off by default");
    write_ini("show = 0\nminimap = 1\n"); held(0, "context not in the game's list: nothing is called"); check(!hud.holds, "really nothing");
    hud.name = kMinimapContext; held(1, "wanted: held once, also without dots"); check(hud.holds == 1 && blips.empty(), "and not again every step");
    wanted = 0; held(0, "no longer wanted: let go"); check(hud.releases == 1, "once");
    crime = 0; write_ini("show = 1\nminimap = 1\n"); held(1, "looked for without a star: held"); check(!blips.empty(), "and the dots show");
    write_ini("show = 1\nminimap = 0\n"); held(0, "switched off meanwhile: let go"); write_ini("show = 1\nminimap = 1\n"); held(1, "and on again");
    hud.list = 0x810000; hud.count = 0; crime = -1; const int before = hud.releases; held(0, "a new list: the old hold is forgotten"); check(hud.releases == before, "without a call");
    crime = 0; held(1, "held in the new list"); vise_plugin_shutdown(nullptr); check(hud.count == 0, "let go when the mod stops");
    hud.fault = true; held(0, "a call that fails"); const int tries = hud.holds; run(20); check(hud.holds == tries, "isn't made again");
    crime = -1; write_ini("show = 0\n"); run(14);
    std::remove("VI-CopBlips.ini");
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails;
}
