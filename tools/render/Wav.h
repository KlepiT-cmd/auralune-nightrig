// Minimal RIFF/WAVE reader/writer for offline renders and golden tests.
// Supports PCM 16/24/32-bit and IEEE float 32-bit. Not for the audio thread.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace nightrig::tools {

struct WavData {
    double sampleRate = 48000.0;
    std::vector<std::vector<float>> channels;
    int numFrames() const { return channels.empty() ? 0 : static_cast<int>(channels[0].size()); }
};

bool readWav(const std::string& path, WavData& out, std::string& error);
bool writeWav(const std::string& path, const WavData& data, std::string& error); // 32-bit float

/** FNV-1a 64-bit over the raw float bytes: used for bit-exact golden renders. */
uint64_t hashAudio(const WavData& data);

} // namespace nightrig::tools
