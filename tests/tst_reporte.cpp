// El reporte de una ejecución de pruebas.
//
// Es lo que se le enseña a alguien que pregunta si funciona, así que lo que se
// comprueba aquí es lo que haría que no sirviera: que no se abra sin internet,
// que los fallos queden escondidos entre lo que salió bien, o que la carpeta
// crezca sin límite hasta llenarse de capturas de hace ocho meses.
#include <QDir>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QtTest>

#include "ReporteDePruebas.h"
#include "prueba.h"

using namespace lemon;

namespace {

PasoHecho paso(const QString& verbo, const QString& valor, bool bien,
               const QString& porque = {}) {
    PasoHecho p;
    p.paso.verbo = verbo;
    p.paso.valor = valor;
    p.paso.linea = 7;
    p.bien = bien;
    p.porque = porque;
    p.ms = 12;
    return p;
}

CasoHecho caso(const QString& nombre, bool bien) {
    CasoHecho c;
    c.nombre = nombre;
    c.archivo = QStringLiteral("D:\\pruebas\\") + nombre + QStringLiteral(".lemontest");
    c.bien = bien;
    c.ms = 250;
    c.pasos.append(paso(QStringLiteral("type"), QStringLiteral("notas"), true));
    if (bien) {
        c.pasos.append(paso(QStringLiteral("assert"),
                            QStringLiteral("footer contains \"opens\""), true));
    } else {
        c.pasos.append(paso(QStringLiteral("wait"), QStringLiteral("details"), false,
                            QStringLiteral("se esperó 200 ms y no llegó")));
    }
    return c;
}

QString leer(const QString& ruta) {
    QFile f(ruta);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    return QString::fromUtf8(f.readAll());
}

}  // namespace

class PruebaReporte : public QObject {
    Q_OBJECT

private slots:
    void unaSuiteEnteraSeAbreYSeLee();
    void losFallosVanArriba();
    void unFalloEnsenaElPasoYPorQue();
    void unFalloEnsenaLasDosCapturas();
    void noPideNadaAInternet();
    void elHistoricoTieneTope();
};

void PruebaReporte::unaSuiteEnteraSeAbreYSeLee() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    Ejecucion e;
    e.cuando = QStringLiteral("2026-08-21 21:45:00");
    e.equipo = QStringLiteral("EL-EQUIPO");
    e.version = QStringLiteral("0.1.2");
    e.casos = {caso(QStringLiteral("uno"), true), caso(QStringLiteral("dos"), true)};

    QString porque;
    QVERIFY2(ReporteDePruebas::escribir(dir.path(), e, &porque), qPrintable(porque));

    const QString html = leer(QDir(dir.path()).filePath(QStringLiteral("index.html")));
    QVERIFY(!html.isEmpty());
    QVERIFY(html.startsWith(QStringLiteral("<!doctype html>")));

    // La cabecera: cuándo, en qué máquina, qué versión, cuántos y cuánto tardó.
    QVERIFY(html.contains(QStringLiteral("2026-08-21 21:45:00")));
    QVERIFY(html.contains(QStringLiteral("EL-EQUIPO")));
    QVERIFY(html.contains(QStringLiteral("0.1.2")));
    QVERIFY(html.contains(QStringLiteral("uno")));
    QVERIFY(html.contains(QStringLiteral("dos")));

    QCOMPARE(e.cuantos(), 2);
    QCOMPARE(e.malos(), 0);
    QCOMPARE(e.ms(), 500);
}

// Nadie abre esto para leer lo que salió bien.
void PruebaReporte::losFallosVanArriba() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    Ejecucion e;
    e.casos = {caso(QStringLiteral("elBueno"), true),
               caso(QStringLiteral("elMalo"), false),
               caso(QStringLiteral("otroBueno"), true)};

    QString porque;
    QVERIFY(ReporteDePruebas::escribir(dir.path(), e, &porque));
    const QString html = leer(QDir(dir.path()).filePath(QStringLiteral("index.html")));

    QVERIFY(html.indexOf(QStringLiteral("elMalo"))
            < html.indexOf(QStringLiteral("elBueno")));
    QCOMPARE(e.malos(), 1);

    // Y el que falla viene abierto: es el que se viene a mirar. Los demás,
    // plegados.
    const int donde = html.indexOf(QStringLiteral("elMalo"));
    const int suDetalle = html.lastIndexOf(QStringLiteral("<details"), donde);
    QVERIFY(html.mid(suDetalle, donde - suDetalle).contains(QStringLiteral("open")));
}

void PruebaReporte::unFalloEnsenaElPasoYPorQue() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    Ejecucion e;
    e.casos = {caso(QStringLiteral("roto"), false)};

    QString porque;
    QVERIFY(ReporteDePruebas::escribir(dir.path(), e, &porque));
    const QString html = leer(QDir(dir.path()).filePath(QStringLiteral("index.html")));

    // El paso, lo que se esperaba, y dónde está escrito.
    QVERIFY(html.contains(QStringLiteral("wait")));
    QVERIFY(html.contains(QStringLiteral("details")));
    QVERIFY(html.contains(QString::fromUtf8("se esperó 200 ms y no llegó")));
    QVERIFY(html.contains(QStringLiteral("roto.lemontest:7")));
}

// El antes y el después. Una sola foto enseña la ventana rota; lo que dice qué
// pasó es la de al lado.
void PruebaReporte::unFalloEnsenaLasDosCapturas() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    // Dos PNG de verdad al lado del reporte: así se comprueba también que la
    // ruta que sale en el HTML lleva al archivo, no solo que hay una etiqueta.
    const QString unaFoto = QDir(dir.path()).filePath(QStringLiteral("antes.png"));
    const QString otraFoto = QDir(dir.path()).filePath(QStringLiteral("al-fallar.png"));
    for (const QString& r : {unaFoto, otraFoto}) {
        QImage img(4, 4, QImage::Format_RGB32);
        img.fill(Qt::black);
        QVERIFY(img.save(r, "PNG"));
    }

    CasoHecho c = caso(QStringLiteral("roto"), false);
    QCOMPARE(c.pasos.size(), 2);
    c.pasos[0].captura = unaFoto;   // el paso de antes
    c.pasos[1].captura = otraFoto;  // el que falló

    Ejecucion e;
    e.casos = {c};

    QString porque;
    QVERIFY2(ReporteDePruebas::escribir(dir.path(), e, &porque), qPrintable(porque));
    const QString html = leer(QDir(dir.path()).filePath(QStringLiteral("index.html")));

    // Las dos, y etiquetadas para que se sepa cuál es cuál.
    QVERIFY(html.contains(QStringLiteral("<img src=\"antes.png\"")));
    QVERIFY(html.contains(QStringLiteral("<img src=\"al-fallar.png\"")));
    QVERIFY(html.contains(QStringLiteral(">antes<")));
    QVERIFY(html.contains(QStringLiteral(">al fallar<")));

    // Y en ese orden: primero el antes.
    QVERIFY(html.indexOf(QStringLiteral("antes.png"))
            < html.indexOf(QStringLiteral("al-fallar.png")));

    // Relativas, para que la carpeta se pueda mandar comprimida.
    QVERIFY(!html.contains(dir.path()));
}

// Se tiene que abrir desde un pendrive y desde una máquina sin internet, y
// verse igual.
void PruebaReporte::noPideNadaAInternet() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    Ejecucion e;
    e.casos = {caso(QStringLiteral("uno"), false)};
    QString porque;
    QVERIFY(ReporteDePruebas::escribir(dir.path(), e, &porque));

    const QString html = leer(QDir(dir.path()).filePath(QStringLiteral("index.html")));
    for (const char* fuera : {"http://", "https://", "//cdn", "fonts.googleapis",
                              "<script src", "@import"})
        QVERIFY2(!html.contains(QLatin1String(fuera)),
                 qPrintable(QStringLiteral("el reporte pide «%1»")
                                .arg(QLatin1String(fuera))));
}

// Una carpeta que crece sin límite acaba llena de capturas de hace ocho meses,
// y las capturas son lo que pesa.
void PruebaReporte::elHistoricoTieneTope() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    // Cinco ejecuciones, con su fecha por nombre.
    const QStringList cuando = {
        QStringLiteral("2026-08-01-100000"), QStringLiteral("2026-08-02-100000"),
        QStringLiteral("2026-08-03-100000"), QStringLiteral("2026-08-04-100000"),
        QStringLiteral("2026-08-05-100000")};
    for (const QString& c : cuando) {
        const QString suya = QDir(dir.path()).filePath(c);
        QVERIFY(QDir().mkpath(suya));
        QFile foto(QDir(suya).filePath(QStringLiteral("captura.png")));
        QVERIFY(foto.open(QIODevice::WriteOnly));
        foto.write("no es un png de verdad, pero ocupa");
        foto.close();
    }

    QString porque;
    QVERIFY2(ReporteDePruebas::escribirHistorico(dir.path(), 3, &porque),
             qPrintable(porque));

    // Se quedan las tres últimas, y las viejas se van con sus capturas.
    QDir d(dir.path());
    const QStringList quedan = d.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    QCOMPARE(quedan.size(), 3);
    QCOMPARE(quedan.first(), QStringLiteral("2026-08-03-100000"));
    QCOMPARE(quedan.last(), QStringLiteral("2026-08-05-100000"));
    QVERIFY(!QDir(d.filePath(QStringLiteral("2026-08-01-100000"))).exists());

    // Y la página que las enseña, con la más nueva arriba.
    const QString html = leer(d.filePath(QStringLiteral("index.html")));
    QVERIFY(html.indexOf(QStringLiteral("2026-08-05"))
            < html.indexOf(QStringLiteral("2026-08-03")));
}

LEMON_PRUEBA(PruebaReporte);

#include "tst_reporte.moc"
