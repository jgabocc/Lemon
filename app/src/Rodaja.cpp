#include "Rodaja.h"

#include <QConicalGradient>
#include <QHash>
#include <QImage>
#include <QPainter>
#include <QSvgRenderer>

#include "Desenfoque.h"
#include "Recursos.h"
#include "lemon/Theme.h"

namespace lemon {
namespace {

QHash<QString, QPixmap>& cache() {
    static QHash<QString, QPixmap> c;
    return c;
}

QSvgRenderer& dibujante() {
    inicializarRecursos();
    static QSvgRenderer r(QStringLiteral(":/rodaja.svg"));
    return r;
}

}  // namespace

QPixmap Rodaja::pixmap(int lado, qreal densidad) {
    if (lado <= 0) return {};
    inicializarRecursos();

    const QString clave =
        QStringLiteral("rodaja|%1|%2").arg(lado).arg(densidad, 0, 'f', 2);
    const auto encontrado = cache().constFind(clave);
    if (encontrado != cache().constEnd()) return *encontrado;

    const int fisico = qRound(lado * densidad);
    QImage img(fisico, fisico, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        dibujante().render(&p, QRectF(0, 0, fisico, fisico));
    }

    QPixmap px = QPixmap::fromImage(img);
    px.setDevicePixelRatio(densidad);
    cache().insert(clave, px);
    return px;
}

int Rodaja::margenHalo() {
    return alcanceDesenfoque(medida::haloDesenfoque);
}

QPixmap Rodaja::halo(int lado, qreal densidad, const QColor& tono,
                     const QColor& tonoSecundario) {
    if (lado <= 0) return {};

    const QString clave = QStringLiteral("halo|%1|%2|%3|%4")
                              .arg(lado)
                              .arg(densidad, 0, 'f', 2)
                              .arg(tono.name(QColor::HexArgb))
                              .arg(tonoSecundario.name(QColor::HexArgb));
    const auto encontrado = cache().constFind(clave);
    if (encontrado != cache().constEnd()) return *encontrado;

    const int margen = margenHalo();
    const int total = lado + 2 * margen;
    const int fisico = qRound(total * densidad);

    QImage img(fisico, fisico, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.scale(densidad, densidad);

        const QPointF centro(total / 2.0, total / 2.0);

        // El degradado cónico de la maqueta: verde, amarillo, verde, un hueco
        // transparente y vuelta al verde. CSS empieza a las doce y avanza en
        // sentido horario; Qt empieza a las tres y avanza al revés, así que
        // las paradas se colocan invertidas para que quede igual.
        QConicalGradient g(centro, 90.0);
        auto parada = [&](qreal posicionCss, const QColor& c) {
            g.setColorAt(1.0 - posicionCss, c);
        };
        QColor hueco = tono;
        hueco.setAlpha(0);

        parada(0.00, tono);
        parada(0.25, tonoSecundario);
        parada(0.50, tono);
        parada(0.75, hueco);
        parada(1.00, tono);

        p.setPen(Qt::NoPen);
        p.setBrush(g);
        p.drawEllipse(centro, lado / 2.0, lado / 2.0);
    }

    desenfocar(img, qRound(medida::haloDesenfoque * densidad));

    QPixmap px = QPixmap::fromImage(img);
    px.setDevicePixelRatio(densidad);
    cache().insert(clave, px);
    return px;
}

void Rodaja::limpiarCache() { cache().clear(); }

}  // namespace lemon
