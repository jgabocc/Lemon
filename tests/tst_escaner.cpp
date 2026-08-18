// El escaneo: armar rutas desde la tabla maestra, respetar las exclusiones,
// dejar todo en el indice y luego poner los pesos y los tamanos de carpeta.
//
// Todo esto corre sobre un volumen de mentira, asi que la prueba no depende de
// lo que haya en el disco de quien la ejecuta ni necesita permisos.
#include <QSignalSpy>
#include <QtTest>

#include "lemon/Escaner.h"
#include "lemon/Exclusiones.h"
#include "lemon/Indice.h"
#include "lemon/plataforma/Volumenes.h"
#include "prueba.h"

using namespace lemon;

namespace {

const int KB = 1024;
const int MB = 1024 * KB;

// El arbol del mockup, con sus tamanos.
void montarDisco(VolumenesFalsos& v) {
    v.anadirVolumen(QStringLiteral("D:"), QStringLiteral("Trabajo"));

    v.anadirArchivo(QStringLiteral("D:\\Proyectos\\atsol\\tests\\Toll\\TollTransactionTests.cs"),
                    48 * KB);
    v.anadirArchivo(QStringLiteral("D:\\Proyectos\\atsol\\scripts\\US759588-archivado-tolls.sql"),
                    31 * KB);
    v.anadirArchivo(QStringLiteral("D:\\Proyectos\\atsol\\scripts\\toll-purga-mensual.sql"),
                    9 * KB);
    v.anadirArchivo(QStringLiteral("D:\\Proyectos\\atsol\\assets\\toll-plate-sample.png"),
                    880 * KB);
    v.anadirArchivo(QStringLiteral("D:\\Proyectos\\atsol\\assets\\capturas\\garita-03.jpg"),
                    2 * MB);
    v.anadirArchivo(QStringLiteral("D:\\Proyectos\\atsol\\assets\\capturas\\peaje-entrada.jpg"),
                    3 * MB);
    v.anadirArchivo(QStringLiteral("D:\\Proyectos\\kapisoft-pos\\README.md"), 2 * KB);
}

}  // namespace

class PruebaEscaner : public QObject {
    Q_OBJECT

private slots:
    void armaLasRutasDesdeLaTablaMaestra();
    void indexaTambienLosArchivosDelSistema();
    void respetaLasExclusionesPorRuta();
    void respetaLasExclusionesPorPatron();
    void avisaDelAvanceYSePuedeCancelar();
    void unVolumenQueNoSeDejaLeerNoRompeNada();
    void soloSeIndexanLosVolumenesQueSirven();
    void elSegundoPasePoneLosPesos();
    void elSegundoPaseSumaLasCarpetas();
    void volverAEscanearNoDuplica();
};

void PruebaEscaner::armaLasRutasDesdeLaTablaMaestra() {
    VolumenesFalsos v;
    montarDisco(v);

    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    Escaner e(i, v);

    QVERIFY(e.escanearVolumen(QStringLiteral("D:")));
    QVERIFY(e.ultimoProgreso().fase == FaseEscaneo::Terminado);

    // Cada archivo esta con su ruta completa, armada remontando los padres.
    const Entrada garita =
        i.porRuta(QStringLiteral("D:\\Proyectos\\atsol\\assets\\capturas\\garita-03.jpg"));
    QCOMPARE(garita.nombre, QStringLiteral("garita-03.jpg"));
    QCOMPARE(garita.extension, QStringLiteral("jpg"));
    QVERIFY(!garita.esCarpeta());
    QCOMPARE(garita.volumen, QStringLiteral("D:"));

    // Las carpetas intermedias tambien estan, aunque nadie las creo a mano.
    const Entrada assets = i.porRuta(QStringLiteral("D:\\Proyectos\\atsol\\assets"));
    QVERIFY(assets.esCarpeta());
    QVERIFY(assets.extension.isEmpty());

    // Y la raiz de la unidad.
    const Entrada raiz = i.porRuta(QStringLiteral("D:\\"));
    QVERIFY(raiz.esCarpeta());
    QCOMPARE(raiz.nombre, QStringLiteral("Trabajo"));

    // 7 archivos + 7 carpetas (raiz, Proyectos, atsol, tests, Toll, scripts,
    // assets, capturas, kapisoft-pos) — se cuentan en el estado.
    const EstadoIndice st = i.estado();
    QCOMPARE(st.archivos, 7);
    QCOMPARE(st.carpetas, 9);
}

void PruebaEscaner::indexaTambienLosArchivosDelSistema() {
    VolumenesFalsos v;
    v.anadirVolumen(QStringLiteral("C:"));
    v.anadirArchivo(QStringLiteral("C:\\Windows\\System32\\kernel32.dll"), 772 * KB,
                    QDateTime(), /*delSistema=*/true);
    v.anadirArchivo(QStringLiteral("C:\\Windows\\System32\\drivers\\etc\\hosts"), 2 * KB,
                    QDateTime(), true);

    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    Escaner e(i, v);
    QVERIFY(e.escanearVolumen(QStringLiteral("C:")));

    // Se indexa todo tipo de archivo, sin excepciones por extension: las
    // exclusiones son eleccion del usuario, no del programa.
    const Entrada dll = i.porRuta(QStringLiteral("C:\\Windows\\System32\\kernel32.dll"));
    QCOMPARE(dll.nombre, QStringLiteral("kernel32.dll"));
    QVERIFY(dll.sistema);

    // Un archivo sin extension tambien entra.
    const Entrada hosts =
        i.porRuta(QStringLiteral("C:\\Windows\\System32\\drivers\\etc\\hosts"));
    QCOMPARE(hosts.nombre, QStringLiteral("hosts"));
    QVERIFY(hosts.extension.isEmpty());
}

void PruebaEscaner::respetaLasExclusionesPorRuta() {
    VolumenesFalsos v;
    montarDisco(v);

    Exclusiones reglas;
    QVERIFY(reglas.anadirRuta(QStringLiteral("D:\\Proyectos\\atsol\\assets")));

    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    Escaner e(i, v);
    e.establecerExclusiones(reglas);
    QVERIFY(e.escanearVolumen(QStringLiteral("D:")));

    // Ni la carpeta ni nada de lo que cuelga de ella.
    QVERIFY(i.porRuta(QStringLiteral("D:\\Proyectos\\atsol\\assets")).ruta.isEmpty());
    QVERIFY(i.porRuta(QStringLiteral("D:\\Proyectos\\atsol\\assets\\capturas"))
                .ruta.isEmpty());
    QVERIFY(i.porRuta(QStringLiteral("D:\\Proyectos\\atsol\\assets\\capturas\\garita-03.jpg"))
                .ruta.isEmpty());

    // Lo de al lado sigue estando.
    QVERIFY(!i.porRuta(QStringLiteral("D:\\Proyectos\\atsol\\scripts\\toll-purga-mensual.sql"))
                 .ruta.isEmpty());
    QVERIFY(e.ultimoProgreso().excluidos > 0);
}

void PruebaEscaner::respetaLasExclusionesPorPatron() {
    VolumenesFalsos v;
    v.anadirVolumen(QStringLiteral("D:"));
    v.anadirArchivo(QStringLiteral("D:\\app\\node_modules\\react\\index.js"), 100);
    v.anadirArchivo(QStringLiteral("D:\\app\\src\\index.js"), 200);
    v.anadirArchivo(QStringLiteral("D:\\app\\borrame.tmp"), 300);
    v.anadirArchivo(QStringLiteral("D:\\app\\bueno.txt"), 400);

    Exclusiones reglas;
    QVERIFY(reglas.anadirPatron(QStringLiteral("node_modules")));
    QVERIFY(reglas.anadirPatron(QStringLiteral("*.tmp")));

    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    Escaner e(i, v);
    e.establecerExclusiones(reglas);
    QVERIFY(e.escanearVolumen(QStringLiteral("D:")));

    // El patron que casa con una carpeta se lleva tambien lo que hay dentro.
    QVERIFY(i.porRuta(QStringLiteral("D:\\app\\node_modules")).ruta.isEmpty());
    QVERIFY(i.porRuta(QStringLiteral("D:\\app\\node_modules\\react\\index.js"))
                .ruta.isEmpty());
    QVERIFY(i.porRuta(QStringLiteral("D:\\app\\borrame.tmp")).ruta.isEmpty());

    QVERIFY(!i.porRuta(QStringLiteral("D:\\app\\src\\index.js")).ruta.isEmpty());
    QVERIFY(!i.porRuta(QStringLiteral("D:\\app\\bueno.txt")).ruta.isEmpty());
}

void PruebaEscaner::avisaDelAvanceYSePuedeCancelar() {
    VolumenesFalsos v;
    v.anadirVolumen(QStringLiteral("D:"));
    for (int n = 0; n < 200; ++n)
        v.anadirArchivo(QStringLiteral("D:\\muchos\\archivo-%1.dat").arg(n), n);

    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    Escaner e(i, v);

    QSignalSpy espia(&e, &Escaner::progreso);
    QVERIFY(e.escanearVolumen(QStringLiteral("D:")));
    // Avisa al menos de cada cambio de fase.
    QVERIFY(espia.count() >= 4);
    QCOMPARE(i.contarEnVolumen(QStringLiteral("D:")), 202);  // 200 + raiz + carpeta

    // Cancelado antes de empezar: no queda nada a medias.
    Indice j;
    QVERIFY(j.abrir(QStringLiteral(":memory:")));
    Escaner f(j, v);
    f.cancelar();
    QVERIFY(!f.escanearVolumen(QStringLiteral("D:")));
    QVERIFY(f.ultimoProgreso().fase == FaseEscaneo::Cancelado);
    QCOMPARE(j.contarEnVolumen(QStringLiteral("D:")), 0);

    // Y se puede volver a intentar.
    f.reanudar();
    QVERIFY(f.escanearVolumen(QStringLiteral("D:")));
    QCOMPARE(j.contarEnVolumen(QStringLiteral("D:")), 202);
}

void PruebaEscaner::unVolumenQueNoSeDejaLeerNoRompeNada() {
    VolumenesFalsos v;
    montarDisco(v);
    v.negarLectura(QStringLiteral("D:"));

    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    Escaner e(i, v);

    QVERIFY(!e.escanearVolumen(QStringLiteral("D:")));
    QVERIFY(e.ultimoProgreso().fase == FaseEscaneo::Fallado);
    QCOMPARE(i.estado().elementos(), 0);

    // Una unidad que no existe tampoco explota.
    QVERIFY(!e.escanearVolumen(QStringLiteral("Z:")));
}

void PruebaEscaner::soloSeIndexanLosVolumenesQueSirven() {
    VolumenesFalsos v;
    v.anadirVolumen(QStringLiteral("C:"), QStringLiteral("Sistema"));
    v.anadirVolumen(QStringLiteral("E:"), QStringLiteral("Pendrive"),
                    QStringLiteral("FAT32"));
    v.anadirArchivo(QStringLiteral("C:\\uno.txt"), 10);
    v.anadirArchivo(QStringLiteral("E:\\dos.txt"), 20);

    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    Escaner e(i, v);

    // Solo NTFS trae tabla maestra: el pendrive queda fuera, sin fallar.
    QCOMPARE(e.volumenesQueSirven(), QStringList{QStringLiteral("C:")});
    QVERIFY(e.escanearTodo());
    QVERIFY(i.contarEnVolumen(QStringLiteral("C:")) > 0);
    QCOMPARE(i.contarEnVolumen(QStringLiteral("E:")), 0);
    QVERIFY(!e.escanearVolumen(QStringLiteral("E:")));
}

void PruebaEscaner::elSegundoPasePoneLosPesos() {
    VolumenesFalsos v;
    montarDisco(v);

    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    Escaner e(i, v);
    QVERIFY(e.escanearVolumen(QStringLiteral("D:")));

    // Tras el primer pase ya se puede buscar, pero el peso no se sabe todavia.
    const QString png = QStringLiteral("D:\\Proyectos\\atsol\\assets\\toll-plate-sample.png");
    QCOMPARE(i.porRuta(png).tamano, Entrada::tamanoDesconocido);

    QVERIFY(e.rellenarDetalles(QStringLiteral("D:")));
    QCOMPARE(i.porRuta(png).tamano, qint64(880 * KB));
    QCOMPARE(i.porRuta(QStringLiteral("D:\\Proyectos\\kapisoft-pos\\README.md")).tamano,
             qint64(2 * KB));
}

void PruebaEscaner::elSegundoPaseSumaLasCarpetas() {
    VolumenesFalsos v;
    montarDisco(v);

    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    Escaner e(i, v);
    QVERIFY(e.escanearVolumen(QStringLiteral("D:")));
    QVERIFY(e.rellenarDetalles(QStringLiteral("D:")));

    // capturas: garita 2 MB + peaje 3 MB
    const Entrada capturas =
        i.porRuta(QStringLiteral("D:\\Proyectos\\atsol\\assets\\capturas"));
    QCOMPARE(capturas.tamano, qint64(5 * MB));
    QCOMPARE(capturas.elementos, 2);

    // assets suma lo suyo mas lo de capturas.
    const Entrada assets = i.porRuta(QStringLiteral("D:\\Proyectos\\atsol\\assets"));
    QCOMPARE(assets.tamano, qint64(5 * MB + 880 * KB));
    QCOMPARE(assets.elementos, 3);

    // scripts: 31 KB + 9 KB
    const Entrada scripts = i.porRuta(QStringLiteral("D:\\Proyectos\\atsol\\scripts"));
    QCOMPARE(scripts.tamano, qint64(40 * KB));

    // Y la raiz lo lleva todo.
    const Entrada raiz = i.porRuta(QStringLiteral("D:\\"));
    const qint64 todo = 48 * KB + 31 * KB + 9 * KB + 880 * KB + 2 * MB + 3 * MB + 2 * KB;
    QCOMPARE(raiz.tamano, todo);
    QCOMPARE(raiz.elementos, 7);
}

void PruebaEscaner::volverAEscanearNoDuplica() {
    VolumenesFalsos v;
    montarDisco(v);

    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    Escaner e(i, v);

    QVERIFY(e.escanearVolumen(QStringLiteral("D:")));
    const qint64 primera = i.contarEnVolumen(QStringLiteral("D:"));
    QVERIFY(primera > 0);

    QVERIFY(e.escanearVolumen(QStringLiteral("D:")));
    QCOMPARE(i.contarEnVolumen(QStringLiteral("D:")), primera);

    // Y queda anotado cuando fue la ultima revision.
    QVERIFY(i.estado().ultimaRevision.isValid());
}

LEMON_PRUEBA(PruebaEscaner);

#include "tst_escaner.moc"
