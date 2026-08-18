// Los recursos empaquetados (el dibujo de la rodaja y las tipografías) viven en
// una biblioteca estática. El enlazador descarta el arranque de un recurso que
// nadie nombra, así que hay que pedirlo a mano una vez.
#pragma once

namespace lemon {

// Deja los recursos disponibles. Se puede llamar tantas veces como haga falta.
void inicializarRecursos();

}  // namespace lemon
