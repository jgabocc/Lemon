# Compila Lemon, y si se pide arma tambien el instalador.
#
#   .\build.ps1 -Config Release              solo compilar
#   .\build.ps1 -Config Release -Msi         compilar y sacar el MSI
#   .\build.ps1 -Config Release -Msi -Desktop   el MSI, en el escritorio
#
# El instalador estaba antes en installer\construir.ps1. Eran dos scripts para
# una sola cosa -sacar lo que se entrega- y obligaban a acordarse del orden.
param(
  [string]$Config = 'Debug',
  [string]$Target = '',
  [switch]$Clean,
  [switch]$Test,
  # El paquete. Sale en installer\ salvo que se diga otra cosa.
  [switch]$Msi,
  [switch]$Desktop,
  [string]$MsiOut = '',
  # El idioma de las pantallas del instalador.
  [string]$Culture = 'es-ES',
  # La wiki, generada del repositorio. Nadie edita HTML a mano.
  [switch]$Wiki,
  [string]$WikiOut = ''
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

# ---------------------------------------------------------------------------
# La wiki
# ---------------------------------------------------------------------------
#
# El texto vive en Markdown, en el repositorio, versionado. La wiki se genera:
# si fuera la fuente, se editaria en el navegador, dejaria de estar en Git y se
# desincronizaria del codigo en un mes.
if ($Wiki) {
  $generador = Join-Path $build 'bin\lemon-wiki.exe'
  if (-not (Test-Path $generador)) { throw "Falta $generador" }

  if (-not $WikiOut) { $WikiOut = Join-Path $root 'build\wiki' }
  & $generador --from $root --to $WikiOut
  if ($LASTEXITCODE -ne 0) { throw 'Fallo la construccion de la wiki' }
  # Y junto a Lemon, que es donde la busca el boton de Ayuda. Sin esto la ayuda
  # existe pero solo la encuentra quien sepa donde mirar, que es lo mismo que no
  # tenerla.
  $ayuda = Join-Path $build 'bin\ayuda'
  if (Test-Path $ayuda) { Remove-Item $ayuda -Recurse -Force }
  New-Item -ItemType Directory -Force $ayuda | Out-Null
  Copy-Item (Join-Path $WikiOut '*') $ayuda -Recurse -Force

  Write-Host "OK  $WikiOut"
}

# ---------------------------------------------------------------------------
# El instalador
# ---------------------------------------------------------------------------
if ($Msi) {
  # WiX es una herramienta de .NET y ninguno de los dos suele estar en el PATH.
  $dotnetRoot = Join-Path $env:LOCALAPPDATA 'Microsoft\dotnet'
  if (Test-Path $dotnetRoot) {
    $env:DOTNET_ROOT = $dotnetRoot
    $env:PATH = "$dotnetRoot;$env:PATH"
  }
  $herramientas = Join-Path $env:USERPROFILE '.dotnet\tools'
  if (Test-Path $herramientas) { $env:PATH = "$herramientas;$env:PATH" }
  if (-not (Get-Command wix -ErrorAction SilentlyContinue)) {
    throw "No se encuentra WiX. Instalalo con: dotnet tool install --global wix --version 5.0.2"
  }

  $instalador = Join-Path $root 'installer'
  $bin    = Join-Path $build 'bin'
  $puente = Join-Path $root 'build\psbridge'
  $arte   = Join-Path $instalador 'arte'
  $icono  = Join-Path $root 'app\resources\lemon.ico'

  foreach ($sitio in @($bin, $puente, $arte, $icono)) {
    if (-not (Test-Path $sitio)) { throw "Falta $sitio" }
  }
  foreach ($imprescindible in @('lemon.exe', 'lemon-indexador.exe', 'cli\lemon.exe')) {
    if (-not (Test-Path (Join-Path $bin $imprescindible))) {
      throw "Falta $imprescindible en $bin"
    }
  }

  # La version sale del CMakeLists, para no tenerla escrita en dos sitios.
  $listas = Get-Content (Join-Path $root 'CMakeLists.txt') -Raw
  if ($listas -notmatch 'project\(Lemon\s+VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)') {
    throw 'No se pudo leer la version del CMakeLists.txt'
  }
  $version = $Matches[1]

  if ($Desktop) { $MsiOut = [Environment]::GetFolderPath('Desktop') }
  if (-not $MsiOut) { $MsiOut = $instalador }
  if (-not (Test-Path $MsiOut)) { throw "No existe $MsiOut" }
  $paquete = Join-Path $MsiOut "Lemon-$version.msi"

  # El archivo de simbolos se queda en installer\, nunca junto al MSI.
  #
  # WiX lo deja al lado del paquete si no se le dice otra cosa, y entonces en el
  # escritorio aparecen dos archivos donde solo tiene que haber uno. Se guarda
  # porque sirve para generar parches sobre esta version, pero no es cosa de
  # nadie mas.
  $simbolos = Join-Path $instalador "Lemon-$version.wixpdb"

  # Las plantillas de directiva de grupo van dentro del paquete: quien
  # despliega las quiere donde esta todo lo demas.
  $politica = Join-Path $instalador 'politica'

  Write-Host "Lemon $version  ->  $paquete"

  # `-arch x64` importa: sin eso el paquete sale de 32 bits y %ProgramFiles%
  # apunta a la carpeta de los programas viejos.
  & wix build `
    (Join-Path $instalador 'Lemon.wxs') `
    -arch x64 `
    -ext WixToolset.Util.wixext `
    -ext WixToolset.UI.wixext `
    -d "Version=$version" `
    -d "Bin=$bin" `
    -d "Puente=$puente" `
    -d "Arte=$arte" `
    -d "Politica=$politica" `
    -d "Icono=$icono" `
    -culture $Culture `
    -pdb $simbolos `
    -o $paquete
  if ($LASTEXITCODE -ne 0) { throw 'Fallo la construccion del instalador' }

  $mb = [math]::Round((Get-Item $paquete).Length / 1MB, 1)
  Write-Host "OK  $paquete  ($mb MB)"
  Write-Host "    (los simbolos, aparte: $simbolos)"
}

