#include "BotonAccion.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

namespace lemon {

namespace {

constexpr int kLado = 34;
constexpr int kRadio = 9;
constexpr qreal kDibujo = 18.0;  // el icono dentro del botón

// ¿Es de las que no se pueden deshacer?
bool esDePeligro(BotonAccion::Dibujo d) {
    return d == BotonAccion::Dibujo::Papelera || d == BotonAccion::Dibujo::Borrar;
}

}  // namespace

BotonAccion::BotonAccion(Dibujo dibujo, const QString& queHace, QWidget* padre)
    : QWidget(padre), m_dibujo(dibujo) {
    setFixedSize(kLado, kLado);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setToolTip(queHace);
    // Para quien no ve el dibujo.
    setAccessibleName(queHace);
}

void BotonAccion::aplicarTema(const Tema& t) {
    m_tema = t;
    update();
}

void BotonAccion::establecerMarcado(bool marcado) {
    if (m_marcado == marcado) return;
    m_marcado = marcado;
    update();
}

void BotonAccion::establecerQueHace(const QString& queHace) {
    setToolTip(queHace);
    setAccessibleName(queHace);
}

QSize BotonAccion::sizeHint() const { return {kLado, kLado}; }

QColor BotonAccion::tinta() const {
    if (m_dibujo == Dibujo::Abrir) return QColor(0x0D, 0x13, 0x0C);
    if (m_dibujo == Dibujo::Estrella && m_marcado) return m_tema.pulpa;
    if (esDePeligro(m_dibujo)) return m_encima ? m_tema.peligro : m_tema.textoSuave;
    return m_encima ? m_tema.texto : m_tema.textoSuave;
}

void BotonAccion::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const QRectF marco = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);

    // La acción principal va rellena, como el botón verde de la maqueta; las
    // demás, con su contorno.
    if (m_dibujo == Dibujo::Abrir) {
        QLinearGradient g(marco.topLeft(), marco.bottomRight());
        g.setColorAt(0.0, m_tema.brote);
        g.setColorAt(1.0, m_tema.cascara);
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        p.drawRoundedRect(marco, kRadio, kRadio);
    } else {
        QColor borde = esDePeligro(m_dibujo) && m_encima
                           ? QColor(m_tema.peligro.red(), m_tema.peligro.green(),
                                    m_tema.peligro.blue(), 90)
                           : m_tema.membrana;
        p.setPen(borde);
        p.setBrush(m_encima ? m_tema.hover : QBrush(Qt::NoBrush));
        p.drawRoundedRect(marco, kRadio, kRadio);
    }

    // El dibujo, trazado sobre un lienzo de 24 y escalado.
    p.save();
    p.translate((kLado - kDibujo) / 2.0, (kLado - kDibujo) / 2.0);
    p.scale(kDibujo / 24.0, kDibujo / 24.0);
    p.setPen(QPen(tinta(), 1.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);

    switch (m_dibujo) {
        case Dibujo::Abrir: {
            // Una flecha que sale de una caja.
            p.drawLine(QPointF(10, 14), QPointF(20, 4));
            QPainterPath punta;
            punta.moveTo(13.5, 4);
            punta.lineTo(20, 4);
            punta.lineTo(20, 10.5);
            p.drawPath(punta);
            QPainterPath caja;
            caja.moveTo(16, 14);
            caja.lineTo(16, 19);
            caja.lineTo(5, 19);
            caja.lineTo(5, 8);
            caja.lineTo(10, 8);
            p.drawPath(caja);
            break;
        }
        case Dibujo::Carpeta: {
            QPainterPath c;
            c.moveTo(3.5, 18.5);
            c.lineTo(3.5, 6);
            c.lineTo(9.5, 6);
            c.lineTo(11.5, 8.5);
            c.lineTo(20.5, 8.5);
            c.lineTo(20.5, 18.5);
            c.closeSubpath();
            p.drawPath(c);
            break;
        }
        case Dibujo::Copiar: {
            // Dos hojas, una detrás de otra.
            p.drawRoundedRect(QRectF(8.5, 3.5, 12, 14), 2.5, 2.5);
            QPainterPath detras;
            detras.moveTo(15.5, 20.5);
            detras.lineTo(5.5, 20.5);
            detras.lineTo(5.5, 7.5);
            p.drawPath(detras);
            break;
        }
        case Dibujo::Estrella: {
            QPainterPath e;
            // Cinco puntas, calculadas sobre el centro del lienzo.
            const QPointF centro(12, 12);
            const qreal fuera = 9.0, dentro = 3.9;
            for (int i = 0; i < 10; ++i) {
                const qreal radio = (i % 2 == 0) ? fuera : dentro;
                const qreal a = -M_PI / 2 + i * M_PI / 5;
                const QPointF punto(centro.x() + std::cos(a) * radio,
                                    centro.y() + std::sin(a) * radio);
                if (i == 0)
                    e.moveTo(punto);
                else
                    e.lineTo(punto);
            }
            e.closeSubpath();
            if (m_marcado) p.setBrush(m_tema.pulpa);
            p.drawPath(e);
            break;
        }
        case Dibujo::Papelera:
        case Dibujo::Borrar: {
            p.drawLine(QPointF(4, 6.5), QPointF(20, 6.5));
            p.drawLine(QPointF(9.5, 6.5), QPointF(9.5, 4));
            p.drawLine(QPointF(9.5, 4), QPointF(14.5, 4));
            p.drawLine(QPointF(14.5, 4), QPointF(14.5, 6.5));
            QPainterPath cubo;
            cubo.moveTo(6, 6.5);
            cubo.lineTo(7, 20);
            cubo.lineTo(17, 20);
            cubo.lineTo(18, 6.5);
            p.drawPath(cubo);
            if (m_dibujo == Dibujo::Borrar) {
                // La que no tiene vuelta atrás lleva un aspa dentro.
                p.drawLine(QPointF(10, 10.5), QPointF(14, 16.5));
                p.drawLine(QPointF(14, 10.5), QPointF(10, 16.5));
            } else {
                p.drawLine(QPointF(10.2, 10), QPointF(10.6, 17));
                p.drawLine(QPointF(13.8, 10), QPointF(13.4, 17));
            }
            break;
        }
    }
    p.restore();

    if (hasFocus()) {
        p.setPen(QPen(m_tema.brote, 2));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(marco.adjusted(-1.5, -1.5, 1.5, 1.5), kRadio + 2, kRadio + 2);
    }
}

void BotonAccion::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton && rect().contains(e->pos())) emit pulsado();
}

void BotonAccion::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Space || e->key() == Qt::Key_Return
        || e->key() == Qt::Key_Enter) {
        emit pulsado();
        return;
    }
    QWidget::keyPressEvent(e);
}

void BotonAccion::enterEvent(QEnterEvent*) {
    m_encima = true;
    update();
}

void BotonAccion::leaveEvent(QEvent*) {
    m_encima = false;
    update();
}

}  // namespace lemon
