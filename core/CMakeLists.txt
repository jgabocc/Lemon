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
  include/lemon/Exclusiones.h
  include/lemon/Escaner.h
  include/lemon/Vigilante.h
  include/lemon/Aplicaciones.h
  include/lemon/LectorDeContenido.h
  include/lemon/Ordenes.h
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
  src/Calculadora.cpp
  src/Portapapeles.cpp
  src/Herramientas.cpp
  src/Exclusiones.cpp
  src/Escaner.cpp
  src/Vigilante.cpp
  src/Aplicaciones.cpp
  src/LectorDeContenido.cpp
  src/Ordenes.cpp
  src/ProgresoDeTexto.cpp
  src/PuentePowerShell.cpp
  src/plataforma/AtajoGlobal.cpp
  src/plataforma/AtajoGlobalWin.cpp
  src/plataforma/TemaSistema.cpp
  src/plataforma/Volumenes.cpp
  src/plataforma/VolumenesWin.cpp
  src/plataforma/VolumenesFalsos.cpp
  src/plataforma/IntegracionWindowsWin.cpp
  src/plataforma/IntegracionOtros.cpp
)

target_include_directories(lemon-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(lemon-core PUBLIC Qt6::Core Qt6::Gui Qt6::Network PRIVATE sqlite3 lemon-avisos)

if(WIN32)
  target_link_libraries(lemon-core PRIVATE user32 shell32 advapi32 ole32 oleaut32 shlwapi version propsys taskschd)
endif()
