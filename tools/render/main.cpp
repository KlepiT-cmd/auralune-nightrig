// nightrig-render: deterministic offline render of any Nightrig module.
//   nightrig-render --module nightrig.eq --in in.wav --out out.wav
//                   [--state preset.nrpreset] [--set b3.on=1 --set b3.gain=6]
//                   [--block 512] [--bpm 110] [--hash] [--list] [--params]
#include <algorithm>
#include "Wav.h"
#include "nightrig/core/Version.h"
#include "nightrig/modules/Registry.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace nightrig;

static int usage() {
    std::puts("nightrig-render " NIGHTRIG_VERSION_STRING "\n"
              "  --module <id>       module id (see --list)\n"
              "  --in <wav> --out <wav>\n"
              "  --state <file>      load a NIGHTRIG-STATE preset\n"
              "  --set id=value      set a parameter (repeatable)\n"
              "  --block <n>         host block size, 1..65536 (default 512)\n"
              "  --bpm <tempo>       host tempo, 0..1000; the song starts at the first sample\n"
              "  --hash              print FNV-1a hash of the output (golden renders)\n"
              "  --list              list modules   --params  list parameters\n"
              "  --save-state <file> write the resulting state");
    return 2;
}

/** The whole text must be a finite number within the limits. */
static bool number(const std::string& text, double lo, double hi, double& out) {
    char* end = nullptr;
    const double v = std::strtod(text.c_str(), &end);
    if (text.empty() || *end != '\0' || !(v >= lo && v <= hi)) return false;
    out = v;
    return true;
}

static int badValue(const std::string& option, const std::string& text) {
    std::fprintf(stderr, "invalid value '%s' for %s\n", text.c_str(), option.c_str());
    return 2;
}

int main(int argc, char** argv) {
    std::string moduleId = "nightrig.eq", in, out, stateFile, saveState;
    std::vector<std::string> sets;
    int block = 512;
    double bpm = 0.0;
    bool hash = false, list = false, listParams = false;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : std::string(); };
        if (a == "--module") moduleId = next();
        else if (a == "--in") in = next();
        else if (a == "--out") out = next();
        else if (a == "--state") stateFile = next();
        else if (a == "--save-state") saveState = next();
        else if (a == "--set") sets.push_back(next());
        else if (a == "--block") {
            const auto text = next(); double v = 0.0;
            if (!number(text, 1.0, 65536.0, v)) return badValue(a, text);
            block = static_cast<int>(v);
        } else if (a == "--bpm") {
            const auto text = next();
            if (!number(text, 0.0, 1000.0, bpm)) return badValue(a, text);
        }
        else if (a == "--hash") hash = true;
        else if (a == "--list") list = true;
        else if (a == "--params") listParams = true;
        else return usage();
    }
    if (list) { for (const auto& m : availableModules()) std::printf("%s\t%s\t%s\tphase %d\n", m.id.c_str(), m.name.c_str(), m.category.c_str(), m.phase); return 0; }

    auto module = createModule(moduleId);
    if (!module) { std::fprintf(stderr, "unknown module '%s'\n", moduleId.c_str()); return 1; }
    auto& p = module->params();
    if (listParams) {
        for (int i = 0; i < p.size(); ++i) {
            const auto& s = p.spec(i);
            std::printf("%-14s #%-4d %-28s [%g .. %g] default %s\n", s.id.c_str(), s.numericId, s.name.c_str(), s.min, s.max, s.toText(s.def).c_str());
        }
        return 0;
    }
    if (!stateFile.empty()) {
        std::ifstream f(stateFile);
        if (!f) { std::fprintf(stderr, "cannot read state file: %s\n", stateFile.c_str()); return 1; }
        std::stringstream ss; ss << f.rdbuf();
        const auto r = module->loadState(ss.str());
        if (!r.ok) { std::fprintf(stderr, "state: %s\n", r.error.c_str()); return 1; }
    }
    for (const auto& s : sets) {
        const auto eq = s.find('=');
        const int idx = eq == std::string::npos ? -1 : p.indexOf(s.substr(0, eq));
        if (idx < 0) { std::fprintf(stderr, "unknown parameter in '%s'\n", s.c_str()); return 1; }
        double v = 0.0;
        if (!number(s.substr(eq + 1), -1e30, 1e30, v)) return badValue("--set " + s.substr(0, eq), s.substr(eq + 1));
        p.set(idx, static_cast<float>(v));
    }
    if (in.empty() || out.empty()) return usage();

    tools::WavData wav; std::string err;
    if (!tools::readWav(in, wav, err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; }
    const int nch = static_cast<int>(wav.channels.size());
    if (!(wav.sampleRate >= 8000.0 && wav.sampleRate <= 768000.0)) { std::fprintf(stderr, "unsupported sample rate: %g Hz\n", wav.sampleRate); return 1; }
    module->prepare(wav.sampleRate, block, nch);

    // Append the latency + tail so nothing is cut, then compensate latency.
    const int latency = module->latencySamples();
    const int tail = static_cast<int>(module->tailSeconds() * wav.sampleRate);
    const int total = wav.numFrames() + latency + tail;
    for (auto& c : wav.channels) c.resize(static_cast<size_t>(total), 0.0f);

    std::vector<float*> ptrs(static_cast<size_t>(nch));
    for (int pos = 0; pos < total; pos += block) {
        const int n = std::min(block, total - pos);
        module->updateNonRealtime(); // deterministic: same call pattern every run
        for (int c = 0; c < nch; ++c) ptrs[static_cast<size_t>(c)] = wav.channels[static_cast<size_t>(c)].data() + pos;
        ProcessContext ctx; ctx.channels = ptrs.data(); ctx.numChannels = nch; ctx.numSamples = n; ctx.offline = true;
        ctx.bpm = bpm; ctx.beat = pos * bpm / (60.0 * wav.sampleRate); ctx.playing = bpm > 0.0;
        module->process(ctx);
    }
    for (auto& c : wav.channels) c.erase(c.begin(), c.begin() + latency);

    if (!tools::writeWav(out, wav, err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; }
    std::printf("wrote %s\n", out.c_str());
    if (!saveState.empty()) {
        // RD-H1: open, write and close are all checked; a failed state save is an error.
        std::ofstream f(saveState, std::ios::binary);
        if (f) { f << module->saveState(); f.close(); }
        if (!f) {
            std::fprintf(stderr, "cannot write state file: %s (the WAV %s was written)\n", saveState.c_str(), out.c_str());
            return 1;
        }
        std::printf("wrote %s\n", saveState.c_str());
    }
    std::printf("rendered %d frames x %d ch @ %.0f Hz, latency %d samples\n", wav.numFrames(), nch, wav.sampleRate, latency);
    if (hash) std::printf("hash %016llx\n", static_cast<unsigned long long>(tools::hashAudio(wav)));
    return 0;
}
