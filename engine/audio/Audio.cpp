#include "audio/Audio.hpp"
#include <miniaudio.h>
#include <iostream>
namespace nx {
namespace {
struct Mixer final : Audio {
    ma_engine engine{};
    ma_sound_group bus{};
    std::map<Id, ma_sound> sounds;
    bool ready{}, group{}, filtered{};
    ma_lpf_node filter{};
    ma_delay_node taps[3]{};
    int tapCount{};
    bool offline{};
    bool mix(float* out, unsigned frames) override {
        if (!offline || sounds.empty())
            return false;
        ma_uint64 got{};
        return ma_engine_read_pcm_frames(&engine, out, frames, &got) == MA_SUCCESS && got == frames;
    }
    bool init(const Scene& scene, bool silent) {
        offline = silent;
        auto config = ma_engine_config_init();
        if (offline) {
            config.noDevice = MA_TRUE;
            config.channels = 2;
            config.sampleRate = 48000;
        }
        if (ma_engine_init(&config, &engine) != MA_SUCCESS)
            return false;
        ready = true;
        if (ma_sound_group_init(&engine, 0, nullptr, &bus) != MA_SUCCESS)
            return false;
        group = true;
        ma_sound_group_set_spatialization_enabled(&bus, MA_FALSE);
        auto graph = ma_engine_get_node_graph(&engine);
        auto channels = ma_engine_get_channels(&engine);
        auto rate = ma_engine_get_sample_rate(&engine);
        auto endpoint = ma_engine_get_endpoint(&engine);
        if (scene.cutoff < 19999.f) {
            auto cfg =
                ma_lpf_node_config_init(channels, rate, clamp(scene.cutoff, 40.f, .45f * rate), 2);
            if (ma_lpf_node_init(graph, &cfg, nullptr, &filter) == MA_SUCCESS) {
                filtered = true;
                ma_node_attach_output_bus(&filter, 0, endpoint, 0);
                endpoint = &filter;
            }
        }
        // Cascaded feedback delays approximate early room reflections.
        if (scene.reverb > 0)
            for (float seconds : {.029f, .037f, .043f}) {
                auto cfg =
                    ma_delay_node_config_init(channels, rate, ma_uint32(seconds * rate), .54f);
                auto* delay = &taps[tapCount];
                if (ma_delay_node_init(graph, &cfg, nullptr, delay) != MA_SUCCESS)
                    break;
                ++tapCount;
                ma_delay_node_set_dry(delay, 1.f);
                ma_delay_node_set_wet(delay, clamp(scene.reverb, 0.f, 1.f) * .26f);
                ma_node_attach_output_bus(delay, 0, endpoint, 0);
                endpoint = delay;
            }
        ma_node_attach_output_bus(&bus, 0, endpoint, 0);
        for (auto& [id, n] : scene.nodes)
            if (!n.sound.empty()) {
                auto& s = sounds[id];
                if (ma_sound_init_from_file(&engine, n.sound.c_str(), MA_SOUND_FLAG_STREAM, &bus,
                                            nullptr, &s) != MA_SUCCESS) {
                    sounds.erase(id);
                    std::cerr << "Audio load failed: " << n.sound << '\n';
                    continue;
                }
                ma_sound_set_looping(&s, n.loop);
                ma_sound_set_attenuation_model(&s, ma_attenuation_model_inverse);
                ma_sound_set_doppler_factor(&s, 1);
            }
        update(scene, View{});
        for (auto& [id, s] : sounds)
            ma_sound_start(&s);
        return true;
    }
    void pause(bool paused) override {
        if (paused)
            ma_engine_stop(&engine);
        else
            ma_engine_start(&engine);
    }
    void update(const Scene& scene, const View& view) override {
        auto dir = normalize(view.target - view.eye);
        ma_engine_listener_set_position(&engine, 0, view.eye.x, view.eye.y, view.eye.z);
        ma_engine_listener_set_direction(&engine, 0, dir.x, dir.y, dir.z);
        ma_sound_group_set_volume(&bus, scene.master);
        for (auto& [id, s] : sounds) {
            auto& n = scene.nodes.at(id);
            vec3 p = scene.matrix(id)[3], v = n.velocity;
            ma_sound_set_volume(&s, n.volume);
            ma_sound_set_position(&s, p.x, p.y, p.z);
            ma_sound_set_velocity(&s, v.x, v.y, v.z);
        }
    }
    ~Mixer() {
        for (auto& [id, s] : sounds)
            ma_sound_uninit(&s);
        if (group)
            ma_sound_group_uninit(&bus);
        while (tapCount)
            ma_delay_node_uninit(&taps[--tapCount], nullptr);
        if (filtered)
            ma_lpf_node_uninit(&filter, nullptr);
        if (ready)
            ma_engine_uninit(&engine);
    }
};
} // namespace
std::unique_ptr<Audio> Audio::create(const Scene& scene, bool offline) {
    if (std::ranges::none_of(scene.nodes, [](auto& pair) { return !pair.second.sound.empty(); }))
        return {};
    auto mixer = std::make_unique<Mixer>();
    if (!mixer->init(scene, offline))
        return {};
    return mixer;
}
} // namespace nx
