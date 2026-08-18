#include "VentanaLemon.h"

#include <QApplication>
#include <QCursor>
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>

#include "Fuentes.h"
#include "PintorSombra.h"

namespace lemon {

VentanaLemon::VentanaLemon(QWidget* padre)
    : QWidget(padre, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                         | Qt::NoDropShadowWindowHint) {
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating, false);
    setFocusPolicy(Qt::StrongFocus);
    setFixedSize(medida::ventanaAncho, medida::ventanaAlto);
    setMouseTracking(true);
}

// ── geometría ───────────────────────────────────────────────────────────────

QRect VentanaLemon::areaEscenario() const {
    // 85 px libres a cada lado y 40 arriba dejan el escenario de 650 × 520.
    return QRect(medida::margenLateral, medida::margenSuperior,
                 medida::escenarioAncho, medida::escenarioAlto);
}

QRect VentanaLemon::areaBarra() const {
    const QRect e = areaEscenario();
    return QRect(e.x() + medida::barraX, e.y() + medida::barraY,
                 medida::barraAncho, medida::barraAltoMinimo);
}

QRect VentanaLemon::areaPanel() const {
    const QRect b = areaBarra();
    return QRect(b.x(), b.bottom() + 1 + medida::panelSeparacion,
                 medida::panelAncho, medida::panelAlto);
}

QRect VentanaLemon::areaRodaja() const {
    const QRect e = areaEscenario();
    return QRect(e.x() + medida::rodajaAbiertaX, e.y() + medida::rodajaAbiertaY,
                 medida::rodajaAbierta, medida::rodajaAbierta);
}

// ── ciclo de vida ───────────────────────────────────────────────────────────

QScreen* VentanaLemon::pantallaDelCursor() const {
    if (QScreen* s = QGuiApplication::screenAt(QCursor::pos())) return s;
    return QGuiApplication::primaryScreen();
}

void VentanaLemon::colocarEnPantalla() {
    const QScreen* pantalla = pantallaDelCursor();
    if (!pantalla) return;
    const QRect disponible = pantalla->availableGeometry();
    // Centrada en horizontal, pegada arriba: la ventana ya reserva sus 40 px.
    move(disponible.x() + (disponible.width() - width()) / 2, disponible.y());
}

void VentanaLemon::mostrar() {
    colocarEnPantalla();
    show();
    raise();
    activateWindow();
    setFocus(Qt::ActiveWindowFocusReason);
}

void VentanaLemon::ocultar() {
    if (!isVisible()) return;
    hide();
    descartarSesion();
    emit cerrada();
}

void VentanaLemon::alternar() {
    isVisible() ? ocultar() : mostrar();
}

void VentanaLemon::descartarSesion() {
    // Al cerrar no queda nada: ni texto, ni selección, ni pestaña elegida.
    // En esta fase la ventana todavía no guarda ninguno de esos estados.
}

void VentanaLemon::aplicarTema(const Tema& tema) {
    m_tema = tema;
    update();
}

// ── eventos ─────────────────────────────────────────────────────────────────

void VentanaLemon::keyPressEvent(QKeyEvent* e) {
    // Esc cierra, haya o no texto escrito.
    if (e->key() == Qt::Key_Escape) {
        e->accept();
        ocultar();
        return;
    }
    QWidget::keyPressEvent(e);
}

void VentanaLemon::changeEvent(QEvent* e) {
    // Un clic fuera de la ventana le quita la activación: es la señal de cerrar.
    if (e->type() == QEvent::ActivationChange && isVisible() && !isActiveWindow())
        ocultar();
    QWidget::changeEvent(e);
}

// ── pintura ─────────────────────────────────────────────────────────────────

namespace {

QPainterPath rectanguloRedondeado(const QRectF& r, qreal si, qreal sd, qreal id, qreal ii) {
    QPainterPath c;
    c.moveTo(r.left() + si, r.top());
    c.lineTo(r.right() - sd, r.top());
    c.quadTo(r.right(), r.top(), r.right(), r.top() + sd);
    c.lineTo(r.right(), r.bottom() - id);
    c.quadTo(r.right(), r.bottom(), r.right() - id, r.bottom());
    c.lineTo(r.left() + ii, r.bottom());
    c.quadTo(r.left(), r.bottom(), r.left(), r.bottom() - ii);
    c.lineTo(r.left(), r.top() + si);
    c.quadTo(r.left(), r.top(), r.left() + si, r.top());
    c.closeSubpath();
    return c;
}

void pintarVidrio(QPainter& p, const QRect& area, const Tema& t,
                  qreal si, qreal sd, qreal id, qreal ii) {
    // Las dos capas de sombra van primero, por debajo del panel.
    for (const Sombra& s : {t.sombraLejana, t.sombraCercana}) {
        const QPixmap px = PintorSombra::deRectangulo(area.size(), si, sd, id, ii, s);
        if (px.isNull()) continue;
        const int m = PintorSombra::margen(s);
        p.drawPixmap(area.x() - m, area.y() - m, px);
    }

    const QPainterPath camino =
        rectanguloRedondeado(QRectF(area).adjusted(0.5, 0.5, -0.5, -0.5), si, sd, id, ii);
    p.fillPath(camino, t.panel);
    p.setPen(QPen(t.filo, 1.0));
    p.drawPath(camino);
}

}  // namespace

void VentanaLemon::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    const QRect barra = areaBarra();
    const QRect panel = areaPanel();

    // La barra no enseña su borde izquierdo: ahí se solapa la rodaja.
    pintarVidrio(p, barra, m_tema, 0, medida::barraRadio, medida::barraRadio, 0);
    pintarVidrio(p, panel, m_tema, medida::panelRadio, medida::panelRadio,
                 medida::panelRadio, medida::panelRadio);

    // Texto de invitación del campo de búsqueda.
    p.setFont(Fuentes::display(tipo::campoBusqueda));
    p.setPen(m_tema.textoTenue);
    const QRect texto = barra.adjusted(medida::barraRellenoIzquierda,
                                       medida::barraRellenoArriba,
                                       -medida::barraRellenoDerecha,
                                       -medida::barraRellenoAbajo);
    p.drawText(texto, Qt::AlignLeft | Qt::AlignVCenter, tr("Buscar en el equipo"));

    // La línea del pie separa la lista de la barra de estado.
    p.setPen(QPen(m_tema.membrana, 1.0));
    const int pie = panel.bottom() - medida::pieAlto;
    p.drawLine(panel.left() + 1, pie, panel.right() - 1, pie);

    // El hueco de la rodaja queda marcado: la fase que la dibuja lo ocupa.
    p.setPen(QPen(m_tema.filo, 1.0, Qt::DashLine));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(areaRodaja());
}

}  // namespace lemon
