# Comprobaciones que hay que hacer con permisos de administrador

Lemon se instala siempre elevado, y hay partes que solo funcionan así: leer la
tabla maestra de un volumen, seguir el diario de cambios, tocar el menú
contextual del Explorador y escribir en `%ProgramData%`.

Este documento recoge lo que **no** se pudo comprobar en la sesión de
desarrollo, que corrió sin elevar, y los pasos exactos para comprobarlo en una
consola de administrador.

El resto del proyecto —esquema, rutas, comodines, ranking, exclusiones,
tamaños, parseo de progreso, configuración— se prueba con dobles y corre sin
permisos: `./run-tests.sh Release` los ejecuta todos.

---

## Lo que la herramienta de pruebas **no** cubre

`lemon test` maneja la ventana de verdad —diez casos, uno por cada modo—, pero
inyecta los eventos en los widgets: prueba la lógica de Lemon, **no** que Windows
entregue el clic donde uno cree. Esto es lo que se queda fuera y sigue siendo
comprobación a mano, aquí abajo:

| | por qué no se puede automatizar | dónde |
|---|---|---|
| La animación de apertura y su fluidez | Se mide mirando, no contándolo | §6 |
| El atajo global | Lo atiende Windows antes que nadie; no hay widget donde inyectarlo | §6 |
| La densidad por monitor | Hace falta más de un monitor de verdad, con escalas distintas | §6 |
| El menú del clic derecho del Explorador | Vive en el registro y lo dibuja el Explorador | §3 |
| El instalador | Instala, y una prueba no instala nada en la máquina de quien la corre | §5 |
| El escaneo de un disco entero | Lee la tabla maestra: pide administrador y tarda segundos | §1 |

Que esté escrito aquí es el punto: con diez casos verdes es fácil dar por
cubierto lo que no lo está.

---

## Preparación

Abre **PowerShell como administrador** y sitúate en la raíz del repositorio:

```powershell
cd D:\Lemon
.\build.ps1 -Config Release
```

---

## 1. Escaneo del disco (fases 3 y 4) — **comprobado**

> Comprobado el 18/08/2026 en este equipo, con la consola elevada:
> C: 415 480 elementos en 5,8 s y D: 375 987 en 4,8 s; 791 467 en total,
> 234 MB de índice (296 MB por millón) y búsquedas de 6,4 a 19,8 ms.
> Los pasos siguen aquí para poder repetirlo en otra máquina.


Las pruebas traen los criterios de aceptación de la fase ya escritos. Sin
elevar se saltan y lo dicen; elevado se ejecutan de verdad.

```powershell
$env:Path = "C:\Qt\6.8.3\msvc2022_64\bin;$env:Path"
$env:QT_PLUGIN_PATH = "C:\Qt\6.8.3\msvc2022_64\plugins"
.\build\Release\bin\lemon-tests.exe
Get-Content .\build\Release\bin\pruebas.txt
```

Qué tiene que salir:

- `PruebaIndiceGrande::escanearElDiscoDeVerdad` en **PASS**, no en `SKIP`.
- En la línea `QINFO` de esa prueba: menos de **60 000 ms** para el volumen
  entero y menos de **350 MB por millón** de elementos.

**Contraste con el Explorador.** El número de elementos que informa la prueba
tiene que parecerse al que da el Explorador. Para compararlo:

```powershell
# Lo que cuenta Windows en C:\ (tarda varios minutos)
(Get-ChildItem C:\ -Recurse -Force -ErrorAction SilentlyContinue |
  Measure-Object).Count
```

No van a coincidir exactamente, y es normal: la tabla maestra incluye los
archivos internos de NTFS (`$MFT`, `$LogFile`, `$Extend\…`) que el Explorador
no enseña, y en cambio `Get-ChildItem` se pierde lo que no puede abrir. Una
diferencia por debajo del 2 % es la esperada. Si Lemon cuenta *muchos menos*,
algo se está quedando huérfano al armar las rutas.

**Comprobación a ojo del árbol.** Con el índice recién hecho:

```powershell
# que las rutas estén bien armadas y no falte ninguna carpeta intermedia
# (usa el CLI de la fase 10)
lemon search "kernel32.dll" --json
lemon index status
```

La ruta tiene que salir completa (`C:\Windows\System32\kernel32.dll`), no
truncada ni con la letra de unidad repetida.

---

## 2. Cambios en vivo (fase 7) — **comprobado**

> Comprobado el 18/08/2026 con la consola elevada: un archivo nuevo aparece en
> el índice en 99 ms y desaparece al borrarlo en 103 ms; renombrar una carpeta
> con 10 000 archivos cuesta 5 ms.

La prueba `PruebaVigilante::enElDiscoDeVerdadApareceEnSeguida` lo hace sola:
crea un archivo, espera a que el diario lo cuente y comprueba que llegó al
índice en menos de un segundo. Sin permisos se salta y lo dice.

Para verlo a mano, con Lemon corriendo:

```powershell
# Crea un archivo en cualquier carpeta indexada
Set-Content D:\loquesea\recien-creado.txt 'hola'
# Abre Lemon con Alt+Espacio y escribe "recien-creado": tiene que salir ya,
# y arriba a la derecha se lee "detectando cambios…" un instante.
```

Si un volumen no tiene diario de cambios, Lemon avisa al arrancar y ese disco
se queda sin avisos hasta que se use "Revisar el índice". Para saber cuáles lo
tienen:

```powershell
fsutil usn queryjournal C:
fsutil usn queryjournal D:
```

Lemon **no** lo crea si falta: eso cambiaría la configuración del disco.

---

## 3. Integración con Windows (fase 8) — **comprobado**

> Comprobado el 19/08/2026: la pantalla de configuración abre sobre el panel,
> las tres cifras de lo indexado salían en 529 884 archivos, 96 525 carpetas y
> 246,3 MB, y entre las chapas aparecía `C:\WINDOWS` tachado.

Lemon escribe **solo** en el registro del usuario (`HKEY_CURRENT_USER`) y
**solo** cuando se le pide desde la configuración. Nunca toca la parte del
equipo ni cambia asociaciones de archivos. Para comprobarlo de un vistazo:

```powershell
# Arrancar con Windows. Vacio = apagado.
reg query "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v Lemon

# La entrada del menu del clic derecho.
reg query "HKCU\Software\Classes\Directory\Background\shell\Lemon.NuevaCarpeta" /s

# Y que no hay nada escrito en la parte del equipo: las dos tienen que fallar.
reg query "HKLM\Software\Classes\Directory\Background\shell\Lemon.NuevaCarpeta"
reg query "HKLM\Software\Microsoft\Windows\CurrentVersion\Run" /v Lemon
```

A mano, con Lemon abierto:

1. Pulsa el engranaje de la barra de búsqueda. La configuración entra desde la
   derecha.
2. Enciende **"Añadir «Nueva carpeta con Lemon» al menú del clic derecho"**.
   Sin reiniciar nada, haz clic derecho sobre el fondo de cualquier carpeta:
   la entrada ya está. Púlsala y aparece una carpeta nueva, seleccionada para
   ponerle nombre.
3. Apágala y comprueba que desaparece del menú.
4. Cambia el **tema** y el **monitor**, cierra Lemon del todo y vuelve a
   abrirlo: los dos se respetan.
5. En **Favoritos**, arrastra una fila con el orden en "Manual" y comprueba que
   se queda donde la dejaste al volver a entrar. Con "Más usados" o
   "Alfabético" el asa no se enseña, porque ahí manda el criterio.

Las pruebas `PruebaConfiguracion` hacen esto solas contra el registro de
verdad, y dejan cada clave como estaba al terminar.

---

## 4. La sesión de comandos (fase 9) — **comprobado**

> Comprobado el 19/08/2026: una descarga de 60 MB servida desde el propio
> equipo, en 11,7 s, dibujó 12 barras y ni una línea de texto de consola.

Con Lemon abierto, escribe `>` y un comando —`PWSLL:` sigue valiendo—. La barra se pone azul y la
lupa deja sitio a un `❯`: eso quiere decir que lo que escribas ya no busca, se
ejecuta. Antes de pulsar nada se ve el comando numerado y coloreado.

Para comprobar que la sesión **recuerda**, que es lo que la hace una sesión:

```
> $x = 5
$x + 37          → 42
```

Y que las barras funcionan, sin salir a internet:

```powershell
# En una consola aparte, sirve un archivo despacio
$l = [System.Net.HttpListener]::new()
$l.Prefixes.Add('http://127.0.0.1:8759/')
$l.Start(); $c = $l.GetContext()
$c.Response.ContentLength64 = 60MB
$t = New-Object byte[] 65536; $n = 0
while ($n -lt 960) { $c.Response.OutputStream.Write($t, 0, $t.Length); $n++
  if ($n % 8 -eq 0) { Start-Sleep -Milliseconds 90 } }
$c.Response.OutputStream.Close(); $l.Stop()
```

Y en Lemon:

```
> Invoke-WebRequest http://127.0.0.1:8759/ -OutFile $env:TEMP\prueba.bin
```

Tiene que verse una barra avanzando, con los megas y el porcentaje, sin ninguna
línea de texto de consola. `Esc` la corta; `Esc` otra vez cierra la sesión y
deja el buscador; `Esc` una tercera vez cierra Lemon.

Las pruebas `PruebaPuente` levantan el puente de verdad y comprueban todo esto
solas; `PruebaProgreso` cubre el progreso en texto de `curl`, `git`, `winget`,
`pip`, `npm` y `robocopy`.

---

## 5. Instalación (fase 10) — **comprobado**

El paquete se arma con lo que haya compilado, y necesita el puente publicado:

```powershell
.\build.ps1 -Config Release
.\build.ps1 -Config Release -Msi
# -> installer\Lemon-<version>.msi
```

Instalar y desinstalar **piden administrador**: la instalación es del equipo
entero. Con `/qn` hay que lanzarlo ya elevado, o sale el error 1925.

```powershell
# Instalar, con registro por si algo falla.
Start-Process msiexec -Verb RunAs -Wait -ArgumentList `
  '/i "D:\Lemon\installer\Lemon-0.1.0.msi" /qn /l*v "C:\Temp\lemon.log"'

# 1. Los programas donde toca, y sin las pruebas dentro.
Test-Path "$env:ProgramFiles\Lemon\lemon.exe"                       # True
Test-Path "$env:ProgramFiles\Lemon\cli\lemon.exe"                   # True
Test-Path "$env:ProgramFiles\Lemon\psbridge\lemon-psbridge.exe"     # True
Test-Path "$env:ProgramFiles\Lemon\lemon-tests.exe"                 # False

# 2. En el PATH del equipo, apuntando a la carpeta de la linea de ordenes.
[Environment]::GetEnvironmentVariable('PATH','Machine') -split ';' |
  Where-Object { $_ -match 'Lemon' }                # ...\Lemon\cli\

# 3. El arranque automatico NO lo pone el instalador: tiene que salir vacio.
#    Una entrada en `Run` no arranca un programa que pide elevacion, asi que
#    Lemon se pone una tarea programada cuando lo enciendes en su
#    configuracion. Si aqui sale algo, alguien lo puso a mano.
(Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Run' -Name Lemon -EA SilentlyContinue).Lemon
```

> **Comprobado el 22/08/2026** en este equipo: los cuatro programas en su sitio,
> `lemon-tests.exe` y `lemon-wiki.exe` fuera, `C:\Program Files\Lemon\cli\` en
> el PATH del equipo, acceso en el menú de inicio, y el arranque automático
> vacío, que es lo correcto. Instalar tardó **7 s**.
>
> Y una cosa que **no** hay que hacer: lanzar `lemon.exe` sin banderas con el
> índice pendiente de revisar. Se cuelga y Windows lo mata (§7 de `ESTADO.md`).
> El acceso del menú de inicio lo lanza como toca.

**La prueba que pide la especificación.** En una consola **nueva**, para que
tenga el PATH nuevo:

```powershell
lemon search "*.pdf" --json --limit 3
```

Tiene que contestar JSON. La primera vez tarda unos cinco segundos porque
levanta Lemon; a partir de ahí, unas decenas de milisegundos.

```powershell
lemon doctor    # las ocho comprobaciones en verde
```

**Actualizar sin perder nada.** Se instala encima y se compara antes y después:

```powershell
(Get-Item "$env:ProgramData\Lemon\index.db").Length
# ...instalar de nuevo...
(Get-Item "$env:ProgramData\Lemon\index.db").Length   # el mismo numero
```

**Desinstalar sin dejar rastro.** Por el código del producto, no por el archivo:
cada compilación del MSI genera un código distinto y `/x <archivo>` daría 1605.

```powershell
$c = Get-ChildItem 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall' |
     ForEach-Object { Get-ItemProperty $_.PSPath } |
     Where-Object { $_.DisplayName -eq 'Lemon' }
Start-Process msiexec -Verb RunAs -Wait -ArgumentList "/x $($c.PSChildName) /qn"

# Y que no queda nada:
Test-Path "$env:ProgramFiles\Lemon"                                      # False
Test-Path "$env:ProgramData\Lemon"                                       # False
[Environment]::GetEnvironmentVariable('PATH','Machine') -match 'Lemon'   # False
Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Run' -Name Lemon -EA SilentlyContinue
```

> **Cuidado.** Desinstalar borra `%ProgramData%\Lemon` **entero**: el índice, la
> configuración, **los favoritos y los alias**. Si vas a probar esto en un equipo
> donde usas Lemon de verdad, cópiate antes `index.db` a otro sitio.

**La bienvenida.** Solo sale con el índice recién hecho. Para volver a verla:

```powershell
lemon quit
Remove-Item "$env:ProgramData\Lemon\index.db*" -Force
# y abrir Lemon otra vez
```

No se ve si hay un juego a pantalla completa exclusiva delante: eso se pone por
encima de todo, también de las ventanas que piden estar siempre delante.

**Fallo conocido:** la casilla «Abrir Lemon ahora» del final no hace nada. Hay
que abrirlo a mano la primera vez.

---

## 6. Lo que solo se ve mirando

Estos tres no los puede comprobar `lemon test`, y no por falta de ganas: el
atajo lo atiende Windows antes de que exista un widget donde inyectar nada, y
los otros dos son de ojo. No hacen falta permisos de administrador; hacen falta
un rato y, para el tercero, dos monitores.

**La animación de apertura.** Con Lemon cerrado, pulsa el atajo. La ventana
tiene que entrar de una vez, sin saltos ni un fotograma en blanco, y el cursor
tiene que estar ya en la barra: se escribe sin tocar nada más. Repítelo diez
veces seguidas, y otras diez con el equipo cargado (una compilación de fondo
sirve). Si alguna vez parpadea o llega tarde, apunta cuántas de las veinte.

**El atajo global.**

1. Desde el Explorador, desde un navegador a pantalla completa y desde otra
   aplicación con el foco: el atajo abre Lemon en las tres.
2. Estando Lemon delante, el mismo atajo lo cierra y **el foco vuelve a donde
   estaba**, no al escritorio.
3. Con un juego a pantalla completa exclusiva delante no sale, y eso es lo
   esperado: ahí no sale nada.
4. Cámbialo en la configuración, comprueba que el nuevo funciona y que el
   viejo ya no. Ponle uno que ya use otro programa: Lemon tiene que decir en su
   pie que no pudo cogerlo, y quedarse con el que tenía.

**La pantalla de permisos.** Es un diálogo modal, así que `lemon test` no puede
tocarla: los casos dicen de antemano qué contestar. Lo que se ve hay que mirarlo.

1. `lemon macro run --source "-- requires: read, move\nreturn 1"`.
   Sale la pantalla con **«Ver lo que hay en tu equipo»** y **«Mover y copiar
   archivos»**, en lenguaje llano y sin nombres de permiso.
2. **El botón elegido de entrada es «No, gracias»**: pulsar Intro sin mirar no
   concede nada. Igual que en el borrado definitivo de la fase 6.
3. Con `-- requires: run`: sale el icono de aviso y la línea que dice que ese
   permiso deja hacer cualquier cosa en el equipo.
4. Conceder, y volver a lanzar la misma macro: **no vuelve a preguntar**.
   Cambiarle un permiso y lanzarla: **pregunta otra vez**.

**Una macro que pregunta, con la ventana delante.** `lemon.ask` abre un
diálogo modal, y un diálogo modal para el bucle de eventos: `lemon test` se
quedaría esperando un clic que nadie va a dar. Con la ventana **cerrada** sí está
automatizado —devuelve `nil` en el acto—; con la ventana delante hay que mirarlo.

1. Con Lemon abierto: `lemon macro run --source "return lemon.ask('¿Seguimos?', {'si','no'})"`.
   Sale el diálogo con las dos opciones. Elige una: la macro devuelve esa.
2. Repite y **cierra el diálogo sin elegir**. La macro devuelve `nil` y no se
   queda colgada.
3. Lo mismo con `lemon.pick_file()`.
4. Y con la ventana escondida —`lemon hide` antes—: no sale ningún diálogo, la
   macro sigue y devuelve `nil`. **La ventana no se abre sola**, que es la
   regla 4.

**La densidad por monitor.** Con dos monitores a escalas distintas —100 % y
150 %, por ejemplo—:

1. Abre Lemon en uno y en el otro. En los dos, el texto se lee y los iconos no
   salen borrosos.
2. Arrastra la ventana de uno al otro con Lemon abierto: se reajusta sola.
3. Cambia la escala en Windows con Lemon abierto y vuelve a abrirlo.

---

## Si algo falla

- **`escanearElDiscoDeVerdad` sigue saliendo `SKIP` estando elevado.** La
  consola no está realmente elevada. Compruébalo con:
  ```powershell
  ([Security.Principal.WindowsPrincipal] `
    [Security.Principal.WindowsIdentity]::GetCurrent()
  ).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
  ```
- **Cuenta muchísimo menos de lo esperado.** Casi siempre es el número de
  referencia de la carpeta raíz: en NTFS una referencia lleva un número de
  secuencia en los bits altos, así que la raíz no vale 5 a secas. Lemon lo
  averigua con `GetFileInformationByHandle` sobre `C:\`
  (`core/src/plataforma/VolumenesWin.cpp`, `referenciaDeLaRaiz`).
- **Tarda más de 60 s.** Mira en qué fase se va el tiempo con la señal de
  progreso: si es `LeyendoDisco`, el disco no es rápido; si es `Guardando`,
  revisa que la transacción siga siendo una sola.
