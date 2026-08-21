# Arma el catálogo de textos a partir de los archivos por idioma.
#
# Se ejecuta con `cmake -P`, antes de compilar. Lee `core/textos/*.txt` y
# escribe dos archivos de C++: uno con una clave por cada texto, y otro con las
# tablas de cada idioma.
#
# Lo importante que hace es **fallar**. Si un texto está en un idioma y no en el
# otro, aquí se para la compilación y se dice cuál falta. Sin esto, lo que pasa
# es que la ventana enseña media frase en inglés y media en español, y nadie se
# entera hasta que lo ve un usuario.
#
#   cmake -DENTRADA=<carpeta> -DSALIDA=<carpeta> -DIDIOMAS=en;es -P GenerarTextos.cmake

# En modo `-P` no hay proyecto, así que no hay políticas puestas y `IN_LIST` no
# se entiende. Se piden a mano.
cmake_minimum_required(VERSION 3.21)

if(NOT DEFINED ENTRADA OR NOT DEFINED SALIDA OR NOT DEFINED IDIOMAS)
  message(FATAL_ERROR "GenerarTextos: faltan ENTRADA, SALIDA o IDIOMAS")
endif()

# El primero manda: es el que da el orden de las claves y con el que se comparan
# los demás.
list(GET IDIOMAS 0 IDIOMA_BASE)

set(CLAVES "")          # en el orden en que aparecen en el idioma base
set(TODO_BIEN TRUE)
set(QUEJAS "")

# ── leer cada idioma ────────────────────────────────────────────────────────
#
# El formato es a propósito el más simple que se puede leer y escribir a mano:
#
#   # un comentario
#   ventana.buscar = Busca en tu equipo
#   lista.elementos.one  = {n} elemento
#   lista.elementos.other = {n} elementos
#
foreach(IDIOMA IN LISTS IDIOMAS)
  set(ARCHIVO "${ENTRADA}/${IDIOMA}.txt")
  if(NOT EXISTS "${ARCHIVO}")
    message(FATAL_ERROR "GenerarTextos: falta ${ARCHIVO}")
  endif()

  file(STRINGS "${ARCHIVO}" LINEAS ENCODING UTF-8)
  set(VISTAS_${IDIOMA} "")

  set(NUMERO 0)
  foreach(LINEA IN LISTS LINEAS)
    math(EXPR NUMERO "${NUMERO} + 1")
    string(STRIP "${LINEA}" LIMPIA)
    if(LIMPIA STREQUAL "" OR LIMPIA MATCHES "^#")
      continue()
    endif()

    if(NOT LIMPIA MATCHES "^([A-Za-z0-9_.]+)[ \t]*=[ \t]*(.*)$")
      message(FATAL_ERROR "${ARCHIVO}:${NUMERO}: no se entiende «${LIMPIA}»")
    endif()
    set(CLAVE "${CMAKE_MATCH_1}")
    set(TEXTO "${CMAKE_MATCH_2}")

    if(CLAVE IN_LIST VISTAS_${IDIOMA})
      message(FATAL_ERROR "${ARCHIVO}:${NUMERO}: «${CLAVE}» está dos veces")
    endif()
    list(APPEND VISTAS_${IDIOMA} "${CLAVE}")
    set(TEXTO_${IDIOMA}_${CLAVE} "${TEXTO}")

    if(IDIOMA STREQUAL IDIOMA_BASE)
      list(APPEND CLAVES "${CLAVE}")
    endif()
  endforeach()
endforeach()

# ── que no falte ninguno en ningún sitio ────────────────────────────────────
foreach(IDIOMA IN LISTS IDIOMAS)
  foreach(CLAVE IN LISTS CLAVES)
    if(NOT CLAVE IN_LIST VISTAS_${IDIOMA})
      list(APPEND QUEJAS "  ${IDIOMA}.txt no tiene «${CLAVE}»")
      set(TODO_BIEN FALSE)
    endif()
  endforeach()
  # Y al revés: sobrar también es un problema, porque nadie lo usa.
  foreach(CLAVE IN LISTS VISTAS_${IDIOMA})
    if(NOT CLAVE IN_LIST CLAVES)
      list(APPEND QUEJAS "  ${IDIOMA}.txt tiene «${CLAVE}», que no está en ${IDIOMA_BASE}.txt")
      set(TODO_BIEN FALSE)
    endif()
  endforeach()
endforeach()

if(NOT TODO_BIEN)
  string(REPLACE ";" "\n" QUEJAS "${QUEJAS}")
  message(FATAL_ERROR
    "El catálogo de textos no está completo:\n${QUEJAS}\n"
    "Los dos idiomas se mantienen enteros a la vez. Si falta uno, la ventana\n"
    "enseñaría media frase en cada idioma y nadie se enteraría.")
endif()

# ── los nombres de C++ ──────────────────────────────────────────────────────
#
# «ventana.buscar» pasa a «ventana_buscar». Las formas de plural comparten
# clave: «lista.elementos.one» y «.other» son la misma «lista_elementos».
set(SIMBOLOS "")
set(RAICES "")
foreach(CLAVE IN LISTS CLAVES)
  set(RAIZ "${CLAVE}")
  if(CLAVE MATCHES "^(.+)\\.(one|other)$")
    set(RAIZ "${CMAKE_MATCH_1}")
  endif()
  if(NOT RAIZ IN_LIST RAICES)
    list(APPEND RAICES "${RAIZ}")
  endif()
endforeach()

# Cada raíz con plural tiene que tener las dos formas: media regla de plural no
# sirve de nada.
foreach(RAIZ IN LISTS RAICES)
  set(TIENE_UNA FALSE)
  set(TIENE_OTRA FALSE)
  if("${RAIZ}.one" IN_LIST CLAVES)
    set(TIENE_UNA TRUE)
  endif()
  if("${RAIZ}.other" IN_LIST CLAVES)
    set(TIENE_OTRA TRUE)
  endif()
  if(TIENE_UNA AND NOT TIENE_OTRA)
    message(FATAL_ERROR "«${RAIZ}» tiene .one pero no .other")
  endif()
  if(TIENE_OTRA AND NOT TIENE_UNA)
    message(FATAL_ERROR "«${RAIZ}» tiene .other pero no .one")
  endif()
endforeach()

# ── escribir ────────────────────────────────────────────────────────────────
set(CABECERA "// Generado por cmake/GenerarTextos.cmake. No se toca a mano.\n")
string(APPEND CABECERA "//\n")
string(APPEND CABECERA "// Sale de core/textos/*.txt. Para cambiar un texto se cambia ahí.\n")
string(APPEND CABECERA "#pragma once\n\n")
string(APPEND CABECERA "namespace lemon {\n\n")
string(APPEND CABECERA "// Una clave por texto. Que sea un enum y no una cadena hace que\n")
string(APPEND CABECERA "// escribirla mal sea un error de compilación y no una frase en blanco.\n")
string(APPEND CABECERA "enum class Txt : int {\n")

set(N 0)
foreach(RAIZ IN LISTS RAICES)
  string(REPLACE "." "_" SIMBOLO "${RAIZ}")
  string(APPEND CABECERA "    ${SIMBOLO} = ${N},\n")
  math(EXPR N "${N} + 1")
endforeach()
string(APPEND CABECERA "};\n\n")
string(APPEND CABECERA "inline constexpr int kCuantosTextos = ${N};\n\n")
string(APPEND CABECERA "}  // namespace lemon\n")

# `Claves.h` va bajo `lemon/` para que se incluya igual que el resto de la
# biblioteca: `#include "lemon/Claves.h"`.
file(WRITE "${SALIDA}/lemon/Claves.h" "${CABECERA}")

# Y las tablas. Cada idioma, dos columnas: una forma y la otra. Sin plural, la
# segunda queda vacía y nunca se mira.
set(FUENTE "// Generado por cmake/GenerarTextos.cmake. No se toca a mano.\n")
string(APPEND FUENTE "#include \"Catalogo.h\"\n\n")
string(APPEND FUENTE "namespace lemon {\nnamespace catalogo {\n\n")

foreach(IDIOMA IN LISTS IDIOMAS)
  string(APPEND FUENTE "const Fila k_${IDIOMA}[kCuantosTextos] = {\n")
  foreach(RAIZ IN LISTS RAICES)
    set(UNA "")
    set(OTRA "")
    if(DEFINED TEXTO_${IDIOMA}_${RAIZ})
      set(UNA "${TEXTO_${IDIOMA}_${RAIZ}}")
    else()
      set(UNA "${TEXTO_${IDIOMA}_${RAIZ}.one}")
      set(OTRA "${TEXTO_${IDIOMA}_${RAIZ}.other}")
    endif()
    string(REPLACE "\\" "\\\\" UNA "${UNA}")
    string(REPLACE "\"" "\\\"" UNA "${UNA}")
    string(REPLACE "\\" "\\\\" OTRA "${OTRA}")
    string(REPLACE "\"" "\\\"" OTRA "${OTRA}")
    # Sin `u8`: en C++20 eso sería `const char8_t*`. El archivo se escribe en
    # UTF-8 y el compilador lo lee así (`/utf-8`).
    string(APPEND FUENTE "    {\"${UNA}\", \"${OTRA}\"},\n")
  endforeach()
  string(APPEND FUENTE "};\n\n")
endforeach()

string(APPEND FUENTE "const Idioma kIdiomas[] = {\n")
foreach(IDIOMA IN LISTS IDIOMAS)
  string(APPEND FUENTE "    {\"${IDIOMA}\", k_${IDIOMA}},\n")
endforeach()
string(APPEND FUENTE "};\n\n")
list(LENGTH IDIOMAS CUANTOS_IDIOMAS)
string(APPEND FUENTE "const int kCuantosIdiomas = ${CUANTOS_IDIOMAS};\n\n")
string(APPEND FUENTE "}  // namespace catalogo\n}  // namespace lemon\n")

file(WRITE "${SALIDA}/Catalogo.cpp" "${FUENTE}")

set(INTERNA "// Generado por cmake/GenerarTextos.cmake. No se toca a mano.\n")
string(APPEND INTERNA "#pragma once\n\n")
string(APPEND INTERNA "#include \"lemon/Claves.h\"\n\n")
string(APPEND INTERNA "namespace lemon {\nnamespace catalogo {\n\n")
string(APPEND INTERNA "// Las dos formas de plural. Sin plural, la segunda está vacía.\n")
string(APPEND INTERNA "struct Fila {\n    const char* una;\n    const char* otra;\n};\n\n")
string(APPEND INTERNA "struct Idioma {\n    const char* etiqueta;\n    const Fila* filas;\n};\n\n")
string(APPEND INTERNA "extern const Idioma kIdiomas[];\n")
string(APPEND INTERNA "extern const int kCuantosIdiomas;\n\n")
string(APPEND INTERNA "}  // namespace catalogo\n}  // namespace lemon\n")
file(WRITE "${SALIDA}/Catalogo.h" "${INTERNA}")

list(LENGTH CLAVES CUANTAS)
message(STATUS "Textos: ${CUANTAS} claves en ${CUANTOS_IDIOMAS} idiomas")
