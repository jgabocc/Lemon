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

if(WIN32)
  # Y los complementos de TLS, que es lo que hace falta para hablar `https`. Sin
  # ellos una peticion cifrada falla con un error que no dice lo que pasa.
  get_target_property(_qt_moc_http Qt6::moc IMPORTED_LOCATION)
  get_filename_component(_qt_bin_http "${_qt_moc_http}" DIRECTORY)
  find_program(LEMON_WINDEPLOYQT_HTTP windeployqt HINTS "${_qt_bin_http}")
  if(LEMON_WINDEPLOYQT_HTTP)
    add_custom_command(TARGET lemon-http POST_BUILD
      COMMAND "${LEMON_WINDEPLOYQT_HTTP}" --no-translations --no-system-d3d-compiler
              --no-opengl-sw --no-compiler-runtime
              --dir "$<TARGET_FILE_DIR:lemon-http>" "$<TARGET_FILE:lemon-http>"
      COMMENT "Copiando lo que hace falta para hablar https junto a lemon-http.exe")
  endif()
endif()
