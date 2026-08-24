# Fase 2 — Macros

Especificación de la siguiente fase de Lemon, la primera después de las diez del
primer documento. Vale la misma regla: si algo no está aquí, se pregunta antes de
inventarlo.

Este documento describe **qué se va a construir y por qué**. La subfase **2.1
está hecha** —el intérprete en su proceso, encerrado, sin ningún verbo—; de la
2.2 en adelante todavía no hay código.

---

## 1. Qué es

Un lenguaje de macros para que cada quien automatice lo suyo desde Lemon.

Escribes una macro, le pones nombre, y aparece entre tus favoritos. La eliges y se
ejecuta: mueve archivos, abre un proyecto entero, limpia una carpeta, prepara el
equipo para trabajar. Lo que tú quieras, no lo que se nos ocurrió a nosotros.

Lemon ya sabe **encontrar** cosas y **actuar** sobre ellas. Las macros son la tercera
pata: **encadenar** lo que ya sabe hacer, con un poco de lógica en medio.

### El ejemplo que lo explica todo

Los verbos van en inglés —son contrato, §5— y los comentarios en el idioma de
quien escribe, que no lo son.

```lua
-- Ordenar las descargas
-- requires: read, move

local cajones = {
  jpg = "Imágenes", png = "Imágenes", gif = "Imágenes",
  pdf = "Documentos", docx = "Documentos", xlsx = "Documentos",
  zip = "Comprimidos", rar = "Comprimidos", ["7z"] = "Comprimidos",
}

local sueltos = lemon.search("*.*", { folder = lemon.folder("downloads") })
local movidos = 0

for _, cosa in ipairs(sueltos) do
  local cajon = cajones[cosa.extension]
  if cajon then
    lemon.move(cosa.path, lemon.folder("downloads") .. "\\" .. cajon)
    movidos = movidos + 1
  end
  lemon.progress(movidos, #sueltos, "Ordenando " .. cosa.name)
end

lemon.say(movidos .. " archivos guardados en su sitio")
```

Cuarenta segundos de trabajo cada semana, hechos una vez y para siempre.

---

## 2. Reglas que no se negocian

Estas son las mismas de Lemon, aplicadas a un sitio donde importan mucho más: aquí
el usuario escribe código que se ejecuta en su equipo.

1. **Una macro nunca corre dentro de Lemon.** Proceso aparte, como el lector de
   contenido y como la sesión de comandos. Un bucle infinito, una macro que se
   equivoca, una que abre un archivo de dos gigas: nada de eso puede congelar la
   ventana ni tirar Lemon.

2. **Una macro no habla con Windows. Habla con Lemon.** No hay acceso a archivos
   crudo, ni a la red, ni a procesos. Hay una lista de verbos —los mismos que ya
   tiene la línea de órdenes— y fuera de esa lista no hay nada. Lo que Lemon no
   sepa hacer, la macro tampoco.

3. **Cada macro declara qué necesita, y se le pregunta al usuario la primera vez.**
   Como una aplicación del móvil. Una macro que solo lee no puede borrar. Una que
   quiere ejecutar comandos lo dice arriba del todo, en castellano, y hay que
   darle permiso mirándolo.

4. **Nada se instala sin que se vea.** Una macro que llega de fuera se enseña
   entera antes de guardarla, con sus permisos destacados. No hay «confía en mí».

5. **La carpeta de Windows sigue estando fuera.** Y todo lo que ya excluye Lemon.
   Una macro no puede alcanzar lo que el índice no alcanza.

6. **Se puede parar siempre.** Escape corta la macro que esté corriendo, igual que
   corta un comando.

---

## 3. Por qué Lua, y qué cuesta

**Es una dependencia nueva.** La cuarta, después de Qt, SQLite y el puente de .NET.
El primer documento dice que no se añaden dependencias sin justificarlas, así que
aquí va la justificación y también la factura.

### Lo que cuesta

- **32 archivos de C** —sesenta contando cabeceras—, sin sistema de compilación
  propio. Licencia MIT, en `third_party/lua/LICENSE`.
- **215 KB**: eso es lo que ocupa `lemon-macro.exe` entero, Lua dentro.
- Nadie más que Lemon lo ve. El usuario no lee «Lua» en ningún sitio de la
  interfaz, igual que no lee «SQLite» ni «FTS5».

> **Enmienda, 22/08/2026.** Este documento decía «se compilan dentro de `core` y
> ya está». **No es lo que se hizo, y el cambio es a mejor: solo lo enlaza
> `lemon-macro.exe`.**
>
> La ventana no necesita un intérprete —la macro corre en otro proceso— y lo que
> está enlazado se acaba usando: dejar Lua dentro de `lemon-core` es abrir la
> puerta a que algún día alguien evalue una macro en el hilo de la ventana sin que
> nadie se entere. Es el mismo argumento que sacó `Qt6::Network` de `lemon-core`.
>
> Y va más lejos: **`lemon-macro.exe` tampoco enlaza `lemon-core`**. No tiene el
> índice abierto, no sabe dónde vive la configuración, no tiene con qué tocar nada.
> Es lo que hace que «el proceso no tiene manos» (§4) sea cierto en el enlazador y
> no solo en la intención.
>
> Medido: Lua añade **0 bytes** a `lemon.exe`.

### Por qué ese y no otro

**No es porque sea pequeño.** Es porque es el único que se puede **quitar cosas**.

Un intérprete de Lua arranca con la tabla de globales vacía si tú quieres. Le pones
dentro exactamente los verbos que decidas y nada más: no hay `io`, no hay `os`, no
hay `require`. Una macro no puede llegar a donde no la dejamos porque **no existe el
camino**, no porque lo vigilemos.

Las alternativas que se consideraron:

| | por qué no |
|---|---|
| **PowerShell**, que ya está | No se puede limitar. Cualquier macro tendría el equipo entero desde la primera línea, y eso es exactamente lo que no queremos. Además tarda casi un segundo en arrancar. |
| **JavaScript** (QJSEngine, ya viene con Qt) | Cero dependencias nuevas y se sandboxea bien. Pero arrastra todo el motor de Qt Qml, pesa mucho más, y su manejo de errores en tiempo de ejecución es peor para alguien que está aprendiendo. Es la **segunda opción** si Lua se descarta. |
| **Un lenguaje propio** | Meses de trabajo para tener algo peor. Y nadie quiere aprender un lenguaje que solo sirve aquí. |

Lua además tiene una ventaja de la que se habla poco: **se aprende en una tarde**.
Quien no ha programado nunca puede copiar el ejemplo de arriba, cambiar las
extensiones y tener algo suyo funcionando. Ese es el público.

> **Decidido: Lua.** Es una dependencia y la regla dice que se pregunta; se
> preguntó y la respuesta fue que sí. Queda como la cuarta, junto a Qt, SQLite y
> el puente de .NET.

---

## 4. Arquitectura

```
   Lemon (la ventana)                     lemon-macro.exe
   ┌────────────────────┐                 ┌──────────────────────────┐
   │ Favoritos          │                 │  intérprete              │
   │  ★ Ordenar descargas│──── lanza ────▶│   sin io, sin os,        │
   │  ★ Abrir proyecto  │                 │   sin red, sin require   │
   │                    │                 │                          │
   │ Sesión de comandos │◀─── NDJSON ────│  la tabla `lemon`:       │
   │  (salida en vivo,  │     por la      │   buscar, abrir, mover,  │
   │   barras, Escape)  │     tubería     │   copiar, decir…         │
   └────────────────────┘                 └──────────┬───────────────┘
            ▲                                        │
            │                          cada verbo vuelve a preguntar
            └────────────────────────────────────────┘
                     Lemon hace el trabajo. El intérprete solo pide.
```

Tres piezas, y la tercera es la que importa:

**`lemon-macro.exe`** — un proceso más, hermano del indexador y del puente. Recibe
la macro por su entrada, va contando por su salida en NDJSON —las mismas líneas que
ya entiende `VistaComandos`— y se muere cuando termina o cuando lo cortan.

**La tabla `lemon`** — lo único que la macro puede tocar. Cada verbo no *hace* la
cosa: **la pide**. El intérprete manda «quiero mover esto ahí» por la tubería, Lemon
comprueba los permisos, lo hace él, y contesta. El proceso de la macro no tiene
manos.

Esto es lo que hace que el sandbox sea de verdad y no un adorno: aunque alguien
lograra escapar del intérprete, el proceso donde está no tiene con qué hacer daño.
No tiene el índice abierto, no tiene permisos de administrador, no tiene nada.

**El catálogo de permisos** — vive en Lemon, junto a cada macro. Se comprueba en
Lemon, nunca en el intérprete.

---

## 5. La superficie: qué puede pedir una macro

Los mismos verbos que la línea de órdenes, con los mismos nombres. Quien sepa
usar `lemon search` sabe escribir `lemon.search`.

### Esto es contrato

**Los nombres canónicos van en inglés.** Una macro es código que alguien escribe
una vez y que después se copia a otro equipo, se pega en un ticket o se comparte
con un compañero. Una macro escrita en Madrid tiene que correr en Berlín, y eso
no se sostiene si el nombre de un verbo depende del idioma de quien la escribió.
Es exactamente el mismo problema que la consola, y se resuelve igual (`Lemon.md`
§4).

**Los nombres en español quedan como alias permanentes.** No están en desuso:
valen y van a seguir valiendo. Lo que sale en la documentación, en los ejemplos
que vienen puestos y en los mensajes de error es el canónico.

Los **comentarios** de una macro no son contrato: se escriben en el idioma que
sea.

### Buscar y mirar — permiso: **read**

```lua
lemon.search(text, options)   -- devuelve una lista        alias: buscar
lemon.details(path)           -- tamaño, fechas, tipo      alias: detalles
lemon.exists(path)                                         alias: existe
lemon.folder(which)           -- "downloads", "documents", "desktop"…
                                                           alias: carpeta
lemon.favorites()                                          alias: favoritos
```

Los campos de lo que devuelven también: `path`, `name`, `extension`, `size`,
`modified`, `type`, `favorite`. Son las mismas claves que `--json`.

### Actuar — permiso: **open**

```lua
lemon.open(path)                                           alias: abrir
lemon.open_with(path, destination)  -- un destino de Lemon.md §2.6
                                                           alias: abrir_con
lemon.reveal(path)                                         alias: mostrar_en_carpeta
lemon.copy_path(path)                                      alias: copiar_ruta
lemon.copy(text)              -- al portapapeles           alias: copiar
```

### Mover cosas — permiso: **move**

```lua
lemon.move(from, to)                                       alias: mover
lemon.copy_file(from, to)                                  alias: copiar_archivo
lemon.make_folder(path)                                    alias: crear_carpeta
lemon.rename(path, name)                                   alias: renombrar
```

### Tirar cosas — permiso: **trash** (siempre pregunta la primera vez)

```lua
lemon.trash(path)                                          alias: a_la_papelera
```

No hay borrado sin papelera. La línea de órdenes lo tiene con `--yes` porque ahí
hay alguien escribiendo; una macro puede correr sola.

### Hablar con quien la ejecuta

```lua
lemon.say(text)                     -- en el pie de la ventana   alias: decir
lemon.message(text, ms)             -- un mensaje de Lemon       alias: mensaje
lemon.progress(done, total, what)   -- la barra que ya existe    alias: avanzando
lemon.ask(text, options)            -- devuelve lo elegido, o nil
                                                                 alias: preguntar
lemon.pick_file(filter)                                          alias: elegir_archivo
```

**`say` y `message` no son lo mismo, y la diferencia importa.**

`say` deja una línea en el pie. Es para ir contando: «moviendo el tercero de
veinte». Dura hasta que algo más escriba ahí, y una macro que toca archivos hace
que la lista se refresque y el pie se reescriba. Para lo que va pasando está
bien; para el resultado, no.

`message` es **el mensaje de Lemon** (`ESTADO.md` §2): la ventana aparece con su
animación, la barra dice la frase en lugar del hueco de escribir, y se va con la
misma animación al revés. Es para **el resultado**, que es lo que hay que leer.

- El segundo argumento son milisegundos. **`0`, que es lo de fábrica, significa
  que se queda hasta que lo descarten** con una tecla o un clic. Un segundo vale
  para «copiado», que es algo que uno acaba de hacer y ya sabe; no vale para el
  resultado de una macro, que hay que leerlo.
- **Con la ventana cerrada no la abre**, y devuelve `false`. La regla 4 manda: una
  macro que corre mientras haces otra cosa (§11.3) no te trae de vuelta.

### Preguntar con la ventana cerrada

`ask` y `pick_file` **paran la macro esperando respuesta**, y una macro sobrevive
a que se cierre la ventana (§11.3). Una que corre sin ventana y pregunta no puede
quedarse esperando para siempre.

> **Con la ventana cerrada, `ask` y `pick_file` devuelven `nil` en el acto**, que
> es exactamente lo mismo que si se hubiera cerrado el diálogo. No hay un caso
> nuevo que aprender: una macro que maneja «no me contestaron» ya maneja esto.
>
> Abrir la ventana para preguntar sería interrumpir, y eso es la regla 4.

### Favoritos y alias — permiso: **favorites**

```lua
lemon.add_favorite(path, alias)                            alias: anadir_favorito
lemon.remove_favorite(path)                                alias: quitar_favorito
```

### La salida de emergencia — permiso: **run**

```lua
lemon.run("Get-Service | Where-Object Status -eq 'Running'")
                                                           alias: ejecutar
```

Esto es PowerShell, y con esto una macro alcanza todo Windows. Va aparte a
propósito, con su permiso propio, con un aviso distinto al concederlo, y marcado
en la lista de macros con un símbolo que se ve. Es la diferencia entre "esta
macro ordena mis descargas" y "esta macro puede hacer cualquier cosa".

---

## 6. Los permisos

Se declaran arriba de la macro, en un comentario. Sin sintaxis rara:

```lua
-- requires: read, move
```

**Los nombres de los permisos son estables y no son frases.** De esa línea
depende que la macro arranque, así que no puede depender del idioma en que se
escribió. Los ocho:

| permiso | qué abre |
|---|---|
| `read` | buscar y mirar |
| `open` | abrir cosas |
| `move` | mover y copiar archivos |
| `trash` | mandar a la papelera |
| `favorites` | añadir y quitar favoritos |
| `clipboard` | copiar al portapapeles |
| `run` | ejecutar comandos de PowerShell |
| `net` | peticiones a la red (§10; llega en la fase de APIs) |

La palabra `requires:` tiene su alias: `necesita:` vale igual, y los nombres de
los permisos también —`leer`, `abrir`, `mover`, `papelera`, `favoritos`,
`portapapeles`, `ejecutar`, `red`—.

**Lo que se le enseña al usuario sí va traducido**, desde el catálogo de textos
de la fase 0. La pantalla de permisos no dice `read`: dice lo que eso significa.

```
   Ordenar las descargas quiere:

     Ver lo que hay en tu equipo
     Mover y copiar archivos

   [ No, gracias ]              [ Permitir ]
```

Reglas:

- **Lo que no se declara, no se puede.** Llamar a un verbo sin su permiso corta
  la macro con un error que se lee: "Esta macro intentó borrar algo y no tiene
  permiso para eso".
- **Se conceden una vez** y quedan guardados con la macro. Se pueden quitar desde
  la configuración, en su propia pestaña.
- **Cambiar la macro vuelve a preguntar** si cambian los permisos.
- **`run` y `net` nunca se conceden en silencio**, ni siquiera al reeditar.

---

## 7. Dónde viven

Archivos sueltos, uno por macro:

```
%ProgramData%\Lemon\macros\
    ordenar-descargas.lua
    abrir-proyecto.lua
    liberar-espacio.lua
```

En archivos y no en el índice, por tres razones: se editan con cualquier editor, se
copian a otro equipo, y **sobreviven a una reinstalación**.

> **Hecho.** Esto dependía de separar lo que el usuario crea de lo que Lemon
> deriva, porque desinstalar se llevaba la carpeta de datos entera. Ya está:
> `tuyo.db` y las preferencias se quedan, el índice se va. Ver `PROGRESS.md`,
> "Deuda 1".

Los permisos concedidos van en **`tuyo.db`**, junto a los favoritos: son estado
de esta instalación y los concedió una persona mirando, así que no se derivan de
nada y no pueden perderse al rehacer el índice.

---

## 8. Qué se ve

Nada nuevo que aprender. Todo cae en piezas que ya existen.

**En los resultados** — una macro sale como un favorito más, con su nombre y su
icono propio, en **su propio grupo con cabecera y contador**: los grupos están
separados a rajatabla y una macro no es una aplicación, ni una carpeta, ni un
archivo.

> **Decidido (2.4): solo salen las que has marcado con la estrella.**
>
> Estaba abierto si toda macro debía aparecer al buscar. No: escribir «ordenar»
> tiene que seguir devolviendo archivos, y algo que **hace** cosas solo aparece
> ahí si tú lo pusiste. Es además la lectura literal de esta sección —sale como
> un favorito más— y la que no sorprende a nadie.
>
> Las demás no se pierden: se lanzan **por su alias**, desde la pestaña Macros de
> la configuración, o desde la consola. Marcar una macro es decir «esta la uso
> tanto que la quiero a mano», que es exactamente lo que significa la estrella
> para todo lo demás.

**Enter sobre una macro no es Enter sobre un archivo.** Abrir un `.txt` que no
querías es molesto; ejecutar una macro que borra cosas, no. El pie ya dice en todo
momento qué hará Enter, y ahí se resuelve la mitad. La otra mitad:

- Una macro con permiso de **borrar** o con **`run`** se distingue a simple vista
  en la fila, con el mismo símbolo que la marca en la lista de macros.
- Y **pide confirmación antes de ejecutarse**, con el botón que **no** ejecuta
  elegido de entrada, como en el borrado definitivo de la fase 6.
- Una macro sin permisos peligrosos **no pide nada**. Si lo pidiera todo, nadie
  leería ninguna confirmación.

**Mientras corre** — la sesión de comandos, tal cual está: el nombre de la macro
arriba, lo que va diciendo debajo, las barras de `lemon.progress` dibujadas como
barras de verdad, Escape para cortar.

**Al terminar** — lo que la macro diga con `lemon.message` sale como un mensaje de
Lemon y **se queda hasta que lo descartes**. Es lo que hace que el resultado se
pueda leer: el pie lo reescribe el primer refresco de la lista, y una macro que
mueve archivos provoca uno.

**Al escribir** — una macro con alias se lanza escribiendo su alias, como cualquier
favorito.

**En la configuración** — una pestaña nueva, **Macros**, junto a las cinco que ya
hay. La lista, qué permisos tiene cada una, un botón para editarla y otro para
quitarla.

**Al crear una** — un editor sencillo dentro de Lemon: el texto, resaltado como ya
se resaltan los comandos, y un botón de probar que la ejecuta sin guardarla.

**Desde la línea de órdenes** — `lemon macro run <nombre>`, `lemon macro list`,
`lemon macro add <archivo>`. La regla del primer documento sigue en pie: lo que se
puede en la ventana se puede en la consola.

---

## 9. Cómo se reparte el trabajo

Igual que las diez anteriores: cada una compila, corre y se prueba antes de pasar a
la siguiente.

| | qué | acepta cuando |
|---|---|---|
| ~~**2.1**~~ **Hecha** | El intérprete en su proceso, sin ningún verbo. Lee una macro, la ejecuta, cuenta por NDJSON, se deja cortar. | ~~Una macro que solo suma números da su resultado en la ventana. Un bucle infinito se corta con Escape y Lemon no se entera.~~ Los dos, como casos de interfaz. `PROGRESS.md`. |
| ~~**2.2**~~ **Hecha** | Los verbos de leer y de actuar. La tubería de ida y vuelta. | ~~El ejemplo de ordenar las descargas funciona de principio a fin.~~ Como caso de interfaz, con archivos de verdad. `PROGRESS.md`. |
| ~~**2.3**~~ **Hecha** | Los permisos: declararlos, pedirlos, guardarlos, hacerlos cumplir. | ~~Una macro sin permiso de borrar que llama a `trash` se corta con un mensaje que se entiende.~~ Como caso de interfaz. `PROGRESS.md`. |
| ~~**2.4**~~ **Hecha** | Guardarlas, verlas entre los favoritos, lanzarlas con alias. | ~~Se crea una macro, se le pone alias, se escribe el alias y corre.~~ Como caso de interfaz. `PROGRESS.md`. |
| ~~**2.5**~~ **Hecha** | La pestaña de configuración y el editor. | ~~Se crea, se prueba, se edita y se borra una macro sin salir de Lemon.~~ Cuatro casos de interfaz. `PROGRESS.md`. |
| ~~**2.6**~~ **Hecha** | `lemon macro` en la línea de órdenes, con `--json`. | ~~Todo lo de la ventana se puede hacer desde una consola.~~ Y **sin ventana**. `PROGRESS.md`. |
| ~~**2.7**~~ **Hecha** | Cuatro o cinco macros de ejemplo que vienen puestas, apagadas. | ~~Alguien que instala Lemon puede leer una, entenderla y cambiarla.~~ Cinco, en los dos idiomas. `PROGRESS.md`. |
| ~~**2.8**~~ **Hecha** | `run`, la salida a PowerShell. Va la última: es todo el riesgo junto. | ~~Una macro con `run` no se ejecuta sin que alguien haya visto la pantalla y concedido; reeditar vuelve a preguntar; `Escape` corta igual que corta un comando.~~ Cuatro casos de interfaz. `PROGRESS.md`. |

---

## 10. Lo que **no** se hace en esta fase

Escribirlo importa tanto como lo otro.

- **No hay macros que se disparen solas.** Ni por horario, ni al aparecer un
  archivo, ni al encender el equipo. Una macro corre porque alguien la elige. Lo
  otro es otra fase y otra conversación sobre seguridad.
- **No hay descarga de macros de internet.** Ni tienda, ni repositorio, ni
  actualizaciones. Se copian a mano, como un archivo cualquiera.
- **No hay bibliotecas de terceros dentro de la macro.** No hay `require`. Lo que
  hay es lo que Lemon da.
- **No hay red en esta fase**, y cuando la haya no será red por libre. Ni sockets
  crudos ni acceso directo nunca: lo que habrá son **peticiones que Lemon hace
  por la macro** —`lemon.api.run`, `lemon.api.request`— bajo el permiso `net`,
  con la lista de dominios declarada en la propia macro. La macro pide, Lemon
  hace, igual que con todo lo demás. **Llega en la fase de APIs; hasta entonces
  no existe**, y si hace falta bajar algo se hace con `lemon.run` y su permiso, a
  la vista.

  **La regla general de la que esto es la excepción** es la octava de `Lemon.md`
  §0: *Lemon no habla con internet. Nunca por su cuenta. Lo único que sale del
  equipo son las peticiones que tú escribes y disparas.* Sin telemetría, sin
  comprobar si hay versión nueva, sin catálogos remotos, sin informes de fallos.

  Y esta es **su única excepción prevista**, que no la rompe sino que la cumple:
  la petición la escribe el usuario en su macro, el permiso `net` lo declara la
  macro, los dominios los declara la macro, y la pantalla de permisos los enseña
  uno a uno antes de la primera vez. Lemon sigue sin hablar con internet por su
  cuenta: habla la macro que tú escribiste, cuando tú la lanzas. Cualquier otra
  puerta a la red —una que Lemon abra solo, una lista de dominios de fábrica, un
  permiso `net` que venga concedido— rompe la regla y no entra.
- **No hay interfaz propia.** Una macro no dibuja ventanas. Habla por el pie, por
  la barra de progreso y por `lemon.preguntar`, y nada más.

---

### Y ya existe: la red y las bases de datos

Lo de arriba se escribió cuando ninguna de las dos existía. Ahora existen las
dos, con la misma forma: **la macro pide, Lemon hace**, y el permiso se declara
con su lista.

    -- requires: net(api.ejemplo.com), db(ventas)

    local r = lemon.api.run("crear-cliente", { environment = "staging" })
    local filas = lemon.db.query("ventas", "SELECT id, nombre FROM clientes")
    local que = lemon.db.schema("ventas", "clientes")

Las dos formas valen —`lemon.db.query` y `lemon.db_query`— y llevan al mismo
sitio.

**Sin lista no se llega a ninguna parte.** `net` a secas no alcanza ningún
dominio y `db` a secas no entra en ninguna base: un permiso sin decir a dónde es
un permiso para ir a cualquier sitio, y en una de esas bases están los clientes.

Y las escrituras respetan las mismas reglas que la consola: si la conexión no es
escribible, la macro tampoco escribe; un `UPDATE` o un `DELETE` sin `WHERE` no se
ejecuta nunca, lo pida quien lo pida; y contra producción hay que pasar el nombre
de la conexión en `confirm`. Que lo pida una macro no la convierte en otra cosa.

## 11. Lo que hay que decidir antes de empezar

1. ~~¿Lua o JavaScript?~~ **Lua.** Decidido, y anotado como la cuarta dependencia
   en `Lemon.md` §7.
2. ~~¿Los ejemplos vienen puestos o se instalan aparte?~~ **Puestos pero
   apagados.** Hecho en la 2.7. *Puestos* quiere decir que están en la carpeta de
   macros desde el primer arranque, y salen en la pestaña Macros y en
   `lemon macro list`. *Apagados* quiere decir **sin estrella**, así que no
   aparecen entre los resultados hasta que alguien los marque —lo decidido en
   §8—. Se escriben la primera vez y solo la primera: quien borre uno no se lo
   encuentra de vuelta, porque reponer lo que alguien borró es discutir con el
   usuario.
3. ~~¿Qué pasa con una macro que tarda cinco minutos?~~ **Decidido: sigue
   corriendo.** Ver §11.3 aquí abajo, que lo desarrolla entero. Es la única
   excepción a «clic fuera descarta la sesión», y por eso está escrita también en
   `Lemon.md` §2.1.
4. ~~¿`lemon.ejecutar` entra ya, o en 2.8?~~ **En la 2.8, la última.** Hecho.
   Dejarlo para el final permitió tener las macros seguras funcionando antes de
   abrir esa puerta, y el caso que lo probó encontró que `Escape` cortaba la
   macro y **dejaba el comando corriendo en Windows**. `PROGRESS.md`.

---

### 11.3 Una macro que tarda cinco minutos

Esto decide arquitectura, así que va escrito antes de la primera línea de
código. El choque es real: hoy cerrar la ventana descarta la sesión, y `Esc` es
lo que corta una macro —con la ventana cerrada no hay `Esc` ni hay dónde contar
lo que pasa—.

**La macro sobrevive a que se cierre la ventana.** Ya corre en su proceso;
matarla al cerrar sería tirar trabajo por un clic fuera. Y una macro que ordena
descargas o libera espacio es justamente la que tarda: la que más razones tienes
para dejar corriendo mientras haces otra cosa.

**Lo que va contando no se pierde.** Se acumula en Lemon, no en la ventana. Al
volver a abrir, ahí está lo que pasó mientras no mirabas, desde el principio y en
orden. Esto es una **excepción explícita** a «clic fuera descarta la sesión», y
está escrita en `Lemon.md` §2.1 para que no quede como una contradicción suelta.
Cerrar la ventana es dejar de mirar, no cancelar.

**Nada interrumpe.** La regla 4 sigue mandando: ni avisos del sistema, ni la
ventana abriéndose sola al terminar. El icono de la bandeja puede decirlo
discretamente —es la ventana de Lemon en su propio icono, no un aviso del
sistema— y punto. Si acabas de irte a otra cosa, Lemon no te trae de vuelta.

**Se tiene que poder parar sin la ventana.** Tres vías, y las tres hacen lo
mismo: entrada en el menú del clic derecho de la bandeja, `lemon macro stop`, y
`Esc` cuando la ventana está delante. Una macro que no se puede parar sin abrir
una ventana es una macro que da miedo lanzar.

**Una macro a la vez, y la segunda se rechaza.** Varias en paralelo multiplican
los estados posibles por nada: no hay caso de uso que lo pida y sí hay dos macros
tocando la misma carpeta. **Se rechaza, no se encola**, y esta es la parte que
había que decidir: una cola con la ventana cerrada arranca sola más tarde, en un
momento que nadie eligió, y eso es exactamente lo que la regla 2 no quiere. Al
lanzar la segunda, el pie dice cuál está corriendo y ofrece pararla; desde la
consola, `lemon macro run` devuelve el código de «ocupado» y dice cuál.

**Y un tope.** Una macro que lleva demasiado tiempo corriendo se corta sola y lo
cuenta: un bucle infinito con la ventana cerrada es un proceso que se queda ahí
para siempre. **Treinta minutos de fábrica**, ajustable en la configuración, y la
macro puede pedir más en su cabecera —lo pedido se enseña en la pantalla de
permisos, junto a los demás—. Al cortarse, lo dice como cualquier otro final: en
lo que se acumuló, para cuando vuelvas a abrir.

**Y cuando se sale de Lemon, se para.** `lemon quit`, Salir en el menú de la
bandeja o cerrar la sesión de Windows se llevan la macro por delante, contando
que se quedó a medias. Un proceso huérfano trabajando sobre tus archivos, sin
nada en la bandeja que lo diga y sin forma de pararlo, es peor que perder lo que
llevaba.

---

## 12. Antes de esto

**Nada. Las tres cosas que faltaban están hechas y medidas.**

- ~~Releer los archivos que cambian.~~ Hecho. El vigilante apunta la ruta y el
  lector de contenido se la lleva; antes un archivo modificado no se volvía a
  leer nunca. `PROGRESS.md`, "Deuda 2".
- ~~Separar lo que el usuario crea de lo que Lemon deriva.~~ Hecho. `tuyo.db`
  sobrevive a desinstalar, comprobado de punta a punta. `PROGRESS.md`,
  "Deuda 1". De esto dependía la sección 7.
- ~~Apuntar la fase 10 en `PROGRESS.md` y en `VERIFY-WINDOWS.md`.~~ Hecho.

Lo que sí conviene tener presente al empezar: la fase 0 dejó un catálogo de
textos con clave estable y una prueba que impide escribir frases sueltas en el
código. **La pantalla de permisos y los mensajes de error de las macros salen de
ahí**, no de cadenas escritas a mano.
