// Desenfoque gaussiano aproximado, que es lo que la maqueta pide para el halo
// y para las sombras del panel.
//
// Se hace con tres pasadas de caja: visualmente no se distingue de una
// gaussiana y cuesta lo mismo sea cual sea el radio, que es lo que importa
// cuando el halo mide 400 px de lado.
#pragma once

#include <QImage>

namespace lemon {

// Desenfoca la imagen en su sitio. Debe venir en ARGB32 premultiplicado.
// `sigma` es la desviación de CSS: filter: blur(32px) equivale a sigma = 32,
// y box-shadow con 84 px de desenfoque equivale a sigma = 42.
void desenfocar(QImage& imagen, int sigma);

// El aire que hay que dejar alrededor para que el desenfoque no se recorte.
int alcanceDesenfoque(int sigma);

}  // namespace lemon
