# lemon.exe — la ventana, la bandeja y el atajo global.
# Casi todo vive en lemon-app para que las pruebas puedan enlazarlo.
add_library(lemon-app STATIC
  src/AplicacionLemon.h src/AplicacionLemon.cpp
  src/VentanaLemon.h    src/VentanaLemon.cpp
  src/Bienvenida.h      src/Bienvenida.cpp
  src/VigilanteDelPortapapeles.h src/VigilanteDelPortapapeles.cpp
  src/Pegar.h           src/Pegar.cpp
  src/Recorte.h         src/Recorte.cpp
  src/IconoBandeja.h    src/IconoBandeja.cpp
  src/Fuentes.h         src/Fuentes.cpp
  src/PintorSombra.h    src/PintorSombra.cpp
  src/Desenfoque.h      src/Desenfoque.cpp
  src/Rodaja.h          src/Rodaja.cpp
  src/Recursos.h        src/Recursos.cpp
  src/ProveedorIconos.h src/ProveedorIconos.cpp
  src/ArbolDeDatos.h    src/ArbolDeDatos.cpp
  src/ModeloResultados.h src/ModeloResultados.cpp
  src/DelegadoResultado.h src/DelegadoResultado.cpp
  src/Escenario.h       src/Escenario.cpp
  src/GuionDePruebas.h  src/GuionDePruebas.cpp
  src/VerbosDeMacro.cpp
  src/EjemplosDeMacro.h src/EjemplosDeMacro.cpp
  src/PuenteRemoto.h    src/PuenteRemoto.cpp
  src/ResaltadorLua.h   src/ResaltadorLua.cpp
  src/EditorDeMacro.h   src/EditorDeMacro.cpp
  src/PanelDeMacros.h   src/PanelDeMacros.cpp
  src/ReporteDePruebas.h src/ReporteDePruebas.cpp
  src/ListaResultados.h src/ListaResultados.cpp
  src/BarraPestanas.h   src/BarraPestanas.cpp
  src/LoQueSePuedeHacer.h src/LoQueSePuedeHacer.cpp
  src/MenuDeAcciones.h  src/MenuDeAcciones.cpp
  src/MensajeConAcciones.h src/MensajeConAcciones.cpp
  src/PedirNombre.h src/PedirNombre.cpp
  src/Preparando.h src/Preparando.cpp
  src/ParesEditables.h src/ParesEditables.cpp
  src/EditorDePeticion.h src/EditorDePeticion.cpp
  src/EditorDeFlujo.h src/EditorDeFlujo.cpp
  src/PieVentana.h      src/PieVentana.cpp
  src/CampoBusqueda.h   src/CampoBusqueda.cpp
  src/Miniaturas.h      src/Miniaturas.cpp
  src/ReproductorAudio.h src/ReproductorAudio.cpp
  src/PanelDetalles.h   src/PanelDetalles.cpp
  src/BotonAccion.h     src/BotonAccion.cpp
  src/BotonBarra.h      src/BotonBarra.cpp
  src/ControlesConfig.h src/ControlesConfig.cpp
  src/PiezasConfig.h    src/PiezasConfig.cpp
  src/VistaConfiguracion.h src/VistaConfiguracion.cpp
  src/PiezasComandos.h  src/PiezasComandos.cpp
  src/VistaComandos.h   src/VistaComandos.cpp
  src/ServidorOrdenes.h src/ServidorOrdenes.cpp
  src/ModulosDeLaVentana.cpp
  src/AtenderOrdenes.cpp
  resources/lemon.qrc
)
target_include_directories(lemon-app PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
# `lemon-verbos` es el catalogo de lo que una macro puede pedir. Es una tabla y
# nada mas: no trae Lua consigo, que sigue viviendo solo en el proceso de la
# macro. Ver `macro/CMakeLists.txt`.
target_link_libraries(lemon-app PUBLIC lemon-anfitrion lemon-core lemon-verbos lemon-banco Qt6::Widgets Qt6::Svg
                      Qt6::Multimedia Qt6::Concurrent Qt6::Network PRIVATE lemon-avisos)
target_compile_definitions(lemon-app PUBLIC LEMON_VERSION="${PROJECT_VERSION}")

set(LEMON_FUENTES_APP src/main.cpp)

if(WIN32)
  enable_language(RC)

  # Lemon se instala siempre con permisos de administrador. Solo para poder
  # ejecutarlo durante el desarrollo sin que salte la elevación se ofrece
  # -DLEMON_ELEVACION=OFF, que nunca se usa en lo que se distribuye.
  option(LEMON_ELEVACION "El ejecutable pide permisos de administrador" ON)
  if(LEMON_ELEVACION)
    set(LEMON_NIVEL_EJECUCION "requireAdministrator")
  else()
    set(LEMON_NIVEL_EJECUCION "asInvoker")
    message(STATUS "Lemon se compila SIN elevación: solo para desarrollo")
  endif()

  # El icono se guarda ya dibujado en el repositorio -el .rc lo necesita para
  # compilar, asi que no puede generarse en la misma vuelta-. Lo saca del mismo
  # SVG que dibuja el buscador `.\build.ps1 -Iconos`, y que lo guardado siga
  # siendo eso lo vigila `tst_logo.cpp`.
  set(LEMON_ICONO "${CMAKE_CURRENT_SOURCE_DIR}/resources/lemon.ico")
  string(REPLACE "/" "\\\\" LEMON_ICONO "${LEMON_ICONO}")

  set(LEMON_MANIFIESTO "${CMAKE_CURRENT_BINARY_DIR}/lemon.manifest")
  configure_file(lemon.manifest.in "${LEMON_MANIFIESTO}" @ONLY)
  # El compilador de recursos quiere las barras escapadas.
  string(REPLACE "/" "\\\\" LEMON_MANIFIESTO "${LEMON_MANIFIESTO}")
  configure_file(lemon.rc.in "${CMAKE_CURRENT_BINARY_DIR}/lemon.rc" @ONLY)

  list(APPEND LEMON_FUENTES_APP "${CMAKE_CURRENT_BINARY_DIR}/lemon.rc")
endif()

add_executable(lemon WIN32 ${LEMON_FUENTES_APP})
target_link_libraries(lemon PRIVATE lemon-app)

if(MSVC)
  # El manifiesto ya viaja en el recurso: que el enlazador no genere otro.
  target_link_options(lemon PRIVATE "/MANIFEST:NO")
endif()

# Deja al lado del ejecutable las bibliotecas de Qt que necesita, para que
# lemon.exe arranque sin depender de dónde esté instalado Qt.
if(WIN32)
  get_target_property(_qt_moc Qt6::moc IMPORTED_LOCATION)
  get_filename_component(_qt_bin "${_qt_moc}" DIRECTORY)
  find_program(LEMON_WINDEPLOYQT windeployqt HINTS "${_qt_bin}")
  if(LEMON_WINDEPLOYQT)
    add_custom_command(TARGET lemon POST_BUILD
      COMMAND "${LEMON_WINDEPLOYQT}" --no-translations --no-system-d3d-compiler
              --no-opengl-sw --no-compiler-runtime --dir "$<TARGET_FILE_DIR:lemon>"
              "$<TARGET_FILE:lemon>"
      COMMENT "Copiando las bibliotecas necesarias junto a lemon.exe")
  else()
    message(WARNING "No se encontró windeployqt: lemon.exe necesitará Qt en el PATH")
  endif()
endif()
