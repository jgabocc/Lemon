#include "Bienvenida.h"

#include <QApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>

#include "Fuentes.h"
#include "VentanaLemon.h"
#include "lemon/Textos.h"

namespace lemon {

namespace {

// Las medidas del cartel. Salen del mismo sitio que el resto: el cartel se lee
// como una fila de la lista, con su título y su línea debajo.
constexpr int kCartelAncho = 320;
constexpr int kCartelRelleno = 18;
constexpr int kCartelRadio = 14;
constexpr int kHuecoAire = 10;      // cuánto respira el hueco alrededor de la pieza
constexpr int kHuecoRadio = 16;
constexpr int kSeparacion = 16;     // entre el hueco y el cartel

}  // namespace

Bienvenida::Bienvenida(QWidget* padre) : QWidget(padre) {
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                   | Qt::NoDropShadowWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_DeleteOnClose, false);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
    hide();

    // Lo que se cuenta, y en este orden.
    //
    // Primero el atajo, siempre. Es el único dato sin el cual todo lo demás da
    // igual: si no se sabe abrir Lemon, no se llega a ver la barra ni la lista.
    // Lo último son los trucos, que se disfrutan pero no hacen falta.
    //
    // Y detrás de los trucos, lo que Lemon hace además de buscar: las macros,
    // las APIs y las bases de datos, y Lemon Pie. Sin esto la bienvenida
    // enseñaba un buscador y se callaba la mitad del producto — quien la
    // termina cree que ya lo ha visto todo, y no vuelve a mirar.
    m_pasos = {
        {int(VentanaLemon::Pieza::Todo), T(Txt::bienvenida_atajo),
         T(Txt::bienvenida_atajo_texto)},
        {int(VentanaLemon::Pieza::Barra), T(Txt::bienvenida_escribir),
         T(Txt::bienvenida_escribir_texto)},
        {int(VentanaLemon::Pieza::Pestanas), T(Txt::bienvenida_pestanas),
         T(Txt::bienvenida_pestanas_texto)},
        {int(VentanaLemon::Pieza::Lista), T(Txt::bienvenida_lista),
         T(Txt::bienvenida_lista_texto)},
        {int(VentanaLemon::Pieza::Barra), T(Txt::bienvenida_trucos),
         T(Txt::bienvenida_trucos_texto)},
        {int(VentanaLemon::Pieza::Barra), T(Txt::bienvenida_automatiza),
         T(Txt::bienvenida_automatiza_texto)},
        {int(VentanaLemon::Pieza::Barra), T(Txt::bienvenida_datos),
         T(Txt::bienvenida_datos_texto)},
        {int(VentanaLemon::Pieza::Todo), T(Txt::bienvenida_pie),
         T(Txt::bienvenida_pie_texto)},
        {int(VentanaLemon::Pieza::Engranaje), T(Txt::bienvenida_ajustes),
         T(Txt::bienvenida_ajustes_texto)},
    };
}

void Bienvenida::aplicarTema(const Tema& tema) {
    m_tema = tema;
    update();
}

void Bienvenida::empezar(VentanaLemon* ventana) {
    if (!ventana) return;
    m_ventana = ventana;
    m_donde = 0;
    m_termino = false;

    // Ocupa la pantalla entera donde esté la ventana, no la principal: quien
    // trabaja en dos monitores tiene Lemon en el que esté mirando.
    QScreen* pantalla = ventana->screen();
    if (!pantalla) pantalla = QApplication::primaryScreen();
    if (pantalla) setGeometry(pantalla->geometry());

    show();
    raise();
    activateWindow();
    setFocus(Qt::OtherFocusReason);
    update();
}

QRect Bienvenida::zonaDelPaso() const {
    if (!m_ventana || m_donde < 0 || m_donde >= m_pasos.size()) return {};
    QRect enPantalla =
        m_ventana->zonaEnPantalla(VentanaLemon::Pieza(m_pasos.at(m_donde).pieza));
    // Si esa pieza no tiene sitio todavia se senala la ventana entera. Un velo
    // negro sin nada iluminado seria peor que senalar de mas.
    if (enPantalla.isEmpty())
        enPantalla = m_ventana->zonaEnPantalla(VentanaLemon::Pieza::Todo);
    if (enPantalla.isEmpty()) return {};
    // De coordenadas de pantalla a las nuestras: el velo puede empezar en un
    // monitor que no arranca en el cero.
    return enPantalla.translated(-geometry().topLeft()).adjusted(-kHuecoAire, -kHuecoAire,
                                                                kHuecoAire, kHuecoAire);
}

QRect Bienvenida::zonaDelCartel(const QRect& hueco) const {
    // Debajo del hueco si cabe; si no, encima. Y siempre dentro de la pantalla.
    const int alto = 132;
    int x = hueco.center().x() - kCartelAncho / 2;
    int y = hueco.bottom() + kSeparacion;
    if (y + alto > height() - kSeparacion) y = hueco.top() - kSeparacion - alto;
    x = qBound(kSeparacion, x, width() - kCartelAncho - kSeparacion);
    y = qBound(kSeparacion, y, height() - alto - kSeparacion);
    return {x, y, kCartelAncho, alto};
}

void Bienvenida::siguiente() {
    if (m_donde + 1 >= m_pasos.size()) {
        terminar();
        return;
    }
    ++m_donde;
    update();
}

// **Se acaba una sola vez.**
//
// Al acabar, el velo se esconde pero sigue vivo hasta que el bucle de eventos
// atienda su borrado. Lo que ya estuviera en la cola (el soltar del raton que
// vino con la ultima pulsacion, una tecla que se repitio) se le entrega igual,
// y en el ultimo paso cualquiera de esos vuelve a caer aqui. Quien escucha
// recibia entonces el aviso dos veces, y la segunda ya no tenia velo que
// borrar: por ahi se cerraba Lemon sin decir nada, justo al salir del tour.
void Bienvenida::terminar() {
    if (m_termino) return;
    m_termino = true;
    hide();
    m_ventana = nullptr;
    emit terminada();
}

void Bienvenida::keyPressEvent(QKeyEvent* e) {
    switch (e->key()) {
        case Qt::Key_Escape:
            terminar();
            return;
        case Qt::Key_Left:
        case Qt::Key_Backspace:
            if (m_donde > 0) {
                --m_donde;
                update();
            }
            return;
        default:
            // Cualquier otra tecla avanza: no hay que adivinar cuál.
            siguiente();
            return;
    }
}

void Bienvenida::mouseReleaseEvent(QMouseEvent*) { siguiente(); }

void Bienvenida::paintEvent(QPaintEvent*) {
    if (m_donde < 0 || m_donde >= m_pasos.size()) return;

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    const QRect hueco = zonaDelPaso();

    // El velo, con el hueco recortado. Se pinta de una vez con una figura que
    // ya lleva el agujero: así no hace falta borrar nada después, que con
    // fondos translúcidos deja los bordes sucios.
    QPainterPath velo;
    velo.addRect(QRectF(rect()));
    if (!hueco.isEmpty()) {
        QPainterPath ventana;
        ventana.addRoundedRect(QRectF(hueco), kHuecoRadio, kHuecoRadio);
        velo = velo.subtracted(ventana);
    }
    QColor oscuro = m_tema.esOscuro ? QColor(4, 8, 3) : QColor(12, 18, 10);
    oscuro.setAlphaF(0.74f);
    p.fillPath(velo, oscuro);

    // Un filo alrededor del hueco, para que se vea dónde acaba la pieza.
    if (!hueco.isEmpty()) {
        QColor filo = m_tema.brote;
        filo.setAlphaF(0.55f);
        p.setPen(QPen(filo, 1.5));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(hueco).adjusted(0.75, 0.75, -0.75, -0.75), kHuecoRadio,
                          kHuecoRadio);
    }

    // ── el cartel ───────────────────────────────────────────────────────────
    const Paso& paso = m_pasos.at(m_donde);
    const QRect cartel = zonaDelCartel(hueco);

    QPainterPath forma;
    forma.addRoundedRect(QRectF(cartel), kCartelRadio, kCartelRadio);
    p.fillPath(forma, m_tema.solido);
    QColor borde = m_tema.filo;
    borde.setAlphaF(0.9f);
    p.setPen(QPen(borde, 1.0));
    p.setBrush(Qt::NoBrush);
    p.drawPath(forma);

    const QRect dentro = cartel.adjusted(kCartelRelleno, kCartelRelleno, -kCartelRelleno,
                                         -kCartelRelleno);

    p.setFont(Fuentes::display(15.0, QFont::DemiBold));
    p.setPen(m_tema.texto);
    const QFontMetrics fmTitulo = p.fontMetrics();
    p.drawText(QRect(dentro.left(), dentro.top(), dentro.width(), fmTitulo.height()),
               Qt::AlignLeading | Qt::AlignVCenter, paso.titulo);

    p.setFont(Fuentes::interfaz(tipo::ajusteDescripcion));
    p.setPen(m_tema.textoSuave);
    const int arribaDelTexto = dentro.top() + fmTitulo.height() + 6;
    p.drawText(QRect(dentro.left(), arribaDelTexto, dentro.width(),
                     dentro.bottom() - arribaDelTexto - 18),
               Qt::AlignLeading | Qt::AlignTop | Qt::TextWordWrap, paso.texto);

    // Por dónde va, y cómo se sale. Abajo, pequeño, sin estorbar.
    p.setFont(Fuentes::interfaz(tipo::pie));
    p.setPen(m_tema.textoTenue);
    const QRect pie(dentro.left(), dentro.bottom() - 14, dentro.width(), 14);
    p.drawText(pie, Qt::AlignLeading | Qt::AlignVCenter,
               F(Txt::bienvenida_paso)
                   .con(QStringLiteral("n"), m_donde + 1)
                   .con(QStringLiteral("total"), int(m_pasos.size())));
    p.setPen(m_tema.brote);
    p.drawText(pie, Qt::AlignTrailing | Qt::AlignVCenter,
               m_donde + 1 == m_pasos.size() ? T(Txt::bienvenida_entendido)
                                             : T(Txt::bienvenida_siguiente));
}

}  // namespace lemon
