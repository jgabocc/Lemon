// Lo que se puede hacer con lo que está señalado. **Una sola lista.**
//
// El menú del clic derecho y el panel de detalles son la misma cosa por dos
// puertas, igual que la consola es la ventana por otra. Si cada uno tuviera su
// lista, se desincronizarían en dos fases: alguien añade una acción al panel, se
// olvida del menú, y a partir de ahí hay dos productos.
//
// Aquí está la lista, y cada puerta decide cómo enseñarla.
//
// ── lo que decide qué sale ──────────────────────────────────────────────────
//
// No es el widget: es **qué hay señalado**. Una carpeta no se abre con otro
// programa, lo que no está en el disco no se manda a la papelera, y con doce
// cosas marcadas no tiene sentido «ver la carpeta que lo contiene».
//
// ── EN ──────────────────────────────────────────────────────────────────────
// What can be done with what is selected. **One single list.**
//
// The right-click menu and the details panel are the same thing through two
// doors. If each had its own list they would drift apart within two phases:
// somebody adds an action to the panel, forgets the menu, and from then on there
// are two products.
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include "lemon/Buscador.h"

namespace lemon {

// Qué se puede pedir. El nombre canónico no cambia nunca: viaja a las pruebas y
// a los `objectName` de los botones.
enum class QueHacer {
    Abrir,
    AbrirCon,       // los destinos de la fase A
    VerLaCarpeta,
    CopiarLaRuta,
    Favorito,
    Copiar,         // al portapapeles de archivos de Windows
    Cortar,         // idem, y **no mueve nada todavía**
    CopiarEn,       // elige carpeta con Lemon
    MoverA,         // idem
    PegarAqui,
    ALaPapelera,
    BorrarDelDisco,
};

struct Accion {
    QueHacer que = QueHacer::Abrir;
    QString comoSeLee;       // lo que ve quien mira, ya traducido
    QString nombre;          // el canónico, para pruebas y objectName
    // Las que no se deshacen se enseñan aparte y confirman distinto.
    bool esDestructiva = false;
    // Y las que separan grupos en el menú.
    bool abreGrupo = false;
};

class LoQueSePuedeHacer {
public:
    // Lo que cabe hacer con lo señalado. `cuantos` es cuántas cosas hay
    // marcadas; con más de una, las que no tienen sentido no salen.
    static QList<Accion> con(const Resultado& r, int cuantos = 1,
                             bool hayAlgoParaPegar = false);

    // El nombre canónico de una acción, y la vuelta. Es lo que hace que un caso
    // pueda pedir «cortar» sin saber cómo se llama en el idioma de quien mira.
    static QString nombreDe(QueHacer que);
    static bool desdeNombre(const QString& nombre, QueHacer* fuera);
};

}  // namespace lemon
