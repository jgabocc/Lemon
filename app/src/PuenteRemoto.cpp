#include "PuenteRemoto.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>

#include "lemon/Indice.h"
#include "lemon/plataforma/IntegracionWindows.h"

namespace lemon {
namespace {

// De una entrada contada por el motor a una del índice.
//
// El **volumen** de algo remoto es su recurso, no una letra: así todo lo que
// trabaja por volumen —contar, vaciar, rehacer— sigue funcionando sin saber que
// hay red de por medio.
Entrada comoEntrada(const QJsonObject& o) {
    Entrada e;
    e.ruta = QDir::toNativeSeparators(o.value(QStringLiteral("path")).toString());
    e.nombre = o.value(QStringLiteral("name")).toString();
    e.origen = o.value(QStringLiteral("from")).toString();
    e.volumen = e.origen;
    e.tipo = o.value(QStringLiteral("folder")).toBool() ? TipoEntrada::Carpeta
                                                        : TipoEntrada::Archivo;
    if (!e.esCarpeta()) {
        e.tamano = qint64(o.value(QStringLiteral("size")).toDouble(-1));
        e.extension = o.value(QStringLiteral("ext")).toString();
    }
    const QString creado = o.value(QStringLiteral("created")).toString();
    if (!creado.isEmpty())
        e.creado = QDateTime::fromString(creado, Qt::ISODate).toUTC();
    const QString tocado = o.value(QStringLiteral("modified")).toString();
    if (!tocado.isEmpty())
        e.modificado = QDateTime::fromString(tocado, Qt::ISODate).toUTC();

    // **La identidad de algo remoto es donde esta.**
    //
    // El indice tiene un indice unico sobre `(volumen, ref)`, y `ref` es el
    // numero de referencia del archivo en NTFS: por SMB no llega. Dejandolo en
    // cero, todo lo remoto compartia identidad y cada entrada nueva reemplazaba
    // a la anterior: al final quedaba **una sola fila** por recurso.
    //
    // Costo una tarde encontrarlo porque el motor contaba bien, el puente metia
    // bien, y la tabla se quedaba con la ultima sin decir nada. Se usa el numero
    // de la ruta, que es estable entre barridos -asi un barrido de
    // reconciliacion actualiza la fila en vez de duplicarla- y distinto para
    // cada sitio.
    e.ref = Indice::numeroDeLaRuta(e.ruta);
    e.refPadre = Indice::numeroDeLaRuta(e.carpetaContenedora());
    return e;
}

}  // namespace

PuenteRemoto::PuenteRemoto(Indice& indice, QObject* padre)
    : QObject(padre), m_indice(indice) {}

PuenteRemoto::~PuenteRemoto() { parar(); }

QString PuenteRemoto::rutaDelProceso() {
    const QByteArray impuesta = qgetenv("LEMON_REMOTO");
    if (!impuesta.isEmpty()) return QString::fromLocal8Bit(impuesta);

    const QString nombre = QStringLiteral("lemon-remoto.exe");
    const QDir junto(QCoreApplication::applicationDirPath());
    for (const QString& donde : {junto.filePath(nombre),
                                 junto.filePath(QStringLiteral("../") + nombre)})
        if (QFileInfo::exists(donde)) return QDir::cleanPath(donde);
    return {};
}

bool PuenteRemoto::hayProceso() { return !rutaDelProceso().isEmpty(); }

bool PuenteRemoto::enMarcha() const {
    return m_proceso && m_proceso->state() != QProcess::NotRunning;
}

void PuenteRemoto::parar() {
    if (!m_proceso) return;

    QProcess* viejo = m_proceso.release();
    viejo->disconnect(this);

    // Se le pide que pare por su entrada, que es como se para de verdad: matar
    // el proceso a mitad de un barrido deja el índice con media carpeta.
    if (viejo->state() != QProcess::NotRunning) {
        viejo->write("{\"do\":\"stop\"}\n");
        viejo->closeWriteChannel();
    }
    connect(viejo, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            viejo, &QObject::deleteLater);
    if (viejo->state() != QProcess::NotRunning) {
        // Y si en dos segundos no se fue, se le insiste. No se espera aquí: la
        // ventana no puede quedarse quieta porque un servidor tarde.
        QTimer::singleShot(2000, viejo, [viejo] {
            if (viejo->state() != QProcess::NotRunning) viejo->kill();
        });
    } else {
        viejo->deleteLater();
    }
    m_caidos.clear();
}

bool PuenteRemoto::mirar(const QStringList& carpetas) {
    parar();
    m_carpetas = carpetas;
    if (carpetas.isEmpty()) return true;

    const QString exe = rutaDelProceso();
    if (exe.isEmpty()) return false;

    m_proceso = std::make_unique<QProcess>();
    integracion::queNoSalgaConsola(m_proceso.get());
    m_proceso->setProcessChannelMode(QProcess::SeparateChannels);
    connect(m_proceso.get(), &QProcess::readyReadStandardOutput, this,
            &PuenteRemoto::alLlegarDatos);
    m_proceso->start(exe, {});
    if (!m_proceso->waitForStarted(5000)) {
        m_proceso.reset();
        return false;
    }

    QJsonObject orden;
    orden.insert(QStringLiteral("do"), QStringLiteral("watch"));
    QJsonArray cuales;
    for (const QString& c : carpetas) cuales.append(c);
    orden.insert(QStringLiteral("folders"), cuales);
    m_proceso->write(QJsonDocument(orden).toJson(QJsonDocument::Compact) + "\n");
    return true;
}

bool PuenteRemoto::estaCaido(const QString& origen) const {
    if (origen.isEmpty()) return false;
    for (const QString& c : m_caidos)
        if (c.startsWith(origen, Qt::CaseInsensitive)
            || origen.startsWith(c, Qt::CaseInsensitive))
            return true;
    return false;
}

void PuenteRemoto::alLlegarDatos() {
    if (!m_proceso) return;
    m_pendiente += m_proceso->readAllStandardOutput();

    int corte = 0;
    while ((corte = m_pendiente.indexOf('\n')) >= 0) {
        const QByteArray linea = m_pendiente.left(corte);
        m_pendiente.remove(0, corte + 1);
        if (!linea.trimmed().isEmpty()) procesarLinea(linea);
    }
}

void PuenteRemoto::procesarLinea(const QByteArray& cruda) {
    ++m_lineas;
    const QJsonObject o = QJsonDocument::fromJson(cruda).object();

    if (o.contains(QStringLiteral("lost"))) {
        m_caidos.insert(o.value(QStringLiteral("lost")).toString());
        emit cambioLaDisponibilidad();
        return;
    }
    if (o.contains(QStringLiteral("back"))) {
        m_caidos.remove(o.value(QStringLiteral("back")).toString());
        emit cambioLaDisponibilidad();
        return;
    }

    const bool esBarrido = o.contains(QStringLiteral("scanned"));
    if (!esBarrido && !o.contains(QStringLiteral("changed"))) return;

    // Lo que vuelve a estar deja de estar caído en cuanto cuenta algo.
    const QString carpeta = esBarrido
                                ? o.value(QStringLiteral("scanned")).toString()
                                : o.value(QStringLiteral("changed")).toString();
    if (m_caidos.remove(carpeta)) emit cambioLaDisponibilidad();

    const QJsonArray entran = o.value(QStringLiteral("entries")).toArray();
    const QJsonArray salen = o.value(QStringLiteral("gone")).toArray();
    if (entran.isEmpty() && salen.isEmpty()) {
        if (esBarrido && o.value(QStringLiteral("done")).toBool()) emit huboCambios();
        return;
    }

    QStringList rutasPorLeer;
    QStringList rutasQueEntran;
    if (!entran.isEmpty() && m_indice.comenzarLote()) {
        for (const QJsonValue& v : entran) {
            const Entrada e = comoEntrada(v.toObject());
            if (e.ruta.isEmpty()) continue;
            m_indice.anadir(e);
            // Y si se pidio leer lo de dentro, se apunta. **Solo se apunta**:
            // abrir el archivo por la red aqui meteria una espera de red dentro
            // de la vuelta del puente, que puede traer dos mil entradas.
            rutasQueEntran.append(e.ruta);
            ++m_metidas;
            m_ultima = e.ruta;
            if (m_leerContenido && !e.esCarpeta()) rutasPorLeer.append(e.ruta);
        }
        m_indice.terminarLote();
    }
    // Lo que sale: primero su número, que después ya no está.
    QList<qint64> idsQueSalen;
    for (const QJsonValue& v : salen) {
        const Entrada vieja = m_indice.porRuta(v.toString());
        if (vieja.id != 0) idsQueSalen.append(vieja.id);
        m_indice.quitarPorRuta(v.toString());
    }
    for (const QString& r : rutasPorLeer) m_indice.apuntarParaReleer(r);

    // Y las que entran, releídas para saber con qué número quedaron.
    QList<Entrada> queEntraron;
    queEntraron.reserve(rutasQueEntran.size());
    for (const QString& r : rutasQueEntran) {
        const Entrada puesta = m_indice.porRuta(r);
        if (puesta.id != 0) queEntraron.append(puesta);
    }

    if (!idsQueSalen.isEmpty()) emit salieron(idsQueSalen);
    if (!queEntraron.isEmpty()) emit entraron(queEntraron);
    emit huboCambios();
}

}  // namespace lemon
