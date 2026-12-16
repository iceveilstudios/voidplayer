#include "void_engine.h"

#include <gst/gst.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <limits.h>

struct ve_context {
    GstElement* player;
    GstBus* bus;
    char* current_uri;
    char last_error[512];
    int state;
    int ended;
    double volume;

    char** queue;
    size_t queue_count;
    size_t queue_capacity;
    int current_index;
    int shuffle_enabled;
    int repeat_enabled;
    uint32_t random_state;
};

static void ve_set_error(ve_context* context, const char* message)
{
    if (!context) return;
    if (!message) {
        context->last_error[0] = '\0';
        return;
    }
    snprintf(context->last_error, sizeof(context->last_error), "%s", message);
}

static void ve_process_bus(ve_context* context)
{
    if (!context || !context->bus) return;

    GstMessage* message = NULL;
    while ((message = gst_bus_pop_filtered(
                context->bus,
                (GstMessageType)(GST_MESSAGE_ERROR | GST_MESSAGE_EOS))) != NULL) {
        switch (GST_MESSAGE_TYPE(message)) {
        case GST_MESSAGE_EOS:
            context->ended = 1;
            context->state = 0;
            break;
        case GST_MESSAGE_ERROR: {
            GError* error = NULL;
            gchar* debug_info = NULL;
            gst_message_parse_error(message, &error, &debug_info);
            if (error) {
                ve_set_error(context, error->message);
                g_error_free(error);
            } else {
                ve_set_error(context, "Erro desconhecido no GStreamer.");
            }
            g_free(debug_info);
            context->state = 0;
            break;
        }
        default:
            break;
        }
        gst_message_unref(message);
    }
}

static void ve_clear_bus(ve_context* context)
{
    if (!context || !context->bus) return;
    GstMessage* message = NULL;
    while ((message = gst_bus_pop(context->bus)) != NULL)
        gst_message_unref(message);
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

ve_context* ve_create(void)
{
    gst_init(NULL, NULL);

    ve_context* context = (ve_context*)calloc(1, sizeof(ve_context));
    if (!context) return NULL;

    context->volume = 0.70;
    context->current_index = -1;
    context->random_state = (uint32_t)time(NULL) ^ (uint32_t)(uintptr_t)context;
    if (context->random_state == 0) context->random_state = 0xA341316Cu;

    context->player = gst_element_factory_make("playbin", "void-player");
    if (!context->player) {
        ve_set_error(context, "GStreamer playbin não está disponível. Instale os plugins base do GStreamer.");
        free(context);
        return NULL;
    }

    context->bus = gst_element_get_bus(context->player);
    g_object_set(context->player, "volume", context->volume, NULL);
    return context;
}

void ve_destroy(ve_context* context)
{
    if (!context) return;

    if (context->player) {
        gst_element_set_state(context->player, GST_STATE_NULL);
        gst_object_unref(context->player);
    }
    if (context->bus) gst_object_unref(context->bus);

    ve_queue_clear(context);
    g_free(context->current_uri);
    free(context);
}

int ve_load(ve_context* context, const char* utf8_path)
{
    if (!context || !context->player || !utf8_path || !utf8_path[0]) return 0;

    GError* error = NULL;
    gchar* uri = gst_filename_to_uri(utf8_path, &error);
    if (!uri) {
        ve_set_error(context, error ? error->message : "Não foi possível converter o caminho do arquivo.");
        if (error) g_error_free(error);
        return 0;
    }

    gst_element_set_state(context->player, GST_STATE_READY);

    ve_clear_bus(context);
    g_object_set(context->player, "uri", uri, "volume", context->volume, NULL);

    g_free(context->current_uri);
    context->current_uri = g_strdup(uri);
    g_free(uri);

    context->state = 0;
    context->ended = 0;
    if (!context->current_uri) {
        ve_set_error(context, "Memória insuficiente para carregar o caminho da música.");
        return 0;
    }
    ve_set_error(context, NULL);
    return 1;
}

int ve_play(ve_context* context)
{
    if (!context || !context->player || !context->current_uri) return 0;

    if (context->ended) {
        ve_clear_bus(context);
        gst_element_seek_simple(
            context->player, GST_FORMAT_TIME,
            (GstSeekFlags)(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_KEY_UNIT), 0);
    }

    GstStateChangeReturn result = gst_element_set_state(context->player, GST_STATE_PLAYING);
    if (result == GST_STATE_CHANGE_FAILURE) {
        ve_set_error(context, "Não foi possível iniciar a reprodução pelo GStreamer.");
        context->state = 0;
        return 0;
    }

    context->ended = 0;
    context->state = 1;
    ve_set_error(context, NULL);
    return 1;
}

void ve_pause(ve_context* context)
{
    if (!context || !context->player || !context->current_uri) return;
    GstStateChangeReturn result = gst_element_set_state(context->player, GST_STATE_PAUSED);
    if (result == GST_STATE_CHANGE_FAILURE) {
        ve_set_error(context, "Não foi possível pausar a reprodução.");
        return;
    }
    context->state = 2;
}

void ve_stop(ve_context* context)
{
    if (!context || !context->player) return;
    gst_element_set_state(context->player, GST_STATE_READY);
    ve_clear_bus(context);
    context->state = 0;
    context->ended = 0;
}

void ve_set_position_ms(ve_context* context, uint64_t position_ms)
{
    if (!context || !context->player || !context->current_uri) return;
    if (position_ms > (uint64_t)(G_MAXINT64 / GST_MSECOND)) return;

    gst_element_seek_simple(
        context->player,
        GST_FORMAT_TIME,
        (GstSeekFlags)(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_KEY_UNIT),
        (gint64)(position_ms * GST_MSECOND));
}

uint64_t ve_get_position_ms(ve_context* context)
{
    if (!context || !context->player) return 0;
    ve_process_bus(context);

    gint64 position = 0;
    if (!gst_element_query_position(context->player, GST_FORMAT_TIME, &position) || position <= 0)
        return 0;
    return (uint64_t)(position / GST_MSECOND);
}

uint64_t ve_get_duration_ms(ve_context* context)
{
    if (!context || !context->player) return 0;
    ve_process_bus(context);

    gint64 duration = 0;
    if (!gst_element_query_duration(context->player, GST_FORMAT_TIME, &duration) || duration <= 0)
        return 0;
    return (uint64_t)(duration / GST_MSECOND);
}

void ve_set_volume(ve_context* context, float volume)
{
    if (!context) return;
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 1.0f) volume = 1.0f;
    context->volume = volume;
    if (context->player) g_object_set(context->player, "volume", context->volume, NULL);
}

int ve_get_state(ve_context* context)
{
    if (!context) return 0;
    ve_process_bus(context);
    return context->state;
}

int ve_is_at_end(ve_context* context)
{
    if (!context) return 0;
    ve_process_bus(context);
    return context->ended;
}

const char* ve_get_last_error(ve_context* context)
{
    if (!context) return "Motor de áudio indisponível.";
    return context->last_error;
}

void ve_queue_clear(ve_context* context)
{
    if (!context) return;
    for (size_t i = 0; i < context->queue_count; ++i) g_free(context->queue[i]);
    free(context->queue);
    context->queue = NULL;
    context->queue_count = 0;
    context->queue_capacity = 0;
    context->current_index = -1;
}

int ve_queue_add(ve_context* context, const char* utf8_path)
{
    if (!context || !utf8_path || !utf8_path[0] || context->queue_count >= (size_t)INT_MAX)
        return 0;

    if (context->queue_count == context->queue_capacity) {
        size_t next = context->queue_capacity ? context->queue_capacity * 2 : 8;
        if (next < context->queue_capacity || next > (size_t)INT_MAX ||
            next > SIZE_MAX / sizeof(*context->queue)) return 0;
        char** items = (char**)realloc(context->queue, next * sizeof(*context->queue));
        if (!items) return 0;
        context->queue = items;
        context->queue_capacity = next;
    }

    char* copy = g_strdup(utf8_path);
    if (!copy) return 0;
    context->queue[context->queue_count++] = copy;
    return 1;
}

int ve_queue_set_current(ve_context* context, int index)
{
    if (!context || index < 0 || (size_t)index >= context->queue_count) return 0;
    context->current_index = index;
    return 1;
}

int ve_queue_get_current(ve_context* context)
{
    return context ? context->current_index : -1;
}

int ve_queue_next(ve_context* context, int track_ended)
{
    if (!context || context->queue_count == 0) return -1;
    if (context->current_index < 0 || (size_t)context->current_index >= context->queue_count) {
        context->current_index = 0;
        return 0;
    }
    if (track_ended && context->repeat_enabled) return context->current_index;

    if (context->shuffle_enabled && context->queue_count > 1) {
        uint32_t available = (uint32_t)(context->queue_count - 1);
        uint32_t next = ve_random_next(context) % available;
        if (next >= (uint32_t)context->current_index) ++next;
        context->current_index = (int)next;
        return context->current_index;
    }
    if ((size_t)(context->current_index + 1) < context->queue_count)
        return ++context->current_index;
    if (context->repeat_enabled) return context->current_index = 0;
    return -1;
}

int ve_queue_previous(ve_context* context)
{
    if (!context || context->queue_count == 0) return -1;
    if (context->current_index <= 0 || (size_t)context->current_index >= context->queue_count)
        context->current_index = (int)(context->queue_count - 1);
    else
        --context->current_index;
    return context->current_index;
}

void ve_queue_set_shuffle(ve_context* context, int enabled)
{
    if (context) context->shuffle_enabled = enabled ? 1 : 0;
}

int ve_queue_get_shuffle(ve_context* context)
{
    return context ? context->shuffle_enabled : 0;
}

void ve_queue_set_repeat(ve_context* context, int enabled)
{
    if (context) context->repeat_enabled = enabled ? 1 : 0;
}

int ve_queue_get_repeat(ve_context* context)
{
    return context ? context->repeat_enabled : 0;
}
