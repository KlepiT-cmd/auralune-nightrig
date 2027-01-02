// Verifies CLAUDE.md §6: the audio thread never allocates.
#include "TestFramework.h"
#include "TestUtil.h"
#include "nightrig/acousticfx/NightrigAcousticFx.h"
#include "nightrig/amp/NightrigAmp.h"
#include "nightrig/bass/NightrigBass.h"
#include "nightrig/drumfx/NightrigDrumFx.h"
#include "nightrig/eq/NightrigEq.h"
#include "nightrig/keysfx/NightrigKeysFx.h"
#include "nightrig/vocalfx/NightrigVocalFx.h"

#include <atomic>
#include <cstdlib>
#include <new>

static std::atomic<bool> gTrack{ false };
static std::atomic<int> gAllocs{ 0 };

void* operator new(std::size_t n) {
    if (gTrack.load(std::memory_order_relaxed)) gAllocs.fetch_add(1);
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

using namespace nightrig;
using namespace nrtest;

TEST("realtime: process() performs zero heap allocations (all modes)") {
    for (int phase : { 0, 1 }) {
        eq::NightrigEq m;
        for (int b = 1; b <= 8; ++b) setParam(m, ("b" + std::to_string(b) + ".on").c_str(), 1);
        setParam(m, "b4.dyn", 1); setParam(m, "match", 1); setParam(m, "eq.phase", static_cast<float>(phase));
        m.prepare(48000.0, 512, 2);
        auto buf = noise(2, 512 * 100);
        float* ptrs[2] = {};
        const int gainIdx = m.params().indexOf("b4.gain"), typeIdx = m.params().indexOf("b2.type"), qIdx = m.params().indexOf("quality");
        gAllocs = 0; gTrack = true;
        for (int pos = 0; pos < 512 * 100; pos += 512) {
            if (pos == 512 * 50) { // parameter automation during playback
                m.params().set(gainIdx, 7.0f); m.params().set(typeIdx, 0.0f); m.params().set(qIdx, 0.0f);
            }
            ptrs[0] = buf[0].data() + pos; ptrs[1] = buf[1].data() + pos;
            ProcessContext ctx; ctx.channels = ptrs; ctx.numChannels = 2; ctx.numSamples = 512;
            m.process(ctx);
        }
        gTrack = false;
        CHECK_MSG(gAllocs.load() == 0, "allocations: " + std::to_string(gAllocs.load()));
    }
}

TEST("realtime: amp process() never allocates, including head, quality and cabinet changes") {
    amp::NightrigAmp m;
    m.prepare(48000.0, 512, 2);
    auto buf = noise(2, 512 * 64);
    const int head = m.params().indexOf("amp.head"), mode = m.params().indexOf("amp.mode"), quality = m.params().indexOf("quality"),
              treble = m.params().indexOf("amp.treble"), cab = m.params().indexOf("cab.type");
    const int pedals[] = { m.params().indexOf("comp.on"), m.params().indexOf("wah.on"), m.params().indexOf("drive.on"), m.params().indexOf("mod.on"),
                           m.params().indexOf("delay.on"), m.params().indexOf("reverb.on") };
    const int types[] = { m.params().indexOf("drive.type"), m.params().indexOf("mod.type"), m.params().indexOf("reverb.type") };
    gAllocs = 0;
    for (int b = 0; b < 64; ++b) {
        if (b % 8 == 0) {
            m.params().set(head, static_cast<float>(b / 8)); m.params().set(mode, static_cast<float>(b / 8 % 3));
            m.params().set(quality, static_cast<float>(b / 8 % 3)); m.params().set(treble, static_cast<float>(b / 8)); m.params().set(cab, static_cast<float>(b / 8));
            for (int p : pedals) m.params().set(p, b / 8 % 3 != 2 ? 1.0f : 0.0f);
            for (int t : types) m.params().set(t, static_cast<float>(b / 8 % 4));
            m.updateNonRealtime(); // designing the IR may allocate; it runs on the worker thread
        }
        float* ptrs[2] = { buf[0].data() + 512 * b, buf[1].data() + 512 * b };
        ProcessContext ctx; ctx.channels = ptrs; ctx.numChannels = 2; ctx.numSamples = 512;
        gTrack = true;
        m.process(ctx);
        gTrack = false;
    }
    CHECK_MSG(gAllocs.load() == 0, "allocations: " + std::to_string(gAllocs.load()));
}

TEST("realtime: keys fx process() never allocates, including keyboard, quality and effect changes") {
    keysfx::NightrigKeysFx m;
    m.prepare(48000.0, 512, 2);
    auto buf = noise(2, 512 * 64);
    auto& p = m.params();
    gAllocs = 0;
    for (int b = 0; b < 64; ++b) {
        if (b % 4 == 0) {
            const int k = b / 4;
            for (int i = 0; i < p.size(); ++i) {
                const auto& s = p.spec(i);
                if (s.id == "bypass") continue;
                if (s.kind == ParamKind::Bool) p.set(i, k % 3 != 2 ? 1.0f : 0.0f);
                if (s.kind == ParamKind::Choice) p.set(i, static_cast<float>(k % static_cast<int>(s.choices.size())));
            }
            p.set(p.indexOf("voice.strings"), static_cast<float>(k % 4) * 3.0f);
        }
        float* ptrs[2] = { buf[0].data() + 512 * b, buf[1].data() + 512 * b };
        ProcessContext ctx; ctx.channels = ptrs; ctx.numChannels = 2; ctx.numSamples = 512;
        gTrack = true;
        m.process(ctx);
        gTrack = false;
    }
    CHECK_MSG(gAllocs.load() == 0, "allocations: " + std::to_string(gAllocs.load()));
}

TEST("realtime: drum fx process() never allocates, including drum, quality and effect changes") {
    drumfx::NightrigDrumFx m;
    m.prepare(48000.0, 512, 2);
    auto buf = noise(2, 512 * 64);
    auto& p = m.params();
    gAllocs = 0;
    for (int b = 0; b < 64; ++b) {
        if (b % 4 == 0) {
            const int k = b / 4;
            for (int i = 0; i < p.size(); ++i) {
                const auto& s = p.spec(i);
                if (s.id == "bypass") continue;
                if (s.kind == ParamKind::Bool) p.set(i, k % 3 != 2 ? 1.0f : 0.0f);
                if (s.kind == ParamKind::Choice) p.set(i, static_cast<float>(k % static_cast<int>(s.choices.size())));
            }
        }
        float* ptrs[2] = { buf[0].data() + 512 * b, buf[1].data() + 512 * b };
        ProcessContext ctx; ctx.channels = ptrs; ctx.numChannels = 2; ctx.numSamples = 512;
        gTrack = true;
        m.process(ctx);
        gTrack = false;
    }
    CHECK_MSG(gAllocs.load() == 0, "allocations: " + std::to_string(gAllocs.load()));
}

TEST("realtime: acoustic fx process() never allocates, including instrument, quality and effect changes") {
    acousticfx::NightrigAcousticFx m;
    m.prepare(48000.0, 512, 2);
    auto buf = noise(2, 512 * 64);
    auto& p = m.params();
    gAllocs = 0;
    for (int b = 0; b < 64; ++b) {
        if (b % 4 == 0) {
            const int k = b / 4;
            for (int i = 0; i < p.size(); ++i) {
                const auto& s = p.spec(i);
                if (s.id == "bypass") continue;
                if (s.kind == ParamKind::Bool) p.set(i, k % 3 != 2 ? 1.0f : 0.0f);
                if (s.kind == ParamKind::Choice) p.set(i, static_cast<float>(k % static_cast<int>(s.choices.size())));
            }
        }
        float* ptrs[2] = { buf[0].data() + 512 * b, buf[1].data() + 512 * b };
        ProcessContext ctx; ctx.channels = ptrs; ctx.numChannels = 2; ctx.numSamples = 512;
        gTrack = true;
        m.process(ctx);
        gTrack = false;
    }
    CHECK_MSG(gAllocs.load() == 0, "allocations: " + std::to_string(gAllocs.load()));
}

TEST("realtime: bass process() never allocates, including head, quality and effect changes") {
    bass::NightrigBass m;
    m.prepare(48000.0, 512, 2);
    auto buf = noise(2, 512 * 64);
    auto& p = m.params();
    gAllocs = 0;
    for (int b = 0; b < 64; ++b) {
        if (b % 4 == 0) {
            const int k = b / 4;
            for (int i = 0; i < p.size(); ++i) {
                const auto& s = p.spec(i);
                if (s.id == "bypass") continue;
                if (s.kind == ParamKind::Bool) p.set(i, k % 3 != 2 ? 1.0f : 0.0f);
                if (s.kind == ParamKind::Choice) p.set(i, static_cast<float>(k % static_cast<int>(s.choices.size())));
            }
        }
        if (b % 4 == 0) m.updateNonRealtime(); // designing the IR may allocate; it runs on the worker thread
        float* ptrs[2] = { buf[0].data() + 512 * b, buf[1].data() + 512 * b };
        ProcessContext ctx; ctx.channels = ptrs; ctx.numChannels = 2; ctx.numSamples = 512;
        gTrack = true;
        m.process(ctx);
        gTrack = false;
    }
    CHECK_MSG(gAllocs.load() == 0, "allocations: " + std::to_string(gAllocs.load()));
}

TEST("realtime: vocal fx process() never allocates, including voice, quality and effect changes") {
    vocalfx::NightrigVocalFx m;
    m.prepare(48000.0, 512, 2);
    auto buf = noise(2, 512 * 64);
    auto& p = m.params();
    gAllocs = 0;
    for (int b = 0; b < 64; ++b) {
        if (b % 4 == 0) {
            const int k = b / 4;
            for (int i = 0; i < p.size(); ++i) {
                const auto& s = p.spec(i);
                if (s.id == "bypass") continue;
                if (s.kind == ParamKind::Bool) p.set(i, k % 3 != 2 ? 1.0f : 0.0f);
                if (s.kind == ParamKind::Choice) p.set(i, static_cast<float>(k % static_cast<int>(s.choices.size())));
            }
        }
        float* ptrs[2] = { buf[0].data() + 512 * b, buf[1].data() + 512 * b };
        ProcessContext ctx; ctx.channels = ptrs; ctx.numChannels = 2; ctx.numSamples = 512;
        gTrack = true;
        m.process(ctx);
        gTrack = false;
    }
    CHECK_MSG(gAllocs.load() == 0, "allocations: " + std::to_string(gAllocs.load()));
}
