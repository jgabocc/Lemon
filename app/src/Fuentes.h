// Registra las tipografías empaquetadas y arma las fuentes de la sección 1.2.
#pragma once

#include <QFont>
#include <QString>

namespace lemon {

class Fuentes {
public:
    // Carga los recursos. Si alguno falla, queda el respaldo del sistema
    // (Segoe UI Variable / Cascadia Mono) y la interfaz sigue siendo legible.
    static void registrar();

    // Las tres familias, ya con su respaldo encadenado.
    static QFont display(double px, QFont::Weight peso = QFont::Normal);
    static QFont interfaz(double px, QFont::Weight peso = QFont::Normal);
    static QFont datos(double px, QFont::Weight peso = QFont::Normal);

    // Qué familias llegaron a cargarse; lo usa `lemon doctor` y las pruebas.
    static bool displayDisponible();
    static bool interfazDisponible();
    static bool datosDisponible();
};

}  // namespace lemon
