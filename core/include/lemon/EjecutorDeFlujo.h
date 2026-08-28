// Correr un flujo: el orden, la sustitución, y qué hacer cuando algo falla.
//
// ── por qué está separado de quien hace los pasos ───────────────────────────
//
// `Flujo` decide el orden y qué valor sale de cada paso, y no ejecuta nada.
// Aquí se recorre ese orden, se sustituyen los `{{paso.campo}}` con lo que
// dejaron los anteriores, y se va llamando a **alguien de fuera** que sí tiene
// manos: la consulta, la petición y la macro se hacen por las puertas que ya
// existen.
//
// Ese «alguien de fuera» entra como una función, y por eso esto se puede probar
// entero sin base de datos, sin red y sin ventana: se le dan pasos de mentira y
// se comprueba **el orden en que los pide y con qué valores**, que es lo único
// que decide esta pieza.
//
// ── lo que pasa cuando un paso falla ────────────────────────────────────────
//
// **Se para.** Un flujo es una cadena: si el paso que traía el token falló, los
// que lo usaban no pueden hacer nada bueno con un hueco. Seguir sería mandar
// llamadas a medias, que es justo lo que las reglas de `Flujo` evitan al sacar
// los valores.
//
// Pero los que quedaban **salen igual en el resultado**, marcados como no
// hechos. Un informe con tres pasos donde el flujo tenía siete miente por
// omisión, y lo primero que se pregunta cuando algo falla es hasta dónde llegó.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Running a workflow: the order, the substitution, and what happens on failure.
//
// `Flujo` decides the order and what value comes out of each step, and executes
// nothing. Here that order is walked, the `{{step.field}}` references are
// replaced with what earlier steps gave, and **somebody from outside** —who does
// have hands— is called for each one: the query, the request and the macro go
// through the doors that already exist.
//
// That somebody comes in as a function, which is why this can be tested whole
// with no database, no network and no window: give it fake steps and check the
// order it asks for them in and with which values, which is the only thing this
// piece decides.
//
// **On failure it stops.** A workflow is a chain: if the step that carried the
// token failed, the ones using it can do nothing good with a hole. But the
// remaining steps still come out in the result, marked as not run: a report with
// three steps where the workflow had seven lies by omission.
#pragma once

#include <QList>
#include <QString>

#include <functional>

#include "lemon/Flujo.h"

namespace lemon {

// Cómo le fue a un paso.
struct LoQuePasoEnUnPaso {
    QString nombre;
    ClaseDePaso clase = ClaseDePaso::Peticion;

    // **Hecho y bien no son lo mismo.** Un paso que no se llegó a hacer —porque
    // uno de antes falló, o porque alguien dijo que no— no es un paso fallido,
    // y contarlos juntos convierte «se paró en el segundo» en «fallaron seis».
    bool hecho = false;
    bool bien = false;
    bool loParoAlguien = false;   // se preguntó y se dijo que no

    QString porque;    // si no fue bien
    QString resumen;   // «200 · 12 ms», «3 filas»: lo que se enseña en una línea
    qint64 ms = 0;
};

struct LoQuePasoEnElFlujo {
    bool bien = false;
    QString porque;   // lo que impidió empezar, si no se empezó
    QList<LoQuePasoEnUnPaso> pasos;

    int cuantosHechos() const {
        int n = 0;
        for (const LoQuePasoEnUnPaso& p : pasos)
            if (p.hecho) ++n;
        return n;
    }
};

class EjecutorDeFlujo {
public:
    // Hacer un paso de verdad. Lo recibe **ya sustituido**: donde ponía
    // `{{auth.token}}` ya está el token.
    using Hacer = std::function<bool(const PasoDelFlujo& paso,
                                     LoQueDioUnPaso* dio, QString* porque,
                                     QString* resumen)>;

    // Preguntar antes de hacerlo, con el paso ya sustituido y el resumen de lo
    // que va a pasar. Devuelve si se sigue.
    //
    // **Se pregunta por todos los pasos, no solo por los que escriben.** Quién
    // merece pregunta y quién no es una decisión del producto —un `GET` no la
    // merece, un `DELETE` sí— y vive donde viven esas reglas, no aquí. Sin
    // función, no se pregunta nada: es lo que hace falta en un agente de
    // integración continua, donde no hay nadie a quien preguntarle.
    using Preguntar = std::function<bool(const PasoDelFlujo& paso,
                                         const QString& resumen)>;

    static LoQuePasoEnElFlujo correr(const Flujo& cual, const Hacer& hacer,
                                     const Preguntar& preguntar = {});

    // Los pasos en el orden en que se van a hacer, para poder enseñarlo antes de
    // tocar nada. Vacío si el flujo no vale.
    static QStringList plan(const Flujo& cual) { return cual.orden(); }

    // El resumen de un paso, para la pregunta y para el informe: qué se va a
    // hacer y contra qué. Con los valores ya sustituidos.
    static QString resumirElPaso(const PasoDelFlujo& paso);
};

}  // namespace lemon
