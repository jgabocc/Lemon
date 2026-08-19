#include "PieVentana.h"

#include <QFontMetrics>
#include <QPainter>

#include "Fuentes.h"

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

void PieVentana::establecerResumen(const QString& texto) {
    if (m_resumen == texto) return;
    m_resumen = texto;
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
