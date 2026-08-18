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
