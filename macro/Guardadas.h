// Las macros guardadas: archivos sueltos, uno por macro.
//
// `MACROS.md` §7. Viven en `%ProgramData%\Lemon\macros\`, en archivos y no en el
// índice, por tres razones: se editan con cualquier editor, se copian a otro
// equipo, y **sobreviven a una reinstalación**.
//
// Esto vive junto al catálogo de verbos, sin Lua y sin `lemon-core`: es leer y
// escribir archivos de texto y mirarles la cabecera. El intérprete no sabe que
// existen —recibe una macro por su entrada y ya— y la ventana necesita
// conocerlas sin traerse Lua consigo.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Saved macros: loose files, one per macro.
//
// `MACROS.en.md` §7. They live in `%ProgramData%\Lemon\macros\`, in files and not
// in the index, for three reasons: they are edited with any editor, they are
// copied to another machine, and **they survive a reinstall**.
//
// This lives next to the verb catalogue, with no Lua and no `lemon-core`: it is
// reading and writing text files and looking at their header. The interpreter
// does not know they exist —it receives a macro on its input and that is it— and
// the window needs to know about them without dragging Lua along.
#pragma once

#include <QList>
#include <QString>

#include "Permisos.h"

namespace lemon {

struct Macro {
    QString id;        // el nombre del archivo sin extensión: es su identidad
    QString nombre;    // el que se enseña, de la primera línea de comentario
    QString ruta;      // dónde está el archivo
    QString fuente;
    LoQuePide pide;

    bool vale() const { return !id.isEmpty(); }

    // ¿Hay que avisar antes de ejecutarla?
    //
    // Borrar o `run`. Abrir un `.txt` que no querías es molesto; ejecutar una
    // macro que borra cosas, no. Y **solo esas dos**: si todas pidieran
    // confirmación, nadie leería ninguna.
    bool esDeLasQuePreguntan() const {
        return pide.permisos.contains(Permiso::Papelera)
               || pide.permisos.contains(Permiso::Ejecutar);
    }
};

class Guardadas {
public:
    // Dónde viven. Con `LEMON_DATA_DIR` puesto, dentro de esa carpeta: es lo que
    // hace que las pruebas no toquen las macros de quien las corre.
    static QString carpeta();

    // Todas, ordenadas por su nombre visible.
    static QList<Macro> todas();
    static Macro porId(const QString& id);

    // Guarda una macro. `id` vacío la crea con un identificador sacado del
    // nombre. Devuelve la macro guardada, o una vacía si no se pudo.
    //
    // **Una macro con un permiso mal escrito no se guarda.** Se rechaza aquí,
    // diciendo cuál no se reconoce: si se guardara, la errata se convertiría en
    // una macro que se corta a mitad sin que nadie entienda por qué.
    static Macro guardar(const QString& id, const QString& fuente,
                         QString* porque);

    static bool borrar(const QString& id);

    // El identificador que le tocaría a un nombre: sin acentos, sin espacios y
    // sin nada que no valga en un nombre de archivo.
    static QString idDe(const QString& nombre);

private:
    static Macro leerDe(const QString& ruta);
};

}  // namespace lemon
