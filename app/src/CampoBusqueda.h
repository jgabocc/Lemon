// El campo donde se escribe.
//
// No pinta nada suyo: el vidrio de la barra ya lo pinta la ventana, y este
// widget solo pone el texto encima. Las teclas de navegación —flechas, Enter,
// Esc— no se las queda: las manda arriba, porque quien decide qué hacen es la
// ventana, que es la que sabe si hay algo elegido en la lista.
#pragma once

#include <QLineEdit>

#include "lemon/Theme.h"

namespace lemon {

class CampoBusqueda : public QLineEdit {
    Q_OBJECT

public:
    explicit CampoBusqueda(QWidget* padre = nullptr);

    void aplicarTema(const Tema& tema);

signals:
    void bajarPedido();
    void subirPedido();
    void aceptarPedido();
    void cerrarPedido();

protected:
    void keyPressEvent(QKeyEvent* e) override;

private:
    Tema m_tema = Tema::oscuro();
};

}  // namespace lemon
