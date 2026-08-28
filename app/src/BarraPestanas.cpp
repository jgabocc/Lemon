#include "BarraPestanas.h"

#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include "Fuentes.h"
#include "ModeloResultados.h"
#include "lemon/Textos.h"

namespace lemon {

namespace {
constexpr int kMargen = 10;
constexpr int kAltoPestana = 22;
constexpr int kRellenoPestana = 9;
constexpr int kHueco = 2;

// Los nombres de las pestanas, del catalogo como todo lo que se lee.
//
// ── por que estaban escritos a mano, y por que nadie se entero ──────────────
//
// Estaban aqui, en espanol, desde siempre: un Lemon en ingles ensenaba «Todo,
// Apps, Archivos, Favoritos» con el resto de la ventana en ingles. Se veia en
// las capturas de la ayuda y nadie lo miro.
//
// Y `PruebaSueltas` no lo cazo porque busca **caracteres que solo existen en
// espanol** —acentos, ene— y estas cuatro palabras no llevan ninguno. La
// tripa funcionaba y el agujero estaba en la forma de la trampa.
const Txt kNombres[4] = {Txt::pestana_todo, Txt::pestana_apps,
                         Txt::pestana_archivos, Txt::pestana_favoritos};
}  // namespace

BarraPestanas::BarraPestanas(QWidget* padre) : QWidget(padre) {
    setFixedHeight(medida::pestanasAlto);
    setMouseTracking(true);
    setAttribute(Qt::WA_TranslucentBackground);
}

void BarraPestanas::aplicarTema(const Tema& tema) {
    m_tema = tema;
    update();
}

void BarraPestanas::establecerActiva(Pestana p) {
    if (m_activa == p) return;
    m_activa = p;
    update();
}

void BarraPestanas::establecerContadores(int todo, int apps, int archivos, int favoritos) {
    m_contadores[0] = todo;
    m_contadores[1] = apps;
    m_contadores[2] = archivos;
    m_contadores[3] = favoritos;
    update();
}

QList<BarraPestanas::Trozo> BarraPestanas::repartir() const {
    QList<Trozo> trozos;
    const QFont fuente = Fuentes::interfaz(tipo::pestana, QFont::Medium);
    const QFont fuenteContador = Fuentes::datos(10);
    const QFontMetrics fm(fuente);
    const QFontMetrics fmc(fuenteContador);

    int x = kMargen;
    for (int i = 0; i < 4; ++i) {
        Trozo t;
        t.texto = T(kNombres[i]);
        t.contador = m_contadores[i] > 0 ? comoNumero(m_contadores[i]) : QString();

        int ancho = fm.horizontalAdvance(t.texto) + 2 * kRellenoPestana;
        if (!t.contador.isEmpty()) ancho += fmc.horizontalAdvance(t.contador) + 6;

        t.area = QRect(x, (height() - kAltoPestana) / 2, ancho, kAltoPestana);
        trozos.append(t);
        x += ancho + kHueco;
    }
    return trozos;
}

void BarraPestanas::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    const QFont fuente = Fuentes::interfaz(tipo::pestana, QFont::Medium);
    const QFont fuenteActiva = Fuentes::interfaz(tipo::pestana, QFont::DemiBold);
    const QFont fuenteContador = Fuentes::datos(10);

    const QList<Trozo> trozos = repartir();
    for (int i = 0; i < trozos.size(); ++i) {
        const Trozo& t = trozos.at(i);
        const bool activa = static_cast<int>(m_activa) == i;

        if (activa) {
            // Degradado brote → cáscara, con su sombra verde.
            QLinearGradient g(t.area.topLeft(), t.area.bottomRight());
            g.setColorAt(0, m_tema.brote);
            g.setColorAt(1, m_tema.cascara);
            QPainterPath camino;
            camino.addRoundedRect(t.area, 7, 7);
            p.fillPath(camino, g);
        } else if (m_debajoDelRaton == i) {
            QPainterPath camino;
            camino.addRoundedRect(t.area, 7, 7);
            p.fillPath(camino, m_tema.hover);
        }

        const QColor colorTexto =
            activa ? m_tema.solido : (m_debajoDelRaton == i ? m_tema.texto : m_tema.textoSuave);

        p.setFont(activa ? fuenteActiva : fuente);
        const QFontMetrics fm(p.font());
        int x = t.area.left() + kRellenoPestana;
        const int y = t.area.center().y() + fm.ascent() / 2 - 1;

        p.setPen(colorTexto);
        p.drawText(x, y, t.texto);
        x += fm.horizontalAdvance(t.texto);

        if (!t.contador.isEmpty()) {
            p.setFont(fuenteContador);
            QColor c = colorTexto;
            c.setAlphaF(0.6f);
            p.setPen(c);
            p.drawText(x + 6, y, t.contador);
        }
    }

    // A la derecha no se pone nada.
    //
    // Ahí estaban el punto de "detectando cambios" y la cuenta de elementos
    // indexados. Se quitaron por indicación expresa: son datos del programa,
    // no del usuario, y estaban en la línea que uno mira mientras busca. Quien
    // los necesite los tiene en «lemon index status» y en «lemon doctor», que
    // es donde se va a mirar cómo está el índice.

    // La línea que separa las pestañas de la lista.
    p.setPen(QPen(m_tema.membrana, 1));
    p.drawLine(0, height() - 1, width(), height() - 1);
}

void BarraPestanas::mousePressEvent(QMouseEvent* e) {
    const QList<Trozo> trozos = repartir();
    for (int i = 0; i < trozos.size(); ++i) {
        if (!trozos.at(i).area.contains(e->pos())) continue;
        const auto elegida_ = static_cast<Pestana>(i);
        if (elegida_ != m_activa) {
            m_activa = elegida_;
            update();
            emit elegida(elegida_);
        }
        return;
    }
}

void BarraPestanas::mouseMoveEvent(QMouseEvent* e) {
    const QList<Trozo> trozos = repartir();
    int nuevo = -1;
    for (int i = 0; i < trozos.size(); ++i)
        if (trozos.at(i).area.contains(e->pos())) nuevo = i;
    if (nuevo == m_debajoDelRaton) return;
    m_debajoDelRaton = nuevo;
    setCursor(nuevo >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
    update();
}

void BarraPestanas::leaveEvent(QEvent*) {
    if (m_debajoDelRaton == -1) return;
    m_debajoDelRaton = -1;
    update();
}

}  // namespace lemon
