#include "lemon/RegistroDeAcciones.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QCryptographicHash>
#include <QJsonArray>
#include <QSysInfo>

#include "lemon/Ajustes.h"

namespace lemon {

RegistroDeAcciones& RegistroDeAcciones::elDelProceso() {
    static RegistroDeAcciones suyo;
    return suyo;
}

QString RegistroDeAcciones::carpeta() {
    return QDir(Ajustes::carpetaDatos()).filePath(QStringLiteral("registro"));
}

QString RegistroDeAcciones::comoSeLlama(Que que) {
    switch (que) {
        case Que::Comando: return QStringLiteral("command");
        case Que::ALaPapelera: return QStringLiteral("trash");
        case Que::Borrado: return QStringLiteral("delete");
        case Que::Movido: return QStringLiteral("move");
        case Que::Abierto: return QStringLiteral("open");
        case Que::Macro: return QStringLiteral("macro");
        case Que::Portapapeles: return QStringLiteral("clipboard");
        // **Lo que se pregunto, nunca lo que contesto.** Quien, cuando, que
        // conexion y que sentencia es lo que hace falta para saber quien toco
        // que; las filas son datos de clientes y no van a un archivo de
        // registro.
        case Que::Consulta: return QStringLiteral("query");
        // Verbo, direccion, entorno y codigo. **El cuerpo no**: ahi van datos
        // de clientes, y un registro de auditoria no es sitio para ellos.
        case Que::Peticion: return QStringLiteral("request");
    }
    return QStringLiteral("other");
}

void RegistroDeAcciones::establecerCuantosDias(int dias) {
    // Con tope y sin cero: un registro sin caducidad es un problema esperando, y
    // uno de cero días es un archivo que se escribe y se borra en el acto.
    m_dias = qBound(1, dias, 3650);
}

QString RegistroDeAcciones::archivoDe(const QDate& dia) const {
    const QString base = dia.toString(QStringLiteral("yyyy-MM-dd"));
    const QDir donde(carpeta());

    // Al pasar el tope se sigue en otro del mismo dia. **No se pisa lo de antes
    // ni se deja de apuntar**: un registro que se calla cuando se llena es peor
    // que no tenerlo, porque nadie se entera de que falta la mitad.
    const qint64 tope = qint64(m_topeMB) * 1024 * 1024;
    QString suyo = donde.filePath(base + QStringLiteral(".jsonl"));
    for (int parte = 2; parte < 1000; ++parte) {
        if (QFileInfo(suyo).size() < tope) break;
        suyo = donde.filePath(base + QStringLiteral(".%1.jsonl").arg(parte));
    }
    return suyo;
}

bool RegistroDeAcciones::apuntar(Que que, const QString& sobre,
                                 const QString& detalle) {
    if (!m_encendido) return true;   // apagado no es un fallo

    if (!QDir().mkpath(carpeta())) return false;

    QJsonObject linea;
    linea.insert(QStringLiteral("when"),
                 QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    linea.insert(QStringLiteral("user"), comoSeLlamaElUsuario());
    linea.insert(QStringLiteral("host"), QSysInfo::machineHostName());
    linea.insert(QStringLiteral("what"), comoSeLlama(que));
    linea.insert(QStringLiteral("on"), sobre);
    if (!detalle.isEmpty()) linea.insert(QStringLiteral("with"), detalle);

    QFile f(archivoDe(QDate::currentDate()));
    if (!f.open(QIODevice::Append | QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(linea).toJson(QJsonDocument::Compact));
    f.write("\n");
    f.close();
    return true;
}

// El usuario, con nombre o con seudonimo.
//
// El seudonimo es el resumen de «usuario@equipo»: el mismo usuario da siempre el
// mismo identificador, dos usuarios distintos dan identificadores distintos, y
// del identificador no se vuelve al nombre. Es lo que pide una empresa europea
// que quiera poder responder por el registro sin llevar el nombre de nadie
// escrito en cada linea.
QString RegistroDeAcciones::comoSeLlamaElUsuario() const {
    const QString suyo = qEnvironmentVariable("USERNAME");
    if (!m_seudonimo) return suyo;
    return resumenDe((suyo + QLatin1Char('@') + QSysInfo::machineHostName())
                         .toUtf8());
}

QString RegistroDeAcciones::resumenDe(const QByteArray& que) {
    // Doce caracteres. Bastan para saber si dos cosas copiadas eran la misma y
    // **no bastan para volver atras**, que es justo lo que se quiere: el
    // resumen entero de un texto corto se puede romper probando.
    return QString::fromLatin1(
        QCryptographicHash::hash(que, QCryptographicHash::Sha256).toHex().left(12));
}

bool RegistroDeAcciones::apuntarDelPortapapeles(const DelPortapapeles& que) {
    if (!m_encendido) return true;
    if (!QDir().mkpath(carpeta())) return false;

    QJsonObject linea;
    linea.insert(QStringLiteral("when"),
                 QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    linea.insert(QStringLiteral("user"), comoSeLlamaElUsuario());
    linea.insert(QStringLiteral("host"), QSysInfo::machineHostName());
    linea.insert(QStringLiteral("what"), comoSeLlama(Que::Portapapeles));
    linea.insert(QStringLiteral("kind"), que.clase);
    linea.insert(QStringLiteral("size"), double(que.tamano));
    if (!que.aplicacion.isEmpty())
        linea.insert(QStringLiteral("from"), que.aplicacion);
    if (!que.resumen.isEmpty())
        linea.insert(QStringLiteral("digest"), que.resumen);
    if (!que.extensiones.isEmpty()) {
        QJsonArray cuales;
        for (const QString& e : que.extensiones) cuales.append(e);
        linea.insert(QStringLiteral("extensions"), cuales);
    }
    if (!que.clasificacion.isEmpty())
        linea.insert(QStringLiteral("matched"), que.clasificacion);
    if (que.bloqueado) linea.insert(QStringLiteral("blocked"), true);

    QFile f(archivoDe(QDate::currentDate()));
    if (!f.open(QIODevice::Append | QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(linea).toJson(QJsonDocument::Compact));
    f.write("\n");
    f.close();
    return true;
}

int RegistroDeAcciones::quitarLoDe(const QString& usuario) {
    int cuantas = 0;
    for (const QString& archivo : archivos()) {
        QFile f(archivo);
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QStringList lineas = QString::fromUtf8(f.readAll())
                                       .split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        f.close();

        QStringList quedan;
        for (const QString& l : lineas) {
            const QJsonObject o = QJsonDocument::fromJson(l.toUtf8()).object();
            if (o.value(QStringLiteral("user")).toString() == usuario)
                ++cuantas;
            else
                quedan.append(l);
        }
        if (quedan.size() == lineas.size()) continue;

        // Se reescribe entero. Un archivo de un dia son unas pocas miles de
        // lineas; borrar por dentro dejaria huecos y un formato mas fragil.
        if (quedan.isEmpty()) {
            QFile::remove(archivo);
            continue;
        }
        QFile fuera(archivo);
        if (!fuera.open(QIODevice::WriteOnly | QIODevice::Truncate)) continue;
        fuera.write(quedan.join(QLatin1Char('\n')).toUtf8());
        fuera.write("\n");
        fuera.close();
    }
    return cuantas;
}

QString RegistroDeAcciones::exportarLoDe(const QString& usuario) const {
    QStringList suyas;
    for (const QString& archivo : archivos()) {
        QFile f(archivo);
        if (!f.open(QIODevice::ReadOnly)) continue;
        for (const QString& l : QString::fromUtf8(f.readAll())
                                    .split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
            const QJsonObject o = QJsonDocument::fromJson(l.toUtf8()).object();
            if (usuario.isEmpty()
                || o.value(QStringLiteral("user")).toString() == usuario)
                suyas.append(l);
        }
    }
    return suyas.join(QLatin1Char('\n'));
}

QStringList RegistroDeAcciones::archivos() const {
    QStringList fuera;
    const QDir donde(carpeta());
    if (!donde.exists()) return fuera;
    for (const QFileInfo& f : donde.entryInfoList({QStringLiteral("*.jsonl")},
                                                  QDir::Files, QDir::Name))
        fuera.prepend(f.absoluteFilePath());
    return fuera;
}

int RegistroDeAcciones::limpiarLoViejo() {
    const QDir donde(carpeta());
    if (!donde.exists()) return 0;

    // Por la fecha del **nombre**, no por la del archivo: la fecha del archivo
    // la cambia cualquier copia de seguridad, y entonces el tope de retención
    // dejaría de significar lo que dice.
    const QDate limite = QDate::currentDate().addDays(-m_dias);
    int cuantos = 0;
    for (const QFileInfo& f : donde.entryInfoList({QStringLiteral("*.jsonl")},
                                                  QDir::Files)) {
        const QDate suya = QDate::fromString(
            f.completeBaseName().left(10),
                                             QStringLiteral("yyyy-MM-dd"));
        if (!suya.isValid() || suya >= limite) continue;
        if (QFile::remove(f.absoluteFilePath())) ++cuantos;
    }
    return cuantos;
}

}  // namespace lemon
