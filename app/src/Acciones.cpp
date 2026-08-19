#include "Acciones.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QUrl>
#include <QUrlQuery>

#ifdef Q_OS_WIN
#include <windows.h>

#include <shellapi.h>
#endif

namespace lemon {

namespace {

#ifdef Q_OS_WIN
// Abre algo con el shell, que es lo mismo que hacer doble clic en el
// Explorador: respeta las asociaciones del usuario y no ejecuta nada por su
// cuenta.
bool conElShell(const QString& que, const QString& argumentos = QString()) {
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    info.lpVerb = L"open";
    info.lpFile = reinterpret_cast<const wchar_t*>(que.utf16());
    info.lpParameters =
        argumentos.isEmpty() ? nullptr
                             : reinterpret_cast<const wchar_t*>(argumentos.utf16());
    info.nShow = SW_SHOWNORMAL;
    return ::ShellExecuteExW(&info) != FALSE;
}
#endif

}  // namespace

bool Acciones::abrir(const QString& ruta) {
    if (ruta.isEmpty()) return false;
    const QFileInfo info(ruta);
    if (!info.exists()) return false;

#ifdef Q_OS_WIN
    return conElShell(QDir::toNativeSeparators(ruta));
#else
    return QDesktopServices::openUrl(QUrl::fromLocalFile(ruta));
#endif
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

bool Acciones::buscarEnLaWeb(const QString& texto) {
    const QString limpio = texto.trimmed();
    if (limpio.isEmpty()) return false;

    QUrl url(QStringLiteral("https://www.google.com/search"));
    QUrlQuery consulta;
    consulta.addQueryItem(QStringLiteral("q"), limpio);
    url.setQuery(consulta);
    return QDesktopServices::openUrl(url);
}

}  // namespace lemon
