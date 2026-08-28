// Quien atiende lo que una macro pide, con ventana o sin ella.
//
// **El intérprete pide; Lemon hace** (`MACROS.md` §4). Esto es «Lemon hace»,
// sacado de la ventana para que la consola pueda hacerlo igual.
//
// El motivo es la 2.6: `lemon macro run` tiene que funcionar **sin sesión
// gráfica**, que es donde más valor tiene —un agente de integración continua no
// tiene escritorio—. Si la tubería no responde, la consola ejecuta la macro en
// su propio proceso, y para eso necesita atender los mismos verbos.
//
// Lo que **no** se hizo: escribir una segunda versión de los verbos para la
// consola. Dos copias de la comprobación de permisos es exactamente el sitio
// donde una se queda atrás y nadie se entera hasta que alguien la usa para
// saltarse la otra. Hay una, y la usan las dos puertas.
//
// Los cinco verbos que hablan con quien la ejecuta —`say`, `message`,
// `progress`, `ask`, `pick_file`— entran por función: la ventana pone las suyas
// y la consola pone las que escriben por la salida. Sin ellas puestas, `ask` y
// `pick_file` devuelven `nil`, que es lo mismo que contestan cuando alguien
// cierra el diálogo: la macro ya tiene que saber manejarlo.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Who serves what a macro asks for, with a window or without one.
//
// **The interpreter asks; Lemon does** (`MACROS.en.md` §4). This is "Lemon
// does", taken out of the window so the console can do it too — `lemon macro
// run` has to work **with no graphical session**, which is where it is worth
// most.
//
// What was **not** done: writing a second version of the verbs for the console.
// Two copies of the permission check is exactly where one falls behind and
// nobody finds out until somebody uses it to get around the other. There is one,
// and both doors use it.
#pragma once

#include <QJsonObject>
#include <QJsonValue>
#include <QSet>
#include <QString>

#include <functional>

#include "Verbos.h"

namespace lemon {

class Ajustes;
class Buscador;
class Destinos;
class Indice;

// Lo que un permiso significa, en lenguaje llano. La pantalla que los concede la
// mira gente que no programa: ahí no dice `read`, dice lo que eso quiere decir.
QString queSignifica(Permiso p);

class AnfitrionDeMacro {
public:
    // Lo que hace falta para atender. Nada de esto se posee: viven fuera.
    struct Piezas {
        Indice* indice = nullptr;
        Buscador* buscador = nullptr;
        Destinos* destinos = nullptr;
        Ajustes* ajustes = nullptr;
    };

    // Los verbos que hablan con quien la ejecuta. Sin poner, se contesta lo que
    // corresponde a «no hay nadie mirando».
    struct Voces {
        std::function<void(const QString&)> decir;
        // Devuelve si se llegó a enseñar. Con la ventana cerrada, no se abre:
        // la regla 4 manda, y una macro puede correr mientras se hace otra cosa.
        std::function<bool(const QString&, int)> avisar;
        std::function<void(int, int, const QString&)> avanzar;
        // `ask` y `pick_file`. Devuelve falso si no hay respuesta: la macro
        // recibe `nil`.
        std::function<bool(const QString&, const QJsonObject&, QString*)> preguntar;
        // `run`: la salida a Windows. Bloquea hasta que el comando acaba o
        // alguien lo corta, y devuelve `{code, output, cancelled}`.
        //
        // Va por el puente de PowerShell que ya existe, con su salida en vivo y
        // sus barras: no se monta nada nuevo (`MACROS.md` §5).
        std::function<bool(const QString&, QJsonObject*, QString*)> ejecutar;
        // `api_run` y `api_request`: la salida a la red, por `lemon-http.exe`.
        //
        // La comprobación de a **dónde** puede ir la macro no está aquí: está en
        // `atender`, del lado de Lemon, igual que los permisos. El intérprete
        // pide; Lemon mira si le corresponde.
        std::function<bool(const QJsonObject&, QJsonObject*, QString*)> pedirALaRed;
        // `api_run`: una petición **guardada**, por la misma puerta que la
        // consola —`lemon api run`—, que es donde se resuelve el entorno, la
        // credencial y lo de preguntar antes de lo que cambia cosas.
        //
        // Va aparte de `pedirALaRed` porque la dirección **no la escribe la
        // macro**: está guardada, y hasta que no se resuelve el entorno no se
        // sabe a dónde va. Por eso el permiso viaja como una pregunta —`puedeIr`,
        // con el anfitrión ya resuelto— y la contesta quien tiene la lista.
        std::function<bool(const QString&, const QJsonObject&,
                           const std::function<bool(const QString&)>&,
                           QJsonObject*, QString*)>
            dispararGuardada;
        // `db_query` y `db_schema`: hablar con una base, por `lemon-sql.exe`.
        //
        // Igual que con la red, la comprobación de **a cuál** puede ir la macro
        // no está aquí: está en `atender`, del lado de Lemon. El intérprete
        // pide; Lemon mira si le corresponde.
        std::function<bool(const QJsonObject&, QJsonObject*, QString*)> preguntarALaBase;
    };

    AnfitrionDeMacro(Piezas piezas, Voces voces);

    // Lo que se le concedió a la macro que está corriendo. Vacío entre una y
    // otra: una macro no hereda lo de la anterior.
    void establecerPermisos(const QSet<Permiso>& cuales) { m_permisos = cuales; }
    // Y a qué sitios puede ir, si declaró `net`. **Sin lista no va a ninguno**:
    // un permiso de red sin decir a dónde es un permiso para ir a cualquier
    // sitio, y eso es lo que la octava regla no permite.
    void establecerDominios(const QStringList& cuales) { m_dominios = cuales; }
    // Y a qué bases, si declaró `db`. **Sin lista no entra en ninguna**: un
    // permiso de base de datos sin decir a cuál es un permiso para entrar en
    // todas, y en una de ellas están los clientes.
    void establecerConexiones(const QStringList& cuales) { m_conexiones = cuales; }
    const QSet<Permiso>& permisos() const { return m_permisos; }

    // Atender una petición. Devuelve falso y llena `porque` si no se puede.
    bool atender(const QString& verbo, const QJsonObject& args, QJsonValue* valor,
                 QString* porque);

    // La regla 5: una macro no alcanza lo que el índice no alcanza.
    bool noLlegaAhi(const QString& ruta, QString* porque) const;
    // ¿Puede esta macro hablar con este sitio?
    bool alcanzaA(const QString& anfitrion) const;
    // ¿Y con esta base?
    bool puedeConLaBase(const QString& conexion) const;

private:
    Piezas m_piezas;
    Voces m_voces;
    QSet<Permiso> m_permisos;
    QStringList m_dominios;
    QStringList m_conexiones;
};

}  // namespace lemon
