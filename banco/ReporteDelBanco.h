// El informe del banco: una página, sin nada de fuera.
//
// Reutiliza lo de la fase T2 —HTML de una página, paleta de Lemon, se abre sin
// internet— con lo que un banco necesita y un reporte de pruebas no:
//
// - **La comparación con la vuelta anterior**, con el porcentaje de cambio. Es
//   lo único que convierte una cifra en información: que buscar cueste 12 ms no
//   dice nada; que costara 8 la semana pasada, sí.
// - **Filtrable por módulo**, que es de lo que va la separación por motor.
// - Las cifras que están **rozando su límite**, arriba y marcadas.
// - Histórico con tope, como el de T2: una carpeta que crece sin límite acaba
//   llena de vueltas de hace ocho meses.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The benchmark's report: one page, nothing external.
//
// It reuses phase T2's shape with what a benchmark needs and a test report does
// not: **comparison with the previous run**, filterable by module, and the
// figures **close to their limit** at the top and marked.
#pragma once

#include <QString>

#include "Banco.h"

namespace lemon {

class ReporteDelBanco {
public:
    // Cuántas vueltas se guardan. Con tope, por lo mismo que el de T2.
    static constexpr int kCuantasSeGuardan = 20;

    // Dónde viven las vueltas. Junto al índice, en la carpeta de datos.
    static QString carpeta();

    // Guarda la vuelta y escribe su informe. Devuelve la carpeta de la vuelta.
    static QString guardar(const Vuelta& v, QString* porque = nullptr);

    // Las vueltas que hay, de la más nueva a la más vieja, por su nombre —que es
    // su fecha—.
    static QStringList vueltas();
    static Vuelta leer(const QString& cual);

    // El informe de una vuelta, comparada con otra. `contra` vacío significa la
    // anterior a esa.
    static QString comoHtml(const Vuelta& v, const Vuelta& contra,
                            const QString& nombreDeContra);

    // Y la página que enseña las últimas, con su tope.
    static bool escribirElHistorico(QString* porque = nullptr);

    // La comparación en texto, para la consola.
    static QString comoTexto(const Vuelta& v, const Vuelta& contra);
};

}  // namespace lemon
