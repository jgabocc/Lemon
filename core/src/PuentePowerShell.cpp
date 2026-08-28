#include "lemon/PuentePowerShell.h"

#include "lemon/plataforma/IntegracionWindows.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include "lemon/Ajustes.h"
#include "lemon/Textos.h"

namespace lemon {

namespace {

// Cuántos comandos se recuerdan. Lo dice la especificación.
constexpr int kCuantosRecordar = 50;

}  // namespace

QString nombreDeCorriente(Corriente f) {
    switch (f) {
        case Corriente::Salida:      return QStringLiteral("salida");
        case Corriente::Error:       return QStringLiteral("error");
        case Corriente::Aviso:       return QStringLiteral("aviso");
        case Corriente::Detalle:     return QStringLiteral("detalle");
        case Corriente::Depuracion:  return QStringLiteral("depuracion");
        case Corriente::Informacion: return QStringLiteral("informacion");
        case Corriente::Reescrito:   return QStringLiteral("reescrito");
    }
    return QStringLiteral("salida");
}

bool corrienteDesdeNombre(const QString& nombre, Corriente* fuera) {
    static const QHash<QString, Corriente> tabla = {
        {QStringLiteral("salida"), Corriente::Salida},
        {QStringLiteral("error"), Corriente::Error},
        {QStringLiteral("aviso"), Corriente::Aviso},
        {QStringLiteral("detalle"), Corriente::Detalle},
        {QStringLiteral("depuracion"), Corriente::Depuracion},
        {QStringLiteral("informacion"), Corriente::Informacion},
        {QStringLiteral("reescrito"), Corriente::Reescrito},
    };
    const auto it = tabla.constFind(nombre);
    if (it == tabla.constEnd()) return false;
    if (fuera) *fuera = *it;
    return true;
}

// ── dónde vive el puente ────────────────────────────────────────────────────

QString PuentePowerShell::rutaDelPuente() {
    const QByteArray impuesta = qgetenv("LEMON_PSBRIDGE");
    if (!impuesta.isEmpty()) return QString::fromLocal8Bit(impuesta);

    const QString nombre = QStringLiteral("lemon-psbridge.exe");
    const QDir junto(QCoreApplication::applicationDirPath());

    // Instalado: en su carpeta, al lado de Lemon.
    const QStringList sitios = {
        junto.filePath(QStringLiteral("psbridge/") + nombre),
        junto.filePath(nombre),
        // Durante el desarrollo, donde lo deja `dotnet publish`.
        junto.filePath(QStringLiteral("../../psbridge/") + nombre),
    };
    for (const QString& sitio : sitios)
        if (QFileInfo::exists(sitio)) return QDir::cleanPath(sitio);

    return {};
}

bool PuentePowerShell::hayPuente() { return !rutaDelPuente().isEmpty(); }

// ── la vida del proceso ─────────────────────────────────────────────────────

PuentePowerShell::PuentePowerShell(QObject* padre) : QObject(padre) {
    qRegisterMetaType<lemon::Barra>();
    qRegisterMetaType<lemon::Corriente>();
    cargarElHistorial();
}

PuentePowerShell::~PuentePowerShell() { parar(); }

bool PuentePowerShell::enMarcha() const {
    return m_proceso && m_proceso->state() != QProcess::NotRunning;
}

bool PuentePowerShell::arrancar() {
    if (enMarcha()) return true;

    const QString exe = rutaDelPuente();
    if (exe.isEmpty()) {
        emit averia(QStringLiteral("Los comandos no están disponibles en esta "
                                   "instalación."));
        return false;
    }

    m_pendiente.clear();
    m_listo = false;
    m_corriendo = 0;

    m_proceso = std::make_unique<QProcess>();
    integracion::queNoSalgaConsola(m_proceso.get());
    // Lo que el puente escriba por su canal de errores no es salida del
    // usuario: se separa para que no se mezcle con lo que pidió.
    m_proceso->setProcessChannelMode(QProcess::SeparateChannels);
    m_proceso->setWorkingDirectory(QDir::homePath());

    connect(m_proceso.get(), &QProcess::readyReadStandardOutput, this,
            &PuentePowerShell::alLlegarDatos);
    connect(m_proceso.get(), &QProcess::finished, this,
            &PuentePowerShell::alTerminarElProceso);
    connect(m_proceso.get(), &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
        if (m_listo) return;  // ya se dirá al terminar
        emit averia(T(Txt::sesion_noSeAbre));
    });

    m_proceso->start(exe, QStringList());
    if (!m_proceso->waitForStarted(5000)) {
        m_proceso.reset();
        emit averia(T(Txt::sesion_noSeAbre));
        return false;
    }
    return true;
}

void PuentePowerShell::parar() {
    if (!m_proceso) return;

    if (m_proceso->state() != QProcess::NotRunning) {
        m_proceso->write("{\"orden\":\"salir\"}\n");
        m_proceso->closeWriteChannel();
        if (!m_proceso->waitForFinished(3000)) m_proceso->kill();
    }
    m_proceso.reset();

    m_estrenada = false;
    m_calentando = 0;
    if (m_listo) {
        m_listo = false;
        emit listoCambio(false);
    }
    m_corriendo = 0;
}

void PuentePowerShell::alTerminarElProceso(int codigo, QProcess::ExitStatus estado) {
    const bool eraInesperado = m_listo;
    m_listo = false;

    if (m_corriendo != 0) {
        // Quien esté esperando tiene que recibir un final igualmente.
        emit termino(m_corriendo, codigo == 0 ? 1 : codigo, 0, false);
        m_corriendo = 0;
    }

    emit listoCambio(false);

    if (eraInesperado && estado == QProcess::CrashExit)
        emit averia(QStringLiteral("La sesión de comandos se cerró sola. La próxima "
                                   "vez empieza de cero."));
}

// ── lo que llega ────────────────────────────────────────────────────────────

void PuentePowerShell::alLlegarDatos() {
    if (!m_proceso) return;

    m_pendiente += m_proceso->readAllStandardOutput();

    int corte;
    while ((corte = m_pendiente.indexOf('\n')) >= 0) {
        const QByteArray linea = m_pendiente.left(corte);
        m_pendiente.remove(0, corte + 1);
        if (!linea.trimmed().isEmpty()) procesarLinea(linea);
    }
}

void PuentePowerShell::procesarLinea(const QByteArray& cruda) {
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(cruda, &err);
    // Una línea que no se entiende se deja pasar: mejor perder un mensaje que
    // tirar la sesión entera.
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return;

    const QJsonObject o = doc.object();
    const QString clase = o.value(QStringLiteral("clase")).toString();

    // Lo que conteste el estreno no sale de aqui: nadie lo pidio.
    if (m_calentando != 0 && o.contains(QStringLiteral("id"))
        && static_cast<qint64>(o.value(QStringLiteral("id")).toDouble())
               == m_calentando) {
        if (clase == QLatin1String("fin")) {
            m_calentando = 0;
            m_estrenada = true;
        }
        return;
    }

    if (clase == QLatin1String("listo")) {
        m_listo = true;
        m_carpeta = o.value(QStringLiteral("carpeta")).toString();
        emit listoCambio(true);
        emit carpetaCambio(m_carpeta);
        return;
    }

    if (clase == QLatin1String("linea")) {
        Corriente f = Corriente::Salida;
        corrienteDesdeNombre(o.value(QStringLiteral("flujo")).toString(), &f);
        emit linea(static_cast<qint64>(o.value(QStringLiteral("id")).toDouble()), f,
                   o.value(QStringLiteral("texto")).toString());
        return;
    }

    if (clase == QLatin1String("progreso")) {
        Barra b;
        b.id = o.value(QStringLiteral("barra")).toInt();
        b.padre = o.value(QStringLiteral("padre")).toInt(-1);
        b.actividad = o.value(QStringLiteral("actividad")).toString();
        b.estado = o.value(QStringLiteral("estado")).toString();
        b.porcentaje = o.value(QStringLiteral("porcentaje")).toInt(-1);
        b.segundos = o.value(QStringLiteral("segundos")).toInt(-1);
        emit progreso(static_cast<qint64>(o.value(QStringLiteral("id")).toDouble()), b,
                      o.value(QStringLiteral("fin")).toBool());
        return;
    }

    if (clase == QLatin1String("fin")) {
        const qint64 id = static_cast<qint64>(o.value(QStringLiteral("id")).toDouble());
        if (m_corriendo == id) m_corriendo = 0;
        emit termino(id, o.value(QStringLiteral("codigo")).toInt(),
                     static_cast<qint64>(o.value(QStringLiteral("ms")).toDouble()),
                     o.value(QStringLiteral("cancelado")).toBool());
        return;
    }

    if (clase == QLatin1String("carpeta")) {
        const QString ruta = o.value(QStringLiteral("ruta")).toString();
        if (ruta == m_carpeta) return;
        m_carpeta = ruta;
        emit carpetaCambio(m_carpeta);
        return;
    }

    if (clase == QLatin1String("averia")) {
        emit averia(o.value(QStringLiteral("texto")).toString());
        return;
    }
}

// ── lo que se manda ─────────────────────────────────────────────────────────

qint64 PuentePowerShell::ejecutar(const QString& texto) {
    if (!enMarcha() || !m_listo) return 0;
    if (texto.trimmed().isEmpty()) return 0;

    const qint64 id = m_siguienteId++;
    m_corriendo = id;

    QJsonObject o;
    o.insert(QStringLiteral("orden"), QStringLiteral("ejecutar"));
    o.insert(QStringLiteral("id"), static_cast<double>(id));
    o.insert(QStringLiteral("texto"), texto);

    m_proceso->write(QJsonDocument(o).toJson(QJsonDocument::Compact));
    m_proceso->write("\n");
    return id;
}

// Estrenar la sesion, sin que se note.
//
// **No toca `m_corriendo`** a proposito: para todo lo demas la sesion sigue
// libre. Si mientras se estrena llega un comando de verdad, el puente los hace
// en orden y el de verdad sale el segundo, que es el barato.
void PuentePowerShell::calentar() {
    if (m_estrenada || m_calentando != 0) return;
    if (!enMarcha() || !m_listo) return;

    m_calentando = m_siguienteId++;

    QJsonObject o;
    o.insert(QStringLiteral("orden"), QStringLiteral("ejecutar"));
    o.insert(QStringLiteral("id"), static_cast<double>(m_calentando));
    // Lo mas barato que se puede pedir y que no deja nada detras: ni escribe,
    // ni lee, ni cambia de carpeta.
    o.insert(QStringLiteral("texto"), QStringLiteral("$null"));

    m_proceso->write(QJsonDocument(o).toJson(QJsonDocument::Compact));
    m_proceso->write("\n");
}

void PuentePowerShell::cancelar(qint64 id) {
    if (!enMarcha()) return;

    QJsonObject o;
    o.insert(QStringLiteral("orden"), QStringLiteral("cancelar"));
    o.insert(QStringLiteral("id"), static_cast<double>(id));
    m_proceso->write(QJsonDocument(o).toJson(QJsonDocument::Compact));
    m_proceso->write("\n");
}

// ── el historial ────────────────────────────────────────────────────────────

QString PuentePowerShell::rutaDelHistorial() {
    return QDir(Ajustes::carpetaDatos()).filePath(QStringLiteral("comandos.txt"));
}

void PuentePowerShell::recordar(const QString& comando) {
    const QString limpio = comando.trimmed();
    if (limpio.isEmpty()) return;

    // Repetir el mismo comando no llena el historial de copias.
    m_historial.removeAll(limpio);
    m_historial.prepend(limpio);
    while (m_historial.size() > kCuantosRecordar) m_historial.removeLast();

    if (m_guardarHistorial) guardarElHistorial();
}

void PuentePowerShell::olvidarElHistorial() {
    m_historial.clear();
    QFile::remove(rutaDelHistorial());
}

void PuentePowerShell::cargarElHistorial() {
    QFile f(rutaDelHistorial());
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return;

    // Una línea por comando; los saltos de línea de dentro van escapados, para
    // que un comando de varias líneas siga siendo uno solo.
    while (!f.atEnd() && m_historial.size() < kCuantosRecordar) {
        QString linea = QString::fromUtf8(f.readLine()).trimmed();
        if (linea.isEmpty()) continue;
        linea.replace(QLatin1String("\\n"), QLatin1String("\n"));
        linea.replace(QLatin1String("\\\\"), QLatin1String("\\"));
        m_historial.append(linea);
    }
}

void PuentePowerShell::guardarElHistorial() const {
    QDir().mkpath(Ajustes::carpetaDatos());

    QSaveFile f(rutaDelHistorial());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;

    for (const QString& c : m_historial) {
        QString linea = c;
        linea.replace(QLatin1Char('\\'), QLatin1String("\\\\"));
        linea.replace(QLatin1Char('\n'), QLatin1String("\\n"));
        f.write(linea.toUtf8());
        f.write("\n");
    }
    f.commit();
}

}  // namespace lemon
