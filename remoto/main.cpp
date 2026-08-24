// `lemon-remoto.exe` — el motor de las unidades de red.
//
// **Es un segundo motor, no un parche del primero.** En `\\servidor\recurso` no
// hay tabla maestra ni diario de cambios: eso son cosas de NTFS y del disco
// local, y por SMB no llegan. Lo que hay es recorrer una vez y escuchar después.
//
// Y vive en su propio proceso por la tercera regla, que aquí es la que más
// importa: **Lemon no se congela nunca esperando la red.** Un servidor que deja
// de contestar bloquea una llamada de disco durante decenas de segundos; si eso
// pasara dentro de la ventana, la ventana estaría muerta ese rato. Aquí abajo
// puede colgarse todo lo que quiera y arriba no se nota.
//
// Cada carpeta configurada tiene su propio hilo, y cada hilo hace siempre lo
// mismo:
//
//   1. esperar a que el recurso conteste,
//   2. **barrer entero** —es la reconciliación: mientras no estuvo pudo pasar
//      cualquier cosa y no hay diario que lo cuente—,
//   3. escuchar con `ReadDirectoryChangesW` mientras siga conectado,
//   4. si se corta, decirlo y volver al 1.
//
// Lo que entra, una línea de JSON por mensaje:
//     {"do":"watch","folders":["\\\\servidor\\recurso\\Trabajo"]}
//     {"do":"stop"}
//
// Lo que sale:
//     {"ready":true,"folders":2}
//     {"scanned":"…","entries":[{…},…],"done":false}
//     {"changed":"…","entries":[{…}],"gone":["…"]}
//     {"lost":"…"}
//     {"back":"…"}
//
// ── EN ──────────────────────────────────────────────────────────────────────
// `lemon-remoto.exe` — the network-drive engine.
//
// **A second engine, not a patch on the first one.** There is no master file
// table and no change journal on `\\server\share`: those belong to NTFS and to
// the local disk, and they do not come over SMB. What there is is walking once
// and listening afterwards.
//
// It lives in its own process because of the third rule, which matters most
// here: **Lemon never freezes waiting for the network.**
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QThread>

#include <atomic>
#include <cstdio>
#include <iostream>
#include <mutex>
#include <string>
#include <vector>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {

std::mutex laBoca;

void decir(const QJsonObject& que) {
    const QByteArray linea =
        QJsonDocument(que).toJson(QJsonDocument::Compact) + '\n';
    std::lock_guard<std::mutex> cerrado(laBoca);
    std::fwrite(linea.constData(), 1, size_t(linea.size()), stdout);
    std::fflush(stdout);
}

// Cuántas entradas van en cada mensaje.
//
// De golpe no: un recurso con doscientos mil archivos daría un JSON de decenas
// de megas que el otro lado tendría que sostener entero en memoria antes de
// mirar la primera línea. En tandas, lo que se ve empieza a salir enseguida, que
// es lo que se prometió del escaneo local.
constexpr int kPorTanda = 2000;

// Cada cuánto se mira si un recurso caído ha vuelto.
//
// Cinco segundos: lo bastante poco para que reconectar se note en seguida, y lo
// bastante para no estar llamando a la red sin parar. Lo que cueste la llamada
// no le importa a nadie: este proceso no tiene ventana.
constexpr int kCadaCuantoMs = 5000;

std::atomic<bool> hayQueParar{false};

QJsonObject comoJson(const QFileInfo& info, const QString& recurso) {
    QJsonObject o;
    o.insert(QStringLiteral("path"),
             QDir::toNativeSeparators(info.absoluteFilePath()));
    o.insert(QStringLiteral("name"), info.fileName());
    o.insert(QStringLiteral("folder"), info.isDir());
    if (!info.isDir()) {
        o.insert(QStringLiteral("size"), double(info.size()));
        o.insert(QStringLiteral("ext"), info.suffix().toLower());
    }
    const QDateTime creado = info.birthTime().toUTC();
    if (creado.isValid())
        o.insert(QStringLiteral("created"), creado.toString(Qt::ISODate));
    const QDateTime tocado = info.lastModified().toUTC();
    if (tocado.isValid())
        o.insert(QStringLiteral("modified"), tocado.toString(Qt::ISODate));
    o.insert(QStringLiteral("from"), recurso);
    return o;
}

// El recurso al que pertenece una ruta: `\\servidor\recurso`.
//
// Es lo que se guarda como origen, y **no la letra de la unidad conectada**:
// `Z:` es un nombre de este equipo y de hoy, y la misma carpeta es `Y:` en el de
// al lado. El usuario ve «en el servidor» (regla 5).
QString recursoDe(const QString& ruta) {
    const QString nativa = QDir::toNativeSeparators(ruta);
    if (!nativa.startsWith(QLatin1String("\\\\"))) return {};
    const int servidor = nativa.indexOf(QLatin1Char('\\'), 2);
    if (servidor < 0) return nativa;
    const int recurso = nativa.indexOf(QLatin1Char('\\'), servidor + 1);
    return recurso < 0 ? nativa : nativa.left(recurso);
}

// Un barrido entero. La primera vez, y cada vez que el recurso vuelve.
void barrer(const QString& carpeta) {
    const QString recurso = recursoDe(carpeta);
    QJsonArray tanda;
    int cuantas = 0;

    QDirIterator it(carpeta, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        if (hayQueParar.load(std::memory_order_relaxed)) return;
        it.next();
        tanda.append(comoJson(it.fileInfo(), recurso));
        ++cuantas;

        if (tanda.size() >= kPorTanda) {
            decir({{QStringLiteral("scanned"), carpeta},
                   {QStringLiteral("entries"), tanda},
                   {QStringLiteral("done"), false}});
            tanda = QJsonArray();
        }
    }

    decir({{QStringLiteral("scanned"), carpeta},
           {QStringLiteral("entries"), tanda},
           {QStringLiteral("done"), true},
           {QStringLiteral("total"), cuantas}});
}

#ifdef Q_OS_WIN

// Escuchar lo que cambia mientras el recurso está conectado.
//
// `ReadDirectoryChangesW` es lo único que hay: por SMB el servidor manda los
// avisos y el redirector los entrega. No hay números de referencia ni un diario
// que se pueda releer desde donde se quedó, así que **lo que se pierda mientras
// no haya conexión se recupera barriendo**, no leyendo hacia atrás.
//
// Devuelve cuando se corta la conexión o cuando mandan parar.
void escucharMientrasEste(const QString& carpeta) {
    const QString nativa = QDir::toNativeSeparators(carpeta);
    const QString recurso = recursoDe(carpeta);

    HANDLE mango = CreateFileW(
        reinterpret_cast<LPCWSTR>(nativa.utf16()), FILE_LIST_DIRECTORY,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
        OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, nullptr);
    if (mango == INVALID_HANDLE_VALUE) return;

    HANDLE aviso = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!aviso) {
        CloseHandle(mango);
        return;
    }

    // 64 KB. Es el tope que Windows admite sobre un recurso de red: más grande
    // falla, y sobre SMB el desbordamiento hay que darlo por hecho de todos
    // modos —cuando pasa, se barre—.
    std::vector<char> buzon(64 * 1024);

    while (!hayQueParar.load(std::memory_order_relaxed)) {
        OVERLAPPED ov{};
        ov.hEvent = aviso;
        ResetEvent(aviso);

        DWORD leidos = 0;
        const BOOL pedido = ReadDirectoryChangesW(
            mango, buzon.data(), DWORD(buzon.size()), TRUE,
            FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME
                | FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE,
            &leidos, &ov, nullptr);
        if (!pedido) break;   // se corto: se sale y quien llama lo dira

        // Se espera con tope para poder mirar si mandan parar.
        DWORD paso = WAIT_TIMEOUT;
        while (!hayQueParar.load(std::memory_order_relaxed)) {
            paso = WaitForSingleObject(aviso, 250);
            if (paso != WAIT_TIMEOUT) break;
        }
        if (hayQueParar.load(std::memory_order_relaxed)) {
            CancelIo(mango);
            break;
        }
        if (paso != WAIT_OBJECT_0) break;

        DWORD cuantos = 0;
        if (!GetOverlappedResult(mango, &ov, &cuantos, FALSE)) break;

        // Cero bytes quiere decir que se desbordo el buzon: se perdio lo que
        // paso. No se puede saber que, asi que se barre entero, que es la unica
        // respuesta honesta.
        if (cuantos == 0) {
            barrer(carpeta);
            continue;
        }

        QJsonArray entran;
        QJsonArray salen;
        const char* p = buzon.data();
        for (;;) {
            const auto* info = reinterpret_cast<const FILE_NOTIFY_INFORMATION*>(p);
            const QString relativa = QString::fromWCharArray(
                info->FileName, int(info->FileNameLength / sizeof(WCHAR)));
            const QString entera = QDir::toNativeSeparators(
                nativa + QLatin1Char('\\') + relativa);

            if (info->Action == FILE_ACTION_REMOVED
                || info->Action == FILE_ACTION_RENAMED_OLD_NAME) {
                salen.append(entera);
            } else {
                const QFileInfo suyo(entera);
                if (suyo.exists()) entran.append(comoJson(suyo, recurso));
            }

            if (info->NextEntryOffset == 0) break;
            p += info->NextEntryOffset;
        }

        if (!entran.isEmpty() || !salen.isEmpty())
            decir({{QStringLiteral("changed"), carpeta},
                   {QStringLiteral("entries"), entran},
                   {QStringLiteral("gone"), salen}});
    }

    CloseHandle(aviso);
    CloseHandle(mango);
}

#else

void escucharMientrasEste(const QString&) {}

#endif

// ¿Contesta el recurso?
//
// Se pregunta con un `exists`, que por SMB tiene su propio tiempo de espera y
// puede tardar lo suyo. **Por eso esto corre aquí y no en la ventana.**
bool contesta(const QString& carpeta) { return QDir(carpeta).exists(); }

// Lo que hace cada carpeta, en su hilo, mientras no manden parar.
void atenderUnaCarpeta(const QString& carpeta) {
    bool estuvo = false;

    while (!hayQueParar.load(std::memory_order_relaxed)) {
        if (!contesta(carpeta)) {
            if (estuvo) {
                // Se fue. **No se borra nada**: lo que hay en el servidor sigue
                // ahí, es el servidor el que no está. Se marca y se sigue.
                decir({{QStringLiteral("lost"), carpeta}});
                estuvo = false;
            }
            for (int n = 0; n < kCadaCuantoMs / 100; ++n) {
                if (hayQueParar.load(std::memory_order_relaxed)) return;
                QThread::msleep(100);
            }
            continue;
        }

        if (estuvo) decir({{QStringLiteral("back"), carpeta}});
        // Barrer entero: la reconciliación. Mientras no estuvo pudo pasar
        // cualquier cosa y no hay diario que lo cuente.
        barrer(carpeta);
        estuvo = true;

        escucharMientrasEste(carpeta);

        // Si se sale de escuchar sin que hayan mandado parar, es que se corto.
        if (!hayQueParar.load(std::memory_order_relaxed)) {
            decir({{QStringLiteral("lost"), carpeta}});
            estuvo = false;
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);

    std::string primera;
    if (!std::getline(std::cin, primera)) return 0;

    const QJsonObject orden =
        QJsonDocument::fromJson(QByteArray::fromStdString(primera)).object();
    if (orden.value(QStringLiteral("do")).toString() != QLatin1String("watch")) {
        decir({{QStringLiteral("failed"), true},
               {QStringLiteral("why"), QStringLiteral("se esperaba «watch»")}});
        return 2;
    }

    QStringList carpetas;
    for (const QJsonValue& v : orden.value(QStringLiteral("folders")).toArray())
        if (!v.toString().trimmed().isEmpty()) carpetas.append(v.toString().trimmed());

    decir({{QStringLiteral("ready"), true},
           {QStringLiteral("folders"), int(carpetas.size())}});

    // Quien escucha por si mandan parar. El barrido puede durar minutos y no
    // puede quedarse sordo mientras tanto.
    QThread* oido = QThread::create([] {
        std::string linea;
        while (std::getline(std::cin, linea)) {
            const QJsonObject o =
                QJsonDocument::fromJson(QByteArray::fromStdString(linea)).object();
            if (o.value(QStringLiteral("do")).toString() == QLatin1String("stop"))
                break;
        }
        hayQueParar.store(true, std::memory_order_relaxed);
    });
    oido->start();

    // Una carpeta, un hilo. Un servidor que no contesta no puede dejar sin
    // noticias a los demás: son sitios distintos y se caen por su cuenta.
    QList<QThread*> hilos;
    for (const QString& carpeta : carpetas) {
        QThread* h = QThread::create([carpeta] { atenderUnaCarpeta(carpeta); });
        h->start();
        hilos.append(h);
    }

    for (QThread* h : hilos) {
        h->wait();
        delete h;
    }

    oido->requestInterruption();
    oido->quit();
    oido->wait(200);
    return 0;
}
