#include "void_engine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <limits.h>
#include <stdint.h>

#define STB_VORBIS_HEADER_ONLY
#include "extras/stb_vorbis.c"

#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#undef STB_VORBIS_HEADER_ONLY
#include "extras/stb_vorbis.c"

struct ve_context {
    ma_engine engine;
    ma_sound sound;
    ma_bool32 engine_ready;
    ma_bool32 sound_ready;
    ma_bool32 paused;
    ma_uint32 sample_rate;
    uint64_t duration_ms;
    float volume;
    char last_error[256];

    char** queue;
    size_t queue_count;
    size_t queue_capacity;
    int current_index;
    ma_bool32 shuffle_enabled;
    ma_bool32 repeat_enabled;
    uint32_t random_state;
};

static void ve_release_sound(ve_context* context)
{
    if (!context) {
        return;
    }

    if (context->sound_ready) {
        ma_sound_uninit(&context->sound);
        context->sound_ready = MA_FALSE;
    }

    context->paused = MA_FALSE;
    context->sample_rate = 0;
    context->duration_ms = 0;
}

static uint64_t ve_seconds_to_ms(float seconds)
{
    if (!(seconds > 0.0f)) {
        return 0;
    }

    const long double milliseconds = (long double)seconds * 1000.0L;
    return milliseconds >= (long double)UINT64_MAX
        ? UINT64_MAX
        : (uint64_t)milliseconds;
}

static void ve_set_error(ve_context* context, const char* message, ma_result result)
{
    if (!context) {
        return;
    }

    if (result == MA_SUCCESS) {
        context->last_error[0] = '\0';
        return;
    }

    if (message) {
        snprintf(context->last_error, sizeof(context->last_error),
                 "%s (miniaudio: %d)", message, (int)result);
    } else {
        snprintf(context->last_error, sizeof(context->last_error),
                 "Falha no motor de áudio (miniaudio: %d).", (int)result);
    }
}

ve_context* ve_create(void)
{
    ve_context* context = (ve_context*)calloc(1, sizeof(ve_context));
    if (!context) {
        return NULL;
    }

    context->volume = 1.0f;
    context->current_index = -1;
    context->random_state = (uint32_t)time(NULL) ^ (uint32_t)(uintptr_t)context;
    if (context->random_state == 0) {
        context->random_state = 0xA341316Cu;
    }

    ma_result result = ma_engine_init(NULL, &context->engine);
    if (result != MA_SUCCESS) {
        free(context);
        return NULL;
    }

    context->engine_ready = MA_TRUE;
    return context;
}

void ve_destroy(ve_context* context)
{
    if (!context) {
        return;
    }

    ve_release_sound(context);

    if (context->engine_ready) {
        ma_engine_uninit(&context->engine);
        context->engine_ready = MA_FALSE;
    }

    ve_queue_clear(context);
    free(context);
}

int ve_load(ve_context* context, const char* utf8_path)
{
    if (!context || !context->engine_ready || !utf8_path || !utf8_path[0]) {
        return 0;
    }

    ve_release_sound(context);

    ma_result result = ma_sound_init_from_file(
        &context->engine,
        utf8_path,
        MA_SOUND_FLAG_NO_SPATIALIZATION,
        NULL,
        NULL,
        &context->sound
    );

    if (result != MA_SUCCESS) {
        ve_set_error(context, "Não foi possível decodificar este arquivo", result);
        return 0;
    }

    context->sound_ready = MA_TRUE;

    ma_format format;
    ma_uint32 channels = 0;
    ma_channel channel_map[MA_MAX_CHANNELS];
    if (ma_sound_get_data_format(
            &context->sound,
            &format,
            &channels,
            &context->sample_rate,
            channel_map,
            MA_MAX_CHANNELS) != MA_SUCCESS) {
        context->sample_rate = 0;
    }

    float duration_seconds = 0.0f;
    if (ma_sound_get_length_in_seconds(&context->sound, &duration_seconds) == MA_SUCCESS &&
        duration_seconds > 0.0f) {
        context->duration_ms = ve_seconds_to_ms(duration_seconds);
    }

    ma_sound_set_volume(&context->sound, context->volume);
    ve_set_error(context, NULL, MA_SUCCESS);
    return 1;
}

int ve_play(ve_context* context)
{
    if (!context || !context->sound_ready) {
        return 0;
    }

    if (ma_sound_at_end(&context->sound)) {
        ma_sound_seek_to_pcm_frame(&context->sound, 0);
    }

    ma_result result = ma_sound_start(&context->sound);
    if (result != MA_SUCCESS) {
        ve_set_error(context, "Não foi possível iniciar a reprodução", result);
        return 0;
    }

    context->paused = MA_FALSE;
    return 1;
}

void ve_pause(ve_context* context)
{
    if (!context || !context->sound_ready) {
        return;
    }

    if (ma_sound_is_playing(&context->sound)) {
        ma_sound_stop(&context->sound);
        context->paused = MA_TRUE;
    }
}

void ve_stop(ve_context* context)
{
    if (!context || !context->sound_ready) {
        return;
    }

    ma_sound_stop(&context->sound);
    ma_sound_seek_to_pcm_frame(&context->sound, 0);
    context->paused = MA_FALSE;
}

void ve_set_position_ms(ve_context* context, uint64_t position_ms)
{
    if (!context || !context->sound_ready) {
        return;
    }

    if (context->duration_ms > 0 && position_ms > context->duration_ms) {
        position_ms = context->duration_ms;
    }

    if (context->sample_rate == 0) {
        return;
    }

    const long double target_frames_value =
        ((long double)position_ms * (long double)context->sample_rate) / 1000.0L;
    const ma_uint64 target_frames = target_frames_value >= (long double)UINT64_MAX
        ? UINT64_MAX
        : (ma_uint64)target_frames_value;

    ma_sound_seek_to_pcm_frame(&context->sound, target_frames);
}

uint64_t ve_get_position_ms(ve_context* context)
{
    if (!context || !context->sound_ready) {
        return 0;
    }

    float seconds = 0.0f;
    if (ma_sound_get_cursor_in_seconds(&context->sound, &seconds) != MA_SUCCESS ||
        seconds <= 0.0f) {
        return 0;
    }

    return ve_seconds_to_ms(seconds);
}

uint64_t ve_get_duration_ms(ve_context* context)
{
    if (!context || !context->sound_ready) {
        return 0;
    }

    return context->duration_ms;
}

void ve_set_volume(ve_context* context, float volume)
{
    if (!context) {
        return;
    }

    if (volume < 0.0f) volume = 0.0f;
    if (volume > 1.0f) volume = 1.0f;

    context->volume = volume;
    if (context->sound_ready) {
        ma_sound_set_volume(&context->sound, volume);
    }
}

int ve_get_state(ve_context* context)
{
    if (!context || !context->sound_ready) {
        return 0;
    }

    if (ma_sound_is_playing(&context->sound)) {
        return 1;
    }

    return context->paused ? 2 : 0;
}

int ve_is_at_end(ve_context* context)
{
    if (!context || !context->sound_ready) {
        return 0;
    }

    return ma_sound_at_end(&context->sound) ? 1 : 0;
}

const char* ve_get_last_error(ve_context* context)
{
    if (!context) {
        return "Motor de áudio indisponível.";
    }

    return context->last_error;
}

static uint32_t ve_random_next(ve_context* context)
{
    uint32_t value = context->random_state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;

    context->random_state = value ? value : 0xA341316Cu;
    return context->random_state;
}

void ve_queue_clear(ve_context* context)
{
    if (!context) {
        return;
    }

    for (size_t i = 0; i < context->queue_count; ++i) {
        free(context->queue[i]);
    }

    free(context->queue);
    context->queue = NULL;
    context->queue_count = 0;
    context->queue_capacity = 0;
    context->current_index = -1;
}

int ve_queue_add(ve_context* context, const char* utf8_path)
{
    if (!context || !utf8_path || !utf8_path[0] ||
        context->queue_count >= (size_t)INT_MAX) {
        return 0;
    }

    if (context->queue_count == context->queue_capacity) {
        const size_t max_capacity =
            (size_t)INT_MAX < SIZE_MAX / sizeof(*context->queue)
                ? (size_t)INT_MAX
                : SIZE_MAX / sizeof(*context->queue);

        if (context->queue_capacity >= max_capacity) {
            return 0;
        }

        size_t new_capacity = context->queue_capacity
            ? (context->queue_capacity > max_capacity / 2
                ? max_capacity
                : context->queue_capacity * 2)
            : 8;

        if (new_capacity > max_capacity) {
            new_capacity = max_capacity;
        }
        if (new_capacity <= context->queue_count) {
            return 0;
        }

        char** new_queue = (char**)realloc(
            context->queue,
            new_capacity * sizeof(*context->queue)
        );
        if (!new_queue) {
            return 0;
        }

        context->queue = new_queue;
        context->queue_capacity = new_capacity;
    }

    const size_t length = strlen(utf8_path);
    if (length == SIZE_MAX) {
        return 0;
    }

    char* copy = (char*)malloc(length + 1);
    if (!copy) {
        return 0;
    }

    memcpy(copy, utf8_path, length + 1);
    context->queue[context->queue_count++] = copy;
    return 1;
}

int ve_queue_remove(ve_context* context, int index)
{
    if (!context || index < 0 || (size_t)index >= context->queue_count) {
        return 0;
    }

    free(context->queue[index]);
    if ((size_t)index + 1 < context->queue_count) {
        memmove(&context->queue[index], &context->queue[index + 1],
                (context->queue_count - (size_t)index - 1) * sizeof(*context->queue));
    }
    --context->queue_count;

    if (context->queue_count == 0 || context->current_index == index) {
        context->current_index = -1;
    } else if (context->current_index > index) {
        --context->current_index;
    }

    return 1;
}

int ve_queue_set_current(ve_context* context, int index)
{
    if (!context || index < 0 || (size_t)index >= context->queue_count) {
        return 0;
    }

    context->current_index = index;
    return 1;
}

int ve_queue_get_current(ve_context* context)
{
    return context ? context->current_index : -1;
}

int ve_queue_next(ve_context* context, int track_ended)
{
    if (!context || context->queue_count == 0) {
        return -1;
    }

    if (context->current_index < 0 ||
        (size_t)context->current_index >= context->queue_count) {
        context->current_index = 0;
        return context->current_index;
    }

    if (track_ended && context->repeat_enabled) {
        return context->current_index;
    }

    if (context->shuffle_enabled && context->queue_count > 1) {
        const uint32_t available = (uint32_t)(context->queue_count - 1);
        uint32_t next = ve_random_next(context) % available;
        if (next >= (uint32_t)context->current_index) {
            ++next;
        }

        context->current_index = (int)next;
        return context->current_index;
    }

    if ((size_t)(context->current_index + 1) < context->queue_count) {
        ++context->current_index;
        return context->current_index;
    }

    if (context->repeat_enabled) {
        context->current_index = 0;
        return context->current_index;
    }

    return -1;
}

int ve_queue_previous(ve_context* context)
{
    if (!context || context->queue_count == 0) {
        return -1;
    }

    if (context->current_index <= 0 ||
        (size_t)context->current_index >= context->queue_count) {
        context->current_index = (int)(context->queue_count - 1);
    } else {
        --context->current_index;
    }

    return context->current_index;
}

void ve_queue_set_shuffle(ve_context* context, int enabled)
{
    if (context) {
        context->shuffle_enabled = enabled ? MA_TRUE : MA_FALSE;
    }
}

int ve_queue_get_shuffle(ve_context* context)
{
    return context && context->shuffle_enabled ? 1 : 0;
}

void ve_queue_set_repeat(ve_context* context, int enabled)
{
    if (context) {
        context->repeat_enabled = enabled ? MA_TRUE : MA_FALSE;
    }
}

int ve_queue_get_repeat(ve_context* context)
{
    return context && context->repeat_enabled ? 1 : 0;
}
