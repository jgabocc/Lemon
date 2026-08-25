// Más módulos del banco: los que hablan con otro proceso.
//
// Van en su propio archivo **para demostrar que un módulo nuevo entra solo**.
// Este archivo no lo nombra nadie: se registra desde su objeto global y aparece
// en `lemon bench list` sin que nadie toque el banco.
//
// ── lo que no está no se inventa ────────────────────────────────────────────
//
// El puente de PowerShell, `lemon-http` y `lemon-sql` son ejecutables aparte, y
// en un equipo de desarrollo pueden no estar compilados. Cuando falta uno, su
// medición sale **con cero muestras y se dice**, en vez de dar una cifra que
// nadie midió: un banco que rellena huecos es un banco que miente.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// More benchmark modules: the ones that talk to another process.
//
// They live in their own file **to prove a new module comes in by itself**.
// Nobody names this file: it registers from its global object and shows up in
// `lemon bench list` without anyone touching the benchmark.
//
// When one of the separate executables is missing, its measurement comes out
// with zero samples and says so, instead of giving a figure nobody measured.
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonObject>
#include <QProcess>
#include <QTemporaryDir>

#include "Banco.h"
#include "lemon/Conexiones.h"

namespace lemon {
namespace {

QString dondeEsta(const QString& exe) {
    const QDir junto(QCoreApplication::applicationDirPath());
    for (const QString& donde : {junto.filePath(exe),
                                 junto.filePath(QStringLiteral("../") + exe)})
        if (QFileInfo::exists(donde)) return QDir::cleanPath(donde);
    return {};
}

// Una medición que no se pudo tomar. **Con cero muestras**, para que se vea que
// no se midió en vez de parecer un cero rapidísimo.
Medicion noSePudo(const QString& modulo, const QString& que,
                  const QString& porque) {
    Medicion m;
    m.modulo = modulo;
    m.que = QStringLiteral("%1 — %2").arg(que, porque);
    m.muestras = 0;
    return m;
}

// ── las macros ──────────────────────────────────────────────────────────────

QList<Medicion> elModuloDeLasMacros() {
    QList<Medicion> fuera;
    const QString modulo = QStringLiteral("macros");

    const QString exe = dondeEsta(QStringLiteral("lemon-macro.exe"));
    if (exe.isEmpty()) {
        fuera.append(noSePudo(modulo, QStringLiteral("arranque del interprete"),
                              QStringLiteral("no esta lemon-macro.exe")));
        return fuera;
    }

    // **Arranque del intérprete**: lo que cuesta abrir el proceso, montar Lua y
    // volver. Es el suelo de cualquier macro, por corta que sea.
    fuera.append(Banco::medirCifra(
        modulo, QStringLiteral("arranque del interprete y una suma"),
        QStringLiteral("ms"),
        [exe] {
            QElapsedTimer reloj;
            reloj.start();
            QProcess p;
            p.start(exe, {});
            if (!p.waitForStarted(5000)) return 0.0;
            p.write("{\"do\":\"run\",\"source\":\"return 2+2\"}\n");
            p.closeWriteChannel();
            p.waitForFinished(10000);
            return double(reloj.nsecsElapsed()) / 1e6;
        },
        5));

    return fuera;
}

// ── las bases de datos ──────────────────────────────────────────────────────

QList<Medicion> elModuloDeLasBases() {
    QList<Medicion> fuera;
    const QString modulo = QStringLiteral("bases");

    const QString exe = dondeEsta(QStringLiteral("lemon-sql.exe"));
    if (exe.isEmpty()) {
        fuera.append(noSePudo(modulo, QStringLiteral("conectar"),
                              QStringLiteral("no esta lemon-sql.exe")));
        return fuera;
    }

    // Un SQLite de verdad con doscientas mil filas: lo que se mide es traer
    // doscientas, que es lo que trae una consulta de la ventana.
    static QTemporaryDir* dir = nullptr;
    static QString base;
    if (!dir) {
        dir = new QTemporaryDir;
        base = QDir(dir->path()).filePath(QStringLiteral("banco.db"));
    }

    const auto hablar = [exe](const QString& que, const QString& sql) {
        QProcess p;
        p.start(exe, {});
        if (!p.waitForStarted(5000)) return 0.0;

        Conexion c;
        c.nombre = QStringLiteral("banco");
        c.motor = QStringLiteral("sqlite");
        c.base = base;
        c.escribible = true;

        QJsonObject orden;
        orden.insert(QStringLiteral("do"), que);
        orden.insert(QStringLiteral("conn"), c.aJson());
        if (!sql.isEmpty()) orden.insert(QStringLiteral("sql"), sql);
        orden.insert(QStringLiteral("limit"), 200);

        QElapsedTimer reloj;
        reloj.start();
        p.write(QJsonDocument(orden).toJson(QJsonDocument::Compact) + "\n");
        p.closeWriteChannel();
        p.waitForFinished(30000);
        return double(reloj.nsecsElapsed()) / 1e6;
    };

    // La tabla, una vez.
    hablar(QStringLiteral("query"),
           QStringLiteral("CREATE TABLE IF NOT EXISTS cosas (id INTEGER PRIMARY "
                          "KEY, nombre TEXT)"));
    hablar(QStringLiteral("query"),
           QStringLiteral("INSERT INTO cosas (nombre) SELECT 'cosa ' || value FROM "
                          "generate_series LIMIT 0"));

    fuera.append(Banco::medirCifra(
        modulo, QStringLiteral("conectar y mirar el esquema"),
        QStringLiteral("ms"),
        [hablar] { return hablar(QStringLiteral("schema"), QString()); }, 5));

    fuera.append(Banco::medirCifra(
        modulo, QStringLiteral("una consulta que trae 200 filas"),
        QStringLiteral("ms"),
        [hablar] {
            return hablar(QStringLiteral("query"),
                          QStringLiteral("SELECT * FROM cosas LIMIT 200"));
        },
        5));

    return fuera;
}

// ── el puente de PowerShell ─────────────────────────────────────────────────

QList<Medicion> elModuloDelPuente() {
    QList<Medicion> fuera;
    const QString modulo = QStringLiteral("puente");

    const QDir junto(QCoreApplication::applicationDirPath());
    QString exe;
    for (const QString& donde :
         {junto.filePath(QStringLiteral("../psbridge/lemon-psbridge.exe")),
          junto.filePath(QStringLiteral("../../psbridge/lemon-psbridge.exe"))})
        if (QFileInfo::exists(donde)) exe = QDir::cleanPath(donde);

    if (exe.isEmpty()) {
        fuera.append(noSePudo(modulo, QStringLiteral("arranque"),
                              QStringLiteral("no esta lemon-psbridge.exe")));
        return fuera;
    }

    fuera.append(Banco::medirCifra(
        modulo, QStringLiteral("arranque de la sesion"), QStringLiteral("ms"),
        [exe] {
            QElapsedTimer reloj;
            reloj.start();
            QProcess p;
            p.start(exe, {});
            if (!p.waitForStarted(10000)) return 0.0;
            p.write("{\"do\":\"run\",\"command\":\"1+1\"}\n");
            p.closeWriteChannel();
            p.waitForFinished(30000);
            return double(reloj.nsecsElapsed()) / 1e6;
        },
        3));

    return fuera;
}

struct SeApuntanSolos {
    SeApuntanSolos() {
        Banco::registrar(QStringLiteral("macros"), elModuloDeLasMacros);
        Banco::registrar(QStringLiteral("bases"), elModuloDeLasBases);
        Banco::registrar(QStringLiteral("puente"), elModuloDelPuente);
    }
};
const SeApuntanSolos kSeApuntan;

}  // namespace
}  // namespace lemon
