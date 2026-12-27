#pragma once
#include <miniaudio.h>
#include <atomic>
#include <cmath>
#include <algorithm>
namespace shift {
/// Procedural machinery, footsteps and impacts. The callback owns all filter state.
class Sound {
    ma_device device{};
    bool ready = false;
    std::atomic<float> danger{}, pan{};
    std::atomic<int> trigger{};
    unsigned rng = 737;
    float hum{}, air{}, beat{}, impact{}, click{}, phase{}, pulse{}, time{};
    float noise() {
        rng = rng * 1664525u + 1013904223u;
        return (float(rng >> 8) / 8388608.f) - 1;
    }
    void render(float* out, unsigned frames) {
        int event = trigger.exchange(0);
        if (event == 1)
            impact = .26f;
        if (event == 2)
            click = .42f;
        if (event == 3)
            impact = .66f;
        float risk = danger.load(), side = pan.load();
        for (unsigned i = 0; i < frames; i++) {
            time += 1.f / 48000;
            phase += .00652f;
            if (phase > 6.283185f)
                phase -= 6.283185f;
            auto n = noise();
            hum += (n - hum) * .012f;
            air += (n - air) * .098f;
            pulse += (.85f + risk * 1.35f) / 48000;
            if (pulse >= 1) {
                pulse -= 1;
                beat = risk * .18f;
            }
            float background = hum * .24f + air * .017f +
                               std::sin(phase) * (.013f + .004f * std::sin(time * .61f));
            float fx = impact * (hum * 2.7f + air * .32f) +
                       click * (air + .13f * std::sin(phase * 20)) + beat * std::sin(phase * 1.35f);
            float hiss = risk * (air * .16f + hum * .4f) * (.7f + .3f * std::sin(time * 4));
            *out++ = std::tanh(background + fx + hiss * (1 - side));
            *out++ = std::tanh(background + fx + hiss * (1 + side));
            impact *= .99952f;
            click *= .998f;
            beat *= .99936f;
        }
    }

  public:
    void start() {
        if (ready)
            return;
        auto config = ma_device_config_init(ma_device_type_playback);
        config.playback.format = ma_format_f32;
        config.playback.channels = 2;
        config.sampleRate = 48000;
        config.pUserData = this;
        config.dataCallback = [](ma_device* device, void* out, const void*, ma_uint32 frames) {
            static_cast<Sound*>(device->pUserData)->render(static_cast<float*>(out), frames);
        };
        if (ma_device_init(nullptr, &config, &device) == MA_SUCCESS) {
            ready = true;
            ma_device_start(&device);
        }
    }
    void cue(int type) { trigger.store(type); }
    void update(float risk, float side) {
        danger.store(risk);
        pan.store(side);
    }
    ~Sound() {
        if (ready)
            ma_device_uninit(&device);
    }
};
} // namespace shift
