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
 private static VoidPerformance? GetPerformance() => Volatile.Read(ref _performance);

 [UnmanagedCallersOnly(EntryPoint="vp_initialize", CallConvs=new[] { typeof(CallConvCdecl) })]
 public static int Initialize(int cpuWorkers,int diskConcurrency,long cacheBudgetBytes)
 {
  try { lock(Sync) { _performance ??= new VoidPerformance(cpuWorkers>0?cpuWorkers:null,diskConcurrency>0?diskConcurrency:2,cacheBudgetBytes>=0?cacheBudgetBytes:64L*1024*1024); } return 0; }
  catch { return -1; }
 }
 [UnmanagedCallersOnly(EntryPoint="vp_shutdown", CallConvs=new[] { typeof(CallConvCdecl) })]
 public static void Shutdown() { lock(Sync) _performance=null; }

 [UnmanagedCallersOnly(EntryPoint="vp_capture", CallConvs=new[] { typeof(CallConvCdecl) })]
 public static int Capture(NativePerformanceSnapshot* output)
 {
  if(output is null) return -1;
  try {
   var p=GetPerformance(); if(p is null) return -2;
   var s=p.Capture();
   *output=new NativePerformanceSnapshot { CpuUsagePercent=s.CpuUsagePercent, WorkingSetBytes=s.WorkingSetBytes, ManagedHeapBytes=s.ManagedHeapBytes, CacheReservedBytes=s.CacheReservedBytes, CacheLimitBytes=s.CacheLimitBytes, ActiveDiskOperations=s.ActiveDiskOperations, CompletedDiskOperations=s.CompletedDiskOperations };
   return 0;
  } catch { return -3; }
 }
 [UnmanagedCallersOnly(EntryPoint="vp_try_reserve_memory", CallConvs=new[] { typeof(CallConvCdecl) })]
 public static int TryReserveMemory(long bytes) { try { return GetPerformance()?.Memory.TryReserve(bytes)==true?1:0; } catch { return -1; } }
 [UnmanagedCallersOnly(EntryPoint="vp_release_memory", CallConvs=new[] { typeof(CallConvCdecl) })]
 public static int ReleaseMemory(long bytes) { try { var p=GetPerformance(); if(p is null)return -2; p.Memory.Release(bytes); return 0; } catch { return -1; } }

 [UnmanagedCallersOnly(EntryPoint="vp_run_cpu_task", CallConvs=new[] { typeof(CallConvCdecl) })]
 public static int RunCpuTask(delegate* unmanaged[Cdecl]<nint,int> callback,nint context)
 {
  if(callback is null)return -1;
  try { var p=GetPerformance(); if(p is null)return -2;
   p.Cpu.RunAsync(new[]{context},(item,token)=>{ token.ThrowIfCancellationRequested(); if(callback(item)!=0)throw new InvalidOperationException(); return ValueTask.CompletedTask; }).GetAwaiter().GetResult();
   return 0;
  } catch { return -3; }
 }
 [UnmanagedCallersOnly(EntryPoint="vp_run_disk_task", CallConvs=new[] { typeof(CallConvCdecl) })]
 public static int RunDiskTask(delegate* unmanaged[Cdecl]<nint,int> callback,nint context)
 {
  if(callback is null)return -1;
  try { var p=GetPerformance(); if(p is null)return -2;
   p.Disk.RunAsync(new[]{context},(item,token)=>{ token.ThrowIfCancellationRequested(); if(callback(item)!=0)throw new InvalidOperationException(); return ValueTask.CompletedTask; }).GetAwaiter().GetResult();
   return 0;
  } catch { return -3; }
 }
}