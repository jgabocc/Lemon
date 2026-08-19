#include "Miniaturas.h"

#include <QDir>
#include <QFileInfo>
#include <QtConcurrent>

#ifdef Q_OS_WIN
#include <windows.h>

#include <shlobj.h>
#include <shobjidl.h>
#endif

namespace lemon {

namespace {

// Lo que suele tener miniatura. Preguntarle al sistema por un .txt cuesta
// tiempo y no devuelve nada útil.
const QStringList& extensionesConMiniatura() {
    static const QStringList lista = {
        // imágenes
        QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("png"),
        QStringLiteral("gif"), QStringLiteral("bmp"), QStringLiteral("webp"),
        QStringLiteral("tif"), QStringLiteral("tiff"), QStringLiteral("heic"),
        QStringLiteral("ico"), QStringLiteral("svg"), QStringLiteral("avif"),
        // fotos en bruto
        QStringLiteral("cr2"), QStringLiteral("nef"), QStringLiteral("arw"),
        QStringLiteral("dng"),
        // vídeo
        QStringLiteral("mp4"), QStringLiteral("mkv"), QStringLiteral("avi"),
        QStringLiteral("mov"), QStringLiteral("wmv"), QStringLiteral("webm"),
        // documentos
        QStringLiteral("pdf"), QStringLiteral("docx"), QStringLiteral("xlsx"),
        QStringLiteral("pptx"),
    };
    return lista;
}

#ifdef Q_OS_WIN

// Le pide al shell la miniatura de un archivo. Corre en un hilo aparte, así
// que se inicia y se cierra COM aquí dentro.
QImage sacarMiniatura(const QString& ruta, const QSize& tamano) {
    const bool nuestroCom = SUCCEEDED(::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));

    QImage resultado;
    IShellItemImageFactory* fabrica = nullptr;
    const QString nativa = QDir::toNativeSeparators(ruta);

    if (SUCCEEDED(::SHCreateItemFromParsingName(
            reinterpret_cast<const wchar_t*>(nativa.utf16()), nullptr,
            IID_PPV_ARGS(&fabrica)))
        && fabrica) {
        SIZE pedido{tamano.width(), tamano.height()};
        HBITMAP mapa = nullptr;
        // Que use la caché del sistema si la tiene, y que no invente un icono
        // grande cuando no hay miniatura de verdad.
        if (SUCCEEDED(fabrica->GetImage(pedido, SIIGBF_BIGGERSIZEOK | SIIGBF_THUMBNAILONLY,
                                        &mapa))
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
                    resultado = img;
                ::ReleaseDC(nullptr, dc);
            }
            ::DeleteObject(mapa);
        }
        fabrica->Release();
    }

    if (nuestroCom) ::CoUninitialize();
    return resultado;
}

#endif  // Q_OS_WIN

}  // namespace

Miniaturas::Miniaturas(QObject* padre) : QObject(padre) {}
Miniaturas::~Miniaturas() = default;

bool Miniaturas::puedeTenerMiniatura(const QString& ruta) {
    return extensionesConMiniatura().contains(QFileInfo(ruta).suffix().toLower());
}

QString Miniaturas::claveDe(const QString& ruta, const QSize& tamano) const {
    return QStringLiteral("%1|%2x%3").arg(ruta.toLower()).arg(tamano.width())
        .arg(tamano.height());
}

void Miniaturas::vaciar() {
    m_hechas.clear();
    m_enCamino.clear();
}

QPixmap Miniaturas::pedir(const QString& ruta, const QSize& tamano) {
    if (ruta.isEmpty() || tamano.isEmpty()) return {};

    const QString clave = claveDe(ruta, tamano);
    const auto hecha = m_hechas.constFind(clave);
    if (hecha != m_hechas.constEnd()) return *hecha;

    // Ya se pidió y sigue en camino: no se pide dos veces.
    if (m_enCamino.contains(clave)) return {};
    if (!puedeTenerMiniatura(ruta) || !QFileInfo::exists(ruta)) {
        m_hechas.insert(clave, QPixmap());
        return {};
    }

    m_enCamino.insert(clave, true);

#ifdef Q_OS_WIN
    // En otro hilo: sacar la miniatura de un RAW puede tardar medio segundo, y
    // la interfaz no puede quedarse parada.
    auto* vigilante = new QFutureWatcher<QImage>(this);
    connect(vigilante, &QFutureWatcherBase::finished, this,
            [this, vigilante, clave, ruta] {
                const QImage img = vigilante->result();
                m_hechas.insert(clave, img.isNull() ? QPixmap()
                                                    : QPixmap::fromImage(img));
                m_enCamino.remove(clave);
                vigilante->deleteLater();
                emit lista(ruta);
            });
    vigilante->setFuture(QtConcurrent::run(sacarMiniatura, ruta, tamano));
#else
    m_hechas.insert(clave, QPixmap());
    m_enCamino.remove(clave);
#endif
    return {};
}

}  // namespace lemon
