#include "core/settings.hpp"

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

namespace fruti {
namespace fs = std::filesystem;

static bool findValue(const std::string& text, const char* key, size_t& pos) {
    const std::string needle = std::string("\"") + key + "\"";
    size_t k = text.find(needle);
    if (k == std::string::npos) return false;
    k = text.find(':', k + needle.size());
    if (k == std::string::npos) return false;
    ++k;
    while (k < text.size() && (text[k] == ' ' || text[k] == '\t' || text[k] == '\n' || text[k] == '\r')) ++k;
    pos = k;
    return k < text.size();
}

bool jsonNumber(const std::string& text, const char* key, double& out) {
    size_t p;
    if (!findValue(text, key, p)) return false;
    char* end = nullptr;
    const double v = std::strtod(text.c_str() + p, &end);
    if (end == text.c_str() + p) return false;
    out = v;
    return true;
}

bool jsonBool(const std::string& text, const char* key, bool& out) {
    size_t p;
    if (!findValue(text, key, p)) return false;
    if (text.compare(p, 4, "true") == 0) { out = true; return true; }
    if (text.compare(p, 5, "false") == 0) { out = false; return true; }
    return false;
}

bool loadSettingsFile(const std::string& path, Settings& s) {
    std::ifstream f(path);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    const std::string t = ss.str();
    double d;
    bool b;
    if (jsonNumber(t, "width", d)) s.width = static_cast<int>(d);
    if (jsonNumber(t, "height", d)) s.height = static_cast<int>(d);
    if (jsonNumber(t, "quality", d)) s.quality = static_cast<int>(d);
    if (jsonNumber(t, "seed", d)) s.seed = static_cast<uint32_t>(d);
    if (jsonNumber(t, "volume", d)) s.volume = static_cast<float>(d);
    if (jsonNumber(t, "mouseSensitivity", d)) s.mouseSensitivity = static_cast<float>(d);
    if (jsonBool(t, "fullscreen", b)) s.fullscreen = b;
    if (jsonBool(t, "vsync", b)) s.vsync = b;
    if (jsonBool(t, "music", b)) s.music = b;
    if (s.width < 320) s.width = 320;
    if (s.height < 240) s.height = 240;
    if (s.quality < 0) s.quality = 0;
    if (s.quality > 2) s.quality = 2;
    return true;
}

void applyCommandLine(int argc, char** argv, Settings& s) {
    for (int i = 1; i < argc; ++i) {
        const char* a = argv[i];
        const bool hasNext = i + 1 < argc;
        if (!std::strcmp(a, "--width") && hasNext) s.width = std::atoi(argv[++i]);
        else if (!std::strcmp(a, "--height") && hasNext) s.height = std::atoi(argv[++i]);
        else if (!std::strcmp(a, "--quality") && hasNext) s.quality = std::atoi(argv[++i]);
        else if (!std::strcmp(a, "--seed") && hasNext) s.seed = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
        else if (!std::strcmp(a, "--volume") && hasNext) s.volume = static_cast<float>(std::atof(argv[++i]));
        else if (!std::strcmp(a, "--fullscreen")) s.fullscreen = true;
        else if (!std::strcmp(a, "--windowed")) s.fullscreen = false;
        else if (!std::strcmp(a, "--no-music")) s.music = false;
        else if (!std::strcmp(a, "--no-vsync")) s.vsync = false;
    }
    if (s.width < 320) s.width = 320;
    if (s.height < 240) s.height = 240;
    if (s.quality < 0) s.quality = 0;
    if (s.quality > 2) s.quality = 2;
}

std::string findDataDir(const char* argv0) {
    std::error_code ec;
    std::vector<fs::path> roots;
    roots.push_back(fs::current_path(ec));
    if (argv0 && *argv0) roots.push_back(fs::absolute(fs::path(argv0), ec).parent_path());
    for (const fs::path& root : roots) {
        fs::path p = root;
        for (int up = 0; up < 5 && !p.empty(); ++up) {
            if (fs::exists(p / "scripts" / "main.lua", ec)) return p.string();
            if (p == p.parent_path()) break;
            p = p.parent_path();
        }
    }
    return std::string();
}

}  // namespace fruti
