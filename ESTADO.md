# Lemon — dónde estamos

**Versión 0.1.2** · etiquetada en `main` · instalador listo

> **La versión de referencia es `ESTADO.en.md`.** Esta se mantiene al día con
> ella; si alguna vez difieren, manda la inglesa. Ver §9.

Este documento cuenta qué es Lemon hoy, qué hace, cómo está hecho por dentro y
qué falta. No es la especificación —esa es `Lemon.md`, que sigue mandando— ni el
diario —ese es `PROGRESS.md`—. Es la foto del estado actual.

---

## 1. Qué es

Un buscador de escritorio para Windows, tipo Spotlight, que vive en la bandeja
del sistema. Se abre con `Alt + Espacio`, encuentra lo que hay en el equipo al
instante, y actúa sobre ello.

Con el tiempo se le fueron sumando cosas que no estaban en el plan y que hoy son
parte de lo que es: ejecutar comandos, un portapapeles con memoria, recortar la
pantalla, instalar herramientas, y elegir dónde se abre cada cosa.

**En números:** 54 archivos de pruebas con **631 pruebas** que pasan, 39 opciones
de configuración, 29 órdenes de consola, 622 textos en dos idiomas, y 48 casos de
interfaz que manejan la ventana de verdad —uno por cada modo, más 3 que tienen
que fallar—.

---

## 2. Qué hace

### Buscar

- **Por nombre**, según se escribe, sin distinguir mayúsculas ni acentos.
- **Por lo que dicen los archivos por dentro**, en una tabla de texto completo
  aparte. Se puede apagar.
- **Con comodines**: `*.jpg`, `toll*.sql`, `D:\Proyectos\*.png`.
- **Ordenado por lo que importa**: coincidencia exacta primero, luego por el
  principio, por palabra, y en cualquier parte. Desempata por lo que abres más y
  lo que abriste hace poco.
- **Sin escribir nada**: los favoritos arriba y debajo lo último que hiciste.

### Actuar

Abrir, abrir con otra aplicación, ir a la carpeta, copiar la ruta, mandar a la
papelera, borrar. Con detalles del archivo a un clic: tamaño, fechas, con qué se
abre, miniatura real, y un reproductor con onda para el audio.

### Cuentas rápidas

Escribe `5*5` o `1200/800` y sale el resultado arriba del todo. Se copia con
Enter. Lo calculado queda apuntado y se ve al abrir Lemon sin escribir nada.

Escrito a mano, con su propio analizador: `2024`, `v1.2.3` y `192.168.1.1`
**nunca** se confunden con una cuenta.

### Comandos

Escribe `>` —o `PWSLL:`, que sigue valiendo— y lo que venga después va a
PowerShell, en una sesión que recuerda:
`$x = 5` y luego `$x + 37` da 42. La salida llega en vivo, coloreada por flujo,
con barras de progreso de verdad —las de PowerShell y las que dibujan con texto
`curl`, `git`, `winget`, `pip`, `npm` y `robocopy`—. Se corta con Escape.

### Instalar herramientas

Escribe `install` —o `instalar`— y sale un catálogo de **38 programas de
desarrollo** —Git, VS
Code, Docker, Node, Python, .NET, Java, Go, Rust, Terraform, kubectl, DBeaver,
Postman, PowerToys, Ollama…— agrupados por para qué sirven. Enter instala, con su
barra de progreso.

Cada identificador está comprobado uno a uno contra el catálogo real.

### Lemon Clipboard

`Ctrl + Alt + V` abre las últimas quince cosas que copiaste. Flechas para
moverte, **Enter pega donde estabas** sin que tengas que volver tú.

- **Fijar** (`Ctrl+P`) saca una de la cola: no se cae por mucho que copies
  encima, y sobrevive al cierre.
- **Editar** (`F2`) cambia el texto antes de pegarlo.
- **Quitar** (`Supr`).
- Un clic pega. No hay panel de detalles ahí: cada fila ya es su propio detalle.
  Un texto largo se ve entero pasando el ratón por encima.

### LemonShot

`Ctrl + Alt + C` congela la pantalla, arrastras un rectángulo y la captura se
guarda. Va a **los dos sitios**: a Lemon Clipboard, donde se ve con su miniatura,
y al portapapeles de Windows para que `Ctrl+V` la pegue en cualquier parte.

### Mensajes

Cuando Lemon tiene algo que decir, aparece con su animación de siempre, la barra
dice una frase en lugar del hueco de escribir, y al segundo se va con la misma
animación al revés. Sin panel, sin robar el foco.

**Lemon no manda avisos del sistema. Nunca.** Un buscador que interrumpe lo que
estás haciendo es exactamente lo que no queremos.

### Desde la consola

`lemon` está en el PATH y hace todo lo que hace la ventana: `search`, `open`,
`fav`, `clip`, `index`, `run`, `config`, `doctor`… 23 órdenes, `--json` en todas,
códigos de salida coherentes.

```
lemon search "*.pdf" --json --limit 5
lemon clip list
lemon doctor
```

---

## 3. Cómo está hecho

### Las piezas

```
   lemon.exe  ── la ventana, la bandeja, los tres atajos
       │
       ├── lemon-indexador.exe   lee lo que dicen los archivos por dentro
       ├── lemon-psbridge.exe    la sesión de PowerShell (.NET 8)
       └── lemon.exe (cli/)      la línea de órdenes, por tubería con nombre
```

**Todo lo que puede tardar corre en otro proceso.** No es una preferencia de
estilo: es la regla que evita que la ventana se congele. Si el lector de
contenido se atasca con un archivo de dos gigas, o el puente de comandos se cae,
Lemon sigue buscando como si nada.

La línea de órdenes vive en una carpeta aparte (`cli\`) porque la ventana y la
consola son dos programas distintos que se llaman igual, y en Windows no pueden
estar juntos. Lo que se escribe es `lemon`, que es lo que importa.

### El índice

Un SQLite con el diario de escritura por delante, en `%ProgramData%\Lemon`.

- **`entradas`**: archivos y carpetas juntos, con una columna que dice cuál es
  cada uno. Juntos a propósito: una carpeta es lo que le da su ruta a un
  archivo, así que no son dos cosas separables.
- **`aplicaciones`**: aparte, y se rellena en cada arranque preguntándole a
  Windows. Están listas desde el primer segundo, con el índice de archivos
  todavía vacío.
- **`contenido`**: texto completo, sin guardar el texto original. Guardarlo
  costaba 2,3 GB para 240 000 archivos.

Se llena leyendo la tabla maestra del disco y se mantiene al día con el diario
de cambios de NTFS, que persiste: al arrancar, Lemon procesa lo que pasó
mientras estaba cerrado.

### Lo que se ve

Una sola ventana con seis modos: **buscando**, **vista previa de un comando**,
**sesión de comandos**, **portapapeles**, **destinos** y **aviso**. Todos
comparten la misma barra, la misma lista, el mismo pie y la misma animación.
Añadir una función no ha significado nunca añadir una pantalla.

---

### Los dos idiomas

Lemon habla inglés y español, y **ningún texto que vea una persona está escrito
dentro del código**. Los 499 que hay viven en `core/textos/en.txt` y `es.txt`
con una clave estable, y se piden por esa clave.

La clave es un `enum` generado antes de compilar, no una cadena: escribirla mal
es un error de compilación. **Si a un idioma le falta una clave, no compila.**
Caer al otro en silencio dejaría media ventana en cada uno, y eso no se ve hasta
que lo ve un usuario. Hay además una prueba que recorre el código y falla si
alguien vuelve a escribir una frase suelta.

El idioma sale de Windows, se cambia en configuración y se aplica al momento.

**La consola no cambia con él.** Los nombres de las órdenes, los de las banderas
y las claves de `--json` son ingleses y no cambian nunca: un archivo de tareas o
un `pipeline` no puede dejar de funcionar porque la máquina donde corre tenga
otro idioma puesto. Los nombres de siempre en español —`buscar`, `abrir`,
`instalar`, `--limite`— siguen valiendo como alias permanentes.

**El idioma y el país son cosas distintas.** El primero es de quien mira; el
segundo, de dónde está. Se puede tener Lemon en inglés viviendo en España, y
entonces «1.284.617 elementos» se sigue escribiendo como aquí se escribe. Los
números, los tamaños y las fechas salen de las costumbres del sistema; los
plurales, de una regla.

### Dónde se abre cada cosa

Enter abre con lo que diga Windows, **salvo que tú hayas dicho otra cosa**.

Con **Ctrl+Enter** sobre lo elegido se abre el selector de destinos: las
aplicaciones instaladas, el Explorador y el navegador. Enter abre ahí;
Ctrl+Enter abre ahí y se queda con ese destino para ese tipo de archivo.

El orden no es alfabético: manda tu regla, después lo que usas para ese tipo de
archivo, después lo que usas en general. Abrir tres veces los `.psd` con el
mismo programa lo deja arriba sin configurar nada.

Con Ctrl y un clic se marcan varias cosas y se mandan todas al mismo sitio.

No hay destinos de carpeta a propósito: abrir algo «en» una carpeta solo podría
significar copiarlo o moverlo allí. Para eso está el Explorador.

### Buscar en otras escrituras

Ignorar mayúsculas y acentos ya funcionaba para español e inglés. Fuera de ahí:

- **Turco.** El plegado es el de Unicode, no el del país. Con la regla turca
  «I» baja a «ı» y la misma búsqueda daría un resultado en Estambul y otro en
  Madrid.
- **Alemán.** «Straße» y «Strasse» son la misma calle y se encuentran igual.
- **Chino, japonés y coreano.** No se segmenta, a propósito: de los cuatro
  niveles del orden de resultados, el de «por palabra» no aplica donde no hay
  espacios. Los otros tres sí. Lo que se hace, porque sale gratis, es contar el
  cambio de escritura como frontera.
- **De derecha a izquierda.** La ventana no está en espejo todavía, pero nada
  fija la alineación a la izquierda ni parte un texto contando posiciones.

---

## 4. Rendimiento

Todo esto se midió en un equipo de verdad, antes y después. Los cuatro eran
fallos que se notaban al usarlo.

| | antes | después |
|---|---|---|
| Buscar con contenido, por tecla | 2 527 ms | **65 ms** |
| 80 fichas por ruta | 10 069 ms | ~1 ms |
| 20 iconos con la caché vacía | segundos | **2 ms** |
| Recibir 20 000 líneas de un comando | ~4 h | **539 ms** |
| Lemon en reposo mientras indexa | un núcleo entero | **0 %** |
| Diario de escritura | 495 MB | **64 MB** |
| Tamaño del índice | 2 330 MB | 383 MB |
| Buscar "e" con 660 766 elementos | 28 ms | **20 ms** |
| Enterarse de que un archivo cambió por dentro | nunca | **medio minuto** |
| Elegir destino con 2 000 programas | 60 ms | **19 ms** |

### La primera vez, y todas las demás

La primera vez hay que recorrer los discos enteros y eso son minutos. Antes no se
decía: una barra donde escribir y nada que aparecía. Ahora el panel entero lo
dice, con una barra que se mueve mientras se lee —sin total, porque nadie sabe
cuántos archivos hay hasta haberlos contado— y con lo que lleva encontrado.

**Y mientras tanto no se busca.** Buscar sobre media lista no contesta menos,
contesta **mal**: lo que aún no se ha leído no está, y una respuesta incompleta
que no se anuncia como incompleta es peor que ninguna. El corte está en la
ventana y no solo en el buscador, porque la lista se refresca sola por muchas
razones —el vigilante ve moverse un archivo, una macro acaba de mover cien— y
cualquiera de ellas dejaría media lista debajo del cartel.

Se acaba **cuando los nombres están todos**, no cuando acaba el escaneo entero:
los pesos y las fechas llegan después y buscar no los necesita. De paso, mientras
prepara ya no se rehace el buscador cada veinte segundos para alimentar una lista
que nadie mira.

**La segunda vez esto no aparece.** El índice ya está hecho, no hay nada que
escanear y se busca desde el primer instante: medido sobre un millón de entradas
recién abiertas del archivo, **la primera búsqueda cuesta lo mismo que la
décima** —no hay trabajo escondido en la primera tecla— y algo que casa con pocos
sale por debajo del milisegundo.

### Y lo que midió la fase R, con el banco por motor

Los de arriba se arreglaron mirando lo que se notaba. La fase R hizo lo contrario:
primero un banco que mide por motor —tiempo, CPU y memoria, mediana y peor, nunca
media— y después **nada se tocó sin medir antes y después**. Lo que no mejoró se
revirtió, y está escrito en `PROGRESS.md` con lo que costó averiguarlo.

| | antes | ahora | |
|---|---|---|---|
| Buscar `garita` sobre 700 000 | 14,64 ms | **3,14 ms** | −79 % |
| Buscar `*.jpg` sobre 700 000 | 8,85 ms | **1,50 ms** | −83 % |
| Buscar `e` sobre 700 000 | 23,79 ms | **19,75 ms** | −17 % |
| Alta en lote de 100 000 | 771,51 ms | **623,07 ms** | −19 % |
| Tamaño por millón de entradas | 281,50 MB | **267,97 MB** | −5 % |
| El primer comando de PowerShell | ~553 ms | **~3 ms** | se paga al escribir |

**Cómo se consiguió, en una línea cada uno:**

- **Buscar va por cajones.** Un cajón por cada trozo de tres letras, y dentro los
  nombres que lo llevan **en cualquier sitio** —no solo al principio: Lemon busca
  por dentro—. Escribir tres letras o más deja de recorrer los 14,5 MB de
  nombres. Cuesta 42 MB de memoria. Los comodines usan el mismo cajón: `*.exe`
  lleva `.exe`, y ese cajón son los ejecutables, no el disco.
- **Y no se arma lo que nadie va a ver.** Una letra casa con tres de cada cuatro
  archivos y se enseñan cuarenta. Lo que no puede entrar se descarta con una cota
  barata, sin medirle la ruta. **Se cuenta igual**: el pie dice cuántas hay, no
  cuántas caben.
- **Mirar los patrones salió del hilo de la ventana.** No se hizo más rápido
  —cuesta un milisegundo por patrón y mega, medido—: se movió. La ventana latió
  37 veces mientras miraba 4 MB con 36 patrones.
- **Se quitó un índice que nadie consultaba**, el de `extension`.
- **La sesión de comandos se estrena mientras se escribe.** Lo que se pagaba al
  pulsar Enter no era ejecutar —eso son 2,83 ms—, era estrenar. En cuanto aparece
  el prefijo `>` ya se sabe a qué se viene, y hasta el Enter hay segundos de
  sobra. Quien no escribe comandos nunca levanta el puente ni paga sus 68 MB.

**Lo que sigue abierto, dicho claro.** Con **una sola letra** no hay trozo de tres
y no hay cajón: `e` sigue recorriendo el bloque entero y sigue creciendo con el
disco. Medido a dos tamaños, llegaría al límite de 30 ms alrededor del millón
largo de entradas. Es el primero de la lista para cuando se vuelva por aquí.

**Qué era cada uno**, porque el patrón se repite:

- **`entradas` no tenía índice por ruta.** Cada resultado del contenido
  recorría las 653 957 filas, ochenta veces por tecla. Se arregló indexando un
  *número* derivado de la ruta en vez del texto, para no pasarse del tamaño que
  la especificación permite.
- **Los iconos se le pedían a Windows en el hilo de la ventana.** Uno de la
  Tienda son cientos de milisegundos. Ahora se piden aparte y la fila se pinta
  cuando llegan.
- **El escaneo entero era una sola transacción.** Tomaba el cerrojo quince
  minutos y el diario crecía sin poder consolidarse. Ahora se confirma cada
  20 000 filas, y lo que lleva guardado se puede buscar sin esperar al final.
- **El vigilante se miraba a sí mismo escribir el índice.** Un núcleo entero
  gastado en descartar sus propias escrituras.
- **Medir el texto de cada línea nueva remedía todas las anteriores.** Coste
  cuadrático: dos millones de mediciones para dos mil líneas.

Ninguno se encontró leyendo el código. Todos salieron midiendo.

### Lo tuyo y lo derivado

Hay dos archivos, no uno.

`index.db` es una **copia de lo que hay en los discos**. Rehacerlo cuesta un
cuarto de hora de máquina y cero de persona, así que desinstalar se lo lleva.
Dentro van también la caché de iconos, el texto leído de los archivos, la
actividad reciente y la cola de lo que hay que releer.

`tuyo.db` es **lo que hiciste a mano**: favoritos, alias, con qué abres cada
cosa, qué carpetas dejas fuera, cuánto usas cada archivo y lo que fijas en el
portapapeles. No se deriva de nada y no hay forma de volver a calcularlo, así
que **sobrevive a rehacer el índice y a desinstalar**.

Van adjuntados a la misma conexión (`ATTACH ... AS tuyo`) y no en dos bases
aparte: una operación que toca las dos cosas sigue siendo una sola transacción.

### Los archivos que cambian

El vigilante ve el cambio y **apunta la ruta**; no abre el archivo. El lector de
contenido —otro proceso— se lleva lo apuntado antes que nada cuando le toca,
medio minuto después. Borrar se lleva el texto; renombrar lo muda sin releer
nada.

Apuntar diez mil archivos cambiados cuesta 243 ms. Enterarse repasando el
índice entero costaría 126 ms con 100 000 elementos y unos 800 con los 660 766
de esta máquina —y creciendo—, cada vez.

---

## 5. Lo que no se negocia

Reglas que se han mantenido en todo, y que explican varias decisiones que de
otro modo parecerían raras.

1. **La carpeta de Windows queda fuera del índice.** Y la de Lemon también.
2. **Nada de tocar el sistema por su cuenta.** Arrancar con Windows y la entrada
   del menú del clic derecho están **apagadas de fábrica** y solo escriben en la
   parte del usuario del registro.
3. **Lo que tarda, en otro proceso.** Siempre.
4. **Sin avisos del sistema.** Lemon habla en el pie de su propia ventana, y si
   no está delante, no dice nada.
5. **El usuario nunca lee jerga.** No se nombra SQLite, ni el diario de cambios,
   ni FTS. Se dice «al día · 1 284 617 elementos».
6. **Lo que un gestor de contraseñas marca como reservado no entra al
   portapapeles.** Nunca.
7. **El portapapeles no se guarda en disco.** Solo lo que fijas a mano. Por ahí
   pasan contraseñas.
8. **Lemon no habla con internet.** Nunca por su cuenta. Lo único que sale del
   equipo son las peticiones que tú escribes y disparas. Sin telemetría, sin
   comprobar si hay versión nueva, sin catálogos remotos, sin informes de
   fallos. Se comprueba con un proxy y tiene que seguir siendo cierto.

Sobre la octava, que es la más fácil de romper sin querer:

- **La búsqueda web con Enter no es una excepción.** Lemon no pide nada: abre el
  navegador, que es otro programa, con la dirección que tú disparaste.
- **El catálogo remoto de `install` —que está en «qué sigue»— no puede venir con
  una dirección de fábrica.** La pone quien lo despliega; sin configurar no hay
  ninguna, y sin ninguna Lemon no pregunta a nadie.
- **Las macros son la única excepción prevista**, y la pide el usuario: peticiones
  que él escribe, con permiso `net` y dominios declarados (`MACROS.md` §10).
- Hoy, **el código no tiene ni una línea de red**: ni una petición, ni un socket.
  Lo único que se parece es la tubería con nombre entre `lemon` y la ventana, que
  no sale del equipo. Hay una prueba que lo vigila, y `sin-internet.ps1` corre la
  suite entera con todo el tráfico saliente bloqueado.

---

## 6. Cómo se construye y se prueba

```powershell
.\build.ps1 -Config Release          # compila y publica el puente
.\run-tests.sh Release               # las 470 pruebas
.\build.ps1 -Config Release -Msi -Desktop   # el MSI, en el escritorio
.\build.ps1 -Config Release -Wiki           # la wiki, en build\wiki
.\sin-internet.ps1                          # la suite, sin salida a internet
lemon test                                  # los casos de interfaz
```

**Instalar pide administrador**, y no es un capricho: leer la tabla maestra de un
disco y su diario de cambios no se puede sin ello.

Las pruebas que tocan discos de verdad **se saltan** si no corres elevado, y lo
dicen. Las que comprueban textos fijan idioma y país: sin eso, lo que comprueban
dependería de cómo tenga configurado el equipo quien las lanza.


### El banco de pruebas

`lemon bench` mide Lemon **por motor**, que es lo que permite mirar uno sin el
ruido de los demás: el índice, la búsqueda, el contenido, los patrones, el
generador, las macros, las bases, el puente, la ventana y los iconos.

    lemon bench list                  # qué motores hay
    lemon bench run busqueda          # uno solo
    lemon bench run                   # todos, y deja el informe
    lemon bench compare               # las dos últimas vueltas

De cada cosa se mide **tiempo, CPU y memoria**, con **mediana y peor caso, nunca
la media**, y diciendo de cuántas muestras salió cada cifra: un número sin eso no
se puede comparar con el de la semana que viene.

Antes de empezar mira **cómo está el equipo** y lo marca en el informe si estaba
cargado. Y calienta antes de medir, descartando lo primero: la caché fría y la
caliente son dos cosas distintas, las dos interesan, y mezcladas no dicen nada.

El informe es una página que se abre sin internet, con la comparación contra la
vuelta anterior —que es lo único que convierte una cifra en información—,
filtrable por módulo, y con lo que está **rozando su límite** arriba y marcado.
Se guardan las veinte últimas vueltas.

Los ocho módulos que no piden ventana corren **desde la consola**, que es donde
hace falta que corran: en un agente de integración continua una regresión se caza
el día que entra.

**Lo que el banco no es**: no optimiza nada. Es el instrumento. La línea base
está en `PROGRESS.md`, módulo por módulo, con los cuatro números por los que hay
que empezar.

### Las pruebas de la ventana

`lemon test` abre un Lemon **aparte** —su propia carpeta de datos, su propia
tubería, nunca el tuyo— y le manda pasos escritos en archivos de texto
(`pruebas/ui/*.lemontest`). Los clics y las teclas se inyectan en los widgets;
no se mueve el ratón del sistema, así que puedes seguir usando el equipo
mientras corren. Los elementos se señalan por nombre, nunca por posición, y si
un selector no encuentra nada el caso falla.

Los clics y las teclas se inyectan en los widgets, así que puedes seguir usando
el equipo mientras corren. La ventana de prueba **sí** aparece, y aparece donde
diga la configuración: si eso es encima de donde estás trabajando, un clic tuyo
se lleva el foco a mitad de un caso y la suite oscila sin que nada esté mal. Con
`LEMON_MONITOR=1` sale en el segundo monitor y deja el primero en paz:

    $env:LEMON_MONITOR = "1"; lemon test run pruebas\ui

Hay un caso por cada uno de los cinco modos de la ventana, más la
configuración, y tres más en `pruebas/ui-rotos` que **tienen que fallar**: son
los que comprueban que la herramienta no se calla.

Y cinco de **regresión de rendimiento y de recorrido**, que son los que sigue
alguien que usa Lemon de verdad: escribir una búsqueda larga y que conteste
dentro del tope, marcar un favorito desde los detalles y ponerle un nombre
corto, buscarlo por ese nombre, encontrarlo al abrir con el atajo, y recorrer
las seis pestañas de configuración comprobando que lo que se toca **queda
guardado**. El del tope mira el número que midió el buscador, no el reloj del
caso, y exige que sea de una búsqueda recién hecha con algo escrito: sin eso,
un caso saldría verde mirando el cero de fábrica.

Cada ejecución deja un reporte HTML de una página, con los fallos arriba y
abiertos, y capturas del paso que falló y del anterior. Se guardan las veinte
últimas.

**Lo que esto no cubre, a propósito**: la animación de apertura y su fluidez, el
atajo global, la densidad por monitor, el menú del clic derecho del Explorador y
el instalador. Eso sigue siendo comprobación a mano, y `VERIFY-WINDOWS.md` tiene
los pasos exactos.

### La wiki

`build.ps1 -Wiki` genera catorce páginas —siete por idioma— a partir de los
documentos de este repositorio, del catálogo de órdenes de la consola y de las
cabeceras de `lemon-core`. El texto sigue viviendo en Markdown y versionado:
nadie edita HTML a mano. Lleva su propio buscador, no pide nada a ningún
servidor y se abre desde un pendrive.

### El instalador

Programas en `%ProgramFiles%\Lemon`, datos en `%ProgramData%\Lemon`, `lemon` en
el PATH del equipo y acceso en el menú de inicio.

Desinstalar se lleva **lo que Lemon derivó** —el índice, su diario, la caché de
iconos, el historial de órdenes— y deja `tuyo.db` y tus preferencias. Si
reinstalas, tus favoritos siguen ahí; y si no, los borras tú cuando quieras.

Actualizar sobre una instalación anterior **no pierde el índice ni la
configuración**.

---

## 7. Fallos conocidos

- **Abrir la ventana mientras escanea puede colgar Lemon, y Windows lo mata.**
  Encontrado instalando el paquete en un equipo de verdad, el 22/08/2026: se
  lanzó `lemon.exe` sin banderas —que abre la ventana— con el índice pendiente de
  revisar, y ochenta segundos después el registro de sucesos decía *«The program
  lemon.exe version 0.1.2.0 stopped interacting with Windows and was closed»*.
  Arrancado en bandeja (`--bandeja`, que es como lo lanza el acceso del menú de
  inicio) el mismo equipo va bien: responde, busca en 44-103 ms y se sostiene.
  El escaneo corre en su hilo desde la fase 5, así que lo que bloquea el bucle
  de mensajes es otra cosa y **está sin averiguar**. `lemon test` no puede verlo:
  esto es Windows decidiendo que un programa no contesta, no una prueba de
  lógica.
- **La tarea de arranque sobrevive a la desinstalación.** La crea Lemon, no el
  instalador, así que el instalador no sabe que existe. Windows intenta arrancar
  un Lemon que ya no está y falla en silencio.
- **El texto de ayuda del recorte** sale centrado en todos los monitores juntos,
  así que en el principal no se lee.
- **El texto del instalador va en un solo idioma.** No es que un MSI no pueda
  llevar varios: Windows Installer lo hace con transformaciones de idioma
  incrustadas. Lo que pasa es que **WiX 5 no sabe generarlas**: su `-culture`
  admite una sola cultura por paquete, y la propuesta de hacerlo nativo sigue
  abierta y sin versión asignada. Para un MSI bilingüe habría que construir uno
  por idioma y coserlos después con una herramienta de fuera.
- **La documentación sigue en español.** El código y la interfaz ya no.
- **El paquete no va firmado.** Windows avisará de que el editor es desconocido.

---

## 8. Qué sigue

Las dos deudas que bloqueaban lo demás **están cerradas y medidas** (§3 y §4).
Las fases **T1** (automatizar la interfaz), **T2** (el reporte de las pruebas) y
**W** (la wiki) también están cerradas: §6 cuenta qué hacen y `PROGRESS.md` qué
se midió.

### El orden

    Fase 2 (macros) → B → C → D → D2 → F → G

**Macros va primero** porque la fase de APIs depende de ella y porque sus dos
condiciones previas ya están cerradas. **B** (permisos en el índice), **C**
(unidades de red) y **D** (política y despliegue) no dependen de nada y podrían
ir en paralelo.

- **Fase 2 — Macros con Lua.** Documentada entera en `MACROS.md`: un lenguaje
  para automatizar, en su proceso, hablando solo con Lemon y con permisos
  declarados por macro. Lua ya está decidido.
- **B — Permisos en el índice.**
- **C — Unidades de red.**
- **D — Política, registro y datos sensibles.** Incluye el bloqueo de patrones
  en el portapapeles y la retención del registro de auditoría.
- **D2 — Catálogo remoto**: instalar apuntando a una dirección web en vez de a
  la lista escrita a mano.
- **F — APIs.** Añade `lemon.api.run` y `lemon.api.request` a las macros, bajo
  un permiso `net` con la lista de dominios declarada.
- **G.**

### Suelto, sin fase asignada

- **Voz.** Palabra mágica primero, porque es lo más difícil y conviene saber
  pronto si se sostiene. Empieza por medir tres números: falsos positivos por
  hora, gasto en reposo, y cuánto tarda en despertar.
- **Ordenar el escaneo** para que entren primero tus carpetas y no rutas
  profundas del sistema.

---

## 9. Los documentos

**Cuando dos se contradicen, manda `Lemon.md`.** Y si lo que dice `Lemon.md` ya
no es verdad, se corrige `Lemon.md`: no se le quita el rango ni se archiva. La
historia entera está en `PROGRESS.md`, que **no se edita hacia atrás**.

| | qué es | estado |
|---|---|---|
| `Lemon.md` | La especificación. Manda sobre todo lo demás. | Al día |
| `ESTADO.md` | Este. La foto de lo que Lemon es hoy. | Al día |
| `PROGRESS.md` | El diario: qué se hizo en cada fase, qué se midió, qué se decidió y por qué. No se reescribe. | Al día |
| `MACROS.md` | La especificación de la fase 2, que es la siguiente. **Todavía no hay código.** | Al día |
| `VERIFY-WINDOWS.md` | Lo que hay que comprobar a mano, con permisos de administrador. | Al día |
| La wiki | No es un documento: se **genera** de los cinco de arriba con `build.ps1 -Wiki`. No se edita. | Se rehace en cada construcción |

### En qué idioma está cada uno

**Los cinco tienen versión en inglés, y la inglesa es la de referencia.** La
española se mantiene al día con ella; si alguna vez difieren, manda la inglesa.

| en inglés | en español |
|---|---|
| `Lemon.en.md` | `Lemon.md` |
| `ESTADO.en.md` | `ESTADO.md` |
| `PROGRESS.en.md` | `PROGRESS.md` |
| `MACROS.en.md` | `MACROS.md` |
| `VERIFY-WINDOWS.en.md` | `VERIFY-WINDOWS.md` |

**Esto no es opcional y no admite excepciones**: la wiki se genera de estos cinco
y sale en los dos idiomas. Un documento sin su pareja deja media wiki vacía en
inglés, y eso no se ve hasta que lo abre alguien de fuera. Hay una prueba que
compara página por página y falla si dos dicen lo mismo.

Y por lo mismo, **cada cabecera pública de `lemon-core` lleva su comentario en
los dos idiomas**, detrás de una línea `// ── EN ──`: la página de la referencia
del código se genera de ahí. Si falta, no construye.
