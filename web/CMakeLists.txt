# lemon-web — el proceso del navegador.
#
# **La tercera salida prevista del equipo, y la última.** Como `lemon-http` y
# `lemon-sql`, esta carpeta está escrita con nombre propio en
# `PruebaSinInternet`: quien añada una cuarta tiene que venir a tocar esa lista,
# que es lo que hace que no ocurra por descuido.
#
# Aquí el enchufe es TCP a `127.0.0.1` y a un puerto que elige el sistema, así
# que no sale nada de la máquina por él. Quien sale es el navegador, y a dónde
# puede ir lo decide el permiso — no esta carpeta.
#
# Y aparte por la tercera regla, igual que los otros dos: un navegador que deja
# de responder no puede congelar la ventana.
#
# La biblioteca va separada del ejecutable para que las pruebas puedan usar sus
# piezas sin arrancar el proceso. Lo que se puede probar sin un navegador
# delante —dónde se busca, con qué argumentos, y el archivo del puerto— está
# todo en `Chromium.cpp` justamente por eso.
add_library(lemon-web-core STATIC
  Centinela.h  Centinela.cpp
  Chromium.h   Chromium.cpp
  Guardia.h    Guardia.cpp
  GuionDeBusqueda.h GuionDeBusqueda.cpp
  Pagina.h     Pagina.cpp
  CorredorDePie.h CorredorDePie.cpp
  Sugerencia.h Sugerencia.cpp
  Navegador.h  Navegador.cpp
)
target_include_directories(lemon-web-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(lemon-web-core PUBLIC lemon-core lemon-verbos Qt6::Core Qt6::Network)
target_compile_definitions(lemon-web-core PRIVATE LEMON_VERSION="${PROJECT_VERSION}")

add_executable(lemon-web main.cpp)
target_link_libraries(lemon-web PRIVATE lemon-web-core)
set_target_properties(lemon-web PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

if(WIN32)
  # Programa de consola: habla por su entrada y su salida, como los otros.
  set_target_properties(lemon-web PROPERTIES WIN32_EXECUTABLE OFF)
endif()

# ── el navegador que se entrega ─────────────────────────────────────────────
#
# Si hay un Chromium en `third_party/chromium`, se copia junto al programa y es
# el que se usa (`web/Chromium.h` explica por qué va embutido). Si no lo hay, se
# compila igual y se cae al Edge o al Chrome del sistema: un desarrollador que
# clona el repositorio no tiene por qué bajarse 150 MB para correr una prueba.
#
# Lo que se **entrega** sí lo lleva, y por eso el aviso: un instalador sin él es
# un instalador que depende de lo que tenga la máquina de quien lo abra.
set(LEMON_CHROMIUM ${CMAKE_SOURCE_DIR}/third_party/chromium)
if(EXISTS ${LEMON_CHROMIUM}/chrome.exe)
  # `copy_directory_if_different` y no `copy_directory`, y la diferencia no es
  # un detalle: son seiscientos megas. Copiarlos en cada enlace de `lemon-web`
  # anadiria medio minuto a **cada** compilacion, y eso es lo que hace que
  # alguien acabe quitando el paso.
  #
  # Y va como objetivo aparte y no como POST_BUILD del ejecutable: asi se hace
  # una vez y no una por cada vez que se toque un `.cpp` de aqui.
  add_custom_command(
    OUTPUT ${CMAKE_BINARY_DIR}/bin/chromium/chrome.exe
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
            "${LEMON_CHROMIUM}" "${CMAKE_BINARY_DIR}/bin/chromium"
    DEPENDS ${LEMON_CHROMIUM}/chrome.exe
    COMMENT "Copiando el navegador que se entrega")
  add_custom_target(lemon-navegador ALL
                    DEPENDS ${CMAKE_BINARY_DIR}/bin/chromium/chrome.exe)
  add_dependencies(lemon-web lemon-navegador)
  message(STATUS "-- Navegador: embutido, de third_party/chromium")
else()
  # Se compila igual y se cae al Edge o al Chrome del sistema: quien clona el
  # repositorio no tiene por que bajarse el navegador para correr una prueba.
  # Lo que **no** se puede es entregar asi, y de eso avisa `build.ps1 -Msi`.
  message(STATUS "-- Navegador: no hay embutido; se usara el del sistema")
  message(STATUS "--   para traerlo: third_party\\chromium\\traer.ps1")
endif()
