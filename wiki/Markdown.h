// Markdown a HTML, del subconjunto que usa la documentación de Lemon.
//
// Escrito aquí y no traído de fuera porque la regla de siempre sigue en pie: no
// se añaden dependencias sin justificarlas, y para convertir encabezados,
// listas, tablas y bloques de código no hace falta ninguna.
//
// Qt trae `QTextDocument::setMarkdown`, que también convertiría. No se usa: su
// salida lleva estilos incrustados en cada etiqueta y pelearía con la hoja de
// estilo de la wiki en cada párrafo.
//
// Lo que entiende, que es lo que hay en los documentos:
//
//   # ## ###   encabezados, con su enlace permanente
//   - *        listas
//   1.         listas numeradas
//   > cita     citas
//   | a | b |  tablas
//   ```        bloques de código
//   `código`   código dentro de una línea
//   **fuerte** *énfasis*
//   [texto](enlace)
//   ---        línea
//
// Lo que no entiende se deja tal cual, escapado: es mejor que un párrafo salga
// sin formato a que se pierda.
#pragma once

#include <QList>
#include <QString>

namespace lemon {

// Un encabezado, para poder armar el índice de la página y su buscador.
struct Seccion {
    int nivel = 1;
    QString titulo;
    QString ancla;
    QString texto;   // el texto liso de la sección, para el índice de búsqueda
};

class Markdown {
public:
    // Convierte. `secciones` recoge los encabezados con su ancla.
    static QString aHtml(const QString& markdown, QList<Seccion>* secciones = nullptr);

    // El ancla de un título: minúsculas, sin acentos, con guiones.
    //
    // Estable a propósito: es lo que va en el enlace permanente que alguien
    // manda por ahí, y si cambia, el enlace se rompe.
    static QString anclaDe(const QString& titulo);

    // El texto liso, sin marcas. Para el índice del buscador.
    static QString aTextoLiso(const QString& markdown);
};

}  // namespace lemon
