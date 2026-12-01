// FrutiAero World HD - entry point: window, input, audio device and the main loop.
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <thread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#if defined(FRUTI_USE_D3D11)
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#endif

#include "core/game.hpp"
#include "core/settings.hpp"
#include "core/synth.hpp"
#include "platform/audio_device.hpp"
#include "platform/lua_script.hpp"
#if !defined(FRUTI_USE_D3D11)
#include "platform/gl_loader.h"
#endif

using namespace fruti;

namespace {

void printHelp() {
    std::puts(
        "FrutiAero World HD - a procedural Frutiger Aero (2004-2010) world\n"
        "\n"
        "Options:\n"
        "  --width N --height N   window size (default 1280x720)\n"
        "  --fullscreen           start in fullscreen   (--windowed to force a window)\n"
        "  --quality 0|1|2        low / medium / high   (grass, terrain detail, bloom)\n"
        "  --seed N               world seed (overrides scripts/main.lua)\n"
        "  --volume F             master volume 0..1\n"
        "  --no-music --no-vsync\n"
        "\n"
        "Controls: WASD/arrows move, mouse look, Space jump (swim), Shift sprint,\n"
        "          M music, H hide HUD, R reload Lua scripts, F11 fullscreen, Esc quit.");
}

GameConfig configForQuality(int q) {
    static const int grass[3] = {8000, 24000, 48000};
    static const int terrain[3] = {160, 256, 320};
    static const int water[3] = {96, 160, 224};
    static const int trees[3] = {90, 160, 240};
    static const int bubbles[3] = {40, 70, 110};
    q = q < 0 ? 0 : (q > 2 ? 2 : q);
    GameConfig c;
    c.world.grassBlades = grass[q];
    c.world.terrainSegments = terrain[q];
    c.world.waterSegments = water[q];
    c.world.treeCount = trees[q];
    c.world.bubbleCount = bubbles[q];
    c.bloom = q == 0 ? 0.0f : 0.6f;  // the glow is the first thing to go on slow GPUs
    return c;
}

void toggleFullscreen(GLFWwindow* w, int& wx, int& wy, int& ww, int& wh) {
    if (glfwGetWindowMonitor(w)) {
        glfwSetWindowMonitor(w, nullptr, wx, wy, ww, wh, 0);
    } else {
        glfwGetWindowPos(w, &wx, &wy);
        glfwGetWindowSize(w, &ww, &wh);
        GLFWmonitor* m = glfwGetPrimaryMonitor();
        const GLFWvidmode* vm = glfwGetVideoMode(m);
        if (vm) glfwSetWindowMonitor(w, m, 0, 0, vm->width, vm->height, vm->refreshRate);
    }
}

#if !defined(FRUTI_USE_D3D11)
void* getProc(const char* name) { return reinterpret_cast<void*>(glfwGetProcAddress(name)); }
#endif

}  // namespace

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i)
        if (!std::strcmp(argv[i], "--help") || !std::strcmp(argv[i], "-h")) {
            printHelp();
            return 0;
        }

    const std::string dataDir = findDataDir(argv[0]);
    if (dataDir.empty()) {
        std::fprintf(stderr, "Cannot find the game data (scripts/main.lua). Run the game from the repository or build folder.\n");
        return 1;
    }
    Settings settings;
    loadSettingsFile(dataDir + "/settings.json", settings);
    applyCommandLine(argc, argv, settings);

    glfwSetErrorCallback([](int code, const char* msg) { std::fprintf(stderr, "[glfw] error %d: %s\n", code, msg); });
    if (!glfwInit()) return 1;

#if defined(FRUTI_USE_D3D11)
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
#else
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);  // required on macOS
#endif
    GLFWmonitor* monitor = settings.fullscreen ? glfwGetPrimaryMonitor() : nullptr;
    int winW = settings.width, winH = settings.height;
    if (monitor) {
        if (const GLFWvidmode* vm = glfwGetVideoMode(monitor)) {
            winW = vm->width;
            winH = vm->height;
        }
    }
    GLFWwindow* window = glfwCreateWindow(winW, winH, "FrutiAero World HD", monitor, nullptr);
    if (!window) {
        std::fprintf(stderr, "Could not create the window / graphics context.\n");
        glfwTerminate();
        return 1;
    }

    const std::string shaderDir = dataDir + "/shaders";
    std::unique_ptr<IRenderer> renderer;
#if defined(FRUTI_USE_D3D11)
    renderer = createD3D11Renderer(shaderDir, glfwGetWin32Window(window), winW, winH);
#else
    glfwMakeContextCurrent(window);
    glfwSwapInterval(settings.vsync ? 1 : 0);
    if (fruti_gl_load(getProc) != 0) {
        std::fprintf(stderr, "Your driver does not provide OpenGL 3.3 core.\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    renderer = createGLRenderer(shaderDir, winW, winH);
#endif
    if (!renderer) {
        std::fprintf(stderr, "Renderer initialisation failed (see messages above).\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    renderer->setVSync(settings.vsync);
    std::printf("[render] %s\n", renderer->name());

    // Audio: everything is synthesised in real time.
    Synth synth(48000.0f);
    synth.setMusicEnabled(settings.music);
    synth.setVolume(settings.volume);
    AudioDevice audio(synth);
    audio.start();

    // Gameplay scripting + configuration (quality preset first, then script overrides, then --seed).
    LuaScript script(dataDir + "/scripts/main.lua");
    script.load();
    GameConfig config = configForQuality(settings.quality);
    script.configure(config);
    if (settings.seed != 0) config.world.seed = settings.seed;

    std::printf("[game] building world (seed %u)...\n", config.world.seed);
    Game game(*renderer, &synth, &script, config);
    script.attach(&game);
    if (!game.init()) {
        std::fprintf(stderr, "World upload failed.\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    game.start();

    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    if (glfwRawMouseMotionSupported()) glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);

    int savedX = 100, savedY = 100, savedW = winW, savedH = winH;
    bool wasFocused = true, firstMouse = true;
    bool prevM = false, prevH = false, prevR = false, prevF11 = false;
    double lastMx = 0, lastMy = 0;
    double lastTime = glfwGetTime();
    float fps = 60.0f;
    const float sensitivity = 0.0022f * settings.mouseSensitivity;

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        const double now = glfwGetTime();
        const float dt = static_cast<float>(now - lastTime);
        lastTime = now;
        if (dt > 0.0f) fps += (1.0f / dt - fps) * 0.05f;

        auto key = [&](int k) { return glfwGetKey(window, k) == GLFW_PRESS; };
        if (key(GLFW_KEY_ESCAPE)) break;

        const bool focused = glfwGetWindowAttrib(window, GLFW_FOCUSED) != 0;
        if (focused != wasFocused) {  // release the mouse when the window loses focus
            glfwSetInputMode(window, GLFW_CURSOR, focused ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
            firstMouse = true;
            wasFocused = focused;
        }

        FrameInput in;
        if (focused) {
            in.forward = (key(GLFW_KEY_W) || key(GLFW_KEY_UP) ? 1.0f : 0.0f) - (key(GLFW_KEY_S) || key(GLFW_KEY_DOWN) ? 1.0f : 0.0f);
            in.strafe = (key(GLFW_KEY_D) || key(GLFW_KEY_RIGHT) ? 1.0f : 0.0f) - (key(GLFW_KEY_A) || key(GLFW_KEY_LEFT) ? 1.0f : 0.0f);
            in.jump = key(GLFW_KEY_SPACE);
            in.sprint = key(GLFW_KEY_LEFT_SHIFT) || key(GLFW_KEY_RIGHT_SHIFT);

            double mx, my;
            glfwGetCursorPos(window, &mx, &my);
            if (!firstMouse) {
                in.lookYaw = -static_cast<float>(mx - lastMx) * sensitivity;     // mouse right -> turn right (yaw decreases)
                in.lookPitch = -static_cast<float>(my - lastMy) * sensitivity;   // mouse up -> look up
            }
            lastMx = mx;
            lastMy = my;
            firstMouse = false;

            const bool m = key(GLFW_KEY_M), h = key(GLFW_KEY_H), r = key(GLFW_KEY_R), f11 = key(GLFW_KEY_F11);
            in.toggleMusic = m && !prevM;
            in.toggleHud = h && !prevH;
            in.reload = r && !prevR;
            if (f11 && !prevF11) toggleFullscreen(window, savedX, savedY, savedW, savedH);
            prevM = m; prevH = h; prevR = r; prevF11 = f11;
        }

        game.update(dt, in);

        int fw = 0, fh = 0;
        glfwGetFramebufferSize(window, &fw, &fh);
        if (fw <= 0 || fh <= 0) {  // minimised: don't burn the GPU
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }
        game.render(fw, fh, fps);
#if !defined(FRUTI_USE_D3D11)
        glfwSwapBuffers(window);
#endif
    }

    // Destroy GPU objects while the context / device is still alive.
    renderer.reset();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
