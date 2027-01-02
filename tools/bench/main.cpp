// nightrig-bench: CPU cost per module and quality mode (CLAUDE.md §8).
// Prints % of one core needed for real-time at 48 kHz stereo, block 256.
#include "nightrig/acousticfx/NightrigAcousticFx.h"
#include "nightrig/bass/NightrigBass.h"
#include "nightrig/drumfx/NightrigDrumFx.h"
#include "nightrig/keysfx/NightrigKeysFx.h"
#include "nightrig/modules/Registry.h"
#include "nightrig/vocalfx/NightrigVocalFx.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace nightrig;

// Amp: every head on its last (highest-gain) channel, cabinet and room on.
static int benchAmp(bool pedals) {
    const double sr = 48000.0; const int block = 256, seconds = 4, total = static_cast<int>(sr) * seconds;
    std::printf("module nightrig.amp%s, %d s @ 48 kHz, block %d\n%-28s %-8s %10s %10s\n", pedals ? " + all pedals" : "", seconds, block, "head", "quality", "CPU %", "latency");
    const char* qn[] = { "Eco", "Normal", "Ultra" };
    const int heads = static_cast<int>(createModule("nightrig.amp")->params().spec(createModule("nightrig.amp")->params().indexOf("amp.head")).choices.size());
    for (int h = 0; h < heads; ++h)
        for (int q = 0; q < 3; ++q) {
            auto m = createModule("nightrig.amp");
            auto& p = m->params();
            p.set(p.indexOf("amp.head"), static_cast<float>(h)); p.set(p.indexOf("amp.mode"), 2); p.set(p.indexOf("quality"), static_cast<float>(q));
            if (pedals) for (const char* s : { "comp.on", "wah.on", "drive.on", "mod.on", "delay.on", "reverb.on" }) p.set(p.indexOf(s), 1);
            m->prepare(sr, block, 2);
            std::vector<float> l(static_cast<size_t>(block)), r(l);
            float* ch[2] = { l.data(), r.data() };
            uint32_t seed = 1;
            const auto t0 = std::chrono::steady_clock::now();
            for (int pos = 0; pos < total; pos += block) {
                for (auto& v : l) { seed = seed * 1664525u + 1013904223u; v = static_cast<float>(seed >> 9) / 8388608.0f - 0.5f; }
                r = l;
                ProcessContext ctx; ctx.channels = ch; ctx.numChannels = 2; ctx.numSamples = block;
                m->process(ctx);
            }
            const double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            std::printf("%-28s %-8s %9.2f%% %6d smp\n", p.spec(p.indexOf("amp.head")).choices[static_cast<size_t>(h)].c_str(), qn[q], 100.0 * el / seconds, m->latencySamples());
        }
    return 0;
}

// Keys FX: every keyboard with its own starting sound, then with all effects on.
static int benchKeys() {
    const double sr = 48000.0; const int block = 256, seconds = 4, total = static_cast<int>(sr) * seconds;
    std::printf("module nightrig.keysfx, %d s @ 48 kHz, block %d\n%-24s %-8s %10s %10s\n", seconds, block, "keyboard", "quality", "CPU %", "latency");
    const char* qn[] = { "Eco", "Normal", "Ultra" };
    for (int k = 0; k <= keysfx::kNumKeyboards; ++k)
        for (int q = 0; q < 3; ++q) {
            keysfx::NightrigKeysFx m;
            auto& p = m.params();
            const bool all = k == keysfx::kNumKeyboards;
            for (const auto& [id, v] : keysfx::NightrigKeysFx::starterSettings(all ? 0 : k)) p.set(p.indexOf(id), v);
            if (all) for (const char* s : { "comp.on", "wah.on", "drive.on", "mod.on", "rotary.on", "delay.on", "reverb.on", "layer.on", "lofi.on", "chop.on" }) p.set(p.indexOf(s), 1);
            p.set(p.indexOf("quality"), static_cast<float>(q));
            m.prepare(sr, block, 2);
            std::vector<float> l(static_cast<size_t>(block)), r(l);
            float* ch[2] = { l.data(), r.data() };
            uint32_t seed = 1;
            const auto t0 = std::chrono::steady_clock::now();
            for (int pos = 0; pos < total; pos += block) {
                for (auto& v : l) { seed = seed * 1664525u + 1013904223u; v = static_cast<float>(seed >> 9) / 8388608.0f - 0.5f; }
                r = l;
                ProcessContext ctx; ctx.channels = ch; ctx.numChannels = 2; ctx.numSamples = block;
                m.process(ctx);
            }
            const double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            std::printf("%-24s %-8s %9.2f%% %6d smp\n", all ? "Grand Piano, all effects" : keysfx::keyboards()[static_cast<size_t>(k)].name, qn[q], 100.0 * el / seconds, m.latencySamples());
        }
    return 0;
}

// Drum FX: every kind of drum with its own starting sound, then with all effects on.
static int benchDrums() {
    const double sr = 48000.0; const int block = 256, seconds = 4, total = static_cast<int>(sr) * seconds;
    std::printf("module nightrig.drumfx, %d s @ 48 kHz, block %d\n%-24s %-8s %10s %10s\n", seconds, block, "drum", "quality", "CPU %", "latency");
    const char* qn[] = { "Eco", "Normal", "Ultra" };
    for (int k = 0; k <= drumfx::kNumDrums; ++k)
        for (int q = 0; q < 3; ++q) {
            drumfx::NightrigDrumFx m;
            auto& p = m.params();
            const bool all = k == drumfx::kNumDrums;
            for (const auto& [id, v] : drumfx::NightrigDrumFx::starterSettings(all ? 0 : k)) p.set(p.indexOf(id), v);
            if (all) for (const char* s : { "gate.on", "comp.on", "drive.on", "mod.on", "delay.on", "reverb.on", "layer.on", "lofi.on", "chop.on" }) p.set(p.indexOf(s), 1);
            p.set(p.indexOf("quality"), static_cast<float>(q));
            m.prepare(sr, block, 2);
            std::vector<float> l(static_cast<size_t>(block)), r(l);
            float* ch[2] = { l.data(), r.data() };
            uint32_t seed = 1;
            const auto t0 = std::chrono::steady_clock::now();
            for (int pos = 0; pos < total; pos += block) {
                for (auto& v : l) { seed = seed * 1664525u + 1013904223u; v = static_cast<float>(seed >> 9) / 8388608.0f - 0.5f; }
                r = l;
                ProcessContext ctx; ctx.channels = ch; ctx.numChannels = 2; ctx.numSamples = block;
                m.process(ctx);
            }
            const double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            std::printf("%-24s %-8s %9.2f%% %6d smp\n", all ? "Full Kit, all effects" : drumfx::drums()[static_cast<size_t>(k)].name, qn[q], 100.0 * el / seconds, m.latencySamples());
        }
    return 0;
}

// Vocal FX: every kind of voice with its own starting sound, then with all effects on.
static int benchVocals() {
    const double sr = 48000.0; const int block = 256, seconds = 4, total = static_cast<int>(sr) * seconds;
    std::printf("module nightrig.vocalfx, %d s @ 48 kHz, block %d\n%-24s %-8s %10s %10s\n", seconds, block, "voice", "quality", "CPU %", "latency");
    const char* qn[] = { "Eco", "Normal", "Ultra" };
    for (int k = 0; k <= vocalfx::kNumVoices; ++k)
        for (int q = 0; q < 3; ++q) {
            vocalfx::NightrigVocalFx m;
            auto& p = m.params();
            const bool all = k == vocalfx::kNumVoices;
            for (const auto& [id, v] : vocalfx::NightrigVocalFx::starterSettings(all ? 0 : k)) p.set(p.indexOf(id), v);
            if (all) for (const char* s : { "clean.on", "tune.on", "comp.on", "drive.on", "harmony.on", "robot.on", "double.on", "speaker.on", "chop.on", "mod.on", "delay.on", "reverb.on" }) p.set(p.indexOf(s), 1);
            p.set(p.indexOf("quality"), static_cast<float>(q));
            m.prepare(sr, block, 2);
            std::vector<float> l(static_cast<size_t>(block)), r(l);
            float* ch[2] = { l.data(), r.data() };
            uint32_t seed = 1; float phase = 0.0f;
            const auto t0 = std::chrono::steady_clock::now();
            for (int pos = 0; pos < total; pos += block) {
                for (auto& v : l) { // a buzz with a pitch, so that tuning and harmonies have work to do
                    phase += 180.0f / 48000.0f; phase -= std::floor(phase);
                    seed = seed * 1664525u + 1013904223u; v = 0.5f * (phase - 0.5f) + 0.02f * (static_cast<float>(seed >> 9) / 8388608.0f - 0.5f);
                }
                r = l;
                ProcessContext ctx; ctx.channels = ch; ctx.numChannels = 2; ctx.numSamples = block;
                m.process(ctx);
            }
            const double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            std::printf("%-24s %-8s %9.2f%% %6d smp\n", all ? "Lead Vocal, all effects" : vocalfx::voices()[static_cast<size_t>(k)].name, qn[q], 100.0 * el / seconds, m.latencySamples());
        }
    return 0;
}

// Acoustic FX: every instrument with its own starting sound, then with all effects on.
static int benchAcoustic() {
    const double sr = 48000.0; const int block = 256, seconds = 4, total = static_cast<int>(sr) * seconds;
    std::printf("module nightrig.acousticfx, %d s @ 48 kHz, block %d\n%-24s %-8s %10s %10s\n", seconds, block, "instrument", "quality", "CPU %", "latency");
    const char* qn[] = { "Eco", "Normal", "Ultra" };
    for (int k = 0; k <= acousticfx::kNumInstruments; ++k)
        for (int q = 0; q < 3; ++q) {
            acousticfx::NightrigAcousticFx m;
            auto& p = m.params();
            const bool all = k == acousticfx::kNumInstruments;
            for (const auto& [id, v] : acousticfx::NightrigAcousticFx::starterSettings(all ? 0 : k)) p.set(p.indexOf(id), v);
            if (all) for (const char* s : { "comp.on", "swell.on", "body.on", "mute.on", "drive.on", "harmony.on", "strings.on", "ensemble.on", "mod.on", "delay.on", "reverb.on" }) p.set(p.indexOf(s), 1);
            p.set(p.indexOf("quality"), static_cast<float>(q));
            m.prepare(sr, block, 2);
            std::vector<float> l(static_cast<size_t>(block)), r(l);
            float* ch[2] = { l.data(), r.data() };
            uint32_t seed = 1;
            const auto t0 = std::chrono::steady_clock::now();
            for (int pos = 0; pos < total; pos += block) {
                for (auto& v : l) { seed = seed * 1664525u + 1013904223u; v = static_cast<float>(seed >> 9) / 8388608.0f - 0.5f; }
                r = l;
                ProcessContext ctx; ctx.channels = ch; ctx.numChannels = 2; ctx.numSamples = block;
                m.process(ctx);
            }
            const double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            std::printf("%-24s %-8s %9.2f%% %6d smp\n", all ? "Steel Guitar, all effects" : acousticfx::instruments()[static_cast<size_t>(k)].name, qn[q], 100.0 * el / seconds, m.latencySamples());
        }
    return 0;
}

// Bass: every head at its default panel, then with all effects on.
static int benchBass() {
    const double sr = 48000.0; const int block = 256, seconds = 4, total = static_cast<int>(sr) * seconds;
    std::printf("module nightrig.bass, %d s @ 48 kHz, block %d\n%-24s %-8s %10s %10s\n", seconds, block, "head", "quality", "CPU %", "latency");
    const char* qn[] = { "Eco", "Normal", "Ultra" };
    for (int k = 0; k <= bass::kNumHeads; ++k)
        for (int q = 0; q < 3; ++q) {
            bass::NightrigBass m;
            auto& p = m.params();
            const bool all = k == bass::kNumHeads;
            p.set(p.indexOf("amp.head"), static_cast<float>(all ? 2 : k));
            p.set(p.indexOf("cab.room"), 3);
            if (all) for (const char* s : { "comp.on", "oct.on", "synth.on", "filter.on", "drive.on", "chop.on", "mod.on", "delay.on", "reverb.on" }) p.set(p.indexOf(s), 1);
            p.set(p.indexOf("quality"), static_cast<float>(q));
            m.prepare(sr, block, 2);
            std::vector<float> l(static_cast<size_t>(block)), r(l);
            float* ch[2] = { l.data(), r.data() };
            uint32_t seed = 1;
            const auto t0 = std::chrono::steady_clock::now();
            for (int pos = 0; pos < total; pos += block) {
                for (auto& v : l) { seed = seed * 1664525u + 1013904223u; v = static_cast<float>(seed >> 9) / 8388608.0f - 0.5f; }
                r = l;
                ProcessContext ctx; ctx.channels = ch; ctx.numChannels = 2; ctx.numSamples = block;
                m.process(ctx);
            }
            const double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            std::printf("%-24s %-8s %9.2f%% %6d smp\n", all ? "Tube Stack, all effects" : bass::headModels()[static_cast<size_t>(k)].archetype, qn[q], 100.0 * el / seconds, m.latencySamples());
        }
    return 0;
}

int main(int argc, char** argv) {
    const std::string id = argc > 1 ? argv[1] : "nightrig.eq";
    if (id == "nightrig.amp") return benchAmp(argc > 2 && std::string(argv[2]) == "pedals"); // nightrig-bench nightrig.amp pedals
    if (id == "nightrig.keysfx") return benchKeys();
    if (id == "nightrig.drumfx") return benchDrums();
    if (id == "nightrig.bass") return benchBass();
    if (id == "nightrig.vocalfx") return benchVocals();
    if (id == "nightrig.acousticfx") return benchAcoustic();
    const double sr = 48000.0; const int block = 256, seconds = 10, total = static_cast<int>(sr) * seconds;
    std::printf("module %s, %d s stereo @ 48 kHz, block %d, all bands on\n", id.c_str(), seconds, block);
    std::printf("%-10s %-8s %10s %10s\n", "phase", "quality", "CPU %", "latency");
    const char* qn[] = { "Eco", "Normal", "Ultra" };
    for (int phase = 0; phase < 2; ++phase)
        for (int q = 0; q < 3; ++q) {
            auto m = createModule(id);
            if (!m) { std::fprintf(stderr, "unknown module\n"); return 1; }
            auto& p = m->params();
            for (int b = 1; b <= 8; ++b) { p.set(p.indexOf("b" + std::to_string(b) + ".on"), 1); p.set(p.indexOf("b" + std::to_string(b) + ".gain"), 3); }
            p.set(p.indexOf("b4.dyn"), 1);
            p.set(p.indexOf("eq.phase"), static_cast<float>(phase)); p.set(p.indexOf("quality"), static_cast<float>(q));
            m->prepare(sr, block, 2);
            std::vector<float> l(static_cast<size_t>(block)), r(static_cast<size_t>(block));
            uint32_t seed = 1;
            float* ch[2] = { l.data(), r.data() };
            const auto t0 = std::chrono::steady_clock::now();
            for (int pos = 0; pos < total; pos += block) {
                for (int i = 0; i < block; ++i) { seed = seed * 1664525u + 1013904223u; l[static_cast<size_t>(i)] = r[static_cast<size_t>(i)] = static_cast<float>(seed >> 9) / 8388608.0f - 0.5f; }
                ProcessContext ctx; ctx.channels = ch; ctx.numChannels = 2; ctx.numSamples = block;
                m->process(ctx);
            }
            const double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            std::printf("%-10s %-8s %9.2f%% %8d smp\n", phase ? "linear" : "minimum", qn[q], 100.0 * el / seconds, m->latencySamples());
        }
    return 0;
}
