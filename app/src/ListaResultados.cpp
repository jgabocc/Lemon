#include "ListaResultados.h"

#include <algorithm>

#include <QKeyEvent>
#include <QContextMenuEvent>
#include <QMouseEvent>
#include <QScrollBar>

#include "DelegadoResultado.h"
#include "ModeloResultados.h"
#include "ProveedorIconos.h"

namespace lemon {

ListaResultados::ListaResultados(ProveedorIconos* iconos, QWidget* padre)
    : QListView(padre) {
    m_modelo = new ModeloResultados(this);
    m_delegado = new DelegadoResultado(iconos, this);

    // Los iconos que no estaban en la cache llegan mas tarde, desde otro hilo.
    // Cuando llega alguno, la lista se vuelve a pintar y aparece en su fila.
    if (iconos) {
        connect(iconos, &ProveedorIconos::iconoListo, this,
                [this] { viewport()->update(); });
    }

    setModel(m_modelo);
    setItemDelegate(m_delegado);

    setFrameShape(QFrame::NoFrame);
    setAttribute(Qt::WA_TranslucentBackground);
    viewport()->setAutoFillBackground(false);
    // Varias a la vez, pero sin arrastrar: aquí se elige con el teclado y con
    // clics sueltos, y arrastrar sobre una lista que se rehace con cada tecla
    // acaba marcando cosas que ya no son las que había.
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setDragEnabled(false);
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setMouseTracking(true);
    setUniformItemSizes(false);
    setFocusPolicy(Qt::NoFocus);  // el foco vive siempre en el campo de texto

    connect(selectionModel(), &QItemSelectionModel::selectionChanged, this,
            &ListaResultados::seleccionCambio);
}

void ListaResultados::aplicarTema(const Tema& tema) {
    m_tema = tema;
    m_delegado->aplicarTema(tema);

    // La barra de desplazamiento, discreta, como en la maqueta.
    const QString hoja = QStringLiteral(R"(
QScrollBar:vertical { background: transparent; width: 9px; margin: 0; }
QScrollBar::handle:vertical { background: %1; border-radius: 4px; min-height: 28px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
)").arg(tema.membrana.name(QColor::HexArgb));
    verticalScrollBar()->setStyleSheet(hoja);
    viewport()->update();
}

void ListaResultados::mostrar(const Resultados& resultados, const QString& consulta) {
    m_modelo->establecer(resultados, consulta);
    // Al cambiar lo que se busca no queda nada elegido: es la regla de la
    // sección 2.2.
    quitarSeleccion();
    scrollToTop();
}

void ListaResultados::mostrarConservandoLoElegido(const Resultados& resultados,
                                                  const QString& consulta) {
    QString loQueEstaba;
    if (const Resultado* r = elegido()) loQueEstaba = r->ruta();

    m_modelo->establecer(resultados, consulta);

    if (loQueEstaba.isEmpty()) {
        quitarSeleccion();
        return;
    }

    // Se busca dónde ha quedado. Si ya no está, se queda sin nada elegido.
    for (int fila = 0; fila < m_modelo->rowCount(); ++fila) {
        const ModeloResultados::Fila& f = m_modelo->filaEn(fila);
        if (f.tipo != ModeloResultados::TipoFila::Resultado) continue;
        if (f.resultado.ruta() != loQueEstaba) continue;

        const QModelIndex idx = m_modelo->index(fila, 0);
        setCurrentIndex(idx);
        selectionModel()->select(idx, QItemSelectionModel::ClearAndSelect);
        emit seleccionCambio();
        return;
    }
    quitarSeleccion();
}

bool ListaResultados::hayFilas() const { return m_modelo->hayResultados(); }

int ListaResultados::filaElegida() const {
    const QModelIndexList elegidas = selectionModel()->selectedIndexes();
    return elegidas.isEmpty() ? -1 : elegidas.first().row();
}

bool ListaResultados::haySeleccion() const { return filaElegida() >= 0; }

void ListaResultados::quitarSeleccion() {
    selectionModel()->clearSelection();
    setCurrentIndex(QModelIndex());
    emit seleccionCambio();
}

QList<Resultado> ListaResultados::todoLoElegido() const {
    QList<Resultado> todos;
    if (!selectionModel()) return todos;

    QModelIndexList filas = selectionModel()->selectedIndexes();
    std::sort(filas.begin(), filas.end(),
              [](const QModelIndex& a, const QModelIndex& b) { return a.row() < b.row(); });
    for (const QModelIndex& i : filas) {
        const ModeloResultados::Fila& f = m_modelo->filaEn(i.row());
        if (f.tipo == ModeloResultados::TipoFila::Resultado) todos.append(f.resultado);
    }
    return todos;
}

int ListaResultados::filaConNombre(const QString& nombre) const {
    for (int n = 0; n < m_modelo->rowCount(); ++n) {
        const ModeloResultados::Fila& f = m_modelo->filaEn(n);
        // Un nodo de un arbol se senala por su clave: es lo que se lee de el.
        // Sin esto, un caso podia comprobar que una busqueda trae un archivo
        // pero no que una respuesta trae un campo, y la mitad de la fase F y de
        // la G se quedaba sin poder probarse desde la ventana.
        if (f.tipo == ModeloResultados::TipoFila::Nodo) {
            if (f.titulo == nombre) return n;
            continue;
        }
        if (f.tipo != ModeloResultados::TipoFila::Resultado) continue;
        if (f.resultado.nombre() == nombre) return n;
    }
    return -1;
}

int ListaResultados::filaActual() const { return filaElegida(); }

int ListaResultados::cuantosElegidos() const {
    return static_cast<int>(todoLoElegido().size());
}

const Resultado* ListaResultados::primeraFila() const {
    if (!m_modelo) return nullptr;
    for (int fila = 0; fila < m_modelo->rowCount(); ++fila) {
        const ModeloResultados::Fila& f = m_modelo->filaEn(fila);
        if (f.tipo == ModeloResultados::TipoFila::Resultado) return &f.resultado;
    }
    return nullptr;
}

const Resultado* ListaResultados::elegido() const {
    const int n = filaElegida();
    if (n < 0) return nullptr;
    const ModeloResultados::Fila& f = m_modelo->filaEn(n);
    if (f.tipo != ModeloResultados::TipoFila::Resultado) return nullptr;
    return &f.resultado;
}

bool ListaResultados::laWebEstaElegida() const {
    const int n = filaElegida();
    return n >= 0 && m_modelo->filaEn(n).tipo == ModeloResultados::TipoFila::Web;
}

void ListaResultados::elegirFila(int n) {
    if (n < 0) {
        quitarSeleccion();
        return;
    }
    const QModelIndex indice = m_modelo->index(n, 0);
    selectionModel()->select(indice, QItemSelectionModel::ClearAndSelect);
    setCurrentIndex(indice);
    scrollTo(indice, QAbstractItemView::EnsureVisible);
    emit seleccionCambio();
}

void ListaResultados::bajar() {
    const int actual = filaElegida();
    // Sin nada elegido se empieza por la primera; al pasar de la última se
    // vuelve a no tener nada elegido, que es lo que devuelve el Enter a la web.
    const int siguiente =
        actual < 0 ? m_modelo->primeraElegible() : m_modelo->siguienteElegible(actual);
    elegirFila(siguiente);
}

void ListaResultados::subir() {
    const int actual = filaElegida();
    const int anterior =
        actual < 0 ? m_modelo->ultimaElegible() : m_modelo->anteriorElegible(actual);
    elegirFila(anterior);
}

// ── ratón ───────────────────────────────────────────────────────────────────

// El clic derecho, y la tecla de menú contextual, y Shift+F10.
//
// Qt manda los tres por aquí, que es lo que hace que no haya que escribir tres
// caminos: `QContextMenuEvent` llega con `reason()` distinto según de dónde
// venga, y desde el teclado no trae posición útil —se pone sobre la fila
// señalada, que es donde está mirando quien lo pidió—.
void ListaResultados::contextMenuEvent(QContextMenuEvent* e) {
    QPoint donde = e->pos();

    if (e->reason() == QContextMenuEvent::Mouse) {
        const QModelIndex indice = indexAt(e->pos());
        if (!indice.isValid() || !m_modelo->sePuedeElegir(indice.row())) {
            e->ignore();
            return;
        }
        // **Sobre una fila no elegida, el clic derecho la elige primero.** Sobre
        // varias marcadas, no cambia la selección: quien marcó doce y pulsa el
        // derecho encima de una quiere el menú de las doce.
        if (!selectionModel()->isSelected(indice)) elegirFila(indice.row());
    } else {
        // Desde el teclado: sobre la fila señalada.
        const int fila = filaElegida();
        if (fila < 0) {
            e->ignore();
            return;
        }
        const QRect area = visualRect(m_modelo->index(fila, 0));
        donde = QPoint(area.left() + 24, area.bottom());
    }

    e->accept();
    emit menuPedido(donde);
}

void ListaResultados::mousePressEvent(QMouseEvent* e) {
    const QModelIndex indice = indexAt(e->pos());
    if (!indice.isValid() || !m_modelo->sePuedeElegir(indice.row())) {
        QListView::mousePressEvent(e);
        return;
    }

    const ModeloResultados::Fila& f = m_modelo->filaEn(indice.row());

    // ── el triangulito del arbol se pulsa ────────────────────────────────
    //
    // Estaba pintado y no hacia nada: para abrir una rama habia que bajar hasta
    // ella con las flechas y pulsar la derecha. Quien ve un triangulito lo
    // pulsa, y que no responda se lee como que la respuesta no se puede tocar.
    if (f.tipo == ModeloResultados::TipoFila::Nodo && f.tieneHijos
        && DelegadoResultado::areaDelPliegue(visualRect(indice), f.nivel)
               .contains(e->pos())) {
        elegirFila(indice.row());
        emit pliegueAlternado(indice.row());
        e->accept();
        return;
    }

    // La estrella tiene su propia zona: pulsarla no elige la fila.
    if (f.tipo == ModeloResultados::TipoFila::Resultado
        && DelegadoResultado::areaDeLaEstrella(visualRect(indice)).contains(e->pos())) {
        emit favoritoAlternado(f.resultado);
        e->accept();
        return;
    }

    // En el portapapeles, un clic pega. Ahí no hay detalles que enseñar —cada
    // fila ya es su propio detalle— así que pedir doble clic solo sería una
    // pulsación de más para lo único que se hace ahí.
    // Y eligiendo dónde abrir algo, lo mismo: un clic es «ahí». Tampoco hay
    // detalles que enseñar de un destino.
    if (f.tipo == ModeloResultados::TipoFila::Resultado
        && (f.resultado.esCopiado() || f.resultado.esDestino())) {
        elegirFila(indice.row());
        emit abrirPedido(f.resultado);
        e->accept();
        return;
    }

    // Con Control o Mayúsculas se está marcando varias cosas: eso lo hace la
    // lista de Qt mejor que nosotros, con su tramo y su alternar.
    if (e->modifiers().testFlag(Qt::ControlModifier)
        || e->modifiers().testFlag(Qt::ShiftModifier)) {
        QListView::mousePressEvent(e);
        emit seleccionCambio();
        return;
    }

    // En el resto, un clic elige y enseña los detalles.
    elegirFila(indice.row());
    e->accept();
}

void ListaResultados::mouseDoubleClickEvent(QMouseEvent* e) {
    const QModelIndex indice = indexAt(e->pos());

    // Y en el arbol, el doble clic abre y cierra la rama entera, se haya dado
    // donde se haya dado: es lo que hace cualquier arbol, y apuntar al
    // triangulito con el raton es puntería que no hay por que pedir.
    if (indice.isValid()) {
        const ModeloResultados::Fila& f = m_modelo->filaEn(indice.row());
        if (f.tipo == ModeloResultados::TipoFila::Nodo && f.tieneHijos) {
            emit pliegueAlternado(indice.row());
            e->accept();
            return;
        }
    }

    if (!indice.isValid() || !m_modelo->sePuedeElegir(indice.row())) {
        QListView::mouseDoubleClickEvent(e);
        return;
    }

    // Doble clic abre.
    const ModeloResultados::Fila& f = m_modelo->filaEn(indice.row());
    if (f.tipo == ModeloResultados::TipoFila::Web)
        emit abrirLaWebPedido();
    else
        emit abrirPedido(f.resultado);
    e->accept();
}

void ListaResultados::keyPressEvent(QKeyEvent* e) {
    // El teclado lo lleva la ventana: aquí no se queda nada.
    e->ignore();
}

}  // namespace lemon
