// El informe de una ejecución: lo que se le enseña al cliente.
//
// ── por qué esto es la otra mitad del producto ──────────────────────────────
//
// Una suite que solo produce pasa/falla es una suite en la que nadie fuera de
// QA confía. Lo que se entrega en un cierre de sprint no es un código de
// salida: es un documento que alguien abre, lee y adjunta.
//
// ── las cuatro decisiones de forma, y por qué ───────────────────────────────
//
// 1. **HTML sin nada externo.** Ni una hoja de estilo, ni una fuente, ni una
//    imagen por dirección: todo dentro. Se abre desde un pendrive y desde una
//    máquina sin internet, y se puede publicar tal cual. Un reporte que pide
//    algo por la red es un reporte que un día se ve en blanco.
// 2. **Los fallos arriba.** Nadie abre esto para leer lo que salió bien.
// 3. **Un caso plegado por defecto**, y un caso por página al imprimir, para
//    poder mandar uno solo.
// 4. **La evidencia en el orden en que se produjo**, nunca agrupada por tipo.
//
// ── y los pasos que no se ejecutaron salen ──────────────────────────────────
//
// Un informe con siete pasos donde el caso tenía diez miente por omisión, y es
// la mentira más fácil de cometer sin querer: basta con recorrer solo lo que
// corrió.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The report of a run: what gets shown to the client.
//
// A suite that only produces pass/fail is one nobody outside QA trusts. What
// gets handed over at the end of a sprint is not an exit code: it is a document
// somebody opens, reads and attaches.
//
// Self-contained HTML — no stylesheet, no font, no image by URL: everything
// inside. It opens from a USB stick and from a machine with no internet. A
// report that fetches anything is a report that one day comes up blank.
//
// Failures first; nobody opens this to read what went well. Cases folded by
// default, one case per page when printed. Evidence in the order it was
// produced, never grouped by type. And steps that never ran are shown as such: a
// report with seven steps where the case had ten lies by omission.
#pragma once

#include <QList>
#include <QString>

#include "lemon/CasoDePrueba.h"

namespace lemon {

// La cabecera de la ejecución. Es lo que convierte el informe en algo que se
// puede defender en una revisión: cuándo, dónde, con qué y contra qué.
struct LaEjecucion {
    QString proyecto;
    QString cuando;      // ya escrito, para que esto no dependa del reloj
    QString maquina;
    QString usuario;
    QString entorno;
    QString navegador;   // qué navegador y qué versión — parte de la evidencia
    qint64 ms = 0;

    // Lo del cliente. Es lo que hace que el informe se firme con orgullo en vez
    // de reformatearlo a mano.
    QString piePagina;
    QString colorPrincipal;
    QString logoPng;     // ya en base64, porque va incrustado

    QList<CasoDePrueba> casos;
};

class Informe {
public:
    // El HTML entero, en un archivo, sin nada de fuera.
    static QString comoHtml(const LaEjecucion& que);

    // El mismo contenido como JSON, para que un servidor de integración o un
    // sistema de gestión de casos lo consuma **sin analizar HTML**. Analizar
    // HTML para sacar un resultado es lo que obliga a no cambiar nunca el
    // diseño.
    static QString comoJson(const LaEjecucion& que);

    // Cuántos casos de cada resultado. Sale en el resumen y en el código de
    // salida de la consola.
    static int cuantosCasos(const LaEjecucion& que, bool pasaron);
    static int cuantosPasos(const LaEjecucion& que, ComoAcabo cual);
};

}  // namespace lemon
