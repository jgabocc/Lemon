#include "PuenteDeMacro.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

#include "lemon/Textos.h"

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

bool PuenteDeMacro::correr(const QString& fuente) {
    if (hayAlgoCorriendo()) return false;

    const QString exe = rutaDelProceso();
    if (exe.isEmpty()) {
        emit averia(T(Txt::macro_noHayProceso));
        return false;
    }

    // El de antes, si lo hubiera: ya dio su final, pero puede seguir un
    // instante mientras se cierra. Se recoge aqui para no dejar procesos
    // sueltos.
    if (m_proceso) {
        if (m_proceso->state() != QProcess::NotRunning
            && !m_proceso->waitForFinished(1000))
            m_proceso->kill();
        m_proceso.reset();
    }

    m_pendiente.clear();
    m_contesto = false;
    m_acabo = false;

    m_proceso = std::make_unique<QProcess>();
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
    m_proceso->write(QJsonDocument(orden).toJson(QJsonDocument::Compact) + '\n');
    // La entrada se queda abierta: por ahí llega el «stop».
    return true;
}

void PuenteDeMacro::cortar() {
    if (!hayAlgoCorriendo()) return;

    QJsonObject orden;
    orden.insert(QStringLiteral("do"), QStringLiteral("stop"));
    m_proceso->write(QJsonDocument(orden).toJson(QJsonDocument::Compact) + '\n');

    // Si en dos segundos no ha vuelto, se le mata. El gancho mira cada mil
    // instrucciones, así que dos segundos son de sobra para cualquier macro que
    // siga siendo Lua; si no vuelve es que está atascada en otra cosa.
    if (!m_proceso->waitForFinished(2000)) m_proceso->kill();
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
