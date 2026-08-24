#include "MensajeConAcciones.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include "Fuentes.h"
#include "lemon/Textos.h"

namespace lemon {
namespace {

constexpr int kAltoBoton = 32;
constexpr int kHueco = 8;
constexpr int kMargen = 16;
constexpr int kRadio = 8;
constexpr int kAnchoMinimo = 96;

QPainterPath redondeado(const QRectF& r, qreal radio) {
    QPainterPath camino;
    camino.addRoundedRect(r, radio, radio);
    return camino;
}

}  // namespace

MensajeConAcciones::MensajeConAcciones(QWidget* padre) : QWidget(padre) {
    setObjectName(QStringLiteral("message-actions"));
    // **El foco vive aquí mientras está delante**, y vuelve al campo al irse.
    // Sin esto las flechas moverían la lista de detrás, que es lo que hace que
    // un cuadro con botones no se pueda usar sin ratón.
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
}

void MensajeConAcciones::establecer(const QString& texto,
                                    const QStringList& acciones,
                                    const QString& segura, bool copiable) {
    m_texto = texto;
    m_copiable = copiable;

    m_acciones.clear();
    for (const QString& una : acciones) {
        const QString limpia = una.trimmed();
        if (limpia.isEmpty()) continue;
        if (m_acciones.contains(limpia)) continue;
        m_acciones.append(limpia);
    }
    // Lo que no cabe **no se pinta encima de lo de al lado**. Una macro puede
    // pedir ocho: se quedan las que caben y se dice que hay más, en vez de
    // dibujar una fila que se sale de la ventana.
    if (m_acciones.size() > kCuantasCaben) m_acciones = m_acciones.mid(0, kCuantasCaben);

    if (m_copiable && m_acciones.size() < kCuantasCaben)
        m_acciones.append(T(Txt::mensaje_copiar));

    // Sin acciones no hay mensaje con acciones: se pone la de siempre, que es
    // entendido. Un mensaje que espera y no se puede contestar es una ventana
    // colgada.
    if (m_acciones.isEmpty()) m_acciones.append(T(Txt::mensaje_entendido));

    // **La segura es la elegida de entrada.** Si no se dijo cuál, la última: es
    // donde va «Cancelar» por costumbre, y equivocarse hacia no hacer nada es el
    // error que se perdona.
    m_segura = segura.trimmed();
    const int cual = m_acciones.indexOf(m_segura);
    m_elegida = cual >= 0 ? cual : int(m_acciones.size()) - 1;
    if (cual < 0) m_segura = m_acciones.at(m_elegida);

    m_encima = -1;
    update();
}

void MensajeConAcciones::aplicarTema(const Tema& t) {
    m_tema = t;
    update();
}

QString MensajeConAcciones::laElegida() const {
    if (m_elegida < 0 || m_elegida >= m_acciones.size()) return {};
    return m_acciones.at(m_elegida);
}

QSize MensajeConAcciones::sizeHint() const {
    return {kAnchoMinimo * 3, kAltoBoton + kMargen * 2};
}

QRect MensajeConAcciones::areaDe(int n) const {
    if (n < 0 || n >= m_acciones.size()) return {};

    // Reparto a lo ancho, con el mismo ancho para todos: botones de anchos
    // distintos hacen que el ojo tenga que buscar dónde está cada uno.
    const int cuantos = int(m_acciones.size());
    const int disponible = width() - kMargen * 2 - kHueco * (cuantos - 1);
    const int ancho = qMax(40, disponible / cuantos);
    const int x = kMargen + n * (ancho + kHueco);
    return {x, height() - kMargen - kAltoBoton, ancho, kAltoBoton};
}

int MensajeConAcciones::cualEstaEn(const QPoint& punto) const {
    for (int n = 0; n < m_acciones.size(); ++n)
        if (areaDe(n).contains(punto)) return n;
    return -1;
}

void MensajeConAcciones::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    // El texto, arriba y con sitio para varias líneas: «Se van a mover 12
    // archivos a Documentos» no cabe en una.
    if (!m_texto.isEmpty()) {
        p.setFont(Fuentes::interfaz(13.0));
        p.setPen(m_tema.texto);
        const QRect caja(kMargen, kMargen, width() - kMargen * 2,
                         height() - kMargen * 3 - kAltoBoton);
        p.drawText(caja, Qt::AlignLeading | Qt::AlignTop | Qt::TextWordWrap,
                   m_texto);
    }

    for (int n = 0; n < m_acciones.size(); ++n) {
        const QRect area = areaDe(n);
        const bool esLaElegida = n == m_elegida;
        const bool esLaSegura = m_acciones.at(n) == m_segura;

        // La elegida se ve elegida **sin ratón encima**: es la que responde a
        // Enter, y no verla es no saber qué va a pasar al pulsarlo.
        QColor fondo = m_tema.hover;
        fondo.setAlphaF(n == m_encima ? 0.28f : 0.14f);
        if (esLaElegida) {
            fondo = esLaSegura ? m_tema.cascara : m_tema.peligro;
            fondo.setAlphaF(0.26f);
        }
        p.fillPath(redondeado(area, kRadio), fondo);

        if (esLaElegida) {
            QColor filo = esLaSegura ? m_tema.cascara : m_tema.peligro;
            p.setPen(QPen(filo, 1.6));
            p.setBrush(Qt::NoBrush);
            p.drawPath(redondeado(QRectF(area).adjusted(0.8, 0.8, -0.8, -0.8),
                                  kRadio));
        }

        p.setFont(Fuentes::interfaz(12.0, esLaElegida ? QFont::DemiBold
                                                      : QFont::Normal));
        p.setPen(esLaElegida ? m_tema.texto : m_tema.textoSuave);
        const QFontMetrics fm(p.font());
        p.drawText(area, Qt::AlignCenter,
                   fm.elidedText(m_acciones.at(n), Qt::ElideRight,
                                 area.width() - 12));
    }
}

void MensajeConAcciones::keyPressEvent(QKeyEvent* e) {
    if (m_acciones.isEmpty()) {
        QWidget::keyPressEvent(e);
        return;
    }

    const int cuantos = int(m_acciones.size());

    // Escape es **siempre** la salida segura, y descartar equivale a no hacer
    // nada. Nunca ejecuta lo elegido, aunque lo elegido sea inofensivo: una
    // tecla que a veces hace cosas es una tecla que no se pulsa con confianza.
    if (e->key() == Qt::Key_Escape) {
        e->accept();
        emit descartado();
        return;
    }

    if (e->key() == Qt::Key_Left || (e->key() == Qt::Key_Backtab)
        || (e->key() == Qt::Key_Tab && (e->modifiers() & Qt::ShiftModifier))) {
        e->accept();
        m_elegida = (m_elegida - 1 + cuantos) % cuantos;
        update();
        return;
    }
    if (e->key() == Qt::Key_Right || e->key() == Qt::Key_Tab) {
        e->accept();
        m_elegida = (m_elegida + 1) % cuantos;
        update();
        return;
    }
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter
        || e->key() == Qt::Key_Space) {
        e->accept();
        emit elegida(laElegida());
        return;
    }
    QWidget::keyPressEvent(e);
}

void MensajeConAcciones::mouseReleaseEvent(QMouseEvent* e) {
    const int cual = cualEstaEn(e->pos());
    if (cual < 0) {
        QWidget::mouseReleaseEvent(e);
        return;
    }
    e->accept();
    m_elegida = cual;
    update();
    emit elegida(laElegida());
}

void MensajeConAcciones::mouseMoveEvent(QMouseEvent* e) {
    const int cual = cualEstaEn(e->pos());
    if (cual == m_encima) return;
    m_encima = cual;
    update();
}

}  // namespace lemon
