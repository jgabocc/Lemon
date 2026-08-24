// Las macros de ejemplo, puestas pero apagadas.
//
// `MACROS.md` §11.2 lo dejaba abierto y §9 lo cierra: **puestas pero apagadas**
// es lo que más enseña y lo que más pesa en la primera impresión. Puestas quiere
// decir que están en la carpeta de macros y salen en la pestaña Macros y en
// `lemon macro list`. Apagadas quiere decir que **no llevan estrella**, así que
// no aparecen entre los resultados hasta que alguien las marque —que es lo
// decidido en §8—.
//
// Se escriben la primera vez y **solo la primera vez**. Quien borre una no se la
// encuentra de vuelta al abrir Lemon: eso sería Lemon discutiendo con su
// usuario. Se recuerda con una marca en la propia carpeta de macros, no
// mirando si los archivos están: mirar si están es lo mismo que reponerlos.
//
// Los comentarios van en el idioma del catálogo; el código, no. El identificador
// tampoco: es contrato, como los verbos y las órdenes de la consola.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The example macros, installed but switched off.
//
// Installed means they are in the macros folder and show up in the Macros tab
// and in `lemon macro list`. Switched off means they **carry no star**, so they
// do not appear among the results until somebody stars them.
//
// They are written the first time and **only the first time**. Whoever deletes
// one does not find it back when Lemon opens: that would be Lemon arguing with
// its user. It is remembered with a mark in the macros folder itself, not by looking
// at whether the files are there — looking is the same as putting it back.
#pragma once

namespace lemon {

// Los pone si no se han puesto nunca. Devuelve cuántos escribió.
//
// La marca de «ya se pusieron» es un archivo en la propia carpeta de macros, y
// **no una opción de configuración**: nadie la va a querer cambiar, y lo que
// sale en `lemon config list` es lo que alguien puede decidir.
int ponerLosEjemplosSiHaceFalta();

}  // namespace lemon
