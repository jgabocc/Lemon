#include "PuenteSql.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QJsonDocument>
#include <QProcess>

#include "lemon/Textos.h"
#include "lemon/plataforma/IntegracionWindows.h"

namespace lemon {

QString PuenteSql::rutaDelProceso() {
    const QByteArray impuesta = qgetenv("LEMON_SQL");
    if (!impuesta.isEmpty()) return QString::fromLocal8Bit(impuesta);

    const QString nombre = QStringLiteral("lemon-sql.exe");
    const QDir junto(QCoreApplication::applicationDirPath());
    for (const QString& donde : {junto.filePath(nombre),
                                 junto.filePath(QStringLiteral("../") + nombre)})
        if (QFileInfo::exists(donde)) return QDir::cleanPath(donde);
    return {};
}

bool PuenteSql::hayProceso() { return !rutaDelProceso().isEmpty(); }

bool PuenteSql::hablar(const QJsonObject& que, QJsonObject* fuera, QString* porque,
                       const std::function<bool()>& hayQueCortar, int topeMs) {
    const QString exe = rutaDelProceso();
    if (exe.isEmpty()) {
        *porque = T(Txt::db_sinProceso);
        return false;
    }

    QProcess p;
    integracion::queNoSalgaConsola(&p);
    p.start(exe, {});
    if (!p.waitForStarted(10000)) {
        *porque = T(Txt::db_sinProceso);
        return false;
    }

    p.write(QJsonDocument(que).toJson(QJsonDocument::Compact) + "\n");

    QElapsedTimer reloj;
    reloj.start();
    bool seCorto = false;

    // Lo que el otro lado dice de sí mismo nada más abrir: si tiene una sesión
    // que matar o si hay que cortarle la luz.
    bool sePuedeCortarPorDentro = false;
    QByteArray loQueVaDiciendo;

    // Sin dormir a ciegas y **sin bloquear la ventana**: se dejan correr los
    // eventos mientras el otro lado trabaja. Es lo que hace que un servidor
    // caído no congele Lemon, que es la razón entera de que esto sea un proceso
    // aparte.
    while (p.state() != QProcess::NotRunning) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);

        // Se va leyendo para enterarse del `ready`. Lo leído se guarda: lo que
        // se saque de la tubería aquí ya no está al final.
        loQueVaDiciendo += p.readAllStandardOutput();
        if (!sePuedeCortarPorDentro
            && loQueVaDiciendo.contains("\"cancellable\":true"))
            sePuedeCortarPorDentro = true;

        if (!seCorto && hayQueCortar && hayQueCortar()) {
            // **Cortar es cortar en el servidor.**
            //
            // El otro lado abre una segunda conexión y le dice al motor que mate
            // la sesión. Matar el proceso sin más dejaría la consulta viva al
            // otro lado, comiéndose la CPU y con sus bloqueos puestos, mientras
            // quien la lanzó cree que la paró.
            p.write("{\"do\":\"cancel\"}\n");
            seCorto = true;
            reloj.restart();
            continue;
        }

        // Cortada y **sin morirse**: se le da un respiro y se le corta la luz.
        //
        // Cuánto respiro depende de si tiene con qué cortarse. Con un servidor
        // detrás hay que darle tiempo a que el motor conteste —matar la sesión
        // es una ida y vuelta por la red—. Sin servidor no hay a quién esperar:
        // todo el tiempo se va dentro de una llamada que no mira nada, y
        // esperar por si acaso es esperar a que la consulta acabe sola, que es
        // exactamente lo que se quería evitar.
        if (seCorto && reloj.elapsed() > (sePuedeCortarPorDentro ? 3000 : 400))
            break;
        if (!seCorto && topeMs > 0 && reloj.elapsed() > topeMs) {
            p.kill();
            p.waitForFinished(2000);
            *porque = T(Txt::db_seAgoto);
            return false;
        }
    }

    if (p.state() != QProcess::NotRunning) {
        p.kill();
        p.waitForFinished(2000);
    }

    loQueVaDiciendo += p.readAllStandardOutput();

    QJsonObject ultimo;
    for (const QByteArray& l : loQueVaDiciendo.split('\n')) {
        if (l.trimmed().isEmpty()) continue;
        const QJsonObject o = QJsonDocument::fromJson(l).object();
        if (o.contains(QStringLiteral("ready"))) continue;
        ultimo = o;
    }

    if (ultimo.value(QStringLiteral("cancelled")).toBool() || seCorto) {
        *porque = T(Txt::db_cortada);
        return false;
    }
    if (ultimo.value(QStringLiteral("failed")).toBool()) {
        *porque = ultimo.value(QStringLiteral("why")).toString();
        if (porque->isEmpty()) *porque = T(Txt::db_sinRespuesta);
        return false;
    }
    if (ultimo.isEmpty()) {
        *porque = T(Txt::db_sinRespuesta);
        return false;
    }

    *fuera = ultimo;
    return true;
}

}  // namespace lemon
