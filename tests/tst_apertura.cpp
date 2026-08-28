// La apertura: cada cosa con su duracion, su curva y su retardo, tal como los
// lista la seccion 1.4, y la geometria interpolada entre reposo y abierta.
#include <QElapsedTimer>
#include <QtTest>

#include "VentanaLemon.h"
#include "lemon/Theme.h"
#include "prueba.h"

using namespace lemon;

namespace {

// Deja correr el bucle de eventos el tiempo pedido, sin bloquearlo: es lo que
// necesitan las animaciones de Qt para avanzar.
void correr(int ms) {
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
}

// El motor de dibujo de Qt compilado para depurar va un orden de magnitud mas
// lento que el que se distribuye. Los limites de fluidez se miden sobre lo que
// se distribuye; en depuracion solo se comprueba que nada se atasque del todo.
#ifdef QT_DEBUG
constexpr double kMsPorFotograma = 90.0;
constexpr int kPasosMinimos = 4;
constexpr int kMuestrasMinimas = 10;
#else
constexpr double kMsPorFotograma = 12.0;
constexpr int kPasosMinimos = 10;
constexpr int kMuestrasMinimas = 20;
#endif

struct Muestra {
    int ms;
    qreal apertura;
    qreal barra;
    qreal panel;
    qreal contenido;
};

}  // namespace

class PruebaApertura : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void laAperturaAvanzaFotogramaAFotograma();
    void cadaPiezaRespetaSuRetardoYSuDuracion();
    void pintarUnFotogramaEsBarato();
    void alCerrarSeDescartaElEstado();
    void conMovimientoReducidoNoHayTransicion();

private:
    QList<Muestra> grabar(VentanaLemon& v, int totalMs, int cadaMs);
};

void PruebaApertura::initTestCase() { movimiento::forzarMovimientoReducido(false); }
void PruebaApertura::cleanupTestCase() { movimiento::forzarMovimientoReducido(std::nullopt); }

QList<Muestra> PruebaApertura::grabar(VentanaLemon& v, int totalMs, int cadaMs) {
    QList<Muestra> m;
    QElapsedTimer t;
    t.start();
    v.mostrar();
    while (t.elapsed() <= totalMs) {
        m.append({static_cast<int>(t.elapsed()), v.apertura(), v.anchoBarra(),
                  v.altoPanel(), v.opacidadContenido()});
        correr(cadaMs);
    }
    return m;
}

void PruebaApertura::laAperturaAvanzaFotogramaAFotograma() {
    VentanaLemon v;
    const QList<Muestra> m = grabar(v, 700, 16);
    v.ocultar();

    QVERIFY2(m.size() >= kMuestrasMinimas,
             qPrintable(QStringLiteral("solo %1 muestras").arg(m.size())));

    // No retrocede mientras va de camino. Pasado el 1 si puede volver: la
    // curva de la rodaja rebasa el destino y vuelve, que es el rebote que
    // pide la maqueta con cubic-bezier(.2,1.05,.3,1).
    bool rebaso = false;
    for (int i = 1; i < m.size(); ++i) {
        if (m[i - 1].apertura >= 1.0) rebaso = true;
        if (rebaso) continue;
        QVERIFY2(m[i].apertura >= m[i - 1].apertura - 1e-6,
                 qPrintable(QStringLiteral("retrocede en %1 ms").arg(m[i].ms)));
    }
    // Y el rebote se nota: en algun momento pasa del 1.
    qreal maximo = 0;
    for (const Muestra& s : m) maximo = qMax(maximo, s.apertura);
    QVERIFY2(maximo > 1.0, qPrintable(QStringLiteral("no rebota: %1").arg(maximo)));

    // La barra y el panel, en cambio, no rebotan nunca.
    for (int i = 1; i < m.size(); ++i) {
        QVERIFY(m[i].barra >= m[i - 1].barra - 1e-6);
        QVERIFY(m[i].panel >= m[i - 1].panel - 1e-6);
        QVERIFY(m[i].barra <= 1.0 + 1e-6);
        QVERIFY(m[i].panel <= 1.0 + 1e-6);
    }

    // Y de verdad pasa por el medio: no salta de 0 a 1. Se cuentan los valores
    // distintos, que es lo que se ve como fluidez.
    QSet<int> pasos;
    for (const Muestra& s : m) pasos.insert(qRound(s.apertura * 100));
    QVERIFY2(pasos.size() >= kPasosMinimos,
             qPrintable(QStringLiteral("solo %1 valores distintos de apertura")
                            .arg(pasos.size())));

    // Empieza en reposo y acaba abierta.
    QVERIFY(m.first().apertura < 0.05);
    QCOMPARE(m.last().apertura, 1.0);
}

void PruebaApertura::cadaPiezaRespetaSuRetardoYSuDuracion() {
    VentanaLemon v;
    const QList<Muestra> m = grabar(v, 700, 8);
    v.ocultar();

    auto en = [&m](int ms) -> Muestra {
        Muestra mejor = m.first();
        for (const Muestra& s : m)
            if (qAbs(s.ms - ms) < qAbs(mejor.ms - ms)) mejor = s;
        return mejor;
    };

    // El panel arranca 60 ms mas tarde: a los 40 ms todavia no se ha movido.
    QVERIFY2(en(40).panel < 0.02, qPrintable(QString::number(en(40).panel)));
    // El contenido de la barra, 160 ms mas tarde.
    QVERIFY2(en(120).contenido < 0.02, qPrintable(QString::number(en(120).contenido)));
    // Y la barra, que no tiene retardo, ya va lanzada a los 120 ms.
    QVERIFY2(en(120).barra > 0.3, qPrintable(QString::number(en(120).barra)));

    // A los 600 ms todo ha terminado: la mas larga dura 500.
    const Muestra fin = m.last();
    QCOMPARE(fin.apertura, 1.0);
    QCOMPARE(fin.barra, 1.0);
    QCOMPARE(fin.panel, 1.0);
    QCOMPARE(fin.contenido, 1.0);
}

// El criterio de la fase es que la apertura vaya a 60 fps sobre un fondo con
// video, o sea que pintar un fotograma tiene que costar bastante menos de los
// 16,6 ms que dura uno.
void PruebaApertura::pintarUnFotogramaEsBarato() {
    VentanaLemon v;
    v.mostrar();
    correr(700);  // se abre del todo y se calientan las caches

    // Un primer pintado para que no cuente el coste de estrenar caches.
    v.grab();

    QElapsedTimer t;
    t.start();
    constexpr int kVeces = 30;
    for (int i = 0; i < kVeces; ++i) v.grab();
    const double porFotograma = double(t.elapsed()) / kVeces;
    v.ocultar();

    qInfo("pintar un fotograma cuesta %.2f ms", porFotograma);
    QVERIFY2(porFotograma < kMsPorFotograma,
             qPrintable(QStringLiteral("%1 ms por fotograma").arg(porFotograma)));
}

void PruebaApertura::alCerrarSeDescartaElEstado() {
    VentanaLemon v;
    v.mostrar();
    // A la condición, no al reloj. Esto esperaba 700 ms a una animación de 500:
    // margen, no certeza. Un tirón del sistema de 250 ms se lo comía y la prueba
    // se ponía roja sin que nada estuviera mal.
    QVERIFY2(hastaQue([&v] { return !v.abriendo(); }), "no acabó de abrirse");
    QCOMPARE(v.apertura(), 1.0);

    QSignalSpy espia(&v, &VentanaLemon::cerrada);
    v.ocultar();
    QCOMPARE(espia.count(), 1);
    QVERIFY(!v.isVisible());

    // La proxima vez abre limpia: desde reposo, no desde donde se quedo.
    QCOMPARE(v.apertura(), 0.0);
    QCOMPARE(v.anchoBarra(), 0.0);
    QCOMPARE(v.altoPanel(), 0.0);
    QCOMPARE(v.opacidadContenido(), 0.0);

    // Cerrar dos veces no vuelve a avisar.
    v.ocultar();
    QCOMPARE(espia.count(), 1);
}

void PruebaApertura::conMovimientoReducidoNoHayTransicion() {
    movimiento::forzarMovimientoReducido(true);
    VentanaLemon v;
    v.mostrar();
    // Sin esperar nada: los estados ya estan en su sitio.
    QCOMPARE(v.apertura(), 1.0);
    QCOMPARE(v.anchoBarra(), 1.0);
    QCOMPARE(v.altoPanel(), 1.0);
    QCOMPARE(v.opacidadContenido(), 1.0);
    v.ocultar();
    movimiento::forzarMovimientoReducido(false);
}

LEMON_PRUEBA(PruebaApertura);

#include "tst_apertura.moc"
