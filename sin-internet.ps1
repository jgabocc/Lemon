# Corre la suite entera con todo el trafico saliente bloqueado.
#
# La octava regla dice que Lemon no habla con internet. La prueba
# `PruebaSinInternet` lee el codigo y comprueba que no hay con que; esto
# comprueba lo otro: que **corriendo**, con la salida cortada de verdad, las
# pruebas siguen verdes. Si alguna falla aqui y pasa sin bloquear, es
# exactamente lo que buscamos.
#
# Pide administrador: crear una regla de cortafuegos lo pide. Las reglas se
# borran al terminar, tambien si algo se rompe por el camino.
#
#   .\sin-internet.ps1                 # Release
#   .\sin-internet.ps1 -Config RelDev

param(
  [string]$Config = 'Release',
  [string]$Qt = 'C:\Qt\6.8.3\msvc2022_64'
)

$ErrorActionPreference = 'Stop'
$raiz = Split-Path -Parent $MyInvocation.MyCommand.Definition
$exe  = Join-Path $raiz "build\$Config\bin\lemon-tests.exe"

$soyAdmin = ([Security.Principal.WindowsPrincipal] `
  [Security.Principal.WindowsIdentity]::GetCurrent()
).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)

if (-not $soyAdmin) {
  Write-Output 'Esto necesita una consola de administrador: crear una regla de cortafuegos la pide.'
  exit 2
}
if (-not (Test-Path $exe)) {
  Write-Output "No esta $exe. Compila antes con: .\build.ps1 -Config $Config"
  exit 2
}

# Sin pantalla, y **comprobado antes de arrancar**.
#
# El despliegue solo copia el plugin `windows`; el de `offscreen` vive en la
# instalacion de Qt. Si no se encuentra, Qt no falla: abre una ventana modal de
# error y se queda ahi para siempre, con el proceso al 0 % y sin escribir nada.
# Un guion que se cuelga esperando un clic que nadie va a dar es peor que uno
# que falla, asi que esto se mira aqui y se dice.
$plugins = Join-Path $Qt 'plugins'
if (-not (Test-Path (Join-Path $plugins 'platforms\qoffscreen.dll'))) {
  Write-Output "No esta el plugin `offscreen` de Qt en $plugins."
  Write-Output 'Pasa la ruta de Qt con -Qt <carpeta>, la que tiene bin\ y plugins\.'
  exit 2
}
$env:QT_PLUGIN_PATH = $plugins
$env:Path = (Join-Path $Qt 'bin') + ';' + $env:Path

# Tres reglas: las pruebas, la ventana y la consola. La ventana la lanzan los
# casos de interfaz, y la consola es quien se la lanza.
$marca = 'Lemon-pruebas-sin-internet'
$aBloquear = @(
  $exe,
  (Join-Path $raiz "build\$Config\bin\lemon.exe"),
  (Join-Path $raiz "build\$Config\bin\cli\lemon.exe")
) | Where-Object { Test-Path $_ }

function Remove-LasReglas {
  $r = Get-NetFirewallRule -DisplayName "$marca*" -ErrorAction SilentlyContinue
  if ($r) { $r | Remove-NetFirewallRule -ErrorAction SilentlyContinue }
}

Remove-LasReglas
$codigo = 1
try {
  $n = 0
  foreach ($p in $aBloquear) {
    $n++
    New-NetFirewallRule -DisplayName "$marca-$n" -Direction Outbound `
      -Program $p -Action Block -Profile Any -Enabled True | Out-Null
    Write-Output "Bloqueado: $p"
  }

  Write-Output ''
  Write-Output 'Corriendo la suite con la salida cortada...'

  # El informe de antes se borra: si el binario no llegara a arrancar, leer el
  # de la vez anterior diria que todo esta verde sin haber corrido nada.
  $informe = Join-Path $raiz "build\$Config\bin\pruebas.txt"
  if (Test-Path $informe) { [IO.File]::Delete($informe) }

  $suelta = Join-Path $raiz "build\$Config\bin\pruebas-salida.txt"
  # Lo que las pruebas escriban por la salida de errores **no es un fallo del
  # script**. Una prueba que comprueba que algo se rechaza tiene que ver el
  # rechazo escrito, y con 'Stop' PowerShell convierte esa linea en una
  # excepcion y la suite entera se da por rota sin haber fallado nada.
  $antes = $ErrorActionPreference
  $ErrorActionPreference = 'Continue'
  & $exe -platform offscreen *> $suelta
  $ErrorActionPreference = $antes
  $codigo = $LASTEXITCODE

  if (-not (Test-Path $informe)) {
    Write-Output 'El binario de pruebas no dejo informe: no llego a correr.'
    Write-Output "Mira $suelta"
    $codigo = 3
  } else {
    $pasan  = (Select-String -Path $informe -Pattern '^PASS' -AllMatches).Count
    $fallan = (Select-String -Path $informe -Pattern '^FAIL' -AllMatches).Count
    # Y **las que se saltaron, dichas una por una**.
    #
    # Sin esto la linea decia "570 verdes, 0 rojas" con dos pruebas del
    # portapapeles saltandose en silencio: un resumen que da por cubierto lo que
    # no se corrio es peor que uno que falla.
    $saltan = (Select-String -Path $informe -Pattern '^SKIP' -AllMatches).Count
    Write-Output ''
    Write-Output "Sin internet: $pasan verdes, $fallan rojas, $saltan saltadas."
    if ($saltan -gt 0) {
      Write-Output ''
      Write-Output 'Saltadas, y por que:'
      Select-String -Path $informe -Pattern '^SKIP' | ForEach-Object { '  ' + $_.Line }
    }
    if ($fallan -gt 0) {
      Write-Output ''
      Select-String -Path $informe -Pattern '^FAIL' | ForEach-Object { $_.Line }
      $codigo = 1
    } else {
      $codigo = 0
    }
  }
} finally {
  Remove-LasReglas
  Write-Output 'Reglas de cortafuegos retiradas.'
}

exit $codigo
