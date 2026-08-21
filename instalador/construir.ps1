# Arma el instalador de Lemon a partir de lo que hay compilado.
#
#   .\instalador\construir.ps1                 usa build\Release
#   .\instalador\construir.ps1 -Config RelDev
#
# Sale un unico archivo: instalador\Lemon-<version>.msi
#
# Antes de llamar aqui tiene que estar compilado y publicado el puente:
#   .\build.ps1 -Config Release
param(
  [string]$Config = 'Release',
  [string]$Raiz = (Split-Path -Parent $PSScriptRoot),
  # Donde dejarlo. Vacio = junto a este script.
  #   .\instalador\construir.ps1 -Escritorio
  [string]$Destino = '',
  [switch]$Escritorio
)
$ErrorActionPreference = 'Stop'

# WiX es una herramienta de .NET y ninguno de los dos suele estar en el PATH.
$dotnet = Join-Path $env:LOCALAPPDATA 'Microsoft\dotnet'
if (Test-Path $dotnet) {
  $env:DOTNET_ROOT = $dotnet
  $env:PATH = "$dotnet;$env:PATH"
}
$herramientas = Join-Path $env:USERPROFILE '.dotnet\tools'
if (Test-Path $herramientas) { $env:PATH = "$herramientas;$env:PATH" }
if (-not (Get-Command wix -ErrorAction SilentlyContinue)) {
  throw "No se encuentra WiX. Instalalo con: dotnet tool install --global wix --version 5.0.2"
}

$bin = Join-Path $Raiz "build\$Config\bin"
$puente = Join-Path $Raiz 'build\psbridge'
$arte = Join-Path $PSScriptRoot 'arte'
$icono = Join-Path $Raiz 'app\resources\lemon.ico'

foreach ($sitio in @($bin, $puente, $arte, $icono)) {
  if (-not (Test-Path $sitio)) { throw "Falta $sitio" }
}
foreach ($imprescindible in @('lemon.exe', 'lemon-indexador.exe', 'cli\lemon.exe')) {
  if (-not (Test-Path (Join-Path $bin $imprescindible))) {
    throw "Falta $imprescindible en $bin. Compila primero: .\build.ps1 -Config $Config"
  }
}

# La version sale del CMakeLists, para no tenerla escrita en dos sitios.
$cmake = Get-Content (Join-Path $Raiz 'CMakeLists.txt') -Raw
if ($cmake -notmatch 'project\(Lemon\s+VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)') {
  throw 'No se pudo leer la version del CMakeLists.txt'
}
$version = $Matches[1]

if ($Escritorio) { $Destino = [Environment]::GetFolderPath('Desktop') }
if (-not $Destino) { $Destino = $PSScriptRoot }
if (-not (Test-Path $Destino)) { throw "No existe $Destino" }
$msi = Join-Path $Destino "Lemon-$version.msi"

# El archivo de simbolos se queda aqui, nunca junto al MSI.
#
# WiX lo deja al lado del paquete si no se le dice otra cosa, y entonces en el
# escritorio aparecen dos archivos donde solo tiene que haber uno. Se guarda
# porque sirve para generar parches sobre esta version, pero no es cosa de
# nadie mas.
$simbolos = Join-Path $PSScriptRoot "Lemon-$version.wixpdb"

Write-Output "Lemon $version  ->  $msi"

# `-arch x64` importa: sin eso el paquete sale de 32 bits y %ProgramFiles%
# apunta a la carpeta de los programas viejos.
& wix build `
  (Join-Path $PSScriptRoot 'Lemon.wxs') `
  -arch x64 `
  -ext WixToolset.Util.wixext `
  -ext WixToolset.UI.wixext `
  -d "Version=$version" `
  -d "Bin=$bin" `
  -d "Puente=$puente" `
  -d "Arte=$arte" `
  -d "Icono=$icono" `
  -culture es-ES `
  -pdb $simbolos `
  -o $msi
if ($LASTEXITCODE -ne 0) { throw 'Fallo la construccion del instalador' }

$mb = [math]::Round((Get-Item $msi).Length / 1MB, 1)
Write-Output "OK  $msi  ($mb MB)"
Write-Output "    (los simbolos, aparte: $simbolos)"
