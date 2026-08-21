// Las cuentas rápidas.
//
// Lo que más importa aquí, y por eso va primero, es lo contrario de lo que
// parece: que una búsqueda normal **nunca** se confunda con una cuenta. Quien
// escribe "2024" busca una carpeta; si Lemon le contesta "2024" como resultado
// de una operación, ha perdido un resultado y ha ganado ruido.
#include <QtTest>

#include "lemon/Calculadora.h"
#include "prueba.h"

using namespace lemon;

class PruebaCalculadora : public QObject {
    Q_OBJECT

private slots:
    void loQueSeBuscaNoEsUnaCuenta();
    void lasCuatroDeSiempre();
    void seRespetaElOrden();
    void losParentesis();
    void decimalesConComaYConPunto();
    void laEquisMultiplica();
    void porcentajes();
    void potenciasYResto();
    void entreCeroNoSePuede();
    void loQueNoSeEntiendeNoDaNada();
    void elResultadoSeLeeEnCastellano();
};

// ── lo primero: no estorbar a quien busca ───────────────────────────────────

void PruebaCalculadora::loQueSeBuscaNoEsUnaCuenta() {
    const QStringList busquedas = {
        QStringLiteral("2024"),            // un año, no una pregunta
        QStringLiteral("notepad"),
        QStringLiteral("*.jpg"),
        QStringLiteral("informe-2024"),    // el guion es del nombre
        QStringLiteral("garita-03"),
        QStringLiteral("D:\\Proyectos"),
        QStringLiteral("factura 500"),
        QStringLiteral("v1.2.3"),
        QStringLiteral("192.168.1.1"),
        QStringLiteral("100"),
        QStringLiteral(""),
        QStringLiteral("   "),
        QStringLiteral("x"),
        QStringLiteral("+"),
        QStringLiteral("()"),
    };
    for (const QString& b : busquedas)
        QVERIFY2(!calcular(b), qPrintable(QStringLiteral("«%1» se tomó por una cuenta")
                                              .arg(b)));
}

// ── y ahora sí, las cuentas ─────────────────────────────────────────────────

void PruebaCalculadora::lasCuatroDeSiempre() {
    QCOMPARE(calcular(QStringLiteral("5*5")).resultado, 25.0);
    QCOMPARE(calcular(QStringLiteral("1200/800")).resultado, 1.5);
    QCOMPARE(calcular(QStringLiteral("12+30")).resultado, 42.0);
    QCOMPARE(calcular(QStringLiteral("100-58")).resultado, 42.0);

    // Con espacios por medio, que es como se escribe.
    QCOMPARE(calcular(QStringLiteral("  5 * 5  ")).resultado, 25.0);
    QVERIFY(calcular(QStringLiteral("5 * 5")));
}

void PruebaCalculadora::seRespetaElOrden() {
    QCOMPARE(calcular(QStringLiteral("2+3*4")).resultado, 14.0);
    QCOMPARE(calcular(QStringLiteral("2*3+4")).resultado, 10.0);
    QCOMPARE(calcular(QStringLiteral("100-20-30")).resultado, 50.0);
    QCOMPARE(calcular(QStringLiteral("100/10/2")).resultado, 5.0);
}

void PruebaCalculadora::losParentesis() {
    QCOMPARE(calcular(QStringLiteral("(2+3)*4")).resultado, 20.0);
    QCOMPARE(calcular(QStringLiteral("2*(3+4)")).resultado, 14.0);
    QCOMPARE(calcular(QStringLiteral("((1+2)*(3+4))")).resultado, 21.0);

    // Sin cerrar no vale.
    QVERIFY(!calcular(QStringLiteral("(2+3")));
    QVERIFY(!calcular(QStringLiteral("2+3)")));
}

void PruebaCalculadora::decimalesConComaYConPunto() {
    QCOMPARE(calcular(QStringLiteral("1,5*2")).resultado, 3.0);
    QCOMPARE(calcular(QStringLiteral("1.5*2")).resultado, 3.0);
    QCOMPARE(calcular(QStringLiteral("0,1+0,2")).resultado, 0.30000000000000004);

    // Dos separadores en el mismo número no son un número.
    QVERIFY(!calcular(QStringLiteral("1.2.3*2")));
}

void PruebaCalculadora::laEquisMultiplica() {
    QCOMPARE(calcular(QStringLiteral("5x5")).resultado, 25.0);
    QCOMPARE(calcular(QStringLiteral("5 X 5")).resultado, 25.0);
    QCOMPARE(calcular(QString::fromUtf8("5 × 5")).resultado, 25.0);
    QCOMPARE(calcular(QString::fromUtf8("10 ÷ 4")).resultado, 2.5);
}

void PruebaCalculadora::porcentajes() {
    // Un tanto por ciento suelto sí vale: "15%" es 0,15, que es lo que
    // contesta cualquier calculadora. No estorba a nadie, porque el resultado
    // se enseña como una fila más y los archivos siguen saliendo igual.
    QCOMPARE(calcular(QStringLiteral("15%")).resultado, 0.15);
    QCOMPARE(calcular(QStringLiteral("200*15%")).resultado, 30.0);
    QCOMPARE(calcular(QStringLiteral("50%*80")).resultado, 40.0);
}

void PruebaCalculadora::potenciasYResto() {
    QCOMPARE(calcular(QStringLiteral("2^10")).resultado, 1024.0);
    QCOMPARE(calcular(QStringLiteral("2^3^2")).resultado, 512.0);  // de derecha a izquierda
    QCOMPARE(calcular(QStringLiteral("17%5")).resultado, 2.0);
    QCOMPARE(calcular(QStringLiteral("-3*4")).resultado, -12.0);
    QCOMPARE(calcular(QStringLiteral("10*-2")).resultado, -20.0);
}

void PruebaCalculadora::entreCeroNoSePuede() {
    QVERIFY(!calcular(QStringLiteral("5/0")));
    QVERIFY(!calcular(QStringLiteral("5%0")));
    QVERIFY(!calcular(QStringLiteral("5/(3-3)")));
}

void PruebaCalculadora::loQueNoSeEntiendeNoDaNada() {
    const QStringList raras = {
        QStringLiteral("5**5"),   QStringLiteral("5*"),      QStringLiteral("*5"),
        QStringLiteral("5 5"),    QStringLiteral("()*3"),    QStringLiteral("--"),
        QStringLiteral("5+"),     QStringLiteral("/"),
    };
    for (const QString& r : raras)
        QVERIFY2(!calcular(r), qPrintable(QStringLiteral("«%1» dio resultado").arg(r)));
}

void PruebaCalculadora::elResultadoSeLeeEnCastellano() {
    // Enteros con separador de millar y sin decimales de relleno.
    QCOMPARE(comoSeLeeElNumero(25), QStringLiteral("25"));
    // En castellano, hasta diez mil no se pone separador de millar: se escribe
    // 1500, no 1.500. A partir de ahí sí.
    QCOMPARE(comoSeLeeElNumero(1500), QStringLiteral("1500"));
    QCOMPARE(comoSeLeeElNumero(1234567), QString::fromUtf8("1.234.567"));

    // Y los decimales con coma, sin ceros de más.
    QCOMPARE(comoSeLeeElNumero(1.5), QStringLiteral("1,5"));
    QCOMPARE(comoSeLeeElNumero(0.25), QStringLiteral("0,25"));

    QCOMPARE(calcular(QStringLiteral("1200/800")).comoSeLee, QStringLiteral("1,5"));
    QCOMPARE(calcular(QStringLiteral("3000*500")).comoSeLee,
             QString::fromUtf8("1.500.000"));
    QCOMPARE(calcular(QStringLiteral("1000+500")).comoSeLee, QStringLiteral("1500"));
}

LEMON_PRUEBA(PruebaCalculadora);

#include "tst_calculadora.moc"
