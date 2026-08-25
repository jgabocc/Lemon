#include "PanelDeMacros.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLayout>
#include <QPushButton>
#include <QTimer>
#include <QStackedLayout>
#include <QVBoxLayout>

#include "EditorDeMacro.h"
#include "ControlesConfig.h"
#include "Preguntar.h"
#include "Fuentes.h"
#include "AnfitrionDeMacro.h"   // queSignifica(Permiso)
#include "QueHaceCadaVerbo.h"
#include "lemon/Indice.h"
#include "lemon/Textos.h"

namespace lemon {
namespace {

// La macro que sale al pulsar «Nueva». No es un archivo vacío: una macro vacía
// no enseña nada, y la primera que alguien ve es la que le explica el modelo.
QString laDeEmpezar() {
    return QStringLiteral(
        "-- %1\n"
        "-- requires: read\n"
        "\n"
        "local encontrados = lemon.search(\"*.pdf\")\n"
        "lemon.message(#encontrados .. \" PDF\")\n")
        .arg(T(Txt::editor_nueva));
}

}  // namespace

PanelDeMacros::PanelDeMacros(Indice* indice, QWidget* padre)
    : QWidget(padre), m_indice(indice) {
    setObjectName(QStringLiteral("macros-panel"));
    construir();
    recargar();
}

QSize PanelDeMacros::sizeHint() const {
    if (editando()) return {medida::panelAncho, 520};

    // **Lo que ocupa, no un número fijo.** Estaban puestos 240 píxeles pasara lo
    // que pasara, así que a partir de cuatro macros la lista se salía del hueco
    // y el botón de crear una nueva quedaba pisando lo de debajo. Cuantas macros
    // tenga cada uno no lo sabe nadie de antemano: lo dice el contenido.
    const int alto = m_hojaLista && m_hojaLista->layout()
                         ? m_hojaLista->layout()->totalSizeHint().height()
                         : 240;
    return {medida::panelAncho, qMax(120, alto)};
}

bool PanelDeMacros::editando() const {
    return m_capas && m_capas->currentIndex() == 1;
}

void PanelDeMacros::construir() {
    m_capas = new QStackedLayout(this);
    m_capas->setContentsMargins(0, 0, 0, 0);

    // ── la lista ────────────────────────────────────────────────────────────
    m_hojaLista = new QWidget(this);
    m_hojaLista->setObjectName(QStringLiteral("macro-lista"));
    auto* vLista = new QVBoxLayout(m_hojaLista);
    vLista->setContentsMargins(0, 0, 0, 0);
    vLista->setSpacing(6);

    m_filas = new QVBoxLayout;
    m_filas->setContentsMargins(0, 0, 0, 0);
    m_filas->setSpacing(4);
    vLista->addLayout(m_filas);
    vLista->addStretch(0);

    // La accion de crear va **arriba y a la derecha**, en una pastilla, igual que
    // «anadir una base» en la pestana de al lado. Abajo y a la izquierda era otra
    // forma de hacer lo mismo en la misma ventana, que es una de mas.
    m_nueva = new Pastilla(m_hojaLista);
    m_nueva->setObjectName(QStringLiteral("macro-nueva"));
    m_nueva->establecerTexto(T(Txt::editor_nueva));
    connect(m_nueva, &Pastilla::pulsada, this, [this] { abrirEditor(Macro{}); });

    auto* cabecera = new FilaAjuste(T(Txt::config_macros),
                                    T(Txt::editor_macrosDetalle), m_nueva,
                                    m_hojaLista);
    cabecera->setObjectName(QStringLiteral("macro-cabecera"));
    cabecera->establecerConLinea(false);
    vLista->insertWidget(0, cabecera);

    m_capas->addWidget(m_hojaLista);

    // ── el editor ───────────────────────────────────────────────────────────
    m_hojaEditor = new QWidget(this);
    auto* vEd = new QVBoxLayout(m_hojaEditor);
    vEd->setContentsMargins(0, 0, 0, 0);
    vEd->setSpacing(8);

    auto* arriba = new QHBoxLayout;
    arriba->setSpacing(8);
    m_nombre = new QLineEdit(m_hojaEditor);
    m_nombre->setObjectName(QStringLiteral("macro-nombre"));
    m_nombre->setPlaceholderText(T(Txt::editor_nombre));
    m_alias = new QLineEdit(m_hojaEditor);
    m_alias->setObjectName(QStringLiteral("macro-alias"));
    m_alias->setPlaceholderText(T(Txt::editor_alias));
    arriba->addWidget(m_nombre, 2);
    arriba->addWidget(m_alias, 1);
    vEd->addLayout(arriba);

    m_editor = new EditorDeMacro(m_hojaEditor);
    vEd->addWidget(m_editor, 1);

    // La línea que dice qué ha entendido Lemon. Se actualiza mientras se
    // escribe: un permiso mal escrito no puede descubrirse al guardar.
    m_estadoPermisos = new QLabel(m_hojaEditor);
    m_estadoPermisos->setObjectName(QStringLiteral("macro-permisos"));
    m_estadoPermisos->setWordWrap(true);
    vEd->addWidget(m_estadoPermisos);

    m_estadoSintaxis = new QLabel(m_hojaEditor);
    m_estadoSintaxis->setObjectName(QStringLiteral("macro-sintaxis"));
    m_estadoSintaxis->setWordWrap(true);
    vEd->addWidget(m_estadoSintaxis);

    connect(m_editor, &EditorDeMacro::permisosCambiaron, this,
            [this](const LoQuePide&) { repintarElEstado(); });
    connect(m_editor, &EditorDeMacro::revisionHecha, this,
            [this](int linea, const QString& porque) {
                m_lineaMala = linea;
                m_porqueMalo = porque;
                repintarElEstado();
            });

    auto* abajo = new QHBoxLayout;
    abajo->setSpacing(8);

    auto* probar = new QPushButton(T(Txt::editor_probar), m_hojaEditor);
    probar->setObjectName(QStringLiteral("macro-probar"));
    probar->setCursor(Qt::PointingHandCursor);
    connect(probar, &QPushButton::clicked, this,
            [this] { emit probarPedido(m_editor->toPlainText()); });

    auto* guardarlo = new QPushButton(T(Txt::editor_guardar), m_hojaEditor);
    m_guardar = guardarlo;
    guardarlo->setObjectName(QStringLiteral("macro-guardar"));
    guardarlo->setCursor(Qt::PointingHandCursor);
    connect(guardarlo, &QPushButton::clicked, this, &PanelDeMacros::guardar);

    auto* volver = new QPushButton(T(Txt::detalle_cancelar), m_hojaEditor);
    volver->setObjectName(QStringLiteral("macro-cancelar"));
    volver->setCursor(Qt::PointingHandCursor);
    connect(volver, &QPushButton::clicked, this, &PanelDeMacros::cerrarEditor);

    abajo->addWidget(probar);
    abajo->addWidget(guardarlo);
    abajo->addWidget(volver);
    abajo->addStretch(1);
    vEd->addLayout(abajo);

    m_capas->addWidget(m_hojaEditor);
    m_capas->setCurrentIndex(0);
}

void PanelDeMacros::aplicarTema(const Tema& t) {
    m_tema = t;
    // Los botones de esta pestaña no los tocaba nadie, así que Windows los
    // pintaba a su manera: tres grises de sistema en medio del vidrio.
    for (FilaAjuste* f : findChildren<FilaAjuste*>()) f->aplicarTema(t);
    if (m_nueva) m_nueva->aplicarTema(t);
    for (QPushButton* b : findChildren<QPushButton*>()) {
        const bool esPrincipal = b == m_guardar;
        // **Sin rojos por fila.** En el resto de la configuracion no hay
        // ninguno, y cinco «quitar» en rojo uno debajo de otro gritan sin
        // decir nada. Lo que quita algo avisa **cuando se pulsa**, que es
        // cuando hace falta: ahi si va el rojo, en el boton de la pregunta.
        b->setStyleSheet(hojaDeBoton(t, esPrincipal, false));
        b->setFont(Fuentes::interfaz(11.5));
    }
    if (m_editor) m_editor->aplicarTema(t);
    if (m_estadoPermisos)
        m_estadoPermisos->setFont(Fuentes::interfaz(12));
    if (m_estadoSintaxis) m_estadoSintaxis->setFont(Fuentes::datos(12));
    repintarLaLista();
    repintarElEstado();
}

// ── la lista ────────────────────────────────────────────────────────────────

void PanelDeMacros::recargar() {
    m_macros = Guardadas::todas();
    repintarLaLista();
    // El hueco depende de cuantas haya, asi que quien lo coloca tiene que
    // volver a preguntar. Sin esto la lista crece y el sitio no.
    updateGeometry();
}

void PanelDeMacros::repintarLaLista() {
    if (!m_filas) return;

    while (QLayoutItem* v = m_filas->takeAt(0)) {
        if (QWidget* w = v->widget()) {
            // **Escondido ya, borrado despues.** `deleteLater` deja el widget
            // vivo y visible hasta que el bucle de eventos pase, y entretanto se
            // queda pintado en su sitio de antes: el «no hay macros» se veia
            // encima del titulo de la lista nueva.
            w->hide();
            w->setObjectName(QString());
            w->deleteLater();
        }
        delete v;
    }

    if (m_macros.isEmpty()) {
        auto* nada = new QLabel(T(Txt::editor_sinMacros), m_hojaLista);
        nada->setObjectName(QStringLiteral("macro-vacio"));
        nada->setFont(Fuentes::interfaz(12));
        m_filas->addWidget(nada);
        return;
    }

    // **Con las mismas piezas que el resto de la configuracion.**
    //
    // Esta lista se habia hecho a mano —una fila suya, con botones sueltos— y se
    // notaba al lado de la pestana de las bases: alli cada cosa es un titulo, una
    // linea de debajo que la explica y su control a la derecha, con su raya de
    // separacion. Aqui era otra cosa en la misma ventana. `FilaAjuste` es esa
    // pieza, y usarla es lo que hace que se vea igual sin copiar medidas.
    bool primera = true;
    for (const Macro& m : m_macros) {
        // Los dos botones viajan juntos dentro del hueco del control.
        auto* mandos = new QWidget(m_hojaLista);
        auto* h = new QHBoxLayout(mandos);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(6);

        // **Pintados al nacer, no despues.** El tema los pintaba y acto seguido
        // rehacia la lista, asi que los que se veian eran siempre los de
        // Windows. Y ademas la lista se rehace sola al guardar o al quitar una,
        // no solo al cambiar de tema.
        auto* editar = new QPushButton(T(Txt::editor_editar), mandos);
        editar->setObjectName(QStringLiteral("macro-editar-") + m.id);
        editar->setProperty("macro", m.id);
        editar->setCursor(Qt::PointingHandCursor);
        editar->setStyleSheet(hojaDeBoton(m_tema, false, false));
        editar->setFont(Fuentes::interfaz(11.5));
        const QString id = m.id;
        connect(editar, &QPushButton::clicked, this,
                [this, id] { abrirEditor(Guardadas::porId(id)); });
        h->addWidget(editar);

        auto* quitarlo = new QPushButton(T(Txt::editor_quitar), mandos);
        quitarlo->setObjectName(QStringLiteral("macro-quitar-") + m.id);
        quitarlo->setProperty("macro", m.id);
        quitarlo->setCursor(Qt::PointingHandCursor);
        quitarlo->setStyleSheet(hojaDeBoton(m_tema, false, false));
        quitarlo->setFont(Fuentes::interfaz(11.5));
        // ── quitar pide dos clics, y el segundo dice que si ─────────
        //
        // Esto borraba la macro con **un** clic y sin decir nada: un roce con el
        // raton y lo escrito se iba, sin papelera y sin volver atras.
        //
        // Y no es un cuadro de pregunta a proposito: el cuadro abre un bucle de
        // eventos anidado, y abrirlo desde un boton que vive dentro del area que
        // se desplaza deja la ventana trabada —esta apuntado como fallo aparte—.
        // Aqui la pregunta esta **en el propio boton**: el primer clic lo
        // convierte en «¿seguro?» y solo el segundo quita. Un clic sin querer no
        // borra nada, y el que quiere borrar lo dice dos veces.
        //
        // Se le da la vuelta sola a los cuatro segundos: un boton que se queda
        // preguntando para siempre es una trampa para el clic siguiente.
        connect(quitarlo, &QPushButton::clicked, this, [this, id, quitarlo] {
            if (quitarlo->property("seguro").toBool()) {
                quitar(id);
                return;
            }
            quitarlo->setProperty("seguro", true);
            quitarlo->setText(T(Txt::editor_quitarSeguro));
            quitarlo->setStyleSheet(hojaDeBoton(m_tema, false, /*peligro=*/true));
            QTimer::singleShot(4000, quitarlo, [this, quitarlo] {
                if (!quitarlo->property("seguro").toBool()) return;
                quitarlo->setProperty("seguro", false);
                quitarlo->setText(T(Txt::editor_quitar));
                quitarlo->setStyleSheet(hojaDeBoton(m_tema, false, false));
            });
        });
        h->addWidget(quitarlo);

        // Que permisos tiene, **debajo del nombre**: es la pregunta que se hace
        // quien mira la lista, y es lo mismo que hace la fila de una base con su
        // motor y su ruta. Flotando a la derecha se leia como la etiqueta del
        // boton de al lado.
        QStringList cuales;
        for (Permiso p : permisosEnOrden())
            if (m.pide.permisos.contains(p)) cuales.append(nombreDePermiso(p));
        // Con nombre propio: los casos de interfaz hablan de «el nombre de la
        // macro tal» y «los permisos de la macro tal», no de «la tercera fila».
        const QString debajo = cuales.isEmpty()
                                   ? T(Txt::editor_sinPermisos)
                                   : cuales.join(QStringLiteral(" · "));

        // Una que borra o que llega a Windows **se distingue a simple vista**,
        // con el mismo simbolo que la marca en la fila de resultados.
        auto* fila = new FilaAjuste(m.esDeLasQuePreguntan()
                                        ? QStringLiteral("⚠  ") + m.nombre
                                        : m.nombre,
                                    debajo, mandos, m_hojaLista);
        // Con su identificador dentro: sin eso un caso solo puede hablar de «la
        // primera fila», y en cuanto hay mas de una macro eso no dice nada.
        fila->setObjectName(QStringLiteral("macro-fila-") + m.id);
        fila->setProperty("macro", m.id);
        fila->establecerConLinea(!primera);
        primera = false;
        fila->aplicarTema(m_tema);

        m_filas->addWidget(fila);
    }

    // **Y se recalcula el hueco de verdad.**
    //
    // Sin esto la lista crece y el sitio no: la disposicion guarda el alto que
    // calculo la ultima vez, y mientras el panel no se enseñe nadie se lo pide
    // otra vez. Con la configuracion abierta y macros nuevas, la lista se salia
    // por abajo pisando lo de debajo.
    //
    // **Se invalida, no se recoloca.** `activate()` coloca las piezas en el
    // acto, y esto corre al entrar en la pestana, cuando las demas todavia no se
    // han escondido: media configuracion aparecia encima de la otra media. Con
    // invalidar basta para que el alto se vuelva a calcular cuando toque.
    if (QLayout* suya = m_hojaLista ? m_hojaLista->layout() : nullptr) {
        m_filas->invalidate();
        suya->invalidate();
    }
    updateGeometry();
}

// ── el editor ───────────────────────────────────────────────────────────────

void PanelDeMacros::abrirEditor(const Macro& cual) {
    m_idEditando = cual.id;
    m_nombre->setText(cual.nombre);
    m_editor->setPlainText(cual.vale() ? cual.fuente : laDeEmpezar());
    m_alias->setText(m_indice && cual.vale()
                         ? m_indice->aliasDe(cual.ruta).value(0)
                         : QString());
    m_capas->setCurrentIndex(1);
    updateGeometry();
    m_editor->setFocus(Qt::OtherFocusReason);
    repintarElEstado();
}

void PanelDeMacros::cerrarEditor() {
    m_capas->setCurrentIndex(0);
    m_idEditando.clear();
    updateGeometry();
}

void PanelDeMacros::guardar() {
    QString malos;
    const Macro guardada = Guardadas::guardar(
        m_idEditando.isEmpty() ? Guardadas::idDe(m_nombre->text())
                               : m_idEditando,
        m_editor->toPlainText(), &malos);

    // Un permiso que no se reconoce **no se guarda**. Es la misma regla que
    // hace cumplir la consola: un nombre mal escrito no puede pasar por «no
    // pide ese permiso».
    if (!guardada.vale()) {
        repintarElEstado();
        return;
    }

    if (m_indice) {
        for (const QString& viejo : m_indice->aliasDe(guardada.ruta))
            m_indice->quitarAlias(viejo);
        if (!m_alias->text().trimmed().isEmpty())
            m_indice->ponerAlias(m_alias->text().trimmed(), guardada.ruta);
    }

    recargar();
    cerrarEditor();
    emit cambiaron();
}

void PanelDeMacros::quitar(const QString& id) {
    const Macro m = Guardadas::porId(id);
    if (!m.vale()) return;


    if (m_indice) m_indice->quitarFavorito(m.ruta);
    Guardadas::borrar(id);
    recargar();
    emit cambiaron();
}

void PanelDeMacros::repintarElEstado() {
    if (!m_editor || !m_estadoPermisos) return;

    const LoQuePide& pide = m_editor->loQuePide();

    QString texto;
    QColor color = m_tema.textoSuave;
    if (!pide.noSeReconocen.isEmpty()) {
        texto = F(Txt::editor_noSeReconoce)
                    .con(QStringLiteral("cuales"),
                         pide.noSeReconocen.join(QStringLiteral(", ")));
        color = m_tema.peligro;
    } else if (pide.permisos.isEmpty()) {
        texto = T(Txt::editor_pideNada);
    } else {
        QStringList cuales;
        for (Permiso p : permisosEnOrden())
            if (pide.permisos.contains(p)) cuales.append(queSignifica(p));
        texto = F(Txt::editor_pide)
                    .con(QStringLiteral("cuales"),
                         cuales.join(QStringLiteral(" · ")));
    }
    m_estadoPermisos->setText(texto);
    QPalette p = m_estadoPermisos->palette();
    p.setColor(QPalette::WindowText, color);
    m_estadoPermisos->setPalette(p);

    // Y si compila. El texto es corto a proposito: el sitio donde se ve el
    // error es la linea subrayada, no un parrafo al pie.
    if (m_estadoSintaxis) {
        const bool mal = m_lineaMala > 0;
        m_estadoSintaxis->setText(
            mal ? QString(F(Txt::editor_noCompila)
                              .con(QStringLiteral("linea"), m_lineaMala)
                              .con(QStringLiteral("porque"), m_porqueMalo))
                : T(Txt::editor_compila));
        QPalette q = m_estadoSintaxis->palette();
        q.setColor(QPalette::WindowText, mal ? m_tema.peligro : m_tema.textoTenue);
        m_estadoSintaxis->setPalette(q);
    }
}

}  // namespace lemon
