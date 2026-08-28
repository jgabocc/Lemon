#include "PanelDetalles.h"

#include <QCheckBox>
#include <QFileInfo>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QHBoxLayout>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QVBoxLayout>

#include "Acciones.h"
#include "Preguntar.h"
#include "BotonAccion.h"
#include "ControlesConfig.h"
#include "Fuentes.h"
#include "Miniaturas.h"
#include "ModeloResultados.h"
#include "ProveedorIconos.h"
#include "ReproductorAudio.h"
#include "lemon/Indice.h"
#include "lemon/Textos.h"

namespace lemon {

namespace {

constexpr int kMargen = 13;
constexpr int kAltoVistaPrevia = 98;

// Una fila de "clave — valor" de las de arriba del panel.
// Lo que se lleva la barra de desplazamiento del panel.
constexpr int kAnchoDeLaBarra = 8;

QWidget* filaDeDato(const QString& clave, const QString& valor, const Tema& tema,
                    QWidget* padre) {
    auto* fila = new QWidget(padre);
    auto* caja = new QHBoxLayout(fila);
    caja->setContentsMargins(0, 0, 0, 0);
    caja->setSpacing(10);

    auto* etiqueta = new QLabel(clave, fila);
    etiqueta->setFont(Fuentes::interfaz(11));
    etiqueta->setStyleSheet(
        QStringLiteral("color: %1;").arg(tema.textoTenue.name(QColor::HexArgb)));

    auto* dato = new QLabel(valor, fila);
    dato->setFont(Fuentes::datos(10));
    dato->setAlignment(Qt::AlignTrailing | Qt::AlignVCenter);
    dato->setStyleSheet(
        QStringLiteral("color: %1;").arg(tema.textoSuave.name(QColor::HexArgb)));
    // Se parte si no cabe.
    //
    // Una etiqueta que no se puede encoger obliga a todo el panel a ser tan
    // ancho como su texto más largo, y lo que sobra se corta por la derecha:
    // era lo que dejaba la ruta y el tipo a medias.
    dato->setWordWrap(true);

    // El hueco que sobra se lo queda el valor, no un separador: si se lo lleva
    // un separador, al valor no le queda sitio y desaparece.
    caja->addWidget(etiqueta);
    caja->addWidget(dato, 1);
    return fila;
}

// La vista previa se pinta sola, para poder vivir dentro del area que se
// desplaza sin tener que calcular su sitio desde fuera.
class VistaPrevia : public QWidget {
public:
    VistaPrevia(ProveedorIconos* iconos, Miniaturas* miniaturas, QWidget* padre)
        : QWidget(padre), m_iconos(iconos), m_miniaturas(miniaturas) {
        setFixedHeight(kAltoVistaPrevia);
        setAttribute(Qt::WA_TranslucentBackground);
    }

    void establecer(const Resultado& r, bool hay) {
        m_actual = r;
        m_hay = hay;
        update();
    }
    void aplicarTema(const Tema& t) {
        m_tema = t;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);

        QPainterPath marco;
        marco.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 11, 11);
        p.fillPath(marco, m_tema.hover);
        p.setPen(QPen(m_tema.membrana, 1));
        p.setBrush(Qt::NoBrush);
        p.drawPath(marco);
        if (!m_hay) return;

        const QString ruta = m_actual.ruta();
        const qreal densidad = devicePixelRatioF();

        QPixmap miniatura;
        if (m_miniaturas && !m_actual.esAplicacion && !m_actual.entrada.esCarpeta()
            && Miniaturas::puedeTenerMiniatura(ruta))
            miniatura = m_miniaturas->pedir(
                ruta, QSize(qRound(width() * densidad), qRound(height() * densidad)));

        p.save();
        p.setClipPath(marco);
        if (!miniatura.isNull()) {
            const QSize destino =
                miniatura.size().scaled(size(), Qt::KeepAspectRatioByExpanding);
            p.drawPixmap(QRect(rect().center().x() - destino.width() / 2,
                               rect().center().y() - destino.height() / 2,
                               destino.width(), destino.height()),
                         miniatura);
        } else if (m_iconos) {
            const QPixmap icono =
                m_actual.esAplicacion
                    ? m_iconos->paraAplicacion(m_actual.app.icono,
                                               m_actual.app.ejecutable,
                                               m_actual.app.lanzador, 48, densidad)
                    : m_iconos->paraRuta(ruta, m_actual.entrada.esCarpeta(), 48, densidad);
            if (!icono.isNull()) {
                const QSize lado = icono.deviceIndependentSize().toSize();
                p.drawPixmap(rect().center().x() - lado.width() / 2,
                             rect().center().y() - lado.height() / 2, icono);
            }
        }
        p.restore();
    }

private:
    ProveedorIconos* m_iconos = nullptr;
    Miniaturas* m_miniaturas = nullptr;
    Resultado m_actual;
    bool m_hay = false;
    Tema m_tema = Tema::oscuro();
};

}  // namespace

PanelDetalles::PanelDetalles(Indice& indice, ProveedorIconos* iconos,
                             Miniaturas* miniaturas, QWidget* padre)
    : QWidget(padre), m_indice(indice), m_iconos(iconos), m_miniaturas(miniaturas) {
    setFixedWidth(medida::detallesAncho);
    setAttribute(Qt::WA_TranslucentBackground);
    construir();

    if (m_miniaturas) {
        connect(m_miniaturas, &Miniaturas::lista, this, [this](const QString& ruta) {
            if (m_hayAlgo && m_actual.entrada.ruta == ruta && m_vistaPrevia)
                m_vistaPrevia->update();
        });
    }
}

PanelDetalles::~PanelDetalles() = default;

void PanelDetalles::construir() {
    // Todo va dentro de un area que se desplaza: con la vista previa, los
    // datos, "abrir con" y las seis acciones, el contenido no cabe siempre en
    // los 287 px de alto que quedan, y sin esto los botones se aplastan.
    auto* fuera = new QVBoxLayout(this);
    fuera->setContentsMargins(0, 0, 0, 0);
    fuera->setSpacing(0);

    m_area = new QScrollArea(this);
    m_area->setFrameShape(QFrame::NoFrame);
    m_area->setWidgetResizable(true);
    m_area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_area->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_area->viewport()->setAutoFillBackground(false);
    m_area->setAttribute(Qt::WA_TranslucentBackground);
    fuera->addWidget(m_area);

    auto* dentro = new QWidget(m_area);
    dentro->setAttribute(Qt::WA_TranslucentBackground);
    m_area->setWidget(dentro);
    m_dentro = dentro;

    auto* caja = new QVBoxLayout(dentro);
    caja->setContentsMargins(kMargen, kMargen, kMargen, 10);
    caja->setSpacing(9);

    m_vistaPrevia = new VistaPrevia(m_iconos, m_miniaturas, dentro);
    caja->addWidget(m_vistaPrevia);

    m_nombre = new QLabel(dentro);
    m_nombre->setWordWrap(true);
    m_nombre->setFont(Fuentes::interfaz(13, QFont::DemiBold));
    caja->addWidget(m_nombre);

    m_ruta = new QLabel(dentro);
    m_ruta->setWordWrap(true);
    m_ruta->setFont(Fuentes::datos(9.5));
    caja->addWidget(m_ruta);

    m_reproductor = new ReproductorAudio(dentro);
    m_reproductor->hide();
    caja->addWidget(m_reproductor);

    m_datos = new QWidget(dentro);
    m_datosFilas = new QVBoxLayout(m_datos);
    m_datosFilas->setContentsMargins(0, 9, 0, 0);
    m_datosFilas->setSpacing(6);
    caja->addWidget(m_datos);

    // Abrir con.
    m_abrirCon = new QWidget(dentro);
    auto* cajaAbrirCon = new QVBoxLayout(m_abrirCon);
    cajaAbrirCon->setContentsMargins(0, 4, 0, 0);
    cajaAbrirCon->setSpacing(5);

    auto* titulo = new QLabel(T(Txt::detalle_abrirCon), m_abrirCon);
    titulo->setFont(Fuentes::datos(8.5));
    // Que no se le recorte el alto cuando el panel va justo.
    titulo->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    titulo->setMinimumHeight(QFontMetrics(Fuentes::datos(8.5)).height());
    cajaAbrirCon->addWidget(titulo);

    m_botonAbrirCon = new QPushButton(m_abrirCon);
    m_botonAbrirCon->setCursor(Qt::PointingHandCursor);
    // El nombre de una aplicacion puede ser largo: que no arrastre al panel.
    m_botonAbrirCon->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    connect(m_botonAbrirCon, &QPushButton::clicked, this, &PanelDetalles::pedirAbrirCon);
    cajaAbrirCon->addWidget(m_botonAbrirCon);

    m_siempreEsta = new QPushButton(T(Txt::detalle_siempreEsta), m_abrirCon);
    m_siempreEsta->setCheckable(true);
    m_siempreEsta->setCursor(Qt::PointingHandCursor);
    m_siempreEsta->setFont(Fuentes::interfaz(10.5));
    m_siempreEsta->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    cajaAbrirCon->addWidget(m_siempreEsta);
    caja->addWidget(m_abrirCon);

    // Las acciones.
    auto* acciones = new QWidget(dentro);
    auto* cajaAcciones = new QVBoxLayout(acciones);
    cajaAcciones->setContentsMargins(0, 3, 0, 0);
    cajaAcciones->setSpacing(5);

    // En fila, y con el nombre de cada una al pasar por encima.
    auto* fila = new QHBoxLayout;
    fila->setContentsMargins(0, 0, 0, 0);
    fila->setSpacing(6);

    auto boton = [&](BotonAccion::Dibujo dibujo, const QString& queHace) {
        auto* b = new BotonAccion(dibujo, queHace, acciones);
        fila->addWidget(b);
        return b;
    };
    // Con nombre, para que un caso pueda pulsarlos.
    //
    // Sin esto el panel de detalles es una superficie entera que ninguna prueba
    // puede tocar: se ve, se comprueba que existe, y lo que hacen sus botones
    // -marcar un favorito, mandar algo a la papelera- no lo prueba nadie.
    m_abrir = boton(BotonAccion::Dibujo::Abrir, T(Txt::detalle_abrir));
    m_verCarpeta = boton(BotonAccion::Dibujo::Carpeta,
                         T(Txt::detalle_verCarpeta));
    m_copiarRuta = boton(BotonAccion::Dibujo::Copiar, T(Txt::detalle_copiarRuta));
    m_favorito = boton(BotonAccion::Dibujo::Estrella, T(Txt::detalle_anadirFavorito));
    m_papelera = boton(BotonAccion::Dibujo::Papelera, T(Txt::detalle_aLaPapelera));
    m_borrar = boton(BotonAccion::Dibujo::Borrar, T(Txt::detalle_borrar));
    m_abrir->setObjectName(QStringLiteral("details-open"));
    m_verCarpeta->setObjectName(QStringLiteral("details-folder"));
    m_copiarRuta->setObjectName(QStringLiteral("details-copy"));
    m_favorito->setObjectName(QStringLiteral("details-star"));
    m_papelera->setObjectName(QStringLiteral("details-trash"));
    m_borrar->setObjectName(QStringLiteral("details-delete"));

    fila->addStretch(1);
    cajaAcciones->addLayout(fila);

    caja->addWidget(acciones);
    caja->addStretch(1);

    connect(m_abrir, &BotonAccion::pulsado, this, [this] {
        if (m_hayAlgo) emit abrirPedido(m_actual);
    });
    connect(m_verCarpeta, &BotonAccion::pulsado, this, [this] {
        if (m_hayAlgo && !Acciones::verLaCarpetaQueLoContiene(m_actual.entrada.ruta))
            emit aviso(T(Txt::detalle_noSeAbreCarpeta));
    });
    connect(m_copiarRuta, &BotonAccion::pulsado, this, [this] {
        if (!m_hayAlgo) return;
        Acciones::copiarLaRuta(m_actual.ruta());
        emit aviso(T(Txt::detalle_rutaCopiada));
    });
    connect(m_favorito, &BotonAccion::pulsado, this, [this] {
        if (m_hayAlgo) emit favoritoAlternado(m_actual);
    });
    connect(m_papelera, &BotonAccion::pulsado, this, &PanelDetalles::confirmarPapelera);
    connect(m_borrar, &BotonAccion::pulsado, this, &PanelDetalles::confirmarBorrado);
}

void PanelDetalles::resizeEvent(QResizeEvent* e) {
    QWidget::resizeEvent(e);
    if (!m_dentro) return;

    // El ancho de dentro se calcula, no se pregunta: cuando esto ocurre el
    // area de desplazamiento todavia no ha colocado su interior y contestaria
    // con un ancho de nada.
    m_dentro->setFixedWidth(qMax(80, width() - kAnchoDeLaBarra));
}

void PanelDetalles::aplicarTema(const Tema& tema) {
    m_tema = tema;

    m_nombre->setStyleSheet(
        QStringLiteral("color: %1;").arg(tema.texto.name(QColor::HexArgb)));
    m_ruta->setStyleSheet(
        QStringLiteral("color: %1;").arg(tema.textoTenue.name(QColor::HexArgb)));

    for (BotonAccion* b : {m_abrir, m_verCarpeta, m_copiarRuta, m_favorito, m_papelera,
                          m_borrar})
        b->aplicarTema(tema);

    m_botonAbrirCon->setStyleSheet(hojaDeBoton(tema, false, false));
    m_siempreEsta->setStyleSheet(QStringLiteral(R"(
QPushButton { background: transparent; border: none; color: %1; text-align: left;
  padding: 2px 0; }
QPushButton:checked { color: %2; }
)")
                                     .arg(tema.textoTenue.name(QColor::HexArgb),
                                          tema.pulpa.name(QColor::HexArgb)));

    if (m_reproductor) m_reproductor->aplicarTema(tema);
    if (m_vistaPrevia) static_cast<VistaPrevia*>(m_vistaPrevia)->aplicarTema(tema);
    if (m_area)
        m_area->verticalScrollBar()->setStyleSheet(
            QStringLiteral("QScrollBar:vertical { background: transparent; width: 8px; }"
                           "QScrollBar::handle:vertical { background: %1;"
                           " border-radius: 4px; min-height: 24px; }"
                           "QScrollBar::add-line:vertical,"
                           "QScrollBar::sub-line:vertical { height: 0; }")
                .arg(tema.membrana.name(QColor::HexArgb)));
    if (m_hayAlgo) rehacer();
    update();
}

void PanelDetalles::vaciar() {
    m_hayAlgo = false;
    m_actual = Resultado{};
    if (m_vistaPrevia) static_cast<VistaPrevia*>(m_vistaPrevia)->establecer({}, false);
    if (m_reproductor) {
        m_reproductor->parar();
        m_reproductor->hide();
    }
    update();
}

void PanelDetalles::mostrar(const Resultado& r) {
    m_actual = r;
    m_hayAlgo = true;
    rehacer();
}

// Y cómo se llama cada una de esas. Se dice lo que es, no lo que no es.
QString comoSeLlamaEsto(const Resultado& r) {
    switch (r.clase) {
        case ClaseGrupo::Macros: return T(Txt::detalle_macro);
        case ClaseGrupo::Api: return T(Txt::detalle_peticion);
        case ClaseGrupo::Consulta_SQL: return T(Txt::detalle_consulta);
        case ClaseGrupo::Flujos: return T(Txt::detalle_flujo);
        case ClaseGrupo::Tablas: return T(Txt::detalle_tabla);
        case ClaseGrupo::Cuenta: return T(Txt::detalle_cuenta);
        case ClaseGrupo::Web: return T(Txt::detalle_web);
        case ClaseGrupo::Herramientas: return T(Txt::detalle_herramienta);
        case ClaseGrupo::Portapapeles: return T(Txt::detalle_copiado);
        default: break;
    }
    return QString();
}

void PanelDetalles::rehacer() {
    const Resultado& r = m_actual;
    const bool esCarpeta = !r.esAplicacion && r.entrada.esCarpeta();
    const bool hayArchivo = r.hayUnArchivoDetras();
    const QString ruta = r.ruta();

    m_nombre->setText(r.nombre());
    m_ruta->setText(r.esAplicacion ? (r.app.ejecutable.isEmpty()
                                          ? T(Txt::detalle_appInstalada)
                                          : r.app.ejecutable)
                                   : ruta);

    // Los datos de arriba.
    while (QLayoutItem* item = m_datosFilas->takeAt(0)) {
        if (QWidget* w = item->widget()) w->deleteLater();
        delete item;
    }

    const QString suyo = comoSeLlamaEsto(r);
    const QString tipo =
        !suyo.isEmpty()
            ? suyo
            : (r.esAplicacion
                   ? T(Txt::detalle_aplicacion)
                   : (esCarpeta ? T(Txt::detalle_carpeta)
                                : (r.entrada.extension.isEmpty()
                                       ? T(Txt::detalle_archivo)
                                       : r.entrada.extension.toUpper())));
    m_datosFilas->addWidget(filaDeDato(T(Txt::detalle_tipo), tipo, m_tema, m_datos));

    // El peso y la fecha son de un archivo. Sin archivo detrás salían en cero y
    // con un guion, que es peor que no salir: parece un dato y no lo es.
    if (!r.esAplicacion && hayArchivo) {
        const QString peso = r.entrada.tamano >= 0 ? comoTamano(r.entrada.tamano)
                                                   : QStringLiteral("—");
        m_datosFilas->addWidget(
            filaDeDato(esCarpeta ? T(Txt::detalle_contenido) : T(Txt::detalle_tamano), peso, m_tema, m_datos));
        if (esCarpeta && r.entrada.elementos >= 0)
            m_datosFilas->addWidget(filaDeDato(
                T(Txt::detalle_archivos), comoNumero(r.entrada.elementos), m_tema, m_datos));
        m_datosFilas->addWidget(filaDeDato(
            T(Txt::detalle_modificado),
            r.entrada.modificado.isValid()
                ? r.entrada.modificado.toLocalTime().toString(
                      QStringLiteral("dd/MM/yyyy HH:mm"))
                : QStringLiteral("—"),
            m_tema, m_datos));
    } else if (!r.app.version.isEmpty()) {
        m_datosFilas->addWidget(filaDeDato(T(Txt::detalle_version), r.app.version, m_tema, m_datos));
    }

    // El reproductor solo aparece cuando hay algo que oír.
    const bool esAudio =
        hayArchivo && !r.esAplicacion && !esCarpeta && ReproductorAudio::esAudio(ruta);
    m_reproductor->setVisible(esAudio);
    if (esAudio)
        m_reproductor->cargar(ruta);
    else
        m_reproductor->parar();

    // "Abrir con" solo tiene sentido en los archivos.
    //
    // Y **solo cuando hay uno**: sin archivo detrás, la ruta va vacía, y
    // preguntarle a Windows con qué abre una ruta vacía contesta con lo último
    // que se registró. De ahí salía el «Abrir con: Visual Studio Code» encima de
    // una macro.
    const bool tieneAbrirCon = hayArchivo && !r.esAplicacion && !esCarpeta;
    m_abrirCon->setVisible(tieneAbrirCon);
    if (tieneAbrirCon) {
        const QString extension = QFileInfo(ruta).suffix().toLower();
        const QString propia = m_indice.asociacion(extension);
        const QString nombre =
            !propia.isEmpty() ? QFileInfo(propia).completeBaseName()
                              : (m_iconos ? m_iconos->aplicacionQueAbre(ruta) : QString());
        m_botonAbrirCon->setText(nombre.isEmpty() ? T(Txt::detalle_elegirApp) : nombre);
        m_siempreEsta->setChecked(!propia.isEmpty());
    }

    m_abrir->establecerQueHace(esCarpeta ? T(Txt::detalle_abrirEnElExplorador) : T(Txt::detalle_abrir));
    m_verCarpeta->setVisible(hayArchivo && !esCarpeta && !r.esAplicacion);
    const bool esFav = m_indice.esFavorito(ruta);
    m_favorito->establecerMarcado(esFav);
    m_favorito->establecerQueHace(esFav ? T(Txt::detalle_quitarFavorito)
                                        : T(Txt::detalle_anadirFavorito));

    // Una aplicación instalada no se borra desde aquí: eso es cosa de Windows.
    // Y una macro tampoco: **no hay archivo que mandar a la papelera**, y el
    // botón habría borrado lo que hubiera en una ruta vacía o no habría hecho
    // nada. Las dos cosas están mal, y una de ellas mucho.
    const bool sePuedeBorrar = hayArchivo && !r.esAplicacion;
    if (m_vistaPrevia) static_cast<VistaPrevia*>(m_vistaPrevia)->establecer(r, true);
    m_papelera->setVisible(sePuedeBorrar);
    m_borrar->setVisible(sePuedeBorrar);

    update();
}

// ── borrar, con sus dos confirmaciones ──────────────────────────────────────

void PanelDetalles::confirmarPapelera() {
    if (!m_hayAlgo) return;
    const QString ruta = m_actual.entrada.ruta;

    // **La papelera se deshace**, así que esta pregunta es una revisión: qué y
    // dónde. La de borrar del disco es otra cosa y se escribe distinto: si todo
    // pregunta igual, nadie lee ninguna.
    if (!Preguntar::siONo(
            F(Txt::detalle_papeleraTitulo).con(QStringLiteral("que"),
                                               m_actual.nombre())
                + QLatin1Char('\n')
                + F(Txt::detalle_papeleraDetalle).con(QStringLiteral("ruta"), ruta),
            T(Txt::detalle_aLaPapelera), T(Txt::detalle_cancelar)))
        return;

    if (Acciones::aLaPapelera(ruta)) {
        emit desaparecio(ruta);
        vaciar();
    } else {
        emit aviso(T(Txt::detalle_noVaALaPapelera));
    }
}

void PanelDetalles::confirmarBorrado() {
    if (!m_hayAlgo) return;
    const QString ruta = m_actual.entrada.ruta;

    // **Esto no se deshace**, y por eso la frase lo dice. Lo de la papelera es
    // una revisión; esto es un aviso.
    if (!Preguntar::siONo(
            F(Txt::detalle_borrarTitulo).con(QStringLiteral("que"),
                                             m_actual.nombre())
                + QLatin1Char('\n')
                + F(Txt::detalle_borrarDetalle).con(QStringLiteral("ruta"), ruta),
            T(Txt::detalle_eliminar), T(Txt::detalle_cancelar)))
        return;

    if (Acciones::borrarDelDisco(ruta)) {
        emit desaparecio(ruta);
        vaciar();
    } else {
        emit aviso(T(Txt::detalle_noSeElimino));
    }
}

void PanelDetalles::pedirAbrirCon() {
    if (!m_hayAlgo) return;
    const QString ruta = m_actual.entrada.ruta;
    const QList<AppQueAbre> apps = Acciones::aplicacionesQueAbren(ruta);
    if (apps.isEmpty()) {
        emit aviso(T(Txt::detalle_sinAppConocida));
        return;
    }

    QMenu menu(this);
    for (const AppQueAbre& app : apps) {
        QAction* accion = menu.addAction(app.nombre);
        accion->setData(app.comando);
    }
    QAction* elegida = menu.exec(m_botonAbrirCon->mapToGlobal(
        QPoint(0, m_botonAbrirCon->height())));
    if (!elegida) return;

    const QString comando = elegida->data().toString();
    m_botonAbrirCon->setText(elegida->text());

    // Si el usuario dijo "usar siempre esta", se recuerda dentro de Lemon.
    if (m_siempreEsta->isChecked())
        m_indice.establecerAsociacion(QFileInfo(ruta).suffix(), comando);
    else
        m_indice.olvidarAsociacion(QFileInfo(ruta).suffix());

    if (!Acciones::abrirCon(ruta, comando)) emit aviso(T(Txt::detalle_noSeAbrio));
}

// ── vista previa ────────────────────────────────────────────────────────────

void PanelDetalles::paintEvent(QPaintEvent*) {
    // La vista previa se pinta sola; aqui solo queda la linea que separa el
    // panel de la lista.
    QPainter p(this);
    p.setPen(QPen(m_tema.membrana, 1));
    p.drawLine(0, 0, 0, height());
}

}  // namespace lemon
