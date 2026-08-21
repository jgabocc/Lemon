// Un botón de acción del panel de detalles: solo el dibujo, y el nombre al
// pasar por encima.
//
// Con el texto dentro, seis acciones apiladas ocupaban media columna y sus
// nombres —«Ver la carpeta que lo contiene»— obligaban al panel a ser más
// ancho de lo que hay, que es lo que salía cortado. En fila y sin texto caben
// las seis y sobra sitio.
#pragma once

#include <QWidget>

#include "lemon/Theme.h"

namespace lemon {

class BotonAccion : public QWidget {
    Q_OBJECT

public:
    enum class Dibujo {
        Abrir,       // la acción principal
        Carpeta,     // ver la carpeta que lo contiene
        Copiar,      // copiar la ruta
        Estrella,    // favorito
        Papelera,    // a la papelera, que se puede deshacer
        Borrar,      // del disco, que no
    };

    BotonAccion(Dibujo dibujo, const QString& queHace, QWidget* padre = nullptr);

    void aplicarTema(const Tema& t);
    // La estrella se pinta rellena cuando ya es favorito.
    void establecerMarcado(bool marcado);
    // Y su nombre cambia: «Añadir a favoritos» o «Quitar de favoritos».
    void establecerQueHace(const QString& queHace);

    QSize sizeHint() const override;

signals:
    void pulsado();

protected:
    void paintEvent(QPaintEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void enterEvent(QEnterEvent* e) override;
    void leaveEvent(QEvent* e) override;

private:
    QColor tinta() const;

    Tema m_tema = Tema::oscuro();
    Dibujo m_dibujo;
    bool m_encima = false;
    bool m_marcado = false;
};

}  // namespace lemon
