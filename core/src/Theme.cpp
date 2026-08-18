#include "lemon/Theme.h"

#include <QPointF>

#include <optional>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace lemon {

namespace {

// Los tokens con alfa de la maqueta se escriben aquí en la forma rgba(r,g,b,a).
QColor rgba(int r, int g, int b, double a) {
    QColor c(r, g, b);
    c.setAlphaF(static_cast<float>(a));
    return c;
}

}  // namespace

QString nombreModo(ModoTema m) {
    switch (m) {
        case ModoTema::Oscuro: return QStringLiteral("dark");
        case ModoTema::Claro:  return QStringLiteral("light");
        case ModoTema::Automatico: return QStringLiteral("auto");
    }
    return QStringLiteral("dark");
}

bool modoDesdeNombre(const QString& s, ModoTema* fuera) {
    const QString v = s.trimmed().toLower();
    ModoTema m;
    if (v == QLatin1String("dark") || v == QLatin1String("oscuro")) {
        m = ModoTema::Oscuro;
    } else if (v == QLatin1String("light") || v == QLatin1String("claro")) {
        m = ModoTema::Claro;
    } else if (v == QLatin1String("auto") || v == QLatin1String("automatico")
               || v == QString::fromUtf8("automático")) {
        m = ModoTema::Automatico;
    } else {
        return false;
    }
    if (fuera) *fuera = m;
    return true;
}

Tema Tema::oscuro() {
    Tema t;
    t.modo = ModoTema::Oscuro;
    t.esOscuro = true;

    t.corteza = QColor::fromRgba(fruta::corteza);
    t.cascara = QColor::fromRgba(fruta::cascara);
    t.brote   = QColor::fromRgba(fruta::brote);
    t.pulpa   = QColor::fromRgba(fruta::pulpa);
    t.miel    = QColor::fromRgba(fruta::miel);
    t.ps      = QColor::fromRgba(fruta::ps);
    t.peligro = QColor::fromRgba(fruta::peligro);

    t.panel      = rgba(13, 19, 12, 0.88);
    t.solido     = QColor(0x0D, 0x13, 0x0C);
    t.texto      = QColor::fromRgba(fruta::bagazo);
    t.textoSuave = QColor(0x9C, 0xAB, 0x8C);
    t.textoTenue = QColor(0x6B, 0x7A, 0x5F);
    t.membrana   = rgba(236, 243, 223, 0.085);
    t.filo       = rgba(169, 220, 75, 0.18);
    t.hover      = rgba(236, 243, 223, 0.055);

    t.sombraLejana  = {0, 34, 84, rgba(0, 0, 0, 0.72)};
    t.sombraCercana = {0, 5, 18, rgba(0, 0, 0, 0.50)};
    return t;
}

Tema Tema::claro() {
    Tema t;
    t.modo = ModoTema::Claro;
    t.esOscuro = false;

    t.corteza = QColor::fromRgba(fruta::corteza);
    t.cascara = QColor::fromRgba(fruta::cascara);
    t.brote   = QColor::fromRgba(fruta::broteClaro);
    t.pulpa   = QColor::fromRgba(fruta::pulpaClara);
    t.miel    = QColor::fromRgba(fruta::mielClara);
    t.ps      = QColor::fromRgba(fruta::psClaro);
    t.peligro = QColor::fromRgba(fruta::peligro);

    t.panel      = rgba(252, 253, 244, 0.92);
    t.solido     = QColor(0xFB, 0xFD, 0xF2);
    t.texto      = QColor(0x16, 0x21, 0x0F);
    t.textoSuave = QColor(0x5C, 0x6A, 0x50);
    t.textoTenue = QColor(0x8B, 0x98, 0x80);
    t.membrana   = rgba(22, 33, 15, 0.10);
    t.filo       = rgba(111, 174, 47, 0.35);
    t.hover      = rgba(22, 33, 15, 0.05);

    t.sombraLejana  = {0, 30, 70, rgba(20, 40, 12, 0.28)};
    t.sombraCercana = {0, 4, 14, rgba(20, 40, 12, 0.16)};
    return t;
}

Tema Tema::resolver(ModoTema modo, bool sistemaEnClaro) {
    Tema t;
    switch (modo) {
        case ModoTema::Claro:  t = claro();  break;
        case ModoTema::Oscuro: t = oscuro(); break;
        case ModoTema::Automatico:
            t = sistemaEnClaro ? claro() : oscuro();
            break;
    }
    // El modo pedido se conserva aunque los tokens sean los del tema resuelto:
    // la configuración necesita saber que el usuario eligió "automático".
    t.modo = modo;
    return t;
}

namespace movimiento {

QEasingCurve cubica(double x1, double y1, double x2, double y2) {
    QEasingCurve c(QEasingCurve::BezierSpline);
    c.addCubicBezierSegment(QPointF(x1, y1), QPointF(x2, y2), QPointF(1.0, 1.0));
    return c;
}

QEasingCurve curvaRodaja() { return cubica(0.2, 1.05, 0.3, 1.0); }
QEasingCurve curvaCrecer() { return cubica(0.16, 1.0, 0.3, 1.0); }
QEasingCurve curvaSuave()  { return QEasingCurve(QEasingCurve::InOutSine); }

// El estado de "movimiento reducido" se consulta al sistema una vez y se
// recuerda; `refrescarMovimientoReducido()` lo vuelve a leer cuando Windows
// avisa de un cambio de configuración. Las pruebas pueden forzarlo.
namespace {
std::optional<bool> g_forzado;
std::optional<bool> g_cache;

bool consultarAlSistema() {
#ifdef Q_OS_WIN
    BOOL animaciones = TRUE;
    if (::SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animaciones, 0))
        return animaciones == FALSE;
#endif
    return false;
}
}  // namespace

void forzarMovimientoReducido(std::optional<bool> valor) {
    g_forzado = valor;
}

void refrescarMovimientoReducido() {
    g_cache.reset();
}

bool movimientoReducido() {
    if (g_forzado.has_value()) return *g_forzado;
    if (!g_cache.has_value()) g_cache = consultarAlSistema();
    return *g_cache;
}

int duracion(int ms) { return movimientoReducido() ? 0 : ms; }

}  // namespace movimiento

}  // namespace lemon
