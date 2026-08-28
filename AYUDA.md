# Ayuda de Lemon

Todo lo que Lemon sabe hacer, y cómo se hace.

> **Esto no está en internet.** Esta página se genera en tu equipo, con la
> versión de Lemon que tienes instalada, y se abre desde tu disco. No hay ninguna
> conexión detrás, no se manda nada a ningún sitio y funciona igual sin red. Si
> cambias de versión, la página cambia contigo.

---

## Abrir Lemon

Lemon vive esperando junto al reloj y aparece con un atajo.

| atajo | qué abre |
|---|---|
| `Alt + Espacio` | la barra de búsqueda |
| `Ctrl + Alt + V` | lo que has copiado |
| `Ctrl + Alt + C` | recortar un trozo de pantalla |

Los tres se cambian en **Configuración → General**. `Escape` cierra siempre.

![La barra, recién abierta](capturas/barra.png)

**La primera vez tarda.** Hay que recorrer los discos enteros y eso son minutos:
Lemon lo dice con un cartel y una barra, y mientras tanto no deja buscar. Buscar
sobre media lista no contesta menos, contesta **mal**. La segunda vez y todas las
demás abre y busca al instante.

---

## Buscar

Escribe y aparece. No hay que pulsar nada para empezar.

![Escribiendo](capturas/buscando.png)

| tecla | qué hace |
|---|---|
| `↑` `↓` | moverse por la lista |
| `Enter` | abrir lo elegido |
| `Ctrl + Enter` | elegir **dónde** se abre |
| `Ctrl + Clic` | marcar varios |
| `Tab` | cambiar de pestaña |
| `Escape` | cerrar |

Las **pestañas** de arriba reparten lo que hay: todo, aplicaciones, archivos y
favoritos. El número de cada una dice cuántos hay, no cuántos caben en pantalla.

### Comodines

Si están activados en **Configuración → Búsqueda**:

| se escribe | trae |
|---|---|
| `*.jpg` | todas las imágenes |
| `toll*.sql` | lo que empieza por `toll` |
| `informe?.pdf` | `informe1.pdf`, `informe2.pdf`… |
| `D:\assets\*.png` | solo dentro de esa carpeta y lo que cuelga |

En este modo la cabecera dice **cuántas hay y cuánto pesan todas**, no solo las
que se ven.

![Buscando con comodines](capturas/comodines.png)

### Dentro de los archivos

Con **Buscar dentro de los archivos** encendido, Lemon guarda también lo que
dicen por dentro los documentos de texto, y los encuentra por su contenido. Lo
que se lee por dentro se ve en **Configuración → Búsqueda**.

### Favoritos y nombres cortos

La estrella marca lo que usas a diario: con la barra vacía, eso es lo que
aparece. Y a un favorito se le puede dar un **nombre corto** —un alias— para
llamarlo con dos letras.

![Los favoritos](capturas/favoritos.png)

---

## Los prefijos

Un símbolo delante de lo que escribes te lleva a otro sitio. **Son símbolos y no
palabras a propósito**: si `db` fuera un prefijo, quien busque un archivo llamado
`db-backup.zip` dejaría de encontrarlo.

| prefijo | lleva a |
|---|---|
| `>` | un comando de PowerShell |
| `/` | tus macros |
| `#` | una consulta a una base de datos |
| `@` | tus peticiones a APIs |
| `&` | tus flujos |

Escribe solo el símbolo y verás la lista entera de lo que hay de esa clase.
Cuando una búsqueda no encuentra nada, Lemon te los recuerda ahí mismo.

![Los prefijos, cuando no hay resultados](capturas/prefijos.png)

![Escribiendo `/`: las macros, y nada más](capturas/macros-prefijo.png)

---

## Lo que se puede hacer con un resultado

El clic derecho —o `Shift + F10`— abre la lista de lo que cabe hacer con lo que
tengas elegido: abrir, ver la carpeta, copiar la ruta, copiar, cortar, pegar
aquí, copiar en…, mover a…, mandar a la papelera o borrar.

![El menú de lo que se puede hacer](capturas/menu.png)

**Copiar en…** y **Mover a…** eligen el destino con Lemon, escribiendo, no con un
cuadro de carpetas de Windows. Cortar no mueve nada hasta que pegas. Y con varios
archivos marcados es **una sola operación**, no una por archivo.

Borrar y mover **no pesan igual**: mover pregunta una vez, borrar del disco pide
una confirmación aparte porque no hay papelera detrás.

---

## Comandos

Escribe `>` y el comando. `Enter` sin nada abre una **sesión** que se queda
abierta: las variables se recuerdan entre comandos, `↑` trae los anteriores, y la
carpeta se sigue con `cd`.

![Antes de pulsar Enter: lo que se va a ejecutar](capturas/comando-previa.png)

![Y la sesión, con el comando ya corrido](capturas/sesion.png)

La sesión se estrena mientras escribes, así que el primer comando no espera.
`Escape` corta lo que esté corriendo sin cerrar la sesión.

Se configura en **Configuración → Comandos**: encenderlo o apagarlo, cambiar el
prefijo, pedir confirmación antes de ejecutar y guardar o no el historial.

---

## Macros

Una macro es un trozo de código que hace algo por ti: lo que harías a mano diez
veces al día, escrito una vez. Se escriben en **Configuración → Macros**, con el
editor que Lemon trae dentro.

![La pestaña de macros](capturas/macros.png)

### Cómo se hace una

1. **Configuración → Macros → Nueva.**
2. Ponle un **nombre** —el que verás al escribir `/`— y, si quieres, un **nombre
   corto** para llamarla con dos letras.
3. La primera línea dice **qué necesita**. Sin eso no puede hacer nada:

   ```lua
   -- requires: read, clipboard
   ```

4. Escribe lo que hace. **Probar la ejecuta sin guardarla**, así que puedes
   equivocarte tantas veces como haga falta sin dejar una macro a medias entre
   las que funcionan.
5. **Guardar.** Desde ese momento se llama escribiendo `/` y su nombre.

### La primera, de tres líneas

Copia la fecha de hoy en el formato que usas siempre:

```lua
-- Copiar la fecha de hoy
-- requires: clipboard

lemon.copy(os.date("%Y-%m-%d"))
lemon.say("Fecha copiada")
```

Guárdala, escribe `/fecha` y ya está. Las dos primeras líneas no son adorno: la
de arriba es lo que se lee en la lista, y la de `requires` es lo único que le
deja tocar el portapapeles.

### Una que hace trabajo de verdad

Tira a la papelera los instaladores viejos de tu carpeta de descargas,
preguntando antes:

```lua
-- Limpiar instaladores de Descargas
-- requires: read, trash

local sueltos = lemon.search("*.msi", { folder = lemon.folder("downloads") })

if #sueltos == 0 then
  lemon.say("No hay nada que limpiar")
  return
end

if lemon.ask("¿Tirar " .. #sueltos .. " instaladores?", {"Sí", "No"}) ~= "Sí" then
  return
end

for n, cosa in ipairs(sueltos) do
  lemon.progress(n, #sueltos, cosa.name)
  lemon.trash(cosa.path)
end

lemon.say(#sueltos .. " a la papelera")
```

Lo que devuelve `lemon.search` es una lista, y cada cosa de la lista trae
`name`, `path`, `extension`, `size` y `type`.

### Una que devuelve un valor

Una macro puede **terminar devolviendo algo**, y entonces sirve para algo más
que para sí misma: ese valor es lo que se copia, lo que se enseña y lo que puede
usar otra cosa después.

```lua
-- El código del cliente que toca hoy
-- requires: db(ventas)

local r = lemon.db.query("ventas",
  "SELECT codigo FROM clientes WHERE activo = 1 ORDER BY alta DESC LIMIT 1")

return r.rows[1][1]
```

**Una macro que no devuelve nada no se puede encadenar.** Es a propósito: lo que
no dice qué da, no puede darle nada a nadie.

### Preguntarle algo a quien la ejecuta

`lemon.ask` para la macro y espera. Y **se puede decir de qué clase es lo que se
pide**, que es lo que evita que la cuenta se haga con basura:

```lua
lemon.ask("Cuantos dolares?", { type = "number" })   -- 1.234,56 o 1,234.56
lemon.ask("Cuantas cajas?",   { type = "int" })      -- sin decimales
lemon.ask("Desde que fecha?", { type = "date" })     -- 26/08/2026 o 2026-08-26
lemon.ask("Seguro?",          { type = "bool" })     -- Sí / No, con botones
lemon.ask("Como se llama?",   { type = "text" })     -- lo que sea
lemon.ask("Que moneda?",      { options = {"USD", "EUR", "Bs"} })
```

| lo que se pide | qué se acepta | qué vuelve |
|---|---|---|
| `number` | `1234,56`, `1.234,56`, `1,234.56` | `1234.56` — siempre con punto |
| `int` | `7` | `7`. Un `7,4` **no pasa**: no se redondea a tus espaldas |
| `date` | `2026-08-26`, `26/08/2026`, `26-8-2026` | `2026-08-26` |
| `bool` | los botones | `true` o `false` |
| `options` | uno de los que pongas | el que se eligió |

**Lo que no vale ni se escribe.** Pidiendo un número, la barra solo deja teclear
cifras y un separador: una letra no llega a entrar, y pegar pasa por el mismo
filtro. El separador es **el que tú uses** —coma o punto, los dos valen— y lo
que vuelve es siempre con punto.

Y lo que va a medias sí se escribe: «-», «1,» o «12,3» no son números todavía y
hay que poder teclearlos para llegar a uno. Lo que no se deja es lo que ya no
puede llegar a serlo.

Si aun así lo que hay no vale —la casilla en blanco, una fecha imposible—, la
pregunta **no se cierra**: se dice qué hacía falta y se sigue esperando, con lo
escrito donde estaba.

Y **lo que vuelve viene ya puesto en su forma**: el número con punto y sin
separador de miles, la fecha en `aaaa-mm-dd`. Devolver el texto tal cual dejaría
ese trabajo a cada macro, y la segunda que se olvide manda el dato mal sin que
nadie se entere.

Con la ventana cerrada, `lemon.ask` devuelve `nil`: una macro puede seguir
corriendo cuando ya no hay nadie mirando, y quedarse esperando para siempre no
es una opción.

### El objeto `lemon`, entero

Todo lo que una macro puede pedir cuelga de `lemon`. No hay nada más: si no está
aquí, una macro no lo puede hacer.

Cada cosa tiene **su nombre en inglés y su nombre de siempre en español**, y los
dos valen igual: `lemon.search` y `lemon.buscar` son la misma. Las dos familias
—`db` y `api`— se escriben con punto o con guion bajo indistintamente:
`lemon.db.query` y `lemon.db_query`.

---

#### Hablar con quien la ejecuta — sin permiso

Decir cosas no alcanza nada de nadie, así que no lleva permiso. Es lo que
distingue una macro que trabaja a oscuras de una que se explica.

| se escribe | qué hace | qué devuelve |
|---|---|---|
| `lemon.say(texto)` | una línea en el pie de la ventana | `true` |
| `lemon.message(texto)` | **un mensaje de Lemon**, en medio, hasta que lo cierren | `true` si se enseñó |
| `lemon.message(texto, ms)` | el mismo, pero se va solo a los `ms` | `true` si se enseñó |
| `lemon.progress(hechos, total, qué)` | la barra de progreso, la de siempre | `true` |
| `lemon.ask(texto, cómo)` | pregunta y **espera**; ver la sección de arriba | lo contestado, o `nil` |
| `lemon.pick_file(filtro)` | el cuadro de elegir archivo | la ruta, o `nil` |

**`say` y `message` no son lo mismo, y la diferencia importa:**

```lua
lemon.say("Ordenando…")              -- una línea abajo, se pisa con la siguiente
lemon.message("34 archivos movidos") -- se queda hasta que lo cierres
```

`say` es para ir contando; `message` es **para el resultado**. De fábrica un
mensaje **no se va solo**: lo que produce una macro es algo que hay que leer, y
desaparecer a los mil milisegundos es justo lo que impide leerlo. Si quieres el
aviso corto, lo pides: `lemon.message("Copiado", 1000)`.

**Con la ventana cerrada, `message` no la abre.** Devuelve `false` y la macro
sigue. Es la regla cuarta de Lemon: nada interrumpe, y una macro puede estar
corriendo mientras haces otra cosa. Lo mismo con `ask`: devuelve `nil` en vez de
quedarse esperando para siempre.

**Y `return` es lo cuarto.** Lo que una macro devuelve con `return` sale como
mensaje al terminar, y además es **lo que puede usar el paso siguiente de un
flujo**. Una macro sin `return` hace su trabajo pero no le da nada a nadie.

```lua
lemon.progress(3, 10, "informe-marzo.pdf")   -- «3 de 10 · informe-marzo.pdf»
```

---

#### Mirar — permiso `read`

| se escribe | qué devuelve |
|---|---|
| `lemon.search(texto, opciones)` | una lista de cosas encontradas |
| `lemon.details(ruta)` | una tabla con lo que se sabe de eso, o `nil` si no está |
| `lemon.exists(ruta)` | `true` o `false` |
| `lemon.folder(cuál)` | dónde está esa carpeta tuya |
| `lemon.favorites()` | la lista de lo que tienes marcado |

**Lo que trae `search`.** Una lista; cada cosa de la lista tiene:

```lua
{ name = "informe.pdf",  path = "D:\Papeles\informe.pdf",
  extension = "pdf",     size = 20481,   type = "file" }   -- o "folder"
```

Y admite dos opciones: `{ folder = "…" }` para buscar solo dentro de una
carpeta, y `{ limit = 50 }` para cuántas trae como mucho.

**Lo que trae `details`.** Lo mismo, más la fecha:

```lua
{ name = …, path = …, extension = …, size = …, type = …,
  modified = "2026-08-26T14:03:11Z" }
```

**Las carpetas que `folder` conoce**, por su nombre en los dos idiomas:

`downloads` · `documents` · `desktop` · `pictures` · `music` · `videos` ·
`home` · `temp` — y `descargas`, `documentos`, `escritorio`, `imagenes`,
`musica`.

---

#### Actuar — permiso `open`

| se escribe | qué hace |
|---|---|
| `lemon.open(ruta)` | lo abre con lo que le toque |
| `lemon.open_with(ruta, destino)` | lo abre **con ese destino** de los tuyos |
| `lemon.reveal(ruta)` | abre la carpeta y lo señala |

#### Copiar — permiso `clipboard`

| se escribe | qué hace |
|---|---|
| `lemon.copy(texto)` | pone ese texto en el portapapeles |
| `lemon.copy_path(ruta)` | pone la ruta |

Va por el mismo sitio que todo lo que copias, así que **le valen tus patrones**:
si tu empresa bloquea tarjetas o documentos de identidad, lo que casa no entra
aunque lo copie una macro.

#### Mover cosas — permiso `move`

| se escribe | qué hace |
|---|---|
| `lemon.move(de, a)` | mueve |
| `lemon.copy_file(de, a)` | copia |
| `lemon.rename(ruta, nombre)` | renombra |
| `lemon.make_folder(ruta)` | crea la carpeta |

#### Tirar — permiso `trash`

`lemon.trash(ruta)` manda a la papelera. **No hay borrar sin papelera**: lo que
no se puede deshacer no se le da a una macro.

#### Favoritos — permiso `favorites`

`lemon.add_favorite(ruta, alias)` y `lemon.remove_favorite(ruta)`.

---

#### Las bases de datos — permiso `db(cuáles)`

```lua
-- requires: db(ventas)
local r = lemon.db.query("ventas", "SELECT id, nombre FROM clientes LIMIT 5")
```

Lo que vuelve trae `columns` —los nombres— y `rows` —las filas—, así que
`r.rows[1][2]` es la segunda columna de la primera fila.

`lemon.db.schema("ventas", "clientes")` devuelve las columnas de una tabla, con
su tipo.

**El permiso lleva la lista, y sin lista no entra en ninguna.** Un `db` a secas
sería un permiso para entrar en todas las bases configuradas, y en una de ellas
están los clientes. Y las reglas de escritura son las mismas que en la barra: si
la conexión no deja escribir, la macro tampoco.

#### Las peticiones — permiso `net(dónde)`

```lua
-- requires: net(api.ejemplo.com)
local r = lemon.api.run("crear-cliente")          -- una guardada
local s = lemon.api.request({ verb = "GET", url = "https://api.ejemplo.com/x" })
```

Las dos devuelven lo mismo:

| campo | qué trae |
|---|---|
| `code` | 200, 404… |
| `json` | la respuesta ya leída, si era JSON |
| `body` | la respuesta como texto |
| `headers` | las cabeceras que volvieron |
| `ms` · `bytes` | lo que tardó y lo que ocupa |
| `file` | dónde quedó entera, si era grande |

**A dónde puede ir se comprueba de este lado**, con la dirección ya resuelta —y
también para las guardadas: que una petición esté guardada no la hace de fiar.

#### Windows — permiso `run`

```lua
-- requires: run
local r = lemon.run("Get-Service | Where-Object Status -eq 'Running'")
```

Devuelve `{ code = 0, output = "…", cancelled = false }`.

**Con esto una macro alcanza todo Windows**, y es todo el riesgo junto. Por eso
tiene permiso propio, se distingue en la lista con un aviso, y **no se concede
nunca en silencio**.

---

#### Lo que le dan de fuera

`lemon.input` es una tabla con lo que le puso quien la lanzó —la llena un flujo—.
Vacía si la lanzas tú a mano, así que `lemon.input.loQueSea` se puede preguntar
siempre sin que reviente. También se llama `lemon.entrada`.

---

#### Y lo que ninguna macro puede hacer

No es una lista de lo que falta: es lo que **no va a estar**.

- **No hay borrar sin papelera.** `trash` y nada más.
- **No hay leer un archivo cualquiera.** Se busca, se mira lo que se sabe de él
  y se mueve; su contenido no se lee.
- **No llega a donde el índice no llega.** Las carpetas excluidas lo están para
  todos, y no hay una lista aparte para las macros.
- **No hay red sin decir a dónde**, ni bases sin decir cuáles.
- **No se dispara sola.** Lemon no es un planificador de tareas: para eso está
  la consola y el planificador de Windows, que es de quien es esa tarea.

### Los permisos

Lo que la macro **no declara, no lo puede hacer**, y da igual cómo esté escrita.

| permiso | deja |
|---|---|
| `read` | mirar el índice y las carpetas |
| `open` | abrir cosas |
| `clipboard` | copiar |
| `move` | mover, copiar, renombrar, crear carpetas |
| `trash` | mandar a la papelera |
| `favorites` | marcar y desmarcar |
| `db(ventas, almacen)` | preguntar **a esas** bases, no a las demás |
| `net(api.ejemplo.com)` | salir **a esos** dominios, no a otros |
| `run` | ejecutar en Windows, que es todo Windows |

Los dos últimos no se conceden nunca en silencio. Una macro que borra o que
llega a Windows se distingue en la lista con un aviso y pregunta antes de
correr.

---

## Bases de datos

### Cómo se añade una

1. **Configuración → Datos → Añadir base.**
2. Ponle un **nombre corto** —`ventas`, `pruebas`— que es como la llamarás.
3. Pega la **cadena de conexión** que te hayan dado.
4. Decide los dos interruptores, que es lo que de verdad importa.

![Las bases de datos](capturas/datos.png)

La contraseña **se saca de la cadena y va al Almacén de Windows**. En la
configuración de Lemon no queda escrita en ningún sitio.

| interruptor | qué cambia |
|---|---|
| **Deja escribir** | sin él, esa conexión solo lee: un `INSERT` ni se intenta |
| **Es producción** | lo que escribe pide que **escribas el nombre de la conexión**, y un `UPDATE` o un `DELETE` sin `WHERE` no se ejecuta, lo confirmes o no |

Un `Enter` más es el mismo gesto otra vez, y el gesto es justo lo que hay que
romper. Fuera de producción esas dos cosas sí se ejecutan: vaciar una tabla en
desarrollo es lo que se hace todos los días.

### Cómo se consulta

Escribe `#` y la consulta. **No se lanza al escribir**: sale una fila diciendo
qué se va a preguntar y contra qué base, y `Enter` la manda.

```
#SELECT id, nombre, ciudad FROM clientes ORDER BY id
```

![Una consulta desde la barra](capturas/consulta.png)

Si tienes varias bases, `#ventas: SELECT …` elige contra cuál va. Sin eso va
contra la de por defecto, que se marca en **Configuración → Datos**.

### Cómo se lee lo que contesta

La respuesta se abre como un **árbol**: una rama por fila y, dentro de cada una,
el nombre de la columna con su valor al lado. No hay que contar columnas con el
dedo.

![La respuesta, como árbol](capturas/arbol.png)

| tecla | qué hace |
|---|---|
| `↑` `↓` | moverse |
| `→` `←` | abrir y cerrar una fila |
| escribir | filtrar: solo quedan las ramas que casan |
| `Ctrl + C` | copiar: sobre un valor, el valor; sobre una fila, la fila entera |
| `Ctrl + Shift + C` | copiar **la respuesta entera**, con los nombres de las columnas |
| `Escape` | volver a la barra |

`Ctrl + Shift + C` se la lleva toda **en forma de tabla**: una línea con los
nombres de las columnas y una por fila, separadas por tabuladores. Eso es lo que
entiende una hoja de cálculo al pegarlo, que es donde acaba una consulta más
veces que en ningún otro sitio. Y cada vez que copias algo, el pie te lo dice.

**Se ve la respuesta entera, no una muestra.** El tope de filas está en
**Configuración → Datos**; si hacen falta muchas más, lo que se estila es acotar
en la propia consulta —un `WHERE`, un `LIMIT`— porque diez mil filas no las lee
nadie a mano.

### Escribir

Un `INSERT`, un `UPDATE` o un `DELETE` enseña **antes** lo que va a hacer y
contra qué base. En una conexión marcada como producción hay que escribir su
nombre para que salga.

---

## Peticiones a APIs

Una petición se **crea y se guarda dentro de Lemon**, con todas sus partes.
Luego se lanza escribiendo `@` y su nombre, tantas veces como quieras.

### La más sencilla de todas

Un `GET` y nada más: **Configuración → Datos → Añadir petición**, nombre
`estado`, verbo `GET`, dirección `https://api.ejemplo.com/health`, guardar. Ya
se lanza escribiendo `@estado`. Ni cabeceras, ni cuerpo, ni credencial: las
partes que no rellenas no se mandan.

### Una de verdad, por partes

1. **Configuración → Datos → Añadir petición.**
2. **Nombre**: `crear-cliente`. Es lo que escribirás detrás de `@`.
3. **Verbo y dirección**: `POST` y `https://api.ejemplo.com/v1/clientes`.
4. Las pestañas de abajo son las partes; se rellenan las que hagan falta.

![El editor de peticiones](capturas/peticion.png)

| pestaña | qué va ahí |
|---|---|
| **Params** | lo que va detrás del `?`, por pares. Se ve en la dirección según lo escribes. |
| **Headers** | `Content-Type: application/json`, y lo que pida quien te la da. |
| **Auth** | el **nombre** de la credencial, nunca su valor. |
| **Cookies** | por pares, igual que las cabeceras. |
| **Body** | lo que se manda. Para JSON, JSON. |

5. **Guardar.** Ya se lanza con `@crear-cliente`.

### La autenticación

![En *Auth* va el nombre, nunca el valor](capturas/peticion-auth.png)

**Aquí no vive ningún token.** En *Auth* eliges el tipo —básica, `Bearer`, una
clave en una cabecera— y escribes el **nombre** de la credencial. El valor está
en el Almacén de Windows y solo se resuelve en el momento de la llamada.

Eso quiere decir que puedes enseñar tu configuración, copiarla a otro equipo o
guardarla donde quieras sin repartir tus credenciales con ella.

### Entornos

Un **entorno** guarda la dirección de partida —desarrollo, pruebas, producción—
y lleva su propio interruptor de producción. La misma petición sirve para los
tres: cambias de entorno, no de petición.

Los **juegos de cabeceras** son grupos de cabeceras que se reutilizan: las cinco
de siempre, puestas de una vez en cada petición que las necesite.

### Cómo se lee lo que contesta

Igual que una consulta: un árbol que se filtra escribiendo. Arriba salen el
código de la respuesta, lo que tardó y lo que ocupa.

Una respuesta grande **no deja la ventana parada**, y `Escape` la corta de
verdad: deja de descargarse, no solo de mirarse.

---

## Encadenar: una consulta, una llamada y otra llamada

Lo que de verdad hace falta casi nunca es una consulta o una petición sueltas:
es **el dato de una metido en la siguiente**. El identificador que sale de la
base va en el cuerpo del `POST`; el token que devuelve la llamada de
autenticación va en la cabecera de la que viene después.

Eso se escribe **en una macro**. Una macro puede consultar una base, lanzar una
petición guardada y montar otra con lo que le acaba de volver, y lo hace en el
orden en que lo escribes: no hay nada que adivinar.

### El ejemplo entero

```lua
-- Dar de alta en el CRM el cliente que falta
-- requires: db(ventas), net(api.ejemplo.com)

-- 1. de dónde sale el dato
local r = lemon.db.query("ventas",
  "SELECT id, nombre FROM clientes WHERE crm IS NULL ORDER BY id LIMIT 1")

if #r.rows == 0 then
  lemon.say("No queda ninguno por dar de alta")
  return
end

local id, nombre = r.rows[1][1], r.rows[1][2]

-- 2. el token, de una petición que ya tienes guardada
local sesion = lemon.api.run("login")
local token = sesion.json.access_token

-- 3. y la llamada que lo necesitaba
local alta = lemon.api.request({
  verb = "POST",
  url = "https://api.ejemplo.com/v1/clientes",
  headers = {
    ["Authorization"] = "Bearer " .. token,
    ["Content-Type"] = "application/json",
  },
  body = '{"externo": ' .. id .. ', "nombre": "' .. nombre .. '"}',
})

lemon.say("Alta: " .. alta.code)
```

### Lo que hay que saber para escribir uno

**Lo que devuelve una consulta.** `lemon.db.query` da una tabla con `columns`
—los nombres— y `rows` —las filas—. `r.rows[1][2]` es la segunda columna de la
primera fila. Si vas a sacar un valor, acota con `LIMIT 1`: coger la primera de
siete filas y seguir es el fallo que nadie ve, porque el flujo funciona, manda
el `POST`, y va con el cliente equivocado.

**Lo que devuelve una llamada.** `lemon.api.run` y `lemon.api.request` dan una
tabla con:

| campo | qué trae |
|---|---|
| `code` | el código de la respuesta: 200, 404… |
| `json` | la respuesta ya leída, si era JSON |
| `body` | la respuesta como texto |
| `headers` | las cabeceras que volvieron |
| `ms` · `bytes` | lo que tardó y lo que ocupa |
| `file` | dónde quedó entera, si era grande |

Una respuesta muy grande no llega en `json` ni en `body` —no cabe en memoria—:
para eso está `file`. Encadenar se hace con respuestas de kilobytes.

**Los permisos son la lista, no la puerta.** `db(ventas)` deja preguntar a
`ventas` y a ninguna otra base; `net(api.ejemplo.com)` deja salir a ese sitio y
a ningún otro. Y vale también para las peticiones guardadas: que una petición
esté guardada no la hace de fiar, y si apunta a un sitio que la macro no declaró
no sale.

**Lo que cambia cosas sigue preguntando.** Un `POST` o un `DELETE` guardados
avisan antes igual que si los lanzaras a mano, y contra un entorno de producción
hay que escribir su nombre. Que lo pida una macro no lo convierte en otra cosa.

---

## Flujos: encadenar sin escribir el orden

La sección de arriba encadena escribiendo una macro. Un **flujo** hace lo mismo
sin escribir código y, sobre todo, **sin escribir el orden**: dices de dónde
sale cada valor y Lemon deduce qué va antes.

Se arman en **Configuración → Datos → Añadir un flujo**, y se lanzan escribiendo
`&` y su nombre.

### Cómo se hace uno

1. **Configuración → Datos → Añadir un flujo.** Ponle nombre: `alta-cliente`.
2. Añade un paso. Cada paso tiene:
   - un **nombre** —`auth`, `cliente`, `alta`—, que es por lo que lo llaman los
     demás;
   - **qué es**: una macro, una consulta o una petición guardada;
   - **cuál**: el nombre de la macro, la sentencia SQL, o el nombre de la
     petición;
   - y **lo que mete**, por pares: `body.id`, `headers.Authorization`.
3. En cualquiera de esos valores puedes escribir `{{otroPaso.campo}}`. Eso es
   todo el mecanismo: no dices en qué orden va, dices de dónde sale el valor.
4. Arriba, en todo momento, se lee **el plan**: en qué orden va a pasar. Sale de
   lo que has escrito.
5. **Probar no guarda.** Y **Guardar no deja guardar uno roto**.

### Un ejemplo

| paso | qué es | cuál | lo que mete |
|---|---|---|---|
| `auth` | petición | `login` | |
| `cliente` | consulta | `SELECT id FROM clientes WHERE crm IS NULL LIMIT 1` | |
| `alta` | petición | `crear-cliente` | `headers.Authorization` = `Bearer {{auth.token}}`<br>`body.id` = `{{cliente}}` |

El plan sale solo: **auth → cliente → alta**. Y si mañana `alta` deja de
necesitar el token, el orden cambia sin que toques nada.

### De dónde sale cada valor

`{{paso}}` a secas es «lo que devolvió ese paso, si es una sola cosa».
`{{paso.campo}}` entra dentro: `{{auth.token}}`, `{{alta.data.id}}`.

Y hay tres reglas que son lo que hace esto de fiar, en vez de cómodo:

- **Una consulta que trae varias filas no da un valor.** Se para y dice cuántas.
  Coger la primera de siete y seguir es el fallo que nadie ve: el flujo
  funciona, manda el `POST`, y va con el cliente equivocado. Si quieres la
  primera, pídela con `LIMIT 1`.
- **Sin decir columna, solo vale si la consulta trae una.** Si trae varias, se
  para y te dice cuáles hay para que elijas.
- **Una macro que no devuelve nada no se puede encadenar.** Lo que no dice qué
  da, no puede darle nada a nadie.

Un flujo que no cumple esto **no se guarda**, y te dice cuál es el problema
—nombres repetidos, un paso que no existe, dos pasos esperándose el uno al
otro—. Eso se caza al guardar y no al correr: un error que aparece a mitad de
una vuelta ya ha hecho la mitad de las llamadas, y esas no se deshacen.

### Correrlo

Escribe `&` y su nombre. La fila dice **cuántos pasos son antes de tocar nada**.

Antes de cada paso, Lemon enseña qué va a pasar y contra qué —**con los valores
ya puestos**, no con las llaves—, y espera. Preguntar enseñando `{{auth.token}}`
sería no preguntar nada.

Si un paso falla, **se para**: los que venían detrás dependían de él. Pero salen
igual en el resultado, marcados como no hechos: un informe con tres pasos donde
el flujo tenía siete miente por omisión, y lo primero que quieres saber cuando
algo falla es hasta dónde llegó.

### Desde la consola

```
lemon flow list                    los que hay
lemon flow show alta-cliente       el plan, sin tocar nada
lemon flow run alta-cliente --yes  correrlo entero
```

Sin ventana no hay a quien preguntarle, así que hace falta `--yes` por escrito.
Y así es como se deja corriendo por la noche: **quien programa es el
planificador de tareas de tu empresa**, no Lemon.

---

## De cero a un flujo: el ejemplo entero

Las secciones de arriba cuentan cada pieza por separado. Esta las monta todas,
paso a paso, con un caso de verdad: **pasar dólares a bolívares con la tasa de
hoy**, que la trae una API pública.

Al final tendrás tres cosas guardadas —una petición, una macro y un flujo— y una
tecla que lo hace todo.

---

### 1. La petición: traer la tasa

**Configuración → Datos → Añadir petición.**

| casilla | qué se pone |
|---|---|
| Nombre | `tasa-bcv` |
| Verbo | `GET` |
| Dirección | `https://puntochevere.com/api/bcv/tasa` |

Nada más: ni cabeceras, ni cuerpo, ni credencial. **Guardar.**

Pruébala escribiendo `@tasa-bcv` y pulsando `Enter`. Contesta esto:

```json
{
  "moneda": "USD",
  "fecha_valor": "2026-08-26",
  "bs_compra": 785.550801,
  "bs_venta": 787.5196
}
```

Fíjate en el nombre del campo que te interesa: **`bs_venta`**. Lo vas a necesitar
en el paso 3.

---

### 2. La macro: preguntar y multiplicar

**Configuración → Macros → Nueva.** Nombre: `dolar-a-bolivares`.

```lua
-- Pasar dolares a bolivares con la tasa de hoy
-- requires: clipboard

-- La tasa **no se busca aqui**: se la da el paso de antes del flujo, y llega
-- en `lemon.input`. Asi la misma macro sirve para la tasa de hoy, la de una
-- fecha, o una escrita a mano: de donde viene el numero es asunto de quien
-- llama.
local tasa = tonumber(lemon.input.tasa)
if not tasa then
  return "Esta macro es un paso: lanzala con  &dolar-a-bolivares"
end

-- Se pide **un numero**: la barra no deja teclear letras, y da igual si lo
-- escribes con coma o con punto.
local cuanto = lemon.ask(
  "Cuantos dolares?  (hoy: " .. string.format("%.4f", tasa) .. " Bs)",
  { type = "number" })

local dolares = tonumber(cuanto)
if not dolares then return end

local bolivares = dolares * tasa
local dicho = string.format("%.2f USD  x  %.4f  =  %.2f Bs", dolares, tasa, bolivares)

lemon.copy(string.format("%.2f", bolivares))
return dicho
```

**Probar** la ejecuta sin guardarla. Como todavía no hay flujo, no le llega
ninguna tasa y te dirá justo eso. **Guardar.**

Dos cosas de esa macro que valen para cualquier otra:

- **`return` es lo que devuelve el paso.** Sin `return`, la macro hace su
  trabajo pero no le da nada a nadie: no se puede encadenar y no verás el
  resultado, solo un «hecha en 12 ms».
- **`lemon.input` es lo que le dan.** Vacío si la lanzas sola, lleno si la lanza
  un flujo.

---

### 3. El flujo: encadenarlos

**Configuración → Datos → Añadir un flujo.** Nombre: `dolar-a-bolivares`.

**Primer paso:**

| casilla | qué se pone |
|---|---|
| Nombre del paso | `tasa` |
| Qué es | Petición |
| Cuál | `tasa-bcv` |

**Segundo paso:**

| casilla | qué se pone |
|---|---|
| Nombre del paso | `cuenta` |
| Qué es | Macro |
| Cuál | `dolar-a-bolivares` |
| Lo que mete | nombre `tasa`, valor `{{tasa.bs_venta}}` |

Y ahí está **todo el mecanismo**:

```
{{ tasa . bs_venta }}
    │       └── el campo de lo que contestó
    └────────── el nombre del paso
```

No has dicho en ningún sitio que `tasa` va antes que `cuenta`. Lo has dicho sin
querer al escribir `{{tasa.bs_venta}}`: para dar ese valor hay que haberlo
traído. Mira arriba del editor: **el plan ya dice `tasa → cuenta`**.

**Guardar.** Si algo no cuadra —un nombre que no existe, dos pasos que se
esperan— no te deja guardar y te dice cuál es el problema.

---

### 4. Lanzarlo

Escribe **`&dolar`** y pulsa `Enter`.

```
&dolar
  ▸ dolar-a-bolivares            2 pasos
```

Lo que pasa, en orden:

1. Lemon te enseña **el primer paso** con su dirección y espera un sí.
2. Trae la tasa.
3. Te enseña **el segundo** y espera otro sí.
4. La macro te pide los dólares. **Solo deja teclear cifras.**
5. Y el resultado sale como mensaje: `100.00 USD x 791.3248 = 79132.48 Bs`, con
   el número ya copiado al portapapeles.

La primera vez te pedirá además permiso para la macro —el del portapapeles—. Se
concede una vez; si luego cambias la macro, vuelve a preguntar.

---

### Lo que cambiarías para tu caso

| si quieres… | cambia… |
|---|---|
| otra API | la dirección de la petición, y el campo dentro de `{{…}}` |
| que el dato salga de tu base | el paso 1 pasa a ser una **consulta**, y `{{paso}}` sin campo si trae una sola columna |
| mandar el resultado a otro sitio | añade un tercer paso, una petición, con `body.total` = `{{cuenta}}` |
| hacerlo de noche, solo | `lemon flow run dolar-a-bolivares --yes` desde el planificador de tareas |

---

## Lemon Pie: probar una web y llevarse la evidencia

Un caso de prueba es un archivo. Lo escribes, lo lanzas, y sale un informe que
puedes mandar.

Lo que lo distingue de las herramientas de siempre no es el navegador: es **todo
lo de alrededor**. Preparar los datos, verificar contra la base, y producir la
evidencia — eso hoy lo escribe cada equipo a mano y lo tira en el proyecto
siguiente. Aquí van las cuatro cosas en el mismo archivo y con un solo informe.

```lua
-- necesita: navegador(intranet.empresa.com), base(ventas)

case({
  id     = "TC-A07",
  title  = "El peaje duplicado no se procesa dos veces",
  ticket = "US759581",
})

step("Entrar", function()
  expected("Se abre el panel")
  web.go("https://intranet.empresa.com/entrar")
  web.type("@usuario", "qa_automation")
  web.type("@clave", cred("intranet"))
  web.click("text:Entrar")
  web.wait("#panel")
  actual("Se abrió: " .. web.title())
end)

step("El peaje aparece una sola vez", function()
  expected("Una fila, en estado pendiente")
  local filas = evidence.query("ventas",
    "SELECT estado FROM peajes WHERE id = ?", { "A-17" })
  assert_rows(filas, 1)
  assert_equal("P", filas[1].estado)
end)
```

Y se lanza:

```
lemon pie run casos\peaje.lua --report informe.html
```

**El navegador va dentro de Lemon.** No hace falta instalar nada, y una suite
corre igual en tu equipo que en el agente de integración continua — que es
justamente donde una suite suele empezar a fallar por razones que no son el
producto.

### Lo que hace falta saber para empezar

**El permiso lleva su lista de sitios**, y sin lista no llega a ninguna parte:

```lua
-- necesita: navegador(intranet.empresa.com, api.empresa.com)
```

Y la lista no se cumple confiando en lo que escribiste: **se interceptan las
peticiones**. Si el permiso dice tres sitios, el navegador no llega a un cuarto
— ni navegando ni cargando una imagen.

**Los selectores se detectan por su forma**, sin declarar el dialecto:
`#usuario` es un id, `.fila` una clase, `//div[…]` un XPath, `@guardar` el
atributo de prueba, y lo demás CSS. `text:Guardar` busca por lo que se lee y
`label:Correo` por la etiqueta del campo. El que conviene empujar es `@`: es el
único que no se rompe cuando alguien cambia la maquetación.

**Un paso que falla no tumba el resto.** Parar es lo normal —un login que falla
hace inútiles los ocho siguientes— y `step.soft` sigue. Los que ya no se
ejecutan **salen igual en el informe**, marcados: uno con siete pasos donde el
caso tenía diez miente por omisión.

**Y un paso sin comprobar nada no sale como aprobado**, sale como preparación.

### Lo que sale al final

Un informe **en un solo archivo, sin nada de fuera**: se abre desde un pendrive
y desde una máquina sin internet. También en JSON, para que lo lea un agente de
integración sin analizar HTML.

Con el logo y los colores que le pongas, los fallos arriba, un caso por página
al imprimir, y en la cabecera cuándo corrió, en qué máquina, con qué navegador y
contra qué entorno.

Y el código de salida, que es lo que lee un agente: **0** todos pasaron, **1**
alguno falló, **4** ni siquiera se pudo correr, **2** mal escrito. Los cuatro
son distintos a propósito: quien recibe un 4 tiene que mirar la máquina, no el
caso.

### Tres promesas que no se negocian

- **El navegador arranca con un perfil desechable**, nunca el tuyo. Si no, el
  caso heredaría tus sesiones abiertas del banco, del correo y del trabajo.
- **Se ve que está corriendo.** Ventana visible; sin ventana es una opción que
  enciendes tú.
- **No se queda en pie.** Si pasan cinco minutos sin que nadie le pida nada, se
  cierra solo. Uno olvidado sigue cargando páginas y gastando datos, y no se ve.

> Todo lo demás —los cincuenta verbos, las aserciones, la evidencia, el ayudante
> que te da el selector señalando en la pantalla— está en la página **Lemon
> Pie** de esta misma wiki.

---

## Lo que has copiado

`Ctrl + Alt + V` abre la lista de lo que has copiado. Se busca escribiendo, y
`Enter` lo devuelve al portapapeles.

![El portapapeles](capturas/portapapeles.png)

**Nada de esto se escribe en el disco. Nunca, ni cifrado.** Vive en memoria y se
va con Lemon. Y si tu empresa configura patrones —tarjetas, documentos de
identidad, claves—, lo que casa **no llega a entrar en la lista**.

---

## Recortar la pantalla

`Ctrl + Alt + C` oscurece la pantalla para que arrastres un rectángulo. Lo que
recortes va al portapapeles y se puede guardar.

---

## La configuración, ajuste por ajuste

Se abre con la rueda dentada de la barra. **Todo se aplica al instante**: no hay
botón de guardar.

### General

![General](capturas/general.png)

| ajuste | qué hace |
|---|---|
| Aparecer al encender el equipo | Lemon queda esperando en la bandeja |
| Icono en la bandeja | un clic abre, clic derecho da el menú |
| Abrir Lemon | el atajo; avisa si otra aplicación ya lo usa |
| Tema | oscuro, claro o el de Windows |
| Idioma | español, inglés o el de Windows |
| Transparencia | quítala si notas tirones al abrir sobre un juego |
| Sonido al abrir | |
| Monitor | dónde aparece con varias pantallas |

### Búsqueda

![Búsqueda](capturas/busqueda.png)

| ajuste | qué hace |
|---|---|
| Mostrar primero las aplicaciones | encabezan la lista aunque un archivo case mejor |
| Aceptar comodines | `*.jpg`, `?`, `carpeta\*.png` |
| Buscar dentro de los archivos | encuentra documentos por lo que dicen |
| Buscar en la web | `Enter` sin nada elegido manda lo escrito al navegador |
| Navegador | cuál abre lo de la web |
| Detectar cambios al instante | lo que se crea o se borra aparece sin esperar |
| Esconder lo que no puedes abrir | no salen los archivos sin permiso |
| Incluir los archivos del sistema | los que Windows marca como suyos |
| Calcular el tamaño de las carpetas | |
| Unidades y carpetas | qué se indexa y qué se deja fuera |
| Carpetas de red | carpetas concretas, no discos enteros |

**Dejar fuera** admite carpetas y también nombres: `node_modules`, `*.tmp`.

### Comandos

![Comandos](capturas/comandos.png)

Encender PowerShell, el prefijo, confirmar antes de ejecutar, y guardar o no los
últimos 50 comandos.

### Favoritos

Orden de la lista, si aparecen al abrir, y el nombre corto de cada uno.

![Favoritos](capturas/config-favoritos.png)

### Windows

![Windows](capturas/windows.png)

| ajuste | qué hace |
|---|---|
| «Nueva carpeta con Lemon» en el clic derecho | aparece en el escritorio y en cualquier carpeta |
| Respetar la app asociada de Windows | si lo apagas, mandan tus reglas |
| Con qué se abre cada cosa | tus reglas por extensión |

### Macros

La lista, qué permisos tiene cada una, editarla y quitarla. Quitar pide **dos
clics**: el primero pregunta.

### Datos

Bases de datos, peticiones, entornos y juegos de cabeceras.

### Ayuda

Esta página. El botón la abre en tu navegador, desde tu disco.

![La pestaña de ayuda](capturas/ayuda.png)

---

## Desde la consola

Lemon también se maneja escribiendo. `lemon --help` lo lista todo.

```
lemon                     abre la ventana
lemon search <texto>      busca
lemon open #1             abre el resultado número 1
lemon fav ...             tus favoritos
lemon clip ...            lo que has copiado
lemon index status        cómo va el índice
lemon db query ...        una consulta
lemon api run <nombre>    una petición
lemon macro run <nombre>  una macro
lemon flow run <nombre>   un flujo entero
lemon pie run <archivo>   un caso de prueba web, con su informe
```

Con `--json` contesta en JSON, para tratarlo con un programa. Y funciona **sin
sesión gráfica**: en un agente de integración continua, `lemon macro run` y
`lemon db query` corren igual.

---

## Lo que Lemon no hace

No son limitaciones: son promesas.

**Lo que copias no se escribe en el disco.** Nunca, ni cifrado.

**Las contraseñas y los tokens no viven en la configuración.** Lo que se guarda
es su nombre; el valor está en el Almacén de Windows.

**Lemon no habla con internet** salvo cuando tú se lo pides: una petición a una
API o una consulta a un servidor. No hay telemetría, ni comprobación de
versiones, ni nada que salga solo.

**Nada interrumpe.** Con la ventana cerrada, Lemon no pregunta nada ni se abre
solo por su cuenta.

**Nada deja la ventana parada.** Una consulta larga, una respuesta enorme o
un comando que no acaba se siguen pudiendo cortar con `Escape`.

**El registro apunta lo que se pidió, nunca lo que volvió.** Si tu empresa
enciende la auditoría, queda qué se preguntó —sin comentarios y sin los textos de
la consulta— y no lo que contestó.
