# lemon-core — el núcleo. Sabe de índice, búsqueda, ajustes y acciones.
# No conoce Qt Widgets ni la consola: la ventana y el CLI son dos fachadas
# sobre esta misma biblioteca.
add_library(lemon-core STATIC
  include/lemon/Theme.h
  include/lemon/Ajustes.h
  include/lemon/plataforma/AtajoGlobal.h
  include/lemon/plataforma/TemaSistema.h
  src/Theme.cpp
  src/Ajustes.cpp
  src/plataforma/AtajoGlobal.cpp
  src/plataforma/AtajoGlobalWin.cpp
  src/plataforma/TemaSistema.cpp
)

target_include_directories(lemon-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(lemon-core PUBLIC Qt6::Core Qt6::Gui PRIVATE sqlite3 lemon-avisos)

if(WIN32)
  target_link_libraries(lemon-core PRIVATE user32 shell32 advapi32 ole32 shlwapi)
endif()
