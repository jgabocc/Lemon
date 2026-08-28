// Las aserciones, y lo que dejan escrito.
//
// Lo que se comprueba aquí no es que comparen bien —eso es fácil— sino **qué
// frase dejan**. Esa frase es la que sale en un reporte que se le enseña a un
// cliente, y es la que se convierte en el resultado real del paso cuando nadie
// lo declaró a mano. Una que diga solo «falló» obliga a reproducir a mano, y
// eso es la mitad del trabajo de un QA.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The assertions, and what they leave written.
//
// What is checked here is not that they compare correctly — that is easy — but
// **what sentence they leave**. That sentence goes into a report shown to a
// client, and becomes the step's actual result when nobody declared one.
#include <QtTest>

#include "lemon/Afirmaciones.h"
#include "prueba.h"

using namespace lemon;

class PruebaAfirmaciones : public QObject {
    Q_OBJECT

private slots:
    // ── al fallar, dice las dos cosas ─────────────────────────────────────
    //
    // Esperado y real, los dos. Con uno solo no se sabe si el problema es la
    // aplicación o la prueba.
    void alFallarDiceLoEsperadoYLoQueHabia() {
        const LoQuePaso paso = sonIguales(QStringLiteral("P"), QStringLiteral("X"));
        QVERIFY(!paso.cuadro);
        QVERIFY(paso.queSeEncontro.contains(QStringLiteral("P")));
        QVERIFY(paso.queSeEncontro.contains(QStringLiteral("X")));
    }

    // Y al pasar **también** escribe. Un paso en verde sin resultado real deja
    // un reporte que dice «pasó» sin decir contra qué, y eso es una afirmación,
    // no evidencia.
    void alPasarTambienEscribe() {
        const LoQuePaso paso = sonIguales(QStringLiteral("P"), QStringLiteral("P"));
        QVERIFY(paso.cuadro);
        QVERIFY(!paso.queSeEncontro.isEmpty());
        QVERIFY(paso.queSeEncontro.contains(QStringLiteral("P")));
    }

    // Compara como texto a propósito: lo que se lee de una página o de una fila
    // viene como texto, y convertir por detrás haría que «1.0» y «1» fueran
    // iguales unas veces y otras no, según por dónde entrara el dato.
    void comparaComoTextoYNoAdivina() {
        QVERIFY(!sonIguales(QStringLiteral("1"), QStringLiteral("1.0")).cuadro);
        QVERIFY(!sonIguales(QStringLiteral("P"), QStringLiteral("p")).cuadro);
        QVERIFY(!sonIguales(QStringLiteral("P"), QStringLiteral(" P")).cuadro);
    }

    // ── lo que se comprobaba sale en la frase ─────────────────────────────
    void esVerdadDiceQueSeComprobaba() {
        const LoQuePaso mal =
            esVerdad(false, QStringLiteral("el total es mayor que cero"));
        QVERIFY(!mal.cuadro);
        // Sin esto la frase sería «era falso», que no le dice nada a quien lee
        // el reporte tres semanas después.
        QVERIFY(mal.queSeEncontro.contains(QStringLiteral("el total es mayor que cero")));
    }

    void contieneDiceQueFaltabaYQueHabia() {
        const LoQuePaso mal =
            contiene(QStringLiteral("Peaje procesado el martes"), QStringLiteral("duplicado"));
        QVERIFY(!mal.cuadro);
        QVERIFY(mal.queSeEncontro.contains(QStringLiteral("duplicado")));
        QVERIFY(mal.queSeEncontro.contains(QStringLiteral("Peaje procesado")));

        QVERIFY(contiene(QStringLiteral("Peaje procesado"), QStringLiteral("procesado")).cuadro);
    }

    // ── un patrón mal escrito es un fallo, no un «no casó» ────────────────
    //
    // Tratarlo como «no casó» convierte una errata en una prueba que falla por
    // otra razón, y quien la mire buscará el fallo en la aplicación.
    void unPatronMalEscritoSeDice() {
        const LoQuePaso roto =
            casaCon(QStringLiteral("A-1"), QStringLiteral("[sin cerrar"));
        QVERIFY(!roto.cuadro);
        QVERIFY(roto.queSeEncontro.contains(QStringLiteral("[sin cerrar")));

        QVERIFY(casaCon(QStringLiteral("A-17"), QStringLiteral("^A-\\d+$")).cuadro);
        QVERIFY(!casaCon(QStringLiteral("B-17"), QStringLiteral("^A-\\d+$")).cuadro);
    }

    // ── filas ─────────────────────────────────────────────────────────────
    void lasFilasDicenCuantasHabia() {
        QVERIFY(sonTantas(3, 3).cuadro);

        const LoQuePaso mal = sonTantas(0, 1);
        QVERIFY(!mal.cuadro);
        QVERIFY(mal.queSeEncontro.contains(QStringLiteral("1")));
        QVERIFY(mal.queSeEncontro.contains(QStringLiteral("0")));
    }

    // ── una lista se compara en orden ─────────────────────────────────────
    //
    // Que estén los tres países y que estén en el orden correcto son dos cosas
    // distintas, y la segunda también es un caso de prueba. Comparar como
    // conjuntos se cargaría la mitad.
    void unaListaSeComparaEnOrden() {
        const QStringList tal = {QStringLiteral("Venezuela"), QStringLiteral("Ecuador")};
        const QStringList alReves = {QStringLiteral("Ecuador"), QStringLiteral("Venezuela")};

        QVERIFY(sonEstas(tal, tal).cuadro);
        QVERIFY(!sonEstas(tal, alReves).cuadro);

        // Y la frase enseña las dos listas, que es lo que deja ver de un
        // vistazo si falta una opción o si cambió el orden.
        const LoQuePaso mal = sonEstas(tal, alReves);
        QVERIFY(mal.queSeEncontro.contains(QStringLiteral("Venezuela, Ecuador")));
        QVERIFY(mal.queSeEncontro.contains(QStringLiteral("Ecuador, Venezuela")));
    }

    void loQueSeVeYLoQueNo() {
        const LoQuePaso no = seVeia(false, QStringLiteral("data-testid «guardar»"));
        QVERIFY(!no.cuadro);
        QVERIFY(no.queSeEncontro.contains(QStringLiteral("guardar")));
        QVERIFY(seVeia(true, QStringLiteral("x")).cuadro);
    }
};

LEMON_PRUEBA(PruebaAfirmaciones);

#include "tst_afirmaciones.moc"
