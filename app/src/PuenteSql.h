// Hablar con una base de datos, que es lo otro que sale del equipo.
//
// Lanza `lemon-sql.exe` y espera su respuesta. **Aquí no hay ni una línea de
// SQL abierta contra un servidor**: la hay allí, en el proceso que sale, que es
// lo que la octava regla —enmendada en `Lemon.md` §0— permite y nada más.
//
// Lo usan las dos puertas: la ventana y la consola. Una sola forma de
// preguntar, como una sola forma de comprobar los permisos.
//
// ── por qué en otro proceso ─────────────────────────────────────────────────
//
// Por la tercera regla, y aquí no es teórica: **un servidor caído bloquea una
// conexión durante minutos**. Dentro de la ventana eso es la ventana muerta ese
// rato. Fuera es un proceso que se puede matar.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Talking to a database, the other thing that leaves the machine.
//
// It launches `lemon-sql.exe` and waits for its answer. There is not one line of
// server-facing SQL here: it lives in the process that goes out.
//
// It runs out of process because of the third rule, which here is not
// theoretical: a server that is down blocks a connection for minutes.
#pragma once

#include <QJsonObject>
#include <QString>

#include <functional>

namespace lemon {

class PuenteSql {
public:
    static QString rutaDelProceso();
    static bool hayProceso();

    // Pregunta y espera. `que` lleva `do` —`test`, `schema` o `query`—, `conn`,
    // y lo que pida cada una. `fuera` vuelve con lo que conteste el proceso.
    //
    // `hayQueCortar` se consulta mientras se espera. Cuando dice que sí, se le
    // manda `cancel` al proceso, que **mata la consulta en el servidor** y no
    // solo deja de escuchar: una consulta viva al otro lado sigue comiéndose la
    // CPU y sigue con sus bloqueos puestos.
    //
    // El tope en milisegundos es lo que se espera **como mucho**; 0 quiere decir
    // sin tope, y entonces la única forma de salir es cortando.
    static bool hablar(const QJsonObject& que, QJsonObject* fuera, QString* porque,
                       const std::function<bool()>& hayQueCortar = {},
                       int topeMs = 0);
};

}  // namespace lemon
