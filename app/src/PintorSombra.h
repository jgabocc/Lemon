// Sombras del sistema de diseño.
//
// La maqueta usa box-shadow con dos capas. Qt no tiene equivalente al pintar a
// mano, así que se genera la sombra como una imagen desenfocada del contorno y
// se guarda en caché: cada forma se desenfoca una sola vez en toda la sesión.
#pragma once

#include <QColor>
#include <QPixmap>
#include <QSize>

#include "lemon/Theme.h"

namespace lemon {

class PintorSombra {
public:
    // Devuelve la sombra de un rectángulo redondeado del tamaño pedido.
    // El pixmap es mayor que `tamano`: trae `margen()` píxeles de aire a cada
    // lado para que el desenfoque no se recorte.
    static QPixmap deRectangulo(const QSize& tamano, qreal radioSupIzq, qreal radioSupDer,
                                qreal radioInfDer, qreal radioInfIzq, const Sombra& s);

    // El aire que hay que dejar alrededor al dibujarla.
    static int margen(const Sombra& s);

    static void limpiarCache();
};

}  // namespace lemon
