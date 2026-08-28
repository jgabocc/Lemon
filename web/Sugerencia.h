// Qué selector proponer para un elemento que alguien señaló.
//
// ── el problema que evita ───────────────────────────────────────────────────
//
// Grabar recorridos produce selectores frágiles —el `div` séptimo de la tercera
// tabla— y la gente los deja tal cual, así que la suite se rompe con el primer
// cambio de maquetación y la herramienta se lleva la culpa. Por eso la
// grabación completa se quedó fuera de la primera versión (`Docs/LemonPie.md`
// §10).
//
// Lo que sí resuelve la grabación es traer al QA manual, que es mucha gente. La
// forma barata de conseguir eso sin el problema: **señalar un elemento y que
// devuelva el selector**, prefiriendo el que no se rompe.
//
// ── por qué la decisión vive aquí y no en el navegador ──────────────────────
//
// Elegir entre `@guardar`, `#boton-3f2a1b`, `label:Correo` y
// `//div[3]/button[2]` es una decisión sobre datos, no sobre el DOM. El
// JavaScript recoge la ficha del elemento —qué atributos tiene, qué texto, si
// hay otro igual— y aquí se decide.
//
// Así se puede probar con una tabla, que es lo que hace falta: **el orden de
// preferencia es lo único valioso de esta pieza**, y si estuviera dentro del
// navegador solo se podría comprobar abriendo uno.
//
// ── y por qué se descartan los identificadores generados ────────────────────
//
// La mitad de los marcos modernos ponen `id` automáticos: `:r3:`, `mui-4821`,
// `ember1247`, un hexadecimal de dieciséis cifras. Un `#` sobre uno de esos es
// un selector que funciona hoy y falla al recargar. Proponerlo sería
// exactamente el fallo que la grabación tiene y que aquí se quería evitar.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Which selector to propose for an element somebody pointed at.
//
// Recording produces brittle selectors and people keep them as they are, so the
// suite breaks on the first layout change and the tool takes the blame. What
// recording does solve is bringing in the manual QA — so instead: point at an
// element and get a selector back, preferring the one that does not break.
//
// Choosing between `@save`, `#button-3f2a1b`, `label:Email` and
// `//div[3]/button[2]` is a decision about data, not about the DOM. The
// JavaScript collects the element's card; the choice is made here, where it can
// be tested with a table.
#pragma once

#include <QString>
#include <QStringList>

namespace lemon {

// Lo que el navegador cuenta de un elemento señalado. Nada de esto es el
// elemento: es su ficha.
struct FichaDelElemento {
    QString etiqueta;            // button, input, a…
    QString atributoDePrueba;    // el valor de data-testid, si lo tiene
    QString id;
    QString nombre;              // el atributo name
    QString ariaLabel;
    QString texto;               // el texto visible, ya normalizado
    QString laEtiquetaQueLoNombra;   // el <label> que apunta a él
    QStringList clases;
    QString papel;               // role

    // Cuántos elementos hay en la página con ese mismo texto y con esa misma
    // clase. Es lo que separa un selector que sirve de uno que hay que
    // acompañar con `nth`.
    int cuantosConEseTexto = 1;
    int cuantosConEsaClase = 1;
};

// Si un identificador tiene pinta de haberlo puesto un marco y no una persona.
//
// Público porque es la decisión con más miga de todo esto, y la que hay que
// poder probar sola.
bool pareceGenerado(const QString& id);

// El selector que se propone, en el lenguaje de `lemon/Selectores.h`. Vacío si
// no hay nada estable que proponer — y eso también es una respuesta: es mejor
// decir «señala otra cosa» que proponer un XPath posicional.
QString sugerirSelector(const FichaDelElemento& ficha, const QString& atributoDePrueba);

// Y por qué se eligió ese, en una frase. El ayudante lo enseña al lado: quien
// empieza aprende el criterio en vez de copiar y pegar.
QString porQueEse(const FichaDelElemento& ficha, const QString& atributoDePrueba);

}  // namespace lemon
