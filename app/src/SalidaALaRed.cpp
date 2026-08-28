#include "SalidaALaRed.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>

#include "lemon/Textos.h"
#include "lemon/plataforma/IntegracionWindows.h"

namespace lemon {
namespace {

// Lo que volvió, además de en el archivo, **dentro de la contestación**.
//
// El proceso que sale deja el cuerpo en disco a propósito: una respuesta de
// cuatrocientos megas no puede pasar por la memoria de la ventana. Pero quien
// encadena dos llamadas —el token de la primera en la cabecera de la segunda—
// necesita **el valor**, y la ruta de un archivo no es un valor.
//
// Así que lo que cabe viene también aquí: `json` si lo que volvió es JSON, y
// `body` con el texto tal cual siempre. Lo que pasa del tope se queda solo en
// el archivo, que es exactamente el caso en el que meterlo en memoria era el
// problema. Quien encadena trabaja con respuestas de kilobytes; quien se baja
// un volcado de cuatrocientos megas no lo hace para sacarle un campo.
constexpr qint64 kLoQueCabeDeVuelta = 1024 * 1024;

void anadirLoQueVolvio(QJsonObject* dice) {
    const QString ruta = dice->value(QStringLiteral("file")).toString();
    if (ruta.isEmpty()) return;

    QFile f(ruta);
    if (!f.open(QIODevice::ReadOnly)) return;
    if (f.size() > kLoQueCabeDeVuelta) return;
    const QByteArray crudo = f.readAll();
    f.close();

    QJsonParseError problema{};
    const QJsonDocument doc = QJsonDocument::fromJson(crudo, &problema);
    if (problema.error == QJsonParseError::NoError && !doc.isNull())
        dice->insert(QStringLiteral("json"),
                     doc.isArray() ? QJsonValue(doc.array())
                                   : QJsonValue(doc.object()));
    dice->insert(QStringLiteral("body"), QString::fromUtf8(crudo));
}

}  // namespace

QString SalidaALaRed::rutaDelProceso() {
    const QByteArray impuesta = qgetenv("LEMON_HTTP");
    if (!impuesta.isEmpty()) return QString::fromLocal8Bit(impuesta);

    const QString nombre = QStringLiteral("lemon-http.exe");
    const QDir junto(QCoreApplication::applicationDirPath());
    for (const QString& donde : {junto.filePath(nombre),
                                 junto.filePath(QStringLiteral("../") + nombre)})
        if (QFileInfo::exists(donde)) return QDir::cleanPath(donde);
    return {};
}

bool SalidaALaRed::hayProceso() { return !rutaDelProceso().isEmpty(); }

bool SalidaALaRed::disparar(const QJsonObject& que, QJsonObject* fuera,
                            QString* porque,
                            const std::function<bool()>& hayQueCortar) {
    const QString exe = rutaDelProceso();
    if (exe.isEmpty()) {
        *porque = T(Txt::api_sinProceso);
        return false;
    }

    QProcess p;
    integracion::queNoSalgaConsola(&p);
    p.start(exe, {});
    if (!p.waitForStarted(10000)) {
        *porque = T(Txt::api_sinProceso);
        return false;
    }

    QJsonObject orden = que;
    orden.insert(QStringLiteral("do"), QStringLiteral("send"));
    p.write(QJsonDocument(orden).toJson(QJsonDocument::Compact) + "\n");

    // El tope lo lleva el otro lado; aquí se espera un poco más, para que sea él
    // quien decida y no una carrera entre dos relojes.
    const int tope = que.value(QStringLiteral("timeout")).toInt(30);
    const qint64 esperaMs = qint64(tope + 10) * 1000;

    QElapsedTimer reloj;
    reloj.start();
    bool seCorto = false;
    while (p.state() != QProcess::NotRunning && reloj.elapsed() < esperaMs) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);

        // Escape suelta la descarga **al otro lado**, no solo deja de escuchar:
        // una respuesta de cuatrocientos megas que sigue bajando despues de
        // cortarla se sigue comiendo la red y el disco.
        if (!seCorto && hayQueCortar && hayQueCortar()) {
            p.write("{\"do\":\"cancel\"}\n");
            seCorto = true;
            reloj.restart();
            continue;
        }
        // Y si no atiende, se le corta la luz: un proceso que no contesta no
        // puede quedarse ahi para siempre.
        if (seCorto && reloj.elapsed() > 3000) break;
    }

    if (p.state() != QProcess::NotRunning) {
        p.kill();
        p.waitForFinished(2000);
        *porque = seCorto ? T(Txt::api_cortada) : T(Txt::api_seAgoto);
        return false;
    }

    QJsonObject ultimo;
    for (const QByteArray& l : p.readAllStandardOutput().split('\n')) {
        if (l.trimmed().isEmpty()) continue;
        const QJsonObject o = QJsonDocument::fromJson(l).object();
        if (o.contains(QStringLiteral("ready"))) continue;
        ultimo = o;
    }

    if (ultimo.value(QStringLiteral("done")).toBool()) {
        anadirLoQueVolvio(&ultimo);
        *fuera = ultimo;
        return true;
    }
    if (ultimo.value(QStringLiteral("cancelled")).toBool()) {
        *porque = T(Txt::api_cortada);
        return false;
    }
    *porque = ultimo.value(QStringLiteral("why")).toString();
    if (porque->isEmpty()) *porque = T(Txt::api_sinRespuesta);
    return false;
}

}  // namespace lemon
