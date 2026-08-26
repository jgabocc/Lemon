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

Escribe solo el símbolo y verás la lista entera de lo que hay de esa clase.
Cuando una búsqueda no encuentra nada, Lemon te los recuerda ahí mismo.

![Los prefijos, cuando no hay resultados](capturas/prefijos.png)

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

![Una sesión de comandos](capturas/sesion.png)

La sesión se estrena mientras escribes, así que el primer comando no espera.
`Escape` corta lo que esté corriendo sin cerrar la sesión.

Se configura en **Configuración → Comandos**: encenderlo o apagarlo, cambiar el
prefijo, pedir confirmación antes de ejecutar y guardar o no el historial.

---

## Macros

Una macro es un trozo de Lua que hace algo por ti. Se escriben en
**Configuración → Macros**, con el editor dentro de Lemon.

![La pestaña de macros](capturas/macros.png)

Cada macro **declara lo que necesita** en su primera línea:

```lua
-- requires: read, clipboard
```

Y esos permisos son lo que puede hacer: leer, escribir, mover, papelera, borrar,
portapapeles, favoritos, red o ejecutar. **Lo que no declara, no lo puede hacer.**
Una macro que borra o que llega a Windows se distingue en la lista con un aviso y
pregunta antes de correr.

**Probar no guarda**: puedes ejecutarla mientras la escribes sin dejar una macro
a medias entre las que funcionan.

Para llamarla desde la barra, escribe `/` y su nombre —o su nombre corto—.

---

## Bases de datos

Se añaden en **Configuración → Datos**. Lo que se guarda es la cadena de
conexión; **la contraseña se saca de ella y va al Almacén de Windows**, nunca a
un archivo.

![Las bases de datos](capturas/datos.png)

Cada conexión lleva dos interruptores que deciden mucho:

- **Deja escribir** — sin él, solo se puede leer.
- **Es producción** — con él, lo que escribe pide que **escribas el nombre de la
  conexión**, no un `Enter` más. Un `Enter` más es el mismo gesto otra vez, y el
  gesto es justo lo que hay que romper. Y ahí un `UPDATE` o un `DELETE` sin
  `WHERE` no se ejecuta, lo confirmes o no.

Fuera de producción sí se ejecutan: vaciar una tabla en desarrollo es lo que se
hace todos los días.

Escribe `#` y la consulta para lanzarla desde la barra. **No se lanza al
escribir**: sale una fila diciendo qué se va a preguntar y contra qué base, y
`Enter` la manda.

![Una consulta desde la barra](capturas/consulta.png)

Lo que conteste se ve como un árbol que se puede filtrar escribiendo.

![La respuesta, como árbol](capturas/arbol.png)

---

## Peticiones a APIs

También en **Configuración → Datos**. Se crean dentro de Lemon, por partes:
dirección, verbo, parámetros, cabeceras, autenticación, galletas y cuerpo.

![El editor de peticiones](capturas/peticion.png)

**Aquí no vive ningún token.** En *Auth* se escribe el **nombre** de la
credencial; el valor está en el Almacén de Windows y se resuelve en el proceso
que sale, que es el único que llega a verlo.

Los **entornos** guardan la dirección de partida —desarrollo, pruebas,
producción— y llevan su propio interruptor de producción. Los **juegos de
cabeceras** son grupos que se reutilizan entre peticiones.

Escribe `@` y su nombre para lanzarla desde la barra.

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

**Lo que tarda va en otro proceso**, para que la ventana no se quede parada.

**El registro apunta lo que se pidió, nunca lo que volvió.** Si tu empresa
enciende la auditoría, queda qué se preguntó —sin comentarios y sin los textos de
la consulta— y no lo que contestó.
