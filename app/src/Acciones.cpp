#include "Acciones.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QUrl>
#include <QUrlQuery>

#include "lemon/RegistroDeAcciones.h"
#include "lemon/plataforma/IntegracionWindows.h"

#ifdef Q_OS_WIN
#include <windows.h>

#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <vector>
#endif

namespace lemon {

namespace {

#ifdef Q_OS_WIN

// Abre algo con el shell, que es lo mismo que hacer doble clic en el
// Explorador: respeta las asociaciones del usuario y no ejecuta nada por su
// cuenta.
bool conElShell(const QString& que, const QString& argumentos = QString(),
                const wchar_t* verbo = L"open") {
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    info.lpVerb = verbo;
    info.lpFile = reinterpret_cast<const wchar_t*>(que.utf16());
    info.lpParameters =
        argumentos.isEmpty() ? nullptr
                             : reinterpret_cast<const wchar_t*>(argumentos.utf16());
    info.nShow = SW_SHOWNORMAL;
    return ::ShellExecuteExW(&info) != FALSE;
}

// Inicia y cierra COM en el hilo que toque, pase lo que pase.
class ComEnEsteHilo {
public:
    ComEnEsteHilo() { m_nuestro = SUCCEEDED(::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)); }
    ~ComEnEsteHilo() {
        if (m_nuestro) ::CoUninitialize();
    }

private:
    bool m_nuestro = false;
};

// Manda algo a la papelera o lo borra. La diferencia es una sola bandera, y
// por eso está en un único sitio: para que no se pueda confundir una con otra.
// SHFileOperation quiere las listas terminadas en **dos** ceros.
std::vector<wchar_t> comoListaDelShell(const QString& ruta) {
    const QString nativa = QDir::toNativeSeparators(ruta);
    std::vector<wchar_t> v(size_t(nativa.size()) + 2, L'\0');
    nativa.toWCharArray(v.data());
    return v;
}

bool operacionDeArchivo(const QString& ruta, bool aLaPapelera) {
    std::vector<wchar_t> destino = comoListaDelShell(ruta);

    SHFILEOPSTRUCTW op{};
    op.wFunc = FO_DELETE;
    op.pFrom = destino.data();
    op.fFlags = FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
    // FOF_ALLOWUNDO es lo único que separa la papelera del borrado definitivo.
    if (aLaPapelera) op.fFlags |= FOF_ALLOWUNDO;

    const int r = ::SHFileOperationW(&op);
    return r == 0 && !op.fAnyOperationsAborted;
}

// Mover, copiar y renombrar: la misma llamada con otro verbo y un destino.
//
// `FOF_ALLOWUNDO` va puesto a propósito: una macro puede mover cien archivos de
// una vez, y quien la lanzó tiene que poder deshacerlo con Ctrl+Z desde el
// Explorador como si lo hubiera hecho a mano.
//
// `FOF_RENAMEONCOLLISION`: si en el destino ya hay uno con ese nombre, Windows
// le pone «(2)» en vez de pisarlo. Una macro que ordena descargas no puede
// borrar el archivo que ya estaba ahí por tener el mismo nombre.
bool operacionConDestino(UINT que, const QString& deDonde, const QString& aDonde) {
    std::vector<wchar_t> origen = comoListaDelShell(deDonde);
    std::vector<wchar_t> destino = comoListaDelShell(aDonde);

    SHFILEOPSTRUCTW op{};
    op.wFunc = que;
    op.pFrom = origen.data();
    op.pTo = destino.data();
    op.fFlags = FOF_NOCONFIRMATION | FOF_NOCONFIRMMKDIR | FOF_NOERRORUI
                | FOF_SILENT | FOF_ALLOWUNDO | FOF_RENAMEONCOLLISION;

    const int r = ::SHFileOperationW(&op);
    return r == 0 && !op.fAnyOperationsAborted;
}

QString deCoTaskMem(PWSTR texto) {
    if (!texto) return {};
    const QString r = QString::fromWCharArray(texto);
    ::CoTaskMemFree(texto);
    return r;
}

#endif  // Q_OS_WIN

}  // namespace

bool Acciones::abrir(const QString& ruta) {
    if (ruta.isEmpty()) return false;
    if (!QFileInfo::exists(ruta)) return false;

#ifdef Q_OS_WIN
    return conElShell(QDir::toNativeSeparators(ruta));
#else
    return QDesktopServices::openUrl(QUrl::fromLocalFile(ruta));
#endif
}

bool Acciones::abrirCon(const QString& ruta, const QString& aplicacion) {
    if (ruta.isEmpty() || aplicacion.isEmpty()) return abrir(ruta);
    if (!QFileInfo::exists(ruta)) return false;

#ifdef Q_OS_WIN
    // La aplicación se lanza con el archivo como argumento, entrecomillado por
    // si la ruta lleva espacios.
    const QString argumentos =
        QLatin1Char('"') + QDir::toNativeSeparators(ruta) + QLatin1Char('"');
    return conElShell(QDir::toNativeSeparators(aplicacion), argumentos);
#else
    Q_UNUSED(aplicacion);
    return QDesktopServices::openUrl(QUrl::fromLocalFile(ruta));
#endif
}

bool Acciones::abrirEn(const QString& ruta, const Destino& destino,
                       const QString& navegador) {
    if (ruta.isEmpty() || !destino.vale()) return abrir(ruta);

    // Con qué se abrió, no qué había dentro.
    RegistroDeAcciones::elDelProceso().apuntar(RegistroDeAcciones::Que::Abierto,
                                               ruta, destino.nombre);

    switch (destino.clase) {
        case ClaseDestino::Explorador:
            return verLaCarpetaQueLoContiene(ruta);
        case ClaseDestino::Navegador:
            // Un archivo del disco se le pasa como dirección de archivo, no
            // como búsqueda: el navegador abre un PDF o un HTML tan bien como
            // cualquier programa.
            return integracion::abrirEnNavegador(
                QUrl::fromLocalFile(QDir::toNativeSeparators(ruta)).toString(
                    QUrl::FullyEncoded),
                navegador);
        case ClaseDestino::Aplicacion:
            break;
    }

    // Una aplicación de la Tienda no tiene ejecutable con el que llamarla: hay
    // que pasar por la carpeta de aplicaciones del shell, y entonces lo que se
    // abre es la aplicación, no el archivo dentro de ella. Con lo que Windows
    // tenga asociado se abre mejor que sin abrirse.
    const bool esPaquete = destino.lanzador.contains(QLatin1Char('!'))
                           || !QFileInfo::exists(destino.lanzador);
    if (esPaquete) return abrir(ruta);

    return abrirCon(ruta, destino.lanzador);
}

bool Acciones::abrirAplicacion(const QString& lanzador) {
    if (lanzador.isEmpty()) return false;

#ifdef Q_OS_WIN
    // Los paquetes instalados no tienen ruta: se abren por su identificador, a
    // través de la carpeta de aplicaciones del shell.
    if (lanzador.contains(QLatin1Char('!')) || !QFileInfo::exists(lanzador))
        return conElShell(QStringLiteral("shell:AppsFolder\\") + lanzador);
    return conElShell(QDir::toNativeSeparators(lanzador));
#else
    return QDesktopServices::openUrl(QUrl::fromLocalFile(lanzador));
#endif
}

bool Acciones::verLaCarpetaQueLoContiene(const QString& ruta) {
    if (ruta.isEmpty()) return false;
    const QFileInfo info(ruta);
    if (!info.exists()) return false;

#ifdef Q_OS_WIN
    ComEnEsteHilo com;
    const QString nativa = QDir::toNativeSeparators(ruta);
    PIDLIST_ABSOLUTE id = ::ILCreateFromPathW(
        reinterpret_cast<const wchar_t*>(nativa.utf16()));
    if (id) {
        // Abre la carpeta y deja el archivo seleccionado dentro.
        const HRESULT hr = ::SHOpenFolderAndSelectItems(id, 0, nullptr, 0);
        ::ILFree(id);
        if (SUCCEEDED(hr)) return true;
    }
    // Si no se pudo, al menos se abre la carpeta.
    return conElShell(QDir::toNativeSeparators(info.absolutePath()));
#else
    return QDesktopServices::openUrl(QUrl::fromLocalFile(info.absolutePath()));
#endif
}

bool Acciones::copiarLaRuta(const QString& ruta) {
    if (ruta.isEmpty()) return false;
    QClipboard* portapapeles = QGuiApplication::clipboard();
    if (!portapapeles) return false;
    portapapeles->setText(QDir::toNativeSeparators(ruta));
    return true;
}

bool Acciones::aLaPapelera(const QString& ruta) {
    if (ruta.isEmpty() || !QFileInfo::exists(ruta)) return false;
#ifdef Q_OS_WIN
    const bool bien = operacionDeArchivo(ruta, /*aLaPapelera=*/true);
#else
    const bool bien = QFile::moveToTrash(ruta);
#endif
    // Se apunta **aqui**, que es por donde pasa todo lo que manda algo a la
    // papelera: la ventana, la consola y las macros. Una puerta nueva queda
    // apuntada sola, sin que nadie se acuerde de anadir la linea.
    //
    // Y se apunta **la ruta**, no lo que habia dentro. Las reglas 6 y 7 no se
    // tocan.
    if (bien)
        RegistroDeAcciones::elDelProceso().apuntar(
            RegistroDeAcciones::Que::ALaPapelera, ruta);
    return bien;
}

bool Acciones::borrarDelDisco(const QString& ruta) {
    if (ruta.isEmpty() || !QFileInfo::exists(ruta)) return false;
#ifdef Q_OS_WIN
    const bool bien = operacionDeArchivo(ruta, /*aLaPapelera=*/false);
#else
    const QFileInfo info(ruta);
    const bool bien =
        info.isDir() ? QDir(ruta).removeRecursively() : QFile::remove(ruta);
#endif
    if (bien)
        RegistroDeAcciones::elDelProceso().apuntar(
            RegistroDeAcciones::Que::Borrado, ruta);
    return bien;
}

bool Acciones::mover(const QString& deDonde, const QString& aQueCarpeta) {
    if (deDonde.isEmpty() || aQueCarpeta.isEmpty()) return false;
    if (!QFileInfo::exists(deDonde)) return false;
    if (!crearCarpeta(aQueCarpeta)) return false;
#ifdef Q_OS_WIN
    const bool bien = operacionConDestino(FO_MOVE, deDonde, aQueCarpeta);
#else
    const QString a = QDir(aQueCarpeta).filePath(QFileInfo(deDonde).fileName());
    const bool bien = QFile::rename(deDonde, a);
#endif
    if (bien)
        RegistroDeAcciones::elDelProceso().apuntar(
            RegistroDeAcciones::Que::Movido, deDonde, aQueCarpeta);
    return bien;
}

bool Acciones::copiar(const QString& deDonde, const QString& aQueCarpeta) {
    if (deDonde.isEmpty() || aQueCarpeta.isEmpty()) return false;
    if (!QFileInfo::exists(deDonde)) return false;
    if (!crearCarpeta(aQueCarpeta)) return false;
#ifdef Q_OS_WIN
    const bool bien = operacionConDestino(FO_COPY, deDonde, aQueCarpeta);
#else
    const QString a = QDir(aQueCarpeta).filePath(QFileInfo(deDonde).fileName());
    const bool bien = QFile::copy(deDonde, a);
#endif
    if (bien)
        RegistroDeAcciones::elDelProceso().apuntar(
            RegistroDeAcciones::Que::Movido, deDonde, aQueCarpeta);
    return bien;
}

bool Acciones::renombrar(const QString& ruta, const QString& nombreNuevo) {
    if (ruta.isEmpty() || nombreNuevo.isEmpty()) return false;
    if (!QFileInfo::exists(ruta)) return false;

    // Un nombre, no una ruta. Una macro no saca algo de su carpeta con un
    // renombrado: para eso está `mover`, que se ve en la macro que es mover.
    if (nombreNuevo.contains(QLatin1Char('\\')) || nombreNuevo.contains(QLatin1Char('/')))
        return false;

    const QString aDonde =
        QDir(QFileInfo(ruta).absolutePath()).filePath(nombreNuevo);
    if (QFileInfo::exists(aDonde)) return false;
#ifdef Q_OS_WIN
    return operacionConDestino(FO_RENAME, ruta, aDonde);
#else
    return QFile::rename(ruta, aDonde);
#endif
}

bool Acciones::crearCarpeta(const QString& ruta) {
    if (ruta.isEmpty()) return false;
    if (QFileInfo(ruta).isDir()) return true;   // ya estaba: no es un fallo
    if (QFileInfo::exists(ruta)) return false;  // hay un archivo con ese nombre
    return QDir().mkpath(ruta);
}

QList<AppQueAbre> Acciones::aplicacionesQueAbren(const QString& ruta) {
    QList<AppQueAbre> lista;
    const QString extension = QFileInfo(ruta).suffix().toLower();
    if (extension.isEmpty()) return lista;

#ifdef Q_OS_WIN
    ComEnEsteHilo com;
    const QString punto = QLatin1Char('.') + extension;

    IEnumAssocHandlers* enumerador = nullptr;
    if (FAILED(::SHAssocEnumHandlers(reinterpret_cast<const wchar_t*>(punto.utf16()),
                                     ASSOC_FILTER_RECOMMENDED, &enumerador))
        || !enumerador)
        return lista;

    for (;;) {
        IAssocHandler* manejador = nullptr;
        ULONG traidos = 0;
        if (enumerador->Next(1, &manejador, &traidos) != S_OK || traidos == 0) break;

        AppQueAbre app;
        PWSTR texto = nullptr;
        if (SUCCEEDED(manejador->GetUIName(&texto))) app.nombre = deCoTaskMem(texto);
        if (SUCCEEDED(manejador->GetName(&texto))) app.comando = deCoTaskMem(texto);

        PWSTR iconoRuta = nullptr;
        int iconoIndice = 0;
        if (SUCCEEDED(manejador->GetIconLocation(&iconoRuta, &iconoIndice)))
            app.icono = QStringLiteral("%1,%2").arg(deCoTaskMem(iconoRuta))
                            .arg(iconoIndice);

        app.esLaDeSiempre = manejador->IsRecommended() == S_OK && lista.isEmpty();
        manejador->Release();

        if (!app.nombre.isEmpty()) lista.append(app);
        if (lista.size() >= 12) break;  // más de una docena no le sirve a nadie
    }
    enumerador->Release();
#endif
    return lista;
}

bool Acciones::buscarEnLaWeb(const QString& texto, const QString& navegador) {
    const QString limpio = texto.trimmed();
    if (limpio.isEmpty()) return false;

    QUrl url(QStringLiteral("https://www.google.com/search"));
    QUrlQuery consulta;
    consulta.addQueryItem(QStringLiteral("q"), limpio);
    url.setQuery(consulta);
    return integracion::abrirEnNavegador(url.toString(QUrl::FullyEncoded), navegador);
}

QString Acciones::crearCarpetaNueva(const QString& dentroDe) {
    QDir carpeta(dentroDe);
    if (dentroDe.isEmpty() || !carpeta.exists()) return {};

    // El mismo criterio que el Explorador: "Nueva carpeta", y si ya está,
    // "Nueva carpeta (2)", "(3)"… hasta encontrar un hueco.
    const QString base = QStringLiteral("Nueva carpeta");
    QString nombre = base;
    for (int n = 2; carpeta.exists(nombre) && n < 1000; ++n)
        nombre = QStringLiteral("%1 (%2)").arg(base).arg(n);
    if (carpeta.exists(nombre)) return {};
    if (!carpeta.mkdir(nombre)) return {};

    const QString creada = QDir::toNativeSeparators(carpeta.filePath(nombre));
    // Y se deja a la vista, seleccionada, para poder ponerle nombre en seguida.
    verLaCarpetaQueLoContiene(creada);
    return creada;
}

}  // namespace lemon
