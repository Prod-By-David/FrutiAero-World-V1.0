// Real-time polyphonic synthesiser. Music and sound effects are generated from maths, never from audio files.
// render() is safe to call from an audio thread; trigger()/setters are called from the game thread.
#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace fruti {

enum class Sfx : uint8_t { Pickup = 0, Pop = 1, Jump = 2, Fanfare = 3 };

class Synth {
public:
    explicit Synth(float sampleRate = 48000.0f);

    void trigger(Sfx sfx, int param = 0);   // lock-free, drops events if the queue is full
    void setMusicEnabled(bool on) { musicEnabled_.store(on); }
    bool musicEnabled() const { return musicEnabled_.load(); }
    void setVolume(float v) { volume_.store(v); }

    // Interleaved stereo float output.
    void render(float* out, uint32_t frames);

    static float midiToHz(float note);  // f = 440 * 2^((n - 69) / 12)

private:
    struct Voice {
        bool on = false;
        bool attacking = false;
        int wave = 0;            // 0 sine, 1 triangle, 2 noise
        float phase = 0, inc = 0, env = 0, attackInc = 0, decayMul = 0.999f, slideMul = 1.0f;
        float gain = 0, gl = 0, gr = 0, partial = 0, partialMul = 2.0f, lp = 0;
        int delay = 0;
    };
    struct Event {
        Sfx sfx;
        int param;
    };

    void startVoice(int wave, float freq, float gain, float attackSec, float decaySec, float pan, float delaySec,
                    float slideOct = 0.0f, float partial = 0.0f, float partialMul = 2.0f);
    void playStep(int step);
    void handle(const Event& e);
    uint32_t nextNoise();

    float sr_;
    std::array<Voice, 48> voices_{};
    std::array<Event, 64> ring_{};
    std::atomic<uint32_t> head_{0}, tail_{0};
    std::atomic<bool> musicEnabled_{true};
    std::atomic<float> volume_{0.7f};

    // Sequencer (96 bpm, eighth-note grid, 4 bars loop).
    int step_ = 0, loop_ = 0;
    double samplesLeft_ = 0, samplesPerStep_ = 0;
    uint32_t rng_ = 0x12345678u;

    // Ping-pong echo.
    std::vector<float> delayL_, delayR_;
    size_t delayPos_ = 0;
};

}  // namespace fruti
