// `lemon bench` — correr el banco y comparar vueltas.
//
// **Sin la ventana**, para los módulos que no la necesiten. Un banco que solo
// corre con la ventana delante es un banco que no corre en un agente de
// integración continua, que es donde de verdad hace falta que corra: ahí es
// donde una regresión se caza el día que entra y no tres semanas después.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// `lemon bench` — run the benchmark and compare runs.
//
// **Without the window**, for the modules that do not need it. A benchmark that
// only runs with the window in front does not run on a CI agent, which is where
// a regression gets caught the day it lands instead of three weeks later.
#pragma once

#include "lemon/Ordenes.h"

namespace lemon {

class OrdenesDelBanco {
public:
    static Respuesta atender(const Peticion& orden);
};

}  // namespace lemon
