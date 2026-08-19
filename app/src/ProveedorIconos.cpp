#include "ProveedorIconos.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QPainter>

#include "lemon/Ajustes.h"

#ifdef Q_OS_WIN
#include <windows.h>

#include <shellapi.h>
#include <shlwapi.h>
#endif

namespace lemon {

namespace {

// Extensiones cuyo icono es propio de cada archivo y no de su tipo: un
// ejecutable lleva el suyo dentro, y un acceso directo apunta a otro.
bool tieneIconoPropio(const QString& extension) {
    static const QStringList propias = {QStringLiteral("exe"), QStringLiteral("lnk"),
                                        QStringLiteral("ico"), QStringLiteral("cpl"),
                                        QStringLiteral("msc"), QStringLiteral("url")};
    return propias.contains(extension, Qt::CaseInsensitive);
}

#ifdef Q_OS_WIN

// Pasa un HICON a un pixmap, respetando el canal alfa. La conversión que trae
// Qt pierde la transparencia en algunos iconos del sistema, así que se lee el
// mapa de bits a mano.
QPixmap deHicon(HICON icono) {
    if (!icono) return {};

    ICONINFO info{};
    if (!::GetIconInfo(icono, &info)) return {};

    BITMAP bm{};
    QPixmap resultado;
    if (::GetObjectW(info.hbmColor, sizeof(bm), &bm) && bm.bmWidth > 0) {
        const int ancho = bm.bmWidth;
        const int alto = bm.bmHeight;

        BITMAPINFO cabecera{};
        cabecera.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        cabecera.bmiHeader.biWidth = ancho;
        cabecera.bmiHeader.biHeight = -alto;  // de arriba abajo
        cabecera.bmiHeader.biPlanes = 1;
        cabecera.bmiHeader.biBitCount = 32;
        cabecera.bmiHeader.biCompression = BI_RGB;

        QImage img(ancho, alto, QImage::Format_ARGB32_Premultiplied);
        const HDC dc = ::GetDC(nullptr);
        if (::GetDIBits(dc, info.hbmColor, 0, static_cast<UINT>(alto), img.bits(),
                        &cabecera, DIB_RGB_COLORS)) {
            // Si el icono no trae alfa —los antiguos no lo traen— se usa su
            // máscara para saber qué es transparente.
            bool hayAlfa = false;
            for (int y = 0; y < alto && !hayAlfa; ++y)
                for (int x = 0; x < ancho; ++x)
                    if (qAlpha(img.pixel(x, y)) != 0) {
                        hayAlfa = true;
                        break;
                    }

            if (!hayAlfa && info.hbmMask) {
                QImage mascara(ancho, alto, QImage::Format_ARGB32);
                if (::GetDIBits(dc, info.hbmMask, 0, static_cast<UINT>(alto),
                                mascara.bits(), &cabecera, DIB_RGB_COLORS)) {
                    for (int y = 0; y < alto; ++y)
                        for (int x = 0; x < ancho; ++x) {
                            const bool transparente = (mascara.pixel(x, y) & 0xFFFFFF) != 0;
                            QRgb p = img.pixel(x, y);
                            img.setPixel(x, y, transparente ? (p & 0x00FFFFFF)
                                                            : (p | 0xFF000000));
                        }
                }
            }
            resultado = QPixmap::fromImage(img);
        }
        ::ReleaseDC(nullptr, dc);
    }

    if (info.hbmColor) ::DeleteObject(info.hbmColor);
    if (info.hbmMask) ::DeleteObject(info.hbmMask);
    return resultado;
}

// El icono que Windows le pone a algo. Con `soloPorTipo` no se toca el disco:
// se le pide el icono del tipo de archivo, que es lo que hace falta para
// pintar una lista deprisa.
QPixmap iconoDelSistema(const QString& ruta, bool esCarpeta, bool soloPorTipo, bool grande) {
    SHFILEINFOW info{};
    UINT banderas = SHGFI_ICON | (grande ? SHGFI_LARGEICON : SHGFI_SMALLICON);
    DWORD atributos = 0;
    if (soloPorTipo) {
        banderas |= SHGFI_USEFILEATTRIBUTES;
        atributos = esCarpeta ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
    }

    if (!::SHGetFileInfoW(reinterpret_cast<const wchar_t*>(ruta.utf16()), atributos, &info,
                          sizeof(info), banderas))
        return {};

    const QPixmap px = deHicon(info.hIcon);
    if (info.hIcon) ::DestroyIcon(info.hIcon);
    return px;
}

QString nombreDeLaAppAsociada(const QString& extension) {
    if (extension.isEmpty()) return {};
    const QString punto = QLatin1Char('.') + extension;

    DWORD largo = 0;
    if (FAILED(::AssocQueryStringW(ASSOCF_NOTRUNCATE, ASSOCSTR_FRIENDLYAPPNAME,
                                   reinterpret_cast<const wchar_t*>(punto.utf16()),
                                   nullptr, nullptr, &largo))
        || largo == 0)
        return {};

    QString salida(static_cast<int>(largo), QChar());
    if (FAILED(::AssocQueryStringW(ASSOCF_NOTRUNCATE, ASSOCSTR_FRIENDLYAPPNAME,
                                   reinterpret_cast<const wchar_t*>(punto.utf16()),
                                   nullptr,
                                   reinterpret_cast<wchar_t*>(salida.data()), &largo)))
        return {};

    salida.resize(static_cast<int>(largo == 0 ? 0 : largo - 1));
    return salida.trimmed();
}

#endif  // Q_OS_WIN

}  // namespace

ProveedorIconos::ProveedorIconos(QObject* padre) : QObject(padre) {}
ProveedorIconos::~ProveedorIconos() = default;

QString ProveedorIconos::carpetaDeCache() {
    return QDir(Ajustes::carpetaDatos()).filePath(QStringLiteral("iconos"));
}

bool ProveedorIconos::olvidarCacheDeDisco() {
    QDir d(carpetaDeCache());
    return !d.exists() || d.removeRecursively();
}

void ProveedorIconos::vaciarMemoria() {
    m_memoria.clear();
    m_nombresDeApp.clear();
}

QString ProveedorIconos::claveDe(const QString& ruta, bool esCarpeta) const {
    if (esCarpeta) return QStringLiteral("carpeta");

    const QString extension = QFileInfo(ruta).suffix().toLower();
    if (extension.isEmpty()) return QStringLiteral("sin-extension");
    // Lo que tiene icono propio se guarda por su ruta; el resto, por tipo, que
    // es lo que hace que una carpeta con mil fotos use un único icono.
    if (tieneIconoPropio(extension))
        return QStringLiteral("propio:") + ruta.toLower();
    return QStringLiteral("ext:") + extension;
}

// ── caché de disco ──────────────────────────────────────────────────────────

QPixmap ProveedorIconos::desdeCache(const QString& clave, int lado, qreal densidad) {
    const QString nombre =
        QString::fromLatin1(
            QCryptographicHash::hash(clave.toUtf8(), QCryptographicHash::Sha1).toHex())
        + QStringLiteral("-%1.png").arg(qRound(lado * densidad));
    const QString ruta = QDir(carpetaDeCache()).filePath(nombre);

    QPixmap px;
    if (px.load(ruta)) {
        px.setDevicePixelRatio(densidad);
        return px;
    }
    return {};
}

void ProveedorIconos::guardarEnCache(const QString& clave, const QPixmap& px) {
    if (px.isNull()) return;
    QDir().mkpath(carpetaDeCache());

    const QString nombre =
        QString::fromLatin1(
            QCryptographicHash::hash(clave.toUtf8(), QCryptographicHash::Sha1).toHex())
        + QStringLiteral("-%1.png").arg(px.width());
    px.save(QDir(carpetaDeCache()).filePath(nombre), "PNG");
}

// ── iconos ──────────────────────────────────────────────────────────────────

QPixmap ProveedorIconos::paraRuta(const QString& ruta, bool esCarpeta, int lado,
                                  qreal densidad) {
    if (lado <= 0) return {};

    const QString clave = claveDe(ruta, esCarpeta);
    const QString claveConTamano = QStringLiteral("%1|%2|%3").arg(clave).arg(lado)
                                       .arg(densidad, 0, 'f', 2);

    const auto enMemoria = m_memoria.constFind(claveConTamano);
    if (enMemoria != m_memoria.constEnd()) return *enMemoria;

    QPixmap px = desdeCache(clave, lado, densidad);

#ifdef Q_OS_WIN
    if (px.isNull()) {
        // Solo se toca el disco cuando el icono es propio del archivo; para el
        // resto basta con el icono del tipo, que no abre nada.
        const bool propio = clave.startsWith(QLatin1String("propio:"));
        px = iconoDelSistema(ruta, esCarpeta, !propio, lado > 24);
        if (px.isNull() && propio)
            px = iconoDelSistema(ruta, esCarpeta, true, lado > 24);
        if (!px.isNull()) guardarEnCache(clave, px);
    }
#endif

    if (!px.isNull() && px.width() != qRound(lado * densidad)) {
        px = px.scaled(qRound(lado * densidad), qRound(lado * densidad),
                       Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    if (!px.isNull()) px.setDevicePixelRatio(densidad);

    m_memoria.insert(claveConTamano, px);
    return px;
}

QPixmap ProveedorIconos::paraAplicacion(const QString& icono, const QString& ejecutable,
                                        int lado, qreal densidad) {
    // Las aplicaciones dicen de dónde sacar su icono con "ruta,indice"; si no
    // se puede, se recurre a su ejecutable.
    QString ruta = icono;
    const int coma = ruta.lastIndexOf(QLatin1Char(','));
    if (coma > 2) ruta = ruta.left(coma);
    if (ruta.isEmpty() || !QFileInfo::exists(ruta)) ruta = ejecutable;
    if (ruta.isEmpty()) return {};

    const QString clave = QStringLiteral("app:") + ruta.toLower();
    const QString claveConTamano = QStringLiteral("%1|%2|%3").arg(clave).arg(lado)
                                       .arg(densidad, 0, 'f', 2);

    const auto enMemoria = m_memoria.constFind(claveConTamano);
    if (enMemoria != m_memoria.constEnd()) return *enMemoria;

    QPixmap px = desdeCache(clave, lado, densidad);
#ifdef Q_OS_WIN
    if (px.isNull()) {
        px = iconoDelSistema(ruta, false, false, lado > 24);
        if (!px.isNull()) guardarEnCache(clave, px);
    }
#endif
    if (!px.isNull() && px.width() != qRound(lado * densidad)) {
        px = px.scaled(qRound(lado * densidad), qRound(lado * densidad),
                       Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    if (!px.isNull()) px.setDevicePixelRatio(densidad);

    m_memoria.insert(claveConTamano, px);
    return px;
}

QString ProveedorIconos::aplicacionQueAbre(const QString& ruta) {
    const QString extension = QFileInfo(ruta).suffix().toLower();
    if (extension.isEmpty()) return {};

    const auto ya = m_nombresDeApp.constFind(extension);
    if (ya != m_nombresDeApp.constEnd()) return *ya;

    QString nombre;
#ifdef Q_OS_WIN
    nombre = nombreDeLaAppAsociada(extension);
    // Cuando no hay nada asociado, Windows contesta con el texto de su propio
    // dialogo. Eso no es el nombre de ninguna aplicacion.
    for (const char* excusa : {"Elegir una aplicacion", "Choose an app", "Pick an app",
                               "Buscar una aplicacion", "Look for an app"})
        if (nombre.compare(QLatin1String(excusa), Qt::CaseInsensitive) == 0) nombre.clear();
    if (nombre.startsWith(QLatin1String("Elegir una aplicaci"), Qt::CaseInsensitive)
        || nombre.startsWith(QLatin1String("Buscar una aplicaci"), Qt::CaseInsensitive))
        nombre.clear();
#endif
    m_nombresDeApp.insert(extension, nombre);
    return nombre;
}

}  // namespace lemon
