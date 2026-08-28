// Correr un flujo: el orden, la sustitución y qué pasa cuando algo falla.
//
// **Sin base de datos, sin red y sin ventana.** Quien hace los pasos entra como
// una función, así que aquí se le dan pasos de mentira y se comprueba lo único
// que decide esta pieza: en qué orden los pide, con qué valores dentro, y qué
// hace con lo que quedaba cuando uno se cae.
//
// Eso es lo que hace que se pueda probar de verdad: si ejecutar y ordenar
// vivieran juntos, la única forma de comprobar el orden sería hacer las
// llamadas, y una prueba que manda un `POST` no la corre nadie dos veces.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Running a workflow: the order, the substitution and what happens on failure.
//
// No database, no network, no window: whoever performs the steps comes in as a
// function, so here it gets fake steps and we check the only thing this piece
// decides —the order it asks for them in, the values inside, and what it does
// with the ones left when one falls over.
#include <QtTest>

#include "lemon/EjecutorDeFlujo.h"
#include "prueba.h"

using namespace lemon;

namespace {

PasoDelFlujo paso(const QString& nombre, ClaseDePaso clase, const QString& cual) {
    PasoDelFlujo p;
    p.nombre = nombre;
    p.clase = clase;
    p.cual = cual;
    return p;
}

// Un paso que devuelve un JSON, como una petición o una macro.
LoQueDioUnPaso conJson(const char* json) {
    LoQueDioUnPaso d;
    d.clase = ClaseDePaso::Peticion;
    d.json = QJsonDocument::fromJson(QByteArray(json)).object();
    return d;
}

}  // namespace

class PruebaEjecutor : public QObject {
    Q_OBJECT

private slots:
    // ── el orden sale del grafo, no de cómo se escribió ──────────────────
    void seHacenEnElOrdenQuePideElGrafo() {
        Flujo f;
        f.nombre = QStringLiteral("alta");
        // Escritos al revés a propósito: `alta` necesita a `auth`.
        f.pasos.append(paso(QStringLiteral("alta"), ClaseDePaso::Peticion,
                            QStringLiteral("crear-cliente")));
        f.pasos.last().valores.insert(QStringLiteral("headers.Authorization"),
                                      QStringLiteral("Bearer {{auth.token}}"));
        f.pasos.append(paso(QStringLiteral("auth"), ClaseDePaso::Peticion,
                            QStringLiteral("login")));

        QStringList pedidos;
        QString cabecera;
        const LoQuePasoEnElFlujo r = EjecutorDeFlujo::correr(
            f, [&](const PasoDelFlujo& p, LoQueDioUnPaso* dio, QString*, QString*) {
                pedidos.append(p.nombre);
                if (p.nombre == QLatin1String("auth")) {
                    *dio = conJson(R"({"token": "abc123"})");
                } else {
                    cabecera = p.valores.value(QStringLiteral("headers.Authorization"));
                    *dio = conJson(R"({"id": 7})");
                }
                return true;
            });

        QVERIFY2(r.bien, qPrintable(r.porque));
        QCOMPARE(pedidos, QStringList({QStringLiteral("auth"), QStringLiteral("alta")}));

        // Y el valor llegó dentro, no como texto de la referencia.
        QCOMPARE(cabecera, QStringLiteral("Bearer abc123"));
    }

    // ── lo que sale de una consulta también sirve ────────────────────────
    void unaConsultaDeUnaColumnaDaSuValor() {
        Flujo f;
        f.nombre = QStringLiteral("cierre");
        f.pasos.append(paso(QStringLiteral("cliente"), ClaseDePaso::Consulta,
                            QStringLiteral("SELECT id FROM clientes LIMIT 1")));
        f.pasos.last().conexion = QStringLiteral("ventas");
        f.pasos.append(paso(QStringLiteral("alta"), ClaseDePaso::Peticion,
                            QStringLiteral("crear")));
        f.pasos.last().valores.insert(QStringLiteral("body.id"),
                                      QStringLiteral("{{cliente}}"));

        QString cuerpo;
        const LoQuePasoEnElFlujo r = EjecutorDeFlujo::correr(
            f, [&](const PasoDelFlujo& p, LoQueDioUnPaso* dio, QString*, QString*) {
                if (p.clase == ClaseDePaso::Consulta) {
                    dio->clase = ClaseDePaso::Consulta;
                    dio->columnas = {QStringLiteral("id")};
                    dio->filas = {{QStringLiteral("42")}};
                    return true;
                }
                cuerpo = p.valores.value(QStringLiteral("body.id"));
                return true;
            });

        QVERIFY2(r.bien, qPrintable(r.porque));
        QCOMPARE(cuerpo, QStringLiteral("42"));
    }

    // ── un paso que falla para el flujo, y lo dice ───────────────────────
    //
    // Y los que quedaban salen igual, marcados como no hechos: un informe con
    // dos pasos donde el flujo tenía tres miente por omisión, y lo primero que
    // se pregunta cuando algo falla es hasta dónde llegó.
    void unPasoQueFallaParaElResto() {
        Flujo f;
        f.nombre = QStringLiteral("cadena");
        f.pasos.append(paso(QStringLiteral("uno"), ClaseDePaso::Macro,
                            QStringLiteral("m1")));
        f.pasos.append(paso(QStringLiteral("dos"), ClaseDePaso::Macro,
                            QStringLiteral("m2")));
        f.pasos.append(paso(QStringLiteral("tres"), ClaseDePaso::Macro,
                            QStringLiteral("m3")));

        int cuantos = 0;
        const LoQuePasoEnElFlujo r = EjecutorDeFlujo::correr(
            f, [&](const PasoDelFlujo& p, LoQueDioUnPaso* dio, QString* porque,
                   QString*) {
                ++cuantos;
                if (p.nombre == QLatin1String("dos")) {
                    *porque = QStringLiteral("la base no contesta");
                    return false;
                }
                *dio = conJson(R"({"ok": true})");
                return true;
            });

        QVERIFY(!r.bien);
        QCOMPARE(cuantos, 2);            // el tercero no se llegó a pedir
        QCOMPARE(r.pasos.size(), 3);     // pero está en el informe
        QCOMPARE(r.cuantosHechos(), 2);

        QVERIFY(r.pasos.at(0).bien);
        QVERIFY(r.pasos.at(1).hecho);
        QVERIFY(!r.pasos.at(1).bien);
        QCOMPARE(r.pasos.at(1).porque, QStringLiteral("la base no contesta"));
        QVERIFY(!r.pasos.at(2).hecho);
        QVERIFY(!r.pasos.at(2).bien);
    }

    // ── decir que no para el flujo, y no es lo mismo que fallar ──────────
    void decirQueNoNoEsFallar() {
        Flujo f;
        f.nombre = QStringLiteral("borrado");
        f.pasos.append(paso(QStringLiteral("borra"), ClaseDePaso::Peticion,
                            QStringLiteral("borrar-todo")));

        bool sePregunto = false;
        int cuantos = 0;
        const LoQuePasoEnElFlujo r = EjecutorDeFlujo::correr(
            f,
            [&](const PasoDelFlujo&, LoQueDioUnPaso*, QString*, QString*) {
                ++cuantos;
                return true;
            },
            [&](const PasoDelFlujo&, const QString& resumen) {
                sePregunto = true;
                // Se pregunta con el resumen de lo que va a pasar, no con el
                // nombre del paso a secas.
                Q_UNUSED(resumen);
                return false;
            });

        QVERIFY(sePregunto);
        QCOMPARE(cuantos, 0);            // no se hizo nada
        QVERIFY(!r.bien);
        QVERIFY(r.pasos.at(0).loParoAlguien);
        QVERIFY(!r.pasos.at(0).hecho);   // parar no es fallar
    }

    // ── se pregunta con los valores ya puestos ───────────────────────────
    //
    // Preguntar «¿mando esto?» enseñando `{{auth.token}}` es no preguntar nada:
    // lo que hay que poder mirar antes de decir que sí es lo que va a salir de
    // verdad.
    void sePreguntaConLoQueDeVerdadVaASalir() {
        Flujo f;
        f.nombre = QStringLiteral("dos");
        f.pasos.append(paso(QStringLiteral("auth"), ClaseDePaso::Peticion,
                            QStringLiteral("login")));
        f.pasos.append(paso(QStringLiteral("va"), ClaseDePaso::Peticion,
                            QStringLiteral("{{auth.destino}}")));

        QStringList preguntados;
        const LoQuePasoEnElFlujo r = EjecutorDeFlujo::correr(
            f,
            [&](const PasoDelFlujo&, LoQueDioUnPaso* dio, QString*, QString*) {
                *dio = conJson(R"({"destino": "crear-cliente"})");
                return true;
            },
            [&](const PasoDelFlujo& p, const QString&) {
                preguntados.append(p.cual);
                return true;
            });

        QVERIFY2(r.bien, qPrintable(r.porque));
        QCOMPARE(preguntados,
                 QStringList({QStringLiteral("login"), QStringLiteral("crear-cliente")}));
    }

    // ── un flujo que no vale no se empieza ───────────────────────────────
    void unFlujoRotoNoTocaNada() {
        Flujo f;
        f.nombre = QStringLiteral("roto");
        f.pasos.append(paso(QStringLiteral("uno"), ClaseDePaso::Macro,
                            QStringLiteral("m1")));
        f.pasos.last().valores.insert(QStringLiteral("x"),
                                      QStringLiteral("{{nohay.cosa}}"));

        int cuantos = 0;
        const LoQuePasoEnElFlujo r = EjecutorDeFlujo::correr(
            f, [&](const PasoDelFlujo&, LoQueDioUnPaso*, QString*, QString*) {
                ++cuantos;
                return true;
            });

        QVERIFY(!r.bien);
        QCOMPARE(cuantos, 0);
        QVERIFY(!r.porque.isEmpty());
    }

    // ── el caso de verdad: la tasa del dolar en una macro ───────────────
    //
    // Es el flujo de demostracion, con la respuesta que de verdad contesta la
    // API del BCV. Prueba las dos cosas que lo hacen posible: que un numero con
    // decimales sale entero —no redondeado ni con coma— y que **una macro
    // recibe lo que le deja el paso de antes**, que es lo que antes no podia.
    void laTasaLlegaEnteraALaMacro() {
        Flujo f;
        f.nombre = QStringLiteral("dolar-a-bolivares");
        f.pasos.append(paso(QStringLiteral("tasa"), ClaseDePaso::Peticion,
                            QStringLiteral("tasa-bcv")));
        f.pasos.append(paso(QStringLiteral("cuenta"), ClaseDePaso::Macro,
                            QStringLiteral("dolar-a-bolivares")));
        f.pasos.last().valores.insert(QStringLiteral("tasa"),
                                      QStringLiteral("{{tasa.bs_venta}}"));

        QString loQueLlego;
        const LoQuePasoEnElFlujo r = EjecutorDeFlujo::correr(
            f, [&](const PasoDelFlujo& p, LoQueDioUnPaso* dio, QString*, QString*) {
                if (p.clase == ClaseDePaso::Peticion) {
                    *dio = conJson(R"({"moneda":"USD","fecha_valor":"2026-08-26",
                                       "bs_compra":785.550801,"bs_venta":787.5196})");
                    return true;
                }
                loQueLlego = p.valores.value(QStringLiteral("tasa"));
                return true;
            });

        QVERIFY2(r.bien, qPrintable(r.porque));
        QCOMPARE(loQueLlego, QStringLiteral("787.5196"));
    }

    // ── el plan se puede enseñar antes de tocar nada ─────────────────────
    void elPlanSeSabeSinCorrerNada() {
        Flujo f;
        f.nombre = QStringLiteral("alta");
        f.pasos.append(paso(QStringLiteral("alta"), ClaseDePaso::Peticion,
                            QStringLiteral("crear")));
        f.pasos.last().valores.insert(QStringLiteral("id"),
                                      QStringLiteral("{{cliente}}"));
        f.pasos.append(paso(QStringLiteral("cliente"), ClaseDePaso::Consulta,
                            QStringLiteral("SELECT id FROM c LIMIT 1")));

        QCOMPARE(EjecutorDeFlujo::plan(f),
                 QStringList({QStringLiteral("cliente"), QStringLiteral("alta")}));
    }
};

LEMON_PRUEBA(PruebaEjecutor);

#include "tst_ejecutor.moc"
