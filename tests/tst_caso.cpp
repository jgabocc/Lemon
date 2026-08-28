// El caso y el paso: quién falla, quién sigue, y de dónde sale el real.
//
// **Sin navegador.** Todo lo que se decide aquí es contabilidad: si el esperado
// llegó antes o después de actuar, si un paso blando deja seguir, qué pasa con
// los pasos que ya no se ejecutan. Nada de eso necesita una página abierta.
//
// Y lo que más se comprueba es **lo que no se cuenta como verde**. Un reporte
// que da por aprobados los pasos que no comprobaron nada es un reporte que nadie
// se cree la segunda vez que lo lee.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The case and the step: who fails, who carries on, and where the actual comes
// from.
//
// No browser. Everything decided here is bookkeeping.
//
// And what gets checked most is what does not count as green. A report that
// passes off steps which checked nothing is a report nobody believes the second
// time they read it.
#include <QtTest>

#include "lemon/CasoDePrueba.h"
#include "prueba.h"

using namespace lemon;

class PruebaCaso : public QObject {
    Q_OBJECT

private:
    static DatosDelCaso unCaso() {
        DatosDelCaso d;
        d.id = QStringLiteral("TC-A07");
        d.titulo = QStringLiteral("El peaje duplicado no se procesa dos veces");
        d.modulo = QStringLiteral("Toll processing");
        d.ticket = QStringLiteral("US759581");
        return d;
    }

private slots:
    // ── el caso se declara, y el título no es opcional ────────────────────
    void elCasoNecesitaTitulo() {
        CasoDePrueba caso;
        QVERIFY(!caso.yaSeDeclaro());

        DatosDelCaso sinTitulo;
        sinTitulo.id = QStringLiteral("TC-A07");
        QVERIFY(!caso.declarar(sinTitulo));
        QVERIFY(!caso.yaSeDeclaro());
        QVERIFY(!caso.queja().isEmpty());

        // Y lo demás sí lo es: un caso sin ticket sigue siendo un caso.
        DatosDelCaso soloTitulo;
        soloTitulo.titulo = QStringLiteral("Entrar con una cuenta válida");
        QVERIFY(caso.declarar(soloTitulo));
        QVERIFY(caso.yaSeDeclaro());
        QVERIFY(caso.queja().isEmpty());
        QCOMPARE(caso.datos().titulo, QStringLiteral("Entrar con una cuenta válida"));
    }

    // ── un paso que falla no tumba el resto ───────────────────────────────
    //
    // Es la promesa de §4 y lo que separa una herramienta de QA de un script.
    // Cinco pasos con el tercero roto tienen que reportar los cinco.
    void cincoPasosConElTerceroRotoReportanLosCinco() {
        CasoDePrueba caso;
        caso.declarar(unCaso());

        for (int i = 1; i <= 5; ++i) {
            const QString cual = QStringLiteral("paso %1").arg(i);
            const bool corre = caso.abrirPaso(cual);
            if (corre) {
                caso.laAsercionEncontro(QStringLiteral("algo"));
                if (i == 3) caso.fallo(QStringLiteral("no cuadró"));
                caso.cerrarPaso(10);
            }
        }

        // Los cinco están. Que el reporte enseñe siete de diez es mentir por
        // omisión, y esta es la prueba que lo impide.
        QCOMPARE(caso.pasos().size(), 5);
        QCOMPARE(caso.pasos().at(2).comoAcabo, ComoAcabo::Mal);

        // Y los dos de después salen como no ejecutados, no como aprobados y no
        // desaparecidos.
        QCOMPARE(caso.pasos().at(3).comoAcabo, ComoAcabo::NoSeEjecuto);
        QCOMPARE(caso.pasos().at(4).comoAcabo, ComoAcabo::NoSeEjecuto);
        QCOMPARE(caso.cuantos(ComoAcabo::NoSeEjecuto), 2);
        QVERIFY(!caso.paso());
    }

    // ── parar es lo predeterminado; blando es lo otro ─────────────────────
    void parandoEsLoPredeterminadoYBlandoSigue() {
        CasoDePrueba duro;
        duro.declarar(unCaso());
        QVERIFY(duro.abrirPaso(QStringLiteral("entrar")));
        duro.fallo(QStringLiteral("la clave no vale"));
        duro.cerrarPaso(5);
        QVERIFY(duro.hayQueParar());
        QVERIFY(!duro.abrirPaso(QStringLiteral("lo siguiente")));

        CasoDePrueba blando;
        blando.declarar(unCaso());
        QVERIFY(blando.abrirPaso(QStringLiteral("mirar el total"), true));
        blando.fallo(QStringLiteral("decía 41"));
        blando.cerrarPaso(5);
        QVERIFY(!blando.hayQueParar());

        // El siguiente sí corre: verificaciones independientes quieren seguir.
        QVERIFY(blando.abrirPaso(QStringLiteral("mirar la fecha"), true));
        blando.laAsercionEncontro(QStringLiteral("2026-08-27"));
        blando.cerrarPaso(5);
        QCOMPARE(blando.pasos().at(1).comoAcabo, ComoAcabo::Bien);

        // Y aun así el caso está suspendido: blando es sobre seguir, no sobre
        // perdonar. Si esto se relajara, una suite entera podría acabar en
        // verde con la mitad de las comprobaciones rotas.
        QVERIFY(!blando.paso());
    }

    // ── el real: explícito, de la aserción, o ninguno ─────────────────────
    void loExplicitoMandaSobreLaAsercion() {
        CasoDePrueba caso;
        caso.declarar(unCaso());

        caso.abrirPaso(QStringLiteral("insertar la transacción"));
        caso.esperar(QStringLiteral("La transacción queda en estado pendiente"));
        caso.real(QStringLiteral("Estado: P"));
        caso.laAsercionEncontro(QStringLiteral("Se esperaba P, se obtuvo P"));
        caso.cerrarPaso(12);

        // Uno solo, y el que se escribió a mano: quien puso `actual` sabe qué
        // quería enseñar.
        QCOMPARE(caso.pasos().at(0).reales.size(), 1);
        QCOMPARE(caso.pasos().at(0).reales.at(0), QStringLiteral("Estado: P"));
    }

    void sinRealDeclaradoLoDejaLaPrimeraAsercion() {
        CasoDePrueba caso;
        caso.declarar(unCaso());

        caso.abrirPaso(QStringLiteral("comprobar el estado"));
        caso.esperar(QStringLiteral("Pendiente"));
        caso.laAsercionEncontro(QStringLiteral("Se esperaba P, se obtuvo X"));
        // La segunda no lo pisa: §4 dice la primera, y dos reales de aserción
        // en un paso serían dos frases contando lo mismo.
        caso.laAsercionEncontro(QStringLiteral("Se esperaba 3, se obtuvo 3"));
        caso.fallo(QStringLiteral("no cuadró"));
        caso.cerrarPaso(9);

        QCOMPARE(caso.pasos().at(0).reales.size(), 1);
        QCOMPARE(caso.pasos().at(0).reales.at(0),
                 QStringLiteral("Se esperaba P, se obtuvo X"));
    }

    // Varios `actual` sí se acumulan: una consulta antes de la acción y otra
    // después cuentan una historia que separada no se entiende.
    void variosRealesSeAcumulanEnOrden() {
        CasoDePrueba caso;
        caso.declarar(unCaso());

        caso.abrirPaso(QStringLiteral("procesar"));
        caso.real(QStringLiteral("Antes: 1 fila"));
        caso.real(QStringLiteral("Después: 1 fila"));
        caso.cerrarPaso(30);

        QCOMPARE(caso.pasos().at(0).reales.size(), 2);
        QCOMPARE(caso.pasos().at(0).reales.at(0), QStringLiteral("Antes: 1 fila"));
        QCOMPARE(caso.pasos().at(0).reales.at(1), QStringLiteral("Después: 1 fila"));
    }

    // ── y un paso que no comprobó nada no es un paso aprobado ─────────────
    //
    // Esta es la que más importa. La tentación de contar la preparación como
    // verde es lo que produce reportes de cuarenta pasos donde treinta no
    // miraron nada.
    void unPasoSinAsercionYSinRealEsPreparacion() {
        CasoDePrueba caso;
        caso.declarar(unCaso());

        caso.abrirPaso(QStringLiteral("crear el usuario de prueba"));
        caso.seActuo();
        caso.cerrarPaso(40);

        QCOMPARE(caso.pasos().at(0).comoAcabo, ComoAcabo::Preparacion);
        QCOMPARE(caso.cuantos(ComoAcabo::Bien), 0);
        QCOMPARE(caso.cuantos(ComoAcabo::Preparacion), 1);

        // Y no se le inventa un real. Una frase puesta ahí por rellenar sería
        // evidencia falsa, que es peor que no tener evidencia.
        QVERIFY(caso.pasos().at(0).reales.isEmpty());

        // El caso no está suspendido: preparar no es fallar.
        QVERIFY(caso.paso());
    }

    // ── el esperado va antes de actuar ────────────────────────────────────
    //
    // No falla el paso —el caso puede seguir siendo correcto— pero queda
    // escrito. Un esperado redactado después de ver el resultado no es un
    // esperado: es un acta.
    void elEsperadoDeclaradoTardeDejaAviso() {
        CasoDePrueba aTiempo;
        aTiempo.declarar(unCaso());
        aTiempo.abrirPaso(QStringLiteral("guardar"));
        aTiempo.esperar(QStringLiteral("Sale el aviso de guardado"));
        aTiempo.seActuo();
        aTiempo.cerrarPaso(7);
        QVERIFY(aTiempo.pasos().at(0).avisos.isEmpty());

        CasoDePrueba tarde;
        tarde.declarar(unCaso());
        tarde.abrirPaso(QStringLiteral("guardar"));
        tarde.seActuo();
        tarde.esperar(QStringLiteral("Sale el aviso de guardado"));
        tarde.cerrarPaso(7);

        QCOMPARE(tarde.pasos().at(0).avisos.size(), 1);
        QVERIFY(tarde.pasos().at(0).avisos.at(0).contains(QStringLiteral("guardar")));
        // Avisa, no falla.
        QVERIFY(tarde.paso());
        QVERIFY(tarde.pasos().at(0).comoAcabo != ComoAcabo::Mal);
    }

    // ── el tiempo de cada paso sale gratis de envolver la función ─────────
    void elTiempoSeGuardaPorPasoYSuma() {
        CasoDePrueba caso;
        caso.declarar(unCaso());

        caso.abrirPaso(QStringLiteral("uno"));
        caso.laAsercionEncontro(QStringLiteral("ok"));
        caso.cerrarPaso(120);

        caso.abrirPaso(QStringLiteral("dos"));
        caso.laAsercionEncontro(QStringLiteral("ok"));
        caso.cerrarPaso(80);

        QCOMPARE(caso.pasos().at(0).ms, 120);
        QCOMPARE(caso.pasos().at(1).ms, 80);
        QCOMPARE(caso.ms(), 200);

        // Y un paso que no se ejecutó no suma tiempo: contar cero como si fuera
        // una medida haría que la duración del caso mintiera hacia abajo.
        QCOMPARE(caso.cuantos(ComoAcabo::NoSeEjecuto), 0);
    }

    // ── un caso sin declarar no pasa ──────────────────────────────────────
    //
    // Aunque todos sus pasos salgan bien. Sin `case` no hay nada que rastrear
    // en el reporte, y un resultado que no se puede rastrear no es evidencia.
    void sinDeclararElCasoNoPasa() {
        CasoDePrueba caso;
        caso.abrirPaso(QStringLiteral("algo"));
        caso.laAsercionEncontro(QStringLiteral("ok"));
        caso.cerrarPaso(5);

        QCOMPARE(caso.pasos().at(0).comoAcabo, ComoAcabo::Bien);
        QVERIFY(!caso.paso());
    }
};

LEMON_PRUEBA(PruebaCaso);

#include "tst_caso.moc"
