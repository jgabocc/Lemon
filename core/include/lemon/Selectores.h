// Cómo se dice qué elemento de una página se quiere.
//
// ── por qué esto merece diseño propio ───────────────────────────────────────
//
// Es lo que se escribe cien veces por suite y lo que más la rompe con el
// tiempo (`Docs/LemonPie.md` §5). Un QA no debería tener que declarar qué
// dialecto está usando, así que **se detecta por la forma**: lo que empieza por
// `/` es XPath, lo que empieza por `#` es un id, lo que empieza por `@` es el
// atributo de prueba. Y cuando la detección se equivoca, hay prefijo explícito.
//
// ── y por qué vive en el núcleo, sin navegador delante ───────────────────────
//
// Leer «#tabla >> @borrar» y decidir que son dos tramos, uno CSS y otro
// data-testid, es una decisión sobre texto. No hace falta un Chromium para
// probarla, y meterla dentro del proceso del navegador sería esconder la parte
// que más se equivoca detrás de la que más tarda en arrancar.
//
// Lo que sale de aquí es un **plan**: una lista de tramos, en orden, cada uno
// con su dialecto y su valor. El navegador lo ejecuta; aquí no se ejecuta nada.
//
// ── y por qué el mensaje de error se arma aquí ──────────────────────────────
//
// «No se encontró nada» no vale. Un selector que falla tiene que decir **qué se
// buscó y en qué forma se interpretó** (§5, reglas), porque la mitad de los
// fallos de una suite vieja son exactamente eso: alguien escribió algo que se
// leyó como otra cosa. Si el mensaje se arma donde está el plan, dice la
// verdad; si se arma en el navegador, dice lo que el navegador entendió.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// How you say which element of a page you want.
//
// It is what gets written a hundred times per suite and what breaks it most over
// time (`Docs/LemonPie.md` §5). A QA should not have to declare which dialect
// they are using, so **it is detected by shape**: what starts with `/` is XPath,
// what starts with `#` is an id, what starts with `@` is the test attribute. And
// when detection gets it wrong, there is an explicit prefix.
//
// Reading "#table >> @delete" and deciding it is two hops, one CSS and one
// data-testid, is a decision about text. It needs no Chromium to test, and
// putting it inside the browser process would hide the part that gets things
// wrong most behind the part that takes longest to start.
//
// What comes out is a **plan**: a list of hops, in order, each with its dialect
// and its value. The browser runs it; nothing runs here.
#pragma once

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QString>

namespace lemon {

// Las formas de señalar un elemento. Son las de `LemonPie.md` §5 y ninguna
// más: la lista es contrato, y una de mas es un dialecto que nadie documento.
enum class Dialecto {
    Css,            // input[name=clave]
    XPath,          // //div[@id='total']
    Id,             // #usuario
    Clase,          // .fila-activa
    Atributo,       // [data-role='admin']
    Prueba,         // @guardar  -> el atributo de prueba de la suite
    Nombre,         // name:clave
    Texto,          // text:Guardar        exacto
    TextoContiene,  // text*:Guard         contenido
    Etiqueta,       // label:Correo        el campo que esa etiqueta nombra
};

// Como se llama, para el mensaje. `Prueba` no tiene nombre fijo: se llama como
// el atributo que la suite haya configurado, que es lo que quien lee el reporte
// necesita ver.
QString nombreDeDialecto(Dialecto d, const QString& atributoDePrueba);

// Un tramo de la cadena. «#tabla >> @borrar» son dos.
struct Tramo {
    Dialecto dialecto = Dialecto::Css;
    QString valor;            // ya sin prefijo ni simbolo de forma
    QString comoSeEscribio;   // tal cual llego, para el mensaje
};

// Un selector leido. Si `vale` es falso, `queja` dice por que y `tramos` esta
// vacio: no se devuelve un plan a medias que alguien pueda ejecutar sin mirar.
struct Selector {
    QList<Tramo> tramos;
    int cual = 0;              // el `nth`, desde 1. Cero es «no se pidio»
    bool vale = false;
    QString queja;             // en el idioma de quien mira
    QString comoSeEscribio;    // el texto entero que llego, para el reporte
    QString atributoDePrueba;  // el que estaba puesto al leerlo
};

// Lo que llega en la tabla de opciones del verbo: `{ nth = 2 }`,
// `{ within = "#panel-derecho" }`.
//
// `within` no es una cosa aparte: se lee como un selector y sus tramos van
// **delante** de los del principal. `web.text(".total", { within = "#panel" })`
// y `web.text("#panel >> .total")` acaban en el mismo plan, que es lo que
// tiene que pasar cuando dos formas de escribir lo mismo significan lo mismo.
struct OpcionesDeSelector {
    int cual = 0;
    QString dentroDe;
};

class Selectores {
public:
    Selectores();

    // El atributo que usan `@` y `testid:`. De fabrica `data-testid`, y
    // configurable por suite porque hay equipos con `data-test`, `data-qa` o
    // `data-cy` (§5). Cambiarlo no cambia lo que ya se leyo.
    void establecerAtributoDePrueba(const QString& cual);
    QString atributoDePrueba() const { return m_atributo; }

    // Los de nombre: `selectors({ login_usuario = "@usuario" })`, usados
    // despues como `$login_usuario`.
    //
    // **Es lo que hace que una suite sobreviva dos anos** (§5): cambiar un
    // identificador de la aplicacion se arregla en un sitio y no en cuarenta
    // casos.
    void nombrar(const QString& nombre, const QString& selector);
    void olvidarLosNombres();
    bool hayNombre(const QString& nombre) const;
    QString loQueNombra(const QString& nombre) const;

    // Lo principal. No toca nada: lee.
    Selector leer(const QString& escrito) const;
    Selector leer(const QString& escrito, const OpcionesDeSelector& opciones) const;

    // ── los mensajes ────────────────────────────────────────────────────────
    //
    // Viven aqui y no en el navegador porque aqui esta el plan, que es lo unico
    // que sabe **como se interpreto** lo que alguien escribio.

    // «CSS «#tabla», y dentro data-testid «borrar»». Sin la frase de alrededor:
    // la ponen los dos de abajo, y tambien el reporte.
    static QString comoSeLeyo(const Selector& s);

    // Lo que sale cuando no encuentra nada. Nunca pasa de largo en silencio.
    static QString nadaEncontrado(const Selector& s);

    // Lo que sale cuando encuentra varios y el verbo esperaba uno. Actuar sobre
    // el primero en silencio es el fallo que aparece seis meses despues, cuando
    // alguien anade una fila.
    static QString demasiados(const Selector& s, int cuantos);

    // El plan, para el otro lado. Datos, no JavaScript: lo que se prueba es
    // esto, y el navegador es quien lo ejecuta.
    static QJsonObject plan(const Selector& s);

private:
    Selector leerTramos(const QString& escrito, int vueltas) const;

    QString m_atributo;
    QHash<QString, QString> m_nombres;
};

}  // namespace lemon
