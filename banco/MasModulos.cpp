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

#ifdef Q_OS_WIN
#include <windows.h>
#include <psapi.h>
#endif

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
    // Tres alturas porque hay tres sitios desde los que se llama: la ventana
    // —`bin\lemon.exe`—, la consola —`bin\cli\lemon.exe`, que vive un piso mas
    // abajo porque se llama igual que la ventana— y las pruebas.
    for (const QString& donde :
         {junto.filePath(QStringLiteral("../psbridge/lemon-psbridge.exe")),
          junto.filePath(QStringLiteral("../../psbridge/lemon-psbridge.exe")),
          junto.filePath(QStringLiteral("../../../psbridge/lemon-psbridge.exe"))})
        if (QFileInfo::exists(donde)) exe = QDir::cleanPath(donde);

    if (exe.isEmpty()) {
        fuera.append(noSePudo(modulo, QStringLiteral("arranque"),
                              QStringLiteral("no esta lemon-psbridge.exe")));
        return fuera;
    }

    // Esperar a que salga una linea con esa clase. El puente habla NDJSON: una
    // linea, un mensaje.
    const auto esperarClase = [](QProcess& p, const char* clase, int topeMs) {
        const QByteArray marca = QByteArray("\"clase\":\"") + clase + '"';
        QByteArray traido;
        QElapsedTimer reloj;
        reloj.start();
        while (reloj.elapsed() < topeMs) {
            if (!p.waitForReadyRead(topeMs)) break;
            traido += p.readAllStandardOutput();
            if (traido.contains(marca)) return true;
        }
        return false;
    };

    // -- lo que se paga por levantarla ---------------------------------------
    //
    // Hasta que el puente dice «listo», que es cuando ya se le puede escribir.
    // **Esto es lo unico adelantable**: si se levanta mientras Lemon no hace
    // nada, quien escribe el primer comando no lo espera.
    fuera.append(Banco::medirCifra(
        modulo, QStringLiteral("arranque hasta listo"), QStringLiteral("ms"),
        [exe, esperarClase] {
            QElapsedTimer reloj;
            reloj.start();
            QProcess p;
            p.start(exe, {});
            if (!p.waitForStarted(10000)) return 0.0;
            const bool listo = esperarClase(p, "listo", 30000);
            const double ms = double(reloj.nsecsElapsed()) / 1e6;
            p.write("{\"orden\":\"salir\"}\n");
            p.closeWriteChannel();
            if (!p.waitForFinished(5000)) p.kill();
            return listo ? ms : 0.0;
        },
        3));

    // -- y lo que cuesta un comando con la sesion ya en pie ------------------
    //
    // **Esto no se puede adelantar**: es lo que espera de verdad quien pulsa
    // Enter una vez que el arranque esta pagado. Sin esta cifra no se sabe si
    // adelantar el arranque arregla algo o solo lo mueve de sitio.
    fuera.append(Banco::medirCifra(
        modulo, QStringLiteral("un comando con la sesion en pie"),
        QStringLiteral("ms"),
        [exe, esperarClase] {
            QProcess p;
            p.start(exe, {});
            if (!p.waitForStarted(10000)) return 0.0;
            if (!esperarClase(p, "listo", 30000)) return 0.0;

            QElapsedTimer reloj;
            reloj.start();
            p.write("{\"orden\":\"ejecutar\",\"id\":1,\"texto\":\"1+1\"}\n");
            const bool fin = esperarClase(p, "fin", 30000);
            const double ms = double(reloj.nsecsElapsed()) / 1e6;

            p.write("{\"orden\":\"salir\"}\n");
            p.closeWriteChannel();
            if (!p.waitForFinished(5000)) p.kill();
            return fin ? ms : 0.0;
        },
        3));

    // -- y el segundo comando, con la sesion ya estrenada --------------------
    //
    // Si el primero cuesta y el segundo no, lo que cuesta no es ejecutar sino
    // estrenar: y eso tambien se puede pagar en reposo, con un comando de
    // calentamiento que nadie ve. Si cuestan los dos, adelantar no arregla nada
    // y lo que hay que mirar es otra cosa.
    fuera.append(Banco::medirCifra(
        modulo, QStringLiteral("el segundo comando"), QStringLiteral("ms"),
        [exe, esperarClase] {
            QProcess p;
            p.start(exe, {});
            if (!p.waitForStarted(10000)) return 0.0;
            if (!esperarClase(p, "listo", 30000)) return 0.0;
            p.write("{\"orden\":\"ejecutar\",\"id\":1,\"texto\":\"1+1\"}\n");
            if (!esperarClase(p, "fin", 30000)) return 0.0;

            QElapsedTimer reloj;
            reloj.start();
            p.write("{\"orden\":\"ejecutar\",\"id\":2,\"texto\":\"1+1\"}\n");
            const bool fin = esperarClase(p, "fin", 30000);
            const double ms = double(reloj.nsecsElapsed()) / 1e6;

            p.write("{\"orden\":\"salir\"}\n");
            p.closeWriteChannel();
            if (!p.waitForFinished(5000)) p.kill();
            return fin ? ms : 0.0;
        },
        3));

    // -- lo que ocupa la sesion en reposo ------------------------------------
    //
    // Adelantar el arranque se paga en memoria: un proceso de .NET esperando
    // mientras Lemon no hace nada. Sin esta cifra no se puede decidir.
    fuera.append(Banco::medirCifra(
        modulo, QStringLiteral("lo que ocupa en reposo"), QStringLiteral("MB"),
        [exe, esperarClase] {
            QProcess p;
            p.start(exe, {});
            if (!p.waitForStarted(10000)) return 0.0;
            if (!esperarClase(p, "listo", 30000)) return 0.0;

            double mb = 0.0;
#ifdef Q_OS_WIN
            if (HANDLE h = ::OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ,
                                         FALSE, DWORD(p.processId()))) {
                PROCESS_MEMORY_COUNTERS pmc = {};
                if (::GetProcessMemoryInfo(h, &pmc, sizeof(pmc)))
                    mb = double(pmc.WorkingSetSize) / (1024.0 * 1024.0);
                ::CloseHandle(h);
            }
#endif
            p.write("{\"orden\":\"salir\"}\n");
            p.closeWriteChannel();
            if (!p.waitForFinished(5000)) p.kill();
            return mb;
        },
        1));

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
