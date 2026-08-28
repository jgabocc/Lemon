// Las aserciones, y lo que dejan escrito cuando fallan.
//
// ── por qué esto no devuelve un `bool` ──────────────────────────────────────
//
// Una aserción que solo dice «falló» obliga a reproducir a mano, y eso es la
// mitad del trabajo de un QA (`Docs/LemonPie.md` §8). Así que cada una devuelve
// dos cosas: si cuadró, **y qué encontró**, redactado.
//
// Ese texto no es decoración del reporte: es de donde sale el resultado real
// del paso cuando nadie lo declaró a mano (§4, `actual` de la aserción). Por
// eso lo redacta la aserción y no el reporte — la aserción es la única que sabe
// qué comparó.
//
// ── y por qué vive en el núcleo, lejos del navegador ────────────────────────
//
// Comparar dos textos y redactar la diferencia no necesita una página abierta.
// Se prueba con una tabla, que es como se prueba lo que decide algo, y así la
// frase que va a salir en un reporte de cierre de sprint está comprobada antes
// de que exista el reporte.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The assertions, and what they leave written when they fail.
//
// An assertion that only says "failed" forces a QA to reproduce it by hand, and
// that is half their job. So each one returns two things: whether it held, and
// **what it found**, written out.
//
// That text is not report decoration: it is where the step's actual result comes
// from when nobody declared one by hand. Which is why the assertion writes it —
// the assertion is the only thing that knows what it compared.
#pragma once

#include <QString>
#include <QStringList>

namespace lemon {

// Lo que deja una aserción al pasar por ella.
struct LoQuePaso {
    bool cuadro = false;
    // Lo que se encontró, en una frase. **Se llena pase o falle**: un paso que
    // pasa también necesita su resultado real en el reporte, o el caso queda en
    // verde sin decir contra qué.
    QString queSeEncontro;
};

// `assert_equal`. Compara como texto a propósito: lo que se lee de una página o
// de una fila viene como texto, y convertir por detrás haría que «1.0» y «1»
// fueran iguales unas veces y otras no.
LoQuePaso sonIguales(const QString& esperado, const QString& real);

// `assert_true`. `que` es lo que se estaba comprobando, para que la frase diga
// algo más que «era falso».
LoQuePaso esVerdad(bool condicion, const QString& que);

// `assert_contains`.
LoQuePaso contiene(const QString& texto, const QString& trozo);

// `assert_match`. La expresión regular la escribe quien prueba; si está mal
// formada, eso también es un fallo y se dice.
LoQuePaso casaCon(const QString& texto, const QString& patron);

// `assert_rows`. Para una consulta: cuántas filas volvieron.
LoQuePaso sonTantas(int cuantas, int esperadas);

// `assert_options` y `assert_selected`. Compara listas **en orden**: que estén
// los 24 estados y que estén en el orden correcto son dos cosas, y la segunda
// también es un caso de prueba.
LoQuePaso sonEstas(const QStringList& hay, const QStringList& esperadas);

// `assert_visible`. Se le pasa lo que ya se miró en la página; aquí solo se
// redacta, porque mirar es cosa de `Pagina`.
LoQuePaso seVeia(bool seVe, const QString& lectura);

}  // namespace lemon
