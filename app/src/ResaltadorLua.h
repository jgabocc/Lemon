// El resaltador de Lua del editor de macros.
//
// Las reglas no se inventan. Salen de la gramática TextMate de Lua que usa
// Visual Studio Code —`textmate/lua.tmbundle`, licencia MIT—, que es una
// descripción de Lua y no de VS Code, y que resuelve justo lo que se hace mal a
// mano: las cadenas de corchetes largos **con niveles** (`[[`, `[==[`), los
// comentarios de bloque, los hexadecimales y los flotantes con exponente.
//
// **Se lee como especificación, no se ejecuta.** Su motor es Oniguruma sobre
// JavaScript dentro de Electron y usa construcciones que Qt no soporta;
// traérselo sería una dependencia enorme para un editor de macros. Las reglas se
// aplican con `QSyntaxHighlighter`, que ya está en Qt.
//
// El resaltador de PowerShell —`colorearComando`, en `PiezasComandos`— se queda
// donde está. Son dos lenguajes y dos resaltadores; compartir uno daría un
// resultado mediocre en los dos.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The editor's Lua highlighter.
//
// The rules are not invented. They come from the TextMate grammar for Lua that
// Visual Studio Code uses —`textmate/lua.tmbundle`, MIT licence—, which
// describes Lua and not VS Code, and which settles exactly what is done badly by
// hand: long-bracket strings **with levels** (`[[`, `[==[`), block comments,
// hexadecimals and floats with exponents.
//
// **It is read as a specification, not executed.** Its engine is Oniguruma over
// JavaScript inside Electron and uses constructs Qt does not support; bringing
// it along would be an enormous dependency for a macro editor. The rules are
// applied with `QSyntaxHighlighter`, which Qt already has.
#pragma once

#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>

#include "lemon/Theme.h"

namespace lemon {

class ResaltadorLua : public QSyntaxHighlighter {
    Q_OBJECT

public:
    explicit ResaltadorLua(QTextDocument* documento);

    void aplicarTema(const Tema& tema);

protected:
    void highlightBlock(const QString& texto) override;

private:
    // Un corchete largo abierto se lleva su **nivel** al bloque siguiente: `[[`
    // se cierra con `]]` y `[==[` solo con `]==]`. Guardar «estoy dentro de una
    // cadena» sin el nivel es lo que rompe `local s = [==[ ]] ]==]`.
    //
    // El estado del bloque lleva el nivel y si es comentario o cadena.
    enum Estado { Fuera = -1 };
    static int estadoDe(bool comentario, int nivel) {
        return (nivel << 1) | (comentario ? 1 : 0);
    }
    static bool esComentario(int estado) { return estado >= 0 && (estado & 1); }
    static int nivelDe(int estado) { return estado < 0 ? 0 : (estado >> 1); }

    // Devuelve dónde acaba el corchete largo, o -1 si sigue abierto.
    int pintarCorcheteLargo(const QString& texto, int desde, int nivel,
                            bool comentario);

    QTextCharFormat m_clave;
    QTextCharFormat m_cadena;
    QTextCharFormat m_numero;
    QTextCharFormat m_comentario;
    QTextCharFormat m_lemon;      // la tabla `lemon`
    QTextCharFormat m_verbo;      // sus verbos, distinguidos del resto
    QTextCharFormat m_permiso;    // la línea `-- requires: …`
};

}  // namespace lemon
