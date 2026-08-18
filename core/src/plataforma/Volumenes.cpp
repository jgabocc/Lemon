#include "lemon/plataforma/Volumenes.h"

namespace lemon {

#ifndef Q_OS_WIN
// Fuera de Windows no hay tabla maestra que leer. Se devuelve una lista vacía
// en vez de fallar, para que el resto de Lemon siga funcionando.
std::unique_ptr<Volumenes> crearVolumenes() {
    return std::make_unique<VolumenesFalsos>();
}
#endif

}  // namespace lemon
