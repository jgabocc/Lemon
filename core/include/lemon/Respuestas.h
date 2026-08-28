// De qué clase es lo que se pide, y si lo escrito vale.
//
// ── por qué esto vive aquí y no en la ventana ───────────────────────────────
//
// Una macro puede pedir un número, una fecha o un sí. Lo que hace falta decidir
// es **si lo que alguien escribió vale y en qué se convierte**, y eso no tiene
// nada que ver con pintar una caja: se puede probar con una tabla de entradas y
// otra de salidas, que es como se prueba lo que decide algo.
//
// ── y por qué normaliza ─────────────────────────────────────────────────────
//
// Lo que vuelve no es lo que se escribió: es lo que se escribió **puesto en la
// forma en que se usa**. Alguien escribe «1.234,56» porque así se escribe aquí,
// y la macro que lo recibe hace `tonumber` y se encuentra un `nil`; alguien
// escribe «26/08/2026» y lo que va a una consulta tiene que ser «2026-08-26».
//
// Devolver el texto tal cual sería dejarle ese trabajo a cada macro, y la
// segunda que se olvide manda el dato mal sin que nadie se entere.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// What kind of answer is being asked for, and whether what was typed holds up.
//
// A macro can ask for a number, a date or a yes. What has to be decided is
// whether what somebody typed is valid and what it turns into, and that has
// nothing to do with painting a box: it can be tested with a table of inputs and
// a table of outputs, which is how anything that decides gets tested.
//
// What comes back is not what was typed: it is what was typed **put in the form
// it gets used in**. Somebody writes «1.234,56» because that is how it is
// written here, and the macro doing `tonumber` finds a `nil`; somebody writes
// «26/08/2026» and what goes into a query has to be «2026-08-26».
#pragma once

#include <QString>

namespace lemon {

// Las clases que se pueden pedir. Son pocas a propósito: cada una tiene que
// significar algo distinto para quien contesta, no para quien programa.
enum class ClaseDeRespuesta {
    Texto,     // lo que sea
    Numero,    // con decimales
    Entero,    // sin ellos
    Fecha,     // año, mes y día
    SiONo,     // no se escribe: se elige
};

// De su nombre, el que escribe una macro: `number`, `int`, `date`, `bool`.
// Cualquier otra cosa —y nada— es texto.
ClaseDeRespuesta claseDesdeNombre(const QString& nombre);

// Si lo escrito vale para esa clase. `yaPuesto` vuelve con el valor
// normalizado: el número con punto, la fecha en `aaaa-mm-dd`.
bool valeComoRespuesta(ClaseDeRespuesta cual, const QString& escrito,
                       QString* yaPuesto);

// Lo que se le dice a quien escribió algo que no vale. Una frase, no un código.
QString queSeEsperaba(ClaseDeRespuesta cual);

}  // namespace lemon
