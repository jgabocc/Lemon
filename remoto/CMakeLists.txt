# lemon-remoto — el motor de las unidades de red.
#
# Un proceso más, hermano del indexador, del puente de comandos y del de macros.
# Vive aparte por la tercera regla: **Lemon no se congela nunca esperando la
# red**, y una llamada de disco a un servidor que no contesta bloquea decenas de
# segundos.
#
# **No enlaza `lemon-core`**, igual que `lemon-macro`: no tiene el índice
# abierto ni sabe dónde vive la configuración. Recorre, escucha y cuenta lo que
# ve por su salida. Quien escribe en el índice es Lemon.
add_executable(lemon-remoto main.cpp)
target_link_libraries(lemon-remoto PRIVATE Qt6::Core)
target_compile_definitions(lemon-remoto PRIVATE LEMON_VERSION="${PROJECT_VERSION}")
set_target_properties(lemon-remoto PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

if(WIN32)
  # Programa de consola: habla por su entrada y su salida.
  set_target_properties(lemon-remoto PROPERTIES WIN32_EXECUTABLE OFF)
endif()
