// Dónde se abre lo que encuentras.
//
// El fallo de fondo que arregla esto: se podía guardar «los .psd los abro con
// esto», se veía guardado en el panel de detalles, y al pulsar Enter se abría
// igualmente con lo que dijera Windows. La preferencia existía y no la miraba
// nadie.
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QtTest>

#include "lemon/Destinos.h"
#include "lemon/Indice.h"
#include "prueba.h"

using namespace lemon;

namespace {

Aplicacion app(const QString& nombre, const QString& lanzador) {
    Aplicacion a;
    a.nombre = nombre;
    a.lanzador = lanzador;
    return a;
}

}  // namespace

class PruebaDestinos : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void losDestinosSalenDeLasAplicacionesInstaladas();
    void laReglaMandaSobreTodoLoDemas();
    void loQueMasUsasParaEsoSubeSolo();
    void loQueSeUsaParaUnaCosaNoSubeEnLaOtra();
    void elFiltroBuscaPorElNombre();
    void unProgramaDeFueraDelIndiceSePuedeAnadir();
    void quitarUnDestinoSeLlevaSusReglas();
    void loQueGuardabanLasVersionesAnterioresSeSigueEntendiendo();
    void loTuyoSobreviveARehacerElIndice();
    void elegirDestinoConMuchosInstaladosNoSeNota();

private:
    QTemporaryDir m_dir;
    Indice m_indice;
    Destinos m_destinos;

    QString rutaDelIndice() const;
    void conApps();
};

QString PruebaDestinos::rutaDelIndice() const {
    return QDir(m_dir.path()).filePath(QStringLiteral("destinos.db"));
}

void PruebaDestinos::init() {
    QVERIFY(m_dir.isValid());
    QVERIFY(m_indice.abrir(rutaDelIndice()));
    conApps();
}

void PruebaDestinos::cleanup() {
    m_indice.cerrar();
    // Cada caso, con su base: lo tuyo sobrevive a propósito, y compartirlo
    // haría que un caso se encontrara las reglas del anterior.
    QFile::remove(rutaDelIndice());
    QFile::remove(QDir(m_dir.path()).filePath(QStringLiteral("tuyo.db")));
}

void PruebaDestinos::conApps() {
    QVERIFY(m_indice.reemplazarAplicaciones({
        app(QStringLiteral("Photopea"), QStringLiteral("C:\\Apps\\photopea.exe")),
        app(QStringLiteral("GIMP"), QStringLiteral("C:\\Apps\\gimp.exe")),
        app(QStringLiteral("Visual Studio Code"), QStringLiteral("C:\\Apps\\code.exe")),
    }));
    m_destinos.establecerAplicaciones(m_indice.aplicaciones());
    QVERIFY(m_destinos.cargar(m_indice));
}

void PruebaDestinos::losDestinosSalenDeLasAplicacionesInstaladas() {
    const QList<Destino> todos = m_destinos.todos();
    QCOMPARE(todos.size(), 5);  // tres aplicaciones y los dos de fabrica

    QVERIFY(m_destinos.porId(QString::fromLatin1(Destino::kIdExplorador)));
    QVERIFY(m_destinos.porId(QString::fromLatin1(Destino::kIdNavegador)));

    const Destino* gimp =
        m_destinos.porId(Destino::idDeApp(QStringLiteral("C:\\Apps\\gimp.exe")));
    QVERIFY(gimp);
    QCOMPARE(gimp->nombre, QStringLiteral("GIMP"));
    QVERIFY(gimp->clase == ClaseDestino::Aplicacion);

    // Sin nada elegido, no se inventa una preferencia.
    QVERIFY(m_destinos.elegidoPara(QStringLiteral("D:\\foto.psd")).isEmpty());
}

// Lo que el usuario dijo a mano manda sobre cualquier cuenta de uso.
void PruebaDestinos::laReglaMandaSobreTodoLoDemas() {
    const QString gimp = Destino::idDeApp(QStringLiteral("C:\\Apps\\gimp.exe"));
    const QString photopea = Destino::idDeApp(QStringLiteral("C:\\Apps\\photopea.exe"));

    // Photopea se usa mucho para los psd.
    for (int i = 0; i < 10; ++i)
        QVERIFY(m_destinos.apuntarUso(m_indice, QStringLiteral("psd"), photopea));
    QCOMPARE(m_destinos.paraAbrir(QStringLiteral("D:\\foto.psd")).first().id, photopea);

    // Y aun asi, la regla manda.
    QVERIFY(m_destinos.establecerRegla(m_indice, QStringLiteral("psd"), gimp));
    QCOMPARE(m_destinos.elegidoPara(QStringLiteral("D:\\foto.psd")), gimp);
    QCOMPARE(m_destinos.paraAbrir(QStringLiteral("D:\\foto.psd")).first().id, gimp);

    // Quitarla devuelve el orden de antes.
    QVERIFY(m_destinos.establecerRegla(m_indice, QStringLiteral("psd"), QString()));
    QVERIFY(m_destinos.elegidoPara(QStringLiteral("D:\\foto.psd")).isEmpty());
    QCOMPARE(m_destinos.paraAbrir(QStringLiteral("D:\\foto.psd")).first().id, photopea);
}

// Lo que de verdad hace que esto sirva: no hay que configurar nada.
void PruebaDestinos::loQueMasUsasParaEsoSubeSolo() {
    const QString code = Destino::idDeApp(QStringLiteral("C:\\Apps\\code.exe"));

    // De entrada mandan los de fabrica, que valen para cualquier cosa.
    const Destino primero = m_destinos.paraAbrir(QStringLiteral("D:\\notas.md")).first();
    QVERIFY(primero.clase != ClaseDestino::Aplicacion);

    for (int i = 0; i < 3; ++i)
        QVERIFY(m_destinos.apuntarUso(m_indice, QStringLiteral("md"), code));

    QCOMPARE(m_destinos.paraAbrir(QStringLiteral("D:\\otras.md")).first().id, code);
}

void PruebaDestinos::loQueSeUsaParaUnaCosaNoSubeEnLaOtra() {
    const QString code = Destino::idDeApp(QStringLiteral("C:\\Apps\\code.exe"));
    const QString gimp = Destino::idDeApp(QStringLiteral("C:\\Apps\\gimp.exe"));

    for (int i = 0; i < 5; ++i)
        QVERIFY(m_destinos.apuntarUso(m_indice, QStringLiteral("md"), code));
    for (int i = 0; i < 2; ++i)
        QVERIFY(m_destinos.apuntarUso(m_indice, QStringLiteral("png"), gimp));

    QCOMPARE(m_destinos.paraAbrir(QStringLiteral("D:\\a.md")).first().id, code);
    QCOMPARE(m_destinos.paraAbrir(QStringLiteral("D:\\a.png")).first().id, gimp);

    // Y para algo que no se ha abierto nunca manda lo que mas se usa en
    // general, que es el que suma mas veces entre todos los tipos.
    QList<Destino> paraOtra = m_destinos.paraAbrir(QStringLiteral("D:\\a.xyz"));
    for (const Destino& d : paraOtra) {
        if (d.clase != ClaseDestino::Aplicacion) continue;
        QCOMPARE(d.id, code);
        break;
    }
}

void PruebaDestinos::elFiltroBuscaPorElNombre() {
    const QList<Destino> conGi =
        m_destinos.paraAbrir(QStringLiteral("D:\\foto.psd"), QStringLiteral("gi"));
    QCOMPARE(conGi.size(), 1);
    QCOMPARE(conGi.first().nombre, QStringLiteral("GIMP"));

    // Sin acentos ni mayusculas, como el resto de Lemon.
    QCOMPARE(m_destinos.paraAbrir(QString(), QStringLiteral("CODE")).size(), 1);
    QVERIFY(m_destinos.paraAbrir(QString(), QStringLiteral("zzzz")).isEmpty());
}

void PruebaDestinos::unProgramaDeFueraDelIndiceSePuedeAnadir() {
    const QString suyo = QDir(m_dir.path()).filePath(QStringLiteral("propio.exe"));
    QFile f(suyo);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("MZ");
    f.close();

    QVERIFY(m_destinos.anadirPrograma(m_indice, suyo, QStringLiteral("El mio")));
    const Destino* d = m_destinos.porId(Destino::idDeApp(
        QDir::toNativeSeparators(QFileInfo(suyo).absoluteFilePath())));
    QVERIFY(d);
    QCOMPARE(d->nombre, QStringLiteral("El mio"));
    QVERIFY(d->propio);

    // Lo que no existe no entra.
    QVERIFY(!m_destinos.anadirPrograma(m_indice, QStringLiteral("D:\\no\\esta.exe")));
}

// Una regla que apunte a un destino que ya no existe haria que abrir un archivo
// no hiciese nada.
void PruebaDestinos::quitarUnDestinoSeLlevaSusReglas() {
    const QString suyo = QDir(m_dir.path()).filePath(QStringLiteral("otro.exe"));
    QFile f(suyo);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("MZ");
    f.close();
    QVERIFY(m_destinos.anadirPrograma(m_indice, suyo));

    const QString id = Destino::idDeApp(
        QDir::toNativeSeparators(QFileInfo(suyo).absoluteFilePath()));
    QVERIFY(m_destinos.establecerRegla(m_indice, QStringLiteral("log"), id));
    QVERIFY(m_destinos.apuntarUso(m_indice, QStringLiteral("log"), id));
    QCOMPARE(m_destinos.elegidoPara(QStringLiteral("D:\\a.log")), id);

    QVERIFY(m_destinos.quitar(m_indice, id));
    QVERIFY(!m_destinos.porId(id));
    QVERIFY(m_destinos.elegidoPara(QStringLiteral("D:\\a.log")).isEmpty());
}

// Las versiones anteriores guardaban la ruta del programa a secas. Quien
// actualice no puede perder lo que tenia puesto.
void PruebaDestinos::loQueGuardabanLasVersionesAnterioresSeSigueEntendiendo() {
    QVERIFY(m_indice.establecerAsociacion(QStringLiteral("psd"),
                                          QStringLiteral("C:\\Apps\\gimp.exe")));
    QVERIFY(m_destinos.cargar(m_indice));

    const QString gimp = Destino::idDeApp(QStringLiteral("C:\\Apps\\gimp.exe"));
    QCOMPARE(m_destinos.elegidoPara(QStringLiteral("D:\\foto.psd")), gimp);
    QCOMPARE(m_destinos.paraAbrir(QStringLiteral("D:\\foto.psd")).first().id, gimp);
}

// Los destinos que puso el usuario y lo que se sabe de como los usa no se
// derivan de nada: viven en `tuyo.db` y sobreviven a rehacer el indice.
void PruebaDestinos::loTuyoSobreviveARehacerElIndice() {
    const QString code = Destino::idDeApp(QStringLiteral("C:\\Apps\\code.exe"));
    QVERIFY(m_destinos.establecerRegla(m_indice, QStringLiteral("md"), code));
    for (int i = 0; i < 4; ++i)
        QVERIFY(m_destinos.apuntarUso(m_indice, QStringLiteral("md"), code));

    m_indice.cerrar();
    QVERIFY(QFile::remove(rutaDelIndice()));  // como si se rehiciera de cero
    QVERIFY(m_indice.abrir(rutaDelIndice()));
    conApps();

    QCOMPARE(m_destinos.elegidoPara(QStringLiteral("D:\\a.md")), code);
    QCOMPARE(m_destinos.paraAbrir(QStringLiteral("D:\\a.md")).first().id, code);
}

// El selector rehace la lista con cada tecla que se escribe. Con un equipo
// lleno de programas eso no puede notarse.
void PruebaDestinos::elegirDestinoConMuchosInstaladosNoSeNota() {
    QList<Aplicacion> muchas;
    for (int n = 0; n < 2000; ++n)
        muchas.append(app(QStringLiteral("Programa %1").arg(n),
                          QStringLiteral("C:\Apps\p%1.exe").arg(n)));
    QVERIFY(m_indice.reemplazarAplicaciones(muchas));
    m_destinos.establecerAplicaciones(m_indice.aplicaciones());
    QVERIFY(m_destinos.cargar(m_indice));

    // Y algo de uso, que es lo que obliga a mirar las cuentas al ordenar.
    for (int n = 0; n < 40; ++n)
        QVERIFY(m_destinos.apuntarUso(m_indice, QStringLiteral("md"),
                                      Destino::idDeApp(
                                          QStringLiteral("C:\Apps\p%1.exe").arg(n))));

    QElapsedTimer reloj;
    reloj.start();
    int cuantos = 0;
    // Como si alguien escribiera «progra» letra a letra.
    const QString escrito = QStringLiteral("programa");
    for (int i = 1; i <= escrito.size(); ++i)
        cuantos += static_cast<int>(
            m_destinos.paraAbrir(QStringLiteral("D:\a.md"), escrito.left(i)).size());
    const qint64 ms = reloj.elapsed();

    QVERIFY(cuantos > 0);
    qInfo("elegir destino con %lld instalados, %d teclas: %lld ms",
          qint64(muchas.size()), int(escrito.size()), ms);
    QVERIFY2(ms < 250, qPrintable(QStringLiteral("tardo %1 ms").arg(ms)));
}

LEMON_PRUEBA(PruebaDestinos);

#include "tst_destinos.moc"
