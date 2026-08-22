#include "ServidorOrdenes.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include "lemon/Textos.h"

namespace lemon {

namespace {

// Lo que se espera como mucho a que llegue una orden entera, y a que se vaya la
// respuesta. Con esto una consola colgada no deja a Lemon esperando.
constexpr int kEsperaMs = 5000;

}  // namespace

QString ServidorOrdenes::nombreDeLaTuberia() {
    // En modo de prueba, otra tubería.
    //
    // Si fuera la misma, `lemon test run` acabaría hablando con el Lemon de
    // quien lanza las pruebas —con su índice y sus favoritos— en vez de con el
    // de mentira, y una prueba puede borrar cosas.
    if (!qEnvironmentVariableIsEmpty("LEMON_DATA_DIR"))
        return QStringLiteral("lemon-pruebas");
    return QStringLiteral("lemon");
}

ServidorOrdenes::ServidorOrdenes(QObject* padre) : QObject(padre) {}

ServidorOrdenes::~ServidorOrdenes() {
    if (m_servidor) m_servidor->close();
}

bool ServidorOrdenes::escuchando() const {
    return m_servidor && m_servidor->isListening();
}

bool ServidorOrdenes::hayOtroLemon() {
    QLocalSocket sonda;
    sonda.connectToServer(nombreDeLaTuberia());
    const bool hay = sonda.waitForConnected(300);
    sonda.abort();
    return hay;
}

bool ServidorOrdenes::mandarAlQueManda(const Peticion& orden, Respuesta* fuera) {
    QLocalSocket tuberia;
    tuberia.connectToServer(nombreDeLaTuberia());
    if (!tuberia.waitForConnected(1500)) return false;

    tuberia.write(QJsonDocument(orden.aJson()).toJson(QJsonDocument::Compact));
    tuberia.write("\n");
    if (!tuberia.waitForBytesWritten(kEsperaMs)) return false;

    QByteArray entrada;
    while (!entrada.contains('\n')) {
        if (!tuberia.waitForReadyRead(kEsperaMs)) return false;
        entrada += tuberia.readAll();
    }

    QJsonParseError err{};
    const QJsonDocument doc =
        QJsonDocument::fromJson(entrada.left(entrada.indexOf('\n')), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return false;
    if (fuera) *fuera = Respuesta::desdeJson(doc.object());
    return true;
}

bool ServidorOrdenes::escuchar() {
    if (escuchando()) return true;

    // Si ya hay otro Lemon, no se le quita el sitio.
    if (hayOtroLemon()) return false;

    if (!m_servidor) {
        m_servidor = new QLocalServer(this);
        // Solo quien haya iniciado sesión en este equipo: ni otras cuentas ni
        // nadie desde fuera.
        m_servidor->setSocketOptions(QLocalServer::UserAccessOption);
        connect(m_servidor, &QLocalServer::newConnection, this,
                &ServidorOrdenes::alLlegarAlguien);
    }

    // Si quedó una tubería huérfana de un Lemon que se cerró mal, se retira.
    QLocalServer::removeServer(nombreDeLaTuberia());
    return m_servidor->listen(nombreDeLaTuberia());
}

void ServidorOrdenes::alLlegarAlguien() {
    while (QLocalSocket* quien = m_servidor->nextPendingConnection()) {
        // Se atiende de una en una y del tirón: las órdenes son cortas y no
        // compensa complicar esto con estados.
        QByteArray entrada;
        while (!entrada.contains('\n')) {
            if (!quien->waitForReadyRead(kEsperaMs)) break;
            entrada += quien->readAll();
        }

        Respuesta respuesta = Respuesta::error(
            T(Txt::orden_noSeEntiende), salida::malEscrito);

        const int corte = entrada.indexOf('\n');
        if (corte >= 0) {
            QJsonParseError err{};
            const QJsonDocument doc =
                QJsonDocument::fromJson(entrada.left(corte), &err);
            if (err.error == QJsonParseError::NoError && doc.isObject()) {
                const Peticion orden = Peticion::desdeJson(doc.object());
                respuesta = m_atendedor
                                ? m_atendedor(orden)
                                : Respuesta::error(T(Txt::orden_noListo),
                                                   salida::fallo);
            }
        }

        quien->write(QJsonDocument(respuesta.aJson()).toJson(QJsonDocument::Compact));
        quien->write("\n");
        quien->flush();
        quien->waitForBytesWritten(kEsperaMs);
        quien->disconnectFromServer();
        quien->deleteLater();
    }
}

}  // namespace lemon
