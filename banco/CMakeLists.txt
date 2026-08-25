# El banco de pruebas, por motor.
#
# **No optimiza nada**: es el instrumento con el que se va a medir. Va aparte de
# `lemon-core` porque nada del producto depende de él —el banco depende del
# producto, no al revés— y porque así no entra en el instalador.
#
# Enlaza solo `lemon-core`: los módulos que necesitan la ventana se registran
# desde `lemon-app`, y `lemon bench` lo dice cuando se piden sin ella en vez de
# dar una cifra inventada.
add_library(lemon-banco STATIC
  Banco.h            Banco.cpp
  GeneradorDeRutas.h GeneradorDeRutas.cpp
  ReporteDelBanco.h  ReporteDelBanco.cpp
  OrdenesDelBanco.h  OrdenesDelBanco.cpp
  Modulos.cpp
  MasModulos.cpp
)
target_include_directories(lemon-banco PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(lemon-banco PUBLIC lemon-core Qt6::Core)
target_compile_definitions(lemon-banco PRIVATE LEMON_VERSION="${PROJECT_VERSION}")

if(WIN32)
  # `psapi` es de donde sale el pico de memoria del proceso.
  target_link_libraries(lemon-banco PRIVATE psapi)

  # ── y que los modulos entren de verdad ──────────────────────────
  #
  # Un modulo se registra desde un objeto global de su propio archivo, y eso es
  # lo que permite que uno nuevo entre solo. Pero en una biblioteca estatica el
  # enlazador tira todo archivo que nadie nombre, y `Modulos.cpp` no lo nombra
  # nadie: se quedaba fuera y `lemon bench list` no decia ni un modulo.
  #
  # `/WHOLEARCHIVE` le dice que se los quede todos. Es el precio de que anadir
  # un modulo no obligue a tocar ninguna lista, y esta pagado en una biblioteca
  # que **no entra en el instalador**.
  target_link_options(lemon-banco INTERFACE
                      "/WHOLEARCHIVE:$<TARGET_FILE:lemon-banco>")
endif()
