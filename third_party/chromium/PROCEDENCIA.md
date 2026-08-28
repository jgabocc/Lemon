# De dónde sale este navegador

**Chromium 154.0.8029.0**, de las compilaciones oficiales del proyecto Chromium.

| | |
|---|---|
| origen | <https://commondatastorage.googleapis.com/chromium-browser-snapshots/Win_x64/1687425/chrome-win.zip> |
| revisión | 1687425 |
| versión | 154.0.8029.0 |
| tamaño | 355 366 209 bytes comprimido |
| MD5 | `PYB4K38TgUX1PNNx0aRVag==` *(en base64, que es como lo publica el origen)* |
| SHA-256 | `a629506868d77575dd64b124a941574cad1a203082619f9157be9bd648241922` |
| comprobado contra | los metadatos del propio almacén, no solo el archivo que llegó |
| bajado el | 27/08/2026 |
| en disco | 393 MB, después de quitar lo que no es el navegador |

Los binarios **no van al repositorio**: son cientos de megas que cambiarían con
cada subida de versión, y un historial de git no es sitio para eso. Va la
procedencia, que es lo que hace falta para reconstruirlo, y el guion que lo
hace:

    powershell -File third_party\chromium\traer.ps1

Ese guion baja **una revisión concreta**, comprueba la suma **contra la que
publica el origen** —no contra la del archivo que llegó, que siempre cuadra
consigo mismo— y solo entonces la descomprime. Es la misma regla que
`third_party/lua/PROCEDENCIA.md`, aplicada a algo que pesa mil veces más.

---

## Por qué Chromium y no Chrome for Testing

Hay dos cosas que se parecen mucho y no son lo mismo. Para un producto que se
vende, la diferencia decide.

| | qué es | licencia | se puede redistribuir |
|---|---|---|---|
| **Chromium** | el proyecto de código abierto | BSD de tres cláusulas, más las de sus componentes | **Sí**, cumpliendo la atribución |
| **Chrome for Testing** | compilaciones de Google Chrome pensadas para automatización | Condiciones del servicio de Google Chrome | **No sin permiso**: son Chrome, no Chromium |

**Chrome for Testing es el más cómodo** —versionado, sin actualización
automática, y pesa la mitad porque está compilado con las optimizaciones de una
entrega oficial—. Es lo que usan Playwright y Puppeteer, pero para
**descargarlo en la máquina del usuario**. Descargar no es redistribuir: ellos
no lo meten en su paquete.

Lemon sí lo mete en el instalador, y eso es redistribuir. Así que el que entra
es Chromium.

Y hay una segunda razón, que es la octava regla: bajarlo en tiempo de
instalación sería exactamente lo que Lemon dice que no hace.

## Lo que cuesta esa decisión, dicho

Una compilación de instantánea del proyecto Chromium **no está optimizada para
tamaño**: no lleva optimización guiada por perfiles ni los ajustes de una
entrega oficial. Por eso `chrome.dll` pesa 314 MB donde el de Google pesa unos
setenta.

El resultado es un instalador de unos **400 MB** en vez de los ~180 MB que
saldrían con una compilación oficial. Es el precio de poder redistribuirlo, y
está aquí escrito para que sea una decisión y no una sorpresa.

**Si algún día pesa demasiado**, la palanca es una compilación de Chromium hecha
con banderas de entrega oficial —las que publica el equipo de Playwright son
Chromium y por tanto BSD, y pesan alrededor de 130 MB—. Eso mete una CDN de un
tercero en la cadena de suministro, que es la contrapartida.

## Qué se quitó, y por qué

El zip trae el árbol de salida entero, que son **800 MB**. Lo que se queda son
393. La lista está en `traer.ps1`, con cada archivo por su nombre y no por un
patrón: un patrón se lleva por delante algo que sí hacía falta el día que
Chromium renombra un archivo, y ese fallo aparece como «el navegador no
arranca» sin decir por qué.

| qué | cuánto | por qué |
|---|---|---|
| `interactive_ui_tests.exe` | 343 MB | Un binario de pruebas del árbol de Chromium. No tiene nada que ver con ejecutar el navegador. |
| `locales\*.pak` menos tres | 48 MB | Cincuenta idiomas de una interfaz que corre automatizada. Se quedan `en-US`, `es` y `es-419`, que son los que Lemon habla. |
| `setup.exe`, `elevation_service.exe`, `elevated_tracing_service.exe`, `notification_helper.exe`, `chrome_pwa_launcher.exe`, `chrome_proxy.exe` | 16 MB | Programas que solo usa un Chrome **instalado**: su instalador, los servicios que registra, el ayudante de notificaciones y los lanzadores de aplicaciones web. Un navegador embutido que arranca con perfil desechable y muere al acabar la macro no llama a ninguno. |

Lo que **no** se quitó, aunque tienta: `dxcompiler.dll` y `dxil.dll` son 25 MB y
son la ruta de compilación de sombreadores de DirectX. Quitarlos rompería el
dibujado por GPU en algunas máquinas y no en otras, que es la peor clase de
fallo que se puede meter en una herramienta de pruebas.

## Cómo entra en el paquete

`web/CMakeLists.txt` copia esta carpeta a `bin/chromium` —con
`copy_directory_if_different`, porque copiar 393 MB en cada enlace añadiría
medio minuto a cada compilación y alguien acabaría quitando el paso—. El
instalador recoge `bin\**`, así que entra sola.

Y `build.ps1 -Msi` **se para** si no está: un instalador sin navegador depende
de lo que tenga la máquina de quien lo abra, que es justo lo que
`Docs/LemonPie.md` §9 decide que no. Para sacarlo a propósito sin él hay
`-SinNavegador`, que existe para que la salida de emergencia quede escrita.

## Y una tarea de mantenimiento que antes no existía

Un navegador embutido envejece. Un Chromium de hace un año tiene fallos de
seguridad conocidos, y aunque el de Lemon corra con perfil desechable y contra
los dominios que la macro declaró, sigue interpretando HTML y JavaScript de
fuera.

Subirlo de versión no es opcional ni es cuando apetezca: es parte de mantener
el producto, y la fecha de la tabla de arriba dice cuánto lleva sin tocarse.

Cuando se suba, lo que hay que volver a mirar es corto:

- Que `DevToolsActivePort` sigue apareciendo en el perfil con sus dos líneas.
  `PruebaNavegador::elArchivoDelPuertoSeLee` no lo puede ver: lee un archivo
  escrito a mano.
- Que los argumentos de arranque siguen existiendo. Chromium retira opciones sin
  avisar, y una retirada se manifiesta como **tráfico que nadie pidió**, no como
  un error.
- Que la lista de `traer.ps1` sigue nombrando archivos que existen.
- Correr `PruebaNavegador` y `PruebaPagina`: el caso que abre una página y la
  cierra se entera de casi todo lo demás.

---

# EN — where this browser comes from

**Chromium 154.0.8029.0**, revision 1687425, from the Chromium project's own
Win_x64 snapshot builds. The binaries are not in the repository; `traer.ps1`
fetches that exact revision, checks the hash **against the one the origin
publishes** — not against the file that arrived, which always agrees with itself
— and only then unpacks it.

**Chromium, not Chrome for Testing.** Chrome for Testing is more convenient and
half the size, and it is what Playwright and Puppeteer use — but they *download*
it onto the user's machine, and downloading is not redistributing. Lemon puts it
in the installer, which is; and Chrome for Testing is Chrome, under Google's
terms, not BSD.

**What that costs, stated.** A snapshot build is not optimised for size — no
PGO, none of an official release's flags — so `chrome.dll` is 314 MB where
Google's is around seventy. The installer ends up near 400 MB instead of ~180.
That is the price of being able to redistribute it, and it is written here so it
is a decision rather than a surprise. If it ever weighs too much, the lever is a
Chromium built with official flags — the Playwright team's builds are Chromium,
and therefore BSD, at around 130 MB — at the cost of a third party's CDN in the
supply chain.

**What was removed** and why is in the table above; the list lives in
`traer.ps1`, each file by name rather than by pattern. `dxcompiler.dll` was
*not* removed despite being 25 MB: dropping it would break GPU rendering on some
machines and not others, which is the worst kind of bug to put in a testing tool.

**A bundled browser ages.** Bumping it when a security fix lands is part of
maintaining the product, not an optional chore.
