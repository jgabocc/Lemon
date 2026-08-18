# Un solo ejecutable de pruebas. Cada fase le suma sus casos.
add_executable(lemon-tests
  main.cpp
  tst_tema.cpp
  tst_ajustes.cpp
  tst_atajo.cpp
)
target_link_libraries(lemon-tests PRIVATE lemon-app Qt6::Test lemon-avisos)
add_test(NAME lemon-tests COMMAND lemon-tests)
