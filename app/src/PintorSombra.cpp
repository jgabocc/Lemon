#include "PintorSombra.h"

#include <QHash>
#include <QImage>
#include <QPainter>
#include <QPainterPath>

#include <vector>

namespace lemon {
namespace {

// Desenfoque de caja aplicado tres veces: se acerca bastante a una gaussiana y
// cuesta lo mismo sea cual sea el radio.
void desenfocarCaja(QImage& img, int radio) {
    if (radio <= 0) return;
    const int ancho = img.width();
    const int alto = img.height();
    if (ancho <= 0 || alto <= 0) return;

    std::vector<int> linea(std::max(ancho, alto));
    std::vector<int> acumulado(std::max(ancho, alto) + 1);

    for (int pasada = 0; pasada < 3; ++pasada) {
        // Horizontal
        for (int y = 0; y < alto; ++y) {
            auto* fila = reinterpret_cast<QRgb*>(img.scanLine(y));
            acumulado[0] = 0;
            for (int x = 0; x < ancho; ++x)
                acumulado[x + 1] = acumulado[x] + qAlpha(fila[x]);
            for (int x = 0; x < ancho; ++x) {
                const int a = std::max(0, x - radio);
                const int b = std::min(ancho, x + radio + 1);
                linea[x] = (acumulado[b] - acumulado[a]) / (b - a);
            }
            for (int x = 0; x < ancho; ++x) fila[x] = qRgba(0, 0, 0, linea[x]);
        }
        // Vertical
        for (int x = 0; x < ancho; ++x) {
            acumulado[0] = 0;
            for (int y = 0; y < alto; ++y) {
                auto* fila = reinterpret_cast<QRgb*>(img.scanLine(y));
                acumulado[y + 1] = acumulado[y] + qAlpha(fila[x]);
            }
            for (int y = 0; y < alto; ++y) {
                const int a = std::max(0, y - radio);
                const int b = std::min(alto, y + radio + 1);
                linea[y] = (acumulado[b] - acumulado[a]) / (b - a);
            }
            for (int y = 0; y < alto; ++y) {
                auto* fila = reinterpret_cast<QRgb*>(img.scanLine(y));
                fila[x] = qRgba(0, 0, 0, linea[y]);
            }
        }
    }
}

QHash<QString, QPixmap>& cache() {
    static QHash<QString, QPixmap> c;
    return c;
}

}  // namespace

int PintorSombra::margen(const Sombra& s) {
    // El desenfoque de CSS se reparte a ambos lados; el desplazamiento suma.
    const int alcance = s.desenfoque / 2 + 2;
    return alcance + std::max(std::abs(s.desplazamientoX), std::abs(s.desplazamientoY));
}

QPixmap PintorSombra::deRectangulo(const QSize& tamano, qreal rSI, qreal rSD, qreal rID,
                             qreal rII, const Sombra& s) {
    if (tamano.isEmpty()) return {};

    const QString clave = QStringLiteral("%1x%2|%3,%4,%5,%6|%7,%8,%9|%10")
        .arg(tamano.width()).arg(tamano.height())
        .arg(rSI).arg(rSD).arg(rID).arg(rII)
        .arg(s.desplazamientoX).arg(s.desplazamientoY).arg(s.desenfoque)
        .arg(s.color.name(QColor::HexArgb));

    const auto encontrado = cache().constFind(clave);
    if (encontrado != cache().constEnd()) return *encontrado;

    const int m = margen(s);
    const QSize total(tamano.width() + 2 * m, tamano.height() + 2 * m);

    QImage mascara(total, QImage::Format_ARGB32_Premultiplied);
    mascara.fill(Qt::transparent);
    {
        QPainter p(&mascara);
        p.setRenderHint(QPainter::Antialiasing, true);
        QPainterPath camino;
        const QRectF r(m + s.desplazamientoX, m + s.desplazamientoY,
                       tamano.width(), tamano.height());
        camino.moveTo(r.left() + rSI, r.top());
        camino.lineTo(r.right() - rSD, r.top());
        camino.quadTo(r.right(), r.top(), r.right(), r.top() + rSD);
        camino.lineTo(r.right(), r.bottom() - rID);
        camino.quadTo(r.right(), r.bottom(), r.right() - rID, r.bottom());
        camino.lineTo(r.left() + rII, r.bottom());
        camino.quadTo(r.left(), r.bottom(), r.left(), r.bottom() - rII);
        camino.lineTo(r.left(), r.top() + rSI);
        camino.quadTo(r.left(), r.top(), r.left() + rSI, r.top());
        p.fillPath(camino, Qt::black);
    }

    desenfocarCaja(mascara, s.desenfoque / 2);

    // La máscara lleva el alfa; ahora se tiñe con el color de la sombra.
    QImage tenida(total, QImage::Format_ARGB32_Premultiplied);
    tenida.fill(Qt::transparent);
    {
        QPainter p(&tenida);
        p.drawImage(0, 0, mascara);
        p.setCompositionMode(QPainter::CompositionMode_SourceIn);
        p.fillRect(tenida.rect(), s.color);
    }

    const QPixmap px = QPixmap::fromImage(tenida);
    cache().insert(clave, px);
    return px;
}

void PintorSombra::limpiarCache() { cache().clear(); }

}  // namespace lemon
