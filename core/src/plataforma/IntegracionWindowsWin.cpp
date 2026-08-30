#include "lemon/plataforma/IntegracionWindows.h"

#include "lemon/Textos.h"

#include <QCoreApplication>
#include <QDebug>
#include <QProcess>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QUrl>

#ifdef Q_OS_WIN
#include <windows.h>

#include <winnetwk.h>
#include <shellapi.h>
#include <shlobj.h>
#include <taskschd.h>
#endif

namespace lemon::integracion {

void queNoSalgaConsola(QProcess* proceso) {
    if (!proceso) return;
    proceso->setCreateProcessArgumentsModifier(
        [](QProcess::CreateProcessArguments* args) {
            args->flags |= CREATE_NO_WINDOW;
            args->startupInfo->dwFlags |= STARTF_USESHOWWINDOW;
            args->startupInfo->wShowWindow = SW_HIDE;
        });
}

namespace {

// La clave del registro donde Windows apunta lo que arranca con la sesión.
const char kRun[] = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const char kRunDelEquipo[] =
    "HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run";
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
//
// Con una tarea programada, no con la clave `Run` del registro.
//
// Y no por gusto: **Windows nunca arranca desde `Run` un programa que pide
// permisos de administrador**. No sale ningún aviso al iniciar sesión, no falla
// nada visible; simplemente se lo salta. Lemon pide administrador porque lo
// necesita —el diario de cambios de un disco no se lee sin él—, así que por ahí
// no hay manera.
//
// El planificador de tareas sí sabe arrancar algo elevado al iniciar sesión, sin
// preguntar y sin ventana. Es lo que hace cualquier programa que necesite
// permisos y quiera estar desde el principio.
//
// La entrada vieja de `Run` se sigue quitando cuando se apaga esto, para no
// dejar tirado lo que pusieron las versiones anteriores.

namespace {

const wchar_t kNombreTarea[] = L"Lemon";
const wchar_t kCarpetaTareas[] = L"\\";

// Un puntero de COM que se suelta solo. Aquí se piden seis o siete objetos
// seguidos y cada `return` por el medio tendría que acordarse de todos.
template <typename T>
class Suyo {
public:
    ~Suyo() { if (p) p->Release(); }
    T** operator&() { return &p; }
    T* operator->() const { return p; }
    explicit operator bool() const { return p != nullptr; }
    T* get() const { return p; }

private:
    T* p = nullptr;
};

// Una cadena de COM que se suelta sola.
class Texto {
public:
    explicit Texto(const wchar_t* t) : b(SysAllocString(t)) {}
    ~Texto() { if (b) SysFreeString(b); }
    operator BSTR() const { return b; }

private:
    BSTR b = nullptr;
};

// COM tiene que estar puesto, y puede que ya lo esté por otro sitio.
class ConCom {
public:
    ConCom() {
        const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        m_nuestro = SUCCEEDED(hr);
    }
    ~ConCom() { if (m_nuestro) CoUninitialize(); }

private:
    bool m_nuestro = false;
};

// La carpeta raíz del planificador, ya conectada.
bool abrirElPlanificador(Suyo<ITaskService>& servicio, Suyo<ITaskFolder>& carpeta) {
    HRESULT hr = CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_ITaskService, reinterpret_cast<void**>(&servicio));
    if (FAILED(hr)) { qWarning("planificador: crear %#lx", hr); return false; }

    VARIANT vacio;
    VariantInit(&vacio);
    hr = servicio->Connect(vacio, vacio, vacio, vacio);
    if (FAILED(hr)) { qWarning("planificador: conectar %#lx", hr); return false; }

    const Texto raiz(kCarpetaTareas);
    hr = servicio->GetFolder(raiz, &carpeta);
    if (FAILED(hr)) { qWarning("planificador: carpeta %#lx", hr); return false; }
    return true;
}

bool quitarLaTarea() {
    ConCom com;
    Suyo<ITaskService> servicio;
    Suyo<ITaskFolder> carpeta;
    if (!abrirElPlanificador(servicio, carpeta)) return false;

    const Texto nombre(kNombreTarea);
    const HRESULT hr = carpeta->DeleteTask(nombre, 0);
    // Que no estuviera es exactamente lo que se quería.
    return SUCCEEDED(hr) || hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
}

bool ponerLaTarea(const QString& programa) {
    ConCom com;
    Suyo<ITaskService> servicio;
    Suyo<ITaskFolder> carpeta;
    if (!abrirElPlanificador(servicio, carpeta)) return false;

    Suyo<ITaskDefinition> tarea;
    if (FAILED(servicio->NewTask(0, &tarea))) return false;

    // Lo que se lee en el planificador si alguien va a mirar.
    {
        Suyo<IRegistrationInfo> quien;
        if (SUCCEEDED(tarea->get_RegistrationInfo(&quien))) {
            const Texto autor(L"Lemon");
            const Texto que(L"Deja Lemon esperando en la bandeja al iniciar sesión.");
            quien->put_Author(autor);
            quien->put_Description(que);
        }
    }

    // Elevado, y solo para quien inicie sesión. Esta es la línea que hace que
    // todo esto exista: `TASK_RUNLEVEL_HIGHEST` es lo que la clave `Run` no
    // sabe hacer.
    {
        Suyo<IPrincipal> quien;
        if (FAILED(tarea->get_Principal(&quien))) return false;
        quien->put_RunLevel(TASK_RUNLEVEL_HIGHEST);
        quien->put_LogonType(TASK_LOGON_INTERACTIVE_TOKEN);
    }

    // Un buscador no es una tarea de mantenimiento: no se para porque el
    // portátil vaya con batería, ni se le corta a las horas, ni se reintenta.
    {
        Suyo<ITaskSettings> como;
        if (SUCCEEDED(tarea->get_Settings(&como))) {
            como->put_DisallowStartIfOnBatteries(VARIANT_FALSE);
            como->put_StopIfGoingOnBatteries(VARIANT_FALSE);
            como->put_StartWhenAvailable(VARIANT_TRUE);
            como->put_AllowHardTerminate(VARIANT_FALSE);
            como->put_ExecutionTimeLimit(Texto(L"PT0S"));
            como->put_MultipleInstances(TASK_INSTANCES_IGNORE_NEW);
        }
    }

    // Al iniciar sesión.
    {
        Suyo<ITriggerCollection> cuando;
        if (FAILED(tarea->get_Triggers(&cuando))) return false;
        Suyo<ITrigger> disparo;
        if (FAILED(cuando->Create(TASK_TRIGGER_LOGON, &disparo))) return false;
        const Texto id(L"AlIniciarSesion");
        disparo->put_Id(id);
    }

    // Y qué se ejecuta: Lemon, quedándose en la bandeja.
    {
        Suyo<IActionCollection> acciones;
        if (FAILED(tarea->get_Actions(&acciones))) return false;
        Suyo<IAction> accion;
        if (FAILED(acciones->Create(TASK_ACTION_EXEC, &accion))) return false;
        Suyo<IExecAction> ejecutar;
        if (FAILED(accion->QueryInterface(IID_IExecAction,
                                          reinterpret_cast<void**>(&ejecutar))))
            return false;

        const QString nativa = QDir::toNativeSeparators(programa);
        const Texto ruta(reinterpret_cast<const wchar_t*>(nativa.utf16()));
        const Texto argumentos(L"--bandeja");
        const QString donde = QFileInfo(nativa).absolutePath();
        const Texto carpetaDeTrabajo(
            reinterpret_cast<const wchar_t*>(QDir::toNativeSeparators(donde).utf16()));
        ejecutar->put_Path(ruta);
        ejecutar->put_Arguments(argumentos);
        ejecutar->put_WorkingDirectory(carpetaDeTrabajo);
    }

    VARIANT vacio;
    VariantInit(&vacio);
    VARIANT sinContrasena;
    VariantInit(&sinContrasena);
    sinContrasena.vt = VT_BSTR;
    sinContrasena.bstrVal = nullptr;

    const Texto nombre(kNombreTarea);
    Suyo<IRegisteredTask> puesta;
    const HRESULT hr = carpeta->RegisterTaskDefinition(
        nombre, tarea.get(), TASK_CREATE_OR_UPDATE, vacio, sinContrasena,
        TASK_LOGON_INTERACTIVE_TOKEN, vacio, &puesta);
    if (FAILED(hr)) qWarning("planificador: registrar %#lx", hr);
    return SUCCEEDED(hr);
}

bool hayTarea() {
    ConCom com;
    Suyo<ITaskService> servicio;
    Suyo<ITaskFolder> carpeta;
    if (!abrirElPlanificador(servicio, carpeta)) return false;

    const Texto nombre(kNombreTarea);
    Suyo<IRegisteredTask> puesta;
    return SUCCEEDED(carpeta->GetTask(nombre, &puesta)) && puesta;
}

// Lo que pusieron las versiones que usaban la clave `Run`. Se quita de los dos
// sitios: el del usuario y el del equipo.
void quitarLoViejoDelRegistro() {
    for (const char* donde : {kRun, kRunDelEquipo}) {
        QSettings run(QString::fromLatin1(donde), QSettings::NativeFormat);
        if (run.value(QString::fromLatin1(kNombreRun)).toString().isEmpty()) continue;
        run.remove(QString::fromLatin1(kNombreRun));
        run.sync();
    }
}

}  // namespace

bool arrancaConWindows() { return hayTarea(); }

bool establecerArranqueConWindows(bool encendido, const QString& ejecutable) {
    // La entrada vieja estorba en los dos casos: si se enciende, arrancaría dos
    // veces —o ninguna, que es lo que pasaba—; si se apaga, se queda ahí.
    quitarLoViejoDelRegistro();

    if (!encendido) return quitarLaTarea();
    return ponerLaTarea(rutaDelPrograma(ejecutable));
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
    // El texto que se lee en el menú, en el idioma de Lemon.
    //
    // Estaba escrito a mano aquí, en español, y se quedaba en español aunque
    // Windows y Lemon estuvieran los dos en inglés. No lo cazaba nadie: la
    // prueba que busca frases sueltas mira las letras que solo existen en
    // español, y «Nueva carpeta con Lemon» no lleva ninguna.
    //
    // Como la entrada se escribe una vez y se queda, al cambiar de idioma hay
    // que volver a escribirla; de eso se encarga quien atiende el ajuste.
    k.setValue(QStringLiteral("."), T(Txt::menu_nuevaCarpeta));

    // El icono, **sin comillas**: esto no es una línea de órdenes sino una
    // ubicación de icono, y Windows la parte por la última coma y abre el
    // resto tal cual. Con las comillas puestas no encontraba el archivo y la
    // entrada salía pelada.
    k.setValue(QStringLiteral("Icon"), exe + QStringLiteral(",0"));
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


// A que recurso apunta una letra conectada.
//
// `WNetGetConnectionW` es lo que contesta eso, y contesta vacio para un disco de
// este equipo. Se guarda el recurso y no la letra porque la letra es un nombre
// de este equipo y de hoy: la misma carpeta es `Y:` en el de al lado y no existe
// en el de mas alla.
QString aQueRecursoApunta(const QString& letra) {
#ifdef Q_OS_WIN
    const QString corta = letra.left(2);
    if (corta.size() != 2 || corta.at(1) != QLatin1Char(':')) return {};

    wchar_t buzon[512];
    DWORD cuanto = DWORD(std::size(buzon));
    if (WNetGetConnectionW(reinterpret_cast<LPCWSTR>(corta.utf16()), buzon, &cuanto)
        != NO_ERROR)
        return {};
    return QString::fromWCharArray(buzon);
#else
    Q_UNUSED(letra)
    return {};
#endif
}

}  // namespace lemon::integracion
