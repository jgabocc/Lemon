# Compila Lemon. Uso:  .\build.ps1 [-Config Debug|Release] [-Target <nombre>] [-Clean] [-Test]
param(
  [string]$Config = 'Debug',
  [string]$Target = '',
  [switch]$Clean,
  [switch]$Test
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot

$vs      = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools'
$cmake   = "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$ninja   = "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
$qtRoot  = 'C:\Qt\6.8.3\msvc2022_64'
if ($env:LEMON_QT_ROOT) { $qtRoot = $env:LEMON_QT_ROOT }

if (-not (Test-Path $cmake))  { throw "No se encontro CMake en $cmake" }
if (-not (Test-Path $qtRoot)) { throw "No se encontro Qt en $qtRoot (define LEMON_QT_ROOT)" }

# --- entorno MSVC x64 (VsDevCmd escribe las variables y las importamos) ---
if (-not $env:LEMON_MSVC_READY) {
  $vsdev = "$vs\Common7\Tools\VsDevCmd.bat"
  # VsDevCmd busca vswhere en el PATH; el instalador no siempre lo deja ahi.
  $inst = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer'
  $vswhere = Join-Path $inst 'vswhere.exe'
  if ((Test-Path $vswhere) -and ($env:Path -notlike "*$inst*")) {
    $env:Path = "$inst;$env:Path"
  }
  $lines = & "$env:ComSpec" /c "`"$vsdev`" -arch=x64 -host_arch=x64 -no_logo && set"
  foreach ($l in $lines) {
    if ($l -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($matches[1])" -Value $matches[2] }
  }
  $env:LEMON_MSVC_READY = '1'
}

$build = Join-Path $root "build\$Config"
if ($Clean -and (Test-Path $build)) { Remove-Item -Recurse -Force $build }

# "Dev" y "RelDev" compilan sin elevacion para poder ejecutar Lemon durante el
# desarrollo sin que Windows pida permisos en cada arranque. "RelDev" es ademas
# optimizado, que es como hay que mirar la fluidez de las animaciones.
$tipo = switch ($Config) { 'Dev' { 'Debug' } 'RelDev' { 'Release' } default { $Config } }
$elevacion = if ($Config -in @('Dev', 'RelDev')) { 'OFF' } else { 'ON' }

& $cmake -S $root -B $build -G Ninja `
  "-DCMAKE_MAKE_PROGRAM=$ninja" `
  "-DCMAKE_BUILD_TYPE=$tipo" `
  "-DCMAKE_PREFIX_PATH=$qtRoot" `
  "-DLEMON_ELEVACION=$elevacion" `
  -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl
if ($LASTEXITCODE -ne 0) { throw "Fallo la configuracion de CMake" }

$buildArgs = @('--build', $build)
if ($Target) { $buildArgs += @('--target', $Target) }
& $cmake @buildArgs
if ($LASTEXITCODE -ne 0) { throw "Fallo la compilacion" }

if ($Test) {
  $ctest = Join-Path (Split-Path $cmake) 'ctest.exe'
  Push-Location $build
  try {
    & $ctest --output-on-failure -C $Config
    if ($LASTEXITCODE -ne 0) { throw "Fallaron las pruebas" }
  } finally { Pop-Location }
}
# --- el puente de comandos ---
#
# Es un programa aparte, en .NET, y no lo compila CMake. Se publica una sola vez
# en build\psbridge: desde ahi lo encuentran tanto Debug como Release.
if (-not $SinPuente) {
  $puente = Join-Path $root 'build\psbridge\lemon-psbridge.exe'
  $fuentes = Get-ChildItem (Join-Path $root 'psbridge') -File -Recurse -Include *.cs,*.csproj -ErrorAction SilentlyContinue
  $masNuevo = ($fuentes | Sort-Object LastWriteTime -Descending | Select-Object -First 1).LastWriteTime
  $hayQue = -not (Test-Path $puente)
  if (-not $hayQue -and $masNuevo) {
    $hayQue = $masNuevo -gt (Get-Item $puente).LastWriteTime
  }

  if ($hayQue) {
    $dotnet = 'dotnet'
    if (-not (Get-Command dotnet -ErrorAction SilentlyContinue)) {
      $suyo = Join-Path $env:LOCALAPPDATA 'Microsoft\dotnet\dotnet.exe'
      if (Test-Path $suyo) { $dotnet = $suyo }
    }
    if (Get-Command $dotnet -ErrorAction SilentlyContinue) {
      Write-Host "Publicando el puente de comandos..."
      & $dotnet publish (Join-Path $root 'psbridge\lemon-psbridge.csproj') `
        -c Release -o (Join-Path $root 'build\psbridge') --nologo -v quiet
      if ($LASTEXITCODE -ne 0) { throw "Fallo la publicacion del puente de comandos" }
    } else {
      Write-Warning "Sin .NET 8: Lemon compila igual, pero sin sesion de comandos."
    }
  }
}

Write-Host "OK -> $build"
