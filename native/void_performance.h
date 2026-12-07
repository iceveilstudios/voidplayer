#ifndef VOID_PERFORMANCE_H
#define VOID_PERFORMANCE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct vp_snapshot {
 double cpu_usage_percent;
 int64_t working_set_bytes;
 int64_t managed_heap_bytes;
 int64_t cache_reserved_bytes;
 int64_t cache_limit_bytes;
 int32_t active_disk_operations;
 int64_t completed_disk_operations;
} vp_snapshot;
/* Runs on a worker thread. Do not call vp_shutdown or access the Lua state from callbacks. */\ntypedef int (*vp_task_callback)(void* context);
int vp_initialize(int cpu_workers,int disk_concurrency,int64_t cache_budget_bytes);
void vp_shutdown(void);
int vp_capture(vp_snapshot* output);
int vp_try_reserve_memory(int64_t bytes);
int vp_release_memory(int64_t bytes);
int vp_run_cpu_task(vp_task_callback callback,void* context);
int vp_run_disk_task(vp_task_callback callback,void* context);
struct lua_State;
void void_performance_register(struct lua_State* state);
#ifdef __cplusplus
}
#endif
#endif