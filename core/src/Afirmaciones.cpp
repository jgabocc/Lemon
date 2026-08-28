#include "lemon/Afirmaciones.h"

#include <QRegularExpression>

#include "lemon/Textos.h"

namespace lemon {

LoQuePaso sonIguales(const QString& esperado, const QString& real) {
    LoQuePaso fuera;
    fuera.cuadro = esperado == real;
    // Y cuando cuadra también se escribe. Un paso en verde sin resultado real
    // deja un reporte que dice «pasó» sin decir contra qué, y eso no es
    // evidencia: es una afirmación.
    fuera.queSeEncontro = fuera.cuadro
                              ? F(Txt::afirma_salioLoEsperado)
                                    .con(QStringLiteral("real"), real)
                              : F(Txt::afirma_seEsperaba)
                                    .con(QStringLiteral("esperado"), esperado)
                                    .con(QStringLiteral("real"), real);
    return fuera;
}

LoQuePaso esVerdad(bool condicion, const QString& que) {
    LoQuePaso fuera;
    fuera.cuadro = condicion;
    // `que` es lo que se estaba comprobando. Sin ello la frase sería «era
    // falso», que no le dice nada a quien lee el reporte tres semanas después.
    fuera.queSeEncontro = condicion
                              ? F(Txt::afirma_seCumplio).con(QStringLiteral("que"), que)
                              : F(Txt::afirma_noSeCumplio).con(QStringLiteral("que"), que);
    return fuera;
}

LoQuePaso contiene(const QString& texto, const QString& trozo) {
    LoQuePaso fuera;
    fuera.cuadro = texto.contains(trozo);
    fuera.queSeEncontro = fuera.cuadro
                              ? F(Txt::afirma_siContiene)
                                    .con(QStringLiteral("trozo"), trozo)
                              : F(Txt::afirma_noContiene)
                                    .con(QStringLiteral("trozo"), trozo)
                                    .con(QStringLiteral("real"), texto);
    return fuera;
}

LoQuePaso casaCon(const QString& texto, const QString& patron) {
    LoQuePaso fuera;
    const QRegularExpression cual(patron);
    // Una expresión mal escrita **es un fallo y se dice**. Tratarla como «no
    // casó» convertiría una errata en una prueba que falla por otra razón.
    if (!cual.isValid()) {
        fuera.cuadro = false;
        fuera.queSeEncontro = F(Txt::afirma_patronRoto)
                                  .con(QStringLiteral("patron"), patron)
                                  .con(QStringLiteral("dijo"), cual.errorString());
        return fuera;
    }
    fuera.cuadro = cual.match(texto).hasMatch();
    fuera.queSeEncontro = fuera.cuadro
                              ? F(Txt::afirma_siCasa).con(QStringLiteral("patron"), patron)
                              : F(Txt::afirma_noCasa)
                                    .con(QStringLiteral("patron"), patron)
                                    .con(QStringLiteral("real"), texto);
    return fuera;
}

LoQuePaso sonTantas(int cuantas, int esperadas) {
    LoQuePaso fuera;
    fuera.cuadro = cuantas == esperadas;
    fuera.queSeEncontro = fuera.cuadro
                              ? F(Txt::afirma_tantasFilas, cuantas)
                                    .con(QStringLiteral("n"), cuantas)
                              : F(Txt::afirma_otrasFilas)
                                    .con(QStringLiteral("esperadas"), esperadas)
                                    .con(QStringLiteral("n"), cuantas);
    return fuera;
}

LoQuePaso sonEstas(const QStringList& hay, const QStringList& esperadas) {
    LoQuePaso fuera;
    // En orden, y no como conjuntos. Que estén los 24 estados y que estén en el
    // orden correcto son dos cosas, y la segunda también es un caso de prueba.
    fuera.cuadro = hay == esperadas;
    fuera.queSeEncontro =
        fuera.cuadro
            ? F(Txt::afirma_laListaCuadra)
                  .con(QStringLiteral("real"), hay.join(QStringLiteral(", ")))
            : F(Txt::afirma_otraLista)
                  .con(QStringLiteral("esperada"), esperadas.join(QStringLiteral(", ")))
                  .con(QStringLiteral("real"), hay.join(QStringLiteral(", ")));
    return fuera;
}

LoQuePaso seVeia(bool seVe, const QString& lectura) {
    LoQuePaso fuera;
    fuera.cuadro = seVe;
    fuera.queSeEncontro = seVe
                              ? F(Txt::afirma_siSeVe).con(QStringLiteral("lectura"), lectura)
                              : F(Txt::afirma_noSeVe).con(QStringLiteral("lectura"), lectura);
    return fuera;
}

}  // namespace lemon
