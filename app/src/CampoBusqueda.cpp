#include "CampoBusqueda.h"

#include <QKeyEvent>

#include "Fuentes.h"

namespace lemon {

CampoBusqueda::CampoBusqueda(QWidget* padre) : QLineEdit(padre) {
    setFrame(false);
    setAttribute(Qt::WA_MacShowFocusRect, false);
    setPlaceholderText(tr("Buscar en el equipo"));
    setFont(Fuentes::display(tipo::campoBusqueda));
    setTextMargins(0, 0, 0, 0);
    setAttribute(Qt::WA_TranslucentBackground);
}

void CampoBusqueda::aplicarTema(const Tema& tema) {
    m_tema = tema;
    // Fondo transparente: el vidrio ya está pintado debajo.
    setStyleSheet(QStringLiteral(R"(
QLineEdit {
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

void CampoBusqueda::keyPressEvent(QKeyEvent* e) {
    switch (e->key()) {
        case Qt::Key_Down:
            emit bajarPedido();
            e->accept();
            return;
        case Qt::Key_Up:
            emit subirPedido();
            e->accept();
            return;
        case Qt::Key_Return:
        case Qt::Key_Enter:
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
    QLineEdit::keyPressEvent(e);
}

}  // namespace lemon
