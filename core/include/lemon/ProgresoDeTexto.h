// Reconocer el progreso que las herramientas de consola dibujan con texto.
//
// PowerShell tiene una forma limpia de contar cómo va algo, y Lemon la pinta
// como una barra. Pero la mayoría de las herramientas que se usan a diario no
// la usan: `curl`, `winget`, `git`, `pip`, `npm` y `robocopy` escriben su
// progreso encima de la línea anterior, con retornos de carro, y eso llega a
// Lemon como texto suelto.
//
// Aquí se reconoce ese texto y se convierte en la misma barra. Lo que no
// encaje con ningún patrón se enseña tal cual, que es lo que hay que hacer:
// más vale una línea de más que esconder algo que el usuario necesita leer.
// ── EN ─────────────────────────────────────────────────────────────────────
// Recognising the progress that console tools draw with text.
//
// PowerShell has a clean way of reporting how something is going, and Lemon paints
// it as a bar. But most of the tools used day to day do not use it: `curl`,
// `winget`, `git`, `pip`, `npm` and `robocopy` write their progress over the
// previous line, with carriage returns, and that reaches Lemon as loose text.
//
// Here that text is recognised and turned into the same bar. Anything that matches
// no pattern is shown as it is, which is what has to happen: better one line too
// many than hiding something the user needs to read.
#pragma once

#include <QString>

namespace lemon {

struct ProgresoLeido {
    bool vale = false;       // ¿se reconoció algo?
    QString actividad;       // qué se está haciendo
    QString estado;          // el detalle, tal como lo cuenta la herramienta
    int porcentaje = -1;     // de 0 a 100; -1 si no se sabe
    int segundos = -1;       // lo que falta, en segundos; -1 si no se sabe

    explicit operator bool() const { return vale; }
};

// Mira una línea y dice si es progreso. `herramienta` es la primera palabra
// del comando, cuando se sabe: ayuda a no confundir un número suelto con un
// porcentaje.
ProgresoLeido leerProgreso(const QString& linea, const QString& herramienta = QString());

// La primera palabra de un comando, en minúsculas y sin la extensión: de
// `curl.exe -L ...` sale `curl`. Es lo que se le pasa a `leerProgreso`.
QString herramientaDe(const QString& comando);

}  // namespace lemon
