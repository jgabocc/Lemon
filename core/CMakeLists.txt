# ── el catálogo de textos ───────────────────────────────────────
#
# Se arma antes de compilar, a partir de `textos/<idioma>.txt`. Si un texto
# está en un idioma y no en el otro, la compilación se para y dice cuál falta.
#
# Va con `cmake -P` y no con un programa aparte a propósito: CMake ya hace
# falta para compilar, y añadir una dependencia nueva para leer un archivo de
# texto no sale a cuenta.
set(LEMON_TEXTOS_ENTRADA ${CMAKE_CURRENT_SOURCE_DIR}/textos)
set(LEMON_TEXTOS_SALIDA ${CMAKE_CURRENT_BINARY_DIR}/textos)
set(LEMON_IDIOMAS "en;es")

file(GLOB LEMON_TEXTOS_FUENTES ${LEMON_TEXTOS_ENTRADA}/*.txt)

execute_process(
  COMMAND ${CMAKE_COMMAND}
          -DENTRADA=${LEMON_TEXTOS_ENTRADA}
          -DSALIDA=${LEMON_TEXTOS_SALIDA}
          "-DIDIOMAS=${LEMON_IDIOMAS}"
          -P ${CMAKE_SOURCE_DIR}/cmake/GenerarTextos.cmake
  RESULT_VARIABLE LEMON_TEXTOS_RESULTADO
  OUTPUT_VARIABLE LEMON_TEXTOS_DIJO
  ERROR_VARIABLE LEMON_TEXTOS_DIJO)
if(NOT LEMON_TEXTOS_RESULTADO EQUAL 0)
  message(FATAL_ERROR "${LEMON_TEXTOS_DIJO}")
endif()
message(STATUS "${LEMON_TEXTOS_DIJO}")

# Cambiar un texto vuelve a lanzar cmake, que es lo que rehace el catálogo.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${LEMON_TEXTOS_FUENTES})

# lemon-core — el núcleo. Sabe de índice, búsqueda, ajustes y acciones.
# No conoce Qt Widgets ni la consola: la ventana y el CLI son dos fachadas
# sobre esta misma biblioteca.
add_library(lemon-core STATIC
  include/lemon/Theme.h
  include/lemon/Ajustes.h
  include/lemon/Entrada.h
  include/lemon/Indice.h
  include/lemon/Buscador.h
  include/lemon/Calculadora.h
  include/lemon/Portapapeles.h
  include/lemon/Destinos.h
  include/lemon/Exclusiones.h
  include/lemon/Escaner.h
  include/lemon/Vigilante.h
  include/lemon/Aplicaciones.h
  include/lemon/LectorDeContenido.h
  include/lemon/Ordenes.h
  include/lemon/Selectores.h
  include/lemon/CasoDePrueba.h
  include/lemon/Afirmaciones.h
  include/lemon/Evidencia.h
  include/lemon/Informe.h
  include/lemon/Tramas.h
  include/lemon/Textos.h
  include/lemon/ProgresoDeTexto.h
  include/lemon/PuentePowerShell.h
  include/lemon/plataforma/AtajoGlobal.h
  include/lemon/plataforma/TemaSistema.h
  include/lemon/plataforma/Volumenes.h
  include/lemon/plataforma/IntegracionWindows.h
  src/Theme.cpp
  src/Ajustes.cpp
  src/Entrada.cpp
  src/Indice.cpp
  src/IndiceConsultas.cpp
  src/Buscador.cpp
  src/Flujo.cpp
  src/FlujosGuardados.cpp
  src/EjecutorDeFlujo.cpp
  src/Respuestas.cpp
  src/Selectores.cpp
  src/CasoDePrueba.cpp
  src/Afirmaciones.cpp
  src/Evidencia.cpp
  src/Informe.cpp
  src/Tramas.cpp
  src/Calculadora.cpp
  src/Portapapeles.cpp
  src/Herramientas.cpp
  src/Destinos.cpp
  src/Exclusiones.cpp
  src/Escaner.cpp
  src/Vigilante.cpp
  src/Aplicaciones.cpp
  src/LectorDeContenido.cpp
  src/Ordenes.cpp
  src/Textos.cpp
  ${LEMON_TEXTOS_SALIDA}/Catalogo.cpp
  src/ProgresoDeTexto.cpp
  src/PuentePowerShell.cpp
  src/Politica.cpp
  src/PatronesReservados.cpp
  src/Conexiones.cpp
  src/Peticiones.cpp
  src/PeticionesGuardadas.cpp
  src/ReglasDeEscritura.cpp
  src/plataforma/CredencialesWin.cpp
  src/RegistroDeAcciones.cpp
  src/plataforma/AtajoGlobal.cpp
  src/plataforma/AtajoGlobalWin.cpp
  src/plataforma/TemaSistema.cpp
  src/plataforma/Volumenes.cpp
  src/plataforma/VolumenesWin.cpp
  src/plataforma/VolumenesFalsos.cpp
  src/plataforma/IntegracionWindowsWin.cpp
  src/plataforma/IntegracionOtros.cpp
  src/plataforma/QuienPuedeLeerWin.cpp
)

# `Claves.h` sale generado y lo incluye `Textos.h`, que es pública: la carpeta
# tiene que verse desde fuera. `Catalogo.h` no, que es cosa de dentro.
target_include_directories(lemon-core
  PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include ${LEMON_TEXTOS_SALIDA}
  PRIVATE ${LEMON_TEXTOS_SALIDA})
# Sin `Qt6::Network`, y a proposito: la octava regla dice que Lemon no habla
# con internet, y `lemon-core` no usa nada de ese modulo. Enlazarlo «por si
# acaso» es lo que hace que un dia alguien lo use sin que nadie se entere.
# La ventana si lo enlaza, pero solo por la tuberia con nombre, que en Qt
# vive ahi y no sale del equipo.
target_link_libraries(lemon-core PUBLIC Qt6::Core Qt6::Gui PRIVATE sqlite3 lemon-avisos)

if(WIN32)
  target_link_libraries(lemon-core PRIVATE user32 shell32 advapi32 ole32 oleaut32 shlwapi version propsys taskschd mpr credui advapi32)
endif()
