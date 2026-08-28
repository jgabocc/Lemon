# Lemon Pie — automatización web y evidencia

Documento de arquitectura. Describe **qué se va a construir y por qué**.
Vale la misma regla que en Lemon: si algo no está aquí, se pregunta antes de
inventarlo.

**Las nueve entregas están hechas.** Un caso se escribe en Lua, corre contra un
navegador de verdad y sale su informe:

    lemon-web --pie caso.lua --informe salida.html --proyecto Peajes

**Y está documentado**, en la wiki y en los dos idiomas: `PIE.md` y `PIE.en.md`,
que salen como `pie.html`. Es lo que abre quien viene a automatizar una web y a
llevarse un informe — no a aprender cómo está hecho.

**Y va en el paquete.** El navegador está embutido: Chromium 154, revisión
1687425, con su procedencia y su suma comprobada contra la que publica el
origen (`third_party/chromium/PROCEDENCIA.md`). El instalador pasa de 67 MB a
**232 MB**, y `build.ps1 -Msi` **se para** si el navegador no está — un paquete
sin él depende de lo que tenga la máquina de quien lo abra, que es justo lo que
§9 decide que no.

Las decisiones de §13 están tomadas y escritas: el cliente WebSocket se escribe
aquí (§9), la grabación queda fuera de la primera versión con el ayudante de
P.9 en su lugar (§10), y **el navegador va embutido** (§9, decisión cambiada).
El reparto de §11 lleva al día qué está y qué no.

Va **después de la fase G**, en su propia línea. No entra en Lemon Pro.

---

## 1. Qué es

Un producto para automatizar recorridos web —pruebas o tareas— y producir la
evidencia de lo que pasó.

Vive sobre Lemon: usa su intérprete de Lua, sus permisos, su reporte y sus
verbos de base de datos y de API. Lo que añade es el navegador, el paso como
unidad, y un reporte pensado para enseñárselo a alguien.

### Qué NO es

**No es otro Playwright.** Playwright, Selenium y Cypress son gratis, llevan
diez años resolviendo casos raros —esperas, iframes, shadow DOM, descargas,
diálogos, reintentos— y hay gente que ya los sabe usar. Competir con el
driver es perder.

Lo que falta en ese mundo no es el navegador: es **todo lo de alrededor**.
Preparar los datos, verificar contra la base, y producir la evidencia. Eso
hoy lo escribe cada equipo a mano y lo tira en el proyecto siguiente.

Lemon Pie da las cuatro cosas en el mismo archivo, con un solo informe:

    preparar datos (db) → recorrer la web → verificar (db, api) → evidencia

Ese es el producto. Cincuenta verbos de navegador bien hechos valen más que
doscientos, si vienen con el resto.

### Los dos usos, que no son el mismo

- **Pruebas.** Afirman algo. Necesitan resultado esperado, resultado real y
  evidencia.
- **Tareas.** Producen algo —descargar un reporte, rellenar un formulario
  repetitivo—. Necesitan reintentos y credenciales.

Mismo motor, distinto alrededor. Los dos se escriben igual; lo que cambia es
qué verbos usan y qué sale al final.

---

## 2. Lo que hereda y no se negocia

Lemon Pie es Lemon. Las reglas siguen mandando, y dos de ellas deciden la
arquitectura entera:

**Nada se dispara solo.** Lemon no es un cron. Es el usuario quien acciona la
macro. Para las pruebas nocturnas está la consola: `lemon macro run` desde el
planificador de tareas de Windows o desde el agente de integración continua.
**Quien programa es el sistema de la empresa**, que para eso está; Lemon
obedece. Así TI ve la tarea donde espera verla, y Lemon nunca adquiere la
capacidad de actuar sin que nadie se lo pida.

**La macro pide; Lemon hace.** El intérprete no tiene manos. Ningún verbo de
navegador se ejecuta desde el proceso de la macro: manda la petición, Lemon
la ejecuta, contesta.

Y siguen en pie: una macro a la vez, tope de tiempo, se corta con Escape y
con `lemon macro stop`, salir de Lemon se la lleva.

---

## 3. El navegador rompe el sandbox — cómo se resuelve

Este es el problema de fondo y hay que resolverlo antes de escribir nada.

Todo el modelo de macros se sostiene en que el intérprete no puede llegar a
donde no lo dejamos, y en que la red sale con permiso y dominios declarados.
**Un navegador controlado por una macro tiene manos**: puede ir a cualquier
dominio, subir cualquier cosa, y autenticarse con las sesiones que el usuario
ya tenga abiertas. La lista de dominios de `net` deja de significar nada
porque el tráfico no sale de Lemon: sale del navegador.

Y toca el argumento de venta. Hoy se dice «compruébalo con un proxy» y es
verdad. Con esto sigue siendo verdad de Lemon y deja de serlo del sistema.
Alguien de seguridad lo ve en cinco minutos, así que se responde por
adelantado:

1. **Permiso propio y bien visible**, al nivel de `run`, no al de `net`. Con
   su aviso distinto, su símbolo en la fila, y nunca concedido en silencio ni
   al reeditar.
2. **Perfil limpio, siempre.** El navegador lo arranca Lemon con un perfil
   propio y desechable. **Nunca el perfil del usuario** — si no, la macro
   hereda todas las sesiones abiertas del banco, del correo y del trabajo.
3. **Los dominios se hacen cumplir interceptando la navegación**, no
   confiando en lo que la macro declaró. Si el permiso dice tres dominios, el
   navegador no llega a un cuarto.
4. **Se ve que está corriendo.** Un navegador automatizado que nadie ve es
   indistinguible de uno malicioso. Ventana visible de fábrica; el modo sin
   ventana es una opción que se enciende, no lo normal.
5. **Y la octava regla se enmienda, no se borra**: Lemon no habla con
   internet; una macro con permiso de navegador habla con los dominios que
   declaró, y se sigue comprobando con un proxy.
6. **Y no se queda en pie.** Cuatro capas, de más limpia a más bruta, porque
   cada una cubre un fallo que las otras no:

   | | qué | qué cubre |
   |---|---|---|
   | `Browser.close` por CDP | Chromium cierra su árbol él solo | el caso normal |
   | `terminate()` y `kill()` | se le pide y se le obliga | que no conteste |
   | **El centinela** | lo tumba tras cinco minutos sin que nadie le hable | que este proceso siga vivo y **se olvide** de él |
   | **La jaula de Windows** | el sistema vacía el trabajo al soltar el asa | que a este proceso **lo maten**, o que reviente |

   Las dos últimas no son de más. Las dos primeras solo funcionan si se llega a
   cerrar, y hay muchas maneras de no llegar: una macro colgada en un bucle de
   Lua, alguien que dejó el ayudante abierto y se fue, un `Ctrl+C` en el agente
   de integración. Un navegador olvidado **sigue gastando datos**, y no se ve.

---

## 4. El caso y el paso

### El caso

Un archivo es un caso de prueba, y lo declara arriba. Sin esto el reporte no
sirve como evidencia: nadie puede rastrear qué se probó ni contra qué
requisito.

```lua
-- necesita: navegador, base de datos

case({
  id      = "TC-A07",
  title   = "El peaje duplicado no se procesa dos veces",
  module  = "Toll processing",
  ticket  = "US759581",
})
```

Todo opcional salvo el título, pero lo que se ponga sale en el reporte y en
el índice de la suite.

### El paso

La unidad. La macro **es** el caso, así que no hace falta objeto contenedor:
`step` se inyecta en el entorno.

```lua
step("Insertar la transacción de prueba", function()
  expected("La transacción queda en estado pendiente")

  db.query("tms", "INSERT INTO peajes (id, estado) VALUES (?, 'P')", { id })

  local filas = db.query("tms", "SELECT estado FROM peajes WHERE id = ?", { id })
  actual("Estado: " .. filas[1].estado)
  assert_equal("P", filas[1].estado)
end)
```

**Sin número.** El orden lo da el archivo. Renumerar a mano al insertar un
paso en medio es el trabajo tonto que toda herramienta acaba quitando. Si el
reporte dice «Paso 3», lo pone el reporte.

**La función envuelta es lo que lo hace valer.** Lemon Pie sabe dónde empieza
y acaba cada paso, y de ahí salen gratis tres cosas: el tiempo de cada uno,
la captura en el momento justo —al *terminar*, porque lo que se documenta es
el resultado; en el que falla, también la de antes—, y que **un paso que
falla no tumba el resto**. Se marca, se sigue, y el reporte enseña los diez
con uno en rojo en vez de morir en el tercero. Eso es lo que separa una
herramienta de QA de un script.

### Esperado y real

Son el corazón del caso de prueba y no un adorno del reporte.

**`expected` se declara antes de actuar**, dentro del paso pero arriba. Eso
no es una preferencia de estilo: si el esperado se escribe después de ver el
resultado, deja de ser una prueba y pasa a ser un registro de lo que ocurrió.
Un paso que actúa antes de declarar su esperado **avisa al construir el
caso**.

**`actual` puede venir de tres sitios**, en este orden:

1. **Explícito**: `actual("Estado: P")`. Manda siempre.
2. **De la aserción**: si no se declaró, la primera aserción del paso deja lo
   que encontró. `assert_equal("P", "X")` produce «Se esperaba P, se obtuvo
   X» sin escribir nada.
3. **Nada**: un paso sin aserción y sin `actual` es un paso de preparación.
   El reporte lo marca como tal, no como aprobado. **No inventa un real.**

Un paso puede llamar a `actual` varias veces; se acumulan en orden.

### Si un paso falla, ¿sigue o para?

Los dos casos son reales: verificaciones independientes quieren seguir, y un
login que falla hace inútiles los ocho siguientes.

**Por paso, y parar es lo predeterminado.** `step.soft(...)` para el otro. Un
paso blando que falla marca el caso como fallido igual — blando es sobre
seguir, no sobre perdonar.

Cuando un paso duro falla, los siguientes **salen en el reporte como no
ejecutados**, no desaparecen. Un reporte con siete pasos donde el caso tenía
diez miente por omisión.

---

## 5. Los selectores

Es lo que se escribe cien veces por suite y lo que más la rompe con el
tiempo. Merece diseño propio.

### Se detecta por la forma, sin prefijo

Un QA no debería tener que declarar qué dialecto está usando:

    "//div[@id='total']"        empieza por / o (   → XPath
    "#usuario"                  empieza por #       → id
    ".fila-activa"              empieza por .       → clase
    "[data-role='admin']"       empieza por [       → atributo
    "@guardar"                  empieza por @       → data-testid
    "input[name=clave]"         lo demás            → CSS

`@guardar` se traduce a `[data-testid="guardar"]`, con el nombre del atributo
configurable por suite — hay equipos que usan `data-test`, `data-qa` o
`data-cy`. **Es el selector que hay que empujar**: es el único que no se
rompe cuando cambia la maquetación, y merece la sintaxis más corta.

### Y de forma explícita, cuando la detección se equivoca

    "xpath://div[2]"        "css:#usuario"       "id:usuario"
    "name:clave"            "text:Guardar"       "attr:role=dialog"
    "testid:guardar"        "label:Correo"

`text:` busca por el texto visible, que es como lo escribe un caso de prueba
—«pulsar Guardar»—. Coincidencia exacta de fábrica, `text*:` para contenido.

`label:` encuentra el campo por su etiqueta, que es lo que ve el usuario y lo
que dice el caso. Es también lo que empuja hacia formularios accesibles, así
que gana dos veces.

### Encadenar y afinar

    web.click("#tabla >> .fila:nth-child(3) >> @borrar")
    web.click("@guardar", { nth = 2 })
    web.text(".total", { within = "#panel-derecho" })

`>>` acota dentro del anterior y funciona **mezclando dialectos**, que es lo
que hace falta de verdad: un XPath para llegar a la fila y un `data-testid`
para el botón de dentro.

`within` hace lo mismo desde las opciones, para cuando el ámbito se calcula.

### Selectores con nombre

Definidos una vez por suite, usados en todos los casos:

```lua
selectors({
  login_usuario = "@usuario",
  login_clave   = "@clave",
  tabla_peajes  = "//table[@id='peajes']",
})

web.type("$login_usuario", "qa_automation")
```

Cambiar un identificador en la aplicación se arregla **en un sitio, no en
cuarenta casos**. Es la diferencia entre una suite que sobrevive dos años y
una que se abandona en el tercer sprint, y no lo da ninguna herramienta de
las grandes sin montarse uno un modelo de páginas a mano.

### Reglas

- **Un selector que no encuentra nada falla el paso**, diciendo qué se buscó
  y en qué forma se interpretó. Nunca pasa de largo en silencio.
- **Si encuentra varios y el verbo espera uno**, falla también, diciendo
  cuántos. Actuar sobre el primero en silencio es el fallo que aparece seis
  meses después, cuando alguien añade una fila.
- **`nth` es explícito.** Si de verdad quieres el segundo, se dice.
- Todo lo anterior vale igual para las esperas, las lecturas y las
  aserciones. Un solo lenguaje de selectores en todo el producto.

---

## 6. La evidencia

Esto es lo que ninguna herramienta de navegador da, y es la mitad del valor.

### Inyectar a mano

```lua
evidence.query("tms", "SELECT * FROM peajes WHERE id = ?", { id })
evidence.note("El ambiente no permite reiniciar el servicio")
evidence.table(filas, "Peajes encontrados")
evidence.json(respuesta, "Respuesta del servicio")
evidence.shot("Pantalla de confirmación")
evidence.file(ruta, "Reporte descargado")
```

`evidence.query` **ejecuta y adjunta las dos cosas**: la consulta tal como se
mandó, con sus parámetros ya sustituidos, y el resultado como tabla. Devuelve
las filas, así que sirve igual para verificar:

```lua
local filas = evidence.query("tms", "SELECT estado FROM peajes WHERE id = ?", { id })
assert_equal("P", filas[1].estado)
```

Esa línea hace tres cosas a la vez —consulta, evidencia y verificación— y es
el ejemplo que mejor explica el producto.

### Adjuntar sola

Configurable por caso o por suite: **toda consulta hecha con `db.query`
dentro de un paso se adjunta**, sin escribir `evidence`. Para una suite de QA
es lo que se quiere casi siempre.

Apagado de fábrica, y por una razón que hay que respetar: por ahí pasan datos
de clientes. Encenderlo es una decisión de quien monta la suite, no algo que
ocurra por descuido. Con dos límites que valen aunque esté encendido:

- **Las credenciales no se adjuntan nunca**, ni en la consulta, ni en el
  resultado, ni en una captura — un campo de contraseña se enmascara antes de
  guardar la imagen.
- **Tope de filas** por consulta adjuntada, configurable, diciendo cuántas
  quedaron fuera. Una evidencia con cuarenta mil filas no la abre nadie.

Lo mismo para `api`: la petición y la respuesta se pueden adjuntar solas, con
las cabeceras de autenticación enmascaradas.

### Lo que se recoge sin pedirlo

Por paso: descripción, esperado, real, resultado, tiempo, y la captura. Por
caso: cuándo corrió, en qué máquina, qué usuario, qué navegador y versión,
qué entorno, y cuánto tardó. Eso es lo que convierte el reporte en algo que
se puede defender en una revisión.

---

## 7. El reporte y su estructura

Es lo que se le enseña al cliente, y es la otra mitad del valor.

**Se configura, no viene con una forma puesta de fábrica.** Qué se captura
por paso, qué formato de salida, cómo se agrupa. Un formato calcado del de un
cliente no sirve para el siguiente.

### La jerarquía

    Ejecución
      ├── cabecera: fecha, máquina, usuario, entorno, navegador, duración
      ├── resumen: cuántos pasaron, fallaron, se saltaron
      ├── logo y colores del cliente
      │
      └── Caso  (TC-A07 · El peaje duplicado no se procesa dos veces)
            ├── módulo, ticket, duración, resultado
            │
            └── Paso  (3 · Verificar que no se duplicó)
                  ├── esperado
                  ├── real
                  ├── resultado y duración
                  └── evidencia, en el orden en que se produjo
                        ├── consulta + resultado
                        ├── captura
                        ├── nota
                        └── archivo adjunto

**La evidencia va en el orden en que se produjo**, no agrupada por tipo. Una
consulta antes de la acción y otra después cuentan una historia; separadas en
dos secciones, no.

### Cómo se lee

- **Un caso por página** en el PDF, para poder mandar uno solo.
- **Los fallos arriba** en la vista de ejecución. Nadie abre esto para leer
  lo que salió bien.
- Un caso **plegado por defecto**; se despliega y salen sus pasos.
- Un fallo enseña esperado, real y las dos capturas juntas — la de antes y la
  de después. El antes y el después es lo que dice qué pasó.
- Los pasos no ejecutados, visibles y marcados como tales.

### Formatos

- **HTML sin nada externo**, como el reporte de la fase T2: se abre desde un
  pendrive y desde una máquina sin internet, y se puede publicar tal cual.
- **PDF**, porque una evidencia de cierre de sprint se adjunta, no se enlaza.
  Con las capturas dentro.
- **JSON**, para que un servidor de integración o un sistema de gestión de
  casos lo consuma sin analizar HTML.

### Personalización

**Logo y colores del cliente**, que los pone el automatizador. Es lo que hace
que el reporte se firme con orgullo en vez de reformatearlo a mano. Y el
encabezado, el pie y el nombre del proyecto.

Histórico con tope, y comparación con la ejecución anterior: qué pasó a
fallar, qué se arregló, y qué tarda más que antes.

---

## 8. Los verbos

### Navegador — permiso: **navegador**

**Navegar**

    web.go(url)              web.back()            web.forward()
    web.reload()             web.url()             web.title()

**Esperar**

    web.wait(selector, opciones)    web.wait_gone(selector)
    web.wait_url(patron)            web.wait_idle()

`wait_idle` espera a que la red se calme, que es lo que hace falta en una
aplicación de una sola página donde el `wait` de un selector llega antes de
que los datos estén.

**Actuar**

    web.click(selector)          web.double_click(selector)
    web.right_click(selector)    web.hover(selector)
    web.type(selector, texto)    web.clear(selector)
    web.key(tecla)               web.check(selector, si_no)
    web.upload(selector, ruta)   web.drag(desde, hasta)

`key` manda una tecla al elemento con el foco: Enter, Tab, Escape, las
flechas. Sin eso no se prueba un formulario que envía con Enter.

**Desplegables**

    web.select(selector, valor)          por el value de la opción
    web.select_text(selector, texto)     por lo que el usuario ve
    web.select_index(selector, n)        por posición, desde 1
    web.select_many(selector, valores)   para los de selección múltiple
    web.deselect(selector, valor)
    web.options(selector)                value y texto de todas
    web.selected(selector)               lo elegido ahora mismo

Las tres formas de elegir no son intercambiables y hay que ofrecerlas: por
`value` es lo estable pero suele ser un identificador que nadie escribe en un
caso; por texto es lo que dice el caso —«elegir Venezuela»— y es lo que un QA
quiere escribir; por posición, solo para lo que de verdad es posicional.

`options` es lo que permite **verificar el contenido del desplegable**, que
es un caso de prueba en sí mismo: que estén los 24 estados, que no aparezca
el país dado de baja, que el orden sea el correcto. Sin esto, eso se prueba
con `eval`, y con `eval` no queda en la evidencia como se debe.

**Elegir una opción que no existe falla el paso**, diciendo cuáles había. Es
el fallo más común de una suite que envejece —una opción que el negocio
retiró— y el mensaje tiene que resolverlo sin abrir el navegador.

**Los desplegables que no son `<select>`** —los que se dibujan con `div` y
lista, que hoy son casi todos— **no se manejan con estos verbos**. Ahí se usa
`click` para abrir y `click` para elegir, como haría una persona. No se
intenta adivinar cuál es cuál: `select` sobre algo que no es un `<select>`
nativo falla diciendo exactamente eso, en vez de hacer algo raro en silencio.

**Desplazar**

    web.scroll_to(selector)      web.scroll_by(x, y)
    web.scroll_page(cuanto)      web.scroll_end()

`scroll_to` lleva el elemento a la vista y **es implícito antes de cada
acción**: hacer clic en algo fuera de pantalla tiene que funcionar sin que
nadie lo pida. Los otros tres son para lo que sí se prueba a propósito: carga
infinita, un pie que aparece al bajar, un encabezado que se pega.

**Leer**

    web.text(selector)       web.value(selector)     web.attr(selector, n)
    web.count(selector)      web.exists(selector)    web.visible(selector)
    web.all_text(selector)   web.eval(javascript)

`all_text` devuelve una lista con el texto de todas las coincidencias — es lo
que hace falta para verificar una tabla sin escribir un bucle de índices.

**Estado del navegador**

    web.cookie_set(nombre, valor, opciones)   web.cookie_get(nombre)
    web.cookie_clear()                        web.storage_set(clave, valor)
    web.storage_get(clave)                    web.storage_clear()
    web.header(nombre, valor)                 web.viewport(ancho, alto)

Inyectar una cookie de sesión es lo que permite **saltarse el login en los
otros veinte casos** y probar solo lo que se quiere probar. Sin esto, cada
caso paga tres pasos de autenticación y la suite tarda el triple.

`viewport` para probar en móvil sin otro navegador.

**Ventanas, pestañas y marcos**

    web.frame(selector)      web.frame_main()
    web.tab(indice)          web.tab_close()      web.tabs()
    web.dialog(que_hacer)

`dialog` decide de antemano qué pasa con un `alert`, un `confirm` o un
`prompt` del navegador: aceptar, cancelar, o escribir algo. Sin declararlo,
un diálogo nativo cuelga la sesión — y es de los fallos que cuestan una tarde
de encontrar.

**Capturar**

    web.shot(nombre)             web.shot_element(selector)
    web.shot_full(nombre)        web.download(selector)
    web.downloads()              web.pdf(nombre)

`shot_full` captura la página entera, no solo lo que se ve. Para una
evidencia de una tabla larga es la diferencia entre servir y no servir.

`downloads` devuelve lo que se descargó durante el paso, con su ruta — y de
ahí se verifica el archivo con los verbos de archivo que ya existen.

**Reglas que valen para todos**

- **`wait` espera a una condición, no duerme.** Es la lección de la fase T1:
  una suite con esperas fijas falla en la máquina de otro.
- **Todo verbo que actúa espera implícitamente** a que el elemento exista, sea
  visible y se pueda usar, con su tope, y lo desplaza a la vista. Sin eso, la
  gente escribe `wait` y `scroll_to` antes de cada clic y la macro se vuelve
  ilegible.
- **`eval` es la salida de emergencia**, como `run` lo es en las macros: con
  ella se alcanza lo que los otros verbos no cubren. No lleva permiso aparte
  —ya se está dentro del navegador— pero lo que hace **queda en el reporte**,
  para que se vea qué se hizo fuera del vocabulario.

### Aserciones

    assert_equal(esperado, real, mensaje)     assert_true(condicion, mensaje)
    assert_contains(texto, trozo, mensaje)    assert_visible(selector)
    assert_rows(filas, cuantas)               assert_match(texto, patron)
    assert_options(selector, lista)           assert_selected(selector, valor)

Cada una, al fallar, deja en el reporte **qué se esperaba y qué había**. Una
aserción que solo dice «falló» obliga a reproducir a mano, y eso es la mitad
del trabajo de un QA.

### Lo que ya existe y aquí se usa igual

`db.query` y `db.schema` (fase G), `api.run` y `api.request` (fase F),
`message` con acciones, `find`, `move`, `copy_file`. Con sus permisos, sin
cambios. **Esa reutilización es el producto**: el mismo archivo prepara la
base, recorre la web, verifica y avisa.

### Credenciales

`cred(nombre)` resuelve desde el Almacén de credenciales de Windows, como en
la fase F. **Nunca en el archivo**, y **nunca en la evidencia**. Para cuentas
de servicio, variable de entorno, igual que en F.

---

## 9. Lo técnico

**Solo CDP, y un navegador.** El protocolo de depuración de Chromium es
WebSocket a `localhost` más JSON. WebDriver de Firefox es otro protocolo
entero —dos implementaciones para una función— y `geckodriver` es un binario
aparte, versionado contra Firefox, que hay que descargar: choca con la octava
regla. Firefox se reconsidera cuando un cliente lo pida y pague.

> **Decidido: se escribe aquí, y no hay dependencia nueva.**
>
> CDP necesita WebSockets, que era la dependencia que había que decidir antes
> de escribir nada. Las tres opciones eran Qt WebSockets, una biblioteca de
> terceros vendorizada, o escribirlo.
>
> Se escribe, sobre `QTcpSocket`, que **ya está**: la ventana enlaza
> `Qt6::Network` por la tubería con nombre. Las razones, en orden:
>
> - **El caso es el más estrecho posible.** `ws://` a `localhost`, un solo
>   par, sin TLS, sin proxy, sin compresión negociada. Las partes difíciles de
>   RFC 6455 son exactamente las que no hacen falta.
> - **Qt WebSockets no está instalado** en el Qt 6.8.3 de aquí: es un módulo
>   aparte del instalador. Sería añadirlo en cada equipo y una DLL más en el
>   MSI, para algo que cabe en un archivo.
> - **La octava regla queda intacta y literal.** No se descarga nada.
> - **Y se puede probar sin navegador.** El troceador de tramas come y suelta
>   arrays de bytes, así que las tramas raras —una fragmentada, una de control
>   en medio, una que declara ocho exabytes— se prueban con una tabla, que es
>   como se prueba lo que decide algo.
>
> Lo que queda del lado del navegador es el enchufe y arrancar Chromium, y eso
> sí necesita un Chromium delante para probarse.

**En su proceso** (`lemon-web`), como todo lo que puede tardar. Un navegador
que no responde no congela la ventana. Se le mata al terminar la macro, pase
lo que pase — un Chromium huérfano con un perfil de pruebas es basura que se
acumula.

**El navegador va embutido.** Decisión cambiada: antes decía usar el Chrome o
el Edge que la máquina ya tuviera. Lo que la cambia es que **una herramienta
de automatización que depende de lo que el equipo tenga instalado no está
completa**.

Lo que se rompe si no va embutido no es un detalle: una suite que pasa en el
equipo de quien la escribió y falla en el agente de integración porque allí el
Edge es tres versiones más viejo. El navegador es parte del sistema bajo
prueba, así que **qué navegador y qué versión** es parte de la evidencia (§6),
y eso solo se puede prometer si lo pone Lemon.

Se sigue buscando el del sistema si el embutido no está —un desarrollador que
clona el repositorio no tiene por qué bajarse 150 MB para correr una prueba—
pero lo que se entrega lleva el suyo.

**Y esto no rompe la octava regla, la refuerza.** Embutir es lo contrario de
descargar: no se baja nada en tiempo de ejecución. Lo que sí hay que apagar es
lo que Chromium hace por su cuenta —el actualizador de componentes, la
telemetría, la navegación segura— y de eso van la mitad de los argumentos de
arranque. Sin apagarlos, quien mirase el proxy vería tráfico que Lemon no
pidió, y la regla seguiría siendo verdad sin parecerlo.

Lo que se paga, con las cifras de verdad: el instalador pasa de **67 MB a
232 MB**, y en disco son 393 MB. Es más de lo que se estimó al decidirlo (150
MB) por una razón concreta: una compilación de instantánea del proyecto
Chromium **no está optimizada para tamaño** —sin optimización guiada por
perfiles, sin las banderas de una entrega oficial— y `chrome.dll` pesa 314 MB
donde el de Google pesa unos setenta. La alternativa que pesa la mitad es
Chrome for Testing, y esa no se puede redistribuir.

Y se paga también que un Chromium embutido envejece: hay que subirlo cuando
salga un fallo de seguridad que importe, y eso es una tarea de mantenimiento
que antes no existía.

Lo que **no** se paga, y es la mitad del motivo: ya no hace falta que la
máquina tenga nada. Una suite corre igual en el equipo de quien la escribió que
en el agente de integración.

---

## 10. Grabar recorridos

> **Decidido: fuera de la primera versión, y en su lugar el ayudante de P.9.**

La grabación produce selectores frágiles —el `div` séptimo de la tercera
tabla— y la gente los deja tal cual, así que la suite se rompe con el primer
cambio de maquetación y la herramienta se lleva la culpa.

Lo que sí resuelve la grabación es traer al QA manual, que es mucha gente. La
forma barata de conseguir eso sin el problema: **un ayudante que señale un
elemento en el navegador y devuelva el selector** — y que prefiera el
`data-testid` sobre el XPath cuando exista. Resuelve casi toda la fricción y
no genera código que nadie mantiene.

Grabación completa, después, y con el editor de la fase 2.5 delante para que
lo generado se pueda leer y arreglar.

---

## 11. Cómo se reparte

| | qué | acepta cuando |
|---|---|---|
| **P.1** | **Hecho, y empaquetado.** `lemon/Tramas.h` (18 casos) y `web/` —`lemon-web-core` y `lemon-web`— con 12 casos en `tst_navegador.cpp`, dos contra un navegador de verdad. El Chromium que se entrega está en `third_party/chromium`, lo copia CMake y lo recoge el instalador. El proceso del navegador y CDP. Arrancar, ir a una dirección, cerrar. Perfil limpio. | Una macro abre una página y la cierra, sin que Lemon se entere de nada. |
| **P.2** | **Hecho.** `web/Guardia.h` y el enganche automático a cada pestaña, con 14 casos en `tst_guardia.cpp` y dos contra un navegador. La lista se cumple **interceptando cada petición**, no solo la navegación. El permiso de navegador: pedirlo, enseñarlo, hacerlo cumplir, y los dominios interceptados. | Una macro que intenta un dominio no declarado se corta con un mensaje que se entiende. |
| **P.3** | **Hecho.** `lemon/Selectores.h`, 13 casos en `tst_selectores.cpp`. El lenguaje de selectores: detección por forma, prefijos explícitos, `>>`, `nth`, con nombre. | El mismo elemento se alcanza por XPath, por CSS, por texto y por nombre, y los cuatro fallan igual de claro cuando no está. |
| **P.4** | **Hecho.** `lemon/CasoDePrueba.h` (10 casos) y `step` en el intérprete, que envuelve la función y por eso puede seguir tras un fallo. La captura al terminar cada paso la pone `web/CorredorDePie.cpp`. `case`, `step`, `expected`, `actual`. Tiempo, captura y continuación tras un fallo. | Una macro de cinco pasos con el tercero roto ejecuta los cinco y los reporta, con los no ejecutados visibles. |
| **P.5** | **Hecho.** `web/Pagina.h` con los verbos de §8, `web/GuionDeBusqueda.h` que ejecuta el plan dentro de la página, y `lemon/Afirmaciones.h`. 20 casos contra un navegador en `tst_pagina.cpp` y 9 sin él en `tst_afirmaciones.cpp`. Los verbos de navegador y las aserciones. | Un recorrido de login completo, con verificación contra la base. |
| **P.6** | **Hecho.** `lemon/Evidencia.h`, con el enmascarado y el tope de filas probados en `tst_informe.cpp`. La evidencia: inyección a mano, adjuntado automático, enmascarado y topes. | Una consulta y su resultado salen en el paso donde se hicieron, y una credencial no sale en ningún sitio. |
| **P.7** | **Hecho** en HTML y JSON; el PDF sale imprimiendo el HTML con el navegador que ya está. `lemon/Informe.h`, 18 casos. El reporte: HTML, PDF, JSON, logo, configuración de qué se captura. | Un cierre de sprint de verdad sale del reporte, sin retocar nada a mano. |
| **P.8** | **Hecho.** `web/CorredorDePie.h`, y `lemon pie run <archivo>` en la consola —que no levanta la ventana: lo que se lanza desde un agente de integracion es esto, y ahi no hay escritorio—. El interprete sigue en su proceso: `lemon-macro` corre el Lua y el corredor atiende lo que pide. `lemon pie` en la consola, funcionando sin la ventana. | La suite corre desde un agente de integración continua y devuelve el código de salida correcto. |
| **P.9** | **Hecho.** `web/Sugerencia.h` decide qué selector proponer —14 casos— y `lemon-web --ayudante` lo enseña señalando en el navegador. El ayudante de selectores. | Alguien que no escribe Lua señala un botón y pega el paso. |

---

## 12. Lo que no hace

- **No se dispara solo.** Nunca. Para eso está el planificador de la empresa
  llamando a la consola.
- **No paraleliza.** Una macro a la vez, como en Lemon. Varias sesiones de
  navegador a la vez multiplican los estados posibles por nada, y el caso de
  uso —un QA revisando un flujo— no lo pide.
- **No hay grabación completa** en la primera versión.
- **No hay Firefox** ni Safari.
- **No adivina con los desplegables falsos.** Falla claro y manda a `click`.
- **No es una herramienta de gestión de casos.** No sustituye a Jira ni a
  TestRail; produce la evidencia que se adjunta ahí.
- **No mide rendimiento web.** Ni Lighthouse, ni métricas de carga. Es otra
  herramienta y otro producto.

---

## 12.bis Lo que se aprendió construyéndolo

Cuatro cosas que el diseño no decía y que solo aparecen con el navegador
delante. Están escritas porque la siguiente persona las va a encontrar igual.

**Una pestaña creada con su dirección ya viene navegando.** `Target.createTarget`
con una URL arranca la carga antes de que la guardia exista en esa sesión, así
que la primera petición —justo la de la dirección a la que iba— se escapa. Y no
se ve: la guardia decía «cero peticiones» y eso se lee **exactamente igual** que
«todo permitido». Se abre en blanco, se pone la guardia, y después se navega.

**`waitForDebuggerOnStart` no es un detalle.** Sin él, una pestaña nueva carga
antes de que `Fetch` esté encendido en su sesión. Es la misma fuga por otra
puerta.

**Un Edge recién arrancado habla con seis servicios sin que nadie se lo pida.**
La primera corrida de la guardia paró dieciséis peticiones a `msn.com` que no
las había pedido nadie. Por eso van los argumentos que apagan el actualizador de
componentes, la telemetría y la navegación segura: sin ellos «compruébalo con un
proxy» seguiría siendo verdad y **dejaría de parecerlo**.

**Una página `data:` no tiene origen**, y sin origen el navegador apaga
`localStorage` y las cookies. Una prueba montada sobre `data:` no está probando
una página de verdad.

**Y la que costó datos de verdad: matar al padre deja vivos a los hijos.**
`terminate()` en Windows manda `WM_CLOSE` a las ventanas del proceso, y **en
modo sin ventana no hay ninguna**, así que no hacía nada y siempre se acababa en
`kill()`. Un Chromium son unos veinticinco procesos: matar al padre los deja
huérfanos, y un huérfano no es basura parada — sigue cargando páginas y gastando
datos, sin ventana y sin que nada lo diga. Veinte corridas dejaron **498
procesos** vivos y 3,3 GB de perfiles que no se pudieron borrar porque los
tenían cogidos.

De ahí salen las cuatro capas de §3.6, y la lección detrás de las cuatro: **una
promesa que depende de que todo vaya bien no es una promesa.**

---

## 13. Antes de empezar

1. ~~**La fase G cerrada**~~ — estaba: `db.query` y `db.schema` existen.
2. ~~**La dependencia de WebSockets decidida**~~ — hecho: se escribe aquí,
   sobre `QTcpSocket`, sin dependencia nueva (§9).
3. ~~**La decisión de grabar**~~ — hecho: fuera de la primera versión, con el
   ayudante de selectores en su lugar (§10).
4. ~~Y el formato del reporte~~ — hecho, y **escrito desde el diseño**: la
   estructura de §7 llevada a `lemon/Informe.h`, sin portar una línea de código
   escrito dentro de otro contrato. Es higiene, y ahorra una conversación
   incómoda si alguna vez la hay.