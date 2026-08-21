// LemonShot: recortar un trozo de la pantalla.
//
// Con Ctrl+Alt+C la pantalla se congela bajo un velo, se arrastra un rectángulo
// y lo que quede dentro se guarda. Escape se sale sin hacer nada.
//
// Se congela a propósito, con una foto de lo que hay: si no, lo que se está
// recortando sigue moviéndose —un vídeo, una animación, un menú que se cierra—
// y acaba capturándose otra cosa distinta de la que se vio al soltar.
#pragma once

#include <QImage>
#include <QPoint>
#include <QWidget>

#include "lemon/Theme.h"

namespace lemon {

class Recorte : public QWidget {
    Q_OBJECT

public:
    explicit Recorte(QWidget* padre = nullptr);

    void aplicarTema(const Tema& tema);

    // Congela la pantalla y se pone encima para que se elija el trozo.
    void empezar();

signals:
    // El trozo elegido. Vacío si no se eligió nada.
    void recortado(const QImage& trozo);
    // Se salió sin recortar.
    void cancelado();

protected:
    void paintEvent(QPaintEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;

private:
    QRect loElegido() const;
    void terminar(bool conRecorte);

    QImage m_foto;        // la pantalla congelada
    QPoint m_desde;
    QPoint m_hasta;
    bool m_arrastrando = false;
    Tema m_tema = Tema::oscuro();
};

}  // namespace lemon
