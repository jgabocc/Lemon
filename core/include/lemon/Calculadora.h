// Cuentas rápidas en el mismo sitio donde se busca.
//
// Escribir `5*5` o `1200/800` y ver el resultado sin abrir nada. Es lo que se
// espera de un buscador que ya está abierto: casi siempre se quiere el número,
// no un programa que lo calcule.
//
// Reconoce lo que se escribe a mano de verdad: sumas, restas, multiplicaciones,
// divisiones, resto, potencias, paréntesis, porcentajes y decimales con coma o
// con punto. Nada más. No es un lenguaje: si no se entiende, no se enseña
// ningún resultado y lo escrito sigue siendo una búsqueda.
// ── EN ─────────────────────────────────────────────────────────────────────
// Quick sums in the same place you search.
//
// Typing `5*5` or `1200/800` and seeing the answer without opening anything. It is
// what you expect from a search box that is already open: almost always you want
// the number, not a program that computes it.
//
// It understands what people actually type: addition, subtraction, multiplication,
// division, remainder, powers, parentheses, percentages and decimals with either a
// comma or a dot. Nothing else. This is not a language: if it is not understood, no
// result is shown and what you typed stays a search.
#pragma once

#include <QString>

namespace lemon {

struct Cuenta {
    bool vale = false;     // ¿era una cuenta?
    double resultado = 0;
    QString comoSeLee;     // el resultado con separadores: "1 500,25"

    explicit operator bool() const { return vale; }
};

// Resuelve lo escrito. Devuelve una cuenta que no vale si no lo era.
Cuenta calcular(const QString& texto);

// ¿Esto parece una cuenta y no una búsqueda?
//
// Se pide algo más que ser resoluble: `2024` es un número, pero quien lo
// escribe está buscando una carpeta, no preguntando cuánto es. Hace falta que
// haya alguna operación de por medio.
bool pareceUnaCuenta(const QString& texto);

// El resultado con los separadores de aquí y sin decimales de más: los enteros
// salen sin coma, y lo demás con dos o tres cifras según haga falta.
QString comoSeLeeElNumero(double n);

}  // namespace lemon
