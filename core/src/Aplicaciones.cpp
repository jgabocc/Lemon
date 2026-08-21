// Detección de aplicaciones en Windows.
//
// Windows ya mantiene la lista buena: la carpeta de aplicaciones del shell, la
// misma que se ve al escribir "shell:AppsFolder". Trae los programas de
// escritorio, los accesos directos del menú Inicio y los paquetes instalados,
// cada uno con el nombre que el usuario reconoce. Preguntarle a ella es más
// fiable que rastrear carpetas de accesos directos por nuestra cuenta.
#include "lemon/Aplicaciones.h"

#include <QDir>
#include <QFileInfo>
#include <QUuid>

#ifdef Q_OS_WIN

#include <windows.h>

#include <objbase.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <vector>

namespace lemon {
namespace {

// La carpeta de aplicaciones del shell. No todos los SDK la declaran, así que
// se escribe aquí su identificador.
const GUID kCarpetaAplicaciones = {
    0x1e87508d, 0x89c2, 0x42f0, {0x8a, 0x7e, 0x64, 0x5a, 0x0f, 0x50, 0xca, 0x58}};

// A dónde apunta de verdad un elemento de esa carpeta.
//
// El nombre de análisis casi nunca es una ruta: para los programas de toda la
// vida Windows fabrica un identificador propio, y para los paquetes usa el de
// la familia. El ejecutable de verdad está en esta propiedad, que es la misma
// que enseña el Explorador en la columna "destino".
//
// System.Link.TargetParsingPath — se escribe a mano para no tener que arrastrar
// las definiciones de propkey.h, que chocan con las de otras bibliotecas.
const PROPERTYKEY kRutaDelDestino = {
    {0xB9B4B3FC, 0x2B51, 0x4A42, {0xB5, 0xD8, 0x32, 0x41, 0x46, 0xAF, 0xCF, 0x25}}, 2};

// Inicia y cierra COM en el hilo que toque, pase lo que pase.
class ComEnEsteHilo {
public:
    ComEnEsteHilo() {
        const HRESULT hr = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        // Si ya estaba iniciado por otro, no hay que cerrarlo al salir.
        m_nuestro = SUCCEEDED(hr);
    }
    ~ComEnEsteHilo() {
        if (m_nuestro) ::CoUninitialize();
    }

private:
    bool m_nuestro = false;
};

template <typename T>
struct Suelta {
    T* p = nullptr;
    ~Suelta() {
        if (p) p->Release();
    }
    T** operator&() { return &p; }
    T* operator->() const { return p; }
    explicit operator bool() const { return p != nullptr; }
};

QString deCoTaskMem(PWSTR texto) {
    if (!texto) return {};
    const QString r = QString::fromWCharArray(texto);
    ::CoTaskMemFree(texto);
    return r;
}

// La versión que declara el propio ejecutable, para poder enseñarla en la
// lista igual que hace el mockup.
QString versionDe(const QString& ejecutable) {
    if (ejecutable.isEmpty()) return {};
    const auto* ruta = reinterpret_cast<const wchar_t*>(ejecutable.utf16());

    DWORD ignorado = 0;
    const DWORD tamano = ::GetFileVersionInfoSizeW(ruta, &ignorado);
    if (tamano == 0) return {};

    std::vector<char> datos(tamano);
    if (!::GetFileVersionInfoW(ruta, 0, tamano, datos.data())) return {};

    VS_FIXEDFILEINFO* fijo = nullptr;
    UINT largo = 0;
    if (!::VerQueryValueW(datos.data(), L"\\", reinterpret_cast<LPVOID*>(&fijo), &largo)
        || !fijo)
        return {};

    return QStringLiteral("%1.%2.%3")
        .arg(HIWORD(fijo->dwFileVersionMS))
        .arg(LOWORD(fijo->dwFileVersionMS))
        .arg(HIWORD(fijo->dwFileVersionLS));
}

// Convierte «{GUID}\\loquesea\\programa.exe» en una ruta de verdad.
//
// La lista de aplicaciones de Windows no da rutas: da nombres de análisis, y
// muchos empiezan por el identificador de una carpeta conocida —System32,
// Archivos de programa— seguido de lo que cuelga. Tal cual no existen como
// archivo, así que ni se les puede pedir el icono ni se sabe dónde están.
QString expandirCarpetaConocida(const QString& nombre) {
    if (!nombre.startsWith(QLatin1Char('{'))) return nombre;
    const int cierra = nombre.indexOf(QLatin1Char('}'));
    if (cierra < 0) return nombre;

    const QString entreLlaves = nombre.mid(1, cierra - 1);
    const QUuid uuid(entreLlaves);
    if (uuid.isNull()) return nombre;

    const QString conLlaves = uuid.toString(QUuid::WithBraces);
    GUID id{};
    if (FAILED(::IIDFromString(reinterpret_cast<LPCOLESTR>(conLlaves.utf16()), &id)))
        return nombre;

    wchar_t* carpeta = nullptr;
    if (FAILED(::SHGetKnownFolderPath(id, 0, nullptr, &carpeta)) || !carpeta)
        return nombre;

    QString base = QString::fromWCharArray(carpeta);
    ::CoTaskMemFree(carpeta);

    QString resto = nombre.mid(cierra + 1);
    while (resto.startsWith(QLatin1Char('\\'))) resto.remove(0, 1);
    if (resto.isEmpty()) return base;
    return QDir::toNativeSeparators(base + QLatin1Char('\\') + resto);
}

// A dónde apunta de verdad un acceso directo, y de dónde saca su icono.
void resolverAccesoDirecto(const QString& lnk, QString* ejecutable, QString* icono) {
    Suelta<IShellLinkW> enlace;
    if (FAILED(::CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(&enlace))))
        return;

    Suelta<IPersistFile> archivo;
    if (FAILED(enlace.p->QueryInterface(IID_PPV_ARGS(&archivo)))) return;
    if (FAILED(archivo->Load(reinterpret_cast<const wchar_t*>(lnk.utf16()), STGM_READ)))
        return;

    wchar_t destino[MAX_PATH] = {};
    if (SUCCEEDED(enlace->GetPath(destino, MAX_PATH, nullptr, SLGP_UNCPRIORITY)))
        *ejecutable = QString::fromWCharArray(destino);

    wchar_t iconoRuta[MAX_PATH] = {};
    int iconoIndice = 0;
    if (SUCCEEDED(enlace->GetIconLocation(iconoRuta, MAX_PATH, &iconoIndice))
        && iconoRuta[0] != L'\0') {
        *icono = QStringLiteral("%1,%2")
                     .arg(QString::fromWCharArray(iconoRuta))
                     .arg(iconoIndice);
    }
}

OrigenApp origenDe(const QString& nombreDeAnalisis, const QString& ejecutable) {
    // Los paquetes se identifican con un nombre de familia y un signo de
    // admiración, no con una ruta.
    if (nombreDeAnalisis.contains(QLatin1Char('!'))) return OrigenApp::Paquete;
    if (nombreDeAnalisis.endsWith(QLatin1String(".lnk"), Qt::CaseInsensitive)) {
        const QString plegada = nombreDeAnalisis.toLower();
        if (plegada.contains(QLatin1String("\\start menu\\"))
            || plegada.contains(QLatin1String("\\menú inicio\\"))
            || plegada.contains(QLatin1String("\\menu inicio\\")))
            return OrigenApp::MenuInicio;
        return OrigenApp::AccesoDirecto;
    }
    Q_UNUSED(ejecutable);
    return OrigenApp::MenuInicio;
}

class DetectorWin : public DetectorAplicaciones {
public:
    QList<Aplicacion> detectar() override {
        ComEnEsteHilo com;
        QList<Aplicacion> encontradas;

        Suelta<IShellItem> carpeta;
        if (FAILED(::SHGetKnownFolderItem(kCarpetaAplicaciones, KF_FLAG_DEFAULT, nullptr,
                                          IID_PPV_ARGS(&carpeta))))
            return encontradas;

        Suelta<IEnumShellItems> lista;
        if (FAILED(carpeta->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&lista))))
            return encontradas;

        QSet<QString> vistas;
        for (;;) {
            IShellItem* crudo = nullptr;
            if (lista->Next(1, &crudo, nullptr) != S_OK) break;
            Suelta<IShellItem> elemento{crudo};

            PWSTR visible = nullptr;
            if (FAILED(elemento->GetDisplayName(SIGDN_NORMALDISPLAY, &visible))) continue;
            const QString nombre = deCoTaskMem(visible);
            if (nombre.isEmpty()) continue;

            PWSTR analisis = nullptr;
            if (FAILED(elemento->GetDisplayName(SIGDN_DESKTOPABSOLUTEPARSING, &analisis)))
                continue;
            const QString lanzador = deCoTaskMem(analisis);
            if (lanzador.isEmpty()) continue;
            if (vistas.contains(lanzador.toLower())) continue;
            vistas.insert(lanzador.toLower());

            Aplicacion app;
            app.nombre = nombre;
            app.lanzador = lanzador;

            // Primero se le pregunta al shell a dónde apunta.
            Suelta<IShellItem2> conPropiedades;
            if (SUCCEEDED(elemento.p->QueryInterface(IID_PPV_ARGS(&conPropiedades)))) {
                PWSTR destino = nullptr;
                if (SUCCEEDED(conPropiedades->GetString(kRutaDelDestino, &destino))) {
                    const QString ruta = deCoTaskMem(destino);
                    if (!ruta.isEmpty() && QFileInfo(ruta).isFile()) app.ejecutable = ruta;
                }
            }

            if (lanzador.endsWith(QLatin1String(".lnk"), Qt::CaseInsensitive)) {
                QString porElAcceso;
                resolverAccesoDirecto(lanzador, &porElAcceso, &app.icono);
                if (app.ejecutable.isEmpty()) app.ejecutable = porElAcceso;
            } else if (app.ejecutable.isEmpty()) {
                // Puede venir con el identificador de una carpeta conocida
                // delante; si se expande, resulta una ruta que sí existe.
                const QString quizas = expandirCarpetaConocida(lanzador);
                if (QFileInfo(quizas).isFile()) app.ejecutable = quizas;
            }
            if (app.icono.isEmpty())
                app.icono = app.ejecutable.isEmpty() ? lanzador : app.ejecutable;
            app.version = versionDe(app.ejecutable);
            app.origen = origenDe(lanzador, app.ejecutable);

            encontradas.append(app);
        }

        std::sort(encontradas.begin(), encontradas.end(),
                  [](const Aplicacion& a, const Aplicacion& b) {
                      return a.nombre.localeAwareCompare(b.nombre) < 0;
                  });
        return encontradas;
    }
};

}  // namespace

std::unique_ptr<DetectorAplicaciones> crearDetectorAplicaciones() {
    return std::make_unique<DetectorWin>();
}

}  // namespace lemon

#else  // no es Windows

namespace lemon {

std::unique_ptr<DetectorAplicaciones> crearDetectorAplicaciones() {
    // Fuera de Windows no hay lista de aplicaciones que consultar.
    return std::make_unique<DetectorAplicacionesFalso>();
}

}  // namespace lemon

#endif
