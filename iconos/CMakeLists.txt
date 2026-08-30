# lemon-iconos — el icono de Windows, sacado del SVG del buscador.
#
# Es un programa aparte y no un paso de CMake porque el icono se guarda ya
# dibujado en el repositorio: el .rc lo necesita para compilar, asi que no puede
# generarse durante la misma compilacion. Solo se lanza cuando cambia el dibujo,
# con `.\build.ps1 -Iconos`.
#
# Lo que hace el trabajo va en una biblioteca para que las pruebas puedan
# enlazarlo y comprobar que lo guardado sigue siendo lo que sale del SVG.
add_library(lemon-iconos-core STATIC Iconos.h Iconos.cpp)
target_include_directories(lemon-iconos-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(lemon-iconos-core PUBLIC lemon-core Qt6::Gui Qt6::Svg)

add_executable(lemon-iconos main.cpp)
target_link_libraries(lemon-iconos PRIVATE lemon-iconos-core)
set_target_properties(lemon-iconos PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
