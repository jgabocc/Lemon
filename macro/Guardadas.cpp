#include "Guardadas.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTextStream>

#include <algorithm>

namespace lemon {
namespace {

// El nombre que se enseña sale de la primera línea de comentario que no sea la
// de los permisos. Es lo que la gente escribe de todos modos:
//
//     -- Ordenar las descargas
//     -- requires: read, move
QString nombreQueSeEnsena(const QString& fuente, const QString& siNo) {
    for (const QString& cruda : fuente.split(QLatin1Char('\n'))) {
        const QString linea = cruda.trimmed();
        if (linea.isEmpty()) continue;
        if (!linea.startsWith(QStringLiteral("--"))) break;
        const QString sinGuiones = linea.mid(2).trimmed();
        if (sinGuiones.isEmpty()) continue;
        // La de permisos no es el nombre.
        if (sinGuiones.startsWith(QStringLiteral("requires:"), Qt::CaseInsensitive)
            || sinGuiones.startsWith(QStringLiteral("necesita:"), Qt::CaseInsensitive))
            continue;
        return sinGuiones;
    }
    return siNo;
}

}  // namespace

QString Guardadas::carpeta() {
    const QByteArray forzada = qgetenv("LEMON_DATA_DIR");
    const QString raiz = forzada.isEmpty()
                             ? QDir(QString::fromLocal8Bit(qgetenv("ProgramData")))
                                   .filePath(QStringLiteral("Lemon"))
                             : QString::fromLocal8Bit(forzada);
    return QDir(raiz).filePath(QStringLiteral("macros"));
}

QString Guardadas::idDe(const QString& nombre) {
    QString limpio;
    for (const QChar c : nombre.normalized(QString::NormalizationForm_KD)) {
        if (c.isLetterOrNumber() && c.unicode() < 128) {
            limpio += c.toLower();
        } else if (c.isSpace() || c == QLatin1Char('-') || c == QLatin1Char('_')) {
            if (!limpio.isEmpty() && !limpio.endsWith(QLatin1Char('-')))
                limpio += QLatin1Char('-');
        }
    }
    while (limpio.endsWith(QLatin1Char('-'))) limpio.chop(1);
    return limpio.left(60);
}

Macro Guardadas::leerDe(const QString& ruta) {
    Macro m;
    QFile f(ruta);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return m;

    QTextStream in(&f);
    in.setEncoding(QStringConverter::Utf8);
    m.fuente = in.readAll();
    m.ruta = QDir::toNativeSeparators(ruta);
    m.id = QFileInfo(ruta).completeBaseName();
    m.nombre = nombreQueSeEnsena(m.fuente, m.id);
    m.pide = loQuePideLaMacro(m.fuente);
    return m;
}

QList<Macro> Guardadas::todas() {
    QList<Macro> fuera;
    const QDir donde(carpeta());
    if (!donde.exists()) return fuera;

    for (const QFileInfo& f : donde.entryInfoList({QStringLiteral("*.lua")},
                                                  QDir::Files, QDir::Name)) {
        const Macro m = leerDe(f.absoluteFilePath());
        if (m.vale()) fuera.append(m);
    }
    std::sort(fuera.begin(), fuera.end(), [](const Macro& a, const Macro& b) {
        return a.nombre.localeAwareCompare(b.nombre) < 0;
    });
    return fuera;
}

Macro Guardadas::porId(const QString& id) {
    if (id.trimmed().isEmpty()) return {};
    const QString ruta =
        QDir(carpeta()).filePath(id + QStringLiteral(".lua"));
    if (!QFileInfo::exists(ruta)) return {};
    return leerDe(ruta);
}

Macro Guardadas::guardar(const QString& id, const QString& fuente,
                         QString* porque) {
    // **Lo primero: los permisos.** Una macro con uno mal escrito no se guarda.
    const LoQuePide pide = loQuePideLaMacro(fuente);
    if (!pide.vale()) {
        if (porque) *porque = pide.noSeReconocen.join(QStringLiteral(", "));
        return {};
    }

    QString cual = id.trimmed();
    if (cual.isEmpty()) cual = idDe(nombreQueSeEnsena(fuente, QString()));
    if (cual.isEmpty()) cual = QStringLiteral("macro");

    QDir().mkpath(carpeta());
    const QString ruta = QDir(carpeta()).filePath(cual + QStringLiteral(".lua"));

    QFile f(ruta);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        if (porque) *porque = ruta;
        return {};
    }
    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);
    out << fuente;
    f.close();

    return leerDe(ruta);
}

bool Guardadas::borrar(const QString& id) {
    if (id.trimmed().isEmpty()) return false;
    return QFile::remove(QDir(carpeta()).filePath(id + QStringLiteral(".lua")));
}

}  // namespace lemon
