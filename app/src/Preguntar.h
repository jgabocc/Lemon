// Preguntar algo y esperar la respuesta. **Una sola puerta.**
//
// Antes cada sitio levantaba su propio cuadro de Windows: el panel de detalles,
// la configuración, las macros, la sesión de comandos. Siete sitios con la misma
// idea escrita siete veces es donde uno se queda con el botón peligroso elegido
// de entrada mientras los otros seis se arreglan.
//
// Ahora todos pasan por aquí, y quien lo pinta es la ventana, con la paleta de
// Lemon y sin robar el foco al sistema.
//
// ── por qué una función y no un widget ──────────────────────────────────────
//
// Porque quien pregunta no siempre tiene ventana a mano: `Acciones` vive en la
// biblioteca que comparten la ventana y la consola, y una macro corre en otro
// proceso. Lo que se comparte es **la pregunta**, no el widget.
//
// ── con la ventana cerrada no se pregunta ───────────────────────────────────
//
// Devuelve vacío. Regla 4: nada interrumpe, y abrir la ventana para preguntar es
// interrumpir. Quien llame decide qué hacer con eso —lo que suele ser no hacer
// nada—, que es el mismo criterio que se escribió para `ask` en la 2.2.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Asking something and waiting for the answer. **One single door.**
//
// Every place used to raise its own Windows box. Seven places with the same idea
// written seven times is where one of them keeps the dangerous button as the
// default while the other six get fixed.
//
// With the window closed nothing is asked and the answer is empty: rule 4, and
// opening the window to ask is interrupting.
#pragma once

#include <QString>
#include <QStringList>

#include <functional>

namespace lemon {

class Preguntar {
public:
    // Quien de verdad pregunta. Lo pone la aplicación al arrancar; sin nadie
    // puesto —la consola, un proceso suelto— se contesta vacío.
    using Quien = std::function<QString(const QString&, const QStringList&,
                                        const QString&, bool)>;
    static void loHaceEste(Quien quien);

    // La pregunta entera. Devuelve la acción elegida, o vacío si se descartó o
    // si no había a quién preguntar.
    static QString conAcciones(const QString& texto, const QStringList& acciones,
                               const QString& segura = QString(),
                               bool copiable = false);

    // Lo de siempre: sí o no, con el que **no** hace daño elegido de entrada.
    static bool siONo(const QString& texto, const QString& queSi,
                      const QString& queNo = QString());

    // Y lo escrito. Devuelve si se aceptó; `respuesta` trae lo que se escribió.
    //
    // Para escribir ya está la barra de Lemon: levantar un cuadro del sistema
    // con su propia caja de texto era, además de un cuadro gris, un segundo
    // sitio donde escribir dentro del mismo programa.
    using QuienPorTexto =
        std::function<bool(const QString&, QString*, const QString&)>;
    static void elTextoLoPideEste(QuienPorTexto quien);
    static bool porTexto(const QString& pregunta, QString* respuesta,
                         const QString& valorInicial = QString());

    // ¿Hay alguien escuchando? Sirve para decidir sin preguntar dos veces.
    static bool hayQuien();
};

}  // namespace lemon
