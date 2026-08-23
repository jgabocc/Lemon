# Lemon — de la 2.4 a las bases de datos

Este documento es el encargo de todo lo que queda hasta la fase de
rendimiento. Se trabaja **en bucle**: una fase, se cierra entera, se pasa a
la siguiente. No se adelanta trabajo de una posterior.

Manda `Lemon.md`. `MACROS.md` es la especificación de la fase 2. Este
documento no repite lo que dicen; añade lo que no está en ellos y lo que se
ha aprendido por el camino.

**Antes de empezar**: la 2.3 y el arreglo de la prueba que oscila van en su
propio encargo y tienen que estar cerrados.

---

## Cómo se cierra una fase

Ninguna fase está terminada hasta que las seis cosas están hechas:

1. **Las pruebas verdes**, incluida la suite con el tráfico saliente cortado.
2. **Casos de `lemon test`** para todo lo que toque la ventana. No basta con
   el núcleo: la fase A se dio por terminada con el núcleo verde y su
   selector no se veía nunca.
3. **La pregunta obligatoria** de `Lemon.md` §7, una por prueba nueva:
   *¿esta prueba fallaría si la función no funcionara?* Con canario donde no
   sea evidente.
4. **`PROGRESS.md`** con lo medido y lo decidido, incluida cualquier decisión
   que se aparte de la especificación — y en ese caso, **enmienda también la
   especificación**. Una decisión que la contradice y vive solo en un
   comentario del código es el caso de la ventana de 980 px.
5. **`ESTADO.md` y `ESTADO.en.md`** al día, y `MACROS.md` §9 marcando la
   subfase si es de la fase 2.
6. **La wiki regenerada**, y comprobado que lo nuevo aparece solo. Si hay que
   tocarla a mano, eso es un fallo de la wiki y se arregla ahí.

Y al terminar cada fase, un informe: **qué mediste y qué encontraste que
este documento no cubría.**

## El modo de fallo que hay que ir a buscar primero

Ha salido cinco veces, siempre igual: **una prueba que existe, está verde, y
mide el envoltorio en vez de la cosa.**

- El guardián de textos miraba `QStringLiteral` y no `tr()` — 72 frases en
  un solo idioma.
- Las 383 del núcleo no tocaban la ventana — el selector de destinos no se
  veía nunca.
- El par de capturas del reporte no se probaba en ninguna ejecución real.
- La prueba de la wiki comparaba nombres de archivo, no contenido — cuatro
  páginas «inglesas» estaban en español.
- El barrido de red se libró de la lista de archivos y se quedó con una de
  carpetas.

En cada fase, antes de darla por buena, búscalo.

## Cuándo parar y preguntar en vez de decidir

- **Una dependencia nueva.** Versión, procedencia y dónde va la licencia no
  se eligen solas. Pasó con Lua y estuvo bien parar.
- **Una decisión de producto que este documento deja abierta.** Están
  marcadas como *decisión abierta*.
- **Algo que contradiga `Lemon.md` o las reglas que no se negocian.**
- **Una prueba que empiece a oscilar.** No se normaliza: se arregla o se
  marca como límite conocido, con su cifra.

---

# FASE 2 — lo que queda

## 2.4 — La macro entre los resultados

`MACROS.md` §8 y §9. Acepta cuando se crea una macro, se le pone alias, se
escribe el alias y corre.

Guardarlas, que salgan entre los favoritos con su nombre y su icono, y que
el alias las lance como cualquier favorito. Nada nuevo que aprender: cae en
piezas que ya existen.

**Enter sobre una macro no es Enter sobre un archivo.** Abrir un `.txt` que
no querías es molesto; ejecutar una macro que borra cosas, no. El pie ya
dice en todo momento qué hará Enter, y ahí se resuelve la mitad. La otra
mitad:

- Una macro con permiso de **borrar** o con **`run`** se distingue a simple
  vista en la fila. §5 ya pide un símbolo para `run` en la lista de macros;
  extiéndelo a la fila de resultados.
- Y pide confirmación antes de ejecutarse. El botón que **no** ejecuta es el
  elegido de entrada, como en el borrado definitivo de la fase 6.

**Grupo propio.** Los grupos están separados a rajatabla —aplicaciones,
carpetas y archivos nunca se mezclan— y una macro no es ninguna de las tres.
Cabecera propia con su contador.

> **Decisión abierta:** ¿el grupo de macros aparece siempre al buscar, o solo
> las que son favoritas? Si toda macro sale en los resultados, escribir
> «ordenar» mezcla archivos con algo que *hace* cosas. Decide y escríbelo en
> `MACROS.md` §8 antes de implementarlo.

**Pruebas.** Casos de `lemon test` para: la macro entre los favoritos, el
alias lanzándola, la confirmación de una macro con permiso de borrar, y que
el símbolo se vea en la fila. Y que una macro sin permisos peligrosos **no**
pida confirmación — si lo pide todo, nadie lee ninguna.

## 2.5 — El editor

`MACROS.md` §8 y §9. Acepta cuando se crea, se prueba, se edita y se borra
una macro sin salir de Lemon.

**Esto no se recorta.** Es donde alguien escribe código dentro de un
producto por el que paga, y es lo que se le enseña a una empresa.

### Resaltado: la gramática se copia, el motor es nuestro

No se inventa la descripción de Lua. La gramática TextMate que usa VS Code
—licencia permisiva, y describe Lua, no VS Code— resuelve justo lo que se
hace mal a mano: las cadenas de corchetes largos con niveles (`[[`, `[==[`),
los comentarios de bloque, los hexadecimales y los flotantes con exponente.

**Se lee como especificación, no se ejecuta.** Su motor es Oniguruma sobre
JavaScript dentro de Electron, y usa construcciones que Qt no soporta;
traérselo sería una dependencia enorme para un editor de macros. Las reglas
se aplican con `QSyntaxHighlighter`, que ya está. Anota de dónde salieron las
reglas y su licencia.

Se resalta: palabras clave, cadenas (las tres formas), números, comentarios
de línea y de bloque, y **la tabla `lemon` con sus verbos distinguidos del
resto** — eso enseña la superficie disponible sin leer documentación.

### Autocompletado: solo la tabla `lemon`, filtrado por permisos

IntelliSense de Lua entero es un servidor de lenguaje aparte y no hace falta.
Lo que importa aquí lo define Lemon: **escribir `lemon.` saca los verbos**,
con su descripción y su permiso al lado, desde el catálogo de textos. La
lista ya existe: es la misma con la que se hacen cumplir los permisos.

Y lo que lo hace valioso: **filtra por lo que la macro declaró arriba**. Si
solo pide leer, los verbos de mover salen apagados con la razón al lado. El
autocompletado pasa a ser la explicación del modelo de permisos.

Para Lua base —`for`, `ipairs`, `#`, `string`, `table`— una lista fija basta:
el lenguaje es pequeño y no cambia.

### El resto

- **Errores donde están.** Lua da línea y columna: se marcan en el editor, no
  se escupen como texto al final. Un error de sintaxis se ve antes de
  ejecutar.
- **Números de línea**, y el `end` o el paréntesis que cierra, resaltado.
- **La línea de permisos se entiende mientras se escribe**: al declarar uno,
  que se vea reconocido. Un permiso mal escrito no puede descubrirse al
  guardar.
- **Probar sin guardar**, como pide §8.
- Paleta y tipografías de Lemon. JetBrains Mono ya está empaquetada.

El resaltador de PowerShell se queda donde está. Son dos lenguajes y dos
resaltadores; compartir uno daría un resultado mediocre en los dos.

## 2.6 — `lemon macro` en la consola

`MACROS.md` §8 y §9. Acepta cuando todo lo de la ventana se puede hacer desde
una consola.

`run`, `list`, `add`, `stop`, y lo que haga falta para los permisos. `--json`
en todas, códigos de salida coherentes, canónicas en inglés con alias en
español. La regla del primer documento sigue en pie: lo que se puede en la
ventana se puede en la consola.

**Los permisos desde la consola son el punto delicado.** No puede haber una
puerta trasera que conceda sin la pantalla. Una macro sin permisos concedidos
lanzada desde la consola **se rechaza y dice cómo concederlos**; no los
concede por estar en la consola, y menos aún con una bandera.

**Y tiene que funcionar sin la ventana**, como se decidió para `api` y `db`:
en un servidor de integración no hay sesión gráfica. Si la tubería no
responde, ejecuta en el propio proceso.

## 2.7 — Los ejemplos

`MACROS.md` §9 y §11.2. Acepta cuando alguien que instala Lemon puede leer
una, entenderla y cambiarla.

Cuatro o cinco, **puestas pero apagadas**. Son la primera impresión del
lenguaje: se escriben para ser leídas —comentadas, cortas, resolviendo algo
que de verdad se hace—, no para lucir lo que el intérprete aguanta.

Ninguna con `run`. Los comentarios en el idioma de cada catálogo; el código,
no.

## 2.8 — `run`, la salida a PowerShell

`MACROS.md` §5 y §11.4. Va la última a propósito: con esto una macro alcanza
todo Windows, y es todo el riesgo junto.

- **Permiso propio**, con aviso distinto al concederlo.
- **Nunca se concede en silencio**, ni siquiera al reeditar la macro (§6).
- **Símbolo visible** en la lista de macros y en la fila de resultados.
- Va por el puente de PowerShell que ya existe, con su salida en vivo y sus
  barras. No se monta nada nuevo.

**Pruebas.** Que una macro con `run` no pueda ejecutarse sin que alguien
haya visto la pantalla y concedido; que reeditar vuelva a preguntar; y que
`Escape` corte igual que corta un comando.

---

# FASE B — Permisos en el índice

Hoy el índice es de la máquina y la consulta no filtra. En un equipo con
varios usuarios —RDP, VDI, un servidor compartido— alguien vería rutas que no
le corresponden, y una ruta ya dice cosas.

- **Filtrado al consultar, no al indexar.** El índice sigue siendo uno solo.
- Se comprueba el permiso efectivo de lectura del usuario que consulta sobre
  la carpeta contenedora, con caché por carpeta e invalidación cuando el
  diario de cambios reporta un cambio de seguridad.
- **Mide el coste por tecla antes y después.** Si añade más que unos pocos
  milisegundos sobre lo actual, cambia de enfoque: la latencia de escritura
  es una promesa de producto, y ahora mismo va justa.
- Prueba con **dos usuarios reales** y carpetas denegadas, no con simulacros.

---

# FASE C — Unidades de red

La tabla maestra y el diario de cambios no existen en `\\servidor\ruta`. Hace
falta un segundo motor, no un parche del primero.

- `ReadDirectoryChangesW` para lo que cambia estando conectado, más un
  barrido de reconciliación al reconectar.
- **Columna de origen** en `entradas`: local o remoto, con el recurso. El
  usuario ve «en el servidor», no una letra de unidad (regla 5).
- **Desconexión**: los resultados remotos se marcan como no disponibles, no
  desaparecen, y Lemon **no se congela nunca** esperando la red. Regla 3 a
  rajatabla: el motor remoto vive en su proceso.
- **Contenido por dentro apagado de fábrica en remoto** —leer 200 GB por SMB
  no es aceptable—, encendible por carpeta.
- Se configuran **carpetas concretas**, no discos enteros.

---

# FASE D — Política y despliegue

Sin esto, ningún departamento de TI despliega Lemon.

- **Capa de política** por encima de las opciones de configuración: se lee de
  `HKLM`, gana siempre sobre la del usuario, y lo que fija la política se
  muestra deshabilitado con una frase llana («lo decide tu empresa»).
- **Plantillas ADMX** para lo que un administrador querría apagar: comandos,
  portapapeles, LemonShot, contenido por dentro, carpetas excluidas, macros.
- **MSI con propiedades** para instalación silenciosa:
  `msiexec /qn COMMANDS=0 CONTENT=0 FOLDERS="D:\Trabajo"`.
- **Registro de acciones** a un archivo estructurado por día: qué se ejecutó,
  qué se borró o mandó a la papelera, qué destino se abrió, qué macro corrió.
  Sin contenido de archivos, sin lo copiado. Rotación y tope de tamaño.
- **Idioma fijable por política.**

La octava regla sigue mandando: el catálogo remoto de `install` es una
dirección que la empresa configura, y sin configurar no hay ninguna.

---

# FASE D2 — Auditoría del portapapeles

Una empresa quiere saber si salió información de un equipo. La respuesta
fácil —guardar lo copiado— es inaceptable: por el portapapeles pasan
contraseñas, y un registro con contenido es un almacén de credenciales en
texto plano en cada máquina. Cifrarlo no lo resuelve; un registro de
auditoría se lee, así que la llave está disponible por definición.

**Las reglas 6 y 7 no se tocan.** Lo copiado no se escribe a disco. Nunca.
Ni cifrado.

## Qué se registra

Por cada entrada al portapapeles: fecha y hora, usuario, equipo; aplicación
de origen; tipo (texto, imagen, archivos); tamaño; para archivos, la cantidad
y las **extensiones**, no las rutas; **hash truncado** (SHA-256, primeros 12
caracteres) para texto y archivos; y la clasificación, si algún patrón
coincidió, y si se bloqueó.

Y nada más. Ni una muestra, ni los primeros caracteres. **Si al revisar el
código aparece cualquier fragmento de lo copiado en el registro, la fase está
mal hecha.**

## Patrones y bloqueo

El énfasis es impedir, no anotar. La auditoría es forense; Lemon está en el
camino y puede evitar que entre a la cola.

- Evaluación **en memoria**, antes de encolar. De fábrica, nada encendido.
- **Los patrones se declaran en la política, no van fijos en el código.** Cada
  país tiene su documento de identidad y no vamos a perseguirlos uno a uno.
- De serie, los que no dependen del país: tarjeta de crédito con verificación
  de Luhn, IBAN, y claves de servicios conocidos (AWS, GitHub, Stripe,
  bloques de clave privada). Los documentos nacionales se añaden por
  expresión regular en la política.
- Al bloquear, Lemon lo dice **en el pie**, en lenguaje llano, sin nombrar el
  patrón. Sin avisos del sistema (regla 4).
- Afecta solo a Lemon Clipboard. El `Ctrl+V` de Windows sigue intacto.

## Retención y protección de datos

El registro guarda usuario y equipo: eso es tratamiento de datos personales,
y en Europa hay que poder responder por ello.

- **Retención con tope obligatorio**, configurable por política, con un máximo
  de fábrica de 90 días. Vencido, se borra.
- `lemon audit purge --user <usuario>` para una solicitud de supresión, y
  `lemon audit export --user <usuario>` para una de acceso.
- Opción de registrar el usuario como identificador seudónimo estable.
- El manual del administrador dice con qué finalidad se registra y cuánto se
  conserva. Un cliente europeo lo va a pedir por escrito.

## Formato

Un archivo por día, una línea JSON por evento. Opción de escribir también al
Visor de eventos, apagada de fábrica. `lemon audit list|export`, con `--json`.
Pensado para que un agente de DLP ajeno lo consuma: si un cliente necesita
auditoría de contenido completo, necesita un DLP de verdad y nos integramos
con él; no nos convertimos en uno.

## Pruebas

- Copiar algo marcado como reservado no genera **ni siquiera línea de
  auditoría**.
- **El registro nunca contiene el texto copiado**: copiar una cadena única y
  buscarla en todo el directorio de datos.
- Luhn: un número de 16 dígitos inválido no se marca.
- Rotación, tope de tamaño y caducidad de la retención.
- Coste de evaluar los patrones sobre un texto de 10 MB.

---

# FASE F — Peticiones a APIs

Depende de la fase 2 (Lua) y de la fase A.

## Qué es

No es un cliente HTTP con pestañas. Postman existe y es gratis. Lo que nadie
más puede hacer es que **una petición guardada sea una entrada más del
índice**: se escribe «crear cliente» en la barra y ahí está, junto a los
archivos, ordenada por lo que más se usa.

## Dónde se define

En la ventana. La configuración ya se renderiza dentro del panel; el modo API
añade sus secciones ahí, no una ventana nueva. Se puede **exportar** a un
archivo `.lemonapi` (texto plano, formato tipo `.http` para que los editores
lo coloreen) y versionarlo en Git. Cuando el archivo existe, se indexa como
cualquier otro. Los dos caminos valen; ninguno es obligatorio.

Una carpeta de peticiones en un compartido de red (fase C) es el catálogo de
APIs de la empresa, sin construir catálogo ninguno.

## Cabeceras y entornos

**Conjuntos de cabeceras reutilizables** con nombre (`json`, `nuestra-api`,
`auth-corporativo`). Una petición referencia uno o varios y puede sobrescribir
cabeceras sueltas. Sección propia en configuración: crear, editar, duplicar.
Es una lista, no un editor.

**Entornos** con nombre, dirección base y variables, elegidos al disparar. Los
de fábrica en inglés (`development`, `staging`, `production`), renombrables.
**La marca de producción es un interruptor, no el nombre** — así funciona
igual con un entorno llamado `prod`, `prd` o `canary`.

## Credenciales

Los tokens **no van en el archivo ni en la configuración exportable**. Van al
Almacén de credenciales de Windows; la petición referencia el nombre. Sin
excepción: un archivo con un token de producción termina en un repositorio en
dos semanas.

- `lemon api cred set <nombre>` pide el valor sin mostrarlo.
- Se resuelve en memoria al disparar. No aparece en el registro, ni en
  pantalla, ni en el archivo temporal de respuesta.
- **Para cuentas de servicio**, donde el almacén por usuario no sirve: se
  resuelve desde `LEMON_CRED_<nombre>` solo si no hay nada en el almacén. El
  nombre admite solo ASCII y guion bajo — un agente de CI en Linux no acepta
  variables con tildes.

## Verbos destructivos

La barra entrena a escribir rápido y pulsar Enter sin mirar. Excelente para
buscar, peligroso para `DELETE`.

- `GET` y `HEAD` disparan directo.
- `POST`, `PUT`, `PATCH`, `DELETE` pasan por el modo de vista previa que ya
  existe para comandos: verbo, destino, entorno y cuerpo. Enter confirma.
- Contra un entorno marcado como producción, exige **escribir el nombre del
  entorno**, no un Enter más.
- Todo disparo va al registro de la fase D: quién, cuándo, verbo, dirección,
  entorno, código de respuesta. **El cuerpo no**; ahí van datos de clientes.

## La respuesta

Modo nuevo de la ventana, con la misma barra, la misma lista, el mismo pie.

- **El árbol es la lista**: un nivel por fila, plegable con las flechas. No es
  un visor nuevo.
- Cabecera arriba: código, tiempo, tamaño.
- JSON como árbol; los arreglos largos se cortan diciendo cuántos quedan. XML
  igual. Otros tipos, texto plano.
- Escribir en la barra **filtra el árbol**, como filtra los resultados.
- La respuesta completa va a un archivo temporal, no a memoria. Una de 400 MB
  no puede congelar la ventana. La petición corre en `lemon-http.exe`, con
  tiempo de espera y cancelación con Escape.

Acciones: copiar el valor de un nodo o su ruta; mandarla al portapapeles;
guardarla como archivo; abrirla con otra aplicación (fase A); pasarla a una
macro.

## Encadenar es Lua, no un lenguaje de plantillas

Nada de `{{anterior.datos.id}}`. Ya hay un lenguaje con su proceso y sus
permisos declarados. Encadenar dos llamadas **es una macro**.

    lemon.api.run(nombre_o_ruta, { environment = "staging" }) -> respuesta
    lemon.api.request({ verb, url, headers, body })           -> respuesta

La respuesta llega como tabla ya analizada. Con eso, «haz esta, toma el id,
haz esta otra y muéstrame el resultado» son seis líneas.

`net` es un **permiso declarado por macro, con lista de dominios**. Sin él, no
hay acceso a `lemon.api`. Y es la única excepción prevista a la octava regla:
enmiéndala aquí, no la borres.

## Mandar resultados afuera

No hay integración con Slack. Un webhook entrante de Slack **es un `POST`**, y
las macros ya saben hacer `POST`. Igual para Teams, Discord o lo que sea.

Y se dispara desde fuera con la consola: un marco de pruebas termina y ejecuta
`lemon api run reporte-slack --var resultados=@salida.json`.

**Lemon no recibe mensajes.** Ni de Slack ni de nadie. La regla 4 dice que no
interrumpe, y una bandeja de entrada que se abre sola es lo contrario de lo
que es Lemon. Consultar sí; que te avisen, no.

## La consola sin ventana

`lemon api run|list|cred` tienen que **funcionar sin la ventana**: en un
agente de integración continua no hay sesión gráfica, y ahí es donde más
valor tienen. Si la tubería no responde, ejecutan en el propio proceso.
Código de salida según el estado HTTP.

## Cruce con la fase D2

Mandar una respuesta al portapapeles la somete a las mismas reglas: se
evalúan los patrones antes de encolarla, genera línea de auditoría sin el
cuerpo, y si contiene una credencial resuelta del almacén **no entra en
absoluto**.

## Fuera de esta versión

OAuth con refresco de token, WebSockets y GraphQL. Los tres son madrigueras.
Con la cabecera `Authorization` desde el almacén se cubre casi todo lo real.

## Pruebas

- La credencial no aparece en ningún registro, ni en pantalla, ni en el
  archivo temporal.
- Árbol con respuesta de 400 MB: memoria de la ventana.
- Arreglo de 100 000 elementos en la lista.
- Cancelar con Escape a mitad de descarga.
- Un verbo destructivo contra producción no se dispara con un Enter, ni con
  Enter repetido.
- `lemon api run` con la ventana cerrada.
- Una macro sin permiso `net` que intente `lemon.api.run`.

---

# FASE G — Bases de datos

Es la fase F con otro transporte: casi todas las decisiones ya están tomadas
allá y se reutilizan. Donde no se diga lo contrario, aplica lo mismo.

**Es la fase más grande de todas.** Si conviene verla funcionando antes de
comprometerse con todo, se corta por lo más valioso —explorar esquema y
`SELECT`, sin escrituras— y las escrituras llegan después.

## Con qué se hace

Con `sqlqueryhelperjs` (npm, autoría propia, MIT). Aporta la abstracción por
motor, el reflect del esquema en runtime y el CLI `sqlh`. **No se reescribe
nada de eso en C++.**

- Motores listos: SQLite, PostgreSQL, MySQL.
- **SQL Server se implementa como parte de esta fase, en el paquete**, no en
  Lemon. Domina el mercado corporativo y es el que falta.
- **Oracle queda fuera**: exige el Instant Client instalado aparte, y eso es
  un problema de despliegue, no de código.

## El proceso

`lemon-sql` corre en **otro proceso** (regla 3), en Node. Precedente:
`lemon-psbridge` ya es .NET, así que no es arquitectura nueva.

> **Parar y preguntar:** empaquetar Node en el instalador es una dependencia
> nueva y grande. Versión, procedencia y licencia se deciden antes, como se
> hizo con Lua. Lo que sí está decidido: **se empaqueta**, no se depende del
> que el usuario tenga — un instalador que exige Node instalado no pasa el
> filtro de un departamento de TI.

La versión de `sqlqueryhelperjs` se fija exacta y **no se actualiza sola**.
Una regresión del paquete no puede romper Lemon en casa del cliente.

## Conexiones

Sección propia en configuración: nombre, motor, servidor, base, usuario,
credencial (por nombre, al Almacén de Windows), y dos interruptores:
**escribible** (apagado de fábrica) y **producción**.

`lemon db add|list|rm|test`, con `--json`.

## Explorar el esquema — esto es lo que la hace valer

El reflect ya da el esquema, así que **las tablas se indexan como entradas
más**. Escribir `usuarios` devuelve, junto a los archivos, las tablas que se
llaman así en las conexiones configuradas. Enter abre su estructura:
columnas, tipos, nulabilidad, claves, índices, relaciones.

- El esquema se cachea por conexión y se refresca a mano o al conectar.
- **Se cachea el esquema, jamás los datos.** Ahí hay información de clientes.
- Desde una tabla: ver las primeras filas, contar, generar un `SELECT` base,
  copiar la lista de columnas.
- **Se busca por nombre de tabla y de columna.** «¿Dónde está `cedula`?» es
  una pregunta que se hace todos los días y hoy no tiene respuesta rápida.

Inspeccionar una base sin abrir SSMS ni DBeaver, desde la misma barra donde
se buscan archivos: ese es el argumento de venta entero.

## Consultar

El resultado sale en la lista de siempre: una fila por fila, columnas en la
misma línea, Enter abre el detalle como el árbol de la fase F.

- **200 filas por defecto**, con recuento total aparte. Más, a mano. Nunca se
  trae una tabla entera a memoria.
- Escribir en la barra filtra lo traído.
- Copiar celda, fila, como JSON o CSV; exportar; mandar al portapapeles.
- Escape cancela la consulta **cortando en el servidor**, no solo dejando de
  escuchar.

## Escrituras — el punto peligroso

Un `UPDATE` sin `WHERE` disparado desde una barra que entrena a pulsar Enter
sin mirar es peor que cualquier `DELETE` HTTP.

- De fábrica **toda conexión es de solo lectura**. `INSERT`, `UPDATE`,
  `DELETE`, `DROP`, `TRUNCATE`, `ALTER` se rechazan antes de salir.
- Con la conexión escribible: vista previa obligatoria con la sentencia y **el
  número de filas que afectaría**, calculado antes.
- `UPDATE` o `DELETE` **sin `WHERE` se rechaza siempre**. No hay confirmación
  que lo permita. Para eso está SSMS.
- Contra producción, hay que **escribir el nombre de la conexión**.
- Todo lo ejecutado va al registro de la fase D: quién, cuándo, conexión,
  sentencia, filas afectadas. **Los datos devueltos no.**

## Lua y consola

    lemon.db.query(conexion, sql, params) -> filas
    lemon.db.schema(conexion, tabla)      -> estructura

`db` es un permiso declarado, con lista de conexiones permitidas. Las
escrituras desde Lua respetan las mismas reglas: si la conexión no es
escribible, la macro tampoco escribe.

`lemon db query|schema|test`, funcionando **sin la ventana**, con credenciales
por variable de entorno para cuentas de servicio.

## Pruebas

- `UPDATE` sin `WHERE`: rechazado **en los cuatro motores**.
- Una conexión de solo lectura que reciba una escritura desde Lua.
- Consulta de 2 millones de filas: memoria de la ventana y del proceso Node.
- Escape a mitad de consulta: que la sentencia **muera en el servidor**.
- Ninguna credencial ni dato devuelto en el registro.
- El caché de esquema no contiene filas de datos.
- Servidor caído: la ventana no se congela ni un milisegundo.

---

# Al terminar la G

**Para aquí.** No empieces la fase de rendimiento por tu cuenta: se hará con
todos los motores sobre la mesa —el de búsqueda y el de bases de datos— y con
el generador sintético ya arreglado, para no montar el banco de pruebas dos
veces.

Lo que sí hace falta al cerrar la G: dejar en `PROGRESS.md` **todas las
mediciones acumuladas** de las fases de este documento, y la lista de lo que
quedó rozando su límite. Eso es el punto de partida de la fase siguiente.

LemonNet está aparcado a propósito y no entra aquí.