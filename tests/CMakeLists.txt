# Un solo ejecutable de pruebas. Cada fase le suma sus casos.
add_executable(lemon-tests
  main.cpp
  tst_tema.cpp
  tst_ajustes.cpp
  tst_atajo.cpp
  tst_rodaja.cpp
  tst_apertura.cpp
  tst_arranque.cpp
  tst_bienvenida.cpp
  tst_indice.cpp
  tst_lotuyo.cpp
  tst_escaner.cpp
  tst_exclusiones.cpp
  tst_indice_grande.cpp
  tst_aplicaciones.cpp
  tst_iconos.cpp
  tst_buscador.cpp
  tst_comodines.cpp
  tst_latencia.cpp
  tst_lista.cpp
  tst_acciones.cpp
  tst_carpeta_nueva.cpp
  tst_vigilante.cpp
  tst_configuracion.cpp
  tst_contenido.cpp
  tst_progreso.cpp
  tst_puente.cpp
  tst_ordenes.cpp
  tst_calculadora.cpp
  tst_portapapeles.cpp
  tst_herramientas.cpp
  tst_atajos_favoritos.cpp
  tst_idiomas.cpp
  tst_escrituras.cpp
  tst_destinos.cpp
  tst_guion.cpp
  tst_reporte.cpp
  tst_logo.cpp
  tst_wiki.cpp
  tst_sin_internet.cpp
  tst_macro.cpp
  tst_lua_fuentes.cpp
  tst_verbos.cpp
  tst_mover.cpp
  tst_permisos.cpp
  tst_editor.cpp
  tst_sin_ventana.cpp
  tst_ejemplos.cpp
  tst_permisos_indice.cpp
  tst_remoto.cpp
  tst_instalador.cpp
  tst_politica.cpp
  tst_registro.cpp
  tst_portapapeles_auditoria.cpp
  tst_api.cpp
  tst_sql.cpp
  tst_flujo.cpp
  tst_ejecutor.cpp
  tst_flujos_guardados.cpp
  tst_respuestas.cpp
  tst_campo.cpp
  tst_sueltas.cpp
  tst_db.cpp
  tst_arbol.cpp
  tst_sin_cuadros.cpp
  tst_banco.cpp
  tst_selectores.cpp
  tst_caso.cpp
  tst_tramas.cpp
  tst_navegador.cpp
  tst_guardia.cpp
  tst_pagina.cpp
  tst_afirmaciones.cpp
  tst_informe.cpp
  tst_sugerencia.cpp
  tst_detalles.cpp
)
target_link_libraries(lemon-tests PRIVATE lemon-app lemon-cli-core lemon-wiki-core lemon-iconos-core lemon-macro-core lemon-web-core lemon-banco Qt6::Test Qt6::Network Qt6::Sql lemon-avisos)

# La prueba de idiomas lee el codigo fuente para comprobar que no queda ninguna
# frase suelta dentro de una llamada de interfaz. Necesita saber donde esta.
target_compile_definitions(lemon-tests PRIVATE
  LEMON_FUENTES="${CMAKE_SOURCE_DIR}")
add_test(NAME lemon-tests COMMAND lemon-tests)






