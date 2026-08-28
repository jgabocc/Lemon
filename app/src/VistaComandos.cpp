#include "VistaComandos.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QScrollBar>
#include <QTextLayout>
#include <QVBoxLayout>

#include "Fuentes.h"
#include "lemon/Textos.h"
#include "PiezasComandos.h"

namespace lemon {

namespace {

int interlinea() { return qRound(tipo::terminal * tipo::terminalInterlinea); }

}  // namespace

VistaComandos::VistaComandos(QWidget* padre) : QWidget(padre) {
    m_area = new QScrollArea(this);
    m_area->setFrameShape(QFrame::NoFrame);
    m_area->setWidgetResizable(true);
    m_area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_area->setAutoFillBackground(false);
    m_area->viewport()->setAutoFillBackground(false);

    m_cuerpo = new QWidget;
    m_cuerpo->setAutoFillBackground(false);
    m_columna = new QVBoxLayout(m_cuerpo);
    m_columna->setContentsMargins(0, medida::terminalArriba, 0, medida::terminalArriba);
    m_columna->setSpacing(medida::terminalEntreBloques);
    m_columna->addStretch(1);

    m_area->setWidget(m_cuerpo);
    m_area->hide();
}

void VistaComandos::establecerPrefijo(const QString& prefijo) {
    // Sin los dos puntos: la chapa no es lo que se teclea, es de qué va esto.
    QString limpio = prefijo.trimmed();
    if (limpio.endsWith(QLatin1Char(':'))) limpio.chop(1);
    if (limpio.isEmpty()) return;
    m_prefijo = limpio;
    update();
}

void VistaComandos::aplicarTema(const Tema& tema) {
    m_tema = tema;
    for (BloqueComando* b : m_bloques) b->aplicarTema(tema);

    m_area->verticalScrollBar()->setStyleSheet(
        QStringLiteral("QScrollBar:vertical{background:transparent;width:%1px;margin:0}"
                       "QScrollBar::handle:vertical{background:%2;border-radius:%3px;"
                       "min-height:24px;margin:3px}"
                       "QScrollBar::add-line,QScrollBar::sub-line{height:0}"
                       "QScrollBar::add-page,QScrollBar::sub-page{background:transparent}")
            .arg(medida::configBarraAncho)
            .arg(tema.membrana.name(QColor::HexArgb))
            .arg(medida::configBarraAncho / 2));
    update();
}

// ── las dos caras ───────────────────────────────────────────────────────────

void VistaComandos::mostrarVistaPrevia(const QString& comando) {
    m_vistaPrevia = comando;
    m_enSesion = false;
    m_area->hide();
    update();
}

void VistaComandos::mostrarSesion() {
    m_enSesion = true;
    m_area->show();
    alFondo();
    update();
}

QString VistaComandos::textoPlano() const {
    QStringList trozos;
    for (const BloqueComando* b : m_bloques) trozos.append(b->textoPlano());
    return trozos.join(QString(2, QLatin1Char(0x0a)));
}

void VistaComandos::limpiar() {
    for (BloqueComando* b : m_bloques) {
        m_columna->removeWidget(b);
        b->deleteLater();
    }
    m_bloques.clear();
    update();
}

BloqueComando* VistaComandos::bloqueDe(qint64 id) const {
    for (BloqueComando* b : m_bloques)
        if (b->id() == id) return b;
    return nullptr;
}

void VistaComandos::empezarComando(qint64 id, const QString& comando) {
    auto* bloque = new BloqueComando(id, comando, m_cuerpo);
    bloque->aplicarTema(m_tema);
    // Antes del hueco elástico del final, para que todo quede pegado arriba.
    m_columna->insertWidget(m_columna->count() - 1, bloque);
    m_bloques.append(bloque);
    mostrarSesion();
}

void VistaComandos::anadirLinea(qint64 id, Corriente flujo, const QString& texto) {
    if (BloqueComando* b = bloqueDe(id)) {
        b->anadirLinea(flujo, texto);
        alFondo();
    }
}

void VistaComandos::actualizarProgreso(qint64 id, const Barra& barra, bool fin) {
    if (BloqueComando* b = bloqueDe(id)) {
        b->actualizarProgreso(barra, fin);
        alFondo();
    }
}

void VistaComandos::acabarComando(qint64 id, int codigo, qint64 ms, bool cancelado) {
    if (BloqueComando* b = bloqueDe(id)) {
        b->acabar(codigo, ms, cancelado);
        alFondo();
    }
}

void VistaComandos::alFondo() {
    // Lo último que llega es lo que interesa ver.
    m_cuerpo->adjustSize();
    QScrollBar* barra = m_area->verticalScrollBar();
    barra->setValue(barra->maximum());
}

// ── pintura ─────────────────────────────────────────────────────────────────

void VistaComandos::resizeEvent(QResizeEvent*) {
    m_area->setGeometry(0, 0, width(), height());
    m_cuerpo->setFixedWidth(qMax(100, width() - medida::configBarraAncho));
}

void VistaComandos::mouseReleaseEvent(QMouseEvent* e) {
    if (m_enSesion) return;
    if (e->button() == Qt::LeftButton && m_areaDelBoton.contains(e->pos()))
        emit ejecutarPedido();
}

void VistaComandos::paintEvent(QPaintEvent*) {
    if (m_enSesion) {
        if (!m_bloques.isEmpty()) return;

        // Sesión abierta y todavía sin nada: se dice qué se puede hacer.
        QPainter p(this);
        p.setRenderHint(QPainter::TextAntialiasing);
        p.setFont(Fuentes::interfaz(tipo::terminal));
        p.setPen(m_tema.textoTenue);
        p.drawText(QRect(medida::terminalLateral, medida::terminalLateral,
                         qMax(40, width() - medida::terminalLateral * 2),
                         height() - medida::terminalLateral * 2),
                   Qt::AlignLeading | Qt::AlignTop | Qt::TextWordWrap,
                   QStringLiteral("Sesión de comandos abierta. Escribe abajo y pulsa "
                                  "Enter.\nShift+Enter para varias líneas · Esc cierra "
                                  "la sesión y vuelve a la búsqueda."));
        return;
    }

    // ── la vista previa ─────────────────────────────────────────────────
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    int y = medida::terminalArriba;
    const int x = medida::terminalLateral;
    const int ancho = qMax(60, width() - medida::terminalLateral * 2);

    // La etiqueta y el botón de ejecutar.
    QFont deEtiqueta = Fuentes::datos(tipo::etiquetaPs);
    deEtiqueta.setLetterSpacing(QFont::PercentageSpacing,
                                100.0 + tipo::etiquetaPsEspaciado * 100.0);
    p.setFont(deEtiqueta);
    const QFontMetrics fmEtiqueta = p.fontMetrics();
    const QString etiqueta = m_prefijo;
    const QRect marcoEtiqueta(x, y, fmEtiqueta.horizontalAdvance(etiqueta) + 14,
                              fmEtiqueta.height() + 6);

    QColor fondoEtiqueta = m_tema.ps;
    fondoEtiqueta.setAlphaF(0.10f);
    QColor bordeEtiqueta = m_tema.ps;
    bordeEtiqueta.setAlphaF(0.35f);
    p.setPen(bordeEtiqueta);
    p.setBrush(fondoEtiqueta);
    p.drawRoundedRect(QRectF(marcoEtiqueta).adjusted(0.5, 0.5, -0.5, -0.5), 5, 5);
    p.setPen(m_tema.ps);
    p.drawText(marcoEtiqueta, Qt::AlignCenter, etiqueta);

    p.setFont(Fuentes::interfaz(tipo::terminal, QFont::DemiBold));
    const QFontMetrics fmBoton = p.fontMetrics();
    // Del catalogo: escrito aqui, el Lemon en ingles ensenaba «Ejecutar».
    const QString textoBoton = T(Txt::comandos_ejecutar);
    m_areaDelBoton = QRect(x + ancho - fmBoton.horizontalAdvance(textoBoton) - 24,
                           y - 1, fmBoton.horizontalAdvance(textoBoton) + 24,
                           fmBoton.height() + 12);

    QLinearGradient degradado(m_areaDelBoton.topLeft(), m_areaDelBoton.bottomRight());
    degradado.setColorAt(0.0, QColor(0x7F, 0xC0, 0xFF));
    degradado.setColorAt(1.0, m_tema.ps);
    p.setPen(Qt::NoPen);
    p.setBrush(degradado);
    p.drawRoundedRect(m_areaDelBoton, 8, 8);
    p.setPen(QColor(0x06, 0x13, 0x1F));
    p.drawText(m_areaDelBoton, Qt::AlignCenter, textoBoton);

    y += qMax(marcoEtiqueta.height(), m_areaDelBoton.height()) + 9;

    // El comando, numerado por líneas.
    const QStringList lineas = m_vistaPrevia.split(QLatin1Char('\n'));
    const int altoCaja = lineas.size() * (interlinea() + medida::codigoRellenoV * 2 - 4)
                         + 2;

    const QRectF caja(x, y, ancho, altoCaja);
    QColor fondo(6, 14, 22, 115);
    if (!m_tema.esOscuro) fondo = QColor(20, 40, 70, 13);
    p.setPen(m_tema.membrana);
    p.setBrush(fondo);
    p.drawRoundedRect(caja.adjusted(0.5, 0.5, -0.5, -0.5), medida::codigoRadio,
                      medida::codigoRadio);

    QPainterPath recorte;
    recorte.addRoundedRect(caja, medida::codigoRadio, medida::codigoRadio);
    p.save();
    p.setClipPath(recorte);

    const QList<TrozoColoreado> trozos = colorearComando(m_vistaPrevia);
    int desplazado = 0;
    qreal altura = y + 1;
    const int altoFila = interlinea() + medida::codigoRellenoV * 2 - 4;

    for (int i = 0; i < lineas.size(); ++i) {
        const QString& linea = lineas.at(i);

        if (i > 0) {
            QColor raya = m_tema.texto;
            raya.setAlphaF(0.04f);
            p.setPen(raya);
            p.drawLine(QPointF(caja.left(), altura), QPointF(caja.right(), altura));
        }

        p.setFont(Fuentes::datos(tipo::terminalDetalle));
        p.setPen(m_tema.textoTenue);
        p.drawText(QRect(x + medida::codigoRellenoH, qRound(altura),
                         medida::codigoNumeroAncho, altoFila),
                   Qt::AlignTrailing | Qt::AlignVCenter, QString::number(i + 1));

        const int textoX = x + medida::codigoRellenoH + medida::codigoNumeroAncho + 10;
        const int textoAncho = qMax(20, ancho - (textoX - x) - medida::codigoRellenoH);

        QTextLayout capa(linea, Fuentes::datos(tipo::terminal));
        QList<QTextLayout::FormatRange> formatos;
        for (const TrozoColoreado& t : trozos) {
            const int desde = t.desde - desplazado;
            if (desde < 0 || desde >= linea.size()) continue;
            QTextLayout::FormatRange f;
            f.start = desde;
            f.length = qMin(t.largo, linea.size() - desde);
            f.format.setForeground(t.esVerbo ? m_tema.ps : m_tema.pulpa);
            if (t.esVerbo) f.format.setFontWeight(QFont::Medium);
            formatos.append(f);
        }
        capa.setFormats(formatos);

        capa.beginLayout();
        QTextLine l = capa.createLine();
        if (l.isValid()) {
            l.setLineWidth(textoAncho);
            l.setPosition(QPointF(textoX, altura + medida::codigoRellenoV - 2));
        }
        capa.endLayout();

        p.setPen(m_tema.texto);
        capa.draw(&p, QPointF(0, 0));

        altura += altoFila;
        desplazado += linea.size() + 1;
    }
    p.restore();

    y += altoCaja + 12;

    // Y qué va a pasar al pulsar Enter.
    p.setFont(Fuentes::interfaz(tipo::terminal));
    p.setPen(m_tema.textoTenue);
    p.drawText(QRect(x, y, ancho, qMax(20, height() - y - 8)),
               Qt::AlignLeading | Qt::AlignTop | Qt::TextWordWrap,
               // **Del catálogo, no escrito aquí.** Esta frase estaba puesta a
               // mano en español, así que el Lemon en inglés la enseñaba en
               // español. Lo cazó una captura de la ayuda.
               T(Txt::comandos_conEnterSeAbre));
}

}  // namespace lemon
