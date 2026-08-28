#include "PuenteDeMacro.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QTimer>

#include "lemon/Textos.h"
#include "lemon/plataforma/IntegracionWindows.h"

namespace lemon {

PuenteDeMacro::PuenteDeMacro(QObject* padre) : QObject(padre) {}

PuenteDeMacro::~PuenteDeMacro() {
    // Salir de Lemon se lleva la macro por delante (`MACROS.md` §11.3). Un
    // proceso huérfano trabajando sobre tus archivos, sin nada en la bandeja que
    // lo diga y sin forma de pararlo, es peor que perder lo que llevaba.
    if (m_proceso && m_proceso->state() != QProcess::NotRunning) {
        m_proceso->kill();
        m_proceso->waitForFinished(500);
    }
}

QString PuenteDeMacro::rutaDelProceso() {
    const QByteArray impuesta = qgetenv("LEMON_MACRO");
    if (!impuesta.isEmpty()) return QString::fromLocal8Bit(impuesta);

    const QString nombre = QStringLiteral("lemon-macro.exe");
    const QDir junto(QCoreApplication::applicationDirPath());
    for (const QString& donde : {junto.filePath(nombre),
                                 junto.filePath(QStringLiteral("../") + nombre)}) {
        if (QFileInfo::exists(donde)) return QDir::cleanPath(donde);
    }
    return {};
}

bool PuenteDeMacro::hayProceso() { return !rutaDelProceso().isEmpty(); }

bool PuenteDeMacro::hayAlgoCorriendo() const {
    return m_proceso && m_proceso->state() != QProcess::NotRunning && !m_acabo;
}

bool PuenteDeMacro::correr(const QString& fuente, const QJsonObject& entrada) {
    if (hayAlgoCorriendo()) return false;
    m_entradaDeAhora = entrada;

    const QString exe = rutaDelProceso();
    if (exe.isEmpty()) {
        emit averia(T(Txt::macro_noHayProceso));
        return false;
    }

    // El de antes, si lo hubiera: ya dio su final, pero puede seguir un
    // instante mientras se cierra. Se recoge aqui para no dejar procesos
    // sueltos.
    //
    // **Y se le quitan las senales antes de tocarlo.** Sin eso, matarlo cuenta
    // como muerte inesperada y `alTerminarElProceso` avisa de una averia... del
    // proceso de antes, con las banderas del nuevo ya puestas a cero. Salia
    // «la macro se paro sola y no dijo por que» en una macro que ni siquiera
    // habia arrancado. Lo cazo el caso de los permisos mal escritos.
    if (m_proceso) {
        // **Sin esperarlo.** `waitForFinished` aqui bloquea el hilo de la
        // ventana hasta un segundo, y con la ventana sin activacion Windows la
        // esconde: `lemon.message` se encontraba con que no habia ventana y no
        // ensenaba nada. Se veia como una macro que corria y no decia nada, y
        // solo pasaba cuando **antes** habia corrido otra.
        //
        // Ya dio su final -por eso se esta arrancando otra-, asi que se le
        // quitan las senales, se le manda morir y se recoge solo.
        QProcess* viejo = m_proceso.release();
        viejo->disconnect(this);
        connect(viejo, &QProcess::finished, viejo, &QObject::deleteLater);
        if (viejo->state() != QProcess::NotRunning) viejo->kill();
        else viejo->deleteLater();
    }

    m_pendiente.clear();
    m_contesto = false;
    m_acabo = false;

    m_proceso = std::make_unique<QProcess>();

    // Sin consola, y no es cosmetica.
    //
    // `lemon-macro.exe` es un programa de consola -habla por su entrada y su
    // salida-, y al lanzarlo Windows le abre una ventana de consola que **se
    // pone delante**. La ventana de Lemon pierde la activacion, y perder la
    // activacion es la senal de que el usuario se fue a otra cosa: Lemon se
    // escondia solo cada vez que alguien lanzaba una macro.
    //
    // Lo cazó el caso de interfaz que corta un bucle infinito y despues intenta
    // seguir buscando: la fila estaba en la ventana y la ventana no se veia.
    integracion::queNoSalgaConsola(m_proceso.get());
    m_proceso->setProgram(exe);
    m_proceso->setArguments({QStringLiteral("--tope"),
                             QString::number(m_topeSegundos)});
    // La salida de errores va aparte y no se mezcla: lo que Lemon lee es NDJSON
    // y una línea suelta de otro sitio lo rompería.
    m_proceso->setProcessChannelMode(QProcess::SeparateChannels);

    connect(m_proceso.get(), &QProcess::readyReadStandardOutput, this,
            &PuenteDeMacro::alLlegarDatos);
    connect(m_proceso.get(), &QProcess::finished, this,
            &PuenteDeMacro::alTerminarElProceso);

    m_proceso->start();
    if (!m_proceso->waitForStarted(3000)) {
        emit averia(T(Txt::macro_noArranco));
        m_proceso.reset();
        return false;
    }

    QJsonObject orden;
    orden.insert(QStringLiteral("do"), QStringLiteral("run"));
    orden.insert(QStringLiteral("source"), fuente);
    if (!m_entradaDeAhora.isEmpty())
        orden.insert(QStringLiteral("input"), m_entradaDeAhora);
    m_proceso->write(QJsonDocument(orden).toJson(QJsonDocument::Compact) + '\n');
    // La entrada se queda abierta: por ahí llega el «stop».
    return true;
}

void PuenteDeMacro::cortar() {
    if (!hayAlgoCorriendo()) return;

    QJsonObject orden;
    orden.insert(QStringLiteral("do"), QStringLiteral("stop"));
    m_proceso->write(QJsonDocument(orden).toJson(QJsonDocument::Compact) + '\n');

    // **Y se vuelve en el acto. No se espera aquí.**
    //
    // La primera versión hacía `waitForFinished(2000)`, y eso es bloquear el
    // hilo de la ventana hasta dos segundos: justo lo que dice la regla 3 que
    // no se hace. Se notó enseguida —Windows le quitaba la activación a la
    // ventana mientras tanto y Lemon se escondía solo— y lo cazó el caso de
    // interfaz que comprueba que después de cortar se puede seguir buscando.
    //
    // El proceso se entera por su entrada y se muere solo; `finished` avisa.
    // Si no vuelve en dos segundos es que está atascado en otra cosa, y
    // entonces se le mata —desde un temporizador, sin parar nada.
    // **Se apunta el proceso, no el puente.**
    //
    // Con `this` capturado, el temporizador mataba dos segundos despues lo que
    // hubiera corriendo en ese momento -que podia ser la macro **siguiente**,
    // ya arrancada-. Salia «la macro se paro sola y no dijo por que» en una que
    // acababa de empezar. Lo cazo el caso de los permisos mal escritos, que
    // corre dos macros seguidas.
    QPointer<QProcess> quien = m_proceso.get();
    QTimer::singleShot(2000, this, [quien] {
        if (quien && quien->state() != QProcess::NotRunning) quien->kill();
    });
}

void PuenteDeMacro::alLlegarDatos() {
    if (!m_proceso) return;
    m_pendiente += m_proceso->readAllStandardOutput();

    int corte;
    while ((corte = m_pendiente.indexOf('\n')) >= 0) {
        const QByteArray linea = m_pendiente.left(corte);
        m_pendiente.remove(0, corte + 1);
        if (!linea.trimmed().isEmpty()) procesarLinea(linea);
    }
}

void PuenteDeMacro::procesarLinea(const QByteArray& cruda) {
    const QJsonObject o = QJsonDocument::fromJson(cruda).object();
    if (o.isEmpty()) return;

    // Una peticion: la macro quiere algo. Es lo que hace que esto sea una
    // tuberia de ida y vuelta y no un altavoz.
    if (o.contains(QStringLiteral("ask"))) {
        atenderLoQuePide(o);
        return;
    }

    const qint64 ms = qint64(o.value(QStringLiteral("ms")).toDouble());

    if (o.value(QStringLiteral("ready")).toBool()) return;

    if (o.value(QStringLiteral("cut")).toBool()) {
        m_contesto = true;
        m_acabo = true;
        emit cortada(ms);
    } else if (o.value(QStringLiteral("timedout")).toBool()) {
        m_contesto = true;
        m_acabo = true;
        emit seAgotoElTiempo(ms);
    } else if (o.value(QStringLiteral("done")).toBool()) {
        m_contesto = true;
        m_acabo = true;
        emit termino(o.value(QStringLiteral("value")).toString(), ms);
    } else if (o.value(QStringLiteral("failed")).toBool()) {
        m_contesto = true;
        m_acabo = true;
        emit fallo(o.value(QStringLiteral("why")).toString(),
                   o.value(QStringLiteral("line")).toInt(), ms);
    }
}

// El intérprete pide; Lemon hace. Aqui solo se lleva y se trae.
void PuenteDeMacro::atenderLoQuePide(const QJsonObject& peticion) {
    QJsonObject respuesta;
    respuesta.insert(QStringLiteral("reply"),
                     peticion.value(QStringLiteral("ask")));

    if (!m_atendedor) {
        respuesta.insert(QStringLiteral("ok"), false);
        respuesta.insert(QStringLiteral("why"), T(Txt::macro_noHayProceso));
    } else {
        QJsonValue valor;
        QString porque;
        const bool bien =
            m_atendedor(peticion.value(QStringLiteral("verb")).toString(),
                        peticion.value(QStringLiteral("args")).toObject(), &valor,
                        &porque);
        respuesta.insert(QStringLiteral("ok"), bien);
        if (bien) respuesta.insert(QStringLiteral("value"), valor);
        else respuesta.insert(QStringLiteral("why"), porque);
    }

    if (m_proceso && m_proceso->state() != QProcess::NotRunning)
        m_proceso->write(QJsonDocument(respuesta).toJson(QJsonDocument::Compact)
                         + '\n');
}

void PuenteDeMacro::alTerminarElProceso(int codigo, QProcess::ExitStatus estado) {
    Q_UNUSED(codigo);
    // Lo que quedara sin línea final.
    if (!m_pendiente.trimmed().isEmpty()) {
        procesarLinea(m_pendiente);
        m_pendiente.clear();
    }
    // Si se murió sin decir nada, hay que decirlo: si no, la ventana se queda
    // esperando un final que no va a llegar.
    if (!m_contesto && estado == QProcess::CrashExit) emit averia(T(Txt::macro_seCayo));
}

}  // namespace lemon
