# Fase 2 — Macros

Especificación de la siguiente fase de Lemon, la primera después de las diez del
primer documento. Vale la misma regla: si algo no está aquí, se pregunta antes de
inventarlo.

Este documento describe **qué se va a construir y por qué**. Todavía no hay código.

---

## 1. Qué es

Un lenguaje de macros para que cada quien automatice lo suyo desde Lemon.

Escribes una macro, le pones nombre, y aparece entre tus favoritos. La eliges y se
ejecuta: mueve archivos, abre un proyecto entero, limpia una carpeta, prepara el
equipo para trabajar. Lo que tú quieras, no lo que se nos ocurrió a nosotros.

Lemon ya sabe **encontrar** cosas y **actuar** sobre ellas. Las macros son la tercera
pata: **encadenar** lo que ya sabe hacer, con un poco de lógica en medio.

### El ejemplo que lo explica todo

```lua
-- Ordenar las descargas
-- necesita: leer archivos, mover archivos

local cajones = {
  jpg = "Imágenes", png = "Imágenes", gif = "Imágenes",
  pdf = "Documentos", docx = "Documentos", xlsx = "Documentos",
  zip = "Comprimidos", rar = "Comprimidos", ["7z"] = "Comprimidos",
}

local sueltos = lemon.buscar("*.*", { carpeta = lemon.carpeta("descargas") })
local movidos = 0

for _, cosa in ipairs(sueltos) do
  local cajon = cajones[cosa.extension]
  if cajon then
    lemon.mover(cosa.ruta, lemon.carpeta("descargas") .. "\\" .. cajon)
    movidos = movidos + 1
  end
  lemon.avanzando(movidos, #sueltos, "Ordenando " .. cosa.nombre)
end

lemon.decir(movidos .. " archivos guardados en su sitio")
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

- Unos 30 archivos de C, sin sistema de compilación propio: se compilan dentro de
  `core` y ya está. Licencia MIT.
- Unos 250 KB en el ejecutable.
- Nadie más que Lemon lo ve. El usuario no lee «Lua» en ningún sitio de la
  interfaz, igual que no lee «SQLite» ni «FTS5».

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

Los mismos verbos que la línea de órdenes, con los mismos nombres. Quien sepa usar
`lemon search` sabe escribir `lemon.buscar`.

### Buscar y mirar — permiso: **leer**

```lua
lemon.buscar(texto, opciones)   -- devuelve una lista
lemon.detalles(ruta)            -- tamaño, fechas, tipo, con qué se abre
lemon.existe(ruta)
lemon.carpeta(cual)             -- "descargas", "documentos", "escritorio"…
lemon.favoritos()
```

### Actuar — permiso: **abrir**

```lua
lemon.abrir(ruta)
lemon.abrir_con(ruta, aplicacion)
lemon.mostrar_en_carpeta(ruta)
lemon.copiar_ruta(ruta)
lemon.copiar(texto)             -- al portapapeles
```

### Mover cosas — permiso: **mover archivos**

```lua
lemon.mover(desde, hasta)
lemon.copiar_archivo(desde, hasta)
lemon.crear_carpeta(ruta)
lemon.renombrar(ruta, nombre)
```

### Tirar cosas — permiso: **borrar** (siempre pregunta la primera vez)

```lua
lemon.a_la_papelera(ruta)
```

No hay borrado sin papelera. La línea de órdenes lo tiene con `--yes` porque ahí
hay alguien escribiendo; una macro puede correr sola.

### Hablar con quien la ejecuta

```lua
lemon.decir(texto)                    -- en el pie de la ventana
lemon.avanzando(hecho, total, que)    -- la barra de progreso que ya existe
lemon.preguntar(texto, opciones)      -- devuelve lo elegido, o nil si se cierra
lemon.elegir_archivo(filtro)
```

### Favoritos y alias — permiso: **favoritos**

```lua
lemon.anadir_favorito(ruta, alias)
lemon.quitar_favorito(ruta)
```

### La salida de emergencia — permiso: **ejecutar comandos**

```lua
lemon.ejecutar("Get-Service | Where-Object Status -eq 'Running'")
```

Esto es PowerShell, y con esto una macro alcanza todo Windows. Va aparte a
propósito, con su permiso propio, con un aviso distinto al concederlo, y marcado en
la lista de macros con un símbolo que se ve. Es la diferencia entre «esta macro
ordena mis descargas» y «esta macro puede hacer cualquier cosa».

---

## 6. Los permisos

Se declaran arriba de la macro, en castellano, en un comentario. Sin sintaxis rara:

```lua
-- necesita: leer archivos, mover archivos
```

Al guardarla, Lemon lee esa línea y enseña una pantalla:

```
   Ordenar las descargas quiere:

     Ver lo que hay en tu equipo
     Mover y copiar archivos

   [ No, gracias ]              [ Permitir ]
```

Reglas:

- **Lo que no se declara, no se puede.** Llamar a un verbo sin su permiso corta la
  macro con un error que se lee: «Esta macro intentó borrar algo y no tiene permiso
  para eso».
- **Se conceden una vez** y quedan guardados con la macro. Se pueden quitar desde
  la configuración, en su propia pestaña.
- **Cambiar la macro vuelve a preguntar** si cambian los permisos.
- **«Ejecutar comandos» nunca se concede en silencio**, ni siquiera al reeditar.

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

> Esto último tiene deuda pendiente del primer documento: hoy desinstalar borra
> `%ProgramData%\Lemon` entero, y ahí dentro están también los favoritos y los
> alias. Antes de esta fase hay que separar **lo que el usuario crea** de **lo que
> Lemon deriva**, y que desinstalar solo se lleve lo segundo sin preguntar.

Los permisos concedidos sí van en el índice, junto a los favoritos: son estado de
esta instalación, no de la macro.

---

## 8. Qué se ve

Nada nuevo que aprender. Todo cae en piezas que ya existen.

**En los resultados** — una macro sale como un favorito más, con su nombre y su
icono propio. Enter la ejecuta.

**Mientras corre** — la sesión de comandos, tal cual está: el nombre de la macro
arriba, lo que va diciendo debajo, las barras de `lemon.avanzando` dibujadas como
barras de verdad, Escape para cortar.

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
| **2.1** | El intérprete en su proceso, sin ningún verbo. Lee una macro, la ejecuta, cuenta por NDJSON, se deja cortar. | Una macro que solo suma números da su resultado en la ventana. Un bucle infinito se corta con Escape y Lemon no se entera. |
| **2.2** | Los verbos de leer y de actuar. La tubería de ida y vuelta. | El ejemplo de ordenar las descargas funciona de principio a fin. |
| **2.3** | Los permisos: declararlos, pedirlos, guardarlos, hacerlos cumplir. | Una macro sin permiso de borrar que llama a `a_la_papelera` se corta con un mensaje que se entiende. |
| **2.4** | Guardarlas, verlas entre los favoritos, lanzarlas con alias. | Se crea una macro, se le pone alias, se escribe el alias y corre. |
| **2.5** | La pestaña de configuración y el editor. | Se crea, se prueba, se edita y se borra una macro sin salir de Lemon. |
| **2.6** | `lemon macro` en la línea de órdenes, con `--json`. | Todo lo de la ventana se puede hacer desde una consola. |
| **2.7** | Cuatro o cinco macros de ejemplo que vienen puestas, apagadas. | Alguien que instala Lemon puede leer una, entenderla y cambiarla. |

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
- **No hay red.** Ni `http`, ni sockets. Si hace falta bajar algo, se hace con
  `lemon.ejecutar` y su permiso, a la vista.
- **No hay interfaz propia.** Una macro no dibuja ventanas. Habla por el pie, por
  la barra de progreso y por `lemon.preguntar`, y nada más.

---

## 11. Lo que hay que decidir antes de empezar

1. ~~¿Lua o JavaScript?~~ **Lua.** Decidido.
2. **¿Los ejemplos vienen puestos o se instalan aparte?** Puestos pero apagados es
   lo que más enseña, y lo que más pesa en la primera impresión.
3. **¿Qué pasa con una macro que tarda cinco minutos?** Hoy la sesión de comandos
   está atada a la ventana abierta. O se deja correr con la ventana cerrada —y
   entonces hace falta decirlo en algún sitio— o se corta al cerrar.
4. **¿`lemon.ejecutar` entra ya, o en 2.8?** Es lo que hace que las macros
   «lleguen a Windows», que es la idea entera, y es también todo el riesgo junto.
   Dejarlo para el final permite tener las macros seguras funcionando antes de
   abrir esa puerta.

---

## 12. Antes de esto

Queda pendiente del primer documento, y conviene cerrarlo antes:

- **Releer los archivos que cambian.** Hoy un archivo modificado nunca se vuelve a
  leer por dentro: su texto se queda como el día que se indexó.
- **Separar lo que el usuario crea de lo que Lemon deriva**, para que desinstalar
  no se lleve los favoritos y los alias. La sección 7 depende de esto.
- **Apuntar la fase 10 en `PROGRESS.md`** y en `VERIFY-WINDOWS.md`.
