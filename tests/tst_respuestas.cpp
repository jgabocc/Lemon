// De qué clase es lo que se pide, y si lo escrito vale.
//
// **Sin ventana.** Lo que decide si «1.234,56» es un número y en qué se
// convierte no tiene nada que ver con pintar una caja, así que se prueba con
// una tabla de entradas y otra de salidas.
//
// Y lo que se comprueba no es solo que acepte: es **en qué lo convierte**. Un
// número que vuelve como se escribió obliga a cada macro a arreglarlo, y la
// segunda que se olvide hace la cuenta con basura sin que nadie se entere.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// What kind of answer is being asked for, and whether what was typed holds up.
//
// No window: what decides whether «1.234,56» is a number, and what it turns
// into, has nothing to do with painting a box.
//
// And what is checked is not only that it accepts: it is **what it turns into**.
// A number that comes back as typed makes every macro fix it, and the second one
// that forgets does the sum with rubbish and nobody finds out.
#include <QtTest>

#include "lemon/Respuestas.h"
#include "prueba.h"

using namespace lemon;

class PruebaRespuestas : public QObject {
    Q_OBJECT

private slots:
    void elNombreDiceLaClase() {
        QVERIFY(claseDesdeNombre(QStringLiteral("number")) == ClaseDeRespuesta::Numero);
        QVERIFY(claseDesdeNombre(QStringLiteral("int")) == ClaseDeRespuesta::Entero);
        QVERIFY(claseDesdeNombre(QStringLiteral("date")) == ClaseDeRespuesta::Fecha);
        QVERIFY(claseDesdeNombre(QStringLiteral("bool")) == ClaseDeRespuesta::SiONo);

        // Y los de siempre en español, como en todo lo demás.
        QVERIFY(claseDesdeNombre(QStringLiteral("entero")) == ClaseDeRespuesta::Entero);
        QVERIFY(claseDesdeNombre(QStringLiteral("fecha")) == ClaseDeRespuesta::Fecha);

        // Lo que no se reconoce es texto, no un error: una macro que escriba
        // `type = "cualquier cosa"` sigue preguntando.
        QVERIFY(claseDesdeNombre(QStringLiteral("loQueSea")) == ClaseDeRespuesta::Texto);
        QVERIFY(claseDesdeNombre(QString()) == ClaseDeRespuesta::Texto);
    }

    // ── un número se escribe de dos formas y sale de una ──────────────────
    void unNumeroSeEscribeComoSeEscribeAqui() {
        QString puesto;

        QVERIFY(valeComoRespuesta(ClaseDeRespuesta::Numero,
                                  QStringLiteral("1234.56"), &puesto));
        QCOMPARE(puesto, QStringLiteral("1234.56"));

        // Con coma decimal, que es como se escribe aquí.
        QVERIFY(valeComoRespuesta(ClaseDeRespuesta::Numero,
                                  QStringLiteral("1234,56"), &puesto));
        QCOMPARE(puesto, QStringLiteral("1234.56"));

        // Con miles y decimales, de las dos maneras. Manda el último separador.
        QVERIFY(valeComoRespuesta(ClaseDeRespuesta::Numero,
                                  QStringLiteral("1.234,56"), &puesto));
        QCOMPARE(puesto, QStringLiteral("1234.56"));
        QVERIFY(valeComoRespuesta(ClaseDeRespuesta::Numero,
                                  QStringLiteral("1,234.56"), &puesto));
        QCOMPARE(puesto, QStringLiteral("1234.56"));

        // Y uno solo con tres cifras detrás es de los miles: «1.234» son mil
        // doscientos treinta y cuatro, no uno con doscientos treinta y cuatro.
        QVERIFY(valeComoRespuesta(ClaseDeRespuesta::Numero,
                                  QStringLiteral("1.234"), &puesto));
        QCOMPARE(puesto, QStringLiteral("1234"));

        // Pero con dos, es decimal.
        QVERIFY(valeComoRespuesta(ClaseDeRespuesta::Numero,
                                  QStringLiteral("1.23"), &puesto));
        QCOMPARE(puesto, QStringLiteral("1.23"));

        // Un entero vuelve sin `.0` detrás: lo que lo reciba no espera eso.
        QVERIFY(valeComoRespuesta(ClaseDeRespuesta::Numero,
                                  QStringLiteral("50"), &puesto));
        QCOMPARE(puesto, QStringLiteral("50"));
    }

    void loQueNoEsUnNumeroNoPasa() {
        QString puesto;
        for (const char* mal : {"", "   ", "cincuenta", "50 dolares", "5,,5", "abc"})
            QVERIFY2(!valeComoRespuesta(ClaseDeRespuesta::Numero,
                                        QString::fromLatin1(mal), &puesto),
                     mal);
    }

    // ── un entero es un entero ────────────────────────────────────────────
    void unEnteroNoAdmiteDecimales() {
        QString puesto;
        QVERIFY(valeComoRespuesta(ClaseDeRespuesta::Entero,
                                  QStringLiteral("7"), &puesto));
        QCOMPARE(puesto, QStringLiteral("7"));

        // **No se redondea.** Quien pide un entero y recibe 7 de un 7,4 no se
        // entera de que le cambiaron el dato.
        QVERIFY(!valeComoRespuesta(ClaseDeRespuesta::Entero,
                                   QStringLiteral("7.4"), &puesto));
    }

    // ── una fecha, escrita como la escribe la gente ───────────────────────
    void unaFechaValeDeVariasFormasYSaleDeUna() {
        QString puesto;
        for (const char* forma : {"2026-08-26", "26/08/2026", "26-08-2026", "26/8/2026"}) {
            QVERIFY2(valeComoRespuesta(ClaseDeRespuesta::Fecha,
                                       QString::fromLatin1(forma), &puesto),
                     forma);
            // Sale siempre igual: es lo que entiende una consulta.
            QCOMPARE(puesto, QStringLiteral("2026-08-26"));
        }

        QVERIFY(!valeComoRespuesta(ClaseDeRespuesta::Fecha,
                                   QStringLiteral("ayer"), &puesto));
        // Y un 31 de febrero no es una fecha aunque lo parezca.
        QVERIFY(!valeComoRespuesta(ClaseDeRespuesta::Fecha,
                                   QStringLiteral("2026-02-31"), &puesto));
    }

    void unSiOUnNoSalenComoTrueOFalse() {
        QString puesto;
        QVERIFY(valeComoRespuesta(ClaseDeRespuesta::SiONo, QStringLiteral("si"), &puesto));
        QCOMPARE(puesto, QStringLiteral("true"));
        QVERIFY(valeComoRespuesta(ClaseDeRespuesta::SiONo, QStringLiteral("NO"), &puesto));
        QCOMPARE(puesto, QStringLiteral("false"));
        QVERIFY(!valeComoRespuesta(ClaseDeRespuesta::SiONo,
                                   QStringLiteral("quizas"), &puesto));
    }

    // ── y en blanco no vale ni para texto ─────────────────────────────────
    //
    // Quien deja la casilla vacía y acepta no está contestando. Devolver una
    // cadena vacía como si fuera una respuesta hace que la macro siga con ella.
    void enBlancoNoEsUnaRespuesta() {
        QString puesto;
        QVERIFY(!valeComoRespuesta(ClaseDeRespuesta::Texto, QString(), &puesto));
        QVERIFY(!valeComoRespuesta(ClaseDeRespuesta::Texto,
                                   QStringLiteral("   "), &puesto));

        QVERIFY(valeComoRespuesta(ClaseDeRespuesta::Texto,
                                  QStringLiteral("  Ana  "), &puesto));
        QCOMPARE(puesto, QStringLiteral("Ana"));
    }
};

LEMON_PRUEBA(PruebaRespuestas);

#include "tst_respuestas.moc"
