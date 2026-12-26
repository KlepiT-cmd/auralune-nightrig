#include "nightrig_native.h"
#include "nightrig/amp/NightrigAmp.h"
#include "nightrig/core/Version.h"
#include "nightrig/drumfx/NightrigDrumFx.h"
#include "nightrig/eq/NightrigEq.h"
#include "nightrig/modules/Registry.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

struct nr_instance {
    nightrig::ModulePtr module;
    std::vector<float> spectrum;
    double bpm = 0.0, beat = 0.0;  // audio thread
    bool playing = false, offline = false;
    std::mutex background; // nr_prepare and nr_update_nonrealtime use the same memory; never taken in nr_process
    bool prepared = false; // guarded by background
};

using namespace nightrig;

extern "C" {

int nr_abi_version(void) { return NR_ABI_VERSION; }
const char* nr_version_string(void) { return NIGHTRIG_VERSION_STRING; }

int nr_module_count(void) { return static_cast<int>(availableModules().size()); }
const char* nr_module_id(int i) {
    const auto& m = availableModules();
    return (i >= 0 && i < static_cast<int>(m.size())) ? m[static_cast<size_t>(i)].id.c_str() : nullptr;
}
const char* nr_module_name(int i) {
    const auto& m = availableModules();
    return (i >= 0 && i < static_cast<int>(m.size())) ? m[static_cast<size_t>(i)].name.c_str() : nullptr;
}

nr_instance* nr_create(const char* id) {
    if (!id) return nullptr;
    try {
        auto m = createModule(id);
        if (!m) return nullptr;
        auto* inst = new nr_instance;
        inst->module = std::move(m);
        return inst;
    } catch (...) { return nullptr; }
}

void nr_destroy(nr_instance* inst) { delete inst; }

int nr_prepare(nr_instance* inst, double sr, int maxBlock, int numChannels) {
    if (!inst || !(sr >= 8000.0 && sr <= 768000.0) || maxBlock <= 0 || maxBlock > 65536 || numChannels <= 0) return 0; // also rejects NaN
    try { const std::lock_guard<std::mutex> lock(inst->background); inst->module->prepare(sr, maxBlock, numChannels); inst->prepared = true; return 1; } catch (...) { return 0; }
}

void nr_reset(nr_instance* inst) { if (inst) inst->module->reset(); }

void nr_process(nr_instance* inst, float* const* ch, int nch, int n, const float* const* sc, int nsc) {
    if (!inst || !ch || nch <= 0 || n <= 0) return;
    ProcessContext ctx;
    ctx.channels = ch; ctx.numChannels = nch; ctx.numSamples = n;
    ctx.bpm = inst->bpm; ctx.beat = inst->beat; ctx.playing = inst->playing; ctx.offline = inst->offline;
    ctx.sidechain = sc; ctx.numSidechainChannels = sc ? nsc : 0;
    inst->module->process(ctx);
}

int nr_update_nonrealtime(nr_instance* inst) {
    if (!inst) return 0;
    try { const std::lock_guard<std::mutex> lock(inst->background); return inst->prepared && inst->module->updateNonRealtime() ? 1 : 0; } catch (...) { return 0; }
}
int nr_latency_samples(const nr_instance* inst) { return inst ? inst->module->latencySamples() : 0; }
double nr_tail_seconds(const nr_instance* inst) { return inst ? inst->module->tailSeconds() : 0.0; }
int nr_supports_sidechain(const nr_instance* inst) { return inst && inst->module->supportsSidechain() ? 1 : 0; }

int nr_param_count(const nr_instance* inst) { return inst ? inst->module->params().size() : 0; }

int nr_param_info_get(const nr_instance* inst, int i, nr_param_info* out) {
    if (!inst || !out || i < 0 || i >= inst->module->params().size()) return 0;
    const auto& s = inst->module->params().spec(i);
    out->id = s.id.c_str(); out->numeric_id = s.numericId; out->name = s.name.c_str(); out->unit = s.unit.c_str();
    out->kind = static_cast<nr_param_kind>(s.kind);
    out->min_value = s.min; out->max_value = s.max; out->default_value = s.def;
    out->num_choices = static_cast<int>(s.choices.size()); out->log_scale = s.logScale ? 1 : 0;
    return 1;
}

const char* nr_param_choice(const nr_instance* inst, int i, int c) {
    if (!inst || i < 0 || i >= inst->module->params().size()) return nullptr;
    const auto& ch = inst->module->params().spec(i).choices;
    return (c >= 0 && c < static_cast<int>(ch.size())) ? ch[static_cast<size_t>(c)].c_str() : nullptr;
}

int nr_param_index(const nr_instance* inst, const char* id) { return (inst && id) ? inst->module->params().indexOf(id) : -1; }
float nr_param_get(const nr_instance* inst, int i) {
    return (inst && i >= 0 && i < inst->module->params().size()) ? inst->module->params().get(i) : 0.0f;
}
void nr_param_set(nr_instance* inst, int i, float v) {
    if (inst && i >= 0 && i < inst->module->params().size()) inst->module->params().set(i, v);
}

size_t nr_state_save(const nr_instance* inst, char* buf, size_t cap) {
    if (!inst) return 0;
    const std::string s = inst->module->saveState();
    if (buf && cap >= s.size() + 1) std::memcpy(buf, s.c_str(), s.size() + 1);
    return s.size() + 1;
}

int nr_state_load(nr_instance* inst, const char* data, size_t len) {
    if (!inst || !data) return 0;
    try { return inst->module->loadState(std::string(data, len)).ok ? 1 : 0; } catch (...) { return 0; }
}

int nr_spectrum_get(nr_instance* inst, float* out, int maxBins, double* binHz) {
    if (!inst || !out || maxBins <= 0) return 0;
    auto* eqm = dynamic_cast<eq::NightrigEq*>(inst->module.get());
    if (!eqm) return 0;
    eqm->analyser().compute(inst->spectrum);
    const int n = std::min(maxBins, static_cast<int>(inst->spectrum.size()));
    std::memcpy(out, inst->spectrum.data(), sizeof(float) * static_cast<size_t>(n));
    if (binHz) *binHz = eqm->analyser().binFrequency(1);
    return n;
}

void nr_set_transport(nr_instance* inst, double bpm, double beat, int playing) {
    if (!inst) return;
    const bool valid = std::isfinite(beat);
    inst->bpm = std::isfinite(bpm) && bpm > 0.0 ? bpm : 0.0;
    inst->beat = valid ? beat : 0.0;
    inst->playing = playing != 0 && valid;
}
void nr_set_offline(nr_instance* inst, int offline) { if (inst) inst->offline = offline != 0; }
double nr_update_interval(const nr_instance* inst) { return inst ? inst->module->updateIntervalSeconds() : 0.0; }
int nr_param_automatable(const nr_instance* inst, int i) {
    return inst && i >= 0 && i < inst->module->params().size() && inst->module->params().spec(i).automatable ? 1 : 0;
}

int nr_gain_reduction(const nr_instance* inst, float* db) {
    const auto* drums = inst ? dynamic_cast<const drumfx::NightrigDrumFx*>(inst->module.get()) : nullptr;
    if (!drums || !db) return 0;
    *db = std::max(0.0f, drums->reductionDb());
    return 1;
}

int nr_supports_ir(const nr_instance* inst) { return inst && dynamic_cast<const amp::NightrigAmp*>(inst->module.get()) ? 1 : 0; }

int nr_ir_set(nr_instance* inst, const float* samples, int n, double rate) {
    auto* amp = inst ? dynamic_cast<amp::NightrigAmp*>(inst->module.get()) : nullptr;
    if (!amp || n < 0 || (n > 0 && !samples)) return 0;
    try {
        if (n == 0) { amp->setUserIr({}, 0.0); return 1; }
        return amp->setUserIr(std::vector<float>(samples, samples + n), rate) ? 1 : 0;
    } catch (...) { return 0; }
}

} // extern "C"
