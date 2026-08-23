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

# `LUA_USE_C89` no: se compila con el C de hoy.
# Se deja `LUA_32BITS` apagado, que es lo de fabrica: enteros y flotantes de 64.
set_target_properties(lua PROPERTIES FOLDER third_party)

if(MSVC)
  # El codigo de Lua es C89 limpio y MSVC se queja de funciones que considera
  # inseguras. No se toca codigo de terceros para callar avisos.
  target_compile_definitions(lua PRIVATE _CRT_SECURE_NO_WARNINGS)
  target_compile_options(lua PRIVATE /W0)
endif()
