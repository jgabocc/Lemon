// Disparar una petición, que es lo único que sale del equipo.
//
// Lanza `lemon-http.exe` y espera su respuesta. **Aquí no hay ni una línea de
// red**: la hay allí, en el único proceso que sale, que es lo que la octava
// regla —enmendada en `Lemon.md` §0— permite y nada más.
//
// Lo usan las dos puertas: la ventana y la consola. Una sola forma de disparar,
// como una sola forma de comprobar los permisos.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Firing a request, which is the only thing that leaves the machine.
//
// It launches `lemon-http.exe` and waits for its answer. **There is not one line
// of network code here**: there is in there, in the only process that goes out.
#pragma once

#include <QJsonObject>
#include <QString>

namespace lemon {

class SalidaALaRed {
public:
    static QString rutaDelProceso();
    static bool hayProceso();

    // Dispara y espera. `que` lleva `verb`, `url`, `headers`, `body`, `cred` y
    // `timeout`; `fuera` vuelve con `code`, `ms`, `bytes`, `file` y `headers`.
    //
    // **El valor de la credencial no pasa por aquí**: se manda su nombre, y
    // quien la resuelve es el proceso que sale.
    static bool disparar(const QJsonObject& que, QJsonObject* fuera,
                         QString* porque);
};

}  // namespace lemon
