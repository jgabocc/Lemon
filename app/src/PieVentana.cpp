#include "PieVentana.h"

#include <QStringList>

#include <QFontMetrics>
#include <QPainter>
#include <QTimerEvent>

#include "Fuentes.h"
#include "lemon/Textos.h"

namespace lemon {

namespace {
constexpr int kMargen = 12;
constexpr int kHueco = 11;
}  // namespace

PieVentana::PieVentana(QWidget* padre) : QWidget(padre) {
    setFixedHeight(medida::pieAlto);
    setAttribute(Qt::WA_TranslucentBackground);
}

void PieVentana::aplicarTema(const Tema& tema) {
    m_tema = tema;
    update();
}

void PieVentana::establecerAtajos(const QList<QPair<QString, QString>>& atajos) {
    m_atajos = atajos;
    update();
}

QString PieVentana::todoLoQueDice() const {
    QStringList trozos;
    for (const auto& a : m_atajos)
        trozos.append(a.first + QLatin1Char(' ') + a.second);
    if (!m_resumen.isEmpty()) trozos.append(m_resumen);
    return trozos.join(QStringLiteral("  ·  "));
}

void PieVentana::establecerResumen(const QString& texto) {
    if (m_resumen == texto) return;
    m_resumen = texto;
    update();
}

void PieVentana::establecerCorriendo(bool corriendo, const QString& que) {
    if (m_corriendo == corriendo) return;
    m_corriendo = corriendo;
    if (corriendo && !que.isEmpty()) m_resumen = que;
    else if (!corriendo) m_resumen.clear();
    ajustarLaRuedita();
    update();
}

void PieVentana::ajustarLaRuedita() {
    const bool gira = m_mirando || m_corriendo;
    if (gira && m_reloj == 0) {
        m_reloj = startTimer(80);  // doce vueltas por segundo, sin gastar nada
    } else if (!gira && m_reloj != 0) {
        killTimer(m_reloj);
        m_reloj = 0;
    }
}

void PieVentana::establecerMirandoElDisco(bool mirando, const QString& queCuenta) {
    setToolTip(mirando ? (queCuenta.isEmpty()
                              ? T(Txt::pie_mirandoSinCuenta)
                              : queCuenta)
                       : QString());
    if (m_mirando == mirando) return;
    m_mirando = mirando;

    ajustarLaRuedita();
    update();
}

void PieVentana::timerEvent(QTimerEvent* e) {
    if (e->timerId() != m_reloj) {
        QWidget::timerEvent(e);
        return;
    }
    m_giro = (m_giro + 30) % 360;
    update();
}

void PieVentana::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    // La línea de arriba separa el pie de la lista.
    p.setPen(QPen(m_tema.membrana, 1));
    p.drawLine(0, 0, width(), 0);

    const QFont fuenteTecla = Fuentes::interfaz(tipo::pie, QFont::Medium);
    const QFont fuenteQue = Fuentes::interfaz(tipo::pie);
    const QFontMetrics fmTecla(fuenteTecla);
    const QFontMetrics fmQue(fuenteQue);

    // El resumen de la derecha se reserva su sitio primero.
    int limiteDerecho = width() - kMargen;
    if (!m_resumen.isEmpty()) {
        const QFont fuenteResumen = Fuentes::datos(9.5);
        p.setFont(fuenteResumen);
        const QFontMetrics fm(fuenteResumen);
        const int ancho = fm.horizontalAdvance(m_resumen);
        p.setPen(m_tema.cascara);
        p.drawText(width() - kMargen - ancho,
                   height() / 2 + fm.ascent() / 2 - 1, m_resumen);
        limiteDerecho = width() - kMargen - ancho - kHueco;
    }

    int x = kMargen;
    const int y = height() / 2 + fmQue.ascent() / 2 - 1;

    // La ruedita: un arco que da vueltas, del verde de Lemon.
    if (m_mirando || m_corriendo) {
        constexpr int kLado = 11;
        const QRectF donde(x, (height() - kLado) / 2.0, kLado, kLado);
        p.setBrush(Qt::NoBrush);
        QColor flojo = m_tema.brote;
        flojo.setAlphaF(0.22f);
        p.setPen(QPen(flojo, 1.6));
        p.drawEllipse(donde);
        p.setPen(QPen(m_tema.brote, 1.6, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(donde, -m_giro * 16, 100 * 16);
        x += kLado + kHueco;
    }
    for (const auto& atajo : m_atajos) {
        const int ancho = fmTecla.horizontalAdvance(atajo.first) + 4
                          + fmQue.horizontalAdvance(atajo.second);
        // Si ya no cabe, se deja de pintar en vez de encimar textos.
        if (x + ancho > limiteDerecho) break;

        p.setFont(fuenteTecla);
        p.setPen(m_tema.textoSuave);
        p.drawText(x, y, atajo.first);
        x += fmTecla.horizontalAdvance(atajo.first) + 4;

        p.setFont(fuenteQue);
        p.setPen(m_tema.textoTenue);
        p.drawText(x, y, atajo.second);
        x += fmQue.horizontalAdvance(atajo.second) + kHueco;
    }
}

}  // namespace lemon
