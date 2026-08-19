// El botón redondeado de 28 px que vive dentro de la barra de búsqueda: el
// engranaje que abre la configuración, y la cruz que vuelve de ella.
//
// El dibujo va a mano con las mismas formas de la maqueta, para que no dependa
// de ninguna tipografía de iconos.
#pragma once

#include <QWidget>

#include "lemon/Theme.h"

namespace lemon {

class BotonBarra : public QWidget {
    Q_OBJECT

public:
    enum class Dibujo { Engranaje, Cruz };

    explicit BotonBarra(Dibujo dibujo, QWidget* padre = nullptr);

    void aplicarTema(const Tema& t);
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
    Tema m_tema = Tema::oscuro();
    Dibujo m_dibujo;
    bool m_encima = false;
};

}  // namespace lemon
