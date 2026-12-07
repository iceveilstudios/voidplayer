namespace Void.Managed;

/// <summary>
/// A point-in-time view of process and VOID Performance resource usage.
/// </summary>
public sealed record PerformanceSnapshot(
    DateTimeOffset CapturedAt,
    double CpuUsagePercent,
    long WorkingSetBytes,
    long ManagedHeapBytes,
    long CacheReservedBytes,
    long CacheLimitBytes,
    int ActiveDiskOperations,
    long CompletedDiskOperations
);
