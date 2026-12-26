#pragma once
#include "TestFramework.h"
#include <algorithm>
#include "nightrig/core/Module.h"
#include "nightrig/core/Platform.h"
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace nrtest {

using Buffer = std::vector<std::vector<float>>;

inline Buffer sine(int channels, int frames, double freq, double sr, float amp = 0.5f) {
    Buffer b(static_cast<size_t>(channels), std::vector<float>(static_cast<size_t>(frames)));
    for (int i = 0; i < frames; ++i) {
        const float v = amp * static_cast<float>(std::sin(nightrig::kTwoPi * freq * i / sr));
        for (auto& c : b) c[static_cast<size_t>(i)] = v;
    }
    return b;
}

inline Buffer noise(int channels, int frames, uint32_t seed = 12345u, float amp = 0.25f) {
    Buffer b(static_cast<size_t>(channels), std::vector<float>(static_cast<size_t>(frames)));
    for (auto& c : b)
        for (auto& v : c) { seed = seed * 1664525u + 1013904223u; v = amp * (static_cast<float>(seed >> 8) / 8388608.0f - 1.0f); }
    return b;
}

/** Process a whole buffer through a module in host-sized blocks. */
inline void render(nightrig::Module& m, Buffer& buf, int block, const Buffer* sidechain = nullptr, bool nonRt = true) {
    const int frames = static_cast<int>(buf[0].size());
    std::vector<float*> ptrs(buf.size());
    std::vector<const float*> scp(sidechain ? sidechain->size() : 0);
    for (int pos = 0; pos < frames; pos += block) {
        const int n = std::min(block, frames - pos);
        if (nonRt) m.updateNonRealtime();
        for (size_t c = 0; c < buf.size(); ++c) ptrs[c] = buf[c].data() + pos;
        for (size_t c = 0; c < scp.size(); ++c) scp[c] = (*sidechain)[c].data() + pos;
        nightrig::ProcessContext ctx;
        ctx.channels = ptrs.data(); ctx.numChannels = static_cast<int>(buf.size()); ctx.numSamples = n;
        if (sidechain) { ctx.sidechain = scp.data(); ctx.numSidechainChannels = static_cast<int>(scp.size()); }
        m.process(ctx);
    }
}

inline double rms(const std::vector<float>& v, size_t from = 0, size_t to = 0) {
    if (to == 0 || to > v.size()) to = v.size();
    double s = 0.0;
    for (size_t i = from; i < to; ++i) s += static_cast<double>(v[i]) * v[i];
    return std::sqrt(s / static_cast<double>(std::max<size_t>(1, to - from)));
}

inline double db(double g) { return 20.0 * std::log10(std::max(g, 1e-30)); }

inline void setParam(nightrig::Module& m, const char* id, float v) {
    const int index = m.params().indexOf(id);
    if (index < 0) { fail(__FILE__, __LINE__, std::string("unknown parameter ") + id); return; } // a typo would write outside the store
    m.params().set(index, v);
}

} // namespace nrtest
