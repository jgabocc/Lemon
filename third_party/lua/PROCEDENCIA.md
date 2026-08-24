# De dónde sale este Lua

**Lua 5.4.8**, del tarball oficial.

| | |
|---|---|
| origen | <https://www.lua.org/ftp/lua-5.4.8.tar.gz> |
| tamaño | 374 332 bytes |
| SHA-256 | `4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae` |
| comprobado contra | la columna «checksum (sha256)» de <https://www.lua.org/ftp/> |
| bajado el | 22/08/2026 |

Una dependencia que se baja sin comprobar es una dependencia que alguien puede
cambiar por el camino. La suma de arriba **coincide con la que publica lua.org**,
no es solo la del archivo que llegó.

## Qué se copió y qué no

Del tarball se traen **`src/*.c`, `src/*.h` y `lua.hpp`**, y nada más. Sesenta
archivos: 32 de código y 28 de cabecera.

**Fuera quedan `lua.c` y `luac.c`**, que son el intérprete de consola y el
compilador. No hacen falta —Lemon monta su propio intérprete— y traen un `main`
que chocaría con el del programa.

Fuera queda también el `Makefile`: esto se compila dentro de `core`, sin sistema
de compilación propio, como dice `MACROS.md` §3.

La licencia está en `LICENSE`, al lado y no enterrada, que es donde se busca al
preparar el paquete. El tarball no trae un archivo suelto: el texto vive dentro
de `lua.h` y en `doc/readme.html`, y de ahí sale tal cual.

## Cómo se comprueba que sigue siendo esto

`sumas.txt` tiene la SHA-256 de cada uno de los sesenta archivos, y
`PruebaLua::lasFuentesSonLasQueSeBajaron` las recalcula y las compara en cada
ejecución de la suite. Si alguien toca una línea de código de terceros —o si un
archivo se pierde por el camino— la prueba lo dice con el nombre.

Anotar la suma del tarball vale para el día que se baja. Esto vale para todos los
demás.

## Para subir de versión

1. Bajar el tarball nuevo y comprobar su SHA-256 contra la que publique lua.org.
2. Copiar `src/*.c` (menos `lua.c` y `luac.c`), `src/*.h` y `lua.hpp` encima.
3. Rehacer `sumas.txt` y `LICENSE`, y actualizar la tabla de arriba.
4. Correr la suite: la lista de globales del intérprete es lo primero que se
   entera si una versión nueva trae algo más dentro.

## Se compila como C++

Los archivos son los del tarball, sin tocar una línea, pero se compilan **como
C++** y no como C.

Compilado como C, Lua sale de un error con `longjmp`. Los verbos de Lemon son
funciones de C llamadas desde Lua con objetos de C++ vivos —`QString`,
`QByteArray`, `QJsonObject`— y un `longjmp` que salta por encima de esos marcos
es comportamiento indefinido: MSVC desenrolla el marco y llama a los destructores
de objetos que ya no están. Se veía como una caída del proceso entero **una de
cada tres ejecuciones**, sin nada que la explicara.

Compilado como C++, ese mismo error viaja como excepción, que es lo que los
destructores saben atender. Es lo que la propia documentación de Lua recomienda
para empotrarlo en C++.

**Consecuencia:** los símbolos salen con nombre de C++, así que no se incluye
`lua.hpp` —que envuelve las cabeceras en `extern "C"`—. Se incluyen `lua.h`,
`lauxlib.h` y `lualib.h` directamente. `lua.hpp` se queda en la carpeta porque
viene en el tarball, y quitarlo sería tocar la distribución.

Hay una prueba que lo vigila: si alguien quita `LANGUAGE CXX` del `CMakeLists`,
se pone roja antes de que vuelva la caída.

## Built as C++

The files are the tarball's, untouched, but they are compiled **as C++**, not as
C. Compiled as C, Lua leaves an error through `longjmp`, and Lemon's verbs are C
functions called from Lua with live C++ objects; jumping over those frames is
undefined behaviour and showed up as a whole-process crash about one run in
three. Compiled as C++ the same error travels as an exception.

Consequence: `lua.hpp` is not included —it wraps the headers in `extern "C"`—;
`lua.h`, `lauxlib.h` and `lualib.h` are included directly. A test watches the
`LANGUAGE CXX` line.

