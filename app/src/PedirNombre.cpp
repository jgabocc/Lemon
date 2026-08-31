#include "PedirNombre.h"

#include <QApplication>
#include <QCursor>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>

#include "Acciones.h"
#include "Fuentes.h"
#include "Rodaja.h"
#include "lemon/Textos.h"

namespace lemon {

namespace {

// Las medidas. Salen de la barra de Lemon: la rodaja a la izquierda, el mismo
// radio y la misma raya de color debajo de lo que se escribe.
constexpr int kAncho = 520;
constexpr int kRelleno = 20;
constexpr int kRodaja = 52;
constexpr int kRadio = 18;
constexpr int kHuecoRodaja = 16;   // entre la rodaja y el texto
constexpr int kAltoDonde = 15;     // la linea de «dentro de…»
constexpr int kAltoCampo = 32;
constexpr int kAltoQueja = 20;

// Donde empieza todo lo que se lee.
constexpr int kTexto = kRelleno + kRodaja + kHuecoRodaja;

int altoPara(bool conQueja) {
    return kRelleno + kAltoDonde + 6 + kAltoCampo + 8 + (conQueja ? kAltoQueja : 0)
           + kRelleno;
}

}  // namespace

PedirNombre::PedirNombre(const QString& dentroDe, QWidget* padre)
    : QWidget(padre), m_dentroDe(dentroDe) {
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                   | Qt::NoDropShadowWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setWindowTitle(T(Txt::carpeta_titulo));
    setFocusPolicy(Qt::StrongFocus);

    m_campo = new QLineEdit(this);
    m_campo->setObjectName(QStringLiteral("folder-name"));
    m_campo->setFrame(false);
    m_campo->setAttribute(Qt::WA_MacShowFocusRect, false);
    m_campo->setFont(Fuentes::interfaz(tipo::campoBusqueda - 4.0));

    // El nombre que se propone ya está puesto y entero seleccionado: quien
    // quiera ese lo acepta con Enter, y quien quiera otro escribe encima sin
    // tener que borrar nada.
    m_campo->setText(Acciones::nombreLibreParaCarpeta(m_dentroDe));
    m_campo->selectAll();

    // Mientras se escribe, la queja de antes deja de valer.
    connect(m_campo, &QLineEdit::textEdited, this, [this] {
        if (!m_queja.isEmpty()) decir(QString());
    });
    connect(m_campo, &QLineEdit::returnPressed, this, &PedirNombre::intentarCrear);

    resize(kAncho, altoPara(/*conQueja=*/false));
    aplicarTema(m_tema);
}

void PedirNombre::aplicarTema(const Tema& tema) {
    m_tema = tema;
    if (m_campo) {
        // `selection-background-color` y no `::selection`: lo segundo es de la
        // web y Qt no lo entiende, asi que el nombre propuesto salia marcado
        // con el rojo de fabrica en vez de con el verde de Lemon.
        m_campo->setStyleSheet(
            QStringLiteral("QLineEdit { background: transparent; border: none;"
                           " padding: 0px; color: %1;"
                           " selection-background-color: %2; selection-color: %3; }")
                .arg(m_tema.texto.name())
                .arg(m_tema.brote.name())
                .arg(m_tema.esOscuro ? QStringLiteral("#0E140A")
                                     : QStringLiteral("#FFFFFF")));
    }
    update();
}

QString PedirNombre::nombre() const { return m_campo ? m_campo->text() : QString(); }

void PedirNombre::abrir() {
    // Donde esté mirando quien acaba de usar el menú: se hizo clic derecho ahí.
    QScreen* pantalla = QApplication::screenAt(QCursor::pos());
    if (!pantalla) pantalla = QApplication::primaryScreen();
    if (pantalla) {
        const QRect suyo = pantalla->availableGeometry();
        move(suyo.center().x() - width() / 2, suyo.top() + suyo.height() / 4);
    }
    show();
    raise();
    activateWindow();
    m_campo->setFocus(Qt::OtherFocusReason);
}

void PedirNombre::decir(const QString& queja) {
    m_queja = queja;
    // La ventana crece para que quepa: un aviso que se sale del cristal es
    // peor que no darlo.
    resize(kAncho, altoPara(!m_queja.isEmpty()));
    update();
}

void PedirNombre::intentarCrear() {
    const QString queria = nombre();
    const QString porQueNo = Acciones::porQueNoValeEseNombre(queria, m_dentroDe);
    if (!porQueNo.isEmpty()) {
        decir(porQueNo);
        return;
    }

    const QString ruta = Acciones::crearCarpetaNueva(m_dentroDe, queria);
    if (ruta.isEmpty()) {
        decir(F(Txt::carpeta_noSePudo).con(QStringLiteral("donde"), m_dentroDe));
        return;
    }
    hide();
    emit creada(ruta);
}

void PedirNombre::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Escape) {
        hide();
        emit cancelada();
        return;
    }
    QWidget::keyPressEvent(e);
}

void PedirNombre::resizeEvent(QResizeEvent* e) {
    m_campo->setGeometry(kTexto, kRelleno + kAltoDonde + 6,
                         width() - kTexto - kRelleno, kAltoCampo);
    QWidget::resizeEvent(e);
}

void PedirNombre::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    // El cristal.
    QPainterPath forma;
    forma.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), kRadio, kRadio);
    p.fillPath(forma, m_tema.solido);
    QColor borde = m_tema.filo;
    borde.setAlphaF(0.9f);
    p.setPen(QPen(borde, 1.0));
    p.setBrush(Qt::NoBrush);
    p.drawPath(forma);

    // La rodaja, a la izquierda y centrada: es la firma de Lemon y aquí es lo
    // único que dice de quién es esta ventana.
    p.drawPixmap(kRelleno, (height() - kRodaja) / 2,
                 Rodaja::pixmap(kRodaja, devicePixelRatioF()));

    const int ancho = width() - kTexto - kRelleno;

    // Dónde se va a crear. Va tenue y arriba: es contexto, no lo que se pide.
    p.setFont(Fuentes::interfaz(tipo::ruta));
    p.setPen(m_tema.textoTenue);
    const QFontMetrics fmChica = p.fontMetrics();
    p.drawText(QRect(kTexto, kRelleno, ancho, kAltoDonde),
               Qt::AlignLeading | Qt::AlignVCenter,
               fmChica.elidedText(
                   F(Txt::carpeta_donde).con(QStringLiteral("donde"), m_dentroDe),
                   Qt::ElideMiddle, ancho));

    // La raya de debajo de lo que se escribe, del verde de Lemon.
    const int yRaya = kRelleno + kAltoDonde + 6 + kAltoCampo + 3;
    p.setPen(QPen(m_queja.isEmpty() ? m_tema.brote : m_tema.peligro, 1.5));
    p.drawLine(kTexto, yRaya, width() - kRelleno, yRaya);

    // Y la queja, si la hay.
    if (!m_queja.isEmpty()) {
        p.setFont(Fuentes::interfaz(tipo::ruta));
        p.setPen(m_tema.peligro);
        p.drawText(QRect(kTexto, yRaya + 4, ancho, kAltoQueja),
                   Qt::AlignLeading | Qt::AlignVCenter, m_queja);
    }
}

}  // namespace lemon
