// Los iconos, y lo que cuesta pedirselos a Windows.
//
// Lo unico que importa de esto: que pedir un icono **nunca** se lleve por
// delante el hilo de la ventana. La lista se rehace con cada tecla, y si cada
// fila espera a que Windows le de su icono, escribir se convierte en un tiron
// por letra.
//
// Es exactamente lo que pasaba. Con la cache recien vaciada, escribir "visual"
// —que saca varias aplicaciones— dejaba Lemon parado segundos por cada tecla.
#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "ProveedorIconos.h"
#include "lemon/Aplicaciones.h"
#include "prueba.h"

using namespace lemon;

class PruebaIconos : public QObject {
    Q_OBJECT

private slots:
    void pedirlosNoBloqueaAunqueNoEstenEnLaCache();
    void loQueYaEstaEnMemoriaNoCuestaNada();
    void casiTodasLasAplicacionesTienenSuIcono();
};

// Veinte iconos con la cache vacia, cronometrando lo que tarda **la llamada**.
// No lo que tarda Windows en darlos: eso pasa en otro hilo y puede tardar lo
// que quiera. Lo que se mide es lo que espera la ventana.
void PruebaIconos::pedirlosNoBloqueaAunqueNoEstenEnLaCache() {
#ifndef Q_OS_WIN
    QSKIP("solo tiene sentido en Windows");
#else
    auto detector = crearDetectorAplicaciones();
    QVERIFY(detector);
    const QList<Aplicacion> apps = detector->detectar();
    if (apps.size() < 5) QSKIP("no hay aplicaciones suficientes que medir");

    QTemporaryDir cache;
    QVERIFY(cache.isValid());
    ProveedorIconos iconos;
    iconos.establecerCarpetaDeCache(cache.path());
    QSignalSpy llegaron(&iconos, &ProveedorIconos::iconoListo);

    const int cuantas = qMin(20, static_cast<int>(apps.size()));
    QElapsedTimer reloj;
    reloj.start();
    qint64 laPeor = 0;
    for (int i = 0; i < cuantas; ++i) {
        QElapsedTimer una;
        una.start();
        iconos.paraAplicacion(apps[i].icono, apps[i].ejecutable, apps[i].lanzador, 32,
                              1.0);
        laPeor = qMax(laPeor, una.elapsed());
    }
    const qint64 total = reloj.elapsed();

    qInfo("pedir %d iconos con la cache vacia: %lld ms en total, %lld ms el peor",
          cuantas, total, laPeor);

    // Veinte filas es lo que pinta la lista de una vez. Si eso costara mas de
    // 50 ms, escribir daria tirones.
    QVERIFY2(total < 50,
             qPrintable(QStringLiteral("pedir %1 iconos bloqueo %2 ms la ventana")
                            .arg(cuantas).arg(total)));

    // Y de verdad llegan, aunque sea despues.
    QVERIFY(llegaron.wait(15000) || iconos.enCamino() == 0);
    qInfo("llegaron %lld iconos", static_cast<qint64>(llegaron.count()));
#endif
}

void PruebaIconos::loQueYaEstaEnMemoriaNoCuestaNada() {
#ifndef Q_OS_WIN
    QSKIP("solo tiene sentido en Windows");
#else
    auto detector = crearDetectorAplicaciones();
    QVERIFY(detector);
    const QList<Aplicacion> apps = detector->detectar();
    if (apps.isEmpty()) QSKIP("no hay aplicaciones que medir");

    QTemporaryDir cache;
    QVERIFY(cache.isValid());
    ProveedorIconos iconos;
    iconos.establecerCarpetaDeCache(cache.path());

    const Aplicacion& a = apps.first();
    iconos.paraAplicacion(a.icono, a.ejecutable, a.lanzador, 32, 1.0);
    QSignalSpy llegaron(&iconos, &ProveedorIconos::iconoListo);
    llegaron.wait(10000);

    QElapsedTimer reloj;
    reloj.start();
    for (int i = 0; i < 500; ++i)
        iconos.paraAplicacion(a.icono, a.ejecutable, a.lanzador, 32, 1.0);
    const qint64 ms = reloj.elapsed();

    qInfo("500 veces el mismo icono ya cargado: %lld ms", ms);
    QVERIFY2(ms < 50, qPrintable(QStringLiteral("la cache en memoria no sirve: %1 ms")
                                     .arg(ms)));
#endif
}

// Cuantas aplicaciones acaban ensenando su icono de verdad.
//
// Una que se quede con el cuadrado de la inicial para siempre es un fallo que
// se ve, y hasta ahora no habia forma de enterarse sin mirar la lista a ojo.
void PruebaIconos::casiTodasLasAplicacionesTienenSuIcono() {
#ifndef Q_OS_WIN
    QSKIP("solo tiene sentido en Windows");
#else
    auto detector = crearDetectorAplicaciones();
    QVERIFY(detector);
    const QList<Aplicacion> apps = detector->detectar();
    if (apps.size() < 10) QSKIP("no hay aplicaciones suficientes que medir");

    QTemporaryDir cache;
    QVERIFY(cache.isValid());
    ProveedorIconos iconos;
    iconos.establecerCarpetaDeCache(cache.path());

    // Se piden todas y se espera a que lleguen: van por otro hilo.
    for (const Aplicacion& a : apps)
        iconos.paraAplicacion(a.icono, a.ejecutable, a.lanzador, 32, 1.0);
    QElapsedTimer espera;
    espera.start();
    while (iconos.enCamino() > 0 && espera.elapsed() < 60000) QTest::qWait(100);

    QStringList sinIcono;
    for (const Aplicacion& a : apps) {
        if (iconos.paraAplicacion(a.icono, a.ejecutable, a.lanzador, 32, 1.0).isNull())
            sinIcono.append(a.nombre);
    }

    const int conIcono = static_cast<int>(apps.size() - sinIcono.size());
    qInfo("%d de %lld aplicaciones ensenan su icono", conIcono,
          static_cast<qint64>(apps.size()));
    if (!sinIcono.isEmpty())
        qInfo("sin icono: %s", qPrintable(sinIcono.join(QStringLiteral(" · "))));

    // Alguna suelta puede no tener icono de verdad. Muchas, no.
    QVERIFY2(conIcono * 10 >= apps.size() * 8,
             qPrintable(QStringLiteral("solo %1 de %2 tienen icono")
                            .arg(conIcono).arg(apps.size())));
#endif
}

LEMON_PRUEBA(PruebaIconos);

#include "tst_iconos.moc"
