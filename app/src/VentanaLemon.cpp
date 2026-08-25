#include "VentanaLemon.h"

#include <QApplication>
#include <QClipboard>
#include <QCursor>
#include <QGraphicsOpacityEffect>
#include <QKeyEvent>
#include <QSignalBlocker>
#include <QTextCursor>
#include <QPainter>
#include <QPainterPath>
#include <QParallelAnimationGroup>
#include <QPauseAnimation>
#include <QPropertyAnimation>
#include <QScreen>
#include <QSoundEffect>
#include <QSequentialAnimationGroup>
#include <QTimer>
#include <QtMath>

#include "BarraPestanas.h"
#include "CampoBusqueda.h"
#include "Fuentes.h"
#include "ListaResultados.h"
#include "ModeloResultados.h"
#include "PanelDetalles.h"
#include "BotonBarra.h"
#include "MensajeConAcciones.h"
#include <QEventLoop>
#include "PieVentana.h"
#include "Preparando.h"
#include "VistaComandos.h"
#include "VistaConfiguracion.h"
#include "lemon/Peticiones.h"
#include "PintorSombra.h"
#include "Rodaja.h"
#include "lemon/Textos.h"

namespace lemon {

namespace {

// Un fotograma cada 16 ms: los 60 por segundo que pide la fase.
constexpr int kMsPorFotograma = 16;

QPainterPath rectanguloRedondeado(const QRectF& r, qreal si, qreal sd, qreal id, qreal ii) {
    QPainterPath c;
    c.moveTo(r.left() + si, r.top());
    c.lineTo(r.right() - sd, r.top());
    c.quadTo(r.right(), r.top(), r.right(), r.top() + sd);
    c.lineTo(r.right(), r.bottom() - id);
    c.quadTo(r.right(), r.bottom(), r.right() - id, r.bottom());
    c.lineTo(r.left() + ii, r.bottom());
    c.quadTo(r.left(), r.bottom(), r.left(), r.bottom() - ii);
    c.lineTo(r.left(), r.top() + si);
    c.quadTo(r.left(), r.top(), r.left() + si, r.top());
    c.closeSubpath();
    return c;
}

qreal mezcla(qreal desde, qreal hasta, qreal t) { return desde + (hasta - desde) * t; }

}  // namespace

VentanaLemon::VentanaLemon(Indice* indice, ProveedorIconos* iconos,
                           Miniaturas* miniaturas, QWidget* padre)
    : QWidget(padre, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                         | Qt::NoDropShadowWindowHint) {
    setAttribute(Qt::WA_TranslucentBackground);
    setFocusPolicy(Qt::StrongFocus);
    setFixedSize(medida::ventanaAncho, medida::ventanaAlto);
    // Por si nadie aplica lo guardado —el binario de pruebas y el banco montan
    // ventanas por su cuenta—: asi `LEMON_MONITOR` vale igual.
    establecerMonitor(QString());
    setMouseTracking(true);

    crearContenido(indice, iconos, miniaturas);
    prepararAnimaciones();
    recolocarContenido();
}

VentanaLemon::~VentanaLemon() = default;

// ── contenido ───────────────────────────────────────────────────────────────

void VentanaLemon::crearContenido(Indice* indice, ProveedorIconos* iconos,
                                  Miniaturas* miniaturas) {
    m_indice = indice;
    m_iconos = iconos;

    // Dos cajas que recortan lo que hay dentro: al crecer la barra y el panel,
    // el contenido asoma en vez de salirse, igual que en la maqueta.
    m_cajaBarra = new QWidget(this);
    m_cajaBarra->setAttribute(Qt::WA_TranslucentBackground);
    m_opacidadBarra = new QGraphicsOpacityEffect(m_cajaBarra);
    m_opacidadBarra->setOpacity(0.0);
    m_cajaBarra->setGraphicsEffect(m_opacidadBarra);

    m_cajaPanel = new QWidget(this);
    m_cajaPanel->setAttribute(Qt::WA_TranslucentBackground);
    m_opacidadPanel = new QGraphicsOpacityEffect(m_cajaPanel);
    m_opacidadPanel->setOpacity(0.0);
    m_cajaPanel->setGraphicsEffect(m_opacidadPanel);

    // Nombres estables para poder senalarlos desde una prueba.
    //
    // Un selector que dijera «la tercera fila» se romperia en cuanto cambiara
    // el orden, y el orden depende de lo que usa cada uno. Con nombre no.
    m_campo = new CampoBusqueda(m_cajaBarra);
    m_campo->setObjectName(QStringLiteral("search"));
    m_engranaje = new BotonBarra(BotonBarra::Dibujo::Engranaje, m_cajaBarra);
    m_engranaje->setObjectName(QStringLiteral("settings-button"));
    m_engranaje->hide();  // sin preferencias que tocar no pinta nada
    connect(m_engranaje, &BotonBarra::pulsado, this, &VentanaLemon::abrirConfiguracion);

    // Y una cruz para volver de la sesión de comandos sin tener que saberse
    // Escape. Solo está mientras la sesión está abierta.
    m_salirSesion = new BotonBarra(BotonBarra::Dibujo::Cruz, m_cajaBarra);
    m_salirSesion->setObjectName(QStringLiteral("leave-session"));
    m_salirSesion->hide();
    m_salirSesion->setToolTip(T(Txt::atajo_salirSesionTitulo));
    m_salirSesion->setAccessibleName(T(Txt::atajo_salirSesionTitulo));
    connect(m_salirSesion, &BotonBarra::pulsado, this,
            &VentanaLemon::salirDeLaSesionPedido);
    m_pestanas = new BarraPestanas(m_cajaPanel);
    m_pestanas->setObjectName(QStringLiteral("tabs"));
    m_lista = new ListaResultados(iconos, m_cajaPanel);
    m_lista->setObjectName(QStringLiteral("list"));
    m_pie = new PieVentana(m_cajaPanel);
    m_pie->setObjectName(QStringLiteral("footer"));
    // La primera vez, esto tapa el panel entero. Nace escondido: la segunda vez
    // —y todas las demás— no aparece nunca.
    m_preparando_panel = new Preparando(m_cajaPanel);
    m_preparando_panel->setObjectName(QStringLiteral("preparing"));
    m_preparando_panel->hide();
    m_comandos = new VistaComandos(m_cajaPanel);
    m_comandos->setObjectName(QStringLiteral("commands"));
    m_comandos->hide();
    connect(m_comandos, &VistaComandos::ejecutarPedido, this,
            [this] { emit comandoPedido(consulta()); });
    // El panel de detalles solo existe si hay índice del que sacar los datos.
    if (indice) {
        m_detalles = new PanelDetalles(*indice, iconos, miniaturas, m_cajaPanel);
        m_detalles->setObjectName(QStringLiteral("details"));
        connect(m_detalles, &PanelDetalles::abrirPedido, this, &VentanaLemon::abrirPedido);
        connect(m_detalles, &PanelDetalles::favoritoAlternado, this,
                &VentanaLemon::favoritoAlternado);
    // El menu del clic derecho: la lista dice donde, la aplicacion decide que
    // cabe hacer. La ventana no sabe mover archivos, y no tiene por que.
    connect(m_lista, &ListaResultados::menuPedido, this,
            &VentanaLemon::menuPedido);
        connect(m_detalles, &PanelDetalles::desaparecio, this,
                &VentanaLemon::algoDesaparecio);
        connect(m_detalles, &PanelDetalles::aviso, this, &VentanaLemon::avisoPedido);
    }

    connect(m_campo, &CampoBusqueda::textEdited, this, [this](const QString& t) {
        emit consultaCambio(t);
    });
    // Con varias líneas la barra crece, igual que en la maqueta.
    connect(m_campo, &CampoBusqueda::altoCambio, this, [this] {
        recolocarContenido();
        update();
    });
    connect(m_campo, &CampoBusqueda::bajarPedido, this, [this] {
        // Dentro de la sesión, las flechas recorren el historial.
        if (m_modo == Modo::EnSesion) {
            emit comandoAnteriorPedido(-1);
            return;
        }
        m_lista->bajar();
        actualizarPie();
    });
    connect(m_campo, &CampoBusqueda::subirPedido, this, [this] {
        if (m_modo == Modo::EnSesion) {
            emit comandoAnteriorPedido(1);
            return;
        }
        m_lista->subir();
        actualizarPie();
    });
    connect(m_campo, &CampoBusqueda::copiarLaSalidaPedida, this, [this] {
        if (m_modo != Modo::EnSesion || !m_comandos) return;
        const QString todo = m_comandos->textoPlano();
        if (todo.isEmpty()) return;
        if (QClipboard* portapapeles = QGuiApplication::clipboard())
            portapapeles->setText(todo);
        emit avisoPedido(T(Txt::sesion_salidaCopiada));
    });
    connect(m_campo, &CampoBusqueda::cerrarPedido, this, [this] {
        // **Mientras se pide algo escrito, Escape cancela la pregunta**, no
        // cierra Lemon. Es el mismo caso que Enter: dos que atienden la misma
        // tecla y el de detras se lleva la ventana por delante.
        if (m_pidiendoTexto) {
            if (m_mensaje) emit m_mensaje->descartado();
            return;
        }
        // Con una macro corriendo, Escape la corta y no cierra nada.
        if (seLoLlevoLaMacro()) return;
        // Eligiendo dónde abrir algo, Escape se vuelve a la lista: quien lo
        // pulsa quiere deshacer el Ctrl+Enter, no irse de Lemon.
        if (m_modo == Modo::Destinos) {
            emit salirDeLaSesionPedido();
            return;
        }
        // Escape depende de dónde se esté: con la sesión de comandos abierta
        // corta lo que corra o la cierra, y solo entonces cierra Lemon.
        if (m_modo != Modo::Buscando) {
            emit salirDeLaSesionPedido();
            return;
        }
        ocultar();
    });
    connect(m_campo, &CampoBusqueda::aceptarConControlPedido, this, [this] {
        // Dentro del selector, Ctrl+Enter abre ahí y además se queda con ese
        // destino para ese tipo de archivo.
        if (m_modo == Modo::Destinos) {
            if (const Resultado* r = m_lista->elegido())
                emit abrirEnElDestinoPedido(r->destino, /*siempre=*/true);
            return;
        }
        // Y en la búsqueda, abre el selector para todo lo que esté marcado.
        if (m_modo != Modo::Buscando) return;
        const QList<Resultado> cuales = m_lista->todoLoElegido();
        if (!cuales.isEmpty()) emit destinoPedido(cuales);
    });

    connect(m_campo, &CampoBusqueda::aceptarPedido, this, [this] {
        // **Mientras se pide algo escrito, Enter es de la pregunta.**
        //
        // Sin esto lo atendían los dos: la pregunta se quedaba con la respuesta
        // y la busqueda de detrás abría lo que estuviera señalado, con lo que
        // Lemon se cerraba a mitad. Se veía como una pregunta que se contesta y
        // la ventana desaparece.
        if (m_pidiendoTexto) return;

        // Eligiendo dónde se abre algo, Enter lo abre ahí y ya está: la
        // próxima vez sube solo por haberlo usado, sin fijar nada.
        if (m_modo == Modo::Destinos) {
            if (const Resultado* r = m_lista->elegido())
                emit abrirEnElDestinoPedido(r->destino, /*siempre=*/false);
            return;
        }
        // En el portapapeles, Enter pega lo elegido. Y si se estaba editando,
        // guarda: de eso se encarga quien recibe la señal, que es el único que
        // sabe si había algo a medio editar.
        if (m_modo == Modo::Portapapeles) {
            if (const Resultado* r = m_lista->elegido()) emit abrirPedido(*r);
            return;
        }
        // Con la sesión abierta, o con el prefijo escrito, Enter ejecuta.
        if (m_modo != Modo::Buscando) {
            emit comandoPedido(consulta());
            return;
        }
        // Enter sin selección busca en la web; con selección, abre. Con varias
        // cosas marcadas, las abre todas.
        const QList<Resultado> marcados = m_lista->todoLoElegido();
        if (marcados.size() > 1) {
            for (const Resultado& r : marcados) emit abrirPedido(r);
            return;
        }
        if (const Resultado* r = m_lista->elegido()) {
            emit abrirPedido(*r);
            return;
        }
        const QString texto = consulta().trimmed();
        if (!texto.isEmpty()) emit abrirLaWebPedido(texto);
    });

    connect(m_lista, &ListaResultados::seleccionCambio, this, [this] {
        actualizarPie();
        abrirODerrarLosDetalles();

        // Con varias cosas marcadas, el pie dice cuántas: es lo único que
        // distingue «tengo tres elegidas» de «tengo una y he movido la vista».
        const int cuantos = m_lista->cuantosElegidos();
        if (cuantos > 1)
            m_pie->establecerResumen(
                F(Txt::pie_elegidos, cuantos).con(QStringLiteral("n"), cuantos));
    });
    connect(m_lista, &ListaResultados::abrirPedido, this, &VentanaLemon::abrirPedido);
    connect(m_lista, &ListaResultados::abrirLaWebPedido, this, [this] {
        emit abrirLaWebPedido(consulta().trimmed());
    });
    connect(m_lista, &ListaResultados::favoritoAlternado, this,
            &VentanaLemon::favoritoAlternado);
    connect(m_pestanas, &BarraPestanas::elegida, this, &VentanaLemon::pestanaCambio);

    // Del campo de texto al engranaje: la configuración también se alcanza con
    // el teclado, sin tener que ir a buscarla con el ratón.
    setTabOrder(m_campo, m_engranaje);
    setTabOrder(m_engranaje, m_lista);
}

void VentanaLemon::recolocarContenido() {
    const QRect barra = areaBarraCompleta().toAlignedRect();
    const QRect panel = areaPanelCompleto().toAlignedRect();

    // La caja de la barra se recorta al ancho que tenga ahora mismo.
    const QRect barraAhora = areaBarra().toAlignedRect();
    m_cajaBarra->setGeometry(barraAhora);
    // El texto empieza después de la lupa, que a su vez empieza después del
    // relleno: los primeros 24 px de la barra los tapa la rodaja.
    const int textoX =
        medida::barraRellenoIzquierda + medida::lupaLado + medida::lupaHueco;
    int textoDerecha = medida::barraRellenoDerecha;
    int derechaLibre = barra.width() - medida::barraRellenoDerecha;
    if (m_engranaje && !m_engranaje->isHidden()) {
        const QSize s = m_engranaje->sizeHint();
        derechaLibre -= s.width();
        m_engranaje->setGeometry(derechaLibre, (barra.height() - s.height()) / 2,
                                 s.width(), s.height());
        textoDerecha += s.width() + medida::lupaHueco;
    }
    if (m_salirSesion && !m_salirSesion->isHidden()) {
        const QSize s = m_salirSesion->sizeHint();
        derechaLibre -= s.width() + medida::lupaHueco;
        m_salirSesion->setGeometry(derechaLibre, (barra.height() - s.height()) / 2,
                                   s.width(), s.height());
        textoDerecha += s.width() + medida::lupaHueco;
    }
    const int altoDelTexto =
        m_campo ? qMax(qRound(tipo::campoBusquedaInterlinea), m_campo->altoQueNecesita())
                : qRound(tipo::campoBusquedaInterlinea);
    m_campo->setGeometry(textoX, medida::barraRellenoArriba,
                         qMax(10, barra.width() - textoX - textoDerecha), altoDelTexto);

    // Y la del panel, al alto que tenga. En un aviso no hay panel: solo la
    // barra con la frase.
    const QRect panelAhora = areaPanel().toAlignedRect();
    m_cajaPanel->setGeometry(panelAhora);
    // En modo aviso no hay panel… salvo cuando el aviso **pide algo**: ahí es
    // donde van los botones.
    m_cajaPanel->setVisible(m_modo != Modo::Aviso || m_preguntando);
    // La barra se esconde en modo aviso… salvo mientras se pide algo escrito,
    // que es justo cuando hace falta.
    if (m_campo)
        m_campo->setVisible(m_modo != Modo::Aviso || m_pidiendoTexto);
    if (m_engranaje) m_engranaje->setVisible(m_modo != Modo::Aviso && m_ajustes);

    const int anchoDentro = panel.width() - 2;
    m_pestanas->setGeometry(1, 1, anchoDentro, medida::pestanasAlto);
    m_pie->setGeometry(1, panel.height() - medida::pieAlto - 1, anchoDentro,
                       medida::pieAlto);
    // El panel de detalles se come parte del ancho al desplegarse.
    const int anchoDetalles = qRound(medida::detallesAncho * m_anchoDetalles);
    const int altoDentro =
        qMax(10, panel.height() - medida::pestanasAlto - medida::pieAlto - 2);
    m_lista->setGeometry(1, 1 + medida::pestanasAlto,
                         qMax(10, anchoDentro - anchoDetalles), altoDentro);
    // El mensaje que pide algo ocupa el panel entero: es lo único que hay
    // delante mientras está, y lo de detrás no se puede tocar.
    if (m_preparando_panel && m_preparando_panel->isVisible()) {
        m_preparando_panel->setGeometry(1, 1, qMax(10, anchoDentro),
                                        qMax(10, panel.height() - 2));
        m_preparando_panel->raise();
    }
    if (m_mensaje && m_mensaje->isVisible()) {
        m_mensaje->setGeometry(1, 1, qMax(10, anchoDentro),
                               qMax(10, panel.height() - 2));
        // Y **encima de todo lo demas**: las pestañas, la lista, los detalles y
        // el pie estan debajo y no se pueden tocar mientras esto espera.
        m_mensaje->raise();
    }

    if (m_detalles) {
        m_detalles->setGeometry(1 + anchoDentro - anchoDetalles,
                                1 + medida::pestanasAlto, medida::detallesAncho,
                                altoDentro);
        m_detalles->setVisible(anchoDetalles > 0);
    }

    // La sesión de comandos ocupa el mismo hueco que la lista de resultados.
    if (m_comandos) {
        m_comandos->setGeometry(1, 1 + medida::pestanasAlto, anchoDentro, altoDentro);
        // La sesion de comandos ocupa el panel entero, asi que solo se ve
        // cuando de verdad hay comandos delante.
        m_comandos->setVisible(m_modo == Modo::VistaPrevia
                               || m_modo == Modo::EnSesion);

        // La lista se ve buscando, en el portapapeles y eligiendo destino: en
        // los tres es una lista de cosas que se recorren con las flechas.
        //
        // Esto estaba escrito al reves -«todo menos buscar y el portapapeles»-
        // y por eso el selector de destinos de la fase A **no se veia**: al
        // pulsar Ctrl+Enter se escondia la lista y en su sitio aparecia el
        // panel de comandos, vacio. Lo cazó la primera prueba de interfaz que
        // se escribio.
        m_lista->setVisible(m_modo == Modo::Buscando
                            || m_modo == Modo::Portapapeles
                            || m_modo == Modo::Destinos);
    }

    // La configuración tapa el panel entero, pestañas y pie incluidos.
    if (m_config) {
        m_config->resize(panel.width() - 2, panel.height() - 2);
        m_config->move(m_config->x(), 1);
    }
}

void VentanaLemon::prepararConfiguracion(Ajustes* ajustes) {
    m_ajustes = ajustes;
    if (!ajustes) return;

    m_engranaje->show();
    if (!m_config) {
        m_config = new VistaConfiguracion(*ajustes, m_indice, m_iconos, m_cajaPanel);
        m_config->setObjectName(QStringLiteral("settings"));
        m_config->aplicarTema(m_tema);
        connect(m_config, &VistaConfiguracion::cerrada, this, [this] {
            m_campo->setFocus(Qt::OtherFocusReason);
            if (m_configCaducada) rehacerLaConfiguracion();
        });
        connect(m_config, &VistaConfiguracion::ajusteCambiado, this,
                &VentanaLemon::ajusteCambiado);
        connect(m_config, &VistaConfiguracion::revisionIndicePedida, this,
                &VentanaLemon::revisionIndicePedida);
        connect(m_config, &VistaConfiguracion::avisoPedido, this,
                &VentanaLemon::avisoPedido);
        connect(m_config, &VistaConfiguracion::macroDePruebaPedida, this,
                &VentanaLemon::macroDePruebaPedida);
        connect(m_config, &VistaConfiguracion::peticionDePruebaPedida, this,
                [this](const Peticion_API& cual) {
                    emit peticionDePruebaPedida(cual.nombre);
                });
    }
    recolocarContenido();
}

void VentanaLemon::rehacerLaConfiguracion() {
    if (!m_config) return;

    // Si están dentro, se apunta y se hace al salir.
    if (m_config->estaDentro()) {
        m_configCaducada = true;
        return;
    }
    m_configCaducada = false;
    VistaConfiguracion* vieja = m_config;
    m_config = nullptr;

    // **Y se le quita el nombre antes de tirarla.**
    //
    // `deleteLater` la deja viva hasta la siguiente vuelta del bucle de
    // eventos, y mientras tanto sigue contestando a quien busque por su nombre:
    // la nueva se monta y `findChild` devuelve la vieja, que ya no se ve. Se
    // veia como una configuracion que «esta en la ventana, pero no se ve».
    vieja->setObjectName(QString());
    // **Y a todo lo que lleva dentro.**
    //
    // Quitarle el nombre solo a ella no basta: `deleteLater` la deja viva hasta
    // la siguiente vuelta del bucle, y mientras tanto sus hijos siguen
    // contestando por su nombre. `findChild` devuelve el primero que encuentra,
    // que es el de la vieja porque llego antes: una prueba pulsaba un
    // interruptor de la pantalla que se estaba muriendo y leia su estado, no el
    // de la nueva. Verde midiendo un cadaver.
    const QList<QWidget*> dentro =
        vieja->findChildren<QWidget*>(QString(), Qt::FindChildrenRecursively);
    for (QWidget* w : dentro) w->setObjectName(QString());
    vieja->deleteLater();

    // **Y se monta la nueva en el acto.**
    //
    // Sin esto, `m_config` se quedaba en nulo y `abrirConfiguracion()` volvia
    // sin hacer nada: cambiabas el idioma -o llegaba una directiva- y el
    // engranaje dejaba de abrir hasta reiniciar Lemon, sin decir nada. Estaba
    // desde que se escribio el rehacer, y no lo cogia nadie porque ningun caso
    // volvia a entrar en la configuracion despues de rehacerla.
    prepararConfiguracion(m_ajustes);
}

void VentanaLemon::establecerModo(Modo modo) {
    if (m_modo == modo) return;
    m_modo = modo;

    if ((m_modo == Modo::Buscando || m_modo == Modo::Portapapeles) && m_comandos)
        m_comandos->limpiar();
    if (m_salirSesion) m_salirSesion->setVisible(m_modo == Modo::EnSesion);
    recolocarContenido();
    actualizarPie();
    update();
}

// ── el árbol de una respuesta ───────────────────────────────────
//
// **La misma lista de siempre**, con un nivel por fila. No hay visor nuevo, ni
// ventana aparte, ni un árbol de Qt con su propio aspecto: escribir filtra como
// filtra los resultados, las flechas pliegan, y Escape cierra.
void VentanaLemon::ensenarElArbol(const QJsonValue& que, const QString& cabecera) {
    m_cabeceraDelArbol = cabecera;
    m_arbol.poner(que);
    // La barra se queda vacía: lo que se escriba a partir de ahora **filtra el
    // árbol**, no busca archivos.
    limpiarConsulta();
    establecerModo(Modo::Respuesta);
    redibujarElArbol();
    if (m_lista) m_lista->ponerLaFila(m_cabeceraDelArbol.isEmpty() ? 0 : 1);
}

void VentanaLemon::redibujarElArbol() {
    if (!m_lista || !m_lista->modelo()) return;
    m_lista->modelo()->establecerArbol(m_arbol, m_cabeceraDelArbol);
}

void VentanaLemon::salirDelArbol() {
    if (m_modo != Modo::Respuesta) return;
    m_arbol.limpiar();
    m_cabeceraDelArbol.clear();
    establecerModo(Modo::Buscando);
    limpiarConsulta();
    emit consultaCambio(QString());
}

void VentanaLemon::volverAEmpezar() {
    establecerModo(Modo::Buscando);
    limpiarConsulta();
    if (m_lista) m_lista->quitarSeleccion();
    if (m_pestanas) m_pestanas->establecerActiva(Pestana::Todo);
    if (m_detalles) m_detalles->hide();
    if (m_config && m_config->estaDentro()) m_config->salir();
}

void VentanaLemon::establecerPistaDeComandos(const QString& pista) {
    QString limpio = pista.trimmed();
    if (limpio.endsWith(QLatin1Char(':'))) limpio.chop(1);
    if (!limpio.isEmpty()) m_prefijoComandos = limpio;
    if (m_comandos) m_comandos->establecerPrefijo(m_prefijoComandos);
    actualizarPie();
}

void VentanaLemon::abrirConfiguracion() {
    if (!m_config) return;
    if (m_config->estaDentro()) {
        m_config->salir();
        return;
    }
    recolocarContenido();
    m_config->entrar();
}

void VentanaLemon::actualizarPie() {
    if (m_modo == Modo::Portapapeles) {
        m_pie->establecerAtajos({
            {QStringLiteral("Enter"), T(Txt::atajo_pega)},
            {QStringLiteral("Ctrl+P"), T(Txt::atajo_fija)},
            {QStringLiteral("F2"), T(Txt::atajo_edita)},
            {T(Txt::tecla_suprimir), T(Txt::atajo_quita)},
        });
        return;
    }
    if (m_modo == Modo::EnSesion) {
        m_pie->establecerAtajos({
            {QStringLiteral("Enter"), T(Txt::atajo_ejecuta)},
            {QStringLiteral("Shift+Enter"), T(Txt::atajo_nuevaLinea)},
            {QStringLiteral("↑"), T(Txt::atajo_comandoAnterior)},
            {QStringLiteral("Ctrl+C"), T(Txt::atajo_copiaSalida)},
            {QStringLiteral("Esc"), T(Txt::atajo_salirSesion)},
        });
        m_pie->establecerResumen(T(Txt::pie_sesionActiva));
        return;
    }
    if (m_modo == Modo::Destinos) {
        m_pie->establecerAtajos({
            {QStringLiteral("Enter"), T(Txt::atajo_abreEn)},
            {QStringLiteral("Ctrl+Enter"), T(Txt::atajo_siempreAsi)},
            {QStringLiteral("Esc"), T(Txt::atajo_volverALista)},
        });
        return;
    }
    if (m_modo == Modo::Respuesta) {
        m_pie->establecerAtajos({
            {QStringLiteral("←→"), T(Txt::atajo_pliega)},
            {QStringLiteral("Ctrl+C"), T(Txt::atajo_copiaNodo)},
            {QStringLiteral("Esc"), T(Txt::atajo_cierraElArbol)},
        });
        m_pie->establecerResumen(m_cabeceraDelArbol);
        return;
    }
    if (m_modo == Modo::VistaPrevia) {
        m_pie->establecerAtajos({
            {QStringLiteral("Enter"), T(Txt::atajo_abreSesion)},
            {QStringLiteral("Shift+Enter"), T(Txt::atajo_nuevaLinea)},
            {QStringLiteral("Esc"), T(Txt::atajo_vuelveABuscar)},
        });
        m_pie->establecerResumen(m_prefijoComandos);
        return;
    }

    QList<QPair<QString, QString>> atajos;
    atajos.append({QStringLiteral("↑↓"), T(Txt::atajo_elegir)});

    QString queHaceEnter;
    if (m_lista->laWebEstaElegida()) {
        queHaceEnter = T(Txt::atajo_web);
    } else if (const Resultado* r = m_lista->elegido()) {
        // Una macro no se abre: se **ejecuta**, y el pie lo dice con esa
        // palabra. Y si va a preguntar antes, tambien lo dice: quien pulsa
        // Enter no tiene por que descubrirlo cuando ya lo pulso.
        if (r->esMacro())
            queHaceEnter = (r->macro.avisa ? F(Txt::pie_macroOjo) : F(Txt::pie_macro))
                               .con(QStringLiteral("que"), r->macro.nombre);
        else if (r->esAplicacion)
            queHaceEnter = F(Txt::atajo_abre).con(QStringLiteral("que"), r->app.nombre);
        else if (r->entrada.esCarpeta())
            queHaceEnter = T(Txt::atajo_abreCarpeta);
        else
            queHaceEnter = F(Txt::atajo_abre).con(QStringLiteral("que"), r->entrada.nombre);
    } else {
        queHaceEnter = T(Txt::atajo_web);
    }
    // Por letras, no por posiciones: cortar a mitad de un emoji deja un
    // símbolo roto, y hay escrituras donde una letra ocupa varias posiciones.
    queHaceEnter = Formato::recortar(queHaceEnter, 34);

    atajos.append({QStringLiteral("Enter"), queHaceEnter});
    atajos.append({QStringLiteral("Ctrl+Enter"), T(Txt::atajo_elegirDestino)});
    atajos.append({QStringLiteral("Ctrl+Clic"), T(Txt::atajo_varios)});
    m_pie->establecerAtajos(atajos);
}

QString VentanaLemon::consulta() const { return m_campo->text(); }

void VentanaLemon::establecerConsulta(const QString& texto) {
    m_campo->setText(texto);
    m_campo->moveCursor(QTextCursor::End);
}

void VentanaLemon::limpiarConsulta() {
    // Se limpia sin avisar de que cambió: dentro de la sesión, vaciar el campo
    // después de ejecutar no significa "vuelve a buscar".
    const QSignalBlocker sordo(m_campo);
    m_campo->clear();
    recolocarContenido();
    update();
}

Pestana VentanaLemon::pestanaActiva() const { return m_pestanas->activa(); }

// Un mensaje puesto **manda sobre la lista**.
//
// La lista se refresca sola por muchas razones -el vigilante ve moverse un
// archivo, una macro acaba de mover cien- y cada refresco reescribia el pie y
// devolvia la ventana al modo de buscar. Un mensaje que dice «me quedo hasta que
// me descartes» no puede caerse porque otra cosa pinte una lista detras.
//
// La lista se actualiza igual: cuando se descarte el mensaje, debajo esta lo
// ultimo, no lo de hace un rato.
void VentanaLemon::mostrarResultadosSinPerderLoElegido(const Resultados& resultados) {
    // Y mientras se prepara, **ninguna lista**. La aplicación ya no busca, pero
    // la lista se refresca sola por muchas razones —el vigilante ve moverse un
    // archivo, una macro acaba— y cualquiera de esas dejaría media lista debajo
    // del cartel. La promesa se guarda aquí, que es por donde pasan todas.
    if (m_preparando) return;
    m_lista->mostrarConservandoLoElegido(resultados, consulta().trimmed());
    if (m_modo == Modo::Aviso) return;
    trasMostrarResultados(resultados);
}

void VentanaLemon::mostrarResultados(const Resultados& resultados) {
    if (m_preparando) return;
    m_lista->mostrar(resultados, consulta().trimmed());
    if (m_modo == Modo::Aviso) return;
    trasMostrarResultados(resultados);
}

void VentanaLemon::trasMostrarResultados(const Resultados& resultados) {
    m_pestanas->establecerContadores(resultados.total(), resultados.totalAplicaciones,
                                     resultados.totalCarpetas + resultados.totalArchivos,
                                     resultados.totalFavoritos);

    const int cuantos = resultados.total();
    m_pie->establecerResumen(
        F(Txt::pie_resultados, cuantos).con(QStringLiteral("n"), cuantos));
    actualizarPie();
}


// ── geometría ───────────────────────────────────────────────────────────────

QRectF VentanaLemon::areaEscenario() const {
    return QRectF(medida::margenLateral, medida::margenSuperior, medida::escenarioAncho,
                  medida::escenarioAlto);
}

QRectF VentanaLemon::areaBarraCompleta() const {
    const QRectF e = areaEscenario();
    return QRectF(e.x() + medida::barraX, e.y() + medida::barraY, medida::barraAncho,
                  medida::barraAltoMinimo);
}

QRectF VentanaLemon::areaBarra() const {
    const QRectF b = areaBarraCompleta();
    // Crece hacia la derecha desde su borde izquierdo, que no se mueve.
    return QRectF(b.x(), b.y(), b.width() * m_anchoBarra, b.height());
}

QRectF VentanaLemon::areaPanelCompleto() const {
    const QRectF b = areaBarraCompleta();
    return QRectF(b.x(), b.bottom() + medida::panelSeparacion, medida::panelAncho,
                  medida::panelAlto);
}

QRectF VentanaLemon::areaPanel() const {
    const QRectF p = areaPanelCompleto();
    // Crece hacia abajo: su borde superior tampoco se mueve.
    return QRectF(p.x(), p.y(), p.width(), p.height() * m_altoPanel);
}

QRectF VentanaLemon::areaRodaja() const {
    const QRectF e = areaEscenario();
    const qreal t = m_apertura;
    const qreal lado = mezcla(medida::rodajaReposo, medida::rodajaAbierta, t);
    const qreal x = mezcla(medida::rodajaReposoX, medida::rodajaAbiertaX, t);
    const qreal y = mezcla(medida::rodajaReposoY, medida::rodajaAbiertaY, t);
    return QRectF(e.x() + x, e.y() + y, lado, lado);
}

QRect VentanaLemon::areaRodajaConHalo() const {
    const QRectF r = areaRodaja();
    const int alcance = medida::haloTamano / 2 + Rodaja::margenHalo();
    return QRectF(r.center().x() - alcance, r.center().y() - alcance, 2 * alcance,
                  2 * alcance)
        .toAlignedRect();
}

// ── animación ───────────────────────────────────────────────────────────────

void VentanaLemon::prepararAnimaciones() {
    m_animApertura = new QParallelAnimationGroup(this);

    auto propiedad = [this](const char* nombre, int ms, const QEasingCurve& curva,
                            int retardoMs) -> QAbstractAnimation* {
        auto* a = new QPropertyAnimation(this, nombre);
        a->setDuration(movimiento::duracion(ms));
        a->setEasingCurve(curva);
        a->setStartValue(0.0);
        a->setEndValue(1.0);
        if (retardoMs <= 0 || movimiento::movimientoReducido()) return a;

        auto* seq = new QSequentialAnimationGroup;
        seq->addPause(movimiento::duracion(retardoMs));
        seq->addAnimation(a);
        return seq;
    };

    // La rodaja se mueve al borde, encoge y rota.
    m_animApertura->addAnimation(
        propiedad("apertura", movimiento::rodajaMs, movimiento::curvaRodaja(), 0));
    // La barra crece de 0 a 568 hacia la derecha.
    m_animApertura->addAnimation(
        propiedad("anchoBarra", movimiento::barraMs, movimiento::curvaCrecer(), 0));
    // El panel crece en alto, con 60 ms de retardo.
    m_animApertura->addAnimation(propiedad("altoPanel", movimiento::panelMs,
                                           movimiento::curvaCrecer(),
                                           movimiento::panelRetardoMs));
    // El contenido de la barra aparece con 160 ms de retardo.
    m_animApertura->addAnimation(propiedad("opacidadContenido", movimiento::contenidoMs,
                                           QEasingCurve(QEasingCurve::Linear),
                                           movimiento::contenidoRetardoMs));

    // El panel lateral se despliega de 0 a 214 en 320 ms.
    m_animDetalles = new QPropertyAnimation(this, "anchoDetalles", this);
    m_animDetalles->setDuration(movimiento::duracion(movimiento::detallesMs));
    m_animDetalles->setEasingCurve(movimiento::curvaCrecer());
    connect(m_animDetalles, &QPropertyAnimation::valueChanged, this,
            [this] { recolocarContenido(); });

    m_latido = new QTimer(this);
    m_latido->setTimerType(Qt::PreciseTimer);
    m_latido->setInterval(kMsPorFotograma);
    connect(m_latido, &QTimer::timeout, this, &VentanaLemon::latido);
}

void VentanaLemon::arrancarApertura() {
    m_animApertura->stop();

    if (movimiento::movimientoReducido()) {
        // Sin transiciones: todo salta a su sitio de golpe.
        m_apertura = m_anchoBarra = m_altoPanel = m_opacidadContenido = 1.0;
        m_opacidadBarra->setOpacity(1.0);
        m_opacidadPanel->setOpacity(1.0);
        recolocarContenido();
        update();
        return;
    }

    m_apertura = m_anchoBarra = m_altoPanel = m_opacidadContenido = 0.0;
    m_anchoDetalles = 0.0;
    if (m_detalles) m_detalles->vaciar();
    m_opacidadBarra->setOpacity(0.0);
    m_opacidadPanel->setOpacity(0.0);
    recolocarContenido();
    m_reloj.restart();
    m_animApertura->start();
    m_latido->start();
}

void VentanaLemon::pararTodo() {
    m_animApertura->stop();
    m_animDetalles->stop();
    m_latido->stop();
    m_apertura = m_anchoBarra = m_altoPanel = m_opacidadContenido = 0.0;
    m_anchoDetalles = 0.0;
}

void VentanaLemon::latido() {
    const bool corriendo = m_animApertura->state() == QAbstractAnimation::Running;
    if (corriendo) {
        m_opacidadBarra->setOpacity(m_opacidadContenido);
        m_opacidadPanel->setOpacity(m_opacidadContenido);
        recolocarContenido();
        update();
    } else {
        // Ya abierta solo se mueven la rodaja y su halo.
        update(areaRodajaConHalo());
    }
}

void VentanaLemon::establecerApertura(qreal v) { m_apertura = v; }
void VentanaLemon::establecerAnchoBarra(qreal v) { m_anchoBarra = v; }
void VentanaLemon::establecerAltoPanel(qreal v) { m_altoPanel = v; }
void VentanaLemon::establecerOpacidadContenido(qreal v) { m_opacidadContenido = v; }
void VentanaLemon::establecerAnchoDetalles(qreal v) { m_anchoDetalles = v; }

void VentanaLemon::abrirODerrarLosDetalles() {
    if (!m_detalles) return;

    // Un clic muestra los detalles; sin nada elegido, se recogen.
    //
    // Los detalles son de lo que se puede mirar: un archivo, una carpeta, una
    // aplicación. Una cuenta resuelta, un comando de los de antes o una
    // búsqueda en la web no tienen nada que enseñar en ese panel.
    //
    // Y lo que copiaste, menos que nadie: **cada fila ya es su propio detalle**.
    // Enseñar ahí el tamaño y la fecha de algo que es un trozo de texto sería
    // ruido, y encima quitaría sitio a la lista.
    //
    // Un destino, igual: lo que se está mirando ahí es dónde abrir algo, no el
    // programa en sí.
    const Resultado* elegido = m_lista->elegido();
    const Resultado* r =
        (elegido && !elegido->esCuenta() && !elegido->esActividad()
         && !elegido->esHerramienta() && !elegido->esCopiado() && !elegido->esDestino()
         && elegido->clase != ClaseGrupo::Web)
            ? elegido
            : nullptr;
    if (r)
        m_detalles->mostrar(*r);
    else if (m_anchoDetalles <= 0.01)
        m_detalles->vaciar();

    const qreal destino = r ? 1.0 : 0.0;
    if (qFuzzyCompare(m_anchoDetalles + 1.0, destino + 1.0)) return;

    m_animDetalles->stop();
    m_animDetalles->setStartValue(m_anchoDetalles);
    m_animDetalles->setEndValue(destino);
    m_animDetalles->start();
}

// ── ciclo de vida ───────────────────────────────────────────────────────────

void VentanaLemon::establecerTransparencia(bool con) {
    if (m_transparencia == con) return;
    m_transparencia = con;
    update();
}

void VentanaLemon::establecerMonitor(const QString& donde) {
    // **`LEMON_MONITOR` manda sobre lo guardado.**
    //
    // No es una preferencia: es para las pruebas. La ventana de prueba aparece
    // de verdad, y con «cursor» —que es lo de fabrica— aparece justo encima de
    // donde esta trabajando quien lanzo la suite. Un clic suyo se lleva el foco
    // a mitad de un caso y la suite oscila sin que nada este mal.
    //
    // Lo miraba solo la herramienta de casos, escribiendo el ajuste en la
    // carpeta de datos del Lemon de prueba. Eso dejaba fuera **todo lo demas**:
    // el binario de pruebas unitarias y el banco montan sus propias ventanas sin
    // pasar por ahi, y seguian saliendo donde el puntero. Puesto aqui lo ve
    // cualquier proceso que abra una ventana, que es lo que hacia falta.
    static const QString impuesto =
        QString::fromLocal8Bit(qgetenv("LEMON_MONITOR")).trimmed();

    m_monitor = !impuesto.isEmpty()  ? impuesto
                : donde.isEmpty()    ? QStringLiteral("cursor")
                                     : donde;
    if (isVisible()) colocarEnPantalla();
}

QScreen* VentanaLemon::pantallaDelCursor() const {
    // "cursor" es lo de fábrica: Lemon aparece donde el usuario está mirando.
    if (m_monitor == QLatin1String("principal"))
        return QGuiApplication::primaryScreen();

    bool esNumero = false;
    const int cual = m_monitor.toInt(&esNumero);
    if (esNumero) {
        const QList<QScreen*> pantallas = QGuiApplication::screens();
        // La pantalla elegida puede haberse desconectado: entonces manda el
        // cursor otra vez, en vez de abrir en un sitio que no existe.
        if (cual >= 0 && cual < pantallas.size()) return pantallas.at(cual);
    }

    if (QScreen* s = QGuiApplication::screenAt(QCursor::pos())) return s;
    return QGuiApplication::primaryScreen();
}

void VentanaLemon::colocarEnPantalla() {
    const QScreen* pantalla = pantallaDelCursor();
    if (!pantalla) return;
    const QRect disponible = pantalla->availableGeometry();
    // Centrada en horizontal, pegada arriba: la ventana ya reserva sus 40 px.
    move(disponible.x() + (disponible.width() - width()) / 2, disponible.y());
}

void VentanaLemon::mostrar() {
    if (isVisible()) return;

    // Lemon suena al aparecer, y solo al aparecer.
    if (m_sonarAlAbrir && m_sonidoAbrir
        && m_sonidoAbrir->status() == QSoundEffect::Ready)
        m_sonidoAbrir->play();

    colocarEnPantalla();
    m_apertura = m_anchoBarra = m_altoPanel = m_opacidadContenido = 0.0;
    m_llegoATenerElFoco = false;
    show();
    raise();
    activateWindow();
    // El foco va al campo de texto, y la lista arranca sin nada elegido.
    m_campo->setFocus(Qt::ActiveWindowFocusReason);
    m_lista->quitarSeleccion();
    arrancarApertura();
    actualizarPie();
}

void VentanaLemon::ocultar() {
    // Esconder la ventana provoca el cambio de activación, que vuelve a llamar
    // aquí. Sin el pestillo, Lemon avisaría dos veces de que se ha cerrado.
    if (!isVisible() || m_cerrando) return;
    m_cerrando = true;
    hide();
    pararTodo();
    descartarSesion();
    m_cerrando = false;
    emit cerrada();
}

void VentanaLemon::alternar() { isVisible() ? ocultar() : mostrar(); }

void VentanaLemon::descartarSesion() {
    // Con la sesión de comandos abierta no se descarta nada.
    //
    // Cerrar la ventana es apartarla, no dar por terminado lo que se estaba
    // haciendo: la carpeta en la que se estaba, lo que ya se ejecutó y lo que
    // contestó siguen ahí al volver. Salir de la sesión se pide a propósito,
    // con Escape o con la cruz de la barra.
    if (m_modo == Modo::EnSesion) return;

    // Al cerrar no queda nada: ni texto, ni selección, ni pestaña elegida.
    m_campo->clear();
    m_lista->quitarSeleccion();
    if (m_detalles) m_detalles->vaciar();
    m_pestanas->establecerActiva(Pestana::Todo);
    if (m_config && m_config->estaDentro()) m_config->salir();
    emit consultaCambio(QString());
}

QRect VentanaLemon::zonaEnPantalla(Pieza cual) const {
    auto deWidget = [](const QWidget* w) {
        if (!w) return QRect();
        return QRect(w->mapToGlobal(QPoint(0, 0)), w->size());
    };
    switch (cual) {
        case Pieza::Barra:     return deWidget(m_cajaBarra);
        case Pieza::Pestanas:  return deWidget(m_pestanas);
        case Pieza::Lista:     return deWidget(m_lista);
        case Pieza::Engranaje: return deWidget(m_engranaje);
        case Pieza::Todo:      break;
    }
    // La ventana entera, pero sin el aire de la sombra: lo que se ve.
    const QRectF dentro = areaEscenario();
    return QRect(mapToGlobal(dentro.topLeft().toPoint()), dentro.size().toSize());
}

void VentanaLemon::prepararElSonido() {
    if (m_sonidoAbrir) return;
    m_sonidoAbrir = new QSoundEffect(this);
    m_sonidoAbrir->setSource(QUrl(QStringLiteral("qrc:/sonidos/abrir.wav")));
}

// ── el menú del clic derecho ────────────────────────────────
//
// Se monta una vez y se reusa. Vive colgado de la ventana —no del panel— para
// poder salirse de la lista si hace falta: un menú recortado por el borde del
// panel es un menú con acciones que no se pueden pulsar.
void VentanaLemon::ensenarElMenu(const QList<Accion>& acciones,
                                 const QPoint& dondeEnLaLista) {
    if (acciones.isEmpty() || !m_lista) return;

    if (!m_menu) {
        m_menu = new MenuDeAcciones(this);
        m_menu->aplicarTema(m_tema);
        connect(m_menu, &MenuDeAcciones::elegida, this,
                &VentanaLemon::delMenuPedido);
    }
    m_menu->abrirCon(acciones, m_lista->mapTo(this, dondeEnLaLista));
}

// ── el mensaje que pide algo ──────────────────────────────────
//
// **Espera, y no se va solo.** Un aviso que se fuera solo con un botón dentro
// sería un botón que desaparece mientras alguien lo lee.
//
// Se espera con un bucle de eventos anidado, como lo hacía el cuadro de Windows
// al que sustituye. La diferencia está en lo que se puede hacer mientras: un
// cuadro nativo se traga los eventos y deja la herramienta de pruebas sin poder
// dar un paso; esto es un widget de la ventana, y una tecla puesta en el reloj
// —`key: Enter --later 200`— llega igual. Eso es lo que convierte en
// automatizable todo lo que pregunta.
QString VentanaLemon::preguntarConAcciones(const QString& texto,
                                           const QStringList& acciones,
                                           const QString& segura, bool copiable) {
    // **Con la ventana cerrada no se abre para preguntar.** Regla 4: nada
    // interrumpe. Quien llame recibe vacío y decide, que es el mismo criterio
    // que se escribió para `ask` en la 2.2.
    if (!isVisible()) return {};
    // Ni dos a la vez: una torre de confirmaciones apiladas es peor que la
    // pregunta que se quería hacer.
    if (m_preguntando) return {};

    if (!m_mensaje) {
        m_mensaje = new MensajeConAcciones(m_cajaPanel);
        m_mensaje->aplicarTema(m_tema);
    }
    m_mensaje->establecer(texto, acciones, segura, copiable);

    const QString queDijoAntes = m_aviso;
    const Modo comoEstaba = m_modo;

    // **La barra se queda callada.** El texto va en el panel, con los botones
    // debajo: escribirlo tambien en la barra lo pintaba dos veces, uno encima de
    // otro, y eso es lo que se ve como un amasijo.
    m_aviso.clear();
    m_preguntando = true;
    // El aviso que hubiera puesto espera: el que pide algo manda.
    if (m_relojDelAviso) m_relojDelAviso->stop();
    // **Dentro de la configuración no se cambia de modo**: el mensaje se pone
    // encima de lo que se estaba mirando. Cambiar de modo escondería la
    // configuración entera para preguntar una cosa, y al volver habría que
    // buscar otra vez dónde se estaba.
    const bool dentroDeLaConfig = m_config && m_config->estaDentro();
    if (!dentroDeLaConfig) establecerModo(Modo::Aviso);
    m_mensaje->show();
    m_mensaje->raise();
    m_mensaje->setFocus(Qt::OtherFocusReason);
    recolocarContenido();
    update();

    QString elegida;
    bool contestado = false;
    QEventLoop espera;
    const auto conEsto = connect(m_mensaje, &MensajeConAcciones::elegida, this,
                                 [&](const QString& cual) {
                                     elegida = cual;
                                     contestado = true;
                                     espera.quit();
                                 });
    const auto oNada = connect(m_mensaje, &MensajeConAcciones::descartado, this,
                               [&] {
                                   contestado = true;
                                   espera.quit();
                               });
    // Y si la ventana se cierra —un clic fuera— **no se ejecuta nada**. Un
    // destructivo no se dispara por un clic mal dado ni por perder el foco.
    const auto oSeFue = connect(this, &VentanaLemon::cerrada, this, [&] {
        if (contestado) return;
        contestado = true;
        espera.quit();
    });

    espera.exec();
    disconnect(conEsto);
    disconnect(oNada);
    disconnect(oSeFue);

    m_preguntando = false;
    m_mensaje->hide();
    m_aviso = queDijoAntes;
    if (isVisible()) {
        if (!dentroDeLaConfig)
            establecerModo(comoEstaba == Modo::Aviso ? Modo::Buscando : comoEstaba);
        // El foco vuelve al campo: vive ahí, y el mensaje solo lo tomó prestado.
        if (m_campo) m_campo->setFocus(Qt::OtherFocusReason);
        recolocarContenido();
        update();
    }
    return elegida;
}

// Pedir algo escrito, **con la barra de siempre**.
//
// La barra ya es el campo de Lemon. Levantar un cuadro del sistema con su propia
// caja de texto era, además de un cuadro gris, un segundo sitio donde escribir
// dentro del mismo programa.
bool VentanaLemon::preguntarPorTexto(const QString& pregunta, QString* respuesta,
                                     const QString& valorInicial) {
    if (!isVisible() || m_preguntando) return false;

    if (!m_mensaje) {
        m_mensaje = new MensajeConAcciones(m_cajaPanel);
        m_mensaje->aplicarTema(m_tema);
    }
    m_mensaje->establecer(pregunta, {T(Txt::mensaje_aceptar), T(Txt::mensaje_cancelar)},
                          T(Txt::mensaje_cancelar), /*copiable=*/false);

    const Modo comoEstaba = m_modo;
    const QString loQueHabia = consulta();
    const bool dentroDeLaConfig = m_config && m_config->estaDentro();
    const QString avisoDeAntes = m_aviso;

    // La barra es **el campo donde se escribe la respuesta**: la pregunta va en
    // el panel. Pintar las dos cosas en el mismo sitio deja una encima de otra.
    m_aviso.clear();
    m_preguntando = true;
    m_pidiendoTexto = true;
    if (m_relojDelAviso) m_relojDelAviso->stop();
    if (!dentroDeLaConfig) establecerModo(Modo::Aviso);
    m_mensaje->show();
    m_mensaje->raise();
    recolocarContenido();

    // **La barra se queda visible y con el foco**: es donde se escribe.
    if (m_campo) {
        m_campo->setVisible(true);
        m_campo->raise();
        establecerConsulta(valorInicial);
        m_campo->setFocus(Qt::OtherFocusReason);
    }
    update();

    bool acepto = false;
    bool contestado = false;
    QEventLoop espera;
    const auto conEsto = connect(
        m_mensaje, &MensajeConAcciones::elegida, this, [&](const QString& cual) {
            acepto = cual == T(Txt::mensaje_aceptar);
            contestado = true;
            espera.quit();
        });
    const auto oNada = connect(m_mensaje, &MensajeConAcciones::descartado, this,
                               [&] { contestado = true; espera.quit(); });
    // Enter en la barra acepta, que es lo que hace cualquiera sin pensarlo.
    const auto conEnter = connect(m_campo, &CampoBusqueda::aceptarPedido, this, [&] {
        acepto = true;
        contestado = true;
        espera.quit();
    });
    const auto oSeFue = connect(this, &VentanaLemon::cerrada, this, [&] {
        if (contestado) return;
        contestado = true;
        espera.quit();
    });

    espera.exec();
    disconnect(conEsto);
    disconnect(oNada);
    disconnect(conEnter);
    disconnect(oSeFue);

    if (acepto && respuesta) *respuesta = consulta();

    m_preguntando = false;
    m_pidiendoTexto = false;
    m_aviso = avisoDeAntes;
    m_mensaje->hide();
    if (isVisible()) {
        if (!dentroDeLaConfig)
            establecerModo(comoEstaba == Modo::Aviso ? Modo::Buscando : comoEstaba);
        establecerConsulta(loQueHabia);
        if (m_campo) m_campo->setFocus(Qt::OtherFocusReason);
        recolocarContenido();
        update();
    }
    return acepto;
}

void VentanaLemon::avisarYDesaparecer(const QString& texto, int cuantoMs) {
    if (texto.isEmpty()) return;

    m_aviso = texto;
    m_avisoAbrioLaVentana = !isVisible();
    establecerModo(Modo::Aviso);

    if (!isVisible()) {
        mostrar();
    } else {
        recolocarContenido();
        update();
    }

    // Cero: se queda hasta que lo descarten.
    //
    // Un aviso de un segundo vale para «copiado», que es lo que uno acaba de
    // hacer y ya sabe. No vale para el resultado de una macro, que es algo que
    // hay que **leer**: si desaparece solo, quien la lanzó se queda sin saber
    // que hizo.
    if (m_relojDelAviso) m_relojDelAviso->stop();
    if (cuantoMs <= 0) return;

    if (!m_relojDelAviso) {
        m_relojDelAviso = new QTimer(this);
        m_relojDelAviso->setSingleShot(true);
        connect(m_relojDelAviso, &QTimer::timeout, this, [this] {
            if (m_modo != Modo::Aviso) return;
            irseComoVino();
        });
    }
    m_relojDelAviso->start(qMax(200, cuantoMs));
}

// Con una tecla o un clic. Es lo que hace que un aviso que se queda no sea una
// ventana atascada.
void VentanaLemon::olvidarElAviso() {
    if (m_relojDelAviso) m_relojDelAviso->stop();
    m_aviso.clear();
    if (m_modo == Modo::Aviso) establecerModo(Modo::Buscando);
}

bool VentanaLemon::descartarElAviso() {
    if (m_modo != Modo::Aviso) return false;
    if (m_relojDelAviso) m_relojDelAviso->stop();
    irseComoVino();
    return true;
}

// Cerrarse con la misma animacion de abrir, del reves.
//
// Un aviso que se abre con su curva y desaparece de golpe se ve mal, y ademas
// no hace falta nada nuevo: es la misma animacion andando hacia atras.
void VentanaLemon::irseComoVino() {
    if (!isVisible()) return;

    // **Si la ventana ya estaba abierta, no se cierra: se vuelve a buscar.**
    //
    // Un aviso de «copiado» aparece, lo dice y se va con Lemon detrás: la
    // ventana la abrió él. Pero el resultado de una macro sale con la ventana ya
    // abierta y con alguien delante trabajando; descartarlo cerraba Lemon
    // entero, y lo siguiente que hiciera esa persona no encontraba ventana.
    //
    // Se vio ejecutando dos macros seguidas: la segunda no llegaba a
    // enseñarse porque Lemon se había ido al leer la primera.
    if (!m_avisoAbrioLaVentana) {
        if (m_relojDelAviso) m_relojDelAviso->stop();
        m_aviso.clear();
        establecerModo(Modo::Buscando);
        // Y el foco vuelve a la barra. Mientras el aviso estaba puesto la barra
        // no se veia, asi que el foco se habia ido: sin esto se lee el
        // resultado y despues no se puede escribir.
        if (m_campo) m_campo->setFocus(Qt::OtherFocusReason);
        return;
    }

    if (movimiento::movimientoReducido() || !m_animApertura) {
        establecerModo(Modo::Buscando);
        ocultar();
        return;
    }

    m_animApertura->stop();
    m_animApertura->setDirection(QAbstractAnimation::Backward);

    // Se desengancha al terminar: esta conexion es solo para esta vez.
    auto* una = new QMetaObject::Connection;
    *una = connect(m_animApertura, &QAbstractAnimation::finished, this, [this, una] {
        disconnect(*una);
        delete una;
        m_animApertura->setDirection(QAbstractAnimation::Forward);
        m_latido->stop();
        establecerModo(Modo::Buscando);
        ocultar();
    });
    m_animApertura->start();
    m_latido->start();
}

void VentanaLemon::establecerMirandoElDisco(bool mirando, const QString& queCuenta) {
    if (m_pie) m_pie->establecerMirandoElDisco(mirando, queCuenta);
}

void VentanaLemon::establecerPreparando(bool preparando,
                                        const ProgresoEscaneo& estado) {
    m_preparando = preparando;
    if (!m_preparando_panel) return;

    m_preparando_panel->establecerProgreso(estado);
    m_preparando_panel->setVisible(preparando);
    if (preparando) m_preparando_panel->raise();
    // La lista y las pestañas no se esconden: se quedan detrás y el panel las
    // tapa, igual que hace el mensaje que pide algo. Así al acabar vuelve todo
    // a su sitio sin recolocar nada.
    recolocarContenido();
    update();
}

const Resultado* VentanaLemon::loElegido() const {
    return m_lista ? m_lista->elegido() : nullptr;
}

void VentanaLemon::decir(const QString& texto) {
    if (texto.isEmpty() || !m_pie) return;
    m_pie->establecerResumen(texto);
}

void VentanaLemon::aplicarTema(const Tema& tema) {
    m_tema = tema;
    m_campo->aplicarTema(tema);
    m_pestanas->aplicarTema(tema);
    m_lista->aplicarTema(tema);
    m_pie->aplicarTema(tema);
    if (m_preparando_panel) m_preparando_panel->aplicarTema(tema);
    if (m_detalles) m_detalles->aplicarTema(tema);
    if (m_engranaje) m_engranaje->aplicarTema(tema);
    if (m_salirSesion) m_salirSesion->aplicarTema(tema);
    if (m_config) m_config->aplicarTema(tema);
    if (m_mensaje) m_mensaje->aplicarTema(tema);
    if (m_menu) m_menu->aplicarTema(tema);
    update();
}

// ── eventos ─────────────────────────────────────────────────────────────────

// Con una macro corriendo, Escape la corta y la ventana se queda: es lo mismo
// que hace con un comando en marcha. Cerrar Lemon de paso seria esconder justo
// lo que acaba de pasar.
//
// Quien sabe si hay alguna es la aplicacion, no la ventana: aqui solo se
// pregunta.
bool VentanaLemon::seLoLlevoLaMacro() {
    bool seCorto = false;
    emit cortarLaMacroPedido(&seCorto);
    return seCorto;
}

void VentanaLemon::keyPressEvent(QKeyEvent* e) {
    // Las del portapapeles, solo dentro de el.
    if (m_modo == Modo::Portapapeles) {
        const bool conControl = e->modifiers().testFlag(Qt::ControlModifier);
        if (conControl && e->key() == Qt::Key_P) {
            emit fijarPedido();
            e->accept();
            return;
        }
        if (e->key() == Qt::Key_F2) {
            emit editarPedido();
            e->accept();
            return;
        }
        if (e->key() == Qt::Key_Delete) {
            emit quitarDelPortapapelesPedido();
            e->accept();
            return;
        }
    }

    // Con la configuración abierta, Escape vuelve a la búsqueda; no cierra
    // Lemon de golpe, que sería perder lo que se estaba mirando.
    if (e->key() == Qt::Key_Escape && m_config && m_config->estaDentro()) {
        m_config->salir();
        return;
    }
    // Un aviso puesto se descarta con **cualquier** tecla, no solo con Escape:
    // quien acaba de leerlo pulsa lo que sea para seguir.
    if (m_modo == Modo::Aviso) {
        e->accept();
        descartarElAviso();
        return;
    }

    // Sobre un árbol, Escape **cierra el árbol**, no Lemon. Cerrar del todo
    // sería perder lo que se acaba de traer, que es justo lo que se estaba
    // mirando.
    if (e->key() == Qt::Key_Escape && m_modo == Modo::Respuesta) {
        e->accept();
        emit arbolCerrado();
        salirDelArbol();
        return;
    }

    // Ctrl+C copia lo que esté señalado: el valor de una hoja, o la rama entera
    // con su sangría, que es lo que se pega en un ticket.
    //
    // **Va al portapapeles por la puerta de siempre**, y por eso pasa por las
    // reglas de la fase D2: si lo que se copia lleva algo reservado, no entra.
    // Una respuesta de una API es de los sitios donde más probable es que haya
    // un token dentro.
    if (m_modo == Modo::Respuesta && e->key() == Qt::Key_C
        && (e->modifiers() & Qt::ControlModifier)) {
        const int fila = m_lista ? m_lista->filaActual() : -1;
        const int nodo = m_cabeceraDelArbol.isEmpty() ? fila : fila - 1;
        const QString que = m_arbol.comoTexto(nodo);
        if (!que.isEmpty()) {
            e->accept();
            emit copiarDelArbolPedido(que);
            return;
        }
    }

    // Y las flechas pliegan y despliegan, que es lo que hace que sea un árbol.
    if (m_modo == Modo::Respuesta && m_lista
        && (e->key() == Qt::Key_Left || e->key() == Qt::Key_Right)) {
        const int fila = m_lista->filaActual();
        // La cabecera no es un nodo: se le descuenta para dar con el índice del
        // árbol. Sin esto se pliega siempre el de arriba.
        const int nodo = m_cabeceraDelArbol.isEmpty() ? fila : fila - 1;
        if (nodo >= 0 && m_arbol.plegar(nodo, e->key() == Qt::Key_Left)) {
            e->accept();
            redibujarElArbol();
            m_lista->ponerLaFila(fila);
            return;
        }
    }

    if (e->key() == Qt::Key_Escape) {
        e->accept();
        if (seLoLlevoLaMacro()) return;
        ocultar();
        return;
    }
    QWidget::keyPressEvent(e);
}

// ¿Lo que tiene el foco ahora mismo es algo de Lemon?
//
// Un menú desplegado, un cuadro de diálogo o un selector de carpeta le quitan
// la activación a la ventana. Si eso contara como "el usuario se fue a otra
// cosa", Lemon se escondería justo mientras alguien está eligiendo algo suyo,
// y quedaría un diálogo suelto sin su ventana detrás: parece que se ha colgado.
static bool algoNuestroTieneElFoco() {
    return QApplication::activePopupWidget() != nullptr
           || QApplication::activeModalWidget() != nullptr
           || QApplication::activeWindow() != nullptr;
}

void VentanaLemon::changeEvent(QEvent* e) {
    if (e->type() == QEvent::ActivationChange && isVisible()) {
        if (isActiveWindow()) {
            // Ya la tuvo alguna vez: a partir de ahora, perderla sí cierra.
            m_llegoATenerElFoco = true;
        } else if (m_llegoATenerElFoco && !algoNuestroTieneElFoco()) {
            // Un clic fuera le quita la activación: es la señal de cerrar.
            ocultar();
        }
        // Si nunca llegó a tenerla, no se cierra: al arrancar, Windows puede
        // negarle el primer plano a un programa que acaba de empezar, y sería
        // absurdo que la ventana se esfumara sin que nadie la haya visto.
    }
    QWidget::changeEvent(e);
}

// ── pintura ─────────────────────────────────────────────────────────────────

namespace {

void pintarVidrio(QPainter& p, const QRectF& area, const Tema& t, qreal si, qreal sd,
                  qreal id, qreal ii, bool transparente) {
    if (area.width() < 1.0 || area.height() < 1.0) return;

    for (const Sombra& s : {t.sombraLejana, t.sombraCercana})
        PintorSombra::pintar(p, area, si, sd, id, ii, s);

    const QPainterPath camino =
        rectanguloRedondeado(area.adjusted(0.5, 0.5, -0.5, -0.5), si, sd, id, ii);
    // Sin transparencia el vidrio se rellena opaco: nada de lo que hay debajo
    // asoma, y no hay que componer nada por fotograma.
    QColor fondo = t.panel;
    if (!transparente) fondo = t.solido;
    p.fillPath(camino, fondo);
    p.setPen(QPen(t.filo, 1.0));
    p.setBrush(Qt::NoBrush);
    p.drawPath(camino);
}

}  // namespace

void VentanaLemon::pintarRodaja(QPainter& p) const {
    const QRectF r = areaRodaja();
    const QPointF centro = r.center();
    const qreal densidad = devicePixelRatioF();

    const qreal segundos = m_reloj.isValid() ? m_reloj.elapsed() / 1000.0 : 0.0;
    const qreal giro =
        movimiento::movimientoReducido()
            ? 0.0
            : std::fmod(segundos / (movimiento::haloGiroMs / 1000.0), 1.0) * 360.0;

    // Con la sesión abierta el halo pasa de verde a azul: se ve de reojo que
    // Lemon ya no está buscando.
    QColor verde = m_modo == Modo::Buscando ? m_tema.cascara : m_tema.ps;
    verde.setAlphaF(0.5f);
    QColor amarillo = m_modo == Modo::Buscando ? m_tema.pulpa : m_tema.ps.lighter(140);
    amarillo.setAlphaF(0.42f);

    const QPixmap halo = Rodaja::halo(medida::haloTamano, densidad, verde, amarillo);
    if (!halo.isNull()) {
        p.save();
        p.translate(centro);
        p.rotate(giro);
        p.setOpacity(0.75);  // el halo de la maqueta va al 75 %
        const qreal lado = halo.width() / densidad;
        p.drawPixmap(QPointF(-lado / 2.0, -lado / 2.0), halo);
        p.restore();
    }

    qreal escala = 1.0;
    if (!movimiento::movimientoReducido()) {
        const qreal fase = std::fmod(segundos / (movimiento::respiracionMs / 1000.0), 1.0);
        const qreal onda = (1.0 - std::cos(fase * 2.0 * M_PI)) / 2.0;
        const qreal amplitud = (medida::rodajaRespiracion - 1.0) * (1.0 - m_apertura);
        escala = 1.0 + amplitud * onda;
    }
    const qreal angulo = medida::rodajaGiroAbierta * m_apertura;

    const int lado = qRound(r.width());
    const QPixmap rodaja = Rodaja::pixmap(lado, densidad);
    if (rodaja.isNull()) return;

    p.save();
    p.translate(centro);
    p.rotate(angulo);
    p.scale(escala, escala);
    p.drawPixmap(QPointF(-lado / 2.0, -lado / 2.0), rodaja);
    p.restore();
}

void VentanaLemon::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    // La barra no enseña su borde izquierdo: ahí se solapa la rodaja. Con la
    // sesión de comandos su borde se vuelve azul, que es la señal de que lo
    // que se escriba ya no busca: se ejecuta.
    Tema deLaBarra = m_tema;
    if (m_modo != Modo::Buscando) {
        QColor azul = m_tema.ps;
        azul.setAlphaF(0.42f);
        deLaBarra.filo = azul;
    }
    pintarVidrio(p, areaBarra(), deLaBarra, 0, medida::barraRadio, medida::barraRadio, 0,
                 m_transparencia);
    if (m_modo != Modo::Aviso || m_preguntando) {
        pintarVidrio(p, areaPanel(), m_tema, medida::panelRadio, medida::panelRadio,
                     medida::panelRadio, medida::panelRadio, m_transparencia);
    }

    // La lupa, a la izquierda del campo de texto.
    if (m_opacidadContenido > 0.01 && m_anchoBarra > 0.5) {
        const QRectF barra = areaBarraCompleta();
        p.save();
        p.setClipRect(areaBarra());
        p.setOpacity(m_opacidadContenido);
        const QPointF centro(barra.left() + medida::barraRellenoIzquierda
                                 + medida::lupaLado / 2.0,
                             barra.top() + medida::barraAltoMinimo / 2.0);

        if (m_modo == Modo::Aviso) {
            // Una marca de visto: lo que se avisa siempre es algo que ya pasó.
            p.setPen(QPen(m_tema.brote, 2.0, Qt::SolidLine, Qt::RoundCap,
                          Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            p.drawLine(centro + QPointF(-5, 0), centro + QPointF(-1.5, 4));
            p.drawLine(centro + QPointF(-1.5, 4), centro + QPointF(5.5, -4.5));
        } else if (m_modo == Modo::Buscando) {
            p.setPen(QPen(m_tema.cascara, 2.0));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(centro, 6.0, 6.0);
            p.drawLine(centro + QPointF(4.4, 4.4), centro + QPointF(8.4, 8.4));
        } else {
            // En vez de la lupa, el signo de que esto es una consola.
            p.setPen(m_tema.ps);
            p.setFont(Fuentes::datos(11.0));
            p.drawText(QRectF(centro.x() - medida::lupaLado / 2.0,
                              centro.y() - medida::lupaLado / 2.0, medida::lupaLado,
                              medida::lupaLado),
                       Qt::AlignCenter, QStringLiteral("❯"));
        }
        // Y la frase, donde estaría lo que se escribe.
        if (m_modo == Modo::Aviso && !m_aviso.isEmpty()) {
            const int textoX = medida::barraRellenoIzquierda + medida::lupaLado
                               + medida::lupaHueco;
            p.setFont(Fuentes::interfaz(tipo::campoBusqueda - 3.0));
            p.setPen(m_tema.texto);
            p.drawText(QRectF(barra.left() + textoX, barra.top(),
                              barra.width() - textoX - medida::barraRellenoDerecha,
                              medida::barraAltoMinimo),
                       Qt::AlignLeading | Qt::AlignVCenter, m_aviso);
        }
        p.restore();
    }

    pintarRodaja(p);
}

}  // namespace lemon
