# Arranca Lemon, le manda el atajo global y guarda una captura de la pantalla.
# Sirve para comprobar a ojo que la ventana coincide con la maqueta.
#
#   .\tools\captura.ps1 -Salida C:\ruta\captura.png [-Config Dev] [-Tema dark]
param(
  [string]$Salida = "$env:TEMP\lemon-captura.png",
  [string]$Config = 'Dev',
  [string]$Tema = '',
  [int]$EsperaArranqueMs = 2500,
  [int]$EsperaAperturaMs = 1400,
  [switch]$SinAtajo
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

$exe = Join-Path $PSScriptRoot "..\build\$Config\bin\lemon.exe"
if (-not (Test-Path $exe)) { throw "No existe $exe. Compila con: .\build.ps1 -Config $Config" }

# Lemon guarda sus datos aparte para no tocar la instalacion real.
$datos = Join-Path $env:TEMP 'lemon-captura-datos'
New-Item -ItemType Directory -Force $datos | Out-Null
$env:LEMON_DATA_DIR = $datos
if ($Tema) {
  Set-Content -Path (Join-Path $datos 'config.json') -Encoding utf8 `
    -Value ('{{"theme":"{0}","hotkey.open":"Alt+Space"}}' -f $Tema)
}

$proc = Start-Process -FilePath $exe -ArgumentList "--bandeja" -PassThru
try {
  Start-Sleep -Milliseconds $EsperaArranqueMs
  if (-not $SinAtajo) {
    # Alt + Espacio, que es el atajo predeterminado.
    [System.Windows.Forms.SendKeys]::SendWait('% ')
    Start-Sleep -Milliseconds $EsperaAperturaMs
  }

  $todo = [System.Windows.Forms.SystemInformation]::VirtualScreen
  $bmp = New-Object System.Drawing.Bitmap($todo.Width, $todo.Height)
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.CopyFromScreen($todo.Left, $todo.Top, 0, 0, $bmp.Size)
  $g.Dispose()
  $bmp.Save($Salida, [System.Drawing.Imaging.ImageFormat]::Png)
  $bmp.Dispose()
  Write-Output "Captura en $Salida ($($todo.Width)x$($todo.Height))"
} finally {
  if ($proc -and -not $proc.HasExited) { Stop-Process -Id $proc.Id -Force }
}
