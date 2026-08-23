# Lemon — Fase N: normalización

Va después de la G y **antes de la de rendimiento**. No añade capacidades
nuevas: unifica cómo Lemon habla y cómo se actúa sobre lo que encuentra. Es
la fase que hace cumplir la regla 4 de verdad.

Manda `Lemon.md`. Lee también `ESTADO.md` §2 y la fase 6 (detalles y
acciones), que es la que esta fase amplía.

---

# Parte 1 — Lemon Messages con acciones

Hoy el mensaje es una frase en la barra que se va sola al segundo. Sirve
para «se copió la ruta» o para lo que cuenta una macro asíncrona. Lo que
falta es que pueda **pedir algo**, y que con eso desaparezca hasta el último
diálogo de Windows dentro de Lemon.

## Los dos tipos, y por qué no son el mismo

- **Aviso** — lo de hoy. Aparece, dice algo, se va. No roba el foco, no pide
  nada, no se puede fallar al ignorarlo.
- **Mensaje con acciones** — botones, y **no se va solo**. Espera. Esa es la
  diferencia de fondo: un aviso que se va solo con un botón dentro es un
  botón que desaparece mientras alguien lo lee.

Los dos son el mismo modo de ventana que ya existe, con la misma animación,
la misma barra y el mismo pie. **No hay pantalla nueva** — esa regla no se
ha roto en catorce fases y no se rompe aquí.

## Cómo se comporta el que tiene acciones

- **Teclado primero.** Flechas o Tab entre botones, Enter confirma el
  elegido, Escape es siempre la salida segura. El foco vive en el campo de
  texto; que lo reciba el mensaje mientras está delante y lo devuelva al
  irse.
- **El botón elegido de entrada es el que no hace daño**, como en el borrado
  definitivo de la fase 6.
- **Clic fuera cierra Lemon y no hace nada.** Hoy cerrar descarta la sesión;
  aquí eso significa que la acción **no** se ejecuta. Un destructivo nunca
  se dispara por un clic mal dado ni por perder el foco.
- **Con la ventana cerrada, no hay mensaje con acciones.** No la abre —
  regla 4. Lo que pida confirmación sin ventana delante se rechaza, igual
  que se decidió para `ask` en la 2.2: mismo criterio, escrito una sola vez.
- **Cola.** Si coinciden dos, el que tiene acciones manda y el aviso espera o
  se descarta. Nunca se pisan, y nunca se apila una torre de confirmaciones.
- **Se puede descartar** siempre, y descartar equivale a no hacer nada.

## Lo que hay que sustituir

Recorre el código y **cambia todos los diálogos de Windows por esto**: la
papelera, el borrado definitivo, lo que avise la sesión de comandos, lo que
avise una macro, los errores de una acción de archivo. No quedan cuadros
grises con el icono de Windows dentro de Lemon.

**Y esto no es un cambio de estilo, es una función que se gana:** hoy `ask`
con la ventana delante no se puede automatizar porque un modal se traga el
bucle de eventos. Sin modales, se automatiza. **Escribe ese caso en
`lemon test`** y quítalo de `VERIFY-WINDOWS.md`.

## Lo que se queda nativo, y por qué

«Nada nativo» tiene un límite y conviene escribirlo para que no parezca un
descuido:

- **El selector de archivos y de carpetas del sistema** (`pick_file`, elegir
  un programa del disco en la fase A). Reemplazarlo es escribir un
  explorador de archivos entero, y el del sistema conoce bibliotecas, redes
  y accesos recientes.
- **La elevación de permisos y el instalador.** Los pinta Windows.

Todo lo demás cae. Déjalo dicho en `Lemon.md`.

## Para las macros

`message` gana acciones: la macro las declara y recibe cuál se eligió, o
nada si se descartó. Es lo mismo que `ask` con otra forma — mira si conviene
que sean uno solo en vez de dos verbos que hacen casi lo mismo, y si lo
unificas, enmienda `MACROS.md` §5.

---

# Parte 2 — El menú contextual

Todo lo que se puede hacer desde el panel de detalles se puede hacer con el
clic derecho. Es lo mismo por otra puerta, para quien va rápido — igual que
la consola es la ventana por otra puerta.

**Una sola lista de acciones en el código**, y dos formas de enseñarla. Si el
menú y el panel tienen cada uno su lista, se desincronizan en dos fases.

## Las que ya existen

Abrir · Abrir con (los destinos de la fase A) · Ver la carpeta que lo
contiene · Copiar la ruta · Favorito · Enviar a la papelera · Eliminar del
disco.

## Las que faltan, en los dos sitios

**Copiar** · **Cortar** · **Copiar en…** · **Mover a…** · **Pegar aquí**

Cuatro cosas que decidir bien:

**El destino se elige con Lemon, no con un diálogo de carpetas.** «Mover a…»
abre la barra en modo destino: escribes y salen tus carpetas, del índice que
ya existe, ordenadas por las que más usas. Es lo que Lemon sabe hacer mejor
que nadie y evita el último diálogo nativo que quedaría.

**Cortar y copiar usan el portapapeles de archivos de Windows**, para que
pegar funcione en el Explorador y venga de él. Eso es interoperar, y es lo
que la gente espera. **Pero no entra en Lemon Clipboard**: por ahí pasan
contraseñas y la regla 7 dice que no se guarda en disco. Un archivo cortado
es una operación pendiente, no algo copiado. Escríbelo.

**Cortar no mueve nada todavía.** Mueve el pegar. Que quede claro en el pie,
porque un «cortar» que ya borró es el fallo del que se habla en internet.

**Van por el shell de Windows**, como `move` y `copy_file` de la 2.2: choques
de nombre con `FOF_RENAMEONCOLLISION`, permisos, discos distintos, y deshacer
con Ctrl+Z desde el Explorador.

## Selección múltiple

Ctrl y clic ya marca varias cosas desde la fase A. El menú actúa sobre todo
lo marcado, en una sola operación del shell, no una por archivo. El texto lo
dice: «Mover 12 elementos a…».

## Confirmaciones

Las destructivas confirman con un mensaje con acciones: borrar, papelera,
mover y pegar.

Con una diferencia que hay que respetar, porque si todo pregunta igual nadie
lee ninguna: **borrar del disco no se deshace y mover sí** (el shell lo
deshace con Ctrl+Z). La de borrar avisa de que no hay vuelta atrás; la de
mover es una revisión —cuántos elementos y adónde— y se confirma con Enter.
Misma pieza, distinto peso.

## Cómo se abre

Clic derecho sobre una fila. Y **desde el teclado**, con la tecla de menú
contextual o Shift+F10, porque Lemon se usa sin soltar las manos y el foco
vive en el campo de texto.

Sobre una fila no elegida, el clic derecho la elige primero. Sobre varias
marcadas, no cambia la selección.

## Y que no parezca de Windows

Con la paleta y las tipografías de Lemon, sus medidas y su animación. Un
`QMenu` con el estilo por defecto canta a diálogo del sistema, que es
justamente lo que esta fase viene a quitar.

---

# Pruebas

- **Casos de `lemon test`** para todo: cada acción desde el menú y desde el
  panel dando el mismo resultado; el menú abierto con teclado; la
  confirmación con el botón seguro elegido de entrada; y `ask` automatizado
  ahora que no hay modal.
- **Que no quede ni un diálogo nativo**: una prueba que recorra el código
  buscando lo que los levanta. Y hazla como el barrido de red — que las
  carpetas salgan del CMake, no de una lista escrita a mano, porque una
  lista se queda vieja en cuanto alguien añade un archivo. Con su canario.
- Cortar, pegar en el Explorador, y al revés.
- Mover 12 elementos con un nombre repetido en el destino: no se pierde
  ninguno.
- Clic fuera con una confirmación de borrado delante: **no se borra nada**.
- Confirmación pedida con la ventana cerrada: no la abre, y la acción se
  rechaza.
- Y la pregunta obligatoria por prueba nueva, con canario donde no sea
  evidente.

# Al terminar

Los textos nuevos al catálogo, los dos idiomas o no compila. `Lemon.md` con
lo que se queda nativo y con el comportamiento del mensaje con acciones,
`MACROS.md` si unificas `ask` y `message`, `PROGRESS.md`, los `ESTADO` y la
wiki.

Dime qué mediste y qué encontraste que este encargo no cubría.



## Para las macros

Todo lo que el mensaje sabe hacer, lo puede pedir una macro. Si la ventana
tiene un botón que una macro no puede poner, la superficie está incompleta.

**La macro declara el mensaje entero**: el texto, las acciones con su
etiqueta, cuál es la segura —la elegida de entrada—, y si el texto se puede
copiar. Recibe cuál se eligió, o nada si se descartó.

    lemon.message({
      text    = "Se van a mover 12 archivos a Documentos",
      actions = { "Mover", "Cancelar" },
      safe    = "Cancelar",
      copyable = true,
    })  -- devuelve la acción elegida, o nil

**Copiar la respuesta.** Una macro que devuelve algo que hace falta después
—un identificador, una ruta, el resultado de una consulta— tiene que poder
ofrecer copiarlo, sin que el usuario lo transcriba de una frase en el pie
que se va sola. Con `copyable`, el mensaje trae esa acción y Enter la
ejecuta.

Y ahí aplica todo lo de siempre: lo copiado entra a Lemon Clipboard, así que
pasa por los patrones y la auditoría de la fase D2, y lo que un gestor de
contraseñas marque como reservado no entra (regla 6).

**Aprobaciones.** Este es el caso que lo justifica: una macro que va a hacer
algo serio se para y lo pregunta con sus propias palabras, en vez de que
Lemon adivine cuándo preguntar. La macro decide qué es serio en su dominio;
Lemon solo sabe qué verbos son destructivos.

Con dos límites que no dependen de la macro:

- **La ventana cerrada no se abre para preguntar** (regla 4). El mensaje con
  acciones devuelve `nil` y la macro decide qué hacer — igual que `ask`, y
  por eso conviene que sean un solo verbo.
- **Los permisos no se conceden así.** Una macro no puede fabricar un mensaje
  que parezca la pantalla de permisos: eso lo pinta Lemon y solo Lemon. El
  aspecto del mensaje lo controla Lemon; la macro pone contenido, no diseño.

**Unifícalos.** Desde que el mensaje tiene botones, `ask` y `message` hacen
casi lo mismo, y dos verbos parecidos en la superficie se pagan cada vez que
alguien la lee. Deja uno, con el otro como alias, y enmienda `MACROS.md` §5.

**Pruebas.** Una macro que pide confirmación con la ventana delante y otra
con la ventana cerrada; `copyable` metiendo lo copiado en el portapapeles y
generando su línea de auditoría sin el contenido; y una macro que intente
poner más acciones de las que caben o etiquetas larguísimas — que degrade
bien y no rompa la barra.


