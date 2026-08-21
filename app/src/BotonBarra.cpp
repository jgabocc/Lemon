#include "BotonBarra.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include "lemon/Textos.h"

namespace lemon {

namespace {

constexpr int kLado = 28;
constexpr int kRadio = 8;
constexpr qreal kDibujo = 15.0;  // el icono dentro del botón

}  // namespace

BotonBarra::BotonBarra(Dibujo dibujo, QWidget* padre) : QWidget(padre), m_dibujo(dibujo) {
    setFixedSize(kLado, kLado);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setToolTip(m_dibujo == Dibujo::Engranaje ? T(Txt::boton_ajustes)
                                             : T(Txt::boton_volver));
}

QSize BotonBarra::sizeHint() const { return {kLado, kLado}; }

void BotonBarra::aplicarTema(const Tema& t) {
    m_tema = t;
    update();
}

void BotonBarra::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    if (m_encima) {
        p.setPen(Qt::NoPen);
        p.setBrush(m_tema.hover);
        p.drawRoundedRect(rect(), kRadio, kRadio);
    }

    const QColor tinta = m_encima ? m_tema.texto : m_tema.textoSuave;

    // El dibujo se traza en el lienzo de 24 de la maqueta y se escala.
    p.save();
    p.translate((kLado - kDibujo) / 2.0, (kLado - kDibujo) / 2.0);
    p.scale(kDibujo / 24.0, kDibujo / 24.0);

    if (m_dibujo == Dibujo::Engranaje) {
        p.setPen(QPen(tinta, 1.8, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(12, 12), 3.2, 3.2);
        // Los ocho dientes, en cruz y en aspa.
        const QPointF tramos[8][2] = {
            {{12, 2.5}, {12, 4.5}},     {{12, 19.5}, {12, 21.5}},
            {{21.5, 12}, {19.5, 12}},   {{4.5, 12}, {2.5, 12}},
            {{18.7, 5.3}, {17.3, 6.7}}, {{6.7, 17.3}, {5.3, 18.7}},
            {{18.7, 18.7}, {17.3, 17.3}}, {{6.7, 6.7}, {5.3, 5.3}},
        };
        for (const auto& t : tramos) p.drawLine(t[0], t[1]);
    } else {
        p.setPen(QPen(tinta, 1.8, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(7, 7), QPointF(17, 17));
        p.drawLine(QPointF(17, 7), QPointF(7, 17));
    }
    p.restore();

    if (hasFocus()) {
        p.setPen(QPen(m_tema.brote, 2));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(rect()).adjusted(-1, -1, 1, 1), kRadio + 2, kRadio + 2);
    }
}

void BotonBarra::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton && rect().contains(e->pos())) emit pulsado();
}

void BotonBarra::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Space || e->key() == Qt::Key_Return
        || e->key() == Qt::Key_Enter) {
        emit pulsado();
        return;
    }
    QWidget::keyPressEvent(e);
}

void BotonBarra::enterEvent(QEnterEvent*) {
    m_encima = true;
    update();
}

void BotonBarra::leaveEvent(QEvent*) {
    m_encima = false;
    update();
}

}  // namespace lemon
