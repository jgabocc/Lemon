// Lo que Lemon dice, en el idioma de quien lo mira.
//
// Ningún texto que vea una persona se escribe dentro del código. Todos viven en
// `core/textos/<idioma>.txt`, con una clave estable, y aquí se piden por esa
// clave. La clave es un `enum`, no una cadena: escribirla mal es un error de
// compilación y no una frase que sale en blanco.
//
// Los dos idiomas se mantienen enteros a la vez. Si a uno le falta una clave,
// **no compila**; no cae al otro idioma en silencio, porque entonces la ventana
// enseñaría media frase en cada uno y nadie se enteraría hasta que lo viera un
// usuario.
//
// Las frases con datos dentro se arman con marcadores con nombre, nunca pegando
// trozos: el orden de las palabras cambia de una lengua a otra.
//
//     decir(F(Txt::pie_elementos, cuantos).con("n", cuantos));
//
// Y los números pasan por `Formato`, que usa las costumbres del país: el
// separador de miles de un alemán no es el de un francés.
// ── EN ─────────────────────────────────────────────────────────────────────
// What Lemon says, in the language of whoever is looking at it.
//
// No text a person sees is written inside the code. They all live in
// `core/textos/<language>.txt`, with a stable key, and here they are asked for by
// that key. The key is an `enum`, not a string: misspelling it is a compile error
// and not a sentence that comes out blank.
//
// Both languages are kept whole at the same time. If one is missing a key, **it
// does not compile**; it does not fall back to the other language quietly, because
// then the window would show half a sentence in each and nobody would find out
// until a user saw it.
//
// Sentences with data inside are assembled with named placeholders, never by gluing
// pieces together: word order changes from one language to another.
//
//     decir(F(Txt::pie_elementos, cuantos).con("n", cuantos));
//
// And numbers go through `Formato`, which uses the country's customs: a German's
// thousands separator is not a Frenchman's.
#pragma once

#include <QDateTime>
#include <QString>
#include <QStringList>

#include "lemon/Claves.h"

namespace lemon {

class Textos {
public:
    // El idioma que se está usando: "en", "es".
    static QString idioma();

    // Cambiarlo. Con la cadena vacía o "auto" se toma el del sistema; si ese no
    // está entre los que hay, se queda el primero del catálogo.
    static void establecerIdioma(const QString& etiqueta);

    // Los que hay.
    static QStringList idiomas();

    // El idioma que pediría el sistema, sin cambiar nada.
    static QString idiomaDelSistema();

    // Un texto suelto, sin marcadores ni plural.
    static QString de(Txt clave);

    // La forma que toque según la cantidad. No es «añadir una s»: hay lenguas
    // con tres formas y más, y esto se resuelve por reglas.
    static QString de(Txt clave, int cuantos);
};

// Una frase con datos dentro.
//
// Se construye con `F(...)` y se le van poniendo los marcadores por su nombre.
// Un marcador que nadie rellena se queda escrito tal cual, a la vista: es más
// fácil de encontrar que un hueco en blanco.
class Frase {
public:
    explicit Frase(Txt clave);
    Frase(Txt clave, int cuantos);

    Frase& con(const QString& nombre, const QString& valor);
    Frase& con(const QString& nombre, int numero);
    Frase& con(const QString& nombre, qint64 numero);

    QString texto() const { return m_texto; }
    operator QString() const { return m_texto; }

private:
    QString m_texto;
};

// Atajos, que es como se lee bien en el sitio donde se usa.
inline QString T(Txt clave) { return Textos::de(clave); }
inline QString T(Txt clave, int cuantos) { return Textos::de(clave, cuantos); }
inline Frase F(Txt clave) { return Frase(clave); }
inline Frase F(Txt clave, int cuantos) { return Frase(clave, cuantos); }

// ── números, tamaños y fechas ───────────────────────────────────────────────
//
// Nada de formatear a mano. «1 284 617» lleva el separador que use el país de
// quien mira, y un tamaño en disco se escribe distinto en cada sitio.
namespace Formato {

QString numero(qint64 n);
QString tamano(qint64 bytes);
QString fecha(const QDateTime& cuando);
QString fechaYHora(const QDateTime& cuando);

// La configuración regional que se está usando para todo lo de arriba. Sale del
// sistema, no del idioma de la interfaz: quien pone Lemon en inglés estando en
// España sigue queriendo ver sus fechas como las escribe.
QString region();

// Ponerla a mano. Con la cadena vacía se vuelve a la del sistema.
//
// Nadie lo hace desde la ventana: quien decide cómo se escribe un número aquí
// es Windows. Está para poder probarlo desde otro país sin cambiar el equipo, y
// para que una política de empresa pueda fijarla.
void establecerRegion(const QString& etiqueta);

// Recorta un texto a lo ancho que quepa, sin partir nada por la mitad.
//
// `left(31)` cuenta unidades de UTF-16, no letras: parte por dentro un emoji o
// una letra con su acento aparte, y lo que sale es un símbolo roto. Aquí se
// cuenta por letras de verdad, tal como las ve quien mira.
QString recortar(const QString& texto, int cuantasLetras);

}  // namespace Formato

}  // namespace lemon
