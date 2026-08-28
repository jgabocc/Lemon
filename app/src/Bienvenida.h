// La bienvenida: lo que se ve la primera vez, y solo la primera.
//
// Sin esto, instalar Lemon no enseña nada. Se queda esperando en la bandeja y
// el dato que hace falta para usarlo —que se abre con Alt + Espacio— no está a
// la vista en ningún sitio. Un buscador que nadie sabe abrir no sirve.
//
// Es un velo oscuro sobre toda la pantalla con un hueco encima de la pieza de
// la que se está hablando, y al lado una frase corta. Va sobre la ventana de
// verdad, con su barra y su lista, no sobre un dibujo: lo que se aprende aquí
// es exactamente lo que se va a ver después.
#pragma once

#include <QWidget>

#include "lemon/Theme.h"

namespace lemon {

class VentanaLemon;

class Bienvenida : public QWidget {
    Q_OBJECT

public:
    explicit Bienvenida(QWidget* padre = nullptr);

    void aplicarTema(const Tema& tema);

    // Empieza sobre esa ventana. Se coloca en la pantalla donde ella esté.
    void empezar(VentanaLemon* ventana);

signals:
    // Se acabó, ya sea por llegar al final o por saltársela.
    void terminada();

protected:
    void paintEvent(QPaintEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;

private:
    struct Paso {
        int pieza = 0;      // VentanaLemon::Pieza, sin incluir su cabecera aquí
        QString titulo;
        QString texto;
    };

    void siguiente();
    void terminar();
    QRect zonaDelPaso() const;
    // Dónde cabe el cartel sin taparse a sí mismo ni salirse de la pantalla.
    QRect zonaDelCartel(const QRect& hueco) const;

    Tema m_tema = Tema::oscuro();
    VentanaLemon* m_ventana = nullptr;
    QList<Paso> m_pasos;
    int m_donde = 0;
    // Se acaba una sola vez, aunque llegue otra tecla despues.
    bool m_termino = false;
};

}  // namespace lemon
