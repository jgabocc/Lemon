// La rodaja y su halo: que el recurso vectorial este ahi, que se rasterice con
// los colores de la fruta y que la cache devuelva lo mismo la segunda vez.
#include <QFile>
#include <QImage>
#include <QtTest>

#include "Desenfoque.h"
#include "Recursos.h"
#include "Rodaja.h"
#include "lemon/Theme.h"
#include "prueba.h"

using namespace lemon;

namespace {

// Cuenta cuantos pixeles no son transparentes del todo.
int pintados(const QImage& img) {
    int n = 0;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x)
            if (qAlpha(img.pixel(x, y)) > 8) ++n;
    return n;
}

}  // namespace

class PruebaRodaja : public QObject {
    Q_OBJECT

private slots:
    void elRecursoExiste();
    void seRasterizaConLosColoresDeLaFruta();
    void laCacheDevuelveLoMismo();
    void elHaloEsUnAnilloDeColor();
    void elDesenfoqueReparteSinPerderNada();
};

void PruebaRodaja::elRecursoExiste() {
    inicializarRecursos();
    QVERIFY2(QFile::exists(QStringLiteral(":/rodaja.svg")),
             "el dibujo de la rodaja no llego al ejecutable");
    QFile f(QStringLiteral(":/rodaja.svg"));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray svg = f.readAll();
    QVERIFY(svg.size() > 500);
    // Los colores de la seccion 1.5 tienen que estar en el trazado.
    for (const char* color : {"#8FD13F", "#6FAE2F", "#23481A", "#4E8C24",
                              "#E9F3D0", "#FDEB9B", "#F5D64E", "#E0B62F",
                              "#FBE79E"})
        QVERIFY2(svg.contains(color), color);
}

void PruebaRodaja::seRasterizaConLosColoresDeLaFruta() {
    const QPixmap px = Rodaja::pixmap(medida::rodajaReposo, 1.0);
    QVERIFY2(!px.isNull(), "la rodaja no se rasterizo");
    QCOMPARE(px.width(), medida::rodajaReposo);
    QCOMPARE(px.height(), medida::rodajaReposo);

    const QImage img = px.toImage();
    // Casi todo el cuadrado esta ocupado por el disco: mas de la mitad.
    QVERIFY(pintados(img) > img.width() * img.height() / 2);

    // En el centro hay albedo crema, y en el borde superior corteza verde.
    const int c = medida::rodajaReposo / 2;
    const QColor centro = img.pixelColor(c, c);
    QVERIFY2(centro.lightness() > 200, qPrintable(centro.name()));

    const QColor borde = img.pixelColor(c, 3);
    QVERIFY2(borde.green() > borde.red() && borde.green() > borde.blue(),
             qPrintable(borde.name()));

    // Y las esquinas quedan fuera del disco: transparentes.
    QCOMPARE(qAlpha(img.pixel(0, 0)), 0);

    // El otro tamano de la seccion 1.3 tambien.
    const QPixmap abierta = Rodaja::pixmap(medida::rodajaAbierta, 1.0);
    QCOMPARE(abierta.width(), medida::rodajaAbierta);
}

void PruebaRodaja::laCacheDevuelveLoMismo() {
    Rodaja::limpiarCache();
    const QPixmap a = Rodaja::pixmap(96, 1.0);
    const QPixmap b = Rodaja::pixmap(96, 1.0);
    QVERIFY(!a.isNull());
    // Misma entrada de cache: el mismo pixmap, no otra copia rasterizada.
    QCOMPARE(a.cacheKey(), b.cacheKey());

    const QPixmap otro = Rodaja::pixmap(112, 1.0);
    QVERIFY(a.cacheKey() != otro.cacheKey());

    // Con mas densidad de pantalla el pixmap trae mas pixeles reales, pero
    // mide lo mismo en pixeles logicos.
    const QPixmap denso = Rodaja::pixmap(96, 2.0);
    QCOMPARE(denso.width(), 192);
    QCOMPARE(qRound(denso.deviceIndependentSize().width()), 96);
}

void PruebaRodaja::elHaloEsUnAnilloDeColor() {
    QColor verde = QColor::fromRgba(fruta::cascara);
    verde.setAlphaF(0.5f);
    QColor amarillo = QColor::fromRgba(fruta::pulpa);
    amarillo.setAlphaF(0.42f);

    const QPixmap px = Rodaja::halo(medida::haloTamano, 1.0, verde, amarillo);
    QVERIFY2(!px.isNull(), "el halo no se dibujo");
    // El pixmap es mayor que el diametro: trae el aire del desenfoque.
    QCOMPARE(px.width(), medida::haloTamano + 2 * Rodaja::margenHalo());

    const QImage img = px.toImage();
    QVERIFY2(pintados(img) > 1000, "el halo salio vacio");

    // En el centro hay color, y es verde o amarillo, nunca gris.
    const int c = img.width() / 2;
    const QColor centro = img.pixelColor(c, c);
    QVERIFY2(centro.alpha() > 10, qPrintable(centro.name(QColor::HexArgb)));
    QVERIFY2(centro.green() > centro.blue(), qPrintable(centro.name()));

    // El desenfoque lo reparte: en la esquina ya no queda casi nada.
    QVERIFY(qAlpha(img.pixel(1, 1)) < qAlpha(img.pixel(c, c)));
}

void PruebaRodaja::elDesenfoqueReparteSinPerderNada() {
    QImage img(120, 120, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    // Un cuadrado opaco en el centro.
    for (int y = 50; y < 70; ++y)
        for (int x = 50; x < 70; ++x) img.setPixel(x, y, qRgba(0, 0, 0, 255));

    const int antes = pintados(img);
    desenfocar(img, 8);
    const int despues = pintados(img);

    // Se extiende: ahora hay mas pixeles tocados que antes.
    QVERIFY2(despues > antes, qPrintable(QStringLiteral("%1 -> %2").arg(antes).arg(despues)));
    // Y el centro se suaviza, pero sigue siendo lo mas opaco.
    QVERIFY(qAlpha(img.pixel(60, 60)) > qAlpha(img.pixel(60, 40)));
    // Los bordes de la imagen siguen limpios.
    QCOMPARE(qAlpha(img.pixel(0, 0)), 0);

    // Un sigma de cero no toca nada.
    QImage copia = img.copy();
    desenfocar(copia, 0);
    QCOMPARE(copia, img);
}

LEMON_PRUEBA(PruebaRodaja);

#include "tst_rodaja.moc"
