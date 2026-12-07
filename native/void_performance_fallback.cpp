#include "void_performance.h"

#include <atomic>
#include <cstdint>

namespace {
std::atomic<int64_t> cache_reserved{0};
std::atomic<int64_t> cache_limit{0};
std::atomic<int32_t> active_disk_operations{0};
std::atomic<int64_t> completed_disk_operations{0};
}

extern "C" {

int vp_initialize(int, int, int64_t cache_budget_bytes)
{
    if (cache_budget_bytes < 0) return -1;
    cache_reserved.store(0);
    cache_limit.store(cache_budget_bytes);
    active_disk_operations.store(0);
    completed_disk_operations.store(0);
    return 0;
}

void vp_shutdown(void)
{
    cache_reserved.store(0);
    cache_limit.store(0);
    active_disk_operations.store(0);
    completed_disk_operations.store(0);
}

int vp_capture(vp_snapshot* output)
{
    if (!output) return -1;
    output->cpu_usage_percent = 0.0;
    output->working_set_bytes = 0;
    output->managed_heap_bytes = 0;
    output->cache_reserved_bytes = cache_reserved.load();
    output->cache_limit_bytes = cache_limit.load();
    output->active_disk_operations = active_disk_operations.load();
    output->completed_disk_operations = completed_disk_operations.load();
    return 0;
}

int vp_try_reserve_memory(int64_t bytes)
{
    if (bytes < 0) return 0;
    int64_t current = cache_reserved.load();
    for (;;) {
        const int64_t limit = cache_limit.load();
        if (current > limit || bytes > limit - current) return 0;
        if (cache_reserved.compare_exchange_weak(current, current + bytes)) return 1;
    }
}

int vp_release_memory(int64_t bytes)
{
    if (bytes < 0) return -1;
    int64_t current = cache_reserved.load();
    for (;;) {
        if (bytes > current) return -2;
        if (cache_reserved.compare_exchange_weak(current, current - bytes)) return 0;
    }
}

int vp_run_cpu_task(vp_task_callback callback, void* context)
{
    if (!callback) return -1;
    return callback(context);
}

int vp_run_disk_task(vp_task_callback callback, void* context)
{
    if (!callback) return -1;
    active_disk_operations.fetch_add(1);
    const int result = callback(context);
    active_disk_operations.fetch_sub(1);
    completed_disk_operations.fetch_add(1);
    return result;
}

}
