# Mide lo que consume Lemon: en reposo y trabajando.
#
#   .\tools\medir.ps1 -Segundos 40
#
# Saca una fila por muestra y un resumen al final, con el procesador, la memoria
# de verdad (la privada, no la compartida) y lo que cada proceso lee y escribe
# en disco. Se mide cada proceso por separado —la ventana, el indexador y el
# puente— porque lo que importa saber es quién se lleva la máquina.
param(
  [int]$Segundos = 30,
  [int]$CadaMs = 1000,
  [switch]$PorMuestra
)
$ErrorActionPreference = 'Stop'

Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class Io {
  [StructLayout(LayoutKind.Sequential)]
  public struct COUNTERS {
    public ulong Reads, Writes, Others, ReadBytes, WriteBytes, OtherBytes;
  }
  [DllImport("kernel32.dll", SetLastError=true)]
  public static extern bool GetProcessIoCounters(IntPtr h, out COUNTERS c);
}
'@

$nucleos = (Get-CimInstance Win32_ComputerSystem).NumberOfLogicalProcessors

function Muestra {
  $r = @{}
  foreach ($p in Get-Process | Where-Object { $_.ProcessName -like 'lemon*' }) {
    $io = New-Object Io+COUNTERS
    try { [void][Io]::GetProcessIoCounters($p.Handle, [ref]$io) } catch {}
    $r[$p.Id] = [pscustomobject]@{
      Nombre    = $p.ProcessName
      Cpu       = $p.TotalProcessorTime.TotalMilliseconds
      PrivadaMB = [math]::Round($p.PrivateMemorySize64 / 1MB, 1)
      TrabajoMB = [math]::Round($p.WorkingSet64 / 1MB, 1)
      LeidoMB   = [math]::Round($io.ReadBytes / 1MB, 1)
      EscritoMB = [math]::Round($io.WriteBytes / 1MB, 1)
      Hilos     = $p.Threads.Count
    }
  }
  return $r
}

Write-Output "Midiendo $Segundos s, una muestra cada $CadaMs ms. $nucleos nucleos logicos."
Write-Output ""

$primera = Muestra
$anterior = $primera
$picoCpu = @{}
$vueltas = [math]::Max(1, [int]($Segundos * 1000 / $CadaMs))

for ($i = 0; $i -lt $vueltas; $i++) {
  Start-Sleep -Milliseconds $CadaMs
  $ahora = Muestra

  foreach ($id in $ahora.Keys) {
    if (-not $anterior.ContainsKey($id)) { continue }
    # El procesador, en porcentaje de un nucleo: lo que se ha consumido entre
    # dos muestras dividido por el tiempo que ha pasado.
    $pct = [math]::Round(
      ($ahora[$id].Cpu - $anterior[$id].Cpu) / $CadaMs * 100, 1)
    if (-not $picoCpu.ContainsKey($id) -or $pct -gt $picoCpu[$id]) { $picoCpu[$id] = $pct }
    if ($PorMuestra) {
      Write-Output ("{0,-16} {1,6} cpu {2,5}%  privada {3,7} MB  leido {4,8} MB  escrito {5,8} MB" -f `
        $ahora[$id].Nombre, $id, $pct, $ahora[$id].PrivadaMB, $ahora[$id].LeidoMB, $ahora[$id].EscritoMB)
    }
  }
  $anterior = $ahora
}

Write-Output ""
Write-Output "--- resumen ---"
foreach ($id in $anterior.Keys) {
  $f = $anterior[$id]
  $cpuTotal = if ($primera.ContainsKey($id)) { $f.Cpu - $primera[$id].Cpu } else { $f.Cpu }
  $medio = [math]::Round($cpuTotal / ($Segundos * 1000) * 100, 1)
  $leido = if ($primera.ContainsKey($id)) { [math]::Round($f.LeidoMB - $primera[$id].LeidoMB, 1) } else { $f.LeidoMB }
  $escrito = if ($primera.ContainsKey($id)) { [math]::Round($f.EscritoMB - $primera[$id].EscritoMB, 1) } else { $f.EscritoMB }
  Write-Output ("{0,-16} {1,6}" -f $f.Nombre, $id)
  Write-Output ("   procesador   medio {0,5}%  pico {1,5}%  (de un nucleo)" -f $medio, $picoCpu[$id])
  Write-Output ("   memoria      privada {0,7} MB   en uso {1,7} MB   {2} hilos" -f $f.PrivadaMB, $f.TrabajoMB, $f.Hilos)
  Write-Output ("   disco        leido {0,8} MB   escrito {1,8} MB   en estos {2} s" -f $leido, $escrito, $Segundos)
}
