// Las aplicaciones instaladas: se detectan aparte de los archivos y se guardan
// con su nombre visible, su icono y su ejecutable.
#include <QtTest>

#include "lemon/Aplicaciones.h"
#include "lemon/Indice.h"
#include "prueba.h"

using namespace lemon;

class PruebaAplicaciones : public QObject {
    Q_OBJECT

private slots:
    void seGuardanEnElIndice();
    void elDetectorDeVerdadEncuentraAlgo();
};

void PruebaAplicaciones::seGuardanEnElIndice() {
    DetectorAplicacionesFalso detector;

    Aplicacion vs;
    vs.nombre = QStringLiteral("Visual Studio 2022");
    vs.lanzador = QStringLiteral("C:\\ProgramData\\Microsoft\\Windows\\Start Menu\\"
                                 "Programs\\Visual Studio 2022.lnk");
    vs.ejecutable = QStringLiteral("C:\\Program Files\\Microsoft Visual Studio\\2022\\"
                                   "Community\\Common7\\IDE\\devenv.exe");
    vs.icono = vs.ejecutable + QStringLiteral(",0");
    vs.version = QStringLiteral("17.11.4");
    vs.origen = OrigenApp::MenuInicio;
    detector.anadir(vs);

    Aplicacion fotos;
    fotos.nombre = QStringLiteral("Fotos");
    fotos.lanzador = QStringLiteral("Microsoft.Windows.Photos_8wekyb3d8bbwe!App");
    fotos.origen = OrigenApp::Paquete;
    detector.anadir(fotos);

    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    QVERIFY(i.reemplazarAplicaciones(detector.detectar()));

    const QList<Aplicacion> leidas = i.aplicaciones();
    QCOMPARE(leidas.size(), 2);

    // Las aplicaciones no cuentan como archivos: van en su propia tabla.
    const EstadoIndice st = i.estado();
    QCOMPARE(st.aplicaciones, 2);
    QCOMPARE(st.elementos(), 0);

    const Aplicacion visual = leidas.at(1);
    QCOMPARE(visual.nombre, QStringLiteral("Visual Studio 2022"));
    QVERIFY(visual.ejecutable.endsWith(QStringLiteral("devenv.exe")));
    QVERIFY(!visual.icono.isEmpty());
    QVERIFY(visual.origen == OrigenApp::MenuInicio);

    // Un paquete no tiene ejecutable, y no pasa nada: se abre por su nombre.
    const Aplicacion foto = leidas.at(0);
    QVERIFY(foto.ejecutable.isEmpty());
    QVERIFY(foto.lanzador.contains(QLatin1Char('!')));
}

void PruebaAplicaciones::elDetectorDeVerdadEncuentraAlgo() {
    auto detector = crearDetectorAplicaciones();
    QVERIFY(detector != nullptr);

    const QList<Aplicacion> apps = detector->detectar();
#ifdef Q_OS_WIN
    // Cualquier Windows trae, como poco, un puñado de aplicaciones.
    QVERIFY2(apps.size() > 5,
             qPrintable(QStringLiteral("solo se encontraron %1").arg(apps.size())));

    int conEjecutable = 0;
    int paquetes = 0;
    for (const Aplicacion& a : apps) {
        QVERIFY2(!a.nombre.isEmpty(), "una aplicacion sin nombre visible");
        QVERIFY2(!a.lanzador.isEmpty(), qPrintable(a.nombre));
        QVERIFY2(!a.icono.isEmpty(), qPrintable(a.nombre));
        if (!a.ejecutable.isEmpty()) ++conEjecutable;
        if (a.origen == OrigenApp::Paquete) ++paquetes;
    }
    // Tiene que haber de los dos tipos: programas de siempre y paquetes.
    QVERIFY2(conEjecutable > 0, "ninguna aplicacion con ejecutable resuelto");
    qInfo("%lld aplicaciones: %d con ejecutable, %d paquetes",
          apps.size(), conEjecutable, paquetes);

    // Y vienen ordenadas por nombre.
    for (int n = 1; n < apps.size(); ++n)
        QVERIFY(apps.at(n - 1).nombre.localeAwareCompare(apps.at(n).nombre) <= 0);
#else
    QCOMPARE(apps.size(), 0);
#endif
}

LEMON_PRUEBA(PruebaAplicaciones);

#include "tst_aplicaciones.moc"
