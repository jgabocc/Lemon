// Las peticiones a APIs: el formato, la credencial, y el proceso que sale.
//
// La pregunta de siempre: *¿esta prueba fallaría si la función no funcionara?*
//
// Lo que hay que comprobar aquí no es que un `GET` traiga algo. Es que
// **la credencial no sale de donde tiene que estar**: ni por la salida del
// proceso, ni en el archivo de la respuesta, ni en ningún sitio que alguien
// pueda leer después. Un cliente HTTP que funcione y filtre el token es peor que
// no tener cliente.
//
// El servidor es de verdad y está aquí al lado —en `127.0.0.1`—: no es internet,
// y así la prueba corre igual con el tráfico saliente cortado. Lo que se prueba
// es el proceso de Lemon, no la red de nadie.
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTcpServer>
#include <QTcpSocket>
#include <QtTest>

#include "Permisos.h"
#include "lemon/Credenciales.h"
#include "lemon/Peticiones.h"
#include "prueba.h"

using namespace lemon;

namespace {

// Un servidor de mentira que contesta de verdad.
//
// Habla el HTTP justo que hace falta: lee la petición, se queda con lo que llegó
// —para poder comprobar qué cabeceras se mandaron— y contesta lo que se le diga.
class ServidorDeMentira : public QTcpServer {
public:
    QByteArray loQueLlego;
    QByteArray loQueContesta = "hola";
    int codigo = 200;

    void incomingConnection(qintptr cual) override {
        auto* s = new QTcpSocket(this);
        s->setSocketDescriptor(cual);
        connect(s, &QTcpSocket::readyRead, this, [this, s] {
            loQueLlego += s->readAll();
            if (!loQueLlego.contains("\r\n\r\n")) return;

            const QByteArray cabeza =
                "HTTP/1.1 " + QByteArray::number(codigo) + " OK\r\n"
                "Content-Type: text/plain\r\n"
                "Content-Length: " + QByteArray::number(loQueContesta.size())
                + "\r\nConnection: close\r\n\r\n";
            s->write(cabeza);
            s->write(loQueContesta);
            s->flush();
            s->disconnectFromHost();
        });
    }
};

QString dondeEstaElProceso() {
    const QDir junto(QCoreApplication::applicationDirPath());
    for (const QString& d : {QStringLiteral("lemon-http.exe"),
                             QStringLiteral("../lemon-http.exe")}) {
        const QString ruta = junto.filePath(d);
        if (QFileInfo::exists(ruta)) return QDir::cleanPath(ruta);
    }
    return {};
}

}  // namespace

class PruebaApi : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        m_proceso = dondeEstaElProceso();
        QVERIFY2(m_servidor.listen(QHostAddress::LocalHost, 0),
                 qPrintable(m_servidor.errorString()));
        m_donde = QStringLiteral("http://127.0.0.1:%1/algo")
                      .arg(m_servidor.serverPort());
    }

    // ── el formato ──────────────────────────────────────────────────────────

    // Se lee un `.lemonapi` con la forma de un `.http`, que es lo que hace que
    // cualquier editor lo coloree sin saber nada de Lemon.
    void seLeeUnaPeticionEscritaAMano() {
        const QString texto = QStringLiteral(
            "# crear cliente\n"
            "POST {{base}}/clientes\n"
            "Content-Type: application/json\n"
            "@cred: nuestra-api\n"
            "@headers: json, auth\n"
            "\n"
            "{\"nombre\": \"Ana\"}\n");

        QString porque;
        const Peticion_API suya = Peticiones::leerTexto(texto, &porque);
        QVERIFY2(suya.vale(), qPrintable(porque));
        QCOMPARE(suya.nombre, QStringLiteral("crear cliente"));
        QCOMPARE(suya.verbo, QStringLiteral("POST"));
        QCOMPARE(suya.direccion, QStringLiteral("{{base}}/clientes"));
        QCOMPARE(suya.cabeceras.value(QStringLiteral("Content-Type")),
                 QStringLiteral("application/json"));
        QCOMPARE(suya.credencial, QStringLiteral("nuestra-api"));
        QCOMPARE(suya.juegosDeCabeceras.size(), 2);
        QVERIFY(suya.cuerpo.contains(QStringLiteral("Ana")));

        // Y un `POST` es de los que hay que enseñar antes de disparar. La barra
        // entrena a pulsar Enter sin mirar: excelente para buscar, peligroso
        // para `DELETE`.
        QVERIFY(suya.esDeLasQuePreguntan());
    }

    void unGetSeDisparaDirecto() {
        const Peticion_API suya =
            Peticiones::leerTexto(QStringLiteral("GET https://ejemplo/algo\n"));
        QVERIFY(suya.vale());
        QVERIFY2(!suya.esDeLasQuePreguntan(),
                 "un GET no tiene por que pedir permiso: no cambia nada");
    }

    void elEntornoRellenaLasVariables() {
        Entorno donde;
        donde.nombre = QStringLiteral("staging");
        donde.base = QStringLiteral("https://api.pruebas");
        donde.variables.insert(QStringLiteral("cliente"), QStringLiteral("42"));

        QCOMPARE(Peticiones::conElEntorno(
                     QStringLiteral("{{base}}/clientes/{{cliente}}"), donde),
                 QStringLiteral("https://api.pruebas/clientes/42"));
    }

    // **La marca de producción es un interruptor, no el nombre.**
    //
    // Así funciona igual con un entorno llamado `prod`, `prd` o `canary`. Mirar
    // el nombre sería adivinar, y adivinar mal aquí significa disparar un
    // `DELETE` contra donde están los clientes.
    void produccionEsUnInterruptorYNoUnNombre() {
        Entorno raro;
        raro.nombre = QStringLiteral("canary");
        raro.esProduccion = true;
        QVERIFY(raro.esProduccion);

        Entorno enganoso;
        enganoso.nombre = QStringLiteral("production-pruebas");
        QVERIFY(!enganoso.esProduccion);
    }

    // ── la credencial ───────────────────────────────────────────────────────

    void elNombreDeUnaCredencialSoloAdmiteAscii() {
        QVERIFY(Credenciales::nombreVale(QStringLiteral("nuestra_api")));
        QVERIFY(Credenciales::nombreVale(QStringLiteral("api-2")));
        // Un agente de integración en Linux no acepta variables con tildes, y
        // una credencial que funciona aquí y no allí es peor que ninguna.
        QVERIFY(!Credenciales::nombreVale(QString::fromUtf8("api-españa")));
        QVERIFY(!Credenciales::nombreVale(QStringLiteral("con espacio")));
        QVERIFY(!Credenciales::nombreVale(QString()));
    }

    void seGuardaYSeLeeDelAlmacenDeVerdad() {
        const QString nombre = QStringLiteral("lemon-prueba-cred");
        QVERIFY(Credenciales::guardar(nombre, QStringLiteral("Bearer secreto-1234")));
        QCOMPARE(Credenciales::leer(nombre), QStringLiteral("Bearer secreto-1234"));
        QVERIFY(Credenciales::nombres().contains(nombre));
        QVERIFY(Credenciales::borrar(nombre));
        QVERIFY(Credenciales::leer(nombre).isEmpty());
    }

    // La variable de entorno es para cuentas de servicio, y **solo si el almacén
    // no tiene nada**: una variable mal puesta no puede pisar la credencial
    // buena de un equipo de verdad.
    void elAlmacenMandaSobreLaVariable() {
        const QString nombre = QStringLiteral("lemon-prueba-orden");
        qputenv(Credenciales::comoVariable(nombre).toLocal8Bit(), "de-la-variable");

        QCOMPARE(Credenciales::leer(nombre), QStringLiteral("de-la-variable"));

        QVERIFY(Credenciales::guardar(nombre, QStringLiteral("del-almacen")));
        QCOMPARE(Credenciales::leer(nombre), QStringLiteral("del-almacen"));

        Credenciales::borrar(nombre);
        qunsetenv(Credenciales::comoVariable(nombre).toLocal8Bit());
    }

    // ── a dónde puede ir una macro ──────────────────────────────────────────
    //
    // **`net` sin lista de dominios no llega a ninguna parte.** Un permiso de
    // red sin decir a dónde es un permiso para ir a cualquier sitio, y eso es
    // justo lo que la octava regla no permite.
    void netSinListaNoLlegaANingunSitio() {
        const LoQuePide pide =
            loQuePideLaMacro(QStringLiteral("-- requires: net\nreturn 1"));
        QVERIFY(pide.vale());
        QVERIFY(pide.permisos.contains(Permiso::Red));
        QVERIFY(pide.dominios.isEmpty());
        QVERIFY2(!pide.alcanzaA(QStringLiteral("api.ejemplo.com")),
                 "net sin lista dejo pasar un dominio");
    }

    // Con lista, **solo a lo que esté en ella**.
    void conListaSoloVaALoDeclarado() {
        const LoQuePide pide = loQuePideLaMacro(QStringLiteral(
            "-- requires: read, net(ejemplo.com, api.otra.es)\nreturn 1"));
        QVERIFY2(pide.vale(),
                 qPrintable(pide.noSeReconocen.join(QStringLiteral(", "))));
        QVERIFY(pide.permisos.contains(Permiso::Red));
        QVERIFY(pide.permisos.contains(Permiso::Leer));
        QCOMPARE(pide.dominios.size(), 2);

        QVERIFY(pide.alcanzaA(QStringLiteral("ejemplo.com")));
        QVERIFY(pide.alcanzaA(QStringLiteral("api.ejemplo.com")));
        QVERIFY(pide.alcanzaA(QStringLiteral("api.otra.es")));

        // **El fallo clásico de las listas de dominios**: comparar por el final
        // a pelo dejaría pasar esto, y es un sitio distinto con otro dueño.
        QVERIFY2(!pide.alcanzaA(QStringLiteral("malejemplo.com")),
                 "dejo pasar un dominio que solo se parece por el final");
        QVERIFY(!pide.alcanzaA(QStringLiteral("otra.es")));
        QVERIFY(!pide.alcanzaA(QStringLiteral("cualquiera.com")));
    }

    // Y una macro que no declara `net` no llega ni con lista.
    void sinNetNoSeVaANingunSitio() {
        const LoQuePide pide =
            loQuePideLaMacro(QStringLiteral("-- requires: read\nreturn 1"));
        QVERIFY(!pide.alcanzaA(QStringLiteral("ejemplo.com")));
    }

    // ── el proceso que sale ─────────────────────────────────────────────────

    void unaPeticionDeVerdadVuelveConSuRespuesta() {
        if (m_proceso.isEmpty()) QSKIP("no esta lemon-http.exe");

        m_servidor.loQueLlego.clear();
        m_servidor.loQueContesta = "{\"ok\":true}";

        const QJsonObject r = disparar(QStringLiteral("GET"), QString());
        QVERIFY2(r.value(QStringLiteral("done")).toBool(),
                 qPrintable(QJsonDocument(r).toJson(QJsonDocument::Compact)));
        QCOMPARE(r.value(QStringLiteral("code")).toInt(), 200);

        // La respuesta va **a un archivo**, no por la salida: una de
        // cuatrocientos megas por una tubería es la misma congelación con otro
        // nombre.
        const QString archivo = r.value(QStringLiteral("file")).toString();
        QVERIFY(!archivo.isEmpty());
        QFile f(archivo);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("{\"ok\":true}"));
        f.close();
        QFile::remove(archivo);
    }

    // **El caso que importa de toda la fase.**
    //
    // La credencial se resuelve en el proceso, se usa en la cabecera, y **no
    // sale de ahí**: ni por la salida, ni en el archivo de la respuesta. Un
    // cliente que funcione y filtre el token es peor que no tener cliente.
    void laCredencialNoSaleDelProceso() {
        if (m_proceso.isEmpty()) QSKIP("no esta lemon-http.exe");

        static const QString kNombre = QStringLiteral("lemon-prueba-fuga");
        static const QString kValor =
            QStringLiteral("Bearer aguacate-relampago-9931");
        QVERIFY(Credenciales::guardar(kNombre, kValor));

        m_servidor.loQueLlego.clear();
        m_servidor.loQueContesta = "sin novedad";

        const QJsonObject r = disparar(QStringLiteral("GET"), kNombre);
        Credenciales::borrar(kNombre);

        QVERIFY2(r.value(QStringLiteral("done")).toBool(),
                 qPrintable(QJsonDocument(r).toJson(QJsonDocument::Compact)));

        // Llegó al servidor, que es para lo que está: si no llegara, lo de abajo
        // pasaría sin comprobar nada.
        QVERIFY2(m_servidor.loQueLlego.contains(kValor.toUtf8()),
                 "la credencial no llego al servidor: la prueba no prueba nada");

        // Y **no está en lo que el proceso contó**.
        const QString contado =
            QString::fromUtf8(QJsonDocument(r).toJson(QJsonDocument::Compact));
        QVERIFY2(!contado.contains(kValor), qPrintable(contado));
        QVERIFY2(!contado.contains(QStringLiteral("aguacate")), qPrintable(contado));

        // Ni en el archivo de la respuesta.
        const QString archivo = r.value(QStringLiteral("file")).toString();
        QFile f(archivo);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray dentro = f.readAll();
        f.close();
        QFile::remove(archivo);
        QVERIFY2(!dentro.contains("aguacate"), "la credencial acabo en la respuesta");
    }

    // Escape corta una petición igual que corta un comando.
    void sePuedeCortarAMitad() {
        if (m_proceso.isEmpty()) QSKIP("no esta lemon-http.exe");

        // Un servidor que no contesta: se acepta la conexión y no se dice nada.
        QTcpServer callado;
        QVERIFY(callado.listen(QHostAddress::LocalHost, 0));

        QProcess p;
        p.start(m_proceso, {});
        QVERIFY(p.waitForStarted(10000));

        QJsonObject orden;
        orden.insert(QStringLiteral("do"), QStringLiteral("send"));
        orden.insert(QStringLiteral("verb"), QStringLiteral("GET"));
        orden.insert(QStringLiteral("url"),
                     QStringLiteral("http://127.0.0.1:%1/lento")
                         .arg(callado.serverPort()));
        orden.insert(QStringLiteral("timeout"), 60);
        p.write(QJsonDocument(orden).toJson(QJsonDocument::Compact) + "\n");

        // Se le da un momento y se corta.
        QElapsedTimer reloj;
        reloj.start();
        while (reloj.elapsed() < 800)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);

        p.write("{\"do\":\"cancel\"}\n");

        QVERIFY2(p.waitForFinished(10000), "no se corto: se quedo esperando");
        const QString todo = QString::fromUtf8(p.readAllStandardOutput());
        QVERIFY2(todo.contains(QStringLiteral("cancelled")), qPrintable(todo));
    }

private:
    QJsonObject disparar(const QString& verbo, const QString& credencial) {
        QProcess p;
        p.start(m_proceso, {});
        if (!p.waitForStarted(10000)) return {};

        QJsonObject orden;
        orden.insert(QStringLiteral("do"), QStringLiteral("send"));
        orden.insert(QStringLiteral("verb"), verbo);
        orden.insert(QStringLiteral("url"), m_donde);
        if (!credencial.isEmpty())
            orden.insert(QStringLiteral("cred"), credencial);
        orden.insert(QStringLiteral("timeout"), 15);
        p.write(QJsonDocument(orden).toJson(QJsonDocument::Compact) + "\n");
        p.closeWriteChannel();

        // **Se espera dando vueltas al bucle de eventos**, no con
        // `waitForFinished`: el servidor de mentira vive en este mismo hilo y
        // contesta cuando le llega su turno. Bloqueando, nadie le contesta a
        // nadie y la peticion se agota sola.
        QElapsedTimer reloj;
        reloj.start();
        while (p.state() != QProcess::NotRunning && reloj.elapsed() < 20000)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        if (p.state() != QProcess::NotRunning) {
            p.kill();
            p.waitForFinished(2000);
            return {};
        }
        QJsonObject ultimo;
        for (const QByteArray& l : p.readAllStandardOutput().split('\n')) {
            if (l.trimmed().isEmpty()) continue;
            const QJsonObject o = QJsonDocument::fromJson(l).object();
            if (o.contains(QStringLiteral("ready"))) continue;
            ultimo = o;
        }
        return ultimo;
    }

    ServidorDeMentira m_servidor;
    QString m_donde;
    QString m_proceso;
};

LEMON_PRUEBA(PruebaApi);

#include "tst_api.moc"
