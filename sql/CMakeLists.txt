# lemon-sql — el proceso que habla con las bases de datos.
#
# **En C++, con Qt SQL.** Se consideró Node para reutilizar un paquete ya escrito
# y los números lo decidieron: `node.exe` solo ocupa 88 MB —más que el instalador
# entero de Lemon— y trae su propio calendario de parches. `Qt6Sql.dll` ocupa
# 300 KB, ya viene con Qt, y trae compilados los controladores de SQLite,
# PostgreSQL y ODBC —que es por donde va SQL Server, y es lo nativo de Windows—.
#
# Aparte por la tercera regla, que aquí no es teórica: un servidor caído bloquea
# una conexión durante minutos, y eso dentro de la ventana es la ventana muerta
# ese rato.
#
# Enlaza `lemon-core` por `Conexiones`, `Credenciales` y `ReglasDeEscritura`. No
# tiene el índice abierto ni ventana ninguna.
add_executable(lemon-sql main.cpp)
target_link_libraries(lemon-sql PRIVATE lemon-core Qt6::Core Qt6::Sql)
target_compile_definitions(lemon-sql PRIVATE LEMON_VERSION="${PROJECT_VERSION}")
set_target_properties(lemon-sql PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

if(WIN32)
  # Programa de consola: habla por su entrada y su salida.
  set_target_properties(lemon-sql PROPERTIES WIN32_EXECUTABLE OFF)
endif()

if(WIN32)
  # Los controladores de SQL van en un complemento aparte -`sqldrivers`- y sin
  # ellos `QSQLITE` no existe aunque `Qt6Sql.dll` este al lado. `windeployqt` los
  # trae mirando lo que enlaza el ejecutable.
  get_target_property(_qt_moc_sql Qt6::moc IMPORTED_LOCATION)
  get_filename_component(_qt_bin_sql "${_qt_moc_sql}" DIRECTORY)
  find_program(LEMON_WINDEPLOYQT_SQL windeployqt HINTS "${_qt_bin_sql}")
  if(LEMON_WINDEPLOYQT_SQL)
    add_custom_command(TARGET lemon-sql POST_BUILD
      COMMAND "${LEMON_WINDEPLOYQT_SQL}" --no-translations --no-system-d3d-compiler
              --no-opengl-sw --no-compiler-runtime
              --dir "$<TARGET_FILE_DIR:lemon-sql>" "$<TARGET_FILE:lemon-sql>"
      COMMENT "Copiando los controladores de SQL junto a lemon-sql.exe")
  endif()
endif()
