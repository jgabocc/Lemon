#include "EditorDeFlujo.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "ControlesConfig.h"
#include "Fuentes.h"
#include "ParesEditables.h"
#include "lemon/EjecutorDeFlujo.h"
#include "lemon/FlujosGuardados.h"
#include "lemon/Textos.h"
#include "lemon/Theme.h"

namespace lemon {
namespace {

constexpr int kHueco = 8;

QString hojaDeCasilla(const Tema& t) {
    return QStringLiteral(R"(
QLineEdit { background: transparent; color: %1;
  border: 1px solid %2; border-radius: 6px; padding: 6px 9px; }
QLineEdit:focus { border-color: %3; }
)")
        .arg(t.texto.name(), t.membrana.name(QColor::HexArgb), t.cascara.name());
}

QString hojaDeBloque(const Tema& t) {
    return QStringLiteral("QWidget#flow-paso { border: 1px solid %1; "
                          "border-radius: 10px; }")
        .arg(t.membrana.name(QColor::HexArgb));
}

QString deClase(ClaseDePaso c) {
    switch (c) {
        case ClaseDePaso::Macro:
            return QStringLiteral("macro");
        case ClaseDePaso::Consulta:
            return QStringLiteral("query");
        case ClaseDePaso::Peticion:
            break;
    }
    return QStringLiteral("request");
}

ClaseDePaso aClase(const QString& que) {
    if (que == QLatin1String("macro")) return ClaseDePaso::Macro;
    if (que == QLatin1String("query")) return ClaseDePaso::Consulta;
    return ClaseDePaso::Peticion;
}

}  // namespace

EditorDeFlujo::EditorDeFlujo(QWidget* padre) : QWidget(padre) {
    setObjectName(QStringLiteral("flow-editor"));
    construir();
}

void EditorDeFlujo::construir() {
    auto* v = new QVBoxLayout(this);
    // El margen lateral de la columna, igual que en el editor de peticiones.
    v->setContentsMargins(medida::configLateral, 0, medida::configLateral, 0);
    v->setSpacing(kHueco);

    m_nombre = new QLineEdit(this);
    m_nombre->setObjectName(QStringLiteral("flow-nombre"));
    m_nombre->setPlaceholderText(T(Txt::flujo_comoSeLlama));
    v->addWidget(m_nombre);

    // ── el plan, arriba y siempre a la vista ────────────────────────────
    //
    // No es un adorno: es **lo único que dice en qué orden va a pasar todo**, y
    // ese orden no se escribe, se deduce. Sin verlo, quien escribe el flujo no
    // tiene forma de comprobar que entendió bien de qué depende cada paso.
    m_plan = new QLabel(this);
    m_plan->setObjectName(QStringLiteral("flow-plan"));
    m_plan->setWordWrap(true);
    v->addWidget(m_plan);

    auto* caja = new QWidget(this);
    m_pasos = new QVBoxLayout(caja);
    m_pasos->setContentsMargins(0, 0, 0, 0);
    m_pasos->setSpacing(kHueco);
    v->addWidget(caja);

    m_anadir = new QPushButton(T(Txt::flujo_anadirPaso), this);
    m_anadir->setObjectName(QStringLiteral("flow-anadir-paso"));
    m_anadir->setCursor(Qt::PointingHandCursor);
    connect(m_anadir, &QPushButton::clicked, this, [this] {
        anadirBloque(PasoDelFlujo{});
        repasarElPlan();
    });
    v->addWidget(m_anadir);
    v->addStretch(1);

    auto* abajo = new QHBoxLayout;
    abajo->setSpacing(kHueco);

    m_probar = new QPushButton(T(Txt::api_probar), this);
    m_probar->setObjectName(QStringLiteral("flow-probar"));
    m_probar->setCursor(Qt::PointingHandCursor);
    connect(m_probar, &QPushButton::clicked, this,
            [this] { emit probarPedido(loQueHay()); });
    abajo->addWidget(m_probar);
    abajo->addStretch(1);

    m_cancelar = new QPushButton(T(Txt::detalle_cancelar), this);
    m_cancelar->setObjectName(QStringLiteral("flow-cancelar"));
    m_cancelar->setCursor(Qt::PointingHandCursor);
    connect(m_cancelar, &QPushButton::clicked, this, &EditorDeFlujo::cancelado);
    abajo->addWidget(m_cancelar);

    m_guardar = new QPushButton(T(Txt::editor_guardar), this);
    m_guardar->setObjectName(QStringLiteral("flow-guardar"));
    m_guardar->setCursor(Qt::PointingHandCursor);
    connect(m_guardar, &QPushButton::clicked, this,
            [this] { emit guardarPedido(loQueHay()); });
    abajo->addWidget(m_guardar);
    v->addLayout(abajo);
}

void EditorDeFlujo::anadirBloque(const PasoDelFlujo& paso) {
    Bloque b;
    b.caja = new QWidget(this);
    b.caja->setObjectName(QStringLiteral("flow-paso"));
    auto* col = new QVBoxLayout(b.caja);
    col->setContentsMargins(10, 10, 10, 10);
    col->setSpacing(6);

    // ── la primera línea: cómo se llama y qué es ────────────────────────
    //
    // El nombre va **el primero** porque es por lo que lo señalan los demás:
    // `{{auth.token}}` habla de este nombre y de ningún otro.
    auto* arriba = new QHBoxLayout;
    arriba->setSpacing(kHueco);

    b.nombre = new QLineEdit(b.caja);
    b.nombre->setPlaceholderText(T(Txt::flujo_nombreDelPaso));
    b.nombre->setText(paso.nombre);
    connect(b.nombre, &QLineEdit::textChanged, this,
            [this] { repasarElPlan(); });
    arriba->addWidget(b.nombre, 1);

    b.clase = new Segmentado(b.caja);
    b.clase->establecerOpciones({{T(Txt::flujo_esMacro), QStringLiteral("macro")},
                                 {T(Txt::flujo_esConsulta), QStringLiteral("query")},
                                 {T(Txt::flujo_esPeticion), QStringLiteral("request")}});
    b.clase->elegir(deClase(paso.clase), /*avisando=*/false);
    arriba->addWidget(b.clase);

    b.quitar = new QPushButton(T(Txt::editor_quitar), b.caja);
    b.quitar->setCursor(Qt::PointingHandCursor);
    arriba->addWidget(b.quitar);
    col->addLayout(arriba);

    // ── la segunda: qué hace, y contra qué si es una consulta ───────────
    auto* medio = new QHBoxLayout;
    medio->setSpacing(kHueco);

    b.conexion = new QLineEdit(b.caja);
    b.conexion->setPlaceholderText(T(Txt::flujo_contraQueBase));
    b.conexion->setText(paso.conexion);
    b.conexion->setMaximumWidth(160);
    medio->addWidget(b.conexion);

    b.cual = new QLineEdit(b.caja);
    b.cual->setText(paso.cual);
    medio->addWidget(b.cual, 1);
    col->addLayout(medio);

    // ── y lo que mete, por partes ───────────────────────────────────────
    //
    // `body.id`, `headers.Authorization`: el nombre dice dónde va y el valor
    // puede llevar `{{otro.campo}}` dentro. De ahí sale el orden.
    b.valores = new ParesEditables(b.caja);
    QList<QPair<QString, QString>> pares;
    for (auto it = paso.valores.constBegin(); it != paso.valores.constEnd(); ++it)
        pares.append({it.key(), it.value()});
    std::sort(pares.begin(), pares.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });
    b.valores->establecer(pares);
    connect(b.valores, &ParesEditables::cambiaron, this,
            [this] { repasarElPlan(); });
    col->addWidget(b.valores);

    m_pasos->addWidget(b.caja);
    m_bloques.append(b);

    // El botón sabe qué bloque es **por dónde está ahora**, no por un número
    // guardado: quitar el de en medio corre a los de abajo, y un número
    // guardado apuntaría al que no es.
    connect(b.quitar, &QPushButton::clicked, this, [this, caja = b.caja] {
        for (int n = 0; n < m_bloques.size(); ++n)
            if (m_bloques.at(n).caja == caja) {
                quitarBloque(n);
                return;
            }
    });

    // Lo que se ve depende de qué clase de paso es: una consulta va contra una
    // base, una macro y una petición no.
    const auto acomodar = [b] {
        const bool esConsulta = b.clase->elegido() == QLatin1String("query");
        b.conexion->setVisible(esConsulta);
        b.cual->setPlaceholderText(esConsulta        ? T(Txt::flujo_laConsulta)
                                   : b.clase->elegido() == QLatin1String("macro")
                                       ? T(Txt::flujo_queMacro)
                                       : T(Txt::flujo_quePeticion));
    };
    connect(b.clase, &Segmentado::elegida, this, [acomodar, this](const QString&) {
        acomodar();
        repasarElPlan();
    });
    acomodar();
    rehacerNombresDeObjeto();
}

void EditorDeFlujo::quitarBloque(int cual) {
    if (cual < 0 || cual >= m_bloques.size()) return;
    QWidget* caja = m_bloques.at(cual).caja;
    m_bloques.removeAt(cual);
    m_pasos->removeWidget(caja);
    caja->deleteLater();
    rehacerNombresDeObjeto();
    repasarElPlan();
}

// Los nombres con los que un caso de prueba señala una casilla.
//
// Se rehacen enteros cada vez que cambia la lista: si se guardaran al crearlos,
// quitar el paso de en medio dejaría `flow-paso-2` apuntando al tercero.
void EditorDeFlujo::rehacerNombresDeObjeto() {
    for (int n = 0; n < m_bloques.size(); ++n) {
        const Bloque& b = m_bloques.at(n);
        const QString base = QStringLiteral("flow-paso-%1").arg(n);
        b.nombre->setObjectName(base + QStringLiteral("-nombre"));
        b.clase->setObjectName(base + QStringLiteral("-clase"));
        b.cual->setObjectName(base + QStringLiteral("-cual"));
        b.conexion->setObjectName(base + QStringLiteral("-conexion"));
        b.quitar->setObjectName(base + QStringLiteral("-quitar"));
        b.valores->establecerPrefijoDeNombres(base + QStringLiteral("-valor"));
    }
}

void EditorDeFlujo::repasarElPlan() {
    if (!m_plan) return;
    const Flujo suyo = loQueHay();

    if (suyo.pasos.isEmpty()) {
        m_plan->setText(T(Txt::flujo_planVacio));
        return;
    }

    const QString mal = FlujosGuardados::queLeFalta(suyo);
    if (!mal.isEmpty()) {
        m_plan->setText(mal);
        return;
    }
    m_plan->setText(
        F(Txt::flujo_planEs)
            .con(QStringLiteral("orden"),
                 EjecutorDeFlujo::plan(suyo).join(QStringLiteral("  →  "))));
}

void EditorDeFlujo::aplicarTema(const Tema& t) {
    m_tema = t;
    const QString casillas = hojaDeCasilla(t);
    for (QLineEdit* c : findChildren<QLineEdit*>()) c->setStyleSheet(casillas);
    for (Segmentado* s : findChildren<Segmentado*>()) s->aplicarTema(t);
    for (ParesEditables* p : findChildren<ParesEditables*>()) p->aplicarTema(t);
    for (QPushButton* b : findChildren<QPushButton*>())
        b->setStyleSheet(hojaDeBoton(t, b == m_guardar, false));
    for (const Bloque& b : m_bloques) b.caja->setStyleSheet(hojaDeBloque(t));

    if (m_plan) {
        m_plan->setFont(Fuentes::datos(11));
        m_plan->setStyleSheet(QStringLiteral("color:%1;").arg(t.textoSuave.name()));
    }
    update();
}

void EditorDeFlujo::establecer(const Flujo& cual) {
    m_nombreOriginal = cual.nombre;
    m_nombre->setText(cual.nombre);

    while (!m_bloques.isEmpty()) quitarBloque(0);
    for (const PasoDelFlujo& p : cual.pasos) anadirBloque(p);
    // Uno vacío para empezar: un editor sin ninguna casilla no dice qué hacer.
    if (m_bloques.isEmpty()) anadirBloque(PasoDelFlujo{});

    aplicarTema(m_tema);
    repasarElPlan();
}

Flujo EditorDeFlujo::loQueHay() const {
    Flujo suyo;
    suyo.nombre = m_nombre->text().trimmed();

    for (const Bloque& b : m_bloques) {
        PasoDelFlujo p;
        p.nombre = b.nombre->text().trimmed();
        p.clase = aClase(b.clase->elegido());
        p.cual = b.cual->text().trimmed();
        if (p.clase == ClaseDePaso::Consulta)
            p.conexion = b.conexion->text().trimmed();
        for (const auto& par : b.valores->pares())
            p.valores.insert(par.first, par.second);

        // Un bloque en blanco no es un paso: es la fila que espera. Contarlo
        // haría que el flujo no valiera nunca, porque un paso sin nombre no lo
        // puede señalar nadie.
        if (p.nombre.isEmpty() && p.cual.isEmpty() && p.valores.isEmpty()) continue;
        suyo.pasos.append(p);
    }
    return suyo;
}

QSize EditorDeFlujo::sizeHint() const { return {medida::panelAncho, 560}; }

}  // namespace lemon
