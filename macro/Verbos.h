// El catálogo de verbos: lo que una macro puede pedir.
//
// Vive aparte, sin Lua y sin `lemon-core`, porque **lo usan los dos lados**: el
// intérprete lo lee para montar la tabla `lemon`, y Lemon lo lee para saber qué
// le están pidiendo. Un solo catálogo, como el de las órdenes de la consola: si
// se añade un verbo, las dos puertas se enteran a la vez.
//
// Que esté aquí y no dentro de `lemon-macro-core` es lo que hace que la ventana
// pueda conocerlo **sin enlazar Lua**. Lua sigue estando solo en el proceso de
// la macro, y eso no se relaja para que un verbo salga más corto.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The verb catalogue: what a macro can ask for.
//
// It lives apart, with no Lua and no `lemon-core`, because **both sides use
// it**: the interpreter reads it to build the `lemon` table, and Lemon reads it
// to know what it is being asked for. One single catalogue, like the console's
// command one: add a verb and both doors find out at once.
//
// Its being here and not inside `lemon-macro-core` is what lets the window know
// about it **without linking Lua**. Lua stays only in the macro's process, and
// that is not relaxed to make a verb shorter.
#pragma once

#include <QHashFunctions>
#include <QList>
#include <QString>

namespace lemon {

// Los permisos de `MACROS.md` §6, más el del navegador de Lemon Pie. Los
// nombres son estables y no son frases: de la línea `-- requires: read, move`
// depende que la macro arranque.
enum class Permiso {
    Ninguno,     // hablar con quien la ejecuta no pide permiso
    Leer,        // read
    Abrir,       // open
    Mover,       // move
    Papelera,    // trash
    Favoritos,   // favorites
    Portapapeles,// clipboard
    Ejecutar,    // run — llega en 2.8
    Red,         // net — llega en la fase de APIs
    Base,        // db  — las bases de datos, con su lista de conexiones
    // browser — el navegador de Lemon Pie, con su lista de sitios.
    //
    // **Va al nivel de `run`, no al de `net`** (`Docs/LemonPie.md` §3.1), y no
    // es una gradación: un navegador manejado por una macro tiene manos. Puede
    // ir a cualquier dominio y subir cualquier cosa, así que se pide aparte,
    // con su aviso distinto, y no se concede en silencio ni al reeditar.
    Navegador,
};

// `QSet<Permiso>` lo necesita: un `enum class` no trae `qHash` de serie.
inline size_t qHash(Permiso p, size_t semilla = 0) noexcept {
    return ::qHash(int(p), semilla);
}

QString nombreDePermiso(Permiso p);
bool permisoDesdeNombre(const QString& nombre, Permiso* fuera);

struct DefinicionVerbo {
    const char* nombre;    // el canónico, en inglés: es contrato
    const char* alias;     // el de siempre en español, que vale y seguirá valiendo
    Permiso permiso;
    // Cuántos argumentos admite. El intérprete no comprueba tipos: eso lo hace
    // Lemon, que es quien va a actuar.
    int minimo;
    int maximo;
};

// Todos, en el orden de `MACROS.md` §5.
const QList<DefinicionVerbo>& catalogoDeVerbos();

// Las familias que además se ven con punto: `lemon.db.query` y no solo
// `lemon.db_query`.
//
// **La lista es explícita a propósito**: partir por el primer guion bajo
// convertiría `add_favorite` en `lemon.add.favorite`, que no significa nada.
//
// Y vive aquí, en el catálogo, porque **la leen los dos lados**. Estuvo escrita
// dos veces —una en el intérprete y otra en su prueba— y pasó exactamente lo
// que la prueba decía evitar: se añadieron dos familias, el intérprete las
// montó, y la lista de la prueba se quedó corta sin que nadie lo notara hasta
// que la comparación entera se puso roja.
const QList<QByteArray>& familiasDeVerbos();

// Por su nombre canónico o por su alias. Devuelve nullptr si no existe.
const DefinicionVerbo* buscarVerbo(const QString& nombre);

}  // namespace lemon
