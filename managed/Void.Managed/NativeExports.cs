using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace Void.Managed;

[StructLayout(LayoutKind.Sequential)]
public struct NativePerformanceSnapshot
{
    public double CpuUsagePercent;
    public long WorkingSetBytes;
    public long ManagedHeapBytes;
    public long CacheReservedBytes;
    public long CacheLimitBytes;
    public int ActiveDiskOperations;
    public long CompletedDiskOperations;
}

public static unsafe class NativeExports
{
    private static readonly object Sync = new();
    private static VoidPerformance? _performance;
    private static int _activeCalls;
    private static bool _shuttingDown;

    private static bool TryAcquire(out VoidPerformance? performance)
    {
        lock (Sync)
        {
            if (_shuttingDown || _performance is null)
            {
                performance = null;
                return false;
            }

            _activeCalls++;
            performance = _performance;
            return true;
        }
    }

    private static void Release()
    {
        lock (Sync)
        {
            _activeCalls--;
            if (_activeCalls == 0)
            {
                Monitor.PulseAll(Sync);
            }
        }
    }

    [UnmanagedCallersOnly(EntryPoint = "vp_initialize", CallConvs = new[] { typeof(CallConvCdecl) })]
    public static int Initialize(int cpuWorkers, int diskConcurrency, long cacheBudgetBytes)
    {
        try
        {
            lock (Sync)
            {
                while (_shuttingDown)
                {
                    Monitor.Wait(Sync);
                }

                _performance ??= new VoidPerformance(
                    cpuWorkers > 0 ? cpuWorkers : null,
                    diskConcurrency > 0 ? diskConcurrency : 2,
                    cacheBudgetBytes >= 0 ? cacheBudgetBytes : 64L * 1024 * 1024
                );
            }

            return 0;
        }
        catch
        {
            return -1;
        }
    }

    [UnmanagedCallersOnly(EntryPoint = "vp_shutdown", CallConvs = new[] { typeof(CallConvCdecl) })]
    public static void Shutdown()
    {
        try
        {
            lock (Sync)
            {
                _shuttingDown = true;

                while (_activeCalls > 0)
                {
                    Monitor.Wait(Sync);
                }

                _performance = null;
                _shuttingDown = false;
                Monitor.PulseAll(Sync);
            }
        }
        catch
        {
            lock (Sync)
            {
                _shuttingDown = false;
                Monitor.PulseAll(Sync);
            }
        }
    }

    [UnmanagedCallersOnly(EntryPoint = "vp_capture", CallConvs = new[] { typeof(CallConvCdecl) })]
    public static int Capture(NativePerformanceSnapshot* output)
    {
        if (output == null)
        {
            return -1;
        }

        if (!TryAcquire(out VoidPerformance? performance))
        {
            return -2;
        }

        try
        {
            PerformanceSnapshot snapshot = performance!.Capture();
            *output = new NativePerformanceSnapshot
            {
                CpuUsagePercent = snapshot.CpuUsagePercent,
                WorkingSetBytes = snapshot.WorkingSetBytes,
                ManagedHeapBytes = snapshot.ManagedHeapBytes,
                CacheReservedBytes = snapshot.CacheReservedBytes,
                CacheLimitBytes = snapshot.CacheLimitBytes,
                ActiveDiskOperations = snapshot.ActiveDiskOperations,
                CompletedDiskOperations = snapshot.CompletedDiskOperations
            };

            return 0;
        }
        catch
        {
            return -3;
        }
        finally
        {
            Release();
        }
    }

    [UnmanagedCallersOnly(EntryPoint = "vp_try_reserve_memory", CallConvs = new[] { typeof(CallConvCdecl) })]
    public static int TryReserveMemory(long bytes)
    {
        if (!TryAcquire(out VoidPerformance? performance))
        {
            return -2;
        }

        try
        {
            return performance!.Memory.TryReserve(bytes) ? 1 : 0;
        }
        catch
        {
            return -1;
        }
        finally
        {
            Release();
        }
    }

    [UnmanagedCallersOnly(EntryPoint = "vp_release_memory", CallConvs = new[] { typeof(CallConvCdecl) })]
    public static int ReleaseMemory(long bytes)
    {
        if (!TryAcquire(out VoidPerformance? performance))
        {
            return -2;
        }

        try
        {
            performance!.Memory.Release(bytes);
            return 0;
        }
        catch
        {
            return -1;
        }
        finally
        {
            Release();
        }
    }

    [UnmanagedCallersOnly(EntryPoint = "vp_run_cpu_task", CallConvs = new[] { typeof(CallConvCdecl) })]
    public static int RunCpuTask(delegate* unmanaged[Cdecl]<nint, int> callback, nint context)
    {
        if (callback == null)
        {
            return -1;
        }

        if (!TryAcquire(out VoidPerformance? performance))
        {
            return -2;
        }

        nint callbackAddress = (nint)callback;

        try
        {
            performance!.Cpu.RunAsync(
                new[] { context },
                (item, token) =>
                {
                    token.ThrowIfCancellationRequested();
                    var nativeCallback = (delegate* unmanaged[Cdecl]<nint, int>)callbackAddress;
                    if (nativeCallback(item) != 0)
                    {
                        throw new InvalidOperationException("Native CPU callback failed.");
                    }

                    return ValueTask.CompletedTask;
                }
            ).GetAwaiter().GetResult();

            return 0;
        }
        catch
        {
            return -3;
        }
        finally
        {
            Release();
        }
    }

    [UnmanagedCallersOnly(EntryPoint = "vp_run_disk_task", CallConvs = new[] { typeof(CallConvCdecl) })]
    public static int RunDiskTask(delegate* unmanaged[Cdecl]<nint, int> callback, nint context)
    {
        if (callback is null)
        {
            return -1;
        }

        if (!TryAcquire(out VoidPerformance? performance))
        {
            return -2;
        }

        nint callbackAddress = (nint)callback;

        try
        {
            performance!.Disk.RunAsync(
                new[] { context },
                (item, token) =>
                {
                    token.ThrowIfCancellationRequested();
                    var nativeCallback = (delegate* unmanaged[Cdecl]<nint, int>)callbackAddress;
                    if (nativeCallback(item) != 0)
                    {
                        throw new InvalidOperationException("Native disk callback failed.");
                    }

                    return ValueTask.CompletedTask;
                }
            ).GetAwaiter().GetResult();

            return 0;
        }
        catch
        {
            return -3;
        }
        finally
        {
            Release();
        }
    }
}
