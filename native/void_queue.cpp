#include "void_queue.h"

#include <climits>

namespace {

uint32_t next_random(uint32_t* state)
{
    if (state == nullptr) {
        return 0;
    }

    uint32_t value = *state;
    if (value == 0) {
        value = 0xA341316Cu;
    }

    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;

    *state = value;
    return value;
}

} // namespace

extern "C" uint32_t ve_cpp_queue_random_next(uint32_t* state)
{
    return next_random(state);
}

extern "C" int ve_cpp_queue_next(
    size_t queue_count,
    int current_index,
    int shuffle_enabled,
    int repeat_enabled,
    int track_ended,
    uint32_t* random_state)
{
    if (queue_count == 0 || queue_count > static_cast<size_t>(INT_MAX)) {
        return -1;
    }

    if (current_index < 0 ||
        static_cast<size_t>(current_index) >= queue_count) {
        return 0;
    }

    if (track_ended && repeat_enabled) {
        return current_index;
    }

    if (shuffle_enabled && queue_count > 1) {
        const uint32_t available = static_cast<uint32_t>(queue_count - 1);
        uint32_t next = next_random(random_state) % available;

        if (next >= static_cast<uint32_t>(current_index)) {
            ++next;
        }

        return static_cast<int>(next);
    }

    if (static_cast<size_t>(current_index) + 1 < queue_count) {
        return current_index + 1;
    }

    return repeat_enabled ? 0 : -1;
}

extern "C" int ve_cpp_queue_previous(size_t queue_count, int current_index)
{
    if (queue_count == 0 || queue_count > static_cast<size_t>(INT_MAX)) {
        return -1;
    }

    if (current_index <= 0 ||
        static_cast<size_t>(current_index) >= queue_count) {
        return static_cast<int>(queue_count - 1);
    }

    return current_index - 1;
}
