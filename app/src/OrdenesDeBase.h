// `lemon db` — guardar bases de datos, mirarlas y consultarlas.
//
// **Vive aquí y no dentro de la ventana a propósito.** Una consulta no necesita
// ninguna ventana: necesita la lista de conexiones —que está en la
// configuración— y el proceso que sale. Poniéndola en el sitio que alcanzan las
// dos puertas, `lemon db query` funciona igual con Lemon abierto que en un
// agente de integración continua sin sesión gráfica, que es donde más vale.
//
// Es lo mismo que se hizo con `SinVentana` para las macros, y por lo mismo.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// `lemon db` — save databases, look at them and query them.
//
// **It lives here and not inside the window on purpose.** A query needs no
// window: it needs the connection list —which is in the settings— and the
// process that goes out. Put where both doors reach it, `lemon db query` works
// the same with Lemon open and on a CI agent with no graphical session, which is
// where it is worth most.
#pragma once

#include <QString>

#include <functional>

#include "lemon/Ordenes.h"

namespace lemon {

class OrdenesDeBase {
public:
    // `hayQueCortar` se consulta mientras la consulta corre. Cuando dice que sí,
    // se corta **en el servidor**. La consola no pasa ninguna —no hay Escape que
    // pulsar en un script—; la ventana pasa la suya.
    static Respuesta atender(const Peticion& orden,
                             const std::function<bool()>& hayQueCortar = {});

    // El nombre con el que se guarda la contraseña de una conexión en el
    // Almacén de Windows. Se deriva del nombre de la conexión para que se vea de
    // qué es al mirar el Almacén, y para que quitarla se la lleve.
    static QString credencialDe(const QString& conexion);
};

}  // namespace lemon
