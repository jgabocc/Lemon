cmake_minimum_required(VERSION 3.21)
project(Lemon VERSION 0.1.2 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

if(NOT CMAKE_RUNTIME_OUTPUT_DIRECTORY)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

# Los avisos se piden por objetivo: el codigo de terceros no los hereda y no
# hay que apagarlos luego, que es lo que provoca los D9025 de MSVC.
add_library(lemon-avisos INTERFACE)
if(MSVC)
  target_compile_options(lemon-avisos INTERFACE /W4 /wd4127)
  add_compile_options(/utf-8 /permissive- /EHsc /Zc:__cplusplus)
  add_compile_definitions(
    UNICODE _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    _CRT_SECURE_NO_WARNINGS)
else()
  target_compile_options(lemon-avisos INTERFACE -Wall -Wextra)
endif()

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Gui Widgets Svg Test Multimedia Concurrent Network Sql)

enable_testing()

add_subdirectory(third_party/sqlite)
add_subdirectory(third_party/lua)
add_subdirectory(core)
# `macro` antes que `app`: la ventana enlaza el catalogo de verbos, que vive ahi.
add_subdirectory(macro)
add_subdirectory(anfitrion)
add_subdirectory(app)
add_subdirectory(cli)
add_subdirectory(indexador)
add_subdirectory(remoto)
add_subdirectory(http)
add_subdirectory(sql)
add_subdirectory(web)
add_subdirectory(wiki)
add_subdirectory(iconos)
add_subdirectory(banco)
add_subdirectory(tests)
