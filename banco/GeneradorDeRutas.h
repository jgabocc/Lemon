// Un disco de mentira que se parece a uno de verdad.
//
// **Todo lo que se mide sale de aquí**, incluida la fase de rendimiento que
// venga después, así que si esto miente miente todo lo demás.
//
// El generador anterior mentía, y se vio al comparar: sobre 700 000 entradas
// sintéticas buscar una letra costaba 15,5 ms, y sobre 700 000 reales, 30. No
// era «hay más datos»: eran otros datos.
//
//   ocho carpetas          frente a 96 564 en el disco de verdad
//   rutas de 70 caracteres frente a 104 de media
//   cuatro niveles         frente a nueve
//   el 25 % de los nombres con una «e», frente al 71 %
//
// Ese último es el que más pesa, y es el que explica casi todo el hueco: buscar
// «e» cuesta en proporción a cuántos nombres la llevan.
//
// Las cifras de referencia están medidas sobre el índice de un equipo de trabajo
// con 667 627 entradas, y están anotadas en `PROGRESS.md`.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// A fake disk that looks like a real one.
//
// **Everything measured comes from here**, including whatever performance phase
// comes later, so if this lies then everything else lies too.
//
// The previous generator lied, and it showed on comparison: over 700 000
// synthetic entries searching for one letter cost 15.5 ms, and over 700 000 real
// ones, 30. It was not "there is more data": it was different data.
//
//   eight folders          against 96 564 on the real disk
//   70-character paths     against 104 on average
//   four levels            against nine
//   25 % of names with an "e", against 71 %
//
// That last one weighs the most, and it explains almost all of the gap:
// searching "e" costs in proportion to how many names carry one.
#pragma once

#include <QList>
#include <QString>

#include "lemon/Entrada.h"

namespace pruebas {

// Cómo es el disco de verdad contra el que se compara. Medido, no supuesto.
struct Forma {
    double largoDeRuta = 0;
    double profundidad = 0;      // cuántas barras
    double largoDeNombre = 0;
    double archivosPorCarpeta = 0;
    double conUnaE = 0;          // proporción de nombres que llevan una «e»
    int carpetas = 0;
    int extensiones = 0;
};

// Lo medido sobre un disco de trabajo de verdad, 667 627 entradas.
Forma formaDeUnDiscoDeVerdad();

// Qué forma tiene lo que sea que se le pase.
Forma formaDe(const QList<lemon::Entrada>& entradas);

// Cuánto se parecen dos formas, de 0 a 1. Es la cifra que dice si el banco de
// pruebas sirve: se compara campo a campo y se toma lo peor, porque parecerse
// en cuatro cosas de cinco no basta.
double cuantoSeParecen(const Forma& a, const Forma& b);

// El disco de mentira. `semilla` fija hace que dos ejecuciones den lo mismo:
// una medición que cambia de datos entre una vuelta y otra no compara nada.
QList<lemon::Entrada> generarDisco(int cuantosArchivos, quint32 semilla = 7);

}  // namespace pruebas
