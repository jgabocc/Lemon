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
