# lemon.exe — la puerta de la consola.
#
# No lleva interfaz ni toca el índice: manda la orden por la tubería al proceso
# residente y enseña lo que conteste. Por eso enlaza solo con el núcleo.
#
# Se llama igual que la ventana a propósito —quien lo escribe teclea `lemon`—
# y por eso vive en su propia carpeta: `cli\`, que es la que se añade al PATH.
# La ventana se queda un nivel más arriba.
# Lo que la consola sabe hacer **sin** hablar con nadie va en su biblioteca, no
# dentro del ejecutable: si no, las pruebas no lo pueden tocar y la unica forma
# de probarlo seria levantar procesos y confiar. Es lo mismo que se hizo con
# `lemon-app` y `lemon-wiki-core`.
add_library(lemon-cli-core STATIC SinVentana.h SinVentana.cpp)
target_include_directories(lemon-cli-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(lemon-cli-core PUBLIC lemon-anfitrion lemon-core Qt6::Core
                                     PRIVATE lemon-avisos)

add_executable(lemon-cli main.cpp)
set_target_properties(lemon-cli PROPERTIES
  OUTPUT_NAME lemon
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/cli"
)
# `Qt6::Network` **solo** por `QLocalSocket`, que es la tuberia con nombre a la
# ventana. En Qt las tuberias viven en ese modulo por como esta repartido Qt,
# no porque hablen por red: no salen del equipo. Octava regla de §0.
# `lemon-anfitrion` es lo que deja que la consola atienda los verbos de una
# macro **sin sesion grafica**: si la tuberia no responde, la macro corre en este
# mismo proceso. Sin eso, `lemon macro run` no vale en un agente de integracion
# continua, que es donde mas vale.
target_link_libraries(lemon-cli PRIVATE lemon-cli-core lemon-anfitrion lemon-core lemon-banco Qt6::Core Qt6::Network)
target_compile_definitions(lemon-cli PRIVATE LEMON_VERSION="${PROJECT_VERSION}")

if(WIN32)
  # Programa de consola de verdad: escribe en la consola desde la que se llama.
  set_target_properties(lemon-cli PROPERTIES WIN32_EXECUTABLE OFF)
endif()

# Las bibliotecas de Qt que necesita, en su propia carpeta.
#
# El programa de consola vive en `cli\` porque se llama igual que la ventana, y
# Windows busca las bibliotecas junto al ejecutable, no un nivel más arriba.
# Son las tres del núcleo —Core, Gui y Network—, mucho menos de lo que necesita
# la ventana.
if(WIN32)
  get_target_property(_qt_moc_cli Qt6::moc IMPORTED_LOCATION)
  get_filename_component(_qt_bin_cli "${_qt_moc_cli}" DIRECTORY)
  find_program(LEMON_WINDEPLOYQT_CLI windeployqt HINTS "${_qt_bin_cli}")
  if(LEMON_WINDEPLOYQT_CLI)
    add_custom_command(TARGET lemon-cli POST_BUILD
      COMMAND "${LEMON_WINDEPLOYQT_CLI}" --no-translations --no-system-d3d-compiler
              --no-opengl-sw --no-compiler-runtime --dir "$<TARGET_FILE_DIR:lemon-cli>"
              "$<TARGET_FILE:lemon-cli>"
      COMMENT "Copiando las bibliotecas necesarias junto a lemon (consola)")
  else()
    message(WARNING "No se encontró windeployqt: lemon (consola) necesitará Qt en el PATH")
  endif()
endif()
