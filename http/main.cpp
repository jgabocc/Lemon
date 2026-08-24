// `lemon-http.exe` — el único proceso de Lemon que sale a la red.
//
// **Y esa es toda la excepción a la octava regla.** Lemon no habla con internet;
// habla esta petición, que la escribiste tú, cuando tú la disparas. La regla está
// enmendada por su nombre en `Lemon.md` §0 y la prueba que la vigila
// —`PruebaSinInternet`— tiene esta carpeta escrita en una línea: añadir una
// segunda salida obliga a venir a tocarla.
//
// Vive aparte por dos razones, y las dos son de las que no se negocian:
//
// - **La tercera regla.** Una respuesta de cuatrocientos megas o un servidor que
//   no contesta no pueden congelar la ventana ni hincharle la memoria.
// - **Y la credencial.** Se resuelve aquí, se usa aquí, y **no sale de aquí**:
//   no aparece en la salida, ni en el registro, ni en el archivo de la
//   respuesta.
//
// La respuesta va **a un archivo temporal**, no por la salida: una de
// cuatrocientos megas por una tubería es la misma congelación con otro nombre.
// Por la salida va solo lo que se puede leer de un vistazo.
//
// Lo que entra, una línea de JSON:
//     {"do":"send","verb":"GET","url":"https://…","headers":{…},"body":"…",
//      "cred":"nuestra-api","timeout":30}
//     {"do":"cancel"}
//
// Lo que sale:
//     {"ready":true}
//     {"done":true,"code":200,"ms":312,"bytes":10240,"file":"C:\\…",
//      "headers":{…}}
//     {"failed":true,"why":"…"}
//     {"cancelled":true}
//
// ── EN ──────────────────────────────────────────────────────────────────────
// `lemon-http.exe` — the only Lemon process that goes out to the network.
//
// **And that is the whole exception to rule eight.** Lemon does not talk to the
// internet; this request does, the one you wrote, when you fire it.
//
// It lives apart for two reasons, both of them non-negotiable: the third rule —a
// four-hundred-megabyte response cannot freeze the window— and the credential,
// which is resolved here, used here, and **does not leave here**.
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QThread>
#include <QTimer>
#include <QUrl>

#include <atomic>
#include <cstdio>
#include <iostream>
#include <mutex>
#include <string>

#include "lemon/Credenciales.h"

namespace {

std::mutex laBoca;

void decir(const QJsonObject& que) {
    const QByteArray linea =
        QJsonDocument(que).toJson(QJsonDocument::Compact) + '\n';
    std::lock_guard<std::mutex> cerrado(laBoca);
    std::fwrite(linea.constData(), 1, size_t(linea.size()), stdout);
    std::fflush(stdout);
}

std::atomic<bool> hayQueParar{false};

// Dónde se deja la respuesta. Un archivo por petición, en el temporal.
QString dondeVaLaRespuesta() {
    static int cuantas = 0;
    return QDir(QDir::tempPath())
        .filePath(QStringLiteral("lemon-respuesta-%1-%2.dat")
                      .arg(QCoreApplication::applicationPid())
                      .arg(++cuantas));
}

}  // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);

    std::string primera;
    if (!std::getline(std::cin, primera)) return 0;

    const QJsonObject orden =
        QJsonDocument::fromJson(QByteArray::fromStdString(primera)).object();
    if (orden.value(QStringLiteral("do")).toString() != QLatin1String("send")) {
        decir({{QStringLiteral("failed"), true},
               {QStringLiteral("why"), QStringLiteral("se esperaba «send»")}});
        return 2;
    }

    const QString verbo = orden.value(QStringLiteral("verb")).toString().toUpper();
    const QUrl direccion(orden.value(QStringLiteral("url")).toString());
    if (!direccion.isValid() || direccion.scheme().isEmpty()) {
        decir({{QStringLiteral("failed"), true},
               {QStringLiteral("why"), QStringLiteral("la dirección no vale")}});
        return 3;
    }

    decir({{QStringLiteral("ready"), true}});

    QNetworkRequest peticion(direccion);
    const QJsonObject cabeceras = orden.value(QStringLiteral("headers")).toObject();
    for (auto it = cabeceras.constBegin(); it != cabeceras.constEnd(); ++it)
        peticion.setRawHeader(it.key().toUtf8(), it.value().toString().toUtf8());

    // La credencial, **resuelta aquí y solo aquí**.
    //
    // Se pone en la cabecera y no se vuelve a nombrar: no sale por la salida, no
    // va al archivo de la respuesta y no se apunta en ningún sitio. Quien mire
    // este proceso desde fuera ve el nombre de la credencial, nunca su valor.
    const QString cual = orden.value(QStringLiteral("cred")).toString();
    if (!cual.isEmpty()) {
        const QString valor = lemon::Credenciales::leer(cual);
        if (valor.isEmpty()) {
            decir({{QStringLiteral("failed"), true},
                   {QStringLiteral("why"),
                    QStringLiteral("no hay ninguna credencial que se llame «%1»")
                        .arg(cual)}});
            return 4;
        }
        // Si ya venía una cabecera de autorización puesta a mano, manda la de la
        // credencial: es la que no está escrita en ningún archivo.
        //
        // Con esquema —`Bearer`— para los JWT, que es como lo pide prácticamente
        // todo. **El esquema viaja; el token no**: lo que entra por la tubería
        // es el nombre de la credencial y la palabra `Bearer`, y el valor se
        // pega aquí.
        const QString esquema =
            orden.value(QStringLiteral("credScheme")).toString().trimmed();
        peticion.setRawHeader("Authorization",
                              esquema.isEmpty()
                                  ? valor.toUtf8()
                                  : (esquema + QLatin1Char(' ') + valor).toUtf8());
    }

    const QByteArray cuerpo =
        orden.value(QStringLiteral("body")).toString().toUtf8();

    QNetworkAccessManager red;
    // **Sin caché y sin cookies.** Una respuesta guardada en disco por Qt sería
    // exactamente lo que la regla 6 no permite, y una cookie es estado que nadie
    // pidió y que viaja a la siguiente petición.
    red.setCookieJar(nullptr);

    QNetworkReply* respuesta = nullptr;
    if (verbo == QLatin1String("GET")) {
        respuesta = red.get(peticion);
    } else if (verbo == QLatin1String("HEAD")) {
        respuesta = red.head(peticion);
    } else if (verbo == QLatin1String("POST")) {
        respuesta = red.post(peticion, cuerpo);
    } else if (verbo == QLatin1String("PUT")) {
        respuesta = red.put(peticion, cuerpo);
    } else if (verbo == QLatin1String("DELETE")) {
        respuesta = red.deleteResource(peticion);
    } else {
        respuesta = red.sendCustomRequest(peticion, verbo.toUtf8(), cuerpo);
    }
    if (!respuesta) {
        decir({{QStringLiteral("failed"), true},
               {QStringLiteral("why"), QStringLiteral("no se pudo mandar")}});
        return 5;
    }

    // Quien escucha por si mandan cortar. Escape corta una petición igual que
    // corta un comando.
    QThread* oido = QThread::create([respuesta] {
        std::string linea;
        while (std::getline(std::cin, linea)) {
            const QJsonObject o =
                QJsonDocument::fromJson(QByteArray::fromStdString(linea)).object();
            if (o.value(QStringLiteral("do")).toString() == QLatin1String("cancel")) {
                hayQueParar.store(true, std::memory_order_relaxed);
                return;
            }
        }
    });
    oido->start();

    const QString archivo = dondeVaLaRespuesta();
    QFile fuera(archivo);
    if (!fuera.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        decir({{QStringLiteral("failed"), true},
               {QStringLiteral("why"), QStringLiteral("no se pudo escribir %1")
                                           .arg(archivo)}});
        return 6;
    }

    QElapsedTimer reloj;
    reloj.start();

    QEventLoop espera;
    qint64 cuantos = 0;

    // Se escribe **a medida que llega**, no al final: una respuesta de
    // cuatrocientos megas en memoria es la misma congelación con otro nombre.
    QObject::connect(respuesta, &QNetworkReply::readyRead, &espera, [&] {
        const QByteArray trozo = respuesta->readAll();
        fuera.write(trozo);
        cuantos += trozo.size();
    });
    QObject::connect(respuesta, &QNetworkReply::finished, &espera,
                     &QEventLoop::quit);

    // Un reloj para mirar si mandaron cortar, y el tope de espera.
    const int tope = orden.value(QStringLiteral("timeout")).toInt(30);
    QTimer mirando;
    mirando.setInterval(100);
    QObject::connect(&mirando, &QTimer::timeout, &espera, [&] {
        if (hayQueParar.load(std::memory_order_relaxed)) {
            respuesta->abort();
            return;
        }
        if (tope > 0 && reloj.elapsed() > qint64(tope) * 1000) respuesta->abort();
    });
    mirando.start();

    espera.exec();
    mirando.stop();

    const QByteArray ultimo = respuesta->readAll();
    fuera.write(ultimo);
    cuantos += ultimo.size();
    fuera.close();

    const bool cortada = hayQueParar.load(std::memory_order_relaxed);
    const int codigo =
        respuesta->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QNetworkReply::NetworkError fallo = respuesta->error();
    const QString porque = respuesta->errorString();

    QJsonObject cabecerasQueVuelven;
    for (const auto& par : respuesta->rawHeaderPairs())
        cabecerasQueVuelven.insert(QString::fromUtf8(par.first),
                                   QString::fromUtf8(par.second));

    respuesta->deleteLater();

    if (cortada) {
        QFile::remove(archivo);
        decir({{QStringLiteral("cancelled"), true},
               {QStringLiteral("ms"), reloj.elapsed()}});
    } else if (fallo != QNetworkReply::NoError && codigo == 0) {
        QFile::remove(archivo);
        decir({{QStringLiteral("failed"), true},
               {QStringLiteral("why"), porque},
               {QStringLiteral("ms"), reloj.elapsed()}});
    } else {
        decir({{QStringLiteral("done"), true},
               {QStringLiteral("code"), codigo},
               {QStringLiteral("ms"), reloj.elapsed()},
               {QStringLiteral("bytes"), double(cuantos)},
               {QStringLiteral("file"), QDir::toNativeSeparators(archivo)},
               {QStringLiteral("headers"), cabecerasQueVuelven}});
    }

    oido->requestInterruption();
    oido->quit();
    oido->wait(200);
    return 0;
}
