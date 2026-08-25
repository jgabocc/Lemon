#include "Preparando.h"

#include <QPainter>
#include <QTimerEvent>
#include <cmath>
#include <QPainterPath>

#include "Fuentes.h"
#include "lemon/Textos.h"
#include "lemon/Theme.h"

namespace lemon {
namespace {

constexpr int kMargen = 24;
constexpr int kBarraAlto = 6;
constexpr int kBarraRadio = 3;
// A qué ritmo se mueve la barra cuando no se sabe cuánto falta. Lento a
// propósito: una barra que corre promete que va a acabar pronto.
constexpr int kLatidoMs = 33;
constexpr int kPasosDeLaVuelta = 90;

QPainterPath redondeado(const QRectF& r, qreal radio) {
    QPainterPath camino;
    camino.addRoundedRect(r, radio, radio);
    return camino;
}

}  // namespace

Preparando::Preparando(QWidget* padre) : QWidget(padre) {
    setObjectName(QStringLiteral("preparing"));
    // No se le da foco: no hay nada que tocar aquí. Lo que se escriba sigue
    // yendo a la barra, y quien escriba un comando puede lanzarlo igual.
    setFocusPolicy(Qt::NoFocus);
}

void Preparando::aplicarTema(const Tema& t) {
    m_tema = t;
    update();
}

void Preparando::establecerProgreso(const ProgresoEscaneo& estado) {
    m_estado = estado;
    update();
}

bool Preparando::hayCuantoFalta() const {
    return m_estado.fase == FaseEscaneo::Detalles && m_estado.totales > 0;
}

double Preparando::loQueLleva() const {
    if (!hayCuantoFalta()) return 0.0;
    return qBound(0.0, double(m_estado.hechos) / double(m_estado.totales), 1.0);
}

void Preparando::showEvent(QShowEvent* e) {
    QWidget::showEvent(e);
    if (!m_reloj) m_reloj = startTimer(kLatidoMs);
}

void Preparando::hideEvent(QHideEvent* e) {
    // El reloj se para al esconderse: una barra que se anima detrás de nada
    // repinta la ventana para siempre.
    if (m_reloj) {
        killTimer(m_reloj);
        m_reloj = 0;
    }
    QWidget::hideEvent(e);
}

void Preparando::timerEvent(QTimerEvent* e) {
    if (e->timerId() != m_reloj) {
        QWidget::timerEvent(e);
        return;
    }
    m_paso = (m_paso + 1) % kPasosDeLaVuelta;
    update();
}

QString Preparando::todoLoQueDice() const {
    QStringList partes{T(Txt::preparando_titulo), T(Txt::preparando_explica)};
    if (m_estado.guardados > 0)
        partes << F(Txt::preparando_cuantos)
                      .con(QStringLiteral("n"), qint64(m_estado.guardados));
    if (m_estado.fase == FaseEscaneo::Detalles) partes << T(Txt::preparando_casi);
    return partes.join(QLatin1Char(' '));
}

void Preparando::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    // Fondo opaco y con las esquinas del panel, igual que el mensaje que pide
    // algo: lo de detrás no se puede usar mientras esto está, así que enseñarlo
    // sería enseñar algo que no responde.
    p.fillPath(redondeado(QRectF(rect()), medida::panelRadio), m_tema.solido);

    const int ancho = width() - kMargen * 2;
    if (ancho < 40) return;

    // El bloque va centrado a lo alto: pegado arriba deja media ventana muerta.
    const int altoTitulo = 26;
    const int altoExplica = 44;
    const int altoCuenta = 20;
    const int altoTodo = altoTitulo + altoExplica + kMargen + kBarraAlto + kMargen
                         + altoCuenta;
    int y = qMax(kMargen, (height() - altoTodo) / 2);

    p.setFont(Fuentes::interfaz(16.0, QFont::DemiBold));
    p.setPen(m_tema.texto);
    p.drawText(QRect(kMargen, y, ancho, altoTitulo),
               Qt::AlignHCenter | Qt::AlignVCenter, T(Txt::preparando_titulo));
    y += altoTitulo;

    p.setFont(Fuentes::interfaz(11.5));
    p.setPen(m_tema.textoSuave);
    p.drawText(QRect(kMargen, y, ancho, altoExplica),
               Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap,
               T(Txt::preparando_explica));
    y += altoExplica + kMargen;

    // ── la barra ────────────────────────────────────────────────────────
    const QRectF canal(kMargen, y, ancho, kBarraAlto);
    QColor fondoCanal = m_tema.textoSuave;
    fondoCanal.setAlphaF(0.18f);
    p.fillPath(redondeado(canal, kBarraRadio), fondoCanal);

    QRectF llena = canal;
    if (hayCuantoFalta()) {
        llena.setWidth(canal.width() * loQueLleva());
    } else {
        // Sin total, un trozo que va y viene. **No promete un porcentaje que
        // nadie sabe**: dice que hay alguien trabajando, que es lo único cierto.
        const double t = double(m_paso) / double(kPasosDeLaVuelta);
        const double trozo = 0.28;
        const double vaivien = 0.5 - 0.5 * std::cos(t * 2.0 * M_PI);
        llena.setLeft(canal.left() + canal.width() * vaivien * (1.0 - trozo));
        llena.setWidth(canal.width() * trozo);
    }
    if (llena.width() > 1.0)
        p.fillPath(redondeado(llena, kBarraRadio), m_tema.cascara);
    y += kBarraAlto + kMargen;

    // ── y lo que lleva contado ──────────────────────────────────────────
    QString abajo;
    if (m_estado.fase == FaseEscaneo::Detalles)
        abajo = T(Txt::preparando_casi);
    else if (m_estado.guardados > 0)
        abajo = F(Txt::preparando_cuantos)
                    .con(QStringLiteral("n"), qint64(m_estado.guardados));

    if (!abajo.isEmpty()) {
        p.setFont(Fuentes::interfaz(11.0));
        p.setPen(m_tema.textoSuave);
        p.drawText(QRect(kMargen, y, ancho, altoCuenta),
                   Qt::AlignHCenter | Qt::AlignVCenter, abajo);
    }
}

}  // namespace lemon
