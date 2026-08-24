#include "lemon/RegistroDeAcciones.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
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
    linea.insert(QStringLiteral("user"), qEnvironmentVariable("USERNAME"));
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
