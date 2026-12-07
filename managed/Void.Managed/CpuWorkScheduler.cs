namespace Void.Managed;

/// <summary>
/// Runs non-real-time CPU work with a bounded number of concurrent workers.
/// Do not use this scheduler from the audio callback.
/// </summary>
public sealed class CpuWorkScheduler
{
    private readonly SemaphoreSlim _slots;

    public int MaxDegreeOfParallelism { get; }

    public CpuWorkScheduler(int? maxDegreeOfParallelism = null)
    {
        int processorCount = Math.Max(1, Environment.ProcessorCount);
        int defaultWorkers = Math.Max(1, processorCount - 1);
        int workers = maxDegreeOfParallelism ?? defaultWorkers;

        if (workers < 1 || workers > processorCount)
        {
            throw new ArgumentOutOfRangeException(
                nameof(maxDegreeOfParallelism),
                $"Worker count must be between 1 and {processorCount}."
            );
        }

        MaxDegreeOfParallelism = workers;
        _slots = new SemaphoreSlim(workers, workers);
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
            MaxDegreeOfParallelism = MaxDegreeOfParallelism,
            CancellationToken = cancellationToken
        };

        return Parallel.ForEachAsync(items, options, async (item, token) =>
        {
            await _slots.WaitAsync(token).ConfigureAwait(false);
            try
            {
                await action(item, token).ConfigureAwait(false);
            }
            finally
            {
                _slots.Release();
            }
        });
    }
}
