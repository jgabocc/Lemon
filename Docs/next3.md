# Lemon — Fase W: la wiki

Lee los cinco documentos actuales antes de tocar nada: `Lemon.md`,
`ESTADO.md`, `PROGRESS.md`, `VERIFY-WINDOWS.md` y `MACROS.md`.

**Haz antes la tarea de poner la documentación al día.** Mover a la wiki
contradicciones que ya conocemos las multiplica: pasarían a estar mal en dos
sitios.

## Qué es
Una wiki en HTML, generada desde el repositorio, que reemplaza a los cinco
documentos sueltos como lo que se lee. Sin servidor, sin dependencias
externas: archivos que se abren con doble clic y se pueden publicar tal cual.

## Las partes
1. **Qué es Lemon.** Para quien llega de cero. Qué hace, qué no hace, y las
   siete reglas que no se negocian, que son lo que explica el producto.
2. **Cómo funciona.** Los procesos y por qué son procesos, el índice, `tuyo.db`
   frente a `index.db`, el diario de cambios, los modos de la ventana, el
   plegado y las escrituras. Sale de `ESTADO.md` §3 y del `PROGRESS.md`.
3. **Referencia del código.** Clases y métodos públicos de `lemon-core`,
   generada desde las cabeceras. **Generada, no escrita**: una referencia a
   mano miente a las tres semanas. Doxygen basta y su salida se puede
   maquetar con la paleta de Lemon.
4. **El CLI, entero.** Cada orden con su sintaxis, sus banderas, sus alias en
   español, sus códigos de salida, la forma de su `--json` y un ejemplo real
   que se pueda pegar. Esto es lo que más se consulta y hoy está repartido
   entre `Lemon.md` §4 y `PROGRESS.md`.
5. **Macros.** Los verbos con sus permisos, desde `MACROS.md`.
6. **Historia.** `PROGRESS.md` tal cual, que es un documento vivo y no se
   edita hacia atrás.
7. **Comprobaciones a mano.** `VERIFY-WINDOWS.md`, y lo que la herramienta
   de pruebas **no** cubre.

## De dónde sale
El texto sigue viviendo en Markdown, en el repositorio, versionado. La wiki
se **genera** con `build.ps1 -Wiki`. Nadie edita HTML a mano.

La razón: si la wiki es la fuente, se edita en el navegador, deja de estar
en Git y se desincroniza del código en un mes. Así un cambio de
documentación viaja en el mismo commit que el cambio que documenta.

Y una parte se genera desde el código, no desde texto:
- La referencia de clases, de las cabeceras.
- **La referencia del CLI, del propio CLI.** Cada orden ya tiene su `--help`;
  que la wiki salga de ahí significa que no puede quedarse vieja. Si hace
  falta un `lemon help --json` que vuelque el catálogo entero, escríbelo:
  sirve para esto y para la wiki de cualquier versión futura.

## Cómo tiene que ser
- **Un archivo por página**, enlazadas. Nada de una página de 400 KB.
- **Buscador propio**, con un índice generado al construir. No hay servidor,
  así que es JavaScript sobre un JSON — y es lo mínimo que se espera de la
  documentación de un buscador.
- **Sin nada externo.** Ni CDN, ni fuentes de Google, ni analíticas. Se abre
  sin internet y se puede meter en el paquete del producto.
- **Bilingüe**, con la inglesa como referencia, igual que la documentación.
  Selector de idioma que conserva la página donde estás.
- La paleta y las tipografías de Lemon. Es la cara pública del producto.
- Enlace permanente por sección, para poder mandar «mira esto» a alguien.

## Qué pasa con los cinco documentos
- `Lemon.md` **sigue mandando** y sigue siendo Markdown en la raíz. La wiki
  lo presenta; no lo sustituye como fuente de verdad.
- Los otros cuatro se reorganizan en las partes de arriba. Deja en la raíz
  un archivo por cada nombre viejo con una línea que diga dónde está ahora:
  hay enlaces y hábitos apuntando a ellos.

## Pruebas
- Construir la wiki dos veces seguidas da exactamente lo mismo.
- Ningún enlace roto, ni interno ni a un ancla que no existe.
- Ninguna petición a un dominio de fuera: comprobado sobre el HTML generado.
- Una orden nueva en el CLI aparece en la wiki sin tocar la wiki.
- Las dos lenguas tienen las mismas páginas; falta una y no construye.