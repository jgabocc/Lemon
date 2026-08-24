// El registro de acciones: lo que apunta, y **sobre todo lo que no**.
//
// La pregunta de siempre: *¿esta prueba fallaría si la función no funcionara?*
//
// Lo que hay que comprobar aquí no es que escriba líneas. Es que **no escribe el
// contenido de nada**. Un registro con contenido es un almacén de lo que la
// gente tuvo delante, guardado en cada máquina, y hace más daño del que evita.
// Las reglas 6 y 7 no se tocan.
//
// Por eso el caso central es al revés: se borra un archivo con un texto único
// dentro y se busca ese texto **en todo el directorio de datos**. Si aparece,
// la fase está mal hecha.
#include <QDir>
#include <QFile>
#include <QDirIterator>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

#include "Acciones.h"
#include "lemon/RegistroDeAcciones.h"
#include "prueba.h"

using namespace lemon;

class PruebaRegistro : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        m_antes = qgetenv("LEMON_DATA_DIR");
        QVERIFY(m_dir.isValid());
        qputenv("LEMON_DATA_DIR", m_dir.path().toLocal8Bit());
    }

    void cleanupTestCase() {
        RegistroDeAcciones::elDelProceso().establecerEncendido(false);
        qputenv("LEMON_DATA_DIR", m_antes);
    }

    void init() { QDir(RegistroDeAcciones::carpeta()).removeRecursively(); }

    // Apagado no escribe nada. Un equipo de una persona no tiene a quién
    // responder, y no paga por ello.
    void apagadoNoEscribeNada() {
        RegistroDeAcciones r;
        QVERIFY(!r.encendido());
        QVERIFY(r.apuntar(RegistroDeAcciones::Que::Comando,
                          QStringLiteral("Get-Service")));
        QVERIFY(!QDir(RegistroDeAcciones::carpeta()).exists()
                || r.archivos().isEmpty());
    }

    // Encendido apunta, con un archivo por día y una línea de JSON por acción.
    void encendidoApuntaUnaLineaPorAccion() {
        RegistroDeAcciones r;
        r.establecerEncendido(true);
        QVERIFY(r.apuntar(RegistroDeAcciones::Que::Comando,
                          QStringLiteral("Get-Service Spooler")));
        QVERIFY(r.apuntar(RegistroDeAcciones::Que::Macro,
                          QStringLiteral("ordenar-las-descargas")));

        QCOMPARE(r.archivos().size(), 1);
        const QStringList lineas = leer(r.archivos().first());
        QCOMPARE(lineas.size(), 2);

        const QJsonObject uno = QJsonDocument::fromJson(lineas.at(0).toUtf8()).object();
        QCOMPARE(uno.value(QStringLiteral("what")).toString(),
                 QStringLiteral("command"));
        QCOMPARE(uno.value(QStringLiteral("on")).toString(),
                 QStringLiteral("Get-Service Spooler"));
        QVERIFY(!uno.value(QStringLiteral("when")).toString().isEmpty());
        QVERIFY(uno.contains(QStringLiteral("user")));
        QVERIFY(uno.contains(QStringLiteral("host")));
    }

    // **El canario que da nombre a la fase.**
    //
    // Se borra un archivo con un texto único dentro, y ese texto no puede
    // aparecer en ninguna parte del directorio de datos. Si apareciera, el
    // registro estaría guardando lo que la gente tuvo delante.
    void elRegistroNuncaLlevaElContenido() {
        RegistroDeAcciones::elDelProceso().establecerEncendido(true);

        static const QString kUnica =
            QStringLiteral("zanahoria-electrica-7731-secreto");

        const QString victima =
            QDir(m_dir.path()).filePath(QStringLiteral("con-secreto.txt"));
        QFile f(victima);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(kUnica.toUtf8());
        f.close();

        QVERIFY(Acciones::aLaPapelera(victima));

        // Y ahora se busca por **todo** el directorio de datos.
        QStringList donde;
        QDirIterator it(m_dir.path(), QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString ruta = it.next();
            QFile leyendo(ruta);
            if (!leyendo.open(QIODevice::ReadOnly)) continue;
            if (QString::fromUtf8(leyendo.readAll()).contains(kUnica))
                donde.append(ruta);
        }

        QVERIFY2(donde.isEmpty(),
                 qPrintable(QStringLiteral("el contenido acabo en: %1")
                                .arg(donde.join(QStringLiteral(", ")))));

        // Y el canario del canario: la **ruta** sí está, así que la búsqueda de
        // arriba sabe mirar donde tiene que mirar.
        bool estaLaRuta = false;
        for (const QString& archivo :
             RegistroDeAcciones::elDelProceso().archivos()) {
            QFile leyendo(archivo);
            if (!leyendo.open(QIODevice::ReadOnly)) continue;
            if (QString::fromUtf8(leyendo.readAll())
                    .contains(QStringLiteral("con-secreto.txt")))
                estaLaRuta = true;
        }
        QVERIFY2(estaLaRuta, "ni la ruta se apunto: la busqueda no prueba nada");
    }

    // La retención tiene tope, y lo viejo se va.
    void loViejoSeVaSolo() {
        RegistroDeAcciones r;
        r.establecerEncendido(true);
        r.establecerCuantosDias(2);

        QVERIFY(QDir().mkpath(RegistroDeAcciones::carpeta()));
        // Un archivo con fecha de hace un mes, escrito a mano: es lo que habría
        // dejado un Lemon de hace un mes.
        const QString viejo =
            QDir(RegistroDeAcciones::carpeta())
                .filePath(QDate::currentDate().addDays(-30).toString(
                              QStringLiteral("yyyy-MM-dd"))
                          + QStringLiteral(".jsonl"));
        QFile f(viejo);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{}\n");
        f.close();

        QVERIFY(r.apuntar(RegistroDeAcciones::Que::Comando, QStringLiteral("hoy")));
        QCOMPARE(r.archivos().size(), 2);

        QCOMPARE(r.limpiarLoViejo(), 1);
        QCOMPARE(r.archivos().size(), 1);
        QVERIFY(!QFile::exists(viejo));
    }

    // Y el tope no se puede quitar: cero días o mil años no valen.
    void elTopeNoSePuedeQuitar() {
        RegistroDeAcciones r;
        r.establecerCuantosDias(0);
        QVERIFY(r.cuantosDias() >= 1);
        r.establecerCuantosDias(999999);
        QVERIFY(r.cuantosDias() <= 3650);
    }

private:
    static QStringList leer(const QString& ruta) {
        QFile f(ruta);
        if (!f.open(QIODevice::ReadOnly)) return {};
        return QString::fromUtf8(f.readAll())
            .split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    }

    QTemporaryDir m_dir;
    QByteArray m_antes;
};

LEMON_PRUEBA(PruebaRegistro);

#include "tst_registro.moc"
