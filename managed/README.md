# VOID Performance

The managed C# subsystem provides bounded background work and resource
accounting for VOID Player.

## Responsibilities

- **CPU:** run independent, non-real-time jobs with a bounded worker count.
- **Memory:** track reservations made by optional caches through
  `MemoryBudget`. It does not allocate, free, or forcibly trim process memory.
- **Disk:** limit concurrent file-system jobs. The default is two operations,
  with a maximum of four to avoid flooding slower drives.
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

Call `Memory.Release` when the associated cache entry is removed. The
scheduler callbacks must never be invoked from the audio callback.

## Integration status

This project currently builds as a .NET 8 managed library. The native Lua/C/C++
executable does not load it yet. A native hosting or NativeAOT integration
must be validated on Windows and Linux before the module can be considered
part of the standalone player. Until then, the native audio path remains
independent of the managed runtime.
