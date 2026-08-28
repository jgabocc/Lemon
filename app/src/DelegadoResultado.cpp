#include "DelegadoResultado.h"

#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>

#include "Fuentes.h"
#include "ModeloResultados.h"
#include "ProveedorIconos.h"
#include "lemon/Textos.h"

namespace lemon {

namespace {

// Medidas de la fila, de la sección 1.3.
constexpr int kAltoFila = medida::filaAlto;
constexpr int kAltoCabecera = 26;
constexpr int kMargenLateral = medida::filaMargenLateral;
constexpr int kRadioFila = medida::filaRadio;
constexpr int kLadoIcono = medida::filaIcono;
constexpr int kRadioIcono = medida::filaIconoRadio;
constexpr int kSangriaTexto = 14;
constexpr int kHueco = 10;

QPainterPath redondeado(const QRectF& r, qreal radio) {
    QPainterPath c;
    c.addRoundedRect(r, radio, radio);
    return c;
}

// Recorta un texto con puntos suspensivos si no cabe.
QString recortar(const QFontMetrics& fm, const QString& texto, int ancho) {
    return fm.elidedText(texto, Qt::ElideRight, ancho);
}

}  // namespace

DelegadoResultado::DelegadoResultado(ProveedorIconos* iconos, QObject* padre)
    : QStyledItemDelegate(padre), m_iconos(iconos) {}

QSize DelegadoResultado::sizeHint(const QStyleOptionViewItem& opcion,
                                  const QModelIndex& indice) const {
    const auto* modelo = qobject_cast<const ModeloResultados*>(indice.model());
    if (!modelo) return QStyledItemDelegate::sizeHint(opcion, indice);

    const ModeloResultados::Fila& f = modelo->filaEn(indice.row());
    switch (f.tipo) {
        case ModeloResultados::TipoFila::Cabecera:
            return {opcion.rect.width(), kAltoCabecera};
        case ModeloResultados::TipoFila::Vacio: {
            // El texto de vacío ocupa lo que necesite, en varias líneas.
            const QFont fuente = Fuentes::interfaz(12);
            const QFontMetrics fm(fuente);
            const int ancho = qMax(120, opcion.rect.width() - 32);
            const QRect caja =
                fm.boundingRect(QRect(0, 0, ancho, 1000), Qt::TextWordWrap, f.titulo);
            return {opcion.rect.width(), caja.height() + 34};
        }
        // Un nodo es **una linea**, y por eso ocupa menos: un arbol con la
        // altura de un resultado de busqueda cabe a la mitad en la ventana, y
        // lo que se mira en un arbol es la forma, que se pierde si hay que
        // desplazarse.
        case ModeloResultados::TipoFila::Nodo:
            return {opcion.rect.width(), 22};
        default:
            return {opcion.rect.width(), kAltoFila};
    }
}

QRect DelegadoResultado::areaDeLaEstrella(const QRect& fila) {
    return QRect(fila.right() - kMargenLateral - 22, fila.center().y() - 11, 22, 22);
}

// ── piezas ──────────────────────────────────────────────────────────────────

void DelegadoResultado::pintarFondoDeFila(QPainter* p,
                                          const QStyleOptionViewItem& opcion) const {
    const QRect area = opcion.rect.adjusted(kMargenLateral, 1, -kMargenLateral, -1);
    const bool elegida = opcion.state & QStyle::State_Selected;
    const bool encima = opcion.state & QStyle::State_MouseOver;

    if (elegida) {
        // Degradado horizontal que se apaga hacia la derecha, como la maqueta.
        QLinearGradient g(area.topLeft(), area.topRight());
        QColor fuerte = m_tema.cascara;
        fuerte.setAlphaF(0.22f);
        QColor flojo = m_tema.cascara;
        flojo.setAlphaF(0.05f);
        g.setColorAt(0, fuerte);
        g.setColorAt(1, flojo);
        p->fillPath(redondeado(area, kRadioFila), g);

        // Y la barrita vertical de la izquierda.
        QLinearGradient barra(area.topLeft(), area.bottomLeft());
        barra.setColorAt(0, m_tema.brote);
        barra.setColorAt(1, m_tema.pulpa);
        const QRectF marca(area.left(), area.center().y() - 10, 3, 20);
        p->fillPath(redondeado(marca, 2), barra);
    } else if (encima) {
        p->fillPath(redondeado(area, kRadioFila), m_tema.hover);
    }
}

void DelegadoResultado::pintarCabecera(QPainter* p, const QRect& area,
                                       const QModelIndex& indice) const {
    const auto* modelo = qobject_cast<const ModeloResultados*>(indice.model());
    const ModeloResultados::Fila& f = modelo->filaEn(indice.row());

    QFont fuente = Fuentes::datos(tipo::etiquetaGrupo);
    fuente.setLetterSpacing(QFont::AbsoluteSpacing,
                            tipo::etiquetaGrupo * tipo::etiquetaGrupoEspaciado);
    fuente.setCapitalization(QFont::AllUppercase);
    p->setFont(fuente);

    const QFontMetrics fm(fuente);
    int x = area.left() + kSangriaTexto;
    const int y = area.bottom() - 6;

    p->setPen(m_tema.textoTenue);
    p->drawText(x, y, f.titulo);
    x += fm.horizontalAdvance(f.titulo);

    if (!f.detalle.isEmpty()) {
        const QString separador = QStringLiteral(" · ");
        p->drawText(x, y, separador);
        x += fm.horizontalAdvance(separador);
        // Las cifras van en pulpa, que es el color de los números.
        p->setPen(m_tema.pulpa);
        p->drawText(x, y, f.detalle);
        x += fm.horizontalAdvance(f.detalle);
    }

    // La línea que se desvanece hacia la derecha.
    const int inicioLinea = x + 9;
    const int finLinea = area.right() - kSangriaTexto;
    if (finLinea > inicioLinea) {
        QLinearGradient g(inicioLinea, 0, finLinea, 0);
        g.setColorAt(0, m_tema.membrana);
        QColor transparente = m_tema.membrana;
        transparente.setAlpha(0);
        g.setColorAt(1, transparente);
        p->fillRect(QRect(inicioLinea, y - 4, finLinea - inicioLinea, 1), g);
    }
}

void DelegadoResultado::pintarVacio(QPainter* p, const QRect& area,
                                    const QModelIndex& indice) const {
    const auto* modelo = qobject_cast<const ModeloResultados*>(indice.model());
    const ModeloResultados::Fila& f = modelo->filaEn(indice.row());

    p->setFont(Fuentes::interfaz(12));
    p->setPen(m_tema.textoTenue);
    p->drawText(area.adjusted(16, 16, -16, -8), Qt::TextWordWrap | Qt::AlignTop, f.titulo);
}

void DelegadoResultado::pintarWeb(QPainter* p, const QStyleOptionViewItem& opcion,
                                  const QModelIndex& indice) const {
    const auto* modelo = qobject_cast<const ModeloResultados*>(indice.model());
    const ModeloResultados::Fila& f = modelo->filaEn(indice.row());

    pintarFondoDeFila(p, opcion);
    const QRect area = opcion.rect;

    // El cuadradito con el globo terráqueo.
    const QRect icono(area.left() + kSangriaTexto, area.center().y() - kLadoIcono / 2,
                      kLadoIcono, kLadoIcono);
    QColor fondo = m_tema.cascara;
    fondo.setAlphaF(0.14f);
    p->fillPath(redondeado(icono, kRadioIcono), fondo);
    p->setPen(QPen(m_tema.brote, 1.4));
    p->setBrush(Qt::NoBrush);
    const QRectF bola = QRectF(icono).adjusted(7, 7, -7, -7);
    p->drawEllipse(bola);
    p->drawLine(QPointF(bola.left(), bola.center().y()),
                QPointF(bola.right(), bola.center().y()));
    p->drawArc(bola.adjusted(bola.width() / 3.0, 0, -bola.width() / 3.0, 0), 0, 360 * 16);

    const int textoX = icono.right() + kHueco;
    p->setFont(Fuentes::interfaz(tipo::nombreResultado, QFont::Medium));
    p->setPen(m_tema.texto);
    p->drawText(QRect(textoX, area.top() + 5, area.width() - textoX - 70, 16),
                Qt::AlignLeading | Qt::AlignVCenter,
                recortar(QFontMetrics(p->font()), f.titulo, area.width() - textoX - 70));

    p->setFont(Fuentes::datos(tipo::ruta));
    p->setPen(m_tema.textoTenue);
    p->drawText(QRect(textoX, area.top() + 21, area.width() - textoX - 70, 14),
                Qt::AlignLeading | Qt::AlignVCenter,
                T(Txt::resultado_navegador));

    // La etiqueta "Enter" a la derecha.
    p->setFont(Fuentes::interfaz(9.5));
    const QFontMetrics fm(p->font());
    const QString enter = QStringLiteral("Enter");
    const QRect caja(area.right() - kMargenLateral - fm.horizontalAdvance(enter) - 12,
                     area.center().y() - 9, fm.horizontalAdvance(enter) + 10, 18);
    p->setPen(QPen(m_tema.membrana, 1));
    p->setBrush(Qt::NoBrush);
    p->drawPath(redondeado(QRectF(caja).adjusted(0.5, 0.5, -0.5, -0.5), 4));
    p->setPen(m_tema.textoTenue);
    p->drawText(caja, Qt::AlignCenter, enter);
}

namespace {

// Pintar en la cuadricula de 96 del original.
//
// Los tres iconos —la macro, la peticion y la consulta— vienen dibujados en
// `IconsLemon`, en un cuadrado de 96. Aqui se pintan a mano, no se cargan de un
// archivo, y por dos razones: **siguen al tema** —el limon claro los oscurece
// con todo lo demas, como ya hace con el resto de los simbolos de esta lista— y
// no hay que llevar imagenes al lado del ejecutable ni acordarse de meterlas en
// el instalador.
//
// Y se pintan **con los numeros del original**, escalando la caja en vez de
// convertir cada coordenada: asi lo que hay aqui se puede leer al lado del SVG
// y comprobar que es lo mismo. Convertidos a mano, la primera vez que alguien
// retoque el dibujo ya no cuadraran.
class EnLaCuadriculaDe96 {
public:
    EnLaCuadriculaDe96(QPainter* p, const QRect& caja) : m_p(p) {
        m_p->save();
        m_p->translate(caja.topLeft());
        m_p->scale(caja.width() / 96.0, caja.height() / 96.0);
        m_p->setRenderHint(QPainter::Antialiasing, true);
    }
    ~EnLaCuadriculaDe96() { m_p->restore(); }

private:
    QPainter* m_p;
};

}  // namespace

void DelegadoResultado::pintarResultado(QPainter* p, const QStyleOptionViewItem& opcion,
                                        const QModelIndex& indice) const {
    const auto* modelo = qobject_cast<const ModeloResultados*>(indice.model());
    const ModeloResultados::Fila& f = modelo->filaEn(indice.row());
    const Resultado& r = f.resultado;

    pintarFondoDeFila(p, opcion);
    const QRect area = opcion.rect;
    const qreal densidad = p->device()->devicePixelRatioF();

    // ── icono ───────────────────────────────────────────────────────────
    const QRect cajaIcono(area.left() + kSangriaTexto, area.center().y() - kLadoIcono / 2,
                          kLadoIcono, kLadoIcono);
    QPixmap icono;
    // Una cuenta y lo que se hizo no son cosas del disco: no tienen icono que
    // pedirle a Windows, se dibuja el suyo.
    // Una captura si tiene archivo detras, asi que se le pide su miniatura como
    // a cualquier otra foto del disco. Lo demas del portapapeles es texto.
    // Y un destino de fábrica tampoco: no hay ningún programa detrás del
    // Explorador ni del navegador, se dibujan aquí.
    // Una macro, una peticion y una consulta no tienen archivo detras. Pedirle
    // a Windows el icono de una ruta vacia devuelve el del papel en blanco, y
    // con el puesto no llegaba a pintarse el suyo: se veian los tres igual que
    // un archivo cualquiera.
    //
    // La lista estaba aqui y otra parecida en el panel de detalles. Ahora la
    // dice `Resultado`, que es quien lo sabe: una regla que hay que acordarse de
    // copiar es una regla que un dia no se copia.
    const bool sinArchivo = !r.hayUnArchivoDetras();
    // Y este sigue haciendo falta aparte: no es «tiene archivo» sino «cual de
    // los dos iconos se dibuja», que es otra pregunta.
    const bool destinoDeFabrica =
        r.esDestino() && r.destino.clase != ClaseDestino::Aplicacion;
    if (m_iconos && r.esCopiado() && r.copiado.esCaptura()) {
        icono = m_iconos->paraFoto(r.copiado.captura, kLadoIcono, densidad);
    } else if (m_iconos && r.esDestino()) {
        icono = m_iconos->paraAplicacion(r.destino.icono, r.destino.lanzador,
                                         r.destino.lanzador, kLadoIcono, densidad);
    } else if (m_iconos && !sinArchivo) {
        icono = r.esAplicacion
                    ? m_iconos->paraAplicacion(r.app.icono, r.app.ejecutable,
                                               r.app.lanzador, kLadoIcono, densidad)
                    : m_iconos->paraRuta(r.entrada.ruta, r.entrada.esCarpeta(), kLadoIcono,
                                         densidad);
    }

    p->save();
    p->setClipPath(redondeado(cajaIcono, kRadioIcono));
    if (!icono.isNull()) {
        const QSize destino = icono.deviceIndependentSize().toSize();
        p->drawPixmap(cajaIcono.center().x() - destino.width() / 2,
                      cajaIcono.center().y() - destino.height() / 2, icono);
    } else if (r.esMacro()) {
        // ── la macro: un engranaje que da la vuelta ─────────────────────
        //
        // Antes caia en el cuadrado con la inicial, que es lo que se pinta
        // mientras no hay icono. Una macro llamada «Limpiar» y un archivo
        // llamado «Limpiar» se veian **igual**, y lo que hace Enter encima de
        // cada uno no se parece en nada: uno abre, la otra ejecuta.
        EnLaCuadriculaDe96 cuadricula(p, cajaIcono);
        p->fillRect(QRectF(0, 0, 96, 96), m_tema.corteza);

        // Las dos flechas que dan la vuelta, primero: el engranaje va encima.
        p->setPen(Qt::NoPen);
        p->setBrush(m_tema.brote);
        p->drawPolygon(QPolygonF({QPointF(13.9, 44.8), QPointF(21.4, 52.7),
                                  QPointF(9.6, 54.7)}));
        p->drawPolygon(QPolygonF({QPointF(82.1, 51.2), QPointF(74.6, 43.3),
                                  QPointF(86.4, 41.3)}));
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(m_tema.brote, 5, Qt::SolidLine, Qt::RoundCap));
        p->drawArc(QRectF(15, 15, 66, 66), 170 * 16, -160 * 16);
        p->drawArc(QRectF(15, 15, 66, 66), 350 * 16, -160 * 16);

        // Y el engranaje: seis dientes, la rueda y el agujero.
        p->setPen(Qt::NoPen);
        p->setBrush(m_tema.brote);
        for (int diente = 0; diente < 6; ++diente) {
            p->save();
            p->translate(48, 48);
            p->rotate(diente * 60);
            p->translate(-48, -48);
            p->drawRoundedRect(QRectF(43, 22, 10, 12), 2, 2);
            p->restore();
        }
        p->drawEllipse(QPointF(48, 48), 19, 19);
        p->setBrush(m_tema.corteza);
        p->drawEllipse(QPointF(48, 48), 7, 7);
    } else if (r.esFlujo()) {
        // ── el flujo: tres pasos, uno detras de otro ────────────────────
        //
        // Lo que distingue un flujo de todo lo demas de esta lista es que **hace
        // varias cosas**, y en un orden. El dibujo dice eso y nada mas: tres
        // cajas y las flechas que las unen.
        EnLaCuadriculaDe96 cuadricula(p, cajaIcono);
        p->fillRect(QRectF(0, 0, 96, 96), m_tema.corteza);

        p->setPen(QPen(m_tema.brote, 5, Qt::SolidLine, Qt::RoundCap));
        p->setBrush(Qt::NoBrush);
        p->drawLine(QPointF(30, 30), QPointF(52, 30));
        p->drawLine(QPointF(44, 66), QPointF(66, 66));

        p->setPen(Qt::NoPen);
        p->setBrush(m_tema.brote);
        p->drawRoundedRect(QRectF(12, 16, 28, 28), 6, 6);
        p->drawRoundedRect(QRectF(56, 16, 28, 28), 6, 6);
        p->setBrush(m_tema.pulpa);
        p->drawRoundedRect(QRectF(56, 52, 28, 28), 6, 6);
        // La flecha que baja de la segunda a la tercera, que es lo que hace que
        // se lea como un orden y no como tres cosas sueltas.
        p->setPen(QPen(m_tema.brote, 5, Qt::SolidLine, Qt::RoundCap));
        p->setBrush(Qt::NoBrush);
        p->drawLine(QPointF(26, 44), QPointF(26, 66));
        p->setPen(Qt::NoPen);
        p->setBrush(m_tema.brote);
        p->drawPolygon(QPolygonF({QPointF(20, 62), QPointF(32, 62), QPointF(26, 72)}));
    } else if (r.esApi()) {
        // ── la peticion: la arroba, que es su prefijo ───────────────────
        //
        // El mismo simbolo que se escribe para lanzarla. Un icono que no es el
        // simbolo con el que se llama a la cosa obliga a aprender dos.
        EnLaCuadriculaDe96 cuadricula(p, cajaIcono);
        p->fillRect(QRectF(0, 0, 96, 96), m_tema.corteza);
        p->setPen(m_tema.brote);
        p->setFont(Fuentes::datos(66));
        p->drawText(QRectF(0, 0, 96, 96), Qt::AlignCenter, QStringLiteral("@"));
    } else if (r.esConsultaSql() || r.esTabla()) {
        // ── la consulta: el cilindro, con la marca de que se pregunta ───
        //
        // El cilindro solo diria «una base de datos». Lo que hay en la fila no
        // es una base: es **una pregunta a una base**, y eso es lo que dice la
        // insignia con el signo de intercalar.
        EnLaCuadriculaDe96 cuadricula(p, cajaIcono);
        p->fillRect(QRectF(0, 0, 96, 96), m_tema.corteza);

        p->setPen(Qt::NoPen);
        p->setBrush(m_tema.brote);
        p->drawRect(QRectF(22, 26, 52, 36));
        p->drawEllipse(QPointF(48, 62), 26, 8.5);
        p->setBrush(m_tema.brote.lighter(115));
        p->drawEllipse(QPointF(48, 26), 26, 8.5);

        // Los dos aros: solo la mitad de abajo, que es la que se ve.
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(m_tema.corteza, 2.5));
        p->drawArc(QRectF(22, 31.5, 52, 17), 180 * 16, -180 * 16);
        p->drawArc(QRectF(22, 43.5, 52, 17), 180 * 16, -180 * 16);

        p->setPen(Qt::NoPen);
        p->setBrush(m_tema.pulpa);
        p->drawEllipse(QPointF(76, 74), 15, 15);
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(m_tema.corteza, 3.5, Qt::SolidLine, Qt::RoundCap,
                       Qt::RoundJoin));
        p->drawPolyline(QPolygonF(
            {QPointF(71, 68), QPointF(77, 74), QPointF(71, 80)}));
    } else if (r.esCuenta()) {
        // El signo de igual: lo que se ve es el resultado de una cuenta.
        QColor fondo = m_tema.pulpa;
        fondo.setAlphaF(0.18f);
        p->fillRect(cajaIcono, fondo);
        p->setPen(QPen(m_tema.pulpa, 2.0, Qt::SolidLine, Qt::RoundCap));
        const QPointF centro = QRectF(cajaIcono).center();
        p->drawLine(centro + QPointF(-5, -3), centro + QPointF(5, -3));
        p->drawLine(centro + QPointF(-5, 3), centro + QPointF(5, 3));
    } else if (destinoDeFabrica) {
        // Una flecha que sale de una caja: llevar algo a otro sitio.
        QColor fondo = m_tema.cascara;
        fondo.setAlphaF(0.18f);
        p->fillRect(cajaIcono, fondo);
        p->setPen(QPen(m_tema.cascara, 1.8, Qt::SolidLine, Qt::RoundCap,
                       Qt::RoundJoin));
        p->setBrush(Qt::NoBrush);
        const QPointF c = QRectF(cajaIcono).center();
        p->drawLine(c + QPointF(-6, 4), c + QPointF(5, -5));
        QPolygonF punta;
        punta << c + QPointF(5, -5) << c + QPointF(0, -5) << c + QPointF(5, 0);
        p->drawPolyline(punta);
    } else if (r.esCopiado()) {
        // Dos hojas, una detrás de otra: lo que se copia y lo que se pega.
        QColor fondo = r.copiado.fijado ? m_tema.pulpa : m_tema.cascara;
        fondo.setAlphaF(0.18f);
        p->fillRect(cajaIcono, fondo);
        p->setPen(QPen(r.copiado.fijado ? m_tema.pulpa : m_tema.cascara, 1.5));
        p->setBrush(Qt::NoBrush);
        const QRectF centro(QRectF(cajaIcono).center() - QPointF(6, 7), QSizeF(9, 11));
        p->drawRoundedRect(centro.translated(3, 3), 2, 2);
        p->fillRect(centro, m_tema.solido);
        p->drawRoundedRect(centro, 2, 2);
    } else if (r.esHerramienta()) {
        // Una flecha hacia abajo, sobre una línea: algo que viene de fuera y
        // se posa en el equipo.
        QColor fondo = m_tema.miel;
        fondo.setAlphaF(0.20f);
        p->fillRect(cajaIcono, fondo);
        p->setPen(QPen(m_tema.miel, 1.8, Qt::SolidLine, Qt::RoundCap));
        const QPointF centro = QRectF(cajaIcono).center();
        p->drawLine(centro + QPointF(0, -7), centro + QPointF(0, 1));
        p->drawLine(centro + QPointF(-4, -3), centro + QPointF(0, 1));
        p->drawLine(centro + QPointF(4, -3), centro + QPointF(0, 1));
        p->drawLine(centro + QPointF(-6, 5), centro + QPointF(6, 5));
    } else if (r.esActividad()) {
        // Un reloj: esto es algo que ya pasó.
        QColor fondo = m_tema.cascara;
        fondo.setAlphaF(0.16f);
        p->fillRect(cajaIcono, fondo);
        p->setPen(QPen(m_tema.cascara, 1.6));
        p->setBrush(Qt::NoBrush);
        const QPointF centro = QRectF(cajaIcono).center();
        p->drawEllipse(centro, 6.5, 6.5);
        p->drawLine(centro, centro + QPointF(0, -4));
        p->drawLine(centro, centro + QPointF(3, 1));
    } else {
        // Mientras no hay icono, un cuadrado con la inicial, como la maqueta.
        QColor fondo = r.entrada.esCarpeta() ? m_tema.miel : m_tema.cascara;
        fondo.setAlphaF(0.55f);
        p->fillRect(cajaIcono, fondo);
        p->setFont(Fuentes::display(10.5, QFont::DemiBold));
        p->setPen(Qt::white);
        const QString inicial = r.nombre().left(1).toUpper();
        p->drawText(cajaIcono, Qt::AlignCenter, inicial);
    }
    p->restore();

    // ── lo de la derecha, que decide cuánto sitio queda para el nombre ──
    int derecha = area.right() - kMargenLateral;

    // La estrella de favorito: siempre ocupa su sitio, aunque no se vea.
    const QRect estrella = areaDeLaEstrella(area);
    if (r.favorito) {
        p->setPen(Qt::NoPen);
        p->setBrush(m_tema.pulpa);
        QPolygonF punta;
        const QPointF c = estrella.center();
        for (int i = 0; i < 10; ++i) {
            const double radio = (i % 2 == 0) ? 6.5 : 2.8;
            const double angulo = -M_PI / 2 + i * M_PI / 5;
            punta << QPointF(c.x() + radio * std::cos(angulo),
                             c.y() + radio * std::sin(angulo));
        }
        p->drawPolygon(punta);
    }
    derecha = estrella.left() - 8;

    // El tamaño, o la versión si es una aplicación.
    QString arriba, abajo;
    if (r.esMacro()) {
        // Una macro que borra cosas o que llega a Windows **se distingue a
        // simple vista**. Enter sobre un archivo abre algo; Enter aqui ejecuta,
        // y la fila tiene que decirlo sin que nadie lea la documentacion.
        //
        // Es el mismo simbolo que la marca en la lista de macros (`MACROS.md`
        // §5): uno solo, para que signifique una cosa.
        abajo = r.macro.avisa ? QStringLiteral("⚠  ") + T(Txt::resultado_macroOjo)
                              : T(Txt::resultado_macro);
    } else if (r.esConsultaSql()) {
        // Contra que base va, que es lo que decide si esto es inofensivo o no.
        arriba = r.conexion;
        abajo = r.conexion.isEmpty() ? T(Txt::db_ningunaGuardada)
                                     : T(Txt::resultado_consulta);
    } else if (r.esFlujo()) {
        // Cuantos pasos, **antes de tocar nada**: enterarse de que eran siete
        // despues de que hayan pasado cuatro no le sirve a nadie.
        arriba = QString::number(r.cuantosPasos);
        abajo = r.noDisponible ? T(Txt::flujo_noVale) : T(Txt::resultado_flujo);
    } else if (r.esApi()) {
        // Enter aqui **sale a internet**, que no es abrir un archivo. El verbo
        // va donde va el tamano porque es lo que cambia lo que va a pasar: un
        // GET trae y un DELETE se lleva algo por delante.
        arriba = r.metodo;
        abajo = T(Txt::resultado_peticion);
    } else if (r.esDestino()) {
        // A la derecha de un destino no hay tamaño ni fecha que enseñar. Lo
        // único que importa es si es el que manda para este tipo de archivo, y
        // eso ya lo dice la estrella.
        abajo = r.favorito ? T(Txt::destino_deSiempre) : QString();
    } else if (r.esAplicacion) {
        arriba = r.app.version;
        abajo = T(Txt::resultado_aplicacion);
    } else if (r.entrada.esCarpeta()) {
        arriba = r.entrada.tamano >= 0 ? comoTamano(r.entrada.tamano) : QString();
        abajo = r.entrada.elementos >= 0
                    ? F(Txt::resultado_archivos, r.entrada.elementos)
                          .con(QStringLiteral("n"), qint64(r.entrada.elementos))
                    : T(Txt::resultado_carpeta);
    } else {
        arriba = r.entrada.tamano >= 0 ? comoTamano(r.entrada.tamano) : QString();
        abajo = comoFecha(r.entrada.modificado);
    }

    // Lo que viene de un servidor lo dice, **y no dice una letra de unidad**.
    //
    // `Z:` es un nombre de este equipo y de hoy: la misma carpeta es `Y:` en el
    // de al lado y no existe en el de mas alla. El usuario ve «en el servidor»,
    // que es la quinta regla de `Lemon.md` §0.
    //
    // Y si el servidor no contesta, se dice **en vez** de la fecha: lo que
    // importa de esa fila ahora mismo no es cuando se toco, es que no se puede
    // abrir. La fila sigue estando: es el servidor el que no esta.
    if (r.noDisponible)
        abajo = T(Txt::resultado_noDisponible);
    else if (r.entrada.esRemota() && !r.esMacro())
        abajo = T(Txt::resultado_enElServidor);

    if (!arriba.isEmpty() || !abajo.isEmpty()) {
        const QFont fArriba = Fuentes::datos(tipo::tamano);
        const QFont fAbajo = Fuentes::datos(9);
        const int ancho = qMax(QFontMetrics(fArriba).horizontalAdvance(arriba),
                               QFontMetrics(fAbajo).horizontalAdvance(abajo));
        const QRect caja(derecha - ancho, area.top() + 4, ancho, area.height() - 8);

        p->setFont(fArriba);
        p->setPen(m_tema.textoSuave);
        p->drawText(caja, Qt::AlignTrailing | Qt::AlignTop, arriba);
        p->setFont(fAbajo);
        p->setPen(m_tema.textoTenue);
        p->drawText(caja, Qt::AlignTrailing | Qt::AlignBottom, abajo);
        derecha = caja.left() - kHueco;
    }

    // La aplicación que abre el archivo, en su etiqueta.
    if (!r.esAplicacion && !r.entrada.esCarpeta() && m_iconos) {
        const QString app = m_iconos->aplicacionQueAbre(r.entrada.ruta);
        if (!app.isEmpty()) {
            const QFont fuente = Fuentes::interfaz(9.5);
            const QFontMetrics fm(fuente);
            const int ancho = qMin(fm.horizontalAdvance(app) + 10, 120);
            const QRect caja(derecha - ancho, area.center().y() - 9, ancho, 18);
            if (caja.left() > area.left() + 160) {
                p->setFont(fuente);
                p->setPen(QPen(m_tema.membrana, 1));
                p->setBrush(Qt::NoBrush);
                p->drawPath(redondeado(QRectF(caja).adjusted(0.5, 0.5, -0.5, -0.5), 4));
                p->setPen(m_tema.textoTenue);
                p->drawText(caja, Qt::AlignCenter, recortar(fm, app, ancho - 8));
                derecha = caja.left() - kHueco;
            }
        }
    }

    // ── nombre y ruta ───────────────────────────────────────────────────
    const int textoX = cajaIcono.right() + kHueco;
    const int anchoTexto = qMax(40, derecha - textoX);

    // El nombre, con la parte que coincide en pulpa y subrayada.
    const QFont fNombre = Fuentes::interfaz(tipo::nombreResultado, QFont::Medium);
    p->setFont(fNombre);
    const QFontMetrics fmNombre(fNombre);
    const QString nombre = r.nombre();
    const QRect cajaNombre(textoX, area.top() + 4, anchoTexto, 17);

    if (r.resalteDesde >= 0 && r.resalteLargo > 0
        && r.resalteDesde + r.resalteLargo <= nombre.size()
        && fmNombre.horizontalAdvance(nombre) <= anchoTexto) {
        const QString antes = nombre.left(r.resalteDesde);
        const QString medio = nombre.mid(r.resalteDesde, r.resalteLargo);
        const QString despues = nombre.mid(r.resalteDesde + r.resalteLargo);

        int x = cajaNombre.left();
        const int y = cajaNombre.center().y() + fmNombre.ascent() / 2 - 1;
        p->setPen(m_tema.texto);
        p->drawText(x, y, antes);
        x += fmNombre.horizontalAdvance(antes);

        p->setPen(m_tema.pulpa);
        p->drawText(x, y, medio);
        const int anchoMedio = fmNombre.horizontalAdvance(medio);
        // El subrayado suave de la maqueta.
        QColor subrayado = m_tema.pulpa;
        subrayado.setAlphaF(0.45f);
        p->fillRect(QRect(x, y + 2, anchoMedio, 2), subrayado);
        x += anchoMedio;

        p->setPen(m_tema.texto);
        p->drawText(x, y, despues);
    } else {
        p->setPen(m_tema.texto);
        p->drawText(cajaNombre, Qt::AlignLeading | Qt::AlignVCenter,
                    recortar(fmNombre, nombre, anchoTexto));
    }

    // La ruta, o de dónde salió la aplicación.
    const QFont fRuta = Fuentes::datos(tipo::ruta);
    p->setFont(fRuta);
    p->setPen(m_tema.textoTenue);
    QString debajo;
    if (r.esDestino()) {
        switch (r.destino.clase) {
            case ClaseDestino::Explorador:
                debajo = T(Txt::destino_explorador_que);
                break;
            case ClaseDestino::Navegador:
                debajo = T(Txt::destino_navegador_que);
                break;
            case ClaseDestino::Aplicacion:
                debajo = r.destino.lanzador;
                break;
        }
    } else if (r.esCopiado()) {
        debajo = r.copiado.deQueTamano();
    } else if (r.esHerramienta()) {
        debajo = r.herramienta.que;
    } else if (r.esCuenta() || r.esActividad()) {
        debajo = r.subtitulo;
    } else if (r.esAplicacion) {
        debajo = r.app.ejecutable.isEmpty() ? T(Txt::resultado_appInstalada)
                                            : r.app.ejecutable;
    } else {
        debajo = r.entrada.carpetaContenedora();
    }
    // Si se encontró por un alias, se dice: si no, sale algo que no se llama
    // como lo que se escribió y no se entiende por qué está ahí.
    if (!r.alias.isEmpty())
        debajo = QStringLiteral("%1  ·  %2").arg(r.alias, debajo);
    p->drawText(QRect(textoX, area.top() + 20, anchoTexto, 14),
                Qt::AlignLeading | Qt::AlignVCenter,
                recortar(QFontMetrics(fRuta), debajo, anchoTexto));
}

// Un nodo del arbol: sangria, flecha si tiene hijos, clave y valor.
//
// La sangria es lo que hace que se lea como un arbol; la flecha dice que hay
// algo debajo. Sin ninguna de las dos serian lineas sueltas sin jerarquia, que
// es lo que pasa cuando se pinta un JSON como si fuera texto.
// Donde esta el triangulito de una fila del arbol.
//
// Lo sabe el delegado porque es quien lo pinta: si la sangria cambia, la zona
// que se puede pulsar cambia con ella. Repetir la cuenta en la lista es firmar
// que un dia dejen de estar en el mismo sitio.
QRect DelegadoResultado::areaDelPliegue(const QRect& fila, int nivel) {
    const int x = fila.left() + kSangriaTexto + nivel * 14;
    return QRect(x - 3, fila.center().y() - 11, 22, 22);
}

void DelegadoResultado::pintarNodo(QPainter* p, const QStyleOptionViewItem& opcion,
                                   const QModelIndex& indice) const {
    const auto* modelo = qobject_cast<const ModeloResultados*>(indice.model());
    const ModeloResultados::Fila& f = modelo->filaEn(indice.row());

    pintarFondoDeFila(p, opcion);
    const QRect area = opcion.rect;

    const int sangria = kSangriaTexto + f.nivel * 14;
    int x = area.left() + sangria;

    if (f.tieneHijos) {
        // El triangulito, hacia abajo si esta abierto y hacia la derecha si no.
        p->setPen(Qt::NoPen);
        p->setBrush(m_tema.textoTenue);
        const QPointF c(x + 5, area.center().y());
        QPolygonF flecha;
        if (f.plegado)
            flecha << QPointF(c.x() - 3, c.y() - 4) << QPointF(c.x() + 3, c.y())
                   << QPointF(c.x() - 3, c.y() + 4);
        else
            flecha << QPointF(c.x() - 4, c.y() - 2) << QPointF(c.x() + 4, c.y() - 2)
                   << QPointF(c.x(), c.y() + 3);
        p->drawPolygon(flecha);
    }
    x += 14;

    p->setFont(Fuentes::interfaz(tipo::nombreResultado, QFont::Medium));
    const QFontMetrics fmClave(p->font());

    // ── la columna de la clave: un ancho de verdad, no el justo ──────────
    //
    // Antes se pedia `qMin(lo que mide el texto, un tope)` y luego se recortaba
    // a esa misma cifra. Recortar un texto **al ancho exacto que mide** es
    // pedirle a Qt que lo meta ahi con los puntos suspensivos dentro, asi que
    // quitaba letras para hacerles sitio: «cedula» salia «ced…» y «nombre»
    // «nomb…», con medio panel vacio al lado.
    //
    // Y ademas hacia que cada fila empezara el valor en un sitio distinto, que
    // es justo lo que no se puede hacer con una tabla: lo que se mira de una
    // respuesta es la columna de valores de arriba abajo.
    const int anchoClave = qBound(90, area.width() / 3, 320);
    p->setPen(m_tema.texto);
    p->drawText(QRect(x, area.top(), anchoClave, area.height()),
                Qt::AlignLeading | Qt::AlignVCenter,
                recortar(fmClave, f.titulo, anchoClave));

    // El valor con la fuente de datos: numeros y textos alineados se leen, y
    // aqui casi todo lo que se mira son numeros y codigos.
    p->setFont(Fuentes::datos(tipo::ruta));
    p->setPen(m_tema.textoTenue);
    const int valorX = x + anchoClave + kHueco;
    const int anchoValor = qMax(20, area.right() - valorX - kSangriaTexto);
    p->drawText(QRect(valorX, area.top(), anchoValor, area.height()),
                Qt::AlignLeading | Qt::AlignVCenter,
                recortar(QFontMetrics(p->font()), f.detalle, anchoValor));
}

void DelegadoResultado::paint(QPainter* p, const QStyleOptionViewItem& opcion,
                              const QModelIndex& indice) const {
    const auto* modelo = qobject_cast<const ModeloResultados*>(indice.model());
    if (!modelo) return;

    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setRenderHint(QPainter::TextAntialiasing, true);
    p->setRenderHint(QPainter::SmoothPixmapTransform, true);

    switch (modelo->filaEn(indice.row()).tipo) {
        case ModeloResultados::TipoFila::Cabecera:
            pintarCabecera(p, opcion.rect, indice);
            break;
        case ModeloResultados::TipoFila::Vacio:
            pintarVacio(p, opcion.rect, indice);
            break;
        case ModeloResultados::TipoFila::Web:
            pintarWeb(p, opcion, indice);
            break;
        case ModeloResultados::TipoFila::Resultado:
            pintarResultado(p, opcion, indice);
            break;
        case ModeloResultados::TipoFila::Nodo:
            pintarNodo(p, opcion, indice);
            break;
    }
    p->restore();
}

}  // namespace lemon
