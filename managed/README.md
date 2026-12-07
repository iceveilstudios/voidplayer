# VOID Managed

Experimental C# module for non-real-time CPU work in VOID Player.

## Current scope

- Bounded parallel work scheduling.
- Defaults to leaving one logical processor available when possible.
- Supports cancellation.
- Uses only the .NET base class library.

## Important

This module is an isolated prototype. It is not connected to the audio callback,
the C engine, the C++ layer, or the Python application yet.

Keep real-time audio processing in C. Do not call this scheduler from the audio
callback: managed scheduling and garbage collection do not provide hard
real-time guarantees.

The module targets .NET 8 and can be built on Windows and Linux:

```sh
dotnet build managed/Void.Managed/Void.Managed.csproj --configuration Release
```

No performance improvement is assumed. Benchmark the actual workloads before
connecting this module to the engine.
