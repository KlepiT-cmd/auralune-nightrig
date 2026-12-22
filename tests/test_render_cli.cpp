// RD-H1: nightrig-render must not report success when the state save fails.
#include "TestFramework.h"
#include "Wav.h"

#include <cstdlib>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;

static int runRender(const std::string& args) {
    const std::string cmd = std::string("\"") + NIGHTRIG_RENDER_EXE + "\" " + args;
#ifdef _WIN32
    return std::system(("\"" + cmd + "\"").c_str()); // cmd.exe strips one outer quote pair
#else
    return std::system(cmd.c_str());
#endif
}

TEST("render cli: failed state save -> non-zero exit, WAV still written; good path -> 0") {
    const fs::path dir = fs::temp_directory_path() / "nightrig_render_cli_test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const fs::path in = dir / "in.wav", out = dir / "out.wav", badState = dir / "missing-dir" / "state.nrpreset", goodState = dir / "state.nrpreset";

    nightrig::tools::WavData wav;
    wav.sampleRate = 48000.0;
    wav.channels.assign(2, std::vector<float>(4800, 0.0f));
    wav.channels[0][0] = wav.channels[1][0] = 0.5f;
    std::string err;
    CHECK_MSG(nightrig::tools::writeWav(in.string(), wav, err), err);

    const int bad = runRender("--in \"" + in.string() + "\" --out \"" + out.string() + "\" --save-state \"" + badState.string() + "\"");
    CHECK_MSG(bad != 0, "exit code " + std::to_string(bad));
    CHECK(fs::exists(out));
    CHECK(!fs::exists(badState));

    fs::remove(out);
    const int good = runRender("--in \"" + in.string() + "\" --out \"" + out.string() + "\" --save-state \"" + goodState.string() + "\"");
    CHECK_MSG(good == 0, "exit code " + std::to_string(good));
    CHECK(fs::exists(out) && fs::exists(goodState));

    const int missingIn = runRender("--state \"" + (dir / "nope.nrpreset").string() + "\" --in \"" + in.string() + "\" --out \"" + out.string() + "\"");
    CHECK_MSG(missingIn != 0, "missing state file exit code " + std::to_string(missingIn));
    fs::remove_all(dir);
}
