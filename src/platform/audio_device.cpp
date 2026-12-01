#include "platform/audio_device.hpp"

#include <cstdio>

#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

namespace fruti {

struct AudioDevice::Impl {
    ma_device device{};
    bool initialised = false;
};

static void dataCallback(ma_device* device, void* output, const void* /*input*/, ma_uint32 frames) {
    static_cast<Synth*>(device->pUserData)->render(static_cast<float*>(output), frames);
}

AudioDevice::AudioDevice(Synth& synth) : impl_(new Impl), synth_(synth) {}

AudioDevice::~AudioDevice() {
    if (impl_ && impl_->initialised) ma_device_uninit(&impl_->device);
}

bool AudioDevice::start() {
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = 2;
    cfg.sampleRate = 48000;  // matches Synth's default sample rate; miniaudio resamples if the hardware differs
    cfg.dataCallback = dataCallback;
    cfg.pUserData = &synth_;
    if (ma_device_init(nullptr, &cfg, &impl_->device) != MA_SUCCESS) {
        std::fprintf(stderr, "[audio] no playback device available - running without sound\n");
        return false;
    }
    impl_->initialised = true;
    if (ma_device_start(&impl_->device) != MA_SUCCESS) {
        std::fprintf(stderr, "[audio] could not start the playback device\n");
        return false;
    }
    std::printf("[audio] %s\n", impl_->device.playback.name);
    return true;
}

}  // namespace fruti
