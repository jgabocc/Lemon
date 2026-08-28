// Lo que una macro declara que necesita, y lo que se le ha concedido.
//
// `MACROS.md` §6. La línea va arriba de la macro, en un comentario:
//
//     -- requires: read, move
//     -- necesita: leer, mover
//
// **Los nombres de los permisos son estables y no son frases.** De esa línea
// depende que la macro arranque, así que no puede depender del idioma en que se
// escribió. Lo que se traduce es lo que se le enseña al usuario, nunca el
// contrato.
//
// Y **un permiso mal escrito no puede pasar por «no lo tiene»**: eso convertiría
// una errata en una macro que se corta a la mitad sin que nadie entienda por
// qué. Se rechaza al guardar, diciendo cuál no se reconoce.
//
// Esto vive junto al catálogo de verbos, sin Lua y sin `lemon-core`, porque lo
// usan los dos lados: el que guarda una macro para validarla, y Lemon para hacer
// cumplir.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// What a macro declares it needs, and what has been granted to it.
//
// `MACROS.en.md` §6. The line goes at the top of the macro, in a comment:
//
//     -- requires: read, move
//     -- necesita: leer, mover
//
// **Permission names are stable and they are not sentences.** Whether the macro
// starts depends on that line, so it cannot depend on the language it was
// written in. What gets translated is what is shown to the user, never the
// contract.
//
// And **a misspelled permission cannot pass for "it does not have it"**: that
// would turn a typo into a macro that stops halfway with nobody understanding
// why. It is refused when saving, saying which one is not recognised.
#pragma once

#include <QSet>
#include <QString>
#include <QStringList>

#include "Verbos.h"

namespace lemon {

// Lo que se leyó de la cabecera de una macro.
struct LoQuePide {
    QSet<Permiso> permisos;
    // Los que se escribieron mal. Si esto no está vacío, la macro **no se
    // guarda**: no se corre a medias para que falle más tarde.
    QStringList noSeReconocen;
    // ¿Había línea de declaración? Una macro sin ella no pide nada, que es
    // distinto de una que pide mal.
    bool hayDeclaracion = false;

    // Los dominios que declara `net`, si declara alguno.
    //
    //     -- requires: net(api.ejemplo.com, otra.com)
    //
    // **`net` sin lista no vale para nada**: un permiso de red sin decir a dónde
    // es un permiso para ir a cualquier sitio, y eso es justo lo que la octava
    // regla no permite. Sin lista, la macro no llega a ninguna parte.
    QStringList dominios;

    // Y las conexiones que declara `db`, con la misma forma:
    // `-- requires: db(ventas, almacen)`. Sin lista no entra en ninguna, por lo
    // mismo que `net` sin lista no llega a ningún sitio.
    QStringList conexiones;

    // Y los sitios que declara `browser`, con la misma forma:
    // `-- requires: browser(intranet.empresa.com, api.empresa.com)`.
    //
    // **`browser` sin lista no llega a ningún sitio**, igual que `net`. Y aquí
    // pesa más: la lista no se cumple confiando en lo que la macro declaró,
    // sino **interceptando la navegación** (`Docs/LemonPie.md` §3.3). Si el
    // permiso dice tres dominios, el navegador no llega a un cuarto — ni
    // navegando ni cargando una imagen.
    QStringList sitios;

    // ¿Puede esta macro entrar en esta base?
    bool puedeConLaBase(const QString& conexion) const;

    // ¿Puede el navegador de esta macro ir a este sitio?
    bool elNavegadorAlcanzaA(const QString& anfitrion) const;

    // ¿Puede esta macro hablar con este sitio?
    bool alcanzaA(const QString& anfitrion) const;

    bool vale() const { return noSeReconocen.isEmpty(); }
};

// ¿Casa este anfitrión con alguno de estos dominios?
//
// **Vive suelta y no dentro de `LoQuePide` a propósito**: la usan el permiso de
// red y el del navegador, y una regla de seguridad escrita dos veces es una
// regla de seguridad que un día diverge. Que la guardia del navegador
// (`web/Guardia.h`) llame a esta misma función es lo que garantiza que un
// dominio permitido para una petición y para una página signifique lo mismo.
//
// Casa por etiquetas enteras: `api.ejemplo.com` casa con `ejemplo.com`, y
// `malejemplo.com` **no**. Un `endsWith` a pelo diría que sí, y ese es el fallo
// clásico de una lista de dominios.
bool elAnfitrionCasa(const QString& anfitrion, const QStringList& dominios);

// Lee la cabecera. Solo mira los comentarios de arriba: una línea `requires:`
// en mitad del código no declara nada, porque entonces se podría esconder.
LoQuePide loQuePideLaMacro(const QString& fuente);

// Los permisos, en el orden en que se enseñan. `run` va el último a propósito:
// es la salida de emergencia y se ve distinto.
QList<Permiso> permisosEnOrden();

// La clave con la que se guarda lo concedido a una macro en `tuyo.db`.
// Mientras no haya macros guardadas (2.4), una macro se identifica por lo que
// dice: dos fuentes distintas son dos macros distintas, y cambiar la macro
// cambia la clave.
QString comoSeIdentifica(const QString& fuente);

}  // namespace lemon
