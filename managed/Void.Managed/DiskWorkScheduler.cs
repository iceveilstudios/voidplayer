namespace Void.Managed;

/// <summary>
/// Limits concurrent disk and file-system work so library scans and cache
/// operations do not overwhelm slower drives.
/// </summary>
public sealed class DiskWorkScheduler
{
    private long _completedOperations;
    private int _activeOperations;
    private readonly SemaphoreSlim _slots;

    public int MaxConcurrency { get; }

    public int ActiveOperations => Volatile.Read(ref _activeOperations);

    public long CompletedOperations => Interlocked.Read(ref _completedOperations);

    public DiskWorkScheduler(int maxConcurrency = 2)
    {
        if (maxConcurrency < 1 || maxConcurrency > 4)
        {
            throw new ArgumentOutOfRangeException(
                nameof(maxConcurrency),
                "Disk concurrency must be between 1 and 4."
            );
        }

        MaxConcurrency = maxConcurrency;
        _slots = new SemaphoreSlim(maxConcurrency, maxConcurrency);
    }

    public Task RunAsync<T>(
        IEnumerable<T> items,
        Func<T, CancellationToken, ValueTask> action,
        CancellationToken cancellationToken = default)
    {
        ArgumentNullException.ThrowIfNull(items);
        ArgumentNullException.ThrowIfNull(action);

        var options = new ParallelOptions
        {
            MaxDegreeOfParallelism = MaxConcurrency,
            CancellationToken = cancellationToken
        };

        return Parallel.ForEachAsync(items, options, async (item, token) =>
        {
            await _slots.WaitAsync(token).ConfigureAwait(false);
            Interlocked.Increment(ref _activeOperations);

            try
            {
                await action(item, token).ConfigureAwait(false);
                Interlocked.Increment(ref _completedOperations);
            }
            finally
            {
                Interlocked.Decrement(ref _activeOperations);
                _slots.Release();
            }
        });
    }
}
