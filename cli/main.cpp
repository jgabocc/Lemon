// `lemon`, el programa de consola.
//
// No toca el Ã­ndice ni la configuraciÃ³n: se lo pide al Lemon que ya estÃ¡
// corriendo, por una tuberÃ­a con nombre. Si no hay ninguno, lo levanta y lo
// vuelve a intentar. Un solo nÃºcleo, dos puertas.
//
// La ayuda y la comprobaciÃ³n de lo que se escribiÃ³ se hacen aquÃ­, sin hablar
// con nadie: escribir mal una orden tiene que decirlo al instante, corriendo
// Lemon o no.
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QProcess>
#include <QThread>
#include <QTextStream>

#include "lemon/Ajustes.h"
#include "OrdenesDeApi.h"
#include "Banco.h"
#include "OrdenesDelBanco.h"
#include "OrdenesDeBase.h"
#include "SinVentana.h"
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
//
// **Una carpeta por archivo de casos.** Lo que deje un archivo -macros
// guardadas, favoritos, permisos concedidos, una ventana en un modo raro- no
// puede llegar al siguiente. Sin esto, un caso pasaba solo y fallaba detras de
// otro, y eso hace que un aislamiento roto se esconda.
QString& cualEsLaPrueba() {
    static QString suyo;
    return suyo;
}

QString carpetaDeLaPrueba() {
    const QString cual = cualEsLaPrueba();
    return QDir(QDir::tempPath())
        .filePath(cual.isEmpty() ? QStringLiteral("lemon-pruebas")
                                 : QStringLiteral("lemon-pruebas-") + cual);
}

QTextStream& salidaNormal() {
    static QTextStream s(stdout);
    return s;
}

QTextStream& salidaDeErrores() {
    static QTextStream s(stderr);
    return s;
}

// DÃ³nde estÃ¡ lemon.exe: al lado de este programa, que es como los deja el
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

// Levanta Lemon en segundo plano y espera a que abra la tuberÃ­a.
bool levantarLemon() {
    const QString exe = dondeEstaLemon();
    if (exe.isEmpty()) return false;

    // --bandeja: se levanta esperando, sin abrir la ventana en la cara de
    // nadie. Quien quiera la ventana ya la pedirÃ¡ con `lemon show`.
    //
    // Y si esto es una prueba, con su propia carpeta de datos: ese Lemon no ve
    // el Ã­ndice, ni los favoritos, ni la configuraciÃ³n de nadie.
    QStringList conQue{QStringLiteral("--bandeja")};
    if (esUnaPrueba()) {
        QDir(carpetaDeLaPrueba()).removeRecursively();
        QDir().mkpath(carpetaDeLaPrueba());
        conQue << QStringLiteral("--pruebas") << carpetaDeLaPrueba();

        // ── y en que monitor sale ───────────────────────────────
        //
        // Los casos inyectan clics y teclas en los widgets y no mueven el raton
        // del sistema, asi que se puede seguir trabajando mientras corren —y esa
        // es la promesa—. Pero la ventana de prueba **si** aparece, y aparece
        // donde diga la configuracion: si eso es encima de donde alguien esta
        // trabajando, un clic suyo se lleva el foco a mitad de un caso y la
        // suite oscila sin que nada este mal.
        //
        // Con `LEMON_MONITOR` puesto, sale en el que se diga. Se escribe en la
        // configuracion **de ese Lemon**, que acaba de crearse vacia: es el
        // mismo archivo y la misma clave que si se pusiera a mano, no un camino
        // aparte.
        const QByteArray enQueMonitor = qgetenv("LEMON_MONITOR");
        if (!enQueMonitor.isEmpty()) {
            QFile config(QDir(carpetaDeLaPrueba())
                             .filePath(QStringLiteral("config.json")));
            if (config.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                QJsonObject o;
                o.insert(QStringLiteral("monitor"),
                         QString::fromLocal8Bit(enQueMonitor).trimmed());
                config.write(QJsonDocument(o).toJson(QJsonDocument::Compact));
            }
        }
        // Y su propia rama de politica, en `HKCU`: escribir en `HKLM` pide
        // elevacion. Es la misma API y el mismo codigo; lo unico distinto es la
        // raiz, y asi un caso puede fijar una directiva de verdad.
        qputenv("LEMON_POLITICA",
                QStringLiteral("HKEY_CURRENT_USER\\Software\\Lemon-pruebas\\"
                               "Politica-%1")
                    .arg(cualEsLaPrueba().isEmpty() ? QStringLiteral("suelta")
                                                    : cualEsLaPrueba())
                    .toLocal8Bit());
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

// Espera a que el Lemon de prueba se muera de verdad.
//
// **Sin esto el aislamiento es de mentira.** `quit` se atiende en cola: el Lemon
// contesta y se muere despues, y la tuberia de pruebas tiene **un solo nombre**
// para todos. Si el siguiente arranca antes de que el anterior suelte la
// tuberia, la orden del archivo siguiente entra en el Lemon de antes -que ya
// tiene un `quit` esperando en su cola-, y a mitad de un paso el proceso entero
// se va.
//
// Se veia como una macro que acaba en cero milisegundos sin decir como. No era
// la macro: era `QCoreApplication::quit()`, que saca de golpe **todos** los
// bucles de eventos del hilo, incluido el que esperaba a la macro.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Waits for the test Lemon to actually die. Without this the isolation is a
// pretence: `quit` is queued and the test pipe has a single name for all of
// them, so the next file's order can land in the previous Lemon with a `quit`
// already waiting in its queue.
bool esperarAQueSeMuera(int topeMs = 10000) {
    QElapsedTimer reloj;
    reloj.start();
    while (reloj.elapsed() < topeMs) {
        QLocalSocket sonda;
        sonda.connectToServer(laTuberia());
        if (!sonda.waitForConnected(100)) return true;
        sonda.abort();
        QThread::msleep(50);
    }
    return false;
}

// Los archivos de casos que hay en una ruta, que puede ser uno solo.
QStringList archivosDeCasos(const QString& donde) {
    const QFileInfo info(donde);
    if (info.isFile()) return {QDir::toNativeSeparators(info.absoluteFilePath())};
    QStringList fuera;
    const QDir carpeta(donde);
    for (const QFileInfo& f : carpeta.entryInfoList({QStringLiteral("*.lemontest")},
                                                    QDir::Files, QDir::Name))
        fuera.append(QDir::toNativeSeparators(f.absoluteFilePath()));
    return fuera;
}

// Un nombre corto y unico para la carpeta de datos de un archivo.
QString apodoDe(const QString& archivo) {
    QString limpio;
    for (const QChar c : QFileInfo(archivo).completeBaseName())
        if (c.isLetterOrNumber()) limpio += c.toLower();
    return limpio.left(40);
}

// Manda la orden y espera la respuesta.
bool preguntarALemon(const Peticion& orden, Respuesta* fuera) {
    // Casi todo se contesta en un suspiro. Solo ejecutar un comando puede
    // tardar de verdad, y ahÃ­ sÃ­ se espera lo que haga falta.
    // Una suite de pruebas de interfaz tarda lo que tarde, igual que un comando
    // largo: cada `wait` puede llegar a su tope de cinco segundos.
    // Y el banco, que corre motores enteros: una vuelta completa son minutos.
    const bool puedeTardar = orden.nombre == QLatin1String("run")
                             || orden.nombre == QLatin1String("test")
                             || orden.nombre == QLatin1String("bench");
    const int espera = puedeTardar ? 10 * 60 * 1000 : 30 * 1000;

    QLocalSocket tuberia;
    tuberia.connectToServer(laTuberia());
    if (!tuberia.waitForConnected(1500)) return false;

    tuberia.write(QJsonDocument(orden.aJson()).toJson(QJsonDocument::Compact));
    tuberia.write("\n");
    if (!tuberia.waitForBytesWritten(5000)) return false;

    QByteArray entrada;
    // Diez minutos: hay Ã³rdenes que tardan, como ejecutar un comando largo.
    while (!entrada.contains('\n')) {
        // **Lo que se calcula arriba, usado.** Estaba puesto a mano en diez
        // minutos para todo, asi que una orden corta contra un Lemon ocupado
        // -rehaciendo el buscador mientras indexa, que cuesta segundos y corre
        // en su hilo- dejaba la consola quieta diez minutos sin decir nada.
        if (!tuberia.waitForReadyRead(espera)) return false;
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


// ── Lemon Pie desde la consola ──────────────────────────────────────────────
//
// Arranca `lemon-web`, le pasa el archivo, y devuelve **su** codigo de salida.
//
// ── por que el codigo se traduce y no se reenvia ────────────────────────────
//
// `lemon-web` usa cero, uno y dos: paso todo, fallo algo, no se pudo correr.
// Pero **en la consola el dos ya significa otra cosa** —«no se entendio lo que
// se pidio»— y en todas las demas ordenes. Reenviarlo tal cual haria que el
// mismo numero dijera dos cosas segun la orden, que es la forma mas segura de
// que un script acabe leyendolo mal.
//
// Asi que se traduce a los codigos que la consola ya tiene, **sin inventar uno
// nuevo** y sin perder la distincion que importa: un caso que falla y una
// maquina que no pudo correrlo son cosas distintas para quien lo recibe. Quien
// recibe lo segundo tiene que ir a mirar la maquina, no el caso.
//
// ── y por que no hay tope de tiempo aqui ────────────────────────────────────
//
// `waitForFinished(-1)` espera lo que haga falta, y esta bien: por debajo hay
// dos topes que si existen —el de la macro, treinta minutos, y el centinela que
// tumba el navegador tras cinco sin que nadie le hable—. Poner un tercero aqui
// solo anadiria una forma mas de cortar una corrida legitima por la mitad.
int correrUnCasoDePie(const Peticion& orden, bool enJson) {
    if (orden.argumentos.value(0) != QLatin1String("run")
        || orden.argumentos.value(1).isEmpty()) {
        salidaDeErrores() << T(Txt::cli_pieQueHacer) << QLatin1Char('\n');
        salidaDeErrores().flush();
        return salida::malEscrito;
    }

    // `lemon-web` esta junto al programa, y la consola instalada vive un piso
    // mas abajo, en `cli\`. Se miran los dos sitios: dar por sentado uno de los
    // dos rompe justo en la mitad de los casos.
    const QDir aqui(QCoreApplication::applicationDirPath());
    QString elProceso = aqui.filePath(QStringLiteral("lemon-web.exe"));
    if (!QFileInfo::exists(elProceso))
        elProceso = aqui.filePath(QStringLiteral("../lemon-web.exe"));
    if (!QFileInfo::exists(elProceso)) {
        salidaDeErrores() << T(Txt::cli_pieSinProceso) << QLatin1Char('\n');
        salidaDeErrores().flush();
        return salida::sinLemon;
    }

    QStringList args{QStringLiteral("--pie"), orden.argumentos.value(1)};
    const QString informe = orden.valor(QStringLiteral("report"));
    if (!informe.isEmpty()) args << QStringLiteral("--informe") << informe;
    const QString proyecto = orden.valor(QStringLiteral("project"));
    if (!proyecto.isEmpty()) args << QStringLiteral("--proyecto") << proyecto;
    const QString entorno = orden.valor(QStringLiteral("env"));
    if (!entorno.isEmpty()) args << QStringLiteral("--entorno") << entorno;
    if (orden.tiene(QStringLiteral("headless"))) args << QStringLiteral("--sin-ventana");

    QProcess web;
    web.setProgram(QDir::cleanPath(elProceso));
    web.setArguments(args);
    // Lo que diga sale por donde salen las cosas de la consola. Recogerlo para
    // volver a escribirlo solo serviria para perder el orden entre lo normal y
    // lo de errores.
    web.setProcessChannelMode(enJson ? QProcess::MergedChannels
                                     : QProcess::ForwardedChannels);
    web.start();
    if (!web.waitForStarted(10000)) {
        salidaDeErrores() << T(Txt::cli_pieSinProceso) << QLatin1Char('\n');
        salidaDeErrores().flush();
        return salida::sinLemon;
    }
    web.waitForFinished(-1);

    if (enJson) {
        QJsonObject o;
        o.insert(QStringLiteral("ok"), web.exitCode() == 0);
        o.insert(QStringLiteral("exit"), web.exitCode());
        if (!informe.isEmpty()) o.insert(QStringLiteral("report"), informe);
        o.insert(QStringLiteral("said"),
                 QString::fromLocal8Bit(web.readAll()).trimmed());
        salidaNormal() << QString::fromUtf8(
                              QJsonDocument(o).toJson(QJsonDocument::Compact))
                       << QLatin1Char('\n');
        salidaNormal().flush();
    }
    switch (web.exitCode()) {
        case 0: return salida::bien;      // todos los casos pasaron
        case 1: return salida::fallo;     // corrio, y algun caso fallo
        default: return salida::sinLemon; // ni siquiera se pudo correr
    }
}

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

    // â”€â”€ la ayuda, sin hablar con nadie â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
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

    // ── lemon pie ───────────────────────────────────────────────────────────
    //
    // Aqui arriba, antes de nada, y por una razon de fondo: **es lo unico que
    // no tiene sentido que levante la ventana**. Lo que se lanza desde el
    // planificador de tareas de la empresa o desde un agente de integracion
    // continua es esto, y ahi no hay escritorio al que levantar nada.
    //
    // La consola arranca `lemon-web` y le pasa el archivo. No hay tuberia, no
    // hay ventana, y el codigo de salida es el del caso.
    if (orden.nombre == QLatin1String("pie"))
        return correrUnCasoDePie(orden, enJson);

    // Hay Ã³rdenes que no tiene sentido que levanten a Lemon: cerrarlo o
    // esconderlo cuando no estÃ¡ abierto ya estÃ¡ hecho.
    const bool valeLevantarlo = orden.nombre != QLatin1String("quit")
                                && orden.nombre != QLatin1String("hide");

    // â”€â”€ se pregunta, y si no hay nadie se levanta a Lemon â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
    // â”€â”€ una suite, archivo a archivo y cada uno con su Lemon â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€
    //
    // Por archivo y no por caso: un Lemon por caso multiplica el arranque por
    // los casos que haya, y esa cuenta solo empeora. Por archivo agrupa lo que
    // comparte tema y corta lo que no.
    if (esUnaPrueba() && orden.nombre == QLatin1String("test")
        && orden.argumentos.value(0) == QLatin1String("run")) {
        const QStringList archivos = archivosDeCasos(orden.argumentos.value(1));
        if (archivos.size() > 1) {
            int codigoPeor = salida::bien;
            QJsonArray todosLosCasos;
            int cuantos = 0, malos = 0;

            for (const QString& archivo : archivos) {
                cualEsLaPrueba() = apodoDe(archivo);

                Peticion suya = orden;
                suya.argumentos = {QStringLiteral("run"), archivo};

                Respuesta suyaR;
                if (!preguntarALemon(suya, &suyaR)) {
                    if (!levantarLemon() || !preguntarALemon(suya, &suyaR)) {
                        salidaDeErrores() << T(Txt::cli_sinLemon) << QLatin1Char('\n');
                        salidaDeErrores().flush();
                        return salida::sinLemon;
                    }
                }

                // Y se lo lleva por delante: lo que deje este archivo no llega
                // al siguiente.
                Peticion cerrar;
                cerrar.nombre = QStringLiteral("quit");
                preguntarALemon(cerrar, nullptr);

                // Y se espera a que se muera de verdad antes de seguir. Un
                // aislamiento que no espera no aisla nada.
                if (!esperarAQueSeMuera()) {
                    salidaDeErrores() << T(Txt::cli_noSeMurio)
                                      << QLatin1Char('\n');
                    salidaDeErrores().flush();
                }
                QDir(carpetaDeLaPrueba()).removeRecursively();

                if (!enJson && !suyaR.texto.isEmpty()) {
                    // Sin la coletilla "N casos" de cada archivo: el recuento
                    // que vale es el del final.
                    QString suyoTexto = suyaR.texto.trimmed();
                    const int corte = suyoTexto.lastIndexOf(QLatin1Char('\n'));
                    if (corte > 0) suyoTexto = suyoTexto.left(corte).trimmed();
                    if (suyoTexto.isEmpty()) suyoTexto = suyaR.texto;
                    (suyaR.bien() ? salidaNormal() : salidaDeErrores())
                        << suyoTexto << QLatin1Char('\n');
                    salidaNormal().flush();
                    salidaDeErrores().flush();
                }
                // `datos` es un objeto con `cases` dentro, no el array a pelo.
                const QJsonArray suyos =
                    suyaR.datos.toObject().value(QStringLiteral("cases")).toArray();
                for (const QJsonValue& v : suyos) {
                    todosLosCasos.append(v);
                    ++cuantos;
                    if (!v.toObject().value(QStringLiteral("ok")).toBool()) ++malos;
                }
                if (!suyaR.bien()) codigoPeor = suyaR.codigo;
            }

            if (enJson) {
                QJsonObject o;
                o.insert(QStringLiteral("code"), codigoPeor);
                QJsonObject datos;
                datos.insert(QStringLiteral("cases"), todosLosCasos);
                datos.insert(QStringLiteral("files"), int(archivos.size()));
                datos.insert(QStringLiteral("isolation"), QStringLiteral("per-file"));
                o.insert(QStringLiteral("data"), datos);
                salidaNormal() << QString::fromUtf8(
                                      QJsonDocument(o).toJson(QJsonDocument::Compact))
                               << QLatin1Char('\n');
            } else {
                // Y que se vea: un aislamiento que no se ve es un aislamiento
                // que se puede haber roto sin que nadie lo note.
                salidaNormal() << QLatin1Char('\n')
                               << F(Txt::cli_aislamiento, archivos.size())
                                      .con(QStringLiteral("n"), archivos.size())
                                      .con(QStringLiteral("casos"), cuantos)
                                      .con(QStringLiteral("mal"), malos)
                               << QLatin1Char('\n')
                               << T(Txt::cli_seReinicia) << QLatin1Char('\n')
                               << T(Txt::cli_noSeReinicia) << QLatin1Char('\n');
            }
            salidaNormal().flush();
            return codigoPeor;
        }
        // Un solo archivo: su carpeta tambien lleva su nombre.
        if (archivos.size() == 1) cualEsLaPrueba() = apodoDe(archivos.first());
    }

    Respuesta respuesta;

    // ── el banco lo atiende la consola, y por eso es rapido ─────────────
    //
    // Iba por la tuberia como todo lo demas, y eso significaba que sin un Lemon
    // abierto la consola **levantaba uno entero** para pedirle una medicion. Ese
    // Lemon arranca escaneando el disco de verdad, asi que cada vuelta esperaba
    // al arranque y ademas media con el indexador corriendo al lado: el propio
    // banco avisaba de que el equipo estaba al 46 %.
    //
    // Aqui se atiende en este proceso, que no indexa nada. Solo se pasa a la
    // ventana lo que la ventana tiene: los modulos que pintan, que aqui no estan
    // registrados.
    //
    // **Solo con un modulo nombrado.** Sin nombrar hay que correrlos todos, y
    // los que pintan —`ventana`, `iconos`— solo estan registrados alla: si esto
    // contestara aqui, la linea base saldria sin ellos y sin decirlo, que es la
    // peor forma de que falte algo.
    if (orden.nombre == QLatin1String("bench")) {
        const QString cual = orden.argumentos.value(1);
        const bool loTengoYo = !cual.isEmpty() && Banco::modulos().contains(cual);

        if (loTengoYo) {
            respuesta = OrdenesDelBanco::atender(orden);
            if (enJson) {
                salidaNormal()
                    << QString::fromUtf8(QJsonDocument(respuesta.aJson())
                                             .toJson(QJsonDocument::Compact))
                    << QLatin1Char('\n');
                salidaNormal().flush();
            } else if (!respuesta.texto.isEmpty()) {
                (respuesta.bien() ? salidaNormal() : salidaDeErrores())
                    << respuesta.texto << QLatin1Char('\n');
                (respuesta.bien() ? salidaNormal() : salidaDeErrores()).flush();
            }
            return respuesta.codigo;
        }
    }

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
            // ── sin ventana ─────────────────────────────────────────
            //
            // En un agente de integracion continua no hay sesion grafica, y ahi
            // es donde `lemon macro run` mas vale. Si la tuberia no responde, la
            // macro corre en este mismo proceso, con los mismos verbos y la
            // misma comprobacion de permisos.
            if (orden.nombre == QLatin1String("macro") && !esUnaPrueba()) {
                bool sePudo = false;
                const int codigo = macroSinVentana(orden, enJson, &sePudo);
                if (sePudo) return codigo;
            }
            // Y las bases de datos, que **no necesitan ninguna ventana**: la
            // lista de conexiones esta en la configuracion y quien habla con el
            // servidor es otro proceso. En un agente de integracion continua es
            // donde mas vale poder preguntarle algo a una base sin instalar un
            // cliente entero.
            if (orden.nombre == QLatin1String("db")
                || orden.nombre == QLatin1String("api")
                || orden.nombre == QLatin1String("bench")) {
                respuesta =
                    orden.nombre == QLatin1String("api")
                        ? OrdenesDeApi::atender(orden)
                    : orden.nombre == QLatin1String("bench")
                        ? OrdenesDelBanco::atender(orden)
                        : OrdenesDeBase::atender(orden);
                if (enJson) {
                    salidaNormal()
                        << QString::fromUtf8(QJsonDocument(respuesta.aJson())
                                                 .toJson(QJsonDocument::Compact))
                        << QLatin1Char('\n');
                    salidaNormal().flush();
                } else if (!respuesta.texto.isEmpty()) {
                    (respuesta.bien() ? salidaNormal() : salidaDeErrores())
                        << respuesta.texto << QLatin1Char('\n');
                    (respuesta.bien() ? salidaNormal() : salidaDeErrores()).flush();
                }
                return respuesta.codigo;
            }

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
    // dar pasos sueltos uno detrÃ¡s de otro y depurar un caso que falla.
    if (esUnaPrueba() && orden.nombre != QLatin1String("ui")) {
        Peticion cerrar;
        cerrar.nombre = QStringLiteral("quit");
        preguntarALemon(cerrar, nullptr);
    }
    return respuesta.codigo;
}
