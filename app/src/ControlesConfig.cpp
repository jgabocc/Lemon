#include "ControlesConfig.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QTextDocument>
#include <QTextLayout>

#include "Fuentes.h"

namespace lemon {

namespace {

// El degradado del interruptor encendido, y el de la opción elegida del grupo.
QLinearGradient degradadoEncendido(const QRectF& r, const Tema& t) {
    QLinearGradient g(r.topLeft(), r.bottomRight());
    QColor a = t.cascara;
    a.setAlphaF(0.55f);
    QColor b = t.pulpa;
    b.setAlphaF(0.35f);
    g.setColorAt(0.0, a);
    g.setColorAt(1.0, b);
    return g;
}

QLinearGradient degradadoElegido(const QRectF& r, const Tema& t) {
    QLinearGradient g(r.topLeft(), r.bottomRight());
    g.setColorAt(0.0, t.brote);
    g.setColorAt(1.0, t.cascara);
    return g;
}

}  // namespace

// ── el interruptor ──────────────────────────────────────────────────────────

Interruptor::Interruptor(QWidget* padre) : QWidget(padre) {
    setFixedSize(medida::interruptorAncho, medida::interruptorAlto);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
}

QSize Interruptor::sizeHint() const {
    return {medida::interruptorAncho, medida::interruptorAlto};
}

void Interruptor::aplicarTema(const Tema& t) {
    m_tema = t;
    update();
}

void Interruptor::establecerPosicion(qreal v) {
    m_posicion = qBound(0.0, v, 1.0);
    update();
}

void Interruptor::establecer(bool encendido, bool avisando) {
    if (m_encendido == encendido) return;
    m_encendido = encendido;

    // Al cargar la configuración el interruptor todavía no se ve: no hay nada
    // que animar, porque nadie llegó a ver el estado anterior.
    const int ms = isVisible() ? movimiento::duracion(movimiento::interruptorMs) : 0;
    if (ms == 0) {
        establecerPosicion(m_encendido ? 1.0 : 0.0);
    } else {
        auto* anim = new QPropertyAnimation(this, "posicion", this);
        anim->setDuration(ms);
        anim->setStartValue(m_posicion);
        anim->setEndValue(m_encendido ? 1.0 : 0.0);
        anim->setEasingCurve(QEasingCurve::OutCubic);
        anim->start(QAbstractAnimation::DeleteWhenStopped);
    }

    if (avisando) emit cambiado(m_encendido);
}

void Interruptor::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    const qreal radio = medida::interruptorRadio;

    // El fondo pasa del hueco apagado al degradado encendido.
    if (m_posicion > 0.0) {
        p.setPen(Qt::NoPen);
        p.setBrush(m_tema.hover);
        p.drawRoundedRect(r, radio, radio);
        p.setOpacity(m_posicion);
        p.setBrush(degradadoEncendido(r, m_tema));
        p.drawRoundedRect(r, radio, radio);
        p.setOpacity(1.0);
        // Encendido no lleva borde: lo tapa el degradado.
        if (m_posicion < 1.0) {
            QColor borde = m_tema.membrana;
            borde.setAlphaF(borde.alphaF() * (1.0 - m_posicion));
            p.setPen(borde);
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(r, radio, radio);
        }
    } else {
        p.setPen(m_tema.membrana);
        p.setBrush(m_tema.hover);
        p.drawRoundedRect(r, radio, radio);
    }

    // La bola.
    const qreal izquierda = medida::interruptorMargen;
    const qreal derecha =
        medida::interruptorAncho - medida::interruptorMargen - medida::interruptorBola;
    const qreal x = izquierda + (derecha - izquierda) * m_posicion;
    const QRectF bola(x, medida::interruptorMargen, medida::interruptorBola,
                      medida::interruptorBola);

    if (m_posicion > 0.5) {
        // Encendida brilla: un resplandor suave alrededor.
        QColor halo = m_tema.pulpa;
        halo.setAlphaF(0.5f * static_cast<float>(m_posicion));
        p.setPen(Qt::NoPen);
        p.setBrush(halo);
        p.drawEllipse(bola.adjusted(-3, -3, 3, 3));
    }

    QColor color = m_tema.textoTenue;
    if (m_posicion > 0.0) {
        color = QColor::fromRgbF(
            m_tema.textoTenue.redF() + (m_tema.pulpa.redF() - m_tema.textoTenue.redF()) * m_posicion,
            m_tema.textoTenue.greenF()
                + (m_tema.pulpa.greenF() - m_tema.textoTenue.greenF()) * m_posicion,
            m_tema.textoTenue.blueF()
                + (m_tema.pulpa.blueF() - m_tema.textoTenue.blueF()) * m_posicion);
    }
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawEllipse(bola);

    if (hasFocus()) {
        p.setPen(QPen(m_tema.brote, 2));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(r.adjusted(-2, -2, 2, 2), radio + 2, radio + 2);
    }
}

void Interruptor::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton && rect().contains(e->pos()))
        establecer(!m_encendido);
}

void Interruptor::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Space || e->key() == Qt::Key_Return
        || e->key() == Qt::Key_Enter) {
        establecer(!m_encendido);
        return;
    }
    QWidget::keyPressEvent(e);
}

// ── el grupo de botones ─────────────────────────────────────────────────────

Segmentado::Segmentado(QWidget* padre) : QWidget(padre) {
    setCursor(Qt::PointingHandCursor);
    setMouseTracking(true);
    setFocusPolicy(Qt::TabFocus);
}

void Segmentado::establecerOpciones(const QList<QPair<QString, QString>>& opciones) {
    m_opciones = opciones;
    if (m_elegido.isEmpty() && !m_opciones.isEmpty()) m_elegido = m_opciones.first().second;
    updateGeometry();
    update();
}

void Segmentado::elegir(const QString& valor, bool avisando) {
    if (m_elegido == valor) return;
    m_elegido = valor;
    update();
    if (avisando) emit elegida(valor);
}

void Segmentado::aplicarTema(const Tema& t) {
    m_tema = t;
    update();
}

QList<int> Segmentado::anchos() const {
    const QFontMetrics fm(Fuentes::interfaz(tipo::segmentado));
    QList<int> lista;
    for (const auto& o : m_opciones)
        lista.append(fm.horizontalAdvance(o.first) + medida::segmentadoRellenoH * 2);
    return lista;
}

QSize Segmentado::sizeHint() const {
    int ancho = 2;  // los dos bordes
    for (const int a : anchos()) ancho += a;
    if (m_opciones.size() > 1) ancho += m_opciones.size() - 1;  // las separaciones
    const QFontMetrics fm(Fuentes::interfaz(tipo::segmentado));
    return {ancho, fm.height() + medida::segmentadoRellenoV * 2 + 2};
}

int Segmentado::cualEn(const QPoint& punto) const {
    int x = 1;
    const QList<int> lista = anchos();
    for (int i = 0; i < lista.size(); ++i) {
        const int siguiente = x + lista.at(i);
        if (punto.x() >= x && punto.x() < siguiente) return i;
        x = siguiente + 1;
    }
    return -1;
}

void Segmentado::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setFont(Fuentes::interfaz(tipo::segmentado));

    const QRectF marco = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    const qreal radio = medida::segmentadoRadio;

    QPainterPath recorte;
    recorte.addRoundedRect(marco, radio, radio);
    p.save();
    p.setClipPath(recorte);

    const QList<int> lista = anchos();
    int x = 1;
    for (int i = 0; i < lista.size(); ++i) {
        const QRectF celda(x, 1, lista.at(i), height() - 2);
        const bool elegida = m_opciones.at(i).second == m_elegido;

        if (elegida) {
            p.setPen(Qt::NoPen);
            p.setBrush(degradadoElegido(celda, m_tema));
            p.drawRect(celda);
            p.setPen(QColor(0x0D, 0x13, 0x0C));
            p.setFont(Fuentes::interfaz(tipo::segmentado, QFont::DemiBold));
        } else {
            if (i == m_bajoElRaton) {
                p.setPen(Qt::NoPen);
                p.setBrush(m_tema.hover);
                p.drawRect(celda);
                p.setPen(m_tema.texto);
            } else {
                p.setPen(m_tema.textoSuave);
            }
            p.setFont(Fuentes::interfaz(tipo::segmentado));
        }
        p.drawText(celda, Qt::AlignCenter, m_opciones.at(i).first);

        x += lista.at(i);
        if (i + 1 < lista.size()) {
            p.setPen(m_tema.membrana);
            p.drawLine(QPointF(x + 0.5, 1), QPointF(x + 0.5, height() - 1));
            x += 1;
        }
    }
    p.restore();

    p.setPen(m_tema.membrana);
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(marco, radio, radio);

    if (hasFocus()) {
        p.setPen(QPen(m_tema.brote, 2));
        p.drawRoundedRect(marco.adjusted(-2, -2, 2, 2), radio + 2, radio + 2);
    }
}

void Segmentado::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton) return;
    const int cual = cualEn(e->pos());
    if (cual >= 0 && cual < m_opciones.size()) elegir(m_opciones.at(cual).second);
}

void Segmentado::mouseMoveEvent(QMouseEvent* e) {
    const int cual = cualEn(e->pos());
    if (cual == m_bajoElRaton) return;
    m_bajoElRaton = cual;
    update();
}

void Segmentado::leaveEvent(QEvent*) {
    m_bajoElRaton = -1;
    update();
}

// ── la pastilla ─────────────────────────────────────────────────────────────

Pastilla::Pastilla(QWidget* padre) : QWidget(padre) {
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
}

void Pastilla::establecerSoloLectura(bool solo) {
    if (m_soloLectura == solo) return;
    m_soloLectura = solo;
    setCursor(solo ? Qt::ArrowCursor : Qt::PointingHandCursor);
    setFocusPolicy(solo ? Qt::NoFocus : Qt::TabFocus);
    m_encima = false;
    update();
}

void Pastilla::establecerTexto(const QString& texto) {
    if (m_texto == texto) return;
    m_texto = texto;
    updateGeometry();
    update();
}

void Pastilla::aplicarTema(const Tema& t) {
    m_tema = t;
    update();
}

QSize Pastilla::sizeHint() const {
    const QFontMetrics fm(Fuentes::datos(tipo::pastilla));
    return {fm.horizontalAdvance(m_texto) + medida::pastillaRellenoH * 2 + 2,
            fm.height() + medida::pastillaRellenoV * 2 + 2};
}

void Pastilla::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    p.setPen(m_encima ? m_tema.filo : m_tema.membrana);
    p.setBrush(m_encima ? m_tema.hover : QBrush(Qt::NoBrush));
    p.drawRoundedRect(r, medida::pastillaRadio, medida::pastillaRadio);

    p.setFont(Fuentes::datos(tipo::pastilla));
    p.setPen(m_encima ? m_tema.brote : m_tema.textoSuave);
    p.drawText(r, Qt::AlignCenter, m_texto);

    if (hasFocus()) {
        p.setPen(QPen(m_tema.brote, 2));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(r.adjusted(-2, -2, 2, 2), medida::pastillaRadio + 2,
                          medida::pastillaRadio + 2);
    }
}

void Pastilla::mouseReleaseEvent(QMouseEvent* e) {
    if (m_soloLectura) return;
    if (e->button() == Qt::LeftButton && rect().contains(e->pos())) emit pulsada();
}

void Pastilla::keyPressEvent(QKeyEvent* e) {
    if (!m_soloLectura
        && (e->key() == Qt::Key_Space || e->key() == Qt::Key_Return
            || e->key() == Qt::Key_Enter)) {
        emit pulsada();
        return;
    }
    QWidget::keyPressEvent(e);
}

void Pastilla::enterEvent(QEnterEvent*) {
    if (m_soloLectura) return;
    m_encima = true;
    update();
}

void Pastilla::leaveEvent(QEvent*) {
    m_encima = false;
    update();
}

// ── la fila ─────────────────────────────────────────────────────────────────

FilaAjuste::FilaAjuste(const QString& titulo, const QString& explicacion,
                       QWidget* control, QWidget* padre)
    : QWidget(padre), m_titulo(titulo), m_explicacion(explicacion), m_control(control) {
    if (m_control) m_control->setParent(this);
    // Ocupa todo el ancho, y su alto depende de ese ancho: una explicación
    // larga se parte en más líneas y la fila crece.
    QSizePolicy politica(QSizePolicy::Preferred, QSizePolicy::Minimum);
    politica.setHeightForWidth(true);
    setSizePolicy(politica);
}

void FilaAjuste::aplicarTema(const Tema& t) {
    m_tema = t;
    if (auto* i = qobject_cast<Interruptor*>(m_control)) i->aplicarTema(t);
    if (auto* s = qobject_cast<Segmentado*>(m_control)) s->aplicarTema(t);
    if (auto* b = qobject_cast<Pastilla*>(m_control)) b->aplicarTema(t);
    update();
}

int FilaAjuste::anchoDelTexto() const {
    int ancho = width() - medida::configLateral * 2;
    if (m_control) ancho -= m_control->sizeHint().width() + medida::configFilaHueco;
    return qMax(40, ancho);
}

int FilaAjuste::altoDeLaExplicacion(int ancho) const {
    if (m_explicacion.isEmpty()) return 0;

    // ── lo que lleva comillas se mide con la ancha ────────────────
    //
    // La explicación se **dibuja con dos fuentes**: lo que va entre comillas
    // sale en monoespaciada, que es más ancha. Midiendo con la de interfaz salían
    // menos líneas de las que luego se pintaban, y la fila se quedaba corta: el
    // final de la explicación de los comodines caía encima del ajuste siguiente.
    //
    // Se mide con la ancha, que es cota de arriba. Sobra un pelo cuando el texto
    // mezcla las dos, y eso no se nota; quedarse corto sí.
    const bool llevaComillas = m_explicacion.contains(QLatin1Char('`'));
    const QFont fuenteDeMedir = llevaComillas
                                    ? Fuentes::datos(tipo::ajusteDescripcion)
                                    : Fuentes::interfaz(tipo::ajusteDescripcion);
    // Interlineado 1.45, como en la maqueta.
    const QFontMetrics fm(fuenteDeMedir);
    const int interlinea = qRound(tipo::ajusteDescripcion * 1.45);
    const int lineas =
        qMax(1, (fm.horizontalAdvance(m_explicacion) + ancho - 1) / qMax(1, ancho));
    // Se mide de verdad, que el cálculo de arriba solo sirve de estimación.
    QTextLayout capa(m_explicacion, fuenteDeMedir);
    capa.beginLayout();
    int cuantas = 0;
    while (true) {
        QTextLine linea = capa.createLine();
        if (!linea.isValid()) break;
        linea.setLineWidth(ancho);
        ++cuantas;
    }
    capa.endLayout();
    return qMax(cuantas, lineas > 0 ? cuantas : 1) * interlinea + 2;
}

int FilaAjuste::heightForWidth(int ancho) const {
    int anchoTexto = ancho - medida::configLateral * 2;
    if (m_control) anchoTexto -= m_control->sizeHint().width() + medida::configFilaHueco;
    anchoTexto = qMax(40, anchoTexto);

    const QFontMetrics fmTitulo(Fuentes::interfaz(tipo::ajusteTitulo, QFont::Medium));
    int alto = fmTitulo.height() + altoDeLaExplicacion(anchoTexto);
    if (m_control) alto = qMax(alto, m_control->sizeHint().height());
    return alto + medida::configFilaVertical * 2;
}

QSize FilaAjuste::sizeHint() const {
    return {medida::panelAncho, heightForWidth(medida::panelAncho)};
}

void FilaAjuste::resizeEvent(QResizeEvent*) {
    if (!m_control) return;
    const QSize s = m_control->sizeHint();
    m_control->setGeometry(width() - medida::configLateral - s.width(),
                           (height() - s.height()) / 2, s.width(), s.height());
}

void FilaAjuste::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    if (m_conLinea) {
        p.setPen(m_tema.membrana);
        p.drawLine(QPointF(medida::configLateral, 0.5),
                   QPointF(width() - medida::configLateral, 0.5));
    }

    const int ancho = anchoDelTexto();
    int y = medida::configFilaVertical;

    p.setFont(Fuentes::interfaz(tipo::ajusteTitulo, QFont::Medium));
    const QFontMetrics fmTitulo = p.fontMetrics();
    p.setPen(m_tema.texto);
    p.drawText(QRect(medida::configLateral, y, ancho, fmTitulo.height()),
               Qt::AlignLeading | Qt::AlignVCenter,
               fmTitulo.elidedText(m_titulo, Qt::ElideRight, ancho));
    y += fmTitulo.height();

    if (m_explicacion.isEmpty()) return;

    // La explicación se parte sola, y los trozos entre acentos van en amarillo:
    // ahí es donde se enseña lo que hay que escribir de verdad.
    QTextLayout capa(m_explicacion, Fuentes::interfaz(tipo::ajusteDescripcion));
    QList<QTextLayout::FormatRange> formatos;
    int desde = 0;
    while (true) {
        const int abre = m_explicacion.indexOf(QLatin1Char('`'), desde);
        if (abre < 0) break;
        const int cierra = m_explicacion.indexOf(QLatin1Char('`'), abre + 1);
        if (cierra < 0) break;
        QTextLayout::FormatRange f;
        f.start = abre;
        f.length = cierra - abre + 1;
        f.format.setForeground(m_tema.pulpa);
        f.format.setFont(Fuentes::datos(tipo::ajusteDescripcion - 0.5));
        formatos.append(f);
        desde = cierra + 1;
    }
    capa.setFormats(formatos);

    const int interlinea = qRound(tipo::ajusteDescripcion * 1.45);
    capa.beginLayout();
    qreal alturaY = y + 2;
    while (true) {
        QTextLine linea = capa.createLine();
        if (!linea.isValid()) break;
        linea.setLineWidth(ancho);
        linea.setPosition(QPointF(medida::configLateral, alturaY));
        alturaY += interlinea;
    }
    capa.endLayout();

    p.setPen(m_tema.textoTenue);
    capa.draw(&p, QPointF(0, 0));
}

// ── el título de grupo ──────────────────────────────────────────────────────

TituloGrupo::TituloGrupo(const QString& texto, QWidget* padre)
    : QWidget(padre), m_texto(texto.toUpper()) {
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

void TituloGrupo::aplicarTema(const Tema& t) {
    m_tema = t;
    update();
}

QSize TituloGrupo::sizeHint() const {
    const QFontMetrics fm(Fuentes::datos(tipo::etiquetaGrupo));
    return {medida::panelAncho,
            fm.height() + medida::configGrupoArriba + medida::configGrupoAbajo};
}

void TituloGrupo::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::TextAntialiasing);

    QFont f = Fuentes::datos(tipo::etiquetaGrupo);
    f.setLetterSpacing(QFont::PercentageSpacing,
                       100.0 + tipo::etiquetaGrupoEspaciado * 100.0);
    p.setFont(f);
    p.setPen(m_tema.cascara);
    p.drawText(QRect(medida::configLateral, medida::configGrupoArriba,
                     width() - medida::configLateral * 2,
                     height() - medida::configGrupoArriba - medida::configGrupoAbajo),
               Qt::AlignLeading | Qt::AlignVCenter, m_texto);
}

QString hojaDeBoton(const Tema& tema, bool principal, bool peligro) {
    if (principal)
        return QStringLiteral(R"(
QPushButton { background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 %1, stop:1 %2);
  color: %3; border: none; border-radius: 8px; padding: 7px 12px;
  font-weight: 600; }
QPushButton:hover { background: %1; }
)")
            .arg(tema.brote.name(), tema.cascara.name(), tema.solido.name());

    const QString color = peligro ? tema.peligro.name() : tema.textoSuave.name();
    const QString borde = peligro
                              ? QStringLiteral("rgba(226,96,63,0.25)")
                              : tema.membrana.name(QColor::HexArgb);
    const QString encima = peligro ? QStringLiteral("rgba(226,96,63,0.12)")
                                   : tema.hover.name(QColor::HexArgb);
    return QStringLiteral(R"(
QPushButton { background: transparent; color: %1; border: 1px solid %2;
  border-radius: 8px; padding: 7px 12px; }
QPushButton:hover { background: %3; color: %4; }
)")
        .arg(color, borde, encima, peligro ? tema.peligro.name() : tema.texto.name());
}

}  // namespace lemon
