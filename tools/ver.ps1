# Arranca Lemon, escribe algo, y captura la ventana esté en el monitor que esté.
#
#   .\tools\ver.ps1 -Escribir "notepad" -Teclas "{DOWN}" -Salida C:\ruta\x.png
param(
  [string]$Escribir = '',
  [string]$Teclas = '',
  [string]$ClicEn = '',
  [string]$Salida = "$env:TEMP\lemon.png",
  [string]$Config = 'Release',
  [string]$Datos = '',
  [int]$EsperaArranqueMs = 6000,
  [switch]$NoReiniciar,
  # Con que combinacion se abre. Vacio arranca Lemon con la ventana ya abierta,
  # sin usar ningun atajo: es lo que hace falta cuando ya hay otro Lemon
  # corriendo que tiene tomado Alt+Espacio.
  [string]$Atajo = '% '
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class Raton {
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, uint dx, uint dy, uint d, IntPtr e);
  public static void ClicEn(int x, int y) {
    SetCursorPos(x, y);
    System.Threading.Thread.Sleep(150);
    mouse_event(0x0002, 0, 0, 0, IntPtr.Zero);
    mouse_event(0x0004, 0, 0, 0, IntPtr.Zero);
  }
}
public static class Ver {
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr l);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
}
'@

if (-not $Datos) { $Datos = Join-Path $env:TEMP 'lemon-demo2' }
New-Item -ItemType Directory -Force $Datos | Out-Null
$env:LEMON_DATA_DIR = $Datos

$script:pp = 0
$script:rect = $null
$cb = [Ver+EnumProc]{
  param($h, $l)
  $p = 0
  [Ver]::GetWindowThreadProcessId($h, [ref]$p) | Out-Null
  if ($p -eq $script:pp -and [Ver]::IsWindowVisible($h)) {
    $r = New-Object Ver+RECT
    [Ver]::GetWindowRect($h, [ref]$r) | Out-Null
    # Solo la ventana de verdad: Qt y la bandeja dejan auxiliares de 0 px.
    if (($r.R - $r.L) -ge 700) { $script:rect = $r }
  }
  return $true
}
function RectDeLaVentana {
  $script:rect = $null
  [Ver]::EnumWindows($cb, [IntPtr]::Zero) | Out-Null
  return $script:rect
}

$exe = Join-Path $PSScriptRoot "..\build\$Config\bin\lemon.exe"
if (-not (Test-Path $exe)) { throw "No existe $exe" }

$proc = $null
if ($NoReiniciar) {
  $proc = Get-Process lemon -ErrorAction SilentlyContinue | Select-Object -First 1
}
if (-not $proc) {
  # Un Lemon elevado no se puede parar desde aqui: se deja estar y se arranca
  # el nuestro al lado.
  Get-Process lemon -ErrorAction SilentlyContinue |
    Stop-Process -Force -ErrorAction SilentlyContinue
  Start-Sleep -Milliseconds 600
  if ($Atajo) {
    $proc = Start-Process $exe -ArgumentList "--bandeja" -PassThru
  } else {
    $proc = Start-Process $exe -PassThru
  }
  Start-Sleep -Milliseconds $EsperaArranqueMs
}
$script:pp = $proc.Id

if ($Atajo) {
  [System.Windows.Forms.SendKeys]::SendWait($Atajo)
  Start-Sleep -Milliseconds 1400
}
if ($Escribir) {
  [System.Windows.Forms.SendKeys]::SendWait($Escribir)
  Start-Sleep -Milliseconds 1500
}
if ($Teclas) {
  [System.Windows.Forms.SendKeys]::SendWait($Teclas)
  Start-Sleep -Milliseconds 1500
}
# Un clic en coordenadas de la ventana, para lo que no se alcanza con el teclado.
if ($ClicEn) {
  $r = RectDeLaVentana
  $xy = $ClicEn.Split(',')
  [Raton]::ClicEn($r.L + [int]$xy[0], $r.T + [int]$xy[1])
  Start-Sleep -Milliseconds 1500
}

# La ventana sale en el monitor donde este el cursor, asi que se le pregunta
# donde cayo en vez de suponerlo.
$r = RectDeLaVentana
if (-not $r) { throw "La ventana no esta abierta" }

$bmp = New-Object System.Drawing.Bitmap(($r.R - $r.L), ($r.B - $r.T))
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.CopyFromScreen($r.L, $r.T, 0, 0, $bmp.Size)
$g.Dispose()
$bmp.Save($Salida, [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
Write-Output "Captura en $Salida (ventana en $($r.L),$($r.T))"
