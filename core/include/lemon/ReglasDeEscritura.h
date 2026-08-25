// Qué se deja disparar contra una base de datos, y qué no.
//
// Un `UPDATE` sin `WHERE` disparado desde una barra que entrena a pulsar Enter
// sin mirar es peor que cualquier `DELETE` de una API: aquella se puede repetir,
// esto no.
//
// Las reglas, en orden:
//
//   1. **De fábrica toda conexión es de solo lectura.** `INSERT`, `UPDATE`,
//      `DELETE`, `DROP`, `TRUNCATE` y `ALTER` se rechazan **antes de salir**.
//   2. Con la conexión marcada como escribible, se dejan pasar, pero
//   3. **`UPDATE` o `DELETE` sin `WHERE` se rechaza siempre.** No hay
//      confirmación que lo permita. Para eso está SSMS.
//   4. Contra una conexión marcada como producción hay que **escribir su
//      nombre**, no pulsar Enter otra vez.
//
// Se mira el texto de la sentencia y no lo que devuelva el servidor: la
// comprobación tiene que pasar **antes** de que nada salga de aquí.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// What is allowed to be fired at a database, and what is not.
//
// An `UPDATE` with no `WHERE` fired from a bar that trains you to press Enter
// without looking is worse than any API `DELETE`: that one can be repeated, this
// cannot.
#pragma once

#include <QString>

namespace lemon {

class ReglasDeEscritura {
public:
    enum class Veredicto {
        Pasa,               // adelante
        NoEsEscribible,     // la conexión es de solo lectura
        SinWhere,           // UPDATE o DELETE sin WHERE, contra produccion
        FaltaConfirmar,     // producción: hay que escribir el nombre
    };

    // ¿Esta sentencia cambia algo?
    static bool escribe(const QString& sentencia);
    // ¿Es un `UPDATE` o un `DELETE` sin `WHERE`?
    static bool sinWhere(const QString& sentencia);

    // El veredicto. `confirmado` es el nombre que escribió quien dispara, que
    // contra producción tiene que ser el de la conexión.
    static Veredicto mirar(const QString& sentencia, bool conexionEscribible,
                           bool esProduccion, const QString& nombreDeLaConexion,
                           const QString& confirmado);

    // Sin comentarios y sin cadenas: un `-- WHERE` dentro de un comentario no es
    // un `WHERE`, y un `'... where ...'` dentro de un texto tampoco.
    static QString desnuda(const QString& sentencia);
};

}  // namespace lemon
