// `lemon macro` cuando no hay nadie escuchando.
//
// La regla del primer documento: lo que se puede en la ventana se puede en la
// consola. Y la de la 2.6: **tiene que funcionar sin la ventana**, porque en un
// agente de integración continua no hay sesión gráfica, y ahí es donde más vale.
//
// Si la tubería no responde, la macro corre **en este mismo proceso**: se abre
// el índice, se lanza `lemon-macro.exe` y se atienden sus verbos con el mismo
// `AnfitrionDeMacro` que usa la ventana. No hay una segunda versión de los
// verbos, y sobre todo no hay una segunda versión de la comprobación de
// permisos.
//
// **Los permisos no se conceden desde aquí. Nunca.** Una macro cuyos permisos no
// se hayan concedido en la pantalla se rechaza y se dice cómo concederlos. No
// hay bandera que lo salte: una puerta trasera que conceda sin la pantalla deja
// sin sentido la pantalla entera (`MACROS.md` §6).
//
// ── EN ──────────────────────────────────────────────────────────────────────
// `lemon macro` when nobody is listening.
//
// If the pipe does not answer, the macro runs **in this very process**: the
// index is opened, `lemon-macro.exe` is launched and its verbs are served by the
// same `AnfitrionDeMacro` the window uses. There is no second version of the
// verbs, and above all no second version of the permission check.
//
// **Permissions are never granted from here.** A macro whose permissions have
// not been granted on the screen is refused, and it is said how to grant them.
// No flag skips it.
#pragma once

#include "lemon/Ordenes.h"

namespace lemon {

// Atiende `lemon macro …` sin Lemon delante. Devuelve el código de salida.
//
// `hecho` sale en falso si esta orden no se sabe hacer sin ventana; entonces
// quien llama dice lo de siempre —que no hay Lemon— en vez de inventarse nada.
int macroSinVentana(const Peticion& orden, bool enJson, bool* hecho);

}  // namespace lemon
