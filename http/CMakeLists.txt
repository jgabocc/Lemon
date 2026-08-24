# lemon-http — el único proceso de Lemon que sale a la red.
#
# **Y esa es toda la excepción a la octava regla.** Lemon no habla con internet;
# habla la petición que tú escribiste, cuando tú la disparas. La regla está
# enmendada por su nombre en `Lemon.md` §0, y la prueba que la vigila
# —`PruebaSinInternet`— tiene esta carpeta escrita en una línea: añadir una
# segunda salida obliga a venir a tocarla.
#
# Aparte por la tercera regla y por la credencial: una respuesta de cuatrocientos
# megas no puede congelar la ventana, y el valor de un token no puede salir de
# aquí.
#
# Enlaza `lemon-core` **solo** por `Credenciales`, que es donde vive el Almacén
# de Windows. No tiene el índice abierto ni sabe dónde está la configuración.
add_executable(lemon-http main.cpp)
target_link_libraries(lemon-http PRIVATE lemon-core Qt6::Core Qt6::Network)
target_compile_definitions(lemon-http PRIVATE LEMON_VERSION="${PROJECT_VERSION}")
set_target_properties(lemon-http PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

if(WIN32)
  # Programa de consola: habla por su entrada y su salida.
  set_target_properties(lemon-http PROPERTIES WIN32_EXECUTABLE OFF)
endif()
