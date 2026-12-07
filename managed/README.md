# VOID Performance

The managed C# subsystem provides bounded background work, resource accounting
and process metrics for VOID Player.

## Responsibilities

- **CPU:** run independent, non-real-time jobs with a shared worker limit.
- **Memory:** track reservations made by optional caches through
  `MemoryBudget`. It does not allocate, free, or forcibly trim process memory.
- **Disk:** limit concurrent file-system jobs globally across all calls, with a
  maximum of four operations.
- **Monitoring:** sample process CPU usage, working-set memory, managed heap
  size, cache reservations, and disk scheduler activity.

## Basic use

```csharp
using Void.Managed;

var performance = new VoidPerformance();

if (performance.Memory.TryReserve(1024 * 1024))
{
    // Add the corresponding cache entry here.
}

PerformanceSnapshot snapshot = performance.Capture();
Console.WriteLine($"CPU: {snapshot.CpuUsagePercent:F1}%");
Console.WriteLine($"RAM: {snapshot.WorkingSetBytes} bytes");
```

Call `Memory.Release` when the associated cache entry is removed. Scheduler
callbacks must never be invoked from the real-time audio callback.

## Native integration status

The project is compiled by CMake as a .NET 10 NativeAOT static library and linked
to the native Lua executable through the C ABI in `native/void_performance.*`.
The Lua `performance` module currently exposes process metrics and cache-memory
reservations. Native C/C++ callers can submit CPU and disk callbacks.

This static-library integration is experimental: NativeAOT documents shared
libraries as the supported library model, while static linking requires
additional runtime/framework inputs and platform-specific initialization.
Windows and Linux builds must both pass before this subsystem is considered
validated. No managed runtime is intended to be installed separately on the
target machine.
