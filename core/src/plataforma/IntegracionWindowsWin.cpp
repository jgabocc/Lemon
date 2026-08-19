#include "lemon/plataforma/IntegracionWindows.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QUrl>

#ifdef Q_OS_WIN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#endif

namespace lemon::integracion {

namespace {

// La clave del registro donde Windows apunta lo que arranca con la sesión.
const char kRun[] = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const char kNombreRun[] = "Lemon";

// El menú del clic derecho sobre el fondo de una carpeta abierta en el
// Explorador, y también sobre el escritorio.
const char kFondoCarpeta[] =
    "HKEY_CURRENT_USER\\Software\\Classes\\Directory\\Background\\shell\\Lemon.NuevaCarpeta";
const char kEscritorio[] =
    "HKEY_CURRENT_USER\\Software\\Classes\\DesktopBackground\\shell\\Lemon.NuevaCarpeta";

QString rutaDelPrograma(const QString& dada) {
    const QString r = dada.isEmpty() ? QCoreApplication::applicationFilePath() : dada;
    return QDir::toNativeSeparators(r);
}

QString entreComillas(const QString& s) {
    return QLatin1Char('"') + s + QLatin1Char('"');
}

// Le dice al Explorador que algo cambió, para que no se quede con lo de antes.
void avisarAlExplorador() {
#ifdef Q_OS_WIN
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST | SHCNF_FLUSHNOWAIT, nullptr, nullptr);
#endif
}

}  // namespace

// ── arrancar con Windows ────────────────────────────────────────────────────

bool arrancaConWindows() {
    QSettings run(QString::fromLatin1(kRun), QSettings::NativeFormat);
    return !run.value(QString::fromLatin1(kNombreRun)).toString().isEmpty();
}

bool establecerArranqueConWindows(bool encendido, const QString& ejecutable) {
    QSettings run(QString::fromLatin1(kRun), QSettings::NativeFormat);
    if (!encendido) {
        run.remove(QString::fromLatin1(kNombreRun));
        run.sync();
        return run.status() == QSettings::NoError;
    }

    // --bandeja: al arrancar con el sistema Lemon se queda esperando en la
    // bandeja, sin abrir la ventana en la cara de nadie.
    const QString linea =
        entreComillas(rutaDelPrograma(ejecutable)) + QStringLiteral(" --bandeja");
    run.setValue(QString::fromLatin1(kNombreRun), linea);
    run.sync();
    return run.status() == QSettings::NoError;
}

// ── "Nueva carpeta con Lemon" ───────────────────────────────────────────────

bool hayEntradaEnElMenu() {
    QSettings k(QString::fromLatin1(kFondoCarpeta), QSettings::NativeFormat);
    return !k.value(QStringLiteral("command/Default")).toString().isEmpty()
           || !k.value(QStringLiteral("command/.")).toString().isEmpty();
}

namespace {

bool escribirEntrada(const char* clave, const QString& exe) {
    QSettings k(QString::fromLatin1(clave), QSettings::NativeFormat);
    // El texto que se lee en el menú, y el icono del propio Lemon.
    k.setValue(QStringLiteral("."), QString::fromUtf8("Nueva carpeta con Lemon"));
    k.setValue(QStringLiteral("Icon"), entreComillas(exe) + QStringLiteral(",0"));
    // %V es la carpeta donde se hizo clic derecho.
    k.setValue(QStringLiteral("command/."),
               entreComillas(exe) + QStringLiteral(" --nueva-carpeta \"%V\""));
    k.sync();
    return k.status() == QSettings::NoError;
}

bool borrarEntrada(const char* clave) {
    QSettings k(QString::fromLatin1(clave), QSettings::NativeFormat);
    k.remove(QString());
    k.sync();
    return k.status() == QSettings::NoError;
}

}  // namespace

bool establecerEntradaEnElMenu(bool encendida, const QString& ejecutable) {
    const QString exe = rutaDelPrograma(ejecutable);
    bool bien = true;
    if (encendida) {
        bien = escribirEntrada(kFondoCarpeta, exe) && bien;
        bien = escribirEntrada(kEscritorio, exe) && bien;
    } else {
        bien = borrarEntrada(kFondoCarpeta) && bien;
        bien = borrarEntrada(kEscritorio) && bien;
    }
    avisarAlExplorador();
    return bien;
}

// ── navegadores ─────────────────────────────────────────────────────────────

QList<Navegador> navegadoresInstalados() {
    QList<Navegador> lista;
    // El primero es siempre el que ya use Windows: nombre vacío, sin comando.
    lista.append(Navegador{});

    // Windows lleva la lista en StartMenuInternet, tanto del equipo como del
    // usuario. Solo se lee.
    const QStringList raices = {
        QStringLiteral("HKEY_CURRENT_USER\\Software\\Clients\\StartMenuInternet"),
        QStringLiteral("HKEY_LOCAL_MACHINE\\Software\\Clients\\StartMenuInternet"),
    };

    QStringList yaEsta;
    for (const QString& raiz : raices) {
        QSettings reg(raiz, QSettings::NativeFormat);
        const QStringList claves = reg.childGroups();
        for (const QString& clave : claves) {
            const QString nombre =
                reg.value(clave + QStringLiteral("/.")).toString().trimmed();
            const QString comando =
                reg.value(clave + QStringLiteral("/shell/open/command/."))
                    .toString()
                    .trimmed();
            if (comando.isEmpty()) continue;

            Navegador n;
            n.nombre = nombre.isEmpty() ? clave : nombre;
            n.comando = comando;

            QString exe = comando;
            if (exe.startsWith(QLatin1Char('"'))) {
                const int cierra = exe.indexOf(QLatin1Char('"'), 1);
                exe = cierra > 0 ? exe.mid(1, cierra - 1) : exe.mid(1);
            } else {
                const int espacio = exe.indexOf(QLatin1Char(' '));
                if (espacio > 0) exe = exe.left(espacio);
            }
            n.ejecutable = QDir::toNativeSeparators(exe);
            // Registrado pero ya desinstalado: no se ofrece.
            if (!QFileInfo::exists(n.ejecutable)) continue;
            if (yaEsta.contains(n.nombre, Qt::CaseInsensitive)) continue;

            yaEsta.append(n.nombre);
            lista.append(n);
        }
    }
    return lista;
}

bool abrirEnNavegador(const QString& url, const QString& navegador) {
#ifdef Q_OS_WIN
    if (!navegador.isEmpty()) {
        const QList<Navegador> hay = navegadoresInstalados();
        for (const Navegador& n : hay) {
            if (n.nombre.compare(navegador, Qt::CaseInsensitive) != 0) continue;
            if (n.ejecutable.isEmpty()) break;
            const HINSTANCE r = ShellExecuteW(
                nullptr, L"open", reinterpret_cast<const wchar_t*>(n.ejecutable.utf16()),
                reinterpret_cast<const wchar_t*>(url.utf16()), nullptr, SW_SHOWNORMAL);
            if (reinterpret_cast<INT_PTR>(r) > 32) return true;
            break;  // el elegido ya no responde: se cae al del sistema
        }
    }
    // Sin elegido, o el elegido falló: el que ya use Windows.
    const HINSTANCE r =
        ShellExecuteW(nullptr, L"open", reinterpret_cast<const wchar_t*>(url.utf16()),
                      nullptr, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(r) > 32;
#else
    Q_UNUSED(url);
    Q_UNUSED(navegador);
    return false;
#endif
}

}  // namespace lemon::integracion
