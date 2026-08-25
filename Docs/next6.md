# Lemon — Fase W: las herramientas, y el Workflow

Lo acordado con el usuario, escrito antes de tocar código para que las decisiones
no dependan de acordarse de una conversación.

## 0. Los prefijos

Decididos y cerrados:

| prefijo | qué abre |
|---|---|
| `>` | comandos de PowerShell *(ya existe)* |
| `/` | macros |
| `#` | base de datos — una consulta SQL escrita en la barra |
| `@` | peticiones a APIs |

**Con símbolo, nunca palabra suelta.** Si `db` a secas fuera un prefijo, quien
busque un archivo llamado `db-backup.zip` deja de encontrarlo. Por eso `>` es un
símbolo desde el principio, y por eso estos tres también.

## 1. Lo que ya está hecho

**Las macros salen al escribir su nombre.** Antes hacía falta marcarlas con la
estrella y eso las dejaba invisibles: quien escribía el nombre exacto de una
macro suya no encontraba nada, y no había forma de deducir que faltaba marcarla.
Ahora escribir su nombre **es** decir que la quieres. Con la barra vacía sigue
mandando la estrella: la lista de arranque es la de los favoritos.

**Las peticiones guardadas salen justo debajo de las macros.** Antes no salían
por ningún lado: existían en la configuración y en la consola, y desde la barra
no había forma de llegar a ellas. En la fila van **solo el nombre y el verbo**:
ni la dirección entera ni las cabeceras, que es por donde pasan los tokens.

## 2. El editor de peticiones

**Sin archivo `.lemonapi`.** Una petición se define dentro de Lemon, por partes,
como en Postman: dirección, verbo, parámetros, cabeceras, autenticación, galletas
y cuerpo. El archivo sigue valiendo para importar y exportar, pero deja de ser la
única forma de crear una.

Va primero porque **el Workflow se apoya en él**: sin un sitio donde definir una
petición con sus partes, no hay pasos que encadenar.

Lo que no cambia: **la contraseña, el token y el JWT no viven aquí**. Lo que se
guarda es el *nombre* de la credencial; el valor está en el Almacén de Windows y
se resuelve en el proceso que sale, que es el único que lo ve.

## 3. El Workflow

Encadenar macros, SQL y peticiones, con las dependencias resueltas solas. Es lo
que no tiene nadie más: los tres sueltos existen en muchos sitios; los tres
encadenados, no.

### Cómo se escribe

**Dos mecanismos, y conviene no mezclarlos.**

*Sustitución en el sitio*, siempre delimitada y anidable:

```
body:
  id: {{ db:ventas → select id from clientes where nombre = {{ macro:getMyName }} }}
```

Delimitar no es capricho: `#Select id from X where name = /macro` no se puede
analizar sin adivinar dónde acaba el SQL, porque lleva espacios y porque la
referencia a la macro está **dentro** de la consulta.

*Variables con nombre*, que es el mecanismo potente:

```
params:
  Authentication: {{ auth.token }}
```

### Qué devuelve cada cosa

Para meter un paso dentro de otro hace falta un **valor**, no una tabla:

- **SQL en línea** → la primera columna de la primera fila. Si devuelve más,
  **falla y lo dice**, en vez de coger una al azar.
- **Petición** → un camino dentro del JSON: `{{ auth.token }}`.
- **Macro** → lo que retorna.

### El orden lo decide el grafo

Cada paso declara lo que produce; cada `{{x}}` declara lo que consume; Lemon
ordena solo. Así `Authentication = {{ auth.token }}` funciona sin escribir el
orden: falta `auth.token`, se ejecuta `auth`, y luego el que lo pide.

**Dos pasos que producen el mismo nombre, y los ciclos, son error al guardar el
workflow**, no al ejecutarlo. Un error que solo aparece a mitad de una vuelta ya
ha hecho la mitad de las llamadas.

### Y la seguridad, que es lo que decide si esto se puede usar

Resolver dependencias solo significa que **un `POST` o un `DELETE` puede
dispararse porque otro paso mencionó su resultado**. Tres reglas:

**El plan se enseña una vez, al principio.** Los pasos, en orden, con verbo y
destino. Y **confirmación aparte solo en los que escriben** —`POST`, `PUT`,
`DELETE`, o SQL que no sea `SELECT`—. Los `GET` y los `SELECT` van dentro del
plan y no vuelven a preguntar: ocho cuadros seguidos entrenan a pulsar Enter sin
leer, que es peor que no preguntar.

**El bypass vale en todas partes menos en producción.** Cada entorno lleva ya su
interruptor de producción —un interruptor y no el nombre, para que funcione con
`prod`, `prd` o `canary`—. Ahí siempre se pregunta, y no hay ajuste que lo quite.
Un «no preguntes más» global sería inútil justo el día que alguien sí tiene esas
credenciales.

**La confirmación no enseña el valor.** Dice «va con la credencial `api-ventas`»,
nunca `Bearer eyJhbGci…`: si no, la propia protección es la fuga, y queda en
pantalla, en las capturas y en cualquier grabación. Es la misma regla que ya
cumplen las peticiones y el SQL.

**Los valores viven en memoria y solo mientras dura la vuelta.** Un `{{token}}`
es una credencial: no va a disco, no entra en la cola del portapapeles y no entra
en el registro. El registro apunta **qué se pidió**, nunca qué volvió.

**Y los permisos componen, no se saltan.** Una macro declara `-- requires:
net(...), db(...)`. Un workflow no puede ser la puerta trasera que le da a una
macro el acceso que no declaró.

### Lo que queda por decidir

- ¿`{{TOKEN}}` es «la variable TOKEN» o «el campo `token` del paso `auth`»? Lo
  segundo es más explícito y evita los choques de nombres.
- ¿Un workflow puede llamar a otro workflow?
- ¿Se escribe en el editor de las macros o en uno propio, por pasos?

## 4. Decir que todo esto existe

Hoy la barra vacía no enseña nada, y no hay forma de deducir que existen los
prefijos ni cómo se escribe una macro, un SQL o una petición. Hace falta:

- Una línea de pistas con la barra vacía.
- **Un panel de ayuda con puerta visible en la ventana**, que abra en el
  navegador un documento con todas las secciones y **capturas**.
- Y que el recorrido de bienvenida lo cuente.

La wiki ya se genera sola de los cinco documentos, en los dos idiomas. El panel
de ayuda no hay que escribirlo de cero: hay que darle una puerta y ponerle
capturas.

**Y las capturas las hace el arnés de casos de interfaz**, que ya sabe manejar la
ventana paso a paso y tiene un verbo `screenshot`. Así ninguna captura puede
quedarse vieja: si la interfaz cambia y la captura no, el caso se pone rojo. Las
capturas hechas a mano se pudren en dos semanas.

---

## Resuelto: qué devuelve cada paso

**`{{paso.pieza}}`, la misma forma para las tres cosas.** Quien aprende
`{{auth.token}}` ya sabe escribir `{{ventas.id}}` y `{{miMacro.resultado}}`.

### La petición

La respuesta es un objeto y se saca la pieza que se diga, por su camino:
`{{auth.token}}`, `{{cliente.data.id}}`. Si el camino no existe en lo que
contestó, **para y lo dice**: seguir con vacío manda una llamada a medias.

### La macro

**Tiene que devolver un valor.** Una macro que no devuelve nada no se puede usar
como paso, y eso se dice **al guardar el workflow**, no a mitad de la vuelta.

### La consulta

Una consulta no es un objeto: tiene filas y columnas, y para dar un valor hay que
resolver las dos. **La columna la dice quien escribe. La fila no se adivina.**

| lo que devuelve | qué pasa |
|---|---|
| una fila | vale, ese es el valor |
| ninguna | para y lo dice |
| varias | para y dice cuántas |

**Por qué no se coge la primera.** Coger la primera de siete y seguir como si nada
es la clase de fallo que nadie ve: el workflow funciona, manda el `POST`, y va con
el cliente equivocado. No hay forma de enterarse mirando el resultado.

**Y quien quiera la primera la pide**, con `LIMIT 1`, que es SQL de siempre y lo
escribe él. Lemon no inventa una regla: se niega a adivinar y señala la
herramienta que ya se conoce.

`{{ventas}}` sin columna vale **si la consulta trae una sola columna**: ahí no hay
nada que adivinar. Si trae varias, para y dice cuáles hay.

### Lo que queda fuera, dicho para que no parezca un olvido

**Repetir un paso por cada fila** —un `POST` por cliente— es otra cosa: abre el
grafo a bucles, con su propio plan y sus propias confirmaciones. Es el siguiente
escalón y probablemente haga falta, pero meterlo a la vez sería construir dos
cosas y hacer mal las dos.

## Y lo cambiado por el camino

**Sin `WHERE` solo se para contra producción.** Se paraba en todas partes y era
pasarse: vaciar una tabla en desarrollo es lo que se hace todos los días. Una
regla que impide lo normal donde es normal enseña a buscarle la vuelta —`WHERE
1=1`—, y a una regla a la que se le busca la vuelta ya no protege en ningún sitio.
