#include "PintorSombra.h"

#include <QHash>
#include <QImage>
#include <QPainterPath>
#include <QPixmap>

#include "Desenfoque.h"

namespace lemon {
namespace {

// Ancho del trozo recto que se deja en medio de la pieza. Es el que se estira
// para cubrir cualquier tamaño, así que con cuatro píxeles sobra.
constexpr int kMedio = 4;

QPainterPath rectanguloRedondeado(const QRectF& r, qreal si, qreal sd, qreal id, qreal ii) {
    QPainterPath c;
    c.moveTo(r.left() + si, r.top());
    c.lineTo(r.right() - sd, r.top());
    c.quadTo(r.right(), r.top(), r.right(), r.top() + sd);
    c.lineTo(r.right(), r.bottom() - id);
    c.quadTo(r.right(), r.bottom(), r.right() - id, r.bottom());
    c.lineTo(r.left() + ii, r.bottom());
    c.quadTo(r.left(), r.bottom(), r.left(), r.bottom() - ii);
    c.lineTo(r.left() + 0, r.top() + si);
    c.quadTo(r.left(), r.top(), r.left() + si, r.top());
    c.closeSubpath();
    return c;
}

// La pieza de la que salen los nueve trozos.
struct Pieza {
    QPixmap px;
    int margen = 0;   // aire alrededor del rectángulo
    int esquina = 0;  // lado de la esquina, sin contar el aire
};

QHash<QString, Pieza>& cache() {
    static QHash<QString, Pieza> c;
    return c;
}

const Pieza& pieza(qreal si, qreal sd, qreal id, qreal ii, const Sombra& s) {
    const QString clave = QStringLiteral("%1,%2,%3,%4|%5,%6,%7|%8")
                              .arg(si).arg(sd).arg(id).arg(ii)
                              .arg(s.desplazamientoX).arg(s.desplazamientoY)
                              .arg(s.desenfoque)
                              .arg(s.color.name(QColor::HexArgb));

    const auto encontrado = cache().constFind(clave);
    if (encontrado != cache().constEnd()) return *encontrado;

    const int esquina = qCeil(qMax(qMax(si, sd), qMax(id, ii)));
    const int m = PintorSombra::margen(s);
    const int nucleo = 2 * esquina + kMedio;
    const int total = nucleo + 2 * m;

    QImage img(total, total, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRectF r(m + s.desplazamientoX, m + s.desplazamientoY, nucleo, nucleo);
        p.fillPath(rectanguloRedondeado(r, si, sd, id, ii), Qt::black);
    }

    // box-shadow con N px de desenfoque equivale a una gaussiana de sigma N/2.
    desenfocar(img, s.desenfoque / 2);

    // La máscara solo lleva el alfa; ahora se tiñe con el color de la sombra.
    {
        QPainter p(&img);
        p.setCompositionMode(QPainter::CompositionMode_SourceIn);
        p.fillRect(img.rect(), s.color);
    }

    Pieza pieza;
    pieza.px = QPixmap::fromImage(img);
    pieza.margen = m;
    pieza.esquina = esquina;
    return *cache().insert(clave, pieza);
}

}  // namespace

int PintorSombra::margen(const Sombra& s) {
    // El desenfoque se reparte a ambos lados; el desplazamiento saca la sombra
    // del rectángulo y también hay que dejarle sitio.
    return alcanceDesenfoque(s.desenfoque / 2)
           + qMax(qAbs(s.desplazamientoX), qAbs(s.desplazamientoY));
}

void PintorSombra::pintar(QPainter& p, const QRectF& destino, qreal si, qreal sd,
                          qreal id, qreal ii, const Sombra& s) {
    if (destino.width() < 1.0 || destino.height() < 1.0) return;

    const Pieza& pz = pieza(si, sd, id, ii, s);
    if (pz.px.isNull()) return;

    const int m = pz.margen;
    const QRectF fuera = destino.adjusted(-m, -m, m, m);

    // Lo que mide cada banda de la pieza y del destino.
    const qreal banda = m + pz.esquina;  // esquina más su aire
    const qreal anchoFuente = pz.px.width();

    // Si el destino es más estrecho que las dos esquinas juntas no hay centro
    // que estirar: se dibuja la pieza entera encogida, que en la práctica solo
    // ocurre durante los primeros fotogramas de la apertura.
    if (fuera.width() < 2 * banda || fuera.height() < 2 * banda) {
        p.drawPixmap(fuera, pz.px, QRectF(0, 0, anchoFuente, anchoFuente));
        return;
    }

    const qreal fuenteMedio = anchoFuente - 2 * banda;

    const qreal fx[4] = {0, banda, anchoFuente - banda, anchoFuente};
    const qreal dx[4] = {fuera.left(), fuera.left() + banda, fuera.right() - banda,
                         fuera.right()};
    const qreal fy[4] = {0, banda, anchoFuente - banda, anchoFuente};
    const qreal dy[4] = {fuera.top(), fuera.top() + banda, fuera.bottom() - banda,
                         fuera.bottom()};
    Q_UNUSED(fuenteMedio);

    for (int fila = 0; fila < 3; ++fila) {
        for (int col = 0; col < 3; ++col) {
            const QRectF origen(fx[col], fy[fila], fx[col + 1] - fx[col],
                                fy[fila + 1] - fy[fila]);
            const QRectF trozo(dx[col], dy[fila], dx[col + 1] - dx[col],
                               dy[fila + 1] - dy[fila]);
            if (origen.width() <= 0 || origen.height() <= 0) continue;
            if (trozo.width() <= 0 || trozo.height() <= 0) continue;
            p.drawPixmap(trozo, pz.px, origen);
        }
    }
}

void PintorSombra::limpiarCache() { cache().clear(); }
int PintorSombra::piezasEnCache() { return cache().size(); }

}  // namespace lemon
