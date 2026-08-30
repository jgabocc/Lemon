# Progreso

Una entrada por fase: qué quedó hecho, qué se decidió y qué queda pendiente.

---

## Fase 1 — Esqueleto, ventana y bandeja

**Hecho**

- Proyecto CMake con Qt 6.8.3 y MSVC 2022. Objetivos: `lemon-core` (estática),
  `lemon-app` (estática, la interfaz), `lemon.exe` y `lemon-tests.exe`.
  `sqlite3` entra como amalgama oficial en `third_party/sqlite` (3.50.4).
- `core/include/lemon/Theme.h` reúne **todos** los tokens de la sección 1:
  paleta (`fruta::`), los tres modos de tema, la escala de texto (`tipo::`),
  las medidas (`medida::`) y el movimiento (`movimiento::`) con las curvas
  `cubic-bezier` de la maqueta. Ningún valor suelto en el resto del código.
- Ventana sin marco, transparente, siempre encima y fuera de la barra de
  tareas (`Qt::Tool | FramelessWindowHint | WindowStaysOnTopHint` +
  `WA_TranslucentBackground`). 820 × 650, centrada arriba en el monitor donde
  está el cursor.
- Icono en la bandeja con su menú: Abrir Lemon · Configuración ·
  Revisar el índice · Salir. La rodaja del icono se dibuja a mano.
- Atajo global sobre una ventana de solo mensajes propia. Si la combinación
  está tomada, Lemon lo dice por la bandeja y sigue abriéndose desde el icono.
- Clic fuera cierra, `Esc` cierra, y al cerrar se descarta la sesión.
- Preferencias en `%ProgramData%\Lemon\config.json` con validación por clave.
- Tipografías Bricolage Grotesque, Inter Tight y JetBrains Mono empaquetadas
  en el `.qrc` (OFL, licencias incluidas), con respaldo del sistema.
- 27 pruebas, todas pasan. Comprobación de aceptación automatizada en
  `tools/verificar-fase1.ps1`: los cinco criterios en verde.

**Decisiones propias**

- *El escenario mide 640, no 650.* La sección 1.3 dice "85 px libres a cada
  lado", lo que daría 650. Pero solo con 640 cuadran las otras dos cifras que
  la misma sección fija y que la maqueta usa: la rodaja en reposo queda
  centrada (264 + 112/2 = 320 = 640/2) y la barra llega justo al borde derecho
  (72 + 568 = 640). Con 650 ninguna encaja. Manda la maqueta, que la
  especificación declara normativa para las medidas; el margen libre resulta
  de 90 px. Queda anotado en el propio `Theme.h`.
- *Configuración mínima en esta fase.* Solo existen `theme` y `hotkey.open`,
  que es lo que la fase necesita. El catálogo completo de la sección 4 llega
  en la fase 8. El mecanismo (clave, valor por defecto, validador) ya está
  hecho para crecer.
- *Compilación de desarrollo sin elevación.* El ejecutable lleva
  `requireAdministrator` en su manifiesto, como manda la especificación. Para
  poder ejecutarlo y probarlo sin que salte la elevación en cada arranque, hay
  una configuración `Dev` (`.\build.ps1 -Config Dev`) que compila con
  `asInvoker`. `Debug` y `Release` piden administrador, y es lo que se
  distribuye.
- *Las fuentes son variables.* Google Fonts ya no publica instancias estáticas
  de las tres familias; se empaquetan las variables y el peso se pide con
  `QFont::setWeight`.
- *El hueco de la rodaja se marca con un círculo punteado.* Es un sitio
  reservado, no un dibujo: la rodaja de verdad es la fase 2.
- *Movimiento reducido.* Se lee de Windows con `SPI_GETCLIENTAREAANIMATION` y
  se puede forzar desde las pruebas.
- *Salida de las pruebas a archivo.* La consola de este entorno se traga la
  salida estándar del ejecutable de pruebas, así que el informe se escribe
  también en `build/<config>/bin/pruebas.txt`. `./run-tests.sh` lo muestra.

**Pendiente**

- Nada de esta fase. La rodaja, su halo y la animación de apertura son la
  fase 2, que es la que ocupa el círculo reservado.

---

## Fase 2 — La rodaja y la animación de apertura

**Hecho**

- La rodaja como recurso vectorial (`app/resources/rodaja.svg`), copiada trazo a
  trazo de la maqueta: corteza en degradado, anillo, albedo, pulpa radial, ocho
  gajos, venas, dos semillas y el brillo diagonal. Se rasteriza con
  `QSvgRenderer` a un pixmap **cacheado por tamaño y densidad de pantalla**.
- Halo aparte, por debajo: degradado cónico desenfocado, girando 15 s en bucle.
  Se genera una sola vez y el giro se aplica al dibujarlo.
- Respiración en reposo: escala 1 → 1,03 → 1 en 5,5 s, que se apaga a medida
  que la rodaja abre y toma su giro de −14°.
- La apertura completa de la sección 1.4, cada pieza con su curva, su duración
  y su retardo: rodaja 500 ms `cubic-bezier(.2,1.05,.3,1)`, barra 450 ms
  `cubic-bezier(.16,1,.3,1)`, panel 420 ms con 60 ms de retardo, contenido
  250 ms con 160 ms de retardo.
- La rodaja conserva su capa propia, por encima de la barra y solapada 24 px
  sobre su borde izquierdo.
- Movimiento reducido: sin transiciones, todo salta a su sitio.
- 41 pruebas, todas pasan en depuración y en distribución.

**Decisiones propias**

- *Las sombras se dibujan en nueve trozos.* La primera versión guardaba en
  caché una sombra por cada tamaño, y como al abrir la barra y el panel cambian
  de medida en cada fotograma, desenfocaba de nuevo sesenta veces por segundo:
  la apertura iba a 5 fotogramas por segundo. Ahora se desenfoca una pieza
  pequeña una sola vez y se estira por bandas. Un fotograma pasó de 45 ms a
  2,1 ms en la compilación que se distribuye.
- *Los recursos hay que arrancarlos a mano.* El `.qrc` vive en una biblioteca
  estática y el enlazador descartaba su inicializador, así que ni la rodaja ni
  las tipografías llegaban al ejecutable — las fuentes venían cayendo al
  respaldo del sistema desde la fase 1 sin que se notara. Lo resuelve
  `lemon::inicializarRecursos()`.
- *Cerrar no se anima.* La maqueta deshace la transición al cerrar; Lemon se
  esconde de golpe. Un buscador que se invoca con un atajo tiene que soltar el
  foco en el acto, y medio segundo de repliegue se nota como pereza. La
  apertura, que es "el momento que define el producto", sí va entera.
- *Los límites de fluidez se miden sobre lo que se distribuye.* El motor de
  dibujo de Qt compilado para depurar va veinte veces más lento; la prueba de
  coste por fotograma exige menos de 12 ms en distribución y solo comprueba que
  nada se atasque en depuración.
- *Hay una configuración `RelDev`*: optimizada y sin elevación. Es la que hay
  que usar para mirar las animaciones en pantalla; `Dev` sirve para depurar
  pero no para juzgar la fluidez.
- *El halo se recorta un par de píxeles por arriba* cuando la rodaja está en su
  sitio abierto, porque la ventana está pegada al borde de la pantalla. Le pasa
  igual a la maqueta y no se ve: a esa altura el desenfoque ya está casi
  apagado.

**Pendiente**

- Nada de esta fase.

---

## Fase 3 — Índice

**Hecho**

- Esquema SQLite en `%ProgramData%\Lemon\index.db`, modo WAL, con las tablas de
  entradas, aplicaciones, exclusiones y notas sueltas. La columna
  `nombre_plegado` guarda el nombre sin mayúsculas ni acentos, que es sobre la
  que buscará `GLOB`.
- Capa de acceso (`Indice`) con escritura en lote dentro de una sola
  transacción, transacciones explícitas, consultas por ruta y por carpeta
  padre, y estado del índice (archivos, carpetas, aplicaciones, lo que ocupa).
- Escaneo inicial leyendo la **tabla maestra** de cada volumen NTFS con
  `FSCTL_ENUM_USN_DATA`, armando las rutas al vuelo y memorizando cada carpeta
  una sola vez. Con progreso por fases y cancelable en cualquier momento.
- Se indexa todo tipo de archivo, incluidos los del sistema de Windows.
- Segundo pase en segundo plano: peso y fechas por enumeración de carpeta —una
  llamada por carpeta, no una por archivo— y suma del tamaño de cada carpeta
  hacia arriba, con el recuento de lo que contiene.
- Aplicaciones detectadas aparte, desde la carpeta de aplicaciones del shell:
  programas de escritorio, accesos directos del menú Inicio y paquetes
  instalados, con nombre visible, icono, ejecutable y versión.
- Exclusiones por ruta y por patrón, guardadas en el índice. Un patrón que casa
  con una carpeta se lleva también lo que hay dentro.
- Volúmenes detrás de una interfaz, con una implementación de mentira que monta
  un árbol a mano: toda la lógica de indexado se prueba sin tocar el disco real
  ni necesitar permisos.
- 77 pruebas, todas pasan.

**Medido**

- Densidad del índice: **272 MB por millón** de elementos con rutas realistas
  (el criterio pedía menos de 350). 100 000 filas se escriben en 0,62 s, o sea
  unos 7 s por millón.
- Detección de aplicaciones en el equipo de desarrollo: 121 aplicaciones, 84
  con ejecutable resuelto y 28 paquetes.

**Decisiones propias**

- *La tabla maestra da el árbol; el peso llega después.* Los registros de la
  tabla traen nombre, referencia y padre, pero no el tamaño ni las fechas. En
  vez de preguntar archivo por archivo —un millón de llamadas al sistema— se
  hace un segundo pase que enumera **cada carpeta una vez**, lo que devuelve el
  peso y las fechas de todo su contenido de golpe. Así se puede buscar en
  cuanto termina el primer pase, y el peso aparece poco después.
- *La referencia de la carpeta raíz se pregunta, no se supone.* En NTFS una
  referencia no es el número de registro pelado: lleva un número de secuencia
  en los 16 bits altos. Suponer que la raíz vale 5 dejaba huérfano todo el
  disco. Se obtiene con `GetFileInformationByHandle` sobre `C:\`.
- *Sin volumen abierto, el segundo pase sigue funcionando.* Leer la tabla
  maestra exige administrador; enumerar carpetas no. Cuando no se puede abrir
  el volumen, el lector se devuelve igualmente: la tabla dirá que no, pero los
  pesos y las fechas se pueden seguir poniendo. Además así esa mitad es
  comprobable sin elevar.
- *El ejecutable de una aplicación se pide como propiedad.* El nombre de
  análisis de la carpeta de aplicaciones casi nunca es una ruta —Windows
  fabrica identificadores propios—, así que se consulta
  `System.Link.TargetParsingPath`. Con eso se pasó de 3 a 84 ejecutables
  resueltos de 121 aplicaciones.
- *Si el esquema cambia de versión, el índice se tira y se rehace.*
  Reconstruirlo cuesta segundos; migrarlo cuesta errores.
- *Plegar quita también la tilde de la ñ.* Es un diacrítico para Unicode, y
  significa que escribir "manana" encuentra "mañana", que es lo que se espera
  de un buscador. Queda anotado en el código.
- *La tabla de contenido para buscar dentro de los archivos no se crea todavía.*
  Es de la fase 4, que es la que la usa.

**Pendiente de comprobar con permisos de administrador**

- Escanear `C:` entero en menos de 60 s y contrastar el número de elementos con
  el Explorador. La prueba ya está escrita
  (`PruebaIndiceGrande::escanearElDiscoDeVerdad`): sin elevar se salta y lo
  dice; elevada se ejecuta. Los pasos exactos están en `VERIFY-WINDOWS.md`.

---

## Fase 4 — Motor de búsqueda

**Hecho**

- `Buscador`: consulta por nombre y por ruta, sin distinguir mayúsculas ni
  acentos, con el ranking de la sección 4 —coincidencia exacta > por el
  principio > por palabra > en cualquier parte— y desempate por uso reciente,
  por frecuencia de apertura y por favorito.
- Comodines `*` y `?` con la misma semántica que `GLOB`, incluida la forma
  `carpeta\patrón`. En modo patrón no se mezclan aplicaciones ni la sugerencia
  web, y la cabecera lleva el total de coincidencias y lo que pesan.
- Separación estricta en grupos: aplicaciones, carpetas y archivos nunca se
  mezclan. "Mostrar primero las aplicaciones" cambia el orden de los grupos,
  no lo que hay dentro.
- Búsqueda dentro del contenido en una tabla FTS aparte, activable, y que
  nunca se usa para el nombre.
- Sin texto: favoritos y recientes. Los favoritos aceptan aplicaciones,
  archivos y carpetas por igual.
- El índice gana las tablas de uso (qué se abre y cuándo), favoritos con su
  orden manual y contenido.
- 129 pruebas: 30 casos de comodines más la comprobación de que el buscador y
  el `GLOB` de SQLite dan exactamente lo mismo en 20 patrones.

**Medido, con los dos discos de verdad del equipo**

| | C: | D: |
|---|---|---|
| elementos | 415 480 | 375 987 |
| escaneo | 5,8 s | 4,8 s |

- **791 467 elementos** en total (656 292 archivos y 135 175 carpetas) en
  **10,6 s**. El índice ocupa 234 MB, o sea 296 MB por millón.
- Contraste con el sistema: la tabla maestra de C: declara 426 752 registros y
  Lemon indexó 415 480 (97,3 %); la de D:, 376 320 frente a 375 987 (99,9 %).
  La diferencia son registros libres y los archivos internos de NTFS.
- Volcar esas 791 467 entradas a memoria cuesta 2,9 s, una sola vez al
  arrancar y mientras Lemon sigue escondido en la bandeja.
- Latencia sobre esos datos reales: entre **6,4 y 19,8 ms**. Con el millón
  sintético, entre **1,6 y 12,8 ms**. El criterio era 30 ms.

**Decisiones propias**

- *Buscar no le pregunta a la base.* Con un millón de entradas, `GLOB` sobre
  SQLite no baja de 30 ms porque un comodín por delante no puede usar el
  índice. El buscador vuelca una vez las rutas plegadas a memoria y busca ahí;
  la base sigue siendo la fuente de verdad y de ella salen los datos completos
  de los veinte resultados que se enseñan. `Indice::porPatronDeNombre` hace la
  misma consulta con `GLOB` de verdad, y una prueba comprueba que las dos
  respuestas coinciden en veinte patrones distintos.
- *En memoria no se guardan rutas enteras.* El nombre va en un bloque y la
  carpeta en un diccionario compartido: los ochocientos mil archivos de este
  equipo caben en 28 MB en vez de 72, y buscar lee la tercera parte.
- *Tres cosas que costaron caro y ya no.* La primera versión tardaba entre 24 y
  71 ms. `QByteArray::indexOf` reconstruye su tabla de saltos en cada llamada, y
  se la llama una vez por coincidencia; buscar `*.jpg` recorría el patrón con
  retroceso un millón de veces; y guardar los cientos de miles de candidatos
  para luego tirar todos menos veinte costaba más que encontrarlos. Ahora el
  recorrido es propio sobre `memchr`, los patrones `*algo` y `algo*` se
  resuelven con una comparación, y los candidatos entran en un montículo del
  tamaño justo.
- *Se empieza a buscar por la letra menos corriente.* Buscar "sys" arrancando
  por la "s" para el recorrido a cada paso. Se cuenta cuántas veces sale cada
  byte al cargar y se ancla la búsqueda en el más raro de la consulta: "sys"
  pasó de 30,4 a 13,6 ms.
- *Entre dos archivos con el mismo nombre gana el menos enterrado.* Cualquier
  Windows tiene ocho copias de `kernel32.dll`, una útil y siete en carpetas de
  respaldo con nombres larguísimos. La ruta corta suma poco a propósito:
  desempata, no manda.
- *Los contadores de las pestañas cuentan todo.* Aunque solo se afinen
  doscientos candidatos, el recuento por tipo se lleva aparte, para que la
  pestaña diga "387 459" y no "200".
- *Las unidades extraíbles se quedan fuera del índice.* Van y vienen, y un
  pendrive desconectado dejaría el índice lleno de rutas que ya no existen.
  Solo se indexan los discos internos.

**Limitación conocida: los enlaces duros**

En Windows, casi todo lo que hay en `System32` es un enlace duro a una copia
del almacén de componentes. La tabla maestra guarda **un registro por archivo**
con **un solo nombre**, así que de los dos nombres solo se indexa uno, y suele
ser el del almacén: buscar `kernel32.dll` encuentra el archivo, pero enseña la
ruta larga de `WinSxS` en lugar de la de `System32`.

El archivo está indexado y la ruta que se da es válida —abre exactamente el
mismo contenido—, pero no es la que el usuario reconoce. Arreglarlo bien exige
leer los nombres adicionales de cada registro, y eso choca con que ahora mismo
el índice supone un único `(volumen, referencia)` por entrada, que es
justamente de lo que se agarra el diario de cambios. Queda anotado para
decidirlo en la fase 7, que es la que toca ese mismo terreno.

---

## Cambio pedido: la carpeta de Windows queda fuera

Por indicación expresa del usuario, y **en contra de lo que decía la
especificación** (§5: "Se indexa todo tipo de archivo, incluidos los del
sistema de Windows. Las exclusiones son elección del usuario, no del
programa"), Lemon trae de fábrica una única exclusión: la carpeta donde está
instalado Windows.

- Se le pregunta al sistema dónde está (`%SystemRoot%`), no se supone `C:\Windows`.
- Es una regla como cualquier otra: se puede quitar.
- Todo lo demás se indexa igual. Los archivos del usuario, enteros.

Además, **Lemon ya no toca nada del sistema**: el escaneo abría el volumen en
solo lectura pero *creaba* el diario de cambios del disco cuando no existía, y
eso es modificar la configuración del equipo. Se quitó; la tabla maestra se
recorre igual sin él, y quien necesite el diario tendrá que pedirlo antes.

**Medido en los dos discos, con la exclusión puesta**

| | sin excluir | con Windows fuera |
|---|---|---|
| C: | 414 957 | **284 956** |
| D: | 340 820 | 340 820 |
| índice | 224 MB | **171 MB** |

Se quedan fuera 130 001 entradas, todas de `C:\WINDOWS`. Una prueba lo
comprueba sobre el disco de verdad: recorre el índice entero y verifica que no
se coló ni una. Las búsquedas siguen entre 11,6 y 26,2 ms.

---

## Fase 5 — Lista de resultados e interacción por teclado

**Hecho**

- Filas con el icono real de Windows, el nombre con la coincidencia resaltada
  en pulpa y subrayada, la ruta debajo, la aplicación que abre el archivo, el
  tamaño con su fecha, y la estrella de favorito.
- `ProveedorIconos`: iconos de verdad del sistema, con caché en memoria y en
  disco. Los archivos corrientes comparten el icono de su tipo —una carpeta con
  mil fotos usa uno solo— y solo los ejecutables y los accesos directos, que
  llevan icono propio, se piden uno a uno.
- Cabeceras de grupo con su contador, y en modo patrón con el total de
  coincidencias y lo que pesan sumado.
- Pestañas Todo · Apps · Archivos · Favoritos con contadores en vivo, y a la
  derecha el estado del índice sin jerga: "al día · 625 869 elementos".
- Al abrir no hay nada elegido. `↑` y `↓` recorren **saltando las cabeceras**, y
  al pasarse del final se vuelve a "nada elegido" en vez de quedarse en el
  borde.
- `Enter` sin selección busca en la web; con selección abre. Un clic elige,
  doble clic abre, y la estrella tiene su propia zona de clic.
- El pie dice en todo momento qué hará `Enter`: "busca en la web", "abre la
  carpeta", "abre notas.txt".
- La ventana pasa de pintarlo todo a alojar widgets de verdad dentro de dos
  cajas que se recortan al crecer, así que durante la apertura el contenido
  asoma igual que en la maqueta.
- El escaneo corre en su propio hilo: leer los dos discos no congela nada.
- 150 pruebas, todas pasan.

**Probado en vivo**

Con el ejecutable de distribución sobre los discos de verdad: 625 869 elementos
indexados; escribir "lemon" da 1503 resultados y "notepad" 281, con Notepad
saliendo como aplicación con su icono real; dos flechas abajo eligen la segunda
fila saltando las cabeceras y el pie cambia a "Enter abre la carpeta".

**Decisiones propias**

- *La lista es un `QListView` de verdad, no pintura a mano.* Desplazamiento,
  selección y comprobación de dónde se hizo clic salen gratis, y las cabeceras
  se modelan como filas que no se pueden elegir.
- *El foco vive siempre en el campo de texto.* La lista no lo coge nunca: las
  flechas llegan al campo, que las reenvía. Así se puede seguir escribiendo sin
  perder la selección, que es lo que se espera de un buscador.
- *El controlador pasó a llamarse `AplicacionLemon`.* Chocaba con la estructura
  `Aplicacion` de la fase 3, que describe una aplicación instalada.
- *El icono se pide por tipo salvo cuando es propio.* Preguntarle al sistema por
  cada archivo cuesta milisegundos, y la lista pinta veinte filas por tecla.

---

## Fase 6 — Detalles y acciones sobre archivos

**Hecho**

- Panel lateral que se despliega de 0 a 214 px en 320 ms al elegir una fila, y
  se recoge al dejar de haber selección.
- Vista previa según el tipo: **miniatura de verdad** —la misma que enseña el
  Explorador, pedida al shell y sacada en otro hilo—, reproductor si es audio,
  e icono grande en el resto.
- Datos: tipo, tamaño (o contenido y número de archivos en las carpetas) y
  fecha de modificación.
- Acciones: Abrir · Ver la carpeta que lo contiene · Copiar la ruta ·
  Favorito · Enviar a la papelera · Eliminar del disco.
- **Abrir con**: la lista de aplicaciones que Windows dice que saben abrir ese
  archivo, con la opción de fijar la asociación *dentro de Lemon*, guardada en
  su propia tabla, y el interruptor global `windows.respectAssoc` que decide
  quién manda.
- Reproductor de audio que no bloquea nada, con la onda que se mueve mientras
  suena y salto al pinchar en ella.
- Las carpetas se abren en el Explorador y también se pueden marcar como
  favoritas.
- 163 pruebas, todas pasan, incluidas la papelera y el borrado sobre archivos
  de verdad creados para la ocasión.

**Decisiones propias**

- *Las dos formas de borrar están separadas de arriba abajo.* Comparten una
  sola función, y la única diferencia es la bandera `FOF_ALLOWUNDO`: así no se
  pueden confundir. Cada una pide su confirmación por su cuenta, la del
  borrado avisa de que no se puede deshacer, y en las dos el botón que **no**
  borra es el que está elegido de entrada.
- *Una aplicación instalada no se borra desde Lemon.* Desinstalar es cosa de
  Windows; en las aplicaciones no salen ni la papelera ni el borrado.
- *La miniatura se le pide al sistema, no se calcula.* Windows ya las tiene
  hechas y guardadas; abrir un RAW de cuarenta megas para encogerlo sería más
  lento y saldría peor. Y se pide en otro hilo, porque aun así puede tardar.
- *El panel se desplaza.* Con la vista previa, los datos, "abrir con" y las
  seis acciones, el contenido no cabe en los 287 px de alto disponibles: sin
  desplazamiento los botones salían aplastados.
- *La onda del reproductor es decorativa, como en la maqueta.* Dibujar la onda
  real exige descodificar el audio entero; la maqueta anima barras con un
  perfil fijo, y eso es lo que se hace.

**Arreglado por el camino**

- *La lupa estaba detrás de la rodaja.* Iba a 22 px del borde de la barra, y
  los primeros 24 los tapa la rodaja. Ahora va después del relleno izquierdo,
  como en la maqueta, y el texto empieza detrás de ella.
- *"Pick an app" no es el nombre de una aplicación.* Es lo que contesta Windows
  cuando no hay ninguna asociada, y se estaba enseñando como si lo fuera.

---

## Fase 7 — Cambios en vivo

**Hecho**

- `Vigilante`: lee el diario de cambios de cada volumen NTFS **en su propio
  hilo**, cada 250 ms, y aplica solo la diferencia.
- Altas, bajas, renombrados y movimientos, de forma incremental. Renombrar o
  mover una carpeta arrastra todo lo que cuelga con **una sola operación**.
- El número de secuencia se guarda, así que al arrancar se procesa lo que pasó
  mientras Lemon estaba cerrado.
- Si el diario se desbordó —o Windows lo rehízo— no hay forma de saber qué
  cambió: ese volumen se vuelve a mirar entero, y se avisa.
- La interfaz enseña **"detectando cambios…"** y vuelve a "al día · N elementos".
- 179 pruebas, todas pasan.

**Medido**

- Renombrar una carpeta con **10 000 archivos**: **5 ms**, 10 001 rutas
  cambiadas, sin volver a mirar el disco.
- Sobre el disco de verdad: un archivo nuevo aparece en el índice en **99 ms**
  y desaparece al borrarlo en **103 ms**. El criterio era menos de un segundo.
- Probado en vivo con la ventana abierta: se crea un archivo y al escribir su
  nombre ya sale, con su tamaño, su fecha y la aplicación que lo abre.

**Decisiones propias**

- *Lemon no crea el diario cuando falta.* Crearlo cambia la configuración del
  disco del usuario. Los volúmenes sin diario se quedan sin avisos, y Lemon lo
  dice una vez, sin jerga, invitando a usar "Revisar el índice". Los dos discos
  de este equipo ya lo traían.
- *La copia en memoria se pone al día, no se rehace.* Rehacerla cuesta dos
  segundos con setecientas mil entradas, y eso no se puede hacer cada vez que
  alguien guarda un archivo. Las altas y las bajas se aplican de una en una —lo
  borrado deja su hueco, que es más barato que mover setecientos mil
  elementos—; los renombrados de carpeta y los cambios masivos marcan la copia
  y se rehace cuando la ventana está cerrada.
- *Cuando la carpeta no está en el índice, se le pregunta al volumen.* Un
  archivo creado dentro de una carpeta que Lemon no conocía se quedaba fuera.
  Ahora se resuelve su ruta a partir del número de referencia, con
  `OpenFileById`, y entra igual.
- *`renombrarRama` aprovecha la transacción de quien llama.* Abría la suya
  dentro de la del vigilante, y al no poder anidarse fallaba en silencio: los
  renombrados no se aplicaban.
- *El recálculo del tamaño de las carpetas no se hace en cada cambio.* Sumar
  hacia arriba en cada archivo guardado sería repetir trabajo constantemente;
  se deja para el segundo pase, que ya lo hace, y se rehace al revisar el
  índice.

**Arreglado por el camino**

- Las rutas resueltas por referencia venían con el prefijo de rutas largas de
  Windows (`\?\`), que además rompía las comparaciones con el resto del índice.

---

## Fase 8 — Configuración, favoritos e integración con Windows

**Hecho**

- Las **veintidós opciones** de la sección 4, cada una con su valor de fábrica
  y su validador. Un `config.json` editado a mano o estropeado nunca deja a
  Lemon sin arrancar: la clave que no vale vuelve a su valor de fábrica y las
  que sí valen se respetan.
- La **pantalla de configuración**: los siete grupos con los textos exactos de
  la maqueta, entrando desde la derecha en 380 ms sobre el panel entero. Todo
  se aplica al instante, sin botón de guardar, como dice su propio subtítulo.
- Los controles, pintados a mano para que sigan al tema: el interruptor de
  36 × 20 con la bola deslizándose en 200 ms, el grupo de botones pegados, la
  pastilla, y la fila que junta título, explicación y control. Los trozos entre
  acentos de las explicaciones salen en el amarillo de la pulpa.
- **Favoritos**: se reordenan arrastrando, con los tres criterios —manual, más
  usados y alfabético—. El asa solo aparece con el orden manual, porque con los
  otros dos manda el criterio y arrastrar sería mentir.
- **Integración con Windows**: arrancar con el sistema, la entrada "Nueva
  carpeta con Lemon" del menú del clic derecho, la lista de navegadores
  instalados y el monitor donde aparece Lemon. Todo en el registro **del
  usuario**; nunca se escribe en la parte del equipo ni se tocan asociaciones.
- La entrada del menú funciona de verdad: `lemon.exe --nueva-carpeta "%V"` crea
  la carpeta buscándole un nombre libre y deja al Explorador enseñándola. Se
  pone y se quita en caliente, sin reiniciar nada.
- **Buscar dentro de los archivos** ya significa algo: un lector de contenido
  que va detrás de todo lo demás, en su propio hilo y a baja prioridad, mete en
  el índice el texto de notas, listas, configuraciones, código y subtítulos.
- El engranaje de la barra de búsqueda, y `--bandeja` para arrancar sin abrir
  la ventana, que es lo que escribe la entrada de inicio.
- 34 pruebas nuevas. Las 199 pasan, en Dev y en Release.

**Medido**

- Latencias en Release sobre un millón de entradas: de 2,0 a 19,8 ms, con el
  límite en 30. El índice sigue en 273 MB por millón.
- Pintar un fotograma: 2,97 ms.

**Decisiones propias**

- *Arrancar con Windows y la entrada del menú vienen apagadas*, aunque la
  maqueta las enseña encendidas. Encenderlas de fábrica sería escribir en el
  registro del usuario la primera vez que Lemon arranca, sin que nadie lo haya
  pedido. Las deja puestas el instalador de la fase 10, o quien quiera desde
  esta pantalla. Las demás opciones sí vienen como en la maqueta.
- *Del contenido solo entra lo que es texto de verdad.* Un PDF o un documento
  de Word guardan su texto comprimido y haría falta una biblioteca aparte para
  abrirlos, y la especificación no deja añadir ninguna. De esos se sigue
  buscando por el nombre. Se reconocen UTF-8, UTF-16 con marca y la
  codificación del sistema, y de cada archivo se guardan como mucho sus
  primeros 256 KB.
- *Lo que no tiene texto se anota igual, en blanco.* Un `.txt` que en realidad
  son bytes crudos se abría en cada arranque para nada; ahora se apunta que ya
  se miró y no se vuelve.
- *El ancho de la columna se calcula, no se pregunta.* Cuando la pantalla
  recibe su tamaño, el área de desplazamiento todavía no ha colocado su
  interior y contestaría con un ancho de nada: las filas salían apelotonadas
  unas encima de otras. Se resta el ancho de la barra, que es un token fijo.
- *La ventana no se cierra si nunca llegó a tener el foco.* Al arrancar,
  Windows puede negarle el primer plano a un programa que acaba de empezar, y
  la ventana se esfumaba sin que nadie la hubiera visto.
- *Apagar "incluir los archivos del sistema" no toca las carpetas*, solo los
  archivos: quitar una carpeta dejaría huérfano todo lo que cuelga de ella.

**Ojo**

- El teclado todavía no llega al engranaje: se abre con el ratón o desde el
  menú de la bandeja. Queda para el repaso final.

---

## Fase 9 — La sesión de comandos, con salida en vivo y barras de progreso

**Hecho**

- **`lemon-psbridge`**: un programa aparte, en .NET 8 y autocontenido, con su
  propio anfitrión de PowerShell. Se habla con él por la entrada y la salida
  estándar, una línea de JSON por mensaje. Vive aparte a propósito: si se
  atasca o se cae, Lemon sigue buscando como si nada.
- **Una sola sesión, viva de principio a fin.** Es la razón de que el puente
  exista: `$x = 5` y luego `$x + 37` da 42, y las funciones, los módulos y la
  carpeta actual siguen ahí en el comando siguiente.
- **Salida en vivo, por flujos.** Lo normal, los errores, los avisos, los
  detalles y las depuraciones llegan según se producen, cada uno con su color.
  Los objetos se enseñan formateados como en una consola, con sus tablas
  alineadas.
- **Barras de progreso** a partir de lo que cuenta PowerShell: actividad,
  estado, porcentaje, tiempo restante y barras que cuelgan de otras.
- **El progreso que las herramientas de fuera dibujan con texto** —`curl`,
  `winget`, `git`, `pip`, `npm`, `robocopy`— se reconoce y se convierte en la
  misma barra. Lo que no encaja con ningún patrón se enseña tal cual.
- **Historial de los últimos 50**, recuperable con ↑ y ↓, sin copias repetidas,
  y que sobrevive al cierre.
- **Cancelar** corta el comando en curso y deja la sesión viva.
- Confirmación previa opcional, y `clear` para vaciar la sesión.
- La interfaz: la barra y el halo se vuelven azules, la lupa deja sitio al `❯`,
  el campo acepta varias líneas con Shift+Enter y la barra crece con el texto.
  Mientras se escribe se ve lo que se va a ejecutar, numerado y coloreado, con
  su botón de ejecutar.
- 30 pruebas nuevas. Las 209 pasan, en Dev y en Release.

**Medido**

- `Invoke-WebRequest` de un archivo de 60 MB servido desde el propio equipo, en
  11,7 s: **12 barras**, con "Downloaded: 5.5 MB of 60.0 MB" y su porcentaje,
  y ni una línea de texto de consola. El mismo archivo sin frenar tarda 813 ms
  y no da ninguna barra, que es lo correcto: no hay nada que enseñar.
- Cortar un `Start-Sleep -Seconds 60` y volver a tener sesión: menos de 20 s,
  contando el arranque.

**Decisiones propias**

- *El reconocimiento del progreso en texto vive en Lemon, no en el puente.* El
  puente se ocupa de PowerShell y ya tiene bastante; reconocer cómo dibuja
  `curl` su barra es presentación, y aquí se puede probar de verdad. Las
  pruebas cubren los seis programas que pide la especificación y, sobre todo,
  que una línea normal **nunca** se confunda con una barra: esconder salida que
  el usuario necesita leer es peor que no dibujar ninguna barra.
- *Un retorno de carro suelto no es un salto de línea.* Es un programa
  reescribiendo encima de lo que acaba de poner. El puente lo manda como un
  flujo aparte, y Lemon sustituye la línea en vez de acumularla: si no, una
  descarga dejaría miles de líneas casi iguales.
- *Del flujo de información no se escucha nada.* Lo que `Write-Host` enseñaría
  en una consola ya pasa por el anfitrión, y escuchar además su flujo pintaba
  cada línea dos veces. Lo mismo con los avisos y los errores, que llegan por
  sus flujos con más detalle —de qué línea salió el error— que por el
  anfitrión.
- *El código de salida no se pregunta con `HadErrors`.* Los errores se van
  sacando de su flujo según llegan, y al vaciarlo esa cuenta se queda a cero:
  un comando que fallaba decía que había ido bien.
- *Las preguntas interactivas se rechazan en vez de esperar.* Aquí no hay nadie
  a quien preguntar, y esperar una respuesta que no va a llegar dejaría la
  sesión colgada para siempre.
- *La sesión arranca sin el perfil del usuario.* Que un perfil cambiara el
  comportamiento de Lemon sería una sorpresa desagradable.
- *Escape hace tres cosas distintas, según dónde se esté*: con algo corriendo
  lo corta; con la sesión abierta y quieta, la cierra y deja el buscador; y
  buscando, cierra Lemon. Es lo que pide la especificación, más la cancelación.
- *El campo de búsqueda pasó a aceptar varias líneas.* Un comando puede
  tenerlas, y la maqueta usa un área de texto que crece. Buscando se comporta
  igual que antes: las flechas navegan por la lista mientras haya una sola
  línea.

**Lo que no hace**

- El puente **no** ejecuta programas externos con su salida sin bufear. Windows
  entrega la salida de un programa de consola por líneas completas, así que una
  herramienta que dibuje su progreso **solo** con retornos de carro y sin
  ningún salto de línea no se ve avanzar hasta que suelta una línea entera.
  `curl`, `git` y `winget` sí sueltan líneas, y por eso se reconocen.

---

## Fase 10 — Línea de órdenes, instalador y empaquetado

**Hecho**

- **`lemon` en la consola**: las 22 órdenes de la especificación, cliente del
  conducto con nombre. `--json` en todas, códigos de salida coherentes
  (`0` bien, `1` fallo, `2` mal escrito, `3` no está, `4` sin Lemon) y `--help`
  por orden. Levanta el proceso residente si no está corriendo.
- **`lemon doctor`**: permisos, índice, sitio que ocupa, atajo, comandos, PATH y
  detección de cambios. Ocho comprobaciones, cada una con lo que hay que hacer
  si falla.
- **Instalador MSI** hecho con WiX 5. Programas en `%ProgramFiles%\Lemon`, datos
  en `%ProgramData%\Lemon`, `lemon` en el PATH del equipo, arranque automático,
  acceso en el menú de inicio y desinstalación limpia.
- **El icono**, sacado de `rodaja.svg` —el mismo archivo que dibuja el
  buscador— por `lemon-iconos`, que también rehace el arte del instalador.
  Siete tamaños; los de hasta 128 en el formato clásico y solo el de 256 en
  PNG, porque hay programas que no saben leer PNG dentro de un icono.

  Antes lo redibujaba a mano un script aparte, y el dibujo bueno cambió
  mientras la copia se quedaba donde estaba: la ventana enseñaba una marca y
  la barra de tareas, el instalador, la bandeja y el menú del clic derecho
  otra. Se rehace con `.uild.ps1 -Iconos` y lo vigila `tst_logo.cpp`, que
  compara lo guardado con lo que sale del SVG hoy.
- **Manifiesto** con permisos de administrador, compatibilidad con Windows 10 y
  11, y consciencia de la densidad por monitor.
- **La bienvenida de la primera vez**: seis pasos sobre la ventana de verdad,
  velo oscuro con un hueco encima de la pieza de la que habla. Empieza por
  `Alt + Espacio`, se avanza con cualquier tecla y se sale con Escape. Que ya se
  vio se apunta en el índice, no en la configuración.

**Medido**

- Instalación: 544 archivos, 193 MB puestos, 66,9 MB el paquete.
- Desde una consola nueva, con `lemon` recién puesto en el PATH:
  `lemon search "*.pdf" --json` contesta en **5,5 s la primera vez** —levanta
  Lemon— y en **37 ms** las siguientes.
- Actualizar sobre una instalación anterior: índice y configuración idénticos,
  y una sola entrada en el PATH.

**Decisiones propias**

- *La línea de órdenes vive en `cli\`, una carpeta más adentro, y es esa la
  que entra en el PATH.* La ventana y la consola son dos programas distintos
  que se llaman igual, y en Windows no pueden estar juntos. Lo que se escribe
  es `lemon`, que es lo que importa.
- *Sin pantalla de licencia.* Lemon no trae ninguna, y enseñar un texto
  inventado bajo el rótulo de «contrato» sería decir algo que nadie ha
  decidido. De la bienvenida se pasa directo a elegir la carpeta.
- *La imagen de los diálogos va clara donde el instalador escribe.* El texto lo
  pinta Windows en negro encima, así que la franja oscura de Lemon se queda a
  la izquierda, donde no escribe nada.
- *El arranque automático va en la parte del equipo* y, al instalar, se quita el
  que el usuario tuviera puesto por su cuenta: dejar los dos arrancaría dos
  Lemon apuntando a sitios distintos.

**Fallos conocidos**

- **La casilla «Abrir Lemon ahora» del final del instalador no hace nada.** Se
  marca, se pulsa Terminar y Lemon no se abre; hay que abrirlo a mano la
  primera vez. No rompe la instalación ni deja nada a medias. La acción es un
  `WixShellExec` sobre `[INSTALLFOLDER]lemon.exe`, y lo más probable es que la
  propiedad con la ruta no esté puesta todavía en la secuencia de la interfaz,
  o que el lanzamiento suplantando al usuario no pueda con un programa que pide
  administrador. Se arregla con una acción de tipo `ExeCommand`, que no depende
  de esa propiedad.

**Lo que no hace**

- Desinstalar se lleva `%ProgramData%\Lemon` **entero**, y ahí dentro están
  también los favoritos y los alias. Es lo que pide la especificación —«que no
  quede nada»— y funciona, pero borra cosas que el usuario hizo a mano y que no
  se derivan de nada. Hay que separar lo que se crea de lo que se deriva antes
  de la fase de macros, que guarda archivos ahí.
- El paquete no va firmado. Windows avisará de que el editor es desconocido.

---

## Deuda 1 — Lo tuyo, separado de lo que Lemon deriva

**Hecho**

- Los favoritos, los alias, con qué abres cada cosa, las carpetas que dejas
  fuera, cuánto usas cada archivo y lo que fijas en el portapapeles viven ahora
  en **`tuyo.db`**, al lado del índice y no dentro.
- Va **adjuntado a la misma conexión** (`ATTACH ... AS tuyo`), no en otra aparte.
  Así una operación que toca las dos cosas sigue siendo una sola transacción y
  no hay dos verdades que puedan desfasarse.
- **Quien venga de una versión anterior no pierde nada**: si las tablas están
  todavía dentro del índice, se traen a su sitio la primera vez y se tiran de
  donde estaban.

**Medido**

Separar los archivos metió una regresión de latencia, porque el orden de los
resultados preguntaba dos veces por candidato y esas preguntas pasaron a cruzar
a otro archivo:

| buscar "e" con 660 766 elementos | |
|---|---|
| antes de separar | 28 ms |
| recién separado | **34 ms** — por encima del límite de 30 |
| arreglado | **20 ms** |

**Decisiones propias**

- *El arreglo no fue deshacer la separación, sino quitar las consultas.* El
  buscador ya tiene el índice entero en memoria; los contadores de uso son unos
  miles de filas y cambian cuando abres algo. Ahora se traen de una vez al
  recargar y el orden se calcula sin tocar la base. Eran **dos consultas por
  candidato en cada tecla**; ahora son cero.
- *Un índice en memoria lleva lo suyo también en memoria.* Sin esto, cada índice
  de mentira escribía un `tuyo.db` de verdad en el directorio de trabajo y todas
  las pruebas compartían el mismo: lo que una dejara puesto se lo encontraba la
  siguiente. Se notó en cinco pruebas a la vez.
- *La actividad reciente se queda en el índice.* Lo que hiciste ayer es historia
  desechable, no algo que hicieras a mano.

**El instalador**

Ya no borra la carpeta de datos entera: se lleva `index.db*`, `comandos.txt` y
la caché de iconos **por su nombre**, y deja el resto. Comprobado de punta a
punta en la máquina de verdad: instalar, marcar un favorito y un alias,
desinstalar, y ver que `tuyo.db` sigue ahí con los dos dentro mientras los
615 MB del índice y su diario se han ido.


## Deuda 2 — Releer por dentro los archivos que cambian

**El problema**

Un archivo cuyo texto ya estaba guardado y que después se edita **se quedaba
con lo que decía antes, para siempre**. Se encontraba por una frase que ya
habías borrado y no se encontraba por la que acababas de escribir. El vigilante
veía el cambio —actualizaba el tamaño y las fechas— pero nadie volvía a abrir
el archivo. El comentario del propio código decía *«si algún día cambia, el
vigilante lo hará releer»*; el vigilante no lo hacía.

**Hecho**

- El vigilante **apunta la ruta** en una cola dentro del índice y sigue. No abre
  el archivo: la vuelta del diario puede traer veinte mil apuntes y tiene que
  acabar rápido.
- El **lector de contenido**, que vive en otro proceso, se lleva lo apuntado
  **antes que nada** al empezar su vuelta.
- Lemon lo llama **medio minuto después** de ver el cambio, no en el momento:
  guardar un archivo deja varios apuntes y compilar un proyecto deja cientos.
- **Borrar** ahora se lleva el texto de dentro, también el de toda una carpeta.
  Antes seguía encontrándose una frase de un archivo que ya no existía.
- **Renombrar y mover no obligan a releer**: el texto no cambia, solo cambia
  dónde vive. Se muda con una consulta.

**Medido**

| | |
|---|---|
| apuntar 10 000 archivos cambiados por dentro | **243 ms** (0,024 ms cada uno) |
| releer el apuntado, con 100 000 archivos en el índice | **0 ms** |
| enterarse repasando el índice entero, con los mismos 100 000 | **126 ms** |
| renombrar una carpeta con 10 000 archivos | **16 ms**, sin releer ninguno |
| que un archivo editado se encuentre por su texto nuevo | **antes: nunca.** Ahora, medio minuto |

El repaso general cuesta en proporción al **tamaño del índice**, no a cuántos
archivos cambiaron: con los 660 766 elementos de esta máquina son unos 800 ms
cada vez, y creciendo. Por eso hay cola y no un repaso.

**Decisiones propias**

- *La cola vive en el índice, no en memoria.* Esperar medio minuto no pierde
  nada: si Lemon se cierra en ese rato, lo apuntado sigue ahí para el siguiente
  arranque. Y es dato derivado, así que se va con el índice al desinstalar.
- *El apunte se cobra pase lo que pase.* Si el archivo se borró, o creció hasta
  pasarse de tamaño, o resultó no tener texto, dejarlo en la cola lo haría
  reintentar en cada vuelta para siempre.
- *Solo se apunta lo que ya se había leído.* Lo que aún no se leyó lo coge el
  repaso normal; apuntarlo sería hacer dos veces el mismo trabajo.
- *Vaciar un archivo también es un cambio.* `leerUno` quitaba lo viejo solo si
  había algo nuevo que poner. Un archivo que se queda en blanco —o que crece
  hasta pasarse del límite— se seguía encontrando por lo que decía.

**Un fallo encontrado de camino**

`unComandoDeAntesSeReconoceComoTal` pasaba un temporal a una función que
devuelve un puntero a lo que hay dentro de él: el puntero apuntaba a memoria ya
liberada en cuanto acababa la línea. Funcionaba de casualidad y dejó de
funcionar. Arreglado.

**343 pruebas, todas verdes.** Nueve nuevas.


## Fase 0 — Bilingüe

Va antes que todo lo demás porque con 22 800 líneas esto es una tarde y con
60 000 es un rediseño.

### La consola es contrato

Un archivo de tareas o un `pipeline` de integración continua no puede dejar de
funcionar porque la máquina donde corre tenga otro idioma. Así que:

- Los nombres de las **órdenes** ya estaban en inglés. Lo que faltaba eran los
  **alias en español** —`buscar`, `abrir`, `instalar`, `favoritos`…—, que valen
  y van a seguir valiendo. En cuanto se entiende lo que se escribió, todo pasa a
  ser el nombre canónico: nadie más tiene que saber que existían.
- Las **banderas**, igual: `--limit` es la canónica, `--limite` sigue valiendo.
- Las **claves de `--json`** pasan a inglés. Ahí había un fallo de verdad: la
  revisión usaba el mismo texto como etiqueta y como clave, así que un script
  que mirase `datos["Permisos"]` dejaba de funcionar en cuanto alguien se ponía
  Lemon en inglés.
- Los **huecos** de las líneas de sintaxis también: `<path>`, `<extension>`,
  `<position>`. Es lo que hay que teclear, y lo teclea gente de cualquier
  idioma.
- Falta que no existía: `lemon install`. No instala nada por su cuenta —deja la
  lista puesta en la ventana para que se elija y se confirme ahí—, y la palabra
  que abre ese modo en la barra ahora es `install` **o** `instalar`, las dos a
  la vez.

Y en el repositorio: `instalador\` → `installer\`, la carpeta que el instalador
crea para la línea de órdenes de `linea\` a `cli\` —esa sale en el PATH del
equipo, así que es contrato también—, y `installer\construir.ps1` se mete en
`build.ps1 -Msi`.

### Los textos

**401 claves**, en inglés y en español, con la clave estable. Ningún texto que
vea una persona se escribe ya dentro del código.

La clave es un `enum` generado, no una cadena: escribirla mal es un error de
compilación y no una frase que sale en blanco. **Si a un idioma le falta una
clave, no compila**, y dice cuál falta; caer al otro en silencio dejaría media
ventana en cada uno y eso no lo ve nadie hasta que lo ve un usuario.

El generador va con `cmake -P` y no con un programa aparte: CMake ya hace falta
para compilar, y añadir una dependencia nueva para leer un archivo de texto no
sale a cuenta.

Y **una prueba que recorre el código y falla si aparece una frase suelta**. Mira
dos cosas: las llamadas por las que un texto llega a los ojos de alguien, y por
separado cada archivo cuyo oficio es hablar. Sin eso, la regresión vuelve sola
en tres semanas.

### Formato, que no es traducción

El idioma y el país son dos cosas distintas y se eligen aparte: se puede tener
Lemon en inglés viviendo en España, y entonces las fechas se siguen leyendo como
aquí se escriben.

Estaba todo escrito a mano —separador de millares fino siempre, decimales con
coma siempre, `dd/MM/yyyy` siempre—. Leído desde Alemania, Francia o Estados
Unidos, todo eso está mal.

| con 1 284 617 elementos | |
|---|---|
| es-ES | 1.284.617 |
| en-US | 1,284,617 |
| de-DE | 1.284.617 |

Los plurales salían de pegar una `s`: «1 resultado» / «%1 resultados»,
«coincidencia» / «coincidencias». Ahora salen de una regla, que es lo único que
funciona en una lengua con tres formas o con seis. Y las frases con datos dentro
se arman con **marcadores con nombre**, nunca pegando trozos: el orden de las
palabras cambia de una lengua a otra.

### Búsqueda — esto sí es técnico

**Turco.** Bajar a minúsculas con la regla del país convierte «I» en «ı», no en
«i»: la misma búsqueda daría un resultado en Estambul y otro en Madrid. Se
pliega con la regla de Unicode, que es la misma en todas partes. Y la «ı» se
pliega a «i», por lo mismo que la «ñ» se pliega a «n»: un buscador que obliga a
acertar con el teclado no sirve de nada.

**Alemán.** «Straße» y «Strasse» son la misma calle y las dos se escriben. El
plegado simple de Unicode no las junta, así que la ß se abre a mano —y de paso
las ligaduras ﬀ ﬁ ﬂ, que algunos programas meten al guardar un nombre y que nadie
teclea—.

**Chino, japonés y coreano.** No hay espacios. El orden de resultados tiene
cuatro niveles —exacta, por el principio, por palabra, en cualquier parte— y el
tercero se apoya en que las palabras vengan separadas por algo.

> **La decisión es no segmentar.** Hacerlo de verdad significa traerse una
> biblioteca entera y varios megas de datos para mejorar **un** nivel de
> desempate de cuatro. En esas escrituras ese nivel no aplica, los otros tres
> funcionan igual, y está escrito como prueba para que no parezca un descuido.

Lo que sí se hace, porque sale gratis: **el cambio de escritura cuenta como
frontera**. En un nombre mezclado, buscar la parte latina empieza palabra aunque
delante no haya separador.

Griego, ruso, japonés, árabe y coreano entran y salen enteros, con y sin
mayúsculas y con y sin diacríticos.

**De derecha a izquierda.** La ventana en espejo no toca todavía, pero: recortar
un texto ya no cuenta posiciones sino letras —`left(31)` parte por dentro un
emoji o una letra con su acento aparte—, y la alineación deja de estar fijada a
la izquierda en treinta sitios. `AlignLeading` vale lo mismo hoy y se da la
vuelta sola el día que haga falta; hay una prueba que vigila que no vuelva.

### Medido

| | |
|---|---|
| buscar «e» con 663 759 elementos, antes | 20 ms |
| … después de meter la frontera de escritura | **20,4 ms** |
| textos en el catálogo | **401**, en 2 idiomas |
| frases sueltas que quedan en el código | **0**, y hay quien lo vigila |

La frontera de escritura está dentro del bucle que recorre el bloque de nombres,
que es el sitio más caliente que hay. No se nota porque solo se pregunta
**cuando ya hubo coincidencia**, no en cada byte mirado: se anda hacia atrás
hasta la cabecera de la letra, que son tres bytes como mucho.

### Decisiones propias

- *El indexador se queda fuera del catálogo.* Lo lanza Lemon con la consola
  escondida y su ayuda solo la lee quien trabaja en el código. Va en inglés
  directamente, y la prueba lo salta con la razón escrita al lado.
- *Los nombres de las herramientas no se traducen.* «Visual Studio Code» se
  llama igual en todas partes; lo que se traduce es la línea que explica qué es.
- *Cambiar el idioma se nota al momento en todo menos en la propia pantalla de
  configuración*, que se rehace al salir de ella: sus textos se piden al montar
  cada fila, y quitársela de debajo a quien la está usando sería peor. Lemon lo
  dice en el pie.
- *Las pruebas fijan idioma y país.* Sin eso, lo que comprueban depende de cómo
  tenga configurado el equipo quien las lanza. Se vio en el acto: este equipo
  tiene Windows en inglés y media docena de pruebas empezaron a fallar según el
  orden en que corrieran.

### Lo que queda pendiente de esta fase

- **El texto del instalador** sigue en un solo idioma. WiX elige la cultura al
  construir el paquete (`build.ps1 -Culture`), así que hoy salen dos MSI o
  ninguno. Un paquete con las dos culturas dentro es otra tarde de trabajo.
- **`ESTADO.md` y el resto de la documentación** siguen en español. El encargo
  llegaba cortado justo ahí —«Documentación: `ESTADO.md` y»— y no se ha
  inventado el resto.

**371 pruebas verdes.** Veinte nuevas.


## Fase A — Dónde se abre lo que encuentras

### El fallo de fondo

Se podía guardar «los `.psd` los abro con esto». Se guardaba de verdad, se
veía guardado en el panel de detalles —con su casilla de «siempre» marcada— y
al pulsar Enter se abría igualmente con el programa que dijera Windows.

La preferencia existía, la pantalla de configuración tenía un interruptor para
ella, y **no la miraba nadie**: `alAbrir` llamaba a `Acciones::abrir`, que es
«que decida Windows», y nunca a otra cosa.

### Qué es un destino

Un sitio donde algo puede abrirse. Casi todos salen del índice de aplicaciones,
que ya existía. Dos vienen de fábrica —el Explorador y el navegador— porque no
son aplicaciones del índice pero se usan igual. Y se puede añadir un programa
que Windows no tenga indexado, eligiéndolo del disco.

> **No hay destinos de carpeta**, y es una decisión, no un olvido. Abrir un
> archivo «en» una carpeta solo podría significar copiarlo o moverlo allí, y eso
> es tocar el disco de alguien por una tecla mal dada. Para llevar algo a una
> carpeta está el Explorador, que es uno de los dos de fábrica.

### El orden no es alfabético

Manda, por este orden:

1. La regla que hayas puesto para ese tipo de archivo.
2. Lo que de verdad usas **para ese tipo**.
3. Lo que usas en general.
4. Los dos de fábrica, los que añadiste tú, y el resto por nombre.

Abrir tres veces los `.psd` con el mismo programa lo deja arriba **sin que nadie
configure nada**. Es lo que hace que esto sirva sin tener que aprendérselo.

### Cómo se usa

- **Ctrl+Enter** sobre lo que esté elegido abre el selector. Es un modo más de
  la ventana, no una pantalla nueva.
- Lo que se escriba ahí dentro **filtra destinos**. Ese es el operador de texto:
  no hay una segunda forma de llegar a lo mismo.
- **Enter** abre ahí. **Ctrl+Enter** abre ahí y además se queda con ese destino
  para ese tipo de archivo. **Escape** vuelve a la lista.
- **Ctrl y un clic** marcan varias cosas, y se mandan todas al mismo sitio.
- En **configuración** se ven las reglas puestas y se quitan de una en una. No
  se añaden desde ahí: se ponen abriendo algo, que es cuando uno sabe lo que
  quiere.

### En la consola

`lemon destinations list|add <exe>|remove <nombre>`, con `destinos` como alias.

`lemon open --with` acepta ahora **el nombre de un destino** además de la ruta de
un programa: escribir la ruta entera desde un script se puede, pero nadie se la
sabe de memoria.

`lemon assoc set` también. Y apuntar una regla a un nombre inventado se rechaza
en el acto:

```
> lemon assoc set psd NoExisteEsto
«NoExisteEsto» no es un sitio donde se abra nada.
```

Antes se guardaba tal cual y no abría nada, y eso no se veía hasta que alguien
pulsaba Enter sobre un archivo.

### Medido

| | |
|---|---|
| reglas que se respetaban al abrir, antes | **ninguna** |
| … ahora | todas |
| elegir destino con 2000 programas, 8 teclas | 60 ms → **19 ms** |
| destinos en esta máquina | 124 |
| buscar «e» con 663 759 elementos | **20 ms**, sin cambio |

Los 60 ms salían de ordenar preguntando las cuentas de uso **dentro de cada
comparación**: dos búsquedas en tabla por cada par que se compara, y con dos mil
destinos eso son decenas de miles por cada tecla. La posición de cada uno se
calcula una vez y después se ordenan índices.

### Decisiones propias

- *La regla siempre manda.* El interruptor «Respetar la app asociada de
  Windows», tal como estaba escrito, hacía que poner una asociación no sirviera
  de nada mientras estuviera encendido —y viene encendido de fábrica—. Una
  preferencia que no hace nada es peor que no tenerla.
- *Un destino no tiene detalles.* Como el portapapeles: lo que se está mirando
  ahí es dónde abrir algo, no el programa en sí. Y un clic es «ahí», no
  «enséñame más».
- *El identificador de un destino no es su nombre.* Es `app:<ruta>`, y por eso
  una regla no se rompe porque Windows cambie el nombre visible de un programa.
- *Quitar un destino se lleva sus reglas y sus cuentas.* Dejarlas apuntando a
  algo que ya no existe haría que abrir un archivo no hiciese nada.
- *Los destinos que añades y lo que se sabe de cómo los usas viven en
  `tuyo.db`.* No se derivan de nada: sobreviven a rehacer el índice y a
  desinstalar.
- *Quien venga de una versión anterior no pierde su asociación.* Se guardaba la
  ruta del programa a secas, y una ruta suelta es exactamente el destino de esa
  aplicación: se lee como lo que es.

**383 pruebas verdes.** Doce nuevas.


## Fase T1 — Automatizar la interfaz

Había 384 pruebas y **ninguna tocaba la ventana**. Todo lo de la interfaz se
comprobaba a mano o no se comprobaba, y ya se había colado un fallo de ese tipo
—las asociaciones se guardaban y al pulsar Enter no las miraba nadie— con
`lemon-core` verde todo el rato.

### La decisión que hace que sirva

**Los eventos se inyectan en los widgets, no se mueve el ratón del sistema.** Un
`SendInput` falla si alguien toca el ratón, no corre sin escritorio interactivo,
no deja correr dos pruebas a la vez y es lento.

Y **sin traerse Qt Test al binario que se entrega**: `QTest::mouseClick` hace
exactamente esto, pero enlazar una biblioteca de pruebas dentro del programa del
usuario no tiene defensa. Son veinte líneas de `QMouseEvent` y `QKeyEvent`.

### El selector

**Nunca por posición.** Una prueba que dice «la tercera fila» se rompe cuando
cambia el orden, y el orden depende de lo que usa cada uno. Se señala por nombre
estable puesto con `setObjectName`, más un camino:

```
search                          list/row[name="notas.txt"]
list                            list/selected
footer, tabs, details, settings, commands
```

Y **si un selector no encuentra nada, el caso falla**. Nunca pasa de largo.

### Esperar sin dormir

Nada de `sleep`. `wait` mira el estado, deja correr los eventos y vuelve a
mirar, con un tope. Una prueba con esperas fijas es una prueba que falla en la
máquina de otro.

### Los casos

Un archivo de texto con pasos, no código: así lo escribe quien prueba y no solo
quien compila. Verbos en inglés con los de siempre en español como alias, por lo
mismo que la consola.

### Aislamiento

`lemon.exe --pruebas <carpeta>` usa su propia carpeta de datos y su propia
tubería; `lemon test` levanta **ese** Lemon, nunca el tuyo, y lo mata al acabar.
Una prueba puede borrar cosas.

### Los cinco modos, cada uno con su caso

Lo primero escrito con ella son los cinco modos de la ventana, porque son la
ventana entera: buscar, la vista previa de una orden, la orden en marcha, el
portapapeles y elegir dónde abrir. Más la configuración, que no es un modo sino
un panel, y por eso mismo conviene comprobar que se abre y se cierra **dentro de
la misma ventana**.

Dos cosas hicieron falta para que eso se pudiera escribir:

- **Un selector `mode`.** Comprobar qué piezas se ven no dice en qué modo está
  la ventana, y hay modos que se distinguen solo en eso. `assert: mode is
  "clipboard"` lo resuelve como un objetivo más, así que `read` lo lee también
  sin tocar nada.
- **Un verbo `clipboard`.** El portapapeles se abre con un atajo global, y un
  atajo global lo atiende Windows, no un widget: no hay evento que inyectar. Sin
  ese verbo el cuarto modo no se podía probar nunca.

Y una condición nueva, `not-visible`, que es la que caza el fallo de la fase A
por el otro lado: el modo era el correcto y lo que se veía encima era el panel de
comandos, vacío.

### Lo que cazó el primer día

**El selector de destinos de la fase A no se veía.** La regla de visibilidad
estaba escrita al revés —«todo menos buscar y el portapapeles»— así que
Ctrl+Enter escondía la lista y en su sitio aparecía el panel de comandos, vacío.
Es exactamente la clase de fallo que esta herramienta existe para encontrar: el
núcleo estaba bien, el cable estaba mal.

Y tres más, todas del propio modo de prueba: el Lemon de prueba **se ponía a
escanear los discos enteros** (carpeta vacía = primera vez), salía **la
bienvenida** por delante esperando clics que nadie iba a dar, y un caso dejaba al
siguiente la ventana escondida porque Escape cierra.

### Qué NO cubre, escrito a propósito

Esto prueba la lógica de Lemon, no que Windows entregue el clic donde uno cree.
Siguen siendo comprobación a mano, en `VERIFY-WINDOWS.md`: **la animación de
apertura y su fluidez, el atajo global, la densidad por monitor, el menú del clic
derecho del Explorador y el instalador.** Está escrito en la cabecera de
`Escenario.h` y en el pie de cada reporte, para que nadie dé por cubierto lo que
no lo está.

### Medido

| | |
|---|---|
| pruebas que tocaban la ventana, antes | **ninguna** |
| casos de interfaz, ahora | 10 verdes y 3 que tienen que fallar |
| la suite entera de interfaz | **~2 s** (10 casos, 154 ms de pasos) |
| modos de la ventana con caso propio | **5 de 5**, más la configuración |
| fallos de verdad encontrados el primer día | **4** |

---

## Fase T2 — El reporte de las pruebas

Un HTML de una página por ejecución, para leerlo sin tener el repositorio
delante. Es lo que se le enseña a alguien que pregunta si funciona.

- **Sin nada de fuera**: ni CDN, ni fuentes descargadas, ni analíticas. Se abre
  desde un pendrive y desde una máquina sin internet. Hay una prueba que lo
  comprueba sobre el HTML generado, no sobre la intención.
- **Los fallos arriba, y abiertos.** Los que pasaron, plegados. Nadie abre esto
  para leer lo que salió bien.
- Un fallo enseña el paso, lo que se esperaba, lo que había, y el archivo y la
  línea donde está escrito.
- **Las capturas, con cuidado.** Solo en el paso que falla y **en el anterior**
  —el antes y el después es lo que dice qué pasó— y en los que el caso marca a
  mano. Nunca en el resto: una por paso hace reportes de cientos de megas que
  nadie abre. Y al lado, como archivos, no incrustadas.
- **De la ventana de Lemon, no del escritorio.** Detrás puede haber cualquier
  cosa, incluida información de quien corre las pruebas.
- Cada ejecución a su carpeta con la fecha por nombre, y una página que enseña
  las últimas con **tope de veinte**: al pasarlo se borran las viejas con sus
  capturas.

**Decisión propia:** el «antes» se retrata **en memoria antes de cada paso** y
solo se escribe en disco si el siguiente falla. Cuando se sabe que un paso ha
fallado, el estado de antes ya no existe: hay que haberlo retratado ya.

### Medido

| | |
|---|---|
| capturas de una suite de 6 casos que pasa | **0** |
| capturas de un caso que falla tras andar | **2**, el antes y el después |
| peso del reporte de una ejecución verde | **11 KB** |
| peticiones a un dominio de fuera | **0** |

Los tres casos que **tienen que fallar** viven en `pruebas/ui-rotos`. El tercero
se añadió al comprobar esto: los otros dos fallan en su primer paso, y ahí no
hay «antes» que retratar, así que el par no lo estaba probando nadie.

---

## Fase W — La wiki

Siete páginas por idioma, generadas del repositorio con `build.ps1 -Wiki`.

**El texto sigue viviendo en Markdown, en el repositorio, versionado.** La wiki
se genera; nadie edita HTML a mano. Si la wiki fuera la fuente, se editaría en el
navegador, dejaría de estar en Git y se desincronizaría del código en un mes. Así
un cambio de documentación viaja en el mismo commit que el cambio que documenta.

### Lo que no sale de un texto

- **La referencia de la consola sale del propio catálogo de órdenes.** Una orden
  nueva aparece en la wiki sin que nadie toque la wiki, con su sintaxis, sus
  banderas, sus alias y sus ejemplos. Hay una prueba que recorre el catálogo y
  comprueba que están todas.
- **La referencia del código sale de las cabeceras de `lemon-core`.** Una
  referencia escrita a mano miente a las tres semanas.
- Y de paso, `lemon help --json` vuelca el catálogo entero: sirve para esto y
  para la wiki de cualquier versión futura.

### Cómo es

- **Un archivo por página**, enlazadas. Nada de una página de 400 KB.
- **Buscador propio**, JavaScript sobre un JSON generado al construir. No hay
  servidor. Es lo mínimo que se espera de la documentación de un buscador, y
  pliega acentos como Lemon: «configuracion» encuentra «configuración».
- **Sin nada externo.** Ni CDN, ni fuentes de Google, ni analíticas.
- **Bilingüe**, con la inglesa como referencia, y el selector conserva la página
  donde estás.
- Enlace permanente por sección, con ancla estable: es lo que se manda cuando
  alguien dice «mira esto».

### Decisiones propias

- *El conversor de Markdown está escrito aquí.* La regla de siempre sigue en pie:
  no se añaden dependencias sin justificarlas, y para encabezados, listas, tablas
  y bloques de código no hace falta ninguna. Qt trae `QTextDocument::setMarkdown`,
  que también convertiría, pero su salida lleva estilos incrustados en cada
  etiqueta y pelearía con la hoja de estilo en cada párrafo.
- *Doxygen se queda fuera.* La referencia sale de las cabeceras con un lector
  propio de veinte líneas. Traer una herramienta que puede no estar instalada
  para que `build.ps1 -Wiki` a veces funcione y a veces no, no sale a cuenta.
- *Las tipografías son las del sistema.* Las de Lemon van dentro del programa
  como recursos; traerlas aquí sería incrustarlas en cada página o pedirlas a un
  servidor, que es justo lo que no se hace.
- *Los cuatro documentos se quedan donde están.* No hay ningún archivo de
  redirección en la raíz porque no se ha movido nada: la wiki los **presenta**,
  no los sustituye. `Lemon.md` sigue mandando.

### Medido

| | |
|---|---|
| páginas | **14** (siete por idioma) |
| construir dos veces seguidas | **idéntico**, byte a byte |
| enlaces rotos | **0** |
| peticiones a un dominio de fuera | **0** |
| órdenes de la consola que faltan en la wiki | **0**, y hay quien lo vigila |

**411 pruebas verdes.** Veintisiete nuevas entre las tres fases.


## Tres correcciones antes de la fase 2

### 1. La octava regla: Lemon no habla con internet

Era el argumento de venta más fuerte del producto y **no estaba escrito en
ninguna parte**. Una regla que no está escrita se rompe sin que nadie lo note, y
la fase 2 abre un proceso nuevo: es el momento de escribirla, no después.

> **Lemon no habla con internet.** Nunca por su cuenta. Lo único que sale del
> equipo son las peticiones que tú escribes y disparas. Sin telemetría, sin
> comprobar si hay versión nueva, sin catálogos remotos, sin informes de fallos.

Está en `Lemon.md` §0 y en `ESTADO.md` §5, en los dos idiomas. Y con ella las
tres cosas que decide, escritas para que nadie tenga que deducirlas:

- **La búsqueda web con Enter no es una excepción.** Lemon no pide nada: abre el
  navegador, que es otro programa, con la dirección que tú disparaste.
- **El catálogo remoto de `install` no puede venir con una dirección de
  fábrica.** La pone quien lo despliega; sin configurar no hay ninguna, y sin
  ninguna Lemon no pregunta a nadie. Un catálogo de fábrica sería una llamada a
  casa con otro nombre.
- **Las macros son la única excepción prevista**, y no la rompen: la petición la
  escribe el usuario, el permiso `net` lo declara la macro y los dominios los
  declara la macro. `MACROS.md` §10 lo desarrolla.

#### Lo que se encontró al ir a comprobarlo

**El código no tenía ni una línea de red.** Ni una petición, ni un socket, ni una
resolución de nombre. La regla ya era cierta; lo que faltaba era que siguiera
siéndolo.

Pero **`lemon-core` enlazaba `Qt6::Network` sin usar nada de él**. Eso es
justamente lo que hace que un día alguien meta una petición sin que nadie se
entere: está ahí y compila. Ya no lo enlaza. Lo que sí necesita ese módulo es la
tubería con nombre entre `lemon` y la ventana —en Qt las tuberías viven ahí por
cómo está repartido Qt, no porque hablen por red— así que ahora lo enlazan solo
la ventana y la consola, que son las dos que la abren.

#### Y dos comprobaciones, porque una promesa sin prueba se rompe sola

`tests/tst_sin_internet.cpp` recorre **todo** el código fuente —no una lista
escrita a mano, que se queda vieja en cuanto alguien añade un archivo— y falla si
aparece cualquier cosa que pueda sacar un byte: las clases de red de Qt, las APIs
de Windows, `libcurl`, y también `Invoke-WebRequest` y compañía, que son código de
Lemon cuando lo escribe Lemon. Lo único permitido es `QLocalSocket`/`QLocalServer`
**y solo en los tres archivos que abren la tubería**, señalados por camino y no
por nombre: hay cuatro `main.cpp` en el proyecto.

Y `sin-internet.ps1`, que es la otra mitad: corre la suite entera con una regla
de cortafuegos que **bloquea de verdad** la salida de los tres ejecutables.

### Medido

| | |
|---|---|
| líneas de red en el código | **0** |
| la suite entera, normal | 75 s, **417 verdes** |
| la suite entera, con la salida cortada | 90 s, **417 verdes, 0 rojas** |

---

### 2. El índice sobre `nombre_plegado`, fuera

Buscar por nombre **no le pregunta a la base**: los nombres plegados se vuelcan a
memoria y se buscan allí. Así que ese índice estaba costando espacio y una
escritura más en cada alta, y el diario de cambios da altas a puñados.

Se midió antes de tocar nada, con 100 000 filas y el esquema real de `entradas`:

| | con el índice | sin él |
|---|---|---|
| meter 100 000 filas | 1 684 ms | **844 ms** |
| lo que ocupa | 22,71 MB | **20,05 MB** |

**El doble de lenta el alta, y 26,6 MB por millón de elementos.** En este equipo,
con 791 467 elementos, eso son unos 21 MB por algo que no se consultaba.

Y lo que decía si quitarlo o no: **el único que consultaba la columna desde SQL
era `porPatronDeNombre`, y a ese solo lo llama la prueba de contraste contra
GLOB.** Ninguna ruta de producto pasaba por ahí. Además GLOB solo puede
aprovechar un índice cuando el patrón **no** empieza por comodín, que es justo el
caso menos común al buscar: `*nota*` recorre la tabla igual.

Fuera, entonces. `porPatronDeNombre` se queda —es la vía de referencia, la que
dice qué tendría que devolver el buscador— y ahora recorre la tabla, que con lo
que usa la prueba no se nota.

**El índice sobre `aplicaciones(nombre_plegado)` se queda**, y esa es la
diferencia: ese sí lo usa algo, el `ORDER BY nombre_plegado` con el que se leen
las aplicaciones. Y esa tabla son unos miles de filas, no cientos de miles.

*Sin cambiar la versión del esquema.* Tirar un índice no pierde nada —se puede
volver a crear en cualquier momento— así que quien actualice no rehace el índice
entero: se tira y ya.

---

### 3. Una macro que tarda cinco minutos

`MACROS.md` §11.3 llevaba abierta desde que se escribió el documento, y decide
arquitectura: va escrita antes de la primera línea de código. Está desarrollada
entera en `MACROS.md` §11.3 y la excepción que abre está en `Lemon.md` §2.1.

En corto: **la macro sobrevive a que se cierre la ventana**, lo que va contando
se acumula en Lemon y no en la ventana, **nada interrumpe** —la regla 4 sigue
mandando: ni avisos del sistema ni la ventana abriéndose sola—, y se puede parar
sin la ventana desde la bandeja o con `lemon macro stop`.

**Dos decisiones que faltaban por cerrar y aquí se cierran:**

- **La segunda macro se rechaza, no se encola.** Era la parte que quedaba a
  elegir. Una cola con la ventana cerrada arranca sola más tarde, en un momento
  que nadie eligió, y eso es exactamente lo que la regla 2 no quiere. Al lanzar
  la segunda, el pie dice cuál está corriendo y ofrece pararla.
- **El tope son treinta minutos**, ajustable, y una macro puede pedir más en su
  cabecera —lo pedido sale en la pantalla de permisos, junto a los demás—.

**Y una que añadí yo, porque el encargo no la cubría y sin ella queda un
agujero:** *salir de Lemon se lleva la macro*. `lemon quit`, Salir en el menú de
la bandeja o cerrar la sesión de Windows la cortan, contando que se quedó a
medias. Un proceso huérfano trabajando sobre tus archivos, sin nada en la bandeja
que lo diga y sin forma de pararlo, es peor que perder lo que llevaba.

**417 pruebas verdes.** Tres nuevas.

---

## La wiki, siempre en los dos idiomas

**Regla nueva del usuario, permanente:** todo lo que se documente va a la wiki, y
siempre en inglés y en español. Manda sobre cualquier acuerdo anterior.

### Lo que se encontró al aplicarla

La wiki decía catorce páginas. **Cuatro de las inglesas no lo eran.**

`macros`, `history` y `by-hand` leían el mismo archivo para los dos idiomas
—`MACROS.md`, `PROGRESS.md` y `VERIFY-WINDOWS.md` no tenían versión inglesa— y la
referencia del código sacaba los comentarios de las cabeceras, que están en
español. Se veía perfecta, con su selector de idioma y sus siete páginas por
lado, y nadie lo notó hasta que se miró.

La prueba que había —«las dos lenguas tienen las mismas páginas»— no lo cazaba
porque comprobaba los **nombres** de los archivos, no lo que dicen.

### Hecho

- **`MACROS.en.md`, `PROGRESS.en.md` y `VERIFY-WINDOWS.en.md`**, traducidos
  enteros. Con eso los cinco documentos tienen pareja.
- **Las 18 cabeceras públicas de `lemon-core` llevan su bloque en inglés**,
  detrás de una línea `// ── EN ──`. El código se sigue comentando en español,
  que es la lengua en la que se trabaja aquí; lo que se publica va en los dos.
  Si a una le falta, **la wiki no construye** y dice cuál.
- **Una prueba que compara el texto de cada página en los dos idiomas** y falla
  si dos dicen lo mismo. Compara el texto, no el HTML: la plantilla, el menú y el
  pie ya venían traducidos y sacarían adelante una página que por dentro es toda
  igual.

### De paso, tres cosas desfasadas en `VERIFY-WINDOWS.md`

Salieron al traducirlo, que es lo que tiene leer un documento entero:

- La carpeta de la consola se llamaba `linea\` y desde la fase 0 se llama `cli\`.
  El documento mandaba comprobar una ruta que ya no existe.
- El prefijo de comandos era `PWSLL:` y de fábrica es `>`.
- Una línea partida por la mitad: `D:\loquesea` y `ecien-creado.txt` en dos
  renglones. Se había comido la «r» de «reciencreado» como retorno de carro.

### Medido

| | |
|---|---|
| páginas de la wiki que enseñaban el otro idioma | **4 de 14** |
| … ahora | **0** |
| líneas traducidas | 1 407 de `PROGRESS`, 501 de `MACROS`, 363 de `VERIFY` |
| cabeceras públicas con su bloque en inglés | **18 de 18**, y hay quien lo vigila |

**418 pruebas verdes.** Una nueva.

---

## El paquete llevaba dentro una herramienta de construir

Al generar el instalador para usarlo en el equipo de verdad salió que
**`lemon-wiki.exe` se estaba instalando con el producto**. Entró con la fase W y
nadie lo excluyó: el `.wxs` recoge la carpeta de compilación entera y solo
apartaba `lemon-tests.exe` y `pruebas.txt`, que era la lista de antes de que la
wiki existiera.

No rompe nada —es un programa que no se lanza solo— pero es un ejecutable de
trabajo en el equipo de alguien que solo quería un buscador, y ocupa. Excluido,
junto con `pruebas-salida.txt`.

Comprobado sobre la tabla de archivos del MSI, no sobre la intención:

| | antes | ahora |
|---|---|---|
| archivos en el paquete | 561 | **560** |
| ejecutables que no son el producto | **1** (`lemon-wiki.exe`) | **0** |

`lemon-indexador.exe` sí va, que lo lanza Lemon.

---

## Fase 2.1 — El intérprete en su proceso

Lua entra, encerrado, en un proceso que no tiene manos. Sin ningún verbo
todavía: eso es la 2.2.

### Lua, y cómo se comprueba que es Lua

**5.4.8**, del tarball oficial. La SHA-256 está anotada en
`third_party/lua/PROCEDENCIA.md` y **coincide con la que publica lua.org**, no es
solo la del archivo que llegó: una dependencia que se baja sin comprobar es una
dependencia que alguien puede cambiar por el camino.

Pero anotar la suma del tarball vale para el día que se baja. Para todos los
demás está `sumas.txt`, con la SHA-256 de cada uno de los sesenta archivos, y
`PruebaLua::lasFuentesSonLasQueSeBajaron`, que las recalcula en cada ejecución y
dice el nombre del que cambie. Y al revés también: un archivo que aparezca sin
anotar hace fallar la prueba, para que no se pueda colar uno nuevo.

**`lua.c` y `luac.c` se quedan fuera** —son el intérprete de consola y el
compilador, no hacen falta y traen `main`— y hay una prueba que lo vigila.
`LICENSE` va al lado y no enterrado, que es donde se busca al preparar el
paquete; el tarball no trae uno suelto, así que sale de `lua.h` tal cual.

### La factura, medida

| | |
|---|---|
| archivos | **60**: 32 de código y 28 de cabecera |
| `lemon-macro.exe` entero, Lua dentro | **215 KB** |
| lo que Lua añade a `lemon.exe` | **0 bytes** |

§3 decía «unos 30 archivos, ~250 KB en el ejecutable». Los archivos son 32 de
código (60 contando cabeceras) y el ejecutable entero se queda en 215 KB, por
debajo de lo estimado.

**Y el cero de la tercera fila es una decisión, no una casualidad.** §3 decía que
Lua se compila dentro de `core`; aquí **solo lo enlaza `lemon-macro.exe`**. La
ventana no necesita un intérprete: la macro corre en otro proceso. Es el mismo
argumento que dejó `Qt6::Network` fuera de `lemon-core` —lo que está enlazado se
acaba usando— y además hace que el encierro sea de verdad: `lemon-macro.exe`
**no enlaza `lemon-core`**, así que no tiene el índice abierto, no sabe dónde
vive la configuración y no tiene con qué tocar nada.

(`lemon.exe` sí crece 26 KB, pero eso es el puente que lo lanza y los textos
nuevos, no Lua.)

### El encierro, y cómo se prueba

La octava regla aplicada al proceso de la macro **no la puede demostrar un
barrido de código**: Lua trae `io`, `os` y `require` en su propia fuente, y
`third_party` está excluido del barrido de `tst_sin_internet.cpp` —y bien
excluido—. Lo único que dice lo que de verdad quedó dentro es preguntarle al
intérprete ya montado.

Y se pregunta **por lo que hay, no por lo que falta**. Comprobar que seis nombres
valen `nil` deja pasar el séptimo que no se le ocurrió a nadie: es la lista
escrita a mano otra vez, un nivel más adentro. La prueba recorre la tabla de
globales entera y compara el **conjunto** con el suyo propio, escrito en la
prueba y no sacado del código que prueba.

> **Y el séptimo apareció a la primera: `warn`.** Lua 5.4 lo trae en `base` y
> escribe por la salida de errores del proceso, que es un segundo canal por
> detrás del NDJSON. No estaba en mi lista y no se me había ocurrido buscarlo.
> Fuera.

Con su canario: se mete un global de más a mano, se comprueba que la comparación
lo caza **y lo nombra**, y se retira. Una prueba de seguridad que nunca se ha
visto fallar no es una prueba.

Y uno a uno, por si algún día alguien amplía el conjunto sin mirar lo que
amplía: `io`, `os`, `require`, `package`, `dofile`, `loadfile`, `load`,
`loadstring`, `debug` —y `string.dump`, que es la pareja de `load`: vuelca una
función a bytecode, que es por donde se escapa de Lua cuando se escapa—.

**El segundo hallazgo de la prueba: una macro podía dejar globales puestos** para
la siguiente. Hoy no habría pasado nunca porque cada macro tiene su proceso, pero
eso es una casualidad de cómo está montado, no una garantía. Ahora cada vuelta
corre en su propio entorno, que mira a los globales para leer y se los queda para
escribir.

### Cortar, y el tope

Un gancho cada mil instrucciones mira si alguien pidió parar o si se acabó el
tiempo. Mil es barato —no se nota en una macro que trabaja— y suficientemente
fino: un bucle vacío da millones por segundo, así que Escape se atiende en el
acto.

El tope son **treinta minutos** de fábrica, como dice §11.3.

*Decisión propia, y salió de verla fallar:* **cerrar la entrada no corta la
macro.** Lo hacía, y eso rompía un lanzador que escribe la macro y cierra su
extremo, que es perfectamente legítimo. EOF significa «no van a llegar más
órdenes», no «abandona el trabajo». Que un Lemon que se va se lleve por delante
la macro que dejó corriendo es cosa suya —mata el proceso— y está escrito en
§11.3.

### Medido

| | |
|---|---|
| una macro que suma, de punta a punta | **499 ms** |
| cortar un bucle infinito con Escape | **44 ms** |
| el tope de 2 s corta a los | **2 001 ms** |
| pruebas | **434 verdes**, también con la salida a internet cortada |
| casos de interfaz | **12**, dos nuevos |

### Un fallo encontrado por el caso de interfaz

El primer intento decía «ya hay una macro corriendo» en la segunda macro de un
mismo caso. El puente miraba si el **proceso** había muerto, y entre que la macro
da su final y el proceso se cierra pasan unos milisegundos: en ese hueco
rechazaba la siguiente. Ahora mira si la **macro** acabó.

Y el segundo: **Escape no cortaba nada.** La comprobación estaba en
`keyPressEvent` de la ventana, y Escape sale por el campo de búsqueda —que tiene
el foco casi siempre— y nunca llegaba allí. Los dos caminos miran ahora lo mismo.

Los dos los cazó el caso de interfaz, no yo leyendo código.

---

## Fase 2.2 — Los verbos y la tubería

El ejemplo de `MACROS.md` §1 —ordenar las descargas— funciona de principio a fin,
con archivos de verdad, como caso de `lemon test`.

### La regla que gobierna todo lo demás

**El intérprete pide; Lemon hace.** Ningún verbo toca el disco desde el proceso
de la macro: empaqueta lo que le pasaron, lo manda por la tubería, y espera.
`lemon-macro.exe` sigue sin enlazar `lemon-core`.

La forma de comprobarlo no es leer el código: es un cartero que **siempre dice
que no**, y entonces **todos** los verbos tienen que fallar. Si alguno
funcionara, es que estaba haciendo el trabajo dentro del proceso de la macro.

### Lo que este encargo no cubía, y había que decidir

**Tres verbos no existían en ninguna parte.** `MACROS.md` dice que un verbo es
otra puerta a lo que Lemon ya sabe hacer, y que si hace falta lógica nueva hay
que parar y preguntar. `mover`, `copiar un archivo` y `renombrar` **no están en
`lemon-core` ni en la consola**: Lemon abre, enseña, copia rutas y tira a la
papelera, pero nunca ha movido nada.

No se escribieron dentro del verbo. Están en `Acciones`, que es donde vive todo
lo que Lemon hace con lo que encuentras, y **van por el shell de Windows** como
el resto de esa clase. Eso no es un detalle: da choques de nombre, permisos,
discos distintos y **deshacer con Ctrl+Z desde el Explorador**. Una macro puede
mover cien archivos de una vez y quien la lanzó tiene que poder deshacerlo.

Con `FOF_RENAMEONCOLLISION`: si en el destino ya hay uno con ese nombre, Windows
le pone «(2)». **Una macro que ordena descargas no puede borrar el archivo que ya
estaba ahí** por tener el mismo nombre, y hay una prueba que lo comprueba
leyendo el contenido de los dos.

**Y una contradicción entre §5 y §6.** §5 agrupa `copy_path` y `copy` bajo
«actuar — permiso: open», y §6 declara un permiso `clipboard` que dice,
literalmente, «copiar al portapapeles». Manda §6: es la tabla que ve el usuario
en la pantalla que los concede, y que «esta macro puede copiar al portapapeles»
se conceda aparte de «esta macro puede abrir cosas» es lo que uno esperaría —por
el portapapeles pasan contraseñas—.

### `lemon.message`, que salió de una conversación

`say` deja una línea en el pie, y **el primer refresco de la lista se la lleva por
delante**. Una macro que mueve archivos provoca ese refresco ella misma: el
resultado llegaba a estar en el pie y desaparecía antes de que nadie lo leyera.
Lo vi al escribir el caso de aceptación, que compraba el pie y veía la cuenta de
resultados en su lugar.

`lemon.message` usa **el mensaje de Lemon que ya existía** (`avisarYDesaparecer`):
la ventana aparece con su animación, la barra dice la frase, y se va con la misma
animación al revés. Un verbo más, cero lógica nueva.

Con dos decisiones encima:

- **De fábrica se queda hasta que lo descartes**, con una tecla o un clic. Un
  segundo vale para «copiado»; no vale para un resultado que hay que leer.
- **Con la ventana cerrada no la abre.** `avisarYDesaparecer` la abriría —es lo
  correcto cuando lo pide una persona— pero aquí lo pide una macro que puede
  estar corriendo mientras haces otra cosa, y la regla 4 manda.

### `ask` con la ventana cerrada

Escrito en `MACROS.md` §5: **devuelve `nil` en el acto**, lo mismo que si se
hubiera cerrado el diálogo. No hay un caso nuevo que aprender —una macro que
maneja «no me contestaron» ya maneja esto— y abrir la ventana para preguntar
sería interrumpir.

### Tres fallos que cazó el caso de interfaz, no yo leyendo código

1. **Lanzar una macro escondía Lemon.** `lemon-macro.exe` es un programa de
   consola, y al lanzarlo Windows le abre una ventana de consola que se pone
   delante. La ventana de Lemon perdía la activación, y perder la activación es
   la señal de «el usuario se fue a otra cosa»: **Lemon se escondía solo cada vez
   que alguien lanzaba una macro.** Ya existía `queNoSalgaConsola` para el
   indexador; faltaba usarla.

2. **Cortar una macro bloqueaba la ventana dos segundos.** `cortar()` hacía
   `waitForFinished(2000)`, que es exactamente lo que la regla 3 dice que no se
   hace. Ahora manda el corte y vuelve; si en dos segundos no ha muerto, lo mata
   un temporizador.

3. **`assert` comprobaba el estado de antes.** La macro contesta desde otro
   proceso y el pie cambia unos milisegundos después de pulsar Escape. De ahí
   salió que **`wait` acepte ahora una condición** —`wait: footer contains "Macro
   cut"`— y no solo un selector. Es lo que «esperar sin dormir» quiere decir
   cuando lo que se espera no es que algo aparezca sino que **diga otra cosa**.

Y dos de mí mismo, que las pruebas me corrigieron:

- Mi aserción decía `footer contains "Macro"`, y «Macro» sale igual en «Running
  the macro…»: **el caso pasaba sin haberse cortado nada.**
- Mi caso esperaba que se movieran seis archivos de siete. **La macro contestó
  cinco y tenía razón**: los cajones del ejemplo son imágenes, documentos y
  comprimidos, y ni `leeme.txt` ni `sin-extension` van a ninguno.

Y una tercera: un caso escribía `5*5` y esperaba una fila llamada «25». Fallaba
en la suite entera y pasaba solo, porque **otro caso ya había hecho esa cuenta** y
lo que salía era su fila de «Recent», llamada «5*5 = 25». Comprobar que Lemon
sigue vivo con algo que otro caso pudo dejar puesto no comprueba nada.

### Medido

| | |
|---|---|
| el ejemplo de §1, de punta a punta | **712 ms** |
| verbos | **21**, cada uno con su alias y su permiso declarado |
| verbos que hacen algo sin preguntar | **0**, y hay quien lo vigila |
| casos de interfaz | **13**, uno nuevo |
| pruebas | **455 verdes** |

### La curva de latencia, y lo que dice

Medida con 100 000, 400 000 y 700 000 entradas sintéticas:

| entradas | cargar | buscar «a» (mediana de 9) |
|---|---|---|
| 100 000 | 223 ms | **3,47 ms** |
| 400 000 | 970 ms | **9,38 ms** |
| 700 000 | 1 633 ms | **15,49 ms** |

**Crece por debajo de lineal**: multiplicar por siete las entradas multiplica el
tiempo por 4,5, porque hay un coste fijo por consulta que no depende del tamaño.
A ese ritmo los 30 ms de `Lemon.md` §4 se alcanzarían sobre **1 356 000
entradas**.

> **Y ese número es optimista, que es lo que de verdad había que averiguar.**
>
> Sobre el disco de verdad de este equipo —**704 710 entradas**— la mediana de
> buscar «e» sale entre **29,5 y 30,4 ms** según lo cargado que esté el equipo.
> Las rutas reales cuestan casi el doble que las sintéticas: son más largas, más
> variadas y se reparten peor.
>
> O sea que el techo real no está en 1,36 millones: **está aquí**. Este equipo
> está justo encima de la línea de §4 para la consulta más cara que existe, la de
> una sola letra que casa con todo. Unas veces pasa y otras no, que es peor que
> fallar siempre: no es ruido, es el límite.
>
> **El 30 no se toca: es la promesa.** Lo que hace falta es una fase de
> rendimiento, no un umbral más alto. Y hace falta ya, no cuando el disco crezca:
> ya está aquí.

Y la prueba del disco real pasó de **media de cinco** a **mediana de nueve más el
peor caso** contra un tope del doble. La media escondía las dos cosas a la vez:
una muestra mala rozaba el límite, y una regresión en una de cada cinco búsquedas
se diluía entre las otras cuatro.

### Lo que no se pudo automatizar

**`ask` con la ventana delante.** Abre un diálogo modal, y un diálogo modal para
el bucle de eventos: la herramienta de pruebas se quedaría esperando un clic que
nadie va a dar. Con la ventana cerrada sí está automatizado —devuelve `nil`—.
Queda en `VERIFY-WINDOWS.md`, con los pasos.

---

## La prueba que oscilaba, y el generador que mentía

### Un rojo tiene que significar que alguien rompió algo

`escanearElDiscoDeVerdad` salía roja unas veces y verde otras: la mediana de
buscar «e» sobre setecientas mil entradas reales cae entre 29,5 y 30,4 ms según
lo cargado que esté el equipo. Con seis subfases por delante, eso enseña a
ignorar el rojo.

Ahora hay un **estado propio**: ni verde ni rojo. El informe termina así:

```
── LIMITES CONOCIDOS: 1 ────────────────────────────

LIMITE : buscar «e» con 706 505 entradas reales
         medido 30.3 ms de mediana, la promesa es 30,0 ms
         Una sola letra casa con todo, y las rutas reales cuestan casi el
         doble que las sinteticas. El techo esta aqui...
```

**El 30 no se toca.** Es una promesa de producto —escribir se siente
instantáneo— y el día que no dé, la respuesta es hacerlo más rápido o cambiar la
promesa a conciencia, no mover el listón para que el rojo desaparezca.

Y el límite es **solo para «e»**, que es la consulta declarada. Si «json» cruzara
los 30 ms eso seguiría siendo rojo, porque eso sí sería que alguien rompió algo.
El tope duro del peor caso sigue puesto para todas: esto no calla una regresión,
solo deja de llamar fallo a lo que no lo es.

### El generador sintético mentía, y mentía mucho

Sobre 700 000 entradas sintéticas buscar una letra costaba 15,5 ms; sobre 700 000
reales, 30. Eso no era «hay más datos»: eran **otros datos**. Y todo lo que se
mida de aquí en adelante —incluida la fase de rendimiento— sale de ahí.

Se midió cómo es un disco de trabajo de verdad, 667 627 entradas:

| | de mentira, antes | de verdad |
|---|---|---|
| carpetas | **8** | 96 564 |
| largo de ruta | ~70 | 103,7 |
| profundidad | 4 | 9,1 |
| largo de nombre | 26 | 20,4 |
| archivos por carpeta | 87 500 | 6,9 (mediana **2**) |
| nombres con una «e» | ~25 % | **71 %** |

Ese último es el que pesa, y explica casi todo el hueco: buscar «e» cuesta en
proporción a cuántos nombres la llevan.

El generador nuevo arma rutas por piezas —raíces largas y muy repetidas, entre
cuatro y ocho niveles encima, extensiones repartidas como las reales, y un
vocabulario donde la mitad larga de los trozos no lleva «e», que es lo que da el
71 %—. Y **una prueba compara la forma** y falla si se aleja.

| | de mentira, ahora | de verdad |
|---|---|---|
| largo de ruta | 98,7 | 103,7 |
| profundidad | 10,2 | 9,1 |
| largo de nombre | 18,5 | 20,4 |
| archivos por carpeta | 8,1 | 6,9 |
| nombres con una «e» | 0,77 | 0,71 |

**Se parecen al 85 %**, y esa es la cifra que dice si el banco de pruebas sirve.
Se toma **lo peor** de los cinco campos, no la media: parecerse en cuatro cosas
de cinco no vale si la quinta es la que decide el coste.

### La curva, rehecha

| archivos | cargar | buscar «e» (mediana de 9) |
|---|---|---|
| 100 000 | 156 ms | **4,99 ms** |
| 400 000 | 724 ms | **15,23 ms** |
| 700 000 | 1 375 ms | **27,50 ms** |

Sigue creciendo por debajo de lineal (×7 archivos, ×5,5 tiempo), y ahora el
número se puede creer: **los 30 ms se alcanzan sobre 763 684 archivos**.

El anterior decía 1 356 000 y el disco real se pasó a las setecientas mil. El
nuevo dice 763 684, y el disco real —706 505 entradas— está justo debajo. Con el
generador arreglado, sintético y real se llevan **un 9 %**; antes se llevaban el
doble.

---

## Fase 2.3 — Los permisos

Acepta cuando una macro sin permiso de borrar que llama a la papelera se corta
con un mensaje que se entiende. Está como caso de `lemon test`.

### Solo se añadió la comprobación

Los 21 verbos ya declaraban su permiso desde 2.2, y **no hubo que cambiar cómo
pasan las peticiones**: el hueco estaba donde se dijo que estaba, en
`atenderVerboDeMacro`, y ahora tiene tres líneas dentro.

### Dónde se comprueba, y cómo se demuestra

**En Lemon, nunca en el intérprete.** La forma fuerte de demostrarlo no es correr
una macro que se salte la comprobación: es enseñar que **en el intérprete no hay
nada que saltarse**. Una prueba recorre `macro/Interprete.cpp`, `Interprete.h` y
`main.cpp` y falla si aparece la palabra `Permiso`, `requires:` o cualquiera de
las funciones que los leen o los guardan. No las hay.

Por eso da igual que alguien escape del intérprete: escribir la petición a mano
por la tubería llega al mismo sitio y rebota igual, porque quien decide está del
otro lado. Y con su canario: la misma búsqueda sobre el archivo que **sí**
comprueba tiene que encontrarlos, o es que no está mirando nada.

### Un permiso mal escrito no pasa por «no lo tiene»

Se rechaza **antes de arrancar**, diciendo cuál no se reconoce y todos los que
estén mal, no el primero. Si pasara por «no lo tiene», una errata se convertiría
en una macro que se corta a mitad sin que nadie entienda por qué.

Y una línea `requires:` **en mitad del código no declara nada**: solo cuenta la
cabecera. Si valiera, se podría esconder donde nadie mira.

### La pantalla

Los permisos en lenguaje llano desde el catálogo —«Ver lo que hay en tu equipo»,
no `read`—, `run` y `net` con su propio aviso y el icono cambiado, y **el botón
que no concede elegido de entrada**, como en el borrado definitivo de la fase 6.

### Medido

| | |
|---|---|
| verbos que rebotan sin su permiso | **16 de 16**, uno a uno |
| …y pasan con él, por su nombre y por su alias | **21 de 21** |
| rastro de permisos en el intérprete | **0**, y hay quien lo vigila |
| casos de interfaz | **16**, tres nuevos |
| pruebas | **470 verdes**, 1 límite conocido |

### Lo que este encargo no cubía

**La pantalla es modal, y eso colgó la suite.** Igual que `ask`: un diálogo modal
para el bucle de eventos y `lemon test` se queda esperando un clic que nadie va a
dar. Hizo falta un verbo de arnés, `permissions: allow|deny`, que dice de
antemano qué se va a contestar. Así se prueba **lo que importa** —que sin permiso
el verbo rebota— sin depender de una pantalla que no se puede tocar desde fuera.

Que el botón elegido de entrada sea el que no concede se queda en
`VERIFY-WINDOWS.md`, con `ask`.

**Y un verbo `macro-fails`.** Sin él un caso no puede comprobar que algo rebota:
un paso que falla corta el caso, así que probar un rechazo sería imposible. Y
vale en los dos sentidos: si la macro corriera, el paso falla y lo dice.

### Dos fallos más que cazó el caso de interfaz

1. **El temporizador que mata una macro cortada mataba la siguiente.** Capturaba
   `this` en vez del proceso, así que dos segundos después mataba lo que hubiera
   corriendo —que podía ser una macro recién arrancada—. Salía «la macro se paró
   sola y no dijo por qué» en una que acababa de empezar.
2. **Recoger el proceso anterior contaba como avería del nuevo.** Al matarlo, su
   señal de muerte llegaba con las banderas del siguiente ya puestas a cero. Se
   le quitan las señales antes de tocarlo.

Los dos aparecieron al escribir el caso de los permisos mal escritos, que es el
primero que corre dos macros seguidas.

---

## Fase 2.4 — La macro entre los resultados

Se guarda una macro, se le pone alias, se escribe el alias y corre.

### La decisión que había que cerrar antes de escribir nada

`MACROS.md` §8 decía que una macro «sale como un favorito más» y no cerraba si
eso significaba **todas** o **solo las marcadas**. Decidido y escrito en §8 antes
de implementar: **solo las que has marcado con la estrella**.

Escribir «ordenar» tiene que seguir devolviendo archivos, y algo que **hace**
cosas solo aparece ahí si tú lo pusiste. Las demás no se pierden: se lanzan por
su alias, desde la pestaña Macros o desde la consola.

### Se apoya en lo que ya había, y en un sitio no pudo

La estrella de una macro es **la misma estrella de todo lo demás**: se marca la
ruta de su archivo `.lua` en `tuyo.db`. Así hereda el orden manual, la pestaña
Favoritos y el que sobreviva a desinstalar, sin una lista aparte de «macros
favoritas» que pueda desfasarse.

*Donde no se pudo:* **las macros no salen del índice, y no pueden salir.** Viven
en la carpeta de Lemon, que está fuera del índice de fábrica por la primera regla
que no se negocia. El primer intento las filtraba de los resultados de la
búsqueda y no aparecía ninguna; se meten leídas de su carpeta, después de buscar.

### Enter sobre una macro no es Enter sobre un archivo

- El pie dice **«ejecuta»**, no «abre», y si va a preguntar también lo dice: quien
  pulsa Enter no tiene por qué descubrirlo cuando ya lo pulso.
- Una macro con permiso de **borrar** o con **`run`** se distingue en la fila.
- Y pide confirmación, con el botón que **no** ejecuta elegido de entrada.
- **Una macro sin permisos peligrosos no pide nada.** Si lo pidiera todo, nadie
  leería ninguna confirmación.

### Cuatro fallos encontrados por el camino, todos de los que ve un usuario

1. **Construir el diálogo de confirmación escondía Lemon.** Se montaba el
   `QMessageBox` antes de decidir si hacía falta enseñarlo, y montarlo con la
   ventana de padre ya le quita la activación —que es la señal de «el usuario se
   fue a otra cosa»—. Enter sobre una macro peligrosa y **Lemon desaparecía**.
   Ahora solo se monta si se va a enseñar. Lo vi midiendo por qué un caso decía
   que la macro no había corrido: había corrido, y la ventana se había ido.

2. **Un refresco de la lista tumbaba el mensaje.** Un mensaje que dice «me quedo
   hasta que me descartes» se caía porque el vigilante pintara una lista detrás
   —y una macro que mueve archivos provoca ese refresco ella misma—. Ahora un
   aviso puesto manda sobre la lista; la lista se actualiza igual, debajo.

3. **Descartar el mensaje de una macro cerraba Lemon entero.** El aviso se iba
   «como vino», y venir incluía abrir la ventana. Para un «copiado» es correcto:
   la ventana la abrió él. Para el resultado de una macro no: sale con la ventana
   ya abierta y con alguien delante trabajando. Ahora se recuerda **quién abrió
   la ventana** y se vuelve a buscar en vez de cerrar.

4. **Y al volver, el foco no volvía a la barra.** Mientras el aviso estaba puesto
   la barra no se veía, así que el foco se había ido: se leía el resultado y
   después no se podía escribir.

Los cuatro salieron de **una sola pregunta**: «¿qué pasa si ejecuto dos macros
seguidas?». Ninguno se ve con una sola.

### Y tres de la herramienta de pruebas

- **`type` escribía encima de lo que hubiera**, no. Un caso que escribe dos veces
  acababa con «holahola» y buscaba algo que no existe.
- **`assert` partía mal un selector con espacios**: `list/row[name="Decir hola"]`
  se rompía por la mitad. Ahora el selector acaba en el primer espacio **fuera de
  los corchetes**.
- Y una condición nueva, `not-exists`, que es la única forma de comprobar lo
  decidido en §8: una macro sin marcar **no** sale.

### Medido

| | |
|---|---|
| pruebas unitarias | **470 verdes** |
| casos de interfaz | **19**, tres nuevos |
| macro guardada, marcada, lanzada por alias | **296 ms** |
| dos macros seguidas con Enter | **667 ms** |

### Lo que queda abierto

**El caso 18 pasa solo y falla dentro de la suite.** *(Cerrado: ver «Aislamiento en `lemon test`», más abajo.)* Es estado que se arrastra
entre casos, y va en su propio encargo junto con el aislamiento de `lemon test`:
no se toca la herramienta de pruebas en el mismo commit que la fase.

---

## Aislamiento en `lemon test`, y el caso 18

El caso 18 pasaba solo y fallaba dentro de la suite. Eso no es un fallo del caso:
es estado que se arrastra de un caso al siguiente, y mientras se arrastre
cualquier caso puede pasar o fallar segun quien vaya delante.

### Lo que salió en el caso de las dos macros

Era la condición que no se saltaba, y **falló**. Dos veces, y cada vez por un
fallo distinto del producto —no de la prueba—:

1. Lanzada la primera macro y descartado su mensaje, **Lemon se cerraba entero**.
   El aviso se iba «como vino» y venir incluía abrir la ventana; para un
   «copiado» eso es correcto, para el resultado de una macro no, porque sale con
   alguien delante trabajando. Ahora se recuerda quién abrió la ventana.
2. Arreglado eso, la segunda macro no arrancaba: el texto se quedaba en «Macro
   una». **El foco no volvía a la barra** después de leer un mensaje. Se leía el
   resultado y después no se podía escribir.

Los dos se ven con dos macros y ninguno con una. Arreglados, el caso pasa en
**667 ms**. Esa fue la respuesta: el aislamiento hacía falta igual, pero antes de
eso había dos fallos de verdad escondidos detrás de la pregunta.

### Por archivo, no por caso

Cada archivo `.lemontest` arranca **su propio Lemon**, con su carpeta de datos
(`lemon-pruebas-<archivo>`), y se lo lleva por delante al terminar. Un Lemon por
caso multiplicaría el arranque por los casos que haya, y esa cuenta solo empeora.

*La salida de emergencia por caso no se ha escrito, y se dice por qué:* hoy un
archivo `.lemontest` contiene **exactamente un caso** —un `name:` y un `steps:`—,
así que por archivo ya es lo más fino que hay. Un mando que no puede cambiar nada
es peor que no tenerlo. El día que un archivo lleve varios casos, hará falta.

### Y que se vea

El informe acaba diciendo qué se reinició y qué no:

```
21 archivos, cada uno con su Lemon · 21 casos · 0 con fallo
Se reinicia por archivo: el proceso y la carpeta de datos (indice, tuyo.db,
macros, permisos, ajustes).
No se reinicia: el portapapeles del sistema ni lo que un caso deje fuera de su
carpeta.
```

### El canario, y la pregunta de siempre

«¿Fallaría esta prueba si la cosa no funcionara?». Dos casos nuevos: el **20**
guarda una macro y la marca, el **21** comprueba que no está. Medido con el
aislamiento apagado a propósito:

| | 20 | 21 |
|---|---|---|
| con aislamiento | ✓ | ✓ |
| sin aislamiento | ✓ | ✗ «*esta, y no tenia que estar*» |

Sin el canario, un aislamiento roto vuelve a esconderse solo.

### Medido

| | |
|---|---|
| pruebas unitarias, con la salida cortada | **470 verdes, 0 rojas** |
| casos de interfaz | **21**, dos nuevos, **0 con fallo** |
| el caso 18, dentro de la suite | **pasa** (330 ms) |
| la suite entera, con 21 arranques de Lemon | **28 s** |

---

## Fase 2.5 — El editor

Se crea, se prueba, se edita y se borra una macro sin salir de Lemon.

Esto no se recortó. Es donde alguien escribe código dentro de un producto por el
que paga, y un editor que pinta el texto de colores y nada más es un cuadro de
texto con colores.

### El resaltado: la gramática se copió, el motor es nuestro

Las reglas salen de la gramática TextMate de Lua que usa Visual Studio Code
—`textmate/lua.tmbundle`, licencia MIT—, **leída como especificación, no
ejecutada**: su motor es Oniguruma sobre JavaScript dentro de Electron, y eso
sería una dependencia enorme para un editor de macros. Se aplican con
`QSyntaxHighlighter`, que ya venía en Qt. La procedencia y la licencia están
anotadas en la cabecera de `ResaltadorLua.h`.

Lo que resuelve la gramática y no se acierta a mano:

| | |
|---|---|
| corchetes largos **con nivel** | `[[`, `[==[`, y un `]]` dentro de un `[==[` **no cierra nada** |
| comentarios de bloque | cruzan líneas, y el estado se hereda con su nivel |
| números | `0xFF`, `1.5e-3`, y el hexadecimal con exponente `p` |

La prueba no pregunta «¿hay formatos?» —eso está verde con cualquier cosa—: pide
**el color de un carácter concreto**, y los casos elegidos son justo esos tres.
La primera vez salió negra: el documento de la prueba no tenía disposición de
texto y no colocaba nada. Medía el vacío. Con `QPlainTextDocumentLayout` puesto,
mide.

**Solo se resalta lo que de verdad existe.** `io.open` no se colorea, porque `io`
no está dentro del intérprete: un resaltador que lo pinta enseña una mentira. Lo
mismo con `lemon.inventado`, que sale sin marcar aunque `lemon` sí esté.

### El autocompletado es la explicación del modelo de permisos

Solo la tabla `lemon`. IntelliSense de Lua entero es un servidor de lenguaje
aparte y no hacía falta: para el lenguaje base —`for`, `ipairs`, `string`,
`table`— una lista fija basta, y en esa lista **no está lo que no sobrevive al
encierro**.

Lo que lo hace valer: **filtra por lo que la macro declaró arriba**. Con
`-- requires: read`, `lemon.search` sale limpio y `lemon.move` sale con
`[falta move]` al lado. No se esconde —esconderlo dejaría a alguien pensando que
no existe—: se marca.

Esa marca es exactamente lo que se cae sin que nadie lo note, porque la lista
seguiría saliendo entera y con buena pinta. Tiene prueba propia con canario: al
añadir `move` a la declaración, la marca de `move` tiene que desaparecer.

### Los errores, donde están

`lemon-macro --revisar` lee la macro por su entrada, dice si compila y se muere.
**No ejecuta ni una línea**: `luaL_loadbuffer` compila y lo compilado se tira sin
llamar a `lua_pcall`, así que revisar una macro que borra el disco es tan
inofensivo como leerla. Tiene canario: se revisa una macro que pone una variable
global y después se comprueba que la variable no está.

Va ahí y no en la ventana porque **Lua vive solo en ese proceso** (`MACROS.md`
§3), y eso no se relaja para que el editor subraye antes.

| | |
|---|---|
| revisar, con proceso nuevo cada vez | **16 ms de mediana, 23 el peor** |
| espera desde la última tecla | 250 ms |

### Y el resto

- **Números de línea**, con la del error en rojo desde el margen.
- El **paréntesis que cierra**, resaltado a la vez que el que abre.
- **La línea de permisos se entiende mientras se escribe**: `-- requires:` se
  relee en cada tecla y la pantalla dice, en llano, qué ha entendido Lemon. Un
  permiso mal escrito no se descubre al guardar.
- **Probar no guarda**, y probar pasa por la misma pantalla de permisos que
  ejecutar: un botón de probar que se la saltara sería la puerta trasera que §6
  dice que no puede existir.
- La pestaña **Macros**, junto a las cinco que ya había: la lista, qué permisos
  tiene cada una **en la propia fila**, editar y quitar.

El resaltador de PowerShell se quedó donde estaba. Son dos lenguajes y dos
resaltadores.

### Tres fallos de la herramienta de pruebas, encontrados escribiendo los casos

1. **`type` no sabía saltar de línea.** Mandaba el salto como si fuera una letra,
   con su código de carácter, y un `QPlainTextEdit` se lo comía: un caso que
   escribía `-- requires: read` y `lemon.message(…)` acababa con todo dentro del
   comentario, y la macro no hacía nada sin que nada dijera por qué. Ahora el
   salto es una tecla.
2. **Solo se podían comprobar tres piezas.** El pie, la barra y la lista. Todo lo
   demás existía y nadie sabía qué ponía. Ahora cualquier etiqueta, campo o botón
   se comprueba por lo que dice.
3. **No se podía comprobar que algo dejara de decir una cosa.** `not-contains`, y
   con eso «se arregló» se distingue de «sigue igual».

Y una pieza nueva: `tab: macros` abre una pestaña de la configuración por su
nombre. Sin ella, un caso tendría que acertarle con el ratón a un segmento, y una
prueba que depende de dónde cae un píxel deja de probar lo que dice en cuanto
cambia el ancho.

### Medido

| | |
|---|---|
| pruebas unitarias, con la salida cortada | **484 verdes, 0 rojas** (+14) |
| casos de interfaz | **25**, cuatro nuevos, **0 con fallo** |
| `lemon-macro.exe`, Lua dentro | **231 KB** (eran 215; +16 por `revisar`) |
| lo que Lua le añade a `lemon.exe` | **0 bytes**, como antes |

---

## El aislamiento por archivo no aislaba: esperaba mal

Lo entregado en «Aislamiento en `lemon test`» estaba **a medias**, y el informe
que escribí decía que reiniciaba cosas que a veces no reiniciaba. Se vio al
correr la suite varias veces seguidas: fallaban dos o tres casos distintos cada
vez, siempre en un paso de macro, siempre con la misma pinta.

### Lo que decía el fallo, que era nada

    macro:

Eso era todo. Un caso rojo sin una línea que explicara nada. Lo primero fue
arreglar **eso**, no el fallo: una respuesta vacía se convirtió en «la macro
acabó sin decir cómo (0 ms)», y con esa frase el resto fue directo.

### Cero milisegundos

Una macro no acaba en cero milisegundos. Lo que acababa era el bucle de eventos
que la esperaba, y lo sacaba de ahí `QCoreApplication::quit()`, que **saca de
golpe todos los bucles del hilo**, incluidos los anidados.

¿Quién pedía salir? El archivo anterior. `quit` se atiende **en cola** —Lemon
contesta y se muere después— y la tubería de pruebas tiene **un solo nombre**
para todos. El siguiente Lemon arrancaba antes de que el anterior soltara la
tubería, así que la orden del archivo siguiente entraba en el Lemon de antes,
que ya tenía un `quit` esperando su turno. A mitad de un paso, el proceso entero
se iba.

Los 19 restos de carpetas de datos en el temporal decían lo mismo y no los leí:
no se podían borrar porque el proceso seguía con los archivos abiertos.

### Lo que se hizo

Esperar a que se muera de verdad —la tubería deja de aceptar— antes de arrancar
el siguiente, con su tope y su aviso si no muere. Un aislamiento que no espera no
aísla nada.

### Medido

| | |
|---|---|
| antes | 2–4 casos rojos por pasada, distintos cada vez |
| después | **cinco pasadas seguidas, 25 de 25** |
| carpetas de datos que quedan sin borrar | de 19 a **1** (la última) |

**Y no lo causó la fase 2.6.** Antes de tocar nada volví al commit anterior y la
suite falló igual: la carrera venía del encargo del aislamiento, no del trabajo
nuevo. Comprobarlo costó dos minutos y evitó buscar donde no estaba.

---

## Fase 2.6 — `lemon macro` en la consola

Todo lo que se hace en la ventana se hace desde una consola, **y sin ventana**.

### Lo que costó: una caída que llevaba ahí desde la 2.1

Escribiendo esta fase, la suite de unidad empezó a caerse. No a fallar: a
**caerse**, con el proceso entero, una de cada tres pasadas, en una prueba
distinta cada vez. Lo primero fue comprobar si lo había traído yo: volví al
commit anterior y se caía igual. Estaba desde la 2.1.

    Exception code : 0xc0000005
    Nearby symbol  : QString::~QString
    #10: _CxxFrameHandler4()

Ese `_CxxFrameHandler4` es la máquina de desenrollado de C++ corriendo **durante
un `longjmp`**. Lua estaba compilado como C, y compilado como C sale de un error
con `longjmp`. Nuestros verbos son funciones de C llamadas desde Lua con objetos
de C++ vivos —`QString`, `QByteArray`, `QJsonObject`—, y saltar por encima de
esos marcos es comportamiento indefinido: MSVC desenrolla el marco y llama a los
destructores de objetos que ya no están.

Intenté primero sacar todo lo que tuviera destructor del camino del error.
**No bastó, y el intento lo demostró**: pasó de caerse una de cada tres veces a
caerse siempre. El desenrollado no mira si el objeto sigue vivo; mira la tabla
del marco.

Lo que lo arregla es lo que la propia documentación de Lua recomienda para
empotrarlo en C++: **compilarlo como C++**. El mismo error viaja entonces como
excepción, que es lo que los destructores saben atender.

- No cambia la versión, ni el origen, ni la licencia: son **los mismos archivos
  del tarball**, sin tocar una línea.
- Consecuencia: los símbolos salen con nombre de C++, así que **no se incluye
  `lua.hpp`** —envuelve las cabeceras en `extern "C"`— y se incluyen `lua.h`,
  `lauxlib.h` y `lualib.h` directamente. `lua.hpp` se queda donde está, que viene
  en el tarball.
- Y tiene prueba: si alguien quita `LANGUAGE CXX` del CMake, la prueba se pone
  roja **antes** de que vuelva la caída. Una caída de una de cada tres pasadas se
  echa a la mala suerte y se sigue; una prueba roja, no.

| | |
|---|---|
| antes | caída del proceso **1 de cada 3** pasadas |
| después | **6 pasadas seguidas** de la clase que la provocaba, y 3 de la suite entera |

### Los verbos salieron de la ventana

`lemon macro run` tiene que funcionar sin sesión gráfica —en un agente de
integración continua es donde más vale—, y para eso la consola necesita atender
los mismos verbos.

Lo que **no** se hizo: escribir una segunda versión de los verbos para la
consola. Dos copias de la comprobación de permisos es exactamente el sitio donde
una se queda atrás y nadie se entera hasta que alguien la usa para saltarse la
otra. Hay una —`AnfitrionDeMacro`, en su propia biblioteca— y la usan las dos
puertas.

Los cinco verbos que hablan con quien la ejecuta —`say`, `message`, `progress`,
`ask`, `pick_file`— entran por función. La ventana pone las suyas; la consola
pone las que escriben por la salida estándar, y `ask` y `pick_file` contestan
`nil`, que es lo mismo que contestan con la ventana cerrada: no hay un caso nuevo
que aprender.

### Los permisos son el punto delicado, y no se movieron

**Desde la consola no se conceden. Nunca, y no hay bandera que lo salte.** Una
macro cuyos permisos no se hayan concedido en la pantalla se rechaza y se dice
cómo concederlos. Sin ventana se leen del índice, que es donde los dejó la
pantalla; no se escriben.

La prueba central de la fase es esa, y está escrita al revés a propósito: lo que
se comprueba es que **no corre**. El canario es que la misma macro, con el
permiso ya concedido en el índice, sí corre —sin él, una comprobación que
rechazara siempre, o un `run` roto, pasarían por «bien hecho»—.

Y un permiso mal escrito tampoco pasa por «no lo tiene» en esta puerta.

### Lo demás

- `run`, `list`, `add <archivo.lua>`, `save`, `star`, `unstar`, `rm`, `stop`,
  `status`. `--json` en todas, códigos de salida coherentes.
- Canónicas en inglés, alias en español —`ejecutar`, `lista`, `añadir`,
  `marcar`, `quitar`, `parar`, `estado`—, en **una sola tabla** que comparten las
  dos puertas. Dos tablas es donde una se queda corta y «ejecutar» funciona con
  Lemon abierto y no sin él.
- `stop` y `status` sin Lemon residente contestan la verdad —no hay ninguna
  corriendo— en vez de fingir que hicieron algo.
- Y lo que no se sabe hacer sin ventana lo dice, y quien llama enseña lo de
  siempre; no se inventa nada.

### Medido

| | |
|---|---|
| pruebas unitarias, con la salida cortada | **494 verdes, 0 rojas** |
| casos de interfaz | **25**, 0 con fallo, dos pasadas seguidas |

---

## Fase 2.7 — Los ejemplos

Cinco, puestas pero apagadas. Son la primera impresión del lenguaje, así que
están escritas **para ser leídas**: comentadas, cortas, y resolviendo algo que de
verdad se hace.

| | qué pide | de qué va |
|---|---|---|
| `sort-the-downloads` | `read, move` | el ejemplo de §1: repartir Descargas por tipo |
| `biggest-files` | `read` | «¿por qué se me llenó el disco?» sin instalar nada |
| `copy-a-list` | `read, clipboard` | las rutas de una búsqueda, al portapapeles |
| `repeated-names` | `read` | cuál de los tres «informe final.docx» es el bueno |
| `star-this` | `read, favorites` | ocho líneas: una macro no tiene por qué ser un programa |

Ninguna con `run`, y ninguna con `net`. Hay prueba de las dos cosas.

### Qué significan «puestas» y «apagadas»

Cerró la segunda decisión de §11, que estaba abierta:

- **Puestas**: están en la carpeta de macros desde el primer arranque, y salen en
  la pestaña Macros y en `lemon macro list`. Van dentro del ejecutable y se
  escriben la primera vez; el instalador no toca nada, así que valen igual en una
  copia portátil.
- **Apagadas**: **sin estrella**. No aparecen entre los resultados hasta que
  alguien las marque, que es lo decidido en §8. Escribir «downloads» sigue
  devolviendo archivos.
- **Solo la primera vez.** La marca es un archivo en la propia carpeta, no una
  opción de configuración —lo que sale en `lemon config list` es lo que alguien
  puede decidir, y esto no lo decide nadie—. Quien borre un ejemplo no se lo
  encuentra de vuelta al abrir Lemon: reponer lo que alguien borró es discutir
  con el usuario.

Los comentarios van en el idioma del catálogo. El código no, y **el
identificador tampoco**: `sort-the-downloads` es contrato, como los verbos y las
órdenes de la consola. Lo que se lee en la lista es la primera línea de
comentario, que sí está traducida.

### Las pruebas, y por qué no son «están los cinco archivos»

«Los cinco archivos están» está verde con cinco archivos vacíos. Lo que se
comprueba:

- **Cada uno compila**, dicho por el intérprete de verdad —`revisar`, que no
  ejecuta nada—, en los dos idiomas.
- **Cada `lemon.algo` que llaman existe** en el catálogo de verbos. Uno inventado
  compila igual y revienta al ejecutarse, que es justo delante de quien acaba de
  instalar. Con canario: si la expresión no encontrara ninguna llamada, la prueba
  pasaría sin comprobar nada, así que exige encontrar al menos veinte.
- **Cada permiso que declaran se reconoce**, y ninguno pide `run` ni `net`.
- **Están traducidos de verdad**: la primera línea no puede decir lo mismo en los
  dos catálogos. Sin esto, copiar la carpeta `es` a `en` dejaría todo lo demás
  verde y la mitad de la gente leyendo un idioma que no es el suyo. Es
  exactamente el fallo que tuvo la wiki con cuatro páginas.
- Y un caso de interfaz: los cinco salen en la pestaña Macros, y buscar su nombre
  **no** los saca entre los resultados.

### Dos cosas que se cayeron por el camino

1. **El editor ofrecía `os.time(`, y el resaltador coloreaba `utf8` y
   `coroutine`.** Ninguno de los tres existe dentro del encierro: solo están
   `base` recortada, `table`, `string` y `math`. Un editor que ofrece lo que no
   hay enseña una mentira, y la habría descubierto quien escribiera su primera
   macro.

   Lo cazó una prueba nueva que **le pregunta al intérprete ya montado** qué
   globales le quedaron dentro, en vez de comparar con una lista escrita a mano.
   Una lista a mano habría estado verde con las tres mentiras.

2. **Los casos 24 y 25 daban por hecho que no había ninguna macro.** Con cinco
   ejemplos puestos, eso dejó de ser cierto. No se tocó lo que prueban: ahora
   cada fila de la lista se señala **por su identificador** —`macro-fila-saludo`,
   `macro-quitar-saludo`— en vez de «la primera que haya», que es lo que no
   escala en cuanto hay más de una.

### Medido

| | |
|---|---|
| pruebas unitarias, con la salida cortada | **503 verdes, 0 rojas** |
| casos de interfaz | **26**, uno nuevo, **0 con fallo** |
| lo que los cinco ejemplos añaden al ejecutable | **10,5 KB** |

---

## Fase 2.8 — `run`, la salida a PowerShell

Va la última a propósito: con esto una macro alcanza **todo Windows**, y es todo
el riesgo junto.

    local r = lemon.run("Get-Service Spooler")
    -- r.code, r.output, r.ms, r.cancelled

Va por el puente de PowerShell que ya existe, con su salida en vivo y sus barras,
y se ve en la sesión de comandos mientras corre. No se montó nada nuevo: una
macro que llega a Windows y no enseña lo que hace es lo contrario de la quinta
regla.

### Lo que no se movió

- **Permiso propio**, `run`, con aviso distinto al concederlo: la pantalla ya lo
  trataba aparte desde la 2.3 —icono de advertencia y una frase de más—, y sigue
  con el botón que **no** concede elegido de entrada.
- **Nunca en silencio.** Conceder es para **esa** macro: la clave es el resumen
  de su código, así que cambiar una línea vuelve a preguntar. Hay caso para eso.
- **Símbolo visible** en la fila de resultados y ahora también en la lista de
  macros, el mismo en los dos sitios.
- Desde la consola tampoco se concede, ni con ventana ni sin ella.

### El fallo que encontró el caso de Escape

`Escape` cortaba la macro y **dejaba el comando corriendo en Windows**. Treinta
segundos de `Start-Sleep` que nadie podía parar, con Lemon esperándolos dentro de
un bucle de eventos. La macro moría; el trabajo seguía.

Ahora Escape cancela primero lo que la macro tenga lanzado y después corta la
macro. Corta *igual que corta un comando*, que es lo que pide §5, porque es un
comando.

Y un segundo, más pequeño: **la primera `lemon.run` de una sesión recién abierta
fallaba** con «la sesión no está lista». La sesión tarda un momento en arrancar y
una macro no tiene por qué saberlo; ahora se espera. Es de los fallos que nadie
consigue reproducir, porque la segunda vez funciona.

### Dos cosas de la herramienta de pruebas

1. **El arnés no podía pulsar una tecla mientras Lemon estaba ocupado.** Cuando
   una macro espera a un comando, el hilo está dentro de un bucle anidado y el
   guion —que va por debajo en la misma pila— no puede dar el paso siguiente
   hasta que ese bucle vuelva. Ahora una tecla se puede poner **en el reloj**:
   `key: Escape --later 2500`. Llega igual, que es exactamente lo que hace una
   persona.

2. **Y el caso salió verde sin comprobar nada.** La primera versión esperaba
   `footer contains "cut"`, y el pie ya decía «Escape cuts it» todo el rato: pasó
   en **8 ms**, antes incluso de que la macro arrancara. Es el modo de fallo que
   este documento manda buscar en cada fase, y esta vez apareció escribiendo la
   prueba. Con la frase entera —«Macro cut»— tarda 2 709 ms, que es el tiempo
   real.

   Y tiene canario: apagando la cancelación a propósito, el caso falla a los
   **30 671 ms**. Esa diferencia —2,7 s contra 30,7 s— es la prueba de que lo que
   se cancela es el comando y no solo la macro.

### Medido

| | |
|---|---|
| pruebas unitarias, con la salida cortada | **503 verdes, 0 rojas** |
| casos de interfaz | **30**, cuatro nuevos, **0 con fallo** |
| `lemon.run` de ida y vuelta, sesión ya abierta | **954 ms** |
| Escape sobre un comando de 30 s | **2 709 ms** (sin el arreglo: 30 671) |

Con esto la fase 2 queda cerrada entera: de la 2.1 a la 2.8.

---

## Fase B — Permisos en el índice

Hoy el índice es de la máquina y la consulta no filtraba. En un equipo con varios
usuarios —RDP, VDI, un servidor compartido— alguien vería rutas que no le
corresponden, **y una ruta ya dice cosas**: «Nóminas 2026\despidos.xlsx» cuenta
media historia sin abrirse.

### Las tres decisiones que hacen que quepa

1. **Se filtra al consultar, no al indexar.** El índice sigue siendo uno solo. Un
   índice por usuario multiplicaría el escaneo y volvería a contar lo mismo cada
   vez.
2. **Se pregunta por la carpeta contenedora, no por cada archivo.** En un
   resultado de doscientas filas hay muchas menos carpetas distintas, y la
   respuesta de cada una se guarda. Un archivo con permisos propios distintos de
   los de su carpeta existe, pero es la excepción, y comprobarlos todos costaría
   la promesa de producto entera.
3. **Se filtra mientras se recorta, no antes.** Así se pregunta por las filas que
   se van a enseñar y unas pocas más, no por el millón que casaron.

### Medido, antes y después

Sobre el índice del disco de verdad de este equipo, con las mismas consultas que
la prueba de latencia:

| | |
|---|---|
| mediana sin filtro | **12,07 ms** |
| mediana con filtro, caché llena | **11,96 ms** |
| la primera, con la caché vacía | **23,49 ms** |
| preguntarle a Windows por una carpeta | **61,1 µs** |
| la misma respuesta, desde la caché | **0,03 µs** |

Con la caché llena **no se nota**, y la primera —la que paga— sigue cabiendo en
los 30 ms de `Lemon.md` §4. Por eso se pudo hacer así y no hubo que cambiar de
enfoque.

### Apagado de fábrica

En un equipo de una sola persona no protege de nadie, y lo que no protege de
nadie no se paga. Se enciende con un interruptor en Buscar, y su explicación dice
lo que cuesta.

### La caché y cuándo se tira

Por carpeta, mientras viva Lemon. Se tira **entera** cuando el diario de cambios
dice que alguien tocó la seguridad de algo (`USN_REASON_SECURITY_CHANGE`).

Entera y no la carpeta concreta: averiguar cuál cambió pide resolver la
referencia del diario a una ruta, que es justo el trabajo que la vuelta del
diario evita para poder acabar rápido con veinte mil apuntes. Un cambio de
permisos no pasa cada minuto; rehacerla cuesta 61 µs por carpeta.

### Las pruebas, con ACL de verdad

Un simulacro aquí no prueba nada: quien decide es Windows, y una comprobación
probada contra una tabla escrita a mano comprueba la tabla.

- Se **crea una carpeta y se le pone una denegación de verdad** con `icacls`, que
  es lo que usaría un administrador. Denegada, no se lee.
- **Con canario**: quitada la denegación, la misma carpeta vuelve a leerse. Sin
  eso, una comprobación que dijera siempre que no estaría verde —y Lemon no
  enseñaría ni un resultado—.
- `C:\System Volume Information`, que Windows deniega de serie sin que nadie la
  toque: es lo más parecido a lo que pasa en un equipo compartido.
- Y un caso de interfaz de punta a punta: una carpeta indexada, denegada de
  verdad, deja de salir al encender el interruptor y vuelve al quitar la
  denegación.

### Lo que **no** se probó, y por qué

El encargo pide probarlo **con dos usuarios reales**. Este equipo tiene un solo
usuario, y crear una segunda cuenta de Windows es tocar la máquina de quien lo
usa: no se hace sin decirlo.

Queda probado que **una carpeta denegada a ti no sale**. Queda sin probar que esa
misma carpeta **sí** la vea otro usuario. La comprobación se hace contra el
testigo de quien consulta —`AccessCheck` con el testigo del proceso suplantado—,
así que por construcción es por usuario, pero eso es un argumento, no una medida.
**Pendiente, y anotado como pendiente.**

### Y una cosa de la herramienta de pruebas

Los interruptores de configuración no tenían nombre: un caso solo podía acertarle
con el ratón. Ahora cada uno lleva el de su ajuste —`switch-search.permissions`—
y hay un verbo `config:` que cambia un ajuste por la misma puerta que
`lemon config set`, no por debajo.

### Medido

| | |
|---|---|
| pruebas unitarias | **509 verdes, 0 rojas** (3 saltadas: piden consola elevada) |
| casos de interfaz | **31**, uno nuevo, **0 con fallo** |

*Nota:* la pasada con el tráfico saliente cortado no se pudo lanzar en esta
sesión —crear la regla de cortafuegos pide una consola de administrador y esta no
lo era—. Las pruebas son las mismas; la que vigila que no haya ni una línea de
red, `PruebaSinInternet`, sí corrió y está verde.

---

## Fase C — Unidades de red

En `\\servidor\recurso` no hay tabla maestra ni diario de cambios: eso son cosas
de NTFS y del disco local, y por SMB no llegan. Hace falta **un segundo motor**,
no un parche del primero.

### `lemon-remoto.exe`

Un proceso más, hermano del indexador y del puente de macros, y **no enlaza
`lemon-core`**: no tiene el índice abierto ni sabe dónde vive la configuración.
Recorre, escucha y cuenta lo que ve por su salida.

Vive aparte por la tercera regla, que aquí es la que más importa: **Lemon no se
congela nunca esperando la red.** Una llamada de disco a un servidor que no
contesta bloquea decenas de segundos; si eso pasara dentro de la ventana, la
ventana estaría muerta ese rato.

Cada carpeta tiene su hilo, y cada hilo hace siempre lo mismo:

1. esperar a que el recurso conteste,
2. **barrer entero** —la reconciliación: mientras no estuvo pudo pasar cualquier
   cosa y no hay diario que lo cuente—,
3. escuchar con `ReadDirectoryChangesW` mientras siga conectado,
4. si se corta, decirlo y volver al 1.

Un desbordamiento del buzón de avisos —que por SMB hay que dar por hecho— se
responde barriendo: es la única respuesta honesta cuando no se puede saber qué se
perdió.

### La columna de origen

`entradas.origen`: vacío es de este equipo, y si no, **el recurso**
—`\\servidor\recurso`— y no la letra conectada. `Z:` es un nombre de este equipo
y de hoy: la misma carpeta es `Y:` en el de al lado y no existe en el de más
allá. En la fila se lee «en el servidor», que es la quinta regla.

Se añade con un `ALTER TABLE` y el valor que ya tenían —vacío—: no hace falta
rehacer el índice ni cambiar la versión del esquema.

### Cuando el servidor se va

**No se borra nada.** Lo que hay en el servidor sigue ahí; es el servidor el que
no está. Se marca, y la fila dice «el servidor no contesta» en vez de la fecha:
lo que importa de esa fila ahora mismo no es cuándo se tocó, es que no se puede
abrir.

### Lo que se configura

**Carpetas concretas, no discos enteros.** Un recurso de empresa tiene millones
de archivos que no le importan a nadie. Y el contenido por dentro, **apagado**:
leer doscientos gigas por SMB para buscar dentro no es lo mismo que leerlos del
disco de aquí.

### El fallo que costó la tarde

El motor contaba bien —probado—. El puente metía bien —probado—. Y en el índice
quedaba **una sola fila por recurso**.

La tabla tiene un índice único sobre `(volumen, ref)`, donde `ref` es el número
de referencia del archivo en NTFS. Por SMB no llega, así que todo lo remoto
entraba con `ref = 0`: misma identidad para todo, y cada entrada nueva
**reemplazaba** a la anterior. Sin un error, sin una línea en ningún sitio.

Se arregló con lo que sí identifica algo en un recurso de red: **dónde está**. La
`ref` de lo remoto es el número de su ruta, que además es estable entre barridos,
así que un barrido de reconciliación actualiza la fila en vez de duplicarla.

Encontrarlo costó porque las dos mitades estaban verdes por separado. Lo que
faltaba era la prueba de la costura, y ahora está: *lo que el motor cuenta acaba
en el índice*.

### Y dos cosas más que salieron

1. **`lemon config set` guardaba el ajuste y no lo aplicaba.** Parecía no
   funcionar hasta que alguien reiniciaba Lemon, sin decirlo. La regla del primer
   documento no es solo que la orden exista: es que haga lo mismo que la ventana.
2. **Un ajuste que es una lista no volvía igual del archivo.** JSON no distingue
   una lista de textos de una lista de cualquier cosa, y al releerla dejaba de
   ser igual a lo que se guardó.

### Las pruebas, contra una ruta UNC de verdad

Un motor de red probado contra una carpeta local no prueba nada: lo que
distingue `\\servidor\recurso` de `D:\algo` es justo lo que falta. Se usa el
recurso de bucle local del propio equipo —`\\localhost\C$\…`—, que es SMB de
verdad: mismas llamadas, mismo redirector, misma ausencia de diario.

- Barre un recurso de verdad y baja a las subcarpetas.
- Lo que cambia estando conectado llega **sin volver a barrer**.
- Un recurso que no existe se dice, y no se inventa que se barrió.
- Lo que el motor cuenta **acaba en el índice**, con su origen puesto.
- Y un caso de interfaz: un archivo del servidor sale al buscarlo.

### Medido

| | |
|---|---|
| pruebas unitarias | **515 verdes, 0 rojas** (3 saltadas: piden consola elevada) |
| casos de interfaz | **32**, uno nuevo, **0 con fallo** |
| del archivo puesto en el servidor a la fila en la ventana | **106 ms** |

---

## Fase D — Política y despliegue

Sin esto ningún departamento de TI despliega Lemon: lo primero que preguntan no
es qué hace, es **qué pueden apagar**.

### La capa de política

Se lee de `HKLM\SOFTWARE\Policies\Lemon`, que es donde Windows la espera y donde
la escriben las directivas de grupo. **Gana siempre**, y lo que fija no se puede
cambiar ni desde la ventana ni desde la consola ni escribiendo el archivo de
configuración a mano.

`HKLM` y no `HKCU` a propósito: `HKCU` lo escribe el propio usuario, así que una
política ahí no sería una política.

Se fija lo que un administrador querría apagar y nada más —comandos,
portapapeles, LemonShot, buscar dentro, macros, idioma, carpetas de red y
carpetas excluidas—. Fijar por política el color del tema no le sirve a nadie y
convertiría la plantilla en un catálogo ilegible.

**Y se ve.** El interruptor sigue ahí, apagado, con «Lo decide tu empresa»
debajo. Una opción que desaparece parece un fallo del programa y quien la busca
acaba abriendo un ticket; una que está y no se deja tocar dice quién manda.

### Un fallo que salió de aquí

`activo()` y `texto()` —por donde el resto de Lemon lee **casi todo**— leían la
tabla de valores directamente, no `valor()`. La política se leía bien, se
guardaba bien, y no la miraba nadie. Ahora los dos atajos pasan por `valor()`.

### Las plantillas de directiva de grupo

`Lemon.admx` con sus `Lemon.adml` en inglés y en español, con la forma que espera
Windows —el `.admx` arriba y cada `.adml` en su carpeta de idioma—. Van **dentro
del paquete**: quien despliega las copia de ahí al almacén central del dominio.

Los textos van en lenguaje llano, como todo lo que dice Lemon: quien decide si
apaga el historial del portapapeles de una empresa entera no tiene por qué
adivinar qué hace.

### Instalación silenciosa

    msiexec /i Lemon.msi /qn COMMANDS=0 CONTENT=0 CLIPBOARD=0 \
            FOLDERS="\\servidor\recurso\Trabajo"

Ocho propiedades, y **escriben en el mismo sitio que una GPO**: no hay una
segunda forma de configurar esto con sus propias reglas. Lo que no se pasa no se
escribe, y entonces lo elige quien usa el equipo.

Comprobado leyendo el MSI construido: las tres plantillas están dentro, los ocho
valores de registro están en la tabla `Registry`, y las ocho propiedades están en
`SecureCustomProperties` —sin eso, `/qn` las ignoraría en silencio—.

### El registro de acciones

Un archivo por día, una línea de JSON por acción: qué comando se ejecutó, qué se
mandó a la papelera o se borró, qué se movió, con qué se abrió algo, qué macro
corrió. Con fecha, usuario y equipo.

**Y nada del contenido.** Ni lo que decía el archivo, ni lo que se copió. Esa
línea no se cruza: un registro con contenido es un almacén de lo que la gente
tuvo delante, guardado en cada máquina, y hace más daño del que evita. Las reglas
6 y 7 no se tocan.

Se apunta **dentro de `Acciones`**, que es por donde pasa todo lo que borra, mueve
y abre —la ventana, la consola y las macros—: una puerta nueva queda apuntada
sola, sin que nadie se acuerde de añadir la línea.

- **Retención con tope**, 90 días de fábrica, y el tope no se puede quitar: ni
  cero días ni mil años.
- **Tope de tamaño** por archivo. Al pasarlo se sigue en otro del mismo día, no
  se pisa lo de antes ni se deja de apuntar: un registro que se calla cuando se
  llena es peor que no tenerlo, porque nadie se entera de que falta la mitad.
- Apagado de fábrica: un equipo de una persona no tiene a quién responder.

### Las pruebas

Contra el registro de verdad, con la misma API y las mismas claves. Lo único
distinto es la raíz —`HKCU` en vez de `HKLM`—, porque escribir en `HKLM` pide
elevación y una prueba que exige consola elevada es una prueba que casi nunca
corre. **No es un simulacro**: es el mismo código leyendo.

- Con política, la opción **no se puede cambiar** por ningún camino, ni
  guardando y releyendo el archivo.
- **Con canario**: quitada la política, la misma opción se vuelve a poder tocar.
  Sin eso, una capa que dijera siempre que no estaría verde y Lemon no dejaría
  cambiar nada nunca.
- El idioma se fija, y las carpetas llegan como lista.
- **El canario del registro**: se borra un archivo con un texto único dentro y se
  busca ese texto en **todo** el directorio de datos. Y el canario del canario:
  la ruta sí aparece, así que la búsqueda mira donde tiene que mirar.
- Y dos casos de interfaz: con la directiva puesta, escribir el prefijo **no**
  abre los comandos; sin ella, sí.

### Medido

| | |
|---|---|
| pruebas unitarias | **529 verdes, 0 rojas** |
| casos de interfaz | **34**, dos nuevos, **0 con fallo** |
| el MSI, con las plantillas dentro | **67,4 MB** |

---

## Fase D2 — Auditoría del portapapeles

Una empresa quiere saber si salió información de un equipo. La respuesta fácil
—guardar lo copiado— es inaceptable: por el portapapeles pasan contraseñas, y un
registro con contenido es un almacén de credenciales en texto plano en cada
máquina. Cifrarlo no lo resuelve; un registro de auditoría se lee, así que la
llave está disponible por definición.

**Las reglas 6 y 7 no se tocan. Lo copiado no se escribe a disco. Nunca.**

### Qué se apunta

Fecha y hora, usuario y equipo; la clase —texto, imagen, archivos—; el tamaño;
para archivos, cuántos y **sus extensiones, no sus rutas**; un **resumen
truncado** —SHA-256, doce caracteres—; y la clasificación, si algún patrón
coincidió, y si se bloqueó.

Y nada más. Ni una muestra. Ni los primeros caracteres.

Doce caracteres del resumen bastan para saber si dos cosas copiadas eran la misma
y **no bastan para volver atrás**, que es exactamente lo que se quiere.

### El énfasis es impedir, no anotar

La auditoría es forense y llega tarde. Lemon está en el camino y puede evitar que
algo entre siquiera a la cola: los patrones se evalúan **en memoria y antes de
encolar**, así que lo que se bloquea no llega a ninguna estructura de Lemon y no
puede acabar en ningún sitio por accidente.

De fábrica **no hay nada encendido**.

De serie, los que **no dependen del país**: tarjeta de crédito con verificación
de Luhn, IBAN, y claves de servicios conocidos —AWS, GitHub, Stripe, bloques de
clave privada—. Los documentos nacionales **se declaran en la política**, por
expresión regular: cada país tiene el suyo y no vamos a perseguirlos uno a uno
metiéndolos en el código.

Una expresión mal escrita en la política **no se acepta en silencio**: se queda
fuera y las demás siguen valiendo. Aceptarla rota sería un patrón que nunca casa
y una empresa creyendo que está protegida.

### Al bloquear

Lemon lo dice **en el pie**, en lenguaje llano y **sin nombrar el patrón**:
decirle a quien copió «esto parece una tarjeta» le confirma lo que hay. Sin
avisos del sistema, que es la regla 4. Y afecta solo a Lemon: el `Ctrl+V` de
Windows sigue intacto.

### Retención y protección de datos

El registro guarda usuario y equipo: eso es tratamiento de datos personales.

- **Tope obligatorio**, 90 días de fábrica, y no se puede quitar.
- `lemon audit purge --user <quien>` para una solicitud de supresión y
  `lemon audit export --user <quien>` para una de acceso. Van desde el primer día
  y no cuando alguien las pida por escrito.
- **Usuario como identificador seudónimo estable**, opcional: el resumen de
  «usuario@equipo». El mismo usuario da siempre el mismo identificador, dos
  usuarios distintos dan identificadores distintos, y del identificador no se
  vuelve al nombre.

### Las pruebas, y la que más importa

- **El canario de la fase**: se apunta algo con un texto único y se busca ese
  texto en **todo** el directorio de datos. Con el canario del canario: la línea
  sí está, con su resumen, así que la búsqueda mira donde tiene que mirar.
- **Lo marcado como reservado no genera ni línea.** Es lo que más se olvida y lo
  que más importa: quien marca algo como reservado está diciendo «esto no existe
  para nadie», y apuntar que existió sería contestarle que sí.

  Se pone en el portapapeles **de verdad**, con el formato de verdad que usan los
  gestores de contraseñas, y se comprueba que no queda rastro ni en la cola ni en
  el registro. **Con canario**: antes se copia algo corriente y tiene que llegar
  a la cola, porque si no, un vigilante que no se enterara de nada dejaría verde
  toda la prueba.
- **Luhn decide**: un número de dieciséis cifras que no cumple el dígito de
  control **no es una tarjeta**. Marcarlo enseñaría a la gente a no hacer caso de
  los avisos en una semana.
- Y el coste de mirar diez megas.

### Medido

| | |
|---|---|
| pruebas unitarias | **541 verdes, 0 rojas** |
| casos de interfaz | **34**, 0 con fallo |
| mirar 10 MB con todos los patrones | **48 ms** |
| el resumen que se guarda | **12 caracteres** de SHA-256 |

---

## Fase F — Peticiones a APIs (primer tramo)

**Esta fase no está cerrada.** Lo que está hecho está probado y funciona; lo que
falta está escrito abajo con su nombre.

### La octava regla, enmendada y no borrada

Una petición guardada es una que **tú escribiste**: su dirección, su verbo y su
cuerpo los pusiste tú, y sale del equipo cuando tú la disparas. No hay ninguna
dirección de fábrica y Lemon no pregunta a nadie por su cuenta.

`Lemon.md` §0 y `Lemon.en.md` §0 lo dicen ahora por escrito, y la regla sigue
diciendo lo mismo: si algún día algo de Lemon llamara a una dirección que no
escribió nadie, eso sería romperla.

**Y se vigila con una prueba.** `PruebaSinInternet` recorre todas las carpetas del
proyecto buscando cualquier cosa que saque algo del equipo, y ahora tiene una
sola excepción escrita con nombre propio: `http`. Añadir una segunda salida
obliga a venir a tocar esa línea, que es una conversación.

### `lemon-http.exe`, el único proceso que sale

Aparte por dos razones que no se negocian:

- **La tercera regla.** Una respuesta de cuatrocientos megas o un servidor que no
  contesta no pueden congelar la ventana. La respuesta se escribe **a un archivo
  temporal a medida que llega**, no en memoria y no por la tubería.
- **La credencial.** Se resuelve ahí, se usa ahí, y **no sale de ahí**.

Sin caché y sin cookies: una respuesta guardada en disco por Qt sería lo que la
regla 6 no permite, y una cookie es estado que nadie pidió y que viaja a la
petición siguiente.

### El formato

`.lemonapi`, con la forma de un `.http` para que cualquier editor lo coloree sin
saber nada de Lemon. Un archivo, no una fila en una base de datos: se indexa
solo, se versiona en Git, se manda por correo y se pone en un compartido de red,
que con la fase C es el catálogo de APIs de la empresa sin construir catálogo
ninguno.

**Los tokens no van en el archivo. Sin excepción**: uno con un token de
producción termina en un repositorio en dos semanas. La petición nombra la
credencial; el valor vive en el Almacén de Windows.

Y la marca de producción es **un interruptor, no el nombre**: así funciona igual
con un entorno llamado `prod`, `prd` o `canary`. Mirar el nombre sería adivinar, y
adivinar mal aquí significa disparar un `DELETE` contra donde están los clientes.

### `net`, con su lista de dominios

    -- requires: net(api.ejemplo.com, otra.com)

**`net` sin lista no llega a ninguna parte.** Un permiso de red sin decir a dónde
es un permiso para ir a cualquier sitio, y eso es justo lo que la octava regla no
permite.

La comprobación está **del lado de Lemon**, como los permisos: el proceso de la
macro puede escribir la petición a mano por la tubería y rebota igual.

Y se compara por etiquetas enteras: `api.ejemplo.com` casa con `ejemplo.com`, y
`malejemplo.com` **no**. Comparar por el final a pelo dejaría pasar
`noesejemplo.com`, que es el fallo clásico de las listas de dominios y tiene su
prueba.

### Lo que se probó, y contra qué

Un servidor de verdad en `127.0.0.1`, escrito en la propia prueba: no es
internet, así que corre igual con el tráfico saliente cortado, y lo que se prueba
es el proceso de Lemon y no la red de nadie.

- Una petición de verdad vuelve con su código y su archivo.
- **La credencial no sale del proceso.** Se comprueba que llegó al servidor —si
  no, la prueba no probaría nada— y que **no está** ni en lo que el proceso contó
  ni en el archivo de la respuesta.
- Se puede cortar a mitad, contra un servidor que acepta y no contesta.
- El almacén manda sobre la variable de entorno: una variable mal puesta no puede
  pisar la credencial buena de un equipo de verdad.
- Y el nombre de una credencial solo admite ASCII: un agente de integración en
  Linux no acepta variables con tildes.

### Un fallo de las pruebas, que es de los que enseñan

`PruebaPortapapeles` empezó a fallar por una copia de más. No era suya: la prueba
de la fase D2 dejaba algo puesto en el portapapeles **del equipo**, que es uno
solo y no es de nadie en particular. Ahora lo deja como estaba. Es el mismo tipo
de fallo que el aislamiento por archivo: estado compartido que se arrastra.

### Lo que falta para cerrar la fase

1. **El modo de respuesta en la ventana**: el árbol como lista, la cabecera con
   código, tiempo y tamaño, y el filtro al escribir.
2. **`lemon api run|list|cred` en la consola**, funcionando sin la ventana.
3. **La vista previa de los verbos destructivos**, y escribir el nombre del
   entorno contra producción.
4. Las secciones de configuración: juegos de cabeceras y entornos.
5. El cruce con la fase D2 al mandar una respuesta al portapapeles.

### Medido

| | |
|---|---|
| pruebas unitarias | **556 verdes, 0 rojas** |
| casos de interfaz | **34**, 0 con fallo |

## Los cinco casos de «Rendimiento UI», como regresión

Venían de una tabla de pruebas escrita a mano, y son los cinco recorridos que
hace alguien que usa Lemon. Están en `pruebas/ui`, del 35 al 39, y corren con
todos los demás.

| caso | qué comprueba | tarda |
|---|---|---|
| 35 | escribir más de cinco letras y contestar dentro del tope | 54 ms |
| 36 | marcar favorito desde detalles, ponerle alias, cerrar | 89 ms |
| 37 | y buscarlo **por su alias** | 106 ms |
| 38 | verlo al abrir con el atajo global | 91 ms |
| 39 | las seis pestañas de configuración, y que lo tocado se guarde | 128 ms |

### Lo que hizo falta, y por qué

**`search-under: <ms>`**, que mira el número que midió el buscador. Un caso de
rendimiento que solo comprueba que la fila salió no comprueba el rendimiento, y
ese es el fallo que se repite. El verbo exige además que el número sea de una
búsqueda **recién hecha y con algo escrito**: al abrir, Lemon resuelve la
consulta vacía —que es la lista de favoritos— y sin esas dos condiciones un
caso saldría verde sin haber tecleado una letra. Los dos canarios se
comprobaron: mirar el tope sin buscar falla, y mirarlo dos veces con una sola
búsqueda también.

**`hotkey: open|clipboard|capture`**, que pone en la cola el mismo `WM_HOTKEY`
sobre la misma ventana de mensajes que pondría Windows. Pulsar Alt+Espacio de
verdad no se puede en una suite: la combinación llega a quien tenga el foco, y
en una suite eso no se sabe. De ahí para adelante corre el camino de producción
entero. Si el atajo no llegó a registrarse, el verbo falla en vez de callarse.

**`order: <orden> [args]`**, que pasa una orden por la puerta de la consola.
Poner un alias en la ventana abre un diálogo modal, y un diálogo modal dentro
de la suite la deja esperando para siempre. No es un atajo por debajo: es la
otra mitad del producto, y `lemon fav alias` le niega el alias a lo que no es
favorito —que es justo lo que hace que el caso 36 compruebe que la estrella
guardó de verdad y no solo se pintó—.

**El selector `window`**, porque cerrar Lemon **es** un paso: Escape la esconde,
y un caso que solo mirara la lista no distinguiría «se cerró» de «sigue
abierta».

**Los interruptores y los segmentados, legibles**: `switch-<clave> is "on"`. Sin
eso solo se podía comprobar que un interruptor se ve, que es justo lo que no
importa.

### Y las rutas, en un solo sitio

`%TEMP%` y compañía se resuelven una vez, antes de repartir el verbo, y se añade
`%CASOS%`: la carpeta que hay junto al archivo del caso. Un caso no puede
escribir la ruta del temporal de este equipo, y tampoco tiene que saberla. De
paso desaparecieron dos copias de ese mismo bucle.

## Tres fallos de verdad que salieron por el camino

**Sembrar dos carpetas borraba la primera.** El contador de `ref` volvía a
empezar en 1000 en cada siembra, y la tabla tiene un `UNIQUE(volumen, ref)`: la
segunda carpeta **reemplazaba** a la primera fila por fila, sin error ninguno.
Es el mismo fallo que se llevó media fase C por delante. Ahora el contador no se
reinicia.

**Cambiar el idioma dejaba a Lemon sin configuración.** `rehacerLaConfiguracion`
tiraba la pantalla vieja y dejaba `m_config` en nulo; `abrirConfiguracion()`
volvía sin hacer nada, y el engranaje **dejaba de abrir hasta reiniciar**, sin
decir nada. Estaba desde que se escribió el rehacer, y no lo cogía nadie porque
ningún caso volvía a entrar en la configuración después de rehacerla. Llegaba
igual con una directiva de empresa, no solo con el idioma.

**Y el que enseña más.** Al rehacer se le quitaba el nombre a la pantalla vieja
para que `findChild` no la devolviera —eso ya estaba—, pero **no a lo que lleva
dentro**. `deleteLater` la deja viva hasta la siguiente vuelta del bucle, y
mientras tanto sus interruptores seguían contestando por su nombre; `findChild`
devuelve el primero que encuentra, que es el de la vieja porque llegó antes. El
caso 39 pulsaba un interruptor de la pantalla que se estaba muriendo y leía su
estado: **verde midiendo un cadáver**. Se descubrió con el canario —dejando
`guardar()` sin hacer nada, el caso seguía verde—, que es exactamente para lo
que está el canario.

## Y con la salida cortada de verdad

Con una consola de administrador ya se pudo correr `sin-internet.ps1`, que crea
tres reglas de cortafuegos —las pruebas, la ventana y la consola—, corre la
suite entera con la salida bloqueada, y las retira al terminar.

Salieron **dos rojas**, y no eran del bloqueo. Las dos del portapapeles:
`loQueSeCopiaLlegaSolo` y `loReservadoNoGeneraNiLinea`. Se aisló la variable
corriendo lo mismo con `-platform offscreen` **sin** bloquear nada, y fallaban
igual: la culpa era de la plataforma, no del cortafuegos.

La plataforma `offscreen` de Qt trae un portapapeles propio, en memoria, que no
avisa de los cambios: `dataChanged` no llega nunca y el vigilante no ve nada.
No es un fallo de Lemon —que siempre corre con sesión— ni de las pruebas: ahí
no hay nada que vigilar. Ahora se dicen y se saltan, con la razón escrita.

**Y el guión cuenta las saltadas.** Decía «570 verdes, 0 rojas» sin mencionar
que dos se habían saltado: un resumen que da por cubierto lo que no se corrió es
peor que uno que falla. Ahora dice cuántas y cuáles, una por una.

De paso, con administrador corren también las cuatro que pedían elevación —la
tarea de arranque, la tabla maestra del disco, el diario USN y el recurso
administrativo del propio equipo—. Es la primera vez que la suite entera corre
**sin saltarse ni una**.

### Medido

| | |
|---|---|
| pruebas unitarias, con sesión y elevadas | **572 verdes, 0 rojas, 0 saltadas** |
| la suite con la salida cortada | **570 verdes, 0 rojas**, 2 saltadas y dichas |
| casos de interfaz | **39**, 0 con fallo |
| los tres que tienen que fallar | 3, y fallan |

## Y una corrección, que es de las que hay que escribir

Dos pruebas del portapapeles fallaron con la salida cortada. Se aisló la
variable —lo mismo sin bloquear nada— y fallaban igual, así que **no era el
cortafuegos**. Hasta ahí, bien.

Lo que estuvo mal fue la conclusión: se dio por hecho que la culpa era de la
plataforma `offscreen` y se pusieron dos saltos con esa razón escrita. Lo que se
había demostrado era «no es el cortafuegos», no «es `offscreen`». Una prueba de
la fase F escrita después —que usa el mismo vigilante del portapapeles— pasó sin
problemas con `offscreen`, y eso tiró la explicación abajo.

Quitados los dos saltos, la suite pasa entera con `offscreen` y con la salida
cortada: **609 verdes, 0 rojas, 0 saltadas**. La causa más probable era el
proceso del puente de SQL que se quedaba colgado —`terminate()` sobre el hilo
que lee la entrada dejaba el bloqueo tomado—, arreglado después por otro camino:
tres llamadas esperando veinte segundos cada una dejan el bucle de eventos
ocupado un minuto largo, y ahí dentro pasa cualquier cosa.

Se deja escrito porque el fallo tiene nombre y es el mismo de siempre: **un salto
con una razón que no se comprobó es una prueba verde que no prueba nada**, con el
agravante de que la razón escrita hace que nadie vuelva a mirar.

## Fase G — las bases de datos

| | |
|---|---|
| `lemon db add\|list\|rm\|default\|test\|refresh\|schema\|query` | funcionando **sin ventana** |
| `lemon.db.query` y `lemon.db.schema` | permiso `db` **con lista de conexiones** |
| cortar | mata la sesión en el servidor; sin servidor, corta el proceso |
| el esquema | cacheado; **jamás los datos** |
| las tablas | se buscan por nombre de tabla **y de columna** |
| la configuración | pestaña propia, con los dos interruptores en la fila |

**Lo que no se probó y no se da por probado**: `pg_cancel_backend`,
`KILL QUERY` y `KILL` contra un servidor de verdad. Está escrito, está comentado
y pide un PostgreSQL, un MySQL y un SQL Server para comprobarse. Contra SQLite lo
que se prueba es el camino entero menos esa última llamada.

Medido: 3 096 ms sin cortar contra 900 ms cortando; cien mil elementos aplanados
en menos de 500 ms; `lemon-sql.exe` tarda 911 ms en abrir un SQLite local —casi
todo arranque de Qt y carga del controlador—.

## Fase F — las peticiones a APIs

| | |
|---|---|
| `lemon api list\|run\|rm\|env\|cred` | funcionando **sin ventana**, con el código de salida del estado HTTP |
| entornos, juegos de cabeceras, peticiones | N de cada uno, en la configuración |
| cookies y JWT | `@cookie:` y `@jwt:`; el token se pega en el proceso que sale |
| verbos destructivos | preguntan; contra producción hay que **escribir el nombre del entorno** |
| la respuesta | árbol en la lista de siempre, filtrable, con Escape que corta |
| el cruce con D2 | una credencial resuelta **no entra en absoluto** al portapapeles |

Probado contra una API de verdad además del servidor local:
`GET https://puntochevere.com/api/bcv/tasa` contesta 200 en 978 ms y 135 bytes, y
el árbol se ve.

El caso del verbo destructivo **no** está entre los casos de interfaz: pide un
servidor HTTP de verdad y la ventana no puede levantar uno —`QTcpServer` está en
la lista de lo prohibido, y con razón—. Está en `PruebaApi`, comprobando los
bytes que llegaron al servidor, que es más fuerte que mirar un mensaje.

### Medido

| | |
|---|---|
| pruebas unitarias | **609 verdes, 0 rojas, 0 saltadas** |
| con la salida cortada | **609 verdes, 0 rojas, 0 saltadas** |
| casos de interfaz | **43**, 0 con fallo |
| los tres que tienen que fallar | 3, y fallan |

## Fase N — normalización

No añade capacidades: unifica cómo Lemon habla y cómo se actúa sobre lo que
encuentra.

### Parte 1 — los mensajes con acciones

Un aviso aparece, dice algo y se va solo. Un mensaje con acciones **espera**: un
aviso que se fuera solo con un botón dentro sería un botón que desaparece
mientras alguien lo lee. Los dos son el mismo modo de ventana —misma animación,
misma barra, mismo pie—: no hay pantalla nueva.

Y **una sola puerta**, `Preguntar`. Antes cada sitio levantaba su cuadro: el
panel de detalles, la configuración, las macros, los comandos, los permisos, las
peticiones. Siete sitios con la misma idea escrita siete veces es donde uno se
queda con el botón peligroso elegido de entrada mientras los otros seis se
arreglan.

Lo que pide texto usa **la barra de siempre**. Levantar un cuadro con su propia
caja de texto era, además de un cuadro gris, un segundo sitio donde escribir
dentro del mismo programa.

`ask` y `message` quedan unificados: con opciones son las acciones del mensaje;
sin opciones, una pregunta que se contesta escribiendo.

**Y esto no es un cambio de estilo, es una función que se gana.** Un cuadro
nativo se traga el bucle de eventos: mientras está delante, `lemon test` no puede
dar un paso. Los casos 44, 45 y 46 son la demostración de que ya no, y por eso
salen de `VERIFY-WINDOWS`, que ahora solo pide ojo para el selector de archivos.

`PruebaSinCuadros` vigila que no vuelva a entrar ninguno: recorre el código
entero con las carpetas sacadas del CMake, con su canario, y con las tres
excepciones escritas por su nombre —el selector del sistema, la elevación, y los
dos cuadros que se levantan antes de que exista la ventana—. Cazó un
`QInputDialog` que se había quedado vivo.

### Parte 2 — el menú contextual

Lo mismo que el panel, por otra puerta. **Una sola lista de acciones**
—`LoQueSePuedeHacer`— y dos formas de enseñarla: si cada uno tuviera la suya, se
desincronizarían en dos fases.

Lo nuevo: copiar, cortar, copiar en…, mover a… y pegar aquí.

- **El destino se elige con Lemon**, escribiendo, no con un diálogo de carpetas.
  Y una carpeta que todavía no existe vale: se crea al llevar las cosas.
- **Cortar y copiar usan el portapapeles de archivos de Windows** —`CF_HDROP` y
  `Preferred DropEffect`—, para que pegar funcione en el Explorador y venga de
  él. **Y no entra en Lemon Clipboard**: por ahí pasan contraseñas y la regla 7
  dice que eso no se guarda en disco.
- **Cortar no mueve nada todavía**: mueve el pegar, y se dice en el pie. Un
  «cortar» que ya borró es el fallo del que se habla en internet.
- Varios elementos van en **una sola operación del shell**: una barra de
  progreso, un solo deshacer con Ctrl+Z, y un solo diálogo de permisos si hay
  que elevar.
- Se abre con el clic derecho y **desde el teclado**, con Shift+F10 o la tecla de
  menú. Sobre una fila no elegida la elige primero; sobre varias marcadas no
  cambia la selección.
- Las confirmaciones pesan distinto: **borrar del disco no se deshace y mover
  sí**. La de borrar avisa; la de mover es una revisión —cuántos y adónde—. Si
  todo preguntara igual, nadie leería ninguna.

### Tres fallos que salieron por el camino

**El texto se pintaba dos veces.** El mensaje escribía su texto en la barra *y*
en el panel, y el widget era transparente: se veían a través la lista, las
pestañas y el pie, con el texto encima del de las pestañas. Lo vio quien estaba
mirando la pantalla, no una prueba: las pruebas comprobaban que la respuesta
llegaba, y llegaba.

**Enter lo atendían dos.** La pregunta se quedaba con la respuesta y la búsqueda
de detrás abría lo que estuviera señalado, con lo que Lemon se cerraba a mitad.
Escape tenía el mismo problema. Lo cazó el caso de mover, que mira el disco.

**Y un caso se llevó el archivo que comparten todos.** El de mover movió
`prueba.lemontxt` fuera de la carpeta de casos: verde el suyo, rojos los otros
cinco que lo usan. Ahora un caso que va a mover o a borrar algo **se hace su
propio archivo**, con `write-file`.

### Medido

| | |
|---|---|
| pruebas unitarias | **619 verdes, 0 rojas, 0 saltadas** |
| casos de interfaz | **48**, 0 con fallo |
| los tres que tienen que fallar | 3, y fallan |
| cuadros de Windows dentro de Lemon | **0**, y una prueba que lo vigila |

## Fase R0 — el banco de pruebas, por motor

Esta fase **no optimiza nada**: construye el instrumento con el que se va a
medir, y lo demuestra midiendo lo que ya existe.

Ninguno de los fallos de rendimiento de este proyecto se encontró leyendo
código. Todos salieron midiendo, y uno salió al revés: el generador sintético
decía 15,49 ms donde el disco real daba 30. Un banco que miente da permiso para
optimizar lo que no duele.

### Cómo está hecho

`lemon bench list|run [módulo]|compare [a] [b]`, con `--json`, **funcionando sin
la ventana** para los ocho módulos que no la necesitan: en un agente de
integración continua es donde una regresión se caza el día que entra y no tres
semanas después. Los dos que sí la necesitan —la ventana y los iconos— se
registran al arrancar la ventana, y el banco dice que no están en vez de dar una
cifra que nadie midió.

**Un módulo nuevo entra solo.** Se registra desde su propio archivo: no hay lista
que tocar, y por eso no hay lista que se quede vieja. Hubo que pagar un peaje por
eso —`/WHOLEARCHIVE` sobre `lemon-banco`— porque el enlazador tira todo archivo
que nadie nombre y los módulos se quedaban fuera: `lemon bench list` no decía ni
uno. Está pagado en una biblioteca que **no entra en el instalador**.

**Tiempo, CPU y memoria, las tres.** Hasta ahora solo se medía tiempo, y eso
escondió durante fases enteras que el vigilante gastaba un núcleo entero
mirándose escribir. **Mediana y peor caso, nunca la media**, y cuántas muestras
salió cada cifra: un número sin eso no se puede comparar con el de la semana que
viene.

**Y avisa si el equipo estaba cargado.** Se mira el ruido de fondo antes de
empezar y se marca en el informe: tres de los cuatro fallos previos eran eso y se
perdieron horas decidiendo si eran reales. Ya sirvió en su primera vuelta —dijo
«el equipo estaba al 26 %» mientras compilaba algo al lado—.

### El generador: **ya estaba arreglado**

El encargo decía que hoy no sirve. No es así: se arregló en su momento y se midió
entonces. Contrastado ahora, **se parece al disco de verdad un 84,7 %**, tomando
lo peor de los cinco rasgos y no la media —parecerse en cuatro cosas de cinco no
vale si la quinta es la que decide el coste—. Se movió de `tests/` a `banco/`,
que es donde lo alcanzan los dos.

### El canario, que es lo que hace creer al banco

**Un banco que nunca se ha visto detectar una regresión no ha demostrado que
detecte regresiones.** Hay una prueba que le mete una lentitud a propósito,
comprueba que la caza, que la comparación la señala con su porcentaje, y que al
retirarla las cifras vuelven a su sitio.

Y la que decide si el banco mide o cuenta: **dos vueltas seguidas del mismo
trabajo, dentro del 20 %**, con el umbral escrito.

### La línea base

Medida sobre 700 000 entradas sintéticas, que es donde estaba el equipo de
trabajo con el que se contrastó el generador.

| módulo | qué | mediana | peor | límite |
|---|---|---|---|---|
| bases | conectar y mirar el esquema | 35,31 ms | 35,50 | |
| bases | una consulta que trae 200 filas | 34,95 ms | 35,49 | |
| busqueda | **buscar «e»** | **25,93 ms** | 26,31 | 30 ms |
| busqueda | buscar «gar» | 16,30 ms | 16,90 | 30 ms |
| busqueda | buscar «garita» | 15,30 ms | 15,47 | 30 ms |
| busqueda | buscar «plantilla» | 21,52 ms | 21,81 | 30 ms |
| busqueda | buscar «*.jpg» | 9,83 ms | 10,04 | 30 ms |
| contenido | leer por dentro 1,2 MB | 1,00 ms | 1,59 | |
| generador | parecido con un disco de verdad | 84,73 % | | |
| generador | generar 100 000 rutas | 88,87 ms | 91,67 | |
| generador | generar 400 000 rutas | 372,14 ms | 384,84 | |
| iconos | un icono con la caché llena | 0,00 ms | 0,01 | 2 ms |
| indice | alta en lote de 100 000 | 771,51 ms | 798,74 | |
| indice | tamaño por millón de entradas | 281,50 MB | | |
| macros | arranque del intérprete y una suma | 37,98 ms | 38,83 | |
| patrones | mirar 1 KB | 0,01 ms | 0,01 | |
| patrones | mirar 100 KB | 0,90 ms | 0,91 | |
| patrones | **mirar 10 MB** | **52,39 ms** | 56,04 | 60 ms |
| patrones | mirar 10 MB de un solo carácter | 47,28 ms | | 60 ms |
| puente | arranque de la sesión | 394,96 ms | 400,65 | |
| ventana | pintar un fotograma | 0,24 ms | 0,26 | 16 ms |
| ventana | pintar 40 filas | 1,26 ms | 1,65 | 16 ms |

### Por dónde empezar

Los dos que están rozando su límite, y son los dos que el banco marca solo:

1. **Buscar «e»: 25,93 de 30 ms.** El 86 % del límite, y crece con el número de
   entradas: sobre un disco mayor se pasa. Es la promesa de `Lemon.md` §4 y es lo
   primero.
2. **Mirar 10 MB con todos los patrones: 52,39 de 60 ms.** Corre en cada copia,
   en el proceso de la ventana.
3. **Alta en lote de 100 000: 771 ms.** Sin límite escrito, pero un escaneo
   inicial son millones de entradas y esto es lo que lo multiplica.
4. **Arranque del puente de PowerShell: 395 ms.** Es lo que se espera la primera
   vez que alguien escribe un comando.

### Y una equivocación mía, escrita porque toca

Midiendo los patrones creí ver que una tirada larga de un solo carácter dispara
el escaneo, y lo dije. **Era falso.** Lo que estaba mirando era un proceso que
compilaba al lado; medido de verdad, diez megas de un solo carácter cuestan
47,28 ms, lo mismo que diez megas de prosa. Queda como prueba —ahora hay una que
lo vigila— y como recordatorio de que una cifra sin aislar la variable no es una
cifra.

---

## Fase R — rendimiento

Cada cambio con su comparación, medido con el banco antes y después. Los que no
mejoraron también están aquí, con lo que costó averiguarlo.

### R.1 — los patrones fuera de la ventana

Lo que no existía era la cifra: **cuánto cuesta mirar los patrones según cuántos
patrones haya**. Medido, es lineal y sale a **un milisegundo por patrón y mega**
—6 patrones 5 ms, 11 → 11 ms, 21 → 21 ms, 36 → 38 ms sobre 1 MB de prosa—. Con
los treinta que pone una empresa con DLP y diez megas copiados, son casi cuatro
décimas de ventana congelada **en cada copia**.

No se hizo más rápido: se sacó del hilo de la ventana. No a otro proceso —mandar
lo copiado por una tubería sería darle otra puerta a lo que protegen las reglas 6
y 7—, sino a otro hilo del mismo proceso, y **nada entra en la cola hasta que
vuelve**.

La prueba no mide velocidad, mide que la ventana sigue viva: cuenta los latidos
de un reloj de 5 ms mientras se copian 4 MB con 36 patrones. **Latió 37 veces.**
Con el escaneo dentro no habría latido ninguna.

### R.2 — buscar: los cajones

La idea es de Lemon, no mía, y era la buena. Yo proponía una firma de 64 bits por
fila; los cajones son mejores en lo que importa —**dejan de crecer con el disco**—
y además son exactos.

**Lo que se recorría:** todo. Los nombres viven en un bloque de bytes pegados y
cada tecla lo recorría entero —**14,5 MB con 785 665 entradas**, escribieras lo
que escribieras— porque el ancla era una sola letra, y una letra no descarta: la
`g` de `garita` está en medio disco.

**Cuántos hacían falta**, contado sobre el disco de mentira:

| se escribe | casan | de 785 665 |
|---|---|---|
| `e` | 607 370 | 77,3 % |
| `gar` | 31 446 | 4,0 % |
| `garita` | 31 446 | 4,0 % |
| `plantilla` | 31 479 | 4,0 % |

`gar` y `garita` casan lo mismo y costaban lo mismo: el gasto no lo mandaba
cuántos casan, lo mandaba el recorrido.

**Lo que ocupan los cajones**, contado antes de escribir una línea:

| cajones de | distintos | apuntes | en crudo | el más lleno |
|---|---|---|---|---|
| 2 letras | 509 | 13,3 M | 50,8 MB | `.p` → 31,8 % |
| 3 letras | 2 867 | 12,8 M | 49,0 MB | `.js` → 21,4 % |
| 4 letras | 18 255 | 12,1 M | 46,1 MB | `.pyc` → 7,4 % |

**Un solo tamaño, de tres letras.** Los tres juntos son 145 MB y el cuarto casi
no aporta: dentro de un cajón de 31 000 filas, comprobar el resto de lo escrito
es gratis. Y el cajón no es «empieza por» sino «lleva dentro» —Lemon busca por
dentro, y un cajón por prefijo no encontraría `la-garita.txt` al escribir `gar`:
eso no sería optimizar, sería cambiar el producto—.

Los números de fila van **en diferencia y en varint**: dentro de un cajón las
filas suben y la diferencia casi siempre cabe en un byte.

**El diagnóstico se corrigió a la mitad.** Con los nombres arreglados, `garita`
bajó solo de 14,64 a 11,15 ms. Desactivando el paso por ruta se vio que **el 73 %
de lo que quedaba estaba ahí**. Primero se probó un índice de carpeta a sus filas
—el recorrido de las 785 000 filas— y **no sirvió**: apenas 0,4 ms, porque el
gasto no era ese bucle sino recorrer el bloque de carpetas. Se revirtió entero.
Lo que sí sirvió fue el mismo cajón aplicado al bloque de carpetas.

| | antes | después | |
|---|---|---|---|
| buscar «e» | 23,79 ms | 24,31 ms | **+2 %** |
| buscar «gar» | 14,60 ms | 3,79 ms | **−74 %** |
| buscar «garita» | 14,64 ms | 4,05 ms | **−72 %** |
| buscar «plantilla» | 19,96 ms | 4,13 ms | **−79 %** |
| buscar «*.jpg» | 8,85 ms | 9,38 ms | +6 % (otro camino, sin tocar) |
| memoria del proceso | 646 MB | 688 MB | **+42 MB** |

**Lo que no se arregló, dicho claro:** de una y dos letras no hay trozo de tres,
así que `e` no tiene cajón y sigue recorriendo el bloque entero. Y va **un 2 %
peor** que antes, que es lo que cuestan los 42 MB de más en la caché. Es la cifra
que roza el límite —24,31 de 30 ms— y sigue creciendo con el disco.

El canario está comprobado: rompiendo los cajones a propósito —saltándose una
fila de cada dos— caen **15 pruebas** en `PruebaBuscador`, `PruebaLista` y
`PruebaEscrituras`. El verde mira ahí de verdad.

### R.3 — el alta en lote

`idx_entradas_ext` indexaba `extension` y **ninguna consulta lo usaba**. Se quitó.

| | antes (carga 2,1 %) | después (carga 2,0 %) | |
|---|---|---|---|
| alta en lote de 100 000 | 771,51 ms | 647,57 ms | **−16,1 %** |
| tamaño por millón | 281,50 MB | 267,97 MB | **−4,8 %** |

**Y la lección del ruido, con nombre y apellido.** Este cambio se midió tres
veces con el equipo al 42–53 % y dio 965, 971 y 1132 ms: tres cifras que no
significaban nada. El detector de ruido del banco lo cazó él solo. La carga era
un juego abierto. Las dos columnas de arriba están medidas con la misma carga,
que es la única forma de que la resta valga.

### R.2 (segunda parte) — los comodines y el corte en los cuarenta

**Los comodines, por el mismo cajón.** Un nombre que encaje con `*.exe` tiene que
llevar `.exe` dentro, así que el cajón de ese trozo sirve igual. Entre comodín y
comodín hay trozos literales y **todos** tienen que estar; se coge el cajón del
más selectivo. El cajón trae de más, nunca de menos, y `encaja` sigue decidiendo:
por eso el recuento y el peso de la cabecera —que hablan de todas, no de las que
caben— siguen saliendo exactos.

**El corte en los cuarenta, sin mentir en el pie.** Buscar una letra casa con tres
de cada cuatro archivos y se enseñan cuarenta. Lo caro de un candidato es medirle
la ruta, pero **lo que puede llegar a valer se sabe antes**: la clase manda de
largo —1000, 800, 600— y el resto no pasa de cuarenta puntos. Si ni con el mejor
resto imaginable alcanza al peor de los guardados, no entra y no se le mide nada.

No se para del todo a propósito: **el pie dice cuántas hay en total**, no cuántas
caben, así que lo descartado se cuenta igual. Lo que sale en pantalla es
exactamente lo mismo que antes; esto no elige distinto.

| | antes | después | |
|---|---|---|---|
| buscar «e» | 23,79 ms | **19,69 ms** | **−17 %**, y deja de rozar el límite |
| buscar «gar» | 14,60 ms | ~4,3 ms | ~−70 % |
| buscar «garita» | 14,64 ms | ~4,1 ms | ~−72 % |
| buscar «plantilla» | 19,96 ms | ~5,1 ms | ~−74 % |
| buscar «*.jpg» | 8,85 ms | **1,7 ms** | **−81 %** |

**Y un límite del banco, dicho porque toca.** Las cuatro primeras cifras bajaron
tanto que ahora oscilan entre 2,5 y 5,5 ms de una vuelta a otra: **a esa magnitud
este banco ya no distingue**, y por eso van con «~». La única de las cinco que
sale estable en cuatro vueltas seguidas es «e» —19,48 / 19,74 / 19,78 / 19,69—.
Medir mejor lo que ya baja de cinco milisegundos es trabajo del banco, no de la
búsqueda.

**Los canarios, comprobados uno a uno.** Rompiendo el cajón de comodines caen 20
pruebas de `PruebaComodines`, incluida la que contrasta contra el `GLOB` de
SQLite. Rompiendo el recuento del corte caían solo las de modo patrón: **la
búsqueda normal no tenía quien la vigilara**, porque con el corpus pequeño de las
pruebas el montículo nunca se llena y esa rama no llegaba a correr. Se añadió
`cuentaBienCuandoNoCabenTodos`, con seiscientas entradas a mano, y se comprobó que
se pone roja cuando debe.

### R.4 — el arranque del puente de PowerShell

La pregunta de la fase no era hacerlo más rápido, era si se puede pagar mientras
Lemon no hace nada. Para contestarla hacía falta partir los 395 ms en dos, y al
partirlos aparecieron **tres** cifras, no dos:

| | |
|---|---|
| arranque hasta «listo» | **285,17 ms** |
| un comando con la sesión en pie | **267,50 ms** |
| **el segundo comando** | **2,71 ms** |
| lo que ocupa en reposo | **68,29 MB** |

Un comando cuesta 2,71 ms. Los **553 ms** que pagaba quien escribía el primero
no eran ejecutar: eran **estrenar** —el arranque de .NET, y luego la primera
compilación dentro del intérprete—. Y estrenar sí se puede pagar antes.

**Dónde se paga: mientras se escribe.** No al arrancar Lemon, que le cobraría 68
MB a todo el mundo incluidos los que nunca escriben un comando. En cuanto aparece
el prefijo `>` ya se sabe a qué se viene, y entre el prefijo y el Enter hay
segundos en los que Lemon no hace nada: ahí cabe de sobra.

El comando de estreno es `$null` —ni escribe, ni lee, ni cambia de carpeta— y
**no sale por ningún lado**: ni a la ventana, ni al historial, ni al registro de
la empresa. Nadie lo pidió, así que nadie tiene que verlo. Tampoco ocupa el sitio
de un comando de verdad: si mientras se estrena llega uno, el puente los hace en
orden y el de verdad sale el segundo, que es el barato.

**Dos cosas que salieron por el camino y no eran de esta fase:**

*El banco le hablaba al puente en un idioma que el puente no entiende.* Mandaba
`{"do":"run","command":"1+1"}` y el puente espera `{"orden":"ejecutar",...}`, así
que esa línea se ignoraba: los 395 ms eran arranque y salida, nunca un comando.
La cifra no era falsa —medía lo que decía medir— pero no servía para lo que hacía
falta ahora.

*Y una prueba encontró un fallo de diseño mío.* `estrenada()` devolvía cierto en
cuanto se **mandaba** el estreno, no cuando terminaba, así que la prueba cronometró
el estreno más el comando y dio 266 ms. El fallo era de la firma, no de la
prueba: entre «mandado» y «hecho» están justo los 267 ms que esto existe para
adelantar. Ahora dice «hecho».

**Y una regresión mía, de ayer, cazada al hacer la línea base.** Al hacer que
`lemon bench` conteste en el proceso de consola —para no levantar un Lemon que
indexa el disco de verdad— los módulos que pintan, `ventana` e `iconos`, dejaron
de correr **y nadie avisaba**: la línea base salía sin ellos. Ahora solo se
contesta en la consola cuando se nombra un módulo que la consola tiene; sin
nombrar va por la tubería, que es el único sitio donde están todos.

### La línea base al cerrar la fase R

Sobre 700 000 entradas sintéticas, equipo al 2,5 %. El módulo `busqueda` sale de
la vuelta que mide también el cuarto de disco; el resto, de la vuelta completa.

| módulo | qué | mediana | peor | límite |
|---|---|---|---|---|
| bases | conectar y mirar el esquema | 32,65 ms | 33,85 | |
| bases | una consulta que trae 200 filas | 31,10 ms | 32,60 | |
| busqueda | buscar «e» sobre 700 000 | 19,75 ms | 20,19 | 30 ms |
| busqueda | buscar «gar» sobre 700 000 | 3,09 ms | 3,73 | 30 ms |
| busqueda | buscar «garita» sobre 700 000 | 3,14 ms | 3,76 | 30 ms |
| busqueda | buscar «plantilla» sobre 700 000 | 2,95 ms | 4,65 | 30 ms |
| busqueda | buscar «*.jpg» sobre 700 000 | 1,50 ms | 1,67 | 30 ms |
| busqueda | buscar «e» sobre 175 000 | 5,90 ms | 5,99 | 30 ms |
| busqueda | buscar «garita» sobre 175 000 | 1,54 ms | 1,56 | 30 ms |
| contenido | leer por dentro 1,2 MB | 0,91 ms | 0,96 | |
| generador | parecido con un disco de verdad | 84,73 % | | |
| generador | generar 100 000 rutas | 81,95 ms | 82,44 | |
| generador | generar 400 000 rutas | 348,35 ms | 352,43 | |
| iconos | un icono con la caché llena | 0,00 ms | 0,00 | 2 ms |
| indice | alta en lote de 100 000 | 623,07 ms | 634,39 | |
| indice | tamaño por millón de entradas | 267,97 MB | | |
| macros | arranque del intérprete y una suma | 26,64 ms | 27,67 | |
| patrones | mirar 1 KB | 0,01 ms | 0,01 | |
| patrones | mirar 100 KB | 0,45 ms | 0,46 | |
| patrones | **mirar 10 MB** | **49,43 ms** | 50,86 | 60 ms |
| patrones | mirar 10 MB de un solo carácter | 47,62 ms | | 60 ms |
| patrones | 1 MB con 1 patrón de política | 5,40 ms | 5,66 | |
| patrones | 1 MB con 5 patrones de política | 9,00 ms | 9,16 | |
| patrones | 1 MB con 15 patrones de política | 17,06 ms | 18,05 | |
| patrones | **1 MB con 30 patrones de política** | **28,93 ms** | 29,20 | |
| puente | arranque hasta listo | 311,82 ms | 323,14 | |
| puente | un comando con la sesión en pie | 282,19 ms | 297,53 | |
| puente | **el segundo comando** | **2,83 ms** | 2,97 | |
| puente | lo que ocupa en reposo | 68,69 MB | | |
| ventana | pintar un fotograma | 0,21 ms | 0,22 | 16 ms |
| ventana | pintar 40 filas | 1,15 ms | 1,17 | 16 ms |

### Las tres cifras

**Cuánto bajó cada uno de los cuatro.**

| | antes | ahora | |
|---|---|---|---|
| buscar `garita` | 14,64 ms | 3,14 ms | **−79 %** |
| buscar `*.jpg` | 8,85 ms | 1,50 ms | **−83 %** |
| buscar `e` | 23,79 ms | 19,75 ms | −17 % |
| alta en lote de 100 000 | 771,51 ms | 623,07 ms | **−19 %** |
| el primer comando de PowerShell | ~553 ms | ~3 ms | se paga al escribir |
| mirar los patrones | 52,39 ms | 49,43 ms | −6 %, pero **fuera de la ventana** |

Los patrones no se hicieron más rápidos y no era el objetivo: se sacaron del hilo
de la ventana. La cifra que importa ahí es que la ventana **latió 37 veces**
mientras miraba 4 MB con 36 patrones; antes no habría latido ninguna.

**Cómo crece buscar con las entradas.** Medido a dos tamaños, no supuesto:

| | 175 000 | 700 000 | crece |
|---|---|---|---|
| `garita` | 1,54 ms | 3,14 ms | **2,0×** con 4× de disco |
| `e` | 5,90 ms | 19,75 ms | **3,35×** con 4× de disco |

**Y aquí hay que corregir algo que dije por el camino.** Escribí que con los
cajones buscar «deja de crecer con el disco». **Es falso, y la medida lo dice.**
Lo que cambió es *con qué* crece: antes con el disco entero —14,5 MB recorridos
por tecla, casara lo que casara—, ahora con lo que de verdad casa, que es el 4 %,
más un suelo fijo de aproximadamente un milisegundo. Sigue siendo lineal; la
pendiente es unas veinticinco veces menor.

Estirando esas dos rectas —dos puntos son dos puntos, no una ley—: `garita`
llegaría a los 30 ms alrededor de los **9,5 millones** de entradas, y `e`
alrededor de **1,1 millones**. Con una sola letra no hay trozo de tres y no hay
cajón: ese sigue siendo el caso descubierto, y es el primero de la lista para
cuando se vuelva por aquí.

**Qué cuesta evaluar los patrones con treinta.** 28,93 ms por mega, y crece en
línea recta con cuántos haya: 1 patrón 5,40 ms, 5 → 9,00, 15 → 17,06, 30 → 28,93.
Con los diez megas del tope y treinta patrones de empresa son casi tres décimas
de segundo por copia — que es exactamente por lo que ya no corre en la ventana.

### El fallo que creí abierto, y lo que resultó ser

Apunté que `lemon bench run` sin nombrar módulo **se quedaba colgado**: el informe
se escribía y la respuesta no volvía. Al ir a arreglarlo, **no se reprodujo**:
36 segundos y las 31 medidas, con `ventana` e `iconos` dentro.

Eran dos cosas distintas, y ninguna era la que dije.

**Una es mía y de mi consola, no del producto.** Los `bench list` que se colgaban
los lancé con `Select-Object -First 4` delante, que corta la tubería de PowerShell
y deja el proceso vivo. Medía mi comando, no Lemon.

**Y la otra es real, pero no es la tubería.** Aquellas vueltas levantaron un Lemon
que tenía que **construir su índice desde cero** —394 MB—, y mientras rehace el
buscador no atiende: el propio código ya lo decía, «rehacerla entera cuesta un par
de segundos», y por eso lo aplaza cuando la ventana está abierta. La consola
esperaba **diez minutos sin decir nada** porque en `preguntarALemon` se calculaba
una espera de treinta segundos para las órdenes cortas y luego **no se usaba**: el
`waitForReadyRead` tenía los diez minutos puestos a mano. Ahora se usa la que se
calcula, y el banco entra en la lista de las que pueden tardar de verdad.

### Y lo que encontré buscando eso: lo que no había medido

Los cajones **se construyen al cargar**, y eso no estaba en ninguna cifra. Buscar
más rápido a cambio de tardar más en abrir no es una mejora: es el gasto mudado
de sitio, y sin medirlo no se ve.

| cargar el buscador, 700 000 entradas | |
|---|---|
| sin cajones | 1 357,63 ms |
| con cajones | **1 809,20 ms** |
| | **+451,57 ms (+33 %)** |

Es una mudanza que sale a cuenta —cargar pasa una vez, buscar pasa en cada tecla—
pero **no es gratis y no estaba dicha**. Y pesa más de lo que parece: esa recarga
no ocurre solo al abrir, sino cada vez que el escaneo trae cambios, y corre en el
hilo de la ventana. Queda como la primera de la lista de rendimiento, con una cura
clara: construirlos en otro hilo y ponerlos cuando estén, que mientras tanto
buscar usa el recorrido de siempre y contesta igual, solo que más despacio.

