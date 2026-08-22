# lemon-wiki — arma la wiki a partir del repositorio.
#
# Es un programa aparte y no un paso de CMake porque tiene que poder correrse
# solo, sobre un repositorio ya compilado, y porque parte de lo que genera sale
# del propio catálogo de órdenes de `lemon-core`.
# Lo que hace el trabajo va en una biblioteca para que las pruebas puedan
# enlazarlo, igual que `lemon-app`. El ejecutable es la puerta.
add_library(lemon-wiki-core STATIC
  Markdown.h   Markdown.cpp
  Paginas.h    Paginas.cpp
  Plantilla.h  Plantilla.cpp
)
target_include_directories(lemon-wiki-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(lemon-wiki-core PUBLIC lemon-core Qt6::Core)
target_compile_definitions(lemon-wiki-core PRIVATE LEMON_VERSION="${PROJECT_VERSION}")

add_executable(lemon-wiki main.cpp)
target_link_libraries(lemon-wiki PRIVATE lemon-wiki-core)
target_compile_definitions(lemon-wiki PRIVATE LEMON_VERSION="${PROJECT_VERSION}")
set_target_properties(lemon-wiki PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
