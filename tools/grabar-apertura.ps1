# Graba la apertura de Lemon fotograma a fotograma para poder compararla con la
# maqueta. Deja los PNG numerados en la carpeta de salida.
#
#   .\tools\grabar-apertura.ps1 -Salida C:\ruta [-Fotogramas 14] [-CadaMs 45]
param(
  [string]$Salida = "$env:TEMP\lemon-apertura",
  [string]$Config = 'Dev',
  [int]$Fotogramas = 14,
  [int]$CadaMs = 45,
  [string]$Tema = 'dark'
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class W2 {
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr l);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
}
'@

function RectVentana([int]$idProceso) {
  $script:pidB = $idProceso
  $script:res = $null
  $cb = [W2+EnumProc]{
    param($h, $l)
    $p = 0
    [W2]::GetWindowThreadProcessId($h, [ref]$p) | Out-Null
    if ($p -eq $script:pidB -and [W2]::IsWindowVisible($h)) {
      $r = New-Object W2+RECT
      [W2]::GetWindowRect($h, [ref]$r) | Out-Null
      if (($r.R - $r.L) -ge 800 -and ($r.B - $r.T) -ge 600) {
        $script:res = [pscustomobject]@{ X = $r.L; Y = $r.T; W = $r.R - $r.L; A = $r.B - $r.T }
      }
    }
    return $true
  }
  [W2]::EnumWindows($cb, [IntPtr]::Zero) | Out-Null
  return $script:res
}

$exe = Join-Path $PSScriptRoot "..\build\$Config\bin\lemon.exe"
if (-not (Test-Path $exe)) { throw "No existe $exe" }
New-Item -ItemType Directory -Force $Salida | Out-Null
Get-ChildItem $Salida -Filter '*.png' | Remove-Item -Force

$datos = Join-Path $env:TEMP 'lemon-grabar-datos'
New-Item -ItemType Directory -Force $datos | Out-Null
Set-Content -Path (Join-Path $datos 'config.json') -Encoding utf8 `
  -Value ('{{"theme":"{0}","hotkey.open":"Alt+Space"}}' -f $Tema)
$env:LEMON_DATA_DIR = $datos

$proc = Start-Process -FilePath $exe -ArgumentList "--bandeja" -PassThru
try {
  Start-Sleep -Milliseconds 2500

  # Primero se abre una vez para saber donde cae la ventana, y se cierra.
  [System.Windows.Forms.SendKeys]::SendWait('% ')
  Start-Sleep -Milliseconds 1200
  $r = RectVentana $proc.Id
  if (-not $r) { throw "La ventana no llego a abrirse" }
  [System.Windows.Forms.SendKeys]::SendWait('{ESC}')
  Start-Sleep -Milliseconds 800

  # Y ahora se graba la apertura de verdad, solo el trozo de la ventana.
  # Los fotogramas se quedan en memoria y se guardan al final: guardar un PNG
  # cuesta mas que el intervalo entre fotogramas y falsearia el muestreo.
  $buffer = @()
  for ($i = 0; $i -lt $Fotogramas; $i++) {
    $buffer += ,(New-Object System.Drawing.Bitmap($r.W, $r.A))
  }
  $marcas = New-Object int[] $Fotogramas

  $crono = [System.Diagnostics.Stopwatch]::StartNew()
  [System.Windows.Forms.SendKeys]::SendWait('% ')

  for ($i = 0; $i -lt $Fotogramas; $i++) {
    $objetivo = $i * $CadaMs
    while ($crono.ElapsedMilliseconds -lt $objetivo) { }
    $marcas[$i] = [int]$crono.ElapsedMilliseconds
    $g = [System.Drawing.Graphics]::FromImage($buffer[$i])
    $g.CopyFromScreen($r.X, $r.Y, 0, 0, $buffer[$i].Size)
    $g.Dispose()
  }

  for ($i = 0; $i -lt $Fotogramas; $i++) {
    $buffer[$i].Save((Join-Path $Salida ("{0:d2}-{1:d4}ms.png" -f $i, $marcas[$i])),
                     [System.Drawing.Imaging.ImageFormat]::Png)
    $buffer[$i].Dispose()
  }
  Write-Output "Fotogramas en $Salida (ventana $($r.W)x$($r.A) en $($r.X),$($r.Y))"
} finally {
  if ($proc -and -not $proc.HasExited) { Stop-Process -Id $proc.Id -Force }
}
