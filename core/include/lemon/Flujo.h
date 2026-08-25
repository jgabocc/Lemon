// Un flujo: macros, consultas y peticiones encadenadas.
//
// ── qué es lo que hace esto distinto ────────────────────────────────────────
//
// Macros, SQL y peticiones sueltos existen en muchos sitios. **Encadenados, con
// las dependencias resueltas solas, no.** Quien escribe
//
//     Authorization: {{ auth.token }}
//
// no dice en qué orden va nada: dice que ese valor sale del paso `auth`, y el
// orden se deduce. Eso es todo el mecanismo.
//
// ── aquí no se ejecuta nada ─────────────────────────────────────────────────
//
// Este archivo es **el grafo y sus errores**, y nada más: qué pasos hay, quién
// depende de quién, en qué orden hay que hacerlos y qué está mal. Ejecutar toca
// la red, la base y el disco, y vive donde ya viven esas puertas.
//
// Se separa para poder probar lo que decide el orden sin levantar una ventana ni
// salir a ningún sitio: si el orden estuviera mezclado con las llamadas, la única
// forma de probarlo sería hacerlas.
//
// ── los errores se dicen al guardar ─────────────────────────────────────────
//
// Nombres repetidos, referencias a pasos que no existen y ciclos **se cazan al
// guardar el flujo**, no al ejecutarlo. Un error que solo aparece a mitad de una
// vuelta ya ha hecho la mitad de las llamadas, y esas no se deshacen.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// A workflow: macros, queries and requests chained together.
//
// Macros, SQL and requests on their own exist in many places. **Chained, with
// the dependencies worked out for you, they do not.** Whoever writes
// `Authorization: {{ auth.token }}` is not stating an order: they are saying
// that value comes from step `auth`, and the order follows from that.
//
// **Nothing is executed here.** This file is the graph and its errors: which
// steps exist, who depends on whom, what order they must go in and what is
// wrong. Running things touches the network, the database and the disk, and
// that lives where those doors already live. Keeping them apart is what makes
// the ordering testable without opening a window or going anywhere.
//
// Duplicate names, references to steps that do not exist and cycles are caught
// **when the workflow is saved**, not when it runs. An error that only shows up
// halfway through a run has already made half the calls, and those do not
// come back.
#pragma once

#include <QHash>
#include <QJsonValue>
#include <QList>
#include <QString>
#include <QStringList>

namespace lemon {

// De qué clase es un paso. Los tres que se encadenan.
enum class ClaseDePaso {
    Macro,
    Consulta,   // SQL contra una conexión
    Peticion,   // una llamada a una API
};

struct PasoDelFlujo {
    // Cómo se le llama, que es por lo que lo señalan los demás: `{{auth.token}}`
    // habla del paso llamado `auth`.
    QString nombre;
    ClaseDePaso clase = ClaseDePaso::Peticion;

    // Qué se hace: el identificador de la macro, el nombre de la petición
    // guardada, o la sentencia si es una consulta.
    QString cual;
    // Solo en una consulta: contra qué conexión va.
    QString conexion;

    // Lo que este paso mete en lo que hace, por partes: `body.id`, `params.token`.
    // Los valores pueden llevar `{{otro.pieza}}` dentro, y de ahí sale el orden.
    QHash<QString, QString> valores;
};

// Lo que está mal en un flujo, dicho de una en una.
struct QuejaDelFlujo {
    enum class Que {
        NombreRepetido,     // dos pasos que se llaman igual
        NombreVacio,        // un paso sin nombre no lo puede señalar nadie
        NoExisteEsePaso,    // `{{loQueSea.x}}` y no hay ningún paso `loQueSea`
        SeLlamaASiMismo,    // `{{yo.x}}` dentro del paso `yo`
        Ciclo,              // a espera a b, b espera a a
    };
    Que que = Que::NombreRepetido;
    QString paso;      // en cuál está el problema
    QString otro;      // el otro implicado, si lo hay
};

// Lo que dejó un paso ya hecho.
//
// Una petición y una macro devuelven **una cosa** —un objeto, un número, un
// texto—. Una consulta devuelve **una tabla**, y para dar un valor hay que
// resolver la fila y la columna. No es el mismo problema y por eso no se guarda
// igual.
struct LoQueDioUnPaso {
    ClaseDePaso clase = ClaseDePaso::Peticion;

    // Peticiones y macros.
    QJsonValue json;

    // Consultas.
    QStringList columnas;
    QList<QStringList> filas;
};

// Un valor sacado de un paso, o el porqué de que no se pueda.
//
// **El porqué no es un adorno.** Un flujo que se para diciendo «no se pudo»
// obliga a adivinar cuál de siete pasos fue y qué le faltaba; uno que dice «la
// consulta `ventas` trajo 7 filas y hace falta una» se arregla sin volver a
// correr nada.
struct ValorSacado {
    bool vale = false;
    QString texto;
    QString porque;
};

class Flujo {
public:
    QString nombre;
    QList<PasoDelFlujo> pasos;

    // ── las referencias que lleva un texto ──────────────────────────────
    //
    // Saca los `{{paso.pieza}}` de un texto. Devuelve pares: el nombre del paso
    // y el camino de la pieza, que puede llevar puntos —`data.token`— o estar
    // vacío, que significa «lo que devuelva, si es una sola cosa».
    //
    // Se admiten espacios dentro de las llaves porque la gente los escribe:
    // `{{ auth.token }}` y `{{auth.token}}` son lo mismo.
    static QList<QPair<QString, QString>> referenciasDe(const QString& texto);

    // De quién depende cada paso, por nombre.
    QHash<QString, QStringList> dependencias() const;

    // ── lo que está mal ─────────────────────────────────────────────────
    //
    // Vacío si el flujo se puede guardar. **Se llama al guardar**, no al correr.
    QList<QuejaDelFlujo> revisar() const;

    // ── en qué orden se hacen ───────────────────────────────────────────
    //
    // Los nombres de los pasos, en el orden en que hay que hacerlos. Vacío si
    // el flujo no está bien: quien pregunta el orden de algo roto se merece un
    // «no hay orden», no la mitad de uno.
    //
    // Entre los que no dependen unos de otros manda el orden en que están
    // escritos: si dos pasos no se necesitan, el que va antes en la lista va
    // antes. Un orden que cambia entre dos vueltas iguales no se puede leer.
    QStringList orden() const;

    bool vale() const { return revisar().isEmpty(); }

    // ── sacar un valor de lo que dejó un paso ───────────────────
    //
    // `pieza` es lo que va detrás del punto: `token`, `data.id`, el nombre de una
    // columna. Vacía significa «lo que devuelva, si es una sola cosa».
    //
    // Las reglas, que son lo que hace esto de fiar:
    //
    //   • Una consulta que trae **varias filas** no da un valor: se para y dice
    //     cuántas. Coger la primera de siete y seguir es la clase de fallo que
    //     nadie ve —el flujo funciona, manda el `POST`, y va con el cliente
    //     equivocado—. Quien quiera la primera la pide con `LIMIT 1`, que es SQL
    //     de siempre.
    //   • Una consulta que no trae ninguna tampoco: seguir con vacío manda una
    //     llamada a medias.
    //   • Sin columna, vale si la consulta trae **una sola**; si trae varias, se
    //     para y dice cuáles hay, para poder elegir.
    //   • Una macro que no devuelve nada no sirve de paso.
    //   • Y un camino que no existe en la respuesta se para: seguir con vacío es
    //     mandar una llamada a medias.
    static ValorSacado sacarDe(const LoQueDioUnPaso& lo, const QString& pieza);

    // Cambia los `{{paso.pieza}}` de un texto por lo que dejaron esos pasos.
    // Devuelve falso y el porqué en cuanto uno no se pueda: **a medias no se
    // manda nada**.
    static bool sustituir(const QString& texto,
                          const QHash<QString, LoQueDioUnPaso>& hechos,
                          QString* fuera, QString* porque);
};

}  // namespace lemon
