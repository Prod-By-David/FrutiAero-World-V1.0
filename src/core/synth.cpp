#include "core/synth.hpp"

#include <algorithm>
#include <cmath>

namespace fruti {
namespace {
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kBpm = 96.0f;
}  // namespace

float Synth::midiToHz(float note) { return 440.0f * std::exp2((note - 69.0f) / 12.0f); }

Synth::Synth(float sampleRate) : sr_(sampleRate) {
    samplesPerStep_ = static_cast<double>(sr_) * 60.0 / kBpm / 2.0;
    const size_t d = static_cast<size_t>(sr_ * 0.46875f);  // dotted eighth at 96 bpm
    delayL_.assign(d, 0.0f);
    delayR_.assign(d, 0.0f);
}

uint32_t Synth::nextNoise() {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return rng_;
}

void Synth::trigger(Sfx sfx, int param) {
    const uint32_t h = head_.load(std::memory_order_relaxed);
    if (h - tail_.load(std::memory_order_acquire) >= ring_.size()) return;
    ring_[h % ring_.size()] = {sfx, param};
    head_.store(h + 1, std::memory_order_release);
}

void Synth::startVoice(int wave, float freq, float gain, float attackSec, float decaySec, float pan,
                       float delaySec, float slideOct, float partial, float partialMul) {
    Voice* slot = nullptr;
    for (Voice& v : voices_)
        if (!v.on) { slot = &v; break; }
    if (!slot) slot = &voices_[nextNoise() % voices_.size()];  // steal a random voice
    Voice& v = *slot;
    v = Voice{};
    v.on = true;
    v.wave = wave;
    v.inc = freq / sr_;
    v.gain = gain;
    v.attacking = true;
    v.attackInc = 1.0f / std::max(1.0f, attackSec * sr_);
    v.decayMul = std::exp(std::log(0.001f) / std::max(1.0f, decaySec * sr_));  // -60 dB after decaySec
    v.slideMul = std::exp2(slideOct / sr_);
    v.gl = gain * std::sqrt(0.5f * (1.0f - pan));
    v.gr = gain * std::sqrt(0.5f * (1.0f + pan));
    v.partial = partial;
    v.partialMul = partialMul;
    v.delay = static_cast<int>(delaySec * sr_);
}

void Synth::handle(const Event& e) {
    switch (e.sfx) {
        case Sfx::Pickup: {
            static const int steps[7] = {0, 2, 4, 7, 9, 12, 14};
            const float f = 523.25f * std::exp2(static_cast<float>(steps[((e.param % 7) + 7) % 7]) / 12.0f);
            startVoice(0, f, 0.26f, 0.002f, 0.45f, -0.2f, 0.0f, 0.0f, 0.22f, 4.0f);
            startVoice(0, f * 1.5f, 0.22f, 0.002f, 0.55f, 0.2f, 0.07f, 0.0f, 0.22f, 4.0f);
            break;
        }
        case Sfx::Pop:
            startVoice(2, 1.0f, 0.30f, 0.0005f, 0.07f, 0.0f, 0.0f);
            startVoice(0, 1100.0f, 0.20f, 0.0008f, 0.12f, 0.0f, 0.0f, -2.5f);
            break;
        case Sfx::Jump:
            startVoice(0, 330.0f, 0.14f, 0.003f, 0.18f, 0.0f, 0.0f, 2.0f);
            break;
        case Sfx::Fanfare: {
            static const float notes[5] = {72, 76, 79, 84, 88};
            for (int i = 0; i < 5; ++i)
                startVoice(0, midiToHz(notes[i]), 0.22f, 0.003f, 0.9f, -0.4f + 0.2f * static_cast<float>(i),
                           0.09f * static_cast<float>(i), 0.0f, 0.2f, 4.0f);
            break;
        }
    }
}

void Synth::playStep(int step) {
    static const int chords[4][4] = {{60, 64, 67, 71}, {57, 60, 64, 67}, {53, 57, 60, 64}, {55, 59, 62, 64}};
    static const int bass[4] = {48, 45, 41, 43};   // Cmaj7 - Am7 - Fmaj7 - G6
    static const int arp[8] = {0, 1, 2, 3, 2, 1, 3, 2};
    static const int penta[6] = {72, 74, 76, 79, 81, 84};
    const int bar = (step / 8) % 4, s = step % 8;

    if (s == 0) {
        for (int k = 0; k < 4; ++k)  // soft pad
            startVoice(0, midiToHz(static_cast<float>(chords[bar][k])), 0.035f, 0.4f, 3.2f,
                       -0.5f + 0.33f * static_cast<float>(k), 0.0f);
        startVoice(1, midiToHz(static_cast<float>(bass[bar])), 0.20f, 0.01f, 1.5f, 0.0f, 0.0f);
    } else if (s == 4) {
        startVoice(1, midiToHz(static_cast<float>(bass[bar])), 0.12f, 0.01f, 0.9f, 0.0f, 0.0f);
    }
    // Marimba-like arpeggio.
    const float pan = std::sin(static_cast<float>(step) * 0.7f) * 0.6f;
    startVoice(0, midiToHz(static_cast<float>(chords[bar][arp[s]] + 12)), 0.085f, 0.003f, 0.9f, pan, 0.0f, 0.0f, 0.18f, 4.0f);
    // Sparse bell melody, different on every loop.
    uint32_t h = static_cast<uint32_t>(step * 7 + bar * 13 + loop_ * 31) * 2654435761u;
    h ^= h >> 15;
    if ((s == 0 || s == 3 || s == 5 || s == 6) && (h & 3u) != 0u)
        startVoice(0, midiToHz(static_cast<float>(penta[(h >> 4) % 6])), 0.075f, 0.004f, 1.6f, -pan, 0.0f, 0.0f, 0.25f, 2.0f);
}

void Synth::render(float* out, uint32_t frames) {
    // Drain events queued by the game thread.
    {
        const uint32_t h = head_.load(std::memory_order_acquire);
        uint32_t t = tail_.load(std::memory_order_relaxed);
        for (; t != h; ++t) handle(ring_[t % ring_.size()]);
        tail_.store(h, std::memory_order_release);
    }

    const bool music = musicEnabled_.load();
    const float vol = volume_.load();
    const size_t dlen = delayL_.size();

    for (uint32_t n = 0; n < frames; ++n) {
        if (music) {
            samplesLeft_ -= 1.0;
            if (samplesLeft_ <= 0.0) {
                playStep(step_);
                samplesLeft_ += samplesPerStep_;
                if (++step_ >= 32) { step_ = 0; ++loop_; }
            }
        }

        float l = 0.0f, r = 0.0f;
        for (Voice& v : voices_) {
            if (!v.on) continue;
            if (v.delay > 0) { --v.delay; continue; }
            if (v.attacking) {
                v.env += v.attackInc;
                if (v.env >= 1.0f) { v.env = 1.0f; v.attacking = false; }
            } else {
                v.env *= v.decayMul;
                if (v.env < 0.0008f) { v.on = false; continue; }
            }
            float s;
            if (v.wave == 0) s = std::sin(kTwoPi * v.phase);
            else if (v.wave == 1) s = 4.0f * std::fabs(v.phase - 0.5f) - 1.0f;
            else {
                const float nz = static_cast<float>(nextNoise() >> 8) * (2.0f / 16777216.0f) - 1.0f;
                v.lp += (nz - v.lp) * 0.35f;
                s = v.lp * 2.0f;
            }
            if (v.partial > 0.0f) s += v.partial * std::sin(kTwoPi * v.phase * v.partialMul);
            v.phase += v.inc;
            if (v.phase >= 1.0f) v.phase -= std::floor(v.phase);
            v.inc *= v.slideMul;
            l += s * v.env * v.gl;
            r += s * v.env * v.gr;
        }

        // Ping-pong echo gives the airy "Wii menu" tail.
        const float dl = delayL_[delayPos_], dr = delayR_[delayPos_];
        delayL_[delayPos_] = l + dr * 0.38f;
        delayR_[delayPos_] = r + dl * 0.38f;
        if (++delayPos_ >= dlen) delayPos_ = 0;
        l += dl * 0.35f;
        r += dr * 0.35f;

        out[2 * n] = std::tanh(l * vol * 1.6f);       // soft clip, never exceeds +-1
        out[2 * n + 1] = std::tanh(r * vol * 1.6f);
    }
}

}  // namespace fruti
