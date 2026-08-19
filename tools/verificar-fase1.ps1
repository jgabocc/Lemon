# Comprueba a mano lo que las pruebas unitarias no pueden: que el atajo abre y
# cierra, que el clic fuera cierra, que Esc cierra y que Lemon no aparece en la
# barra de tareas.
#
#   .\tools\verificar-fase1.ps1 [-Config Dev]
param([string]$Config = 'Dev')
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms

Add-Type @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class Win {
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr l);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", EntryPoint="GetWindowLongPtrW")] public static extern IntPtr GetWindowLongPtr(IntPtr h, int i);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, uint x, uint y, uint d, UIntPtr e);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
}
'@

$script:GWL_EXSTYLE = -20
$WS_EX_TOOLWINDOW = 0x00000080
$WS_EX_APPWINDOW  = 0x00040000
$WS_EX_TOPMOST    = 0x00000008

function Ventanas([int]$idProceso) {
  # El callback lo invoca codigo nativo, asi que no ve las variables locales de
  # esta funcion: todo lo que necesita va en el ambito del script.
  $script:pidBuscado = $idProceso
  $script:encontradas = New-Object System.Collections.ArrayList
  $cb = [Win+EnumProc]{
    param($h, $l)
    $p = 0
    [Win]::GetWindowThreadProcessId($h, [ref]$p) | Out-Null
    if ($p -eq $script:pidBuscado -and [Win]::IsWindowVisible($h)) {
      $r0 = New-Object Win+RECT
      [Win]::GetWindowRect($h, [ref]$r0) | Out-Null
      # Qt y la bandeja dejan ventanas auxiliares de 0 px: no cuentan.
      if (($r0.R - $r0.L) -lt 100 -or ($r0.B - $r0.T) -lt 100) { return $true }
      $sb = New-Object Text.StringBuilder 256
      [Win]::GetWindowTextW($h, $sb, 256) | Out-Null
      $cn = New-Object Text.StringBuilder 256
      [Win]::GetClassNameW($h, $cn, 256) | Out-Null
      $rect = New-Object Win+RECT
      [Win]::GetWindowRect($h, [ref]$rect) | Out-Null
      $null = $script:encontradas.Add([pscustomobject]@{
        H = $h; Titulo = $sb.ToString(); Clase = $cn.ToString()
        Ex = [int64][Win]::GetWindowLongPtr($h, $script:GWL_EXSTYLE)
        X = $rect.L; Y = $rect.T; W = $rect.R - $rect.L; A = $rect.B - $rect.T
      })
    }
    return $true
  }
  [Win]::EnumWindows($cb, [IntPtr]::Zero) | Out-Null
  return $script:encontradas.ToArray()
}

$exe = Join-Path $PSScriptRoot "..\build\$Config\bin\lemon.exe"
if (-not (Test-Path $exe)) { throw "No existe $exe" }

$datos = Join-Path $env:TEMP 'lemon-verif-datos'
New-Item -ItemType Directory -Force $datos | Out-Null
Remove-Item (Join-Path $datos 'config.json') -ErrorAction SilentlyContinue
$env:LEMON_DATA_DIR = $datos

$fallos = @()
function Comprobar($nombre, $ok, $detalle = '') {
  if ($ok) { Write-Output "  OK    $nombre" }
  else { Write-Output "  FALLA $nombre $detalle"; $script:fallos += $nombre }
}

$proc = Start-Process -FilePath $exe -ArgumentList "--bandeja" -PassThru
try {
  Start-Sleep -Milliseconds 2500

  Write-Output "1. Al arrancar no hay ventana"
  Comprobar "sin ventana visible al arrancar" (@(Ventanas $proc.Id).Count -eq 0)

  Write-Output "2. El atajo global abre"
  [System.Windows.Forms.SendKeys]::SendWait('% ')
  Start-Sleep -Milliseconds 1200
  $v = @(Ventanas $proc.Id)
  Comprobar "el atajo abre la ventana" ($v.Count -ge 1) "(vio $($v.Count))"

  if ($v.Count -ge 1) {
    $w = $v[0]
    Write-Output "   ventana: $($w.W) x $($w.A) en ($($w.X), $($w.Y))  clase=$($w.Clase)"
    Comprobar "tamano 820 x 650" ($w.W -eq 820 -and $w.A -eq 650) "(vio $($w.W)x$($w.A))"
    Comprobar "no sale en la barra de tareas" `
      ((($w.Ex -band $WS_EX_TOOLWINDOW) -ne 0) -and (($w.Ex -band $WS_EX_APPWINDOW) -eq 0))
    Comprobar "siempre encima" (($w.Ex -band $WS_EX_TOPMOST) -ne 0)

    $punto = New-Object System.Drawing.Point -ArgumentList ([int]($w.X + 410)), ([int]($w.Y + 10))
    $pantalla = [System.Windows.Forms.Screen]::FromPoint($punto)
    $area = $pantalla.WorkingArea
    $centrado = [Math]::Abs(($w.X - $area.X) - [int](($area.Width - 820) / 2))
    Comprobar "centrada arriba en su monitor" ($centrado -le 1 -and $w.Y -eq $area.Y) `
      "(desvio $centrado px, y=$($w.Y) vs $($area.Y))"
  }

  Write-Output "3. El atajo global cierra"
  [System.Windows.Forms.SendKeys]::SendWait('% ')
  Start-Sleep -Milliseconds 900
  Comprobar "el atajo vuelve a cerrar" (@(Ventanas $proc.Id).Count -eq 0)

  Write-Output "4. Esc cierra"
  [System.Windows.Forms.SendKeys]::SendWait('% ')
  Start-Sleep -Milliseconds 1200
  if (@(Ventanas $proc.Id).Count -ge 1) {
    [System.Windows.Forms.SendKeys]::SendWait('{ESC}')
    Start-Sleep -Milliseconds 900
    Comprobar "Esc cierra" (@(Ventanas $proc.Id).Count -eq 0)
  } else { Comprobar "Esc cierra" $false "(no llego a abrirse)" }

  Write-Output "5. El clic fuera cierra"
  [System.Windows.Forms.SendKeys]::SendWait('% ')
  Start-Sleep -Milliseconds 1200
  $v = @(Ventanas $proc.Id)
  if ($v.Count -ge 1) {
    $w = $v[0]
    # Se clica sobre una ventanita propia, para no tocar nada del escritorio.
    $puntoW = New-Object System.Drawing.Point -ArgumentList ([int]($w.X + 410)), ([int]($w.Y + 10))
    $pant = [System.Windows.Forms.Screen]::FromPoint($puntoW)
    $blanco = New-Object System.Windows.Forms.Form
    $blanco.FormBorderStyle = 'None'
    $blanco.StartPosition = 'Manual'
    $blanco.TopMost = $true
    $blanco.Size = New-Object System.Drawing.Size -ArgumentList 220, 120
    $blanco.Location = New-Object System.Drawing.Point -ArgumentList `
      ([int]($pant.WorkingArea.X + 20)), ([int]($pant.WorkingArea.Y + $pant.WorkingArea.Height - 200))
    $blanco.Show()
    [System.Windows.Forms.Application]::DoEvents()
    Start-Sleep -Milliseconds 300

    [Win]::SetCursorPos($blanco.Location.X + 110, $blanco.Location.Y + 60) | Out-Null
    Start-Sleep -Milliseconds 150
    [Win]::mouse_event(0x0002, 0, 0, 0, [UIntPtr]::Zero)   # boton izquierdo abajo
    [Win]::mouse_event(0x0004, 0, 0, 0, [UIntPtr]::Zero)   # y arriba
    Start-Sleep -Milliseconds 900
    Comprobar "el clic fuera cierra" (@(Ventanas $proc.Id).Count -eq 0)
    $blanco.Close(); $blanco.Dispose()
  } else { Comprobar "el clic fuera cierra" $false "(no llego a abrirse)" }

  Write-Output ""
  if ($fallos.Count -eq 0) { Write-Output "FASE 1: TODO OK" }
  else { Write-Output "FASE 1: FALLAN $($fallos.Count) -> $($fallos -join ', ')" }
} finally {
  if ($proc -and -not $proc.HasExited) { Stop-Process -Id $proc.Id -Force }
}
if ($fallos.Count -ne 0) { exit 1 }
