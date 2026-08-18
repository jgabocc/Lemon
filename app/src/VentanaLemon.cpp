#include "VentanaLemon.h"

#include <QApplication>
#include <QCursor>
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QParallelAnimationGroup>
#include <QPauseAnimation>
#include <QPropertyAnimation>
#include <QScreen>
#include <QSequentialAnimationGroup>
#include <QTimer>
#include <QtMath>

#include "Fuentes.h"
#include "PintorSombra.h"
#include "Rodaja.h"

namespace lemon {

namespace {

// Un fotograma cada 16 ms: los 60 por segundo que pide la fase.
constexpr int kMsPorFotograma = 16;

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

qreal mezcla(qreal desde, qreal hasta, qreal t) { return desde + (hasta - desde) * t; }

}  // namespace

VentanaLemon::VentanaLemon(QWidget* padre)
    : QWidget(padre, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                         | Qt::NoDropShadowWindowHint) {
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating, false);
    setFocusPolicy(Qt::StrongFocus);
    setFixedSize(medida::ventanaAncho, medida::ventanaAlto);
    setMouseTracking(true);

    prepararAnimaciones();
}

VentanaLemon::~VentanaLemon() = default;

// ── geometría ───────────────────────────────────────────────────────────────

QRectF VentanaLemon::areaEscenario() const {
    return QRectF(medida::margenLateral, medida::margenSuperior,
                  medida::escenarioAncho, medida::escenarioAlto);
}

QRectF VentanaLemon::areaBarra() const {
    const QRectF e = areaEscenario();
    // Crece hacia la derecha desde su borde izquierdo, que no se mueve.
    return QRectF(e.x() + medida::barraX, e.y() + medida::barraY,
                  medida::barraAncho * m_anchoBarra, medida::barraAltoMinimo);
}

QRectF VentanaLemon::areaPanel() const {
    const QRectF e = areaEscenario();
    const qreal arriba =
        e.y() + medida::barraY + medida::barraAltoMinimo + medida::panelSeparacion;
    // Crece hacia abajo: su borde superior tampoco se mueve.
    return QRectF(e.x() + medida::barraX, arriba, medida::panelAncho,
                  medida::panelAlto * m_altoPanel);
}

QRectF VentanaLemon::areaRodaja() const {
    const QRectF e = areaEscenario();
    const qreal t = m_apertura;
    const qreal lado = mezcla(medida::rodajaReposo, medida::rodajaAbierta, t);
    const qreal x = mezcla(medida::rodajaReposoX, medida::rodajaAbiertaX, t);
    const qreal y = mezcla(medida::rodajaReposoY, medida::rodajaAbiertaY, t);
    return QRectF(e.x() + x, e.y() + y, lado, lado);
}

QRect VentanaLemon::areaRodajaConHalo() const {
    const QRectF r = areaRodaja();
    const int alcance = medida::haloTamano / 2 + Rodaja::margenHalo();
    return QRectF(r.center().x() - alcance, r.center().y() - alcance, 2 * alcance,
                  2 * alcance)
        .toAlignedRect();
}

// ── animación ───────────────────────────────────────────────────────────────

void VentanaLemon::prepararAnimaciones() {
    m_animApertura = new QParallelAnimationGroup(this);

    auto propiedad = [this](const char* nombre, int ms, const QEasingCurve& curva,
                            int retardoMs) -> QAbstractAnimation* {
        auto* a = new QPropertyAnimation(this, nombre);
        a->setDuration(movimiento::duracion(ms));
        a->setEasingCurve(curva);
        a->setStartValue(0.0);
        a->setEndValue(1.0);
        if (retardoMs <= 0 || movimiento::movimientoReducido()) return a;

        auto* seq = new QSequentialAnimationGroup;
        seq->addPause(movimiento::duracion(retardoMs));
        seq->addAnimation(a);
        return seq;
    };

    // La rodaja se mueve al borde, encoge y rota.
    m_animApertura->addAnimation(
        propiedad("apertura", movimiento::rodajaMs, movimiento::curvaRodaja(), 0));
    // La barra crece de 0 a 568 hacia la derecha.
    m_animApertura->addAnimation(
        propiedad("anchoBarra", movimiento::barraMs, movimiento::curvaCrecer(), 0));
    // El panel crece en alto, con 60 ms de retardo.
    m_animApertura->addAnimation(propiedad("altoPanel", movimiento::panelMs,
                                            movimiento::curvaCrecer(),
                                            movimiento::panelRetardoMs));
    // El contenido de la barra aparece con 160 ms de retardo.
    m_animApertura->addAnimation(propiedad("opacidadContenido", movimiento::contenidoMs,
                                            QEasingCurve(QEasingCurve::Linear),
                                            movimiento::contenidoRetardoMs));

    // El latido pinta la respiración de la rodaja y el giro del halo, que son
    // continuos, y de paso refresca la apertura mientras dura.
    m_latido = new QTimer(this);
    m_latido->setTimerType(Qt::PreciseTimer);
    m_latido->setInterval(kMsPorFotograma);
    connect(m_latido, &QTimer::timeout, this, &VentanaLemon::latido);
}

void VentanaLemon::arrancarApertura() {
    m_animApertura->stop();

    if (movimiento::movimientoReducido()) {
        // Sin transiciones: todo salta a su sitio de golpe.
        m_apertura = m_anchoBarra = m_altoPanel = m_opacidadContenido = 1.0;
        update();
        return;
    }

    m_apertura = m_anchoBarra = m_altoPanel = m_opacidadContenido = 0.0;
    m_reloj.restart();
    m_animApertura->start();
    m_latido->start();
}

void VentanaLemon::pararTodo() {
    m_animApertura->stop();
    m_latido->stop();
    m_apertura = m_anchoBarra = m_altoPanel = m_opacidadContenido = 0.0;
}

void VentanaLemon::latido() {
    // Mientras la apertura corre cambia todo; cuando termina solo se mueven la
    // rodaja y su halo, así que basta con repintar ese trozo.
    if (m_animApertura->state() == QAbstractAnimation::Running) {
        update();
    } else {
        update(areaRodajaConHalo());
    }
}

void VentanaLemon::establecerApertura(qreal v) { m_apertura = v; }
void VentanaLemon::establecerAnchoBarra(qreal v) { m_anchoBarra = v; }
void VentanaLemon::establecerAltoPanel(qreal v) { m_altoPanel = v; }
void VentanaLemon::establecerOpacidadContenido(qreal v) { m_opacidadContenido = v; }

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
    if (isVisible()) return;
    colocarEnPantalla();
    // El estado de la animación se deja en cero antes de mostrar, para que el
    // primer fotograma sea el de reposo y no se vea nada a medio camino.
    m_apertura = m_anchoBarra = m_altoPanel = m_opacidadContenido = 0.0;
    show();
    raise();
    activateWindow();
    setFocus(Qt::ActiveWindowFocusReason);
    arrancarApertura();
}

void VentanaLemon::ocultar() {
    // Esconder la ventana provoca el cambio de activación, que vuelve a llamar
    // aquí. Sin el pestillo, Lemon avisaría dos veces de que se ha cerrado.
    if (!isVisible() || m_cerrando) return;
    m_cerrando = true;
    hide();
    pararTodo();
    descartarSesion();
    m_cerrando = false;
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

void pintarVidrio(QPainter& p, const QRectF& area, const Tema& t,
                  qreal si, qreal sd, qreal id, qreal ii) {
    if (area.width() < 1.0 || area.height() < 1.0) return;

    // Las dos capas de sombra van primero, por debajo del panel.
    for (const Sombra& s : {t.sombraLejana, t.sombraCercana})
        PintorSombra::pintar(p, area, si, sd, id, ii, s);

    const QPainterPath camino =
        rectanguloRedondeado(area.adjusted(0.5, 0.5, -0.5, -0.5), si, sd, id, ii);
    p.fillPath(camino, t.panel);
    p.setPen(QPen(t.filo, 1.0));
    p.setBrush(Qt::NoBrush);
    p.drawPath(camino);
}

}  // namespace

void VentanaLemon::pintarRodaja(QPainter& p) const {
    const QRectF r = areaRodaja();
    const QPointF centro = r.center();
    const qreal densidad = devicePixelRatioF();

    // El halo gira despacio por debajo, y en reposo respira con la rodaja.
    const qreal segundos =
        m_reloj.isValid() ? m_reloj.elapsed() / 1000.0 : 0.0;
    const qreal giro = movimiento::movimientoReducido()
                           ? 0.0
                           : std::fmod(segundos / (movimiento::haloGiroMs / 1000.0), 1.0) * 360.0;

    QColor verde = m_tema.cascara;
    verde.setAlphaF(0.5f);
    QColor amarillo = m_tema.pulpa;
    amarillo.setAlphaF(0.42f);

    const QPixmap halo = Rodaja::halo(medida::haloTamano, densidad, verde, amarillo);
    if (!halo.isNull()) {
        p.save();
        p.translate(centro);
        p.rotate(giro);
        p.setOpacity(0.75);  // el halo de la maqueta va al 75 %
        const qreal lado = halo.width() / densidad;
        p.drawPixmap(QPointF(-lado / 2.0, -lado / 2.0), halo);
        p.restore();
    }

    // La rodaja respira en reposo; la respiración se apaga a medida que abre,
    // que es cuando toma su giro de −14°.
    qreal escala = 1.0;
    if (!movimiento::movimientoReducido()) {
        const qreal fase = std::fmod(segundos / (movimiento::respiracionMs / 1000.0), 1.0);
        // Una onda suave que va de 1 a 1,03 y vuelve, como el keyframe de la maqueta.
        const qreal onda = (1.0 - std::cos(fase * 2.0 * M_PI)) / 2.0;
        const qreal amplitud = (medida::rodajaRespiracion - 1.0) * (1.0 - m_apertura);
        escala = 1.0 + amplitud * onda;
    }
    const qreal angulo = medida::rodajaGiroAbierta * m_apertura;

    const int lado = qRound(r.width());
    const QPixmap rodaja = Rodaja::pixmap(lado, densidad);
    if (rodaja.isNull()) return;

    p.save();
    p.translate(centro);
    p.rotate(angulo);
    p.scale(escala, escala);
    p.drawPixmap(QPointF(-lado / 2.0, -lado / 2.0), rodaja);
    p.restore();
}

void VentanaLemon::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const QRectF barra = areaBarra();
    const QRectF panel = areaPanel();

    // La barra no enseña su borde izquierdo: ahí se solapa la rodaja.
    pintarVidrio(p, barra, m_tema, 0, medida::barraRadio, medida::barraRadio, 0);
    pintarVidrio(p, panel, m_tema, medida::panelRadio, medida::panelRadio,
                 medida::panelRadio, medida::panelRadio);

    // El contenido aparece más tarde que su envoltorio, y recortado por él.
    if (m_opacidadContenido > 0.01 && barra.width() > 1.0) {
        p.save();
        p.setOpacity(m_opacidadContenido);
        p.setClipRect(barra);
        p.setFont(Fuentes::display(tipo::campoBusqueda));
        p.setPen(m_tema.textoTenue);
        const QRectF texto = barra.adjusted(medida::barraRellenoIzquierda,
                                            medida::barraRellenoArriba,
                                            -medida::barraRellenoDerecha,
                                            -medida::barraRellenoAbajo);
        p.drawText(texto, Qt::AlignLeft | Qt::AlignVCenter, tr("Buscar en el equipo"));
        p.restore();
    }

    // La línea del pie separa la lista de la barra de estado.
    if (panel.height() > medida::pieAlto + 4) {
        p.setOpacity(m_opacidadContenido);
        p.setPen(QPen(m_tema.membrana, 1.0));
        const qreal pie = panel.bottom() - medida::pieAlto;
        p.drawLine(QPointF(panel.left() + 1, pie), QPointF(panel.right() - 1, pie));
        p.setOpacity(1.0);
    }

    pintarRodaja(p);
}

}  // namespace lemon
