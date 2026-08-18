// La ventana de Lemon: sin marco, sin barra de tareas, siempre encima y con
// fondo transparente. Aparece centrada arriba en el monitor donde está el
// cursor, y al cerrarse descarta todo su estado.
#pragma once

#include <QWidget>

#include "lemon/Theme.h"

namespace lemon {

class VentanaLemon : public QWidget {
    Q_OBJECT

public:
    explicit VentanaLemon(QWidget* padre = nullptr);

    // Muestra la ventana en el monitor donde esté el cursor y le da el foco.
    void mostrar();
    // Oculta y descarta la sesión: la próxima vez abre limpia.
    void ocultar();
    void alternar();

    void aplicarTema(const Tema& tema);
    const Tema& tema() const { return m_tema; }

signals:
    void cerrada();

protected:
    void paintEvent(QPaintEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void changeEvent(QEvent* e) override;

private:
    QScreen* pantallaDelCursor() const;
    void colocarEnPantalla();
    void descartarSesion();

    // Geometría, en coordenadas de la ventana. Sale entera de la sección 1.3.
    QRect areaEscenario() const;
    QRect areaBarra() const;
    QRect areaPanel() const;
    QRect areaRodaja() const;

    Tema m_tema = Tema::oscuro();
};

}  // namespace lemon
