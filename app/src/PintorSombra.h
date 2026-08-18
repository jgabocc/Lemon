// Sombras del sistema de diseño.
//
// La maqueta usa box-shadow con dos capas. Qt no tiene equivalente al pintar a
// mano, así que la sombra se genera desenfocando el contorno y se guarda en
// caché.
//
// La caché no puede ir por tamaño: al abrir, la barra y el panel cambian de
// medida en cada fotograma y desenfocar cuesta demasiado para hacerlo sesenta
// veces por segundo. Se guarda una sola pieza pequeña —lo justo para que
// quepan las cuatro esquinas— y se dibuja en nueve trozos, estirando los
// bordes y el centro. Así la sombra de cualquier tamaño sale de un único
// desenfoque hecho una vez.
#pragma once

#include <QPainter>
#include <QRectF>

#include "lemon/Theme.h"

namespace lemon {

class PintorSombra {
public:
    // Dibuja la sombra de un rectángulo redondeado del tamaño y el sitio que
    // se pidan. Los radios van en el orden superior-izquierdo, superior-
    // derecho, inferior-derecho, inferior-izquierdo.
    static void pintar(QPainter& p, const QRectF& destino, qreal radioSupIzq,
                       qreal radioSupDer, qreal radioInfDer, qreal radioInfIzq,
                       const Sombra& s);

    // El aire que la sombra ocupa alrededor del rectángulo.
    static int margen(const Sombra& s);

    static void limpiarCache();
    static int piezasEnCache();
};

}  // namespace lemon
