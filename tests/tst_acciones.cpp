// Las acciones sobre archivos, probadas contra archivos de verdad creados para
// la ocasion. Nada de esto toca nada del sistema: todo pasa por una carpeta
// temporal que se borra al terminar.
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QtTest>

#include "Acciones.h"
#include "Miniaturas.h"
#include "ReproductorAudio.h"
#include "lemon/Indice.h"
#include "prueba.h"

using namespace lemon;

namespace {

QString crearArchivo(const QString& carpeta, const QString& nombre,
                     const QByteArray& contenido = QByteArray("hola")) {
    const QString ruta = QDir(carpeta).filePath(nombre);
    QFile f(ruta);
    if (!f.open(QIODevice::WriteOnly)) return {};
    f.write(contenido);
    f.close();
    return QDir::toNativeSeparators(ruta);
}

}  // namespace

class PruebaAcciones : public QObject {
    Q_OBJECT

private slots:
    void copiarLaRutaLlevaAlPortapapeles();
    void laPapeleraSeLlevaElArchivo();
    void elBorradoDefinitivoTambien();
    void borrarUnaCarpetaSeLlevaLoDeDentro();
    void loQueNoExisteNoSeBorraNiSeAbre();
    void quienAbreCadaArchivo();
    void queCosasTienenMiniatura();
    void queCosasSeOyen();
    void lasAsociacionesPropiasSeGuardan();
};

void PruebaAcciones::copiarLaRutaLlevaAlPortapapeles() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString ruta = crearArchivo(dir.path(), QStringLiteral("notas.txt"));
    QVERIFY(!ruta.isEmpty());

    QVERIFY(Acciones::copiarLaRuta(ruta));
    QCOMPARE(QGuiApplication::clipboard()->text(), ruta);

    // Con las barras de Windows, no las de Qt.
    QVERIFY(!QGuiApplication::clipboard()->text().contains(QLatin1Char('/')));
    QVERIFY(!Acciones::copiarLaRuta(QString()));
}

void PruebaAcciones::laPapeleraSeLlevaElArchivo() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString ruta = crearArchivo(dir.path(), QStringLiteral("a-la-papelera.txt"));
    QVERIFY(QFileInfo::exists(ruta));

    QVERIFY2(Acciones::aLaPapelera(ruta), qPrintable(ruta));
    QVERIFY2(!QFileInfo::exists(ruta), "el archivo sigue ahi despues de la papelera");
}

void PruebaAcciones::elBorradoDefinitivoTambien() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString ruta = crearArchivo(dir.path(), QStringLiteral("adios.txt"));
    QVERIFY(QFileInfo::exists(ruta));

    QVERIFY2(Acciones::borrarDelDisco(ruta), qPrintable(ruta));
    QVERIFY(!QFileInfo::exists(ruta));
}

void PruebaAcciones::borrarUnaCarpetaSeLlevaLoDeDentro() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString carpeta = QDir(dir.path()).filePath(QStringLiteral("con-cosas"));
    QVERIFY(QDir().mkpath(carpeta));
    QVERIFY(!crearArchivo(carpeta, QStringLiteral("uno.txt")).isEmpty());
    QVERIFY(!crearArchivo(carpeta, QStringLiteral("dos.txt")).isEmpty());

    QVERIFY(Acciones::borrarDelDisco(QDir::toNativeSeparators(carpeta)));
    QVERIFY(!QFileInfo::exists(carpeta));
}

void PruebaAcciones::loQueNoExisteNoSeBorraNiSeAbre() {
    const QString fantasma =
        QStringLiteral("D:\\esto\\no\\existe\\de\\ninguna\\manera-12345.txt");
    QVERIFY(!Acciones::aLaPapelera(fantasma));
    QVERIFY(!Acciones::borrarDelDisco(fantasma));
    QVERIFY(!Acciones::abrir(fantasma));
    QVERIFY(!Acciones::verLaCarpetaQueLoContiene(fantasma));

    // Y con una ruta vacia tampoco pasa nada raro.
    QVERIFY(!Acciones::aLaPapelera(QString()));
    QVERIFY(!Acciones::borrarDelDisco(QString()));
    QVERIFY(!Acciones::abrir(QString()));
}

void PruebaAcciones::quienAbreCadaArchivo() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString txt = crearArchivo(dir.path(), QStringLiteral("algo.txt"));

    const QList<AppQueAbre> apps = Acciones::aplicacionesQueAbren(txt);
#ifdef Q_OS_WIN
    // Cualquier Windows sabe abrir un .txt con algo.
    QVERIFY2(!apps.isEmpty(), "Windows no ofrecio ninguna aplicacion para un .txt");
    for (const AppQueAbre& a : apps) {
        QVERIFY(!a.nombre.isEmpty());
        QVERIFY(!a.comando.isEmpty());
    }
    qInfo("un .txt lo abren %lld aplicaciones, la primera %s", apps.size(),
          qPrintable(apps.first().nombre));
#endif
    // Un archivo sin extension no tiene aplicacion asociada.
    const QString sinExtension = crearArchivo(dir.path(), QStringLiteral("hosts"));
    QVERIFY(Acciones::aplicacionesQueAbren(sinExtension).isEmpty());
}

void PruebaAcciones::queCosasTienenMiniatura() {
    // Lo que se ve tiene miniatura; lo que no, no, y no se le pregunta al
    // sistema en vano.
    for (const char* si : {"a.jpg", "b.PNG", "c.mp4", "d.pdf", "e.cr2", "f.docx"})
        QVERIFY2(Miniaturas::puedeTenerMiniatura(QLatin1String(si)), si);
    for (const char* no : {"a.txt", "b.dll", "c.exe", "d.sql", "e", "f.log"})
        QVERIFY2(!Miniaturas::puedeTenerMiniatura(QLatin1String(no)), no);
}

void PruebaAcciones::queCosasSeOyen() {
    for (const char* si : {"a.mp3", "b.WAV", "c.flac", "d.m4a", "e.ogg"})
        QVERIFY2(ReproductorAudio::esAudio(QLatin1String(si)), si);
    for (const char* no : {"a.mp4", "b.txt", "c.jpg", "d"})
        QVERIFY2(!ReproductorAudio::esAudio(QLatin1String(no)), no);
}

void PruebaAcciones::lasAsociacionesPropiasSeGuardan() {
    Indice i;
    QVERIFY(i.abrir(QStringLiteral(":memory:")));
    QVERIFY(i.asociaciones().isEmpty());
    QVERIFY(i.asociacion(QStringLiteral("sql")).isEmpty());

    QVERIFY(i.establecerAsociacion(QStringLiteral("sql"),
                                   QStringLiteral("C:\\Apps\\DBeaver\\dbeaver.exe")));
    QCOMPARE(i.asociacion(QStringLiteral("sql")),
             QStringLiteral("C:\\Apps\\DBeaver\\dbeaver.exe"));

    // Da igual como se escriba la extension.
    QCOMPARE(i.asociacion(QStringLiteral(".SQL")), i.asociacion(QStringLiteral("sql")));
    QCOMPARE(i.asociacion(QStringLiteral("  .Sql ")), i.asociacion(QStringLiteral("sql")));

    // Volver a asignarla la reemplaza, no la duplica.
    QVERIFY(i.establecerAsociacion(QStringLiteral("SQL"),
                                   QStringLiteral("C:\\Apps\\Code\\code.exe")));
    QCOMPARE(i.asociaciones().size(), 1);
    QCOMPARE(i.asociacion(QStringLiteral("sql")),
             QStringLiteral("C:\\Apps\\Code\\code.exe"));

    // Y se puede olvidar.
    QVERIFY(i.olvidarAsociacion(QStringLiteral("sql")));
    QVERIFY(i.asociacion(QStringLiteral("sql")).isEmpty());
    QVERIFY(!i.olvidarAsociacion(QStringLiteral("sql")));

    // Lo vacio no se guarda.
    QVERIFY(!i.establecerAsociacion(QString(), QStringLiteral("x.exe")));
    QVERIFY(!i.establecerAsociacion(QStringLiteral("txt"), QStringLiteral("  ")));
    QVERIFY(i.asociaciones().isEmpty());
}

LEMON_PRUEBA(PruebaAcciones);

#include "tst_acciones.moc"
