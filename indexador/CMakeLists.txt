# lemon-indexador.exe — lee lo que dicen los archivos por dentro.
#
# Programa aparte a propósito: es un trabajo largo y pesado, y dentro de Lemon
# dejaría la ventana sin responder. Vive junto a lemon.exe, así que aprovecha
# las bibliotecas de Qt que ya están ahí.
add_executable(lemon-indexador main.cpp)
target_link_libraries(lemon-indexador PRIVATE lemon-core Qt6::Core)
target_compile_definitions(lemon-indexador PRIVATE LEMON_VERSION="${PROJECT_VERSION}")

if(WIN32)
  set_target_properties(lemon-indexador PROPERTIES WIN32_EXECUTABLE OFF)
endif()
