/* Auralune Nightrig — native module ABI for Auralune Studio.
 *
 * A plain C ABI so the DAW can load Nightrig modules without a plugin SDK.
 * Rules for the host:
 *   - nr_process() is real-time safe; every other call is NOT and must be made
 *     from a non-audio thread, never concurrently with nr_prepare().
 *   - nr_update_nonrealtime() should be called periodically (e.g. 30 Hz) from a
 *     background thread; it performs kernel design / content loading.
 *     It waits for a running nr_prepare() and the other way round.
 *   - nr_prepare() returns 0 for a sample rate outside 8000..768000 Hz (or NaN),
 *     a block above 65536 samples or no channels; the instance stays as it was.
 *   - Parameter ids/numeric ids are stable forever.
 * ABI versioning: additions only; bump NR_ABI_VERSION on any change of
 * the declarations below. */
#ifndef NIGHTRIG_NATIVE_H
#define NIGHTRIG_NATIVE_H

#include <stddef.h>

#if defined(_WIN32)
  #if defined(NIGHTRIG_NATIVE_BUILD)
    #define NR_API __declspec(dllexport)
  #else
    #define NR_API __declspec(dllimport)
  #endif
#else
  #define NR_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define NR_ABI_VERSION 1

typedef struct nr_instance nr_instance;

typedef enum { NR_PARAM_FLOAT = 0, NR_PARAM_BOOL = 1, NR_PARAM_CHOICE = 2 } nr_param_kind;

typedef struct {
    const char* id;          /* stable string id, e.g. "b3.gain" */
    int numeric_id;          /* stable numeric id */
    const char* name;
    const char* unit;
    nr_param_kind kind;
    float min_value, max_value, default_value;
    int num_choices;
    int log_scale;
} nr_param_info;

NR_API int         nr_abi_version(void);
NR_API const char* nr_version_string(void);

NR_API int         nr_module_count(void);
NR_API const char* nr_module_id(int index);
NR_API const char* nr_module_name(int index);

NR_API nr_instance* nr_create(const char* module_id);   /* NULL if unknown */
NR_API void         nr_destroy(nr_instance* inst);

NR_API int    nr_prepare(nr_instance* inst, double sample_rate, int max_block, int num_channels);
NR_API void   nr_reset(nr_instance* inst);
NR_API void   nr_process(nr_instance* inst, float* const* channels, int num_channels, int num_samples,
                         const float* const* sidechain, int num_sidechain_channels);
NR_API int    nr_update_nonrealtime(nr_instance* inst);
NR_API int    nr_latency_samples(const nr_instance* inst);
NR_API double nr_tail_seconds(const nr_instance* inst);
NR_API int    nr_supports_sidechain(const nr_instance* inst);

NR_API int    nr_param_count(const nr_instance* inst);
NR_API int    nr_param_info_get(const nr_instance* inst, int index, nr_param_info* out);
NR_API const char* nr_param_choice(const nr_instance* inst, int index, int choice);
NR_API int    nr_param_index(const nr_instance* inst, const char* id);   /* -1 if unknown */
NR_API float  nr_param_get(const nr_instance* inst, int index);
NR_API void   nr_param_set(nr_instance* inst, int index, float value);  /* RT-safe */

/* State: returns the size needed (incl. NUL). Writes only if capacity suffices. */
NR_API size_t nr_state_save(const nr_instance* inst, char* buffer, size_t capacity);
NR_API int    nr_state_load(nr_instance* inst, const char* data, size_t length); /* 1 = ok */

/* Analysis for Auralune Studio masking/collision hints (CLAUDE.md §5).
 * Fills up to max_bins post-processing magnitudes in dB; returns bins written
 * (0 if the module has no analyser). */
NR_API int    nr_spectrum_get(nr_instance* inst, float* out_db, int max_bins, double* bin_hz);

#ifdef __cplusplus
}
#endif
#endif
