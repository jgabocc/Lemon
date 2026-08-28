#include "VistaConfiguracion.h"

#include <QApplication>
#include <QDir>
#include <QFileDialog>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QVBoxLayout>

#include "OrdenesDeApi.h"
#include "lemon/FlujosGuardados.h"
#include "lemon/EjecutorDeFlujo.h"
#include "lemon/PeticionesGuardadas.h"
#include "OrdenesDeBase.h"
#include "Preguntar.h"
#include "lemon/Conexiones.h"
#include "ControlesConfig.h"
#include <QDesktopServices>
#include <QUrl>
#include <QLayout>
#include <QPushButton>
#include <QTimer>
#include "EditorDeFlujo.h"
#include "EditorDePeticion.h"
#include "Fuentes.h"
#include "PanelDeMacros.h"
#include "PiezasConfig.h"
#include "lemon/Ajustes.h"
#include "lemon/Destinos.h"
#include "lemon/Exclusiones.h"
#include "lemon/Indice.h"
#include "lemon/plataforma/IntegracionWindows.h"
#include "lemon/plataforma/Volumenes.h"
#include "lemon/Textos.h"

namespace lemon {

namespace {

// El alto de la cabecera: título, subtítulo y la línea de abajo.
// Lo que ocupa el titulo con su subtitulo, sin contar las pestanas.
int altoDelTitulo() {
    const QFontMetrics grande(Fuentes::display(tipo::configTitulo, QFont::DemiBold));
    const QFontMetrics chica(Fuentes::interfaz(tipo::configSubtitulo));
    return medida::configCabeceraArriba + grande.height() + 2 + chica.height();
}

int altoDeLaCabecera(int altoPestanas) {
    return altoDelTitulo() + medida::configPestanasHueco + altoPestanas
           + medida::configCabeceraAbajo + 1;
}

}  // namespace

VistaConfiguracion::VistaConfiguracion(Ajustes& ajustes, Indice* indice,
                                       ProveedorIconos* iconos, QWidget* padre)
    : QWidget(padre), m_ajustes(ajustes), m_indice(indice), m_iconos(iconos) {
    setFocusPolicy(Qt::StrongFocus);
    construir();
    m_pestanas->elegir(QStringLiteral("general"), /*avisando=*/false);
    mostrarPestana(QStringLiteral("general"));
    hide();
}

// ── armazón ─────────────────────────────────────────────────────────────────

int VistaConfiguracion::altoCabecera() const {
    return altoDeLaCabecera(m_pestanas ? m_pestanas->sizeHint().height() : 0);
}

void VistaConfiguracion::anadir(QWidget* w) {
    // La línea divisoria va *entre* filas: la primera de cada grupo no la
    // lleva, que ya la separa el título.
    if (auto* fila = qobject_cast<FilaAjuste*>(w)) {
        fila->establecerConLinea(!m_primeraDelGrupo);
        m_primeraDelGrupo = false;
    }
    m_columna->addWidget(w);
    m_dePestana.append({m_pestanaActual, w});
}

void VistaConfiguracion::empezarPestana(const QString& cual) { m_pestanaActual = cual; }

void VistaConfiguracion::mostrarPestana(const QString& cual) {
    m_pestanaActual = cual;

    // **Y la pestaña de arriba se entera.**
    //
    // Pulsar una avisa y esto la atiende, pero cambiar de pestaña **por código**
    // —desde una orden, o al abrir la configuración en una concreta— dejaba el
    // selector señalando la de antes: se veía «General» encendido con las macros
    // debajo, que es una ventana diciendo dos cosas a la vez.
    //
    // Sin avisar, que si no vuelve aquí dando vueltas.
    if (m_pestanas && m_pestanas->elegido() != cual)
        m_pestanas->elegir(cual, /*avisando=*/false);

    // La lista de macros se relee al entrar en su pestaña.
    //
    // Se pueden guardar desde la consola con la configuración abierta, y una
    // lista que se lee una vez al construir el panel enseña lo de hace media
    // hora sin decir que está vieja.
    if (cual == QLatin1String("macros") && m_macros) m_macros->recargar();

    for (const auto& par : m_dePestana) par.second->setVisible(par.first == cual);
    if (m_area && m_area->verticalScrollBar())
        m_area->verticalScrollBar()->setValue(0);
}

TituloGrupo* VistaConfiguracion::grupo(const QString& texto) {
    m_primeraDelGrupo = true;
    auto* g = new TituloGrupo(texto, m_cuerpo);
    anadir(g);
    return g;
}

FilaAjuste* VistaConfiguracion::filaInterruptor(const QString& clave,
                                                const QString& titulo,
                                                const QString& explicacion) {
    auto* sw = new Interruptor;
    // Con el nombre de su ajuste dentro: `switch-search.permissions`. Sin eso un
    // caso tendria que acertarle con el raton a un interruptor concreto, y una
    // prueba que depende de donde cae un pixel deja de probar lo que dice en
    // cuanto cambia el alto de una fila.
    sw->setObjectName(QStringLiteral("switch-") + clave);
    sw->establecer(m_ajustes.activo(clave), /*avisando=*/false);
    auto* fila = new FilaAjuste(titulo, explicacion, sw, m_cuerpo);
    connect(sw, &Interruptor::cambiado, this,
            [this, clave](bool v) { guardar(clave, v); });
    m_interruptores.insert(clave, sw);

    // **Lo que fija la empresa se ve, y se ve que no se puede tocar.**
    //
    // Deshabilitado y con una frase llana debajo, no escondido: una opción que
    // desaparece parece un fallo del programa, y quien la busca acaba abriendo
    // un ticket. Una que está y no se deja tocar dice quién manda.
    if (m_ajustes.fijadoPorPolitica(clave)) {
        sw->setEnabled(false);
        sw->setObjectName(QStringLiteral("switch-") + clave
                          + QStringLiteral("-por-politica"));
        fila = new FilaAjuste(titulo,
                              explicacion.isEmpty()
                                  ? T(Txt::config_loDecideTuEmpresa)
                                  : explicacion + QStringLiteral("  ")
                                        + T(Txt::config_loDecideTuEmpresa),
                              sw, m_cuerpo);
    }

    anadir(fila);
    return fila;
}

FilaAjuste* VistaConfiguracion::filaSegmentado(
    const QString& clave, const QString& titulo, const QString& explicacion,
    const QList<QPair<QString, QString>>& opciones) {
    auto* seg = new Segmentado;
    seg->establecerOpciones(opciones);
    seg->elegir(m_ajustes.texto(clave), /*avisando=*/false);
    auto* fila = new FilaAjuste(titulo, explicacion, seg, m_cuerpo);
    connect(seg, &Segmentado::elegida, this,
            [this, clave](const QString& v) { guardar(clave, v); });
    m_segmentados.insert(clave, seg);
    anadir(fila);
    return fila;
}

FilaAjuste* VistaConfiguracion::filaPastilla(const QString& titulo,
                                             const QString& explicacion,
                                             Pastilla** fuera) {
    auto* p = new Pastilla;
    auto* fila = new FilaAjuste(titulo, explicacion, p, m_cuerpo);
    if (fuera) *fuera = p;
    anadir(fila);
    return fila;
}

void VistaConfiguracion::construir() {
    m_area = new QScrollArea(this);
    m_area->setFrameShape(QFrame::NoFrame);
    m_area->setWidgetResizable(true);
    m_area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    // Siempre puesta: aquí siempre hay más de lo que cabe, y así el ancho útil
    // no cambia al desplazarse ni hay que adivinarlo.
    m_area->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    // Aquí no hay vidrio: se lee mucho texto pequeño, así que el fondo es
    // sólido. Lo pinta el propio área, que es quien tapa esta parte.
    m_area->setAutoFillBackground(true);
    m_area->viewport()->setAutoFillBackground(true);

    m_pestanas = new Segmentado(this);
    m_pestanas->establecerOpciones({
        {T(Txt::config_general), QStringLiteral("general")},
        {T(Txt::config_busqueda), QStringLiteral("busqueda")},
        {T(Txt::config_comandos), QStringLiteral("comandos")},
        {T(Txt::config_favoritos), QStringLiteral("favoritos")},
        {T(Txt::config_windows), QStringLiteral("windows")},
        {T(Txt::config_macros), QStringLiteral("macros")},
        {T(Txt::config_datos), QStringLiteral("datos")},
        {T(Txt::config_ayuda), QStringLiteral("ayuda")},
    });
    connect(m_pestanas, &Segmentado::elegida, this,
            [this](const QString& v) { mostrarPestana(v); });

    m_cuerpo = new QWidget;
    m_cuerpo->setAutoFillBackground(true);
    m_columna = new QVBoxLayout(m_cuerpo);
    m_columna->setContentsMargins(0, 0, 0, 16);
    m_columna->setSpacing(0);

    // ── Inicio ──────────────────────────────────────────────────────────
    empezarPestana(QStringLiteral("general"));
    grupo(T(Txt::config_inicio));
    filaInterruptor(QStringLiteral("startup.enabled"),
                    T(Txt::config_arranque), T(Txt::config_arranque_detalle));
    filaInterruptor(QStringLiteral("tray.visible"),
                    T(Txt::config_bandeja), T(Txt::config_bandeja_detalle));
    m_atajo = new Segmentado;
    m_atajo->establecerOpciones(
        {{T(Txt::config_atajo_alt), QStringLiteral("Alt+Space")},
         {T(Txt::config_atajo_ctrl), QStringLiteral("Ctrl+Shift+Space")},
         {T(Txt::config_atajo_otro), QStringLiteral("otro")}});
    anadir(new FilaAjuste(
        T(Txt::config_abrirLemon), T(Txt::config_abrirLemon_detalle),
        m_atajo, m_cuerpo));
    connect(m_atajo, &Segmentado::elegida, this, &VistaConfiguracion::elegirAtajo);

    // ── Apariencia ──────────────────────────────────────────────────────
    empezarPestana(QStringLiteral("general"));
    grupo(T(Txt::config_apariencia));
    filaSegmentado(QStringLiteral("theme"), T(Txt::config_tema),
                   T(Txt::config_tema_detalle),
                   {{T(Txt::config_tema_oscuro), QStringLiteral("dark")},
                    {T(Txt::config_tema_claro), QStringLiteral("light")},
                    {T(Txt::config_tema_auto), QStringLiteral("auto")}});

    // El idioma de la ventana. Lo que sale por la consola no cambia con
    // esto: eso es contrato y va siempre en inglés.
    filaSegmentado(QStringLiteral("ui.language"), T(Txt::config_idioma),
                   T(Txt::config_idioma_detalle),
                   {{T(Txt::config_idioma_auto), QStringLiteral("auto")},
                    {T(Txt::config_idioma_en), QStringLiteral("en")},
                    {T(Txt::config_idioma_es), QStringLiteral("es")}});
    filaInterruptor(QStringLiteral("transparency"), T(Txt::config_transparencia),
                    T(Txt::config_transparencia_detalle));
    filaInterruptor(QStringLiteral("sound.enabled"), T(Txt::config_sonido),
                    T(Txt::config_sonido_detalle));
    filaPastilla(T(Txt::config_monitor), T(Txt::config_monitor_detalle), &m_monitor);
    connect(m_monitor, &Pastilla::pulsada, this, &VistaConfiguracion::elegirMonitor);

    // ── Búsqueda ────────────────────────────────────────────────────────
    // ── Ayuda ───────────────────────────────────────
    //
    // **Una pestaña, no un enlace escondido.** Lo que no se ve no existe: quien
    // no sabe que hay ayuda no la busca, y quien no sabe que existen los
    // prefijos tampoco.
    //
    // Y la pestaña explica **qué se va a abrir** antes de abrirlo, porque lo que
    // se abre es el navegador, y un navegador que aparece solo hace pensar en
    // internet. Esto no está en internet: se genera aquí, con esta versión, y
    // vive en este disco.
    empezarPestana(QStringLiteral("ayuda"));
    grupo(T(Txt::config_ayuda));
    filaPastilla(T(Txt::config_ayudaAbrir), T(Txt::config_ayudaAbrir_detalle),
                 &m_abrirAyuda);
    m_abrirAyuda->setObjectName(QStringLiteral("help-open"));
    m_abrirAyuda->establecerTexto(T(Txt::config_ayudaBoton));
    connect(m_abrirAyuda, &Pastilla::pulsada, this,
            &VistaConfiguracion::abrirLaAyuda);

    // Dos filas que solo explican: sin control a la derecha, porque no hay nada
    // que tocar. El hueco del control lleva un widget vacio, que es lo que la
    // fila espera.
    auto* deLoLocal = new FilaAjuste(T(Txt::config_ayudaLocal),
                                     T(Txt::config_ayudaLocal_detalle),
                                     new QWidget(m_cuerpo), m_cuerpo);
    deLoLocal->setObjectName(QStringLiteral("help-local"));
    anadir(deLoLocal);

    auto* deLaVersion = new FilaAjuste(T(Txt::config_ayudaQueTrae),
                                       T(Txt::config_ayudaQueTrae_detalle),
                                       new QWidget(m_cuerpo), m_cuerpo);
    deLaVersion->setObjectName(QStringLiteral("help-version"));
    anadir(deLaVersion);

    empezarPestana(QStringLiteral("busqueda"));
    grupo(T(Txt::config_busqueda));
    filaInterruptor(QStringLiteral("search.appsFirst"),
                    T(Txt::config_appsPrimero), T(Txt::config_appsPrimero_detalle));
    filaInterruptor(QStringLiteral("search.wildcards"),
                    T(Txt::config_comodines), T(Txt::config_comodines_detalle));
    filaInterruptor(QStringLiteral("search.content"),
                    T(Txt::config_contenido), T(Txt::config_contenido_detalle));
    filaInterruptor(QStringLiteral("search.web"), T(Txt::config_web), T(Txt::config_web_detalle));
    filaPastilla(T(Txt::config_navegador), T(Txt::config_navegador_detalle),
                 &m_navegador);
    connect(m_navegador, &Pastilla::pulsada, this, &VistaConfiguracion::elegirNavegador);

    // ── Comandos ────────────────────────────────────────────────────────
    empezarPestana(QStringLiteral("comandos"));
    grupo(T(Txt::config_comandos));
    filaInterruptor(QStringLiteral("ps.enabled"),
                    T(Txt::config_ps), T(Txt::config_ps_detalle));
    // El prefijo se enseña, pero no se cambia desde aquí: es lo que hay que
    // escribir para que Lemon sepa que eso es un comando, y cambiarlo por
    // error dejaría los comandos sin puerta. Quien de verdad lo necesite lo
    // tiene en «lemon config set ps.prefix».
    filaPastilla(T(Txt::config_prefijo), T(Txt::config_prefijo_detalle), &m_prefijo);
    m_prefijo->establecerSoloLectura(true);
    filaInterruptor(QStringLiteral("ps.confirm"),
                    T(Txt::config_confirmar), T(Txt::config_confirmar_detalle));
    filaInterruptor(QStringLiteral("ps.history"), T(Txt::config_historial), T(Txt::config_historial_detalle));

    // ── Con qué se abre cada cosa ───────────────────────────────────────
    //
    // No se añaden reglas desde aquí: se ponen abriendo algo con Ctrl+Enter y
    // diciendo «siempre este», que es cuando uno sabe lo que quiere. Aquí se
    // ven las que hay y se quitan.
    empezarPestana(QStringLiteral("windows"));
    grupo(T(Txt::config_conQueSeAbre))->setToolTip(T(Txt::config_conQueSeAbre_detalle));
    {
        auto* reglas = new Chapas(m_cuerpo);
        m_reglas = reglas;
        anadir(reglas);
        connect(reglas, &Chapas::quitada, this, [this](const QString& texto, bool) {
            if (!m_indice) return;
            // La chapa dice «psd → GIMP»; lo que se quita es la regla de esa
            // extensión.
            const QString ext = texto.section(QStringLiteral(" → "), 0, 0).trimmed();
            if (ext.isEmpty()) return;
            if (!m_indice->olvidarAsociacion(ext)) return;
            refrescarLasReglas();
            emit avisoPedido(
                F(Txt::config_reglaQuitada).con(QStringLiteral("ext"), ext));
        });
    }

    // ── Integración con Windows ─────────────────────────────────────────
    empezarPestana(QStringLiteral("windows"));
    grupo(T(Txt::config_integracion));
    filaInterruptor(QStringLiteral("windows.contextMenu"),
                    T(Txt::config_menuContextual), T(Txt::config_menuContextual_detalle));
    filaInterruptor(QStringLiteral("windows.respectAssoc"),
                    T(Txt::config_asociaciones), T(Txt::config_asociaciones_detalle));

    // ── Favoritos ───────────────────────────────────────────────────────
    empezarPestana(QStringLiteral("favoritos"));
    grupo(T(Txt::config_favoritos));
    filaSegmentado(QStringLiteral("favorites.order"), T(Txt::config_orden),
                   T(Txt::config_orden_detalle),
                   {{T(Txt::config_orden_manual), QStringLiteral("manual")},
                    {T(Txt::config_orden_usados), QStringLiteral("usados")},
                    {T(Txt::config_orden_alfabetico), QStringLiteral("alfabetico")}});
    filaInterruptor(QStringLiteral("favorites.showOnOpen"),
                    T(Txt::config_favoritos_alAbrir), QString());

    m_favoritos = new ListaFavoritos(m_indice, m_iconos, m_cuerpo);
    anadir(m_favoritos);
    connect(m_favoritos, &ListaFavoritos::quitado, this, [this](const QString& ruta) {
        if (m_indice) m_indice->quitarFavorito(ruta);
        emit ajusteCambiado(QStringLiteral("favoritos"), ruta);
    });
    connect(m_favoritos, &ListaFavoritos::aliasPedido, this,
            [this](const QString& ruta, const QString& ahora) {
                if (!m_indice) return;
                QString nuevo;
    const bool acepto = Preguntar::porTexto(T(Txt::config_nombreCorto_detalle), &nuevo, ahora);
                if (!acepto) return;

                // Vacío quiere decir quitarlo.
                for (const QString& viejo : m_indice->aliasDe(ruta))
                    m_indice->quitarAlias(viejo);
                if (!nuevo.trimmed().isEmpty()) m_indice->ponerAlias(nuevo, ruta);

                m_favoritos->recargar();
                emit ajusteCambiado(QStringLiteral("favoritos"), nuevo);
            });

    connect(m_favoritos, &ListaFavoritos::reordenados, this, [this] {
        if (!m_indice) return;
        const QStringList orden = m_favoritos->rutas();
        for (int i = 0; i < orden.size(); ++i) m_indice->moverFavorito(orden.at(i), i);
        emit ajusteCambiado(QStringLiteral("favoritos"), orden.size());
    });

    // ── Macros ──────────────────────────────────────────────────────────
    //
    // `MACROS.md` §8: la lista, qué permisos tiene cada una, editarla y
    // quitarla. Y el editor dentro, que es donde alguien escribe código dentro
    // de un producto por el que paga.
    empezarPestana(QStringLiteral("macros"));
    grupo(T(Txt::config_macros));
    m_macros = new PanelDeMacros(m_indice, m_cuerpo);
    anadir(m_macros);
    connect(m_macros, &PanelDeMacros::probarPedido, this,
            &VistaConfiguracion::macroDePruebaPedida);
    connect(m_macros, &PanelDeMacros::cambiaron, this, [this] {
        emit ajusteCambiado(QStringLiteral("macros"), m_macros->cuantas());
    });

    // ── Contenido indexado ──────────────────────────────────────────────
    // ── las bases de datos (fase G) ─────────────────────────
    //
    // Una por defecto y las que hagan falta. **La contraseña no vive aquí**: se
    // saca de la cadena al guardarla y va al Almacén de Windows; lo que queda
    // escrito es su nombre.
    empezarPestana(QStringLiteral("datos"));
    grupo(T(Txt::config_conexiones));
    filaPastilla(T(Txt::config_conexiones), T(Txt::config_conexiones_detalle),
                 &m_anadirConexion);
    m_anadirConexion->setObjectName(QStringLiteral("db-add"));
    m_anadirConexion->establecerTexto(T(Txt::config_anadirConexion));
    connect(m_anadirConexion, &Pastilla::pulsada, this,
            &VistaConfiguracion::anadirUnaConexion);

    m_dondeVanLasConexiones = new QWidget(m_cuerpo);
    m_dondeVanLasConexiones->setObjectName(QStringLiteral("db-list"));
    auto* columnaDeConexiones = new QVBoxLayout(m_dondeVanLasConexiones);
    columnaDeConexiones->setContentsMargins(0, 0, 0, 0);
    columnaDeConexiones->setSpacing(0);
    anadir(m_dondeVanLasConexiones);
    rehacerLasConexiones();

    // ── las peticiones a APIs (fase F) ────────────────────────
    //
    // Los entornos, los juegos de cabeceras y las peticiones guardadas. **Ni un
    // token aquí dentro**: lo que se guarda es el nombre de la credencial, y el
    // valor vive en el Almacén de Windows.
    grupo(T(Txt::config_peticiones));
    filaPastilla(T(Txt::config_entornos), T(Txt::config_entornos_detalle),
                 &m_anadirEntorno);
    m_anadirEntorno->setObjectName(QStringLiteral("api-env-add"));
    m_anadirEntorno->establecerTexto(T(Txt::config_anadirEntorno));
    connect(m_anadirEntorno, &Pastilla::pulsada, this,
            &VistaConfiguracion::anadirUnEntorno);

    m_dondeVanLosEntornos = new QWidget(m_cuerpo);
    m_dondeVanLosEntornos->setObjectName(QStringLiteral("api-env-list"));
    auto* columnaDeEntornos = new QVBoxLayout(m_dondeVanLosEntornos);
    columnaDeEntornos->setContentsMargins(0, 0, 0, 0);
    columnaDeEntornos->setSpacing(0);
    anadir(m_dondeVanLosEntornos);

    filaPastilla(T(Txt::config_peticiones), T(Txt::config_peticiones_detalle),
                 &m_anadirPeticion);
    m_anadirPeticion->setObjectName(QStringLiteral("api-add"));
    m_anadirPeticion->establecerTexto(T(Txt::config_anadirPeticion));
    connect(m_anadirPeticion, &Pastilla::pulsada, this,
            &VistaConfiguracion::anadirUnaPeticion);

    m_dondeVanLasPeticiones = new QWidget(m_cuerpo);
    m_dondeVanLasPeticiones->setObjectName(QStringLiteral("api-list"));
    auto* columnaDePeticiones = new QVBoxLayout(m_dondeVanLasPeticiones);
    columnaDePeticiones->setContentsMargins(0, 0, 0, 0);
    columnaDePeticiones->setSpacing(0);
    anadir(m_dondeVanLasPeticiones);

    // ── y el editor, por partes ─────────────────────────────
    //
    // Antes una peticion se creaba escribiendo el bloque entero en un cuadro de
    // texto: eso es un archivo con otro nombre, y obliga a saberse un formato
    // antes de poder mandar nada. Nace escondido: aparece al crear o al editar.
    m_editorDePeticion = new EditorDePeticion(m_cuerpo);
    m_editorDePeticion->hide();
    anadir(m_editorDePeticion);
    connect(m_editorDePeticion, &EditorDePeticion::cancelado, this,
            [this] { cerrarElEditorDePeticion(); });
    connect(m_editorDePeticion, &EditorDePeticion::guardarPedido, this,
            &VistaConfiguracion::guardarLaPeticion);
    connect(m_editorDePeticion, &EditorDePeticion::probarPedido, this,
            [this](const Peticion_API& cual) { emit peticionDePruebaPedida(cual); });

    rehacerLasPeticiones();

    // ── los flujos ──────────────────────────────────────────
    //
    // Van los ultimos de la pestaña a proposito: un flujo encadena lo de
    // arriba —una consulta, una peticion, una macro—, asi que se arma cuando ya
    // existen las piezas. Ponerlo antes seria enseñar a encadenar cosas que
    // todavia no hay.
    filaPastilla(T(Txt::config_flujos), T(Txt::config_flujos_detalle),
                 &m_anadirFlujo);
    m_anadirFlujo->setObjectName(QStringLiteral("flow-add"));
    m_anadirFlujo->establecerTexto(T(Txt::config_anadirFlujo));
    connect(m_anadirFlujo, &Pastilla::pulsada, this,
            &VistaConfiguracion::anadirUnFlujo);

    m_dondeVanLosFlujos = new QWidget(m_cuerpo);
    m_dondeVanLosFlujos->setObjectName(QStringLiteral("flow-list"));
    auto* columnaDeFlujos = new QVBoxLayout(m_dondeVanLosFlujos);
    columnaDeFlujos->setContentsMargins(0, 0, 0, 0);
    columnaDeFlujos->setSpacing(0);
    anadir(m_dondeVanLosFlujos);

    m_editorDeFlujo = new EditorDeFlujo(m_cuerpo);
    m_editorDeFlujo->hide();
    anadir(m_editorDeFlujo);
    connect(m_editorDeFlujo, &EditorDeFlujo::cancelado, this,
            [this] { cerrarElEditorDeFlujo(); });
    connect(m_editorDeFlujo, &EditorDeFlujo::guardarPedido, this,
            &VistaConfiguracion::guardarElFlujo);
    connect(m_editorDeFlujo, &EditorDeFlujo::probarPedido, this,
            [this](const Flujo& cual) { emit flujoDePruebaPedido(cual); });

    rehacerLosFlujos();

    empezarPestana(QStringLiteral("busqueda"));
    grupo(T(Txt::config_contenidoIndexado));
    m_cifras = new RecuadroCifras(m_cuerpo);
    anadir(m_cifras);
    filaInterruptor(QStringLiteral("index.watch"),
                    T(Txt::config_vigilar), T(Txt::config_vigilar_detalle));
    filaInterruptor(QStringLiteral("search.permissions"),
                    T(Txt::config_permisos), T(Txt::config_permisos_detalle));
    filaInterruptor(QStringLiteral("index.systemFiles"),
                    T(Txt::config_sistema), T(Txt::config_sistema_detalle));
    filaInterruptor(QStringLiteral("index.folderSizes"),
                    T(Txt::config_tamanoCarpetas), T(Txt::config_tamanoCarpetas_detalle));
    // ── carpetas de red ─────────────────────────────────────────
    //
    // **Carpetas concretas, no discos enteros.** Un recurso de empresa tiene
    // millones de archivos que no le importan a nadie, y traerselos todos seria
    // pagar el escaneo y la memoria de algo que nunca se busca.
    filaPastilla(T(Txt::config_carpetasDeRed), T(Txt::config_carpetasDeRed_detalle),
                 &m_carpetasDeRed);
    m_carpetasDeRed->setObjectName(QStringLiteral("network-add"));
    m_carpetasDeRed->establecerTexto(T(Txt::config_elegir));
    connect(m_carpetasDeRed, &Pastilla::pulsada, this,
            &VistaConfiguracion::elegirCarpetaDeRed);

    m_chapasDeRed = new Chapas(m_cuerpo);
    m_chapasDeRed->setObjectName(QStringLiteral("network-folders"));
    anadir(m_chapasDeRed);
    refrescarLasCarpetasDeRed();
    connect(m_chapasDeRed, &Chapas::quitada, this,
            [this](const QString& texto, bool) {
                QStringList cuales =
                    m_ajustes.valor(QStringLiteral("network.folders")).toStringList();
                cuales.removeAll(texto);
                guardar(QStringLiteral("network.folders"), cuales);
                refrescarLasCarpetasDeRed();
            });
    filaInterruptor(QStringLiteral("network.content"),
                    T(Txt::config_contenidoRemoto),
                    T(Txt::config_contenidoRemoto_detalle));

    filaPastilla(T(Txt::config_unidades), QString(), &m_unidades);
    m_unidades->establecerTexto(T(Txt::config_elegir));
    connect(m_unidades, &Pastilla::pulsada, this, &VistaConfiguracion::elegirUnidades);

    auto* chapas = new Chapas(m_cuerpo);
    m_chapas = chapas;
    anadir(chapas);
    connect(chapas, &Chapas::quitada, this, [this](const QString& texto, bool era) {
        if (!era || !m_indice) return;  // las unidades no se quitan desde aquí
        Exclusiones reglas;
        reglas.cargar(*m_indice);
        Exclusion regla;
        regla.clase = texto.contains(QLatin1Char('\\')) ? ClaseExclusion::Ruta
                                                        : ClaseExclusion::Patron;
        regla.valor = texto;
        if (reglas.quitar(regla)) {
            reglas.guardar(*m_indice);
            refrescarLoIndexado();
            emit avisoPedido(
                F(Txt::config_yaSeIndexa).con(QStringLiteral("que"), texto));
        }
    });

    m_columna->addStretch(1);
    m_area->setWidget(m_cuerpo);
}

// ── entrar y salir ──────────────────────────────────────────────────────────

void VistaConfiguracion::establecerDesplazamiento(qreal v) {
    m_desplazamiento = qBound(0.0, v, 1.0);
    // 101 %: el borde derecho no asoma ni un píxel cuando está fuera.
    move(qRound(width() * 1.01 * m_desplazamiento), y());
    if (m_desplazamiento >= 1.0 && !m_dentro) hide();
}

void VistaConfiguracion::entrar() {
    releerTodo();
    refrescarLoIndexado();
    refrescarLasReglas();
    m_dentro = true;
    show();
    raise();
    setFocus(Qt::OtherFocusReason);

    const int ms = movimiento::duracion(movimiento::configMs);
    if (!m_anim) {
        m_anim = new QPropertyAnimation(this, "desplazamiento", this);
        m_anim->setEasingCurve(movimiento::curvaCrecer());
    }
    m_anim->stop();
    if (ms == 0) {
        establecerDesplazamiento(0.0);
        return;
    }
    m_anim->setDuration(ms);
    m_anim->setStartValue(m_desplazamiento);
    m_anim->setEndValue(0.0);
    m_anim->start();
}

void VistaConfiguracion::salir() {
    if (!m_dentro) return;
    m_dentro = false;

    const int ms = movimiento::duracion(movimiento::configMs);
    if (!m_anim) {
        m_anim = new QPropertyAnimation(this, "desplazamiento", this);
        m_anim->setEasingCurve(movimiento::curvaCrecer());
    }
    m_anim->stop();
    if (ms == 0) {
        establecerDesplazamiento(1.0);
        hide();
        emit cerrada();
        return;
    }
    m_anim->setDuration(ms);
    m_anim->setStartValue(m_desplazamiento);
    m_anim->setEndValue(1.0);
    m_anim->start();
    emit cerrada();
}

// ── guardar ─────────────────────────────────────────────────────────────────

void VistaConfiguracion::guardar(const QString& clave, const QVariant& valor) {
    if (!m_ajustes.establecer(clave, valor)) return;

    // Las dos cosas que tocan Windows se aplican en el momento, no al salir:
    // si algo falla, el interruptor vuelve solo y se dice por qué.
    if (clave == QStringLiteral("startup.enabled")) {
        if (!integracion::establecerArranqueConWindows(valor.toBool())) {
            m_ajustes.establecer(clave, !valor.toBool());
            if (auto* sw = m_interruptores.value(clave))
                sw->establecer(!valor.toBool(), /*avisando=*/false);
            emit avisoPedido(
                T(Txt::config_noArranque));
        }
    } else if (clave == QStringLiteral("windows.contextMenu")) {
        if (!integracion::establecerEntradaEnElMenu(valor.toBool())) {
            m_ajustes.establecer(clave, !valor.toBool());
            if (auto* sw = m_interruptores.value(clave))
                sw->establecer(!valor.toBool(), /*avisando=*/false);
            emit avisoPedido(
                T(Txt::config_noMenu));
        }
    } else if (clave == QStringLiteral("favorites.order")) {
        const QString v = m_ajustes.texto(clave);
        m_favoritos->establecerOrden(v == QStringLiteral("usados")
                                         ? ListaFavoritos::Orden::Usados
                                     : v == QStringLiteral("alfabetico")
                                         ? ListaFavoritos::Orden::Alfabetico
                                         : ListaFavoritos::Orden::Manual);
    }

    m_ajustes.guardar();
    emit ajusteCambiado(clave, m_ajustes.valor(clave));
}

// Las conexiones guardadas, una fila cada una.
//
// **Los dos interruptores en la fila**, no escondidos detrás de un diálogo: son
// los que deciden si esa conexión puede escribir y si lo que hay al otro lado
// son los clientes. Una opción que hay que ir a buscar es una opción que nadie
// revisa.
void VistaConfiguracion::rehacerLasConexiones() {
    if (!m_dondeVanLasConexiones) return;

    // Se tira lo que hubiera: la lista cambia cuando se añade o se quita una, y
    // reciclar filas es donde una se queda con el nombre de la anterior.
    const QList<QWidget*> viejas =
        m_dondeVanLasConexiones->findChildren<QWidget*>(QString(),
                                                        Qt::FindDirectChildrenOnly);
    for (QWidget* w : viejas) {
        w->setObjectName(QString());
        w->deleteLater();
    }

    auto* columna = qobject_cast<QVBoxLayout*>(m_dondeVanLasConexiones->layout());
    if (!columna) return;

    const QList<Conexion> todas = Conexiones::todas();
    const QString porDefecto = Conexiones::laPorDefecto().nombre;

    for (const Conexion& c : todas) {
        auto* escribible = new Interruptor;
        escribible->setObjectName(QStringLiteral("switch-db-%1-writable").arg(c.nombre));
        escribible->establecer(c.escribible, /*avisando=*/false);
        connect(escribible, &Interruptor::cambiado, this, [this, c](bool si) {
            Conexion suya = c;
            suya.escribible = si;
            Conexiones::poner(suya);
            emit ajusteCambiado(QStringLiteral("db.connections"), QVariant());
        });

        auto* produccion = new Interruptor;
        produccion->setObjectName(
            QStringLiteral("switch-db-%1-production").arg(c.nombre));
        produccion->establecer(c.esProduccion, /*avisando=*/false);
        connect(produccion, &Interruptor::cambiado, this, [this, c](bool si) {
            Conexion suya = c;
            suya.esProduccion = si;
            Conexiones::poner(suya);
            emit ajusteCambiado(QStringLiteral("db.connections"), QVariant());
        });

        // De qué es cada una, en una línea: motor y a dónde apunta. Sin esto,
        // dos conexiones que se llamen parecido son indistinguibles.
        const QString donde = c.base.isEmpty() ? c.servidor : c.base;
        const QString comoSeLee =
            c.nombre + (c.nombre == porDefecto
                            ? QStringLiteral(" · ") + T(Txt::config_conexionPorDefecto)
                            : QString());

        auto* fila = new FilaAjuste(
            comoSeLee,
            QStringLiteral("%1 · %2  ·  %3")
                .arg(c.motor, donde, T(Txt::config_conexionEscribible)),
            escribible, m_dondeVanLasConexiones);
        columna->addWidget(fila);

        auto* otra = new FilaAjuste(QString(),
                                    T(Txt::config_conexionProduccion_detalle),
                                    produccion, m_dondeVanLasConexiones);
        columna->addWidget(otra);
    }
}

// Añadir una: nombre y cadena de conexión, por la misma puerta que la consola.
void VistaConfiguracion::anadirUnaConexion() {
    QString nombre;
    const bool sigue = Preguntar::porTexto(T(Txt::config_comoSeLlama), &nombre, QString());
    if (!sigue || nombre.trimmed().isEmpty()) return;

    QString cadena;
    if (!Preguntar::porTexto(T(Txt::config_cadenaDeConexion), &cadena)
        || cadena.trimmed().isEmpty())
        return;

    // **Por `lemon db add`, no por un camino suyo.** Ahí dentro está lo de sacar
    // la contraseña de la cadena y mandarla al Almacén, y lo de dejar la primera
    // como la de por defecto. Dos caminos a lo mismo es uno de los dos
    // quedandose corto.
    Peticion p;
    p.nombre = QStringLiteral("db");
    p.argumentos = {QStringLiteral("add"), nombre.trimmed(), cadena.trimmed()};
    const Respuesta r = OrdenesDeBase::atender(p);

    if (!r.bien()) {
        emit avisoPedido(r.texto);
        return;
    }
    rehacerLasConexiones();
    emit ajusteCambiado(QStringLiteral("db.connections"), QVariant());
}

// Los entornos guardados, uno por fila, con su interruptor de producción.
//
// **La marca es un interruptor, no el nombre.** Así funciona igual con uno
// llamado `prod`, `prd` o `canary`; mirar el nombre sería adivinar, y adivinar
// mal aquí es disparar un `DELETE` contra el sitio donde están los clientes.
void VistaConfiguracion::rehacerLosEntornos() {
    if (!m_dondeVanLosEntornos) return;

    const QList<QWidget*> viejos = m_dondeVanLosEntornos->findChildren<QWidget*>(
        QString(), Qt::FindDirectChildrenOnly);
    for (QWidget* w : viejos) {
        w->setObjectName(QString());
        w->deleteLater();
    }

    auto* columna = qobject_cast<QVBoxLayout*>(m_dondeVanLosEntornos->layout());
    if (!columna) return;

    for (const Entorno& e : PeticionesGuardadas::entornos()) {
        auto* sw = new Interruptor;
        sw->setObjectName(QStringLiteral("switch-api-%1-production").arg(e.nombre));
        sw->establecer(e.esProduccion, /*avisando=*/false);
        connect(sw, &Interruptor::cambiado, this, [this, e](bool si) {
            Entorno suyo = e;
            suyo.esProduccion = si;
            PeticionesGuardadas::ponerEntorno(suyo);
            emit ajusteCambiado(QStringLiteral("api.environments"), QVariant());
        });

        auto* fila = new FilaAjuste(
            e.nombre,
            e.base.isEmpty() ? T(Txt::config_entornoSinBase) : e.base, sw,
            m_dondeVanLosEntornos);
        columna->addWidget(fila);
    }
}

// Y las peticiones guardadas, como chapas: son una lista, no un editor.
// Las peticiones guardadas, **una fila cada una** y no una chapa.
//
// Una chapa da para un nombre y una cruz. Una peticion tiene verbo y direccion,
// y eso es lo que hace falta leer para saber cual es cual: dos peticiones al
// mismo sitio con distinto verbo son dos cosas muy diferentes.
void VistaConfiguracion::rehacerLasPeticiones() {
    if (!m_dondeVanLasPeticiones) return;

    const QList<QWidget*> viejas = m_dondeVanLasPeticiones->findChildren<QWidget*>(
        QString(), Qt::FindDirectChildrenOnly);
    for (QWidget* w : viejas) {
        w->setObjectName(QString());
        w->hide();
        w->deleteLater();
    }

    auto* columna = qobject_cast<QVBoxLayout*>(m_dondeVanLasPeticiones->layout());
    if (!columna) return;

    bool primera = true;
    for (const Peticion_API& p : PeticionesGuardadas::todas()) {
        auto* mandos = new QWidget(m_dondeVanLasPeticiones);
        auto* h = new QHBoxLayout(mandos);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(6);

        const QString nombre = p.nombre;
        auto* editar = new QPushButton(T(Txt::editor_editar), mandos);
        editar->setObjectName(QStringLiteral("api-editar-") + nombre);
        editar->setCursor(Qt::PointingHandCursor);
        editar->setStyleSheet(hojaDeBoton(m_tema, false, false));
        editar->setFont(Fuentes::interfaz(11.5));
        connect(editar, &QPushButton::clicked, this, [this, nombre] {
            abrirElEditorDePeticion(PeticionesGuardadas::porNombre(nombre));
        });
        h->addWidget(editar);

        // Dos clics para quitar, igual que en las macros: el primero pregunta.
        auto* quitar = new QPushButton(T(Txt::editor_quitar), mandos);
        quitar->setObjectName(QStringLiteral("api-quitar-") + nombre);
        quitar->setCursor(Qt::PointingHandCursor);
        quitar->setStyleSheet(hojaDeBoton(m_tema, false, false));
        quitar->setFont(Fuentes::interfaz(11.5));
        connect(quitar, &QPushButton::clicked, this, [this, nombre, quitar] {
            if (quitar->property("seguro").toBool()) {
                PeticionesGuardadas::quitar(nombre);
                rehacerLasPeticiones();
                emit ajusteCambiado(QStringLiteral("api.requests"), QVariant());
                return;
            }
            quitar->setProperty("seguro", true);
            quitar->setText(T(Txt::editor_quitarSeguro));
            quitar->setStyleSheet(hojaDeBoton(m_tema, false, true));
            QTimer::singleShot(4000, quitar, [this, quitar] {
                if (!quitar->property("seguro").toBool()) return;
                quitar->setProperty("seguro", false);
                quitar->setText(T(Txt::editor_quitar));
                quitar->setStyleSheet(hojaDeBoton(m_tema, false, false));
            });
        });
        h->addWidget(quitar);

        auto* fila = new FilaAjuste(
            p.nombre,
            QStringLiteral("%1  ·  %2")
                .arg(p.verbo.isEmpty() ? QStringLiteral("GET") : p.verbo,
                     p.direccion),
            mandos, m_dondeVanLasPeticiones);
        fila->setObjectName(QStringLiteral("api-fila-") + p.nombre);
        fila->establecerConLinea(!primera);
        primera = false;
        fila->aplicarTema(m_tema);
        columna->addWidget(fila);
    }

    rehacerLosEntornos();
}

void VistaConfiguracion::rehacerLosFlujos() {
    if (!m_dondeVanLosFlujos) return;

    const QList<QWidget*> viejos = m_dondeVanLosFlujos->findChildren<QWidget*>(
        QString(), Qt::FindDirectChildrenOnly);
    for (QWidget* w : viejos) {
        w->setObjectName(QString());
        w->hide();
        w->deleteLater();
    }

    auto* columna = qobject_cast<QVBoxLayout*>(m_dondeVanLosFlujos->layout());
    if (!columna) return;

    bool primero = true;
    for (const Flujo& f : FlujosGuardados::todos()) {
        auto* mandos = new QWidget(m_dondeVanLosFlujos);
        auto* h = new QHBoxLayout(mandos);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(6);

        const QString nombre = f.nombre;
        auto* editar = new QPushButton(T(Txt::editor_editar), mandos);
        editar->setObjectName(QStringLiteral("flow-editar-") + nombre);
        editar->setCursor(Qt::PointingHandCursor);
        editar->setStyleSheet(hojaDeBoton(m_tema, false, false));
        editar->setFont(Fuentes::interfaz(11.5));
        connect(editar, &QPushButton::clicked, this, [this, nombre] {
            abrirElEditorDeFlujo(FlujosGuardados::porNombre(nombre));
        });
        h->addWidget(editar);

        auto* quitar = new QPushButton(T(Txt::editor_quitar), mandos);
        quitar->setObjectName(QStringLiteral("flow-quitar-") + nombre);
        quitar->setCursor(Qt::PointingHandCursor);
        quitar->setStyleSheet(hojaDeBoton(m_tema, false, false));
        quitar->setFont(Fuentes::interfaz(11.5));
        connect(quitar, &QPushButton::clicked, this, [this, nombre, quitar] {
            if (quitar->property("seguro").toBool()) {
                FlujosGuardados::quitar(nombre);
                rehacerLosFlujos();
                emit ajusteCambiado(QStringLiteral("flow.workflows"), QVariant());
                return;
            }
            quitar->setProperty("seguro", true);
            quitar->setText(T(Txt::editor_quitarSeguro));
            quitar->setStyleSheet(hojaDeBoton(m_tema, false, true));
            QTimer::singleShot(4000, quitar, [this, quitar] {
                if (!quitar->property("seguro").toBool()) return;
                quitar->setProperty("seguro", false);
                quitar->setText(T(Txt::editor_quitar));
                quitar->setStyleSheet(hojaDeBoton(m_tema, false, false));
            });
        });
        h->addWidget(quitar);

        // El subtitulo es **el orden en que va a pasar**, no la lista de pasos
        // tal como se escribio: es lo unico que no se puede deducir mirando.
        const QString mal = FlujosGuardados::queLeFalta(f);
        auto* fila = new FilaAjuste(
            f.nombre,
            mal.isEmpty() ? EjecutorDeFlujo::plan(f).join(QStringLiteral("  →  "))
                          : mal,
            mandos, m_dondeVanLosFlujos);
        fila->setObjectName(QStringLiteral("flow-fila-") + f.nombre);
        fila->establecerConLinea(!primero);
        primero = false;
        fila->aplicarTema(m_tema);
        columna->addWidget(fila);
    }
}

void VistaConfiguracion::anadirUnFlujo() { abrirElEditorDeFlujo(Flujo{}); }

void VistaConfiguracion::abrirElEditorDeFlujo(const Flujo& cual) {
    if (!m_editorDeFlujo) return;
    m_editorDeFlujo->aplicarTema(m_tema);
    m_editorDeFlujo->establecer(cual);

    m_escondidosPorElEditor.clear();
    for (const auto& par : m_dePestana) {
        if (par.first != m_pestanaActual) continue;
        if (par.second == m_editorDeFlujo) continue;
        if (!par.second->isVisible()) continue;
        par.second->hide();
        m_escondidosPorElEditor.append(par.second);
    }
    m_editorDeFlujo->show();

    if (m_area) {
        if (QLayout* suya = m_cuerpo ? m_cuerpo->layout() : nullptr) {
            suya->invalidate();
            suya->activate();
        }
        if (auto* barra = m_area->verticalScrollBar()) barra->setValue(0);
        m_editorDeFlujo->setFocus(Qt::OtherFocusReason);
    }
}

void VistaConfiguracion::cerrarElEditorDeFlujo() {
    if (m_editorDeFlujo) m_editorDeFlujo->hide();
    for (QWidget* w : m_escondidosPorElEditor)
        if (w) w->show();
    m_escondidosPorElEditor.clear();
}

void VistaConfiguracion::guardarElFlujo(const Flujo& cual) {
    // **Lo que no vale no se guarda, y se dice por que.** Es la regla de
    // `Flujo`: un flujo roto que se guarda es un error que aparece a mitad de
    // una vuelta, cuando ya se han hecho la mitad de las llamadas.
    QString porque;
    if (!FlujosGuardados::poner(cual, &porque)) {
        emit avisoPedido(porque);
        return;
    }
    cerrarElEditorDeFlujo();
    rehacerLosFlujos();
    emit ajusteCambiado(QStringLiteral("flow.workflows"), QVariant());
}

void VistaConfiguracion::abrirElEditorDePeticion(const Peticion_API& cual) {
    if (!m_editorDePeticion) return;
    m_editorDePeticion->aplicarTema(m_tema);
    m_editorDePeticion->establecer(cual);
    // ── el editor **ocupa la pestaña** ─────────────────────────
    //
    // Naciendo donde estaba la lista quedaba por debajo de las bases y de los
    // entornos, o sea fuera de lo que se ve: pulsar «Añadir una petición»
    // parecía no hacer nada. Mientras se edita una, lo demás de la pestaña no
    // hace falta y estorba —es lo mismo que hace el editor de macros—.
    //
    // Se esconde **todo lo que hubiera puesto**, no una lista de piezas: los
    // títulos de grupo también ocupan, y una lista escrita a mano se queda vieja
    // en cuanto alguien añada una fila.
    m_escondidosPorElEditor.clear();
    for (const auto& par : m_dePestana) {
        if (par.first != m_pestanaActual) continue;
        if (par.second == m_editorDePeticion) continue;
        if (!par.second->isVisible()) continue;
        par.second->hide();
        m_escondidosPorElEditor.append(par.second);
    }
    m_editorDePeticion->show();

    if (m_area) {
        // Colocar primero: recién enseñado, el editor todavía no tiene sitio, y
        // llevar la vista a un widget sin sitio no lleva a ninguna parte.
        if (QLayout* suya = m_cuerpo ? m_cuerpo->layout() : nullptr) {
            suya->invalidate();
            suya->activate();
        }
        if (auto* barra = m_area->verticalScrollBar()) barra->setValue(0);
        m_editorDePeticion->setFocus(Qt::OtherFocusReason);
    }
}

void VistaConfiguracion::cerrarElEditorDePeticion() {
    if (m_editorDePeticion) m_editorDePeticion->hide();
    for (QWidget* w : m_escondidosPorElEditor)
        if (w) w->show();
    m_escondidosPorElEditor.clear();
}

void VistaConfiguracion::guardarLaPeticion(const Peticion_API& cual) {
    if (cual.direccion.trimmed().isEmpty()) {
        emit avisoPedido(T(Txt::api_faltaLaDireccion));
        return;
    }
    if (!PeticionesGuardadas::poner(cual)) {
        emit avisoPedido(T(Txt::api_noSePudoGuardar));
        return;
    }
    cerrarElEditorDePeticion();
    rehacerLasPeticiones();
    emit ajusteCambiado(QStringLiteral("api.requests"), QVariant());
}

void VistaConfiguracion::anadirUnEntorno() {
    QString nombre;
    const bool sigue = Preguntar::porTexto(T(Txt::config_comoSeLlama), &nombre, QString());
    if (!sigue || nombre.trimmed().isEmpty()) return;

    QString base;
    if (!Preguntar::porTexto(T(Txt::config_direccionBase), &base)) return;

    Peticion p;
    p.nombre = QStringLiteral("api");
    p.argumentos = {QStringLiteral("env"), nombre.trimmed(), base.trimmed()};
    const Respuesta r = OrdenesDeApi::atender(p);
    if (!r.bien()) {
        emit avisoPedido(r.texto);
        return;
    }
    rehacerLosEntornos();
    emit ajusteCambiado(QStringLiteral("api.environments"), QVariant());
}

// Añadir una petición: se escribe como se escribe un `.lemonapi`.
//
// **El mismo formato que el archivo**, no un formulario con doce casillas: es lo
// que ya sabe leer, es lo que se puede pegar de otro sitio, y quien tenga la
// petición escrita no tiene que traducirla a nada.
// Abrir la ayuda: **un archivo de este disco**, en el navegador de siempre.
//
// Se busca junto a Lemon y, si no está, donde la deja la construcción: así vale
// igual instalado que recién compilado. Si no aparece por ningún lado se dice
// dónde se buscó, que es lo único que permite arreglarlo.
void VistaConfiguracion::abrirLaAyuda() {
    const QString idioma = T(Txt::config_ayudaCarpeta);
    const QDir junto(QCoreApplication::applicationDirPath());

    const QStringList donde{
        junto.filePath(QStringLiteral("ayuda/%1/help.html").arg(idioma)),
        junto.filePath(QStringLiteral("../ayuda/%1/help.html").arg(idioma)),
        junto.filePath(QStringLiteral("../../wiki/%1/help.html").arg(idioma)),
        junto.filePath(QStringLiteral("../../../build/wiki/%1/help.html").arg(idioma)),
    };

    for (const QString& una : donde) {
        const QString limpia = QDir::cleanPath(una);
        if (!QFileInfo::exists(limpia)) continue;
        QDesktopServices::openUrl(QUrl::fromLocalFile(limpia));
        return;
    }

    emit avisoPedido(T(Txt::config_ayudaNoEsta));
}

void VistaConfiguracion::anadirUnaPeticion() {
    // **Por el editor, no por un cuadro de texto.** Escribir la peticion entera
    // con su sintaxis es un archivo con otro nombre.
    abrirElEditorDePeticion(Peticion_API{});
}

void VistaConfiguracion::releerTodo() {
    for (auto it = m_interruptores.constBegin(); it != m_interruptores.constEnd(); ++it)
        it.value()->establecer(m_ajustes.activo(it.key()), /*avisando=*/false);

    // Las dos que tocan Windows se preguntan a Windows, no al archivo de
    // preferencias.
    //
    // Lo guardado es lo que se quiso; lo que Windows tiene puesto es lo que
    // pasa de verdad, y los dos pueden separarse: instalando, desinstalando, o
    // porque alguien lo quito desde el administrador de tareas. Un interruptor
    // encendido con Lemon sin arrancar es peor que no tener el interruptor.
    if (auto* sw = m_interruptores.value(QStringLiteral("startup.enabled")))
        sw->establecer(integracion::arrancaConWindows(), /*avisando=*/false);
    if (auto* sw = m_interruptores.value(QStringLiteral("windows.contextMenu")))
        sw->establecer(integracion::hayEntradaEnElMenu(), /*avisando=*/false);
    for (auto it = m_segmentados.constBegin(); it != m_segmentados.constEnd(); ++it)
        it.value()->elegir(m_ajustes.texto(it.key()), /*avisando=*/false);

    rehacerLasConexiones();
    rehacerLasPeticiones();
    m_monitor->establecerTexto(textoDeMonitor());
    m_navegador->establecerTexto(textoDeNavegador());
    m_prefijo->establecerTexto(m_ajustes.texto(QStringLiteral("ps.prefix")));
    m_atajo->elegir(loQueMarcaElAtajo(), /*avisando=*/false);

    const QString orden = m_ajustes.texto(QStringLiteral("favorites.order"));
    m_favoritos->establecerOrden(orden == QStringLiteral("usados")
                                     ? ListaFavoritos::Orden::Usados
                                 : orden == QStringLiteral("alfabetico")
                                     ? ListaFavoritos::Orden::Alfabetico
                                     : ListaFavoritos::Orden::Manual);
    m_favoritos->recargar();
}

void VistaConfiguracion::refrescarLoIndexado() {
    if (m_indice) {
        const EstadoIndice e = m_indice->estado();
        m_cifras->establecer(e.archivos, e.carpetas, e.bytesEnDisco);
    }

    QStringList dentro;
    if (auto volumenes = crearVolumenes()) {
        const QList<InfoVolumen> lista = volumenes->listar();
        for (const InfoVolumen& v : lista)
            if (v.sirve()) dentro.append(v.letra + QStringLiteral("\\"));
    }

    QStringList fuera;
    if (m_indice) {
        Exclusiones reglas;
        reglas.cargar(*m_indice);
        const QList<Exclusion> todas = reglas.reglas();
        for (const Exclusion& r : todas) fuera.append(r.valor);
    }
    static_cast<Chapas*>(m_chapas)->establecer(dentro, fuera);
    m_cuerpo->adjustSize();
}

void VistaConfiguracion::refrescarLasReglas() {
    if (!m_reglas || !m_indice) return;

    // Se monta aquí un registro suyo en vez de pedírselo a la ventana: esta
    // pantalla ya tiene el índice, y con él sale todo lo que hace falta.
    Destinos destinos;
    destinos.establecerAplicaciones(m_indice->aplicaciones());
    destinos.cargar(*m_indice);

    QStringList chapas;
    for (const auto& regla : destinos.reglas()) {
        const Destino* d = destinos.porId(regla.second);
        QString nombre = d ? d->nombre : regla.second;
        if (d && d->clase == ClaseDestino::Explorador)
            nombre = T(Txt::destino_explorador);
        if (d && d->clase == ClaseDestino::Navegador)
            nombre = T(Txt::destino_navegador);
        chapas.append(regla.first + QStringLiteral(" → ") + nombre);
    }
    if (chapas.isEmpty()) chapas.append(T(Txt::config_sinReglas));

    static_cast<Chapas*>(m_reglas)->establecer(chapas, {});
    m_cuerpo->adjustSize();
}

// ── los menús de las pastillas ──────────────────────────────────────────────

QString VistaConfiguracion::textoDeMonitor() const {
    const QString v = m_ajustes.texto(QStringLiteral("monitor"));
    if (v == QStringLiteral("cursor")) return T(Txt::config_monitor_cursor);
    if (v == QStringLiteral("principal")) return T(Txt::config_monitor_principal);
    const int n = v.toInt();
    const QList<QScreen*> pantallas = QGuiApplication::screens();
    if (n >= 0 && n < pantallas.size()) return pantallas.at(n)->name();
    return T(Txt::config_monitor_cursor);
}

QString VistaConfiguracion::textoDeNavegador() const {
    const QString elegido = m_ajustes.texto(QStringLiteral("browser"));
    if (elegido.isEmpty()) {
        // Se dice cuál es, que es lo que hace la maqueta: "Predeterminado (Edge)".
        const QList<Navegador> hay = integracion::navegadoresInstalados();
        if (hay.size() > 1)
            return F(Txt::config_navegadorPorDefectoCual)
                      .con(QStringLiteral("cual"), hay.at(1).nombre);
        return T(Txt::config_navegadorPorDefecto);
    }
    return elegido;
}

void VistaConfiguracion::elegirMonitor() {
    QMenu menu(this);
    QAction* cursor = menu.addAction(T(Txt::config_monitor_cursor));
    QAction* principal = menu.addAction(T(Txt::config_monitor_principal));
    menu.addSeparator();

    const QList<QScreen*> pantallas = QGuiApplication::screens();
    QList<QAction*> porPantalla;
    for (int i = 0; i < pantallas.size(); ++i) {
        const QScreen* s = pantallas.at(i);
        porPantalla.append(menu.addAction(
            QStringLiteral("%1 · %2 × %3")
                .arg(s->name())
                .arg(s->geometry().width())
                .arg(s->geometry().height())));
    }

    QAction* elegida = menu.exec(m_monitor->mapToGlobal(QPoint(0, m_monitor->height() + 4)));
    if (!elegida) return;
    if (elegida == cursor)
        guardar(QStringLiteral("monitor"), QStringLiteral("cursor"));
    else if (elegida == principal)
        guardar(QStringLiteral("monitor"), QStringLiteral("principal"));
    else
        guardar(QStringLiteral("monitor"),
                QString::number(porPantalla.indexOf(elegida)));
    m_monitor->establecerTexto(textoDeMonitor());
}

void VistaConfiguracion::elegirNavegador() {
    const QList<Navegador> hay = integracion::navegadoresInstalados();

    QMenu menu(this);
    QList<QAction*> acciones;
    for (const Navegador& n : hay) {
        const QString texto =
            n.nombre.isEmpty()
                ? (hay.size() > 1 ? F(Txt::config_navegadorPorDefectoCual)
                      .con(QStringLiteral("cual"), hay.at(1).nombre)
                                  : QStringLiteral("Predeterminado"))
                : n.nombre;
        acciones.append(menu.addAction(texto));
    }

    QAction* elegida =
        menu.exec(m_navegador->mapToGlobal(QPoint(0, m_navegador->height() + 4)));
    if (!elegida) return;
    const int cual = acciones.indexOf(elegida);
    if (cual < 0) return;
    guardar(QStringLiteral("browser"), hay.at(cual).nombre);
    m_navegador->establecerTexto(textoDeNavegador());
}

void VistaConfiguracion::elegirAtajo(const QString& cual) {
    QString nuevo = cual;

    if (cual == QStringLiteral("otro")) {
        QString escrito;
        const bool acepto = Preguntar::porTexto(T(Txt::config_escribeAtajo),
                                                &escrito, m_ajustes.atajoAbrir());
        if (!acepto) {
            // Se vuelve a marcar la que estaba, que no se ha cambiado nada.
            m_atajo->elegir(loQueMarcaElAtajo(), /*avisando=*/false);
            return;
        }
        nuevo = escrito;
    }

    if (!m_ajustes.establecer(QStringLiteral("hotkey.open"), nuevo)) {
        emit avisoPedido(T(Txt::config_atajoNoVale));
        m_atajo->elegir(loQueMarcaElAtajo(), /*avisando=*/false);
        return;
    }
    m_ajustes.guardar();
    m_atajo->elegir(loQueMarcaElAtajo(), /*avisando=*/false);
    emit ajusteCambiado(QStringLiteral("hotkey.open"),
                        m_ajustes.valor(QStringLiteral("hotkey.open")));
}

// Cuál de los tres botones queda marcado. Una combinación cualquiera que el
// usuario haya puesto a mano se enseña bajo "Personalizar…".
QString VistaConfiguracion::loQueMarcaElAtajo() const {
    const QString atajo = m_ajustes.atajoAbrir();
    if (atajo == QStringLiteral("Alt+Space") || atajo == QStringLiteral("Ctrl+Shift+Space"))
        return atajo;
    return QStringLiteral("otro");
}

void VistaConfiguracion::refrescarLasCarpetasDeRed() {
    if (!m_chapasDeRed) return;
    m_chapasDeRed->establecer(
        m_ajustes.valor(QStringLiteral("network.folders")).toStringList(), {});
    m_chapasDeRed->updateGeometry();
}

// Se anade de una en una, con el dialogo de siempre.
//
// Y **se escribe la ruta del recurso, no la letra**: si alguien elige una
// unidad conectada se guarda el recurso al que apunta, que es lo que significa
// lo mismo en el equipo de al lado.
// equipo de al lado. La letra es un nombre de este equipo y de hoy (regla 5).
void VistaConfiguracion::elegirCarpetaDeRed() {
    const QString elegida = QFileDialog::getExistingDirectory(
        this, T(Txt::config_carpetasDeRed), QStringLiteral("\\\\"));
    if (elegida.isEmpty()) return;

    QString ruta = QDir::toNativeSeparators(elegida);
    if (ruta.size() > 1 && ruta.at(1) == QLatin1Char(':')) {
        const QString detras = integracion::aQueRecursoApunta(ruta.left(2));
        if (!detras.isEmpty()) ruta = detras + ruta.mid(2);
    }

    QStringList cuales =
        m_ajustes.valor(QStringLiteral("network.folders")).toStringList();
    if (!cuales.contains(ruta, Qt::CaseInsensitive)) cuales.append(ruta);
    guardar(QStringLiteral("network.folders"), cuales);
    refrescarLasCarpetasDeRed();
}

void VistaConfiguracion::elegirUnidades() {
    QMenu menu(this);
    QAction* dejarFuera = menu.addAction(T(Txt::config_dejarFueraCarpeta));
    QAction* porNombre = menu.addAction(T(Txt::config_dejarFueraNombre));
    menu.addSeparator();
    QAction* revisar = menu.addAction(T(Txt::config_revisarIndice));

    QAction* elegida =
        menu.exec(m_unidades->mapToGlobal(QPoint(0, m_unidades->height() + 4)));
    if (!elegida || !m_indice) return;

    if (elegida == revisar) {
        emit revisionIndicePedida();
        return;
    }

    Exclusiones reglas;
    reglas.cargar(*m_indice);

    if (elegida == dejarFuera) {
        const QString carpeta = QFileDialog::getExistingDirectory(
            this, T(Txt::config_queCarpetaFuera));
        if (carpeta.isEmpty()) return;
        if (!reglas.anadirRuta(QDir::toNativeSeparators(carpeta))) return;
    } else if (elegida == porNombre) {
        QString patron;
        if (!Preguntar::porTexto(T(Txt::config_porEjemplo), &patron)
            || patron.trimmed().isEmpty())
            return;
        if (!reglas.anadirPatron(patron.trimmed())) return;
    } else {
        return;
    }

    reglas.guardar(*m_indice);
    refrescarLoIndexado();
    emit avisoPedido(T(Txt::config_guardadoRevisa));
}

// ── pintura y sitio ─────────────────────────────────────────────────────────

void VistaConfiguracion::aplicarTema(const Tema& tema) {
    m_tema = tema;
    const QList<QWidget*> hijos = m_cuerpo->findChildren<QWidget*>();
    for (QWidget* w : hijos) {
        if (auto* f = qobject_cast<FilaAjuste*>(w)) f->aplicarTema(tema);
        if (auto* g = qobject_cast<TituloGrupo*>(w)) g->aplicarTema(tema);
        if (auto* l = qobject_cast<ListaFavoritos*>(w)) l->aplicarTema(tema);
        if (auto* c = qobject_cast<RecuadroCifras*>(w)) c->aplicarTema(tema);
        if (auto* m = qobject_cast<PanelDeMacros*>(w)) m->aplicarTema(tema);
        if (auto* c = qobject_cast<Chapas*>(w)) c->aplicarTema(tema);
    }

    QPalette paleta = m_area->palette();
    paleta.setColor(QPalette::Window, tema.solido);
    paleta.setColor(QPalette::Base, tema.solido);
    m_area->setPalette(paleta);
    m_area->viewport()->setPalette(paleta);
    m_cuerpo->setPalette(paleta);

    // La barra de desplazamiento, con el mismo gris de las líneas.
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

void VistaConfiguracion::resizeEvent(QResizeEvent*) {
    const int cabecera = altoCabecera();
    if (m_pestanas) {
        const int alto = m_pestanas->sizeHint().height();
        // Lo que mida, no todo el ancho: estirada hasta el borde dejaba un
        // hueco vacio enorme detras de la ultima y no parecia un control.
        const int ancho = qMin(m_pestanas->sizeHint().width(),
                               qMax(50, width() - medida::configLateral * 2));
        m_pestanas->setGeometry(medida::configLateral,
                                altoDelTitulo() + medida::configPestanasHueco, ancho,
                                alto);
    }
    m_area->setGeometry(0, cabecera, width(), qMax(0, height() - cabecera));

    // La columna se fija al ancho útil, descontando la barra de desplazamiento.
    //
    // No se le pregunta al área: cuando esto ocurre todavía no ha colocado su
    // interior, contestaría con un ancho de nada y las filas saldrían
    // apelotonadas. La barra mide lo que dice el token, así que se resta.
    m_cuerpo->setFixedWidth(qMax(100, width() - medida::configBarraAncho));

    establecerDesplazamiento(m_desplazamiento);
}

void VistaConfiguracion::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    // Fondo sólido: aquí no hay vidrio, que se lee mucho texto pequeño.
    QPainterPath forma;
    forma.addRoundedRect(QRectF(rect()), medida::configRadio, medida::configRadio);
    p.fillPath(forma, m_tema.solido);

    const int cabecera = altoCabecera();

    p.setFont(Fuentes::display(tipo::configTitulo, QFont::DemiBold));
    p.setPen(m_tema.texto);
    const QFontMetrics fmGrande = p.fontMetrics();
    p.drawText(QRect(medida::configLateral, medida::configCabeceraArriba,
                     width() - medida::configLateral * 2 - 30, fmGrande.height()),
               Qt::AlignLeading | Qt::AlignVCenter, T(Txt::config_titulo));

    p.setFont(Fuentes::interfaz(tipo::configSubtitulo));
    p.setPen(m_tema.textoTenue);
    p.drawText(QRect(medida::configLateral,
                     medida::configCabeceraArriba + fmGrande.height() + 2,
                     width() - medida::configLateral * 2 - 30, p.fontMetrics().height()),
               Qt::AlignLeading | Qt::AlignVCenter,
               T(Txt::config_alInstante));

    // La cruz de volver.
    p.setFont(Fuentes::interfaz(13.0));
    p.setPen(m_tema.textoSuave);
    p.drawText(QRect(width() - medida::configLateral - 20, medida::configCabeceraArriba,
                     20, fmGrande.height()),
               Qt::AlignCenter, QStringLiteral("✕"));

    p.setPen(m_tema.membrana);
    p.drawLine(QPointF(0, cabecera - 0.5), QPointF(width(), cabecera - 0.5));
}

void VistaConfiguracion::mouseReleaseEvent(QMouseEvent* e) {
    // La cruz de la cabecera: el único sitio de esta pantalla que cierra.
    const QRect cruz(width() - medida::configLateral - 20,
                     medida::configCabeceraArriba, 20, altoDelTitulo());
    if (e->button() == Qt::LeftButton && cruz.contains(e->pos())) salir();
}

void VistaConfiguracion::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Escape) {
        salir();
        return;
    }
    QWidget::keyPressEvent(e);
}

}  // namespace lemon
