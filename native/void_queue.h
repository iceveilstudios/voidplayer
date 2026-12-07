#ifndef VOID_QUEUE_H
#define VOID_QUEUE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Internal C++ helpers exposed through a small C-compatible boundary. */
uint32_t ve_cpp_queue_random_next(uint32_t* state);

int ve_cpp_queue_next(
    size_t queue_count,
    int current_index,
    int shuffle_enabled,
    int repeat_enabled,
    int track_ended,
    uint32_t* random_state
);

int ve_cpp_queue_previous(size_t queue_count, int current_index);

#ifdef __cplusplus
}
#endif

#endif
