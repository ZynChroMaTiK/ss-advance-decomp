# Read-only Win32 clock diagnostic. No system timer-period or game-state changes.
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.Runtime.InteropServices;
public static class SsaRenderClockCheck {
 [DllImport("kernel32.dll")] static extern ulong GetTickCount64();
 [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
 static extern IntPtr CreateWaitableTimerExW(IntPtr attributes,string name,uint flags,uint access);
 [DllImport("kernel32.dll", SetLastError=true)]
 static extern bool SetWaitableTimer(IntPtr timer,ref long due,int period,IntPtr completion,IntPtr arg,bool resume);
 [DllImport("kernel32.dll")] static extern uint WaitForSingleObject(IntPtr handle,uint milliseconds);
 [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr handle);
 public static string Run(bool wait) {
  IntPtr handle=IntPtr.Zero;
  if(wait) {
   handle=CreateWaitableTimerExW(IntPtr.Zero,null,2,0x1f0003);
   if(handle==IntPtr.Zero)throw new System.ComponentModel.Win32Exception();
  }
  try {
   var steps=new SortedDictionary<ulong,int>();var timer=Stopwatch.StartNew();
   ulong last=GetTickCount64(),next=last,slowNext=last;double preciseNext=0;
   int transitions=0,draws=0,slowDraws=0,preciseDraws=0,polls=0;
   while(timer.Elapsed.TotalSeconds<1) {
    ulong now=GetTickCount64();double precise=timer.Elapsed.TotalMilliseconds;++polls;
    if(now!=last) {
     ulong delta=now-last;if(!steps.ContainsKey(delta))steps[delta]=0;
     steps[delta]++;last=now;transitions++;
    }
    if(now>=next){draws++;next=now+4;}
    if(now>=slowNext){slowDraws++;slowNext=now+16;}
    if(precise>=preciseNext){preciseDraws++;preciseNext=precise+4;}
    if(wait) {
     long due=-10000;
     if(!SetWaitableTimer(handle,ref due,0,IntPtr.Zero,IntPtr.Zero,false))throw new System.ComponentModel.Win32Exception();
     if(WaitForSingleObject(handle,5000)!=0)throw new Exception("Timer wait failed");
    }
   }
   string values="";
   foreach(var pair in steps){if(values.Length>0)values+=",";values+="\""+pair.Key+"\":"+pair.Value;}
   return "{\"high_resolution_wait\":"+(wait?"true":"false")+
    ",\"seconds\":"+timer.Elapsed.TotalSeconds.ToString("F6",CultureInfo.InvariantCulture)+
    ",\"polls\":"+polls+",\"tick_transitions\":"+transitions+
    ",\"tick_clock_deadlines\":"+draws+",\"tick_clock_16ms_deadlines\":"+slowDraws+",\"qpc_deadlines\":"+preciseDraws+
    ",\"tick_step_ms\":{"+values+"}}";
  } finally {if(handle!=IntPtr.Zero)CloseHandle(handle);}
 }
}
'@
foreach ($sample in 1..3) {
    [SsaRenderClockCheck]::Run($false)
    [SsaRenderClockCheck]::Run($true)
}
