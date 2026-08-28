// Los flujos que se guardan con nombre, para poder lanzarlos escribiéndolo.
//
// Vive en `lemon-core` y no en la ventana por la misma razón que las peticiones
// y las bases: **un flujo no necesita ninguna ventana**. Necesita lo guardado,
// que está en la configuración, y las puertas que ya existen. Puesto aquí,
// `lemon flow run cierre-mensual` funciona igual con Lemon abierto que en un
// agente de integración continua sin sesión gráfica, que es donde más vale.
//
// ── lo que se guarda y lo que no ────────────────────────────────────────────
//
// Se guarda **la forma del flujo**: qué pasos hay, de qué clase es cada uno, a
// qué macro, conexión o petición apunta, y los valores que mete —con sus
// `{{paso.campo}}` dentro, tal cual se escribieron—.
//
// **No se guarda ni un valor de credencial**, igual que en las peticiones: un
// paso apunta a una petición guardada por su nombre, y quien resuelve la
// credencial es el proceso que sale. Un flujo se puede enseñar, copiar a otro
// equipo o guardar donde sea sin repartir nada.
//
// ── y no se guarda uno que no vale ──────────────────────────────────────────
//
// Nombres repetidos, referencias a pasos que no existen y corros se cazan **al
// guardar**, que es lo que dice `Flujo.h` y por lo que ahí está el grafo: un
// error que solo aparece a mitad de una vuelta ya ha hecho la mitad de las
// llamadas, y esas no se deshacen.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The workflows saved by name, so they can be fired by typing it.
//
// It lives in `lemon-core` and not in the window for the same reason saved
// requests and databases do: **a workflow needs no window**. It needs what is
// saved —which is in the settings— and the doors that already exist. Put here,
// `lemon flow run month-end` works the same with Lemon open as on a CI agent
// with no graphical session, which is where it is worth most.
//
// What is stored is the shape of the workflow: which steps there are, what
// class each one is, which macro, connection or request it points at, and the
// values it puts in —with their `{{step.field}}` inside, exactly as written—.
//
// **Not one credential value is stored**, just as with requests: a step points
// at a saved request by name, and the credential is resolved by the process
// that goes out. A workflow can be shown, copied to another machine or kept
// anywhere without handing anything out with it.
//
// And one that does not hold up is not saved: duplicate names, references to
// steps that do not exist and cycles are caught when saving.
#pragma once

#include <QList>
#include <QString>

#include "lemon/Flujo.h"

namespace lemon {

class FlujosGuardados {
public:
    static QList<Flujo> todos();
    static Flujo porNombre(const QString& nombre);

    // Guarda uno. Devuelve falso si no vale; `porque` dice cuál es el primer
    // problema, ya en la lengua de quien mira.
    static bool poner(const Flujo& cual, QString* porque = nullptr);
    static bool quitar(const QString& nombre);

    // Lo que está mal en un flujo, dicho en una frase. Vacío si vale.
    //
    // Está aquí y no en `Flujo` porque `Flujo` no sabe de idiomas: ahí viven las
    // reglas, y aquí la forma de contarlas.
    static QString queLeFalta(const Flujo& cual);
};

}  // namespace lemon
