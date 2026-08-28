#include "PiezasComandos.h"

#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QTextLayout>

#include "Fuentes.h"
#include "lemon/Textos.h"

namespace lemon {

namespace {

int interlinea() { return qRound(tipo::terminal * tipo::terminalInterlinea); }

// Donde empieza el texto del comando: despues del prompt y su hueco.
int sangriaDelComando() {
    const QFontMetrics fm(Fuentes::datos(tipo::terminal));
    return medida::terminalLateral
           + fm.horizontalAdvance(QStringLiteral("❯")) + medida::terminalHueco;
}

// Y donde empieza lo que contesto.
int sangriaDeLaSalida() {
    return medida::terminalLateral + medida::terminalSangria;
}

}  // namespace

// ── colorear ────────────────────────────────────────────────────────────────

QList<TrozoColoreado> colorearComando(const QString& texto) {
    QList<TrozoColoreado> trozos;
    if (texto.isEmpty()) return trozos;

    // Los verbos con los que PowerShell nombra sus comandos. No están todos, y
    // no hace falta: con estos se reconoce casi todo lo que alguien escribe.
    static const QRegularExpression verbos(QStringLiteral(
        R"(\b(Get|Set|New|Remove|Add|Clear|Copy|Move|Rename|Test|Start|Stop|Restart|)"
        R"(Wait|Where|Select|Sort|Measure|ForEach|Invoke|Import|Export|Out|Write|)"
        R"(Read|Format|Convert|ConvertTo|ConvertFrom|Join|Split|Enable|Disable|)"
        R"(Install|Uninstall|Update|Find|Push|Pop|Resolve|Show)-[A-Za-z]+)"));

    auto it = verbos.globalMatch(texto);
    while (it.hasNext()) {
        const auto m = it.next();
        trozos.append({static_cast<int>(m.capturedStart()),
                       static_cast<int>(m.capturedLength()), true, false});
    }

    // Las opciones (-Recurse) y las variables ($ruta).
    static const QRegularExpression detalles(
        QStringLiteral(R"((?:(?<=^)|(?<=\s))-[A-Za-z][\w-]*|\$[A-Za-z_]\w*)"));
    auto it2 = detalles.globalMatch(texto);
    while (it2.hasNext()) {
        const auto m = it2.next();
        trozos.append({static_cast<int>(m.capturedStart()),
                       static_cast<int>(m.capturedLength()), false, true});
    }

    std::sort(trozos.begin(), trozos.end(),
              [](const TrozoColoreado& a, const TrozoColoreado& b) {
                  return a.desde < b.desde;
              });
    return trozos;
}

// ── la barra de progreso ────────────────────────────────────────────────────

BarraDeProgreso::BarraDeProgreso(QWidget* padre) : QWidget(padre) {
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

void BarraDeProgreso::aplicarTema(const Tema& t) {
    m_tema = t;
    update();
}

void BarraDeProgreso::establecer(const Barra& barra, int nivel) {
    m_barra = barra;
    m_nivel = qMax(0, nivel);
    updateGeometry();
    update();
}

QSize BarraDeProgreso::sizeHint() const {
    const QFontMetrics grande(Fuentes::interfaz(tipo::terminal));
    const QFontMetrics chica(Fuentes::datos(tipo::terminalDetalle));
    return {medida::panelAncho,
            grande.height() + medida::progresoAlto + chica.height() + 8};
}

void BarraDeProgreso::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    const int x = sangriaDeLaSalida() + m_nivel * medida::progresoSangria;
    const int ancho = qMax(40, width() - x - medida::terminalLateral);
    int y = 2;

    // Qué se está haciendo.
    p.setFont(Fuentes::interfaz(tipo::terminal));
    p.setPen(m_tema.texto);
    const QFontMetrics fm = p.fontMetrics();
    p.drawText(QRect(x, y, ancho, fm.height()), Qt::AlignLeading | Qt::AlignVCenter,
               fm.elidedText(m_barra.actividad, Qt::ElideRight, ancho));
    y += fm.height() + 3;

    // La barra. Sin porcentaje conocido se pinta el carril solo: mentir con
    // una barra a medias es peor que no enseñar ninguna.
    const QRectF carril(x, y, ancho, medida::progresoAlto);
    p.setPen(Qt::NoPen);
    p.setBrush(m_tema.membrana);
    p.drawRoundedRect(carril, medida::progresoRadio, medida::progresoRadio);

    if (m_barra.porcentaje >= 0) {
        const qreal cuanto = qBound(0.0, m_barra.porcentaje / 100.0, 1.0);
        if (cuanto > 0.0) {
            QRectF lleno = carril;
            lleno.setWidth(qMax<qreal>(medida::progresoAlto, carril.width() * cuanto));
            QLinearGradient g(lleno.topLeft(), lleno.topRight());
            g.setColorAt(0.0, m_tema.ps);
            g.setColorAt(1.0, m_tema.brote);
            p.setBrush(g);
            p.drawRoundedRect(lleno, medida::progresoRadio, medida::progresoRadio);
        }
    }
    y += medida::progresoAlto + 3;

    // El detalle: el estado que da el comando, el porcentaje y lo que falta.
    QStringList partes;
    if (!m_barra.estado.isEmpty()) partes.append(m_barra.estado);
    if (m_barra.porcentaje >= 0 && !m_barra.estado.contains(QLatin1Char('%')))
        partes.append(QStringLiteral("%1 %").arg(m_barra.porcentaje));
    if (m_barra.segundos > 0) {
        const int m = m_barra.segundos / 60;
        const int s = m_barra.segundos % 60;
        partes.append(m > 0 ? QStringLiteral("quedan %1 min %2 s").arg(m).arg(s)
                            : QStringLiteral("queda %1 s").arg(s));
    }

    p.setFont(Fuentes::datos(tipo::terminalDetalle));
    p.setPen(m_tema.textoTenue);
    const QFontMetrics fmChica = p.fontMetrics();
    p.drawText(QRect(x, y, ancho, fmChica.height()), Qt::AlignLeading | Qt::AlignVCenter,
               fmChica.elidedText(partes.join(QStringLiteral(" · ")), Qt::ElideRight,
                                  ancho));
}

// ── el bloque de un comando ─────────────────────────────────────────────────

BloqueComando::BloqueComando(qint64 id, const QString& comando, QWidget* padre)
    : QWidget(padre), m_id(id), m_comando(comando) {
    QSizePolicy politica(QSizePolicy::Preferred, QSizePolicy::Minimum);
    politica.setHeightForWidth(true);
    setSizePolicy(politica);
}

void BloqueComando::aplicarTema(const Tema& t) {
    m_tema = t;
    for (BarraDeProgreso* b : m_barras) b->aplicarTema(t);
    update();
}

QColor BloqueComando::colorDe(Corriente f) const {
    switch (f) {
        case Corriente::Error:       return m_tema.peligro;
        case Corriente::Aviso:       return m_tema.pulpa;
        case Corriente::Detalle:
        case Corriente::Depuracion:  return m_tema.textoTenue;
        case Corriente::Informacion: return m_tema.textoSuave;
        case Corriente::Salida:
        case Corriente::Reescrito:   return m_tema.textoSuave;
    }
    return m_tema.textoSuave;
}

void BloqueComando::anadirLinea(Corriente flujo, const QString& texto) {
    // Los saltos de línea de Windows se normalizan: si no, cada uno dejaría
    // una línea en blanco de más.
    QString limpio = texto;
    limpio.replace(QLatin1String("\r\n"), QLatin1String("\n"));

    const QStringList trozos = limpio.split(QLatin1Char('\n'));
    for (const QString& t : trozos) {
        if (flujo == Corriente::Reescrito) {
            // Un programa reescribiendo encima de su línea anterior: se
            // sustituye, no se acumula. Si no, una descarga dejaría miles de
            // líneas casi iguales.
            if (m_ultimaEsReescrita && !m_lineas.isEmpty()) {
                // La que se va deja de contar y la que llega empieza a contar.
                if (m_utilMedido > 0)
                    m_altoMedido -= altoDeUnaLinea(m_lineas.last().texto, m_utilMedido);
                m_lineas.last() = {flujo, t};
            } else {
                m_lineas.append({flujo, t});
            }
            m_ultimaEsReescrita = true;
        } else {
            m_lineas.append({flujo, t});
            m_ultimaEsReescrita = false;
        }
        // Se mide aqui, una vez, en vez de remedirlo todo cada vez.
        if (m_utilMedido > 0) m_altoMedido += altoDeUnaLinea(t, m_utilMedido);
    }
    updateGeometry();
    update();
}

void BloqueComando::actualizarProgreso(const Barra& barra, bool fin) {
    BarraDeProgreso* cual = nullptr;
    for (BarraDeProgreso* b : m_barras)
        if (b->barra().id == barra.id) {
            cual = b;
            break;
        }

    if (fin) {
        // La barra desaparece en cuanto lo que contaba termina.
        if (!cual) return;
        m_barras.removeAll(cual);
        cual->deleteLater();
        updateGeometry();
        recolocar();
        update();
        return;
    }

    if (!cual) {
        cual = new BarraDeProgreso(this);
        cual->aplicarTema(m_tema);
        m_barras.append(cual);
    }

    // Cuánto se aparta: una barra que cuelga de otra va más adentro.
    int nivel = 0;
    int padre = barra.padre;
    for (int guarda = 0; guarda < 8 && padre >= 0; ++guarda) {
        ++nivel;
        int siguiente = -1;
        for (BarraDeProgreso* b : m_barras)
            if (b->barra().id == padre) siguiente = b->barra().padre;
        padre = siguiente;
    }

    cual->establecer(barra, nivel);
    cual->show();
    updateGeometry();
    recolocar();
    update();
}

void BloqueComando::acabar(int codigo, qint64 ms, bool cancelado) {
    m_acabado = true;
    m_codigo = codigo;
    m_ms = ms;
    m_cancelado = cancelado;

    // Al terminar no queda ninguna barra viva.
    for (BarraDeProgreso* b : m_barras) b->deleteLater();
    m_barras.clear();

    updateGeometry();
    update();
}

// Cuanto ocupa de alto una linea suelta, contando que puede dar la vuelta.
int BloqueComando::altoDeUnaLinea(const QString& texto, int util) {
    static const QFontMetrics fm(Fuentes::datos(tipo::terminal));
    return qMax(1, (fm.horizontalAdvance(texto) + util - 1) / util) * interlinea();
}

int BloqueComando::anchoUtil(int ancho) {
    return qMax(40, ancho - medida::terminalSangria - medida::terminalLateral);
}

// El alto de todo el texto, y se guarda.
//
// Medir un texto no es gratis, y esto se preguntaba una vez por cada linea que
// llegaba: al recibir la linea mil se remedian las mil. Dos mil lineas de un
// `Get-ChildItem -Recurse` costaban dos minutos y medio, y lo que se veia era
// la sesion atascada. Ahora cada linea se mide una sola vez, cuando llega, y
// solo se vuelve a medir todo si cambia el ancho.
int BloqueComando::altoDelTexto(int ancho) const {
    const int util = anchoUtil(ancho);
    if (util == m_utilMedido) return m_altoMedido;

    int alto = 0;
    // El comando, que puede ocupar varias lineas.
    const QStringList delComando = m_comando.split(QLatin1Char(0x0a));
    for (const QString& l : delComando) alto += altoDeUnaLinea(l, util);

    for (const Linea& l : m_lineas) alto += altoDeUnaLinea(l.texto, util);

    m_utilMedido = util;
    m_altoMedido = alto;
    return alto;
}

QString BloqueComando::textoPlano() const {
    QStringList lineas;
    lineas.append(QLatin1String("> ") + m_comando);
    for (const Linea& l : m_lineas) lineas.append(l.texto);
    return lineas.join(QLatin1Char(0x0a));
}

int BloqueComando::heightForWidth(int ancho) const {
    int alto = altoDelTexto(ancho) + 4;
    for (BarraDeProgreso* b : m_barras) alto += b->sizeHint().height();
    if (m_acabado) {
        const QFontMetrics fm(Fuentes::datos(tipo::terminalDetalle));
        alto += fm.height() + 4;
    }
    return alto;
}

QSize BloqueComando::sizeHint() const {
    return {medida::panelAncho, heightForWidth(medida::panelAncho)};
}

void BloqueComando::resizeEvent(QResizeEvent*) { recolocar(); }

void BloqueComando::recolocar() {
    int y = altoDelTexto(width()) + 4;
    for (BarraDeProgreso* b : m_barras) {
        const int alto = b->sizeHint().height();
        b->setGeometry(0, y, width(), alto);
        y += alto;
    }
}

void BloqueComando::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setFont(Fuentes::datos(tipo::terminal));

    const int utilComando =
        qMax(40, width() - sangriaDelComando() - medida::terminalLateral);
    const int utilSalida =
        qMax(40, width() - sangriaDeLaSalida() - medida::terminalLateral);
    int y = 0;

    // El comando pedido, con su ❯ delante y coloreado.
    const QList<TrozoColoreado> trozos = colorearComando(m_comando);
    const QStringList delComando = m_comando.split(QLatin1Char('\n'));

    int desplazado = 0;
    for (int i = 0; i < delComando.size(); ++i) {
        const QString& linea = delComando.at(i);

        if (i == 0) {
            p.setPen(m_tema.ps);
            p.drawText(QRect(medida::terminalLateral, y,
                             sangriaDelComando() - medida::terminalLateral, interlinea()),
                       Qt::AlignLeading | Qt::AlignVCenter, QStringLiteral("❯"));
        }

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
        qreal altura = y;
        while (true) {
            QTextLine l = capa.createLine();
            if (!l.isValid()) break;
            l.setLineWidth(utilComando);
            l.setPosition(QPointF(sangriaDelComando(), altura));
            altura += interlinea();
        }
        capa.endLayout();

        p.setPen(m_tema.texto);
        capa.draw(&p, QPointF(0, 0));

        y = qRound(altura);
        desplazado += linea.size() + 1;
    }

    // Y lo que contestó.
    for (const Linea& l : m_lineas) {
        p.setPen(colorDe(l.flujo));
        QTextLayout capa(l.texto, Fuentes::datos(tipo::terminal));
        capa.beginLayout();
        qreal altura = y;
        while (true) {
            QTextLine linea = capa.createLine();
            if (!linea.isValid()) break;
            linea.setLineWidth(utilSalida);
            linea.setPosition(QPointF(sangriaDeLaSalida(), altura));
            altura += interlinea();
        }
        capa.endLayout();
        capa.draw(&p, QPointF(0, 0));
        y = qRound(altura);
    }

    if (!m_acabado) return;

    // Cuánto tardó y cómo acabó.
    y += 4;
    for (BarraDeProgreso* b : m_barras) y += b->sizeHint().height();

    p.setFont(Fuentes::datos(tipo::terminalDetalle));
    const QFontMetrics fmChica = p.fontMetrics();

    QString remate;
    if (m_cancelado) {
        p.setPen(m_tema.pulpa);
        remate = T(Txt::sesion_cortado);
    } else if (m_codigo == 0) {
        p.setPen(m_tema.brote);
        remate = T(Txt::sesion_terminado);
    } else {
        p.setPen(m_tema.peligro);
        remate = F(Txt::sesion_acabaMal).con(QStringLiteral("codigo"), m_codigo);
    }
    const int anchoRemate = fmChica.horizontalAdvance(remate);
    p.drawText(QRect(sangriaDeLaSalida(), y, anchoRemate, fmChica.height()),
               Qt::AlignLeading | Qt::AlignVCenter, remate);

    p.setPen(m_tema.textoTenue);
    p.drawText(QRect(sangriaDeLaSalida() + anchoRemate, y,
                     qMax(10, utilSalida - anchoRemate), fmChica.height()),
               Qt::AlignLeading | Qt::AlignVCenter,
               QStringLiteral(" · %1 ms").arg(m_ms));
}

}  // namespace lemon
