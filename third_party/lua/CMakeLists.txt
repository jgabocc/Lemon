# Lua 5.4.8, del tarball oficial. Ver PROCEDENCIA.md para el origen y la suma.
#
# Objetivo aparte, igual que SQLite, para que las advertencias del código de
# terceros no contaminen el resto del proyecto.
#
# Se listan los archivos uno a uno y no con un glob: un glob se traeria solo
# cualquier cosa que apareciera en la carpeta -incluidos `lua.c` y `luac.c`, que
# traen `main`- y CMake no se entera de un archivo nuevo hasta que alguien
# vuelve a configurar. Aqui lo que se compila esta escrito.
add_library(lua STATIC
  lapi.c    lauxlib.c lbaselib.c lcode.c    lcorolib.c lctype.c  ldblib.c
  ldebug.c  ldo.c     ldump.c    lfunc.c    lgc.c      linit.c   liolib.c
  llex.c    lmathlib.c lmem.c    loadlib.c  lobject.c  lopcodes.c loslib.c
  lparser.c lstate.c  lstring.c  lstrlib.c  ltable.c   ltablib.c ltm.c
  lundump.c lutf8lib.c lvm.c     lzio.c
)
target_include_directories(lua PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# ── Lua se compila como C++, y no es un capricho ───────────────────────
#
# Compilado como C, Lua sale de un error con `longjmp`. Nuestros verbos son
# funciones de C llamadas desde Lua **con objetos de C++ vivos** -QString,
# QByteArray, QJsonObject- y un `longjmp` que salta por encima de esos marcos
# es comportamiento indefinido: MSVC desenrolla el marco y llama a los
# destructores de objetos que ya no estan. Se veia como una caida del proceso
# entero una de cada tres veces, sin nada que la explicara.
#
# Compilado como C++, ese mismo error viaja como **excepcion**, que es lo que
# los destructores saben atender. Es lo que la propia documentacion de Lua
# recomienda para empotrarlo en C++, y no cambia ni la version, ni el origen, ni
# la licencia: son los mismos archivos del tarball, sin tocar una linea.
#
# Consecuencia: los simbolos salen con nombre de C++, asi que **no se incluye
# `lua.hpp`** -que envuelve las cabeceras en `extern "C"` y pedirian los otros-.
# El archivo se queda donde esta, que viene en el tarball.
set_source_files_properties(
  lapi.c    lauxlib.c lbaselib.c lcode.c    lcorolib.c lctype.c  ldblib.c
  ldebug.c  ldo.c     ldump.c    lfunc.c    lgc.c      linit.c   liolib.c
  llex.c    lmathlib.c lmem.c    loadlib.c  lobject.c  lopcodes.c loslib.c
  lparser.c lstate.c  lstring.c  lstrlib.c  ltable.c   ltablib.c ltm.c
  lundump.c lutf8lib.c lvm.c     lzio.c
  PROPERTIES LANGUAGE CXX)

# `LUA_USE_C89` no: se compila con el C de hoy.
# Se deja `LUA_32BITS` apagado, que es lo de fabrica: enteros y flotantes de 64.
set_target_properties(lua PROPERTIES FOLDER third_party)

if(MSVC)
  # El codigo de Lua es C89 limpio y MSVC se queja de funciones que considera
  # inseguras. No se toca codigo de terceros para callar avisos.
  target_compile_definitions(lua PRIVATE _CRT_SECURE_NO_WARNINGS)
  target_compile_options(lua PRIVATE /W0)
endif()
