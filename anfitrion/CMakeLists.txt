# lemon-anfitrion — atender lo que una macro pide, con ventana o sin ella.
#
# Existe por la 2.6: `lemon macro run` tiene que funcionar **sin sesión
# gráfica**, y para eso la consola necesita atender los mismos verbos que la
# ventana. Lo que **no** se hizo fue escribir una segunda versión de los verbos
# para la consola: dos copias de la comprobación de permisos es exactamente el
# sitio donde una se queda atrás y nadie se entera.
#
# Los archivos siguen viviendo en `app/src` a propósito. Moverlos de carpeta
# habría tocado los `#include` de media ventana sin cambiar nada de lo que hacen;
# lo que importa es de qué **depende** esto, y depende del núcleo y del catálogo
# de verbos, no de Qt Widgets ni de la ventana.
add_library(lemon-anfitrion STATIC
  ../app/src/Acciones.h          ../app/src/Acciones.cpp
  ../app/src/AnfitrionDeMacro.h  ../app/src/AnfitrionDeMacro.cpp
  ../app/src/PuenteDeMacro.h     ../app/src/PuenteDeMacro.cpp
  ../app/src/QueHaceCadaVerbo.h  ../app/src/QueHaceCadaVerbo.cpp
  ../app/src/SalidaALaRed.h      ../app/src/SalidaALaRed.cpp
  ../app/src/PuenteSql.h         ../app/src/PuenteSql.cpp
  ../app/src/OrdenesDeBase.h     ../app/src/OrdenesDeBase.cpp
  ../app/src/EsquemaGuardado.h   ../app/src/EsquemaGuardado.cpp
  ../app/src/OrdenesDeApi.h      ../app/src/OrdenesDeApi.cpp
  ../app/src/Preguntar.h         ../app/src/Preguntar.cpp
)
target_include_directories(lemon-anfitrion PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../app/src)
# Qt6::Gui **solo** por el portapapeles y por abrir con el shell de Windows. No
# entra Widgets: aquí no hay ni una ventana.
target_link_libraries(lemon-anfitrion PUBLIC lemon-core lemon-verbos Qt6::Core Qt6::Gui
                                      PRIVATE lemon-avisos)
