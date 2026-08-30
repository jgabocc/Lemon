// El icono de Lemon en Windows, sacado del mismo dibujo que el buscador.
//
// ── por qué existe esto ─────────────────────────────────────────────────────
//
// Había dos limones. El del buscador vive en `rodaja.svg` —corteza en
// degradado, ocho gajos, venas, dos semillas y el brillo— y el de Windows lo
// redibujaba a mano un script: tres discos y cuatro rayas. Se parecían lo
// justo para que nadie mirara dos veces, y eran dos identidades distintas: una
// en la ventana y otra en la barra de tareas, el instalador y el menú del clic
// derecho.
//
// Pasó lo de siempre con lo que se escribe dos veces: el dibujo bueno cambió y
// la copia se quedó donde estaba. Así que aquí no se dibuja nada: se rasteriza
// el SVG. Si el logo cambia, cambia en los dos sitios o no cambia en ninguno.
#pragma once

#include <QByteArray>
#include <QImage>
#include <QList>
#include <QString>

namespace lemon {
namespace iconos {

// Los tamaños que lleva el .ico, en el orden en que se guardan.
QList<int> tamanos();

// La rodaja al tamaño pedido, del SVG que se le dé. Devuelve una imagen vacía
// si el SVG no se puede leer.
QImage rodaja(const QString& svg, int lado);

// El .ico entero: la tabla y las imágenes detrás.
//
// Los tamaños pequeños van en el formato de toda la vida —cabecera de mapa de
// bits, los píxeles del revés y una máscara— y solo el grande va en PNG. Podrían
// ir todos en PNG, pero hay programas que no saben leerlo dentro de un icono, y
// el icono de un programa lo acaba mirando mucha gente distinta.
QByteArray comoIco(const QString& svg);

// Y las dos imágenes del instalador, que también llevaban el limón de mentira.
//
// El texto lo escribe Windows **encima**, y lo escribe en negro: donde el
// instalador escribe, la imagen va clara. La franja oscura se queda a la
// izquierda, que es donde no escribe nada.
QImage banner(const QString& svg);   // 493 x 58, la tira de arriba
QImage lateral(const QString& svg);  // 493 x 312, la primera pantalla

// Windows Installer solo entiende BMP sin canal alfa en sus imágenes: lo que
// era transparente se aplana sobre blanco.
QImage sinAlfa(const QImage& imagen);
bool guardarBmp(const QImage& imagen, const QString& destino);

}  // namespace iconos
}  // namespace lemon
