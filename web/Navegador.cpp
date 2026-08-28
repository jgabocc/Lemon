#include "Navegador.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QThread>
#include <QTextStream>

#include "lemon/Textos.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace lemon {

namespace {

// El archivo que Chromium deja en el perfil con el puerto que le tocó.
const char kArchivoDelPuerto[] = "DevToolsActivePort";

// Cada cuánto se mira si ya está. Cincuenta milisegundos: lo bastante corto
// para no añadir espera perceptible y lo bastante largo para no quemar un
// núcleo mirando un archivo que aún no existe.
constexpr int kCadaCuantoMira = 50;

}  // namespace

Navegador::Navegador(QObject* padre) : QObject(padre) {}

Navegador::~Navegador() { cerrar(); }

void Navegador::establecerEsperaDeArranque(int ms) {
    if (ms > 0) m_esperaMs = ms;
}

void Navegador::establecerNavegadorDichoAMano(const QString& ruta) { m_dichoAMano = ruta; }

void Navegador::establecerConVentana(bool si) { m_conVentana = si; }

void Navegador::establecerCuantoAguantaSinQueLeHablen(int ms) {
    if (ms >= 0) m_cuantoAguanta = ms;
}

bool Navegador::estaAbierto() const {
    return m_enchufe && m_enchufe->state() == QAbstractSocket::ConnectedState;
}

bool Navegador::abrir(QString* porque) {
    if (estaAbierto()) return true;

    if (!arrancarElProceso(porque)) {
        cerrar();
        return false;
    }

    int puerto = 0;
    QString ruta;
    if (!esperarElPuerto(&puerto, &ruta, porque)) {
        cerrar();
        return false;
    }
    if (!enchufar(puerto, ruta, porque)) {
        cerrar();
        return false;
    }

    // Lo primero que se le pregunta es quién es. No es curiosidad: **qué
    // navegador y qué versión corrió un caso es parte de la evidencia** (§6), y
    // preguntarlo aquí es lo que garantiza que el reporte no lo tenga que
    // adivinar de la ruta del ejecutable.
    QJsonObject quienEres;
    if (pedir(QStringLiteral("Browser.getVersion"), QJsonObject(), &quienEres, nullptr, 5000))
        m_version = quienEres.value(QStringLiteral("product")).toString();

    // Y lo segundo es cerrar la puerta. **Antes de que se pueda pedir nada**:
    // si la guardia se pusiera despues, la primera orden de la macro ya habria
    // podido cargar una pagina.
    if (!ponerLaGuardia(porque)) {
        cerrar();
        return false;
    }
    return true;
}

void Navegador::declararLosSitios(const QStringList& sitios) {
    m_guardia.declarar(sitios);
}

void Navegador::decidirQueHacerConLosDialogos(bool aceptar, const QString& queEscribir) {
    m_dialogosAceptar = aceptar;
    m_dialogosEscribir = queEscribir;
}

bool Navegador::ponerLaGuardia(QString* porque) {
    // `waitForDebuggerOnStart` es la parte que importa y la que es facil no
    // poner. Sin ella, una pestana nueva empieza a cargar **antes** de que
    // `Fetch` este encendido en su sesion, y la primera peticion —justo la de
    // la direccion a la que iba— se escapa sin pasar por la guardia.
    //
    // Con ella, la pestana queda parada hasta que se le dice que siga, y se le
    // dice despues de encender `Fetch`.
    QJsonObject con;
    con.insert(QStringLiteral("autoAttach"), true);
    con.insert(QStringLiteral("waitForDebuggerOnStart"), true);
    con.insert(QStringLiteral("flatten"), true);
    return pedir(QStringLiteral("Target.setAutoAttach"), con, nullptr, porque, 10000);
}

// Con `LEMON_WEB_DEBUG` puesto, cada evento que atiende la guardia sale por la
// salida de errores.
//
// Existe porque lo que aqui falla no falla ruidosamente: una peticion que no
// llega a la guardia se ve **exactamente igual** que una que la guardia dejo
// pasar, y sin esto la unica forma de distinguirlas es adivinar.
static bool seQuiereVerElDetalle() {
    static const bool si = qEnvironmentVariableIsSet("LEMON_WEB_DEBUG");
    return si;
}

void Navegador::atenderUnEvento(const QString& metodo, const QJsonObject& params,
                                const QString& sesion) {
    if (seQuiereVerElDetalle() && metodo != QLatin1String("Fetch.requestPaused")) {
        const QJsonObject quien = params.value(QStringLiteral("targetInfo")).toObject();
        QTextStream(stderr) << "[web] " << metodo << " "
                            << quien.value(QStringLiteral("type")).toString() << " "
                            << quien.value(QStringLiteral("url")).toString() << Qt::endl;
    }
    // Una pestana nueva, parada esperando. Se le enciende la guardia y se la
    // suelta, en ese orden y nunca al reves.
    if (metodo == QLatin1String("Target.attachedToTarget")) {
        const QString suya = params.value(QStringLiteral("sessionId")).toString();
        if (suya.isEmpty()) return;

        QJsonObject patron;
        patron.insert(QStringLiteral("urlPattern"), QStringLiteral("*"));
        QJsonArray patrones;
        patrones.append(patron);
        QJsonObject con;
        con.insert(QStringLiteral("patterns"), patrones);
        mandar(QStringLiteral("Fetch.enable"), con, suya);

        // Y que las pestanas que abra esta tambien pasen por aqui. Sin esto,
        // una ventana emergente seria una pestana sin guardia.
        QJsonObject enCadena;
        enCadena.insert(QStringLiteral("autoAttach"), true);
        enCadena.insert(QStringLiteral("waitForDebuggerOnStart"), true);
        enCadena.insert(QStringLiteral("flatten"), true);
        mandar(QStringLiteral("Target.setAutoAttach"), enCadena, suya);

        const QString cual = params.value(QStringLiteral("targetInfo"))
                                 .toObject()
                                 .value(QStringLiteral("targetId"))
                                 .toString();
        if (!cual.isEmpty()) m_sesionDe.insert(cual, suya);

        mandar(QStringLiteral("Runtime.runIfWaitingForDebugger"), QJsonObject(), suya);
        return;
    }

    // Un dialogo nativo. **Se contesta siempre**: uno sin contestar deja el
    // navegador parado esperando, y todo lo que venga detras se agota por
    // tiempo sin que nada diga por que.
    if (metodo == QLatin1String("Page.javascriptDialogOpening")) {
        QJsonObject con;
        con.insert(QStringLiteral("accept"), m_dialogosAceptar);
        if (!m_dialogosEscribir.isEmpty())
            con.insert(QStringLiteral("promptText"), m_dialogosEscribir);
        mandar(QStringLiteral("Page.handleJavaScriptDialog"), con, sesion);
        return;
    }

    // Las peticiones en vuelo. No se cuentan desde la pagina porque una
    // aplicacion de una sola pagina lanza peticiones sin tocar el DOM, y desde
    // dentro no se ven.
    if (metodo == QLatin1String("Network.requestWillBeSent")) {
        ++m_enVuelo;
        return;
    }
    if (metodo == QLatin1String("Network.loadingFinished")
        || metodo == QLatin1String("Network.loadingFailed")) {
        if (m_enVuelo > 0) --m_enVuelo;
        return;
    }

    if (metodo == QLatin1String("Target.detachedFromTarget")) {
        const QString suya = params.value(QStringLiteral("sessionId")).toString();
        for (auto it = m_sesionDe.begin(); it != m_sesionDe.end();) {
            if (it.value() == suya)
                it = m_sesionDe.erase(it);
            else
                ++it;
        }
        return;
    }

    // Una peticion a punto de salir. Aqui se decide, y es lo unico que de
    // verdad hace cumplir la lista: lo que la macro declaro no se consulta, se
    // aplica.
    if (metodo == QLatin1String("Fetch.requestPaused")) {
        const QString cual = params.value(QStringLiteral("requestId")).toString();
        const QString url = params.value(QStringLiteral("request"))
                                .toObject()
                                .value(QStringLiteral("url"))
                                .toString();
        if (cual.isEmpty()) return;
        if (seQuiereVerElDetalle())
            QTextStream(stderr) << "[web] peticion " << url << Qt::endl;

        QJsonObject con;
        con.insert(QStringLiteral("requestId"), cual);

        if (m_guardia.queHagoCon(url) == QueHacerConLaPeticion::Dejarla) {
            m_guardia.anotarQueLaDejo();
            mandar(QStringLiteral("Fetch.continueRequest"), con, sesion);
            return;
        }

        m_guardia.anotarQueLaParo(url);
        // `AccessDenied` y no un fallo de red cualquiera: la pagina lo ve como
        // lo que es —le negaron el acceso— en vez de como un problema de
        // conexion que un reintento arreglaria.
        con.insert(QStringLiteral("errorReason"), QStringLiteral("AccessDenied"));
        mandar(QStringLiteral("Fetch.failRequest"), con, sesion);
    }
}

bool Navegador::arrancarElProceso(QString* porque) {
    m_cual = buscarElNavegador(QCoreApplication::applicationDirPath(), m_dichoAMano);
    if (!m_cual.vale()) {
        if (porque) {
            *porque = m_dichoAMano.trimmed().isEmpty()
                          ? T(Txt::nav_noSeEncontro)
                          : F(Txt::nav_elDichoNoEsta).con(QStringLiteral("ruta"), m_dichoAMano);
        }
        return false;
    }

    // El perfil es un directorio temporal de verdad: se crea vacío y se va
    // entero al borrarse el objeto. Reutilizar uno guardaría entre corridas la
    // sesión de la anterior, y entonces un caso pasaría por lo que hizo el de
    // antes en vez de por lo suyo.
    m_perfil = new QTemporaryDir();
    if (!m_perfil->isValid()) {
        if (porque) *porque = T(Txt::nav_sinPerfil);
        return false;
    }
    m_perfil->setAutoRemove(true);

    m_proceso = new QProcess(this);
    m_proceso->setProgram(m_cual.ruta);
    m_proceso->setArguments(argumentosDeArranque(m_perfil->path(), m_conVentana));
    m_proceso->setProcessChannelMode(QProcess::MergedChannels);
    m_proceso->start();

    if (!m_proceso->waitForStarted(m_esperaMs)) {
        if (porque)
            *porque = F(Txt::nav_noArranco).con(QStringLiteral("ruta"), m_cual.ruta);
        return false;
    }

    meterloEnSuJaula();
    ponerElCentinela();
    return true;
}

// El centinela, que es la seguridad que no depende de que nada vaya bien.
//
// Se le da la jaula **por valor**, no la variable: asi el hilo del centinela no
// lee nada que el hilo principal pueda cambiar debajo, y no hace falta
// sincronizar nada entre los dos.
//
// Y dispara `TerminateJobObject`, que mata lo de dentro y **deja el asa
// valida**. Cerrarla es cosa del hilo principal al terminar, y cerrarla dos
// veces seria un error.
void Navegador::ponerElCentinela() {
    if (m_cuantoAguanta <= 0) return;

#ifdef Q_OS_WIN
    HANDLE jaula = static_cast<HANDLE>(m_trabajo);
    const DWORD quien = m_proceso ? DWORD(m_proceso->processId()) : 0;
    m_centinela.empezar(m_cuantoAguanta, [jaula, quien]() {
        if (jaula) {
            TerminateJobObject(jaula, 1);
            return;
        }
        // Sin jaula queda esto, que mata al padre y no a sus hijos. Es peor y
        // por eso la jaula va primero; pero es mejor que dejarlo corriendo.
        if (!quien) return;
        const HANDLE suyo = OpenProcess(PROCESS_TERMINATE, FALSE, quien);
        if (!suyo) return;
        TerminateProcess(suyo, 1);
        CloseHandle(suyo);
    });
#endif
}

// La jaula: un objeto de trabajo del que no se sale.
//
// ── por que esto y no cuidado al cerrar ─────────────────────────────────────
//
// Porque el cuidado al cerrar solo funciona si se llega a cerrar. Si a
// `lemon-web` lo matan, o si revienta, no hay destructor que corra — y lo que
// queda es un Chromium sin ventana cargando paginas y gastando datos.
//
// Con `JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`, el sistema mata todo lo que haya
// dentro del trabajo en cuanto se suelta el ultimo asa. Y las asas se sueltan
// solas cuando muere el proceso que las tenia, **pase lo que pase**.
//
// Es la unica pieza de aqui que no depende de que nada vaya bien.
void Navegador::meterloEnSuJaula() {
#ifdef Q_OS_WIN
    HANDLE trabajo = CreateJobObjectW(nullptr, nullptr);
    if (!trabajo) return;

    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limites = {};
    limites.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(trabajo, JobObjectExtendedLimitInformation, &limites,
                                 sizeof(limites))) {
        CloseHandle(trabajo);
        return;
    }

    const HANDLE quien = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE,
                                     DWORD(m_proceso->processId()));
    if (!quien) {
        CloseHandle(trabajo);
        return;
    }
    // Si esto falla no se cae nada: quedan los otros dos caminos de `cerrar`.
    // Solo se pierde la red de seguridad, y por eso no se trata como un error
    // del arranque.
    AssignProcessToJobObject(trabajo, quien);
    CloseHandle(quien);
    m_trabajo = trabajo;
#endif
}

bool Navegador::esperarElPuerto(int* puerto, QString* ruta, QString* porque) {
    const QString archivo =
        QDir(m_perfil->path()).filePath(QLatin1String(kArchivoDelPuerto));

    QElapsedTimer reloj;
    reloj.start();

    while (reloj.elapsed() < m_esperaMs) {
        // Si se murió por el camino, no tiene sentido seguir esperando un
        // archivo que ya no va a escribir nadie. Y lo que dijo al morir es lo
        // único que explica por qué.
        if (m_proceso->state() == QProcess::NotRunning) {
            if (porque) {
                const QString dijo = QString::fromLocal8Bit(m_proceso->readAll()).trimmed();
                *porque = dijo.isEmpty()
                              ? T(Txt::nav_seMurioAlArrancar)
                              : F(Txt::nav_seMurioDiciendo).con(QStringLiteral("dijo"), dijo);
            }
            return false;
        }

        QFile f(archivo);
        if (f.open(QIODevice::ReadOnly)) {
            const QByteArray contenido = f.readAll();
            f.close();
            // Puede estar a medio escribir: la primera línea ya está y la
            // segunda no. Leerlo mal aquí sería enchufar a un puerto bueno con
            // una ruta vacía, que falla más tarde y peor.
            if (leerElPuertoDeDepuracion(contenido, puerto, ruta)) return true;
        }
        QThread::msleep(kCadaCuantoMira);
    }

    if (porque) *porque = F(Txt::nav_noDijoElPuerto).con(QStringLiteral("n"), m_esperaMs / 1000);
    return false;
}

bool Navegador::enchufar(int puerto, const QString& ruta, QString* porque) {
    m_enchufe = new QTcpSocket(this);
    m_enchufe->connectToHost(QStringLiteral("127.0.0.1"), quint16(puerto));
    if (!m_enchufe->waitForConnected(m_esperaMs)) {
        if (porque) *porque = F(Txt::nav_noSeEnchufo).con(QStringLiteral("n"), puerto);
        return false;
    }

    const QByteArray clave = claveDeSaludo();
    m_enchufe->write(saludoDeCliente(ruta.toUtf8(),
                                     QStringLiteral("127.0.0.1:%1").arg(puerto).toUtf8(),
                                     clave));
    m_enchufe->flush();

    // La respuesta del saludo puede venir con tramas pegadas detrás. Se lee
    // hasta tener la cabecera entera y lo que sobre se le da al troceador tal
    // cual: tirarlo sería perder el primer mensaje del navegador.
    QByteArray recibido;
    QElapsedTimer reloj;
    reloj.start();
    int hasta = -1;
    while (reloj.elapsed() < m_esperaMs) {
        if (m_enchufe->waitForReadyRead(200)) recibido.append(m_enchufe->readAll());
        hasta = dondeAcabaElSaludo(recibido);
        if (hasta > 0) break;
        if (m_enchufe->state() != QAbstractSocket::ConnectedState) break;
    }
    if (hasta <= 0) {
        if (porque) *porque = T(Txt::nav_saludoSinRespuesta);
        return false;
    }

    if (!elSaludoCuadra(recibido.left(hasta), clave, porque)) return false;

    m_troceador.meter(recibido.mid(hasta));
    return true;
}

int Navegador::mandar(const QString& metodo, const QJsonObject& con,
                      const QString& sesion) {
    if (!estaAbierto()) return 0;

    // Alguien le hablo. Es lo unico que el centinela necesita saber, y por eso
    // se toca aqui y no en cada verbo: **todo** lo que se le pide al navegador
    // pasa por esta funcion, asi que no hay forma de anadir un camino que se
    // olvide de avisar.
    m_centinela.tocado();

    const int cual = m_siguienteId++;
    QJsonObject peticion;
    peticion.insert(QStringLiteral("id"), cual);
    peticion.insert(QStringLiteral("method"), metodo);
    if (!con.isEmpty()) peticion.insert(QStringLiteral("params"), con);
    if (!sesion.isEmpty()) peticion.insert(QStringLiteral("sessionId"), sesion);

    const QByteArray fuera = QJsonDocument(peticion).toJson(QJsonDocument::Compact);
    m_enchufe->write(empaquetar(TipoDeTrama::Texto, fuera));
    m_enchufe->flush();
    return cual;
}

bool Navegador::pedir(const QString& metodo, const QJsonObject& con, QJsonObject* respuesta,
                      QString* porque, int topeMs) {
    return pedirEnLaSesion(QString(), metodo, con, respuesta, porque, topeMs);
}

bool Navegador::pedirEnLaSesion(const QString& sesion, const QString& metodo,
                                const QJsonObject& con, QJsonObject* respuesta,
                                QString* porque, int topeMs) {
    if (!estaAbierto()) {
        if (porque) *porque = T(Txt::nav_noEstaAbierto);
        return false;
    }
    const int cual = mandar(metodo, con, sesion);
    return leerHastaQueLlegue(cual, respuesta, porque, topeMs);
}

bool Navegador::leerHastaQueLlegue(int cual, QJsonObject* respuesta, QString* porque,
                                   int topeMs) {
    QElapsedTimer reloj;
    reloj.start();

    for (;;) {
        MensajeWeb m;
        while (m_troceador.sacar(&m)) {
            if (m.tipo == TipoDeTrama::Ping) {
                // Contestar es obligación, no cortesía: un navegador que no
                // recibe el pong da la conexión por muerta y la cierra a mitad
                // de una suite.
                m_enchufe->write(empaquetar(TipoDeTrama::Pong, m.carga));
                m_enchufe->flush();
                continue;
            }
            if (m.tipo == TipoDeTrama::Cierre) {
                if (porque) *porque = porQueSeMurio();
                return false;
            }
            if (m.tipo != TipoDeTrama::Texto) continue;

            const QJsonObject leido = QJsonDocument::fromJson(m.carga).object();
            // Lo que no lleva `id` es un evento del navegador, no la respuesta
            // a nada. **Y hay que atenderlos aqui**: una peticion parada
            // esperando permiso llega como evento mientras estamos esperando
            // otra cosa, y si se descartara, la pagina se quedaria colgada para
            // siempre.
            if (!leido.contains(QStringLiteral("id"))) {
                atenderUnEvento(leido.value(QStringLiteral("method")).toString(),
                                leido.value(QStringLiteral("params")).toObject(),
                                leido.value(QStringLiteral("sessionId")).toString());
                continue;
            }
            if (leido.value(QStringLiteral("id")).toInt() != cual) continue;

            const QJsonObject error = leido.value(QStringLiteral("error")).toObject();
            if (!error.isEmpty()) {
                if (porque)
                    *porque = F(Txt::nav_dijoQueNo)
                                  .con(QStringLiteral("dijo"),
                                       error.value(QStringLiteral("message")).toString());
                return false;
            }
            if (respuesta) *respuesta = leido.value(QStringLiteral("result")).toObject();
            return true;
        }

        if (m_troceador.seRompio()) {
            if (porque) *porque = m_troceador.porque();
            return false;
        }
        if (reloj.elapsed() >= topeMs) {
            if (porque)
                *porque = F(Txt::nav_noContesto).con(QStringLiteral("n"), topeMs / 1000);
            return false;
        }
        if (m_enchufe->state() != QAbstractSocket::ConnectedState) {
            if (porque) *porque = porQueSeMurio();
            return false;
        }

        if (m_enchufe->waitForReadyRead(100)) m_troceador.meter(m_enchufe->readAll());
    }
}

QString Navegador::esperarLaSesionDe(const QString& pestana, int ms) {
    QElapsedTimer reloj;
    reloj.start();
    while (reloj.elapsed() < ms) {
        const QString ya = m_sesionDe.value(pestana);
        if (!ya.isEmpty()) return ya;
        // Atender poco y volver a mirar: el enganche llega como evento, y
        // esperar de golpe todo el tope retrasaria la pestana por nada.
        atenderUnRato(50);
    }
    return m_sesionDe.value(pestana);
}

bool Navegador::abrirPestana(const QString& url, Pestana* fuera, QString* porque) {
    // En blanco. La direccion viene despues, cuando la guardia ya esta puesta
    // en la sesion de esta pestana.
    QJsonObject con;
    con.insert(QStringLiteral("url"), QStringLiteral("about:blank"));
    QJsonObject respuesta;
    if (!pedir(QStringLiteral("Target.createTarget"), con, &respuesta, porque)) return false;

    Pestana suya;
    suya.id = respuesta.value(QStringLiteral("targetId")).toString();
    if (suya.id.isEmpty()) {
        if (porque) *porque = T(Txt::nav_noAbrioLaPestana);
        return false;
    }

    suya.sesion = esperarLaSesionDe(suya.id, m_esperaMs);
    if (suya.sesion.isEmpty()) {
        if (porque) *porque = T(Txt::nav_sinSesion);
        return false;
    }

    if (fuera) *fuera = suya;
    if (url.isEmpty() || url == QLatin1String("about:blank")) return true;

    // Y ahora si. Si la guardia la para, `Page.navigate` vuelve con su
    // `errorText`, y esa es la respuesta correcta: la macro se entera de que no
    // llego, no de que llego a una pagina vacia.
    QJsonObject aDonde;
    aDonde.insert(QStringLiteral("url"), url);
    QJsonObject fueBien;
    if (!pedirEnLaSesion(suya.sesion, QStringLiteral("Page.navigate"), aDonde, &fueBien,
                         porque))
        return false;

    const QString queja = fueBien.value(QStringLiteral("errorText")).toString();
    if (!queja.isEmpty()) {
        if (porque) {
            *porque = m_guardia.queHagoCon(url) == QueHacerConLaPeticion::Pararla
                          ? m_guardia.porQueLaParo(url)
                          : F(Txt::nav_noCargo)
                                .con(QStringLiteral("url"), url)
                                .con(QStringLiteral("dijo"), queja);
        }
        return false;
    }
    return true;
}

bool Navegador::cerrarPestana(const Pestana& cual, QString* porque) {
    if (cual.id.isEmpty()) return true;
    QJsonObject con;
    con.insert(QStringLiteral("targetId"), cual.id);
    m_sesionDe.remove(cual.id);
    return pedir(QStringLiteral("Target.closeTarget"), con, nullptr, porque, 10000);
}

void Navegador::atenderUnRato(int ms) {
    if (!estaAbierto()) return;
    // Esperar tambien es interactuar: una pagina que tarda un minuto en cargar
    // no es una que nadie esta usando.
    m_centinela.tocado();

    QElapsedTimer reloj;
    reloj.start();
    while (reloj.elapsed() < ms) {
        MensajeWeb m;
        while (m_troceador.sacar(&m)) {
            if (m.tipo == TipoDeTrama::Ping) {
                m_enchufe->write(empaquetar(TipoDeTrama::Pong, m.carga));
                m_enchufe->flush();
                continue;
            }
            if (m.tipo != TipoDeTrama::Texto) continue;
            const QJsonObject leido = QJsonDocument::fromJson(m.carga).object();
            // Aqui se tiran las respuestas y se atienden los eventos, que es lo
            // contrario de `leerHastaQueLlegue`. Una respuesta que llega tarde
            // ya no la espera nadie; un evento sin atender cuelga una pagina.
            if (leido.contains(QStringLiteral("id"))) continue;
            atenderUnEvento(leido.value(QStringLiteral("method")).toString(),
                            leido.value(QStringLiteral("params")).toObject(),
                            leido.value(QStringLiteral("sessionId")).toString());
        }
        if (m_troceador.seRompio()) return;
        if (m_enchufe->state() != QAbstractSocket::ConnectedState) return;
        m_enchufe->waitForReadyRead(50);
        m_troceador.meter(m_enchufe->readAll());
    }
}

// Por que ya no esta el navegador.
//
// «Se cerro la conexion» es verdad y no explica nada: quien lo lee no sabe si
// reviento, si lo mato alguien, o si se cerro solo por llevar cinco minutos
// olvidado. La tercera es la que tiene arreglo —hablarle o subirle el tope— y
// por eso es la que hay que decir.
QString Navegador::porQueSeMurio() const {
    if (!m_centinela.loTumbo()) return T(Txt::nav_cerroElNavegador);
    return F(Txt::nav_loTumboElCentinela)
        .con(QStringLiteral("n"), m_cuantoAguanta / 60000);
}

void Navegador::cerrar() {
    // El centinela, lo primero. Parado antes de tocar la jaula: si siguiera
    // vivo podria dispararla mientras el hilo principal cierra su asa, y eso es
    // una carrera entre dos hilos sobre el mismo objeto del sistema.
    m_centinela.parar();

    // 1. La puerta buena, y **antes de tocar el enchufe**: `Browser.close` hace
    //    que Chromium cierre su arbol entero el solo. Despues de cerrar el
    //    enchufe ya no hay por donde pedirselo, y entonces solo quedan las
    //    formas brutas.
    if (estaAbierto()) {
        mandar(QStringLiteral("Browser.close"), QJsonObject(), QString());
        m_enchufe->flush();
        if (m_proceso) m_proceso->waitForFinished(3000);
    }

    if (m_enchufe) {
        m_enchufe->abort();
        delete m_enchufe;
        m_enchufe = nullptr;
    }
    if (m_proceso) {
        // 2. Se le pide y luego se le obliga.
        //
        //    `terminate()` manda `WM_CLOSE` a las ventanas del proceso, asi que
        //    **en modo sin ventana no hace nada** y siempre se acaba en el
        //    `kill()`. Se deja porque en modo con ventana si cierra bien, y
        //    cerrar bien es lo que hace que los hijos se vayan con el padre.
        if (m_proceso->state() != QProcess::NotRunning) {
            m_proceso->terminate();
            if (!m_proceso->waitForFinished(3000)) {
                m_proceso->kill();
                m_proceso->waitForFinished(3000);
            }
        }
        delete m_proceso;
        m_proceso = nullptr;
    }

    // 3. Y la jaula, la ultima. Soltarla mata lo que haya quedado dentro —los
    //    veinticinco hijos que un `kill()` al padre deja vivos— y lo hace el
    //    sistema, no nosotros.
#ifdef Q_OS_WIN
    if (m_trabajo) {
        CloseHandle(static_cast<HANDLE>(m_trabajo));
        m_trabajo = nullptr;
    }
#endif
    // El perfil se borra después del proceso, no antes: con el navegador vivo,
    // Windows tiene los archivos cogidos y el borrado se queda a medias.
    delete m_perfil;
    m_perfil = nullptr;
    m_version.clear();
    m_sesionDe.clear();
    m_enVuelo = 0;
}

}  // namespace lemon
