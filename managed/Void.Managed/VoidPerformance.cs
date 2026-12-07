namespace Void.Managed;

/// <summary>
/// Main entry point for the VOID Player resource-management subsystem.
/// Keep these workers away from the real-time audio callback.
/// </summary>
public sealed class VoidPerformance
{
    private readonly PerformanceMonitor _monitor = new();

    public CpuWorkScheduler Cpu { get; }

    public DiskWorkScheduler Disk { get; }

    public MemoryBudget Memory { get; }

    public VoidPerformance(
        int? cpuWorkers = null,
        int diskConcurrency = 2,
        long cacheBudgetBytes = 64L * 1024 * 1024)
    {
        Cpu = new CpuWorkScheduler(cpuWorkers);
        Disk = new DiskWorkScheduler(diskConcurrency);
        Memory = new MemoryBudget(cacheBudgetBytes);
    }

    public PerformanceSnapshot Capture()
    {
        return _monitor.Capture(Disk, Memory);
    }
}
