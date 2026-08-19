// El indice: esquema, escritura en lote, consultas y persistencia.
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include "lemon/Indice.h"
#include "prueba.h"

using namespace lemon;

namespace {

Entrada archivo(const QString& ruta, quint64 ref, quint64 padre, qint64 tamano = 100) {
    Entrada e;
    e.volumen = ruta.left(2);
    e.ruta = ruta;
    e.nombre = ruta.mid(ruta.lastIndexOf(QLatin1Char('\\')) + 1);
    const int punto = e.nombre.lastIndexOf(QLatin1Char('.'));
    if (punto > 0) e.extension = e.nombre.mid(punto + 1).toLower();
    e.tamano = tamano;
    e.tipo = TipoEntrada::Archivo;
    e.ref = ref;
    e.refPadre = padre;
    return e;
}

Entrada carpeta(const QString& ruta, quint64 ref, quint64 padre) {
    Entrada e = archivo(ruta, ref, padre, Entrada::tamanoDesconocido);
    e.tipo = TipoEntrada::Carpeta;
    e.extension.clear();
    return e;
}

}  // namespace

class PruebaIndice : public QObject {
    Q_OBJECT

private slots:
    void abreYCreaElEsquema();
    void guardaYCuenta();
    void elLoteEsAtomico();
    void consultaPorRutaYPorPadre();
    void losDetallesLleganDespues();
    void guardaAplicaciones();
    void guardaExclusiones();
    void notasSueltas();
    void vaciarPorVolumen();
    void plegarQuitaAcentosYMayusculas();
    void carpetaContenedora();
};

void PruebaIndice::abreYCreaElEsquema() {
    Indice i;
    QVERIFY(!i.estaAbierto());
    QVERIFY2(i.abrir(QStringLiteral(":memory:")), qPrintable(i.ultimoError()));
    QVERIFY(i.estaAbierto());
    // El esquema queda anotado, que es lo que permite tirarlo si cambia.
    QVERIFY(!i.meta(QStringLiteral("esquema")).isEmpty());
    QVERIFY(i.meta(QStringLiteral("esquema")).toInt() >= 1);

    const EstadoIndice e = i.estado();
    QCOMPARE(e.elementos(), 0);
    QVERIFY(e.bytesEnDisco > 0);

    i.cerrar();
    QVERIFY(!i.estaAbierto());
}

void PruebaIndice::guardaYCuenta() {
    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));

    QVERIFY(i.comenzarLote());
    QVERIFY(i.anadir(carpeta(QStringLiteral("C:\\Proyectos"), 10, 5)));
    QVERIFY(i.anadir(archivo(QStringLiteral("C:\\Proyectos\\notas.txt"), 11, 10, 4096)));
    QVERIFY(i.anadir(archivo(QStringLiteral("C:\\Proyectos\\plan.pdf"), 12, 10, 8192)));
    QVERIFY(i.terminarLote());

    const EstadoIndice e = i.estado();
    QCOMPARE(e.carpetas, 1);
    QCOMPARE(e.archivos, 2);
    QCOMPARE(e.elementos(), 3);
    QCOMPARE(i.contarEnVolumen(QStringLiteral("C:")), 3);
    QCOMPARE(i.contarEnVolumen(QStringLiteral("D:")), 0);

    // Fuera de un lote no se puede escribir: así no se cuela una fila suelta
    // sin transaccion.
    QVERIFY(!i.anadir(archivo(QStringLiteral("C:\\suelta.txt"), 13, 5)));
}

void PruebaIndice::elLoteEsAtomico() {
    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));

    QVERIFY(i.comenzarLote());
    QVERIFY(i.anadir(archivo(QStringLiteral("C:\\uno.txt"), 20, 5)));
    QVERIFY(i.anadir(archivo(QStringLiteral("C:\\dos.txt"), 21, 5)));
    QVERIFY(i.cancelarLote());
    QCOMPARE(i.estado().elementos(), 0);

    // Y dos lotes a la vez no se permiten.
    QVERIFY(i.comenzarLote());
    QVERIFY(!i.comenzarLote());
    QVERIFY(i.terminarLote());
}

void PruebaIndice::consultaPorRutaYPorPadre() {
    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    QVERIFY(i.comenzarLote());
    i.anadir(carpeta(QStringLiteral("C:\\Proyectos"), 10, 5));
    i.anadir(archivo(QStringLiteral("C:\\Proyectos\\notas.txt"), 11, 10, 4096));
    i.anadir(archivo(QStringLiteral("C:\\Proyectos\\plan.pdf"), 12, 10, 8192));
    i.anadir(archivo(QStringLiteral("C:\\otro.txt"), 13, 5));
    QVERIFY(i.terminarLote());

    const Entrada e = i.porRuta(QStringLiteral("C:\\Proyectos\\plan.pdf"));
    QCOMPARE(e.nombre, QStringLiteral("plan.pdf"));
    QCOMPARE(e.extension, QStringLiteral("pdf"));
    QCOMPARE(e.tamano, 8192);
    QCOMPARE(e.ref, 12u);
    QVERIFY(!e.esCarpeta());

    // Una ruta que no existe devuelve una entrada vacia, no un error.
    QVERIFY(i.porRuta(QStringLiteral("C:\\no\\existe")).ruta.isEmpty());

    const QList<Entrada> hijos = i.hijos(QStringLiteral("C:"), 10);
    QCOMPARE(hijos.size(), 2);

    int vistos = 0;
    i.recorrer(QStringLiteral("C:"), [&](const Entrada&) { ++vistos; });
    QCOMPARE(vistos, 4);
}

void PruebaIndice::losDetallesLleganDespues() {
    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    QVERIFY(i.comenzarLote());
    Entrada sinPeso = archivo(QStringLiteral("C:\\grande.bin"), 30, 5);
    sinPeso.tamano = Entrada::tamanoDesconocido;
    i.anadir(sinPeso);
    i.anadir(carpeta(QStringLiteral("C:\\Datos"), 31, 5));
    QVERIFY(i.terminarLote());

    QCOMPARE(i.porRuta(QStringLiteral("C:\\grande.bin")).tamano,
             Entrada::tamanoDesconocido);

    const QDateTime cuando = QDateTime::fromMSecsSinceEpoch(1700000000000LL,
                                                            QTimeZone::UTC);
    QVERIFY(i.actualizarDetalle(QStringLiteral("C:"), 30, 123456, cuando, cuando));

    const Entrada e = i.porRuta(QStringLiteral("C:\\grande.bin"));
    QCOMPARE(e.tamano, 123456);
    QCOMPARE(e.modificado, cuando);

    QVERIFY(i.actualizarTamanoCarpeta(QStringLiteral("C:"), 31, 999, 42));
    const Entrada c = i.porRuta(QStringLiteral("C:\\Datos"));
    QCOMPARE(c.tamano, 999);
    QCOMPARE(c.elementos, 42);
}

void PruebaIndice::guardaAplicaciones() {
    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));

    Aplicacion vs;
    vs.nombre = QStringLiteral("Visual Studio 2022");
    vs.lanzador = QStringLiteral("C:\\ProgramData\\...\\Visual Studio 2022.lnk");
    vs.ejecutable = QStringLiteral("C:\\Program Files\\...\\devenv.exe");
    vs.version = QStringLiteral("17.11.4");
    vs.origen = OrigenApp::MenuInicio;

    Aplicacion tienda;
    tienda.nombre = QStringLiteral("Fotos");
    tienda.lanzador = QStringLiteral("Microsoft.Windows.Photos_8wekyb3d8bbwe!App");
    tienda.origen = OrigenApp::Paquete;

    QVERIFY(i.reemplazarAplicaciones({vs, tienda}));
    QCOMPARE(i.estado().aplicaciones, 2);

    const QList<Aplicacion> leidas = i.aplicaciones();
    QCOMPARE(leidas.size(), 2);
    // Vienen ordenadas por nombre plegado: "Fotos" antes que "Visual Studio".
    QCOMPARE(leidas.at(0).nombre, QStringLiteral("Fotos"));
    QVERIFY(leidas.at(0).origen == OrigenApp::Paquete);
    QCOMPARE(leidas.at(1).version, QStringLiteral("17.11.4"));

    // Reemplazar de verdad reemplaza: no acumula.
    QVERIFY(i.reemplazarAplicaciones({vs}));
    QCOMPARE(i.estado().aplicaciones, 1);
}

void PruebaIndice::guardaExclusiones() {
    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    QVERIFY(i.exclusiones().isEmpty());

    const QList<Exclusion> reglas = {
        {ClaseExclusion::Ruta, QStringLiteral("D:\\Temporales"), true},
        {ClaseExclusion::Patron, QStringLiteral("node_modules"), true},
        {ClaseExclusion::Patron, QStringLiteral("*.tmp"), false},
    };
    QVERIFY(i.reemplazarExclusiones(reglas));

    const QList<Exclusion> leidas = i.exclusiones();
    QCOMPARE(leidas.size(), 3);
    QVERIFY(leidas.at(0).clase == ClaseExclusion::Ruta);
    QCOMPARE(leidas.at(1).valor, QStringLiteral("node_modules"));
    QVERIFY(!leidas.at(2).activa);
}

void PruebaIndice::notasSueltas() {
    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    QCOMPARE(i.meta(QStringLiteral("nada"), QStringLiteral("por defecto")),
             QStringLiteral("por defecto"));
    QVERIFY(i.establecerMeta(QStringLiteral("algo"), QStringLiteral("valor")));
    QCOMPARE(i.meta(QStringLiteral("algo")), QStringLiteral("valor"));
    QVERIFY(i.establecerMeta(QStringLiteral("algo"), QStringLiteral("otro")));
    QCOMPARE(i.meta(QStringLiteral("algo")), QStringLiteral("otro"));
}

void PruebaIndice::vaciarPorVolumen() {
    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    QVERIFY(i.comenzarLote());
    i.anadir(archivo(QStringLiteral("C:\\uno.txt"), 40, 5));
    i.anadir(archivo(QStringLiteral("D:\\dos.txt"), 41, 5));
    QVERIFY(i.terminarLote());
    QCOMPARE(i.estado().elementos(), 2);

    QVERIFY(i.vaciarVolumen(QStringLiteral("C:")));
    QCOMPARE(i.contarEnVolumen(QStringLiteral("C:")), 0);
    QCOMPARE(i.contarEnVolumen(QStringLiteral("D:")), 1);

    QVERIFY(i.vaciarTodo());
    QCOMPARE(i.estado().elementos(), 0);
}

void PruebaIndice::plegarQuitaAcentosYMayusculas() {
    QCOMPARE(plegar(QStringLiteral("Garita-03")), QStringLiteral("garita-03"));
    QCOMPARE(plegar(QString::fromUtf8("garíta-03")), QStringLiteral("garita-03"));
    QCOMPARE(plegar(QString::fromUtf8("PEAJE Entrada")), QStringLiteral("peaje entrada"));
    QCOMPARE(plegar(QString::fromUtf8("Mañana")), QStringLiteral("manana"));
    QCOMPARE(plegar(QString::fromUtf8("ÁÉÍÓÚüÜ")), QStringLiteral("aeiouuu"));
    QCOMPARE(plegar(QString()), QString());
    // Lo que no lleva acento se queda igual.
    QCOMPARE(plegar(QStringLiteral("toll-purga-mensual.sql")),
             QStringLiteral("toll-purga-mensual.sql"));
}

void PruebaIndice::carpetaContenedora() {
    Entrada e;
    e.ruta = QStringLiteral("C:\\Proyectos\\atsol\\notas.txt");
    QCOMPARE(e.carpetaContenedora(), QStringLiteral("C:\\Proyectos\\atsol"));

    e.ruta = QStringLiteral("C:\\notas.txt");
    QCOMPARE(e.carpetaContenedora(), QStringLiteral("C:\\"));

    e.ruta = QStringLiteral("C:\\");
    QCOMPARE(e.carpetaContenedora(), QStringLiteral("C:\\"));
}

LEMON_PRUEBA(PruebaIndice);

#include "tst_indice.moc"
