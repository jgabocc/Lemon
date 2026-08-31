# Compila Lemon, y si se pide arma tambien el instalador.
#
#   .\build.ps1 -Config Release              solo compilar
#   .\build.ps1 -Config Release -Msi         compilar y sacar el MSI
#   .\build.ps1 -Config Release -Msi -Desktop   el MSI, en el escritorio
#
# El paquete lleva dentro el navegador de Lemon Pie. Si no esta, `-Msi` se para
# y dice como traerlo: uno sin el depende de lo que tenga la maquina de quien lo
# abra. Para sacarlo a proposito sin navegador, `-SinNavegador`.
#
#   powershell -File third_party\chromium\traer.ps1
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
  # Sacar el paquete **a proposito** sin el navegador embutido. Existe para que
  # la salida de emergencia sea explicita y quede escrita, no para usarla.
  [switch]$SinNavegador,
  [switch]$Desktop,
  [string]$MsiOut = '',
  # El idioma de las pantallas del instalador.
  # El idioma de las pantallas que siguen viniendo de WiX -el arbol de
  # carpetas, el progreso, los errores-. Las nuestras las elige quien
  # instala en la primera pantalla, y de fabrica estan en ingles.
  [string]$Culture = 'en-US',
  # La wiki, generada del repositorio. Nadie edita HTML a mano.
  [switch]$Wiki,
  [string]$WikiOut = '',
  # Las capturas de la ayuda, hechas por el arnes de casos. Van antes que la
  # wiki y por eso estan aqui: el orden es lo que hay que no tener que recordar.
  [switch]$Capturas,
  # El icono de Windows y el arte del instalador, sacados del SVG del buscador.
  # Solo hace falta cuando cambia el dibujo: lo que sale se guarda en el
  # repositorio porque el .rc lo necesita para compilar.
  [switch]$Iconos,
  # El GIF del README: los fotogramas los saca el arnes y los monta
  # tools\gif.py. Como las capturas, no se graba a mano.
  [switch]$Gif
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
# El icono
# ---------------------------------------------------------------------------
#
# Habia dos limones: el del buscador, en `rodaja.svg`, y el que veia Windows,
# que redibujaba a mano un script aparte. El dibujo bueno cambio y la copia se
# quedo donde estaba, asi que la ventana ensenaba una marca y la barra de
# tareas, el instalador y el menu del clic derecho otra.
#
# Ahora sale todo del SVG. Esto se lanza cuando cambia el dibujo; el resto del
# tiempo lo vigila la prueba, que compara lo guardado con lo que sale hoy.
if ($Iconos) {
  $dibujante = Join-Path $build 'bin\lemon-iconos.exe'
  if (-not (Test-Path $dibujante)) { throw "Falta $dibujante" }
  & $dibujante --from $root
  if ($LASTEXITCODE -ne 0) { throw 'Fallo el dibujo de los iconos' }
  Write-Host 'OK  iconos -> vuelve a compilar para que el .rc los recoja'
}

# ---------------------------------------------------------------------------
# El GIF del README
# ---------------------------------------------------------------------------
#
# Un GIF grabado a mano se pudre igual que una captura a mano, y encima nadie
# sabe rehacerlo. Este lo saca el mismo arnes que prueba la ventana: el caso
# esta en `pruebas\gif` y lo que se ve se decide alli, no aqui.
if ($Gif) {
  $lemon = Join-Path $build 'bin\cli\lemon.exe'
  if (-not (Test-Path $lemon)) { throw "Falta $lemon" }
  $fotogramas = Join-Path $root 'build\gif'
  New-Item -ItemType Directory -Force $fotogramas | Out-Null
  Get-ChildItem (Join-Path $fotogramas '*.png') -ErrorAction SilentlyContinue |
    Remove-Item -Force
  # En la pantalla que diga LEMON_MONITOR, para no aparecer encima de lo que
  # alguien este haciendo.
  if (-not $env:LEMON_MONITOR) { $env:LEMON_MONITOR = '1' }
  $corrida = Start-Process -FilePath $lemon `
    -ArgumentList 'test','run',(Join-Path $root 'pruebas\gif') -PassThru -Wait
  if ($corrida.ExitCode -ne 0) { throw 'Fallaron los fotogramas del GIF' }
  & python (Join-Path $root 'tools\gif.py') $root
  if ($LASTEXITCODE -ne 0) { throw 'Fallo el montaje del GIF' }
}

# ---------------------------------------------------------------------------
# La wiki
# ---------------------------------------------------------------------------
#
# El texto vive en Markdown, en el repositorio, versionado. La wiki se genera:
# si fuera la fuente, se editaria en el navegador, dejaria de estar en Git y se
# desincronizaria del codigo en un mes.
# Las capturas, **antes** que la wiki.
#
# La ayuda se publica con sus imagenes dentro. Si alguien rehace la wiki sin
# rehacer las capturas, la pagina sale con las de antes y enseña un Lemon que ya
# no existe -y no se nota, porque la pagina se ve perfecta-. Aqui van en el
# orden correcto y no hay que acordarse de cual es.
#
# `-Capturas` sin `-Wiki` tambien vale: rehacer las imagenes y mirarlas antes de
# publicar nada es exactamente lo que hay que poder hacer.
if ($Capturas) {
  # ── el de consola, y no el de la ventana ──────────────────────────────
  #
  # Esto apuntaba a `bin\lemon.exe`, que es el ejecutable de la ventana. Y ese
  # **no entiende `test run`**: no mira los argumentos que no son opciones, asi
  # que abria un Lemon normal y se quedaba ahi.
  #
  # Y peor que quedarse: un Lemon normal no esta en modo de prueba, asi que
  # escaneaba el disco de verdad -que sin permisos de administrador falla- y
  # sacaba el recorrido de bienvenida por delante, esperando a que una persona
  # pulsara «Siguiente». Cinco minutos parado sin que nada dijera por que.
  #
  # `lemon test run` es una orden de consola. La corre la consola.
  $lemon = Join-Path $build 'bin\cli\lemon.exe'
  if (-not (Test-Path $lemon)) { throw "Falta $lemon" }

  $caso = Join-Path $root 'pruebas\capturas'
  if (-not $env:LEMON_MONITOR) { $env:LEMON_MONITOR = '1' }
  $corrida = Start-Process -FilePath $lemon -ArgumentList 'test','run',$caso -PassThru -Wait
  if ($corrida.ExitCode -ne 0) { throw 'Fallaron las capturas de la ayuda' }
  Write-Host "OK  capturas -> $(Join-Path $root 'wiki\capturas')"
}

if ($Wiki) {
  $generador = Join-Path $build 'bin\lemon-wiki.exe'
  if (-not (Test-Path $generador)) { throw "Falta $generador" }

  # Y si no se acaban de hacer, se dice. No se para -a veces se retoca un
  # parrafo y no hace falta rehacer nada- pero publicar imagenes mas viejas que
  # la interfaz que retratan no puede pasar en silencio.
  $lasImagenes = Get-ChildItem (Join-Path $root 'wiki\capturas') -Filter *.png -ErrorAction SilentlyContinue |
                 Sort-Object LastWriteTime -Descending | Select-Object -First 1
  $laVentana = Get-ChildItem (Join-Path $root 'app\src') -Filter *.cpp -ErrorAction SilentlyContinue |
               Sort-Object LastWriteTime -Descending | Select-Object -First 1
  if ($lasImagenes -and $laVentana -and $lasImagenes.LastWriteTime -lt $laVentana.LastWriteTime) {
    Write-Warning ("Las capturas son de antes que la ventana ({0} < {1}). " -f
                   $lasImagenes.LastWriteTime, $laVentana.LastWriteTime)
    Write-Warning 'Rehazlas con  .\build.ps1 -Capturas -Wiki'
  }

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

  # ── y el navegador que se entrega ──────────────────────────────────────
  #
  # Sin el, Lemon Pie funciona igual **en esta maquina** y depende de lo que
  # tenga instalada la de quien abra el paquete. Eso es justo lo que la
  # decision de `Docs/LemonPie.md` §9 dice que no: una suite que pasa aqui y
  # falla en el agente de integracion porque alli el Edge es tres versiones
  # mas viejo.
  #
  # Se para en vez de avisar porque un aviso en medio de una compilacion no lo
  # lee nadie, y el paquete resultante parece correcto.
  #
  # Se miran **los dos sitios**: el origen y la copia. Mirar solo la copia deja
  # que una de una compilacion anterior tape que el origen ya no esta, y
  # entonces el paquete sale con un navegador que nadie sabe de donde vino.
  $navegadorFuente = Join-Path $root 'third_party\chromium\chrome.exe'
  $navegadorCopia = Join-Path $bin 'chromium\chrome.exe'
  if (-not $SinNavegador -and
      (-not (Test-Path $navegadorFuente) -or -not (Test-Path $navegadorCopia))) {
    throw @'
Falta el navegador que Lemon entrega.

Un instalador sin el depende de lo que tenga la maquina de quien lo abra, y eso
es lo que Docs\LemonPie.md 9 decide que no.

  powershell -File third_party\chromium\traer.ps1

Para sacar el paquete a proposito sin navegador: -SinNavegador
'@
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
    (Join-Path $instalador 'Interfaz.wxs') `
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

