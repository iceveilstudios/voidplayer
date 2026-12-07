#ifndef VOID_ENGINE_H
#define VOID_ENGINE_H

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32) && defined(VOID_ENGINE_SHARED)
    #if defined(VOID_ENGINE_BUILD)
        #define VOID_ENGINE_API __declspec(dllexport)
    #else
        #define VOID_ENGINE_API __declspec(dllimport)
    #endif
#elif defined(_WIN32)
    #define VOID_ENGINE_API
#else
    #define VOID_ENGINE_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ve_context ve_context;

VOID_ENGINE_API ve_context* ve_create(void);
VOID_ENGINE_API void ve_destroy(ve_context* context);

VOID_ENGINE_API int ve_load(ve_context* context, const char* utf8_path);
VOID_ENGINE_API int ve_play(ve_context* context);
VOID_ENGINE_API void ve_pause(ve_context* context);
VOID_ENGINE_API void ve_stop(ve_context* context);

VOID_ENGINE_API void ve_set_position_ms(ve_context* context, uint64_t position_ms);
VOID_ENGINE_API uint64_t ve_get_position_ms(ve_context* context);
VOID_ENGINE_API uint64_t ve_get_duration_ms(ve_context* context);

VOID_ENGINE_API void ve_set_volume(ve_context* context, float volume);
VOID_ENGINE_API int ve_get_state(ve_context* context);
VOID_ENGINE_API int ve_is_at_end(ve_context* context);
VOID_ENGINE_API const char* ve_get_last_error(ve_context* context);

/* Native playlist and playback-mode controls. */
VOID_ENGINE_API void ve_queue_clear(ve_context* context);
VOID_ENGINE_API int ve_queue_add(ve_context* context, const char* utf8_path);
VOID_ENGINE_API int ve_queue_set_current(ve_context* context, int index);
VOID_ENGINE_API int ve_queue_get_current(ve_context* context);
VOID_ENGINE_API int ve_queue_next(ve_context* context, int track_ended);
VOID_ENGINE_API int ve_queue_previous(ve_context* context);
VOID_ENGINE_API void ve_queue_set_shuffle(ve_context* context, int enabled);
VOID_ENGINE_API int ve_queue_get_shuffle(ve_context* context);
VOID_ENGINE_API void ve_queue_set_repeat(ve_context* context, int enabled);
VOID_ENGINE_API int ve_queue_get_repeat(ve_context* context);

#ifdef __cplusplus
}
#endif

#endif
