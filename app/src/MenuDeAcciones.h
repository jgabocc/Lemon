// El menú del clic derecho: **lo mismo que el panel, por otra puerta**.
//
// Para quien va rápido, igual que la consola es la ventana por otra puerta. La
// lista de acciones sale de `LoQueSePuedeHacer` y no de aquí: si el menú y el
// panel tuvieran cada uno la suya, se desincronizarían en dos fases.
//
// ── y que no parezca de Windows ─────────────────────────────────────────────
//
// Con la paleta y las tipografías de Lemon, sus medidas y su animación. Un
// `QMenu` con el estilo por defecto canta a diálogo del sistema, que es
// justamente lo que esta fase viene a quitar. Por eso está pintado a mano y no
// es un `QMenu`.
//
// ── y desde el teclado ──────────────────────────────────────────────────────
//
// Con la tecla de menú contextual o Shift+F10, porque Lemon se usa sin soltar
// las manos y el foco vive en el campo de texto. Flechas para moverse, Enter
// para elegir, Escape para cerrar sin hacer nada.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The right-click menu: **the same as the panel, through another door.**
//
// The action list comes from `LoQueSePuedeHacer`, not from here: if the menu and
// the panel each had their own, they would drift apart within two phases.
//
// Painted by hand rather than being a `QMenu`, because a default-styled `QMenu`
// screams system dialog, which is exactly what this phase removes.
#pragma once

#include <QList>
#include <QWidget>

#include "LoQueSePuedeHacer.h"
#include "lemon/Theme.h"

namespace lemon {

class MenuDeAcciones : public QWidget {
    Q_OBJECT

public:
    explicit MenuDeAcciones(QWidget* padre = nullptr);

    // Se abre con lo que se puede hacer y dónde. `donde` va en coordenadas del
    // padre; si no cabe, se sube o se mueve para que quepa entero: un menú
    // cortado por el borde es un menú con acciones que no se pueden pulsar.
    void abrirCon(const QList<Accion>& acciones, const QPoint& donde);
    void cerrar();

    void aplicarTema(const Tema& t);

    bool estaAbierto() const { return isVisible(); }
    // Cuál está señalada, para poder comprobarlo desde una prueba.
    QString laSenalada() const;

signals:
    void elegida(lemon::QueHacer que);
    void cerrado();

protected:
    void paintEvent(QPaintEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void focusOutEvent(QFocusEvent* e) override;

private:
    int alturaDe(int n) const;
    QRect areaDe(int n) const;
    int cualEstaEn(const QPoint& punto) const;
    void moverSenal(int cuanto);

    Tema m_tema = Tema::oscuro();
    QList<Accion> m_acciones;
    int m_senalada = 0;
};

}  // namespace lemon
