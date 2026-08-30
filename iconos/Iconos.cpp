#include "Iconos.h"

#include <QBuffer>
#include <QDataStream>
#include <QFile>
#include <QFont>
#include <QPainter>
#include <QSvgRenderer>

#include "lemon/Theme.h"

namespace lemon {
namespace iconos {
namespace {

// A partir de aquí se guarda en PNG. Por debajo, mapa de bits.
constexpr int kDesdeAquiPng = 256;

constexpr int kAnchoArte = 493;
constexpr int kAltoBanner = 58;
constexpr int kAltoLateral = 312;
// Lo oscuro de la primera pantalla llega hasta aquí. La medida sale de los
// cuadros de diálogo estándar: el título y el texto empiezan en x=135.
constexpr int kFranja = 164;

// Blanco con una gota de limón.
constexpr QRgb kClaro = 0xFFFBFDF7;
// El fondo oscuro de Lemon.
constexpr QRgb kOscuro = 0xFF0E140A;

// El mapa de bits de un icono: cabecera, píxeles del revés y la máscara.
QByteArray comoMapaDeBits(const QImage& img) {
    const int ancho = img.width();
    const int alto = img.height();

    QByteArray fuera;
    QDataStream s(&fuera, QIODevice::WriteOnly);
    s.setByteOrder(QDataStream::LittleEndian);

    // BITMAPINFOHEADER. El alto va doble: los píxeles y la máscara debajo.
    s << quint32(40) << qint32(ancho) << qint32(alto * 2) << quint16(1) << quint16(32)
      << quint32(0) << quint32(ancho * alto * 4);
    for (int i = 0; i < 4; ++i) s << quint32(0);

    // Los píxeles, de abajo arriba y en azul-verde-rojo-alfa.
    for (int y = alto - 1; y >= 0; --y) {
        for (int x = 0; x < ancho; ++x) {
            const QRgb c = img.pixel(x, y);
            s << quint8(qBlue(c)) << quint8(qGreen(c)) << quint8(qRed(c)) << quint8(qAlpha(c));
        }
    }

    // La máscara: ya no se usa con 32 bits, pero tiene que estar. Cada fila se
    // rellena hasta un múltiplo de cuatro bytes.
    const int porFila = ((ancho + 31) / 32) * 4;
    for (int y = 0; y < alto; ++y)
        for (int i = 0; i < porFila; ++i) s << quint8(0);

    return fuera;
}

QByteArray comoPng(const QImage& img) {
    QByteArray fuera;
    QBuffer b(&fuera);
    b.open(QIODevice::WriteOnly);
    img.save(&b, "PNG");
    return fuera;
}

}  // namespace

QList<int> tamanos() { return {16, 24, 32, 48, 64, 128, 256}; }

QImage rodaja(const QString& svg, int lado) {
    QSvgRenderer r(svg);
    if (!r.isValid()) return {};

    // Se dibuja en grande y se baja.
    //
    // A 16 píxeles directos el SVG sale a papilla: las venas y las semillas
    // caen entre píxel y píxel y el antialias las convierte en manchas. Con
    // cuatro veces el tamaño cada detalle cae sobre dieciséis píxeles y al
    // bajarlo se promedia, que es lo que hace que a 16 todavía se reconozca
    // una rodaja y no un botón verde. Es el mismo dibujo: cambia el muestreo,
    // no el trazado.
    constexpr int kDeSobra = 4;
    const int grande = lado * kDeSobra;

    QImage img(grande, grande, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    r.render(&p, QRectF(0, 0, grande, grande));
    p.end();

    return img.scaled(lado, lado, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
        .convertToFormat(QImage::Format_ARGB32);
}

QByteArray comoIco(const QString& svg) {
    struct Trozo {
        int lado;
        QByteArray bytes;
    };
    QList<Trozo> trozos;
    for (int lado : tamanos()) {
        const QImage img = rodaja(svg, lado);
        if (img.isNull()) return {};
        trozos.append({lado, lado >= kDesdeAquiPng ? comoPng(img) : comoMapaDeBits(img)});
    }

    QByteArray fuera;
    QDataStream s(&fuera, QIODevice::WriteOnly);
    s.setByteOrder(QDataStream::LittleEndian);
    s << quint16(0) << quint16(1) << quint16(trozos.size());

    quint32 donde = 6 + 16 * quint32(trozos.size());
    for (const Trozo& t : trozos) {
        // 256 se escribe como 0: en un byte no cabe.
        const quint8 medida = t.lado >= 256 ? 0 : quint8(t.lado);
        s << medida << medida << quint8(0) << quint8(0) << quint16(1) << quint16(32)
          << quint32(t.bytes.size()) << donde;
        donde += quint32(t.bytes.size());
    }
    for (const Trozo& t : trozos) s.writeRawData(t.bytes.constData(), int(t.bytes.size()));
    return fuera;
}

QImage banner(const QString& svg) {
    QImage img(kAnchoArte, kAltoBanner, QImage::Format_ARGB32);
    img.fill(QColor::fromRgb(kClaro));

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    p.setPen(QPen(QColor::fromRgb(fruta::broteClaro), 2));
    p.drawLine(0, kAltoBanner - 1, kAnchoArte, kAltoBanner - 1);

    p.drawImage(437, 10, rodaja(svg, 38));
    p.end();
    return img;
}

QImage lateral(const QString& svg) {
    QImage img(kAnchoArte, kAltoLateral, QImage::Format_ARGB32);
    img.fill(QColor::fromRgb(kClaro));

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    p.fillRect(QRect(0, 0, kFranja, kAltoLateral), QColor::fromRgb(kOscuro));

    // El filo que separa las dos mitades, del verde de Lemon.
    p.setPen(QPen(QColor::fromRgb(fruta::broteClaro), 2));
    p.drawLine(kFranja, 0, kFranja, kAltoLateral);

    constexpr int kLado = 96;
    p.drawImage((kFranja - kLado) / 2, 78, rodaja(svg, kLado));

    QFont grande(QStringLiteral("Segoe UI"), 19, QFont::Bold);
    p.setFont(grande);
    p.setPen(QColor::fromRgb(fruta::bagazo));
    p.drawText(QRect(0, 186, kFranja, 30), Qt::AlignHCenter | Qt::AlignTop,
               QStringLiteral("Lemon"));

    QFont chica(QStringLiteral("Segoe UI"));
    chica.setPointSizeF(8.5);
    p.setFont(chica);
    p.setPen(QColor::fromRgb(fruta::brote));
    p.drawText(QRect(0, 218, kFranja, 40), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap,
               QStringLiteral("Encuentra lo que\nhay en tu equipo"));
    p.end();
    return img;
}

QImage sinAlfa(const QImage& imagen) {
    // Sobre blanco: lo que el instalador sabe leer.
    QImage plano(imagen.size(), QImage::Format_RGB32);
    plano.fill(Qt::white);
    QPainter p(&plano);
    p.drawImage(0, 0, imagen);
    p.end();
    return plano;
}

bool guardarBmp(const QImage& imagen, const QString& destino) {
    return sinAlfa(imagen).save(destino, "BMP");
}

}  // namespace iconos
}  // namespace lemon
