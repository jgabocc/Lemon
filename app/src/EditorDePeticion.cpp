#include "EditorDePeticion.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStackedLayout>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>

#include "ControlesConfig.h"
#include "Fuentes.h"
#include "ParesEditables.h"
#include "lemon/Textos.h"
#include "lemon/Theme.h"

namespace lemon {
namespace {

constexpr int kHueco = 8;

QString hojaDeCasilla(const Tema& t) {
    return QStringLiteral(R"(
QLineEdit, QPlainTextEdit { background: transparent; color: %1;
  border: 1px solid %2; border-radius: 6px; padding: 6px 9px; }
QLineEdit:focus, QPlainTextEdit:focus { border-color: %3; }
)")
        .arg(t.texto.name(), t.membrana.name(QColor::HexArgb), t.cascara.name());
}

// Los pares que se guardan en un diccionario, en el orden en que se leen.
QList<QPair<QString, QString>> comoPares(const QHash<QString, QString>& de) {
    QList<QPair<QString, QString>> fuera;
    for (auto it = de.constBegin(); it != de.constEnd(); ++it)
        fuera.append({it.key(), it.value()});
    std::sort(fuera.begin(), fuera.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });
    return fuera;
}

QHash<QString, QString> comoDiccionario(const QList<QPair<QString, QString>>& de) {
    QHash<QString, QString> fuera;
    for (const auto& par : de) fuera.insert(par.first, par.second);
    return fuera;
}

}  // namespace

EditorDePeticion::EditorDePeticion(QWidget* padre) : QWidget(padre) {
    setObjectName(QStringLiteral("api-editor"));
    construir();
}

void EditorDePeticion::construir() {
    auto* v = new QVBoxLayout(this);
    // El mismo margen lateral que las filas de al lado.
    //
    // La columna de la configuracion no lleva margen: cada fila se pinta el
    // suyo. Un bloque que se anade a esa columna y no se lo pone llega hasta
    // el borde, y ahi se veia -- el editor de peticiones pegado al cristal
    // mientras la fila de encima respiraba.
    v->setContentsMargins(medida::configLateral, 0, medida::configLateral, 0);
    v->setSpacing(kHueco);

    // ── el nombre ───────────────────────────────────────────────────────
    m_nombre = new QLineEdit(this);
    m_nombre->setObjectName(QStringLiteral("api-nombre"));
    m_nombre->setPlaceholderText(T(Txt::api_comoSeLlama));
    v->addWidget(m_nombre);

    // ── el verbo y la direccion, en la misma linea ──────────────────────
    //
    // Es la linea que se lee primero y la que dice **que va a pasar**: el resto
    // son detalles de esa frase.
    auto* arriba = new QHBoxLayout;
    arriba->setSpacing(kHueco);

    m_verbo = new Segmentado(this);
    m_verbo->setObjectName(QStringLiteral("api-verbo"));
    m_verbo->establecerOpciones({{QStringLiteral("GET"), QStringLiteral("GET")},
                                 {QStringLiteral("POST"), QStringLiteral("POST")},
                                 {QStringLiteral("PUT"), QStringLiteral("PUT")},
                                 {QStringLiteral("PATCH"), QStringLiteral("PATCH")},
                                 {QStringLiteral("DELETE"), QStringLiteral("DELETE")}});
    m_verbo->elegir(QStringLiteral("GET"), /*avisando=*/false);
    arriba->addWidget(m_verbo);

    m_direccion = new QLineEdit(this);
    m_direccion->setObjectName(QStringLiteral("api-direccion"));
    m_direccion->setPlaceholderText(T(Txt::api_direccion));
    arriba->addWidget(m_direccion, 1);
    v->addLayout(arriba);

    // ── las secciones ───────────────────────────────────────────────────
    m_secciones = new Segmentado(this);
    m_secciones->setObjectName(QStringLiteral("api-secciones"));
    m_secciones->establecerOpciones(
        {{T(Txt::api_parametros), QStringLiteral("params")},
         {T(Txt::api_cabeceras), QStringLiteral("headers")},
         {T(Txt::api_auth), QStringLiteral("auth")},
         {T(Txt::api_galletas), QStringLiteral("cookies")},
         {T(Txt::api_cuerpo), QStringLiteral("body")}});
    connect(m_secciones, &Segmentado::elegida, this,
            &EditorDePeticion::ponerLaPagina);
    v->addWidget(m_secciones);

    auto* hoja = new QWidget(this);
    m_paginas = new QStackedLayout(hoja);
    m_paginas->setContentsMargins(0, 0, 0, 0);

    m_parametros = new ParesEditables(hoja);
    m_parametros->establecerPrefijoDeNombres(QStringLiteral("api-param"));
    m_paginas->addWidget(m_parametros);

    m_cabeceras = new ParesEditables(hoja);
    m_cabeceras->establecerPrefijoDeNombres(QStringLiteral("api-header"));
    m_paginas->addWidget(m_cabeceras);

    // ── la autenticacion ────────────────────────────────────────────────
    //
    // **Aqui va el nombre de la credencial, nunca su valor.** El valor esta en
    // el Almacen de Windows y se resuelve en el proceso que sale, que es el
    // unico que llega a verlo. Una casilla que aceptara el valor lo dejaria
    // escrito en la configuracion.
    auto* pagAuth = new QWidget(hoja);
    auto* vAuth = new QVBoxLayout(pagAuth);
    vAuth->setContentsMargins(0, 0, 0, 0);
    vAuth->setSpacing(kHueco);

    m_tipoDeAuth = new Segmentado(pagAuth);
    m_tipoDeAuth->setObjectName(QStringLiteral("api-auth-tipo"));
    m_tipoDeAuth->establecerOpciones(
        {{T(Txt::api_authNinguna), QStringLiteral("none")},
         {T(Txt::api_authCredencial), QStringLiteral("cred")},
         {QStringLiteral("JWT"), QStringLiteral("jwt")}});
    m_tipoDeAuth->elegir(QStringLiteral("none"), /*avisando=*/false);
    vAuth->addWidget(m_tipoDeAuth);

    m_credencial = new QLineEdit(pagAuth);
    m_credencial->setObjectName(QStringLiteral("api-credencial"));
    m_credencial->setPlaceholderText(T(Txt::api_nombreCredencial));
    vAuth->addWidget(m_credencial);

    auto* aviso = new QLabel(T(Txt::api_credencialAviso), pagAuth);
    aviso->setObjectName(QStringLiteral("api-credencial-aviso"));
    aviso->setWordWrap(true);
    aviso->setFont(Fuentes::interfaz(11));
    vAuth->addWidget(aviso);
    vAuth->addStretch(1);
    m_paginas->addWidget(pagAuth);

    m_galletas = new ParesEditables(hoja);
    m_galletas->establecerPrefijoDeNombres(QStringLiteral("api-cookie"));
    m_paginas->addWidget(m_galletas);

    m_cuerpo = new QPlainTextEdit(hoja);
    m_cuerpo->setObjectName(QStringLiteral("api-cuerpo"));
    m_cuerpo->setPlaceholderText(T(Txt::api_cuerpoEjemplo));
    m_paginas->addWidget(m_cuerpo);

    v->addWidget(hoja, 1);

    // ── y lo que se hace con ella ───────────────────────────────────────
    auto* abajo = new QHBoxLayout;
    abajo->setSpacing(kHueco);
    m_probar = new QPushButton(T(Txt::api_probar), this);
    m_probar->setObjectName(QStringLiteral("api-probar"));
    m_probar->setCursor(Qt::PointingHandCursor);
    connect(m_probar, &QPushButton::clicked, this,
            [this] { emit probarPedido(loQueHay()); });
    abajo->addWidget(m_probar);
    abajo->addStretch(1);

    m_cancelar = new QPushButton(T(Txt::detalle_cancelar), this);
    m_cancelar->setObjectName(QStringLiteral("api-cancelar"));
    m_cancelar->setCursor(Qt::PointingHandCursor);
    connect(m_cancelar, &QPushButton::clicked, this,
            &EditorDePeticion::cancelado);
    abajo->addWidget(m_cancelar);

    m_guardar = new QPushButton(T(Txt::editor_guardar), this);
    m_guardar->setObjectName(QStringLiteral("api-guardar"));
    m_guardar->setCursor(Qt::PointingHandCursor);
    connect(m_guardar, &QPushButton::clicked, this,
            [this] { emit guardarPedido(loQueHay()); });
    abajo->addWidget(m_guardar);
    v->addLayout(abajo);

    ponerLaPagina(QStringLiteral("params"));
}

void EditorDePeticion::ponerLaPagina(const QString& cual) {
    static const QStringList kOrden{QStringLiteral("params"), QStringLiteral("headers"),
                                    QStringLiteral("auth"), QStringLiteral("cookies"),
                                    QStringLiteral("body")};
    const int donde = kOrden.indexOf(cual);
    if (donde >= 0 && m_paginas) m_paginas->setCurrentIndex(donde);
}

void EditorDePeticion::aplicarTema(const Tema& t) {
    m_tema = t;
    const QString casillas = hojaDeCasilla(t);
    for (QLineEdit* c : findChildren<QLineEdit*>()) c->setStyleSheet(casillas);
    if (m_cuerpo) {
        m_cuerpo->setStyleSheet(casillas);
        m_cuerpo->setFont(Fuentes::datos(11.5));
    }
    for (Segmentado* s : findChildren<Segmentado*>()) s->aplicarTema(t);
    for (ParesEditables* p : findChildren<ParesEditables*>()) p->aplicarTema(t);

    for (QPushButton* b : findChildren<QPushButton*>())
        b->setStyleSheet(hojaDeBoton(t, b == m_guardar, false));

    if (auto* aviso = findChild<QLabel*>(QStringLiteral("api-credencial-aviso"))) {
        // Por hoja de estilo y no por paleta: con la paleta se quedaba en el
        // azul de serie, que en Lemon es el color de PowerShell y aqui no
        // significa nada.
        aviso->setStyleSheet(
            QStringLiteral("color:%1;").arg(t.textoSuave.name()));
    }
    update();
}

void EditorDePeticion::establecer(const Peticion_API& cual) {
    m_idOriginal = cual.nombre;
    m_nombre->setText(cual.nombre);
    m_verbo->elegir(cual.verbo.isEmpty() ? QStringLiteral("GET")
                                         : cual.verbo.toUpper(),
                    /*avisando=*/false);

    // La dirección y los parámetros son el mismo dato: lo que va detrás de `?`
    // se saca a filas para poder tocarlo de uno en uno.
    const QUrl url(cual.direccion);
    QList<QPair<QString, QString>> params;
    if (url.hasQuery()) {
        const QUrlQuery consulta(url);
        for (const auto& par : consulta.queryItems(QUrl::FullyDecoded))
            params.append({par.first, par.second});
        QUrl limpia = url;
        limpia.setQuery(QString());
        m_direccion->setText(limpia.toString());
    } else {
        m_direccion->setText(cual.direccion);
    }
    m_parametros->establecer(params);
    m_cabeceras->establecer(comoPares(cual.cabeceras));
    m_galletas->establecer(comoPares(cual.galletas));
    m_cuerpo->setPlainText(cual.cuerpo);

    if (!cual.jwt.isEmpty()) {
        m_tipoDeAuth->elegir(QStringLiteral("jwt"), false);
        m_credencial->setText(cual.jwt);
    } else if (!cual.credencial.isEmpty()) {
        m_tipoDeAuth->elegir(QStringLiteral("cred"), false);
        m_credencial->setText(cual.credencial);
    } else {
        m_tipoDeAuth->elegir(QStringLiteral("none"), false);
        m_credencial->clear();
    }

    m_secciones->elegir(QStringLiteral("params"), false);
    ponerLaPagina(QStringLiteral("params"));
}

Peticion_API EditorDePeticion::loQueHay() const {
    Peticion_API suya;
    suya.nombre = m_nombre->text().trimmed();
    suya.verbo = m_verbo->elegido();

    // Los parámetros se vuelven a montar en la dirección: son el mismo dato.
    QUrl url(m_direccion->text().trimmed());
    const QList<QPair<QString, QString>> params = m_parametros->pares();
    if (!params.isEmpty()) {
        QUrlQuery consulta;
        for (const auto& par : params) consulta.addQueryItem(par.first, par.second);
        url.setQuery(consulta);
    }
    suya.direccion = url.toString();

    suya.cabeceras = comoDiccionario(m_cabeceras->pares());
    suya.galletas = comoDiccionario(m_galletas->pares());
    suya.cuerpo = m_cuerpo->toPlainText();

    // **Solo el nombre.** Ni aquí ni en ningún sitio de la configuración entra
    // el valor de una credencial.
    const QString tipo = m_tipoDeAuth->elegido();
    const QString nombre = m_credencial->text().trimmed();
    if (tipo == QLatin1String("jwt"))
        suya.jwt = nombre;
    else if (tipo == QLatin1String("cred"))
        suya.credencial = nombre;

    // Si no se le puso nombre, se llama como la dirección: una petición sin
    // nombre no se puede volver a encontrar.
    if (suya.nombre.isEmpty()) suya.nombre = suya.direccion;
    return suya;
}

QSize EditorDePeticion::sizeHint() const { return {medida::panelAncho, 520}; }

}  // namespace lemon
