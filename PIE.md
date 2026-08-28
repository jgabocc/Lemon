# Lemon Pie

Automatizar recorridos web —pruebas o tareas— y producir la evidencia de lo que
pasó.

> **Esto no está en internet.** Esta página se genera en tu equipo, con la
> versión que tienes instalada. El navegador también viene dentro: Lemon no baja
> nada.

---

## Qué es, y qué no

Un caso de prueba es un archivo. Lo escribes, lo lanzas, y sale un informe que
puedes mandar.

**No es otro Playwright.** Playwright, Selenium y Cypress son gratis, llevan diez
años resolviendo casos raros y hay gente que ya los sabe usar. Lo que falta en
ese mundo no es el navegador: es **todo lo de alrededor**. Preparar los datos,
verificar contra la base, y producir la evidencia — eso hoy lo escribe cada
equipo a mano y lo tira en el proyecto siguiente.

Lemon Pie da las cuatro cosas en el mismo archivo, con un solo informe:

    preparar datos (db) → recorrer la web → verificar (db, api) → evidencia

---

## Un caso entero

```lua
-- necesita: navegador(intranet.empresa.com), base(ventas)

case({
  id     = "TC-A07",
  title  = "El peaje duplicado no se procesa dos veces",
  module = "Peajes",
  ticket = "US759581",
})

selectors({
  usuario = "@usuario",
  clave   = "@clave",
  entrar  = "text:Entrar",
})

step("Entrar", function()
  expected("Se abre el panel")
  web.go("https://intranet.empresa.com/entrar")
  web.type("$usuario", "qa_automation")
  web.type("$clave", cred("intranet"))
  web.click("$entrar")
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

---

## Cómo se lanza

```
lemon pie run <archivo>
```

| opción | qué hace |
|---|---|
| `--report <archivo>` | dónde dejar el informe. `.html` o `.json` |
| `--project <nombre>` | el nombre que sale en la cabecera |
| `--env <nombre>` | contra qué entorno se corrió |
| `--headless` | sin ventana, para un agente de integración continua |
| `--json` | la respuesta en JSON, para que la lea un programa |

**El código de salida es la mitad del valor**, porque es lo único que lee un
agente de integración continua:

| | qué significa |
|---|---|
| **0** | todos los casos pasaron |
| **1** | corrió, y algún caso falló |
| **4** | ni siquiera se pudo correr |
| **2** | mal escrito |

Los cuatro se distinguen a propósito. Un caso que falla y una máquina que no
pudo correrlo son cosas distintas: quien recibe un 4 tiene que ir a mirar la
máquina, no el caso.

**Nada se dispara solo.** Lemon no es un cron: quien programa es el planificador
de tareas de tu empresa o tu agente de integración, que para eso están. Lemon
obedece.

---

## El permiso

Un navegador manejado por una macro **tiene manos**: puede ir a cualquier
dominio y subir cualquier cosa. Por eso el permiso va aparte, se pide con su
lista de sitios, y **sin lista no llega a ninguna parte**:

```lua
-- necesita: navegador(intranet.empresa.com, api.empresa.com)
```

Y la lista no se cumple confiando en lo que escribiste: **se interceptan las
peticiones**. Si el permiso dice tres sitios, el navegador no llega a un cuarto
— ni navegando ni cargando una imagen.

Tres cosas más, que no se negocian:

- **Perfil limpio, siempre.** El navegador arranca con un perfil propio y
  desechable. Nunca el tuyo: si no, el caso heredaría tus sesiones abiertas del
  banco, del correo y del trabajo.
- **Se ve que está corriendo.** Ventana visible de fábrica. Sin ventana es una
  opción que enciendes tú.
- **No se queda en pie.** Si pasan cinco minutos sin que nadie le pida nada, se
  cierra solo. Un navegador olvidado sigue cargando páginas y gastando datos, y
  no se ve.

---

## Los selectores

No hace falta declarar qué dialecto usas: se detecta por la forma.

| se escribe | se lee como |
|---|---|
| `//div[@id='total']` | XPath |
| `#usuario` | un id |
| `.fila-activa` | una clase |
| `[data-role='admin']` | un atributo |
| `@guardar` | el atributo de prueba: `data-testid="guardar"` |
| `input[name=clave]` | CSS |

Y cuando la detección se equivoca, se dice: `xpath:`, `css:`, `id:`, `name:`,
`text:`, `text*:`, `attr:`, `testid:`, `label:`.

**`@` es el que hay que empujar.** Es el único que no se rompe cuando alguien
cambia la maquetación, y por eso tiene la sintaxis más corta. El nombre del
atributo se configura por suite —hay equipos con `data-test`, `data-qa` o
`data-cy`—:

```lua
selectors({ attribute = "data-qa" })
```

`text:` busca por el texto visible, que es como se escribe un caso —«pulsar
Guardar»—. `label:` encuentra el campo por su etiqueta, que es lo que ve el
usuario; empuja además hacia formularios accesibles, así que gana dos veces.

### Encadenar y afinar

```lua
web.click("#tabla >> .fila:nth-child(3) >> @borrar")
web.click("@guardar", { nth = 2 })
web.text(".total", { within = "#panel-derecho" })
```

`>>` acota dentro del anterior y funciona **mezclando dialectos**: un XPath para
llegar a la fila y un `@` para el botón de dentro.

### Con nombre

```lua
selectors({
  login_usuario = "@usuario",
  tabla_peajes  = "//table[@id='peajes']",
})

web.type("$login_usuario", "qa_automation")
```

Cambiar un identificador de la aplicación se arregla **en un sitio, no en
cuarenta casos**. Es la diferencia entre una suite que sobrevive dos años y una
que se abandona en el tercer sprint.

### Y lo que nunca pasa en silencio

- Un selector que **no encuentra nada** falla el paso, diciendo qué se buscó y
  **cómo se interpretó**.
- Si encuentra **varios** y el verbo esperaba uno, falla también, diciendo
  cuántos. Actuar sobre el primero en silencio es el fallo que aparece seis meses
  después, cuando alguien añade una fila.
- Si de verdad quieres el segundo, lo dices con `nth`.

---

## El paso

La unidad. El archivo **es** el caso, así que `step` se escribe suelto:

```lua
step("Insertar la transacción", function()
  expected("Queda en estado pendiente")
  ...
end)
```

**Sin número.** El orden lo da el archivo; si el informe dice «Paso 3», lo pone
el informe. Renumerar a mano al insertar un paso en medio es trabajo tonto.

Y como el paso envuelve una función, salen gratis tres cosas: el tiempo de cada
uno, la captura en el momento justo, y que **un paso que falla no tumba el
resto**.

### Si falla, ¿sigue o para?

**Parar es lo predeterminado.** Un login que falla hace inútiles los ocho
siguientes.

```lua
step.soft("Comprobar el total", function() ... end)
```

`step.soft` sigue. Pero un paso blando que falla **marca el caso como fallido
igual**: blando es sobre seguir, no sobre perdonar.

Y los pasos que ya no se ejecutan **salen en el informe** como no ejecutados. Un
informe con siete pasos donde el caso tenía diez miente por omisión.

### Esperado y real

`expected` se declara **antes de actuar**. No es estilo: si el esperado se
escribe después de ver el resultado, deja de ser una prueba y pasa a ser un acta
de lo que ocurrió. Un paso que actúa antes de declararlo deja aviso.

`actual` puede venir de tres sitios, en este orden:

1. **Explícito**: `actual("Estado: P")`. Manda siempre.
2. **De la aserción**: si no lo declaraste, la primera aserción deja lo que
   encontró — «Se esperaba P, se obtuvo X» sin escribir nada.
3. **Nada**: un paso sin aserción y sin `actual` es un paso de preparación. El
   informe lo marca como tal, **no como aprobado**. No inventa un real.

---

## Las aserciones

| | qué comprueba |
|---|---|
| `assert_equal(esperado, real)` | que dos cosas son iguales |
| `assert_true(condicion, que)` | que algo se cumple |
| `assert_contains(texto, trozo)` | que un texto contiene otro |
| `assert_match(texto, patron)` | que casa con una expresión |
| `assert_rows(filas, cuantas)` | cuántas filas volvieron |
| `assert_visible(selector)` | que un elemento se ve |
| `assert_options(selector, lista)` | qué opciones tiene un desplegable |
| `assert_selected(selector, lista)` | qué hay elegido |

Cada una, al fallar, deja en el informe **qué se esperaba y qué había**. Una que
solo dijera «falló» te obligaría a reproducirlo a mano, y eso es la mitad del
trabajo.

---

## Los verbos

**Todo verbo que actúa espera implícitamente** a que el elemento exista, se vea y
se pueda usar, y lo desplaza a la vista. No hace falta escribir `wait` y
`scroll_to` antes de cada clic.

### Navegar y esperar

`web.go` · `web.back` · `web.forward` · `web.reload` · `web.url` · `web.title`

`web.wait` · `web.wait_gone` · `web.wait_url` · `web.wait_idle`

**`wait` espera a una condición, nunca duerme.** Una suite con esperas fijas
falla en la máquina de otro. `wait_idle` espera a que la página cargue **y** a
que no quede ninguna petición en vuelo, que es lo que hace falta en una
aplicación de una sola página donde el `wait` de un selector llega antes que los
datos.

### Actuar

`web.click` · `web.double_click` · `web.right_click` · `web.hover` ·
`web.type` · `web.clear` · `web.key` · `web.check`

El clic va con el ratón de verdad y escribir va tecla a tecla — que es lo que
necesitan la mitad de los formularios que se prueban.

`web.key` manda Enter, Tab, Escape, las flechas. Sin eso no se prueba un
formulario que se envía con Enter.

### Desplegables

`web.select` (por valor) · `web.select_text` (por lo que ve el usuario) ·
`web.select_index` (por posición) · `web.select_many` · `web.deselect` ·
`web.options` · `web.selected`

Las tres formas de elegir no son intercambiables: por valor es lo estable pero
suele ser un identificador que nadie escribe en un caso; por texto es lo que dice
el caso —«elegir Venezuela»—; por posición, solo para lo que de verdad es
posicional.

**Elegir una opción que no existe falla diciendo cuáles había.** Es el fallo más
común de una suite que envejece —una opción que el negocio retiró— y el mensaje
lo resuelve sin abrir el navegador.

**Los desplegables que no son `<select>`** —los que se dibujan con `div` y lista,
que hoy son casi todos— no se manejan con estos verbos. Ahí se usa `click` para
abrir y `click` para elegir, como haría una persona. Lemon no lo adivina: te lo
dice.

### Leer

`web.text` · `web.value` · `web.attr` · `web.count` · `web.exists` ·
`web.visible` · `web.all_text` · `web.eval`

`all_text` devuelve el texto de todas las coincidencias — es lo que hace falta
para verificar una tabla sin escribir un bucle de índices.

`eval` es la salida de emergencia: alcanza lo que los otros verbos no cubren, y
**lo que hace queda en el informe**, para que se vea qué se hizo fuera del
vocabulario.

### Estado, marcos y capturas

`web.cookie_set` · `web.cookie_get` · `web.cookie_clear` · `web.storage_set` ·
`web.storage_get` · `web.storage_clear` · `web.header` · `web.viewport`

`web.frame` · `web.frame_main` · `web.dialog`

`web.shot` · `web.shot_full` · `web.shot_element` · `web.pdf`

Inyectar una cookie de sesión es lo que permite **saltarse el login en los otros
veinte casos**. Sin eso, cada caso paga tres pasos de autenticación y la suite
tarda el triple.

`web.dialog` decide de antemano qué pasa con un `alert` o un `confirm`. Lemon
siempre contesta a un diálogo —uno sin contestar deja el navegador parado— y
esto cambia la respuesta, no que la haya.

`shot_full` captura la página entera, no solo lo que se ve. Para una evidencia
de una tabla larga es la diferencia entre servir y no servir.

---

## La evidencia

Es lo que ninguna herramienta de navegador da, y es la mitad del valor.

```lua
evidence.note("El ambiente no permite reiniciar el servicio")
evidence.table(filas, "Peajes encontrados")
evidence.json(respuesta, "Respuesta del servicio")
evidence.shot("Pantalla de confirmación")
evidence.query("ventas", "SELECT * FROM peajes WHERE id = ?", { id })
```

`evidence.query` **ejecuta y adjunta las dos cosas**: la consulta tal como se
mandó, con sus parámetros ya puestos, y el resultado como tabla. Y devuelve las
filas, así que sirve igual para verificar:

```lua
local filas = evidence.query("ventas", "SELECT estado FROM peajes WHERE id = ?", { id })
assert_equal("P", filas[1].estado)
```

Esa línea hace tres cosas a la vez —consulta, evidencia y verificación— y es el
ejemplo que mejor explica el producto.

La evidencia va **en el orden en que se produjo**, no agrupada por tipo: una
consulta antes de la acción y otra después cuentan una historia que separada no
se entiende.

### Dos cosas que no se negocian

- **Las credenciales no se adjuntan nunca.** Ni en la consulta, ni en el
  resultado, ni en una cabecera. No se confía en que te acuerdes: se enmascara
  antes de guardar.
- **Hay tope de filas.** Una evidencia con cuarenta mil filas no la abre nadie.
  Se corta, y **se dice cuántas quedaron fuera** — callarlo sería enseñar veinte
  de cuarenta mil como si fueran todas.

---

## El informe

Lo que se le enseña al cliente.

- **HTML sin nada externo.** Ni una hoja de estilo, ni una fuente, ni una imagen
  por dirección: todo dentro. Se abre desde un pendrive y desde una máquina sin
  internet.
- **JSON**, para que un agente de integración o un sistema de gestión de casos lo
  consuma sin analizar HTML.
- **Los fallos arriba.** Nadie abre esto para leer lo que salió bien.
- Un caso plegado por defecto, y **un caso por página al imprimir**, para poder
  mandar uno solo.
- **Logo y colores del cliente**, que pones tú. Es lo que hace que el informe se
  firme con orgullo en vez de reformatearlo a mano.

Y en la cabecera, sin pedirlo: cuándo corrió, en qué máquina, qué usuario, qué
navegador y versión, qué entorno, y cuánto tardó. Eso es lo que convierte el
informe en algo que se puede defender en una revisión.

---

## El ayudante de selectores

Para quien no escribe Lua:

```
lemon-web --ayudante https://intranet.empresa.com --sitios intranet.empresa.com
```

Señalas un elemento en el navegador y sale su selector, con **por qué ese**.
Prefiere el que no se rompe: primero el atributo de prueba, luego un id puesto
por una persona, luego la etiqueta del campo, luego el texto si es único.

Y si no hay nada estable, **no propone nada**. Es una respuesta: devolverte
`//div[3]/button[2]` sería darte justo el selector frágil que esto existe para no
darte, y no sabrías que te dieron el malo. Lo que te dice entonces es lo que de
verdad hace falta: que le pongan un atributo de prueba a ese elemento, que sale
más barato que mantener un XPath.

---

## Lo que no hace

- **No se dispara solo.** Nunca. Para eso está el planificador de tu empresa.
- **No paraleliza.** Un caso a la vez.
- **No graba recorridos.** La grabación produce selectores frágiles —el `div`
  séptimo de la tercera tabla— y la gente los deja tal cual, así que la suite se
  rompe con el primer cambio de maquetación. Para eso está el ayudante.
- **No hay Firefox ni Safari.**
- **No adivina con los desplegables falsos.** Falla claro y te manda a `click`.
- **No sustituye a Jira ni a TestRail.** Produce la evidencia que se adjunta ahí.
- **No mide rendimiento web.** Es otra herramienta y otro producto.
