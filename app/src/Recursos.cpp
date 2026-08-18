#include "Recursos.h"

#include <QtGlobal>

// Q_INIT_RESOURCE declara una función del espacio global. Si la envoltura
// estuviera dentro de un espacio anónimo, esa declaración pasaría a tener
// enlace interno y el símbolo no aparecería al enlazar.
static void arrancarRecursosDeLemon() { Q_INIT_RESOURCE(lemon); }

namespace lemon {

void inicializarRecursos() {
    static const bool hecho = [] {
        arrancarRecursosDeLemon();
        return true;
    }();
    Q_UNUSED(hecho);
}

}  // namespace lemon
