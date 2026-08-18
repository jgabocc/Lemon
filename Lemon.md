# Lemon — buscador de escritorio para Windows

Especificación de producto e implementación. Este documento es la fuente de verdad:
si algo no está aquí, se pregunta antes de inventarlo.

**Stack obligatorio:** C++20 · Qt 6.6+ (Widgets) · SQLite · CMake · MSVC 2022 · Windows 10 21H2+

---

## 0. Qué es Lemon

Un buscador tipo Spotlight que vive **en la bandeja del sistema** de Windows.
Se invoca con un atajo global, aparece centrado en la parte superior del monitor
activo, busca en todo el disco al instante y se cierra al hacer clic afuera.

Hace cuatro cosas y las hace bien:

1. **Buscar** aplicaciones, archivos y carpetas por nombre, por contenido y por comodines.
2. **Actuar** sobre el resultado: abrir, abrir con otra app, ver detalles, ir a la carpeta, borrar.
3. **Ejecutar** comandos de PowerShell con el prefijo `PWSLL:`, con la salida en vivo dentro de Lemon.
4. **Todo lo anterior también desde la línea de comandos** con el ejecutable `lemon`.

### Reglas de producto que no se negocian

- El usuario nunca ve jerga técnica en la interfaz. No se menciona SQLite, ni el diario de
  cambios de NTFS, ni índices, ni FTS. Se dice "al día · 1 284 617 elementos",
  "detectar cambios al instante", "ocupa el índice".
- Lemon **se instala siempre con permisos de administrador**. No hay modo sin elevar.
- El icono vive en la **bandeja** (junto al reloj), nunca en la barra de tareas.
- La instalación **agrega `lemon` al PATH** del sistema.
- La UI y el CLI son dos caras del mismo núcleo. Cualquier acción disponible en una
  debe existir en la otra.

---

## 1. Sistema de diseño

Hay una maqueta HTML funcional de referencia (`lemon-mockup-v7.html`). Es normativa
para medidas, colores y comportamiento. Ábrela antes de escribir código de UI.

### 1.1 Paleta

Los nombres vienen de la fruta. Se usan en todo el código como constantes.

| Nombre | Hex | Uso |
|---|---|---|
| `corteza` | `#23481A` | borde exterior del limón, profundidad |
| `cascara` | `#6FAE2F` | acento primario: lupa, puntos de estado, grupos |
| `brote` | `#A9DC4B` | realce: pestaña activa, selección, botón primario |
| `pulpa` | `#F5D64E` | acento cálido: coincidencias, favoritos, cifras |
| `miel` | `#D9A62B` | amarillo profundo, degradados |
| `bagazo` | `#ECF3DF` | texto principal |
| `ps` | `#4E9BE8` | azul de PowerShell: prompt, halo en sesión, ejecutar |
| `peligro` | `#E2603F` | eliminar, errores |

**Tema oscuro (predeterminado)**

```
panel        rgba(13,19,12,.88)   fondo del vidrio
sólido       #0D130C              fondo de configuración y modales
texto        #ECF3DF
texto suave  #9CAB8C
texto tenue  #6B7A5F
membrana     rgba(236,243,223,.085)   líneas divisorias
filo         rgba(169,220,75,.18)     borde del panel
hover        rgba(236,243,223,.055)
sombra       0 34px 84px rgba(0,0,0,.72), 0 5px 18px rgba(0,0,0,.5)
```

**Tema claro**

```
panel        rgba(252,253,244,.92)
sólido       #FBFDF2
texto        #16210F
texto suave  #5C6A50
texto tenue  #8B9880
membrana     rgba(22,33,15,.10)
filo         rgba(111,174,47,.35)
hover        rgba(22,33,15,.05)
sombra       0 30px 70px rgba(20,40,12,.28), 0 4px 14px rgba(20,40,12,.16)
brote        #4E8C24   (se oscurece para contraste sobre fondo claro)
pulpa        #C79A16
miel         #A97C12
ps           #1F6FBF
```

Hay un tercer modo, **automático**, que sigue el tema de Windows
(`AppsUseLightTheme` en el registro, con vigilancia de cambios en caliente).

### 1.2 Tipografía

| Rol | Fuente | Dónde |
|---|---|---|
| Display | Bricolage Grotesque 400/600 | campo de búsqueda, títulos, iniciales de icono |
| Interfaz | Inter Tight 400/500/600 | filas, pestañas, configuración, botones |
| Datos | JetBrains Mono 400/500 | rutas, tamaños, atajos, terminal, etiquetas de grupo |

Se empaquetan como recursos de Qt (`.qrc`) y se registran con `QFontDatabase::addApplicationFont`.
Respaldo: Segoe UI Variable / Cascadia Mono.

**Escala de texto** — campo de búsqueda 19 px (26 de interlínea) · nombre de resultado 12,5 px ·
ruta 9,5 px · tamaño 10 px · pestañas 11,5 px · etiqueta de grupo 9 px con 0,15em de espaciado
y en mayúsculas · pie 10 px · configuración: título de fila 12 px, descripción 10,5 px.

### 1.3 Medidas

Todas en **píxeles lógicos**, a 100 % de escala. Se declaran como constantes y se dejan
escalar por Qt (`QT_ENABLE_HIGHDPI_SCALING`). Nunca se cablean valores por pantalla.

```
Ventana (sin marco, fondo transparente)   820 × 650
  margen lateral libre                     85 px a cada lado
  margen superior libre                    40 px

Rodaja en reposo                          112 × 112, centrada horizontalmente
Rodaja abierta                             96 ×  96, esquina superior izquierda
  halo                                    196 × 196, desenfoque 32 px

Barra de búsqueda                         568 × 64 (altura mínima; crece con las líneas)
  posición                                x = 72, y = 24  (24 px ocultos tras la rodaja)
  radio                                   0 18 18 0 (el borde izquierdo no se ve)
  relleno                                 19px 12px 19px 36px

Panel de resultados                       568 × 352, radio 18, separado 10 px de la barra
  pestañas                                altura ~34
  fila de resultado                       altura ~39, margen lateral 6, radio 9
  icono de fila                           27 × 27, radio 7
  panel de detalles                       214 de ancho
  pie                                     31 de alto
```

### 1.4 Movimiento

| Momento | Qué pasa | Curva y duración |
|---|---|---|
| Reposo | El limón respira: escala 1 → 1,03 → 1 | 5,5 s en bucle |
| Reposo | El halo gira | 15 s lineal en bucle |
| Abrir | La rodaja se mueve al borde izquierdo, encoge a 96 y rota −14° | 500 ms `cubic-bezier(.2,1.05,.3,1)` |
| Abrir | La barra crece de 0 a 568 de ancho hacia la derecha | 450 ms `cubic-bezier(.16,1,.3,1)` |
| Abrir | El panel de resultados crece en alto, con 60 ms de retardo | 420 ms misma curva |
| Abrir | El contenido de la barra aparece con 160 ms de retardo | 250 ms |
| Filas | Entran escalonadas 6 px hacia arriba | 280 ms |
| Detalles | El panel lateral se despliega de 0 a 214 | 320 ms |
| Sesión PWSLL | El halo cambia de verde a azul | 250 ms |

La rodaja **no es parte del buscador**: es la fuente de la que sale. Nunca se convierte en
un icono dentro del campo de texto; conserva su tamaño y su lugar propio, solapada
sobre el borde izquierdo de la barra.

Si el sistema pide movimiento reducido, todas las transiciones se anulan y los estados
cambian de golpe.

### 1.5 La rodaja

Corteza verde en degradado (claro arriba `#8FD13F` → `#6FAE2F` → `#23481A` abajo),
anillo interior `#4E8C24`, albedo crema `#E9F3D0`, pulpa amarilla radial
(`#FDEB9B` centro → `#F5D64E` → `#E0B62F`), ocho gajos separados por trazos crema de 1,9,
venas finas `#FBE79E`, dos semillas y un brillo diagonal blanco al 38 %.

El SVG exacto está en la maqueta. Se convierte a un recurso vectorial y se renderiza con
`QSvgRenderer` a un `QPixmap` cacheado por tamaño. El halo es una capa aparte
(gradiente cónico desenfocado) dibujada por debajo.

---

## 2. Comportamiento de la interfaz

### 2.1 Ciclo de vida

- Arranque de Windows → Lemon queda en la bandeja, sin ventana, con el índice precargado.
- Atajo global (predeterminado `Alt + Espacio`; alternativa `Ctrl + Shift + Espacio` o uno propio)
  o clic en el icono de la bandeja → aparece en el monitor donde está el cursor.
- **Clic fuera de la ventana → se cierra y se descarta la sesión.** La próxima vez abre limpio:
  sin texto, sin selección, en la pestaña Todo, sin sesión de comandos.
- `Esc` con el buscador abierto → cierra, haya o no texto escrito.
- El clic derecho en el icono de la bandeja abre un menú: Abrir Lemon · Configuración ·
  Revisar el índice · Salir.

### 2.2 Búsqueda y selección

- Al abrir, el foco está en el campo de texto y **la lista no tiene nada seleccionado**.
- Sin texto: se muestran Favoritos y Recientes.
- `↑` `↓` recorren la lista. Al pasar del último elemento se vuelve al estado sin selección.
- **`Enter` sin selección busca en la web** lo escrito, con el navegador configurado.
- **`Enter` con selección abre ese elemento.** Si es carpeta, la abre en el Explorador.
- **Un clic muestra los detalles. Doble clic abre.**
- El pie de la ventana dice en todo momento qué hará `Enter`.

### 2.3 Comodines

Cuando la consulta contiene `*` o `?`, Lemon entra en modo patrón:

- `*.jpg` — todas las imágenes con esa extensión
- `toll*.sql` — por principio de nombre
- `gari?a-03.jpg` — un carácter cualquiera
- `D:\Proyectos\assets\*.png` — patrón limitado a una carpeta

En modo patrón no se mezclan aplicaciones ni la sugerencia web: solo coincidencias, con
la cabecera indicando cuántas son y cuánto pesan en total.

### 2.4 Pestañas

Todo · Apps · Archivos (incluye carpetas) · Favoritos. Con contadores en vivo.
Los favoritos aceptan aplicaciones, archivos **y carpetas** por igual, y se ordenan
manualmente (arrastrando), por uso o alfabéticamente.

### 2.5 Panel de detalles

Se abre con un clic. Contiene: vista previa (miniatura si es imagen, reproductor con onda
si es audio, icono de la app en el resto), nombre, ruta, tipo, tamaño, fecha,
selector **Abrir con** con la opción "usar siempre esta app", y las acciones:
Abrir · Ver la carpeta que lo contiene · Copiar la ruta · Añadir a favoritos ·
Enviar a la papelera (con confirmación) · Eliminar del disco (con confirmación aparte
y advertencia de que no se puede deshacer).

### 2.6 Iconos

Toda aplicación muestra su icono real. Todo archivo muestra el icono de la aplicación que
lo abre, y a la derecha el nombre de esa aplicación. Se obtienen con `SHGetFileInfoW`
(`SHGFI_ICON | SHGFI_SYSICONINDEX`) y `AssocQueryStringW`, y se guardan en una caché
en memoria y en disco por extensión.

---

## 3. PWSLL — comandos de PowerShell

### 3.1 Interacción

- El prefijo es **`PWSLL:`**. Todo lo que venga después es un comando.
- Mientras se escribe, el panel muestra el comando con números de línea y resaltado.
- `Shift + Enter` añade una línea. `Enter` ejecuta.
- **`Enter` abre una sesión que se queda abierta**: la ventana pasa a modo consola, el
  halo se vuelve azul, el prompt es `❯` y los comandos se acumulan con su salida.
- La sesión es **una sola sesión de PowerShell**: el estado se conserva entre comandos
  (variables, directorio actual, módulos importados).
- `↑` dentro de la sesión recupera comandos anteriores (últimos 50).
- **`Esc` cierra la sesión y deja el buscador abierto. `Esc` otra vez cierra Lemon.**
- `clear` o `cls` limpia el historial visible sin cerrar la sesión.

### 3.2 Salida en vivo

La salida aparece a medida que se produce, no al terminar. Nada de esperar al final del
comando: `ping`, `winget install`, un bucle largo o un script de diez minutos van pintando
línea por línea.

### 3.3 Traducción del progreso a barra

Es la parte más delicada del proyecto y por eso tiene su propia fase.

Cuando PowerShell reporta progreso, Lemon **no muestra texto de consola**: dibuja una barra
de descarga normal, con nombre de la operación, porcentaje, velocidad si la hay y tiempo
restante estimado. Al terminar, la barra se colapsa en una línea de resultado.

Tres fuentes de progreso, en orden de fiabilidad:

1. **`Write-Progress` nativo.** Se captura con un host de PowerShell propio que implementa
   `PSHostUserInterface` y recibe cada `ProgressRecord` (actividad, estado, porcentaje,
   segundos restantes, id, id padre). Es la vía limpia y exacta, e incluye barras anidadas.
2. **Cmdlets conocidos.** `Invoke-WebRequest`, `Start-BitsTransfer`, `Copy-Item -PassThru`,
   `Expand-Archive` ya emiten `ProgressRecord`, así que caen en el caso 1.
3. **Procesos externos.** `curl`, `winget`, `robocopy`, `git clone`, `pip`, `npm` escriben
   su propio progreso en texto con retornos de carro. Se aplica un conjunto de patrones
   por herramienta sobre las líneas que terminan en `\r` sin `\n`, y se traduce a la misma
   barra. Si ningún patrón coincide, se muestra la línea tal cual: nunca se pierde salida.

Implementación recomendada: un proceso puente **`lemon-psbridge.exe`** en .NET 8
(publicado *self-contained*, sin dependencias en la máquina del usuario) que hospeda el
runspace de PowerShell con un `PSHost` propio y emite **NDJSON** por su salida estándar.
Un objeto por línea:

```json
{"t":"out","stream":"stdout","text":"..."}
{"t":"progress","id":1,"parent":-1,"activity":"Descargando","status":"12,4 MB de 88 MB","pct":14,"eta":36}
{"t":"progress","id":1,"state":"completed"}
{"t":"err","text":"..."}
{"t":"done","exit":0,"ms":1284}
```

El lado C++ (`QProcess`) lee esas líneas, actualiza los widgets y no tiene que entender
PowerShell. La alternativa —hospedar el CLR desde C++— es más frágil y no se usa.

---

## 4. El CLI

El ejecutable `lemon` se instala en el PATH del sistema. **Toda función de la interfaz
existe también aquí.** No es un envoltorio parcial: es la misma API por otra puerta.

Salida legible por defecto; `--json` en cualquier comando para salida estructurada.

```
lemon                                  abre la ventana (equivale a lemon show)
lemon show | hide | toggle             control de la ventana
lemon quit                             cierra Lemon por completo

BUSCAR
lemon search <consulta> [opciones]
  --apps --files --folders --favorites   limitar el tipo
  --content                              buscar dentro de los archivos
  --limit <n>                            (por defecto 20)
  --sort name|size|modified|relevance
  --json
  ejemplos:  lemon search "*.jpg" --limit 50
             lemon search factura --content --json

ACTUAR
lemon open <ruta|#n> [--with <app>]    abre; #n = posición del último search
lemon reveal <ruta>                    abre la carpeta que lo contiene
lemon copy-path <ruta>
lemon trash <ruta> [--yes]             a la papelera
lemon delete <ruta> --yes              borrado definitivo (--yes obligatorio)
lemon assoc set <extensión> <app>      asociación propia de Lemon
lemon assoc list | clear <extensión>

FAVORITOS
lemon fav add <ruta> | remove <ruta> | list [--json]
lemon fav move <ruta> <posición>
lemon fav order manual|used|alpha

ÍNDICE
lemon index status                     elementos, tamaño, última revisión
lemon index rebuild [--drive C:]       reconstrucción completa
lemon index pause | resume
lemon index add <ruta> | exclude <patrón> | include <patrón>
lemon index paths

COMANDOS
lemon run "<comando>" [--stream]       ejecuta en PowerShell; --stream mantiene la salida en vivo
lemon session start | stop | status    la misma sesión que usa la ventana

CONFIGURACIÓN
lemon config list [--json]
lemon config get <clave>
lemon config set <clave> <valor>
lemon config reset [<clave>]
  claves:  startup.enabled  tray.visible  hotkey.open  theme  transparency
           monitor  search.appsFirst  search.wildcards  search.content
           search.web  browser  ps.enabled  ps.prefix  ps.confirm  ps.history
           windows.contextMenu  windows.respectAssoc  favorites.order
           favorites.showOnOpen  index.watch  index.systemFiles  index.folderSizes

SISTEMA
lemon theme dark|light|auto
lemon hotkey set "Ctrl+Shift+Space"
lemon startup on|off
lemon context-menu install|uninstall
lemon doctor                           diagnóstico: permisos, PATH, índice, puente
lemon version
lemon --help [comando]
```

**Cómo funciona por dentro:** el CLI no toca la base ni el índice directamente. Se conecta
por *named pipe* (`\\.\pipe\lemon`) al proceso residente y le manda la orden en el mismo
formato que usa la interfaz. Si Lemon no está corriendo, el CLI lo levanta en segundo
plano y reintenta. Un único núcleo, dos fachadas.

---

## 5. Arquitectura

```
lemon-core        (biblioteca estática C++)
  índice, búsqueda, favoritos, configuración, acciones de archivo, sesión de comandos
  no conoce Qt Widgets ni la consola

lemon.exe         (Qt Widgets) ventana, bandeja, atajo global, servidor del named pipe
lemon-cli.exe     cliente del named pipe → se instala en el PATH como `lemon`
lemon-psbridge.exe (.NET 8) host de PowerShell con salida NDJSON
```

**Base de datos:** SQLite en `%ProgramData%\Lemon\index.db`, modo WAL.
Tabla de entradas con ruta, nombre, extensión, tamaño, fechas, tipo, número de referencia
del archivo y padre. Índice sobre el nombre para `GLOB`, tabla FTS aparte solo para el
contenido. El nombre se busca con `GLOB`/`LIKE`, nunca con FTS.

**Escaneo inicial:** lectura directa de la tabla maestra de archivos de cada volumen NTFS,
no recorrido con `FindFirstFile`. Un millón de archivos en segundos.

**Cambios en vivo:** diario de cambios USN por volumen, con el número de secuencia
guardado para sobrevivir a reinicios. Un archivo descargado aparece en menos de un segundo.

**Se indexa todo tipo de archivo**, incluidos los del sistema de Windows. Las exclusiones
son elección del usuario, no del programa.

**Elevación:** el instalador exige administrador y el ejecutable declara
`requireAdministrator` en su manifiesto. Así el diario USN, la escritura en `%ProgramData%`,
el menú contextual y los comandos de PowerShell funcionan desde el primer arranque
sin pedir permiso otra vez.

---

## 6. Las diez fases

Cada fase termina con algo que se puede ejecutar y probar. No se pasa a la siguiente sin
cumplir los criterios de aceptación. No adelantar trabajo de fases posteriores.

---

### Fase 1 — Esqueleto, ventana y bandeja

**Objetivo:** que exista una ventana que aparece y desaparece como debe.

- Proyecto CMake con Qt 6, tres objetivos: `lemon-core`, `lemon` y un ejecutable de pruebas.
- Ventana sin marco, siempre encima, fondo transparente, sin barra de tareas
  (`Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint`, `WA_TranslucentBackground`).
- Tamaño y posición exactos de la sección 1.3, centrada arriba en el monitor donde está el cursor.
- Icono en la bandeja con menú de clic derecho. Nada en la barra de tareas.
- Atajo global registrado (`RegisterHotKey`), configurable, con aviso si ya está tomado.
- Clic fuera cierra. `Esc` cierra. El estado se descarta al cerrar.
- Tokens de diseño de la sección 1.1 en un único archivo de tema, con los tres modos.

**Aceptación:** el atajo abre y cierra; el clic afuera cierra; cambiar de tema repinta todo;
no aparece nada en la barra de tareas.

---

### Fase 2 — La rodaja y la animación de apertura

**Objetivo:** el momento que define el producto.

- SVG de la rodaja como recurso, renderizado a pixmap cacheado por tamaño.
- Halo con gradiente cónico desenfocado, girando, por debajo de la rodaja.
- Respiración en reposo.
- Transición completa de la sección 1.4: la rodaja se desplaza y encoge mientras la barra
  crece hacia la derecha y el panel baja.
- La rodaja conserva su capa propia, solapada 24 px sobre la barra.
- Movimiento reducido respetado.

**Aceptación:** grabar la apertura y compararla con la maqueta; sin parpadeos ni recortes
en los bordes; a 60 fps sobre un fondo con vídeo.

---

### Fase 3 — Índice

**Objetivo:** saber qué hay en el disco.

- Esquema SQLite y capa de acceso en `lemon-core`.
- Escaneo inicial leyendo la tabla maestra de cada volumen NTFS, con progreso.
- Todo tipo de archivo, incluidos los del sistema.
- Tamaño de carpetas calculado en segundo plano, sin bloquear.
- Aplicaciones detectadas aparte: menú Inicio, accesos directos, paquetes instalados,
  con nombre visible, icono y ejecutable.
- Exclusiones configurables por ruta y por patrón.

**Aceptación:** indexar `C:` completo en menos de 60 s en un disco NVMe; contar elementos
y compararlo con el Explorador; la base no supera un tamaño razonable (~350 MB por millón).

---

### Fase 4 — Motor de búsqueda

**Objetivo:** que escribir devuelva lo correcto en menos de 30 ms.

- Consulta por nombre y por ruta, sin distinguir mayúsculas ni acentos.
- Comodines `*` y `?` con `GLOB`, incluida la forma `carpeta\patrón`.
- Ranking: coincidencia exacta > por el principio > por palabra > en cualquier parte;
  desempate por uso reciente y por frecuencia de apertura.
- Opción de mostrar primero las aplicaciones.
- Separación estricta entre aplicaciones, carpetas y archivos.
- Búsqueda dentro del contenido en una tabla FTS aparte, activable.
- Sin texto: favoritos y recientes.

**Aceptación:** pruebas unitarias del ranking y de los comodines con al menos 30 casos;
medición de latencia con un millón de entradas.

---

### Fase 5 — Lista de resultados e interacción por teclado

**Objetivo:** la lista de la maqueta, con sus reglas exactas.

- Filas con icono real, nombre con la coincidencia resaltada, ruta, aplicación asociada,
  tamaño y estrella de favorito.
- Iconos reales de Windows con caché en memoria y en disco.
- Cabeceras de grupo, y en modo patrón la cabecera con total y peso sumado.
- Pestañas con contadores.
- Sin selección al abrir; `↑` `↓` recorren y vuelven a "sin selección" al pasar el final.
- `Enter` sin selección busca en la web; con selección abre.
- Un clic muestra detalles, doble clic abre.
- El pie refleja lo que hará `Enter`.

**Aceptación:** recorrer toda la lista con el teclado sin tocar el ratón y abrir lo correcto;
la sugerencia web solo aparece cuando corresponde.

---

### Fase 6 — Detalles y acciones sobre archivos

**Objetivo:** poder hacer cosas, no solo encontrar.

- Panel lateral con la vista previa según el tipo: miniatura de imagen (con
  `IThumbnailProvider`), reproductor de audio con onda, icono en el resto.
- Metadatos: tipo, tamaño, fechas.
- Abrir · Ver la carpeta que lo contiene · Copiar la ruta · Favorito.
- Abrir con: lista de aplicaciones capaces, y opción de fijar la asociación **dentro de Lemon**,
  con un interruptor global que decide si manda Windows o Lemon.
- Papelera con confirmación (`SHFileOperation` con `FOF_ALLOWUNDO`).
- Borrado definitivo con confirmación aparte.
- Carpetas: abrir en el Explorador, y también favoriteables.

**Aceptación:** cada acción funciona sobre archivos reales; las confirmaciones no se pueden
saltar sin querer; el reproductor no bloquea la interfaz.

---

### Fase 7 — Cambios en vivo

**Objetivo:** que el índice nunca esté desactualizado.

- Lectura del diario de cambios USN por volumen, en su propio hilo.
- Altas, bajas, renombrados y movimientos aplicados de forma incremental.
- Número de secuencia persistido; al arrancar se procesa lo ocurrido mientras estaba cerrado.
- Recuperación si el diario se desbordó: reconstrucción parcial.
- Recálculo de tamaños de carpeta afectados, con retardo para no repetir trabajo.
- La interfaz muestra "detectando cambios…" y vuelve a "al día · N elementos".

**Aceptación:** descargar un archivo y verlo aparecer en la búsqueda en menos de un segundo;
renombrar una carpeta con 10 000 archivos y comprobar que las rutas se actualizan.

---

### Fase 8 — Configuración, favoritos e integración con Windows

**Objetivo:** que todo lo de la maqueta se pueda cambiar y se recuerde.

- Vista de configuración completa, con los grupos y los textos de la maqueta:
  Inicio · Apariencia · Búsqueda · Comandos · Integración con Windows · Favoritos ·
  Contenido indexado.
- Persistencia en `%ProgramData%\Lemon\config.json`, con valores por defecto y validación.
- Favoritos ordenables arrastrando, con los tres modos de orden.
- Arranque con Windows.
- Entrada "Nueva carpeta con Lemon" en el menú contextual del Explorador, instalable
  y desinstalable desde la configuración.
- Selector de navegador: el predeterminado o cualquiera de los instalados.
- Elección de monitor.

**Aceptación:** cambiar cada opción y reiniciar Lemon comprobando que se respeta;
el menú contextual aparece y desaparece del Explorador sin reiniciar Windows.

---

### Fase 9 — PWSLL con salida en vivo y barras de progreso

**Objetivo:** la parte difícil, aislada y bien hecha.

- `lemon-psbridge.exe` en .NET 8 *self-contained*, con `PSHost` propio y salida NDJSON.
- Sesión única y persistente: el estado se conserva entre comandos.
- Salida en vivo, línea por línea, con distinción de flujos (salida, error, aviso, detalle).
- Captura de `ProgressRecord` → barra de progreso con actividad, porcentaje, estado,
  tiempo restante y barras anidadas.
- Patrones para el progreso en texto de herramientas externas
  (`curl`, `winget`, `robocopy`, `git`, `pip`, `npm`): líneas terminadas en retorno de carro,
  traducidas a la misma barra. Si no coincide ningún patrón, la línea se muestra tal cual.
- Historial de los últimos 50 comandos, recuperable con `↑`.
- `Esc` cierra la sesión y deja el buscador abierto; `Esc` otra vez cierra Lemon.
- Confirmación previa opcional.
- Cancelación de un comando en curso.

**Aceptación:** `Invoke-WebRequest` de 500 MB dibuja una barra fluida sin texto de consola;
`winget install` también; un comando que no reporta progreso muestra su salida en vivo;
`$x = 5` seguido de `$x` en otro comando devuelve 5.

---

### Fase 10 — CLI, instalador y empaquetado

**Objetivo:** que se instale, esté en el PATH y se pueda usar sin abrir la ventana.

- `lemon-cli.exe` con todos los comandos de la sección 4, cliente del named pipe.
- Levanta el proceso residente si no está corriendo.
- `--json` en todo, códigos de salida coherentes, `--help` por comando.
- `lemon doctor`: permisos, PATH, estado del índice, puente de PowerShell, atajo registrado.
- Instalador WiX o Inno con `requireAdministrator`:
  archivos en `%ProgramFiles%\Lemon`, datos en `%ProgramData%\Lemon`,
  **`lemon` añadido al PATH del sistema**, arranque automático, icono en la bandeja,
  desinstalación limpia que quita el menú contextual y la entrada del PATH.
- Manifiesto de la aplicación con elevación y compatibilidad con Windows 10/11 y alta densidad.
- Actualización sobre una instalación previa sin perder el índice ni la configuración.

**Aceptación:** instalar en una máquina limpia; abrir una consola nueva y que
`lemon search "*.pdf" --json` responda; desinstalar y comprobar que no queda nada.

---

## 7. Cómo trabajar

- Una fase por rama. Nada de mezclar fases.
- Cada fase entrega código que compila y corre, con pruebas donde tenga sentido
  (ranking, comodines, parseo de progreso, esquema del índice).
- Nada de dependencias que no estén justificadas. Qt, SQLite y el puente de .NET son las únicas.
- Los textos de la interfaz van en español, sin jerga, tal como están en la maqueta.
  Nunca se nombran las tecnologías al usuario.
- Antes de inventar una pantalla o un texto que no esté aquí ni en la maqueta, preguntar.

---

## 8. Referencia rápida de la maqueta

`lemon-mockup-v7.html` — se abre en el navegador y trae una barra de pruebas.

| Acción | Cómo |
|---|---|
| Abrir / cerrar | clic en el limón de la bandeja, o `Alt + Espacio` |
| Ver los límites de la ventana | tecla `B` |
| Cambiar de tema | tecla `T` |
| Simular una descarga | tecla `D` |
| Comodines | escribir `*.jpg`, `toll*.sql`, `D:\Proyectos\atsol\assets\*.png` |
| Comandos | `PWSLL:` y `Enter`; después `get-service`, `dir`, `whoami`, `clear` |
| Detalles | un clic en una fila; probar con la imagen y con el mp3 |
| Abrir | doble clic, o `↓` y `Enter` |