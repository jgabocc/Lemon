#include "ProveedorIconos.h"
#include <QFutureWatcher>
#include <QtConcurrent>

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QPainter>

#include "lemon/Ajustes.h"

#ifdef Q_OS_WIN
#include <windows.h>

#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shobjidl.h>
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
// Se usa mas arriba de donde esta escrita.
QImage iconoDeLaListaDeAplicaciones(const QString& lanzador, int lado, qreal densidad);
// La miniatura de verdad de un archivo: la foto, no el icono de su tipo.
QImage miniaturaDeVerdad(const QString& ruta, int lado, qreal densidad);

QImage deHicon(HICON icono) {
    if (!icono) return {};

    ICONINFO info{};
    if (!::GetIconInfo(icono, &info)) return {};

    BITMAP bm{};
    QImage resultado;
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
            resultado = img;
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
QImage iconoDelSistema(const QString& ruta, bool esCarpeta, bool soloPorTipo, bool grande) {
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

    const QImage px = deHicon(info.hIcon);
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

// Lo que Windows ensena de un archivo cuando lo mira de cerca.
//
// Es la misma fabrica que da el icono de una aplicacion, pero sin pedirle que
// se limite al icono: para una foto devuelve la foto. Es lo que hace que una
// captura se vea en la lista en vez de salir como un PNG cualquiera.
QImage miniaturaDeVerdad(const QString& ruta, int lado, qreal densidad) {
    if (ruta.isEmpty()) return {};

    const QString nativa = QDir::toNativeSeparators(ruta);
    IShellItemImageFactory* fabrica = nullptr;
    if (FAILED(::SHCreateItemFromParsingName(
            reinterpret_cast<const wchar_t*>(nativa.utf16()), nullptr,
            IID_PPV_ARGS(&fabrica)))
        || !fabrica)
        return {};

    const int pedido = qRound(lado * densidad);
    QImage salida;
    SIZE tamano{pedido, pedido};
    HBITMAP mapa = nullptr;
    if (SUCCEEDED(fabrica->GetImage(tamano, SIIGBF_BIGGERSIZEOK, &mapa)) && mapa) {
        BITMAP bm{};
        if (::GetObjectW(mapa, sizeof(bm), &bm) && bm.bmWidth > 0) {
            BITMAPINFO cabecera{};
            cabecera.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            cabecera.bmiHeader.biWidth = bm.bmWidth;
            cabecera.bmiHeader.biHeight = -bm.bmHeight;
            cabecera.bmiHeader.biPlanes = 1;
            cabecera.bmiHeader.biBitCount = 32;
            cabecera.bmiHeader.biCompression = BI_RGB;

            QImage img(bm.bmWidth, bm.bmHeight, QImage::Format_ARGB32_Premultiplied);
            const HDC dc = ::GetDC(nullptr);
            if (::GetDIBits(dc, mapa, 0, static_cast<UINT>(bm.bmHeight), img.bits(),
                            &cabecera, DIB_RGB_COLORS))
                salida = img.copy();
            ::ReleaseDC(nullptr, dc);
        }
        ::DeleteObject(mapa);
    }
    fabrica->Release();
    return salida;
}

QImage iconoDeLaListaDeAplicaciones(const QString& lanzador, int lado, qreal densidad) {
    if (lanzador.isEmpty()) return {};

    // Así es como se nombra a una aplicación cualquiera en el shell.
    const QString comoLoNombraElShell =
        QStringLiteral("shell:AppsFolder\\") + lanzador;

    IShellItemImageFactory* fabrica = nullptr;
    if (FAILED(::SHCreateItemFromParsingName(
            reinterpret_cast<const wchar_t*>(comoLoNombraElShell.utf16()), nullptr,
            IID_PPV_ARGS(&fabrica)))
        || !fabrica)
        return {};

    const int pedido = qRound(lado * densidad);
    QImage px;
    SIZE tamano{pedido, pedido};
    HBITMAP mapa = nullptr;
    // Que lo escale si hace falta y que no devuelva nada si de verdad no hay.
    if (SUCCEEDED(fabrica->GetImage(tamano, SIIGBF_BIGGERSIZEOK | SIIGBF_ICONONLY, &mapa))
        && mapa) {
        BITMAP bm{};
        if (::GetObjectW(mapa, sizeof(bm), &bm) && bm.bmWidth > 0) {
            BITMAPINFO cabecera{};
            cabecera.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            cabecera.bmiHeader.biWidth = bm.bmWidth;
            cabecera.bmiHeader.biHeight = -bm.bmHeight;  // de arriba abajo
            cabecera.bmiHeader.biPlanes = 1;
            cabecera.bmiHeader.biBitCount = 32;
            cabecera.bmiHeader.biCompression = BI_RGB;

            QImage img(bm.bmWidth, bm.bmHeight, QImage::Format_ARGB32_Premultiplied);
            const HDC dc = ::GetDC(nullptr);
            if (::GetDIBits(dc, mapa, 0, static_cast<UINT>(bm.bmHeight), img.bits(),
                            &cabecera, DIB_RGB_COLORS))
                px = img.copy();
            ::ReleaseDC(nullptr, dc);
        }
        ::DeleteObject(mapa);
    }
    fabrica->Release();
    return px;
}

#endif  // Q_OS_WIN

}  // namespace

ProveedorIconos::ProveedorIconos(QObject* padre) : QObject(padre) {
    // Dos a la vez y no mas. Preguntarle iconos a Windows no va mas rapido por
    // preguntarle de veinte sitios, y con la lista rehaciendose en cada tecla
    // habria decenas de peticiones en vuelo sin que a nadie le sirvieran.
    m_hilos.setMaxThreadCount(2);
}
ProveedorIconos::~ProveedorIconos() {
    // Que no quede ninguno a medias hablando con un objeto que ya no esta.
    m_hilos.clear();
    m_hilos.waitForDone(3000);
}

QString ProveedorIconos::carpetaDeCache() {
    return QDir(Ajustes::carpetaDatos()).filePath(QStringLiteral("iconos"));
}

void ProveedorIconos::establecerCarpetaDeCache(const QString& carpeta) {
    m_carpeta = carpeta;
    vaciarMemoria();
}

// La que toca: la puesta a mano si la hay, y si no la de siempre.
QString ProveedorIconos::miCarpeta() const {
    return m_carpeta.isEmpty() ? carpetaDeCache() : m_carpeta;
}

bool ProveedorIconos::olvidarCacheDeDisco() {
    QDir d(carpetaDeCache());
    return !d.exists() || d.removeRecursively();
}

void ProveedorIconos::vaciarMemoria() {
    m_memoria.clear();
    m_nombresDeApp.clear();
    m_enCamino.clear();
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
    const QString ruta = QDir(miCarpeta()).filePath(nombre);

    QPixmap px;
    if (px.load(ruta)) {
        px.setDevicePixelRatio(densidad);
        return px;
    }
    return {};
}

void ProveedorIconos::guardarEnCache(const QString& clave, const QPixmap& px) {
    if (px.isNull()) return;
    QDir().mkpath(miCarpeta());

    const QString nombre =
        QString::fromLatin1(
            QCryptographicHash::hash(clave.toUtf8(), QCryptographicHash::Sha1).toHex())
        + QStringLiteral("-%1.png").arg(px.width());
    px.save(QDir(miCarpeta()).filePath(nombre), "PNG");
}

// ── pedirle un icono a Windows sin parar la ventana ─────────────────────────

void ProveedorIconos::pedirloAparte(const QString& clave, const QString& claveConTamano,
                                    int lado, qreal densidad, bool porElNombre,
                                    bool soloPorTipo, const QString& ruta, bool esCarpeta,
                                    const QString& lanzador, bool esFoto) {
#ifndef Q_OS_WIN
    Q_UNUSED(clave); Q_UNUSED(claveConTamano); Q_UNUSED(lado); Q_UNUSED(densidad);
    Q_UNUSED(porElNombre); Q_UNUSED(soloPorTipo); Q_UNUSED(ruta); Q_UNUSED(esCarpeta);
    Q_UNUSED(lanzador); Q_UNUSED(esFoto);
#else
    // Si ya se esta pidiendo, no se pide otra vez: la lista se rehace con cada
    // tecla y pediria el mismo icono veinte veces.
    if (m_enCamino.contains(claveConTamano)) return;
    m_enCamino.insert(claveConTamano);

    auto* vigia = new QFutureWatcher<QImage>(this);
    connect(vigia, &QFutureWatcherBase::finished, this,
            [this, vigia, clave, claveConTamano, lado, densidad] {
                const QImage imagen = vigia->result();
                vigia->deleteLater();
                m_enCamino.remove(claveConTamano);
                guardarLoQueLlego(clave, claveConTamano, imagen, lado, densidad);
            });

    vigia->setFuture(QtConcurrent::run(&m_hilos, [=]() -> QImage {
        // COM es de cada hilo, y las dos maneras de pedir un icono lo usan.
        const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        const bool nuestro = SUCCEEDED(hr);

        QImage salida;
        if (esFoto) {
            salida = miniaturaDeVerdad(ruta, lado, densidad);
            // Si no hubo miniatura, el icono de su tipo antes que nada.
            if (salida.isNull()) salida = iconoDelSistema(ruta, false, true, lado > 24);
        } else if (porElNombre) {
            salida = iconoDeLaListaDeAplicaciones(lanzador, lado, densidad);
        } else {
            salida = iconoDelSistema(ruta, esCarpeta, soloPorTipo, lado > 24);
            // Si el archivo no quiso dar el suyo, el generico de su tipo.
            if (salida.isNull() && !soloPorTipo)
                salida = iconoDelSistema(ruta, esCarpeta, true, lado > 24);
        }

        if (nuestro) CoUninitialize();
        return salida;
    }));
#endif
}

void ProveedorIconos::guardarLoQueLlego(const QString& clave,
                                        const QString& claveConTamano,
                                        const QImage& imagen, int lado, qreal densidad) {
    QPixmap px;
    if (!imagen.isNull()) {
        px = QPixmap::fromImage(imagen);

        // Primero al tamano en que se va a pedir, y **luego** se guarda.
        //
        // Al reves no servia de nada: el nombre del archivo lleva el tamano, y
        // guardarlo antes de escalar lo dejaba con el que Windows hubiera dado
        // —32 o 48— mientras la lista lo busca a 27. La cache de disco no
        // acertaba nunca, y cada arranque volvia a preguntarle a Windows por
        // los ciento veintitres iconos. Los que no llegaban a tiempo se
        // quedaban con el cuadrado de la inicial.
        const int aLoQueSePide = qRound(lado * densidad);
        if (px.width() != aLoQueSePide) {
            px = px.scaled(aLoQueSePide, aLoQueSePide, Qt::KeepAspectRatio,
                           Qt::SmoothTransformation);
        }
        guardarEnCache(clave, px);
        px.setDevicePixelRatio(densidad);
    }

    // Lo que no tiene icono se guarda igual, vacio: asi no se vuelve a pedir en
    // cada tecla algo que ya sabemos que no existe.
    m_memoria.insert(claveConTamano, px);
    if (!px.isNull()) emit iconoListo();
}

// ── iconos ──────────────────────────────────────────────────────────────────

// La miniatura de una foto, para que se vea lo que es y no un PNG cualquiera.
QPixmap ProveedorIconos::paraFoto(const QString& ruta, int lado, qreal densidad) {
    if (lado <= 0 || ruta.isEmpty()) return {};

    const QString clave = QStringLiteral("foto:") + ruta.toLower();
    const QString claveConTamano = QStringLiteral("%1|%2|%3").arg(clave).arg(lado)
                                       .arg(densidad, 0, 'f', 2);

    const auto enMemoria = m_memoria.constFind(claveConTamano);
    if (enMemoria != m_memoria.constEnd()) return *enMemoria;

    QPixmap px = desdeCache(clave, lado, densidad);
    if (!px.isNull()) {
        px.setDevicePixelRatio(densidad);
        m_memoria.insert(claveConTamano, px);
        return px;
    }

    pedirloAparte(clave, claveConTamano, lado, densidad, /*porElNombre=*/false,
                  /*soloPorTipo=*/false, ruta, /*esCarpeta=*/false, QString(),
                  /*esFoto=*/true);
    return {};
}

QPixmap ProveedorIconos::paraRuta(const QString& ruta, bool esCarpeta, int lado,
                                  qreal densidad) {
    if (lado <= 0) return {};

    const QString clave = claveDe(ruta, esCarpeta);
    const QString claveConTamano = QStringLiteral("%1|%2|%3").arg(clave).arg(lado)
                                       .arg(densidad, 0, 'f', 2);

    const auto enMemoria = m_memoria.constFind(claveConTamano);
    if (enMemoria != m_memoria.constEnd()) return *enMemoria;

    // La cache de disco si se lee aqui: es abrir un PNG de dos kilobytes, y
    // esperar a eso no se nota. Lo que no se puede esperar es a Windows.
    QPixmap px = desdeCache(clave, lado, densidad);
    if (!px.isNull()) {
        if (px.width() != qRound(lado * densidad)) {
            px = px.scaled(qRound(lado * densidad), qRound(lado * densidad),
                           Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        px.setDevicePixelRatio(densidad);
        m_memoria.insert(claveConTamano, px);
        return px;
    }

    // No esta: se pide aparte y por ahora no hay icono. La lista pinta el
    // cuadrado con la inicial y se vuelve a pintar sola cuando llegue.
    // De un archivo normal basta el icono de su tipo; solo lo que tiene icono
    // propio —un .exe, un acceso directo— se abre para mirarlo por dentro.
    const bool propio = clave.startsWith(QLatin1String("propio:"));
    pedirloAparte(clave, claveConTamano, lado, densidad, /*porElNombre=*/false,
                  /*soloPorTipo=*/!propio, ruta, esCarpeta, QString(),
                  /*esFoto=*/false);
    return {};
}


QPixmap ProveedorIconos::paraAplicacion(const QString& icono, const QString& ejecutable,
                                        const QString& lanzador, int lado,
                                        qreal densidad) {
    // Las aplicaciones dicen de donde sacar su icono con "ruta,indice"; si no
    // se puede, se recurre a su ejecutable.
    QString ruta = icono;
    const int coma = ruta.lastIndexOf(QLatin1Char(','));
    if (coma > 2) ruta = ruta.left(coma);
    if (ruta.isEmpty() || !QFileInfo::exists(ruta)) ruta = ejecutable;

    // Sin archivo detras no se le puede pedir el icono a una ruta. Se le pide
    // al sistema por el nombre con el que el mismo la conoce, que es lo que
    // hace falta para las aplicaciones de la Tienda y para las que Windows
    // nombra con el identificador de una carpeta conocida.
    const bool porElNombre = ruta.isEmpty() || !QFileInfo::exists(ruta);
    if (porElNombre && lanzador.isEmpty()) return {};

    const QString clave = porElNombre ? QStringLiteral("app!") + lanzador.toLower()
                                      : QStringLiteral("app:") + ruta.toLower();
    const QString claveConTamano = QStringLiteral("%1|%2|%3").arg(clave).arg(lado)
                                       .arg(densidad, 0, 'f', 2);

    const auto enMemoria = m_memoria.constFind(claveConTamano);
    if (enMemoria != m_memoria.constEnd()) return *enMemoria;

    QPixmap px = desdeCache(clave, lado, densidad);
    if (!px.isNull()) {
        if (px.width() != qRound(lado * densidad)) {
            px = px.scaled(qRound(lado * densidad), qRound(lado * densidad),
                           Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        px.setDevicePixelRatio(densidad);
        m_memoria.insert(claveConTamano, px);
        return px;
    }

    // Y esta es la que de verdad dolia: preguntarle a Windows por una
    // aplicacion de la Tienda son cientos de milisegundos. Fuera del hilo de la
    // ventana.
    // Una aplicacion siempre da el suyo, nunca el generico de los .exe.
    pedirloAparte(clave, claveConTamano, lado, densidad, porElNombre,
                  /*soloPorTipo=*/false, ruta, /*esCarpeta=*/false, lanzador,
                  /*esFoto=*/false);
    return {};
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
