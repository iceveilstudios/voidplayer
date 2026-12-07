using System.Diagnostics;

namespace Void.Managed;

/// <summary>
/// Samples process CPU and memory usage. CPU usage is zero for the first
/// sample because a previous sample is needed to calculate a percentage.
/// </summary>
public sealed class PerformanceMonitor
{
    private readonly object _sync = new();
    private long _lastTimestamp;
    private TimeSpan _lastCpuTime;

    public PerformanceSnapshot Capture(
        DiskWorkScheduler? disk = null,
        MemoryBudget? memory = null)
    {
        using Process process = Process.GetCurrentProcess();
        process.Refresh();

        long timestamp = Stopwatch.GetTimestamp();
        TimeSpan cpuTime = process.TotalProcessorTime;
        double cpuUsage = 0;

        lock (_sync)
        {
            if (_lastTimestamp != 0)
            {
                double elapsedMs = Stopwatch.GetElapsedTime(
                    _lastTimestamp,
                    timestamp
                ).TotalMilliseconds;

                double cpuMs = (cpuTime - _lastCpuTime).TotalMilliseconds;
                if (elapsedMs > 0 && cpuMs >= 0)
                {
                    cpuUsage = Math.Clamp(
                        cpuMs / (elapsedMs * Environment.ProcessorCount) * 100,
                        0,
                        100
                    );
                }
            }

            _lastTimestamp = timestamp;
            _lastCpuTime = cpuTime;
        }

        return new PerformanceSnapshot(
            DateTimeOffset.UtcNow,
            cpuUsage,
            process.WorkingSet64,
            GC.GetTotalMemory(false),
            memory?.ReservedBytes ?? 0,
            memory?.LimitBytes ?? 0,
            disk?.ActiveOperations ?? 0,
            disk?.CompletedOperations ?? 0
        );
    }
}
