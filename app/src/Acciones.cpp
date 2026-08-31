#include "Acciones.h"

#include "lemon/Textos.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QMimeData>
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
// La misma lista, con varios dentro: cada uno con su cero y **dos** al final.
//
// Es lo que hace que doce archivos se muevan en una sola operacion del shell: una
// barra de progreso, un deshacer y, si hay que elevar, una sola vez.
std::vector<wchar_t> comoListaDelShell(const QStringList& cuales) {
    std::vector<wchar_t> v;
    for (const QString& una : cuales) {
        const QString nativa = QDir::toNativeSeparators(una);
        const size_t antes = v.size();
        v.resize(antes + size_t(nativa.size()) + 1, L'\0');
        nativa.toWCharArray(v.data() + antes);
    }
    v.push_back(L'\0');
    return v;
}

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

// ── varios de una vez ───────────────────────────────────────
//
// **Una sola operacion del shell**, no doce llamadas: una barra de progreso, un
// solo deshacer con Ctrl+Z, y un solo dialogo de permisos si hay que elevar.
namespace {

bool variosConDestino(UINT que, const QStringList& cuales,
                      const QString& aQueCarpeta,
                      RegistroDeAcciones::Que comoSeApunta) {
    if (cuales.isEmpty() || aQueCarpeta.isEmpty()) return false;

    QStringList losQueEstan;
    for (const QString& una : cuales)
        if (QFileInfo::exists(una)) losQueEstan.append(una);
    if (losQueEstan.isEmpty()) return false;
    if (!Acciones::crearCarpeta(aQueCarpeta)) return false;

#ifdef Q_OS_WIN
    std::vector<wchar_t> origen = comoListaDelShell(losQueEstan);
    std::vector<wchar_t> destino = comoListaDelShell(aQueCarpeta);

    SHFILEOPSTRUCTW op{};
    op.wFunc = que;
    op.pFrom = origen.data();
    op.pTo = destino.data();
    // `FOF_MULTIDESTFILES` **no** va: hay un destino para todos, que es la
    // carpeta. Y `FOF_RENAMEONCOLLISION` si: si en el destino ya hay uno con ese
    // nombre, Windows le pone «(2)» en vez de pisarlo. Mover doce con un nombre
    // repetido no puede perder ninguno.
    op.fFlags = FOF_NOCONFIRMATION | FOF_NOCONFIRMMKDIR | FOF_NOERRORUI
                | FOF_SILENT | FOF_ALLOWUNDO | FOF_RENAMEONCOLLISION;

    const int r = ::SHFileOperationW(&op);
    const bool bien = r == 0 && !op.fAnyOperationsAborted;
#else
    bool bien = true;
    for (const QString& una : losQueEstan) {
        const QString a = QDir(aQueCarpeta).filePath(QFileInfo(una).fileName());
        bien = (que == FO_MOVE ? QFile::rename(una, a) : QFile::copy(una, a)) && bien;
    }
#endif

    // Se apunta **cuantos y adonde**, no lo que había dentro. Reglas 6 y 7.
    if (bien)
        RegistroDeAcciones::elDelProceso().apuntar(
            comoSeApunta,
            QStringLiteral("%1 · %2").arg(losQueEstan.size()).arg(
                losQueEstan.first()),
            aQueCarpeta);
    return bien;
}

}  // namespace

bool Acciones::moverVarios(const QStringList& cuales, const QString& aQueCarpeta) {
    return variosConDestino(FO_MOVE, cuales, aQueCarpeta,
                            RegistroDeAcciones::Que::Movido);
}

bool Acciones::copiarVarios(const QStringList& cuales, const QString& aQueCarpeta) {
    return variosConDestino(FO_COPY, cuales, aQueCarpeta,
                            RegistroDeAcciones::Que::Movido);
}

// ── el portapapeles de archivos de Windows ────────────────────────
//
// El del sistema, con `CF_HDROP` y la marca `Preferred DropEffect`, que es
// exactamente lo que pone el Explorador. Por eso pegar funciona alli y viene de
// alli: no hay un formato de Lemon por medio.
//
// **Y esto no entra en Lemon Clipboard.** Por ahi pasan contrasenas y la regla 7
// dice que eso no se guarda en disco; ademas un archivo cortado no es algo
// copiado, es una operacion pendiente.
bool Acciones::alPortapapelesDeArchivos(const QStringList& cuales, bool cortar) {
    if (cuales.isEmpty()) return false;

    QList<QUrl> comoUrls;
    for (const QString& una : cuales)
        comoUrls.append(QUrl::fromLocalFile(QDir::toNativeSeparators(una)));

    auto* datos = new QMimeData;
    datos->setUrls(comoUrls);

    // La marca que distingue copiar de cortar. Son los mismos archivos: lo que
    // cambia es lo que hara quien pegue.
    QByteArray efecto(4, '\0');
    efecto[0] = cortar ? 2 : 5;   // DROPEFFECT_MOVE : DROPEFFECT_COPY
    datos->setData(QStringLiteral("Preferred DropEffect"), efecto);

    QClipboard* portapapeles = QGuiApplication::clipboard();
    if (!portapapeles) {
        delete datos;
        return false;
    }
    portapapeles->setMimeData(datos);
    return true;
}

QStringList Acciones::loQueHayParaPegar(bool* eraCortar) {
    if (eraCortar) *eraCortar = false;

    QClipboard* portapapeles = QGuiApplication::clipboard();
    if (!portapapeles) return {};
    const QMimeData* que = portapapeles->mimeData();
    if (!que || !que->hasUrls()) return {};

    QStringList cuales;
    for (const QUrl& u : que->urls()) {
        if (!u.isLocalFile()) continue;
        cuales.append(QDir::toNativeSeparators(u.toLocalFile()));
    }

    const QByteArray efecto = que->data(QStringLiteral("Preferred DropEffect"));
    if (eraCortar && efecto.size() >= 1) *eraCortar = (efecto.at(0) & 2) != 0;
    return cuales;
}

int Acciones::pegarEn(const QString& carpeta, QString* porque) {
    Q_UNUSED(porque);
    if (carpeta.isEmpty()) return 0;

    bool eraCortar = false;
    const QStringList cuales = loQueHayParaPegar(&eraCortar);
    if (cuales.isEmpty()) return 0;

    // **Aqui es donde un cortar mueve de verdad.** Hasta este momento no se ha
    // tocado nada: un «cortar» que ya borro es el fallo del que se habla en
    // internet.
    const bool bien = eraCortar ? moverVarios(cuales, carpeta)
                                : copiarVarios(cuales, carpeta);
    if (!bien) return 0;

    // Y lo cortado se suelta: pegarlo dos veces moveria lo que ya no esta.
    if (eraCortar)
        if (QClipboard* p = QGuiApplication::clipboard()) p->clear();

    return int(cuales.size());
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

QString Acciones::nombreLibreParaCarpeta(const QString& dentroDe) {
    // Del catalogo: en un Windows en ingles la carpeta se llamaba «Nueva
    // carpeta», que no es lo que espera nadie alli.
    const QString base = T(Txt::accion_carpetaNueva);
    QDir carpeta(dentroDe);
    if (dentroDe.isEmpty() || !carpeta.exists()) return base;

    QString nombre = base;
    for (int n = 2; carpeta.exists(nombre) && n < 1000; ++n)
        nombre = QStringLiteral("%1 (%2)").arg(base).arg(n);
    return nombre;
}

QString Acciones::porQueNoValeEseNombre(const QString& nombre, const QString& dentroDe) {
    const QString limpio = nombre.trimmed();
    if (limpio.isEmpty()) return T(Txt::carpeta_sinNombre);

    // Los que Windows no deja usar nunca.
    static const QString prohibidos = QStringLiteral("\\/:*?\"<>|");
    for (const QChar c : limpio)
        if (prohibidos.contains(c))
            return F(Txt::carpeta_caracterProhibido)
                .con(QStringLiteral("cuales"), prohibidos);

    // El punto del final Windows se lo come sin avisar, y entonces la carpeta
    // no se llama como se escribió. Eso sí se dice.
    //
    // Los espacios de los lados, en cambio, se recortan y ya está: quien
    // escribe « Enero » quiere «Enero», y rechazárselo sería quisquilloso por
    // un espacio que ni se ve.
    if (limpio.endsWith(QLatin1Char('.'))) return T(Txt::carpeta_acabaMal);

    // Los nombres reservados desde los tiempos del DOS. Cuentan con extensión y
    // sin ella: `NUL` y `NUL.txt` fallan los dos.
    static const QStringList reservados = {
        QStringLiteral("CON"),  QStringLiteral("PRN"),  QStringLiteral("AUX"),
        QStringLiteral("NUL"),  QStringLiteral("COM1"), QStringLiteral("COM2"),
        QStringLiteral("COM3"), QStringLiteral("COM4"), QStringLiteral("COM5"),
        QStringLiteral("COM6"), QStringLiteral("COM7"), QStringLiteral("COM8"),
        QStringLiteral("COM9"), QStringLiteral("LPT1"), QStringLiteral("LPT2"),
        QStringLiteral("LPT3"), QStringLiteral("LPT4"), QStringLiteral("LPT5"),
        QStringLiteral("LPT6"), QStringLiteral("LPT7"), QStringLiteral("LPT8"),
        QStringLiteral("LPT9"),
    };
    const QString sinExtension = limpio.section(QLatin1Char('.'), 0, 0).toUpper();
    if (reservados.contains(sinExtension))
        return F(Txt::carpeta_nombreReservado).con(QStringLiteral("cual"), limpio);

    if (!dentroDe.isEmpty() && QDir(dentroDe).exists(limpio))
        return F(Txt::carpeta_yaExiste).con(QStringLiteral("cual"), limpio);

    return {};
}

QString Acciones::crearCarpetaNueva(const QString& dentroDe, const QString& nombre) {
    QDir carpeta(dentroDe);
    if (dentroDe.isEmpty() || !carpeta.exists()) return {};
    if (!porQueNoValeEseNombre(nombre, dentroDe).isEmpty()) return {};
    if (!carpeta.mkdir(nombre.trimmed())) return {};

    const QString creada = QDir::toNativeSeparators(carpeta.filePath(nombre.trimmed()));
    // Y se deja a la vista, seleccionada.
    verLaCarpetaQueLoContiene(creada);
    return creada;
}

}  // namespace lemon
