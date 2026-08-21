#include "PiezasConfig.h"

#include <QFileInfo>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include "Fuentes.h"
#include "ModeloResultados.h"
#include "ProveedorIconos.h"
#include "lemon/Indice.h"
#include "lemon/Textos.h"

namespace lemon {

namespace {

// Cuánto se aparta el asa, el icono y la cruz dentro de una fila de favorito.
constexpr int kRelleno = 9;
constexpr int kHueco = 9;
constexpr int kAsa = 11;
constexpr int kCruz = 16;

QString nombreDe(const QString& ruta) {
    const QFileInfo info(ruta);
    const QString n = info.fileName();
    return n.isEmpty() ? ruta : n;
}

}  // namespace

// ── la lista de favoritos ───────────────────────────────────────────────────

ListaFavoritos::ListaFavoritos(Indice* indice, ProveedorIconos* iconos, QWidget* padre)
    : QWidget(padre), m_indice(indice), m_iconos(iconos) {
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

void ListaFavoritos::aplicarTema(const Tema& t) {
    m_tema = t;
    update();
}

void ListaFavoritos::establecerOrden(Orden orden) {
    if (m_orden == orden) return;
    m_orden = orden;
    ordenar();
    update();
}

void ListaFavoritos::recargar() {
    m_filas.clear();
    if (m_indice) {
        const QStringList rutas = m_indice->favoritos();
        const qreal densidad = devicePixelRatioF();

        // Los favoritos aceptan aplicaciones igual que archivos y carpetas, y
        // una aplicación no es un archivo: Windows la nombra con cosas como
        // «Microsoft.WindowsNotepad_8wekyb3d8bbwe!App». Sacarle el nombre a esa
        // cadena como si fuera una ruta daba justo eso, y ningún icono.
        const QList<Aplicacion> apps = m_indice->aplicaciones();

        for (const QString& ruta : rutas) {
            Fila f;
            f.ruta = ruta;
            f.veces = m_indice->vecesAbierto(ruta);
            f.alias = m_indice->aliasDe(ruta).join(QStringLiteral(", "));

            const Aplicacion* app = nullptr;
            for (const Aplicacion& a : apps)
                if (a.lanzador == ruta) {
                    app = &a;
                    break;
                }

            if (app) {
                f.nombre = app->nombre;
                if (m_iconos)
                    f.icono = m_iconos->paraAplicacion(app->icono, app->ejecutable,
                                                       app->lanzador,
                                                       medida::favMiniLado, densidad);
            } else {
                f.nombre = nombreDe(ruta);
                if (m_iconos) {
                    const QFileInfo info(ruta);
                    f.icono = m_iconos->paraRuta(ruta, info.isDir(), medida::favMiniLado,
                                                 densidad);
                }
            }
            m_filas.append(f);
        }
    }
    ordenar();
    updateGeometry();
    update();
}

void ListaFavoritos::ordenar() {
    if (m_orden == Orden::Manual) return;  // ya vienen como los colocó el usuario
    if (m_orden == Orden::Alfabetico) {
        std::stable_sort(m_filas.begin(), m_filas.end(), [](const Fila& a, const Fila& b) {
            return a.nombre.localeAwareCompare(b.nombre) < 0;
        });
        return;
    }
    std::stable_sort(m_filas.begin(), m_filas.end(),
                     [](const Fila& a, const Fila& b) { return a.veces > b.veces; });
}

QStringList ListaFavoritos::rutas() const {
    QStringList lista;
    lista.reserve(m_filas.size());
    for (const Fila& f : m_filas) lista.append(f.ruta);
    return lista;
}

QSize ListaFavoritos::sizeHint() const {
    if (m_filas.isEmpty()) return {medida::panelAncho, 0};
    return {medida::panelAncho,
            static_cast<int>(m_filas.size()) * medida::favFilaAlto + 2};
}

int ListaFavoritos::filaEn(const QPoint& p) const {
    if (m_filas.isEmpty()) return -1;
    const int i = (p.y() - 1) / medida::favFilaAlto;
    return (i >= 0 && i < m_filas.size()) ? i : -1;
}

QRect ListaFavoritos::areaDeLaCruz(int fila) const {
    const int y = 1 + fila * medida::favFilaAlto;
    return {width() - kRelleno - kCruz, y + (medida::favFilaAlto - kCruz) / 2, kCruz, kCruz};
}

void ListaFavoritos::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    if (m_filas.isEmpty()) return;

    const QRectF marco = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath recorte;
    recorte.addRoundedRect(marco, medida::favListaRadio, medida::favListaRadio);
    p.save();
    p.setClipPath(recorte);

    for (int i = 0; i < m_filas.size(); ++i) {
        const Fila& f = m_filas.at(i);
        const QRect fila(1, 1 + i * medida::favFilaAlto, width() - 2, medida::favFilaAlto);

        if (i == m_arrastrando) {
            // La que se lleva en la mano se apaga: el hueco se ve en su destino.
            p.setOpacity(0.35);
        } else if (i == m_bajoElRaton) {
            p.setPen(Qt::NoPen);
            p.setBrush(m_tema.hover);
            p.drawRect(fila);
        }

        if (i > 0) {
            p.setPen(m_tema.membrana);
            p.drawLine(QPointF(1, fila.top() + 0.5), QPointF(width() - 1, fila.top() + 0.5));
        }

        int x = kRelleno;

        // El asa solo aparece cuando el orden es manual: es lo único que se
        // puede arrastrar de verdad.
        if (m_orden == Orden::Manual) {
            // Seis puntos, dibujados: el carácter que los pinta no está en
            // ninguna de las tipografías de Lemon y saldría un cuadradito.
            p.setPen(Qt::NoPen);
            p.setBrush(m_tema.textoTenue);
            const qreal centroY = fila.top() + fila.height() / 2.0;
            for (int columna = 0; columna < 2; ++columna)
                for (int punto = 0; punto < 3; ++punto)
                    p.drawEllipse(QPointF(x + 2.5 + columna * 5.0,
                                          centroY - 5.0 + punto * 5.0),
                                  1.3, 1.3);
            x += kAsa + kHueco;
        }

        const QRect icono(x, fila.top() + (fila.height() - medida::favMiniLado) / 2,
                          medida::favMiniLado, medida::favMiniLado);
        if (!f.icono.isNull()) {
            QPainterPath redondo;
            redondo.addRoundedRect(icono, 6, 6);
            p.save();
            p.setClipPath(redondo);
            p.drawPixmap(icono, f.icono);
            p.restore();
        } else {
            p.setPen(Qt::NoPen);
            p.setBrush(m_tema.hover);
            p.drawRoundedRect(icono, 6, 6);
            p.setPen(m_tema.textoSuave);
            p.setFont(Fuentes::interfaz(9.0, QFont::DemiBold));
            p.drawText(icono, Qt::AlignCenter, f.nombre.left(1).toUpper());
        }
        x += medida::favMiniLado + kHueco;

        const int hastaLaCruz = width() - kRelleno - kCruz - kHueco;

        // El nombre corto, si lo tiene, va delante y en amarillo: es lo que
        // hay que escribir para llegar aqui.
        int anchoDelAlias = 0;
        if (!f.alias.isEmpty()) {
            p.setFont(Fuentes::datos(tipo::favNombre - 1.5));
            const QFontMetrics fmAlias = p.fontMetrics();
            anchoDelAlias = fmAlias.horizontalAdvance(f.alias) + kHueco;
            p.setPen(m_tema.pulpa);
            p.drawText(QRect(x, fila.top(), anchoDelAlias, fila.height()),
                       Qt::AlignLeading | Qt::AlignVCenter, f.alias);
        }

        const int xNombre = x + anchoDelAlias;
        p.setFont(Fuentes::interfaz(tipo::favNombre));
        p.setPen(m_tema.texto);
        const QFontMetrics fm = p.fontMetrics();
        p.drawText(QRect(xNombre, fila.top(), qMax(10, hastaLaCruz - xNombre),
                         fila.height()),
                   Qt::AlignLeading | Qt::AlignVCenter,
                   fm.elidedText(f.nombre, Qt::ElideMiddle,
                                 qMax(10, hastaLaCruz - xNombre)));

        const QRect cruz = areaDeLaCruz(i);
        p.setFont(Fuentes::interfaz(14.0));
        p.setPen(i == m_bajoElRaton && cruz.contains(mapFromGlobal(QCursor::pos()))
                     ? m_tema.peligro
                     : m_tema.textoTenue);
        p.drawText(cruz, Qt::AlignCenter, QStringLiteral("×"));

        p.setOpacity(1.0);
    }

    // La línea que enseña dónde va a caer lo que se arrastra.
    if (m_arrastrando >= 0 && m_destino >= 0 && m_destino != m_arrastrando) {
        const int y = 1 + m_destino * medida::favFilaAlto;
        p.setPen(QPen(m_tema.brote, 2));
        p.drawLine(4, y, width() - 4, y);
    }

    p.restore();

    p.setPen(m_tema.membrana);
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(marco, medida::favListaRadio, medida::favListaRadio);
}

void ListaFavoritos::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton) return;
    const int i = filaEn(e->pos());
    if (i < 0) return;

    if (areaDeLaCruz(i).contains(e->pos())) {
        const QString ruta = m_filas.at(i).ruta;
        m_filas.removeAt(i);
        m_bajoElRaton = -1;
        updateGeometry();
        update();
        emit quitado(ruta);
        return;
    }

    if (m_orden == Orden::Manual) {
        m_arrastrando = i;
        m_destino = i;
        m_dondeEmpezo = e->pos();
        setCursor(Qt::ClosedHandCursor);
    }
}

void ListaFavoritos::mouseDoubleClickEvent(QMouseEvent* e) {
    const int i = filaEn(e->pos());
    if (i < 0) return;
    // El doble clic pide el nombre corto: es donde uno va a buscarlo.
    m_arrastrando = -1;
    m_destino = -1;
    emit aliasPedido(m_filas.at(i).ruta, m_filas.at(i).alias);
}

void ListaFavoritos::mouseMoveEvent(QMouseEvent* e) {
    if (m_arrastrando >= 0) {
        // El destino es el hueco entre filas más cercano al puntero.
        const int crudo =
            qRound(double(e->pos().y() - 1) / qMax(1, medida::favFilaAlto));
        const int nuevo = qBound(0, crudo, m_filas.size());
        if (nuevo != m_destino) {
            m_destino = nuevo;
            update();
        }
        return;
    }

    const int i = filaEn(e->pos());
    if (i != m_bajoElRaton) {
        m_bajoElRaton = i;
        setCursor(i >= 0 && m_orden == Orden::Manual ? Qt::OpenHandCursor
                                                     : Qt::ArrowCursor);
    }
    update();  // la cruz se enciende al pasarle por encima
}

void ListaFavoritos::mouseReleaseEvent(QMouseEvent* e) {
    Q_UNUSED(e);
    if (m_arrastrando < 0) return;

    const int desde = m_arrastrando;
    int hasta = m_destino;
    m_arrastrando = -1;
    m_destino = -1;
    setCursor(Qt::OpenHandCursor);

    if (hasta < 0 || hasta == desde || hasta == desde + 1) {
        update();
        return;
    }
    if (hasta > desde) --hasta;
    hasta = qBound(0, hasta, m_filas.size() - 1);

    m_filas.move(desde, hasta);
    update();
    emit reordenados();
}

void ListaFavoritos::leaveEvent(QEvent*) {
    m_bajoElRaton = -1;
    update();
}

// ── el recuadro de cifras ───────────────────────────────────────────────────

RecuadroCifras::RecuadroCifras(QWidget* padre) : QWidget(padre) {
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

void RecuadroCifras::aplicarTema(const Tema& t) {
    m_tema = t;
    update();
}

void RecuadroCifras::establecer(qint64 archivos, qint64 carpetas, qint64 bytes) {
    m_archivos = archivos;
    m_carpetas = carpetas;
    m_bytes = bytes;
    update();
}

QSize RecuadroCifras::sizeHint() const {
    const QFontMetrics grande(Fuentes::datos(tipo::cifra));
    const QFontMetrics chica(Fuentes::interfaz(tipo::cifraEtiqueta));
    return {medida::panelAncho, grande.height() + chica.height() + 9 * 2 + 3};
}

void RecuadroCifras::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    const QRectF marco = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);

    QLinearGradient g(marco.topLeft(), marco.bottomRight());
    QColor a = m_tema.cascara;
    a.setAlphaF(0.07f);
    QColor b = m_tema.pulpa;
    b.setAlphaF(0.03f);
    g.setColorAt(0.0, a);
    g.setColorAt(1.0, b);

    p.setPen(m_tema.membrana);
    p.setBrush(g);
    p.drawRoundedRect(marco, medida::cifrasRadio, medida::cifrasRadio);

    struct Celda {
        QString cifra;
        QString que;
    };
    const Celda celdas[3] = {
        {comoNumero(m_archivos), QStringLiteral("archivos")},
        {comoNumero(m_carpetas), QStringLiteral("carpetas")},
        {comoTamano(m_bytes), T(Txt::cifras_ocupa)},
    };

    const qreal ancho = marco.width() / 3.0;
    for (int i = 0; i < 3; ++i) {
        const QRectF celda(marco.left() + ancho * i, marco.top(), ancho, marco.height());
        if (i > 0) {
            p.setPen(m_tema.membrana);
            p.drawLine(QPointF(celda.left(), marco.top()),
                       QPointF(celda.left(), marco.bottom()));
        }

        const QRectF dentro = celda.adjusted(11, 9, -11, -9);
        p.setFont(Fuentes::datos(tipo::cifra));
        p.setPen(m_tema.pulpa);
        const QFontMetrics fmGrande = p.fontMetrics();
        p.drawText(QRectF(dentro.left(), dentro.top(), dentro.width(), fmGrande.height()),
                   Qt::AlignLeading | Qt::AlignVCenter, celdas[i].cifra);

        p.setFont(Fuentes::interfaz(tipo::cifraEtiqueta));
        p.setPen(m_tema.textoTenue);
        p.drawText(QRectF(dentro.left(), dentro.top() + fmGrande.height() + 3,
                          dentro.width(), dentro.height() - fmGrande.height() - 3),
                   Qt::AlignLeading | Qt::AlignTop, celdas[i].que);
    }
}

// ── las chapas ──────────────────────────────────────────────────────────────

Chapas::Chapas(QWidget* padre) : QWidget(padre) {
    setMouseTracking(true);
    // Las chapas se reparten en las líneas que hagan falta según el ancho.
    QSizePolicy politica(QSizePolicy::Preferred, QSizePolicy::Minimum);
    politica.setHeightForWidth(true);
    setSizePolicy(politica);
}

void Chapas::aplicarTema(const Tema& t) {
    m_tema = t;
    update();
}

void Chapas::establecer(const QStringList& dentro, const QStringList& fuera) {
    m_dentro = dentro;
    m_fuera = fuera;
    updateGeometry();
    update();
}

QList<Chapas::Chapa> Chapas::colocar(int ancho) const {
    const QFontMetrics fm(Fuentes::datos(tipo::chapa));
    const int alto = fm.height() + 8;
    const int hueco = 5;

    QList<Chapa> lista;
    int x = medida::configLateral;
    int y = 5;

    const auto meter = [&](const QString& texto, bool tachada) {
        const int anchoTexto = fm.horizontalAdvance(texto);
        const int anchoChapa = anchoTexto + 7 * 2 + 6 + 10;  // texto, relleno y la cruz
        if (x > medida::configLateral && x + anchoChapa > ancho - medida::configLateral) {
            x = medida::configLateral;
            y += alto + hueco;
        }
        Chapa c;
        c.texto = texto;
        c.tachada = tachada;
        c.area = QRect(x, y, anchoChapa, alto);
        c.cruz = QRect(x + anchoChapa - 7 - 10, y, 10, alto);
        lista.append(c);
        x += anchoChapa + hueco;
    };

    for (const QString& d : m_dentro) meter(d, false);
    for (const QString& f : m_fuera) meter(f, true);
    return lista;
}

int Chapas::heightForWidth(int ancho) const {
    const QList<Chapa> lista = colocar(ancho);
    if (lista.isEmpty()) return 0;
    return lista.last().area.bottom() + 5;
}

QSize Chapas::sizeHint() const {
    return {medida::panelAncho, heightForWidth(medida::panelAncho)};
}

void Chapas::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setFont(Fuentes::datos(tipo::chapa));

    const QList<Chapa> lista = colocar(width());
    for (const Chapa& c : lista) {
        const QRectF r = QRectF(c.area).adjusted(0.5, 0.5, -0.5, -0.5);
        if (c.tachada) {
            p.setPen(m_tema.membrana);
            p.setBrush(m_tema.hover);
        } else {
            QColor fondo = m_tema.cascara;
            fondo.setAlphaF(0.10f);
            QColor borde = m_tema.cascara;
            borde.setAlphaF(0.22f);
            p.setPen(borde);
            p.setBrush(fondo);
        }
        p.drawRoundedRect(r, medida::chapaRadio, medida::chapaRadio);

        QFont f = p.font();
        f.setStrikeOut(c.tachada);
        p.setFont(f);
        p.setPen(c.tachada ? m_tema.textoTenue : m_tema.brote);
        p.drawText(QRect(c.area.left() + 7, c.area.top(),
                         c.area.width() - 7 - 10 - 6, c.area.height()),
                   Qt::AlignLeading | Qt::AlignVCenter, c.texto);

        f.setStrikeOut(false);
        p.setFont(f);
        QColor cruz = c.tachada ? m_tema.textoTenue : m_tema.brote;
        cruz.setAlphaF(0.6f);
        p.setPen(cruz);
        p.drawText(c.cruz, Qt::AlignCenter, QStringLiteral("×"));
    }
}

void Chapas::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton) return;
    const QList<Chapa> lista = colocar(width());
    for (const Chapa& c : lista) {
        if (!c.cruz.contains(e->pos())) continue;
        emit quitada(c.texto, c.tachada);
        return;
    }
}

}  // namespace lemon
