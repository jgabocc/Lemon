// Las páginas de la wiki y de dónde sale cada una.
//
// Siete partes, y el orden importa: la primera es para quien llega de cero y la
// última para quien tiene el repositorio delante.
//
//   1. Qué es Lemon           de `Lemon.md` §0
//   2. Cómo funciona          de `ESTADO.md` §3 y §4
//   3. Referencia del código  **generada** de las cabeceras de `lemon-core`
//   4. La consola, entera     **generada** del propio catálogo de órdenes
//   5. Macros                 de `MACROS.md`
//   6. Historia               `PROGRESS.md` tal cual
//   7. Comprobaciones a mano  `VERIFY-WINDOWS.md`, y lo que las pruebas no cubren
//
// Bilingüe, con la inglesa como referencia. **Las dos lenguas tienen las mismas
// páginas**: si a una le falta alguna, no se construye. Es la misma regla que el
// catálogo de textos, por la misma razón.
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include "Markdown.h"

namespace lemon {

// Una página de la wiki, ya resuelta.
struct Pagina {
    QString id;        // "what-is", "cli"… es el nombre del archivo
    QString titulo;
    QString idioma;    // "en" o "es"
    QString html;      // el cuerpo, ya convertido
    QString texto;     // liso, para el buscador
    QStringList anclas;
    QList<Seccion> secciones;

    // La ayuda no es una página de esta wiki: **es del usuario**.
    //
    // Vive aquí porque se construye igual y sale del mismo `.md`, pero quien la
    // abre es quien usa Lemon, no quien lo hace. Y el que la abre no quiere —ni
    // debe— acabar en la referencia del código, en la historia del proyecto ni
    // en las comprobaciones a mano: eso es de dentro. Así que se pinta sola,
    // con el índice de sus propias secciones en vez del menú de la wiki, y su
    // buscador solo mira dentro de ella.
    bool paraElUsuario = false;
};

class Paginas {
public:
    // Construye la wiki entera. Devuelve cuántas páginas escribió, o -1.
    static int construir(const QString& raiz, const QString& destino, QString* porque);

    // Lo que se genera desde el código, no desde un texto.
    static QString consolaEnMarkdown(const QString& idioma);
    static QString referenciaDelCodigo(const QString& raiz, const QString& idioma,
                                       QString* porque);
};

}  // namespace lemon
