#include "ParesEditables.h"

#include <QHBoxLayout>
#include <QLineEdit>
#include <QVBoxLayout>

#include "Fuentes.h"
#include "lemon/Textos.h"

namespace lemon {
namespace {

constexpr int kHueco = 6;
// El nombre de una cabecera es corto y el valor es largo: `Content-Type` contra
// `application/json; charset=utf-8`. Repartir a partes iguales deja el valor
// cortado y el nombre con medio campo vacío.
constexpr int kPesoDelNombre = 2;
constexpr int kPesoDelValor = 3;

QString hojaDeCasilla(const Tema& t) {
    return QStringLiteral(R"(
QLineEdit { background: transparent; color: %1; border: 1px solid %2;
  border-radius: 6px; padding: 5px 8px; }
QLineEdit:focus { border-color: %3; }
QLineEdit[placeholderText] { color: %4; }
)")
        .arg(t.texto.name(), t.membrana.name(QColor::HexArgb), t.cascara.name(),
             t.textoSuave.name());
}

}  // namespace

ParesEditables::ParesEditables(QWidget* padre) : QWidget(padre) {
    m_columna = new QVBoxLayout(this);
    m_columna->setContentsMargins(0, 0, 0, 0);
    m_columna->setSpacing(kHueco);
    // Nace con su fila vacía: un hueco sin nada no invita a escribir.
    anadirFila(QString(), QString());
}

void ParesEditables::aplicarTema(const Tema& t) {
    m_tema = t;
    const QString hoja = hojaDeCasilla(t);
    for (const Fila& f : m_filas) {
        f.nombre->setStyleSheet(hoja);
        f.valor->setStyleSheet(hoja);
        f.nombre->setFont(Fuentes::datos(11.5));
        f.valor->setFont(Fuentes::datos(11.5));
    }
    update();
}

void ParesEditables::establecerPrefijoDeNombres(const QString& prefijo) {
    m_prefijo = prefijo;
    rehacerNombresDeObjeto();
}

void ParesEditables::anadirFila(const QString& nombre, const QString& valor) {
    auto* caja = new QWidget(this);
    auto* h = new QHBoxLayout(caja);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(kHueco);

    Fila f;
    f.caja = caja;
    f.nombre = new QLineEdit(nombre, caja);
    f.nombre->setPlaceholderText(T(Txt::pares_nombre));
    f.valor = new QLineEdit(valor, caja);
    f.valor->setPlaceholderText(T(Txt::pares_valor));

    h->addWidget(f.nombre, kPesoDelNombre);
    h->addWidget(f.valor, kPesoDelValor);

    connect(f.nombre, &QLineEdit::textEdited, this, [this] {
        cuidarLaUltima();
        emit cambiaron();
    });
    connect(f.valor, &QLineEdit::textEdited, this, [this] {
        cuidarLaUltima();
        emit cambiaron();
    });

    m_filas.append(f);
    m_columna->addWidget(caja);

    const QString hoja = hojaDeCasilla(m_tema);
    f.nombre->setStyleSheet(hoja);
    f.valor->setStyleSheet(hoja);
    f.nombre->setFont(Fuentes::datos(11.5));
    f.valor->setFont(Fuentes::datos(11.5));

    rehacerNombresDeObjeto();
    updateGeometry();
}

void ParesEditables::cuidarLaUltima() {
    if (m_filas.isEmpty()) return;
    const Fila& ultima = m_filas.last();
    if (ultima.nombre->text().isEmpty() && ultima.valor->text().isEmpty()) return;
    anadirFila(QString(), QString());
}

void ParesEditables::rehacerNombresDeObjeto() {
    if (m_prefijo.isEmpty()) return;
    for (int n = 0; n < m_filas.size(); ++n) {
        m_filas.at(n).nombre->setObjectName(
            QStringLiteral("%1-%2-name").arg(m_prefijo).arg(n));
        m_filas.at(n).valor->setObjectName(
            QStringLiteral("%1-%2-value").arg(m_prefijo).arg(n));
    }
}

QList<QPair<QString, QString>> ParesEditables::pares() const {
    QList<QPair<QString, QString>> fuera;
    for (const Fila& f : m_filas) {
        const QString n = f.nombre->text().trimmed();
        // **Una casilla de valor sin su nombre no es nada que mandar.** Se
        // ignora en silencio: la fila sigue ahí para que quien la dejó a medias
        // la termine, pero no se guarda media cabecera.
        if (n.isEmpty()) continue;
        fuera.append({n, f.valor->text()});
    }
    return fuera;
}

void ParesEditables::establecer(const QList<QPair<QString, QString>>& cuales) {
    for (const Fila& f : m_filas) {
        m_columna->removeWidget(f.caja);
        f.caja->hide();
        f.caja->deleteLater();
    }
    m_filas.clear();

    for (const auto& par : cuales) anadirFila(par.first, par.second);
    // Y la de siempre al final, esperando.
    anadirFila(QString(), QString());
    aplicarTema(m_tema);
}

QSize ParesEditables::sizeHint() const {
    const int alto = m_columna ? m_columna->totalSizeHint().height() : 0;
    return {200, qMax(32, alto)};
}

}  // namespace lemon
