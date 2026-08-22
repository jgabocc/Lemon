# Lemon — Fase T1: automatizar la interfaz

Lee `Lemon.md` (manda), `ESTADO.md`, `PROGRESS.md` y `VERIFY-WINDOWS.md`.

## Por qué
Hay 383 pruebas y ninguna toca la ventana. Todo lo de la interfaz —que
Ctrl+Enter abra el selector, que las flechas salten las cabeceras, que el
pie diga lo que hará Enter— se comprueba a mano o no se comprueba. Y ya se
coló un fallo de ese tipo: las asociaciones se guardaban, se veían guardadas
en el panel, y al pulsar Enter no las miraba nadie. Las pruebas de
`lemon-core` estaban verdes todo el tiempo.

## Cómo, y esto es lo que decide si sirve
**Los eventos se inyectan en los widgets de Qt, no se mueve el ratón del
sistema.** Nada de `SendInput` ni de mover el cursor de verdad: eso falla si
alguien toca el ratón, no corre sin escritorio interactivo, no permite dos
pruebas a la vez y es lento. `QTest::mouseClick`, `keyClick`, `wheelEvent`
sobre el widget concreto son deterministas y corren en un agente de
integración continua.

**Qué se puede automatizar y qué no.** Esto prueba tu lógica, no que Windows
entregue el clic donde crees. Quedan fuera y siguen siendo `VERIFY-WINDOWS.md`
a mano: la animación de apertura y su fluidez, el atajo global, la densidad
por monitor, el menú del clic derecho del Explorador y el instalador.
**Escríbelo en el documento de la herramienta**, para que nadie dé por
cubierto lo que no lo está.

## La superficie
Verbos nuevos en la tubería, bajo un espacio propio (`ui.*`), y su reflejo
en la consola. Mínimo:

    click <selector> [--double] [--ctrl] [--shift]
    key <tecla>                       Enter, Escape, Down, Ctrl+Enter…
    type <texto>
    scroll <selector> <delta>
    wait <selector> [--timeout ms]    espera a que exista y esté visible
    read <selector>                   texto, estado, si está elegido
    screenshot [--out archivo]        de la ventana de Lemon, no del escritorio
    state                             el modo actual y lo que hay en la lista

**El selector es lo más importante de esta fase.** No uses coordenadas ni
posiciones de fila: una prueba que dice «la tercera fila» se rompe cuando
cambia el orden, y el orden depende de lo que usas. Usa **nombres de objeto
estables** puestos en el código (`objectName`) más un camino: `lista/fila[
nombre="notas.txt"]`, `pie`, `pestañas/favoritos`. Si un widget que hace
falta no tiene nombre, ponle uno; es parte de la fase.

Y una regla: **si un selector no encuentra nada, la prueba falla**. Nunca
pasa de largo en silencio.

## Esperar sin dormir
Nada de `sleep`. Todo lo que tarda —la apertura, el panel de detalles, una
búsqueda, el índice— tiene un estado observable, y `wait` espera a ese
estado con un tope. Una prueba con esperas fijas es una prueba que falla
en la máquina de otro.

## Los casos
Un caso es un archivo de texto con pasos, no código C++: así lo escribe
quien prueba y no solo quien compila.

    nombre: Ctrl+Enter abre el selector de destinos
    pasos:
      - key: Alt+Space
      - type: "notas.txt"
      - wait: lista/fila[nombre="notas.txt"]
      - click: lista/fila[nombre="notas.txt"]
      - key: Ctrl+Enter
      - wait: destinos
      - assert: pie contiene "abre"

Formato a tu elección mientras sea texto plano y se lea sin manual.

`lemon test run <archivo|carpeta>`, `lemon test list`, con `--json`. Como
`api` y `db`, **tiene que funcionar sin la ventana ya abierta**: la levanta
él si hace falta.

## Aislamiento
Una prueba no puede ensuciar el Lemon de quien la corre.

- Modo de prueba con su propia carpeta de datos y su propia configuración,
  elegida por bandera. Nunca toca `%ProgramData%\Lemon` de verdad.
- Los archivos sobre los que se actúa se crean para la ocasión y se borran.
- Al terminar, el estado vuelve a como estaba: sin texto, sin selección,
  pestaña Todo.

## Pruebas de la propia herramienta
- Un selector que no existe hace fallar el caso, con el nombre en el error.
- `wait` con su tope agotado falla y dice qué esperaba.
- Dos casos seguidos: el segundo empieza limpio.
- Correr la suite entera con el ratón moviéndose por encima: mismo resultado.

## Y lo primero que hay que escribir con ella
Los cinco modos de la ventana, y en particular lo de la Fase A: que la regla
guardada de verdad se respeta al pulsar Enter. Ese fallo tiene que quedar
imposible de repetir.