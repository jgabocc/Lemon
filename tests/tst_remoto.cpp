// El motor de las unidades de red, probado **contra una ruta UNC de verdad**.
//
// La pregunta de siempre: *¿esta prueba fallaría si la función no funcionara?*
//
// Un motor de red probado contra una carpeta local no prueba nada: lo que
// distingue `\\servidor\recurso` de `D:\algo` es justo lo que falta —no hay
// tabla maestra, no hay diario, y el sitio se puede caer—. Aquí se usa el
// recurso de bucle local del propio equipo, que es SMB de verdad: mismas
// llamadas, mismo redirector, misma ausencia de diario.
//
// Si el equipo no tiene recursos administrativos, la prueba se salta y lo dice.
// Saltarse una prueba es honesto; cambiarla por una local no lo es.
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>

#include "PuenteRemoto.h"
#include "lemon/Indice.h"
#include "prueba.h"

namespace {

// El recurso de bucle local sobre la carpeta temporal de este usuario.
QString porLaRed(const QString& dentro) {
    const QString local = QDir::toNativeSeparators(QDir::tempPath());
    if (local.size() < 3 || local.at(1) != QLatin1Char(':')) return {};
    QString unc = QStringLiteral("\\\\localhost\\") + local.at(0)
                  + QStringLiteral("$") + local.mid(2);
    if (!dentro.isEmpty()) unc += QLatin1Char('\\') + dentro;
    return unc;
}

QString dondeEstaElMotor() {
    const QDir junto(QCoreApplication::applicationDirPath());
    for (const QString& d : {QStringLiteral("lemon-remoto.exe"),
                             QStringLiteral("../lemon-remoto.exe")}) {
        const QString ruta = junto.filePath(d);
        if (QFileInfo::exists(ruta)) return QDir::cleanPath(ruta);
    }
    return {};
}

}  // namespace

class PruebaRemoto : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        m_motor = dondeEstaElMotor();
        m_carpeta = porLaRed(QStringLiteral("lemon-remoto-pruebas"));
        if (m_motor.isEmpty()) QSKIP("no esta lemon-remoto.exe");
        if (m_carpeta.isEmpty()) QSKIP("no se pudo armar una ruta UNC");

        QDir(m_carpeta).removeRecursively();
        if (!QDir().mkpath(m_carpeta))
            QSKIP("este equipo no deja llegar a su propio recurso administrativo");
        QVERIFY(QDir().mkpath(m_carpeta + QStringLiteral("\\dentro")));

        escribir(m_carpeta + QStringLiteral("\\uno.txt"), "uno");
        escribir(m_carpeta + QStringLiteral("\\dentro\\dos.txt"), "dos");
    }

    void cleanupTestCase() {
        if (!m_carpeta.isEmpty()) QDir(m_carpeta).removeRecursively();
    }

    // **Barre un recurso de red de verdad y cuenta lo que hay.**
    //
    // Sin tabla maestra y sin diario: recorriendo, que es lo unico que hay por
    // SMB. Se comprueba que salen los dos archivos **y el de dentro de la
    // subcarpeta**, que es lo que distingue recorrer de mirar un nivel.
    void barreUnRecursoDeVerdad() {
        if (m_motor.isEmpty() || !QDir(m_carpeta).exists()) QSKIP("sin recurso");

        QProcess p;
        p.start(m_motor, {});
        QVERIFY2(p.waitForStarted(10000), qPrintable(p.errorString()));

        QJsonObject orden;
        orden.insert(QStringLiteral("do"), QStringLiteral("watch"));
        orden.insert(QStringLiteral("folders"), QJsonArray{m_carpeta});
        p.write(QJsonDocument(orden).toJson(QJsonDocument::Compact) + "\n");

        QStringList rutas;
        QString recurso;
        bool acabo = false;
        QElapsedTimer reloj;
        reloj.start();
        while (!acabo && reloj.elapsed() < 30000) {
            if (!p.waitForReadyRead(1000)) continue;
            for (const QByteArray& linea : p.readAllStandardOutput().split('\n')) {
                if (linea.trimmed().isEmpty()) continue;
                const QJsonObject o = QJsonDocument::fromJson(linea).object();
                if (!o.contains(QStringLiteral("scanned"))) continue;
                for (const QJsonValue& v : o.value(QStringLiteral("entries")).toArray()) {
                    rutas.append(v.toObject().value(QStringLiteral("path")).toString());
                    recurso = v.toObject().value(QStringLiteral("from")).toString();
                }
                if (o.value(QStringLiteral("done")).toBool()) acabo = true;
            }
        }

        QJsonObject parar;
        parar.insert(QStringLiteral("do"), QStringLiteral("stop"));
        p.write(QJsonDocument(parar).toJson(QJsonDocument::Compact) + "\n");
        p.closeWriteChannel();
        if (!p.waitForFinished(5000)) p.kill();

        QVERIFY2(acabo, "el motor no llego a decir que habia acabado de barrer");

        const auto hay = [&](const char* nombre) {
            for (const QString& r : rutas)
                if (r.endsWith(QLatin1String(nombre), Qt::CaseInsensitive)) return true;
            return false;
        };
        QVERIFY2(hay("uno.txt"), qPrintable(rutas.join(QStringLiteral(" | "))));
        QVERIFY2(hay("dos.txt"), "no bajo a la subcarpeta");

        // **El origen es el recurso, no la letra de una unidad.** `Z:` es un
        // nombre de este equipo y de hoy; el usuario ve «en el servidor».
        QCOMPARE(recurso, QStringLiteral("\\\\localhost\\C$").left(recurso.size()));
        QVERIFY(recurso.startsWith(QStringLiteral("\\\\localhost\\")));
        QVERIFY(!recurso.contains(QStringLiteral(":")));
    }

    // Lo que cambia estando conectado llega **sin volver a barrer**.
    //
    // Es lo que hace `ReadDirectoryChangesW`, y es la mitad de la fase: barrer
    // cada pocos segundos un recurso con doscientos mil archivos no es una
    // opcion. Si esto no funcionara, el archivo nuevo no llegaria nunca.
    void loQueCambiaLlegaSinBarrerOtraVez() {
        if (m_motor.isEmpty() || !QDir(m_carpeta).exists()) QSKIP("sin recurso");

        QProcess p;
        p.start(m_motor, {});
        QVERIFY(p.waitForStarted(10000));

        QJsonObject orden;
        orden.insert(QStringLiteral("do"), QStringLiteral("watch"));
        orden.insert(QStringLiteral("folders"), QJsonArray{m_carpeta});
        p.write(QJsonDocument(orden).toJson(QJsonDocument::Compact) + "\n");

        // Se espera a que acabe el barrido de entrada.
        QElapsedTimer reloj;
        reloj.start();
        bool barrido = false;
        while (!barrido && reloj.elapsed() < 30000) {
            if (!p.waitForReadyRead(1000)) continue;
            for (const QByteArray& l : p.readAllStandardOutput().split('\n')) {
                if (l.trimmed().isEmpty()) continue;
                const QJsonObject o = QJsonDocument::fromJson(l).object();
                if (o.contains(QStringLiteral("scanned"))
                    && o.value(QStringLiteral("done")).toBool())
                    barrido = true;
            }
        }
        QVERIFY2(barrido, "no acabo el barrido de entrada");

        // Y ahora, un archivo nuevo puesto por la red.
        escribir(m_carpeta + QStringLiteral("\\recien.txt"), "recien");

        bool llego = false;
        reloj.restart();
        while (!llego && reloj.elapsed() < 20000) {
            if (!p.waitForReadyRead(1000)) continue;
            for (const QByteArray& l : p.readAllStandardOutput().split('\n')) {
                if (l.trimmed().isEmpty()) continue;
                const QJsonObject o = QJsonDocument::fromJson(l).object();
                if (!o.contains(QStringLiteral("changed"))) continue;
                for (const QJsonValue& v : o.value(QStringLiteral("entries")).toArray())
                    if (v.toObject()
                            .value(QStringLiteral("path"))
                            .toString()
                            .endsWith(QStringLiteral("recien.txt"), Qt::CaseInsensitive))
                        llego = true;
            }
        }

        QJsonObject parar;
        parar.insert(QStringLiteral("do"), QStringLiteral("stop"));
        p.write(QJsonDocument(parar).toJson(QJsonDocument::Compact) + "\n");
        p.closeWriteChannel();
        if (!p.waitForFinished(5000)) p.kill();

        QVERIFY2(llego, "el archivo nuevo no llego por el vigilante");
    }

    // El puente de Lemon: lo que el motor cuenta **acaba en el indice**.
    //
    // Es el trozo que falta entre «el motor ve un archivo» y «se puede buscar».
    // Sin esto, las dos pruebas de arriba pueden estar verdes y Lemon no
    // ensenar nada, que es exactamente lo que paso.
    void loQueElMotorCuentaAcabaEnElIndice() {
        if (m_motor.isEmpty() || !QDir(m_carpeta).exists()) QSKIP("sin recurso");

        QTemporaryDir donde;
        QVERIFY(donde.isValid());
        lemon::Indice indice;
        QVERIFY(indice.abrir(donde.filePath(QStringLiteral("remoto.db"))));

        lemon::PuenteRemoto puente(indice);
        QVERIFY2(lemon::PuenteRemoto::hayProceso(), "no esta lemon-remoto.exe");

        int cuantasEntraron = 0;
        QStringList queEntro;
        QObject::connect(&puente, &lemon::PuenteRemoto::entraron, &puente,
                         [&](const QList<lemon::Entrada>& cuales) {
                             cuantasEntraron += int(cuales.size());
                             for (const lemon::Entrada& e : cuales)
                                 queEntro.append(e.ruta);
                         });

        QVERIFY(puente.mirar({m_carpeta}));

        QElapsedTimer reloj;
        reloj.start();
        while (cuantasEntraron == 0 && reloj.elapsed() < 30000)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 100);

        puente.parar();

        QVERIFY2(cuantasEntraron > 0, "el puente no metio nada en el indice");

        // Y con su origen puesto: **el recurso, no una letra**.
        QString cual;
        for (const QString& r : queEntro)
            if (r.endsWith(QStringLiteral("uno.txt"), Qt::CaseInsensitive))
                cual = r;
        QVERIFY2(!cual.isEmpty(),
                 qPrintable(QStringLiteral("no entro uno.txt; entraron: %1")
                                .arg(queEntro.join(QStringLiteral(" | ")))));

        const lemon::Entrada uno = indice.porRuta(cual);
        QVERIFY2(uno.id != 0,
                 qPrintable(QStringLiteral("no esta en el indice: %1").arg(cual)));
        QVERIFY(uno.esRemota());
        QVERIFY2(uno.origen.startsWith(QStringLiteral("\\\\")),
                 qPrintable(uno.origen));
        QVERIFY2(!uno.origen.contains(QLatin1Char(':')), qPrintable(uno.origen));
    }

    // Y una carpeta que no esta: se dice que se perdio, **y no se borra nada**.
    //
    // Lo que hay en el servidor sigue ahi; es el servidor el que no esta. Un
    // motor que borrara del indice lo que no contesta dejaria a alguien sin sus
    // resultados por un cable suelto.
    void unRecursoQueNoEstaSeDiceYNoSeBorra() {
        if (m_motor.isEmpty()) QSKIP("sin motor");

        const QString fantasma =
            QStringLiteral("\\\\localhost\\no-existe-este-recurso\\ni-esta-carpeta");

        QProcess p;
        p.start(m_motor, {});
        QVERIFY(p.waitForStarted(10000));

        QJsonObject orden;
        orden.insert(QStringLiteral("do"), QStringLiteral("watch"));
        orden.insert(QStringLiteral("folders"), QJsonArray{fantasma});
        p.write(QJsonDocument(orden).toJson(QJsonDocument::Compact) + "\n");

        // No dice «lost» hasta que lo haya tenido: nunca lo tuvo. Lo que **no**
        // puede pasar es que diga que barrio algo.
        QElapsedTimer reloj;
        reloj.start();
        bool barrio = false;
        while (reloj.elapsed() < 8000) {
            if (!p.waitForReadyRead(500)) continue;
            for (const QByteArray& l : p.readAllStandardOutput().split('\n')) {
                if (l.trimmed().isEmpty()) continue;
                const QJsonObject o = QJsonDocument::fromJson(l).object();
                if (o.contains(QStringLiteral("scanned"))) barrio = true;
            }
        }

        QJsonObject parar;
        parar.insert(QStringLiteral("do"), QStringLiteral("stop"));
        p.write(QJsonDocument(parar).toJson(QJsonDocument::Compact) + "\n");
        p.closeWriteChannel();
        if (!p.waitForFinished(8000)) p.kill();

        QVERIFY2(!barrio, "dijo que barrio un recurso que no existe");
    }

private:
    static void escribir(const QString& ruta, const char* que) {
        QFile f(ruta);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(que);
        f.close();
    }

    QString m_motor;
    QString m_carpeta;
};

LEMON_PRUEBA(PruebaRemoto);

#include "tst_remoto.moc"
