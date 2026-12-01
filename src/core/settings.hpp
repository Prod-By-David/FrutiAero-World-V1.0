// User settings: settings.json (shared with the C# launcher) + command-line overrides.
#pragma once
#include <cstdint>
#include <string>

namespace fruti {

struct Settings {
    int width = 1280;
    int height = 720;
    bool fullscreen = false;
    bool vsync = true;
    bool music = true;
    int quality = 1;              // 0 = low, 1 = medium, 2 = high
    uint32_t seed = 0;            // 0 = use the seed from scripts/main.lua
    float volume = 0.7f;
    float mouseSensitivity = 1.0f;
};

// Tiny flat-JSON readers (enough for settings.json; no external JSON library needed).
bool jsonNumber(const std::string& text, const char* key, double& out);
bool jsonBool(const std::string& text, const char* key, bool& out);

bool loadSettingsFile(const std::string& path, Settings& s);
// Supports: --width N --height N --fullscreen --windowed --quality 0|1|2 --seed N --no-music --no-vsync --volume F
void applyCommandLine(int argc, char** argv, Settings& s);

// Looks for a directory containing scripts/main.lua near the executable / working directory.
std::string findDataDir(const char* argv0);

}  // namespace fruti
