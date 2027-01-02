#include "Wav.h"
#include <cstring>
#include <fstream>

namespace nightrig::tools {

static uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24); }
static uint16_t rd16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }

bool readWav(const std::string& path, WavData& out, std::string& error) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { error = "cannot open " + path; return false; }
    std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) != 0 || std::memcmp(d.data() + 8, "WAVE", 4) != 0) {
        error = "not a RIFF/WAVE file"; return false;
    }
    int fmt = 0, chans = 0, bits = 0; uint32_t rate = 0;
    const uint8_t* pcm = nullptr; size_t pcmBytes = 0;
    for (size_t pos = 12; pos + 8 <= d.size();) {
        const uint32_t size = rd32(&d[pos + 4]);
        const uint8_t* body = &d[pos + 8];
        if (pos + 8 + size > d.size()) { error = "truncated chunk"; return false; }
        if (std::memcmp(&d[pos], "fmt ", 4) == 0 && size >= 16) {
            fmt = rd16(body); chans = rd16(body + 2); rate = rd32(body + 4); bits = rd16(body + 14);
            if (fmt == 0xFFFE && size >= 26) fmt = rd16(body + 24); // WAVE_FORMAT_EXTENSIBLE sub-format
        } else if (std::memcmp(&d[pos], "data", 4) == 0) {
            pcm = body; pcmBytes = size;
        }
        pos += 8 + size + (size & 1);
    }
    if (!pcm || chans <= 0) { error = "missing fmt/data chunk"; return false; }
    if (!((fmt == 1 && (bits == 16 || bits == 24 || bits == 32)) || (fmt == 3 && bits == 32))) {
        error = "unsupported sample format"; return false;
    }
    const int bps = bits / 8;
    const size_t frames = pcmBytes / static_cast<size_t>(bps * chans);
    out.sampleRate = rate;
    out.channels.assign(static_cast<size_t>(chans), std::vector<float>(frames));
    for (size_t i = 0; i < frames; ++i)
        for (int c = 0; c < chans; ++c) {
            const uint8_t* p = pcm + (i * static_cast<size_t>(chans) + static_cast<size_t>(c)) * static_cast<size_t>(bps);
            float v = 0.0f;
            if (fmt == 3) std::memcpy(&v, p, 4);
            else if (bits == 16) v = static_cast<float>(static_cast<int16_t>(rd16(p))) / 32768.0f;
            else if (bits == 24) { int32_t s = (p[0] << 8) | (p[1] << 16) | (p[2] << 24); v = static_cast<float>(s >> 8) / 8388608.0f; }
            else v = static_cast<float>(static_cast<int32_t>(rd32(p)) / 2147483648.0);
            out.channels[static_cast<size_t>(c)][i] = v;
        }
    return true;
}

static void w32(std::ofstream& f, uint32_t v) { char b[4] = { char(v), char(v >> 8), char(v >> 16), char(v >> 24) }; f.write(b, 4); }
static void w16(std::ofstream& f, uint16_t v) { char b[2] = { char(v), char(v >> 8) }; f.write(b, 2); }

bool writeWav(const std::string& path, const WavData& data, std::string& error) {
    std::ofstream f(path, std::ios::binary);
    if (!f) { error = "cannot write " + path; return false; }
    const auto chans = static_cast<uint16_t>(data.channels.size());
    const auto frames = static_cast<uint32_t>(data.numFrames());
    const uint32_t dataBytes = frames * chans * 4u;
    f.write("RIFF", 4); w32(f, 36 + dataBytes); f.write("WAVE", 4);
    f.write("fmt ", 4); w32(f, 16); w16(f, 3); w16(f, chans);
    w32(f, static_cast<uint32_t>(data.sampleRate)); w32(f, static_cast<uint32_t>(data.sampleRate) * chans * 4u);
    w16(f, static_cast<uint16_t>(chans * 4)); w16(f, 32);
    f.write("data", 4); w32(f, dataBytes);
    for (uint32_t i = 0; i < frames; ++i)
        for (uint16_t c = 0; c < chans; ++c) f.write(reinterpret_cast<const char*>(&data.channels[c][i]), 4);
    f.close(); // flush and close are checked too (RD-H1)
    if (f.fail()) { error = "write failed: " + path; return false; }
    return true;
}

uint64_t hashAudio(const WavData& data) {
    uint64_t h = 1469598103934665603ull;
    for (const auto& ch : data.channels)
        for (float v : ch) {
            uint8_t b[4]; std::memcpy(b, &v, 4);
            for (uint8_t x : b) { h ^= x; h *= 1099511628211ull; }
        }
    return h;
}

} // namespace nightrig::tools
