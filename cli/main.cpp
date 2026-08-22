// `lemon`, el programa de consola.
//
// No toca el índice ni la configuración: se lo pide al Lemon que ya está
// corriendo, por una tubería con nombre. Si no hay ninguno, lo levanta y lo
// vuelve a intentar. Un solo núcleo, dos puertas.
//
// La ayuda y la comprobación de lo que se escribió se hacen aquí, sin hablar
// con nadie: escribir mal una orden tiene que decirlo al instante, corriendo
// Lemon o no.
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QProcess>
#include <QThread>
#include <QTextStream>

#include "lemon/Ajustes.h"
#include "lemon/Ordenes.h"
#include "lemon/Textos.h"

using namespace lemon;

namespace {

// Con cual se habla.
//
// `lemon test` **nunca** habla con el Lemon de quien lanza las pruebas: levanta
// uno propio, con su carpeta de datos y su tuberia, y lo mata al terminar. Una
// prueba puede borrar cosas, y las cosas de otro no se tocan.
bool& esUnaPrueba() {
    static bool suyo = false;
    return suyo;
}

QString laTuberia() {
    return esUnaPrueba() ? QStringLiteral("lemon-pruebas") : QStringLiteral("lemon");
}

// Donde vive el Lemon de mentira. Se borra al terminar.
QString carpetaDeLaPrueba() {
    return QDir(QDir::tempPath()).filePath(QStringLiteral("lemon-pruebas"));
}

QTextStream& salidaNormal() {
    static QTextStream s(stdout);
    return s;
}

QTextStream& salidaDeErrores() {
    static QTextStream s(stderr);
    return s;
}

// Dónde está lemon.exe: al lado de este programa, que es como los deja el
// instalador.
QString dondeEstaLemon() {
    // Este programa se llama `lemon.exe` igual que la ventana, y vive en su
    // propia carpeta justo debajo. Se mira arriba primero, y nunca a uno mismo.
    const QDir junto(QCoreApplication::applicationDirPath());
    const QString yo = QFileInfo(QCoreApplication::applicationFilePath())
                           .canonicalFilePath();

    const QStringList sitios = {
        junto.filePath(QStringLiteral("../lemon.exe")),
        junto.filePath(QStringLiteral("lemon.exe")),
    };
    for (const QString& s : sitios) {
        const QFileInfo info(s);
        if (!info.exists()) continue;
        if (info.canonicalFilePath() == yo) continue;
        return QDir::toNativeSeparators(info.canonicalFilePath());
    }
    return {};
}

// Levanta Lemon en segundo plano y espera a que abra la tubería.
bool levantarLemon() {
    const QString exe = dondeEstaLemon();
    if (exe.isEmpty()) return false;

    // --bandeja: se levanta esperando, sin abrir la ventana en la cara de
    // nadie. Quien quiera la ventana ya la pedirá con `lemon show`.
    //
    // Y si esto es una prueba, con su propia carpeta de datos: ese Lemon no ve
    // el índice, ni los favoritos, ni la configuración de nadie.
    QStringList conQue{QStringLiteral("--bandeja")};
    if (esUnaPrueba()) {
        QDir(carpetaDeLaPrueba()).removeRecursively();
        QDir().mkpath(carpetaDeLaPrueba());
        conQue << QStringLiteral("--pruebas") << carpetaDeLaPrueba();
    }
    if (!QProcess::startDetached(exe, conQue)) return false;

    QElapsedTimer reloj;
    reloj.start();
    while (reloj.elapsed() < 20000) {
        QLocalSocket sonda;
        sonda.connectToServer(laTuberia());
        if (sonda.waitForConnected(200)) {
            sonda.abort();
            return true;
        }
        QThread::msleep(150);
    }
    return false;
}

// Manda la orden y espera la respuesta.
bool preguntarALemon(const Peticion& orden, Respuesta* fuera) {
    // Casi todo se contesta en un suspiro. Solo ejecutar un comando puede
    // tardar de verdad, y ahí sí se espera lo que haga falta.
    // Una suite de pruebas de interfaz tarda lo que tarde, igual que un comando
    // largo: cada `wait` puede llegar a su tope de cinco segundos.
    const bool puedeTardar = orden.nombre == QLatin1String("run")
                             || orden.nombre == QLatin1String("test");
    const int espera = puedeTardar ? 10 * 60 * 1000 : 30 * 1000;

    QLocalSocket tuberia;
    tuberia.connectToServer(laTuberia());
    if (!tuberia.waitForConnected(1500)) return false;

    tuberia.write(QJsonDocument(orden.aJson()).toJson(QJsonDocument::Compact));
    tuberia.write("\n");
    if (!tuberia.waitForBytesWritten(5000)) return false;

    QByteArray entrada;
    // Diez minutos: hay órdenes que tardan, como ejecutar un comando largo.
    while (!entrada.contains('\n')) {
        if (!tuberia.waitForReadyRead(10 * 60 * 1000)) return false;
        entrada += tuberia.readAll();
    }

    const int corte = entrada.indexOf('\n');
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(entrada.left(corte), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return false;

    if (fuera) *fuera = Respuesta::desdeJson(doc.object());
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("lemon"));
    app.setApplicationVersion(QStringLiteral(LEMON_VERSION));

    // El idioma con el que se contesta.
    //
    // Lo que se escribe -las ordenes, las banderas, las claves de `--json`- va
    // siempre en ingles y no cambia nunca: es contrato. Lo que se lee con los
    // ojos, si, y tiene que ser el mismo idioma que el de la ventana. Se mira
    // la preferencia, que es lo unico que se le pide a la configuracion.
    {
        Ajustes suyos;
        suyos.cargar();
        Textos::establecerIdioma(suyos.texto(QStringLiteral("ui.language")));
    }

    QStringList argumentos = app.arguments();
    if (!argumentos.isEmpty()) argumentos.removeFirst();

    // ── la ayuda, sin hablar con nadie ──────────────────────────────────
    const bool pideAyuda = argumentos.contains(QStringLiteral("--help"))
                           || argumentos.contains(QStringLiteral("-h"))
                           || argumentos.contains(QStringLiteral("/?"));
    if (pideAyuda) {
        argumentos.removeAll(QStringLiteral("--help"));
        argumentos.removeAll(QStringLiteral("-h"));
        argumentos.removeAll(QStringLiteral("/?"));
        salidaNormal() << (argumentos.isEmpty() ? ayudaGeneral()
                                                : ayudaDe(argumentos.first()));
        salidaNormal().flush();
        return salida::bien;
    }

    // `lemon help --json`: el catalogo entero, sin hablar con nadie.
    //
    // De aqui sale la pagina de la consola de la wiki, y por eso no puede
    // quedarse vieja: una orden nueva aparece en la documentacion sin que nadie
    // toque la documentacion.
    if (!argumentos.isEmpty()
        && (argumentos.first() == QLatin1String("help")
            || argumentos.first() == QLatin1String("ayuda"))) {
        if (argumentos.contains(QStringLiteral("--json"))) {
            QJsonObject todo;
            todo.insert(QStringLiteral("version"), QStringLiteral(LEMON_VERSION));
            todo.insert(QStringLiteral("commands"), catalogoEnJson());
            todo.insert(QStringLiteral("exitCodes"), codigosDeSalida());
            salidaNormal() << QString::fromUtf8(
                QJsonDocument(todo).toJson(QJsonDocument::Indented));
        } else {
            salidaNormal() << (argumentos.size() > 1 ? ayudaDe(argumentos.at(1))
                                                     : ayudaGeneral());
        }
        salidaNormal().flush();
        return salida::bien;
    }

    if (argumentos.contains(QStringLiteral("--version"))) {
        salidaNormal() << QStringLiteral("Lemon %1\n").arg(QStringLiteral(LEMON_VERSION));
        salidaNormal().flush();
        return salida::bien;
    }

    // `lemon` a secas abre la ventana.
    if (argumentos.isEmpty()) argumentos.append(QStringLiteral("show"));

    // Probar la interfaz habla siempre con un Lemon de mentira.
    esUnaPrueba() = argumentos.first() == QLatin1String("test")
                    || argumentos.first() == QLatin1String("prueba")
                    || argumentos.first() == QLatin1String("ui");

    Peticion orden;
    QString error;
    if (!analizarOrden(argumentos, &orden, &error)) {
        salidaDeErrores() << error << QLatin1Char('\n');
        salidaDeErrores().flush();
        return salida::malEscrito;
    }

    const bool enJson = orden.tiene(QStringLiteral("json"));

    // Hay órdenes que no tiene sentido que levanten a Lemon: cerrarlo o
    // esconderlo cuando no está abierto ya está hecho.
    const bool valeLevantarlo = orden.nombre != QLatin1String("quit")
                                && orden.nombre != QLatin1String("hide");

    // ── se pregunta, y si no hay nadie se levanta a Lemon ────────────────
    Respuesta respuesta;
    if (!preguntarALemon(orden, &respuesta)) {
        if (!valeLevantarlo) {
            const QString ya = orden.nombre == QLatin1String("quit")
                                   ? T(Txt::cli_noEstaba)
                                   : T(Txt::cli_yaEscondido);
            salidaNormal() << ya << QLatin1Char('\n');
            salidaNormal().flush();
            return salida::bien;
        }
        if (!levantarLemon() || !preguntarALemon(orden, &respuesta)) {
            const QString queja =
                T(Txt::cli_sinLemon);
            if (enJson) {
                QJsonObject o;
                o.insert(QStringLiteral("code"), salida::sinLemon);
                o.insert(QStringLiteral("text"), queja);
                salidaDeErrores()
                    << QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact))
                    << QLatin1Char('\n');
            } else {
                salidaDeErrores() << queja << QLatin1Char('\n');
            }
            salidaDeErrores().flush();
            return salida::sinLemon;
        }
    }

    if (enJson) {
        salidaNormal() << QString::fromUtf8(
                              QJsonDocument(respuesta.aJson()).toJson(QJsonDocument::Compact))
                       << QLatin1Char('\n');
    } else if (!respuesta.texto.isEmpty()) {
        // Lo que va mal se cuenta por el canal de errores, para que un script
        // pueda separarlo de la respuesta.
        (respuesta.bien() ? salidaNormal() : salidaDeErrores())
            << respuesta.texto << QLatin1Char('\n');
    }

    salidaNormal().flush();
    salidaDeErrores().flush();

    // El Lemon de mentira se va con su carpeta. `ui` no lo cierra: sirve para
    // dar pasos sueltos uno detrás de otro y depurar un caso que falla.
    if (esUnaPrueba() && orden.nombre != QLatin1String("ui")) {
        Peticion cerrar;
        cerrar.nombre = QStringLiteral("quit");
        preguntarALemon(cerrar, nullptr);
    }
    return respuesta.codigo;
}
