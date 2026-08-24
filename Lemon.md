# Lemon — buscador de escritorio para Windows

Especificación de producto e implementación. Este documento es la fuente de verdad:
si algo no está aquí, se pregunta antes de inventarlo.

**Stack obligatorio:** C++20 · Qt 6.6+ (Widgets) · SQLite · CMake · MSVC 2022 · Windows 10 21H2+

> **La versión de referencia es `Lemon.en.md`.** Esta se mantiene al día con
> ella; si alguna vez difieren, manda la inglesa. Ver `ESTADO.md` §9.

> **Este documento se corrige, no se archiva.** Cuando una decisión posterior
> cambia algo de aquí, se reescribe lo que vale hoy y se anota en una línea por
> qué cambió. La historia entera está en `PROGRESS.md`, que no se edita hacia
> atrás.

---

## 0. Qué es Lemon

Un buscador tipo Spotlight que vive **en la bandeja del sistema** de Windows.
Se invoca con un atajo global, aparece centrado en la parte superior del monitor
activo, busca en todo el disco al instante y se cierra al hacer clic afuera.

Hace esto:

1. **Buscar** aplicaciones, archivos y carpetas por nombre, por contenido y por comodines.
2. **Actuar** sobre el resultado: abrir, abrir en otro sitio, ver detalles, ir a la carpeta, borrar.
3. **Ejecutar** comandos de PowerShell con el prefijo `>`, con la salida en vivo dentro de Lemon.
4. **Recordar lo que copias** —Lemon Clipboard, §2.7— y **recortar la pantalla**
   —LemonShot, §2.8—.
5. **Instalar herramientas** de un catálogo escrito a mano, escribiendo `install`.
6. **Todo lo anterior también desde la línea de órdenes** con el ejecutable `lemon`.

Los puntos 4 y 5 no estaban en el plan original: se añadieron después de la fase
10 y hoy son parte de lo que Lemon es.

### Reglas de producto que no se negocian

Estas ocho mandan sobre cualquier otra cosa de este documento. Cinco de ellas
nacieron después de las diez primeras fases y explican decisiones que de otro
modo parecerían raras.

1. **La carpeta de Windows queda fuera del índice.** Y la de Lemon también. Es la
   única exclusión de fábrica, y se puede quitar como cualquier otra (§5).
2. **Nada de tocar el sistema por su cuenta.** Arrancar con Windows y la entrada
   del menú del clic derecho vienen **apagadas de fábrica** y solo escriben en la
   parte del usuario del registro. Nada nuevo se enciende solo.
3. **Lo que puede tardar, en otro proceso. Siempre.** Leer lo que dicen los
   archivos por dentro y la sesión de comandos son programas aparte: si se
   atascan o se caen, la ventana no se entera.
4. **Sin avisos del sistema.** Lemon habla en el pie de su propia ventana, y si
   no está delante, no dice nada. Un buscador que interrumpe lo que estás
   haciendo es exactamente lo que no queremos.
5. **El usuario nunca ve jerga técnica.** No se menciona SQLite, ni el diario de
   cambios de NTFS, ni índices, ni FTS. Se dice "al día · 1 284 617 elementos",
   "detectar cambios al instante", "ocupa el índice".
6. **Lo que un gestor de contraseñas marca como reservado no entra al
   portapapeles.** Nunca.
7. **El portapapeles no se guarda en disco.** Solo lo que se fija a mano. Por ahí
   pasan contraseñas.
8. **Lemon no habla con internet.** Nunca por su cuenta. Lo único que sale del
   equipo son las peticiones que tú escribes y disparas. Sin telemetría, sin
   comprobar si hay versión nueva, sin catálogos remotos, sin informes de
   fallos. Se comprueba con un proxy y tiene que seguir siendo cierto.

**Lo que la regla 8 decide, para que nadie tenga que deducirlo:**

- **La búsqueda web con Enter no es una excepción.** Lemon no pide nada: abre el
  navegador, que es otro programa, con la dirección que tú disparaste. Lo que
  sale del equipo lo manda el navegador, con sus reglas y su historial. Que no
  se cuente como una excepción, porque no lo es.
- **El catálogo de `install` apuntando a una dirección web no puede venir con una
  dirección de fábrica.** Está en «qué sigue» (D2) y sigue estando, pero la
  dirección la pone la empresa que lo despliega: **sin configurar no hay
  ninguna**, y sin ninguna Lemon no pregunta a nadie. Un catálogo de fábrica
  sería una llamada a casa con otro nombre.
- **Las macros son la única excepción prevista**, y es una excepción que pide el
  usuario: peticiones que él escribe, con el permiso `net` declarado en la macro
  y la lista de dominios declarada. `MACROS.md` §10 lo desarrolla. Lemon sigue
  sin hablar con internet; lo hace la macro que tú escribiste, cuando tú la
  lanzas.
- **Las peticiones a APIs son la misma excepción, con otro nombre** (fase F).
  Una petición guardada es una que **tú escribiste**: su dirección, su verbo y su
  cuerpo los pusiste tú, y sale del equipo cuando tú la disparas. No hay ninguna
  dirección de fábrica, no hay ningún catálogo, y Lemon no pregunta a nadie por
  su cuenta ni antes ni después.

  Desde una macro pide el permiso `net` con su lista de dominios, igual que
  cualquier otra salida. Desde la ventana o desde la consola, la dispara una
  persona.

  **La regla no se borra: se enmienda aquí y dice lo mismo.** Lemon sigue sin
  hablar con internet; hablan las peticiones que tú escribiste, cuando tú las
  lanzas. Si algún día algo de Lemon llamara a una dirección que no escribió
  nadie, eso sería romper la regla, y esta enmienda no lo permite.
- **Qué sí sale del equipo, entonces:** nada, salvo lo anterior. El puente de
  PowerShell corre órdenes que tú escribes, y si esas órdenes bajan algo, lo
  bajan ellas.

Y además:

- Lemon **se instala siempre con permisos de administrador**. No hay modo sin elevar.
- El icono vive en la **bandeja** (junto al reloj), nunca en la barra de tareas.
- La instalación **agrega `lemon` al PATH** del sistema.
- La UI y el CLI son dos caras del mismo núcleo. Cualquier acción disponible en una
  debe existir en la otra.
- **Una sola ventana.** Añadir una función no puede significar añadir una pantalla:
  si hace falta, es un modo más de los que ya hay (§2.9).

---

## 1. Sistema de diseño

Hay una maqueta HTML funcional de referencia (`LemonMockup v7.html`). Es normativa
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

La maqueta fija un **escenario de 640 de ancho**: solo con 640 cuadran las otras
dos cifras que ella misma usa —la rodaja en reposo queda centrada
(264 + 112/2 = 320 = 640/2) y la barra llega justo al borde derecho
(72 + 568 = 640)—. De ahí sale el margen libre de **90 px** a cada lado, no 85:
con 85 el escenario sería de 650 y ninguna de las dos cifras encajaría.

La ventana **es más grande que la de la maqueta, por indicación expresa**: con
las medidas de allí el panel de detalles salía cortado por la derecha, no se
leía la ruta y no cabía el botón de abrir. Encoger el detalle dejaba las letras
ilegibles. Lo que **no** cambia son las relaciones que la maqueta fija: el
escenario centrado con 90 px libres a cada lado, la barra llegando al borde
derecho, la rodaja en reposo centrada y la rodaja abierta tapando 24 px de la
barra. Los valores vigentes están en `Theme.h`, que es donde manda.

```
Ventana (sin marco, fondo transparente)   980 × 718
  escenario útil                          800 × 588
  margen lateral libre                      90 px a cada lado
  margen superior libre                     40 px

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
| Sesión de comandos | El halo cambia de verde a azul | 250 ms |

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

- Arranque de Windows → Lemon queda en la bandeja, sin ventana, con el índice
  precargado. **Viene apagado de fábrica** (regla 2 de §0): se enciende en la
  configuración. Se hace con una tarea programada y no con una entrada en el
  registro, porque una entrada de arranque **nunca lanza un programa que pide
  elevación**, y Lemon la pide.
- Atajo global (predeterminado `Alt + Espacio`; alternativa `Ctrl + Shift + Espacio` o uno propio)
  o clic en el icono de la bandeja → aparece en el monitor donde está el cursor.
- **Clic fuera de la ventana → se cierra y se descarta la sesión.** La próxima vez abre limpio:
  sin texto, sin selección, en la pestaña Todo, sin sesión de comandos.
- **Excepción, y es la única: una macro en marcha no se descarta.** Sigue
  corriendo en su proceso, y lo que va contando se acumula en Lemon, no en la
  ventana: al volver a abrir, ahí está lo que pasó mientras no mirabas. Cerrar
  la ventana es dejar de mirar, no cancelar. Se para desde el menú de la
  bandeja, con `lemon macro stop`, o con `Esc` si la ventana está delante.
  Nada de esto interrumpe: la regla 4 sigue mandando y Lemon no abre la ventana
  solo para decir que terminó. `MACROS.md` §11.3 lo desarrolla.
- `Esc` con el buscador abierto → cierra, haya o no texto escrito.
- El clic derecho en el icono de la bandeja abre un menú: Abrir Lemon · Configuración ·
  Revisar el índice · Salir.

### 2.2 Búsqueda y selección

- Al abrir, el foco está en el campo de texto y **la lista no tiene nada seleccionado**.
- Sin texto: los favoritos arriba y debajo lo último que se hizo —lo que se
  abrió, las cuentas resueltas y los comandos ejecutados—.
- `↑` `↓` recorren la lista. Al pasar del último elemento se vuelve al estado sin selección.
- **`Enter` sin selección busca en la web** lo escrito, con el navegador configurado.
- **`Enter` con selección abre ese elemento.** Si es carpeta, la abre en el Explorador.
- **`Ctrl + Enter` elige dónde abrirlo** (§2.6).
- **`Ctrl` y un clic marcan varias cosas**, y `Enter` las abre todas.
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
selector **Abrir con** —que es el mismo registro de destinos de §2.6—, y las acciones:
Abrir · Ver la carpeta que lo contiene · Copiar la ruta · Añadir a favoritos ·
Enviar a la papelera (con confirmación) · Eliminar del disco (con confirmación aparte
y advertencia de que no se puede deshacer).

### 2.6 Dónde se abre cada cosa

`Enter` abre con lo que diga Windows, **salvo que el usuario haya dicho otra
cosa**. Esa preferencia existía desde la fase 6 y no la usaba nadie: se guardaba,
se enseñaba en el panel de detalles y al pulsar `Enter` se abría igualmente con
el programa de Windows. Hoy manda.

Un **destino** es un sitio donde algo puede abrirse. Salen de las aplicaciones
instaladas; además hay dos de fábrica —el Explorador y el navegador— y se puede
añadir un programa que Windows no tenga indexado.

- **`Ctrl + Enter`** sobre lo elegido abre el selector. Es un modo más de la
  ventana, no una pantalla nueva. Lo que se escriba dentro filtra destinos.
- **`Enter`** abre ahí. **`Ctrl + Enter`** abre ahí y se queda con ese destino
  para ese tipo de archivo. **`Esc`** vuelve a la lista.
- El orden no es alfabético: manda la regla puesta, después lo que de verdad se
  usa **para ese tipo**, después lo que se usa en general.

**No hay destinos de carpeta**, y es una decisión: abrir un archivo "en" una
carpeta solo podría significar copiarlo o moverlo allí, y eso choca con la
regla 2. Para llevar algo a una carpeta está el Explorador.

Las reglas puestas se ven y se quitan en la configuración. No se añaden desde
ahí: se ponen abriendo algo, que es cuando uno sabe lo que quiere.

### 2.6.1 Iconos

Toda aplicación muestra su icono real, y todo archivo el de la aplicación que lo
abre. Se obtienen con `SHGetFileInfoW` (`SHGFI_ICON | SHGFI_SYSICONINDEX`) y
`AssocQueryStringW`, y se guardan en una caché en memoria y en disco.

**Se piden en otro hilo** (regla 3): uno de la Tienda tarda cientos de
milisegundos, y pedírselos a Windows desde el hilo de la ventana trababa la lista
mientras alguien escribía. La fila se pinta cuando llegan.

A la derecha de la fila va el tamaño y la fecha, no el nombre de la aplicación:
con la ruta debajo y la aplicación a la derecha no cabía ninguno de los dos.

### 2.7 Lemon Clipboard

No estaba en el plan. Se añadió después de la fase 10 y hoy es parte del
producto.

`Ctrl + Alt + V` abre **las últimas quince cosas que se copiaron**. Las flechas
recorren la lista y **`Enter` pega donde estabas**, sin tener que volver.

- **`Ctrl + P`** fija una: sale de la cola, no se cae por mucho que se copie
  encima, y sobrevive al cierre.
- **`F2`** cambia el texto antes de pegarlo. **`Supr`** la quita.
- **Un clic pega.** Ahí no hay panel de detalles: cada fila ya es su propio
  detalle. Un texto largo se ve entero pasando el ratón por encima.

Dos reglas de §0 mandan aquí y no se negocian:

- **Lo que un gestor de contraseñas marca como reservado no entra** (regla 6).
  Se mira el valor del formato de exclusión del portapapeles, no su mera
  presencia.
- **Nada de esto se guarda en disco** salvo lo que se fija a mano (regla 7).

`Ctrl + C` de toda la vida alimenta esta lista además del portapapeles de
Windows: no hay que hacer nada distinto.

### 2.8 LemonShot

`Ctrl + Alt + C` congela la pantalla, se arrastra un rectángulo y la captura se
guarda. Va a **los dos sitios**: a Lemon Clipboard, donde se ve con su
miniatura, y al portapapeles de Windows, para que `Ctrl + V` la pegue en
cualquier parte.

La captura es **un archivo en una carpeta temporal**, y lo único que se recuerda
es su ruta. No entra en el índice.

### 2.9 Los modos de la ventana

Una sola ventana. Añadir una función no significa añadir una pantalla: significa
un modo más de estos, compartiendo la misma barra, la misma lista, el mismo pie
y la misma animación.

| | |
|---|---|
| **buscando** | lo normal |
| **vista previa de un comando** | se escribió el prefijo y todavía no se ejecutó |
| **sesión de comandos** | §3 |
| **portapapeles** | §2.7 |
| **destinos** | §2.6 |
| **aviso** | Lemon dice una frase en lugar del hueco de escribir, y al segundo se va con la animación al revés |

---

### 2.10 Lo que Lemon dice, y lo que Lemon pregunta

Dos cosas, y no son la misma:

- **Aviso.** Aparece, dice algo, se va solo. No roba el foco, no pide nada, y no
  se puede fallar al ignorarlo. Es lo de «copiado» o «captura guardada».
- **Mensaje con acciones.** Botones, y **no se va solo**: espera. Un aviso que se
  fuera solo con un botón dentro sería un botón que desaparece mientras alguien
  lo lee.

Los dos son el mismo modo de ventana, con la misma animación, la misma barra y el
mismo pie. **No hay pantalla nueva.**

Cómo se comporta el que pregunta:

- **El teclado manda.** Flechas o Tab entre botones, Enter confirma el elegido,
  Escape es siempre la salida segura. El foco vive en el campo de texto: el
  mensaje lo toma prestado y lo devuelve al irse.
- **El elegido de entrada es el que no hace daño.** Quien pulse Enter sin leer no
  rompe nada.
- **Clic fuera cierra Lemon y no hace nada.** Un destructivo no se dispara por un
  clic mal dado ni por perder el foco.
- **Con la ventana cerrada no hay mensaje con acciones.** No se abre para
  preguntar —regla 4—: lo que pida confirmación sin ventana delante se rechaza.
- **Nunca dos a la vez.** Una torre de confirmaciones apiladas es peor que la
  pregunta que se quería hacer.

### 2.11 Lo que se queda nativo, y por qué

Dentro de Lemon **no hay ni un cuadro de Windows**. Y esto no es cuestión de
estilo: un cuadro nativo se traga el bucle de eventos, y mientras está delante
`lemon test` no puede dar un paso —todo lo que preguntaba se quedaba sin poder
automatizarse—. Quitarlos es una función que se gana.

«Nada nativo» tiene un límite, y conviene escribirlo para que no parezca un
descuido:

- **El selector de archivos y de carpetas del sistema.** Reemplazarlo es escribir
  un explorador entero, y el del sistema conoce bibliotecas, redes y accesos
  recientes.
- **La elevación de permisos y el instalador.** Los pinta Windows.
- **Dos cuadros de `app/src/main.cpp`**, que se levantan *antes de que exista la
  ventana*: no hay dónde decirlo con la voz de Lemon porque Lemon todavía no
  está.

Los tres están escritos con nombre propio en `PruebaSinCuadros`, que recorre el
código entero —con las carpetas sacadas del CMake, no de una lista a mano— y falla
si aparece un cuarto.

## 3. Comandos de PowerShell

### 3.1 Interacción

- El prefijo es **`>`**. Todo lo que venga después es un comando.
- **`PWSLL:` sigue valiendo siempre**, sea cual sea el prefijo que esté puesto.
  Era el de las primeras versiones y hay quien lo tiene en los dedos; se queda
  como alias permanente, igual que los nombres en español de la consola (§4).
- El prefijo se cambia con `lemon config set ps.prefix`. Si es una palabra se le
  añaden dos puntos —sin ellos, "cmd algo" no se distingue de buscar un archivo
  que se llame así—; si es un signo, no, porque ya se distingue solo.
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

## 4. La línea de órdenes

El ejecutable `lemon` se instala en el PATH del sistema. **Toda función de la
interfaz existe también aquí.** No es un envoltorio parcial: es el mismo núcleo
por otra puerta.

### La consola es contrato

La ventana habla el idioma de quien la mira (§7). **La consola no.** Un archivo
de tareas, un `pipeline` de integración continua o el apunte que alguien dejó en
un ticket no pueden dejar de funcionar porque la máquina donde corren tenga otro
idioma puesto.

- Los nombres **canónicos** de las órdenes, de las banderas y de los huecos de
  sintaxis (`<path>`, `<extension>`) van **en inglés** y no cambian nunca.
- Los nombres **en español** —`buscar`, `abrir`, `instalar`, `favoritos`,
  `--limite`, `--contenido`— son **alias permanentes**. No están en desuso: valen
  y van a seguir valiendo. Lo que no hacen es salir en la ayuda como si fueran
  otra orden ni viajar por dentro: en cuanto se entiende lo que se escribió,
  todo pasa a ser el nombre canónico.
- **Las claves de `--json` van siempre en inglés**, en cualquier idioma de la
  interfaz. Eso lo lee un programa, no una persona.

Salida legible por defecto; `--json` en cualquier orden para salida
estructurada.

```
lemon                                  abre la ventana (equivale a lemon show)
lemon show | hide | toggle             control de la ventana
lemon quit                             cierra Lemon por completo

BUSCAR
lemon search <query> [options]         alias: buscar
  --apps --files --folders --favorites   limitar el tipo
  --content                              buscar dentro de los archivos
  --limit <n>                            (por defecto 20)     alias: --limite
  --sort name|size|modified|relevance
  --json
  ejemplos:  lemon search "*.jpg" --limit 50
             lemon search factura --content --json

ACTUAR
lemon open <path|#n> [--with <app>]    abre; #n = posición del último search
                                       --with admite el nombre de un destino,
                                       no solo la ruta de un programa
lemon reveal <path>                    abre la carpeta que lo contiene
lemon copy-path <path>
lemon trash <path> [--yes]             a la papelera
lemon delete <path> --yes              borrado definitivo (--yes obligatorio)
lemon assoc set <extension> <app>      con qué se abre cada tipo de archivo;
                                       <app> es el nombre de un destino y se
                                       comprueba que exista
lemon assoc list | clear <extension>

DÓNDE SE ABREN LAS COSAS               alias: destinos
lemon destinations list
lemon destinations add <exe>           un programa que Windows no tiene indexado
lemon destinations remove <name>

FAVORITOS                              alias: favoritos
lemon fav add <path> | remove <path> | list [--json]
lemon fav move <path> <position>
lemon fav order manual|used|alpha
lemon fav alias <path> <alias> | unalias <alias>

EL PORTAPAPELES                        alias: portapapeles
lemon clip list | copy #n | pin #n | unpin #n | remove #n | clear

ÍNDICE                                 alias: indice
lemon index status                     elementos, tamaño, última revisión
lemon index rebuild [--drive C:]       reconstrucción completa
lemon index pause | resume
lemon index add <path> | exclude <path or pattern> | include <path or pattern>
lemon index paths

HERRAMIENTAS                           alias: instalar
lemon install [what] [--list]          el catálogo de §5.1; sin --list deja la
                                       lista puesta en la ventana para que se
                                       elija y se confirme ahí

COMANDOS                               alias: ejecutar
lemon run "<command>" [--stream]       ejecuta en PowerShell
lemon session start | stop | status    la misma sesión que usa la ventana

CONFIGURACIÓN                          alias: configuracion
lemon config list [--json]
lemon config get <key>
lemon config set <key> <value>
lemon config reset [<key>]
  claves:  startup.enabled  tray.visible  hotkey.open  hotkey.clipboard
           hotkey.capture  theme  ui.language  transparency  sound.enabled
           monitor  search.appsFirst  search.wildcards  search.content
           search.web  browser  ps.enabled  ps.prefix  ps.confirm  ps.history
           windows.contextMenu  windows.respectAssoc  favorites.order
           favorites.showOnOpen  index.watch  index.systemFiles
           index.folderSizes                                    (26 en total)

SISTEMA
lemon theme dark|light|auto            alias: tema
lemon hotkey set "Ctrl+Shift+Space"    alias: atajo
lemon startup on|off                   alias: arranque
lemon context-menu install|uninstall   alias: menu-contextual
lemon doctor                           permisos, PATH, índice, puente, atajo
lemon version
lemon --help [orden]
```

**Cómo funciona por dentro:** la consola no toca la base ni el índice
directamente. Se conecta por *named pipe* (`\\.\pipe\lemon`) al proceso
residente y le manda la orden en el mismo formato que usa la interfaz. Si Lemon
no está corriendo, lo levanta en segundo plano y reintenta. Un único núcleo, dos
fachadas.

---

## 5. Arquitectura

```
lemon-core        (biblioteca estática C++)
  índice, búsqueda, destinos, favoritos, configuración, acciones de archivo,
  portapapeles, textos; no conoce Qt Widgets ni la consola

lemon.exe             (Qt Widgets) ventana, bandeja, los tres atajos globales,
                      servidor del named pipe
cli\lemon.exe         cliente del named pipe → es el `lemon` del PATH
lemon-indexador.exe   lee lo que dicen los archivos por dentro
lemon-psbridge.exe    (.NET 8) host de PowerShell con salida NDJSON
```

La consola **se llama `lemon.exe` y vive en su propia carpeta**, `cli\`, no
`lemon-cli.exe` al lado de la ventana: son dos programas distintos que se llaman
igual y en Windows no pueden estar en el mismo sitio. Lo que se teclea es
`lemon`, que es lo que importa, y **esa carpeta es la que entra en el PATH**.

**Todo lo que puede tardar corre en otro proceso** (regla 3 de §0). Si el lector
de contenido se atasca con un archivo de dos gigas o el puente de comandos se
cae, la ventana sigue buscando como si nada.

**Base de datos:** SQLite en `%ProgramData%\Lemon`, modo WAL. Son **dos
archivos**, y la diferencia entre ellos decide qué se borra al desinstalar:

- **`index.db`** es una copia de lo que hay en los discos. Rehacerlo cuesta un
  cuarto de hora de máquina y cero de persona, así que desinstalar se lo lleva.
  Dentro van también el texto leído de los archivos, la actividad reciente y la
  cola de lo que hay que releer.
- **`tuyo.db`** es lo que hizo el usuario a mano: favoritos, alias, con qué abre
  cada cosa, qué carpetas deja fuera, cuánto usa cada archivo y lo que fija en
  el portapapeles. No se deriva de nada y **sobrevive a rehacer el índice y a
  desinstalar**. Va adjuntado a la misma conexión (`ATTACH`), no en otra
  aparte: así una operación que toca las dos cosas sigue siendo una sola
  transacción.

La tabla de entradas lleva ruta, nombre, extensión, tamaño, fechas, tipo y el
número de referencia del archivo y de su padre. El índice va sobre un **número
derivado de la ruta**, no sobre el texto: indexar el texto se pasaba del tamaño
que esta misma sección permite. Hay una tabla de texto completo aparte solo para
el contenido.

**Buscar por nombre no le pregunta a la base.** Con un millón de entradas,
`GLOB` sobre SQLite no baja de 30 ms porque un comodín por delante no puede usar
el índice. El buscador vuelca una vez los nombres plegados a memoria y busca
ahí; la base sigue siendo la fuente de verdad y de ella salen los datos completos
de los veinte resultados que se enseñan. `Indice::porPatronDeNombre` hace la
misma consulta con `GLOB` de verdad y una prueba comprueba que las dos respuestas
coinciden.

**Escaneo inicial:** lectura directa de la tabla maestra de archivos de cada volumen NTFS,
no recorrido con `FindFirstFile`. Los 663 759 elementos de este equipo
salen en 21 s entre los dos discos.

**Cambios en vivo:** diario de cambios USN por volumen, con el número de secuencia
guardado para sobrevivir a reinicios. Un archivo descargado aparece en menos de un segundo.

**Se indexa todo tipo de archivo**, sin excepciones por extensión, y las
exclusiones las pone el usuario —**con una única excepción de fábrica**: la
carpeta donde está instalado Windows, y la de Lemon.

Es la regla 1 de §0, y entró por indicación expresa **en contra de lo que decía
antes esta sección**. Ahí dentro no hay nada que el usuario busque —son archivos
del sistema, y muchos enlaces duros a copias del almacén de componentes— y
dejarlos fuera quita ciento treinta mil resultados que solo estorban. Se le
pregunta al sistema dónde está Windows (`%SystemRoot%`), no se supone
`C:\Windows`, y **es una regla como cualquier otra: se puede quitar**.

Y Lemon **no crea nada en el disco de nadie**: el escaneo abre el volumen en solo
lectura y no crea el diario de cambios cuando no existe, porque eso sería
modificar la configuración del equipo (regla 2).

**Elevación:** el instalador exige administrador y el ejecutable declara
`requireAdministrator` en su manifiesto. Así el diario USN, la escritura en `%ProgramData%`,
el menú contextual y los comandos de PowerShell funcionan desde el primer arranque
sin pedir permiso otra vez.

### 5.1 El catálogo de herramientas

Escribir `install` —o `instalar`— saca un catálogo de **38 programas de
desarrollo** agrupados por para qué sirven, y `Enter` instala con su barra de
progreso.

La lista está **escrita a mano dentro del código, a propósito**. El instalador de
Windows no sabe contestar en un formato que se pueda leer de fiar: devuelve una
tabla alineada con espacios, con las cabeceras traducidas al idioma del equipo y
los nombres recortados con puntos suspensivos. Sabiendo de antemano cómo se llama
cada cosa, ese problema desaparece. Cada identificador está comprobado uno a uno
contra el catálogo real.

Instalar **lo pide siempre una persona mirando** (regla 2): `lemon install` sin
`--list` no instala nada, deja la lista puesta en la ventana.

---

## 6. Las fases

Cada fase termina con algo que se puede ejecutar y probar. No se pasa a la siguiente sin
cumplir los criterios de aceptación. No adelantar trabajo de fases posteriores.

Las diez de abajo son las del plan original y están hechas. Después vinieron
otras que no estaban previstas —el portapapeles, las capturas, dos deudas, la
fase 0 (bilingüe) y la fase A (destinos)—, y las que faltan están en
`ESTADO.md` §8. El detalle de todas, con lo medido y lo decidido, en
`PROGRESS.md`.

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
- Todo tipo de archivo, con la única exclusión de fábrica de §5.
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
- Abrir con: lista de aplicaciones capaces, y opción de fijar la asociación
  **dentro de Lemon**. Lo que el usuario fija manda siempre: ver §2.6.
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

### Fase 9 — La sesión de comandos, con salida en vivo y barras de progreso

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

- La consola con todas las órdenes de la sección 4, cliente del named pipe.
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
- Nada de dependencias que no estén justificadas. Son cuatro: Qt, SQLite, el
  puente de .NET y **Lua**, esta última decidida para la fase 2 y justificada en
  `MACROS.md` §3. Ninguna se nombra al usuario.
- **Ningún texto que vea una persona se escribe dentro del código.** Viven en
  `core/textos/<idioma>.txt` con una clave estable, y se piden por esa clave. La
  clave es un `enum` generado antes de compilar: escribirla mal es un error de
  compilación, no una frase en blanco.
- **Los dos idiomas se mantienen enteros a la vez.** Si a uno le falta una clave,
  **no compila** y dice cuál falta. Caer al otro en silencio dejaría media
  ventana en cada idioma, y eso no se ve hasta que lo ve un usuario. Hay además
  una prueba que recorre el código y falla si alguien vuelve a escribir una
  frase suelta.
- El idioma sale de Windows, se cambia en la configuración y se puede fijar por
  política. **La consola no cambia con él** (§4).
- **El idioma y el país son cosas distintas.** El primero es de quien mira; el
  segundo, de dónde está. Los números, los tamaños y las fechas salen de las
  costumbres del sistema; los plurales, de reglas de plural. Las frases con
  datos dentro se arman con marcadores con nombre, nunca pegando trozos: el
  orden de las palabras cambia de una lengua a otra.
- Sin jerga, tal como está en la maqueta.
- Antes de inventar una pantalla o un texto que no esté aquí ni en la maqueta, preguntar.

---

## 8. Referencia rápida de la maqueta

`LemonMockup v7.html` — se abre en el navegador y trae una barra de pruebas.

| Acción | Cómo |
|---|---|
| Abrir / cerrar | clic en el limón de la bandeja, o `Alt + Espacio` |
| Ver los límites de la ventana | tecla `B` |
| Cambiar de tema | tecla `T` |
| Simular una descarga | tecla `D` |
| Comodines | escribir `*.jpg`, `toll*.sql`, `D:\Proyectos\atsol\assets\*.png` |
| Comandos | `>` y `Enter`; después `get-service`, `dir`, `whoami`, `clear` |
| Detalles | un clic en una fila; probar con la imagen y con el mp3 |
| Abrir | doble clic, o `↓` y `Enter` |