# Trae el navegador que Lemon entrega.
#
# ── por qué un guion y no «bájatelo de ahí» ─────────────────────────────────
#
# Porque una dependencia que se baja sin comprobar es una dependencia que
# alguien puede cambiar por el camino. Esto baja **una revisión concreta**,
# comprueba la suma **contra la que publica el origen** —no contra la del
# archivo que llegó, que siempre cuadra consigo mismo— y solo entonces la
# descomprime.
#
# Es la misma regla que `third_party/lua/PROCEDENCIA.md`, aplicada a algo que
# pesa mil veces más.
#
#   .\traer.ps1                  la revisión anotada en PROCEDENCIA.md
#   .\traer.ps1 -Revision 1687425
#   .\traer.ps1 -SoloMirar       dice qué bajaría y cuánto pesa, sin bajarlo
#
# ── EN ──────────────────────────────────────────────────────────────────────
# Fetches the browser Lemon ships. It downloads one specific revision, checks
# the hash against the one the origin publishes — not against the file that
# arrived, which always agrees with itself — and only then unpacks it.
param(
  [string]$Revision = '1687425',
  [switch]$SoloMirar,
  [switch]$Rehacer,
  # Quitar lo que no es el navegador sobre una copia ya bajada, sin volver a
  # bajarla. Es lo que se hace solo al final de una descarga normal.
  [switch]$SoloAligerar
)
$ErrorActionPreference = 'Stop'
$aqui = $PSScriptRoot

# ── lo que se tira, y por qué ───────────────────────────────────────────────
#
# Una compilación de instantánea trae el árbol de salida entero, no el
# navegador. Sin aligerar son 800 MB, y **343 de ellos son un binario de
# pruebas**: `interactive_ui_tests.exe` no tiene nada que ver con ejecutar
# Chromium.
#
# El resto son programas que solo usa un Chrome **instalado**: su propio
# instalador, los servicios de Windows que registra, el ayudante de
# notificaciones y los lanzadores de aplicaciones web. Un navegador embutido que
# arranca con un perfil desechable y muere al terminar la macro no llama a
# ninguno.
#
# Cada uno está aquí por su nombre y no por un patrón: un patrón se lleva por
# delante algo que sí hacía falta el día que Chromium renombra un archivo, y ese
# fallo aparece como «el navegador no arranca» sin decir por qué.
$loQueNoEsElNavegador = @(
  'interactive_ui_tests.exe',      # un binario de pruebas del árbol de Chromium
  'setup.exe',                     # el instalador de Chrome
  'mini_installer.exe',
  'elevation_service.exe',         # servicios que registra un Chrome instalado
  'elevated_tracing_service.exe',
  'notification_helper.exe',       # integración con el centro de notificaciones
  'chrome_pwa_launcher.exe',       # lanzadores de aplicaciones web instaladas
  'chrome_proxy.exe'
)

# Los idiomas que Lemon habla. Los otros cincuenta son cuarenta y ocho megas de
# traducciones de una interfaz que nadie va a mirar: el navegador corre
# automatizado, y cuando se ve, se ve en el idioma de quien lo mira.
$losIdiomasQueHablamos = @('en-US.pak', 'es.pak', 'es-419.pak')

function Aligerar($donde) {
  $antes = (Get-ChildItem -Path $donde -Recurse -File | Measure-Object Length -Sum).Sum

  foreach ($cual in $loQueNoEsElNavegador) {
    $ruta = Join-Path $donde $cual
    if (Test-Path $ruta) { Remove-Item $ruta -Force }
  }

  $idiomas = Join-Path $donde 'locales'
  if (Test-Path $idiomas) {
    Get-ChildItem -Path $idiomas -File |
      Where-Object { $losIdiomasQueHablamos -notcontains $_.Name } |
      Remove-Item -Force
  }

  $despues = (Get-ChildItem -Path $donde -Recurse -File | Measure-Object Length -Sum).Sum
  Write-Host ("  aligerado  {0:N1} MB -> {1:N1} MB" -f ($antes/1MB), ($despues/1MB))
  return $despues
}

if ($SoloAligerar) {
  if (-not (Test-Path (Join-Path $aqui 'chrome.exe'))) { throw "Aqui no hay ningun navegador" }
  $cuanto = Aligerar $aqui
  $version = (Get-Item (Join-Path $aqui 'chrome.exe')).VersionInfo.ProductVersion
  Write-Host ("Chromium $version, {0:N1} MB en disco." -f ($cuanto/1MB))
  return
}

# El almacén oficial de compilaciones del proyecto Chromium. **No es Chrome**:
# Chrome for Testing es más cómodo y son binarios de Google con las condiciones
# de Google, y esto se redistribuye dentro de un instalador. La razón entera
# está en PROCEDENCIA.md.
$almacen = 'https://commondatastorage.googleapis.com/chromium-browser-snapshots/Win_x64'
$catalogo = 'https://www.googleapis.com/storage/v1/b/chromium-browser-snapshots/o'
$comoSeLlama = 'chrome-win.zip'

$deDonde = "$almacen/$Revision/$comoSeLlama"
$ficha = "$catalogo/Win_x64%2F$Revision%2F$comoSeLlama"

Write-Host "Revision $Revision"
$publicado = Invoke-RestMethod -Uri $ficha -TimeoutSec 60
$mb = [math]::Round([int64]$publicado.size / 1MB, 1)
Write-Host "  origen  $deDonde"
Write-Host "  pesa    $mb MB comprimido"
Write-Host "  md5     $($publicado.md5Hash)   (lo publica el origen)"

if ($SoloMirar) { return }

$zip = Join-Path $aqui $comoSeLlama
$destino = Join-Path $aqui 'chrome.exe'
if ((Test-Path $destino) -and -not $Rehacer) {
  Write-Host "Ya esta. Usa -Rehacer para volver a bajarlo."
  return
}

if (-not (Test-Path $zip)) {
  Write-Host "Bajando..."
  # `Invoke-WebRequest` con barra de progreso tarda el triple en archivos
  # grandes: la barra se redibuja por cada trozo. Se apaga.
  $antes = $ProgressPreference
  $ProgressPreference = 'SilentlyContinue'
  try { Invoke-WebRequest -Uri $deDonde -OutFile $zip -TimeoutSec 1800 }
  finally { $ProgressPreference = $antes }
}

# ── la comprobación, que es todo el sentido de esto ────────────────────────
$mio = [Convert]::ToBase64String(
  [Security.Cryptography.MD5]::Create().ComputeHash([IO.File]::ReadAllBytes($zip)))
if ($mio -ne $publicado.md5Hash) {
  Remove-Item $zip -Force
  throw "La suma no cuadra: el origen dice $($publicado.md5Hash) y lo que llego da $mio. Se borro."
}
Write-Host "  suma    cuadra"

# La SHA-256, que es la que se anota: es la que se puede volver a comprobar
# dentro de dos anos sin depender de que el almacen siga contestando.
$sha = (Get-FileHash -Path $zip -Algorithm SHA256).Hash.ToLower()
Write-Host "  sha256  $sha"

Write-Host "Descomprimiendo..."
$temporal = Join-Path $aqui '_desempaquetando'
if (Test-Path $temporal) { Remove-Item $temporal -Recurse -Force }
Expand-Archive -Path $zip -DestinationPath $temporal -Force

# El zip trae todo dentro de `chrome-win\`. Se sube un nivel: la carpeta que se
# copia junto al programa tiene que tener `chrome.exe` en su raiz, que es donde
# `web/Chromium.cpp` lo busca.
$dentro = Join-Path $temporal 'chrome-win'
if (-not (Test-Path $dentro)) { throw "El zip no traia chrome-win\" }

Get-ChildItem -Path $aqui -Exclude 'PROCEDENCIA.md', 'traer.ps1', $comoSeLlama, '_desempaquetando' |
  Remove-Item -Recurse -Force
Get-ChildItem -Path $dentro | Move-Item -Destination $aqui -Force
Remove-Item $temporal -Recurse -Force
Remove-Item $zip -Force

if (-not (Test-Path $destino)) { throw "Falta chrome.exe despues de descomprimir" }

$cuanto = Aligerar $aqui
$version = (Get-Item $destino).VersionInfo.ProductVersion
Write-Host ""
Write-Host ("Listo. Chromium $version, {0:N1} MB en disco." -f ($cuanto/1MB))
Write-Host "Anota en PROCEDENCIA.md: revision $Revision, sha256 $sha, version $version."
