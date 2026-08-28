// El trozo de JavaScript que busca dentro de la página.
//
// ── por qué existe ──────────────────────────────────────────────────────────
//
// `lemon/Selectores.h` convierte lo que alguien escribió en un **plan**: una
// lista de tramos, cada uno con su dialecto y su valor. Aquí está lo único que
// puede ejecutar ese plan, porque los elementos viven en la página y no aquí.
//
// Es la mitad de abajo de una decisión que ya se explicó arriba: el plan es
// datos —se compara en una prueba, sin navegador— y esto es lo que los
// interpreta. Si el plan fuera JavaScript generado, la única forma de probarlo
// sería ejecutarlo, y cada prueba necesitaría un Chromium.
//
// ── por qué está escrito a mano y con cuidado ───────────────────────────────
//
// Tres cosas de aquí son las que más se equivocan en cualquier herramienta de
// automatización, y las tres están resueltas a propósito:
//
// 1. **Buscar por texto devuelve los elementos más profundos.** El `<body>`
//    contiene el texto «Guardar», y su `<div>`, y su `<form>`, y el `<button>`.
//    Devolverlos todos y quedarse con el primero es hacer clic en el `<body>`.
// 2. **Un selector que no encuentra nada devuelve una lista vacía, no un
//    error.** Quien decide qué hacer con eso es el verbo, que es el que sabe si
//    esperaba uno, ninguno o varios.
// 3. **Cada tramo acota dentro del anterior**, y sin repetir: dos tramos que
//    llegan al mismo elemento por caminos distintos son un elemento, no dos.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The piece of JavaScript that searches inside the page.
//
// `lemon/Selectores.h` turns what somebody wrote into a plan — a list of hops,
// each with its dialect and value. This is the only thing that can execute that
// plan, because the elements live in the page and not here.
//
// Three things here are what automation tools most often get wrong, and all
// three are handled deliberately: searching by text returns the *deepest*
// matches; a selector that finds nothing returns an empty list rather than an
// error; and each hop narrows inside the previous one, without duplicates.
#pragma once

namespace lemon {

// Se manda una vez por pestaña, y se queda en `window.__lemon`.
const char* guionDeBusqueda();

// El del ayudante de selectores (P.9): se queda escuchando, y cuando alguien
// señala un elemento **recoge su ficha**, no el selector.
//
// Que recoja la ficha y no el selector es toda la decisión: elegir entre
// `@guardar`, `#boton-3f2a1b` y `label:Correo` es un juicio, y ese juicio vive
// en `Sugerencia.h`, donde se puede probar con una tabla. Aquí solo se mira la
// página.
const char* guionDelAyudante();

}  // namespace lemon
