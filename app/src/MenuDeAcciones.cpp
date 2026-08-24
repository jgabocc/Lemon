#include "MenuDeAcciones.h"

#include <QFontMetrics>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include "Fuentes.h"

namespace lemon {
namespace {

constexpr int kAltoFila = 28;
constexpr int kAltoSeparador = 9;
constexpr int kMargen = 6;
constexpr int kSangria = 12;
constexpr int kRadio = 10;
constexpr int kAnchoMinimo = 180;
constexpr int kAnchoMaximo = 320;

}  // namespace

MenuDeAcciones::MenuDeAcciones(QWidget* padre) : QWidget(padre) {
    setObjectName(QStringLiteral("action-menu"));
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    hide();
}

void MenuDeAcciones::aplicarTema(const Tema& t) {
    m_tema = t;
    update();
}

int MenuDeAcciones::alturaDe(int n) const {
    if (n < 0 || n >= m_acciones.size()) return 0;
    return (m_acciones.at(n).abreGrupo && n > 0 ? kAltoSeparador : 0) + kAltoFila;
}

QRect MenuDeAcciones::areaDe(int n) const {
    if (n < 0 || n >= m_acciones.size()) return {};
    int y = kMargen;
    for (int i = 0; i < n; ++i) y += alturaDe(i);
    if (m_acciones.at(n).abreGrupo && n > 0) y += kAltoSeparador;
    return {kMargen, y, width() - kMargen * 2, kAltoFila};
}

int MenuDeAcciones::cualEstaEn(const QPoint& punto) const {
    for (int n = 0; n < m_acciones.size(); ++n)
        if (areaDe(n).contains(punto)) return n;
    return -1;
}

QString MenuDeAcciones::laSenalada() const {
    if (m_senalada < 0 || m_senalada >= m_acciones.size()) return {};
    return m_acciones.at(m_senalada).nombre;
}

void MenuDeAcciones::abrirCon(const QList<Accion>& acciones, const QPoint& donde) {
    m_acciones = acciones;
    if (m_acciones.isEmpty()) return;
    m_senalada = 0;

    const QFontMetrics fm(Fuentes::interfaz(12.0));
    int ancho = kAnchoMinimo;
    int alto = kMargen * 2;
    for (int n = 0; n < m_acciones.size(); ++n) {
        ancho = qMax(ancho, fm.horizontalAdvance(m_acciones.at(n).comoSeLee)
                                + kSangria * 2 + kMargen * 2);
        alto += alturaDe(n);
    }
    ancho = qMin(ancho, kAnchoMaximo);

    // **Que quepa entero.** Un menú cortado por el borde es un menú con acciones
    // que no se pueden pulsar, y el clic derecho suele caer cerca del borde
    // porque es donde está la fila que se acaba de señalar.
    QWidget* elPadre = parentWidget();
    const int anchoDelPadre = elPadre ? elPadre->width() : ancho;
    const int altoDelPadre = elPadre ? elPadre->height() : alto;

    int x = donde.x();
    int y = donde.y();
    if (x + ancho > anchoDelPadre) x = qMax(0, anchoDelPadre - ancho);
    if (y + alto > altoDelPadre) y = qMax(0, donde.y() - alto);

    setGeometry(x, y, ancho, alto);
    show();
    raise();
    setFocus(Qt::OtherFocusReason);
    update();
}

void MenuDeAcciones::cerrar() {
    if (!isVisible()) return;
    hide();
    emit cerrado();
}

void MenuDeAcciones::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    QPainterPath fondo;
    fondo.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), kRadio,
                         kRadio);
    p.fillPath(fondo, m_tema.solido);
    p.setPen(QPen(m_tema.filo, 1.0));
    p.setBrush(Qt::NoBrush);
    p.drawPath(fondo);

    for (int n = 0; n < m_acciones.size(); ++n) {
        const Accion& a = m_acciones.at(n);
        const QRect area = areaDe(n);

        // La línea que separa grupos: lo que borra va aparte de lo que no.
        if (a.abreGrupo && n > 0) {
            p.setPen(QPen(m_tema.membrana, 1.0));
            const int y = area.top() - kAltoSeparador / 2;
            p.drawLine(kMargen + kSangria / 2, y, width() - kMargen - kSangria / 2, y);
        }

        if (n == m_senalada) {
            QColor fondoFila = a.esDestructiva ? m_tema.peligro : m_tema.hover;
            fondoFila.setAlphaF(a.esDestructiva ? 0.22f : 0.30f);
            QPainterPath cajita;
            cajita.addRoundedRect(QRectF(area), 6, 6);
            p.fillPath(cajita, fondoFila);
        }

        p.setFont(Fuentes::interfaz(12.0, n == m_senalada ? QFont::DemiBold
                                                          : QFont::Normal));
        // **Lo que borra se ve que borra**, sin tener que leerlo dos veces.
        p.setPen(a.esDestructiva ? m_tema.peligro
                                 : (n == m_senalada ? m_tema.texto
                                                    : m_tema.textoSuave));
        const QFontMetrics fm(p.font());
        const QRect texto = area.adjusted(kSangria, 0, -kSangria, 0);
        p.drawText(texto, Qt::AlignLeading | Qt::AlignVCenter,
                   fm.elidedText(a.comoSeLee, Qt::ElideRight, texto.width()));
    }
}

void MenuDeAcciones::moverSenal(int cuanto) {
    if (m_acciones.isEmpty()) return;
    const int cuantas = int(m_acciones.size());
    m_senalada = (m_senalada + cuanto + cuantas) % cuantas;
    update();
}

void MenuDeAcciones::keyPressEvent(QKeyEvent* e) {
    if (m_acciones.isEmpty()) {
        QWidget::keyPressEvent(e);
        return;
    }

    switch (e->key()) {
        case Qt::Key_Escape:
            e->accept();
            cerrar();
            return;
        case Qt::Key_Up:
            e->accept();
            moverSenal(-1);
            return;
        case Qt::Key_Down:
            e->accept();
            moverSenal(1);
            return;
        case Qt::Key_Home:
            e->accept();
            m_senalada = 0;
            update();
            return;
        case Qt::Key_End:
            e->accept();
            m_senalada = int(m_acciones.size()) - 1;
            update();
            return;
        case Qt::Key_Return:
        case Qt::Key_Enter: {
            e->accept();
            const QueHacer que = m_acciones.at(m_senalada).que;
            hide();
            emit elegida(que);
            emit cerrado();
            return;
        }
        default:
            break;
    }
    QWidget::keyPressEvent(e);
}

void MenuDeAcciones::mouseReleaseEvent(QMouseEvent* e) {
    const int cual = cualEstaEn(e->pos());
    if (cual < 0) {
        // Un clic fuera cierra y **no hace nada**.
        e->accept();
        cerrar();
        return;
    }
    e->accept();
    const QueHacer que = m_acciones.at(cual).que;
    hide();
    emit elegida(que);
    emit cerrado();
}

void MenuDeAcciones::mouseMoveEvent(QMouseEvent* e) {
    const int cual = cualEstaEn(e->pos());
    if (cual < 0 || cual == m_senalada) return;
    m_senalada = cual;
    update();
}

void MenuDeAcciones::focusOutEvent(QFocusEvent* e) {
    QWidget::focusOutEvent(e);
    // Perder el foco lo cierra sin hacer nada: es lo mismo que un clic fuera, y
    // dejar un menú abierto por detrás sería un menú que responde a teclas que
    // iban a otra parte.
    cerrar();
}

}  // namespace lemon
