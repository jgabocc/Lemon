#include "CampoBusqueda.h"
#include <QRegularExpression>
#include <QMimeData>

#include <QAbstractTextDocumentLayout>
#include <QKeyEvent>
#include <QScrollBar>
#include <QTextBlock>

#include "Fuentes.h"
#include "lemon/Textos.h"

namespace lemon {

CampoBusqueda::CampoBusqueda(QWidget* padre) : QPlainTextEdit(padre) {
    setFrameShape(QFrame::NoFrame);
    setAttribute(Qt::WA_MacShowFocusRect, false);
    setPlaceholderText(T(Txt::ventana_buscarEnElEquipo));
    setFont(Fuentes::display(tipo::campoBusqueda));
    setAttribute(Qt::WA_TranslucentBackground);

    // Sin barras: el alto lo pone la ventana, y crece con el texto.
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setLineWrapMode(QPlainTextEdit::WidgetWidth);
    setTabChangesFocus(true);
    document()->setDocumentMargin(0);

    connect(this, &QPlainTextEdit::textChanged, this, [this] {
        emit textEdited(text());
        const int ahora = lineas();
        if (ahora != m_ultimasLineas) {
            m_ultimasLineas = ahora;
            emit altoCambio();
        }
    });
}

QString CampoBusqueda::text() const { return toPlainText(); }

void CampoBusqueda::setText(const QString& texto) { setPlainText(texto); }

void CampoBusqueda::clear() { QPlainTextEdit::clear(); }

int CampoBusqueda::lineas() const {
    // Las de verdad, contando las que se parten solas al llegar al borde.
    int cuantas = 0;
    for (QTextBlock b = document()->begin(); b.isValid(); b = b.next())
        cuantas += qMax(1, b.layout() ? b.layout()->lineCount() : 1);
    return qMax(1, cuantas);
}

int CampoBusqueda::altoQueNecesita() const {
    return qRound(tipo::campoBusquedaInterlinea) * lineas();
}

void CampoBusqueda::aplicarTema(const Tema& tema) {
    m_tema = tema;
    // Fondo transparente: el vidrio ya está pintado debajo.
    setStyleSheet(QStringLiteral(R"(
QPlainTextEdit {
  background: transparent;
  border: none;
  color: %1;
  selection-background-color: %2;
  selection-color: %3;
}
)")
                      .arg(tema.texto.name(QColor::HexArgb),
                           tema.brote.name(QColor::HexArgb),
                           tema.solido.name(QColor::HexArgb)));

    QPalette p = palette();
    p.setColor(QPalette::PlaceholderText, tema.textoTenue);
    p.setColor(QPalette::Text, tema.texto);
    setPalette(p);
    update();
}

void CampoBusqueda::establecerQueSeAdmite(ClaseDeRespuesta cual) {
    m_clase = cual;
}

// Lo que va a medias también vale.
//
// Un número se escribe cifra a cifra: «1», «1,», «1,2». Si solo se admitiera lo
// que ya es un número completo, la coma no se podría teclear nunca y no habría
// forma de llegar a un decimal.
//
// **El separador decimal es el que quiera quien escribe.** Aquí se escribe con
// coma y en otros sitios con punto, y obligar a una de las dos formas es hacer
// que la mitad de la gente teclee algo que su teclado no pone donde espera. Los
// dos entran, y el que vuelve es siempre el punto: eso lo arregla `Respuestas`,
// no esta casilla.
bool CampoBusqueda::podriaLlegarASerlo(const QString& comoQuedaria) const {
    const QString t = comoQuedaria;
    if (t.isEmpty()) return true;   // borrarlo todo siempre se puede

    switch (m_clase) {
        case ClaseDeRespuesta::Texto:
        case ClaseDeRespuesta::SiONo:
            return true;

        case ClaseDeRespuesta::Entero: {
            static const QRegularExpression aMedias(QStringLiteral("^-?[0-9]*$"));
            return aMedias.match(t).hasMatch();
        }

        case ClaseDeRespuesta::Numero: {
            // Un solo separador, y las dos formas de escribirlo. Los miles no
            // se teclean: quien los quiera que los escriba, pero lo normal al
            // contestar una pregunta es teclear la cifra a secas.
            static const QRegularExpression aMedias(
                QStringLiteral("^-?[0-9]*([.,][0-9]*)?$"));
            return aMedias.match(t).hasMatch();
        }

        case ClaseDeRespuesta::Fecha: {
            static const QRegularExpression aMedias(
                QStringLiteral("^[0-9]{0,4}([/-][0-9]{0,4}){0,2}$"));
            return t.size() <= 10 && aMedias.match(t).hasMatch();
        }
    }
    return true;
}

void CampoBusqueda::insertFromMimeData(const QMimeData* de) {
    if (m_clase == ClaseDeRespuesta::Texto || !de || !de->hasText()) {
        QPlainTextEdit::insertFromMimeData(de);
        return;
    }

    QString comoQuedaria = text();
    const QTextCursor c = textCursor();
    comoQuedaria.replace(c.selectionStart(),
                         c.selectionEnd() - c.selectionStart(), de->text());
    if (!podriaLlegarASerlo(comoQuedaria)) return;
    QPlainTextEdit::insertFromMimeData(de);
}

void CampoBusqueda::keyPressEvent(QKeyEvent* e) {
    const bool conMayusculas = e->modifiers().testFlag(Qt::ShiftModifier);

    // Ctrl+C con algo seleccionado en el campo copia eso, como en cualquier
    // sitio. Sin nada seleccionado no habria nada que copiar, y es entonces
    // cuando se entiende que lo que se quiere es la salida de los comandos.
    if (e->key() == Qt::Key_C && e->modifiers().testFlag(Qt::ControlModifier)
        && !textCursor().hasSelection()) {
        emit copiarLaSalidaPedida();
        e->accept();
        return;
    }

    switch (e->key()) {
        case Qt::Key_Down:
            // Con varias líneas, bajar dentro del texto es lo natural; solo se
            // manda arriba cuando ya se está en la última.
            if (textCursor().blockNumber() < document()->blockCount() - 1) break;
            emit bajarPedido();
            e->accept();
            return;

        case Qt::Key_Up:
            if (textCursor().blockNumber() > 0) break;
            emit subirPedido();
            e->accept();
            return;

        case Qt::Key_Return:
        case Qt::Key_Enter:
            // Shift+Enter añade una línea; Enter a secas lanza lo que haya.
            if (conMayusculas) break;
            if (e->modifiers().testFlag(Qt::ControlModifier)) {
                emit aceptarConControlPedido();
                e->accept();
                return;
            }
            emit aceptarPedido();
            e->accept();
            return;

        case Qt::Key_Escape:
            emit cerrarPedido();
            e->accept();
            return;

        default:
            break;
    }

    // ── y lo que se está escribiendo, si se pide de una clase ───────────
    //
    // Va **al final** a propósito: las teclas de navegación y los atajos ya se
    // han atendido arriba, así que aquí solo queda lo que de verdad escribe.
    if (m_clase != ClaseDeRespuesta::Texto && !e->text().isEmpty()
        && e->text().at(0).isPrint() && !(e->modifiers() & Qt::ControlModifier)) {
        QString comoQuedaria = text();
        const QTextCursor c = textCursor();
        comoQuedaria.replace(c.selectionStart(),
                             c.selectionEnd() - c.selectionStart(), e->text());
        if (!podriaLlegarASerlo(comoQuedaria)) {
            e->accept();
            return;
        }
    }

    QPlainTextEdit::keyPressEvent(e);
}

}  // namespace lemon
