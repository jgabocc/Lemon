// Pegar algo en la aplicación donde estabas.
//
// Es la parte de Lemon Clipboard que de verdad tiene truco. Elegir de la lista
// no sirve de nada si luego hay que ir a la otra ventana y pulsar Ctrl+V: eso
// es lo que ya hacía todo el mundo. Lemon lo hace por ti.
//
// Y para hacerlo hay que acordarse de dónde estabas **antes** de que Lemon
// apareciera, porque en cuanto aparece el foco es suyo. Por eso se apunta la
// ventana de delante en el momento en que se pulsa el atajo, no después.
#pragma once

#include <QString>

namespace lemon {

namespace pegar {

// Apunta cuál es la ventana de delante ahora mismo. Se llama justo antes de
// enseñar Lemon.
void recordarDondeEstabas();

// ¿Hay alguna apuntada, y sigue existiendo?
bool hayDondeVolver();

// Deja el texto en el portapapeles, vuelve a aquella ventana y pega.
//
// Devuelve false si no se pudo volver —la cerraron mientras tanto—; en ese caso
// el texto se queda igualmente en el portapapeles, que es lo menos malo: se
// pega a mano y no se ha perdido nada.
bool ahiDonde(const QString& texto);

// Solo deja el texto en el portapapeles, sin pegar.
void soloCopiar(const QString& texto);

// Vuelve a la ventana de antes y pega lo que ya haya en el portapapeles.
// Es lo que hace falta para una captura, que no es texto.
bool soloPegarAhi();

}  // namespace pegar

}  // namespace lemon
