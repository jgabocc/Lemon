#include "Desenfoque.h"

#include <algorithm>
#include <vector>

namespace lemon {
namespace {

// Tres cajas seguidas de ancho 2r+1 dan una varianza de 3·((2r+1)²−1)/12.
// Igualándola a sigma² sale 2r+1 ≈ 2·sigma, es decir r ≈ sigma.
int radioDeCaja(int sigma) { return std::max(0, sigma); }

// Una pasada de caja sobre una fila o columna de píxeles, con paso `salto`.
// Se trabaja canal a canal sobre sumas acumuladas: cada píxel de salida sale
// de dos restas, sin importar lo ancho que sea el radio.
void cajaEnLinea(uchar* inicio, int cuenta, int salto, int radio,
                 std::vector<int>& acumulado) {
    if (cuenta <= 0) return;

    for (int canal = 0; canal < 4; ++canal) {
        acumulado[0] = 0;
        for (int i = 0; i < cuenta; ++i)
            acumulado[i + 1] = acumulado[i] + inicio[i * salto + canal];

        for (int i = 0; i < cuenta; ++i) {
            const int a = std::max(0, i - radio);
            const int b = std::min(cuenta, i + radio + 1);
            inicio[i * salto + canal] =
                static_cast<uchar>((acumulado[b] - acumulado[a]) / (b - a));
        }
    }
}

}  // namespace

int alcanceDesenfoque(int sigma) {
    // Tres cajas de radio r reparten la señal hasta 3r a cada lado.
    return 3 * radioDeCaja(sigma) + 2;
}

void desenfocar(QImage& imagen, int sigma) {
    const int radio = radioDeCaja(sigma);
    if (radio <= 0 || imagen.isNull()) return;
    if (imagen.format() != QImage::Format_ARGB32_Premultiplied)
        imagen = imagen.convertToFormat(QImage::Format_ARGB32_Premultiplied);

    const int ancho = imagen.width();
    const int alto = imagen.height();
    if (ancho <= 0 || alto <= 0) return;

    std::vector<int> acumulado(static_cast<size_t>(std::max(ancho, alto)) + 1);

    for (int pasada = 0; pasada < 3; ++pasada) {
        for (int y = 0; y < alto; ++y)
            cajaEnLinea(imagen.scanLine(y), ancho, 4, radio, acumulado);

        const qsizetype paso = imagen.bytesPerLine();
        uchar* base = imagen.bits();
        for (int x = 0; x < ancho; ++x)
            cajaEnLinea(base + static_cast<qsizetype>(x) * 4, alto,
                        static_cast<int>(paso), radio, acumulado);
    }
}

}  // namespace lemon
