// Qué hace cada verbo, en una línea y en el idioma de quien mira.
//
// Vive del lado de la ventana y no en `macro/Verbos.h` a propósito: el catálogo
// de verbos lo comparten los dos procesos y **no enlaza `lemon-core`**, así que
// no puede hablar el idioma de nadie. La descripción sí es cosa de Lemon.
//
// La usa el autocompletado del editor, y la usará `lemon macro verbs` en la
// consola. Un solo sitio: si se añade un verbo sin su frase, la compilación se
// para por la clave que falta en el catálogo de textos.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// What each verb does, in one line and in the language of whoever is looking.
//
// It lives on the window's side and not in `macro/Verbos.h` on purpose: the verb
// catalogue is shared by both processes and **does not link `lemon-core`**, so
// it cannot speak anybody's language. The description is Lemon's business.
#pragma once

#include <QString>

namespace lemon {

// Por su nombre canónico. Devuelve vacío si no existe.
QString queHaceElVerbo(const QString& nombre);

}  // namespace lemon
