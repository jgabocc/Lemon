# lemon-macro — el proceso donde corre una macro.
#
# Lo que hace el trabajo va en una biblioteca para que las pruebas puedan
# enlazarlo, igual que `lemon-app` y `lemon-wiki-core`. El ejecutable es la
# puerta.
#
# **No enlaza `lemon-core`**, y es la decision que hace que el encierro sea de
# verdad y no un adorno: este proceso no tiene el indice abierto, no sabe donde
# vive la configuracion, y no tiene con que tocar nada. Aunque alguien lograra
# escapar del interprete, el sitio donde esta no tiene manos.

# El catalogo de verbos, aparte y sin Lua.
#
# Lo enlazan los dos lados: el interprete para montar la tabla `lemon`, y la
# ventana para saber que le estan pidiendo. Que este suelto es lo que permite
# que `lemon-app` lo conozca **sin traerse Lua consigo**.
add_library(lemon-verbos STATIC Verbos.h Verbos.cpp Permisos.h Permisos.cpp
                                Guardadas.h Guardadas.cpp)
target_include_directories(lemon-verbos PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(lemon-verbos PUBLIC Qt6::Core PRIVATE lemon-avisos)

add_library(lemon-macro-core STATIC
  Interprete.h  Interprete.cpp
)
target_include_directories(lemon-macro-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(lemon-macro-core PUBLIC Qt6::Core lemon-verbos PRIVATE lua lemon-avisos)

add_executable(lemon-macro main.cpp)
target_link_libraries(lemon-macro PRIVATE lemon-macro-core Qt6::Core lemon-avisos)
target_compile_definitions(lemon-macro PRIVATE LEMON_VERSION="${PROJECT_VERSION}")
set_target_properties(lemon-macro PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

if(WIN32)
  # Programa de consola: habla por su entrada y su salida.
  set_target_properties(lemon-macro PROPERTIES WIN32_EXECUTABLE OFF)
endif()
