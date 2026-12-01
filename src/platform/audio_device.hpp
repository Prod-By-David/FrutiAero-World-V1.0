// Plays the Synth through the operating system's audio output (miniaudio: WASAPI / CoreAudio / ALSA / Pulse ...).
#pragma once
#include <memory>

#include "core/synth.hpp"

namespace fruti {

class AudioDevice {
public:
    explicit AudioDevice(Synth& synth);
    ~AudioDevice();
    AudioDevice(const AudioDevice&) = delete;
    AudioDevice& operator=(const AudioDevice&) = delete;

    bool start();  // false if no audio output exists (the game keeps running silently)

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    Synth& synth_;
};

}  // namespace fruti
