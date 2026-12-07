using Void.Managed;

static void Ensure(bool condition, string message)
{
    if (!condition)
    {
        throw new InvalidOperationException(message);
    }
}

static void UpdateMaximum(ref int maximum, int value)
{
    int observed;
    while (value > (observed = Volatile.Read(ref maximum)) &&
           Interlocked.CompareExchange(ref maximum, value, observed) != observed)
    {
    }
}

var performance = new VoidPerformance(
    cpuWorkers: Math.Min(2, Environment.ProcessorCount),
    diskConcurrency: 2,
    cacheBudgetBytes: 1024
);

Ensure(performance.Memory.TryReserve(512), "Could not reserve cache memory.");
Ensure(!performance.Memory.TryReserve(600), "Memory budget allowed an over-allocation.");
Ensure(performance.Memory.ReservedBytes == 512, "Reserved memory count is incorrect.");
performance.Memory.Release(512);
Ensure(performance.Memory.ReservedBytes == 0, "Memory reservation was not released.");

int cpuCompleted = 0;
await performance.Cpu.RunAsync(
    Enumerable.Range(0, 8),
    (item, cancellationToken) =>
    {
        cancellationToken.ThrowIfCancellationRequested();
        Interlocked.Increment(ref cpuCompleted);
        return ValueTask.CompletedTask;
    }
);
Ensure(cpuCompleted == 8, "CPU scheduler did not complete every item.");

int cpuActive = 0;
int peakCpuWorkers = 0;
async ValueTask MeasureCpuConcurrency(int item, CancellationToken cancellationToken)
{
    int active = Interlocked.Increment(ref cpuActive);
    UpdateMaximum(ref peakCpuWorkers, active);
    try
    {
        await Task.Delay(10, cancellationToken);
    }
    finally
    {
        Interlocked.Decrement(ref cpuActive);
    }
}

await Task.WhenAll(
    performance.Cpu.RunAsync(Enumerable.Range(0, 8), MeasureCpuConcurrency),
    performance.Cpu.RunAsync(Enumerable.Range(0, 8), MeasureCpuConcurrency)
);
Ensure(
    peakCpuWorkers <= performance.Cpu.MaxDegreeOfParallelism,
    "Concurrent CPU batches exceeded the shared worker limit."
);

int diskCompleted = 0;
await performance.Disk.RunAsync(
    Enumerable.Range(0, 8),
    async (item, cancellationToken) =>
    {
        await Task.Delay(1, cancellationToken);
        Interlocked.Increment(ref diskCompleted);
    }
);
Ensure(diskCompleted == 8, "Disk scheduler did not complete every item.");
Ensure(performance.Disk.ActiveOperations == 0, "Disk scheduler left active operations.");
Ensure(performance.Disk.CompletedOperations == 8, "Disk operation counter is incorrect.");

int diskActive = 0;
int peakDiskWorkers = 0;
async ValueTask MeasureDiskConcurrency(int item, CancellationToken cancellationToken)
{
    int active = Interlocked.Increment(ref diskActive);
    UpdateMaximum(ref peakDiskWorkers, active);
    try
    {
        await Task.Delay(10, cancellationToken);
    }
    finally
    {
        Interlocked.Decrement(ref diskActive);
    }
}

await Task.WhenAll(
    performance.Disk.RunAsync(Enumerable.Range(0, 8), MeasureDiskConcurrency),
    performance.Disk.RunAsync(Enumerable.Range(0, 8), MeasureDiskConcurrency)
);
Ensure(
    peakDiskWorkers <= performance.Disk.MaxConcurrency,
    "Concurrent disk batches exceeded the shared operation limit."
);
Ensure(performance.Disk.ActiveOperations == 0, "Disk scheduler left active operations after concurrent batches.");
Ensure(performance.Disk.CompletedOperations == 24, "Disk operation counter is incorrect after concurrent batches.");

PerformanceSnapshot snapshot = performance.Capture();
Ensure(snapshot.WorkingSetBytes > 0, "Process working-set measurement is unavailable.");
Ensure(snapshot.CacheLimitBytes == 1024, "Cache budget was not included in the snapshot.");
Ensure(snapshot.CpuUsagePercent is >= 0 and <= 100, "CPU usage is outside its valid range.");

Console.WriteLine("VOID Performance smoke test passed.");
