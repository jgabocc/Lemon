// `lemon api` — las peticiones guardadas: verlas, guardarlas y dispararlas.
//
// **Vive aquí y no dentro de la ventana a propósito.** Una petición no necesita
// ninguna ventana: necesita lo guardado —que está en la configuración— y el
// proceso que sale. Puesto donde lo alcanzan las dos puertas, `lemon api run`
// funciona igual con Lemon abierto que en un agente de integración continua sin
// sesión gráfica, que es donde más vale: un marco de pruebas termina y ejecuta
// `lemon api run reporte-slack`.
//
// Es lo mismo que se hizo con `OrdenesDeBase` para las bases de datos, y por lo
// mismo.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// `lemon api` — saved requests: list them, save them, fire them.
//
// **It lives here and not inside the window on purpose.** A request needs no
// window, and `lemon api run` is worth most on a CI agent with no graphical
// session: a test run finishes and runs `lemon api run slack-report`.
#pragma once

#include <QString>

#include <functional>

#include "lemon/Ordenes.h"

namespace lemon {

class OrdenesDeApi {
public:
    // `hayQueCortar` se consulta mientras la petición corre; la consola no pasa
    // ninguna —no hay Escape que pulsar en un script—, la ventana pasa la suya.
    //
    // `confirmar` se llama antes de disparar algo que cambia cosas, con el
    // resumen de lo que va a pasar. Devuelve si se sigue. Sin ella —la
    // consola—, lo que cambia cosas necesita `--yes`, y contra producción
    // **el nombre del entorno escrito**.
    // `puedeIr` se pregunta **con la dirección ya resuelta**, justo antes de
    // disparar, y solo la pasa quien corre con una lista de sitios: una macro.
    // La consola y la ventana no pasan ninguna, porque a ellas no se les ha
    // acotado a dónde pueden ir.
    //
    // Está aquí y no en quien llama porque aquí es donde se sabe la dirección:
    // hasta que no se resuelve el entorno, la misma petición apunta a pruebas o
    // a producción. Preguntarlo antes sería preguntar por el sitio equivocado.
    static Respuesta atender(
        const Peticion& orden,
        const std::function<bool()>& hayQueCortar = {},
        const std::function<bool(const QString&)>& confirmar = {},
        const std::function<bool(const QString&)>& puedeIr = {});

    // El código de salida según lo que contestó el servidor: un script tiene que
    // poder saber si aquello fue bien sin ponerse a leer el texto.
    static int codigoSegunElEstado(int http);
};

}  // namespace lemon
