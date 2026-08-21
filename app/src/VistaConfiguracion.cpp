#include "VistaConfiguracion.h"

#include <QApplication>
#include <QDir>
#include <QFileDialog>
#include <QGuiApplication>
#include <QInputDialog>
#include <QKeyEvent>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QVBoxLayout>

#include "ControlesConfig.h"
#include "Fuentes.h"
#include "PiezasConfig.h"
#include "lemon/Ajustes.h"
#include "lemon/Exclusiones.h"
#include "lemon/Indice.h"
#include "lemon/plataforma/IntegracionWindows.h"
#include "lemon/plataforma/Volumenes.h"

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
    sw->establecer(m_ajustes.activo(clave), /*avisando=*/false);
    auto* fila = new FilaAjuste(titulo, explicacion, sw, m_cuerpo);
    connect(sw, &Interruptor::cambiado, this,
            [this, clave](bool v) { guardar(clave, v); });
    m_interruptores.insert(clave, sw);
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
        {QStringLiteral("General"), QStringLiteral("general")},
        {QString::fromUtf8("B\xC3\xBAsqueda"), QStringLiteral("busqueda")},
        {QStringLiteral("Comandos"), QStringLiteral("comandos")},
        {QStringLiteral("Favoritos"), QStringLiteral("favoritos")},
        {QStringLiteral("Windows"), QStringLiteral("windows")},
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
    grupo(QStringLiteral("Inicio"));
    filaInterruptor(QStringLiteral("startup.enabled"),
                    QStringLiteral("Aparecer al encender el equipo"),
                    QStringLiteral("Lemon queda esperando en la bandeja del sistema, "
                                   "junto al reloj."));
    filaInterruptor(QStringLiteral("tray.visible"),
                    QStringLiteral("Icono en la bandeja"),
                    QStringLiteral("Un clic abre Lemon, clic derecho muestra el menú. "
                                   "Si lo apagas, solo queda el atajo."));
    m_atajo = new Segmentado;
    m_atajo->establecerOpciones(
        {{QString::fromUtf8("Alt + Espacio"), QStringLiteral("Alt+Space")},
         {QString::fromUtf8("Ctrl + Shift + Espacio"), QStringLiteral("Ctrl+Shift+Space")},
         {QString::fromUtf8("Personalizar…"), QStringLiteral("otro")}});
    anadir(new FilaAjuste(
        QStringLiteral("Abrir Lemon"),
        QStringLiteral("Si otra aplicación ya usa la combinación, Lemon te avisa."),
        m_atajo, m_cuerpo));
    connect(m_atajo, &Segmentado::elegida, this, &VistaConfiguracion::elegirAtajo);

    // ── Apariencia ──────────────────────────────────────────────────────
    empezarPestana(QStringLiteral("general"));
    grupo(QStringLiteral("Apariencia"));
    filaSegmentado(QStringLiteral("theme"), QStringLiteral("Tema"),
                   QStringLiteral("Automático sigue el tema de Windows."),
                   {{QStringLiteral("Oscuro"), QStringLiteral("dark")},
                    {QStringLiteral("Claro"), QStringLiteral("light")},
                    {QStringLiteral("Automático"), QStringLiteral("auto")}});
    filaInterruptor(QStringLiteral("transparency"), QStringLiteral("Transparencia"),
                    QStringLiteral("Desactívala si notas tirones al abrir sobre un "
                                   "juego."));
    filaInterruptor(QStringLiteral("sound.enabled"), QStringLiteral("Sonido al abrir"),
                    QString::fromUtf8("Lemon suena cuando aparece la barra de "
                                      "b\xC3\xBAsqueda."));
    filaPastilla(QStringLiteral("Monitor"),
                 QStringLiteral("Dónde aparece Lemon con varias pantallas."), &m_monitor);
    connect(m_monitor, &Pastilla::pulsada, this, &VistaConfiguracion::elegirMonitor);

    // ── Búsqueda ────────────────────────────────────────────────────────
    empezarPestana(QStringLiteral("busqueda"));
    grupo(QStringLiteral("Búsqueda"));
    filaInterruptor(QStringLiteral("search.appsFirst"),
                    QStringLiteral("Mostrar primero las aplicaciones"),
                    QStringLiteral("Las apps encabezan la lista aunque un archivo "
                                   "coincida mejor."));
    filaInterruptor(QStringLiteral("search.wildcards"),
                    QStringLiteral("Aceptar comodines"),
                    QStringLiteral("`*.jpg` trae todas las imágenes · `toll*.sql` "
                                   "filtra por el principio · `?` sustituye un "
                                   "carácter · `D:\\assets\\*.png` limita la carpeta."));
    filaInterruptor(QStringLiteral("search.content"),
                    QStringLiteral("Buscar dentro de los archivos"),
                    QStringLiteral("Encuentra documentos por lo que dicen, no solo por "
                                   "su nombre."));
    filaInterruptor(QStringLiteral("search.web"), QStringLiteral("Buscar en la web"),
                    QStringLiteral("Con Enter y nada seleccionado, lo que escribiste va "
                                   "directo al navegador."));
    filaPastilla(QStringLiteral("Navegador"),
                 QStringLiteral("El predeterminado del sistema o cualquiera de los "
                                "instalados."),
                 &m_navegador);
    connect(m_navegador, &Pastilla::pulsada, this, &VistaConfiguracion::elegirNavegador);

    // ── Comandos ────────────────────────────────────────────────────────
    empezarPestana(QStringLiteral("comandos"));
    grupo(QStringLiteral("Comandos"));
    filaInterruptor(QStringLiteral("ps.enabled"),
                    QStringLiteral("Ejecutar comandos de PowerShell"),
                    QStringLiteral("Escribe `PWSLL:` y el comando. Enter sin comando "
                                   "abre una sesión que se queda abierta."));
    // El prefijo se enseña, pero no se cambia desde aquí: es lo que hay que
    // escribir para que Lemon sepa que eso es un comando, y cambiarlo por
    // error dejaría los comandos sin puerta. Quien de verdad lo necesite lo
    // tiene en «lemon config set ps.prefix».
    filaPastilla(QStringLiteral("Prefijo"),
                 QStringLiteral("Escribe esto delante y lo que venga después se manda "
                                "a PowerShell."),
                 &m_prefijo);
    m_prefijo->establecerSoloLectura(true);
    filaInterruptor(QStringLiteral("ps.confirm"),
                    QStringLiteral("Confirmar antes de ejecutar"),
                    QStringLiteral("Muestra el comando completo y pide confirmación."));
    filaInterruptor(QStringLiteral("ps.history"), QStringLiteral("Guardar el historial"),
                    QStringLiteral("Los últimos 50 comandos, disponibles con ↑ dentro "
                                   "de la sesión."));

    // ── Integración con Windows ─────────────────────────────────────────
    empezarPestana(QStringLiteral("windows"));
    grupo(QStringLiteral("Integración con Windows"));
    filaInterruptor(QStringLiteral("windows.contextMenu"),
                    QString::fromUtf8("Añadir “Nueva carpeta con Lemon” al menú del "
                                      "clic derecho"),
                    QStringLiteral("Aparece en el escritorio y en cualquier carpeta."));
    filaInterruptor(QStringLiteral("windows.respectAssoc"),
                    QStringLiteral("Respetar la app asociada de Windows"),
                    QStringLiteral("Si lo apagas, mandan las asociaciones que definas "
                                   "dentro de Lemon."));

    // ── Favoritos ───────────────────────────────────────────────────────
    empezarPestana(QStringLiteral("favoritos"));
    grupo(QStringLiteral("Favoritos"));
    filaSegmentado(QStringLiteral("favorites.order"), QStringLiteral("Orden"),
                   QStringLiteral("Guarda aplicaciones, archivos y carpetas por igual. "
                                  "Doble clic en uno para darle un nombre corto."),
                   {{QStringLiteral("Manual"), QStringLiteral("manual")},
                    {QStringLiteral("Más usados"), QStringLiteral("usados")},
                    {QStringLiteral("Alfabético"), QStringLiteral("alfabetico")}});
    filaInterruptor(QStringLiteral("favorites.showOnOpen"),
                    QStringLiteral("Mostrarlos al abrir sin escribir nada"), QString());

    m_favoritos = new ListaFavoritos(m_indice, m_iconos, m_cuerpo);
    anadir(m_favoritos);
    connect(m_favoritos, &ListaFavoritos::quitado, this, [this](const QString& ruta) {
        if (m_indice) m_indice->quitarFavorito(ruta);
        emit ajusteCambiado(QStringLiteral("favoritos"), ruta);
    });
    connect(m_favoritos, &ListaFavoritos::aliasPedido, this,
            [this](const QString& ruta, const QString& ahora) {
                if (!m_indice) return;
                bool acepto = false;
                const QString nuevo = QInputDialog::getText(
                    this, QStringLiteral("Nombre corto"),
                    QStringLiteral("Con lo que escribas aquí saldrá este favorito:"),
                    QLineEdit::Normal, ahora, &acepto);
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

    // ── Contenido indexado ──────────────────────────────────────────────
    empezarPestana(QStringLiteral("busqueda"));
    grupo(QStringLiteral("Contenido indexado"));
    m_cifras = new RecuadroCifras(m_cuerpo);
    anadir(m_cifras);
    filaInterruptor(QStringLiteral("index.watch"),
                    QStringLiteral("Detectar cambios al instante"),
                    QStringLiteral("Lo que descargas, mueves o borras aparece de "
                                   "inmediato."));
    filaInterruptor(QStringLiteral("index.systemFiles"),
                    QStringLiteral("Incluir los archivos del sistema de Windows"),
                    QStringLiteral("Se indexa todo tipo de archivo, sin excepciones por "
                                   "extensión."));
    filaInterruptor(QStringLiteral("index.folderSizes"),
                    QStringLiteral("Calcular el tamaño de las carpetas"),
                    QStringLiteral("Se hace en segundo plano, sin trabar la búsqueda."));
    filaPastilla(QStringLiteral("Unidades y carpetas"), QString(), &m_unidades);
    m_unidades->establecerTexto(QStringLiteral("Elegir"));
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
                QStringLiteral("Ya se indexa %1. Usa «Revisar el índice» para que "
                               "aparezca lo que hay dentro.")
                    .arg(texto));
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
                QStringLiteral("No se pudo cambiar si Lemon aparece al encender."));
        }
    } else if (clave == QStringLiteral("windows.contextMenu")) {
        if (!integracion::establecerEntradaEnElMenu(valor.toBool())) {
            m_ajustes.establecer(clave, !valor.toBool());
            if (auto* sw = m_interruptores.value(clave))
                sw->establecer(!valor.toBool(), /*avisando=*/false);
            emit avisoPedido(
                QStringLiteral("No se pudo cambiar el menú del clic derecho."));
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

// ── los menús de las pastillas ──────────────────────────────────────────────

QString VistaConfiguracion::textoDeMonitor() const {
    const QString v = m_ajustes.texto(QStringLiteral("monitor"));
    if (v == QStringLiteral("cursor")) return QStringLiteral("Donde está el cursor");
    if (v == QStringLiteral("principal")) return QStringLiteral("El principal");
    const int n = v.toInt();
    const QList<QScreen*> pantallas = QGuiApplication::screens();
    if (n >= 0 && n < pantallas.size()) return pantallas.at(n)->name();
    return QStringLiteral("Donde está el cursor");
}

QString VistaConfiguracion::textoDeNavegador() const {
    const QString elegido = m_ajustes.texto(QStringLiteral("browser"));
    if (elegido.isEmpty()) {
        // Se dice cuál es, que es lo que hace la maqueta: "Predeterminado (Edge)".
        const QList<Navegador> hay = integracion::navegadoresInstalados();
        if (hay.size() > 1)
            return QStringLiteral("Predeterminado (%1)").arg(hay.at(1).nombre);
        return QStringLiteral("Predeterminado");
    }
    return elegido;
}

void VistaConfiguracion::elegirMonitor() {
    QMenu menu(this);
    QAction* cursor = menu.addAction(QStringLiteral("Donde está el cursor"));
    QAction* principal = menu.addAction(QStringLiteral("El principal"));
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
                ? (hay.size() > 1 ? QStringLiteral("Predeterminado (%1)").arg(hay.at(1).nombre)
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
        bool acepto = false;
        const QString escrito = QInputDialog::getText(
            this, QStringLiteral("Abrir Lemon"),
            QStringLiteral("La combinación, por ejemplo Ctrl+Alt+L:"), QLineEdit::Normal,
            m_ajustes.atajoAbrir(), &acepto);
        if (!acepto) {
            // Se vuelve a marcar la que estaba, que no se ha cambiado nada.
            m_atajo->elegir(loQueMarcaElAtajo(), /*avisando=*/false);
            return;
        }
        nuevo = escrito;
    }

    if (!m_ajustes.establecer(QStringLiteral("hotkey.open"), nuevo)) {
        emit avisoPedido(QStringLiteral("Esa combinación no vale. Prueba con otra."));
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

void VistaConfiguracion::elegirUnidades() {
    QMenu menu(this);
    QAction* dejarFuera = menu.addAction(QStringLiteral("Dejar fuera una carpeta…"));
    QAction* porNombre = menu.addAction(QStringLiteral("Dejar fuera por nombre…"));
    menu.addSeparator();
    QAction* revisar = menu.addAction(QStringLiteral("Revisar el índice"));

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
            this, QStringLiteral("La carpeta que quieres dejar fuera"));
        if (carpeta.isEmpty()) return;
        if (!reglas.anadirRuta(QDir::toNativeSeparators(carpeta))) return;
    } else if (elegida == porNombre) {
        bool acepto = false;
        const QString patron = QInputDialog::getText(
            this, QStringLiteral("Dejar fuera por nombre"),
            QStringLiteral("Por ejemplo node_modules o *.tmp:"), QLineEdit::Normal,
            QString(), &acepto);
        if (!acepto || patron.trimmed().isEmpty()) return;
        if (!reglas.anadirPatron(patron.trimmed())) return;
    } else {
        return;
    }

    reglas.guardar(*m_indice);
    refrescarLoIndexado();
    emit avisoPedido(QStringLiteral("Guardado. Usa «Revisar el índice» para que deje "
                                    "de aparecer lo que ya estaba."));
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
               Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("Configuración"));

    p.setFont(Fuentes::interfaz(tipo::configSubtitulo));
    p.setPen(m_tema.textoTenue);
    p.drawText(QRect(medida::configLateral,
                     medida::configCabeceraArriba + fmGrande.height() + 2,
                     width() - medida::configLateral * 2 - 30, p.fontMetrics().height()),
               Qt::AlignLeft | Qt::AlignVCenter,
               QStringLiteral("Todo se aplica al instante."));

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
