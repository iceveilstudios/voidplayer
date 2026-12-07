namespace Void.Managed;

/// <summary>
/// Tracks memory reserved by optional caches. This does not allocate memory
/// or change the process memory limit; callers must reserve before caching.
/// </summary>
public sealed class MemoryBudget
{
    private long _reservedBytes;

    public long LimitBytes { get; }

    public long ReservedBytes => Interlocked.Read(ref _reservedBytes);

    public long AvailableBytes => Math.Max(0, LimitBytes - ReservedBytes);

    public MemoryBudget(long limitBytes)
    {
        if (limitBytes < 0)
        {
            throw new ArgumentOutOfRangeException(nameof(limitBytes));
        }

        LimitBytes = limitBytes;
    }

    public bool TryReserve(long bytes)
    {
        if (bytes < 0)
        {
            throw new ArgumentOutOfRangeException(nameof(bytes));
        }

        while (true)
        {
            long current = Interlocked.Read(ref _reservedBytes);
            if (bytes > LimitBytes - current)
            {
                return false;
            }

            if (Interlocked.CompareExchange(
                ref _reservedBytes,
                current + bytes,
                current
            ) == current)
            {
                return true;
            }
        }
    }

    public void Release(long bytes)
    {
        if (bytes < 0)
        {
            throw new ArgumentOutOfRangeException(nameof(bytes));
        }

        while (true)
        {
            long current = Interlocked.Read(ref _reservedBytes);
            if (bytes > current)
            {
                throw new InvalidOperationException(
                    "Cannot release more memory than the cache has reserved."
                );
            }

            if (Interlocked.CompareExchange(
                ref _reservedBytes,
                current - bytes,
                current
            ) == current)
            {
                return;
            }
        }
    }
}
