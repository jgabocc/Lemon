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

#include <functional>

namespace lemon {

class SalidaALaRed {
public:
    static QString rutaDelProceso();
    static bool hayProceso();

    // Dispara y espera. `que` lleva `verb`, `url`, `headers`, `body`, `cred` y
    // `timeout`; `fuera` vuelve con `code`, `ms`, `bytes`, `file` y `headers`.
    //
    // Y con `body` —y `json`, si lo que volvió lo era— cuando la respuesta cabe
    // en memoria. El archivo sigue estando: es lo que hace que una respuesta
    // enorme no la tumbe. Pero encadenar dos llamadas necesita el valor, no la
    // ruta de un archivo, y sacar el campo de una respuesta de dos kilobytes no
    // puede obligar a abrir un archivo temporal.
    //
    // **El valor de la credencial no pasa por aquí**: se manda su nombre, y
    // quien la resuelve es el proceso que sale.
    //
    // `hayQueCortar` se consulta mientras se espera. Cuando dice que sí se le
    // manda `cancel` al proceso, que suelta la descarga y borra lo que llevara
    // bajado: una respuesta a medias en un archivo temporal no le sirve a nadie
    // y ocupa lo que ocupe.
    static bool disparar(const QJsonObject& que, QJsonObject* fuera,
                         QString* porque,
                         const std::function<bool()>& hayQueCortar = {});
};

}  // namespace lemon
