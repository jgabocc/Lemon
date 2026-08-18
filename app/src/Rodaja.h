// La rodaja de limón y su halo.
//
// La rodaja no es parte del buscador: es la fuente de la que sale. Conserva su
// tamaño y su sitio propios, solapada sobre el borde izquierdo de la barra, y
// nunca se convierte en un icono dentro del campo de texto.
//
// El dibujo vive en un recurso vectorial y se pasa a pixmap una vez por cada
// tamaño que se pide. El halo es una capa aparte, dibujada por debajo.
#pragma once

#include <QColor>
#include <QPixmap>

namespace lemon {

class Rodaja {
public:
    // La rodaja al tamaño pedido, con la densidad de pantalla que toque.
    // Se guarda en caché: cada tamaño se rasteriza una sola vez.
    static QPixmap pixmap(int lado, qreal densidad);

    // El halo: un degradado cónico desenfocado. Se devuelve ya desenfocado y
    // sin girar; el giro se aplica al dibujarlo, que sale gratis.
    // `lado` es el diámetro del degradado; el pixmap es mayor por el borrón.
    static QPixmap halo(int lado, qreal densidad, const QColor& tono,
                        const QColor& tonoSecundario);

    // El aire que el halo ocupa alrededor de su diámetro.
    static int margenHalo();

    static void limpiarCache();
};

}  // namespace lemon
