// The player's choices, read from VI-CopBlips.ini beside the plugin while the game runs.
#pragma once
#include <cstdlib>
#include <string>

struct Settings {
    enum Show { Never = 0, WhenWanted = 1, Always = 2 };
    int show = Always;
    bool flash = true;      // false: the dots stay blue
    bool sight = true;      // red = this cop sees you; false: the colour says nothing
    float range = 200.0f;   // metres
    bool minimap = false;   // true: a minimap set to dynamic stays on screen while the police look for you
    bool operator==(const Settings&) const = default;
};

// "key = value" lines; section headers and lines starting with ; or # are skipped. A missing or bad value keeps the default.
inline Settings parse_settings(const std::string& text) {
    Settings out;
    const auto trim = [](const std::string& s) {
        const char* blank = " \t\r\xEF\xBB\xBF";
        const auto a = s.find_first_not_of(blank);
        return a == std::string::npos ? std::string() : s.substr(a, s.find_last_not_of(blank) - a + 1);
    };
    for (std::size_t from = 0; from < text.size();) {
        std::size_t end = text.find('\n', from);
        if (end == std::string::npos) end = text.size();
        const std::string line = trim(text.substr(from, end - from));
        from = end + 1;
        const auto eq = line.find('=');
        if (line.empty() || line[0] == ';' || line[0] == '#' || eq == std::string::npos) continue;
        const std::string key = trim(line.substr(0, eq)), value = trim(line.substr(eq + 1));
        char* stop = nullptr;
        const double n = std::strtod(value.c_str(), &stop);
        if (value.empty() || *stop) continue;
        if (key == "show" && (n == 0 || n == 1 || n == 2)) out.show = int(n);
        else if (key == "flash" && (n == 0 || n == 1)) out.flash = n == 1;
        else if (key == "sight" && (n == 0 || n == 1)) out.sight = n == 1;
        else if (key == "minimap" && (n == 0 || n == 1)) out.minimap = n == 1;
        else if (key == "range" && n >= 25 && n <= 500) out.range = float(n);
    }
    return out;
}
