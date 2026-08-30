// El icono de Windows y el logo del buscador son el mismo dibujo.
//
// ── por qué hace falta ──────────────────────────────────────────────────────
//
// Había dos limones. El del buscador vive en `rodaja.svg` —corteza en
// degradado, ocho gajos, venas, dos semillas y el brillo— y el que veía Windows
// lo redibujaba a mano un script aparte: tres discos y cuatro rayas. Se parecían
// lo justo para que nadie mirara dos veces, y eran dos identidades distintas: una
// en la ventana y otra en la barra de tareas, en el instalador, en el menú del
// clic derecho y en la lista de programas instalados.
//
// Pasó lo que pasa siempre con lo que se escribe dos veces: el dibujo bueno
// cambió y la copia se quedó donde estaba. Nada se puso rojo, porque nadie
// estaba mirando.
//
// El icono se guarda ya dibujado en el repositorio —el .rc lo necesita para
// compilar, así que no puede generarse durante la misma compilación— y eso es
// justo lo que deja sitio a que se quede viejo. Esta prueba es lo que ocupa ese
// sitio: compara lo guardado con lo que sale del SVG hoy.
#include <QDir>
#include <QFile>
#include <QImage>
#include <QtTest>

#include "Iconos.h"
#include "prueba.h"

using namespace lemon;

namespace {

// El .ico es una tabla y las imágenes detrás. Se saca el trozo del tamaño
// pedido, sea mapa de bits o PNG.
QImage delIco(const QByteArray& d, int lado) {
    if (d.size() < 6) return {};
    const auto u16 = [&d](int i) {
        return quint16(quint8(d.at(i))) | quint16(quint8(d.at(i + 1))) << 8;
    };
    const auto u32 = [&d](int i) {
        return quint32(quint8(d.at(i))) | quint32(quint8(d.at(i + 1))) << 8
               | quint32(quint8(d.at(i + 2))) << 16 | quint32(quint8(d.at(i + 3))) << 24;
    };

    const int cuantos = u16(4);
    for (int i = 0; i < cuantos; ++i) {
        const int base = 6 + 16 * i;
        if (base + 16 > d.size()) return {};
        const int suLado = quint8(d.at(base)) == 0 ? 256 : quint8(d.at(base));
        if (suLado != lado) continue;

        const quint32 cuanto = u32(base + 8);
        const quint32 donde = u32(base + 12);
        if (donde + cuanto > quint32(d.size())) return {};
        const QByteArray trozo = d.mid(int(donde), int(cuanto));

        if (trozo.startsWith(QByteArray("\x89PNG\r\n\x1a\n", 8))) {
            QImage img;
            img.loadFromData(trozo, "PNG");
            return img.convertToFormat(QImage::Format_ARGB32);
        }

        // Mapa de bits: cabecera de 40, píxeles de abajo arriba en BGRA.
        if (trozo.size() < 40 + lado * lado * 4) return {};
        QImage img(lado, lado, QImage::Format_ARGB32);
        const uchar* p = reinterpret_cast<const uchar*>(trozo.constData()) + 40;
        for (int y = lado - 1; y >= 0; --y)
            for (int x = 0; x < lado; ++x, p += 4)
                img.setPixel(x, y, qRgba(p[2], p[1], p[0], p[3]));
        return img;
    }
    return {};
}

// Cuánto se parecen dos imágenes: la diferencia media por canal, de 0 a 255.
//
// El listón está en 0,5 y no en algo holgado a propósito. Lo guardado sale del
// mismo código que lo que se compara, así que iguales dan cero: cualquier
// margen de más es sitio para que se cuele un dibujo distinto. Y el arte del
// instalador es casi todo fondo claro con un limón pequeño en una esquina —el
// limón entero cambiado movía la media solo 2,1—, así que un listón cómodo lo
// dejaba pasar.
double loQueSeParecen(const QImage& a, const QImage& b) {
    if (a.size() != b.size() || a.isNull()) return 255.0;
    qint64 suma = 0;
    for (int y = 0; y < a.height(); ++y) {
        for (int x = 0; x < a.width(); ++x) {
            const QRgb ca = a.pixel(x, y);
            const QRgb cb = b.pixel(x, y);
            // Sobre negro, para que el alfa cuente y no se cuele un píxel
            // transparente con un color cualquiera debajo.
            const auto mezcla = [](int canal, int alfa) { return canal * alfa / 255; };
            suma += qAbs(mezcla(qRed(ca), qAlpha(ca)) - mezcla(qRed(cb), qAlpha(cb)));
            suma += qAbs(mezcla(qGreen(ca), qAlpha(ca)) - mezcla(qGreen(cb), qAlpha(cb)));
            suma += qAbs(mezcla(qBlue(ca), qAlpha(ca)) - mezcla(qBlue(cb), qAlpha(cb)));
            suma += qAbs(qAlpha(ca) - qAlpha(cb));
        }
    }
    return double(suma) / (double(a.width()) * a.height() * 4.0);
}

QString delRepo(const QString& dentro) {
    return QDir(QString::fromUtf8(LEMON_FUENTES)).filePath(dentro);
}
QString elSvg() { return delRepo(QStringLiteral("app/resources/rodaja.svg")); }
QString elIco() { return delRepo(QStringLiteral("app/resources/lemon.ico")); }

}  // namespace

class PruebaLogo : public QObject {
    Q_OBJECT

private slots:
    void elDibujoDelBuscadorSeLee();
    void elIconoGuardadoEsElDelBuscador();
    void elIconoTraeTodosLosTamanos();
    void elArteDelInstaladorLlevaLaRodajaDeVerdad();
};

void PruebaLogo::elDibujoDelBuscadorSeLee() {
    QVERIFY2(QFile::exists(elSvg()), qPrintable(elSvg()));
    const QImage r = iconos::rodaja(elSvg(), 64);
    QVERIFY2(!r.isNull(), "el SVG no se pudo dibujar");
    QCOMPARE(r.size(), QSize(64, 64));

    // Y no sale en blanco: el centro es pulpa.
    QVERIFY2(qAlpha(r.pixel(32, 32)) > 200, "la rodaja sale hueca");
}

// **Lo guardado es lo que sale del SVG.**
//
// Si esta falla, el icono del repositorio se quedó viejo: se rehace con
// `.\build.ps1 -Iconos` y se vuelve a guardar. No se arregla a mano.
void PruebaLogo::elIconoGuardadoEsElDelBuscador() {
    QFile f(elIco());
    QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(elIco()));
    const QByteArray guardado = f.readAll();
    f.close();
    QVERIFY(!guardado.isEmpty());

    for (int lado : {32, 64, 256}) {
        const QImage delArchivo = delIco(guardado, lado);
        QVERIFY2(!delArchivo.isNull(),
                 qPrintable(QStringLiteral("el icono no trae el tamaño %1").arg(lado)));

        const QImage delDibujo = iconos::rodaja(elSvg(), lado);
        const double diferencia = loQueSeParecen(delArchivo, delDibujo);
        QVERIFY2(diferencia < 0.5,
                 qPrintable(QStringLiteral(
                                "a %1 el icono de Windows no es el logo del buscador "
                                "(se separan %2 de 255). Rehazlo con: .\\build.ps1 -Iconos")
                                .arg(lado)
                                .arg(diferencia, 0, 'f', 1)));
    }
}

void PruebaLogo::elIconoTraeTodosLosTamanos() {
    QFile f(elIco());
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray guardado = f.readAll();
    f.close();

    // Los pequeños son los que se ven de verdad: la barra de tareas, el
    // Explorador y el menú del clic derecho no piden 256.
    for (int lado : iconos::tamanos())
        QVERIFY2(!delIco(guardado, lado).isNull(),
                 qPrintable(QStringLiteral("falta el tamaño %1").arg(lado)));
}

// El instalador enseñaba el otro limón durante toda la instalación, que es la
// primera vez que alguien ve la marca.
void PruebaLogo::elArteDelInstaladorLlevaLaRodajaDeVerdad() {
    for (const QString& cual : {QStringLiteral("banner"), QStringLiteral("lateral")}) {
        const QString donde =
            delRepo(QStringLiteral("installer/arte/%1.bmp").arg(cual));
        QImage guardada(donde);
        QVERIFY2(!guardada.isNull(), qPrintable(donde));

        const QImage recien = iconos::sinAlfa(cual == QLatin1String("banner")
                                                 ? iconos::banner(elSvg())
                                                 : iconos::lateral(elSvg()));
        QCOMPARE(guardada.size(), recien.size());
        const double diferencia = loQueSeParecen(
            guardada.convertToFormat(QImage::Format_ARGB32),
            recien.convertToFormat(QImage::Format_ARGB32));
        QVERIFY2(diferencia < 0.5,
                 qPrintable(QStringLiteral(
                                "%1.bmp del instalador no es el dibujo de ahora "
                                "(se separan %2 de 255). Rehazlo con: .\\build.ps1 -Iconos")
                                .arg(cual)
                                .arg(diferencia, 0, 'f', 1)));
    }
}

LEMON_PRUEBA(PruebaLogo);

#include "tst_logo.moc"
